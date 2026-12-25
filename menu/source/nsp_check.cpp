// SPDX-License-Identifier: GPL-2.0-or-later

// An NSP or an XCI checked: its NCAs' sums against their names (nsp_check.h).

#include "nsp_check.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>

namespace NspCheck {
namespace {

// ---- SHA-256 (FIPS 180-4), small and the same on the console and on a computer
struct Sha256 {
    std::uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    unsigned char block[64];
    std::size_t used = 0;
    std::uint64_t length = 0;
    static std::uint32_t Ror(std::uint32_t x, int n) { return x >> n | x << (32 - n); }
    void Compress(const unsigned char* p) {
        static const std::uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01,
            0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc,
            0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147,
            0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08,
            0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208,
            0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        std::uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = static_cast<std::uint32_t>(p[4 * i]) << 24 | p[4 * i + 1] << 16 | p[4 * i + 2] << 8 | p[4 * i + 3];
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = Ror(w[i - 15], 7) ^ Ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = Ror(w[i - 2], 17) ^ Ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        std::uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t t1 = hh + (Ror(e, 6) ^ Ror(e, 11) ^ Ror(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const std::uint32_t t2 = (Ror(a, 2) ^ Ror(a, 13) ^ Ror(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g, g = f, f = e, e = d + t1, d = c, c = b, b = a, a = t1 + t2;
        }
        h[0] += a, h[1] += b, h[2] += c, h[3] += d, h[4] += e, h[5] += f, h[6] += g, h[7] += hh;
    }
    void Add(const unsigned char* p, std::size_t n) {
        length += n;
        if (used) {
            const std::size_t take = std::min(n, 64 - used);
            std::memcpy(block + used, p, take);
            used += take, p += take, n -= take;
            if (used == 64) {
                Compress(block);
                used = 0;
            }
        }
        for (; n >= 64; p += 64, n -= 64) {
            Compress(p);
        }
        std::memcpy(block, p, n);
        used += n;
    }
    void End(unsigned char out[32]) {
        const std::uint64_t bits = length * 8;
        const unsigned char one = 0x80, zero = 0;
        Add(&one, 1);
        while (used != 56) {
            Add(&zero, 1);
        }
        unsigned char len[8];
        for (int i = 0; i < 8; ++i) {
            len[i] = static_cast<unsigned char>(bits >> (56 - 8 * i));
        }
        Add(len, 8);
        for (int i = 0; i < 8; ++i) {
            for (int j = 0; j < 4; ++j) {
                out[4 * i + j] = static_cast<unsigned char>(h[i] >> (24 - 8 * j));
            }
        }
    }
};

std::uint32_t Rd32(const unsigned char* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<std::uint32_t>(p[3]) << 24; }
std::uint64_t Rd64(const unsigned char* p) { return Rd32(p) | static_cast<std::uint64_t>(Rd32(p + 4)) << 32; }

struct Entry {
    std::string name;
    std::uint64_t offset, size;  // (from the file's start)
};

// A PFS0 (an NSP) or an HFS0 (a game card's partitions) at `base`: its files, by name.
bool Partition(Nup::Reader& r, std::uint64_t base, bool hfs, std::vector<Entry>& out) {
    unsigned char head[16];
    if (!r.ReadAt(base, head, 16) || std::memcmp(head, hfs ? "HFS0" : "PFS0", 4) != 0) {
        return false;
    }
    const std::uint32_t n = Rd32(head + 4), strings = Rd32(head + 8), each = hfs ? 0x40 : 24;
    if (n > 4096 || strings > (1u << 20)) {
        return false;
    }
    std::vector<unsigned char> table(static_cast<std::size_t>(n) * each + strings);
    if (!r.ReadAt(base + 16, table.data(), table.size())) {
        return false;
    }
    const std::uint64_t data = base + 16 + table.size();
    for (std::uint32_t k = 0; k < n; ++k) {
        const unsigned char* e = &table[k * each];
        const std::uint32_t at = Rd32(e + 16);
        if (at >= strings) {
            return false;
        }
        const char* s = reinterpret_cast<const char*>(&table[n * each + at]);
        out.push_back({std::string(s, strnlen(s, strings - at)), data + Rd64(e), Rd64(e + 8)});
    }
    return true;
}

std::string Lower(std::string s) {
    for (char& ch : s) {
        ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
    }
    return s;
}

bool EndsWith(const std::string& s, const char* end) {
    const std::size_t n = std::strlen(end);
    return s.size() >= n && s.compare(s.size() - n, n, end) == 0;
}

std::mutex g_mutex;
State g_state;
std::thread g_thread;

void Set(const State& s) {
    std::lock_guard lock{g_mutex};
    g_state = s;
}

} // namespace

State Run(std::vector<Nup::Part> parts, bool card_dump) {
    State s;
    s.running = true;
    std::uint64_t total = 0;
    for (const Nup::Part& p : parts) {
        total += p.size;
    }
    Nup::Reader r{parts};
    std::vector<Entry> files;
    if (card_dump) {
        // (an XCI: its root HFS0 where its header says, and the NCAs of every partition in it: normal, logo, update, secure)
        unsigned char head[0x200];
        std::vector<Entry> root;
        if (!r.ReadAt(0, head, sizeof head) || std::memcmp(head + 0x100, "HEAD", 4) != 0 || !Partition(r, Rd64(head + 0x130), true, root)) {
            s.lines.push_back("It isn't a game card's dump (no XCI header, or no partitions where it says)");
        }
        for (const Entry& part : root) {
            std::vector<Entry> inside;
            if (Partition(r, part.offset, true, inside)) {
                for (Entry& e : inside) {
                    e.name = part.name + "/" + e.name;
                    files.push_back(e);
                }
            }
        }
    } else if (!Partition(r, 0, false, files)) {
        s.lines.push_back("It isn't an NSP (no PFS0 at its start)");
    }
    std::uint64_t need = 0;
    for (const Entry& e : files) {
        need += EndsWith(Lower(e.name), ".nca") ? e.size : 0;
        if (e.offset + e.size > total) {
            s.lines.push_back(e.name + ": it goes past the file's end (" + std::to_string(e.offset + e.size - total) +
                              " bytes missing): the file is cut short or a part is missing");
            ++s.bad;
        }
    }
    std::vector<unsigned char> buf(1 << 20);
    std::uint64_t done = 0;
    for (const Entry& e : files) {
        const std::string low = Lower(e.name);
        const std::string base = low.substr(low.rfind('/') + 1);
        if (EndsWith(low, ".ncz")) {
            ++s.skipped;
            continue;
        }
        if (!EndsWith(low, ".nca") || base.size() < 36 || e.offset + e.size > total) {
            continue;
        }
        s.current = e.name;
        Set(s);
        Sha256 sha;
        bool read = true;
        for (std::uint64_t at = 0; at < e.size;) {
            const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(buf.size(), e.size - at));
            if (!r.ReadAt(e.offset + at, buf.data(), n)) {
                read = false;
                break;
            }
            sha.Add(buf.data(), n);
            at += n, done += n;
            const int pc = need ? static_cast<int>(done * 100 / need) : 100;
            if (pc != s.percent) {
                s.percent = pc;
                Set(s);
            }
        }
        unsigned char sum[32];
        sha.End(sum);
        char hex[33];
        for (int k = 0; k < 16; ++k) {
            std::snprintf(hex + 2 * k, 3, "%02x", sum[k]);
        }
        ++s.checked;
        if (!read) {
            ++s.bad;
            s.lines.push_back(e.name + ": can't be read whole");
        } else if (base.compare(0, 32, hex) != 0) {
            ++s.bad;
            s.lines.push_back(e.name + ": damaged (its sum begins " + std::string(hex, 12) + ")");
        }
    }
    s.ok = s.bad == 0 && s.checked > 0;
    std::string head = s.checked == 0 ? "No NCA in it could be checked." :
                       s.bad == 0 ? "All " + std::to_string(s.checked) + " NCAs are as they were dumped." :
                       std::to_string(s.bad) + (s.bad == 1 ? " problem" : " problems") + " found, of " + std::to_string(s.checked) +
                           " NCAs read: copy the file again.";
    if (s.skipped) {
        head += " " + std::to_string(s.skipped) + " compressed (NCZ) not checked: their names are the NCAs' they were.";
    }
    s.lines.insert(s.lines.begin(), head);
    s.running = false, s.done = true, s.current.clear(), s.percent = 100;
    return s;
}

void Start(std::vector<Nup::Part> parts, bool card_dump) {
    {
        std::lock_guard lock{g_mutex};
        if (g_state.running) {
            return;
        }
        g_state = {};
        g_state.running = true;
    }
    if (g_thread.joinable()) {
        g_thread.join();
    }
    g_thread = std::thread{[parts = std::move(parts), card_dump] { Set(Run(parts, card_dump)); }};
}

State Look() {
    std::lock_guard lock{g_mutex};
    return g_state;
}

} // namespace NspCheck
