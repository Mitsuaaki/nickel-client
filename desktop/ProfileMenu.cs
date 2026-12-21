// Optional, reversible restoration of Minecraft's own sign-out item on one verified UI build.
using System.Diagnostics;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

namespace Nickel.Desktop;

internal static class ProfileMenu
{
    internal enum State { Original, Legacy, Enabled, Running, Unsupported, Failed, RecoveryRequired }
    internal readonly record struct Result(State State, bool Changed = false, string? Digest = null);
    private const string Package = "Microsoft.MinecraftUWP_1.26.7101.0_x64__8wekyb3d8bbwe";
    private const string GameVersion = "1.26.71.1";
    private const string Relative = @"data\gui\dist\hbui";
    private const string Script = "index-a4f182116a64afbf2657.js";
    private const int Size = 2511197, Offset = 2446122;
    private const int InsertAt = 1661964, Extra = 1970;
    private const string OriginalHash = "73fa5e515e820a24ba9326e5acab0dacae91a30e017f36224a984a616ab26584";
    private const string LegacyHash = "ea229e1370b5fec0eb482fd251e2d74174929eb8eedbd2af9d46a1c076872abf";
    private const string EnabledHash = "a6fa9d3e4680bfd17f3b656c4d436c970232322675c80885e1b99acb91a15179";
    private static ReadOnlySpan<byte> Original => "t===ei.UWP_GDK_PC||"u8;
    private static ReadOnlySpan<byte> Label => "/* Nickel logout */"u8;

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, ExactSpelling = true)]
    private static extern int GetPackagePathByFullName(string packageFullName, ref uint pathLength, StringBuilder path);

    // Never accept a path from the command line, a game server, a script or the user's configuration.
    private static string? Locate()
    {
        uint count = 32768;
        var path = new StringBuilder((int)count);
        if (GetPackagePathByFullName(Package, ref count, path) != 0) return null;
        string folder = path.ToString();
        string exe = Path.Combine(folder, "Minecraft.Windows.exe");
        if (!File.Exists(exe) || FileVersionInfo.GetVersionInfo(exe).FileVersion != GameVersion) return null;
        string page = Path.Combine(folder, Relative, "index.html");
        if (!File.Exists(page) || !File.ReadAllText(page).Contains(Script, StringComparison.Ordinal)) return null;
        string packaged = Path.Combine(folder, Relative, Script);
        string xbox = Path.Combine(@"C:\XboxGames\Minecraft for Windows\Content", Relative, Script);
        return File.Exists(xbox) && MinecraftConnection.SameFile(packaged, xbox) ? xbox : packaged;
    }

    private static bool GameRunning()
    {
        var games = Process.GetProcessesByName("Minecraft.Windows");
        foreach (var game in games) game.Dispose();
        return games.Length > 0;
    }

    private static string Hash(ReadOnlySpan<byte> data) => Convert.ToHexString(SHA256.HashData(data)).ToLowerInvariant();
    private static State Identify(ReadOnlySpan<byte> data)
    {
        if (data.Length == Size + Extra)
            return Hash(data) == EnabledHash ? State.Enabled : State.Unsupported;
        if (data.Length != Size) return State.Unsupported;
        var token = data.Slice(Offset, Original.Length);
        if (token.SequenceEqual(Original) && Hash(data) == OriginalHash) return State.Original;
        if (token.SequenceEqual(Label) && Hash(data) == LegacyHash) return State.Legacy;
        return State.Unsupported;
    }

    private static byte[] Build(byte[] source, State initial, State desired)
    {
        // The extra row is a sibling of the gamertag inside the game's existing account section.
        int skip = initial == State.Enabled ? Extra : 0;
        int grow = desired == State.Enabled ? Extra : 0;
        var result = new byte[Size + grow];
        source.AsSpan(0, InsertAt).CopyTo(result);
        source.AsSpan(InsertAt + skip).CopyTo(result.AsSpan(InsertAt + grow));
        if (grow != 0)
        {
            using var stream = typeof(ProfileMenu).Assembly.GetManifestResourceStream("Nickel.ProfileSignOut")
                ?? throw new InvalidDataException("Profile component missing.");
            using var reader = new StreamReader(stream, Encoding.UTF8, true);
            var component = reader.ReadToEnd().ReplaceLineEndings("\n").Trim();
            var row = Encoding.UTF8.GetBytes(",t.createElement(" + component + ",null)");
            if (row.Length != Extra) throw new InvalidDataException("Profile component length.");
            row.CopyTo(result, InsertAt);
        }
        (desired == State.Original ? Original : Label).CopyTo(result.AsSpan(Offset + grow));
        if (Identify(result) != desired) throw new InvalidDataException("Profile component digest.");
        return result;
    }

    private static readonly string BackupDirectory = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Nickel", "ProfileMenu", GameVersion);
    private static readonly string BackupPath = Path.Combine(BackupDirectory, Script + ".original");
    private static readonly string PendingPath = Path.Combine(BackupDirectory, Script + ".pending");

    private static bool BackUpOriginal(byte[] original)
    {
        if (Identify(original) != State.Original) return false;
        var root = BackupDirectory;
        Directory.CreateDirectory(root);
        var backup = BackupPath;
        if (!File.Exists(backup))
        {
            var pending = Path.Combine(root, Guid.NewGuid().ToString("N") + ".partial");
            using (var file = new FileStream(pending, FileMode.CreateNew, FileAccess.Write, FileShare.None))
            {
                file.Write(original);
                file.Flush(true);
            }
            if (Hash(File.ReadAllBytes(pending)) != OriginalHash) return false;
            File.Move(pending, backup);
        }
        var info = new FileInfo(backup);
        return info.Length == Size && !info.Attributes.HasFlag(FileAttributes.ReparsePoint) &&
               Hash(File.ReadAllBytes(backup)) == OriginalHash;
    }

    // A verified backup and a matching transaction marker are both required.
    private static byte[]? OriginalForRecovery()
    {
        if (!File.Exists(PendingPath) || !File.Exists(BackupPath)) return null;
        var marker = new FileInfo(PendingPath);
        var source = new FileInfo(BackupPath);
        if (marker.Length != OriginalHash.Length || source.Length != Size ||
            ((marker.Attributes | source.Attributes) & FileAttributes.ReparsePoint) != 0 ||
            File.ReadAllText(PendingPath) != OriginalHash) return null;
        var original = File.ReadAllBytes(BackupPath);
        return Identify(original) == State.Original ? original : null;
    }

    // Only the known insert, removal or rollback may explain a partial menu write.
    private static bool Interrupted(byte[] data, byte[] original)
    {
        if (Identify(original) != State.Original || !data.AsSpan(0, InsertAt).SequenceEqual(original.AsSpan(0, InsertAt)))
            return false;
        var active = Build(original, State.Original, State.Enabled);
        var legacy = Build(original, State.Original, State.Legacy);
        for (int i = InsertAt; i < data.Length; ++i)
        {
            if (data[i] == active[i]) continue;
            if (i < Size ? data[i] != original[i] && data[i] != legacy[i] : data[i] != 0) return false;
        }
        return true;
    }

    private static void MarkPending()
    {
        if (File.Exists(PendingPath))
        {
            if (OriginalForRecovery() == null) throw new InvalidDataException("Invalid menu recovery marker.");
            return;
        }
        using var marker = new FileStream(PendingPath, FileMode.CreateNew, FileAccess.Write, FileShare.None);
        marker.Write(Encoding.ASCII.GetBytes(OriginalHash));
        marker.Flush(true);
    }

    private static bool WriteAndVerify(FileStream file, byte[] target, State expected)
    {
        // Keep both aliases on the original NTFS file. Only the tail after the gamertag changes.
        if (file.Length < target.Length) file.SetLength(target.Length);
        file.Position = InsertAt;
        file.Write(target.AsSpan(InsertAt));
        if (file.Length > target.Length) file.SetLength(target.Length);
        file.Flush(true);
        file.Position = 0;
        var data = new byte[target.Length];
        file.ReadExactly(data);
        return file.Length == target.Length && Identify(data) == expected;
    }

    private static Result Change(FileStream file, bool? enable, bool testCopy = false,
                                 State? confirmed = null, byte[]? testBackup = null)
    {
        if (file.Length != Size && file.Length != Size + Extra) return new(State.Unsupported);
        file.Position = 0;
        var data = new byte[(int)file.Length];
        file.ReadExactly(data);
        var initial = Identify(data);
        if (initial == State.Unsupported)
        {
            var backup = testCopy ? testBackup : OriginalForRecovery();
            if (backup == null || !Interrupted(data, backup)) return new(State.Unsupported);
            if (enable != false || confirmed != State.RecoveryRequired) return new(State.RecoveryRequired);
            if (!testCopy && GameRunning()) return new(State.Running);
            if (!WriteAndVerify(file, backup, State.Original)) return new(State.RecoveryRequired);
            if (!testCopy) File.Delete(PendingPath);
            return new(State.Original, true, OriginalHash);
        }
        if (enable != null && !testCopy && initial != confirmed) return new(State.Failed);
        var desired = enable == true ? State.Enabled : State.Original;
        if (enable == null || initial == desired) return new(initial, false, Hash(data));
        var target = Build(data, initial, desired);
        var original = initial == State.Original ? data : Build(data, initial, State.Original);
        if (!testCopy)
        {
            if (GameRunning()) return new(State.Running);
            if (!BackUpOriginal(original)) return new(State.Failed);
            MarkPending();
            if (GameRunning()) return new(State.Running);
        }
        try
        {
            if (WriteAndVerify(file, target, desired))
            {
                if (!testCopy) File.Delete(PendingPath);
                return new(desired, true, desired == State.Enabled ? EnabledHash : OriginalHash);
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { }
        try
        {
            if (WriteAndVerify(file, data, initial))
            {
                if (!testCopy) File.Delete(PendingPath);
                return new(State.Failed);
            }
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException) { }
        return new(State.RecoveryRequired);
    }

    internal static Result Inspect() => Run(null);
    internal static Result Apply(bool enable, State confirmed) => Run(enable, confirmed);
    private static Result Run(bool? enable, State? confirmed = null)
    {
        try
        {
            if (enable.HasValue && GameRunning()) return new(State.Running);
            var path = Locate();
            if (path == null || !File.Exists(path) || File.GetAttributes(path).HasFlag(FileAttributes.ReparsePoint))
                return new(State.Unsupported);
            using var file = new FileStream(path, FileMode.Open,
                enable.HasValue ? FileAccess.ReadWrite : FileAccess.Read,
                enable.HasValue ? FileShare.None : FileShare.Read);
            return Change(file, enable, confirmed: confirmed);
        }
        catch (Exception ex) when (ex is IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception or InvalidDataException)
        {
            return new(State.Failed);
        }
    }

    // Exercise both directions and the modified-file refusal on a disposable private copy only.
    private static Result TestCopy()
    {
        var path = Locate();
        if (path == null) return new(State.Unsupported);
        var length = new FileInfo(path).Length;
        if (length != Size && length != Size + Extra) return new(State.Unsupported);
        var source = File.ReadAllBytes(path);
        var state = Identify(source);
        if (state == State.Unsupported) return new(State.Unsupported);
        var original = Build(source, state, State.Original);
        var legacy = Build(source, state, State.Legacy);
        var active = Build(source, state, State.Enabled);
        if (!Build(active, State.Enabled, state).AsSpan().SequenceEqual(source)) return new(State.Failed);
        using var temp = new FileStream(Path.Combine(Path.GetTempPath(), Path.GetRandomFileName()),
            FileMode.CreateNew, FileAccess.ReadWrite, FileShare.None, 4096, FileOptions.DeleteOnClose);
        foreach (var sample in new[] { original, legacy, active })
        {
            temp.Position = 0;
            temp.SetLength(0);
            temp.Write(sample);
            var install = Change(temp, true, testCopy: true);
            var repeat = Change(temp, true, testCopy: true);
            var undo = Change(temp, false, testCopy: true);
            if (install.State != State.Enabled || install.Changed != (sample != active) ||
                repeat.Changed || repeat.State != State.Enabled || !undo.Changed ||
                undo.State != State.Original || temp.Length != original.Length)
                return new(State.Failed);
            temp.Position = 0;
            var restored = new byte[Size];
            temp.ReadExactly(restored);
            if (!original.AsSpan().SequenceEqual(restored)) return new(State.Failed);
            temp.Position = 0;
            temp.WriteByte((byte)(original[0] ^ 1));
            if (Change(temp, true, testCopy: true).State != State.Unsupported ||
                Change(temp, false, testCopy: true).State != State.Unsupported) return new(State.Failed);
        }
        foreach (var cut in new[] { InsertAt, InsertAt + 9, Size - 2, Size + 9 })
        {
            temp.Position = 0;
            temp.SetLength(0);
            temp.Write(original);
            temp.SetLength(Size + Extra);
            temp.Position = InsertAt;
            temp.Write(active.AsSpan(InsertAt, cut - InsertAt));
            if (Change(temp, false, true).State != State.Unsupported ||
                Change(temp, null, true, null, original).State != State.RecoveryRequired ||
                Change(temp, false, true, State.RecoveryRequired, original).State != State.Original)
                return new(State.Failed);
            temp.Position = 0;
            temp.WriteByte((byte)(original[0] ^ 1));
            if (Change(temp, false, true, State.RecoveryRequired, original).State != State.Unsupported)
                return new(State.Failed);
        }
        return new(state, false, Hash(source));
    }

    internal static int Command(string mode)
    {
        if (mode is not ("status" or "test-copy")) return 2;
        var directory = Path.Combine(AppContext.BaseDirectory, "data");
        Directory.CreateDirectory(directory);
        var result = new Result(State.Failed);
        try
        {
            result = mode switch {
                "status" => Inspect(), _ => TestCopy()
            };
        }
        catch (Exception) { result = new(State.Failed); }
        File.WriteAllText(Path.Combine(directory, "profile-menu.json"), JsonSerializer.Serialize(new
        {
            mode, state = result.State.ToString(), changed = result.Changed,
            sha256 = result.Digest, version = GameVersion
        }));
        return result.State is State.Original or State.Legacy or State.Enabled ? 0 : 1;
    }
}
