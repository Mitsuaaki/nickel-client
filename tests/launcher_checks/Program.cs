// Offline checks of the launcher's pure logic, compiled against the launcher's own sources (see launcher-checks.csproj).
// Each check prints "ok" or "FAIL" with its name; the exit code is 0 when every check passes, 1 otherwise.
//
//   dotnet run --project tests/launcher_checks -c Release

using System.Security.Cryptography;
using System.Text;
using Nickel.Desktop;

var checks = new List<(string Name, Func<bool> Run)>();
void Check(string name, Func<bool> run) => checks.Add((name, run));

void PreferenceCheck(string name, Func<string, bool> run) => Check("preferences: " + name, () =>
{
 var folder = Directory.CreateTempSubdirectory("NickelPreferences-");
 try { return run(Path.Combine(folder.FullName, "preferences.json")); }
 finally { folder.Delete(true); }
});
PreferenceCheck("new installation, two saves and a backup", f =>
{
 var p = Preferences.Load(f);
 p.Theme = 1; p.Save(); p.Theme = 4; p.Save();
 return Preferences.Load(f).Theme == 4 && Preferences.Load(f + ".bak").Theme == 1;
});
PreferenceCheck("keep damaged original until an explicit save", f =>
{
 File.WriteAllText(f, "{\"UsageStatistics\":false");
 var p = Preferences.Load(f);
 if (!p.Recovery || p.UsageStatistics || p.DiscordPresence || p.AutomaticLoad ||
     File.ReadAllText(f) != "{\"UsageStatistics\":false") return false;
 p.Theme = 3; p.Save();
 return !p.Recovery && Preferences.Load(f).Theme == 3 &&
   File.ReadAllText(Directory.GetFiles(Path.GetDirectoryName(f)!, "*.damaged-*").Single()) == "{\"UsageStatistics\":false";
});
PreferenceCheck("recover useful settings without sharing", f =>
{
 var p = Preferences.Load(f); p.Theme = 4; p.AutomaticLoad = true; p.Save(); p.Theme = 3; p.Save();
 File.WriteAllText(f, "null");
 var recovered = Preferences.Load(f);
 return recovered.Recovery && recovered.FromBackup && recovered.Theme == 4 &&
  !recovered.UsageStatistics && !recovered.DiscordPresence && !recovered.AutomaticLoad;
});
PreferenceCheck("locked file never becomes a new install", f =>
{
 File.WriteAllText(f, "{}");
 using var file = File.Open(f, FileMode.Open, FileAccess.Read, FileShare.None);
 var p = Preferences.Load(f);
 try { p.Save(); return false; } catch (IOException) { return p.Unreadable && !p.UsageStatistics && !p.DiscordPresence; }
});
PreferenceCheck("stale writer cannot undo another window", f =>
{
 var a = Preferences.Load(f); a.Save(); var b = Preferences.Load(f);
 a.UsageStatistics = false; a.Save(); b.Theme = 4;
 try { b.Save(); return false; } catch (IOException) { return !Preferences.Load(f).UsageStatistics; }
});
PreferenceCheck("two copies of Nickel share one usage id, a damaged one is replaced", f =>
{
 var folder = Path.Combine(Path.GetDirectoryName(f)!, "Nickel"); string a = new('a', 32), b = new('b', 32);
 if (Preferences.SharedInstallId(a, folder) != a || Preferences.SharedInstallId(b, folder) != a) return false;
 File.WriteAllText(Path.Combine(folder, "usage-id.txt"), "damaged");
 return Preferences.SharedInstallId(b, folder) == b && Preferences.SharedInstallId(a, folder) == b;
});
PreferenceCheck("unknown fields survive, absent consent remains off", f =>
{
 File.WriteAllText(f, "{\"future\":42}", Encoding.UTF8);
 var p = Preferences.Load(f); p.Save();
 return !p.UsageStatistics && !p.DiscordPresence && Preferences.Load(f).Extra!["future"].GetInt32() == 42;
});

// ---- the published 1.1.0-beta release: its manifest and the signature made by tools/release-signer
const string PublishedManifest = """{"product":"Nickel","channel":"beta","version":"1.1.0-beta","tag":"v1.1.0-beta","file":"Nickel.exe","size":9351768,"sha256":"08e6faab9fd710d4b73d81ab397adaa2eb9aaab2584a746bbd96cdb523029c70"}""";
const string PublishedSignature = "MEQCIGR8JCK40pAhP99qf95bKy1KXzO4FuJRNDZtANfPO7TXAiBmHIQohy9PccQoOw8zcP0EchKu58ppa+9rU9GffvjnlA==";
var published = new ReleaseManifest("Nickel", "beta", "1.1.0-beta", "v1.1.0-beta", "Nickel.exe", 9351768, "08e6faab9fd710d4b73d81ab397adaa2eb9aaab2584a746bbd96cdb523029c70");
byte[] Ascii(string text) => Encoding.ASCII.GetBytes(text);
byte[] Utf8(string text) => Encoding.UTF8.GetBytes(text);
ReleaseManifest At(string version) => published with { Version = version, Tag = "v" + version };

// ---- version order (Semantic Versioning 2.0)
Check("version: 1.1.0-beta is newer than 1.0.0-beta", () => ReleaseTrust.Compare("1.1.0-beta", "1.0.0-beta") > 0 && ReleaseTrust.Compare("1.0.0-beta", "1.1.0-beta") < 0);
Check("version: a release is newer than its pre-release (1.1.0 > 1.1.0-beta)", () => ReleaseTrust.Compare("1.1.0", "1.1.0-beta") > 0 && ReleaseTrust.Compare("1.1.0-beta", "1.1.0") < 0);
Check("version: numeric identifiers compare as numbers (beta.10 > beta.2, 1.10.0 > 1.9.0)", () =>
 ReleaseTrust.Compare("1.0.0-beta.10", "1.0.0-beta.2") > 0 && ReleaseTrust.Compare("1.10.0", "1.9.0") > 0 && ReleaseTrust.Compare("10.0.0", "9.99.99") > 0);
Check("version: numeric identifiers sort before alphanumeric ones (beta.2 < beta.x)", () => ReleaseTrust.Compare("1.0.0-beta.2", "1.0.0-beta.x") < 0);
Check("version: equal versions, leading v and build metadata ignored", () =>
 ReleaseTrust.Compare("1.1.0-beta", "1.1.0-beta") == 0 && ReleaseTrust.Compare("v1.1.0-beta", "1.1.0-beta") == 0 && ReleaseTrust.Compare("1.1.0+build.7", "1.1.0") == 0);
Check("version: well-formed versions are accepted", () =>
 new[] { "0.0.0", "1.1.0-beta", "1.0.0-beta.2", "1.0.0-rc.1+build.5", "v1.1.0", "V1.1.0", "10.20.30", "1.0.0-0" }.All(ReleaseTrust.IsVersion));
Check("version: leading zeros in numeric identifiers are refused", () =>
 !new[] { "01.0.0", "1.01.0", "1.0.01", "1.0.0-01", "1.0.0-beta.02" }.Any(ReleaseTrust.IsVersion));
Check("version: malformed versions are refused", () =>
 !new[] { "", "1", "1.0", "1.0.0.0", "vv1.0.0", " 1.0.0", "1.0.0 ", "1.0.0-", "1.0.0-be ta", "1.0.0+", "+1.0.0", "a.b.c", "1..0", "-1.0.0", "1.0.0-beta..1" }.Any(ReleaseTrust.IsVersion));
Check("version: an unreadable version sorts first", () =>
 ReleaseTrust.Compare("garbage", "0.0.0") < 0 && ReleaseTrust.Compare("0.0.0", "garbage") > 0 && ReleaseTrust.Compare("garbage", "01.0.0") == 0);

// ---- channels: stable always, beta only for a pre-release launcher
Check("channel: stable is accepted by every launcher", () => ReleaseTrust.ChannelAccepted("stable", "1.1.0-beta") && ReleaseTrust.ChannelAccepted("stable", "1.1.0"));
Check("channel: beta is accepted by a pre-release launcher", () => ReleaseTrust.ChannelAccepted("beta", "1.1.0-beta") && ReleaseTrust.ChannelAccepted("beta", "1.0.0-rc.1"));
Check("channel: beta is refused by a stable launcher", () => !ReleaseTrust.ChannelAccepted("beta", "1.1.0") && !ReleaseTrust.ChannelAccepted("beta", "2.0.0"));
Check("channel: unknown or differently cased channels are refused", () =>
 !new[] { "", "nightly", "Stable", "BETA", "stable " }.Any(c => ReleaseTrust.ChannelAccepted(c, "1.1.0-beta")));

// ---- the signer's channel when none is given
Check("channel default: stable without a pre-release part, else the first word of it", () =>
 ReleaseTrust.DefaultChannel("3.0.0") == "stable" && ReleaseTrust.DefaultChannel("3.1.0-beta") == "beta" && ReleaseTrust.DefaultChannel("3.1.0-beta.2") == "beta" &&
 ReleaseTrust.DefaultChannel("3.0.0+build-7") == "stable" && ReleaseTrust.DefaultChannel("3.1.0-beta+build-7") == "beta");
Check("channel default: the manifest of a release or a beta is well formed", () =>
 new[] { "3.0.0", "3.1.0-beta", "3.1.0-beta.2" }.All(v => ReleaseTrust.Problem(At(v) with { Channel = ReleaseTrust.DefaultChannel(v) }) == null));
Check("channel default: any other word is refused", () =>
 new[] { "3.1.0-rc.1", "3.1.0-nightly", "3.1.0-Beta", "3.1.0-1", "3.1.0-", "3.1.0-stable-beta" }.All(v => ReleaseTrust.Problem(At(v) with { Channel = ReleaseTrust.DefaultChannel(v) }) != null));

// ---- download sources: HTTPS, the project's hosts, no user info
Check("source: the project's HTTPS hosts are allowed", () => new[] {
 "https://nickelclient.com/release/release-manifest.json", "https://nickelclient.com/download",
 "https://github.com/Mitsuaaki/nickel-client/releases/latest/download/release-manifest.json",
 "https://objects.githubusercontent.com/x", "https://release-assets.githubusercontent.com/x", "https://GitHub.com/x" }.All(u => ReleaseTrust.AllowedSource(new Uri(u))));
Check("source: other schemes are refused", () => !new[] {
 "http://nickelclient.com/download", "http://github.com/x", "ftp://github.com/x", "file:///C:/Nickel.exe", "wss://github.com/x" }.Any(u => ReleaseTrust.AllowedSource(new Uri(u))));
Check("source: other hosts are refused (look-alikes, subdomains, other GitHub hosts)", () => !new[] {
 "https://nickelclient.com.evil.example/x", "https://evil.nickelclient.com/x", "https://nickelclient.co/x", "https://api.github.com/x",
 "https://raw.githubusercontent.com/x", "https://githubusercontent.com/x", "https://example.com/x" }.Any(u => ReleaseTrust.AllowedSource(new Uri(u))));
Check("source: user info in the address is refused", () =>
 !ReleaseTrust.AllowedSource(new Uri("https://user@github.com/x")) && !ReleaseTrust.AllowedSource(new Uri("https://user:secret@nickelclient.com/x")));
Check("source: no address is refused", () => !ReleaseTrust.AllowedSource(null));

// ---- newest release: never older or equal to the launcher (replay, downgrade)
Check("newest: an older release is not offered", () => ReleaseTrust.Newest([At("1.0.0-beta")], "1.1.0-beta") == null);
Check("newest: the same release is not offered again (replay)", () => ReleaseTrust.Newest([At("1.1.0-beta")], "1.1.0-beta") == null);
Check("newest: a pre-release of the running release is not offered (downgrade)", () => ReleaseTrust.Newest([At("1.1.0-beta")], "1.1.0") == null);
Check("newest: no source gives nothing", () => ReleaseTrust.Newest([], "1.1.0-beta") == null);
Check("newest: the newest of all sources wins, in any order", () =>
 ReleaseTrust.Newest([At("1.0.0-beta"), At("1.1.1-beta"), At("1.1.0-beta")], "1.1.0-beta")?.Version == "1.1.1-beta" &&
 ReleaseTrust.Newest([At("1.2.0"), At("1.1.1-beta")], "1.1.0-beta")?.Version == "1.2.0" &&
 ReleaseTrust.Newest([At("1.1.1-beta"), At("1.2.0")], "1.1.0-beta")?.Version == "1.2.0");
Check("newest: a stale source cannot hide a newer one", () => ReleaseTrust.Newest([At("1.0.0-beta"), At("1.1.0-beta"), At("1.1.1-beta")], "1.1.0-beta")?.Version == "1.1.1-beta");

// ---- the published manifest: canonical bytes and signature
Check("serialize: the 1.1.0-beta manifest gives the published bytes exactly", () => ReleaseTrust.Serialize(published).AsSpan().SequenceEqual(Utf8(PublishedManifest)));
Check("verify: the published manifest and signature are accepted", () => ReleaseTrust.Verify(Utf8(PublishedManifest), Ascii(PublishedSignature)) == published);
Check("verify: the published signature with a trailing newline is accepted", () => ReleaseTrust.Verify(Utf8(PublishedManifest), Ascii(PublishedSignature + "\r\n")) == published);
Check("verify: the published signature over a 1.1.1-beta manifest is refused", () =>
{
 var replayed = PublishedManifest.Replace("1.1.0-beta", "1.1.1-beta");   // version and tag, so only the signature can refuse it
 return replayed != PublishedManifest && ReleaseTrust.Problem(At("1.1.1-beta")) == null && ReleaseTrust.Verify(Utf8(replayed), Ascii(PublishedSignature)) == null;
});
Check("verify: the published manifest with trailing data is refused", () => ReleaseTrust.Verify(Utf8(PublishedManifest + " "), Ascii(PublishedSignature)) == null);
Check("verify: a garbage or empty signature is refused", () =>
 ReleaseTrust.Verify(Utf8(PublishedManifest), Ascii("not a signature")) == null && ReleaseTrust.Verify(Utf8(PublishedManifest), []) == null);
Check("verify: the published signature checked with another key is refused", () =>
{
 using var other = ECDsa.Create(ECCurve.NamedCurves.nistP256);
 return ReleaseTrust.Verify(Utf8(PublishedManifest), Ascii(PublishedSignature), other.ExportSubjectPublicKeyInfoPem()) == null;
});

// ---- the answer of a whole update check, with the published beta manifest and its real signature
(byte[]?, byte[]?) authentic = (Utf8(PublishedManifest), Ascii(PublishedSignature)), forged = (Utf8(PublishedManifest.Replace("1.1.0-beta", "1.1.1-beta")), Ascii(PublishedSignature)), silent = (null, null);
Check("update: a newer release on a followed channel is offered", () => ReleaseTrust.Decide([silent, authentic], "1.0.0-beta") == (UpdateAnswer.Newer, published));
Check("update: a right signature on a refused channel is no update, not a bad signature", () =>
 ReleaseTrust.Decide([authentic], "1.0.0") == (UpdateAnswer.UpToDate, null) && ReleaseTrust.Decide([authentic, silent], "3.0.0") == (UpdateAnswer.UpToDate, null));
Check("update: the running release is up to date", () => ReleaseTrust.Decide([authentic, authentic], "1.1.0-beta") == (UpdateAnswer.UpToDate, null));
Check("update: a bad signature is told, also beside a release on a refused channel", () =>
 ReleaseTrust.Decide([forged, silent], "1.0.0-beta") == (UpdateAnswer.Invalid, null) && ReleaseTrust.Decide([forged, authentic], "1.0.0") == (UpdateAnswer.Invalid, null));
Check("update: a bad source does not hide a good one", () =>
 ReleaseTrust.Decide([forged, authentic], "1.0.0-beta") == (UpdateAnswer.Newer, published) && ReleaseTrust.Decide([forged, authentic], "1.1.0-beta") == (UpdateAnswer.UpToDate, null));
Check("update: a server that does not answer, or half answers, is told", () =>
 ReleaseTrust.Decide([silent, silent], "1.0.0-beta") == (UpdateAnswer.Unreachable, null) && ReleaseTrust.Decide([(authentic.Item1, null)], "1.0.0-beta") == (UpdateAnswer.Unreachable, null));

// ---- manifest fields
Check("problem: the published manifest is well formed", () => ReleaseTrust.Problem(published) == null);
Check("problem: an empty sha256 is refused", () => ReleaseTrust.Problem(published with { Sha256 = "" }) is { } p && p.Contains("sha256"));
Check("problem: a sha256 that is not 64 hex digits is refused", () =>
 ReleaseTrust.Problem(published with { Sha256 = published.Sha256[..63] }) != null && ReleaseTrust.Problem(published with { Sha256 = published.Sha256[..63] + "g" }) != null);
Check("problem: an upper-case sha256 is well formed", () => ReleaseTrust.Problem(published with { Sha256 = published.Sha256.ToUpperInvariant() }) == null);
Check("problem: size 0 is refused", () => ReleaseTrust.Problem(published with { Size = 0 }) is { } p && p.Contains("size"));
Check("problem: sizes outside the limits are refused", () =>
 ReleaseTrust.Problem(published with { Size = ReleaseTrust.MinSize - 1 }) != null && ReleaseTrust.Problem(published with { Size = ReleaseTrust.MaxSize + 1 }) != null &&
 ReleaseTrust.Problem(published with { Size = ReleaseTrust.MinSize }) == null && ReleaseTrust.Problem(published with { Size = ReleaseTrust.MaxSize }) == null);
Check("problem: a wrong product is refused", () => ReleaseTrust.Problem(published with { Product = "Other" }) is { } p && p.Contains("product"));
Check("problem: a wrong file name is refused", () => ReleaseTrust.Problem(published with { File = "Other.exe" }) != null);
Check("problem: an unknown channel is refused", () => ReleaseTrust.Problem(published with { Channel = "nightly" }) is { } p && p.Contains("channel"));
Check("problem: a tag that is not v + version is refused", () =>
 ReleaseTrust.Problem(published with { Tag = "1.1.0-beta" }) != null && ReleaseTrust.Problem(published with { Tag = "v1.1.1-beta" }) != null);
Check("problem: a version with a leading v is refused", () => ReleaseTrust.Problem(published with { Version = "v1.1.0-beta", Tag = "vv1.1.0-beta" }) != null);

// ---- download hash comparison
Check("hash: a matching SHA-256 is accepted whatever the case of the manifest", () =>
{
 var body = Utf8("Nickel"); var hex = Convert.ToHexString(SHA256.HashData(body));
 return ReleaseTrust.HashMatches(SHA256.HashData(body), published with { Sha256 = hex.ToLowerInvariant() }) &&
        ReleaseTrust.HashMatches(SHA256.HashData(body), published with { Sha256 = hex.ToUpperInvariant() }) &&
        ReleaseTrust.HashMatches(SHA256.HashData(body), published with { Sha256 = hex[..32].ToLowerInvariant() + hex[32..] });
});
Check("hash: a different SHA-256 is refused", () => !ReleaseTrust.HashMatches(SHA256.HashData(Utf8("Nickel!")), published with { Sha256 = Convert.ToHexString(SHA256.HashData(Utf8("Nickel"))) }));
Check("hash: a truncated hash is refused", () => !ReleaseTrust.HashMatches(SHA256.HashData(Utf8("Nickel"))[..31], published with { Sha256 = Convert.ToHexString(SHA256.HashData(Utf8("Nickel"))) }));

// ---- several games: which ones a load works on
RunningGame first = new(10, false), second = new(20, false), holding = new(30, true);
Check("games: a load works on every game without Nickel, then follows the ones that hold it", () =>
 LoadRules.Targets([holding, first, second], []).SequenceEqual([first, second, holding]) && LoadRules.Targets([], []).Length == 0);
Check("games: a game that holds Nickel is no obstacle to the only one without it", () => LoadRules.Targets([holding, first], [30]).SequenceEqual([first]));
Check("games: a followed game is not loaded again", () => LoadRules.Targets([first, second], [10]).SequenceEqual([second]) && LoadRules.Targets([first, second], [10, 20]).Length == 0);
Check("games: only games without Nickel are left to load", () =>
 LoadRules.Unloaded([holding, first, second], [10]) == 1 && LoadRules.Unloaded([holding], []) == 0 && LoadRules.Unloaded([first], [10]) == 0);

// ---- the Load button and "Close after loading"
LoadStep Step(bool unloaded, bool failed, params Drawing[] games) => LoadRules.Step(false, true, unloaded, failed, games);
Check("button: no game starts Minecraft, a game without Nickel loads, an error offers to retry", () =>
 LoadRules.Step(false, false, false, false, []) == LoadStep.StartGame && LoadRules.Step(false, false, false, true, []) == LoadStep.StartGame &&
 Step(true, false) == LoadStep.Load && Step(false, false) == LoadStep.Load && Step(true, true) == LoadStep.Retry);
Check("button: a second game can be loaded while the first one draws Nickel", () => Step(true, false, Drawing.Drawn) == LoadStep.Load && Step(true, true, Drawing.Drawn) == LoadStep.Retry);
Check("button: loading until every loaded game has drawn", () =>
 LoadRules.Step(true, true, true, true, []) == LoadStep.Loading && Step(false, false, Drawing.Drawn, Drawing.Starting) == LoadStep.Loading && Step(false, false, Drawing.Late) == LoadStep.Loading);
Check("button: loaded while a game draws, stopped when none does any more", () =>
 Step(false, false, Drawing.Drawn) == LoadStep.Loaded && Step(false, false, Drawing.Stopped, Drawing.Drawn) == LoadStep.Loaded && Step(false, false, Drawing.Stopped) == LoadStep.Stopped);
Check("close after loading: only when every game draws and nothing is left to load or to tell", () =>
 LoadRules.MayClose([Drawing.Drawn, Drawing.Drawn], false, false, false) && !LoadRules.MayClose([], false, false, false) &&
 !LoadRules.MayClose([Drawing.Drawn, Drawing.Starting], false, false, false) && !LoadRules.MayClose([Drawing.Drawn, Drawing.Stopped], false, false, false) &&
 !LoadRules.MayClose([Drawing.Drawn], true, false, false) && !LoadRules.MayClose([Drawing.Drawn], false, true, false) && !LoadRules.MayClose([Drawing.Drawn], false, false, true));

// ---- load errors: what they mean for the next attempt, which ones are told, their English text
PlayerException starting = LoadRules.Inspection(299), denied = LoadRules.Inspection(5), version = LoadRules.Refusal(new("1.26.52.0")), otherBuild = new("Other build") { Fault = LoadFault.OtherBuild };
Check("errors: only a game that is still starting is worth another attempt", () =>
 starting.Fault == LoadFault.Starting && LoadRules.Inspection(0).Fault == LoadFault.Starting && denied.Fault == LoadFault.Final && version.Fault == LoadFault.Final);
Check("errors: a refused game file is explained with its version", () =>
 version.Message == "Nickel supports Minecraft 1.26.60 - 1.26.71; this game is 1.26.52.0." && LoadRules.Refusal(new(null)).Message == "This process is not Minecraft.Windows.exe.");
Check("errors: an error inside another one keeps its text", () =>
{
 var cause = new TimeoutException("stalled"); var both = new PlayerException("{0} ({1})", new PlayerException("Not from {0}.", "here"), cause);
 return both.Message == "Not from here. (stalled)" && both.InnerException == cause;
});
Check("errors: one game's error is told beside the others, another Nickel build only when nothing is loaded", () =>
 LoadRules.Told([denied, otherBuild], true).SequenceEqual([denied]) && LoadRules.Told([denied, otherBuild], false).SequenceEqual([denied]) &&
 LoadRules.Told([otherBuild], true).Length == 0 && LoadRules.Told([otherBuild], false).SequenceEqual([otherBuild]));
PlayerException otherClient = new("Other client") { Fault = LoadFault.OtherClient };
Check("errors: a game with another client is told, but holds up neither the loaded games nor the closing", () =>
{
 var refused = new Dictionary<int, Exception> { [10] = otherClient };
 return LoadRules.Told([otherClient], true).SequenceEqual([otherClient]) && LoadRules.Failed([otherClient], false) && !LoadRules.Failed([otherClient], true) &&
  LoadRules.Failed([otherClient, denied], true) && !LoadRules.Failed([], false) && LoadRules.Waiting([first], [], refused) == 0 &&
  LoadRules.Waiting([first, second], [], refused) == 1 && LoadRules.Waiting([first, second], [20], refused) == 0 &&
  LoadRules.Waiting([first, second], [20], new Dictionary<int, Exception> { [10] = denied }) == 1;
});

// ---- automatic loading: three attempts, 4 s apart, only while the game is starting
Check("automatic: a new game is tried at once, a starting one again after 4 s", () =>
{
 var plan = new AutoLoadPlan(); if (!plan.Due(1, 1000)) return false;
 plan.Tried(1, 1000, starting);
 return !plan.Due(1, 4999) && plan.Due(1, 5000) && plan.Pending(1);
});
Check("automatic: three attempts in all", () =>
{
 var plan = new AutoLoadPlan(); var attempts = 0;
 for (long now = 0; now < 60000; now += 1000) if (plan.Due(1, now)) { ++attempts; plan.Tried(1, now, starting); }
 return attempts == 3 && !plan.Pending(1);
});
Check("automatic: no second attempt after a success, a refusal, another version or another Nickel build", () =>
 new Exception?[] { null, denied, version, otherBuild, new IOException("disk") }.All(error => { var plan = new AutoLoadPlan(); plan.Tried(1, 0, error); return !plan.Due(1, 60000) && !plan.Pending(1); }));
Check("automatic: a starting game that then refuses is not tried a third time", () =>
{
 var plan = new AutoLoadPlan(); plan.Tried(1, 0, starting); plan.Tried(1, 4000, denied);
 return !plan.Due(1, 60000) && !plan.Pending(1);
});
Check("automatic: each game has its own attempts, and a closed one is forgotten", () =>
{
 var plan = new AutoLoadPlan(); plan.Tried(1, 0, null); plan.Tried(2, 0, null);
 var others = plan.Due(3, 0); plan.Keep([2, 3]);
 return others && plan.Due(1, 0) && !plan.Due(2, 60000);
});

// ---- does a loaded game still draw Nickel: one look per second, counted from the load
const long NoFrame = 0;   // what the overlay's block says before the first frame
long Second(int second) => 5_000_000 + second * 1000L;   // Environment.TickCount64, that many seconds after the load
FrameWatch AtLoad() => new(Second(0));
// The answer of the last look, after looking every second from "from" to "to". frame: time of the last frame as the overlay
// tells it in that second (null: an overlay without the block).
Drawing Watch(FrameWatch watch, int from, int to, bool ready, Func<int, long?> frame, bool shown = true)
{
 var state = Drawing.Starting;
 for (var second = from; second <= to; ++second) state = watch.Look(Second(second), ready, frame(second), shown);
 return state;
}
long? Now(int second) => Second(second);
Check("frames: nothing drawn is loading, then a hint after 20 s, then loaded with the first frame", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 19, false, _ => NoFrame) == Drawing.Starting && Watch(watch, 20, 40, false, _ => NoFrame) == Drawing.Late && Watch(watch, 41, 41, true, Now) == Drawing.Drawn;
});
Check("frames: an overlay without the block is loaded by its event and never judged", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 5, false, _ => null) == Drawing.Starting && Watch(watch, 6, 600, true, _ => null) == Drawing.Drawn && Watch(watch, 601, 700, false, _ => null) == Drawing.Drawn;
});
Check("frames: a visible game without a frame for 10 s has stopped, and draws again with the next one", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 60, true, Now) == Drawing.Drawn && Watch(watch, 61, 69, true, _ => Second(60)) == Drawing.Drawn &&
  Watch(watch, 70, 90, true, _ => Second(60)) == Drawing.Stopped && Watch(watch, 91, 91, true, Now) == Drawing.Drawn;
});
Check("frames: a minimized or hidden game is never judged, and gets its full 10 s when it is back", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 60, true, Now) == Drawing.Drawn && Watch(watch, 61, 600, true, _ => Second(60), shown: false) == Drawing.Drawn &&
  Watch(watch, 601, 609, true, _ => Second(60)) == Drawing.Drawn && Watch(watch, 610, 610, true, _ => Second(60)) == Drawing.Stopped;
});
Check("frames: a game found stopped stays so when it is minimized, until it draws", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 30, true, _ => Second(1)) == Drawing.Stopped && Watch(watch, 31, 40, true, _ => Second(1), shown: false) == Drawing.Stopped &&
  Watch(watch, 41, 41, true, Now, shown: false) == Drawing.Drawn;
});
Check("frames: a PC that slept does not make a game stopped at once", () =>
{
 var watch = AtLoad();
 return Watch(watch, 1, 60, true, Now) == Drawing.Drawn && Watch(watch, 3600, 3609, true, _ => Second(60)) == Drawing.Drawn && Watch(watch, 3610, 3610, true, _ => Second(60)) == Drawing.Stopped;
});
Check("frames: a game that stopped before this launcher found it is never shown as loaded", () =>
{
 var watch = AtLoad();   // its last frame is 30 s old, its "renderer ready" event is still set
 return Enumerable.Range(1, 9).All(second => Watch(watch, second, second, true, _ => Second(-30)) == Drawing.Starting) &&
  Enumerable.Range(10, 20).All(second => Watch(watch, second, second, true, _ => Second(-30)) == Drawing.Stopped);
});
Check("frames: a minimized game that drew before this launcher found it is loaded", () => Watch(AtLoad(), 1, 60, true, _ => Second(-30), shown: false) == Drawing.Drawn);
Check("frames: frames without a ready renderer are still loading", () => Watch(AtLoad(), 1, 19, false, Now) == Drawing.Starting && Watch(AtLoad(), 1, 25, false, Now) == Drawing.Late);
byte[] Block(uint size, uint layout, ulong frame) => [.. BitConverter.GetBytes(size), .. BitConverter.GetBytes(layout), .. BitConverter.GetBytes(frame), .. new byte[8]];
Check("frames: the overlay's block is read as size, version, last frame", () =>
 FrameWatch.LastFrame(Block(24, 1, 123456789012)) == 123456789012 && FrameWatch.LastFrame(Block(24, 1, 0)) == 0);
Check("frames: a block that is too short, not filled yet or of another version says nothing", () =>
 FrameWatch.LastFrame(Block(24, 1, 5).AsSpan(0, 23)) == null && FrameWatch.LastFrame(Block(0, 0, 0)) == null && FrameWatch.LastFrame(Block(24, 2, 5)) == null && FrameWatch.LastFrame(Block(16, 1, 5)) == null);
GameWindow window = new(1040, 736, true, false, false, false), helper = new(16, 16, false, false, false, true), console = new(990, 510, true, false, false, false);
Check("window: on the screen when every large window of the game is", () =>
 LoadRules.OnScreen([helper, window]) && LoadRules.OnScreen([window, console]) && !LoadRules.OnScreen([]) && !LoadRules.OnScreen([helper]));
Check("window: a minimized, hidden, cloaked or covered one is not, whatever else the game shows", () =>
 new[] { window with { Minimized = true }, window with { Visible = false }, window with { Cloaked = true }, window with { Covered = true } }.All(away => !LoadRules.OnScreen([away]) && !LoadRules.OnScreen([away, console])));

// ---- the launcher's own self-tests (also run by "Nickel.exe --self-test")
Check("MonitorTick.SelfTest passes", () => Report(MonitorTick.SelfTest()));
Check("ReleaseTrust.SelfTest passes", () => Report(ReleaseTrust.SelfTest()));
Check("GameBuilds.SelfTest passes", () => Report(GameBuilds.SelfTest()));
Check("exact and adapted builds have distinct notices", () =>
 GameBuilds.Classify(true, true) == GameBuilds.Compatibility.Validated &&
 GameBuilds.Classify(false, true) == GameBuilds.Compatibility.Adapted);
Check("a missing or negative module report always takes priority", () =>
 new[] { true, false }.All(exact => GameBuilds.Classify(exact, null) == GameBuilds.Compatibility.Unknown &&
  GameBuilds.Classify(exact, false) == GameBuilds.Compatibility.Suspended));
// a second launcher still running from Nickel.exe.old: Windows refuses to delete it ("Access to the path ... is denied"), the update renames it aside
Check("update swap: an .old that is still running is renamed aside, the swap goes on", () =>
{
 var dir = Path.Combine(Path.GetTempPath(), $"nickel-busy-{Guid.NewGuid():N}"); Directory.CreateDirectory(dir);
 var current = Path.Combine(dir, "Nickel.exe"); var download = Path.Combine(dir, "download.exe"); var old = current + ".old";
 File.Copy(Path.Combine(Environment.SystemDirectory, "waitfor.exe"), old);
 using var running = System.Diagnostics.Process.Start(new System.Diagnostics.ProcessStartInfo(old, $"nickel-{Guid.NewGuid():N} /t 60") { UseShellExecute = false, CreateNoWindow = true })!;
 try
 {
  var good = new byte[5 * 1024 * 1024]; Random.Shared.NextBytes(good); File.WriteAllBytes(download, good); File.WriteAllText(current, "launcher");
  try { File.Delete(old); return false; } catch (UnauthorizedAccessException) { }
  ReleaseTrust.SwapVerified(download, current, new ReleaseManifest("Nickel", "beta", "1.0.1-beta", "v1.0.1-beta", "Nickel.exe", good.Length, Convert.ToHexString(System.Security.Cryptography.SHA256.HashData(good))));
  return File.ReadAllBytes(current).AsSpan().SequenceEqual(good) && File.ReadAllText(old) == "launcher" && Directory.GetFiles(dir, "Nickel.exe.*.old").Length == 1;
 }
 finally { try { running.Kill(); running.WaitForExit(5000); Directory.Delete(dir, true); } catch { } }
});

// ---- validated game builds
Check("game builds: SupportedVersions is \"1.26.60 - 1.26.71\"", () => GameBuilds.SupportedVersions == "1.26.60 - 1.26.71");
Check("game builds: 1.26.60 and later versions are adapted in game, older ones refused", () =>
 GameBuilds.Adaptable(1, 26, 60) && GameBuilds.Adaptable(1, 26, 64) && GameBuilds.Adaptable(1, 26, 80) && GameBuilds.Adaptable(1, 27, 0) &&
 !GameBuilds.Adaptable(1, 26, 59) && !GameBuilds.Adaptable(1, 25, 90) && !GameBuilds.Adaptable(2, 0, 0));
Check("game builds: each validated version is recognised, others are not", () =>
 GameBuilds.VersionValidated(1, 26, 62, GameBuilds.Validated) && GameBuilds.VersionValidated(1, 26, 63, GameBuilds.Validated) &&
 !GameBuilds.VersionValidated(1, 26, 64, GameBuilds.Validated) && !GameBuilds.VersionValidated(1, 25, 62, GameBuilds.Validated));
Check("game builds: every profile has the five checked sections", () =>
 GameBuilds.Validated.All(b => b.Sections.Select(s => s.Name).SequenceEqual([".text", ".rdata", ".data", ".pdata", ".reloc"]) && b.Sections.All(s => s.Sha256.Length == 64)));

int failed = 0;
foreach (var (name, run) in checks)
{
 bool pass;
 try { pass = run(); }
 catch (Exception error) { pass = false; Console.WriteLine($"        {error.GetType().Name}: {error.Message}"); }
 if (!pass) ++failed;
 Console.WriteLine($"{(pass ? "ok  " : "FAIL")}  {name}");
}
Console.WriteLine($"{checks.Count - failed}/{checks.Count} launcher checks passed");
return failed == 0 ? 0 : 1;

// A self-test returns null when it passes, else what failed (printed).
static bool Report(string? problem)
{
 if (problem != null) Console.WriteLine($"        {problem}");
 return problem == null;
}
