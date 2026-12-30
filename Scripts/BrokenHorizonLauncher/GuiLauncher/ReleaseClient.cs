using System.Net;
using System.Net.Http.Headers;
using System.Text.Json;
using System.Text.RegularExpressions;

namespace BrokenHorizonLauncher;

internal sealed record GameRelease(string Version, string Tag, string FileName, Uri Download,
    long Size, string Sha256, long AssetId, DateTimeOffset Published);

internal sealed class ReleaseClient(HttpClient http)
{
    internal const string Repo = "TheGoldDynomite/BrokenHorizon";
    internal const string ReleasesPage = "https://github.com/" + Repo + "/releases";
    private const string Api = "https://api.github.com/repos/" + Repo + "/releases";
    private const string LegacyZip = "BrokenHorizon-FirstLight-Development.zip";

    internal static HttpClient CreateClient()
    {
        var client = new HttpClient { Timeout = TimeSpan.FromSeconds(45) };
        client.DefaultRequestHeaders.UserAgent.ParseAdd("BrokenHorizonLauncher/2.0");
        return client;
    }

    public async Task<GameRelease> LatestAsync(CancellationToken token)
    {
        // Respect GitHub's designated latest release, even for a non-numeric tag.
        using var latest = await http.GetAsync(Api + "/latest", token);
        if (latest.StatusCode != HttpStatusCode.NotFound)
        {
            latest.EnsureSuccessStatusCode();
            using var json = JsonDocument.Parse(await latest.Content.ReadAsStreamAsync(token));
            if (Parse(json.RootElement) is { } game) return game;
        }

        // A launcher-only release should not hide the most recent game build.
        using var list = await http.GetAsync(Api + "?per_page=30", token);
        list.EnsureSuccessStatusCode();
        using var all = JsonDocument.Parse(await list.Content.ReadAsStreamAsync(token));
        foreach (var item in all.RootElement.EnumerateArray())
            if (Parse(item) is { } game) return game;
        throw new InvalidDataException("No Windows game build is available on GitHub yet.");
    }

    internal static GameRelease? Parse(JsonElement release)
    {
        if (release.GetProperty("draft").GetBoolean() || release.GetProperty("prerelease").GetBoolean()) return null;
        var tag = release.GetProperty("tag_name").GetString()!;
        string? name = release.GetProperty("name").GetString();
        var matches = new List<JsonElement>();
        foreach (var asset in release.GetProperty("assets").EnumerateArray())
        {
            string file = asset.GetProperty("name").GetString()!;
            if (asset.GetProperty("state").GetString() != "uploaded" ||
                !Regex.IsMatch(file, @"^BrokenHorizon(?:[-_.](?:FirstLight|Windows(?:NoEditor)?|Win64|Shipping|Development|Game|v?\d+))*\.zip$",
                    RegexOptions.IgnoreCase | RegexOptions.CultureInvariant)) continue;
            matches.Add(asset);
        }
        if (matches.Count == 0) return null;
        var ranked = matches.OrderBy(a => Rank(a.GetProperty("name").GetString()!)).ToList();
        var best = ranked[0];
        var fileName = best.GetProperty("name").GetString()!;
        if (ranked.Count > 1 && Rank(fileName) == Rank(ranked[1].GetProperty("name").GetString()!))
            throw new InvalidDataException("Multiple game packages match this release. Check the release files.");
        if (!best.TryGetProperty("digest", out var digest) ||
            digest.GetString() is not string hash || !Regex.IsMatch(hash, @"^sha256:[0-9a-fA-F]{64}$"))
            throw new InvalidDataException("GitHub has not supplied a SHA-256 checksum for this build.");
        long size = best.GetProperty("size").GetInt64();
        if (size <= 0) throw new InvalidDataException("GitHub reported an empty game package.");
        var url = new Uri(best.GetProperty("browser_download_url").GetString()!);
        if (url.GetLeftPart(UriPartial.Authority) != "https://github.com" ||
            !url.AbsolutePath.StartsWith("/" + Repo + "/releases/download/", StringComparison.OrdinalIgnoreCase) ||
            !url.AbsolutePath.EndsWith("/" + fileName, StringComparison.Ordinal))
            throw new InvalidDataException("Unexpected release download address.");
        return new(string.IsNullOrWhiteSpace(name) ? tag : name, tag, fileName, url, size,
            hash[7..].ToLowerInvariant(), best.GetProperty("id").GetInt64(),
            release.GetProperty("published_at").GetDateTimeOffset());
    }

    private static int Rank(string file) =>
        file.Equals("BrokenHorizon-Win64.zip", StringComparison.OrdinalIgnoreCase) ? 0 :
        file.Contains("Shipping", StringComparison.OrdinalIgnoreCase) ? 1 :
        file.Equals(LegacyZip, StringComparison.OrdinalIgnoreCase) ? 2 : 3;

    public async Task DownloadAsync(GameRelease game, string path, Action<long> report, CancellationToken token)
    {
        long start = File.Exists(path) ? new FileInfo(path).Length : 0;
        if (start == game.Size) return;
        if (start > game.Size) start = 0;
        using var request = new HttpRequestMessage(HttpMethod.Get, game.Download);
        if (start > 0) request.Headers.Range = new RangeHeaderValue(start, game.Size - 1);
        using var response = await http.SendAsync(request, HttpCompletionOption.ResponseHeadersRead, token);
        if (start > 0 && response.StatusCode is HttpStatusCode.RequestedRangeNotSatisfiable or HttpStatusCode.NotImplemented)
        {
            File.Delete(path);
            await DownloadAsync(game, path, report, token);
            return;
        }
        response.EnsureSuccessStatusCode();
        if (response.StatusCode == HttpStatusCode.OK) start = 0;
        else if (response.StatusCode != HttpStatusCode.PartialContent ||
                 response.Content.Headers.ContentRange?.From != start ||
                 response.Content.Headers.ContentRange?.Length != game.Size)
            throw new InvalidDataException("Unexpected download range. Please retry.");
        await using var input = await response.Content.ReadAsStreamAsync(token);
        await using var output = new FileStream(path, start > 0 ? FileMode.Append : FileMode.Create,
            FileAccess.Write, FileShare.None, 131072, true);
        byte[] buffer = new byte[256 * 1024];
        long received = start;
        report(start);
        using var idle = CancellationTokenSource.CreateLinkedTokenSource(token);
        while (true)
        {
            idle.CancelAfter(TimeSpan.FromSeconds(45));
            int n = await input.ReadAsync(buffer, idle.Token);
            if (n == 0) break;
            received += n;
            if (received > game.Size) throw new InvalidDataException("Download exceeded the published size.");
            await output.WriteAsync(buffer.AsMemory(0, n), token);
            report(received);
        }
        if (received != game.Size) throw new EndOfStreamException("Download interrupted. Retry to resume.");
    }
}
