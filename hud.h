#pragma once
#include "input.h"

namespace quartz {

struct Settings {
    bool fps = true;
    bool cps = true;
    bool keystrokes = true;
    bool clock = true;
    float opacity = 0.55f;
};

extern Settings g_settings;

// Called once per frame before rendering (tracks click timestamps for CPS).
void HudUpdate(const input::State& in);

// Emits ImGui draw calls for the enabled modules (and the settings menu if open).
void HudRender(bool menuOpen);

}  // namespace quartz
