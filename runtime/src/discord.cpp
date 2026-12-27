#include "gru/discord.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#ifdef _WIN32
#include <windows.h>
#else
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace gru {
namespace {
using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

// The Application ID of the Discord application whose name Discord shows after "Playing". It is public (it is in every presence a game sends), not a secret.
constexpr const char* kAppId = "1586552777633435720";
constexpr const char* kLargeImage = "gameicon";                  // name of a picture uploaded under Rich Presence > Art Assets; none uploaded: no picture
constexpr const char* kLargeText = "Gold Run: Unleashed";
constexpr const char* kSmallImage = "unleashedicon";   // the small picture in the corner of the big one
constexpr const char* kSmallText = "Gold Run: Unleashed";
constexpr const char* kGameName = "Gold Run: Unleashed";   // shown as the game name (the Discord application itself cannot have a colon in its name)
constexpr const char* kButtonLabel = "Join the Discord";
constexpr const char* kButtonUrl = "https://discord.gg/qMBw89yzd2";
constexpr int kUpdateEveryMs = 15000;                         // Discord accepts one presence update every 15 seconds
constexpr int kRetryEveryMs = 15000;                          // while Discord is not running

enum Op : uint32_t { kHandshake = 0, kFrame = 1, kClose = 2, kPing = 3, kPong = 4 };

// One connection to the Discord app: a named pipe on Windows, a socket in the runtime folder elsewhere (only the tests use that).
class Link {
public:
    ~Link() { close(); }
    bool connected() const {
#ifdef _WIN32
        return h_ != INVALID_HANDLE_VALUE;
#else
        return fd_ >= 0;
#endif
    }
    bool open() {
        for (int i = 0; i < 10; i++) {
#ifdef _WIN32
            char name[64]; std::snprintf(name, sizeof name, "\\\\.\\pipe\\discord-ipc-%d", i);
            h_ = CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h_ != INVALID_HANDLE_VALUE) return true;
#else
            for (const char* env : {"XDG_RUNTIME_DIR", "TMPDIR", "TMP", "TEMP"}) {
                const char* dir = std::getenv(env); if (!dir || !*dir) continue;
                if (try_socket(std::string(dir) + "/discord-ipc-" + std::to_string(i))) return true;
            }
            if (try_socket("/tmp/discord-ipc-" + std::to_string(i))) return true;
#endif
        }
        return false;
    }
    void close() {
#ifdef _WIN32
        if (h_ != INVALID_HANDLE_VALUE) { CloseHandle(h_); h_ = INVALID_HANDLE_VALUE; }
#else
        if (fd_ >= 0) { ::close(fd_); fd_ = -1; }
#endif
    }
    bool write_all(const void* data, size_t n) {
        const char* p = static_cast<const char*>(data);
        while (n > 0) {
#ifdef _WIN32
            DWORD w = 0; if (!WriteFile(h_, p, DWORD(n), &w, nullptr) || w == 0) return false;
#else
            ssize_t w = ::send(fd_, p, n, MSG_NOSIGNAL); if (w <= 0) return false;
#endif
            p += w; n -= size_t(w);
        }
        return true;
    }
    // Reads exactly n bytes. timeout_ms 0: only what is already there. Returns 1 for all of it, 0 for nothing there yet, -1 when the connection is gone or broke in the middle.
    int read_exact(void* out, size_t n, int timeout_ms) {
        char* p = static_cast<char*>(out); size_t got = 0; auto end = Clock::now() + std::chrono::milliseconds(timeout_ms);
        while (got < n) {
            size_t ready = 0;
#ifdef _WIN32
            DWORD avail = 0; if (!PeekNamedPipe(h_, nullptr, 0, nullptr, &avail, nullptr)) return -1;
            ready = avail;
#else
            pollfd pf{fd_, POLLIN, 0}; int r = ::poll(&pf, 1, 0);
            if (r < 0) return -1;
            if (r > 0) { if (pf.revents & POLLIN) ready = n - got; else if (pf.revents & (POLLHUP | POLLERR)) return -1; }
#endif
            if (ready > 0) {
#ifdef _WIN32
                DWORD r = 0; if (!ReadFile(h_, p + got, DWORD(std::min<size_t>(ready, n - got)), &r, nullptr) || r == 0) return -1;
                if (got == 0) end = std::max(end, Clock::now() + std::chrono::milliseconds(2000));   // a frame has begun: give the rest of it a moment to arrive
                got += r;
#else
                ssize_t r = ::recv(fd_, p + got, n - got, 0); if (r <= 0) return -1;
                if (got == 0) end = std::max(end, Clock::now() + std::chrono::milliseconds(2000));
                got += size_t(r);
#endif
                continue;
            }
            if (Clock::now() >= end) return got == 0 ? 0 : -1;
#ifdef _WIN32
            Sleep(10);
#else
            ::usleep(10000);
#endif
        }
        return 1;
    }

private:
#ifdef _WIN32
    HANDLE h_ = INVALID_HANDLE_VALUE;
#else
    int fd_ = -1;
    bool try_socket(const std::string& path) {
        int fd = ::socket(AF_UNIX, SOCK_STREAM, 0); if (fd < 0) return false;
        sockaddr_un a{}; a.sun_family = AF_UNIX; if (path.size() >= sizeof a.sun_path) { ::close(fd); return false; }
        std::strcpy(a.sun_path, path.c_str());
        if (::connect(fd, reinterpret_cast<sockaddr*>(&a), sizeof a) != 0) { ::close(fd); return false; }
        fd_ = fd; return true;
    }
#endif
};

bool send_frame(Link& l, uint32_t op, const std::string& body) {
    std::string out(8, '\0'); const uint32_t len = uint32_t(body.size());
    for (int i = 0; i < 4; i++) { out[size_t(i)] = char((op >> (8 * i)) & 0xff); out[size_t(4 + i)] = char((len >> (8 * i)) & 0xff); }
    out += body;
    return l.write_all(out.data(), out.size());
}
// 1: a frame was read, 0: none waiting, -1: the connection is gone
int read_frame(Link& l, uint32_t& op, std::string& body, int timeout_ms) {
    unsigned char h[8]; int r = l.read_exact(h, 8, timeout_ms); if (r <= 0) return r;
    op = h[0] | (h[1] << 8) | (h[2] << 16) | (uint32_t(h[3]) << 24); const uint32_t len = h[4] | (h[5] << 8) | (h[6] << 16) | (uint32_t(h[7]) << 24);
    if (len > (1u << 20)) return -1;   // not something Discord sends
    body.assign(len, '\0'); if (len == 0) return 1;
    return l.read_exact(body.data(), len, 2000) == 1 ? 1 : -1;
}

int this_pid() {
#ifdef _WIN32
    return int(GetCurrentProcessId());
#else
    return int(::getpid());
#endif
}
std::string next_nonce() { static unsigned n = 0; return "gru-" + std::to_string(++n); }
}  // namespace

const char* Discord::text(Presence p) {
    switch (p) { case Presence::Menus: return "In the menus"; case Presence::Characters: return "Choosing a character"; case Presence::Run: return "In a run"; }
    return "Playing";
}

std::string Discord::frame_activity(Presence p, const std::string& state, int64_t started, int pid, const std::string& nonce) {
    json activity = {{"name", kGameName}, {"details", text(p)}, {"timestamps", {{"start", started}}}, {"assets", {{"large_image", kLargeImage}, {"large_text", kLargeText}, {"small_image", kSmallImage}, {"small_text", kSmallText}}},
                     {"buttons", json::array({{{"label", kButtonLabel}, {"url", kButtonUrl}}})}};
    if (!state.empty()) activity["state"] = state;
    return json{{"cmd", "SET_ACTIVITY"}, {"args", {{"pid", pid}, {"activity", activity}}}, {"nonce", nonce}}.dump();
}

Discord::Discord(std::string app_id) : app_id_(app_id.empty() ? std::string(kAppId) : std::move(app_id)) {
    enabled_ = !app_id_.empty() && app_id_ != "0";
    started_ = int64_t(std::time(nullptr));
    if (!enabled_) { std::fprintf(stderr, "[discord] presence is off: no application ID is set in this build\n"); return; }
    thread_ = std::thread([this] { work(); });
}

Discord::~Discord() {
    if (!thread_.joinable()) return;
    { std::lock_guard<std::mutex> lk(m_); stop_ = true; } cv_.notify_all();
#ifdef _WIN32
    // Normally the thread ends within a moment. If Discord stopped listening in the middle of a write, free it rather than leave the game's window hanging on exit.
    { std::unique_lock<std::mutex> lk(m_); if (!cv_.wait_for(lk, std::chrono::milliseconds(1500), [this] { return done_; })) { if (thread_handle_) CancelSynchronousIo(thread_handle_); } }
#endif
    thread_.join();
#ifdef _WIN32
    if (thread_handle_) CloseHandle(thread_handle_);
#endif
}

void Discord::set(Presence p, const std::string& state) {
    if (!enabled_) return;
    std::lock_guard<std::mutex> lk(m_);
    if (!have_ || p != want_ || state != want_state_) { have_ = true; want_ = p; want_state_ = state; dirty_ = true; cv_.notify_all(); }
}

void Discord::work() {
#ifdef _WIN32
    { HANDLE self = nullptr; if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &self, 0, FALSE, DUPLICATE_SAME_ACCESS)) { std::lock_guard<std::mutex> lk(m_); thread_handle_ = self; } }
#endif
    Link link; bool connected = false; Clock::time_point last_try{}, last_sent{}; bool tried = false, sent_any = false; Presence shown = Presence::Menus; int fails = 0;
    auto stopping = [this] { std::lock_guard<std::mutex> lk(m_); return stop_; };
    auto due = [](Clock::time_point since, int ms) { return since == Clock::time_point{} || Clock::now() - since >= std::chrono::milliseconds(ms); };
    for (;;) {
        Presence want; std::string want_state; bool dirty, have;
        { std::lock_guard<std::mutex> lk(m_); if (stop_) break; want = want_; want_state = want_state_; dirty = dirty_; have = have_; }
        if (!connected) {
            if (!tried || due(last_try, kRetryEveryMs)) {
                tried = true; last_try = Clock::now();
                if (link.open()) {
                    uint32_t op = 0; std::string body; bool ready = false;
                    if (send_frame(link, kHandshake, json{{"v", 1}, {"client_id", app_id_}}.dump())) {
                        for (int i = 0; i < 6 && !ready && !stopping(); i++) { int r = read_frame(link, op, body, 1000); if (r == 0) continue; if (r <= 0) break; if (op == kClose) break; if (op == kFrame) { auto j = json::parse(body, nullptr, false); ready = j.is_object() && j.value("evt", "") == "READY"; if (!ready && j.is_object() && j.value("evt", "") == "ERROR") break; } }
                    }
                    if (ready) { connected = true; sent_any = false; fails = 0; std::fprintf(stderr, "[discord] connected to the Discord app\n"); }
                    else { link.close(); if (fails++ == 0) std::fprintf(stderr, "[discord] Discord answered, but did not accept the application ID\n"); }
                } else if (fails++ == 0) std::fprintf(stderr, "[discord] the Discord app is not running (looking again every 15 seconds, quietly)\n");
            }
        } else {
            // Drain what Discord sent: answer pings, stop if it closed the connection.
            for (;;) {
                uint32_t op = 0; std::string body; int r = read_frame(link, op, body, 0);
                if (r == 0) break;
                if (r < 0 || op == kClose) { link.close(); connected = false; std::fprintf(stderr, "[discord] the connection to Discord closed\n"); break; }
                if (op == kPing) send_frame(link, kPong, body);
            }
            if (connected && have && (dirty || !sent_any) && (!sent_any || due(last_sent, kUpdateEveryMs))) {
                if (send_frame(link, kFrame, frame_activity(want, want_state, started_, this_pid(), next_nonce()))) {
                    last_sent = Clock::now(); sent_any = true; shown = want;
                    { std::lock_guard<std::mutex> lk(m_); if (want_ == want && want_state_ == want_state) dirty_ = false; }
                    std::fprintf(stderr, "[discord] presence: %s%s%s\n", text(shown), want_state.empty() ? "" : " | ", want_state.c_str());
                } else { link.close(); connected = false; }
            }
        }
        std::unique_lock<std::mutex> lk(m_);
        cv_.wait_for(lk, std::chrono::milliseconds(300), [this] { return stop_; });
    }
    if (connected && sent_any) {   // take the presence down: an update with no activity
        send_frame(link, kFrame, json{{"cmd", "SET_ACTIVITY"}, {"args", {{"pid", this_pid()}}}, {"nonce", next_nonce()}}.dump());
        uint32_t op = 0; std::string body; read_frame(link, op, body, 300);
    }
    link.close();
    { std::lock_guard<std::mutex> lk(m_); done_ = true; } cv_.notify_all();
}

}  // namespace gru
