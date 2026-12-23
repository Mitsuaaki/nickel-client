using System.ComponentModel;
using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text;
using Microsoft.Win32.SafeHandles;

namespace Nickel.Desktop;
public sealed class MinecraftConnection : IDisposable
{
 public const string Version="1.26.62.01";
 // Any installation of a supported version is accepted (Microsoft Store / Xbox app, LeviLauncher, other launchers):
 // the image must be Minecraft.Windows.exe with a tested version or one the overlay adapts to (GameBuilds.Check). The
 // overlay checks the build again before it hooks anything, and finds its game functions itself in a build it has no
 // profile for.
 private readonly SafeProcessHandle handle;
 public int Pid{get;}
 public string ImagePath{get;}
 public bool IsAlive=>!handle.IsClosed&&!handle.IsInvalid&&GetExitCodeProcess(handle,out var code)&&code==259;
 /// <summary>True when the game is a tested build (file and running code); false when the overlay adapts to it.</summary>
 public bool Exact{get;}
 private MinecraftConnection(SafeProcessHandle handle,int pid,string path,bool exact){this.handle=handle;Pid=pid;ImagePath=path;Exact=exact;}
 /// <summary>The ids of the games a load may work on: every Minecraft of this Windows session, or only the process
 /// NICKEL_TARGET_PID names. Windows refuses access to the games of another signed-in user.</summary>
 public static int[] Running()
 {
  int[] all,mine;using var own=Process.GetCurrentProcess();var processes=Process.GetProcessesByName("Minecraft.Windows");
  try{all=processes.Select(p=>p.Id).ToArray();mine=processes.Where(p=>p.SessionId==own.SessionId).Select(p=>p.Id).ToArray();}
  finally{foreach(var process in processes)process.Dispose();}
  if(!int.TryParse(Environment.GetEnvironmentVariable("NICKEL_TARGET_PID"),out var target)||target<=0)return mine;
  if(all.Contains(target))return [target];
  // NICKEL_TEST_PROCESS=1: the target may be a renamed copy of the game (GameBuilds.IsGameImage)
  if(string.IsNullOrEmpty(Environment.GetEnvironmentVariable("NICKEL_TEST_PROCESS")))return [];
  try{using var renamed=Process.GetProcessById(target);return [target];}catch(ArgumentException){return [];}
 }
 /// <summary>Opens one of the running games for reading, after every check that Nickel can load into it.</summary>
 public static Task<MinecraftConnection> OpenAsync(int pid,CancellationToken cancellation)=>Task.Run(()=>
 {
  var running=Running();if(!running.Contains(pid))throw new PlayerException("Start Minecraft before connecting.");
  using var process=Attach(pid);var modules=Modules(process);if(modules.Length==0)throw LoadRules.Inspection(0);
  var path=modules[0].FileName;   // the first module is the program itself
  cancellation.ThrowIfCancellationRequested();
  var opened=OpenProcess(0x410,false,pid); // QUERY_INFORMATION | VM_READ, never VM_WRITE.
  if(opened.IsInvalid){var error=Marshal.GetLastWin32Error();opened.Dispose();throw LoadRules.Inspection(error);}
  try
  {
   var actual=new StringBuilder(32768);var length=(uint)actual.Capacity;
   if(!QueryFullProcessImageName(opened,0,actual,ref length))throw LoadRules.Inspection(Marshal.GetLastWin32Error());
   // Same file, not same text: a Microsoft Store / Xbox app installation reports its main module under
   // C:\Program Files\WindowsApps\... and its image under C:\XboxGames\..., two names of one file.
   if(!SameFile(path,actual.ToString()))throw new PlayerException("Minecraft changed during connection. Try again."){Fault=LoadFault.Starting};
   if(GameBuilds.Check(actual.ToString(),GameBuilds.Validated,out var build,out _) is { } refusal)throw LoadRules.Refusal(refusal);
   var loaded=modules.Any(IsNickel);
   // With several Minecraft open and no NICKEL_TARGET_PID, one that holds a manually mapped client (large private
   // executable regions) is left alone. A single Minecraft is used whatever else is loaded in it.
   if(!loaded&&running.Length>1&&ForeignCode(pid)>0)throw new PlayerException("Another client is running in this Minecraft. Close the other game windows to load Nickel into it."){Fault=LoadFault.OtherClient};
   // A tested build whose running code is still that build's loads with its profile. Any other build of a supported
   // version (a launcher's copy, code patched at start-up by another program, a game another client already hooked, a
   // hotfix) loads too: the overlay then looks for every game function Nickel uses, shares the ones another client
   // hooked, and keeps game features off when one differs (native/game_resolve.hpp), which the launcher shows after
   // loading (NativeLoader.GameStatus).
   var exact=build!=null&&(loaded||GameBuilds.MemoryCodeMatches(opened,(ulong)modules[0].BaseAddress.ToInt64(),build));
   cancellation.ThrowIfCancellationRequested();
   if(!GetExitCodeProcess(opened,out var code)||code!=259)throw Closed();
   return new MinecraftConnection(opened,pid,path,exact);
  }
  catch{opened.Dispose();throw;}
 },cancellation);
 private static PlayerException Closed()=>new("Minecraft closed during connection.");
 internal static Process Attach(int pid){try{return Process.GetProcessById(pid);}catch(ArgumentException){throw Closed();}}
 /// <summary>The modules of a game, its program first. Windows does not list them yet while the process starts.</summary>
 internal static ProcessModule[] Modules(Process game)
 {
  try{return game.Modules.Cast<ProcessModule>().ToArray();}
  catch(Win32Exception error){throw LoadRules.Inspection(error.NativeErrorCode);}
  catch(InvalidOperationException){throw Closed();}
 }
 internal static bool IsNickel(ProcessModule module)=>string.Equals(module.ModuleName,"Nickel.Overlay.dll",StringComparison.OrdinalIgnoreCase);
 public void Dispose()=>handle.Dispose();
 [StructLayout(LayoutKind.Sequential)] private struct MemoryInfo{public ulong Base,AllocationBase;public uint AllocationProtect,Pad0;public ulong Size;public uint State,Protect,Type,Pad1;}
 [DllImport("kernel32.dll")] private static extern nint VirtualQueryEx(SafeProcessHandle process,ulong address,out MemoryInfo info,nint length);
 // Bytes of private executable memory in regions over 1 MB (0 for a Minecraft without a manually mapped client).
 internal static long ForeignCode(int pid)
 {
  using var opened=OpenProcess(0x410,false,pid);if(opened.IsInvalid)return -1;ulong address=0;long total=0;
  while(VirtualQueryEx(opened,address,out var info,Marshal.SizeOf<MemoryInfo>())!=0)
  {if(info.State==0x1000&&info.Type==0x20000&&(info.Protect&0xF0)!=0&&info.Size>0x100000)total+=(long)info.Size;var next=info.Base+info.Size;if(next<=address)break;address=next;}
  return total;
 }
 [DllImport("kernel32.dll",SetLastError=true)] private static extern SafeProcessHandle OpenProcess(uint access,[MarshalAs(UnmanagedType.Bool)]bool inherit,int pid);
 [DllImport("kernel32.dll",SetLastError=true)] [return:MarshalAs(UnmanagedType.Bool)]private static extern bool GetExitCodeProcess(SafeProcessHandle process,out uint code);
 // True when both paths name the same file (same volume and file index), whatever links or junctions lead to it.
 internal static bool SameFile(string first,string second)
 {
  if(string.Equals(Path.GetFullPath(first),Path.GetFullPath(second),StringComparison.OrdinalIgnoreCase))return true;
  static (uint,uint,uint)? Id(string path)
  {
   using var file=CreateFile(path,0x80,7,0,3,0x02000000,0);   // FILE_READ_ATTRIBUTES, share all, OPEN_EXISTING, BACKUP_SEMANTICS
   if(file.IsInvalid||!GetFileInformationByHandle(file,out var info))return null;
   return (info.VolumeSerialNumber,info.FileIndexHigh,info.FileIndexLow);
  }
  var a=Id(first);var b=Id(second);return a!=null&&a==b;
 }
 /// <summary>Offline check run by "Nickel.exe --self-test": null when SameFile passes, else what failed.</summary>
 internal static string? SelfTest()
 {
  var dir=Path.Combine(Path.GetTempPath(),$"nickel-samefile-{Guid.NewGuid():N}");Directory.CreateDirectory(dir);
  try
  {
   var first=Path.Combine(dir,"a.bin");var other=Path.Combine(dir,"b.bin");var link=Path.Combine(dir,"link.bin");
   File.WriteAllText(first,"a");File.WriteAllText(other,"a");
   if(!SameFile(first,first.ToUpperInvariant()))return "the same path in another case is refused";
   if(SameFile(first,other))return "two files with the same content are taken for one";
   if(SameFile(first,Path.Combine(dir,"missing.bin")))return "a missing file is taken for an existing one";
   if(!CreateHardLink(link,first,0)){var error=Marshal.GetLastWin32Error();if(error!=1&&error!=50)return $"the hard link for the check could not be made (error {error})";}   // 1, 50: the volume has no hard links (FAT, some network drives)
   else if(!SameFile(first,link))return "two names of one file (hard link) are refused";
   return null;
  }
  finally{try{Directory.Delete(dir,true);}catch(IOException){}catch(UnauthorizedAccessException){}}
 }
 [DllImport("kernel32.dll",EntryPoint="CreateHardLinkW",CharSet=CharSet.Unicode,SetLastError=true)] [return:MarshalAs(UnmanagedType.Bool)]private static extern bool CreateHardLink(string link,string existing,nint security);
 [StructLayout(LayoutKind.Sequential,Pack=4)] private struct FileInformation{public uint Attributes;public long Created,Accessed,Written;public uint VolumeSerialNumber,SizeHigh,SizeLow,Links,FileIndexHigh,FileIndexLow;}
 [DllImport("kernel32.dll",EntryPoint="CreateFileW",CharSet=CharSet.Unicode,SetLastError=true)] private static extern SafeFileHandle CreateFile(string path,uint access,uint share,nint security,uint disposition,uint flags,nint template);
 [DllImport("kernel32.dll",SetLastError=true)] [return:MarshalAs(UnmanagedType.Bool)]private static extern bool GetFileInformationByHandle(SafeFileHandle file,out FileInformation info);
 [DllImport("kernel32.dll",EntryPoint="QueryFullProcessImageNameW",CharSet=CharSet.Unicode,SetLastError=true)] [return:MarshalAs(UnmanagedType.Bool)]private static extern bool QueryFullProcessImageName(SafeProcessHandle process,uint flags,StringBuilder path,ref uint size);
}
