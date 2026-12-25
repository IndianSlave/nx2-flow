// SPDX-License-Identifier: GPL-2.0-or-later

// Fixes for a game run in another title's place (hostfix.h). The game's main is read as the loader reads a module (an NSO: its
// three parts, each LZ4 or as it is), its imports found by name in its dynamic symbols, the stub its code calls each through
// (adrp x16 / ldr x17, [x16, #slot]: the PLT, by the GOT slot of the import's JUMP_SLOT relocation) and the calls to that stub.

#include "hostfix.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

#include "lz4b.h"

namespace Flow {
namespace {

using Bytes = std::vector<unsigned char>;

std::uint32_t Rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<std::uint32_t>(p[3]) << 24; }
std::uint64_t Rd64(const unsigned char* p) { return Rd32(p) | static_cast<std::uint64_t>(Rd32(p + 4)) << 32; }

struct Module {
    Bytes image;
    std::uint64_t mem[3]{}, size[3]{};
    std::uint32_t dynstr{}, dynstr_size{}, dynsym{}, dynsym_size{};  // (offsets in the image)
    unsigned char build_id[32]{};
};

bool Unpack(const Bytes& nso, Module& m, std::string& why) {
    if (nso.size() < 0x100 || std::memcmp(nso.data(), "NSO0", 4) != 0) {
        why = "exefs/main is not an NSO";
        return false;
    }
    const std::uint32_t flags = Rd32(&nso[0x0C]);
    for (int s = 0; s < 3; ++s) {
        m.mem[s] = Rd32(&nso[0x10 + s * 0x10 + 4]);
        m.size[s] = Rd32(&nso[0x10 + s * 0x10 + 8]);
    }
    const std::uint64_t image_size = m.mem[2] + m.size[2];
    if (m.mem[0] || m.mem[1] < m.size[0] || m.mem[2] < m.mem[1] + m.size[1] || image_size > (512u << 20)) {
        why = "exefs/main's parts aren't where a module's are";
        return false;
    }
    m.image.assign(image_size, 0);
    for (int s = 0; s < 3; ++s) {
        const std::uint64_t off = Rd32(&nso[0x10 + s * 0x10]), packed = Rd32(&nso[0x60 + s * 4]);
        if (!(flags >> s & 1)) {
            if (off + m.size[s] > nso.size()) return why = "exefs/main is cut short", false;
            std::memcpy(&m.image[m.mem[s]], &nso[off], m.size[s]);
        } else if (off + packed > nso.size() ||
                   nx2_lz4_decompress_safe(&nso[off], packed, &m.image[m.mem[s]], m.size[s]) != 0) {
            why = "exefs/main can't be unpacked (a compression this doesn't read, or a damaged file)";
            return false;
        }
    }
    std::memcpy(m.build_id, &nso[0x40], 32);
    m.dynstr = static_cast<std::uint32_t>(m.mem[1]) + Rd32(&nso[0x90]);
    m.dynstr_size = Rd32(&nso[0x94]);
    m.dynsym = static_cast<std::uint32_t>(m.mem[1]) + Rd32(&nso[0x98]);
    m.dynsym_size = Rd32(&nso[0x9C]);
    if (static_cast<std::uint64_t>(m.dynstr) + m.dynstr_size > image_size || static_cast<std::uint64_t>(m.dynsym) + m.dynsym_size > image_size) {
        why = "exefs/main's symbols aren't inside it";
        return false;
    }
    return true;
}

// The GOT slots of main's imports whose names are `name` (or begin with it).
std::vector<std::uint64_t> ImportSlots(const Module& m, const char* name, bool prefix) {
    std::vector<std::uint32_t> syms;
    const std::size_t n = std::strlen(name);
    for (std::uint32_t i = 0; (i + 1) * 24 <= m.dynsym_size; ++i) {
        const unsigned char* e = &m.image[m.dynsym + i * 24];
        const std::uint32_t at = Rd32(e);
        const std::uint16_t shndx = static_cast<std::uint16_t>(e[6] | e[7] << 8);
        if (shndx != 0 || at >= m.dynstr_size) continue;  // (defined here: not an import)
        const char* s = reinterpret_cast<const char*>(&m.image[m.dynstr + at]);
        const std::size_t room = m.dynstr_size - at;
        if (prefix ? std::strncmp(s, name, std::min(n, room)) == 0 && room > n : std::strncmp(s, name, room) == 0 && strnlen(s, room) == n)
            syms.push_back(i);
    }
    std::vector<std::uint64_t> slots;
    if (syms.empty()) return slots;
    const std::uint64_t mod0 = Rd32(&m.image[4]);
    if (mod0 + 8 > m.image.size() || std::memcmp(&m.image[mod0], "MOD0", 4) != 0) return slots;
    const std::uint64_t dyn = mod0 + static_cast<std::int32_t>(Rd32(&m.image[mod0 + 4]));
    std::uint64_t jmprel = 0, jmprel_size = 0, rela = 0, rela_size = 0;
    for (std::uint64_t d = dyn; d + 16 <= m.image.size() && Rd64(&m.image[d]); d += 16) {
        const std::uint64_t tag = Rd64(&m.image[d]), v = Rd64(&m.image[d + 8]);
        if (tag == 23) jmprel = v;
        else if (tag == 2) jmprel_size = v;
        else if (tag == 7) rela = v;
        else if (tag == 8) rela_size = v;
    }
    for (const auto& [table, size] : {std::pair{jmprel, jmprel_size}, std::pair{rela, rela_size}}) {
        for (std::uint64_t i = 0; table && i + 24 <= size && table + i + 24 <= m.image.size(); i += 24) {
            const std::uint64_t info = Rd64(&m.image[table + i + 8]);
            const std::uint32_t type = static_cast<std::uint32_t>(info), sym = static_cast<std::uint32_t>(info >> 32);
            if ((type == 1026 || type == 1025) && std::find(syms.begin(), syms.end(), sym) != syms.end())
                slots.push_back(Rd64(&m.image[table + i]));
        }
    }
    return slots;
}

// The stubs of main's code that jump through those slots: adrp x16, <page>; ldr x17, [x16, #<offset>].
std::vector<std::uint64_t> Stubs(const Module& m, const std::vector<std::uint64_t>& slots) {
    std::vector<std::uint64_t> out;
    for (std::uint64_t at = 0; at + 8 <= m.size[0]; at += 4) {
        const std::uint32_t a = Rd32(&m.image[at]), l = Rd32(&m.image[at + 4]);
        if ((a & 0x9F00001Fu) != 0x90000010u || (l & 0xFFC003FFu) != 0xF9400211u) continue;
        std::int64_t page = static_cast<std::int64_t>(((a >> 5) & 0x7FFFF) << 2 | ((a >> 29) & 3));
        if (page & (1 << 20)) page -= 1 << 21;
        const std::uint64_t slot = static_cast<std::uint64_t>((static_cast<std::int64_t>(at) & ~0xFFFll) + page * 4096) + ((l >> 10) & 0xFFF) * 8;
        if (std::find(slots.begin(), slots.end(), slot) != slots.end()) out.push_back(at);
    }
    return out;
}

struct Call {
    std::uint64_t at;
    bool link;  // (bl: a call; b: a tail call)
};
std::vector<Call> CallsTo(const Module& m, const std::vector<std::uint64_t>& stubs) {
    std::vector<Call> out;
    for (std::uint64_t at = 0; at + 4 <= m.size[0]; at += 4) {
        const std::uint32_t w = Rd32(&m.image[at]);
        if ((w & 0x7C000000u) != 0x14000000u) continue;  // (b and bl)
        std::int64_t off = static_cast<std::int64_t>(w & 0x03FFFFFFu);
        if (off & (1 << 25)) off -= 1 << 26;
        const std::uint64_t to = static_cast<std::uint64_t>(static_cast<std::int64_t>(at) + off * 4);
        if (std::find(stubs.begin(), stubs.end(), to) != stubs.end()) out.push_back({at, (w >> 31) != 0});
    }
    return out;
}

// Where x0 points before a call, when the code before it makes it with adrp xN / add x0, xN, #imm.
std::uint64_t X0Before(const Module& m, std::uint64_t at) {
    for (std::uint64_t k = 1; k <= 16 && k * 4 <= at; ++k) {
        const std::uint32_t add = Rd32(&m.image[at - 4 * k]);
        if ((add & 0xFFC0001Fu) != 0x91000000u) continue;
        const std::uint32_t reg = (add >> 5) & 31;
        for (std::uint64_t j = k + 1; j <= k + 8 && j * 4 <= at; ++j) {
            const std::uint32_t w = Rd32(&m.image[at - 4 * j]);
            if ((w & 0x9F00001Fu) != (0x90000000u | reg)) continue;
            std::int64_t page = static_cast<std::int64_t>(((w >> 5) & 0x7FFFF) << 2 | ((w >> 29) & 3));
            if (page & (1 << 20)) page -= 1 << 21;
            return static_cast<std::uint64_t>((static_cast<std::int64_t>(at - 4 * j) & ~0xFFFll) + page * 4096) + ((add >> 10) & 0xFFF);
        }
        return 0;
    }
    return 0;
}

struct Change {
    std::uint64_t at;  // (in the image)
    Bytes bytes;
};
void Word(std::vector<Change>& to, std::uint64_t at, std::uint32_t w) {
    to.push_back({at, {static_cast<unsigned char>(w), static_cast<unsigned char>(w >> 8), static_cast<unsigned char>(w >> 16),
                       static_cast<unsigned char>(w >> 24)}});
}

Bytes Ips(const std::vector<Change>& changes) {
    bool wide = false;
    for (const Change& c : changes) wide = wide || c.at + 0x100 > 0xFFFFFF || c.at + 0x100 == 0x454F46;
    Bytes out;
    const char* head = wide ? "IPS32" : "PATCH";
    out.insert(out.end(), head, head + 5);
    for (const Change& c : changes) {
        const std::uint64_t o = c.at + 0x100;  // (an NSO's patches count from its header's start, 0x100 before its image)
        for (int k = wide ? 3 : 2; k >= 0; --k) out.push_back(static_cast<unsigned char>(o >> (8 * k)));
        out.push_back(static_cast<unsigned char>(c.bytes.size() >> 8));
        out.push_back(static_cast<unsigned char>(c.bytes.size()));
        out.insert(out.end(), c.bytes.begin(), c.bytes.end());
    }
    const char* tail = wide ? "EEOF" : "EOF";
    out.insert(out.end(), tail, tail + std::strlen(tail));
    return out;
}

} // namespace

Bytes HostFixIps(const Bytes& nso, std::string& build_id, HostFixes& out) {
    Module m;
    if (!Unpack(nso, m, out.why)) return {};
    char hex[65];
    for (int k = 0; k < 32; ++k) std::snprintf(hex + 2 * k, 3, "%02x", m.build_id[k]);
    build_id = hex;
    std::vector<Change> changes;
    // Play statistics: each call answers 0 (none played). A tail call is left (it would need a place that answers 0).
    {
        const auto calls = CallsTo(m, Stubs(m, ImportSlots(m, "_ZN2nn3pdm30QueryApplicationPlayStatistics", true)));
        int made = 0;
        for (const Call& c : calls) {
            if (!c.link) continue;
            Word(changes, c.at, 0x52800000u);  // mov w0, #0
            ++made;
        }
        if (made) out.made.push_back("play statistics: " + std::to_string(made) + " calls answer none played");
    }
    // Temporary storage: one call, its name "savt": the mount answers success, and its files go in the save ("save").
    {
        const auto calls = CallsTo(m, Stubs(m, ImportSlots(m, "_ZN2nn2fs21MountTemporaryStorageEPKc", false)));
        static const unsigned char kSave[] = {'s', 'a', 'v', 'e', 0};
        const bool has_save = std::search(m.image.begin() + m.mem[1], m.image.begin() + m.mem[1] + m.size[1], kSave, kSave + 5) !=
                              m.image.begin() + m.mem[1] + m.size[1];
        if (calls.size() == 1 && calls[0].link && has_save) {
            const std::uint64_t name = X0Before(m, calls[0].at);
            if (name >= m.mem[1] && name + 5 <= m.mem[1] + m.size[1] && std::memcmp(&m.image[name], "savt", 5) == 0) {
                Word(changes, calls[0].at, 0x52800000u);  // mov w0, #0
                changes.push_back({name + 3, {'e'}});     // "savt" -> "save"
                out.made.push_back("temporary storage: mounted as its save");
            }
        }
    }
    if (changes.empty()) return {};
    std::sort(changes.begin(), changes.end(), [](const Change& a, const Change& b) { return a.at < b.at; });
    return Ips(changes);
}

std::string HostFixCalls(const Bytes& nso, const char* name) {
    Module m;
    std::string why;
    if (!Unpack(nso, m, why)) return why;
    const auto stubs = Stubs(m, ImportSlots(m, name, false));
    return std::to_string(CallsTo(m, stubs).size()) + " " + std::to_string(stubs.size());
}

HostFixes MakeHostFixes(const std::string& game_dir, const std::string& data_dir) {
    HostFixes out;
    Bytes nso;
    if (std::FILE* f = std::fopen((game_dir + "/exefs/main").c_str(), "rb")) {
        unsigned char buf[1 << 16];
        std::size_t n;
        while ((n = std::fread(buf, 1, sizeof buf, f)) > 0 && nso.size() < (256u << 20)) nso.insert(nso.end(), buf, buf + n);
        std::fclose(f);
    } else {
        out.why = "no exefs/main in the game's folder";
        return out;
    }
    std::string build_id;
    const Bytes ips = HostFixIps(nso, build_id, out);
    const std::string dir = data_dir + "/exefs_patches/nx2-host-fixes";
    if (build_id.empty()) return out;
    const std::string path = dir + "/" + build_id + ".ips";
    if (ips.empty()) {
        std::remove(path.c_str());  // (none needed now: one made before for this build goes)
        return out;
    }
    struct stat st {};
    if (stat((path + ".off").c_str(), &st) == 0) {  // (turned off in the game's options: kept off)
        out.made.clear();
        return out;
    }
    mkdir((data_dir + "/exefs_patches").c_str(), 0777);
    mkdir(dir.c_str(), 0777);
    std::FILE* f = std::fopen(path.c_str(), "wb");
    bool ok = f && std::fwrite(ips.data(), 1, ips.size(), f) == ips.size();
    if (f && std::fclose(f) != 0) ok = false;
    if (!ok) {
        std::remove(path.c_str());
        out.why = "could not write " + path;
        out.made.clear();
    }
    if (std::FILE* g = std::fopen((dir + "/group.txt").c_str(), "wb")) {  // (no kind: never turned off by another folder's)
        std::fputs("none\n", g);
        std::fclose(g);
    }
    return out;
}

} // namespace Flow
