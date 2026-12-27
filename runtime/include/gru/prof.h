// Debug-mode frame profile: where the time of a slow frame went. Costs a clock read per call into the runtime's own functions, so it only runs in debug mode.
#pragma once
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace gru {
struct Prof {
    bool on = false;
    int64_t code_reads = 0;               // instructions the translator read to build new code: a frame that runs code for the first time shows up here
    int64_t gl_ns = 0, other_ns = 0;      // time inside graphics calls (ANGLE, its shader compiles) and inside every other call the game makes into the runtime (files, waits)
    std::vector<int64_t> by_stub;         // the same time per runtime function, to name the slowest
};
inline Prof g_prof;
// Debug mode: logs how long one of our own per-frame passes (the widescreen patches) took, when it was long enough to be felt.
struct PassTimer {
    const char* name; std::chrono::steady_clock::time_point t0;
    explicit PassTimer(const char* n) : name(n), t0(g_prof.on ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{}) {}
    ~PassTimer() { if (!g_prof.on) return; const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); if (ms >= 5.0) std::fprintf(stderr, "[patch-time] %s took %.0f ms\n", name, ms); }
};
}  // namespace gru
