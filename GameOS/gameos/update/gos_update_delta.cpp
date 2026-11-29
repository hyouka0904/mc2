// Block updates of a single big file (the Linux AppImage).
//
// The release carries <AppImage>.blockmap (scripts/blockmap.py): the size of
// the new file and, per 64 KiB block, a rolling checksum and a SHA-256
// prefix. The game slides over the AppImage it runs from, finds every block
// it already has at any offset (rsync's idea: the weak checksum rolls one
// byte at a time, SHA-256 confirms), and downloads only the other blocks
// with HTTP range requests. The new file is put together next to the old
// one and checked against SHA256SUMS.txt like a full download.

#include "gos_update.h"

#include <cstdio>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace gos_update {

namespace {

const char kMagic[] = "MC2BLOCKMAP1\n";
const size_t kMagicLen = sizeof(kMagic) - 1;

uint32_t rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

std::string hexBytes(const unsigned char* p, size_t n)
{
    static const char* digits = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) {
        s += digits[p[i] >> 4];
        s += digits[p[i] & 15];
    }
    return s;
}

int64_t blockLength(const BlockMap& map, size_t i)
{
    const int64_t start = (int64_t)i * map.blockSize;
    const int64_t left = map.size - start;
    return left < (int64_t)map.blockSize ? left : (int64_t)map.blockSize;
}

// Reads a file through a buffer that the search slides along.
struct Window {
    FILE* f = nullptr;
    std::vector<unsigned char> buf;
    int64_t base = 0;  // file offset of buf[0]
    size_t len = 0;    // valid bytes in buf
    int64_t fileSize = 0;

    // Makes [pos, pos + n) available; false at the end of the file.
    bool need(int64_t pos, size_t n)
    {
        if (pos >= base && pos + (int64_t)n <= base + (int64_t)len)
            return true;
        if (pos + (int64_t)n > fileSize)
            return false;
        // keep from pos on, read more after it
        size_t keep = 0;
        if (pos >= base && pos < base + (int64_t)len) {
            keep = (size_t)(base + (int64_t)len - pos);
            memmove(buf.data(), buf.data() + (pos - base), keep);
        } else if (fseek(f, (long)pos, SEEK_SET) != 0) {
            return false;
        }
        base = pos;
        len = keep;
        if (keep && fseek(f, (long)(base + (int64_t)len), SEEK_SET) != 0)
            return false;
        len += fread(buf.data() + len, 1, buf.size() - len, f);
        return pos + (int64_t)n <= base + (int64_t)len;
    }
    const unsigned char* at(int64_t pos) const { return buf.data() + (pos - base); }
};

} // namespace

uint32_t blockWeak(const void* data, size_t n)
{
    const unsigned char* p = (const unsigned char*)data;
    uint32_t a = 0, b = 0;
    for (size_t i = 0; i < n; ++i) {
        a += p[i];
        b += (uint32_t)(n - i) * p[i];
    }
    return (a & 0xFFFF) | (b & 0xFFFF) << 16;
}

bool parseBlockMap(const std::string& data, BlockMap* out)
{
    const unsigned char* p = (const unsigned char*)data.data();
    if (data.size() < kMagicLen + 16 || memcmp(p, kMagic, kMagicLen) != 0)
        return false;
    p += kMagicLen;
    BlockMap m;
    m.size = (int64_t)((uint64_t)rd32(p) | (uint64_t)rd32(p + 4) << 32);
    m.blockSize = rd32(p + 8);
    const uint32_t count = rd32(p + 12);
    p += 16;
    if (m.blockSize < 1024 || m.blockSize > (1u << 24) || m.size < 0 ||
        (int64_t)count != (m.size + m.blockSize - 1) / m.blockSize ||
        data.size() != kMagicLen + 16 + (size_t)count * 20)
        return false;
    m.weak.resize(count);
    m.strong.resize(count);
    for (uint32_t i = 0; i < count; ++i, p += 20) {
        m.weak[i] = rd32(p);
        m.strong[i] = hexBytes(p + 4, 16);
    }
    *out = std::move(m);
    return true;
}

bool findBlocks(const std::string& oldPath, const BlockMap& map, std::vector<int64_t>* where,
                const std::atomic<bool>* cancel)
{
    where->assign(map.weak.size(), -1);
    FILE* f = fopen(oldPath.c_str(), "rb");
    if (!f)
        return false;
    Window w;
    w.f = f;
    fseek(f, 0, SEEK_END);
    w.fileSize = ftell(f);
    fseek(f, 0, SEEK_SET);
    const size_t bs = map.blockSize;
    w.buf.resize(bs * 64);

    // Full blocks by weak checksum; the shorter last block is compared at
    // the end of the old file only.
    std::unordered_map<uint32_t, std::vector<size_t>> want;
    size_t remaining = 0;
    for (size_t i = 0; i < map.weak.size(); ++i)
        if (blockLength(map, i) == (int64_t)bs) {
            want[map.weak[i]].push_back(i);
            ++remaining;
        }
    const size_t last = map.weak.size() - 1;
    if (!map.weak.empty() && blockLength(map, last) < (int64_t)bs) {
        const int64_t n = blockLength(map, last);
        if (w.fileSize >= n && w.need(w.fileSize - n, (size_t)n) &&
            sha256Hex(w.at(w.fileSize - n), (size_t)n).compare(0, 32, map.strong[last]) == 0)
            (*where)[last] = w.fileSize - n;
    }

    int64_t pos = 0;
    uint32_t a = 0, b = 0;
    bool fresh = true;
    int64_t steps = 0;
    while (remaining && w.need(pos, bs)) {
        if (fresh) {
            const unsigned char* p = w.at(pos);
            a = b = 0;
            for (size_t i = 0; i < bs; ++i) {
                a += p[i];
                b += (uint32_t)(bs - i) * p[i];
            }
            fresh = false;
        }
        bool matched = false;
        auto it = want.find((a & 0xFFFF) | (b & 0xFFFF) << 16);
        if (it != want.end()) {
            const std::string h = sha256Hex(w.at(pos), bs).substr(0, 32);
            std::vector<size_t>& cand = it->second;
            for (size_t k = 0; k < cand.size();) {
                if (map.strong[cand[k]] == h) {
                    (*where)[cand[k]] = pos;
                    cand.erase(cand.begin() + (long)k);
                    --remaining;
                    matched = true;
                } else {
                    ++k;
                }
            }
            if (cand.empty())
                want.erase(it);
        }
        if (matched) {
            pos += (int64_t)bs; // like rsync: go on after the block
            fresh = true;
            continue;
        }
        if (!w.need(pos, bs + 1))
            break;
        const uint32_t out = w.at(pos)[0], in = w.at(pos)[bs];
        a = a - out + in;
        b = b - (uint32_t)bs * out + a;
        ++pos;
        if (++steps % (1 << 22) == 0 && cancel && *cancel)
            break;
    }
    fclose(f);
    return !(cancel && *cancel);
}

int64_t blockBytesToFetch(const BlockMap& map, const std::vector<int64_t>& where)
{
    int64_t bytes = 0;
    for (size_t i = 0; i < where.size(); ++i)
        if (where[i] < 0)
            bytes += blockLength(map, i);
    return bytes;
}

bool buildFromBlocks(const std::string& oldPath, const BlockMap& map, const std::vector<int64_t>& where,
                     const std::string& url, const std::string& outPath, std::atomic<int64_t>* received,
                     const std::atomic<bool>* cancel, std::string* error)
{
    FILE* in = fopen(oldPath.c_str(), "rb");
    FILE* out = fopen(outPath.c_str(), "wb");
    auto finish = [&](bool ok, const std::string& why) {
        if (in) fclose(in);
        if (out && fclose(out) != 0 && ok) {
            ok = false;
            if (error) *error = "disk full?";
        }
        if (!ok) {
            remove(outPath.c_str());
            if (error && !why.empty()) *error = why;
        }
        return ok;
    };
    if (!in || !out)
        return finish(false, !in ? "cannot read " + oldPath : "cannot write " + outPath);
    if (received)
        *received = 0;
    const size_t count = where.size();
    std::vector<unsigned char> buf(map.blockSize);
    // Ranges of missing blocks; gaps of up to 4 present blocks are fetched
    // too, which saves requests.
    const size_t kGap = 4, kMaxRun = (16u << 20) / map.blockSize;
    size_t i = 0;
    while (i < count) {
        if (cancel && *cancel)
            return finish(false, "cancelled");
        if (where[i] >= 0) {
            const int64_t n = blockLength(map, i);
            if (fseek(in, (long)where[i], SEEK_SET) != 0 || fread(buf.data(), 1, (size_t)n, in) != (size_t)n)
                return finish(false, "cannot read " + oldPath);
            if (fwrite(buf.data(), 1, (size_t)n, out) != (size_t)n)
                return finish(false, "disk full?");
            ++i;
            continue;
        }
        size_t j = i + 1; // [i, j) is fetched
        while (j < count && j - i < kMaxRun) {
            if (where[j] < 0) {
                ++j;
                continue;
            }
            size_t k = j;
            while (k < count && where[k] >= 0 && k - j < kGap)
                ++k;
            if (k < count && where[k] < 0 && k - j < kGap)
                j = k;
            else
                break;
        }
        const int64_t from = (int64_t)i * map.blockSize;
        const int64_t to = (int64_t)(j - 1) * map.blockSize + blockLength(map, j - 1) - 1;
        std::string body, err;
        if (!httpGetRange(url, from, to, &body, cancel, &err))
            return finish(false, "blocks " + std::to_string(i) + "-" + std::to_string(j - 1) + ": " + err);
        for (size_t k = i; k < j; ++k) {
            const size_t off = (k - i) * map.blockSize;
            const int64_t n = blockLength(map, k);
            if (sha256Hex(body.data() + off, (size_t)n).compare(0, 32, map.strong[k]) != 0)
                return finish(false, "block " + std::to_string(k) + " does not match the map");
        }
        if (fwrite(body.data(), 1, body.size(), out) != body.size())
            return finish(false, "disk full?");
        if (received)
            *received += (int64_t)body.size();
        i = j;
    }
    return finish(true, "");
}

} // namespace gos_update
