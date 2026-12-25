// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's FTP server (ftp.h). Written for nx2-flow from the RFCs, not taken from another server.
#include "ftp.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <mutex>
#include <thread>

#include <arpa/inet.h>
#include <dirent.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Ftp {
namespace {

using u64 = std::uint64_t;

constexpr int kMostClients = 6;              // (FileZilla opens two or three; more is someone else, or a program gone wrong)
constexpr std::size_t kBlock = 1 << 20;      // One read or write of a file: few calls to the card, at its pace
constexpr int kBlocks = 8;                   // Blocks between the card and the network (as the file receiver has: transfer.h)
constexpr u64 kGrow = 64ull << 20;           // A file received is made this much longer ahead of what is written (see Store)
constexpr int kIdleSeconds = 600;            // A connection with nothing said for so long is hung up

Options g_options;
std::thread g_server;
std::atomic<bool> g_running{false}, g_quit{false}, g_listening{false};
std::atomic<int> g_clients{0};
std::atomic<u64> g_sent{0}, g_received{0};
std::mutex g_mutex;  // (g_lines, g_current, g_fds, g_threads)
std::vector<std::string> g_lines;
std::string g_current;
std::vector<int> g_fds;  // The connections served now: Stop hangs them up.
struct Worker {
    std::thread thread;
    std::unique_ptr<std::atomic<bool>> done;  // (its computer is gone: the thread is joined as the server goes on)
};
std::vector<Worker> g_threads;

void AddLine(const std::string& text, bool to_screen) {
    std::lock_guard lock{g_mutex};
    if (!g_options.log_file.empty()) {
        if (std::FILE* f = std::fopen(g_options.log_file.c_str(), "a")) {
            std::fprintf(f, "%s\n", text.c_str());
            std::fclose(f);
        }
    }
    if (to_screen) {
        g_lines.push_back(text);
        if (g_lines.size() > 9) {
            g_lines.erase(g_lines.begin());
        }
    }
}

__attribute__((format(printf, 1, 2))) void Log(const char* format, ...) {
    char text[600];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    AddLine(text, true);
}

std::string Size(u64 bytes) {
    char text[32];
    if (bytes >= (1ull << 30)) {
        std::snprintf(text, sizeof text, "%.1f GB", static_cast<double>(bytes) / (1ull << 30));
    } else if (bytes >= (1ull << 20)) {
        std::snprintf(text, sizeof text, "%.1f MB", static_cast<double>(bytes) / (1ull << 20));
    } else {
        std::snprintf(text, sizeof text, "%llu KB", static_cast<unsigned long long>((bytes + 1023) / 1024));
    }
    return text;
}

bool SendAll(int fd, const void* data, std::size_t size) {
    const char* at = static_cast<const char*>(data);
    while (size > 0) {
        const ssize_t n = send(fd, at, size, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        at += n;
        size -= static_cast<std::size_t>(n);
    }
    return true;
}

void SetTimeouts(int fd, int seconds) {
    timeval tv{};
    tv.tv_sec = seconds;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
}

// -------------------------------------------------------------------------------------- blocks

/// The blocks a transfer's two threads hand each other, the card's and the network's: so the card is read (or written) while
/// the network sends (or brings) the block before, where one thread did one and then the other (on 2026-12-24 a file went
/// at 14 to 17 MB/s so, as fast as neither alone). A fixed number of them: whichever is ahead waits for the other.
class Pipe {
public:
    struct Block {
        char* data{};
        std::size_t size{};
    };

    ~Pipe() {
        for (char* memory : storage_) {
            std::free(memory);
        }
    }

    bool Open() {
        for (int i = 0; i < kBlocks; ++i) {
            char* memory = static_cast<char*>(std::aligned_alloc(0x1000, kBlock));
            if (memory == nullptr) {
                return false;
            }
            storage_.push_back(memory);
        }
        free_ = storage_;
        return true;
    }

    /// An empty block to fill. Null once the other side has given up.
    char* Empty() {
        std::unique_lock lock{mutex_};
        cv_.wait(lock, [this] { return !free_.empty() || stopped_; });
        if (stopped_) {
            return nullptr;
        }
        char* block = free_.back();
        free_.pop_back();
        return block;
    }

    void Fill(char* data, std::size_t size) {
        {
            std::lock_guard lock{mutex_};
            filled_.push_back({data, size});
        }
        cv_.notify_all();
    }

    /// The next filled block, in order. False at the end, or once the other side has given up.
    bool Next(Block& out) {
        std::unique_lock lock{mutex_};
        cv_.wait(lock, [this] { return !filled_.empty() || ended_ || stopped_; });
        if (stopped_ || filled_.empty()) {
            return false;
        }
        out = filled_.front();
        filled_.erase(filled_.begin());
        return true;
    }

    void Give(char* data) {
        {
            std::lock_guard lock{mutex_};
            free_.push_back(data);
        }
        cv_.notify_all();
    }

    void End() {
        {
            std::lock_guard lock{mutex_};
            ended_ = true;
        }
        cv_.notify_all();
    }

    void Stop() {
        {
            std::lock_guard lock{mutex_};
            stopped_ = true;
        }
        cv_.notify_all();
    }

private:
    std::mutex mutex_;
    std::condition_variable cv_;
    std::vector<char*> storage_, free_;
    std::vector<Block> filled_;
    bool ended_{false}, stopped_{false};
};

double Since(std::chrono::steady_clock::time_point t) {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
}

// -------------------------------------------------------------------------------------- paths

/// An FTP path (absolute, or from `cwd`) made plain: "/a/b", never above "/". Empty when it can't be one of the card's (a colon
/// or a backslash in it: names the card doesn't take, and a way out of "sdmc:").
std::string Resolve(const std::string& cwd, const std::string& arg) {
    if (arg.find(':') != std::string::npos || arg.find('\\') != std::string::npos || arg.find('\0') != std::string::npos) {
        return {};
    }
    const std::string whole = arg.empty() ? cwd : arg[0] == '/' ? arg : cwd + "/" + arg;
    std::vector<std::string> parts;
    std::size_t at = 0;
    while (at <= whole.size()) {
        std::size_t slash = whole.find('/', at);
        if (slash == std::string::npos) {
            slash = whole.size();
        }
        const std::string part = whole.substr(at, slash - at);
        if (part == "..") {
            if (!parts.empty()) {
                parts.pop_back();
            }
        } else if (!part.empty() && part != ".") {
            parts.push_back(part);
        }
        at = slash + 1;
    }
    std::string out;
    for (const std::string& p : parts) {
        out += "/" + p;
    }
    return out.empty() ? "/" : out;
}

/// The C library's path of an FTP path.
std::string Real(const std::string& path) {
    return g_options.root + (path.empty() ? "/" : path);
}

std::string Quote(const std::string& path) {  // (a double quote in a name is doubled: RFC 959's PWD)
    std::string out = "\"";
    for (const char c : path) {
        out += c;
        if (c == '"') {
            out += '"';
        }
    }
    return out + "\"";
}

// -------------------------------------------------------------------------------------- listing

std::string ListLine(const std::string& name, const struct stat& st, bool mlsd) {
    char when[32];
    const std::time_t t = st.st_mtime;
    std::tm tm{};
    gmtime_r(&t, &tm);
    const bool dir = S_ISDIR(st.st_mode);
    char line[600];
    if (mlsd) {
        std::strftime(when, sizeof when, "%Y%m%d%H%M%S", &tm);
        std::snprintf(line, sizeof line, "type=%s;size=%llu;modify=%s;perm=%s; %s\r\n", dir ? "dir" : "file",
                      static_cast<unsigned long long>(dir ? 0 : st.st_size), when, dir ? "cdeflmp" : "adfrw", name.c_str());
    } else {
        // (as "ls -l" says it, which is what every program reads LIST as: the date with the year when it isn't this year's)
        std::tm now{};
        const std::time_t now_t = std::time(nullptr);
        gmtime_r(&now_t, &now);
        std::strftime(when, sizeof when, tm.tm_year == now.tm_year ? "%b %d %H:%M" : "%b %d  %Y", &tm);
        std::snprintf(line, sizeof line, "%s 1 nx2 nx2 %13llu %s %s\r\n", dir ? "drwxr-xr-x" : "-rw-r--r--",
                      static_cast<unsigned long long>(dir ? 0 : st.st_size), when, name.c_str());
    }
    return line;
}

// -------------------------------------------------------------------------------------- a computer connected

class Session {
public:
    explicit Session(int fd) : control_(fd) {}
    void Run();

private:
    bool Reply(int code, const std::string& text);
    bool ReadLine(std::string& line);
    void Command(const std::string& verb, const std::string& arg);

    bool OpenPassive(bool extended);
    bool OpenActive(const std::string& arg, bool extended);
    int DataConnection();  // The file connection, made now (accepted, or connected to): -1 when there is none
    void CloseData();

    void List(const std::string& arg, bool names_only, bool mlsd);
    void Retrieve(const std::string& path);
    void Store(const std::string& path, bool append);
    void Feature();

    int control_;
    std::string inbox_;           // What came on the control connection past the line taken
    std::string cwd_{"/"};
    std::string user_;
    bool logged_in_{false};
    bool quit_{false};
    int passive_{-1};             // A listening socket for the next transfer (PASV, EPSV)
    sockaddr_in active_{};        // Where to connect for the next transfer (PORT, EPRT)
    bool has_active_{false};
    u64 restart_{0};              // REST: the next RETR or STOR begins there
    u64 allocate_{0};             // ALLO: how large the next STOR's file will be, when the program said
    std::string rename_from_;     // RNFR, for the RNTO after it
};

bool Session::Reply(int code, const std::string& text) {
    const std::string line = std::to_string(code) + " " + text + "\r\n";
    return SendAll(control_, line.data(), line.size());
}

bool Session::ReadLine(std::string& line) {
    while (true) {
        const std::size_t end = inbox_.find('\n');
        if (end != std::string::npos) {
            line = inbox_.substr(0, end);
            inbox_.erase(0, end + 1);
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }
            return true;
        }
        if (inbox_.size() > 8192) {
            return false;  // (no command is that long)
        }
        char chunk[1024];
        const ssize_t n = recv(control_, chunk, sizeof chunk, 0);
        if (n <= 0) {
            if (n < 0 && errno == EINTR) {
                continue;
            }
            return false;
        }
        inbox_.append(chunk, static_cast<std::size_t>(n));
    }
}

void Session::Run() {
    SetTimeouts(control_, kIdleSeconds);
    sockaddr_in peer{};
    socklen_t size = sizeof peer;
    getpeername(control_, reinterpret_cast<sockaddr*>(&peer), &size);
    const std::string who = inet_ntoa(peer.sin_addr);
    Log("%s connected", who.c_str());
    Reply(220, "nx2-flow FTP server ready");
    std::string line;
    while (!quit_ && !g_quit && ReadLine(line)) {
        const std::size_t space = line.find(' ');
        std::string verb = line.substr(0, space);
        std::transform(verb.begin(), verb.end(), verb.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        const std::string arg = space == std::string::npos ? std::string{} : line.substr(space + 1);
        Command(verb, arg);
    }
    CloseData();
    Log("%s disconnected", who.c_str());
}

void Session::CloseData() {
    if (passive_ >= 0) {
        close(passive_);
        passive_ = -1;
    }
    has_active_ = false;
}

bool Session::OpenPassive(bool extended) {
    CloseData();
    // (on the address the computer reached the console at, any free port: the computer is told which)
    sockaddr_in local{};
    socklen_t size = sizeof local;
    if (getsockname(control_, reinterpret_cast<sockaddr*>(&local), &size) != 0) {
        return Reply(425, "Can't open data connection"), false;
    }
    passive_ = socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in at = local;
    at.sin_port = 0;
    if (passive_ < 0 || bind(passive_, reinterpret_cast<sockaddr*>(&at), sizeof at) != 0 || listen(passive_, 1) != 0) {
        CloseData();
        return Reply(425, "Can't open data connection"), false;
    }
    size = sizeof at;
    getsockname(passive_, reinterpret_cast<sockaddr*>(&at), &size);
    const unsigned port = ntohs(at.sin_port);
    char text[96];
    if (extended) {
        std::snprintf(text, sizeof text, "Entering Extended Passive Mode (|||%u|)", port);
        return Reply(229, text);
    }
    const u64 ip = ntohl(local.sin_addr.s_addr);
    std::snprintf(text, sizeof text, "Entering Passive Mode (%u,%u,%u,%u,%u,%u)", static_cast<unsigned>(ip >> 24 & 255),
                  static_cast<unsigned>(ip >> 16 & 255), static_cast<unsigned>(ip >> 8 & 255), static_cast<unsigned>(ip & 255), port >> 8,
                  port & 255);
    return Reply(227, text);
}

bool Session::OpenActive(const std::string& arg, bool extended) {
    CloseData();
    sockaddr_in to{};
    to.sin_family = AF_INET;
    unsigned h[4], p[2];
    if (extended) {
        // EPRT |1|192.168.1.2|5282|
        char d = arg.empty() ? '|' : arg[0];
        const std::size_t a = arg.find(d, 1), b = a == std::string::npos ? a : arg.find(d, a + 1),
                          c = b == std::string::npos ? b : arg.find(d, b + 1);
        if (c == std::string::npos || arg.substr(1, a - 1) != "1") {
            return Reply(522, "Only IPv4 (1)"), false;
        }
        if (inet_pton(AF_INET, arg.substr(a + 1, b - a - 1).c_str(), &to.sin_addr) != 1) {
            return Reply(501, "Bad address"), false;
        }
        to.sin_port = htons(static_cast<std::uint16_t>(std::atoi(arg.substr(b + 1, c - b - 1).c_str())));
    } else {
        if (std::sscanf(arg.c_str(), "%u,%u,%u,%u,%u,%u", &h[0], &h[1], &h[2], &h[3], &p[0], &p[1]) != 6) {
            return Reply(501, "Bad address"), false;
        }
        to.sin_addr.s_addr = htonl(h[0] << 24 | h[1] << 16 | h[2] << 8 | h[3]);
        to.sin_port = htons(static_cast<std::uint16_t>(p[0] << 8 | p[1]));
    }
    // (only to the computer that is connected: a server told to send a file to another one is a known way to misuse FTP)
    sockaddr_in peer{};
    socklen_t size = sizeof peer;
    getpeername(control_, reinterpret_cast<sockaddr*>(&peer), &size);
    if (peer.sin_addr.s_addr != to.sin_addr.s_addr) {
        return Reply(504, "Only to the address connected"), false;
    }
    active_ = to;
    has_active_ = true;
    return Reply(200, extended ? "EPRT command successful" : "PORT command successful");
}

int Session::DataConnection() {
    int fd = -1;
    if (passive_ >= 0) {
        pollfd waiting{passive_, POLLIN, 0};
        if (poll(&waiting, 1, 15000) > 0) {
            fd = accept(passive_, nullptr, nullptr);
        }
        close(passive_);
        passive_ = -1;
    } else if (has_active_) {
        fd = socket(AF_INET, SOCK_STREAM, 0);
        if (fd >= 0 && connect(fd, reinterpret_cast<sockaddr*>(&active_), sizeof active_) != 0) {
            close(fd);
            fd = -1;
        }
        has_active_ = false;
    }
    if (fd >= 0) {
        SetTimeouts(fd, 60);
        int big = 1 << 20;
        setsockopt(fd, SOL_SOCKET, SO_SNDBUF, &big, sizeof big);
        setsockopt(fd, SOL_SOCKET, SO_RCVBUF, &big, sizeof big);
    }
    return fd;
}

void Session::List(const std::string& raw, bool names_only, bool mlsd) {
    // (LIST -la, LIST -a /folder: the options are ls's, which every program sends; only the path is taken)
    std::string arg = raw;
    while (!mlsd && arg.size() > 1 && arg[0] == '-') {
        const std::size_t space = arg.find(' ');
        arg = space == std::string::npos ? std::string{} : arg.substr(space + 1);
    }
    const std::string path = Resolve(cwd_, arg);
    struct stat st{};
    if (path.empty() || stat(Real(path).c_str(), &st) != 0) {
        Reply(550, "No such file or folder");
        CloseData();
        return;
    }
    std::string text;
    if (!S_ISDIR(st.st_mode)) {
        if (mlsd) {
            Reply(501, "Not a folder");
            CloseData();
            return;
        }
        const std::string name = path.substr(path.rfind('/') + 1);
        text = names_only ? name + "\r\n" : ListLine(name, st, false);
    } else if (DIR* dir = opendir(Real(path).c_str())) {
        while (dirent* e = readdir(dir)) {
            const std::string name = e->d_name;
            if (name == "." || name == "..") {
                continue;
            }
            struct stat one{};
            if (stat(Real(path == "/" ? "/" + name : path + "/" + name).c_str(), &one) != 0) {
                continue;
            }
            text += names_only ? name + "\r\n" : ListLine(name, one, mlsd);
        }
        closedir(dir);
    } else {
        Reply(550, "Can't read that folder");
        CloseData();
        return;
    }
    Reply(150, "Here comes the listing");
    const int fd = DataConnection();
    if (fd < 0) {
        Reply(425, "Can't open data connection");
        return;
    }
    const bool ok = SendAll(fd, text.data(), text.size());
    close(fd);
    Reply(ok ? 226 : 426, ok ? "Listing sent" : "Connection closed; listing cut short");
}

void Session::Retrieve(const std::string& path) {
    struct stat st{};
    if (path.empty() || stat(Real(path).c_str(), &st) != 0 || S_ISDIR(st.st_mode)) {
        Reply(550, "No such file");
        CloseData();
        return;
    }
    const int file = open(Real(path).c_str(), O_RDONLY);
    if (file < 0) {
        Reply(550, "Can't open that file");
        CloseData();
        return;
    }
    const u64 from = std::min<u64>(restart_, static_cast<u64>(st.st_size));
    restart_ = 0;
    if (from && lseek(file, static_cast<off_t>(from), SEEK_SET) < 0) {
        close(file);
        Reply(550, "Can't go to that place in the file");
        CloseData();
        return;
    }
    Pipe pipe;
    if (!pipe.Open()) {
        close(file);
        Reply(451, "Not enough memory for the transfer");
        CloseData();
        return;
    }
    Reply(150, "Opening data connection for " + path + " (" + std::to_string(st.st_size) + " bytes)");
    const int fd = DataConnection();
    if (fd < 0) {
        close(file);
        Reply(425, "Can't open data connection");
        return;
    }
    const auto began = std::chrono::steady_clock::now();
    const u64 total = static_cast<u64>(st.st_size);
    // The card's side: a block read while the one before is on its way.
    bool read_ok = true;
    double read_s = 0;
    std::thread reader{[&] {
        for (bool more = true; more;) {
            char* block = pipe.Empty();
            if (block == nullptr) {
                return;
            }
            const auto t = std::chrono::steady_clock::now();
            std::size_t have = 0;
            while (have < kBlock) {
                const ssize_t n = read(file, block + have, kBlock - have);
                if (n < 0 && errno == EINTR) {
                    continue;
                }
                if (n < 0) {
                    read_ok = false;
                    pipe.Stop();
                    return;
                }
                if (n == 0) {
                    more = false;
                    break;
                }
                have += static_cast<std::size_t>(n);
            }
            read_s += Since(t);
            if (have > 0) {
                pipe.Fill(block, have);
            } else {
                pipe.Give(block);
            }
        }
        pipe.End();
    }};
    // The network's side.
    u64 done = from;
    bool sent_ok = true;
    double waited_s = 0;
    Pipe::Block block;
    for (auto t = std::chrono::steady_clock::now(); pipe.Next(block); t = std::chrono::steady_clock::now()) {
        waited_s += Since(t);
        if (g_quit || !SendAll(fd, block.data, block.size)) {
            sent_ok = false;
            pipe.Stop();
            break;
        }
        done += block.size;
        g_sent += block.size;
        pipe.Give(block.data);
        std::lock_guard lock{g_mutex};
        g_current = "Sending " + path + " (" + Size(done) + " of " + Size(total) + ")";
    }
    reader.join();
    close(file);
    close(fd);
    {
        std::lock_guard lock{g_mutex};
        g_current.clear();
    }
    const double seconds = Since(began);
    if (sent_ok && read_ok && done == total) {
        Log("Sent %s (%s, %.1f MB/s)", path.c_str(), Size(total - from).c_str(),
            seconds > 0 ? static_cast<double>(total - from) / (1 << 20) / seconds : 0.0);
        // (in the log file only: which of the two held it back, to tune by)
        char text[200];
        std::snprintf(text, sizeof text, "  %.1f s: reading the card %.1f s, the network waiting for the card %.1f s", seconds, read_s, waited_s);
        AddLine(text, false);
        Reply(226, "Transfer complete");
    } else {
        Log("%s: sending cut short at %s%s", path.c_str(), Size(done).c_str(), read_ok ? "" : " (the card couldn't be read)");
        Reply(426, "Connection closed; transfer aborted");
    }
}

void Session::Store(const std::string& path, bool append) {
    if (path.empty() || path == "/") {
        Reply(553, "Not a file name the card takes");
        CloseData();
        return;
    }
    struct stat st{};
    const bool there = stat(Real(path).c_str(), &st) == 0;
    if (there && S_ISDIR(st.st_mode)) {
        Reply(553, "A folder of that name is there");
        CloseData();
        return;
    }
    // (REST then STOR: the file goes on from there, what was after it dropped; APPE: from its end)
    const u64 from = append ? (there ? static_cast<u64>(st.st_size) : 0) : std::min<u64>(restart_, there ? static_cast<u64>(st.st_size) : 0);
    restart_ = 0;
    const int file = open(Real(path).c_str(), from ? O_WRONLY : O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (file < 0 || (from && lseek(file, static_cast<off_t>(from), SEEK_SET) < 0)) {
        if (file >= 0) {
            close(file);
        }
        Reply(553, "Can't write that file (is its folder there, and the card not full?)");
        CloseData();
        return;
    }
    if (from && !append && ftruncate(file, static_cast<off_t>(from)) != 0) {
        close(file);
        Reply(553, "Can't cut that file where it is to go on");
        CloseData();
        return;
    }
    Pipe pipe;
    if (!pipe.Open()) {
        close(file);
        Reply(451, "Not enough memory for the transfer");
        CloseData();
        return;
    }
    const u64 expected = allocate_ ? from + allocate_ : 0;
    allocate_ = 0;
    Reply(150, "Ok to send data");
    const int fd = DataConnection();
    if (fd < 0) {
        close(file);
        Reply(425, "Can't open data connection");
        return;
    }
    const auto began = std::chrono::steady_clock::now();
    // The card's side. The file is made longer well ahead of what is written, all of it at once when ALLO said how large: a
    // file that grows block by block is what makes a card slow (what the file receiver found: transfer.cpp's DoPut). It is
    // cut to what came at the end. When the card won't make it longer (full, or 4 GB on FAT32) it is written as it comes.
    bool written = true, growing = true;
    u64 reserved = from;
    double write_s = 0, grow_s = 0;
    std::thread writer{[&] {
        u64 at = from;
        Pipe::Block block;
        while (pipe.Next(block)) {
            const u64 end = at + block.size;
            if (growing && end > reserved) {
                const auto t = std::chrono::steady_clock::now();
                const u64 to = std::max(end, expected > end ? expected : reserved + kGrow);
                if (ftruncate(file, static_cast<off_t>(to)) == 0) {
                    reserved = to;
                } else {
                    growing = false;
                }
                grow_s += Since(t);
            }
            const auto t = std::chrono::steady_clock::now();
            for (std::size_t put = 0; put < block.size;) {
                const ssize_t w = write(file, block.data + put, block.size - put);
                if (w < 0 && errno == EINTR) {
                    continue;
                }
                if (w <= 0) {
                    written = false;
                    pipe.Stop();
                    return;
                }
                put += static_cast<std::size_t>(w);
            }
            write_s += Since(t);
            at = end;
            pipe.Give(block.data);
        }
    }};
    // The network's side: a full block before it goes to the card, not each piece the network brings.
    u64 done = from;
    bool ok = true;
    double waited_s = 0;
    for (bool end = false; !end && !g_quit;) {
        const auto t = std::chrono::steady_clock::now();
        char* block = pipe.Empty();
        waited_s += Since(t);
        if (block == nullptr) {
            break;  // (the card gave up)
        }
        std::size_t have = 0;
        while (have < kBlock) {
            const ssize_t n = recv(fd, block + have, kBlock - have, 0);
            if (n < 0 && errno == EINTR) {
                continue;
            }
            if (n <= 0) {
                ok = n == 0;
                end = true;
                break;
            }
            have += static_cast<std::size_t>(n);
        }
        if (have > 0) {
            pipe.Fill(block, have);
        } else {
            pipe.Give(block);
        }
        done += have;
        g_received += have;
        std::lock_guard lock{g_mutex};
        g_current = "Receiving " + path + " (" + Size(done) + ")";
    }
    pipe.End();
    writer.join();
    if (reserved > done && ftruncate(file, static_cast<off_t>(done)) != 0) {
        written = false;
    }
    const bool closed = close(file) == 0;
    close(fd);
    {
        std::lock_guard lock{g_mutex};
        g_current.clear();
    }
    const double seconds = Since(began);
    if (ok && written && closed && !g_quit) {
        Log("Received %s (%s, %.1f MB/s)", path.c_str(), Size(done - from).c_str(),
            seconds > 0 ? static_cast<double>(done - from) / (1 << 20) / seconds : 0.0);
        char text[200];
        std::snprintf(text, sizeof text, "  %.1f s: writing the card %.1f s, making the file longer %.1f s%s, the network waiting for the card %.1f s",
                      seconds, write_s, grow_s, growing ? "" : " (refused)", waited_s);
        AddLine(text, false);
        Reply(226, "Transfer complete");
    } else if (!written || !closed) {
        Log("%s: the card couldn't take it (full, or a file of 4 GB or more on FAT32?) at %s", path.c_str(), Size(done).c_str());
        Reply(452, "The card couldn't take it: full, or a file of 4 GB or more on a FAT32 card");
    } else {
        Log("%s: receiving cut short at %s", path.c_str(), Size(done).c_str());
        Reply(426, "Connection closed; transfer aborted");
    }
}

void Session::Feature() {
    const char* text =
        "211-Features:\r\n"
        " EPSV\r\n"
        " EPRT\r\n"
        " PASV\r\n"
        " SIZE\r\n"
        " MDTM\r\n"
        " REST STREAM\r\n"
        " MLST type*;size*;modify*;perm*;\r\n"
        " UTF8\r\n"
        "211 End\r\n";
    SendAll(control_, text, std::strlen(text));
}

void Session::Command(const std::string& verb, const std::string& arg) {
    // (before logging in, only what logging in is)
    if (!logged_in_ && verb != "USER" && verb != "PASS" && verb != "QUIT" && verb != "FEAT" && verb != "SYST" && verb != "NOOP" &&
        verb != "AUTH" && verb != "OPTS") {
        Reply(530, "Please log in with USER and PASS");
        return;
    }
    if (verb == "USER") {
        user_ = arg;
        logged_in_ = false;
        Reply(331, "Password, please");
    } else if (verb == "PASS") {
        if (user_ == g_options.user && (g_options.password.empty() || arg == g_options.password)) {
            logged_in_ = true;
            Log("Logged in as %s", user_.c_str());
            Reply(230, "Logged in");
        } else {
            Log("Login refused (user \"%s\")", user_.c_str());
            std::this_thread::sleep_for(std::chrono::seconds(1));  // (one guess a second)
            Reply(530, "Wrong user name or password");
        }
    } else if (verb == "AUTH") {
        Reply(502, "No TLS: plain FTP only");
    } else if (verb == "SYST") {
        Reply(215, "UNIX Type: L8");
    } else if (verb == "FEAT") {
        Feature();
    } else if (verb == "OPTS") {
        std::string what = arg;
        std::transform(what.begin(), what.end(), what.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
        Reply(what.rfind("UTF8", 0) == 0 ? 200 : 501, what.rfind("UTF8", 0) == 0 ? "UTF8 is always on" : "Option not understood");
    } else if (verb == "NOOP") {
        Reply(200, "NOOP ok");
    } else if (verb == "QUIT") {
        Reply(221, "Goodbye");
        quit_ = true;
    } else if (verb == "PWD" || verb == "XPWD") {
        Reply(257, Quote(cwd_) + " is the current folder");
    } else if (verb == "CWD" || verb == "XCWD" || verb == "CDUP" || verb == "XCUP") {
        const std::string path = Resolve(cwd_, verb == "CDUP" || verb == "XCUP" ? std::string{".."} : arg);
        struct stat st{};
        if (!path.empty() && stat(Real(path).c_str(), &st) == 0 && S_ISDIR(st.st_mode)) {
            cwd_ = path;
            Reply(250, "Folder changed to " + path);
        } else {
            Reply(550, "No such folder");
        }
    } else if (verb == "TYPE") {
        Reply(200, "Type set (every file is sent as it is)");
    } else if (verb == "MODE" || verb == "STRU") {
        Reply(arg == "S" || arg == "s" || arg == "F" || arg == "f" ? 200 : 504, "Ok");
    } else if (verb == "PASV") {
        OpenPassive(false);
    } else if (verb == "EPSV") {
        if (arg == "ALL" || arg == "all") {
            Reply(200, "EPSV ALL ok");
        } else {
            OpenPassive(true);
        }
    } else if (verb == "PORT") {
        OpenActive(arg, false);
    } else if (verb == "EPRT") {
        OpenActive(arg, true);
    } else if (verb == "LIST") {
        List(arg, false, false);
    } else if (verb == "NLST") {
        List(arg, true, false);
    } else if (verb == "MLSD") {
        List(arg, false, true);
    } else if (verb == "MLST") {
        const std::string path = Resolve(cwd_, arg);
        struct stat st{};
        if (path.empty() || stat(Real(path).c_str(), &st) != 0) {
            Reply(550, "No such file or folder");
        } else {
            const std::string line = "250-Listing " + path + "\r\n " + ListLine(path, st, true) + "250 End\r\n";
            SendAll(control_, line.data(), line.size());
        }
    } else if (verb == "SIZE") {
        struct stat st{};
        const std::string path = Resolve(cwd_, arg);
        if (!path.empty() && stat(Real(path).c_str(), &st) == 0 && !S_ISDIR(st.st_mode)) {
            Reply(213, std::to_string(st.st_size));
        } else {
            Reply(550, "No such file");
        }
    } else if (verb == "MDTM") {
        struct stat st{};
        const std::string path = Resolve(cwd_, arg);
        if (!path.empty() && stat(Real(path).c_str(), &st) == 0) {
            char when[32];
            const std::time_t t = st.st_mtime;
            std::tm tm{};
            gmtime_r(&t, &tm);
            std::strftime(when, sizeof when, "%Y%m%d%H%M%S", &tm);
            Reply(213, when);
        } else {
            Reply(550, "No such file");
        }
    } else if (verb == "REST") {
        restart_ = std::strtoull(arg.c_str(), nullptr, 10);
        Reply(350, "Restarting at " + std::to_string(restart_));
    } else if (verb == "RETR") {
        Retrieve(Resolve(cwd_, arg));
    } else if (verb == "STOR" || verb == "APPE") {
        Store(Resolve(cwd_, arg), verb == "APPE");
    } else if (verb == "DELE") {
        const std::string path = Resolve(cwd_, arg);
        if (!path.empty() && path != "/" && unlink(Real(path).c_str()) == 0) {
            Log("Deleted %s", path.c_str());
            Reply(250, "Deleted");
        } else {
            Reply(550, "Can't delete that");
        }
    } else if (verb == "MKD" || verb == "XMKD") {
        const std::string path = Resolve(cwd_, arg);
        if (!path.empty() && path != "/" && mkdir(Real(path).c_str(), 0755) == 0) {
            Reply(257, Quote(path) + " made");
        } else {
            Reply(550, "Can't make that folder");
        }
    } else if (verb == "RMD" || verb == "XRMD") {
        const std::string path = Resolve(cwd_, arg);
        if (!path.empty() && path != "/" && rmdir(Real(path).c_str()) == 0) {
            Log("Deleted folder %s", path.c_str());
            Reply(250, "Folder deleted");
        } else {
            Reply(550, "Can't delete that folder (is it empty?)");
        }
    } else if (verb == "RNFR") {
        const std::string path = Resolve(cwd_, arg);
        struct stat st{};
        if (!path.empty() && path != "/" && stat(Real(path).c_str(), &st) == 0) {
            rename_from_ = path;
            Reply(350, "Ready for RNTO");
        } else {
            rename_from_.clear();
            Reply(550, "No such file or folder");
        }
    } else if (verb == "RNTO") {
        const std::string path = Resolve(cwd_, arg);
        if (rename_from_.empty()) {
            Reply(503, "RNFR first");
        } else if (!path.empty() && path != "/" && std::rename(Real(rename_from_).c_str(), Real(path).c_str()) == 0) {
            Log("Renamed %s to %s", rename_from_.c_str(), path.c_str());
            Reply(250, "Renamed");
        } else {
            Reply(553, "Can't rename it so");
        }
        rename_from_.clear();
    } else if (verb == "ALLO") {
        allocate_ = std::strtoull(arg.c_str(), nullptr, 10);  // ("ALLO 1234", or "ALLO 1234 R 512": the first number)
        Reply(200, "Room will be made for it");
    } else if (verb == "ABOR") {
        CloseData();
        Reply(226, "Nothing to abort");
    } else if (verb == "SITE" || verb == "HELP" || verb == "STAT") {
        Reply(verb == "HELP" ? 214 : 502, verb == "HELP" ? "See RFC 959" : "Not here");
    } else {
        Reply(502, "Command not implemented");
    }
}

// -------------------------------------------------------------------------------------- the server

void Serve(int fd, std::atomic<bool>* done) {
    {
        Session session{fd};
        session.Run();
    }
    close(fd);
    std::lock_guard lock{g_mutex};
    g_fds.erase(std::remove(g_fds.begin(), g_fds.end(), fd), g_fds.end());
    --g_clients;
    *done = true;
}

void ServerThread() {
    int listener = -1;
    bool complained = false;  // (once: it is tried again every second)
    while (!g_quit) {
        if (listener < 0) {
            listener = socket(AF_INET, SOCK_STREAM, 0);
            int yes = 1;
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(static_cast<std::uint16_t>(g_options.port));
            addr.sin_addr.s_addr = INADDR_ANY;
            if (listener < 0 || setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) != 0 ||
                bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || listen(listener, 4) != 0) {
                if (!complained) {
                    Log("Can't listen on port %d: %s", g_options.port, std::strerror(errno));
                }
                complained = true;
                if (listener >= 0) {
                    close(listener);
                }
                listener = -1;
                std::this_thread::sleep_for(std::chrono::seconds(1));
                continue;
            }
            complained = false;
            g_listening = true;
            Log("Listening on port %d", g_options.port);
        }
        pollfd waiting{listener, POLLIN, 0};
        const int ready = poll(&waiting, 1, 200);
        if (ready < 0 || (ready > 0 && (waiting.revents & (POLLERR | POLLHUP | POLLNVAL)))) {
            close(listener);  // (the network went away under it: sleep, Wi-Fi off; it starts over)
            listener = -1;
            g_listening = false;
            continue;
        }
        if (ready == 0) {
            std::lock_guard lock{g_mutex};  // (the threads of computers gone are joined as it goes)
            for (auto it = g_threads.begin(); it != g_threads.end();) {
                if (*it->done) {
                    it->thread.join();
                    it = g_threads.erase(it);
                } else {
                    ++it;
                }
            }
            continue;
        }
        const int fd = accept(listener, nullptr, nullptr);
        if (fd < 0) {
            continue;
        }
        if (g_clients >= kMostClients) {
            const char* busy = "421 Too many connections; try again later\r\n";
            SendAll(fd, busy, std::strlen(busy));
            close(fd);
            continue;
        }
        std::lock_guard lock{g_mutex};
        ++g_clients;
        g_fds.push_back(fd);
        std::unique_ptr<std::atomic<bool>> done{new std::atomic<bool>{false}};
        std::atomic<bool>* told = done.get();  // (where it is stays put as the vector moves the Worker)
        g_threads.push_back({std::thread{Serve, fd, told}, std::move(done)});
    }
    if (listener >= 0) {
        close(listener);
    }
    g_listening = false;
}

} // namespace

void Start(const Options& options) {
    if (g_running) {
        return;
    }
    Stop();
    g_options = options;
    {
        std::lock_guard lock{g_mutex};
        g_lines.clear();
    }
    g_sent = 0;
    g_received = 0;
    g_quit = false;
    g_running = true;
    g_server = std::thread{ServerThread};
}

void Stop() {
    g_quit = true;
    std::vector<Worker> threads;
    {
        std::lock_guard lock{g_mutex};
        for (const int fd : g_fds) {
            shutdown(fd, SHUT_RDWR);  // (a thread waiting on its computer would wait out its time otherwise)
        }
        threads.swap(g_threads);
    }
    if (g_server.joinable()) {
        g_server.join();
    }
    for (Worker& w : threads) {
        if (w.thread.joinable()) {
            w.thread.join();
        }
    }
    g_running = false;
    g_listening = false;
}

State Look() {
    State s;
    s.running = g_running;
    s.listening = g_listening;
    s.port = g_options.port;
    s.clients = g_clients;
    s.sent = g_sent;
    s.received = g_received;
    std::lock_guard lock{g_mutex};
    s.current = g_current;
    s.lines = g_lines;
    return s;
}

} // namespace Ftp
