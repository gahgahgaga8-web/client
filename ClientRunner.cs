using System.Diagnostics;
using System.IO;

namespace QuartzLauncher;

/// <summary>The whole "Launch" flow: prepare DLL → find/start the game → wait for graphics → inject.</summary>
internal static class ClientRunner
{
    public static async Task RunAsync(AppSettings settings, IProgress<string> status, CancellationToken ct)
    {
        status.Report("Preparing client…");
        string dll = await Task.Run(DllStore.Prepare, ct);
        string dllName = Path.GetFileName(dll);

        var game = MinecraftTarget.FindRunning();
        if (game == null)
        {
            status.Report("Starting Minecraft Education…");
            try { MinecraftTarget.StartGame(); }
            catch { status.Report("Open Minecraft Education yourself — waiting…"); }

            var deadline = DateTime.UtcNow.AddMinutes(3);
            while (game == null)
            {
                ct.ThrowIfCancellationRequested();
                if (DateTime.UtcNow > deadline)
                    throw new TimeoutException("Minecraft Education didn't start. Open it and press Launch again.");
                await Task.Delay(500, ct);
                game = MinecraftTarget.FindRunning();
            }
        }

        using (game)
        {
            status.Report("Waiting for the game to load…");
            var graphicsDeadline = DateTime.UtcNow.AddSeconds(90);
            while (!MinecraftTarget.HasLoadedModule(game, "d3d11.dll") && DateTime.UtcNow < graphicsDeadline)
            {
                ct.ThrowIfCancellationRequested();
                if (game.HasExited) throw new InvalidOperationException("The game closed.");
                await Task.Delay(500, ct);
            }
            await Task.Delay(TimeSpan.FromSeconds(settings.InjectDelaySeconds), ct);

            if (game.HasExited) throw new InvalidOperationException("The game closed.");
            if (MinecraftTarget.HasLoadedModule(game, dllName))
            {
                status.Report("Already active in this session.");
                return;
            }

            status.Report("Injecting…");
            await Task.Run(() => Injector.Inject(game, dll), ct);
        }
    }
}
