#include "input.h"

#include <cwchar>

namespace quartz::input {
namespace {

bool Down(int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; }

bool IsGameFocused() {
    HWND fg = GetForegroundWindow();
    if (!fg) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == GetCurrentProcessId()) return true;

    // Store apps are framed by ApplicationFrameHost (another process).
    wchar_t cls[64] = {};
    GetClassNameW(fg, cls, 64);
    if (wcscmp(cls, L"ApplicationFrameWindow") == 0) {
        wchar_t title[128] = {};
        GetWindowTextW(fg, title, 128);
        return wcsstr(title, L"Minecraft") != nullptr;
    }
    return false;
}

struct EnumCtx {
    HWND best = nullptr;
    long bestArea = 0;
};

BOOL CALLBACK EnumProc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<EnumCtx*>(lp);
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd)) return TRUE;
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return TRUE;
    long area = (rc.right - rc.left) * (rc.bottom - rc.top);
    if (area > ctx->bestArea) {
        ctx->best = hwnd;
        ctx->bestArea = area;
    }
    return TRUE;
}

bool g_prevToggle = false;

}  // namespace

HWND FindGameWindow(HWND preferred) {
    if (preferred && IsWindow(preferred)) return preferred;
    EnumCtx ctx;
    EnumWindows(EnumProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.best;
}

void Poll(HWND gameWindow, float bbW, float bbH, State& out) {
    out = State{};
    out.focused = IsGameFocused();
    if (!out.focused) {
        g_prevToggle = false;
        return;
    }

    out.w = Down('W');
    out.a = Down('A');
    out.s = Down('S');
    out.d = Down('D');
    out.space = Down(VK_SPACE);
    out.lmb = Down(VK_LBUTTON);
    out.rmb = Down(VK_RBUTTON);

    bool toggle = Down(VK_RSHIFT) || Down(VK_INSERT);
    out.menuToggled = toggle && !g_prevToggle;
    g_prevToggle = toggle;

    if (gameWindow) {
        POINT p{};
        RECT rc{};
        if (GetCursorPos(&p) && ScreenToClient(gameWindow, &p) && GetClientRect(gameWindow, &rc)) {
            float cw = static_cast<float>(rc.right - rc.left);
            float ch = static_cast<float>(rc.bottom - rc.top);
            out.mouseX = cw > 0 ? p.x * (bbW / cw) : static_cast<float>(p.x);
            out.mouseY = ch > 0 ? p.y * (bbH / ch) : static_cast<float>(p.y);
        }
    }
}

}  // namespace quartz::input
