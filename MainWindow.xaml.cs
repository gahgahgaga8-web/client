using System.Diagnostics;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Input;

namespace QuartzLauncher;

public partial class MainWindow : Window
{
    private readonly AppSettings _settings = AppSettings.Load();
    private CancellationTokenSource? _cts;

    public MainWindow()
    {
        InitializeComponent();
        VersionText.Text = "v" + (typeof(MainWindow).Assembly.GetName().Version?.ToString(3) ?? "0.1.0");
        CloseAfterBox.IsChecked = _settings.CloseAfterInject;
        DelaySlider.Value = _settings.InjectDelaySeconds;
        UpdateDelayLabel();
    }

    private void DragWindow(object sender, MouseButtonEventArgs e)
    {
        if (e.ButtonState != MouseButtonState.Pressed) return;
        try { DragMove(); } catch (InvalidOperationException) { }
    }

    private void MinimizeClick(object sender, RoutedEventArgs e) => WindowState = WindowState.Minimized;

    private void CloseClick(object sender, RoutedEventArgs e) => Close();

    private async void LaunchClick(object sender, RoutedEventArgs e)
    {
        // While running, the same button cancels.
        if (_cts != null)
        {
            _cts.Cancel();
            return;
        }

        _cts = new CancellationTokenSource();
        LaunchLabel.Text = "Cancel";
        SettingsButton.IsEnabled = false;
        try
        {
            var progress = new Progress<string>(s => StatusText.Text = s);
            await ClientRunner.RunAsync(_settings, progress, _cts.Token);
            StatusText.Text = "Injected — have fun!";
            if (_settings.CloseAfterInject)
            {
                await Task.Delay(1200);
                Close();
            }
        }
        catch (OperationCanceledException) { StatusText.Text = "Cancelled"; }
        catch (Exception ex) { StatusText.Text = ex.Message; }
        finally
        {
            _cts?.Dispose();
            _cts = null;
            LaunchLabel.Text = "Launch";
            SettingsButton.IsEnabled = true;
        }
    }

    private void OpenSettingsClick(object sender, RoutedEventArgs e)
    {
        MainPanel.Visibility = Visibility.Collapsed;
        SettingsPanel.Visibility = Visibility.Visible;
    }

    private void CloseSettingsClick(object sender, RoutedEventArgs e)
    {
        _settings.CloseAfterInject = CloseAfterBox.IsChecked == true;
        _settings.InjectDelaySeconds = (int)DelaySlider.Value;
        _settings.Save();
        SettingsPanel.Visibility = Visibility.Collapsed;
        MainPanel.Visibility = Visibility.Visible;
    }

    private void DelayChanged(object sender, RoutedPropertyChangedEventArgs<double> e) => UpdateDelayLabel();

    private void UpdateDelayLabel()
    {
        if (DelayLabel != null && DelaySlider != null)
            DelayLabel.Text = $"Inject delay: {(int)DelaySlider.Value} s";
    }

    private void OpenFolderClick(object sender, RoutedEventArgs e)
    {
        try
        {
            Directory.CreateDirectory(AppSettings.DataDirectory);
            Process.Start(new ProcessStartInfo { FileName = AppSettings.DataDirectory, UseShellExecute = true });
        }
        catch { /* non-fatal */ }
    }
}
