# Safety design

Quartz Client loads a small HUD overlay into Minecraft Education. Loading a DLL into another
process is also what malware does, so this project is deliberately narrow and auditable.

**What it does**
- Launcher (`launcher/`): starts Minecraft Education, then loads `QuartzOverlay.dll` into that one process with `LoadLibraryW`.
- Overlay (`client/`): hooks the game's Direct3D 11 `Present` call and draws FPS / CPS / keystrokes / clock with Dear ImGui.

**Guard rails built into the code**
- Never asks for administrator rights (`asInvoker` manifest).
- Only injects into a process whose image path is inside a Minecraft Education install folder (`MinecraftTarget.IsGenuine`).
- Only injects the DLL that is embedded in the exe, re-checked by SHA-256 right before injection (`DllStore.IsTrusted`).
- The only system permission change: read+execute for `ALL APPLICATION PACKAGES` on `%LocalAppData%\QuartzClient` (needed so a Store app may load the DLL).
- No networking code, no installing certificates, no startup/persistence entries, no registry writes, no hidden windows, no process hiding.
- Input: the overlay reads only W, A, S, D, Space, mouse buttons and the menu key, and only while the game is focused. Nothing is stored or transmitted.
- Writes no files from inside the game (`io.IniFilename = nullptr`).
- If the game isn't using Direct3D 11, or anything looks unexpected, the overlay does nothing.

**Verify a download**
- Compare `QuartzClient.exe` with `SHA256SUMS.txt` from the release.
- Releases carry a GitHub build-provenance attestation: `gh attestation verify QuartzClient.exe -R <owner>/<repo>`.

**Expect antivirus warnings.** Any unsigned program that injects a DLL can trigger heuristics, however harmless.
Build it yourself from source, or sign the exe, to reduce false positives. Never disable security software for a download you didn't verify.

**Not for cheating or bypassing rules.** This project only draws information about the player's own frame rate and inputs.
Please respect your school's and server's rules.
