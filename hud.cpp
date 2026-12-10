#include "hud.h"

#include <chrono>
#include <cstdio>
#include <deque>

#include "imgui.h"

namespace quartz {

Settings g_settings;

namespace {

using Clock = std::chrono::steady_clock;

std::deque<Clock::time_point> g_leftClicks, g_rightClicks;
bool g_prevL = false, g_prevR = false;
input::State g_input;

int CountLastSecond(std::deque<Clock::time_point>& q, Clock::time_point now) {
    while (!q.empty() && now - q.front() > std::chrono::seconds(1)) q.pop_front();
    return static_cast<int>(q.size());
}

bool BeginPanel(const char* id, ImVec2 defaultPos, bool menuOpen) {
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav;
    // Click-through while playing; draggable while the menu is open.
    if (!menuOpen) flags |= ImGuiWindowFlags_NoInputs;
    ImGui::SetNextWindowPos(defaultPos, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(g_settings.opacity);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 6.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(10, 6));
    bool open = ImGui::Begin(id, nullptr, flags);
    ImGui::PopStyleVar(2);
    return open;
}

void KeyBox(ImDrawList* dl, ImVec2 origin, float x, float y, float w, float h, const char* label,
            bool down) {
    ImVec2 a(origin.x + x, origin.y + y);
    ImVec2 b(a.x + w, a.y + h);
    dl->AddRectFilled(a, b, down ? IM_COL32(255, 255, 255, 215) : IM_COL32(0, 0, 0, 120), 4.0f);
    dl->AddRect(a, b, IM_COL32(255, 255, 255, 90), 4.0f);
    ImVec2 ts = ImGui::CalcTextSize(label);
    dl->AddText(ImVec2(a.x + (w - ts.x) * 0.5f, a.y + (h - ts.y) * 0.5f),
                down ? IM_COL32(20, 20, 20, 255) : IM_COL32(255, 255, 255, 255), label);
}

void RenderKeystrokes(bool menuOpen) {
    if (!BeginPanel("##keys", ImVec2(20, 140), menuOpen)) {
        ImGui::End();
        return;
    }
    constexpr float cell = 34.f, gap = 4.f, spaceH = 22.f;
    const float totalW = cell * 3 + gap * 2;
    const float totalH = cell * 3 + spaceH + gap * 3;
    ImVec2 o = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(totalW, totalH));
    ImDrawList* dl = ImGui::GetWindowDrawList();

    KeyBox(dl, o, cell + gap, 0, cell, cell, "W", g_input.w);
    KeyBox(dl, o, 0, cell + gap, cell, cell, "A", g_input.a);
    KeyBox(dl, o, cell + gap, cell + gap, cell, cell, "S", g_input.s);
    KeyBox(dl, o, 2 * (cell + gap), cell + gap, cell, cell, "D", g_input.d);

    const float mouseW = (totalW - gap) * 0.5f;
    const float row3 = 2 * (cell + gap);
    KeyBox(dl, o, 0, row3, mouseW, cell, "LMB", g_input.lmb);
    KeyBox(dl, o, mouseW + gap, row3, mouseW, cell, "RMB", g_input.rmb);
    KeyBox(dl, o, 0, row3 + cell + gap, totalW, spaceH, "SPACE", g_input.space);
    ImGui::End();
}

void RenderTextModule(const char* id, ImVec2 pos, bool menuOpen, const char* text) {
    if (BeginPanel(id, pos, menuOpen)) ImGui::TextUnformatted(text);
    ImGui::End();
}

void RenderMenu() {
    ImGuiIO& io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(io.DisplaySize.x * 0.5f, io.DisplaySize.y * 0.5f),
                            ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(300, 0), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("Quartz Client", nullptr,
                     ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings |
                         ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextDisabled("Modules");
        ImGui::Checkbox("FPS counter", &g_settings.fps);
        ImGui::Checkbox("CPS counter", &g_settings.cps);
        ImGui::Checkbox("Keystrokes", &g_settings.keystrokes);
        ImGui::Checkbox("Clock", &g_settings.clock);
        ImGui::Separator();
        ImGui::SliderFloat("Background", &g_settings.opacity, 0.0f, 1.0f, "%.2f");
        ImGui::Separator();
        ImGui::TextDisabled("Drag a module to move it.");
        ImGui::TextDisabled("Right Shift / Insert closes this menu.");
    }
    ImGui::End();
}

}  // namespace

void HudUpdate(const input::State& in) {
    g_input = in;
    const auto now = Clock::now();
    if (in.lmb && !g_prevL) g_leftClicks.push_back(now);
    if (in.rmb && !g_prevR) g_rightClicks.push_back(now);
    g_prevL = in.lmb;
    g_prevR = in.rmb;
}

void HudRender(bool menuOpen) {
    char buf[64];

    if (g_settings.fps) {
        std::snprintf(buf, sizeof buf, "FPS: %d", static_cast<int>(ImGui::GetIO().Framerate + 0.5f));
        RenderTextModule("##fps", ImVec2(20, 20), menuOpen, buf);
    }
    if (g_settings.cps) {
        const auto now = Clock::now();
        std::snprintf(buf, sizeof buf, "CPS: %d | %d", CountLastSecond(g_leftClicks, now),
                      CountLastSecond(g_rightClicks, now));
        RenderTextModule("##cps", ImVec2(20, 56), menuOpen, buf);
    }
    if (g_settings.clock) {
        SYSTEMTIME st;
        GetLocalTime(&st);
        std::snprintf(buf, sizeof buf, "%02u:%02u", st.wHour, st.wMinute);
        RenderTextModule("##clock", ImVec2(20, 92), menuOpen, buf);
    }
    if (g_settings.keystrokes) RenderKeystrokes(menuOpen);
    if (menuOpen) RenderMenu();
}

}  // namespace quartz
