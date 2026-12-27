// The window that changes the keyboard keys and controller buttons the game uses.
#pragma once
#include "rewards_win.h"   // WindowLook
#include "controls.h"

// Waits until the window is closed. True if the player saved something different, which is then in `controls`.
bool edit_controls(const WindowLook& look, gru_controls::Controls& controls);
