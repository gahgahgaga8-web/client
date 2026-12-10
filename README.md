# Quartz Client

An unofficial, open-source **utility HUD client for Minecraft Education** (Windows), in the spirit of Flarial / Blueberry:
a small launcher with a one-click Launch window, plus an in-game overlay.

> Not affiliated with Mojang, Microsoft or Flarial. No Flarial code or assets are used.

## Modules (v0.1)
| Module | What it shows |
|---|---|
| FPS | frames per second |
| CPS | left | right clicks per second |
| Keystrokes | W A S D, mouse buttons, Space |
| Clock | local time |

Press **Right Shift** or **Insert** in game to open the menu (toggle modules, background opacity, drag modules around).
Open it from the pause/chat screen so the game isn't capturing the mouse.

## Build (no local tools needed)
1. Push this folder to a GitHub repository.
2. The **Build** workflow (`.github/workflows/build.yml`) runs on `windows-latest`: builds the C++ DLL, embeds it in a single self-contained `QuartzClient.exe`, and uploads it as an artifact.
3. Tag `v0.1.0` (`git tag v0.1.0 && git push --tags`) to also publish a GitHub Release with checksums and a provenance attestation.

Local build (Windows, VS 2022 + .NET 8 SDK):
```
cmake -S client -B client/build -A x64 && cmake --build client/build --config Release
dotnet publish launcher/QuartzLauncher.csproj -c Release -o dist
```

## Use
Run `QuartzClient.exe` → **Launch**. It starts Minecraft Education (or finds it if open), waits for graphics, then loads the overlay.

## Layout
```
.github/workflows/build.yml   CI: DLL + exe
client/                       C++ overlay DLL (D3D11 Present hook + ImGui)
launcher/                     C# WPF launcher, injector, integrity checks
SECURITY.md                   what the code does / doesn't do
```

## Status / known limitations — please read
- **Not yet compiled or run by the author.** It was written without a Windows toolchain; the first CI run may need small fixes.
- Package ID and process names for Minecraft Education are best guesses (`launcher/MinecraftTarget.cs`). Check yours with `Get-AppxPackage *MinecraftEducation*`.
- Overlay supports **Direct3D 11** only. If your build renders with D3D12 the overlay stays off (harmlessly).
- Store apps use a CoreWindow; window discovery and focus detection (`client/src/input.cpp`) may need tuning on your build.
- No unload/eject: restart the game to remove the overlay.
- Some schools/devices block unsigned apps or DLL loading; don't try to bypass those policies.
