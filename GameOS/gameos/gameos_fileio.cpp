#include "gameos.hpp"
#include "toolos.hpp"
#include "fileio.hpp"

#include<string.h>

// gos_FileSize
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
//#include <unistd.h> // close()
#include "platform_io.h"
//

#include <stdio.h> // fopen
#include "platform_io.h"

#include <errno.h>

#include "platform_io.h" // will be removed

#include <algorithm>
#include <ctype.h>
#include <filesystem>
#include <string>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

bool gos_WildcardMatch(char const* pattern, char const* name);

// GameOS callers write '\\' between folders.
static fs::path gos_fspath(char const* name)
{
    std::string s = name ? name : "";
#ifndef _WIN32
    for (char& c : s)
        if (c == '\\')
            c = '/';
#endif
    return fs::u8path(s);
}

gosFileStream::gosFileStream( const char *FileName, gosEnum_FileWriteStatus fwstatus )
{
    gosASSERT(FileName);
    gosASSERT(strlen(FileName) < MAX_PATH);
    m_writeEnabled = fwstatus;
    strcpy(m_Filename, FileName);

    // ???
    pNext = 0;

    const char* mode = 0;
    switch(fwstatus) {
        case READONLY:
            mode = "rb";
            break;
        case READWRITE:
            // "rwb" is not a mode: fopen read it as "rb", so writers could
            // neither create nor write the file. FileStream opens for writing a
            // file it builds from scratch.
            mode = "w+b";
            break;
        case APPEND:
            mode = "ab";
            break;
        default:
            STOP(("Unknown file open mode"));
            gosASSERT(0);
    }

    m_hFile = fopen(gos_fspath(m_Filename).string().c_str(), mode);
    if(!m_hFile)
    {
        int err = errno; // save errno from being possible overwritten by sprintf
        fprintf(stderr, "gosFileStream: failed to open file: %s : %s\n", m_Filename, strerror(err));
        STOP(("Failed to open file"));
    }
}

DWORD gosFileStream::Seek( int where, gosEnum_FileSeekType seek_type)
{
    gosASSERT(m_hFile);
    int whence = 0;
    switch(seek_type) {
        case FROMSTART:
            whence = SEEK_SET;
            break;
        case FROMCURRENT:
            whence = SEEK_CUR;
            break;
        case FROMEND:
            whence = SEEK_END;
            break;
        default:
            STOP(("Unknown seek_type"));
            gosASSERT(0);
    }

    return fseek((FILE*)m_hFile, where, whence);
}

DWORD gosFileStream::Read( void *buffer, DWORD length )
{
    gosASSERT(m_hFile);
    size_t size = 1;
    size_t nmemb = length;
    size_t num_items = fread(buffer, size, nmemb, (FILE*)m_hFile);
    gosASSERT(num_items == nmemb); // .. can trigger if eof
    return num_items * size;
}

DWORD gosFileStream::Write( const void *buffer, DWORD length )
{
    gosASSERT(m_hFile);
    size_t size = 1;
    size_t nmemb = length;
    size_t num_items = fwrite(buffer, size, nmemb, (FILE*)m_hFile);
    gosASSERT(num_items == nmemb); // .. can trigger if eof
    return num_items * size;
}

gosFileStream::~gosFileStream()
{
    gosASSERT(m_hFile);
    fclose((FILE*)m_hFile);
}

// toolos.hpp
void __stdcall gos_FileSetReadWrite(char const* FileName)
{
    std::error_code ec;
    fs::permissions(gos_fspath(FileName), fs::perms::owner_read | fs::perms::owner_write,
                    fs::perm_options::add, ec);
}

DWORD __stdcall gos_FileSize(char const* FileName)
{
	int fd = _open(gos_fspath(FileName).string().c_str(), O_RDONLY);
    if(fd == -1) {
        STOP(("gos_FileSize failed"));
        return 0;
    }

    struct stat buf;
    fstat(fd, &buf);
    _close(fd);
    
    return buf.st_size;
}
__int64 __stdcall gos_FileTimeStamp(char const* FileName)
{
    return 0;
}
// HGOSFILE = gosFileStream*
void __stdcall gos_OpenFile(gosFileStream** out_fstream, char const* path, gosEnum_FileWriteStatus fwstatus)
{
    *out_fstream = new gosFileStream(path, fwstatus);
}

DWORD __stdcall gos_ReadFile(HGOSFILE hfile, void* buf, DWORD size)
{
    gosFileStream* fstream = hfile;
    return fstream->Read(buf, size);
}

DWORD __stdcall gos_WriteFile(HGOSFILE hfile, void const* buf, DWORD size)
{
    gosFileStream* fstream = hfile;
    return fstream->Write(buf, size);
}

void __stdcall gos_CloseFile(gosFileStream* hfile)
{
    gosFileStream* fstream = hfile;
    delete fstream;
}
////////////////////////////////////////////////////////////////////////////////
bool __stdcall gos_DoesFileExist(char const* FileName)
{
    if (Environment.HookDoesFileExist)
        return Environment.HookDoesFileExist(FileName);
    std::error_code ec;
    return fs::exists(gos_fspath(FileName), ec);
}
bool __stdcall gos_CreateDirectory(char const* FileName)
{
    std::error_code ec;
    fs::path p = gos_fspath(FileName);
    fs::create_directories(p, ec);
    return fs::is_directory(p, ec);
}
bool __stdcall gos_DeleteDirectory(char const* DirectoryName)
{
    std::error_code ec;
    fs::path p = gos_fspath(DirectoryName);
    return fs::is_directory(p, ec) && fs::remove(p, ec);
}
bool __stdcall gos_RenameFile(char const* FileNameFrom, char const* FileNameTo)
{
    std::error_code ec;
    fs::rename(gos_fspath(FileNameFrom), gos_fspath(FileNameTo), ec);
    return !ec;
}
bool __stdcall gos_DeleteFile(char const* FileName)
{
    std::error_code ec;
    fs::path p = gos_fspath(FileName);
    return fs::is_regular_file(p, ec) && fs::remove(p, ec);
}

// One search at a time for files and one for directories, as in GameOS. The
// pattern is "<dir>\\<wildcard>"; only the name of each match comes back.
namespace {
struct gosFindState {
    std::vector<std::string> names;
    size_t next = 0;
    std::string current;
};
gosFindState g_findFiles, g_findDirs;

char* gos_FindNext(gosFindState& st)
{
    if (st.next >= st.names.size())
        return NULL;
    st.current = st.names[st.next++];
    return &st.current[0];
}

char* gos_FindStart(gosFindState& st, char const* pattern, bool directories)
{
    st = gosFindState();
    std::string pat = pattern ? pattern : "";
    for (char& c : pat)
        if (c == '\\')
            c = '/';
    std::string dir, wild = pat;
    size_t slash = pat.rfind('/');
    if (slash != std::string::npos) {
        dir = pat.substr(0, slash);
        wild = pat.substr(slash + 1);
        if (dir.empty())
            dir = "/";
    }
    if (wild.empty())
        wild = "*";
    std::error_code ec;
    fs::directory_iterator it(dir.empty() ? fs::path(".") : fs::path(dir), ec), end;
    for (; !ec && it != end; it.increment(ec)) {
        std::error_code tec;
        bool is_dir = it->is_directory(tec);
        if (is_dir != directories)
            continue;
        std::string name = it->path().filename().string();
        if (gos_WildcardMatch(wild.c_str(), name.c_str()))
            st.names.push_back(name);
    }
    std::sort(st.names.begin(), st.names.end());
    return gos_FindNext(st);
}
} // namespace

// Windows wildcard rules, without case: '*' any run, '?' one character, and
// "*.*" also matches names with no dot.
bool gos_WildcardMatch(char const* pattern, char const* name)
{
    if (0 == strcmp(pattern, "*.*"))
        return true;
    char const* star = NULL;
    char const* resume = NULL;
    while (*name) {
        if (*pattern == '*') {
            star = pattern++;
            resume = name;
        } else if (*pattern == '?' ||
                   tolower((unsigned char)*pattern) == tolower((unsigned char)*name)) {
            ++pattern;
            ++name;
        } else if (star) {
            pattern = star + 1;
            name = ++resume;
        } else {
            return false;
        }
    }
    while (*pattern == '*')
        ++pattern;
    return *pattern == 0;
}

char* __stdcall gos_FindDirectories(char const* DirectoryName)
{
    return gos_FindStart(g_findDirs, DirectoryName, true);
}
void __stdcall gos_FindDirectoriesClose()
{
    g_findDirs = gosFindState();
}
char* __stdcall gos_FindDirectoriesNext()
{
    return gos_FindNext(g_findDirs);
}
char* __stdcall gos_FindFiles(char const* PathFileName)
{
    return gos_FindStart(g_findFiles, PathFileName, false);
}
void __stdcall gos_FindFilesClose()
{
    g_findFiles = gosFindState();
}
char* __stdcall gos_FindFilesNext()
{
    return gos_FindNext(g_findFiles);
}

void __stdcall gos_GetCurrentPath(char* Buffer, int buf_len)
{
    gosASSERT(Buffer);
    if(getcwd(Buffer, buf_len) == NULL) {
        int last_error = errno;
        STOP(("Current path is longer than buffer provided for it, getwd: %s\n", strerror(last_error)));
    }
}

// The whole file in one gos_Malloc block the caller releases with gos_Free.
// A hook, when set, gets the call; a gos_GetFile from inside the hook reads
// the disk.
void __stdcall gos_GetFile(char const* FileName, BYTE** MemoryImage, SIZE_T* Size)
{
    static bool in_hook = false;
    if (Environment.HookGetFile && !in_hook) {
        in_hook = true;
        DWORD size = 0;
        Environment.HookGetFile(FileName, MemoryImage, &size);
        in_hook = false;
        *Size = size;
        return;
    }
    FILE* f = fopen(gos_fspath(FileName).string().c_str(), "rb");
    if (!f)
        STOP(("gos_GetFile: cannot open %s : %s", FileName, strerror(errno)));
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (len < 0)
        len = 0;
    BYTE* buf = (BYTE*)gos_Malloc(len + 1);
    size_t got = fread(buf, 1, len, f);
    fclose(f);
    buf[got] = 0;
    *MemoryImage = buf;
    *Size = got;
}

// sebi
bool __stdcall gos_FileExists(char const* FileName)
{
    if(0 == access(FileName, F_OK))
        return true;
    return false;
}

////////////////////////////////////////////////////////////////////////////////
