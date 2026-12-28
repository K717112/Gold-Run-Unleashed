// One running copy of the game: loads the player's own ARM64 libraries, brings the engine up, and then steps it one frame at a time.
#pragma once
#include <array>
#include "gru/android_java.h"
#include "gru/cheats.h"
#include "gru/items.h"
#include "gru/summon.h"
#include "gru/misc.h"
#include "gru/jni.h"
#include "gru/machine.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace gru {
struct GameSettingsRow { std::string title; bool header = false; bool checked = false; bool first = false; bool has_tick = true; bool hidden = false; bool spacer = false; int volume = -1; std::vector<std::string> cells; };   // cells: up to four small clickable texts at the right end of the row (the Controls rows)   // volume >= 0: a volume row (title, then "-", the value and "+" at the right end)

struct SessionOptions {
    std::string lib_dir;    // folder with libil2cpp.so, libmain.so, libunity.so (extracted from the player's APK)
    std::string data_dir;   // the game's bin/Data folder (extracted from the player's APK)
    std::string cache_dir;   // shader and system-info caches (the launcher's cache folder); falls back to <user_dir>/cache
    std::string user_dir;   // where saves and caches live; created if missing
    std::string apk_path;   // the player's APK, for resources the engine reads from it
    std::string assets_path;   // stands in for it when some of the game's assets are swapped (made by the launcher); empty: none are
    std::string event_plan;   // the launcher's event and world choices as text (see events.h)
    bool city_snow = true;   // false when the city in assets_path is one without snow: the boss fight in the city then has none either
    int width = 540, height = 960;
    std::function<void(const std::string& status, double fraction)> on_step;   // start-up progress, 0..1
};

class Session {
public:
    Session();
    ~Session();
    bool start(const SessionOptions& opt, std::string& error);
    void frame();                                                           // audio, then one engine frame
    bool move_character(int direction);           // arrow keys / WASD: the game's own lane-change and jump/slide handling
    // Menus by keyboard: the game's own controller navigation. command is its ControllerInputCommand: 1 up, 2 down, 3 left, 4 right, 5 submit, 6 back, 7 right trigger, 8 buy head start, 9 hit robber, 10 left trigger.
    bool nav_command(int command);
    void highlight_tick();    // before each frame: keep the focus outline on the item the game has focused
    void clear_highlight();   // the mouse took over: nothing is highlighted by the keyboard any more
    bool in_run();
    void game_settings_tick(const std::vector<GameSettingsRow>& rows);   // our rows on the game's Settings page
    void game_settings_follow(bool advance = true);
    void game_settings_pop(int row);
    int settings_focused_row();
    void settings_scroll_to_focus();
    // Music / sound-effect volume (percent): the game only has on and off, so this sets the level of its own audio mixer groups "Music" and "SFX" (never touched while both are 100 and were never changed).
    void apply_audio_volumes(int music_pct, int sfx_pct);
    bool audio_ready() const { return audio_ready_; }   // the mixer has been given both levels (or there is nothing to give)
    void set_settings_banner(const std::string& t) { settings_banner_ = t; }   // a bar above the credits footer of the Settings page, outside the list (empty = none)
    int settings_cell_zone(int row, float nx, float ny) const;   // which of a row's cells (0..3) the point is on, or -1
    int settings_volume_zone(int row, float nx, float ny) const;   // -1 on the "-", +1 on the "+", 0 anywhere else   // our row that has the keyboard / pad focus, or -1
    int game_settings_click(float nx, float ny) const;                   // which of our rows is under this point (0..1), or -1
    bool dev_activate(const std::string& name);   // development aid
    bool dump_ui_tree(const std::string& full_class_name);   // development aid
    std::string presence_score();   // for Discord: "Score: 5,234,323 (x57)" while in a run, else empty
    int presence_phase();   // for Discord: 0 in the menus, 1 on the character screen, 2 in a run
    bool ui_button_at(float nx, float ny);
    int exit_dialog_words(const std::string& message, const std::string& yes, const std::string& no);   // retitles the exit dialog (the restart question); empty message puts the old words back
    bool exit_dialog_visible(); bool settings_open(); void restart_prompt(); void restart_tick();
    std::function<void()> on_restart;   // called when the player says Restart on the restart question (the player writes the flag the launcher looks for)
    bool exit_dialog_submit();                  // Enter / A on the exit dialog's Yes
    void refresh_hover();                       // look up where the clickable things are (calls into the game)
    bool hover_at(float nx, float ny) const;    // is one of them under this point (0..1)? uses the last look-up
    void clear_hover() { hover_rects_.clear(); }
    float scroll_sensitivity_at(float nx, float ny);
    bool exit_dialog_click(float nx, float ny);   // true when the click was the exit dialog's Yes button and it was pressed
    bool run_paused();   // true while the game's run is paused (its pause dialog is up): keys then drive the menu instead of moving the character
    void garage_probe();   // debug aid (F7): the garage screen's navigation nodes, and whether each can be reached                                // true while the game is in a run (not a menu)
    // Prints the engine's texture-quality settings (and, with fix, turns off mip streaming and texture reduction so every texture loads at full size).
    void quality(bool fix);
    void frame_rate(int fps);   // tells the engine the frame-rate limit (0 = none) and switches its own vertical sync off; the player paces the frames itself
    void time_probe();   // logs the game's time scale, frame times and screen size
    void set_quit_callback(std::function<void()> f) { if (machine_) machine_->quit_hook = std::move(f); }   // the game asked to leave
    void garage_action();                         // B: the garage's buy / select / watch-ad button, which the direction keys cannot reach
    bool typing() const;                          // a text field is waiting for the keyboard
    void type(uint32_t character);                // a typed character for it; 8 deletes, 13 is done, 27 gives up
    void escape();                                // Esc: declines the Save Me screen, else pauses in a run, else goes back in a menu
    bool toggle_pause();                          // Esc: the game's own pause / resume (returns false if nothing to do)
    void canvas_probe();
    void safer_area_kick();
    void widescreen(bool on);   // lets the game use the whole window when it is wider than the game's own limit
    void wide_probe();
    void widescreen_patches(bool on);   // Widescreen Patches: layout fixes for wide windows (only active while widescreen is on)
    void slots_tick();                  // the character screen's seven slots; call every few frames
    bool slots_closed();                // cheap; call every frame, and run slots_tick at once when it says so
    void carry_on_after_errors();       // once the game is up: its fatal errors go to the callback instead of putting it to sleep for good
    void trace_format_errors();
    void fix_animation_loops(uint64_t base);
    void keep_animations_loaded(uint64_t base); void notice_new_screens(uint64_t base);
    bool errors_patched_ = false, city_snow_ = true; std::string event_plan_;
    void patch_tick();                  // call every half second or so once the game is showing: applies / undoes the patches as the window shape changes
    void event_screens_tick();          // the part of it for the event screens; cheap enough to be called often while g_screen_soon counts down
    SummonState summon_state();   // the debug menu's Summon tab (summon.cpp)
    ItemState item_state();       // the debug menu's Items tab (items.cpp)
    bool give_item(int kind, const std::string& id);
    bool summon(Summon what, int world);
    void summon_tick();
    void apply_misc(const MiscSettings& want);   // the debug menu's Misc tab (misc.cpp)
    CheatValues cheat_values();   // for the debug menu
    bool cheat(int item, long long amount, bool set);   // item: an index into kCheatItems; set = make it this much, else add this much
    void ui_probe();
    void input_probe();   // debug aid (F8): the game's own movement/input methods, their parameter types and enum values
    void yield_to_background();
    void print_java_calls(const char* filter);   // development aid: which Java methods the engine has called
    void key(int android_keycode, bool down, int repeat = 0, int unicode = 0, bool gamepad = false);   // a physical keyboard key (Android keycodes)
    void mouse(int action, float x, float y, int buttons, int action_button = 0, float vscroll = 0, float hscroll = 0);   // a real mouse: hover, buttons, wheel
    void touch(int action, int pointer_id, float x, float y);               // kActionDown / kActionMove / kActionUp
    void set_focus(bool focused);
    void close();   // before the program ends: pauses the game, as Android does when the player leaves it. That is when it saves balances and rewards
    void resize(int width, int height);   // the window changed size: tell the engine, as Android does when its surface changes
    Machine& machine() { return *machine_; }
    Jvm& jvm() { return *jvm_; }
    void set_fatal_error_callback(std::function<void(const std::string&)> f) { on_fatal_error_ = std::move(f); }   // called on the game thread; the game waits for it to return
private:
    std::function<void(const std::string&)> on_fatal_error_;
    bool wide_ = false, patches_ = false;
    std::array<uint64_t, 5> patch_seen_{}; int patch_fresh_ = 0, patch_input_ = 0; unsigned patch_idle_ = 0; bool patch_search_due();
    uint64_t patch_buf_ = 0; bool bottom_patched_ = false; int win_w_ = 0, win_h_ = 0; int slots_state_ = 0; uint64_t slots_str_ = 0, slots_mgr_ = 0, slots_ctl_ = 0; float slots_bg_x_ = 0; uint64_t ctl_class_ = 0, slots_buf_ = 0;  float bottom_orig_[2][8] = {{0, 0, 1, 1, 0, 0, 0, 0}, {0, 0, 1, 1, 0, 0, 0, 0}};   // the bottom button row's own layout, kept so it can be put back
    uint64_t native(const char* name_and_sig) const;
    std::unique_ptr<Machine> machine_;
    std::unique_ptr<Jvm> jvm_;
    void outline_off();
    bool outline_update(uint64_t tr, uint64_t g);
    uint64_t scroll_focus_seen_ = 0; std::vector<std::array<float, 8>> settings_vol_rects_; std::vector<std::array<float, 16>> settings_cell_rects_; bool audio_ready_ = false; uint64_t audio_gem_ = 0; int audio_calls_ = 0, audio_last_[2] = {-1, -1}; uint64_t audio_names_[2] = {0, 0};
    std::vector<std::array<float, 4>> hover_rects_, settings_rects_; std::string settings_banner_; bool settings_made_ = false, settings_dirty_ = false; std::vector<uint64_t> settings_nodes_, settings_chain_; int restart_prompt_ = 0, restart_wait_ = 0; bool restart_words_on_ = false, exit_words_changed_ = false; std::string exit_words_[3]; int settings_pop_row_ = -1, settings_pop_step_ = 0; float settings_pad_applied_ = -1.f, settings_pad_base_ = 0.f; uint64_t follow_orig_ = 0; std::vector<uint64_t> follow_ours_;
    int esc_recent_ = 0;   // frames since Esc was pressed outside a run (the exit dialog may be open)
    int quit_in_ = 0;   // frames until the window is closed after the exit dialog's Yes
    int hl_node_ = 0;   // instance id of the focused node, so the same item is never re-applied
    void highlight_focused();
    uint64_t player_ = 0, render_ = 0, inject_ = 0, focus_ = 0, recreate_ = 0;
    std::vector<TouchPointer> down_; int64_t down_ns_ = 0, key_down_ns_ = 0, mouse_down_ns_ = 0;
};

}  // namespace gru
