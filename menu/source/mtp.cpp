// SPDX-License-Identifier: GPL-2.0-or-later

// The MTP responder (mtp.h): PTP's containers and datasets as ISO 15740 and the MTP 1.1 specification give them, written for
// nx2-flow. Only the C library's files: the same code runs on a computer (tools/mtp_test.cpp).

#include "mtp.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>

#include <dirent.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

namespace Mtp {
namespace {

using u8 = std::uint8_t;
using u16 = std::uint16_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;

enum : u16 { kCommand = 1, kData = 2, kResponse = 3 };
enum : u16 {
    OpGetDeviceInfo = 0x1001, OpOpenSession = 0x1002, OpCloseSession = 0x1003, OpGetStorageIDs = 0x1004, OpGetStorageInfo = 0x1005,
    OpGetNumObjects = 0x1006, OpGetObjectHandles = 0x1007, OpGetObjectInfo = 0x1008, OpGetObject = 0x1009, OpDeleteObject = 0x100B,
    OpSendObjectInfo = 0x100C, OpSendObject = 0x100D, OpGetDevicePropDesc = 0x1014, OpGetDevicePropValue = 0x1015,
    OpMoveObject = 0x1019, OpGetPartialObject = 0x101B, OpGetPartialObject64 = 0x95C1, OpGetObjectPropsSupported = 0x9801,
    OpGetObjectPropDesc = 0x9802, OpGetObjectPropValue = 0x9803, OpSetObjectPropValue = 0x9804, OpGetObjectPropList = 0x9805,
    OpSendObjectPropList = 0x9808, OpGetObjectReferences = 0x9810,
};
enum : u16 {
    RcOk = 0x2001, RcGeneralError = 0x2002, RcSessionNotOpen = 0x2003, RcOperationNotSupported = 0x2005, RcInvalidStorageId = 0x2008,
    RcInvalidObjectHandle = 0x2009, RcDevicePropNotSupported = 0x200A, RcStoreFull = 0x200C, RcAccessDenied = 0x200F,
    RcNoValidObjectInfo = 0x2015, RcInvalidParentObject = 0x201A, RcInvalidParameter = 0x201D, RcSessionAlreadyOpen = 0x201E,
    RcObjectPropNotSupported = 0xA80A,
};
enum : u16 { FormatUndefined = 0x3000, FormatAssociation = 0x3001 };
enum : u16 {
    PropStorageId = 0xDC01, PropObjectFormat = 0xDC02, PropProtectionStatus = 0xDC03, PropObjectSize = 0xDC04, PropFileName = 0xDC07,
    PropDateModified = 0xDC09, PropParentObject = 0xDC0B, PropPersistentUid = 0xDC41, PropName = 0xDC44,
};
enum : u16 { TypeU16 = 0x0004, TypeU32 = 0x0006, TypeU64 = 0x0008, TypeU128 = 0x000A, TypeString = 0xFFFF };
constexpr u32 kStorage = 0x00010001;
constexpr u32 kRoot = 0xFFFFFFFF;  // (the parent of what is at the storage's top)
constexpr u64 kFat32Part = 4294901760ull;
constexpr std::size_t kChunk = 1 << 20;

// ---- datasets
struct Out {
    std::vector<u8> b;
    void U8(u8 v) { b.push_back(v); }
    void U16(u16 v) { U8(static_cast<u8>(v)), U8(static_cast<u8>(v >> 8)); }
    void U32(u32 v) { U16(static_cast<u16>(v)), U16(static_cast<u16>(v >> 16)); }
    void U64(u64 v) { U32(static_cast<u32>(v)), U32(static_cast<u32>(v >> 32)); }
    // A PTP string: its length in UTF-16 code units with the ending zero (none at all for an empty one), then them.
    void Str(const std::string& s) {
        std::vector<u16> units;
        for (std::size_t i = 0; i < s.size();) {
            const u8 c = static_cast<u8>(s[i]);
            u32 cp = c;
            int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
            if (extra) {
                cp = c & (0x3F >> extra);
            }
            ++i;
            for (; extra > 0 && i < s.size(); --extra, ++i) {
                cp = cp << 6 | (static_cast<u8>(s[i]) & 0x3F);
            }
            if (cp >= 0x10000) {
                cp -= 0x10000;
                units.push_back(static_cast<u16>(0xD800 | cp >> 10));
                units.push_back(static_cast<u16>(0xDC00 | (cp & 0x3FF)));
            } else {
                units.push_back(static_cast<u16>(cp));
            }
        }
        if (units.empty()) {
            U8(0);
            return;
        }
        if (units.size() > 254) {
            units.resize(254);
        }
        U8(static_cast<u8>(units.size() + 1));
        for (u16 u : units) {
            U16(u);
        }
        U16(0);
    }
    void Array16(const std::vector<u16>& v) {
        U32(static_cast<u32>(v.size()));
        for (u16 x : v) U16(x);
    }
    void Array32(const std::vector<u32>& v) {
        U32(static_cast<u32>(v.size()));
        for (u32 x : v) U32(x);
    }
};

struct In {
    const u8* p;
    std::size_t n, at = 0;
    bool ok = true;
    u8 U8() { return at + 1 <= n ? p[at++] : (ok = false, 0); }
    u16 U16() { const u16 lo = U8(); return static_cast<u16>(lo | U8() << 8); }
    u32 U32() { const u32 lo = U16(); return lo | static_cast<u32>(U16()) << 16; }
    u64 U64() { const u64 lo = U32(); return lo | static_cast<u64>(U32()) << 32; }
    std::string Str() {
        const u8 len = U8();
        std::string out;
        for (u8 k = 0; k < len; ++k) {
            u32 cp = U16();
            if (cp >= 0xD800 && cp < 0xDC00 && k + 1 < len) {
                cp = 0x10000 + ((cp - 0xD800) << 10) + (U16() - 0xDC00);
                ++k;
            }
            if (!cp) continue;
            if (cp < 0x80) out += static_cast<char>(cp);
            else if (cp < 0x800) out += static_cast<char>(0xC0 | cp >> 6), out += static_cast<char>(0x80 | (cp & 0x3F));
            else if (cp < 0x10000) out += static_cast<char>(0xE0 | cp >> 12), out += static_cast<char>(0x80 | (cp >> 6 & 0x3F)), out += static_cast<char>(0x80 | (cp & 0x3F));
            else out += static_cast<char>(0xF0 | cp >> 18), out += static_cast<char>(0x80 | (cp >> 12 & 0x3F)), out += static_cast<char>(0x80 | (cp >> 6 & 0x3F)), out += static_cast<char>(0x80 | (cp & 0x3F));
        }
        return out;
    }
    void Skip(std::size_t k) { at = std::min(n, at + k); }
};

std::string Date(std::time_t t) {
    std::tm tm{};
    char buf[24] = "";
    if (gmtime_r(&t, &tm)) {
        std::strftime(buf, sizeof buf, "%Y%m%dT%H%M%S", &tm);
    }
    return buf;
}

std::string Lower(std::string s) {
    for (char& ch : s) ch = static_cast<char>(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
    return s;
}

bool PlainName(const std::string& n) {
    return !n.empty() && n != "." && n != ".." && n.find_first_of("/\\:") == std::string::npos && n.size() < 256;
}

} // namespace

struct Responder::Impl {
    Transport& t;
    Options o;
    bool session = false;
    std::map<u32, std::string> paths;  // (object handle -> card path)
    std::map<std::string, u32> handles;
    u32 next = 1;
    std::mutex mutex;
    Stats stats;
    // What SendObjectInfo or SendObjectPropList said is coming (the next SendObject's file).
    std::string pending;
    u64 pending_size = 0;
    bool pending_set = false;
    std::vector<u8> buf;

    Impl(Transport& tr, const Options& op) : t{tr}, o{op}, buf(kChunk + 512) {}

    std::string Real(const std::string& card) const { return o.root + card; }
    bool Hidden(const std::string& card) const {
        for (const std::string& h : o.hidden) {
            if (Lower(card) == Lower(h)) return true;
        }
        return false;
    }
    u32 HandleOf(const std::string& card) {
        const auto it = handles.find(card);
        if (it != handles.end()) return it->second;
        const u32 h = next++;
        handles[card] = h, paths[h] = card;
        return h;
    }
    void Forget(const std::string& card) {
        const auto it = handles.find(card);
        if (it != handles.end()) paths.erase(it->second), handles.erase(it);
    }
    bool PathOf(u32 h, std::string& out) const {
        const auto it = paths.find(h);
        if (it == paths.end()) return false;
        out = it->second;
        return true;
    }
    std::string ParentDir(u32 parent, bool& ok) const {
        ok = true;
        if (parent == kRoot || parent == 0) return "";
        std::string p;
        ok = PathOf(parent, p);
        return p;
    }
    void Said(const std::string& now, bool changed = false) {
        std::lock_guard lock{mutex};
        stats.current = now;
        stats.changed = stats.changed || changed;
    }

    // ---- the containers
    bool Respond(u16 code, u32 tid, std::initializer_list<u32> params = {}) {
        Out o2;
        o2.U32(static_cast<u32>(12 + 4 * params.size()));
        o2.U16(kResponse), o2.U16(code), o2.U32(tid);
        for (u32 p : params) o2.U32(p);
        return t.Write(o2.b.data(), o2.b.size(), true);
    }
    bool SendData(u16 code, u32 tid, const std::vector<u8>& data) {
        Out h;
        h.U32(static_cast<u32>(12 + data.size())), h.U16(kData), h.U16(code), h.U32(tid);
        std::vector<u8> all = h.b;
        all.insert(all.end(), data.begin(), data.end());
        {
            std::lock_guard lock{mutex};
            stats.sent += all.size();
        }
        return t.Write(all.data(), all.size(), true);
    }
    // A data phase from the computer: its bytes given to `sink` as they come (expected: what is said to be coming when the
    // container's length is 0xFFFFFFFF, a file of 4 GB or more). False when the connection went or the sink refused.
    bool ReadData(const std::function<bool(const u8*, std::size_t)>& sink, u64 expected, u64* got_out = nullptr) {
        long n = t.Read(buf.data(), buf.size());
        if (n < 12) return false;
        const u32 len = buf[0] | buf[1] << 8 | buf[2] << 16 | static_cast<u32>(buf[3]) << 24;
        const u16 type = static_cast<u16>(buf[4] | buf[5] << 8);
        if (type != kData) return false;
        const u64 total = len == 0xFFFFFFFF ? expected : len - 12;
        u64 got = static_cast<u64>(n) - 12;
        bool ok = sink(buf.data() + 12, static_cast<std::size_t>(std::min<u64>(got, total)));
        while (got < total) {
            n = t.Read(buf.data(), buf.size());
            if (n < 0) return false;
            if (n == 0) {
                if (len == 0xFFFFFFFF) break;  // (a zero-length packet: the end of a container of no length said)
                continue;
            }
            const std::size_t take = static_cast<std::size_t>(std::min<u64>(static_cast<u64>(n), total - got));
            if (ok) ok = sink(buf.data(), take);
            got += static_cast<u64>(n);
            std::lock_guard lock{mutex};
            stats.received += static_cast<u64>(n);
        }
        if (got_out) *got_out = got;
        return ok;
    }
    bool DropData() {
        return ReadData([](const u8*, std::size_t) { return true; }, 0);
    }

    // ---- the datasets
    std::vector<u8> DeviceInfo() {
        Out d;
        d.U16(100), d.U32(6), d.U16(100), d.Str("microsoft.com: 1.0;"), d.U16(0);
        d.Array16({OpGetDeviceInfo, OpOpenSession, OpCloseSession, OpGetStorageIDs, OpGetStorageInfo, OpGetNumObjects, OpGetObjectHandles,
                   OpGetObjectInfo, OpGetObject, OpDeleteObject, OpSendObjectInfo, OpSendObject, OpGetDevicePropDesc, OpGetDevicePropValue,
                   OpMoveObject, OpGetPartialObject, OpGetPartialObject64, OpGetObjectPropsSupported, OpGetObjectPropDesc,
                   OpGetObjectPropValue, OpSetObjectPropValue, OpGetObjectPropList, OpSendObjectPropList, OpGetObjectReferences});
        d.Array16({});        // (events: none are sent)
        d.Array16({0xD402});  // (the device's friendly name)
        d.Array16({});
        d.Array16({FormatUndefined, FormatAssociation});
        d.Str("Nintendo"), d.Str(o.device_name), d.Str(o.version), d.Str("nx2-flow");  // (no serial number of the console's)
        return d.b;
    }
    std::vector<u8> StorageInfo() {
        u64 total = 0, free = 0;
        struct statvfs v {};
        if (statvfs((o.root + "/").c_str(), &v) == 0) {
            total = static_cast<u64>(v.f_blocks) * v.f_frsize, free = static_cast<u64>(v.f_bavail) * v.f_frsize;
        }
        Out d;
        d.U16(0x0004), d.U16(0x0002), d.U16(0x0000), d.U64(total), d.U64(free), d.U32(0xFFFFFFFF), d.Str(o.storage_name), d.Str("nx2-flow-sd");
        return d.b;
    }
    bool Stat(const std::string& card, struct stat& st) const { return stat(Real(card.empty() ? "/" : card).c_str(), &st) == 0; }
    u32 ParentHandle(const std::string& card) {
        const std::size_t slash = card.rfind('/');
        return slash == 0 || slash == std::string::npos ? kRoot : HandleOf(card.substr(0, slash));
    }
    std::string NameOf(const std::string& card) const { return card.substr(card.rfind('/') + 1); }
    std::vector<u8> ObjectInfo(const std::string& card, const struct stat& st) {
        const bool dir = S_ISDIR(st.st_mode);
        const u64 size = dir ? 0 : static_cast<u64>(st.st_size);
        Out d;
        d.U32(kStorage), d.U16(dir ? FormatAssociation : FormatUndefined), d.U16(0), d.U32(size >= 0xFFFFFFFFull ? 0xFFFFFFFF : static_cast<u32>(size));
        d.U16(0), d.U32(0), d.U32(0), d.U32(0), d.U32(0), d.U32(0), d.U32(0);
        d.U32(ParentHandle(card)), d.U16(dir ? 1 : 0), d.U32(0), d.U32(0);
        d.Str(NameOf(card)), d.Str(""), d.Str(Date(st.st_mtime)), d.Str("");
        return d.b;
    }
    std::vector<std::string> Children(const std::string& dir) {
        std::vector<std::string> out;
        DIR* d = opendir(Real(dir.empty() ? "/" : dir).c_str());
        if (!d) return out;
        while (dirent* e = readdir(d)) {
            const std::string n = e->d_name;
            if (n == "." || n == "..") continue;
            const std::string card = dir + "/" + n;
            if (!Hidden(card)) out.push_back(card);
        }
        closedir(d);
        std::sort(out.begin(), out.end());
        return out;
    }
    // One property's value, as GetObjectPropValue and GetObjectPropList give it.
    bool PropValue(Out& d, u16 prop, const std::string& card, const struct stat& st, u16* type) {
        const bool dir = S_ISDIR(st.st_mode);
        switch (prop) {
        case PropStorageId: *type = TypeU32, d.U32(kStorage); return true;
        case PropObjectFormat: *type = TypeU16, d.U16(dir ? FormatAssociation : FormatUndefined); return true;
        case PropProtectionStatus: *type = TypeU16, d.U16(0); return true;
        case PropObjectSize: *type = TypeU64, d.U64(dir ? 0 : static_cast<u64>(st.st_size)); return true;
        case PropFileName:
        case PropName: *type = TypeString, d.Str(NameOf(card)); return true;
        case PropDateModified: *type = TypeString, d.Str(Date(st.st_mtime)); return true;
        case PropParentObject: *type = TypeU32, d.U32(ParentHandle(card)); return true;
        case PropPersistentUid: *type = TypeU128, d.U64(HandleOf(card)), d.U64(0x6e7832666c6f77ull); return true;
        default: return false;
        }
    }
    u16 PropType(u16 prop) const {
        switch (prop) {
        case PropObjectFormat: case PropProtectionStatus: return TypeU16;
        case PropStorageId: case PropParentObject: return TypeU32;
        case PropObjectSize: return TypeU64;
        case PropPersistentUid: return TypeU128;
        default: return TypeString;
        }
    }

    // ---- files
    // The card's top and its programs' own folders are never deleted from here as a whole.
    bool Kept(const std::string& card) const {
        static const char* const kKept[] = {"", "/nx2-flow", "/switch", "/atmosphere", "/kaihen", "/nx2"};
        for (const char* k : kKept) if (Lower(card) == k) return true;
        return false;
    }
    bool RemoveTree(const std::string& card) {
        struct stat st {};
        if (!Stat(card, st)) return false;
        if (S_ISDIR(st.st_mode)) {
            for (const std::string& c : Children(card)) {
                if (!RemoveTree(c)) return false;
            }
            Forget(card);
            return rmdir(Real(card).c_str()) == 0;
        }
        Forget(card);
        return std::remove(Real(card).c_str()) == 0;
    }
    bool FatCard() const {
        // (the menu writes the card's kind to its cache as it starts)
        std::FILE* f = std::fopen(Real("/nx2-flow/cache/card.txt").c_str(), "rb");
        if (!f) return false;
        char line[64];
        bool fat = false;
        while (std::fgets(line, sizeof line, f)) fat = fat || std::strncmp(line, "fs=fat32", 8) == 0;
        std::fclose(f);
        return fat;
    }
    // The file the computer sends: written as it comes; on a FAT32 card one of 4 GB or more goes in parts ("<name>.001", ...).
    u16 Receive(u32 tid, std::string& made) {
        if (!pending_set) {
            DropData();
            return RcNoValidObjectInfo;
        }
        pending_set = false;
        const bool parts = FatCard() && pending_size >= (4ull << 30);
        int part = 0;
        u64 in_part = 0, done = 0;
        std::FILE* f = nullptr;
        bool failed = false;
        const auto open_next = [&] {
            if (f) std::fclose(f);
            char suffix[16] = "";
            if (parts) std::snprintf(suffix, sizeof suffix, ".%03d", ++part);
            made = pending + suffix;
            f = std::fopen(Real(made).c_str(), "wb");
            in_part = 0;
            return f != nullptr;
        };
        if (!open_next()) {
            DropData();
            return RcAccessDenied;
        }
        const u64 size = pending_size;
        const bool ok = ReadData([&](const u8* p, std::size_t n) {
            while (n && !failed) {
                if (parts && in_part == kFat32Part && !open_next()) {
                    failed = true;
                    break;
                }
                const std::size_t take = parts ? static_cast<std::size_t>(std::min<u64>(n, kFat32Part - in_part)) : n;
                if (std::fwrite(p, 1, take, f) != take) failed = true;
                p += take, n -= take, in_part += take, done += take;
            }
            if (done % (64u << 20) < kChunk) {
                char text[160];
                std::snprintf(text, sizeof text, "Receiving %s (%llu MB of %llu MB)", pending.c_str(), static_cast<unsigned long long>(done >> 20),
                              static_cast<unsigned long long>(size >> 20));
                Said(text);
            }
            return !failed;
        }, size);
        if (f && std::fclose(f) != 0) failed = true;
        (void)tid;
        if (!ok || failed) {
            // (half a file is worse than none: what was written goes)
            for (int k = parts ? part : 0; k >= (parts ? 1 : 0); --k) {
                char suffix[16] = "";
                if (parts) std::snprintf(suffix, sizeof suffix, ".%03d", k);
                std::remove(Real(pending + suffix).c_str());
            }
            Said("");
            return failed ? RcStoreFull : RcGeneralError;
        }
        Said("", true);
        return RcOk;
    }

    // ---- the operations
    bool Operation(u16 op, u32 tid, const u32* p, int np) {
        const auto param = [&](int k) { return k < np ? p[k] : 0u; };
        if (!session && op != OpGetDeviceInfo && op != OpOpenSession) return Respond(RcSessionNotOpen, tid);
        switch (op) {
        case OpGetDeviceInfo: return SendData(op, tid, DeviceInfo()) && Respond(RcOk, tid);
        case OpOpenSession:
            // (a computer that went away without closing its session, and another one, or the same, opening again: a new one)
            session = true, pending_set = false;
            return Respond(RcOk, tid);
        case OpCloseSession: session = false; return Respond(RcOk, tid);
        case OpGetStorageIDs: {
            Out d;
            d.Array32({kStorage});
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetStorageInfo:
            if (param(0) != kStorage) return Respond(RcInvalidStorageId, tid);
            return SendData(op, tid, StorageInfo()) && Respond(RcOk, tid);
        case OpGetNumObjects:
        case OpGetObjectHandles: {
            if (param(0) != kStorage && param(0) != 0xFFFFFFFF) return Respond(RcInvalidStorageId, tid);
            bool ok;
            const std::string dir = ParentDir(param(2), ok);
            if (!ok) return Respond(RcInvalidParentObject, tid);
            std::vector<u32> list;
            for (const std::string& c : Children(dir)) list.push_back(HandleOf(c));
            if (op == OpGetNumObjects) return Respond(RcOk, tid, {static_cast<u32>(list.size())});
            Out d;
            d.Array32(list);
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetObjectInfo: {
            std::string card;
            struct stat st {};
            if (!PathOf(param(0), card) || !Stat(card, st)) return Respond(RcInvalidObjectHandle, tid);
            return SendData(op, tid, ObjectInfo(card, st)) && Respond(RcOk, tid);
        }
        case OpGetObject:
        case OpGetPartialObject:
        case OpGetPartialObject64: {
            std::string card;
            struct stat st {};
            if (!PathOf(param(0), card) || !Stat(card, st) || S_ISDIR(st.st_mode)) return Respond(RcInvalidObjectHandle, tid);
            const u64 size = static_cast<u64>(st.st_size);
            u64 from = 0, count = size;
            if (op == OpGetPartialObject) from = param(1), count = param(2);
            if (op == OpGetPartialObject64) from = param(1) | static_cast<u64>(param(2)) << 32, count = param(3);
            if (from > size) from = size;
            count = std::min(count, size - from);
            std::FILE* f = std::fopen(Real(card).c_str(), "rb");
            if (!f) return Respond(RcAccessDenied, tid);
            Out h;
            h.U32(12 + count >= 0xFFFFFFFFull ? 0xFFFFFFFF : static_cast<u32>(12 + count)), h.U16(kData), h.U16(op), h.U32(tid);
            bool ok = t.Write(h.b.data(), h.b.size(), count == 0);
            if (count) fseeko(f, static_cast<off_t>(from), SEEK_SET);
            for (u64 left = count; ok && left;) {
                const std::size_t n = std::fread(buf.data(), 1, static_cast<std::size_t>(std::min<u64>(left, kChunk)), f);
                if (!n) {
                    ok = false;
                    break;
                }
                left -= n;
                ok = t.Write(buf.data(), n, left == 0);
                std::lock_guard lock{mutex};
                stats.sent += n;
            }
            std::fclose(f);
            if (!ok) return false;
            return op == OpGetObject ? Respond(RcOk, tid) : Respond(RcOk, tid, {static_cast<u32>(count)});
        }
        case OpDeleteObject: {
            std::string card;
            if (!PathOf(param(0), card)) return Respond(RcInvalidObjectHandle, tid);
            if (Kept(card)) return Respond(RcAccessDenied, tid);
            const bool ok = RemoveTree(card);
            Said("", true);
            return Respond(ok ? RcOk : RcGeneralError, tid);
        }
        case OpSendObjectInfo: {
            bool ok;
            const std::string dir = ParentDir(param(1), ok);
            std::vector<u8> data;
            const bool read = ReadData([&](const u8* b, std::size_t n) { data.insert(data.end(), b, b + n); return data.size() < (1u << 20); }, 0);
            if (!read) return false;
            if (!ok) return Respond(RcInvalidParentObject, tid);
            In in{data.data(), data.size()};
            in.U32();
            const u16 format = in.U16();
            in.U16();
            const u32 size = in.U32();
            in.Skip(2 + 4 * 6 + 4 + 2 + 4 + 4);
            const std::string name = in.Str();
            return Create(tid, dir, name, format, size, param(1));
        }
        case OpSendObjectPropList: {
            bool ok;
            const std::string dir = ParentDir(param(1), ok);
            const u64 size = static_cast<u64>(param(3)) << 32 | param(4);
            std::vector<u8> data;
            const bool read = ReadData([&](const u8* b, std::size_t n) { data.insert(data.end(), b, b + n); return data.size() < (1u << 20); }, 0);
            if (!read) return false;
            if (!ok) return Respond(RcInvalidParentObject, tid);
            In in{data.data(), data.size()};
            const u32 count = in.U32();
            std::string name;
            for (u32 k = 0; k < count && in.ok; ++k) {
                in.U32();
                const u16 prop = in.U16(), type = in.U16();
                if (type == TypeString) {
                    const std::string s = in.Str();
                    if (prop == PropFileName) name = s;
                } else {
                    in.Skip(type == TypeU16 ? 2 : type == TypeU32 ? 4 : type == TypeU64 ? 8 : type == TypeU128 ? 16 : 1);
                }
            }
            return Create(tid, dir, name, static_cast<u16>(param(2)), size, param(1));
        }
        case OpSendObject: {
            std::string made;
            const std::string target = pending;
            const u16 rc = Receive(tid, made);
            if (rc == RcOk) HandleOf(target);
            return Respond(rc, tid);
        }
        case OpGetObjectPropsSupported: {
            Out d;
            d.Array16({PropStorageId, PropObjectFormat, PropProtectionStatus, PropObjectSize, PropFileName, PropDateModified, PropParentObject,
                       PropPersistentUid, PropName});
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetObjectPropDesc: {
            const u16 prop = static_cast<u16>(param(0)), type = PropType(prop);
            Out d;
            d.U16(prop), d.U16(type), d.U8(prop == PropFileName ? 1 : 0);  // (only the name can be set: a rename)
            if (type == TypeU16) d.U16(0);
            else if (type == TypeU32) d.U32(0);
            else if (type == TypeU64) d.U64(0);
            else if (type == TypeU128) d.U64(0), d.U64(0);
            else d.U8(0);
            d.U32(0), d.U8(0);
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetObjectPropValue: {
            std::string card;
            struct stat st {};
            if (!PathOf(param(0), card) || !Stat(card, st)) return Respond(RcInvalidObjectHandle, tid);
            Out d;
            u16 type;
            if (!PropValue(d, static_cast<u16>(param(1)), card, st, &type)) return Respond(RcObjectPropNotSupported, tid);
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpSetObjectPropValue: {
            std::vector<u8> data;
            if (!ReadData([&](const u8* b, std::size_t n) { data.insert(data.end(), b, b + n); return data.size() < 4096; }, 0)) return false;
            std::string card;
            if (!PathOf(param(0), card)) return Respond(RcInvalidObjectHandle, tid);
            if (param(1) != PropFileName) return Respond(RcAccessDenied, tid);
            In in{data.data(), data.size()};
            const std::string name = in.Str();
            if (!PlainName(name) || Kept(card)) return Respond(RcInvalidParameter, tid);
            const std::string to = card.substr(0, card.rfind('/')) + "/" + name;
            if (std::rename(Real(card).c_str(), Real(to).c_str()) != 0) return Respond(RcGeneralError, tid);
            const u32 h = handles[card];
            handles.erase(card), handles[to] = h, paths[h] = to;
            Said("", true);
            return Respond(RcOk, tid);
        }
        case OpMoveObject: {
            std::string card;
            bool ok;
            if (!PathOf(param(0), card)) return Respond(RcInvalidObjectHandle, tid);
            const std::string dir = ParentDir(param(2), ok);
            if (!ok) return Respond(RcInvalidParentObject, tid);
            if (Kept(card)) return Respond(RcAccessDenied, tid);
            const std::string to = dir + "/" + NameOf(card);
            if (std::rename(Real(card).c_str(), Real(to).c_str()) != 0) return Respond(RcGeneralError, tid);
            const u32 h = handles[card];
            handles.erase(card), handles[to] = h, paths[h] = to;
            Said("", true);
            return Respond(RcOk, tid);
        }
        case OpGetObjectPropList: {
            // (one object's, or with depth 1 those in a folder: Windows asks a folder's so)
            std::vector<std::string> objects;
            const u32 h = param(0), depth = param(4);
            const u16 want = static_cast<u16>(param(2));
            if (depth == 0 && h != kRoot && h != 0) {
                std::string card;
                if (!PathOf(h, card)) return Respond(RcInvalidObjectHandle, tid);
                objects.push_back(card);
            } else {
                bool ok;
                const std::string dir = ParentDir(h, ok);
                if (!ok) return Respond(RcInvalidObjectHandle, tid);
                objects = Children(dir);
            }
            static const u16 kAll[] = {PropStorageId, PropObjectFormat, PropProtectionStatus, PropObjectSize, PropFileName, PropDateModified,
                                       PropParentObject, PropPersistentUid, PropName};
            Out body;
            u32 count = 0;
            for (const std::string& card : objects) {
                struct stat st {};
                if (!Stat(card, st)) continue;
                for (u16 prop : kAll) {
                    if (want != 0xFFFF && want != 0 && want != prop) continue;
                    Out v;
                    u16 type;
                    if (!PropValue(v, prop, card, st, &type)) continue;
                    body.U32(HandleOf(card)), body.U16(prop), body.U16(type);
                    body.b.insert(body.b.end(), v.b.begin(), v.b.end());
                    ++count;
                }
            }
            Out d;
            d.U32(count);
            d.b.insert(d.b.end(), body.b.begin(), body.b.end());
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetObjectReferences: {
            Out d;
            d.Array32({});
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetDevicePropDesc: {
            if (param(0) != 0xD402) return Respond(RcDevicePropNotSupported, tid);
            Out d;
            d.U16(0xD402), d.U16(TypeString), d.U8(0), d.Str(o.device_name), d.Str(o.device_name), d.U8(0);
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        case OpGetDevicePropValue: {
            if (param(0) != 0xD402) return Respond(RcDevicePropNotSupported, tid);
            Out d;
            d.Str(o.device_name);
            return SendData(op, tid, d.b) && Respond(RcOk, tid);
        }
        default:
            return Respond(RcOperationNotSupported, tid);
        }
    }

    // A folder made at once, or a file's name and size kept for the SendObject that follows.
    bool Create(u32 tid, const std::string& dir, const std::string& name, u16 format, u64 size, u32 parent) {
        if (!PlainName(name)) return Respond(RcInvalidParameter, tid);
        const std::string card = dir + "/" + name;
        if (Hidden(card)) return Respond(RcAccessDenied, tid);
        if (format == FormatAssociation) {
            if (mkdir(Real(card).c_str(), 0777) != 0 && errno != EEXIST) return Respond(RcAccessDenied, tid);
            Said("", true);
            return Respond(RcOk, tid, {kStorage, parent == 0 ? kRoot : parent, HandleOf(card)});
        }
        struct statvfs v {};
        if (statvfs((o.root + "/").c_str(), &v) == 0 && static_cast<u64>(v.f_bavail) * v.f_frsize < size) return Respond(RcStoreFull, tid);
        if (size >= (4ull << 30) && !FatCard()) {
            // (exFAT takes it whole)
        }
        pending = card, pending_size = size, pending_set = true;
        return Respond(RcOk, tid, {kStorage, parent == 0 ? kRoot : parent, HandleOf(card)});
    }

    void Run(const volatile bool* stop) {
        std::vector<u8> cmd(1024);
        while (!stop || !*stop) {
            const long n = t.Read(cmd.data(), cmd.size());
            if (n < 0) return;
            if (n < 12) continue;
            In in{cmd.data(), static_cast<std::size_t>(n)};
            const u32 len = in.U32();
            const u16 type = in.U16(), code = in.U16();
            const u32 tid = in.U32();
            if (type != kCommand || len < 12) continue;
            u32 p[5] = {};
            int np = 0;
            for (; np < 5 && in.at + 4 <= std::min<std::size_t>(len, static_cast<std::size_t>(n)); ++np) p[np] = in.U32();
            if (!Operation(code, tid, p, np)) return;
        }
    }
};

Responder::Responder(Transport& t, const Options& o) : impl{std::make_shared<Impl>(t, o)} {}
void Responder::Run(const volatile bool* stop) { impl->Run(stop); }
Stats Responder::Look() {
    std::lock_guard lock{impl->mutex};
    return impl->stats;
}
Stats Responder::TakeChanged() {
    std::lock_guard lock{impl->mutex};
    Stats s = impl->stats;
    impl->stats.changed = false;
    return s;
}

} // namespace Mtp
