#pragma once
#include "rewards_win.h"
#include <functional>
#include <string>

// Small windows in the launcher's colours. Both wait until they are closed and return true if the player pressed OK. `note` is shown under the choices and is asked again whenever a choice changes.
// A date and a time of day (local time, whole minutes): the date and time are in `when`.
bool pick_date_time(const WindowLook& look, SYSTEMTIME& when, const std::function<std::wstring(const SYSTEMTIME&)>& note);
// Two times of day, from and to, in minutes since midnight.
bool pick_time_window(const WindowLook& look, int& from, int& to, const std::function<std::wstring(int, int)>& note);
