using System.IO;
using System.Reflection;
using System.Security.AccessControl;
using System.Security.Cryptography;
using System.Security.Principal;

namespace QuartzLauncher;

/// <summary>
/// Extracts the overlay DLL that is embedded in this exe, and re-verifies it by SHA-256
/// before every injection, so a swapped file on disk is never loaded.
/// </summary>
internal static class DllStore
{
    private const string ResourceName = "QuartzOverlay.dll";

    private static byte[]? _embedded;
    private static string? _hash;

    private static byte[] Embedded()
    {
        if (_embedded != null) return _embedded;
        using var s = Assembly.GetExecutingAssembly().GetManifestResourceStream(ResourceName)
            ?? throw new InvalidOperationException(
                "This build doesn't contain the overlay DLL. Build with the GitHub workflow (or pass -p:ClientDllPath=...).");
        using var ms = new MemoryStream();
        s.CopyTo(ms);
        _embedded = ms.ToArray();
        _hash = Convert.ToHexString(SHA256.HashData(_embedded)).ToLowerInvariant();
        return _embedded;
    }

    private static string Hash { get { Embedded(); return _hash!; } }

    private static string BinDirectory => Path.Combine(AppSettings.DataDirectory, "bin");

    /// <summary>Writes (if needed) and returns the path of the verified DLL.</summary>
    public static string Prepare()
    {
        var bytes = Embedded();
        Directory.CreateDirectory(BinDirectory);
        var path = Path.Combine(BinDirectory, $"QuartzOverlay-{Hash[..12]}.dll");

        if (!File.Exists(path) || !IsTrusted(path))
            File.WriteAllBytes(path, bytes);

        AllowStoreAppsToRead(BinDirectory);
        if (!IsTrusted(path)) throw new InvalidOperationException("Overlay DLL failed its integrity check.");
        return path;
    }

    /// <summary>True only if the file is exactly the DLL embedded in this exe.</summary>
    public static bool IsTrusted(string path)
    {
        try
        {
            using var fs = File.OpenRead(path);
            var h = Convert.ToHexString(SHA256.HashData(fs)).ToLowerInvariant();
            return h == Hash;
        }
        catch { return false; }
    }

    // Sandboxed Store apps can only load DLLs that "ALL APPLICATION PACKAGES" may read.
    // We grant read+execute on our own private folder only — nothing else on the system is changed.
    private static void AllowStoreAppsToRead(string directory)
    {
        var sid = new SecurityIdentifier("S-1-15-2-1"); // ALL APPLICATION PACKAGES
        var di = new DirectoryInfo(directory);
        var acl = di.GetAccessControl();
        acl.AddAccessRule(new FileSystemAccessRule(
            sid, FileSystemRights.ReadAndExecute,
            InheritanceFlags.ContainerInherit | InheritanceFlags.ObjectInherit,
            PropagationFlags.None, AccessControlType.Allow));
        di.SetAccessControl(acl);

        // The parent folder needs traverse rights so the app can reach bin\.
        var parent = di.Parent!;
        var pacl = parent.GetAccessControl();
        pacl.AddAccessRule(new FileSystemAccessRule(
            sid, FileSystemRights.ReadAndExecute, InheritanceFlags.None,
            PropagationFlags.None, AccessControlType.Allow));
        parent.SetAccessControl(pacl);
    }
}
