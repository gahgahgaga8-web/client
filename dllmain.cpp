// Entry point. Does as little as possible inside DllMain (loader lock!):
// it only spawns a worker thread, which installs the overlay.
#include <windows.h>

#include "overlay.h"

static DWORD WINAPI InitThread(LPVOID) {
    // Fail closed: if anything about the graphics setup is unexpected the
    // overlay simply doesn't start and the game keeps running untouched.
    quartz::InstallOverlay();
    return 0;
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(module);
        HANDLE t = CreateThread(nullptr, 0, InitThread, nullptr, 0, nullptr);
        if (t) CloseHandle(t);
    }
    return TRUE;
}
