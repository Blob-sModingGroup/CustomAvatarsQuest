#include "convert.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <vector>

extern "C" {
#include "lzma/LzmaDec.h"
}

namespace ca {
namespace {

using Bytes = std::vector<uint8_t>;
constexpr uint32_t kAndroid = 13;
constexpr size_t kMaxSize = 700u * 1024 * 1024;

[[noreturn]] void fail(char const* message) { throw std::runtime_error(message); }

struct Reader {
    uint8_t const* data;
    size_t size, pos = 0;
    uint8_t const* take(size_t n) {
        if (n > size - pos) fail("fichier tronqué");
        auto p = data + pos;
        pos += n;
        return p;
    }
    uint64_t be(int n) {  // entier gros-boutiste
        auto p = take(n);
        uint64_t v = 0;
        for (int i = 0; i < n; i++) v = (v << 8) | p[i];
        return v;
    }
    std::string str() {
        std::string s;
        for (char c; (c = static_cast<char>(*take(1))) != 0;) s += c;
        return s;
    }
    void align16() {
        size_t aligned = (pos + 15) & ~size_t(15);
        take(aligned - pos);
    }
};

void put(Bytes& out, uint64_t value, int n) {
    for (int i = n - 1; i >= 0; i--) out.push_back(static_cast<uint8_t>(value >> (8 * i)));
}
void putStr(Bytes& out, std::string const& s) {
    out.insert(out.end(), s.begin(), s.end());
    out.push_back(0);
}

void lz4(uint8_t const* src, size_t n, Bytes& dst, size_t expected) {
    size_t i = 0, start = dst.size(), end = start + expected;
    auto byte = [&]() -> uint8_t {
        if (i >= n) fail("bloc LZ4 invalide");
        return src[i++];
    };
    auto length = [&](size_t base) {
        if (base == 15) {
            uint8_t b;
            do { b = byte(); base += b; } while (b == 255);
        }
        return base;
    };
    while (i < n) {
        uint8_t token = byte();
        size_t literals = length(token >> 4);
        if (literals > n - i || literals > end - dst.size()) fail("bloc LZ4 invalide");
        dst.insert(dst.end(), src + i, src + i + literals);
        i += literals;
        if (i >= n) break;
        size_t offset = byte();
        offset |= size_t(byte()) << 8;
        size_t match = length(token & 15) + 4;
        if (offset == 0 || offset > dst.size() - start || match > end - dst.size()) fail("bloc LZ4 invalide");
        for (size_t k = 0; k < match; k++) {
            uint8_t b = dst[dst.size() - offset];
            dst.push_back(b);
        }
    }
    if (dst.size() != end) fail("bloc LZ4 incomplet");
}

void* lzmaAlloc(ISzAllocPtr, size_t size) { return std::malloc(size); }
void lzmaFree(ISzAllocPtr, void* p) { std::free(p); }

void decompress(uint8_t const* src, size_t n, size_t expected, uint32_t method, Bytes& dst) {
    if (expected > kMaxSize || dst.size() > kMaxSize - expected) fail("avatar trop gros");
    if (method == 0) {
        if (n != expected) fail("bloc invalide");
        dst.insert(dst.end(), src, src + n);
    } else if (method == 1) {
        if (n < LZMA_PROPS_SIZE) fail("bloc LZMA invalide");
        size_t start = dst.size();
        dst.resize(start + expected);
        SizeT outLen = expected, inLen = n - LZMA_PROPS_SIZE;
        ELzmaStatus status;
        ISzAlloc alloc{lzmaAlloc, lzmaFree};
        if (LzmaDecode(dst.data() + start, &outLen, src + LZMA_PROPS_SIZE, &inLen, src, LZMA_PROPS_SIZE,
                       LZMA_FINISH_ANY, &status, &alloc) != SZ_OK || outLen != expected)
            fail("bloc LZMA invalide");
    } else if (method == 2 || method == 3) {
        lz4(src, n, dst, expected);
    } else {
        fail("compression inconnue");
    }
}

// Change la plateforme cible d'un fichier sérialisé. Renvoie true s'il a été modifié.
bool patchPlatform(uint8_t* data, size_t size) {
    Reader r{data, size};
    r.take(8);
    auto version = r.be(4);
    r.take(4);
    if (version < 9 || version > 100) fail("version d'avatar trop ancienne ou inconnue");
    bool big = *r.take(1) != 0;
    r.take(3);
    if (version >= 22) r.take(28);
    r.str();  // version de Unity
    size_t at = r.pos;
    auto p = r.take(4);
    uint32_t platform = big ? (uint32_t(p[0]) << 24 | p[1] << 16 | p[2] << 8 | p[3])
                            : (uint32_t(p[3]) << 24 | p[2] << 16 | p[1] << 8 | p[0]);
    if (platform == kAndroid) return false;
    for (int i = 0; i < 4; i++) data[at + i] = static_cast<uint8_t>(kAndroid >> (8 * (big ? 3 - i : i)));
    return true;
}

struct Node {
    uint64_t offset, size;
    uint32_t flags;
    std::string path;
};

}  // namespace

BundleResult convertBundle(std::string const& input, std::string const& output) {
    std::ifstream in(input, std::ios::binary | std::ios::ate);
    if (!in) fail("fichier illisible");
    auto length = static_cast<size_t>(in.tellg());
    if (length > kMaxSize) fail("avatar trop gros");
    Bytes file(length);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(file.data()), length);

    Reader r{file.data(), file.size()};
    if (r.str() != "UnityFS") fail("ce n'est pas un AssetBundle UnityFS");
    auto version = static_cast<uint32_t>(r.be(4));
    auto player = r.str(), engine = r.str();
    r.be(8);
    size_t infoPacked = r.be(4), infoSize = r.be(4);
    auto flags = static_cast<uint32_t>(r.be(4));
    if (version >= 7) {
        r.align16();
    } else if (engine.rfind("2019.4", 0) == 0) {
        size_t pad = ((r.pos + 15) & ~size_t(15)) - r.pos;
        bool zeros = pad <= r.size - r.pos;
        for (size_t i = 0; zeros && i < pad; i++) zeros = r.data[r.pos + i] == 0;
        if (zeros) r.take(pad);
    }

    Bytes info;
    if (flags & 0x80) {  // table des blocs à la fin du fichier
        if (infoPacked > file.size()) fail("fichier tronqué");
        decompress(file.data() + file.size() - infoPacked, infoPacked, infoSize, flags & 0x3f, info);
    } else {
        auto p = r.take(infoPacked);
        decompress(p, infoPacked, infoSize, flags & 0x3f, info);
    }
    if (flags & 0x200) r.align16();

    Reader table{info.data(), info.size()};
    table.take(16);
    auto blockCount = table.be(4);
    Bytes data;
    for (uint64_t i = 0; i < blockCount; i++) {
        size_t size = table.be(4), packed = table.be(4);
        auto blockFlags = static_cast<uint32_t>(table.be(2));
        decompress(r.take(packed), packed, size, blockFlags & 0x3f, data);
    }
    auto nodeCount = table.be(4);
    std::vector<Node> nodes;
    for (uint64_t i = 0; i < nodeCount; i++) {
        Node n;
        n.offset = table.be(8);
        n.size = table.be(8);
        n.flags = static_cast<uint32_t>(table.be(4));
        n.path = table.str();
        if (n.offset > data.size() || n.size > data.size() - n.offset) fail("table des fichiers invalide");
        nodes.push_back(std::move(n));
    }

    bool changed = false;
    for (auto const& n : nodes) {
        if (n.flags & 4) changed |= patchPlatform(data.data() + n.offset, n.size);
    }
    if (!changed) return BundleResult::AlreadyAndroid;

    // Réécriture sans compression
    Bytes newInfo(16, 0);
    put(newInfo, 1, 4);
    put(newInfo, data.size(), 4);
    put(newInfo, data.size(), 4);
    put(newInfo, 0, 2);
    put(newInfo, nodes.size(), 4);
    for (auto const& n : nodes) {
        put(newInfo, n.offset, 8);
        put(newInfo, n.size, 8);
        put(newInfo, n.flags, 4);
        putStr(newInfo, n.path);
    }

    Bytes head;
    putStr(head, "UnityFS");
    put(head, version, 4);
    putStr(head, player);
    putStr(head, engine);
    size_t sizeAt = head.size();
    put(head, 0, 8);
    put(head, newInfo.size(), 4);
    put(head, newInfo.size(), 4);
    put(head, 0x40, 4);
    if (version >= 7) head.resize((head.size() + 15) & ~size_t(15), 0);
    head.insert(head.end(), newInfo.begin(), newInfo.end());
    uint64_t total = head.size() + data.size();
    for (int i = 0; i < 8; i++) head[sizeAt + i] = static_cast<uint8_t>(total >> (8 * (7 - i)));

    std::ofstream out(output, std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<char const*>(head.data()), head.size());
    out.write(reinterpret_cast<char const*>(data.data()), data.size());
    out.close();
    if (!out) fail("écriture impossible (stockage plein ?)");
    return BundleResult::Converted;
}

}  // namespace ca
