using System.Diagnostics;
using System.Net;
using System.Net.Sockets;
using System.Text.Json;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

namespace Olvi.Viewer;

/// <summary>
/// Optional native Windows host for the OLVI local web UI.
/// Starts the zero-dependency C service (olvi-service.exe), waits for it,
/// then shows the UI in a WebView2 control. The service remains the only
/// place that touches file decoding.
/// </summary>
public sealed class MainForm : Form
{
    private readonly WebView2 _web = new() { Dock = DockStyle.Fill };
    private Process? _service;
    private int _port;
    private string _root = "";

    public MainForm()
    {
        Text = "OLVI - Old Files Viewer";
        Width = 1180;
        Height = 800;
        MinimumSize = new Size(900, 620);
        StartPosition = FormStartPosition.CenterScreen;
        Icon = LoadIcon();
        Controls.Add(_web);
        Load += async (_, _) => await StartAsync();
        FormClosed += (_, _) => StopService();
    }

    private Icon? LoadIcon()
    {
        try
        {
            var iconPath = Path.Combine(FindRoot(), "assets", "icon.ico");
            if (File.Exists(iconPath)) return new Icon(iconPath);
        }
        catch { }
        return null;
    }

    private static string FindRoot()
    {
        // Walk up from the exe location to find the repo/app root.
        var dir = AppContext.BaseDirectory;
        for (var i = 0; i < 8 && dir != null; i++)
        {
            if (File.Exists(Path.Combine(dir, "build", "olvi-service.exe")) &&
                Directory.Exists(Path.Combine(dir, "apps", "ui")))
                return dir;
            if (Directory.Exists(Path.Combine(dir, "apps", "ui")) &&
                Directory.Exists(Path.Combine(dir, "assets")))
                return dir;
            dir = Directory.GetParent(dir)?.FullName;
        }
        // Fallback: current directory.
        return Directory.GetCurrentDirectory();
    }

    private static int PickPort()
    {
        var listener = new TcpListener(IPAddress.Loopback, 0);
        listener.Start();
        var port = ((IPEndPoint)listener.LocalEndpoint).Port;
        listener.Stop();
        return port;
    }

    private string ServiceExe()
    {
        var exe = Path.Combine(_root, "build", "olvi-service.exe");
        if (File.Exists(exe)) return exe;
        // When packaged next to the viewer.
        exe = Path.Combine(AppContext.BaseDirectory, "olvi-service.exe");
        if (File.Exists(exe)) return exe;
        return Path.Combine(_root, "build", "olvi-service.exe");
    }

    private void StartService()
    {
        var exe = ServiceExe();
        if (!File.Exists(exe))
            throw new FileNotFoundException("Could not find olvi-service.exe. Build it first (scripts/build_windows.ps1).", exe);

        _port = PickPort();
        var psi = new ProcessStartInfo
        {
            FileName = exe,
            Arguments = _port.ToString(),
            WorkingDirectory = _root,
            UseShellExecute = false,
            CreateNoWindow = true,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
        };
        // Make sure the service finds the UI/assets when launched from elsewhere.
        psi.Environment["OLVI_UI_DIR"] = Path.Combine(_root, "apps", "ui");
        psi.Environment["OLVI_ASSETS_DIR"] = Path.Combine(_root, "assets");
        psi.Environment["OLVI_MODULES_DIR"] = Path.Combine(_root, "build", "modules");
        psi.Environment["OLVI_PACKAGES_DIR"] = Path.Combine(_root, "packaging", "modules");

        _service = Process.Start(psi) ?? throw new InvalidOperationException("Failed to start olvi-service.exe");
    }

    private async Task WaitForServiceAsync()
    {
        using var http = new HttpClient { Timeout = TimeSpan.FromMilliseconds(800) };
        var url = $"http://127.0.0.1:{_port}/api/status";
        for (var i = 0; i < 60; i++)
        {
            if (_service == null || _service.HasExited)
                throw new InvalidOperationException("The OLVI service exited before it became ready.");
            try
            {
                var json = await http.GetStringAsync(url);
                using var doc = JsonDocument.Parse(json);
                if (doc.RootElement.TryGetProperty("ok", out var ok) && ok.GetBoolean())
                    return;
            }
            catch { /* not ready yet */ }
            await Task.Delay(150);
        }
        throw new TimeoutException("The OLVI service did not become ready.");
    }

    private async Task StartAsync()
    {
        try
        {
            _root = FindRoot();
            StartService();
            await WaitForServiceAsync();
            await _web.EnsureCoreWebView2Async();
            _web.CoreWebView2.Settings.AreDefaultContextMenusEnabled = true;
            _web.CoreWebView2.Settings.AreDevToolsEnabled = false;
            _web.CoreWebView2.Settings.IsStatusBarEnabled = false;
            _web.Source = new Uri($"http://127.0.0.1:{_port}/");
        }
        catch (Exception ex)
        {
            MessageBox.Show(this,
                "OLVI Viewer could not start the local service.\n\n" + ex.Message +
                "\n\nBuild the service first:\n  .\\scripts\\build_windows.ps1",
                "OLVI",
                MessageBoxButtons.OK,
                MessageBoxIcon.Error);
            Close();
        }
    }

    private void StopService()
    {
        try
        {
            if (_service != null && !_service.HasExited)
            {
                _service.Kill(entireProcessTree: true);
                _service.WaitForExit(2000);
            }
        }
        catch { }
        finally
        {
            _service?.Dispose();
            _service = null;
        }
    }
}
