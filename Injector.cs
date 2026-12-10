using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;

namespace QuartzLauncher;

/// <summary>
/// Classic LoadLibraryW injection — the same mechanism every game-mod launcher uses — wrapped in guard rails:
/// it refuses unless (1) the target is genuine Minecraft Education and (2) the DLL is byte-identical to
/// the one embedded in this exe.
/// </summary>
internal static class Injector
{
    public static void Inject(Process target, string dllPath)
    {
        if (!MinecraftTarget.IsGenuine(target))
            throw new InvalidOperationException("Refusing to inject: target is not Minecraft Education.");
        if (!DllStore.IsTrusted(dllPath))
            throw new InvalidOperationException("Refusing to inject: overlay DLL failed its integrity check.");

        const uint access = Native.PROCESS_CREATE_THREAD | Native.PROCESS_QUERY_INFORMATION |
                            Native.PROCESS_VM_OPERATION | Native.PROCESS_VM_WRITE | Native.PROCESS_VM_READ;
        IntPtr process = Native.OpenProcess(access, false, target.Id);
        if (process == IntPtr.Zero)
            throw new Win32Exception(Marshal.GetLastWin32Error(), "Couldn't open the game process.");

        IntPtr remote = IntPtr.Zero;
        IntPtr thread = IntPtr.Zero;
        try
        {
            byte[] path = Encoding.Unicode.GetBytes(dllPath + "\0");
            remote = Native.VirtualAllocEx(process, IntPtr.Zero, (UIntPtr)path.Length,
                Native.MEM_COMMIT | Native.MEM_RESERVE, Native.PAGE_READWRITE);
            if (remote == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());

            if (!Native.WriteProcessMemory(process, remote, path, (UIntPtr)path.Length, out _))
                throw new Win32Exception(Marshal.GetLastWin32Error());

            IntPtr loadLibrary = Native.GetProcAddress(Native.GetModuleHandleW("kernel32.dll"), "LoadLibraryW");
            if (loadLibrary == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());

            thread = Native.CreateRemoteThread(process, IntPtr.Zero, UIntPtr.Zero, loadLibrary, remote, 0, out _);
            if (thread == IntPtr.Zero) throw new Win32Exception(Marshal.GetLastWin32Error());

            if (Native.WaitForSingleObject(thread, 15_000) != 0)
                throw new TimeoutException("The game didn't finish loading the overlay in time.");

            // LoadLibrary's return value (low 32 bits of the module handle) is the thread's exit code; 0 = failure.
            if (!Native.GetExitCodeThread(thread, out uint module) || module == 0)
                throw new InvalidOperationException(
                    "Windows refused to load the overlay into the game (permissions or security software?).");
        }
        finally
        {
            if (thread != IntPtr.Zero) Native.CloseHandle(thread);
            if (remote != IntPtr.Zero) Native.VirtualFreeEx(process, remote, UIntPtr.Zero, Native.MEM_RELEASE);
            Native.CloseHandle(process);
        }
    }
}
