// Shared ABI between Nickel.Overlay.dll and our own-process probe executable.
// Plain POD only; bump the version on any layout change.
#pragma once
#include <Windows.h>
#include <cstddef>
struct NickelProbeState {
 DWORD size;
 DWORD version;
 BOOL rendererReady;
 BOOL menuOpen;
 ULONGLONG submittedFrames;
};
constexpr DWORD NickelProbeStateVersion=1;
static_assert(sizeof(NickelProbeState)==24,"NickelProbeState layout changed");
// Shared memory block "Local\NickelOverlay.Frame.<process id>" of a running game. The launcher (desktop/) reads the same
// layout, so it must not change.
struct NickelFrameBeat {
 UINT32 size;                 // 24
 UINT32 version;              // 1
 volatile LONG64 lastFrame;   // GetTickCount64 of the last Present handled for the game's swap chain, 0 before the first one
 UINT32 hookPath;             // how it came in: 0 the jump at the function, 1 the swap chain method table
 UINT32 reserved;
};
static_assert(sizeof(NickelFrameBeat)==24&&offsetof(NickelFrameBeat,lastFrame)==8&&offsetof(NickelFrameBeat,hookPath)==16,"NickelFrameBeat layout changed");
