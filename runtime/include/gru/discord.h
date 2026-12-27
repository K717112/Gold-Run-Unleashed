// Discord Rich Presence: tells the Discord app on this PC what the player is doing ("In a run", "In the menus"...).
// It speaks Discord's local protocol directly (a named pipe on Windows), so it needs no library and nothing leaves the computer except through Discord itself.
// Everything slow (connecting, waiting for Discord to answer) happens on a thread of its own, so the game never waits for it.
#pragma once
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>

namespace gru {

enum class Presence { Menus, Characters, Run };

class Discord {
public:
    // app_id: the Application ID of the Discord application whose name is shown after "Playing". Empty or "0": the presence stays off.
    explicit Discord(std::string app_id);
    ~Discord();   // takes the presence down again
    Discord(const Discord&) = delete; Discord& operator=(const Discord&) = delete;
    // cheap: remembers it, the thread sends it (Discord allows one update every 15 seconds). `state` is the second line (the score in a run), may be empty.
    void set(Presence p, const std::string& state = "");
    bool enabled() const { return enabled_; }

    static const char* text(Presence p);   // what is shown for each
    static std::string frame_activity(Presence p, const std::string& state, int64_t started, int pid, const std::string& nonce);   // the request, for tests

private:
    void work();
    std::string app_id_; bool enabled_ = false;
    std::thread thread_; std::mutex m_; std::condition_variable cv_;
    Presence want_ = Presence::Menus; std::string want_state_; bool have_ = false, dirty_ = false, stop_ = false, done_ = false;   // nothing is shown until the first set()
    int64_t started_ = 0;
    void* thread_handle_ = nullptr;   // Windows: the thread's own handle, to free it from a stuck write on exit
};

}  // namespace gru
