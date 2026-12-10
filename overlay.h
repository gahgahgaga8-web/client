#pragma once

namespace quartz {

// Hooks IDXGISwapChain::Present / Present1 so the HUD can be drawn each frame.
// Returns false (and changes nothing) if the game isn't using Direct3D 11.
bool InstallOverlay();

}  // namespace quartz
