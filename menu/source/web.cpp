// SPDX-License-Identifier: GPL-2.0-or-later

// The menu's web manager (web.h): an HTTP/1.1 server of its own (RFC 9110 and 9112: requests kept alive, bodies by their
// length, files by ranges), its pages (web_site.h) and the calls they make (/api/...), answered in JSON.
#include "web.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>

#include <arpa/inet.h>
#include <dirent.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>

#ifdef __SWITCH__
#include <switch.h>  // (randomGet: the system's random numbers, for the sessions' tokens)
#endif

#include "library.h"
#include "parts.h"
#include "web_site.h"

namespace Web {
namespace {

using u64 = std::uint64_t;

constexpr int kMostClients = 8;                // (a browser opens up to six connections to a site)
constexpr std::size_t kHeadMost = 16 << 10;    // A request's line and headers
constexpr std::size_t kFormMost = 256 << 10;   // A body read whole (a form, a patch file is apart)
constexpr std::size_t kPatchMost = 8 << 20;    // A patch file sent from the page
constexpr u64 kPieceMost = 64ull << 20;        // One piece of a file sent (the page sends 8 MiB)
constexpr std::size_t kBlock = 1 << 20;        // One read or write of the card
constexpr int kIdleSeconds = 120;              // A connection kept alive with nothing asked for so long is closed
constexpr u64 kFat32Part = 4294901760ull;      // (the parts a FAT32 card takes: as the menu and the companion cut them)

Options g_options;
std::thread g_server;
std::atomic<bool> g_running{false}, g_quit{false}, g_listening{false};
std::atomic<int> g_clients{0};
std::atomic<u64> g_sent{0}, g_received{0};
std::mutex g_mutex;  // (everything below)
std::vector<std::string> g_lines;
std::string g_current;
std::vector<int> g_fds;
struct Worker {
    std::thread thread;
    std::unique_ptr<std::atomic<bool>> done;
};
std::vector<Worker> g_threads;
std::vector<Game> g_library;
std::vector<CfgOption> g_cfg_options;
Events g_events;
std::set<std::string> g_sessions;
int g_failed_logins = 0;

void AddLine(const std::string& text) {
    std::lock_guard lock{g_mutex};
    if (!g_options.log_file.empty()) {
        if (std::FILE* f = std::fopen(g_options.log_file.c_str(), "a")) {
            std::fprintf(f, "%s\n", text.c_str());
            std::fclose(f);
        }
    }
    g_lines.push_back(text);
    if (g_lines.size() > 9) {
        g_lines.erase(g_lines.begin());
    }
}

__attribute__((format(printf, 1, 2))) void Log(const char* format, ...) {
    char text[600];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    AddLine(text);
}

void SetCurrent(const std::string& text) {
    std::lock_guard lock{g_mutex};
    g_current = text;
}

void Changed(bool rescan, const std::string& cfg_of = {}) {
    std::lock_guard lock{g_mutex};
    g_events.rescan = g_events.rescan || rescan;
    if (!cfg_of.empty() && std::find(g_events.cfg_changed.begin(), g_events.cfg_changed.end(), cfg_of) == g_events.cfg_changed.end()) {
        g_events.cfg_changed.push_back(cfg_of);
    }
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
        g_sent += static_cast<u64>(n);
    }
    return true;
}

void SetTimeouts(int fd, int seconds) {
    timeval tv{};
    tv.tv_sec = seconds;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof tv);
}

std::string Size(u64 bytes) { return Flow::HumanSize(bytes); }

// -------------------------------------------------------------------------------------- text

std::string Lower(std::string s) {
    for (char& ch : s) {
        if (ch >= 'A' && ch <= 'Z') {
            ch = static_cast<char>(ch - 'A' + 'a');
        }
    }
    return s;
}

std::string UrlDecode(const std::string& s) {
    std::string out;
    for (std::size_t k = 0; k < s.size(); ++k) {
        if (s[k] == '+') {
            out += ' ';
        } else if (s[k] == '%' && k + 2 < s.size() && std::isxdigit(static_cast<unsigned char>(s[k + 1])) &&
                   std::isxdigit(static_cast<unsigned char>(s[k + 2]))) {
            out += static_cast<char>(std::strtol(s.substr(k + 1, 2).c_str(), nullptr, 16));
            k += 2;
        } else {
            out += s[k];
        }
    }
    return out;
}

std::map<std::string, std::string> ParseForm(const std::string& s) {
    std::map<std::string, std::string> out;
    std::size_t at = 0;
    while (at < s.size()) {
        std::size_t amp = s.find('&', at);
        if (amp == std::string::npos) {
            amp = s.size();
        }
        const std::string pair = s.substr(at, amp - at);
        const std::size_t eq = pair.find('=');
        if (!pair.empty()) {
            out[UrlDecode(pair.substr(0, eq))] = eq == std::string::npos ? std::string{} : UrlDecode(pair.substr(eq + 1));
        }
        at = amp + 1;
    }
    return out;
}

// A JSON string (RFC 8259): what must be escaped, escaped; bytes of UTF-8 left as they are.
std::string J(const std::string& s) {
    std::string out = "\"";
    for (const unsigned char ch : s) {
        switch (ch) {
        case '"':
            out += "\\\"";
            break;
        case '\\':
            out += "\\\\";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            out += "\\r";
            break;
        case '\t':
            out += "\\t";
            break;
        default:
            if (ch < 0x20) {
                char esc[8];
                std::snprintf(esc, sizeof esc, "\\u%04x", ch);
                out += esc;
            } else {
                out += static_cast<char>(ch);
            }
        }
    }
    return out + "\"";
}
std::string J(u64 n) { return std::to_string(n); }
std::string J(bool b) { return b ? "true" : "false"; }
std::string J(const std::vector<std::string>& list) {
    std::string out = "[";
    for (std::size_t k = 0; k < list.size(); ++k) {
        out += (k ? "," : "") + J(list[k]);
    }
    return out + "]";
}

// -------------------------------------------------------------------------------------- paths

/// A path of the card the page names made plain: "/a/b", never above "/". Empty when it can't be one (a colon, a backslash
/// or a NUL in it: names the card doesn't take, and a way out of "sdmc:").
std::string CardPath(const std::string& said) {
    if (said.find(':') != std::string::npos || said.find('\\') != std::string::npos || said.find('\0') != std::string::npos) {
        return {};
    }
    std::vector<std::string> parts;
    std::size_t at = 0;
    while (at <= said.size()) {
        std::size_t slash = said.find('/', at);
        if (slash == std::string::npos) {
            slash = said.size();
        }
        const std::string part = said.substr(at, slash - at);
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

bool TitleId(const std::string& id) {
    return id.size() == 16 && id.find_first_not_of("0123456789abcdef") == std::string::npos;
}

std::string GameFolder(const std::string& id) { return std::string{Flow::kHome} + "/" + id; }

// (a name of a file or a folder, by itself: nothing that would take it elsewhere)
bool PlainName(const std::string& name) {
    return !name.empty() && name != "." && name != ".." && name.find_first_of("/\\:") == std::string::npos && name.size() < 200;
}

// (the console's keys: sent to the card from the page if the user wants, never taken from it)
bool Secret(const std::string& card_path) { return Lower(card_path) == "/switch/prod.keys" || Lower(card_path) == "/switch/title.keys"; }

bool Stat(const std::string& card_path, struct stat& st) { return stat(Flow::OnCard(card_path).c_str(), &st) == 0; }

// -------------------------------------------------------------------------------------- a request, and its answer

struct Request {
    std::string method, target, path, query;
    std::map<std::string, std::string> headers;  // (names in lower case)
    std::map<std::string, std::string> args;     // (the query's)
    u64 length{};
    bool keep_alive{true};
    std::string Arg(const std::string& key) const {
        const auto it = args.find(key);
        return it == args.end() ? std::string{} : it->second;
    }
    std::string Header(const std::string& key) const {
        const auto it = headers.find(key);
        return it == headers.end() ? std::string{} : it->second;
    }
};

class Conn {
public:
    explicit Conn(int fd) : fd_{fd} {}
    void Run();

private:
    bool ReadHead(Request& r);
    bool ReadBody(const Request& r, std::string& body, std::size_t most);
    std::size_t ReadSome(char* to, std::size_t most);
    bool Answer(int code, const std::string& type, const std::string& body, const std::string& extra = {});
    bool head_only_{};  // (a HEAD request: the answer's head alone)
    bool Json(const std::string& body, int code = 200) { return Answer(code, "application/json; charset=utf-8", body); }
    bool Error(int code, const std::string& why) { return Json("{\"error\":" + J(why) + "}", code); }
    bool Ok() { return Json("{\"ok\":true}"); }
    bool Skip(const Request& r);  // (a body not read, read and dropped, so the connection can go on)
    bool Handle(Request& r);
    bool Authed(const Request& r) const;
    bool Local() const;

    // The calls (/api/...).
    bool Login(const Request& r);
    bool Home();
    bool Games();
    bool GameInfo(const Request& r);
    bool GameCfg(const Request& r);
    bool GamePatch(const Request& r);
    bool GamePatchFile(Request& r);
    bool GameDebug(const Request& r);
    bool GameLog(const Request& r);
    bool SlotZip(const Request& r);
    bool Files(const Request& r);
    bool File(const Request& r);
    bool UploadState(const Request& r);
    bool Upload(Request& r);
    bool MakeFolder(const Request& r);
    bool Rename(const Request& r);
    bool Delete(const Request& r);

    int fd_;
    std::string buf_;   // (what was read past a request's head)
    bool close_{};
    std::string set_cookie_;
};

std::size_t Conn::ReadSome(char* to, std::size_t most) {
    if (!buf_.empty()) {
        const std::size_t n = std::min(most, buf_.size());
        std::memcpy(to, buf_.data(), n);
        buf_.erase(0, n);
        return n;
    }
    for (;;) {
        const ssize_t n = recv(fd_, to, most, 0);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return 0;
        }
        g_received += static_cast<u64>(n);
        return static_cast<std::size_t>(n);
    }
}

bool Conn::ReadHead(Request& r) {
    std::size_t end;
    while ((end = buf_.find("\r\n\r\n")) == std::string::npos) {
        if (buf_.size() > kHeadMost || g_quit) {
            return false;
        }
        char chunk[4096];
        const ssize_t n = recv(fd_, chunk, sizeof chunk, 0);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            return false;
        }
        buf_.append(chunk, static_cast<std::size_t>(n));
    }
    const std::string head = buf_.substr(0, end);
    buf_.erase(0, end + 4);
    std::size_t line_end = head.find("\r\n");
    const std::string first = head.substr(0, line_end);
    const std::size_t s1 = first.find(' '), s2 = first.rfind(' ');
    if (s1 == std::string::npos || s2 == s1) {
        return false;
    }
    r.method = first.substr(0, s1);
    r.target = first.substr(s1 + 1, s2 - s1 - 1);
    const std::string http = first.substr(s2 + 1);
    const std::size_t q = r.target.find('?');
    r.path = UrlDecode(r.target.substr(0, q));
    r.query = q == std::string::npos ? std::string{} : r.target.substr(q + 1);
    r.args = ParseForm(r.query);
    std::size_t at = line_end == std::string::npos ? head.size() : line_end + 2;
    while (at < head.size()) {
        std::size_t e = head.find("\r\n", at);
        if (e == std::string::npos) {
            e = head.size();
        }
        const std::string line = head.substr(at, e - at);
        const std::size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string value = line.substr(colon + 1);
            value.erase(0, value.find_first_not_of(' '));
            r.headers[Lower(line.substr(0, colon))] = value;
        }
        at = e + 2;
    }
    r.length = std::strtoull(r.Header("content-length").c_str(), nullptr, 10);
    const std::string connection = Lower(r.Header("connection"));
    r.keep_alive = http == "HTTP/1.1" ? connection != "close" : connection == "keep-alive";
    if (!r.Header("transfer-encoding").empty()) {
        return false;  // (no page of these sends chunked bodies)
    }
    return true;
}

bool Conn::ReadBody(const Request& r, std::string& body, std::size_t most) {
    if (r.length > most) {
        return false;
    }
    body.resize(r.length);
    std::size_t got = 0;
    while (got < r.length) {
        const std::size_t n = ReadSome(body.data() + got, r.length - got);
        if (!n) {
            return false;
        }
        got += n;
    }
    return true;
}

bool Conn::Skip(const Request& r) {
    if (r.length > kPieceMost) {
        close_ = true;  // (too much to read for nothing: the connection ends with the answer)
        return true;
    }
    char chunk[16384];
    u64 left = r.length;
    while (left) {
        const std::size_t n = ReadSome(chunk, static_cast<std::size_t>(std::min<u64>(left, sizeof chunk)));
        if (!n) {
            return false;
        }
        left -= n;
    }
    return true;
}

const char* Reason(int code) {
    switch (code) {
    case 200: return "OK";
    case 206: return "Partial Content";
    case 304: return "Not Modified";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 403: return "Forbidden";
    case 404: return "Not Found";
    case 405: return "Method Not Allowed";
    case 409: return "Conflict";
    case 413: return "Content Too Large";
    case 416: return "Range Not Satisfiable";
    case 429: return "Too Many Requests";
    case 500: return "Internal Server Error";
    case 507: return "Insufficient Storage";
    default: return "Error";
    }
}

bool Conn::Answer(int code, const std::string& type, const std::string& body, const std::string& extra) {
    std::string head = "HTTP/1.1 " + std::to_string(code) + " " + Reason(code) + "\r\n";
    head += "Content-Type: " + type + "\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
    head += "Cache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nReferrer-Policy: no-referrer\r\n";
    head += "X-Frame-Options: DENY\r\n";
    if (!set_cookie_.empty()) {
        head += set_cookie_;
        set_cookie_.clear();
    }
    head += extra;
    head += close_ ? "Connection: close\r\n\r\n" : "Connection: keep-alive\r\n\r\n";
    return SendAll(fd_, head.data(), head.size()) && (head_only_ || SendAll(fd_, body.data(), body.size()));
}

// -------------------------------------------------------------------------------------- who may ask

bool Conn::Local() const {
    if (g_options.any_address) {
        return true;
    }
    sockaddr_in peer{};
    socklen_t len = sizeof peer;
    if (getpeername(fd_, reinterpret_cast<sockaddr*>(&peer), &len) != 0 || peer.sin_family != AF_INET) {
        return false;
    }
    const std::uint32_t a = ntohl(peer.sin_addr.s_addr);
    return (a >> 24) == 10 || (a >> 20) == (172u << 4 | 1) || (a >> 16) == (192u << 8 | 168) || (a >> 16) == (169u << 8 | 254) ||
           (a >> 24) == 127;
}

std::string Cookie(const Request& r, const std::string& name) {
    const std::string all = r.Header("cookie");
    std::size_t at = 0;
    while (at < all.size()) {
        std::size_t semi = all.find(';', at);
        if (semi == std::string::npos) {
            semi = all.size();
        }
        std::string pair = all.substr(at, semi - at);
        pair.erase(0, pair.find_first_not_of(' '));
        if (pair.rfind(name + "=", 0) == 0) {
            return pair.substr(name.size() + 1);
        }
        at = semi + 1;
    }
    return {};
}

bool Conn::Authed(const Request& r) const {
    const std::string token = Cookie(r, "nx2s");
    std::lock_guard lock{g_mutex};
    return !token.empty() && g_sessions.count(token);
}

// A session's token: 128 bits from the system's own random numbers (the console's csrng; a computer's /dev/urandom), never
// from a clock, so that one can't be guessed from another or from when it was made.
std::string NewToken() {
    unsigned char bytes[16] = {};
#ifdef __SWITCH__
    randomGet(bytes, sizeof bytes);
#else
    if (std::FILE* f = std::fopen("/dev/urandom", "rb")) {
        if (std::fread(bytes, 1, sizeof bytes, f) != sizeof bytes) {
            std::memset(bytes, 0, sizeof bytes);
        }
        std::fclose(f);
    }
#endif
    char text[40];
    for (int k = 0; k < 16; ++k) {
        std::snprintf(text + 2 * k, 3, "%02x", bytes[k]);
    }
    return text;
}

// (a password compared in a time that doesn't tell how much of it was right)
bool SamePassword(const std::string& a, const std::string& b) {
    unsigned diff = a.size() != b.size();
    for (std::size_t k = 0; k < std::max(a.size(), b.size()); ++k) {
        diff |= static_cast<unsigned char>(k < a.size() ? a[k] : 0) ^ static_cast<unsigned char>(k < b.size() ? b[k] : 0);
    }
    return diff == 0;
}

// -------------------------------------------------------------------------------------- the calls

bool Conn::Login(const Request& r) {
    std::string body;
    if (!ReadBody(r, body, 4096)) {
        return Error(400, "bad request");
    }
    int failed;
    {
        std::lock_guard lock{g_mutex};
        failed = g_failed_logins;
    }
    if (failed >= 5) {
        std::this_thread::sleep_for(std::chrono::seconds(std::min(failed - 4, 10)));  // (guessing made slow)
    }
    if (!SamePassword(ParseForm(body)["password"], g_options.password)) {
        {
            std::lock_guard lock{g_mutex};
            g_failed_logins++;
        }
        Log("A wrong password was given");  // (Log takes g_mutex itself)
        return Error(401, "wrong password");
    }
    const std::string token = NewToken();
    {
        std::lock_guard lock{g_mutex};
        g_failed_logins = 0;
        if (g_sessions.size() > 32) {
            g_sessions.clear();  // (the oldest aren't known: all of them, then; each page logs in again)
        }
        g_sessions.insert(token);
    }
    Log("Logged in");
    set_cookie_ = "Set-Cookie: nx2s=" + token + "; Path=/; HttpOnly; SameSite=Strict\r\n";
    return Ok();
}

std::string FirstLines(const std::string& card_path, const char* key) {
    std::FILE* f = std::fopen(Flow::OnCard(card_path).c_str(), "rb");
    if (!f) {
        return {};
    }
    char line[512];
    std::string out;
    for (int k = 0; k < 12 && std::fgets(line, sizeof line, f); ++k) {
        std::string text = line;
        while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
            text.pop_back();
        }
        if (text.rfind(key, 0) == 0) {
            out = text.substr(std::strlen(key));
            out.erase(0, out.find_first_not_of(' '));
            break;
        }
    }
    std::fclose(f);
    return out;
}

bool Conn::Home() {
    u64 total = 0, free = 0;
    Parts::CardSpace(Flow::OnCard("/"), total, free);
    const Flow::Settings card = Flow::ReadSettings(std::string{Flow::kCache} + "/card.txt");
    std::vector<Game> games;
    {
        std::lock_guard lock{g_mutex};
        games = g_library;
    }
    std::string crashes = "[";
    std::set<std::string> seen;
    for (const Game& g : games) {
        if (g.id.empty() || !seen.insert(g.id).second) {
            continue;
        }
        struct stat st {};
        const std::string folder = GameFolder(g.id);
        const bool crash = Stat(folder + "/crash.txt", st);
        const bool running = Stat(folder + "/running", st) || false;
        if (!crash && !running) {
            continue;
        }
        struct stat cs {};
        Stat(folder + "/crash.txt", cs);
        std::string ended = crash ? FirstLines(folder + "/crash.txt", "ended:") : std::string{};
        const std::string record = crash ? FirstLines(folder + "/crash.txt", "console's record:") : std::string{};
        if (!crash) {
            ended = "the last run left no word (closed from the HOME menu, or a fault): its crash.txt is written as it next starts";
        }
        crashes += std::string{crashes.size() > 1 ? "," : ""} + "{\"id\":" + J(g.id) + ",\"title\":" + J(g.title) + ",\"ended\":" + J(ended) +
                   ",\"record\":" + J(record) + ",\"when\":" + J(static_cast<u64>(crash ? cs.st_mtime : 0)) + "}";
    }
    crashes += "]";
    const auto it = card.find("fs");
    const std::string fs = it == card.end() ? std::string{} : it->second;
    return Json("{\"version\":" + J(g_options.version) + ",\"total\":" + J(total) + ",\"free\":" + J(free) + ",\"fs\":" + J(fs) +
                ",\"games\":" + J(static_cast<u64>(games.size())) + ",\"games_folder\":" + J(g_options.games_folder) +
                ",\"crashes\":" + crashes + "}");
}

std::string GameJson(const Game& g) {
    struct stat st {};
    const bool icon = Stat(std::string{Flow::kCache} + "/" + g.id + ".jpg", st);
    return "{\"id\":" + J(g.id) + ",\"title\":" + J(g.title) + ",\"version\":" + J(g.version) + ",\"note\":" + J(g.note) + ",\"form\":" + J(g.form) +
           ",\"path\":" + J(g.path) + ",\"size\":" + J(g.size) + ",\"starts\":" + J(g.starts) + ",\"icon\":" + J(icon) + "}";
}

bool Conn::Games() {
    std::vector<Game> games;
    {
        std::lock_guard lock{g_mutex};
        games = g_library;
    }
    std::string out = "[";
    for (std::size_t k = 0; k < games.size(); ++k) {
        out += (k ? "," : "") + GameJson(games[k]);
    }
    return Json(out + "]");
}

const Game* FindGame(const std::vector<Game>& games, const std::string& id) {
    for (const Game& g : games) {
        if (g.id == id) {
            return &g;
        }
    }
    return nullptr;
}

bool Conn::GameInfo(const Request& r) {
    const std::string id = r.Arg("id");
    if (!TitleId(id)) {
        return Error(400, "no such game");
    }
    std::vector<Game> games;
    std::vector<CfgOption> options;
    {
        std::lock_guard lock{g_mutex};
        games = g_library;
        options = g_cfg_options;
    }
    const Game* g = FindGame(games, id);
    Game none;
    none.id = id;
    const std::string folder = GameFolder(id);
    std::string out = "{\"game\":" + GameJson(g ? *g : none) + ",\"folder\":" + J(folder);
    // (its settings, in the file's order)
    const Flow::Settings cfg = Flow::ReadSettings(folder + "/game.cfg");
    out += ",\"cfg\":[";
    bool first = true;
    for (const std::string& key : Flow::SettingsOrder(folder + "/game.cfg")) {
        if (const auto it = cfg.find(key); it != cfg.end()) {
            out += std::string{first ? "" : ","} + "[" + J(key) + "," + J(it->second) + "]";
            first = false;
        }
    }
    out += "],\"options\":[";
    for (std::size_t k = 0; k < options.size(); ++k) {
        const CfgOption& o = options[k];
        out += std::string{k ? "," : ""} + "{\"key\":" + J(o.key) + ",\"label\":" + J(o.label) + ",\"group\":" + J(o.group) +
               ",\"help\":" + J(o.help) + ",\"values\":" + J(o.values) + ",\"shown\":" + J(o.shown) + "}";
    }
    out += "],\"patches\":[";
    first = true;
    for (const Flow::PatchFolder& p : Flow::PatchFolders(folder + "/exefs_patches", {}, true)) {
        out += std::string{first ? "" : ","} + "{\"name\":" + J(p.name) + ",\"on\":" + J(static_cast<u64>(p.on)) + ",\"off\":" + J(static_cast<u64>(p.off)) +
               ",\"group\":" + J(p.group) + "}";
        first = false;
    }
    out += "],\"logs\":[";
    first = true;
    for (const char* name : {"crash.txt", "log.txt", "log.prev.txt", "layered-log.txt"}) {
        struct stat st {};
        if (Stat(folder + "/" + name, st)) {
            out += std::string{first ? "" : ","} + "{\"name\":" + J(std::string{name}) + ",\"size\":" + J(static_cast<u64>(st.st_size)) +
                   ",\"when\":" + J(static_cast<u64>(st.st_mtime)) + "}";
            first = false;
        }
    }
    struct stat st {};
    out += "],\"debug\":" + J(Stat(folder + "/debug", st)) + ",\"slots\":[";
    // (the game loader's slots, then LayeredFS's: each a folder of the game's)
    std::vector<std::string> slots;
    if (Stat(folder + "/save", st)) {
        slots.push_back("save");
    }
    for (const std::string& s : Flow::ListFolders(folder + "/saves")) {
        slots.push_back("saves/" + s);
    }
    if (Stat(folder + "/lfs-save", st)) {
        slots.push_back("lfs-save");
    }
    for (const std::string& s : Flow::ListFolders(folder + "/lfs-saves")) {
        slots.push_back("lfs-saves/" + s);
    }
    for (std::size_t k = 0; k < slots.size(); ++k) {
        out += (k ? "," : "") + J(slots[k]);
    }
    return Json(out + "]}");
}

bool Conn::GameCfg(const Request& r) {
    const std::string id = r.Arg("id");
    std::string body;
    if (!TitleId(id) || !ReadBody(r, body, kFormMost)) {
        return Error(400, "bad request");
    }
    // (each field "set.<key>": its value; empty, the key taken away. The keys not named stay as they are)
    const std::string path = GameFolder(id) + "/game.cfg";
    Flow::Settings cfg = Flow::ReadSettings(path);
    int n = 0;
    for (const auto& [field, value] : ParseForm(body)) {
        if (field.rfind("set.", 0) != 0) {
            continue;
        }
        const std::string key = field.substr(4);
        if (key.empty() || key.find_first_of("=\n\r#") != std::string::npos || value.find_first_of("\n\r") != std::string::npos) {
            return Error(400, "a setting's name or value can't be written: " + key);
        }
        cfg[key] = value;
        ++n;
    }
    Flow::MakeFolders(GameFolder(id));
    if (!Flow::WriteSettings(path, cfg)) {
        return Error(500, "could not write " + path);
    }
    Log("%s: %d settings written", path.c_str(), n);
    Changed(false, id);
    return Ok();
}

bool Conn::GamePatch(const Request& r) {
    const std::string id = r.Arg("id"), name = r.Arg("folder");
    if (!TitleId(id) || !Skip(r)) {
        return Error(400, "bad request");
    }
    for (const Flow::PatchFolder& p : Flow::PatchFolders(GameFolder(id) + "/exefs_patches", {}, true)) {
        if (p.name == name) {
            std::string why;
            if (!Flow::SwitchPatches(p, r.Arg("on") == "1", why)) {
                return Error(500, why);
            }
            Log("%s: patches %s turned %s", id.c_str(), name.empty() ? "(loose)" : name.c_str(), r.Arg("on") == "1" ? "on" : "off");
            Changed(false, id);
            return Ok();
        }
    }
    return Error(404, "no such patch folder");
}

bool Conn::GamePatchFile(Request& r) {
    const std::string id = r.Arg("id"), folder = r.Arg("folder"), name = r.Arg("name");
    const std::string low = Lower(name);
    const bool kind = low.size() > 4 && (low.rfind(".ips") == low.size() - 4 || low.rfind(".ips32") == low.size() - 6 ||
                                         low.rfind(".pchtxt") == low.size() - 7 || low == "group.txt");
    if (!TitleId(id) || !PlainName(folder) || folder[0] == '.' || !PlainName(name) || !kind) {
        Skip(r);
        return Error(400, "a patch is a .ips, .ips32 or .pchtxt file, in a folder of a plain name");
    }
    std::string body;
    if (!ReadBody(r, body, kPatchMost)) {
        close_ = true;
        return Error(413, "too large for a patch");
    }
    const std::string dir = GameFolder(id) + "/exefs_patches/" + folder;
    Flow::MakeFolders(dir);
    std::FILE* f = std::fopen(Flow::OnCard(dir + "/" + name).c_str(), "wb");
    bool ok = f && std::fwrite(body.data(), 1, body.size(), f) == body.size();
    if (f && std::fclose(f) != 0) {
        ok = false;
    }
    if (!ok) {
        std::remove(Flow::OnCard(dir + "/" + name).c_str());
        return Error(500, "could not write " + dir + "/" + name);
    }
    Log("%s/%s received (%s)", dir.c_str(), name.c_str(), Size(body.size()).c_str());
    Changed(false, id);
    return Ok();
}

bool Conn::GameDebug(const Request& r) {
    const std::string id = r.Arg("id");
    if (!TitleId(id) || !Skip(r)) {
        return Error(400, "bad request");
    }
    const std::string path = GameFolder(id) + "/debug";
    if (r.Arg("on") == "1") {
        Flow::MakeFolders(GameFolder(id));
        if (std::FILE* f = std::fopen(Flow::OnCard(path).c_str(), "wb")) {
            std::fclose(f);
        } else {
            return Error(500, "could not write " + path);
        }
    } else {
        std::remove(Flow::OnCard(path).c_str());
    }
    Changed(false, id);
    return Ok();
}

// A file of the card sent as it is, whole or the range asked (RFC 9110's Range: one range of bytes).
bool SendFile(int fd, const std::string& card_path, const Request& r, const std::string& type, bool attachment, bool& close) {
    std::FILE* f = std::fopen(Flow::OnCard(card_path).c_str(), "rb");
    struct stat st {};
    if (!f || fstat(fileno(f), &st) != 0) {
        if (f) {
            std::fclose(f);
        }
        const std::string body = "{\"error\":\"not found\"}";
        const std::string head = "HTTP/1.1 404 Not Found\r\nContent-Type: application/json\r\nContent-Length: " + std::to_string(body.size()) + "\r\n\r\n";
        return SendAll(fd, head.data(), head.size()) && SendAll(fd, body.data(), body.size());
    }
    const u64 size = static_cast<u64>(st.st_size);
    u64 from = 0, to = size ? size - 1 : 0;
    int code = 200;
    const std::string range = r.Header("range");
    if (range.rfind("bytes=", 0) == 0 && range.find(',') == std::string::npos) {
        const std::string spec = range.substr(6);
        const std::size_t dash = spec.find('-');
        if (dash != std::string::npos) {
            if (dash == 0) {  // (the last N bytes)
                const u64 n = std::strtoull(spec.c_str() + 1, nullptr, 10);
                from = n >= size ? 0 : size - n;
            } else {
                from = std::strtoull(spec.substr(0, dash).c_str(), nullptr, 10);
                if (dash + 1 < spec.size()) {
                    to = std::min(to, static_cast<u64>(std::strtoull(spec.c_str() + dash + 1, nullptr, 10)));
                }
            }
            if (from >= size || from > to) {
                std::fclose(f);
                const std::string head = "HTTP/1.1 416 Range Not Satisfiable\r\nContent-Range: bytes */" + std::to_string(size) + "\r\nContent-Length: 0\r\n\r\n";
                return SendAll(fd, head.data(), head.size());
            }
            code = 206;
        }
    }
    const u64 length = size ? to - from + 1 : 0;
    std::string name = card_path.substr(card_path.rfind('/') + 1);
    for (char& ch : name) {
        if (ch == '"' || static_cast<unsigned char>(ch) < 0x20) {
            ch = '_';
        }
    }
    std::string head = std::string{"HTTP/1.1 "} + (code == 206 ? "206 Partial Content" : "200 OK") + "\r\nContent-Type: " + type +
                       "\r\nContent-Length: " + std::to_string(length) + "\r\nAccept-Ranges: bytes\r\nCache-Control: no-store\r\n" +
                       "X-Content-Type-Options: nosniff\r\n";
    if (code == 206) {
        head += "Content-Range: bytes " + std::to_string(from) + "-" + std::to_string(to) + "/" + std::to_string(size) + "\r\n";
    }
    if (attachment) {
        head += "Content-Disposition: attachment; filename=\"" + name + "\"\r\n";
    }
    head += close ? "Connection: close\r\n\r\n" : "Connection: keep-alive\r\n\r\n";
    bool ok = SendAll(fd, head.data(), head.size());
    if (ok && r.method != "HEAD") {
        std::fseek(f, static_cast<long>(from), SEEK_SET);
        static thread_local std::vector<char> block(kBlock);
        u64 left = length;
        while (ok && left) {
            const std::size_t n = std::fread(block.data(), 1, static_cast<std::size_t>(std::min<u64>(left, kBlock)), f);
            if (!n) {
                ok = false;
                break;
            }
            ok = SendAll(fd, block.data(), n);
            left -= n;
        }
        if (left) {
            close = true;  // (a body cut short: the connection can't go on)
        }
    }
    std::fclose(f);
    return ok;
}

bool Conn::GameLog(const Request& r) {
    const std::string id = r.Arg("id"), name = r.Arg("name");
    if (!TitleId(id) || (name != "crash.txt" && name != "log.txt" && name != "log.prev.txt" && name != "layered-log.txt")) {
        return Error(400, "bad request");
    }
    return SendFile(fd_, GameFolder(id) + "/" + name, r, "text/plain; charset=utf-8", r.Arg("dl") == "1", close_);
}

// ---- a .zip made as it is sent (APPNOTE 6.3: "stored", each file's sizes and CRC after it, in a data descriptor)

std::uint32_t Crc32(std::uint32_t crc, const unsigned char* data, std::size_t n) {
    static std::uint32_t table[256];
    static std::once_flag once;
    std::call_once(once, [] {
        for (std::uint32_t k = 0; k < 256; ++k) {
            std::uint32_t c = k;
            for (int b = 0; b < 8; ++b) {
                c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            }
            table[k] = c;
        }
    });
    crc = ~crc;
    for (std::size_t k = 0; k < n; ++k) {
        crc = table[(crc ^ data[k]) & 0xFF] ^ (crc >> 8);
    }
    return ~crc;
}

void Le(std::string& to, u64 v, int bytes) {
    for (int k = 0; k < bytes; ++k) {
        to += static_cast<char>((v >> (8 * k)) & 0xFF);
    }
}

void ListAll(const std::string& card_dir, const std::string& rel, std::vector<std::string>& out) {
    std::vector<std::string> files;
    const std::vector<std::string> dirs = Flow::ListFolders(card_dir, &files);
    for (const std::string& f : files) {
        out.push_back(rel + f);
    }
    for (const std::string& d : dirs) {
        ListAll(card_dir + "/" + d, rel + d + "/", out);
    }
}

bool Conn::SlotZip(const Request& r) {
    const std::string id = r.Arg("id"), slot = r.Arg("slot");
    const bool known = slot == "save" || slot == "lfs-save" ||
                       ((slot.rfind("saves/", 0) == 0 || slot.rfind("lfs-saves/", 0) == 0) && PlainName(slot.substr(slot.find('/') + 1)));
    if (!TitleId(id) || !known) {
        return Error(400, "bad request");
    }
    const std::string dir = GameFolder(id) + "/" + slot;
    std::vector<std::string> files;
    ListAll(dir, "", files);
    std::string name = id + "-" + slot + ".zip";
    std::replace(name.begin(), name.end(), '/', '-');
    close_ = true;  // (its length isn't known before: the connection's end is the body's)
    const std::string head = "HTTP/1.1 200 OK\r\nContent-Type: application/zip\r\nContent-Disposition: attachment; filename=\"" + name +
                             "\"\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n";
    if (!SendAll(fd_, head.data(), head.size())) {
        return false;
    }
    struct Entry {
        std::string name;
        std::uint32_t crc;
        u64 size, offset;
    };
    std::vector<Entry> entries;
    u64 offset = 0;
    std::vector<unsigned char> block(kBlock);
    for (const std::string& rel : files) {
        std::FILE* f = std::fopen(Flow::OnCard(dir + "/" + rel).c_str(), "rb");
        if (!f) {
            continue;
        }
        std::string local;
        Le(local, 0x04034b50, 4);
        Le(local, 20, 2);       // (version needed)
        Le(local, 1 << 3 | 1 << 11, 2);  // (sizes after the data; names in UTF-8)
        Le(local, 0, 2);        // (stored)
        Le(local, 0, 4);        // (time and date: none)
        Le(local, 0, 12);       // (crc, sizes: in the descriptor)
        Le(local, rel.size(), 2);
        Le(local, 0, 2);
        local += rel;
        if (!SendAll(fd_, local.data(), local.size())) {
            std::fclose(f);
            return false;
        }
        std::uint32_t crc = 0;
        u64 size = 0;
        std::size_t n;
        while ((n = std::fread(block.data(), 1, block.size(), f)) > 0) {
            crc = Crc32(crc, block.data(), n);
            size += n;
            if (!SendAll(fd_, block.data(), n)) {
                std::fclose(f);
                return false;
            }
        }
        std::fclose(f);
        std::string desc;
        Le(desc, 0x08074b50, 4);
        Le(desc, crc, 4);
        Le(desc, size, 4);
        Le(desc, size, 4);
        if (!SendAll(fd_, desc.data(), desc.size())) {
            return false;
        }
        entries.push_back({rel, crc, size, offset});
        offset += local.size() + size + desc.size();
    }
    std::string central;
    for (const Entry& e : entries) {
        Le(central, 0x02014b50, 4);
        Le(central, 20, 2);
        Le(central, 20, 2);
        Le(central, 1 << 3 | 1 << 11, 2);
        Le(central, 0, 2);
        Le(central, 0, 4);
        Le(central, e.crc, 4);
        Le(central, e.size, 4);
        Le(central, e.size, 4);
        Le(central, e.name.size(), 2);
        Le(central, 0, 2);
        Le(central, 0, 2);
        Le(central, 0, 2);
        Le(central, 0, 2);
        Le(central, 0, 4);
        Le(central, e.offset, 4);
        central += e.name;
    }
    std::string end;
    Le(end, 0x06054b50, 4);
    Le(end, 0, 4);
    Le(end, entries.size(), 2);
    Le(end, entries.size(), 2);
    Le(end, central.size(), 4);
    Le(end, offset, 4);
    Le(end, 0, 2);
    Log("%s sent as a .zip (%zu files)", dir.c_str(), entries.size());
    return SendAll(fd_, central.data(), central.size()) && SendAll(fd_, end.data(), end.size());
}

// ---- the card's files

bool Conn::Files(const Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    if (path.empty()) {
        return Error(400, "bad path");
    }
    DIR* dir = opendir(Flow::OnCard(path).c_str());
    if (!dir) {
        return Error(404, "no such folder");
    }
    struct Item {
        std::string name;
        bool folder;
        u64 size, when;
    };
    std::vector<Item> items;
    while (dirent* e = readdir(dir)) {
        const std::string name = e->d_name;
        if (name == "." || name == "..") {
            continue;
        }
        struct stat st {};
        const std::string full = (path == "/" ? "" : path) + "/" + name;
        if (!Stat(full, st)) {
            continue;
        }
        items.push_back({name, S_ISDIR(st.st_mode), static_cast<u64>(st.st_size), static_cast<u64>(st.st_mtime)});
    }
    closedir(dir);
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return a.folder != b.folder ? a.folder : Lower(a.name) < Lower(b.name);
    });
    std::string out = "{\"path\":" + J(path) + ",\"items\":[";
    for (std::size_t k = 0; k < items.size(); ++k) {
        const Item& i = items[k];
        out += std::string{k ? "," : ""} + "{\"name\":" + J(i.name) + ",\"folder\":" + J(i.folder) + ",\"size\":" + J(i.size) +
               ",\"when\":" + J(i.when) + "}";
    }
    return Json(out + "]}");
}

bool Conn::File(const Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    if (path.empty() || path == "/") {
        return Error(400, "bad path");
    }
    if (Secret(path)) {
        return Error(403, "the console's keys are never sent from the card");
    }
    return SendFile(fd_, path, r, "application/octet-stream", true, close_);
}

// A file sent from the page in pieces: each at its place (offset), into <path>.part, made <path> when the last one is in. A
// piece that isn't where the file is up to is refused with how much there is (409), and the page goes on from there: so a send
// cut short (the page closed, the network gone) goes on where it was.
bool Conn::UploadState(const Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    if (path.empty() || path == "/") {
        return Error(400, "bad path");
    }
    struct stat st {};
    if (Stat(path, st)) {
        return Json("{\"have\":" + J(static_cast<u64>(st.st_size)) + ",\"done\":true}");
    }
    const u64 have = Stat(path + ".part", st) ? static_cast<u64>(st.st_size) : 0;
    return Json("{\"have\":" + J(have) + ",\"done\":false}");
}

bool Conn::Upload(Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    const u64 offset = std::strtoull(r.Arg("offset").c_str(), nullptr, 10);
    const u64 total = std::strtoull(r.Arg("total").c_str(), nullptr, 10);
    const std::string fs = Flow::ReadSettings(std::string{Flow::kCache} + "/card.txt")["fs"];
    if (path.empty() || path == "/" || r.length > kPieceMost || offset + r.length > total || (fs == "fat32" && total > kFat32Part)) {
        Skip(r);
        return Error(400, total > kFat32Part ? "a FAT32 card takes no file this large: send it in parts" : "bad request");
    }
    struct stat st {};
    if (Stat(path, st)) {
        Skip(r);
        return Error(409, "there is a file of that name already: nothing is written over");
    }
    const std::string part = path + ".part";
    const u64 have = Stat(part, st) ? static_cast<u64>(st.st_size) : 0;
    if (have != offset) {
        Skip(r);
        return Json("{\"error\":\"not where the file is up to\",\"have\":" + J(have) + "}", 409);
    }
    if (offset == 0) {
        u64 card_total = 0, card_free = 0;
        Parts::CardSpace(Flow::OnCard("/"), card_total, card_free);
        if (card_total && total > card_free) {
            Skip(r);
            return Error(507, "the card has " + Size(card_free) + " free; this file is " + Size(total));
        }
        const std::size_t slash = path.rfind('/');
        if (slash > 0) {
            Flow::MakeFolders(path.substr(0, slash));
        }
    }
    std::FILE* f = std::fopen(Flow::OnCard(part).c_str(), offset ? "ab" : "wb");
    if (!f) {
        Skip(r);
        return Error(500, "could not write " + part);
    }
    std::vector<char> block(kBlock);
    u64 left = r.length;
    bool ok = true;
    while (left && ok) {
        const std::size_t n = ReadSome(block.data(), static_cast<std::size_t>(std::min<u64>(left, block.size())));
        if (!n) {
            ok = false;
            break;
        }
        ok = std::fwrite(block.data(), 1, n, f) == n;
        left -= n;
    }
    if (std::fclose(f) != 0) {
        ok = false;
    }
    if (!ok) {
        close_ = true;
        // (what didn't reach the card is cut away, so the next piece goes on from what is there)
        if (Stat(part, st) && static_cast<u64>(st.st_size) > offset) {
            truncate(Flow::OnCard(part).c_str(), static_cast<off_t>(offset));
        }
        return Error(500, "the piece was cut short (the network, or the card is full)");
    }
    const u64 now = offset + r.length;
    SetCurrent("Receiving " + path + " (" + Size(now) + " of " + Size(total) + ")");
    if (now == total) {
        if (std::rename(Flow::OnCard(part).c_str(), Flow::OnCard(path).c_str()) != 0) {
            return Error(500, "could not rename " + part);
        }
        SetCurrent({});
        Log("%s received (%s)", path.c_str(), Size(total).c_str());
        Changed(true);
    }
    return Json("{\"have\":" + J(now) + ",\"done\":" + J(now == total) + "}");
}

bool Conn::MakeFolder(const Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    if (path.empty() || path == "/" || !Skip(r)) {
        return Error(400, "bad path");
    }
    Flow::MakeFolders(path);
    struct stat st {};
    if (!Stat(path, st)) {
        return Error(500, "could not make " + path);
    }
    Log("%s made", path.c_str());
    return Ok();
}

bool Conn::Rename(const Request& r) {
    const std::string from = CardPath(r.Arg("from")), to = CardPath(r.Arg("to"));
    struct stat st {};
    if (from.empty() || to.empty() || from == "/" || to == "/" || !Skip(r)) {
        return Error(400, "bad path");
    }
    if (Stat(to, st)) {
        return Error(409, "there is something of that name already");
    }
    if (std::rename(Flow::OnCard(from).c_str(), Flow::OnCard(to).c_str()) != 0) {
        return Error(500, std::string{"could not rename: "} + std::strerror(errno));
    }
    Log("%s renamed %s", from.c_str(), to.c_str());
    Changed(true);
    return Ok();
}

bool Conn::Delete(const Request& r) {
    const std::string path = CardPath(r.Arg("path"));
    // (never the card's top, nor its own folders as a whole: a game's folder or a file in them, yes)
    static const char* const kKept[] = {"/", "/nx2-flow", "/switch", "/atmosphere", "/kaihen", "/nx2"};
    struct stat st {};
    if (path.empty() || std::find_if(std::begin(kKept), std::end(kKept), [&](const char* k) { return Lower(path) == k; }) != std::end(kKept) ||
        !Skip(r)) {
        return Error(400, "this can't be deleted from here");
    }
    if (!Stat(path, st)) {
        return Error(404, "not found");
    }
    const bool ok = S_ISDIR(st.st_mode) ? Flow::RemoveFolder(path) : std::remove(Flow::OnCard(path).c_str()) == 0;
    if (!ok) {
        return Error(500, "not all of it could be deleted");
    }
    Log("%s deleted", path.c_str());
    Changed(true);
    return Ok();
}

// -------------------------------------------------------------------------------------- what is asked, to whom

bool Conn::Handle(Request& r) {
    const bool changes = r.method == "POST" || r.method == "PUT" || r.method == "DELETE";
    if (!Local()) {
        close_ = true;
        return Error(403, "only a local network's computers are answered");
    }
    // (the page itself, for anyone of the network: what it shows without a session is the login)
    if ((r.method == "GET" || r.method == "HEAD") && (r.path == "/" || r.path == "/index.html" || r.path == "/app.js" || r.path == "/app.css")) {
        const SiteFile* page = nullptr;
        for (const SiteFile& f : kSiteFiles) {
            if (r.path == f.path || (r.path == "/index.html" && std::string{f.path} == "/")) {
                page = &f;
            }
        }
        if (!page) {
            return Error(404, "not found");
        }
        return Answer(200, page->type, std::string(page->data, page->size),
                      std::string{"Content-Security-Policy: default-src 'self'; img-src 'self' data:; style-src 'self'; script-src 'self'; "
                                  "frame-ancestors 'none'\r\n"});
    }
    if (r.path.rfind("/api/", 0) != 0) {
        Skip(r);
        return Error(404, "not found");
    }
    if (changes && r.Header("x-nx2") != "1") {
        Skip(r);
        return Error(403, "missing X-Nx2");
    }
    const std::string call = r.path.substr(5);
    if (call == "hello") {
        Skip(r);
        return Json("{\"authed\":" + J(Authed(r)) + ",\"version\":" + J(g_options.version) + "}");
    }
    if (call == "login" && r.method == "POST") {
        return Login(r);
    }
    if (!Authed(r)) {
        Skip(r);
        return Error(401, "log in first");
    }
    if (call == "logout" && r.method == "POST") {
        Skip(r);
        std::lock_guard lock{g_mutex};
        g_sessions.erase(Cookie(r, "nx2s"));
        set_cookie_ = "Set-Cookie: nx2s=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict\r\n";
        return Json("{\"ok\":true}");
    }
    if (r.method == "GET" || r.method == "HEAD") {
        Skip(r);
        if (call == "home") return Home();
        if (call == "games") return Games();
        if (call == "game") return GameInfo(r);
        if (call == "game/log") return GameLog(r);
        if (call == "game/slot.zip") return SlotZip(r);
        if (call == "icon") {
            const std::string id = r.Arg("id");
            if (!TitleId(id)) {
                return Error(400, "bad request");
            }
            return SendFile(fd_, std::string{Flow::kCache} + "/" + id + ".jpg", r, "image/jpeg", false, close_);
        }
        if (call == "files") return Files(r);
        if (call == "file") return File(r);
        if (call == "upload") return UploadState(r);
        return Error(404, "no such call");
    }
    if (call == "game/cfg" && r.method == "POST") return GameCfg(r);
    if (call == "game/patch" && r.method == "POST") return GamePatch(r);
    if (call == "game/patchfile" && r.method == "PUT") return GamePatchFile(r);
    if (call == "game/debug" && r.method == "POST") return GameDebug(r);
    if (call == "upload" && r.method == "PUT") return Upload(r);
    if (call == "mkdir" && r.method == "POST") return MakeFolder(r);
    if (call == "rename" && r.method == "POST") return Rename(r);
    if (call == "delete" && r.method == "POST") return Delete(r);
    Skip(r);
    return Error(405, "no such call");
}

void Conn::Run() {
    SetTimeouts(fd_, kIdleSeconds);
    while (!g_quit && !close_) {
        Request r;
        if (!ReadHead(r)) {
            return;
        }
        close_ = !r.keep_alive;
        head_only_ = r.method == "HEAD";
        if (!Handle(r)) {
            return;
        }
    }
}

// -------------------------------------------------------------------------------------- the server

void Serve(int fd, std::atomic<bool>* done) {
    {
        Conn conn{fd};
        conn.Run();
    }
    close(fd);
    std::lock_guard lock{g_mutex};
    g_fds.erase(std::remove(g_fds.begin(), g_fds.end(), fd), g_fds.end());
    --g_clients;
    *done = true;
}

void ServerThread() {
    int listener = -1;
    bool complained = false;
    while (!g_quit) {
        if (listener < 0) {
            listener = socket(AF_INET, SOCK_STREAM, 0);
            int yes = 1;
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons(static_cast<std::uint16_t>(g_options.port));
            addr.sin_addr.s_addr = INADDR_ANY;
            if (listener < 0 || setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes) != 0 ||
                bind(listener, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0 || listen(listener, 8) != 0) {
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
            close(listener);
            listener = -1;
            g_listening = false;
            continue;
        }
        if (ready == 0) {
            std::lock_guard lock{g_mutex};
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
            const char* busy = "HTTP/1.1 503 Service Unavailable\r\nContent-Length: 0\r\nConnection: close\r\n\r\n";
            SendAll(fd, busy, std::strlen(busy));
            close(fd);
            continue;
        }
        std::lock_guard lock{g_mutex};
        ++g_clients;
        g_fds.push_back(fd);
        std::unique_ptr<std::atomic<bool>> done{new std::atomic<bool>{false}};
        std::atomic<bool>* told = done.get();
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
        g_sessions.clear();  // (a new password, or a new start: every page logs in again)
        g_failed_logins = 0;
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
            shutdown(fd, SHUT_RDWR);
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

void SetLibrary(std::vector<Game> games) {
    std::lock_guard lock{g_mutex};
    g_library = std::move(games);
}

void SetCfgOptions(std::vector<CfgOption> options) {
    std::lock_guard lock{g_mutex};
    g_cfg_options = std::move(options);
}

Events TakeEvents() {
    std::lock_guard lock{g_mutex};
    Events e = std::move(g_events);
    g_events = {};
    return e;
}

} // namespace Web
