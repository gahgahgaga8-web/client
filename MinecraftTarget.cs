using System.ComponentModel;
using System.Diagnostics;
using System.Text;

namespace QuartzLauncher;

/// <summary>
/// Knows how to start and recognise Minecraft Education. The launcher will only ever
/// touch a process that passes <see cref="IsGenuine"/> — never an arbitrary program.
/// </summary>
internal static class MinecraftTarget
{
    // Package family of the Microsoft Store build. Verify on your machine with:
    //   Get-AppxPackage *MinecraftEducation* | Select PackageFamilyName
    public const string PackageFamilyName = "Microsoft.MinecraftEducationEdition_8wekyb3d8bbwe";
    public const string AppUserModelId = PackageFamilyName + "!Microsoft.MinecraftEducationEdition";

    private static readonly string[] ProcessNames = { "Minecraft.Windows", "MinecraftEducation" };

    public static void StartGame()
    {
        Process.Start(new ProcessStartInfo
        {
            FileName = "explorer.exe",
            Arguments = "shell:AppsFolder\\" + AppUserModelId,
            UseShellExecute = true,
        });
    }

    public static Process? FindRunning()
    {
        foreach (var name in ProcessNames)
        {
            foreach (var p in Process.GetProcessesByName(name))
            {
                if (IsGenuine(p)) return p;
                p.Dispose();
            }
        }
        return null;
    }

    /// <summary>True only if the process image lives in an installed Minecraft Education package folder.</summary>
    public static bool IsGenuine(Process p)
    {
        var path = GetImagePath(p.Id);
        if (path == null) return false;
        var lower = path.ToLowerInvariant();
        bool inStoreFolder = lower.Contains("\\windowsapps\\") || lower.Contains("\\program files\\");
        bool isEducation = lower.Contains("minecraftedu") || lower.Contains("minecraft education");
        return inStoreFolder && isEducation;
    }

    private static string? GetImagePath(int pid)
    {
        IntPtr h = Native.OpenProcess(Native.PROCESS_QUERY_LIMITED_INFORMATION, false, pid);
        if (h == IntPtr.Zero) return null;
        try
        {
            var sb = new StringBuilder(1024);
            uint size = (uint)sb.Capacity;
            return Native.QueryFullProcessImageNameW(h, 0, sb, ref size) ? sb.ToString() : null;
        }
        finally { Native.CloseHandle(h); }
    }

    /// <summary>Best effort: has the game loaded Direct3D 11 yet? (Unreadable module lists return false.)</summary>
    public static bool HasLoadedModule(Process p, string moduleName)
    {
        try
        {
            foreach (ProcessModule m in p.Modules)
                if (string.Equals(m.ModuleName, moduleName, StringComparison.OrdinalIgnoreCase)) return true;
        }
        catch (Win32Exception) { }
        catch (InvalidOperationException) { }
        return false;
    }
}
