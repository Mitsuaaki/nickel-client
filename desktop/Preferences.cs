// Portable launcher preferences with optimistic concurrency and atomic recovery.
using System.Text.Json;
using System.Text.Json.Serialization;
namespace Nickel.Desktop;

public sealed class Preferences
{
 public bool AutomaticLoad { get; set; }
 public bool CloseAfterLoading { get; set; }
 public bool StreamHide { get; set; }
 public int Theme { get; set; }
 public bool DiscordPresence { get; set; } = true;
 public bool UsageStatistics { get; set; } = true;
 public string InstallId { get; set; } = "";
 public Dictionary<string, bool> Enabled { get; set; } = [];
 public Dictionary<string, Dictionary<string, JsonElement>> Values { get; set; } = [];
 [JsonExtensionData] public Dictionary<string, JsonElement>? Extra { get; set; }
 public static string FilePath => Path.Combine(AppContext.BaseDirectory, "data", "preferences.json");
 internal bool Recovery { get; private set; }
 internal bool Unreadable { get; private set; }
 internal bool FromBackup { get; private set; }
 private string path = FilePath;
 private byte[]? original;

 /// <summary>The usage id of this Windows account, kept in <paramref name="folder"/>: the first launcher to run stores its
 /// own <paramref name="id"/> there and every other copy of Nickel sends that one, so a player counts once.</summary>
 public static string SharedInstallId(string id, string folder)
 {
  var file = Path.Combine(folder, "usage-id.txt");
  try
  {
   if (File.Exists(file) && File.ReadAllText(file).Trim() is { Length: 32 } stored && stored.All(char.IsAsciiHexDigitLower)) return stored;
   Directory.CreateDirectory(folder);
   File.WriteAllText(file, id);
  }
  catch (Exception error) when (error is IOException or UnauthorizedAccessException) { }
  return id;
 }

 private static byte[]? Read(string file)
 {
  try { return File.ReadAllBytes(file); }
  catch (FileNotFoundException) { return null; }
  catch (DirectoryNotFoundException) { return null; }
 }
 private static Preferences Decode(byte[] data)
 {
  ReadOnlySpan<byte> json = data;
  if (json.StartsWith(EncodingBom)) json = json[3..];
  var p = JsonSerializer.Deserialize<Preferences>(json) ?? throw new JsonException();
  using var fields = JsonDocument.Parse(data.AsMemory(data.Length - json.Length));
  // Older or incomplete files must not silently opt back into sharing.
  if (!fields.RootElement.TryGetProperty(nameof(DiscordPresence), out _)) p.DiscordPresence = false;
  if (!fields.RootElement.TryGetProperty(nameof(UsageStatistics), out _)) p.UsageStatistics = false;
  p.InstallId ??= "";
  return p;
 }
 private static readonly byte[] EncodingBom = [0xef, 0xbb, 0xbf];
 public static Preferences Load() => Load(FilePath);
 internal static Preferences Load(string file)
 {
  byte[]? bytes = null;
  try
  {
   bytes = Read(file);
   if (bytes != null)
   {
    var p = Decode(bytes);
    p.path = file;
    p.original = bytes;
    return p;
   }
   if (Read(file + ".bak") == null) return new() { path = file };
  }
  catch (Exception ex) when (ex is IOException or UnauthorizedAccessException)
  {
   return new() { path = file, Unreadable = true, UsageStatistics = false, DiscordPresence = false };
  }
  catch (JsonException) { }

  Preferences restored = new();
  try
  {
   if (Read(file + ".bak") is byte[] backup)
   {
    restored = Decode(backup);
    restored.FromBackup = true;
   }
  }
  catch (Exception ex) when (ex is JsonException or IOException or UnauthorizedAccessException) { }
  restored.path = file;
  restored.original = bytes;
  restored.Recovery = true;
  restored.UsageStatistics = restored.DiscordPresence = restored.AutomaticLoad = false;
  return restored;
 }

 // Never overwrite a file that another launcher changed after this window opened.
 public void Save()
 {
  if (Unreadable) throw new IOException("Reopen the launcher once the preferences can be read.");
  Directory.CreateDirectory(Path.GetDirectoryName(path)!);
  using var writer = new FileStream(path + ".lock", FileMode.OpenOrCreate, FileAccess.ReadWrite,
    FileShare.None, 1, FileOptions.DeleteOnClose);
  var current = Read(path);
  if (current == null ? original != null : original == null || !current.AsSpan().SequenceEqual(original))
   throw new IOException("Preferences changed in another window.");
  var bytes = JsonSerializer.SerializeToUtf8Bytes(this, new JsonSerializerOptions { WriteIndented = true });
  var tmp = path + "." + Guid.NewGuid().ToString("N") + ".tmp";
  try
  {
   using (var stream = new FileStream(tmp, FileMode.CreateNew, FileAccess.Write, FileShare.None))
   {
    stream.Write(bytes);
    stream.Flush(true);
   }
   if (current == null) File.Move(tmp, path);
   else File.Replace(tmp, path, Recovery ? path + ".damaged-" + Guid.NewGuid().ToString("N") : path + ".bak");
   original = bytes;
   Recovery = FromBackup = false;
  }
  finally { try { File.Delete(tmp); } catch (IOException) { } catch (UnauthorizedAccessException) { } }
 }
}
