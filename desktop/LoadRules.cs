using System.Buffers.Binary;
using System.Globalization;
namespace Nickel.Desktop;

// Decisions about the running games that need neither a window nor a game: which games to load into, what the Load button
// offers, when automatic loading tries again, whether a loaded game still draws Nickel. tests/launcher_checks compiles
// this file without the interface: no WPF and no Lang.cs here. Sentences stay in English with their values and the window
// translates them (Lang.Error).

/// <summary>What a failed load means for the next one: nothing to expect (Final), the game was still starting and the
/// same load can work seconds later (Starting), the game holds another Nickel build (OtherBuild), or it holds another
/// client while other games run (OtherClient).</summary>
public enum LoadFault { Final, Starting, OtherBuild, OtherClient }

/// <summary>An error the player reads: a fixed English sentence of the language tables and its values ({0}, {1}; another
/// error is a value too). Message is the English text, for reports; the window shows Lang.Error.</summary>
public sealed class PlayerException : InvalidOperationException
{
 public string Sentence { get; }
 public object[] Values { get; }
 public LoadFault Fault { get; init; }
 public PlayerException(string sentence, params object[] values) : base(English(sentence, values), values.OfType<Exception>().LastOrDefault()) { Sentence = sentence; Values = values; }
 private static string English(string sentence, object[] values) =>
  string.Format(CultureInfo.InvariantCulture, sentence, values.Select(value => value is Exception inner ? inner.Message : value).ToArray());
}

/// <summary>A running Minecraft, and whether Nickel is already in it (whoever loaded it).</summary>
public sealed record RunningGame(int Pid, bool HasNickel);

/// <summary>A top-level window of a game's process, with its restored size. Cloaked: on another virtual desktop. Covered:
/// behind other windows, or off the screens, with all of its surface.</summary>
public readonly record struct GameWindow(int Width, int Height, bool Visible, bool Minimized, bool Cloaked, bool Covered);

/// <summary>What a loaded game shows of Nickel: no frame yet (Starting, then Late), frames (Drawn), or none any more
/// although its window is on the screen (Stopped).</summary>
public enum Drawing { Starting, Late, Drawn, Stopped }

/// <summary>What the Load button shows. Only StartGame, Load and Retry can be clicked.</summary>
public enum LoadStep { StartGame, Load, Retry, Loading, Loaded, Stopped }

/// <summary>"Followed" is a game this launcher loaded Nickel into, or found it in, until that game closes.</summary>
public static class LoadRules
{
 /// <summary>The games a load works on, one after the other: every running game that is not followed. Those without Nickel
 /// come first; one that already holds it only gets followed, the loader never puts it in twice.</summary>
 public static RunningGame[] Targets(IEnumerable<RunningGame> running, IReadOnlyCollection<int> followed) =>
  running.Where(game => !followed.Contains(game.Pid)).OrderBy(game => game.HasNickel).ToArray();

 /// <summary>How many running games have no Nickel. A game that holds it without being followed counts nowhere: it is no
 /// obstacle to the others and there is nothing to load into it.</summary>
 public static int Unloaded(IEnumerable<RunningGame> running, IReadOnlyCollection<int> followed) =>
  Targets(running, followed).Count(game => !game.HasNickel);

 /// <summary>How many of them still wait for a load. A game refused for the other client in it does not: that is told, but
 /// it holds up neither the "Loaded" state of the others nor "Close after loading".</summary>
 public static int Waiting(IEnumerable<RunningGame> running, IReadOnlyCollection<int> followed, IReadOnlyDictionary<int, Exception> failures) =>
  Unloaded(running.Where(game => !LeftAlone(failures.GetValueOrDefault(game.Pid))), followed);
 /// <summary>True when an error the player is told asks for another load.</summary>
 public static bool Failed(IEnumerable<Exception> told, bool loaded) => told.Any(error => !loaded || !LeftAlone(error));
 private static bool LeftAlone(Exception? error) => error is PlayerException { Fault: LoadFault.OtherClient };

 /// <param name="loading">A load runs, or automatic loading waits for its next attempt.</param>
 /// <param name="running">At least one Minecraft runs.</param>
 /// <param name="unloaded">A running game waits for a load (Waiting).</param>
 /// <param name="failed">A load error asks for another one (Failed).</param>
 /// <param name="games">The followed games.</param>
 public static LoadStep Step(bool loading, bool running, bool unloaded, bool failed, IReadOnlyCollection<Drawing> games)
 {
  if (loading) return LoadStep.Loading;
  if (games.Count == 0 && !running) return LoadStep.StartGame;
  if (games.Count == 0 || unloaded) return failed ? LoadStep.Retry : LoadStep.Load;
  if (games.Any(game => game is Drawing.Starting or Drawing.Late)) return LoadStep.Loading;
  return games.Contains(Drawing.Drawn) ? LoadStep.Loaded : LoadStep.Stopped;
 }

 /// <summary>True when "Close after loading" may close the launcher: every followed game draws Nickel, none has its game
 /// modules off, and there is nothing left to load or to tell.</summary>
 public static bool MayClose(IReadOnlyCollection<Drawing> games, bool unloaded, bool failed, bool modulesOff) =>
  games.Count > 0 && games.All(game => game == Drawing.Drawn) && !unloaded && !failed && !modulesOff;

 /// <summary>The load errors the player is told. A game that holds another Nickel build is told only when no game is
 /// loaded and nothing else failed.</summary>
 public static Exception[] Told(IEnumerable<Exception> failures, bool loaded)
 {
  var all = failures.ToArray();
  var obstacles = all.Where(error => error is not PlayerException { Fault: LoadFault.OtherBuild }).ToArray();
  return obstacles.Length > 0 || loaded ? obstacles : all;
 }

 /// <summary>The error of a game Windows would not let the launcher look into: a refused access stays refused, anything
 /// else is a game that is still starting.</summary>
 public static PlayerException Inspection(int windowsError) => windowsError == 5   // ERROR_ACCESS_DENIED
  ? new("Windows refused access to Minecraft.")
  : new("Minecraft is still starting. Try again in a few seconds.") { Fault = LoadFault.Starting };

 /// <summary>The error of a game file GameBuilds.Check refuses.</summary>
 public static PlayerException Refusal(GameRefusal refusal) => refusal.Version == null
  ? new("This process is not Minecraft.Windows.exe.")
  : new("Nickel supports Minecraft {0}; this game is {1}.", GameBuilds.SupportedVersions, refusal.Version);

 /// <summary>True when some of the game's window can be seen: Windows tells a game that is not on the screen at all, and it
 /// may stop drawing. Every window as large as the smallest one the overlay draws in (native/overlay.cpp Initialize) has to
 /// be on it: beside a minimized game, another visible window of the same process (a mod's console) proves nothing.</summary>
 public static bool OnScreen(IEnumerable<GameWindow> windows)
 {
  var large = windows.Where(window => window.Width >= 400 && window.Height >= 300).ToArray();
  return large.Length > 0 && large.All(window => window.Visible && !window.Minimized && !window.Cloaked && !window.Covered);
 }
}

/// <summary>When automatic loading tries a game: at once, then again after a pause as long as the game was still starting,
/// three times in all. A load that worked and any other error end it for that process.</summary>
public sealed class AutoLoadPlan
{
 public const int Attempts = 3;
 public const long Pause = 4_000;   // milliseconds
 private readonly Dictionary<int, (int Count, long Next)> tried = new();

 public bool Due(int pid, long now) => !tried.TryGetValue(pid, out var last) || (last.Count < Attempts && now >= last.Next);
 /// <summary>True between two attempts: the error of the last one is not final.</summary>
 public bool Pending(int pid) => tried.TryGetValue(pid, out var last) && last.Count < Attempts;
 /// <summary>Records an attempt that ended at <paramref name="now"/> with an error, or null when no other one is wanted.</summary>
 public void Tried(int pid, long now, Exception? error)
 {
  var count = error is PlayerException { Fault: LoadFault.Starting } ? (tried.TryGetValue(pid, out var last) ? last.Count : 0) + 1 : Attempts;
  tried[pid] = (count, now + Pause);
 }
 /// <summary>Forgets the closed processes: Windows gives their ids to new ones.</summary>
 public void Keep(IReadOnlyCollection<int> running) { foreach (var pid in tried.Keys.Where(pid => !running.Contains(pid)).ToArray()) tried.Remove(pid); }
}

/// <summary>
/// Judges from the launcher, about once per second, whether a loaded game draws Nickel. The overlay writes the time of its
/// last frame in the block "Local\NickelOverlay.Frame.&lt;pid&gt;": uint32 size (24), uint32 version (1), uint64 last frame
/// (GetTickCount64, the clock of Environment.TickCount64; 0 before the first one), uint32 hook path, uint32 reserved.
/// Without that block (an older overlay) only its "renderer ready" event counts and no game is ever said to have stopped.
/// </summary>
public sealed class FrameWatch
{
 public const int BlockSize = 24;
 public const long StoppedAfter = 10_000, LateAfter = 20_000;   // milliseconds
 private const long MissedLooks = 5_000;
 private readonly long loadedAt;
 private long shownSince, lastLook;
 private long? stoppedAt;   // the last frame of a game found stopped
 private bool drawn;
 /// <param name="now">Environment.TickCount64 when Nickel was in the game.</param>
 public FrameWatch(long now) => loadedAt = shownSince = lastLook = now;

 /// <summary>The time of the last frame in the overlay's block, or null when the block is not one this launcher knows.</summary>
 public static long? LastFrame(ReadOnlySpan<byte> block) =>
  block.Length >= BlockSize && BinaryPrimitives.ReadUInt32LittleEndian(block) >= BlockSize && BinaryPrimitives.ReadUInt32LittleEndian(block[4..]) == 1
   ? BinaryPrimitives.ReadInt64LittleEndian(block[8..]) : null;

 /// <param name="now">Environment.TickCount64 of this look.</param>
 /// <param name="ready">The overlay's "renderer ready" event is set.</param>
 /// <param name="lastFrame">Time of the last frame, 0 before the first one, null when the overlay does not say.</param>
 /// <param name="onScreen">The game's window is on the screen (LoadRules.OnScreen).</param>
 public Drawing Look(long now, bool ready, long? lastFrame, bool onScreen)
 {
  // Silence is counted from the last frame, but only over an unbroken stretch with the window on the screen: a game that
  // was minimized until now, or a PC that slept, gets its full delay again.
  if (!onScreen || now - lastLook > MissedLooks) shownSince = now;
  lastLook = now;
  // The event stays set when the frames stop, so on a visible game it needs a recent frame beside it.
  if (ready && (lastFrame is null or 0 || !onScreen || now - lastFrame < StoppedAfter)) drawn = true;
  if (lastFrame is { } frame && onScreen && now - Math.Max(frame, shownSince) >= StoppedAfter && (drawn || frame > 0)) stoppedAt = frame;
  // Found on a visible game, it holds until the next frame: leaving a full-screen game to read this may minimize it.
  if (stoppedAt != null && stoppedAt == lastFrame) return Drawing.Stopped;
  return drawn ? Drawing.Drawn : now - loadedAt >= LateAfter ? Drawing.Late : Drawing.Starting;
 }
}
