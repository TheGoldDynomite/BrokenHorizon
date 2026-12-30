using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;
using System.Net;
using System.Net.Http.Headers;

namespace BrokenHorizonLauncher;

internal static class LauncherTests
{
    private const string GameZip = "BrokenHorizon-FirstLight-Development.zip";

    private static void Check(bool ok, string text)
    {
        if (!ok) throw new Exception("FAILED: " + text);
        Console.WriteLine("PASS " + text);
    }

    [STAThread]
    static void Main(string[] args)
    {
        if (args is ["--preview", var path])
        {
            ApplicationConfiguration.Initialize();
            using var form = new LauncherForm();
            form.Preview(new GameRelease("Broken Horizon 0.0.1", "Update", GameZip,
                new Uri($"{ReleaseClient.ReleasesPage}/download/Update/{GameZip}"),
                593_797_963, new string('e', 64), 1, new DateTimeOffset(2026, 7, 30, 12, 0, 0, TimeSpan.Zero)));
            form.CreateControl();
            // Hidden forms can defer creating child handles until Shown, which checks for updates.
            static void CreateHandles(Control control)
            {
                _ = control.Handle;
                foreach (Control child in control.Controls) CreateHandles(child);
            }
            CreateHandles(form);
            form.PerformLayout();
            using var bitmap = new Bitmap(form.Width, form.Height);
            form.DrawToBitmap(bitmap, new Rectangle(Point.Empty, bitmap.Size));
            bitmap.Save(path, System.Drawing.Imaging.ImageFormat.Png);
            return;
        }
        Run(args).GetAwaiter().GetResult();
    }

    static async Task Run(string[] args)
    {
        var dir = Path.Combine(Path.GetTempPath(), "BH-Test-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(dir);
        try
        {
            var store = new GameStore(dir);
            IProgress<InstallProgress> log = new Reporter();
            if (args.Contains("--live"))
            {
                using var http = ReleaseClient.CreateClient();
                var api = new ReleaseClient(http);
                var remote = await api.LatestAsync(default);
                Console.WriteLine($"{remote.Version} / {remote.FileName} / {remote.Size} bytes");
                await store.InstallAsync(api, remote, log, default);
                Check(store.Current()?.Sha256 == remote.Sha256, "real ZIP validated, installed and recognized");
                return;
            }
            var hash = new string('e', 64);
            object Asset(string file) => new
            {
                name = file, state = "uploaded", id = 1, size = 500, digest = "sha256:" + hash,
                browser_download_url = $"{ReleaseClient.ReleasesPage}/download/Update/{file}"
            };
            JsonElement Release(bool preview, params string[] files) => JsonSerializer.SerializeToElement(new
            {
                draft = false, prerelease = preview, published_at = DateTimeOffset.UtcNow, name = "Test",
                tag_name = "Update", assets = files.Select(Asset)
            });
            GameRelease? Parse(bool preview, params string[] files) => ReleaseClient.Parse(Release(preview, files));
            const string game = GameZip;
            const string launcher = "BrokenHorizonLauncher-Win64.zip";
            var release = Parse(false, launcher, game)!;
            Check(release.FileName == game && Parse(false, launcher) == null, "launcher assets excluded");
            Check(Parse(true, game) == null, "preview skipped");
            Check(Parse(false, "BrokenHorizon-v1.2.3-Win64.zip") != null, "versioned ZIP recognized");
            var latest = Release(false, launcher);
            using (var github = new HttpClient(new ReleaseFeed(latest,
                [latest, Release(true, "BrokenHorizon-v3.zip"), Release(false, game), Release(false, "BrokenHorizon-v1.zip")])))
            {
                var fallback = await new ReleaseClient(github).LatestAsync(default);
                Check(fallback.FileName == game, "launcher-only latest falls back to the newest stable game");
            }
            var fake = new Fake();
            using var client = new HttpClient(fake);
            var downloader = new ReleaseClient(client);
            GameRelease Build(string version, bool invalid = false, bool escape = false)
            {
                using var output = new MemoryStream();
                using (var zip = new ZipArchive(output, ZipArchiveMode.Create, true))
                {
                    void Add(string name, byte[] data)
                    {
                        using var stream = zip.CreateEntry(name).Open();
                        stream.Write(data);
                    }
                    byte[] exe = new byte[128];
                    exe[0] = 77; exe[1] = 90; exe[60] = 64; exe[64] = 80; exe[65] = 69;
                    Add("Windows/BrokenHorizon.exe", exe);
                    Add("Windows/BrokenHorizon/Binaries/Win64/BrokenHorizon.exe", exe);
                    if (!invalid) Add("Windows/BrokenHorizon/Content/Paks/Game.pak", [1, (byte)version[0]]);
                    if (escape) Add("../escape.txt", [1]);
                }
                fake.Bytes = output.ToArray();
                return release with { Version = version, Size = fake.Bytes.Length,
                    Sha256 = Convert.ToHexString(SHA256.HashData(fake.Bytes)).ToLowerInvariant() };
            }
            var first = Build("1");
            var ignored = Path.Combine(dir, "ignored-range.partial");
            File.WriteAllBytes(ignored, new byte[50]);
            fake.IgnoreRange = true;
            await downloader.DownloadAsync(first, ignored, _ => { }, default);
            Check(fake.Start == 50 && File.ReadAllBytes(ignored).SequenceEqual(fake.Bytes),
                "full response to a range request replaces the partial file");
            fake.IgnoreRange = false;
            var partial = Path.Combine(dir, "LauncherDownloads", first.Sha256 + ".partial");
            Directory.CreateDirectory(Path.GetDirectoryName(partial)!);
            File.WriteAllBytes(partial, fake.Bytes[..50]);
            await store.InstallAsync(downloader, first, log, default);
            Check(fake.Start == 50 && store.Current()?.Version == "1", "resume and install");
            var save = Path.Combine(store.Game, "BrokenHorizon", "Saved", "SaveGames", "campaign.sav");
            Directory.CreateDirectory(Path.GetDirectoryName(save)!);
            File.WriteAllText(save, "test");
            async Task Reject(GameRelease bad, string reason)
            {
                try { await store.InstallAsync(downloader, bad, log, default); throw new Exception("accepted " + reason); }
                catch (InvalidDataException) { Check(store.Current()?.Version == "1", "old game retained after " + reason); }
            }
            await Reject(first with { Sha256 = hash }, "wrong digest");
            await Reject(Build("2", invalid:true), "incomplete ZIP");
            await Reject(Build("2", escape:true), "unsafe ZIP");
            var next = Build("2");
            using var cancelled = new CancellationTokenSource();
            cancelled.Cancel();
            try { await store.InstallAsync(downloader, next, log, cancelled.Token); throw new Exception("ignored cancellation"); }
            catch (OperationCanceledException) { Check(store.Current()?.Version == "1", "cancelled update"); }
            await store.InstallAsync(downloader, next, log, default);
            Check(store.Current()?.Version == "2" && File.ReadAllText(save) == "test", "same-tag update preserves saves");
            Directory.Move(store.Game, Path.Combine(dir, "InterruptedStage"));
            store.Recover();
            Check(store.Current()?.Version == "1" && File.ReadAllText(save) == "test", "recover interrupted swap");
        }
        finally { Directory.Delete(dir, true); }
    }

    private sealed class Reporter : IProgress<InstallProgress>
    {
        private string last = "";
        public void Report(InstallProgress value)
        {
            if (value.Status != last) Console.WriteLine(last = value.Status);
        }
    }

    private sealed class ReleaseFeed(JsonElement latest, JsonElement[] releases) : HttpMessageHandler
    {
        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken token)
        {
            const string endpoint = "https://api.github.com/repos/" + ReleaseClient.Repo + "/releases";
            string json = request.RequestUri?.AbsoluteUri switch
            {
                endpoint + "/latest" => latest.GetRawText(),
                endpoint + "?per_page=30" => JsonSerializer.Serialize(releases),
                _ => throw new Exception("Unexpected release request " + request.RequestUri)
            };
            return Task.FromResult(new HttpResponseMessage(HttpStatusCode.OK) { Content = new StringContent(json) });
        }
    }

    private sealed class Fake : HttpMessageHandler
    {
        public byte[] Bytes = [];
        public int Start;
        public bool IgnoreRange;
        protected override Task<HttpResponseMessage> SendAsync(HttpRequestMessage request, CancellationToken token)
        {
            Start = (int)(request.Headers.Range?.Ranges.Single().From ?? 0);
            int offset = IgnoreRange ? 0 : Start;
            var response = new HttpResponseMessage(offset > 0 ? HttpStatusCode.PartialContent : HttpStatusCode.OK)
                { Content = new ByteArrayContent(Bytes[offset..]) };
            if (offset > 0) response.Content.Headers.ContentRange = new ContentRangeHeaderValue(offset, Bytes.Length - 1, Bytes.Length);
            return Task.FromResult(response);
        }
    }
}
