// SPDX-License-Identifier: GPL-3.0-only
// See log_file.h. stdout and stderr are each replaced by a pipe; a thread per
// pipe passes the bytes on to the original stream (console, test script) and
// appends them to the log with a time stamp at the start of every line.

#include "utils/log_file.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <mutex>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#include <fcntl.h>
#include <io.h>
#include <process.h>
#include <signal.h>
#define LF_READ _read
#define LF_WRITE _write
#define LF_DUP _dup
#define LF_DUP2 _dup2
#define LF_CLOSE _close
#define LF_FILENO _fileno
#else
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#define LF_READ read
#define LF_WRITE write
#define LF_DUP dup
#define LF_DUP2 dup2
#define LF_CLOSE close
#define LF_FILENO fileno
#if defined(__has_include)
#if __has_include(<execinfo.h>)
#include <execinfo.h>
#define LF_HAVE_BACKTRACE 1
#endif
#endif
#endif

// AddressSanitizer reports crashes itself; a handler of ours would hide that
#if defined(__SANITIZE_ADDRESS__)
#define LF_ASAN 1
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
#define LF_ASAN 1
#endif
#endif

namespace fs = std::filesystem;

namespace log_file {

namespace {

struct Stream {
    int fd = -1;       // 1 or 2
    int saved = -1;    // the original stream
    int reader = -1;   // read end of the pipe now behind fd
    bool lineStart = true;
    std::string line;  // the line so far, while watching
    std::thread thread;
};

std::mutex g_mutex; // start / stop
std::mutex g_fileMutex;
FILE* g_file = nullptr;
int g_fileFd = -1;
// The state below is never destroyed: the pipe threads, the crash handler and
// late messages at exit may still use it, and a double free was seen in its
// static destruction at exit (about 1 run in 10 of the abort net test)
std::string& g_path = *new std::string;
Stream (&g_streams)[2] = *new Stream[1][2];
std::atomic<bool> g_running{false};
std::chrono::steady_clock::time_point g_start;
bool g_atexit = false;
std::mutex g_watchMutex;
std::vector<std::string>& g_watch = *new std::vector<std::string>;   // every wait's text, in script order
std::atomic<bool> g_watching{false};
std::atomic<size_t> g_matched{0};   // how many of them were printed
bool g_crashHandler = false;

bool isLogName(const std::string& n)
{
    return n.size() > 8 && n.compare(0, 4, "mc2-") == 0 && n.compare(n.size() - 4, 4, ".log") == 0;
}

void writeAll(int fd, const char* p, size_t n)
{
    while (fd >= 0 && n > 0) {
        const int w = (int)LF_WRITE(fd, p, (unsigned)n);
        if (w <= 0)
            return;
        p += w;
        n -= (size_t)w;
    }
}

// Appends text to the log, a time stamp before each line
void toFile(Stream& s, const char* p, size_t n)
{
    std::lock_guard<std::mutex> lock(g_fileMutex);
    if (g_fileFd < 0)
        return;
    while (n > 0) {
        if (s.lineStart) {
            const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
            char stamp[32];
            const int len = snprintf(stamp, sizeof(stamp), "[%9.3f] ", t);
            writeAll(g_fileFd, stamp, (size_t)len);
            s.lineStart = false;
        }
        const char* nl = (const char*)memchr(p, '\n', n);
        const size_t part = nl ? (size_t)(nl - p) + 1 : n;
        writeAll(g_fileFd, p, part);
        if (nl)
            s.lineStart = true;
        p += part;
        n -= part;
    }
}

// Looks for the watched text in each finished line
void checkWatch(Stream& s, const char* p, size_t n)
{
    std::lock_guard<std::mutex> lock(g_watchMutex);
    if (g_matched >= g_watch.size()) {
        s.line.clear();
        return;
    }
    while (n > 0) {
        const char* nl = (const char*)memchr(p, '\n', n);
        const size_t part = nl ? (size_t)(nl - p) : n;
        if (s.line.size() < 8192)
            s.line.append(p, part);
        if (!nl)
            return;
        // (not the script's own "[input] waited for '<text>'" lines)
        if (g_matched < g_watch.size() && s.line.compare(0, 8, "[input] ") != 0 &&
            s.line.find(g_watch[g_matched]) != std::string::npos)
            ++g_matched;
        s.line.clear();
        p += part + 1;
        n -= part + 1;
    }
}

// Passes whole lines on: stdout and stderr often end up in one file (the
// log, a test script's capture), and a line one stream wrote in two pieces
// must not get the other stream's text in its middle
std::mutex g_outMutex;

void emit(Stream* s, const char* p, size_t n)
{
    std::lock_guard<std::mutex> lock(g_outMutex);
    writeAll(s->saved, p, n);
    toFile(*s, p, n);
    if (g_watching)
        checkWatch(*s, p, n);
}

void pump(Stream* s)
{
    char buf[4096];
    std::string pending;   // the end of the last read, up to its line's end
    for (;;) {
        const int n = (int)LF_READ(s->reader, buf, sizeof(buf));
        if (n <= 0)
            break;
        pending.append(buf, (size_t)n);
        const size_t nl = pending.rfind('\n');
        if (nl == std::string::npos && pending.size() < sizeof(buf))
            continue;   // a piece of a line: wait for the rest
        const size_t whole = nl == std::string::npos ? pending.size() : nl + 1;
        emit(s, pending.data(), whole);
        pending.erase(0, whole);
    }
    if (!pending.empty())
        emit(s, pending.data(), pending.size());
}

// ---- crash handler ----------------------------------------------------------

// Lets the pipe threads write what came just before the crash
void letPumpsCatchUp()
{
#ifdef _WIN32
    Sleep(200);
#else
    struct timespec ts = {0, 200 * 1000 * 1000};
    nanosleep(&ts, nullptr);
#endif
}

void crashWrite(const char* text)
{
    const size_t n = strlen(text);
    writeAll(g_fileFd, text, n);
    writeAll(g_streams[1].saved >= 0 ? g_streams[1].saved : 2, text, n);
}

#ifdef _WIN32
void moduleOf(const void* addr, char* out, size_t len)
{
    HMODULE mod = nullptr;
    out[0] = 0;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            (LPCSTR)addr, &mod) ||
        !mod) {
        snprintf(out, len, "%p", addr);
        return;
    }
    char name[MAX_PATH] = "";
    GetModuleFileNameA(mod, name, sizeof(name));
    const char* base = strrchr(name, '\\');
    base = base ? base + 1 : name;
    snprintf(out, len, "%s+0x%llx", base, (unsigned long long)((const char*)addr - (const char*)mod));
}

LONG WINAPI onException(EXCEPTION_POINTERS* info)
{
    letPumpsCatchUp();
    char where[MAX_PATH + 32];
    moduleOf(info->ExceptionRecord->ExceptionAddress, where, sizeof(where));
    char line[512];
    snprintf(line, sizeof(line), "\n*** crash: exception 0x%08lx at %s\n",
             (unsigned long)info->ExceptionRecord->ExceptionCode, where);
    crashWrite(line);
    void* frames[48];
    const USHORT n = CaptureStackBackTrace(0, 48, frames, nullptr);
    for (USHORT i = 0; i < n; ++i) {
        moduleOf(frames[i], where, sizeof(where));
        snprintf(line, sizeof(line), "  #%u %s\n", (unsigned)i, where);
        crashWrite(line);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void onAbort(int)
{
    letPumpsCatchUp();
    crashWrite("\n*** crash: abort()\n");
}
#else
const char* signalName(int sig)
{
    switch (sig) {
        case SIGSEGV: return "SIGSEGV";
        case SIGBUS: return "SIGBUS";
        case SIGFPE: return "SIGFPE";
        case SIGILL: return "SIGILL";
        case SIGABRT: return "SIGABRT";
        default: return "signal";
    }
}

void onSignal(int sig, siginfo_t* info, void*)
{
    letPumpsCatchUp();
    char line[160];
    snprintf(line, sizeof(line), "\n*** crash: %s (signal %d), address %p\n", signalName(sig), sig,
             info ? info->si_addr : nullptr);
    crashWrite(line);
#ifdef LF_HAVE_BACKTRACE
    void* frames[64];
    const int n = backtrace(frames, 64);
    if (g_fileFd >= 0)
        backtrace_symbols_fd(frames, n, g_fileFd);
    backtrace_symbols_fd(frames, n, g_streams[1].saved >= 0 ? g_streams[1].saved : 2);
#endif
    raise(sig); // the handler was reset: the default action ends the game
}
#endif

void installCrashHandler()
{
#ifndef LF_ASAN
    if (g_crashHandler)
        return;
    g_crashHandler = true;
#ifdef _WIN32
    SetUnhandledExceptionFilter(onException);
    signal(SIGABRT, onAbort);
#else
    // Own stack, so a stack overflow can still be reported
    static char altStack[64 * 1024];
    stack_t ss = {};
    ss.ss_sp = altStack;
    ss.ss_size = sizeof(altStack);
    sigaltstack(&ss, nullptr);
    struct sigaction sa = {};
    sa.sa_sigaction = onSignal;
    sa.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGILL, SIGABRT})
        sigaction(sig, &sa, nullptr);
#endif
#endif
}

void stopAtExit()
{
    stop();
}

} // namespace

std::vector<std::string> prune(const std::string& dir, int keep)
{
    std::vector<std::string> names, removed;
    std::error_code ec;
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const std::string n = it->path().filename().string();
        if (isLogName(n) && it->is_regular_file(ec))
            names.push_back(n);
    }
    // The names start with the date and time, so they sort oldest first
    std::sort(names.begin(), names.end());
    const size_t room = keep > 1 ? (size_t)(keep - 1) : 0;
    for (size_t i = 0; i + room < names.size(); ++i) {
        // A log another running copy of the game holds open stays (Windows)
        if (fs::remove(fs::path(dir) / names[i], ec))
            removed.push_back(names[i]);
    }
    return removed;
}

std::string newName()
{
    const time_t now = time(nullptr);
    struct tm tm;
#ifdef _WIN32
    localtime_s(&tm, &now);
    const int pid = _getpid();
#else
    localtime_r(&now, &tm);
    const int pid = (int)getpid();
#endif
    char stamp[32];
    strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &tm);
    char name[64];
    snprintf(name, sizeof(name), "mc2-%s-%d.log", stamp, pid);
    return name;
}

bool start(const std::string& dir, int keep)
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_running)
        return true;
    std::error_code ec;
    fs::create_directories(dir, ec);
    prune(dir, keep);
    const std::string file = (fs::path(dir) / newName()).string();
    FILE* f = fopen(file.c_str(), "wb");
    if (!f)
        return false;
    setvbuf(f, nullptr, _IONBF, 0);
    {
        const time_t now = time(nullptr);
        struct tm tm;
#ifdef _WIN32
        localtime_s(&tm, &now);
        const char* os = "Windows";
#elif defined(__APPLE__)
        localtime_r(&now, &tm);
        const char* os = "macOS";
#else
        localtime_r(&now, &tm);
        const char* os = "Linux";
#endif
        char when[32];
        strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", &tm);
        fprintf(f, "log started %s on %s (newest %d runs are kept in this folder)\n", when, os, keep);
    }

#ifdef _WIN32
    // A program started without a console has no stdout / stderr at all
    FILE* dummy;
    if (LF_FILENO(stdout) < 0)
        freopen_s(&dummy, "NUL", "w", stdout);
    if (LF_FILENO(stderr) < 0)
        freopen_s(&dummy, "NUL", "w", stderr);
#endif
    fflush(stdout);
    fflush(stderr);

    g_start = std::chrono::steady_clock::now();
    g_file = f;
    g_fileFd = LF_FILENO(f);
    g_path = file;
    for (int i = 0; i < 2; ++i) {
        Stream& s = g_streams[i];
        s = Stream();
        s.fd = i + 1;
        int p[2];
#ifdef _WIN32
        if (_pipe(p, 1 << 16, _O_BINARY | _O_NOINHERIT) != 0)
            continue;
#else
        if (pipe(p) != 0)
            continue;
        fcntl(p[0], F_SETFD, FD_CLOEXEC);
#endif
        s.saved = LF_DUP(s.fd);
#ifndef _WIN32
        if (s.saved >= 0)
            fcntl(s.saved, F_SETFD, FD_CLOEXEC);
#endif
        if (LF_DUP2(p[1], s.fd) < 0) {
            LF_CLOSE(p[0]);
            LF_CLOSE(p[1]);
            if (s.saved >= 0)
                LF_CLOSE(s.saved);
            s.saved = -1;
            continue;
        }
        LF_CLOSE(p[1]);
        s.reader = p[0];
        s.thread = std::thread(pump, &s);
    }
#ifdef _WIN32
    setvbuf(stdout, nullptr, _IONBF, 0);
#else
    setvbuf(stdout, nullptr, _IOLBF, BUFSIZ);
#endif
    setvbuf(stderr, nullptr, _IONBF, 0);
    g_running = true;
    if (!g_atexit) {
        g_atexit = true;
        atexit(stopAtExit);
    }
    installCrashHandler();
    return true;
}

void stop()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_running)
        return;
    fflush(stdout);
    fflush(stderr);
    for (Stream& s : g_streams) {
        if (s.reader < 0)
            continue;
        // Putting the original back closes the pipe's last write end: the
        // thread reads what is left, then the end of the pipe
        if (s.saved >= 0)
            LF_DUP2(s.saved, s.fd);
        else
            LF_CLOSE(s.fd);
        if (s.thread.joinable())
            s.thread.join();
        LF_CLOSE(s.reader);
        s.reader = -1;
        if (s.saved >= 0)
            LF_CLOSE(s.saved);
        s.saved = -1;
    }
    {
        std::lock_guard<std::mutex> fl(g_fileMutex);
        fclose(g_file);
        g_file = nullptr;
        g_fileFd = -1;
    }
    g_running = false;
}

std::string path()
{
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_running ? g_path : std::string();
}

void watch(const std::vector<std::string>& texts)
{
    std::lock_guard<std::mutex> lock(g_watchMutex);
    g_watch = texts;
    g_matched = 0;
    for (Stream& s : g_streams)
        s.line.clear();
    g_watching = !texts.empty();
}

size_t matched()
{
    return g_matched;
}

bool running()
{
    return g_running;
}

} // namespace log_file
