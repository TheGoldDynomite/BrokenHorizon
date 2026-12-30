using System.Diagnostics;
using System.Text.Json;

namespace BrokenHorizonLauncher;

internal static class Program
{
    [STAThread]
    private static void Main()
    {
        using var instance = new Mutex(true, @"Local\BrokenHorizonLauncher", out bool owner);
        if (!owner)
        {
            MessageBox.Show("The launcher is already open.", "Broken Horizon");
            return;
        }
        ApplicationConfiguration.Initialize();
        Application.Run(new LauncherForm());
    }
}

internal sealed class LauncherForm : Form
{
    private static readonly string Root = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "BrokenHorizon");
    private readonly GameStore store = new(Root);
    private readonly HttpClient http = ReleaseClient.CreateClient();
    private readonly Label section, status, detail;
    private readonly Button primary, secondary, check, folder;
    private readonly CheckBox automatic;
    private readonly Panel track, fill;
    private GameRelease? release;
    private CancellationTokenSource? work;
    private bool closing;
    private enum ActionKind { Check, Install, Play, Cancel }
    private ActionKind action;
    private static readonly Color Orange = Color.FromArgb(255, 172, 97);
    private static readonly Color Gray = Color.FromArgb(176, 193, 200);
    private static readonly Color Surface = Color.FromArgb(16, 25, 30);
    private static readonly string Preference = Path.Combine(Root, "launcher-preferences.json");

    internal LauncherForm()
    {
        Text = "Broken Horizon Launcher";
        Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        StartPosition = FormStartPosition.CenterScreen;
        FormBorderStyle = FormBorderStyle.FixedSingle;
        MaximizeBox = false;
        BackColor = Surface;
        ForeColor = Color.WhiteSmoke;
        AutoScaleDimensions = new SizeF(96, 96);
        AutoScaleMode = AutoScaleMode.Dpi;
        ClientSize = new Size(900, 504);
        DoubleBuffered = true;
        var hero = new PictureBox { Image = HorizonArt.Draw(), SizeMode = PictureBoxSizeMode.StretchImage };
        hero.SetBounds(0, 0, 900, 300);
        Controls.Add(hero);
        Label Caption(int x, int y, int w, int h, int size, Color color, bool bold = false)
        {
            var caption = new Label { ForeColor = color, AutoEllipsis = true, UseMnemonic = false,
                Font = new Font("Segoe UI", size, bold ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel) };
            caption.SetBounds(x,y,w,h);
            Controls.Add(caption);
            return caption;
        }
        Button ButtonAt(string text, int x, int y, int width, int height, bool main = false)
        {
            var button = new Button { Text = text, BackColor = main ? Orange : Surface,
                ForeColor = main ? Surface : Gray, FlatStyle = FlatStyle.Flat, Cursor = Cursors.Hand,
                Font = new Font("Segoe UI", main ? 17 : 14, main ? FontStyle.Bold : FontStyle.Regular, GraphicsUnit.Pixel) };
            button.FlatAppearance.BorderSize = 0;
            button.FlatAppearance.MouseOverBackColor = main ? Color.FromArgb(255,193,132) : Color.FromArgb(38,51,57);
            button.SetBounds(x,y,width,height);
            Controls.Add(button);
            return button;
        }
        section = Caption(42,298,556,22,13,Orange,true);
        status = Caption(40,323,555,41,27,ForeColor,true);
        detail = Caption(42,367,550,44,15,Gray);
        primary = ButtonAt("CHECKING…",625,318,230,55,true);
        secondary = ButtonAt("Play installed version",625,376,230,34);
        secondary.Visible = false;
        primary.Enabled = false;
        track = new Panel { BackColor = Color.FromArgb(49,64,70) };
        track.SetBounds(45,419,810,3);
        fill = new Panel { BackColor = Orange, Width = 0, Dock = DockStyle.Left };
        track.Controls.Add(fill);
        Controls.Add(track);
        automatic = new CheckBox { Text = "Update automatically", Checked = true, ForeColor = Gray,
            Cursor = Cursors.Hand, Font = new Font("Segoe UI",14,GraphicsUnit.Pixel) };
        automatic.SetBounds(45,442,215,38);
        Controls.Add(automatic);
        check = ButtonAt("Check for updates",396,442,154,38);
        folder = ButtonAt("Install folder",559,442,125,38);
        var releases = ButtonAt("GitHub releases  ↗",696,442,160,38);

        Shown += async (_,_) =>
        {
            try
            {
                if (File.Exists(Preference))
                    automatic.Checked = JsonSerializer.Deserialize<bool>(File.ReadAllText(Preference));
                else
                {
                    string config = Path.Combine(AppContext.BaseDirectory, "launcher-config.json");
                    if (File.Exists(config))
                    {
                        using var doc = JsonDocument.Parse(File.ReadAllText(config));
                        if (doc.RootElement.ValueKind == JsonValueKind.Object &&
                            doc.RootElement.TryGetProperty("AutoUpdate", out var setting))
                            automatic.Checked = setting.ValueKind != JsonValueKind.False;
                    }
                }
            }
            catch (Exception ex) when (ex is IOException or JsonException or UnauthorizedAccessException) { }
            await RunAsync(false);
        };
        automatic.Click += (_,_) =>
        {
            try
            {
                Directory.CreateDirectory(Root);
                File.WriteAllText(Preference, JsonSerializer.Serialize(automatic.Checked));
            }
            catch (Exception ex) { MessageBox.Show(this, ex.Message, "Could not save preference"); }
        };
        primary.Click += async (_,_) =>
        {
            switch (action)
            {
                case ActionKind.Play: Play(); break;
                case ActionKind.Check: await RunAsync(false); break;
                case ActionKind.Install: await RunAsync(true); break;
                case ActionKind.Cancel: work?.Cancel(); break;
            }
        };
        secondary.Click += (_,_) => Play();
        check.Click += async (_,_) => await RunAsync(false);
        folder.Click += (_,_) => Open(Directory.Exists(store.Game) ? store.Game : Root);
        releases.Click += (_,_) => Open(ReleaseClient.ReleasesPage);
        FormClosing += (_, e) =>
        {
            if (work is null) return;
            e.Cancel = closing = true;
            work.Cancel();
        };
        FormClosed += (_,_) => { hero.Image.Dispose(); http.Dispose(); };
    }

    private void Display(string category, string title, string description, ActionKind kind, string button, bool local = false)
    {
        section.Text = category;
        status.Text = title;
        detail.Text = description;
        primary.Text = button;
        action = kind;
        primary.Enabled = true;
        check.Enabled = kind != ActionKind.Cancel;
        secondary.Visible = local && kind is ActionKind.Install or ActionKind.Check;
        fill.Width = 0;
    }

    private void Available(GameRelease game, Installed? local)
    {
        string date = game.Published.ToLocalTime().ToString("MMM d, yyyy");
        Display(local == null ? "AVAILABLE TO INSTALL" : "UPDATE AVAILABLE", game.Version,
            $"Windows 64-bit     ·     {game.Size / 1048576d:N1} MiB     ·     {date}",
            ActionKind.Install, local == null ? "INSTALL GAME" : "UPDATE GAME", local != null);
    }

    internal void Preview(GameRelease game) => Available(game, null);

    private async Task RunAsync(bool install)
    {
        if (work != null) return;
        using var job = new CancellationTokenSource();
        work = job;
        try
        {
            store.Recover();
            Installed? local = store.Current();
            var api = new ReleaseClient(http);
            if (!install)
            {
                Display("GITHUB RELEASES", "Checking for updates", "Looking for the latest Windows build.", ActionKind.Cancel, "CANCEL");
                release = null;
                release = await api.LatestAsync(job.Token);
                if (local?.Sha256 == release.Sha256)
                {
                    Ready(release.Version);
                    return;
                }
                if (local is null || !automatic.Checked || GameStore.GameRunning())
                {
                    Available(release, local);
                    return;
                }
            }
            var target = release ?? throw new InvalidOperationException("Check for updates again.");
            Display("WINDOWS  /  " + target.Version.ToUpperInvariant(), "Starting download", target.FileName, ActionKind.Cancel, "CANCEL");
            var progress = new Progress<InstallProgress>(p =>
            {
                if (work != job) return;
                status.Text = p.Status + (p.Fraction > 0 ? $"    {p.Fraction:P0}" : "");
                detail.Text = p.Detail;
                fill.Width = (int)(track.Width * Math.Clamp(p.Fraction, 0, 1));
            });
            await Task.Run(() => store.InstallAsync(api, target, progress, job.Token), job.Token);
            Ready(target.Version);
        }
        catch (Exception ex)
        {
            bool playable = false;
            try { playable = store.Playable; } catch (Exception) { }
            bool cancelled = job.IsCancellationRequested;
            string message = cancelled ? "You can try again whenever you're ready." : ex switch
            {
                HttpRequestException { StatusCode: System.Net.HttpStatusCode.Forbidden } =>
                    "GitHub temporarily limited requests. Try again later.",
                HttpRequestException or OperationCanceledException => "Could not reach GitHub. Check your connection and retry.",
                _ => ex.Message
            };
            Display(playable ? "INSTALLED COPY AVAILABLE" : "GITHUB RELEASES",
                cancelled ? "Cancelled" : "Update unavailable", message, ActionKind.Check, "RETRY", playable);
        }
        finally
        {
            work = null;
            if (closing) Close();
        }
    }

    private void Ready(string version) =>
        Display("UP TO DATE", version, "Installed and ready to play.", ActionKind.Play, "PLAY", true);

    private void Open(string target)
    {
        try { Process.Start(new ProcessStartInfo(target) { UseShellExecute = true }); }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, Text); }
    }

    private void Play()
    {
        if (work != null) return;
        try
        {
            if (GameStore.GameRunning()) throw new IOException("Broken Horizon is already running.");
            if (!store.Playable) throw new IOException("Game files are missing. Check for updates to install again.");
            Process.Start(new ProcessStartInfo(store.Executable) { WorkingDirectory = store.Game, UseShellExecute = false });
            Close();
        }
        catch (Exception ex) { MessageBox.Show(this, ex.Message, "Could not start Broken Horizon"); }
    }
}
