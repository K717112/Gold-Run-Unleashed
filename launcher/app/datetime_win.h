#pragma once
#include "rewards_win.h"

// A small window in the launcher's colours to choose a date and a time of day (only the time of day when `with_date` is false) (local time, whole minutes). Waits until it is closed. True if the player pressed OK; the choice is then in `when`.
bool pick_date_time(const WindowLook& look, const wchar_t* title, SYSTEMTIME& when, bool with_date);
