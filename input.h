#pragma once
#include <windows.h>

namespace quartz::input {

// A fixed, tiny snapshot: only the keys the HUD displays, and only while the
// game window is focused. Nothing is recorded, stored or sent anywhere.
struct State {
    bool focused = false;
    bool w = false, a = false, s = false, d = false, space = false;
    bool lmb = false, rmb = false;
    bool menuToggled = false;  // edge: Right Shift or Insert was just pressed
    float mouseX = 0.f, mouseY = 0.f;  // in backbuffer pixels
};

// Finds the visible top-level window of this process (preferring the one the swap chain names).
HWND FindGameWindow(HWND preferred);

void Poll(HWND gameWindow, float backbufferW, float backbufferH, State& out);

}  // namespace quartz::input
