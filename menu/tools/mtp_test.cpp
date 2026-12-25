// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's MTP responder (source/mtp.cpp) against a computer's side played here, through a pipe in memory, on a folder in place
// of the card: each operation a computer's file manager uses, checked.
//   g++ -std=gnu++20 -O2 -pthread -Isource tools/mtp_test.cpp source/mtp.cpp -o out/mtp_test
//   out/mtp_test <empty folder>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <mutex>
#include <random>
#include <thread>
#include <sys/stat.h>

#include "mtp.h"

using Bytes = std::vector<unsigned char>;

struct Pipe {
    std::mutex m;
    std::condition_variable cv;
    std::deque<Bytes> q;
    bool closed = false;
    void Put(Bytes b) { std::lock_guard l{m}; q.push_back(std::move(b)); cv.notify_all(); }
    bool Get(Bytes& b) {
        std::unique_lock l{m};
        cv.wait(l, [&] { return !q.empty() || closed; });
        if (q.empty()) return false;
        b = std::move(q.front()), q.pop_front();
        return true;
    }
};

// The device's side: what the computer sent, a transfer at a time; what it writes, gathered into whole containers.
struct Fake : Mtp::Transport {
    Pipe to_device, to_host;
    Bytes pending;
    long Read(void* to, std::size_t size) override {
        Bytes b;
        if (!to_device.Get(b)) return -1;
        if (b.size() > size) b.resize(size);
        std::memcpy(to, b.data(), b.size());
        return static_cast<long>(b.size());
    }
    bool Write(const void* from, std::size_t size, bool end) override {
        const unsigned char* p = static_cast<const unsigned char*>(from);
        pending.insert(pending.end(), p, p + size);
        if (end) to_host.Put(std::move(pending)), pending.clear();
        return true;
    }
};

static Fake g;
static uint32_t g_tid = 1;
static int g_fail = 0;
#define CHECK(c, what) do { if (c) std::printf("ok   %s\n", what); else { std::printf("FAIL %s\n", what); ++g_fail; } } while (0)

static uint32_t Rd32(const Bytes& b, std::size_t at) { return b[at] | b[at + 1] << 8 | b[at + 2] << 16 | static_cast<uint32_t>(b[at + 3]) << 24; }
static uint16_t Rd16(const Bytes& b, std::size_t at) { return static_cast<uint16_t>(b[at] | b[at + 1] << 8); }
static void Put32(Bytes& b, uint32_t v) { for (int k = 0; k < 4; ++k) b.push_back(static_cast<unsigned char>(v >> (8 * k))); }
static void Put16(Bytes& b, uint16_t v) { b.push_back(static_cast<unsigned char>(v)), b.push_back(static_cast<unsigned char>(v >> 8)); }
static void PutStr(Bytes& b, const char* s) {
    const std::size_t n = std::strlen(s);
    b.push_back(static_cast<unsigned char>(n + 1));
    for (std::size_t k = 0; k < n; ++k) Put16(b, static_cast<uint8_t>(s[k]));
    Put16(b, 0);
}

struct Answer {
    Bytes data;   // (the data container's payload, when there was one)
    uint16_t code = 0;
    std::vector<uint32_t> params;
};

// One operation: its command, the data sent with it (in transfers of `chunk`), and what came back.
static Answer Op(uint16_t op, std::vector<uint32_t> params, const Bytes* data = nullptr, std::size_t chunk = 1 << 20, bool unsized = false) {
    const uint32_t tid = g_tid++;
    Bytes c;
    Put32(c, static_cast<uint32_t>(12 + 4 * params.size())), Put16(c, 1), Put16(c, op), Put32(c, tid);
    for (uint32_t p : params) Put32(c, p);
    g.to_device.Put(c);
    if (data) {
        Bytes h;
        Put32(h, unsized ? 0xFFFFFFFF : static_cast<uint32_t>(12 + data->size())), Put16(h, 2), Put16(h, op), Put32(h, tid);
        Bytes first = h;
        const std::size_t take = std::min(chunk - 12, data->size());
        first.insert(first.end(), data->begin(), data->begin() + static_cast<long>(take));
        g.to_device.Put(first);
        for (std::size_t at = take; at < data->size(); at += chunk) {
            g.to_device.Put(Bytes(data->begin() + static_cast<long>(at), data->begin() + static_cast<long>(std::min(data->size(), at + chunk))));
        }
    }
    Answer a;
    Bytes b;
    while (g.to_host.Get(b)) {
        const uint16_t type = Rd16(b, 4);
        if (type == 2) {
            a.data.assign(b.begin() + 12, b.end());
            continue;
        }
        a.code = Rd16(b, 6);
        for (std::size_t at = 12; at + 4 <= b.size(); at += 4) a.params.push_back(Rd32(b, at));
        break;
    }
    return a;
}

static std::string Str(const Bytes& b, std::size_t& at) {
    const uint8_t n = b[at++];
    std::string s;
    for (uint8_t k = 0; k < n; ++k, at += 2) if (Rd16(b, at)) s += static_cast<char>(Rd16(b, at));
    return s;
}
static std::string NameOf(uint32_t h) {
    const Answer a = Op(0x1008, {h});
    std::size_t at = 52;
    return a.code == 0x2001 ? Str(a.data, at) : "?";
}
static uint32_t Find(uint32_t parent, const char* name) {
    const Answer a = Op(0x1007, {0x00010001, 0, parent});
    for (uint32_t k = 0; k < Rd32(a.data, 0); ++k) {
        const uint32_t h = Rd32(a.data, 4 + 4 * k);
        if (NameOf(h) == name) return h;
    }
    return 0;
}
static Bytes ReadFile(const std::string& path) {
    Bytes b;
    if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
        unsigned char x[65536];
        std::size_t n;
        while ((n = std::fread(x, 1, sizeof x, f)) > 0) b.insert(b.end(), x, x + n);
        std::fclose(f);
    }
    return b;
}

int main(int argc, char** argv) {
    if (argc < 2) return 1;
    const std::string root = argv[1];
    mkdir((root + "/nx2-flow").c_str(), 0777);
    mkdir((root + "/switch").c_str(), 0777);
    if (std::FILE* f = std::fopen((root + "/switch/prod.keys").c_str(), "w")) std::fputs("secret\n", f), std::fclose(f);
    Mtp::Options o{root, "SD card", "Nintendo Switch 2 (nx2-flow)", "test", {"/switch/prod.keys"}};
    Mtp::Responder r{g, o};
    std::thread device{[&] { r.Run(nullptr); }};

    Answer a = Op(0x1001, {});
    CHECK(a.code == 0x2001 && a.data.size() > 40, "GetDeviceInfo before a session");
    CHECK(Op(0x1004, {}).code == 0x2003, "nothing else without a session");
    CHECK(Op(0x1002, {1}).code == 0x2001, "OpenSession");
    a = Op(0x1004, {});
    CHECK(a.code == 0x2001 && Rd32(a.data, 0) == 1 && Rd32(a.data, 4) == 0x00010001, "GetStorageIDs: one storage");
    a = Op(0x1005, {0x00010001});
    std::size_t at = 26;
    CHECK(a.code == 0x2001 && Str(a.data, at) == "SD card", "GetStorageInfo: its name");
    const uint32_t nx2 = Find(0xFFFFFFFF, "nx2-flow"), sw = Find(0xFFFFFFFF, "switch");
    CHECK(nx2 && sw, "the top's folders listed");
    CHECK(!Find(sw, "prod.keys"), "the console's keys never listed");

    // A file sent: SendObjectInfo, then its bytes in transfers of 512 KB; read back whole and in part.
    std::mt19937 rng{7};
    Bytes file(5 * 1024 * 1024 + 123);
    for (auto& x : file) x = static_cast<unsigned char>(rng());
    Bytes info;
    Put32(info, 0x00010001), Put16(info, 0x3000), Put16(info, 0), Put32(info, static_cast<uint32_t>(file.size()));
    for (int k = 0; k < 2 + 4 * 6 + 4 + 2 + 4 + 4; ++k) info.push_back(0);
    PutStr(info, "game.nsp"), PutStr(info, ""), PutStr(info, ""), PutStr(info, "");
    a = Op(0x100C, {0x00010001, nx2}, &info);
    CHECK(a.code == 0x2001 && a.params.size() == 3, "SendObjectInfo");
    const uint32_t made = a.params.size() == 3 ? a.params[2] : 0;
    a = Op(0x100D, {}, &file, 512 * 1024);
    CHECK(a.code == 0x2001 && ReadFile(root + "/nx2-flow/game.nsp") == file, "SendObject: the file the same, byte for byte");
    a = Op(0x1009, {made});
    CHECK(a.code == 0x2001 && a.data == file, "GetObject: the same bytes back");
    a = Op(0x95C1, {made, 1000000, 0, 77777});
    CHECK(a.code == 0x2001 && a.data == Bytes(file.begin() + 1000000, file.begin() + 1077777) && a.params[0] == 77777, "GetPartialObject64");
    a = Op(0x9803, {made, 0xDC04});
    CHECK(a.code == 0x2001 && Rd32(a.data, 0) == file.size(), "GetObjectPropValue: its size");
    a = Op(0x9805, {nx2, 0, 0xFFFFFFFF, 0, 1});
    CHECK(a.code == 0x2001 && Rd32(a.data, 0) >= 9, "GetObjectPropList of a folder (Windows' way)");

    // A file of no length said (0xFFFFFFFF, as one of 4 GB or more comes), named by SendObjectPropList.
    Bytes props;
    Put32(props, 1), Put32(props, 0), Put16(props, 0xDC07), Put16(props, 0xFFFF), PutStr(props, "big.xci");
    a = Op(0x9808, {0x00010001, nx2, 0x3000, 0, static_cast<uint32_t>(file.size())}, &props);
    CHECK(a.code == 0x2001, "SendObjectPropList");
    a = Op(0x100D, {}, &file, 1 << 20, true);
    CHECK(a.code == 0x2001 && ReadFile(root + "/nx2-flow/big.xci") == file, "SendObject of no length said");

    // A folder made; a rename; deletes.
    Bytes folder;
    Put32(folder, 0x00010001), Put16(folder, 0x3001), Put16(folder, 0), Put32(folder, 0);
    for (int k = 0; k < 2 + 4 * 6 + 4 + 2 + 4 + 4; ++k) folder.push_back(0);
    PutStr(folder, "games"), PutStr(folder, ""), PutStr(folder, ""), PutStr(folder, "");
    a = Op(0x100C, {0x00010001, nx2}, &folder);
    struct stat st {};
    CHECK(a.code == 0x2001 && stat((root + "/nx2-flow/games").c_str(), &st) == 0 && S_ISDIR(st.st_mode), "a folder made");
    Bytes name;
    PutStr(name, "renamed.nsp");
    a = Op(0x9804, {made, 0xDC07}, &name);
    CHECK(a.code == 0x2001 && stat((root + "/nx2-flow/renamed.nsp").c_str(), &st) == 0, "SetObjectPropValue: renamed");
    CHECK(NameOf(made) == "renamed.nsp", "the same handle, the new name");
    CHECK(Op(0x100B, {made}).code == 0x2001 && stat((root + "/nx2-flow/renamed.nsp").c_str(), &st) != 0, "DeleteObject: a file");
    CHECK(Op(0x100B, {nx2}).code == 0x200F, "DeleteObject: /nx2-flow refused");
    CHECK(Op(0x1009, {123456}).code == 0x2009, "a handle that isn't: refused");
    CHECK(Op(0x1003, {}).code == 0x2001, "CloseSession");
    g.to_device.closed = true, g.to_device.cv.notify_all();
    device.join();
    std::printf("%s\n", g_fail ? "SOME FAILED" : "all passed");
    return g_fail != 0;
}
