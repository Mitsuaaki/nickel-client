using System.IO.MemoryMappedFiles;
using System.Runtime.InteropServices;
using Microsoft.Win32.SafeHandles;
namespace Nickel.Desktop;

/// <summary>One look at a followed game, made at time At. LastFrame and Build are null when the overlay in the game does
/// not publish them.</summary>
public sealed record GameLook(long At, bool Alive, bool Ready, long? LastFrame, bool OnScreen, GameBuildStatus? Build);

/// <summary>
/// What the launcher sees of the running games without reading their memory: processes, windows, and the objects the overlay
/// creates in the game (native/overlay.cpp), named after the process id: "Local\NickelOverlay.Rendered.&lt;pid&gt;", an event
/// set while the renderer runs; "Local\NickelOverlay.Frame.&lt;pid&gt;", the time of the last frame (FrameWatch);
/// "Local\NickelOverlay.Build.&lt;pid&gt;", the game build status (NativeLoader.GameStatus). Called once per second on a
/// worker thread.
/// </summary>
public static class GameProbe
{
 public static RunningGame[] Running() => MinecraftConnection.Running().Select(pid => { using var ready = ReadyEvent(pid); return new RunningGame(pid, !ready.IsInvalid); }).ToArray();

 public static GameLook Look(MinecraftConnection game)
 {
  if (!game.IsAlive) return new(Environment.TickCount64, false, false, null, false, null);
  using var ready = ReadyEvent(game.Pid);
  var (drawing, frame, shown, build) = (!ready.IsInvalid && WaitForSingleObject(ready, 0) == 0, LastFrame(game.Pid), LoadRules.OnScreen(Windows(game.Pid)), NativeLoader.GameStatus(game.Pid));
  return new(Environment.TickCount64, true, drawing, frame, shown, build);   // the time is read last: no frame is newer than it
 }

 private static SafeWaitHandle ReadyEvent(int pid) => OpenEvent(0x100000, false, $"Local\\NickelOverlay.Rendered.{pid}");   // SYNCHRONIZE

 private static long? LastFrame(int pid)
 {
  try
  {
   using var map = MemoryMappedFile.OpenExisting($"Local\\NickelOverlay.Frame.{pid}", MemoryMappedFileRights.Read);
   using var view = map.CreateViewAccessor(0, FrameWatch.BlockSize, MemoryMappedFileAccess.Read);
   var block = new byte[FrameWatch.BlockSize]; view.ReadArray(0, block, 0, block.Length);
   return FrameWatch.LastFrame(block);
  }
  catch (Exception error) when (error is IOException or UnauthorizedAccessException) { return null; }   // IOException: no such block
 }

 /// <summary>The process's top-level windows, without owned windows and tool windows (the overlay draws in one for Stream
 /// Hide).</summary>
 private static List<GameWindow> Windows(int pid)
 {
  var windows = new List<GameWindow>();
  EnumWindows((window, _) =>
  {
   GetWindowThreadProcessId(window, out var owner);
   if (owner != pid || GetWindow(window, 4) != 0 || (GetWindowLongPtr(window, -20) & 0x80) != 0) return true;   // GW_OWNER; GWL_EXSTYLE, WS_EX_TOOLWINDOW
   var placement = new Placement { Length = Marshal.SizeOf<Placement>() };
   if (!GetWindowPlacement(window, ref placement)) return true;
   if (DwmGetWindowAttribute(window, 14, out var cloaked, sizeof(int)) != 0) cloaked = 0;   // DWMWA_CLOAKED: on another virtual desktop
   windows.Add(new(placement.Right - placement.Left, placement.Bottom - placement.Top, IsWindowVisible(window), IsIconic(window), cloaked != 0, Covered(window, pid)));
   return true;
  }, 0);
  return windows;
 }

 /// <summary>True when none of 64 points spread over the window shows the process: other windows are in front of it, or it
 /// is off the screens.</summary>
 private static bool Covered(nint window, int pid)
 {
  const int side = 8;
  if (!GetWindowRect(window, out var at)) return true;
  for (var point = 0; point < side * side; ++point)
  {
   var there = new Spot { X = at.Left + (at.Right - at.Left) * (2 * (point % side) + 1) / (2 * side), Y = at.Top + (at.Bottom - at.Top) * (2 * (point / side) + 1) / (2 * side) };
   var front = WindowFromPoint(there); if (front == 0) continue;
   GetWindowThreadProcessId(front, out var owner); if (owner == pid) return false;
  }
  return true;
 }

 private delegate bool WindowVisitor(nint window, nint parameter);
 [StructLayout(LayoutKind.Sequential)] private struct Spot { public int X, Y; }   // POINT
 [StructLayout(LayoutKind.Sequential)] private struct Bounds { public int Left, Top, Right, Bottom; }   // RECT
 [StructLayout(LayoutKind.Sequential)] private struct Placement { public int Length, Flags, Show, MinX, MinY, MaxX, MaxY, Left, Top, Right, Bottom; }   // WINDOWPLACEMENT; the last four are the restored rectangle
 [DllImport("kernel32.dll", CharSet = CharSet.Unicode, EntryPoint = "OpenEventW", SetLastError = true)] private static extern SafeWaitHandle OpenEvent(uint access, bool inherit, string name);
 [DllImport("kernel32.dll", SetLastError = true)] private static extern uint WaitForSingleObject(SafeWaitHandle handle, uint milliseconds);
 [DllImport("user32.dll")] private static extern bool EnumWindows(WindowVisitor visitor, nint parameter);
 [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(nint window, out int pid);
 [DllImport("user32.dll")] private static extern nint GetWindow(nint window, uint relation);
 [DllImport("user32.dll", EntryPoint = "GetWindowLongPtrW")] private static extern nint GetWindowLongPtr(nint window, int index);
 [DllImport("user32.dll")] private static extern bool GetWindowPlacement(nint window, ref Placement placement);
 [DllImport("user32.dll")] private static extern bool GetWindowRect(nint window, out Bounds bounds);
 [DllImport("user32.dll")] private static extern nint WindowFromPoint(Spot point);
 [DllImport("user32.dll")] private static extern bool IsWindowVisible(nint window);
 [DllImport("user32.dll")] private static extern bool IsIconic(nint window);
 [DllImport("dwmapi.dll")] private static extern int DwmGetWindowAttribute(nint window, int attribute, out int value, int size);
}
