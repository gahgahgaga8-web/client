using System.IO;
using System.Text.Json;

namespace QuartzLauncher;

/// <summary>Two harmless preferences, stored as JSON in %LocalAppData%\QuartzClient.</summary>
public sealed class AppSettings
{
    public bool CloseAfterInject { get; set; } = false;
    public int InjectDelaySeconds { get; set; } = 5;

    public static string DataDirectory =>
        Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "QuartzClient");

    private static string FilePath => Path.Combine(DataDirectory, "settings.json");

    public static AppSettings Load()
    {
        try
        {
            if (File.Exists(FilePath))
            {
                var s = JsonSerializer.Deserialize<AppSettings>(File.ReadAllText(FilePath));
                if (s != null)
                {
                    s.InjectDelaySeconds = Math.Clamp(s.InjectDelaySeconds, 1, 30);
                    return s;
                }
            }
        }
        catch { /* corrupt settings: fall back to defaults */ }
        return new AppSettings();
    }

    public void Save()
    {
        try
        {
            Directory.CreateDirectory(DataDirectory);
            File.WriteAllText(FilePath, JsonSerializer.Serialize(this, new JsonSerializerOptions { WriteIndented = true }));
        }
        catch { /* non-fatal */ }
    }
}
