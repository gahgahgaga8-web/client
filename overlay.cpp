// Draws the HUD by hooking IDXGISwapChain::Present (and Present1).
//
// How the hook works: we create a throw-away swap chain on a hidden window just to
// learn where DXGI's swap-chain vtable lives. All swap chains created by the same
// DXGI implementation share that vtable, so replacing the Present entries there
// makes the game's own swap chain call us first. No code bytes are patched and no
// third-party hooking library is used.
#include "overlay.h"

#include <d3d11.h>
#include <dxgi1_2.h>

#include "hud.h"
#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "input.h"

namespace quartz {
namespace {

using PresentFn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using Present1Fn = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain1*, UINT, UINT,
                                               const DXGI_PRESENT_PARAMETERS*);

constexpr int kPresentIndex = 8;
constexpr int kPresent1Index = 22;

PresentFn g_origPresent = nullptr;
Present1Fn g_origPresent1 = nullptr;

ID3D11Device* g_device = nullptr;
ID3D11DeviceContext* g_context = nullptr;
HWND g_window = nullptr;
bool g_ready = false;
bool g_unsupported = false;
bool g_menuOpen = false;
unsigned g_frame = 0;
LARGE_INTEGER g_lastTick{};
LARGE_INTEGER g_freq{};

thread_local bool t_inHook = false;

bool InitImGui(IDXGISwapChain* sc) {
    if (FAILED(sc->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_device))) ||
        !g_device) {
        g_unsupported = true;  // e.g. the game is running on Direct3D 12: do nothing, harmlessly.
        return false;
    }
    g_device->GetImmediateContext(&g_context);

    DXGI_SWAP_CHAIN_DESC desc{};
    sc->GetDesc(&desc);
    g_window = input::FindGameWindow(desc.OutputWindow);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // never write files
    io.LogFilename = nullptr;
    ImGui::StyleColorsDark();

    if (!ImGui_ImplDX11_Init(g_device, g_context)) {
        g_unsupported = true;
        return false;
    }
    QueryPerformanceFrequency(&g_freq);
    QueryPerformanceCounter(&g_lastTick);
    g_ready = true;
    return true;
}

ID3D11RenderTargetView* MakeRtv(IDXGISwapChain* sc, D3D11_TEXTURE2D_DESC& td) {
    ID3D11Texture2D* bb = nullptr;
    if (FAILED(sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&bb))) || !bb)
        return nullptr;
    bb->GetDesc(&td);

    ID3D11RenderTargetView* rtv = nullptr;
    HRESULT hr = g_device->CreateRenderTargetView(bb, nullptr, &rtv);
    if (FAILED(hr)) {
        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        rd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        rd.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
        hr = g_device->CreateRenderTargetView(bb, &rd, &rtv);
    }
    bb->Release();
    return SUCCEEDED(hr) ? rtv : nullptr;
}

void DrawOverlay(IDXGISwapChain* sc) {
    if (g_unsupported) return;
    if (!g_ready && !InitImGui(sc)) return;

    D3D11_TEXTURE2D_DESC td{};
    ID3D11RenderTargetView* rtv = MakeRtv(sc, td);
    if (!rtv) return;

    if (!g_window && (g_frame++ % 120) == 0) g_window = input::FindGameWindow(nullptr);

    input::State in;
    input::Poll(g_window, static_cast<float>(td.Width), static_cast<float>(td.Height), in);
    if (in.menuToggled) g_menuOpen = !g_menuOpen;

    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(static_cast<float>(td.Width), static_cast<float>(td.Height));
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    float dt = static_cast<float>(now.QuadPart - g_lastTick.QuadPart) /
               static_cast<float>(g_freq.QuadPart);
    g_lastTick = now;
    io.DeltaTime = dt > 0.0f ? dt : 1.0f / 60.0f;

    io.AddMousePosEvent(in.mouseX, in.mouseY);
    io.AddMouseButtonEvent(0, g_menuOpen && in.lmb);
    io.MouseDrawCursor = g_menuOpen;

    HudUpdate(in);

    ImGui_ImplDX11_NewFrame();
    ImGui::NewFrame();
    HudRender(g_menuOpen);
    ImGui::Render();

    g_context->OMSetRenderTargets(1, &rtv, nullptr);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    rtv->Release();
}

HRESULT STDMETHODCALLTYPE HookedPresent(IDXGISwapChain* sc, UINT sync, UINT flags) {
    const bool nested = t_inHook;
    if (!nested) {
        t_inHook = true;
        if (!(flags & DXGI_PRESENT_TEST)) DrawOverlay(sc);
    }
    HRESULT hr = g_origPresent(sc, sync, flags);
    if (!nested) t_inHook = false;
    return hr;
}

HRESULT STDMETHODCALLTYPE HookedPresent1(IDXGISwapChain1* sc, UINT sync, UINT flags,
                                         const DXGI_PRESENT_PARAMETERS* params) {
    const bool nested = t_inHook;
    if (!nested) {
        t_inHook = true;
        if (!(flags & DXGI_PRESENT_TEST)) DrawOverlay(sc);
    }
    HRESULT hr = g_origPresent1(sc, sync, flags, params);
    if (!nested) t_inHook = false;
    return hr;
}

bool PatchVtable(void** vtable, int index, void* replacement, void** original) {
    DWORD old = 0;
    if (!VirtualProtect(&vtable[index], sizeof(void*), PAGE_READWRITE, &old)) return false;
    *original = vtable[index];
    vtable[index] = replacement;
    DWORD ignored = 0;
    VirtualProtect(&vtable[index], sizeof(void*), old, &ignored);
    return true;
}

}  // namespace

bool InstallOverlay() {
    // Wait (bounded) for the game to have loaded DXGI.
    for (int i = 0; i < 300 && !GetModuleHandleW(L"dxgi.dll"); ++i) Sleep(100);
    if (!GetModuleHandleW(L"dxgi.dll")) return false;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof wc;
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"QuartzProbeWindow";
    RegisterClassExW(&wc);
    HWND probe = CreateWindowExW(0, wc.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 8, 8, nullptr,
                                 nullptr, wc.hInstance, nullptr);
    if (!probe) return false;

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = probe;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL level{};
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr,
                                               0, D3D11_SDK_VERSION, &sd, &sc, &dev, &level, &ctx);

    bool ok = false;
    if (SUCCEEDED(hr) && sc) {
        void** vtable = *reinterpret_cast<void***>(sc);
        ok = PatchVtable(vtable, kPresentIndex, reinterpret_cast<void*>(&HookedPresent),
                         reinterpret_cast<void**>(&g_origPresent));
        if (ok) {
            // Present1 is optional; ignore failure.
            PatchVtable(vtable, kPresent1Index, reinterpret_cast<void*>(&HookedPresent1),
                        reinterpret_cast<void**>(&g_origPresent1));
        }
    }

    if (sc) sc->Release();
    if (ctx) ctx->Release();
    if (dev) dev->Release();
    DestroyWindow(probe);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return ok;
}

}  // namespace quartz
