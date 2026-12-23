namespace Nickel.Desktop;

/// <summary>Runs one check of the launcher's Minecraft monitor (MainWindow.Monitor_Tick). The timer handler is
/// <c>async void</c>: an exception leaving it would close the launcher, so the check's error is returned instead and the
/// next tick checks again.</summary>
public static class MonitorTick
{
 /// <summary>The error thrown by <paramref name="tick"/> (synchronously or after an await), or null.</summary>
 public static async Task<Exception?> Run(Func<Task> tick)
 {
  try { await tick().ConfigureAwait(false); return null; }
  catch (Exception error) { return error; }
 }

 /// <summary>Text of the notice under Load: one line for each different thing to tell about the games (load errors, a game
 /// that does not draw Nickel, game features off). Without any, the error of the last Minecraft check ("" when it worked),
 /// but not while a game is loading or loaded.</summary>
 public static string Notice(IEnumerable<string> lines, bool loadingOrLoaded, string monitorError)
 {
  var text = string.Join("\n", lines.Where(line => line != "").Distinct());
  return text != "" || loadingOrLoaded ? text : monitorError;
 }

 public static string? SelfTest()
 {
  const string check = "Nickel could not check for Minecraft (x). Retrying.";
  if (Notice([], false, check) != check) return "a failed check is not shown";
  if (Notice([], false, "") != "") return "a notice is shown after a good check";
  if (Notice(["Load error"], false, check) != "Load error") return "a load error is not shown first";
  if (Notice([], true, check) != "" || Notice([""], true, check) != "") return "a notice is shown while loading or loaded";
  // several games: every different line once
  if (Notice(["Load error", "", "game modules are off", "game modules are off"], true, check) != "Load error\ngame modules are off") return "the warning of a loaded game is not shown";
  // Task.Run: no UI synchronization context, so waiting here cannot block a continuation.
  static Exception? Check(Func<Task> tick) => Task.Run(() => Run(tick)).GetAwaiter().GetResult();
  try
  {
   if (Check(() => Task.CompletedTask) != null) return "a check without error reported one";
   if (Check(() => throw new InvalidOperationException("scan")) is not InvalidOperationException) return "an error thrown by a check was not returned";
   if (Check(async () => { await Task.Yield(); throw new InvalidOperationException("later"); }) is not InvalidOperationException)
    return "an error thrown after an await was not returned";
  }
  catch (Exception error) { return "an error escaped the monitor: " + error.Message; }
  return null;
 }
}
