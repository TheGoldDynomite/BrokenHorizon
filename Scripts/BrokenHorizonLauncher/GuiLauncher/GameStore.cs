using System.Diagnostics;
using System.IO.Compression;
using System.Security.Cryptography;
using System.Text.Json;

namespace BrokenHorizonLauncher;

internal record InstallProgress(string Status, double Fraction, string Detail);
internal record Installed(string Version, string Sha256);

internal sealed class GameStore(string root)
{
    const string Receipt = ".bh-install.json";
    public string Game => Path.Combine(root, "Game");
    private string Backup => Path.Combine(root, "LauncherBackup");
    private string Cache => Path.Combine(root, "LauncherDownloads");
    public string Executable => Path.Combine(Game, "BrokenHorizon.exe");
    public bool Playable => ValidPayload(Game);

    public void Recover()
    {
        Directory.CreateDirectory(root);
        if (!Directory.Exists(Game) && Directory.Exists(Backup))
            Directory.Move(Backup, Game);
    }

    public Installed? Current()
    {
        if (!Playable) return null;
        var path = Path.Combine(Game, Receipt);
        try
        {
            if (File.Exists(path))
                return JsonSerializer.Deserialize<Installed>(File.ReadAllText(path)) ?? new("Local build", "");
        }
        catch (JsonException) { }
        return new("Local build", "");
    }

    public static bool GameRunning()
    {
        foreach (string name in new[] { "BrokenHorizon", "BrokenHorizon-Win64-Shipping", "BrokenHorizon-Win64-Development" })
        {
            var processes = Process.GetProcessesByName(name);
            foreach (var process in processes) process.Dispose();
            if (processes.Length > 0) return true;
        }
        return false;
    }

    static bool ValidExe(string path)
    {
        if (!File.Exists(path)) return false;
        using var file = File.OpenRead(path);
        using var reader = new BinaryReader(file);
        if (file.Length < 128 || reader.ReadUInt16() != 0x5a4d) return false;
        file.Position = 60;
        long pe = reader.ReadUInt32();
        if (pe < 64 || pe > file.Length - 6) return false;
        file.Position = pe;
        return reader.ReadUInt32() == 0x4550;
    }

    static bool ValidPayload(string dir)
    {
        string data = Path.Combine(dir, "BrokenHorizon");
        string paks = Path.Combine(data, "Content", "Paks");
        var binaries = Path.Combine(data, "Binaries", "Win64");
        return ValidExe(Path.Combine(dir, "BrokenHorizon.exe")) && Directory.Exists(paks) &&
            Directory.EnumerateFiles(paks, "*.pak").Any(p => new FileInfo(p).Length > 0) &&
            Directory.Exists(binaries) && Directory.EnumerateFiles(binaries, "BrokenHorizon*.exe").Any(ValidExe);
    }

    public async Task InstallAsync(ReleaseClient api, GameRelease release,
        IProgress<InstallProgress> progress, CancellationToken token)
    {
        Recover();
        if (GameRunning()) throw new IOException("Close Broken Horizon before updating.");
        Directory.CreateDirectory(Cache);
        string archive = Path.Combine(Cache, release.Sha256 + ".partial");
        var elapsed = Stopwatch.StartNew();
        long first = -1, last = -200;
        await api.DownloadAsync(release, archive, bytes =>
        {
            if (first == -1) first = bytes;
            if (elapsed.ElapsedMilliseconds - last < 120 && bytes != release.Size) return;
            last = elapsed.ElapsedMilliseconds;
            double rate = (bytes - first) / Math.Max(.1, elapsed.Elapsed.TotalSeconds) / 1048576;
            progress.Report(new("Downloading game", (double)bytes / release.Size,
                $"{bytes / 1048576d:N1} / {release.Size / 1048576d:N1} MiB    ·    {rate:N1} MiB/s"));
        }, token);

        progress.Report(new("Verifying download", 0, "Checking the SHA-256 checksum from GitHub"));
        string hash;
        await using (var zip = File.OpenRead(archive))
            hash = Convert.ToHexString(await SHA256.HashDataAsync(zip, token));
        if (!hash.Equals(release.Sha256, StringComparison.OrdinalIgnoreCase))
        {
            File.Delete(archive);
            throw new InvalidDataException("Checksum mismatch. Download the game again.");
        }

        string stage = Path.Combine(Cache, "stage-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(stage);
        try
        {
            string payload = Unpack(archive, stage, progress, token);
            if (GameRunning()) throw new IOException("Close Broken Horizon before updating.");
            progress.Report(new("Finishing installation", 1, "Preserving local saves and settings"));
            foreach (string folder in new[] { "Saved", Path.Combine("BrokenHorizon", "Saved") })
                CopySaves(Path.Combine(Game, folder), Path.Combine(payload, folder), token);
            File.WriteAllText(Path.Combine(payload, Receipt),
                JsonSerializer.Serialize(new Installed(release.Version, release.Sha256)));
            token.ThrowIfCancellationRequested();
            // Same-volume renames. A crash between them is repaired by Recover().
            if (Directory.Exists(Backup)) Directory.Delete(Backup, true);
            if (Directory.Exists(Game)) Directory.Move(Game, Backup);
            try { Directory.Move(payload, Game); }
            catch { Recover(); throw; }
            try { File.Delete(archive); } catch (IOException) { }
        }
        finally
        {
            try { if (Directory.Exists(stage)) Directory.Delete(stage, true); }
            catch (IOException) { }
        }
    }

    private static string Unpack(string archive, string stage, IProgress<InstallProgress> progress, CancellationToken token)
    {
        using var zip = ZipFile.OpenRead(archive);
        long length = zip.Entries.Sum(e => e.Length);
        if (length <= 0 || length > new DriveInfo(Path.GetPathRoot(stage)!).AvailableFreeSpace)
            throw new IOException("The archive is empty or there is not enough free disk space.");
        long done = 0;
        var timer = Stopwatch.StartNew();
        var buffer = new byte[262144];
        string boundary = stage + Path.DirectorySeparatorChar;
        progress.Report(new("Installing game", 0, "Extracting Windows files"));
        foreach (var entry in zip.Entries)
        {
            token.ThrowIfCancellationRequested();
            string relative = entry.FullName.Replace('/', '\\');
            string dest = Path.GetFullPath(Path.Combine(stage, relative));
            if (!dest.StartsWith(boundary, StringComparison.OrdinalIgnoreCase) ||
                Path.IsPathRooted(relative) || relative.Contains(':') ||
                relative.Split('\\').Any(part => part is ".." || part.EndsWith(' ') || part.EndsWith('.')))
                throw new InvalidDataException("Unsafe path in the release ZIP.");
            if (relative.EndsWith('\\')) continue;
            Directory.CreateDirectory(Path.GetDirectoryName(dest)!);
            using var src = entry.Open();
            using var output = new FileStream(dest, FileMode.CreateNew, FileAccess.Write, FileShare.None);
            int n;
            while ((n = src.Read(buffer)) > 0)
            {
                token.ThrowIfCancellationRequested();
                output.Write(buffer, 0, n);
                done += n;
                if (timer.ElapsedMilliseconds < 120) continue;
                timer.Restart();
                progress.Report(new("Installing game", (double)done / length, Path.GetFileName(dest)));
            }
            if (output.Length != entry.Length) throw new InvalidDataException("Incomplete game archive.");
        }
        var candidates = Directory.EnumerateFiles(stage, "BrokenHorizon.exe", SearchOption.AllDirectories)
            .Select(path => Path.GetDirectoryName(path)!).Where(ValidPayload).Take(2).ToList();
        if (candidates.Count != 1)
            throw new InvalidDataException("The release does not contain one complete Windows game.");
        return candidates[0];
    }

    static void CopySaves(string from, string to, CancellationToken token)
    {
        if (!Directory.Exists(from)) return;
        if ((File.GetAttributes(from) & FileAttributes.ReparsePoint) != 0)
            throw new IOException("A linked save folder needs manual backup before updating.");
        Directory.CreateDirectory(to);
        foreach (string file in Directory.EnumerateFiles(from))
        {
            token.ThrowIfCancellationRequested();
            File.Copy(file, Path.Combine(to, Path.GetFileName(file)), true);
        }
        foreach (string child in Directory.EnumerateDirectories(from))
            CopySaves(child, Path.Combine(to, Path.GetFileName(child)), token);
    }
}
