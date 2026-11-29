// A game function another client hooked first (tests/other_client_fixture.cpp, a DLL with its own MinHook): HookTargetIs
// (native/game_read.hpp) still recognises it, MinHook puts Nickel's hook on top, and one call runs Nickel's detour,
// then the other client's, then the function. CodeIs alone refuses it, as do a jump that stays inside the program and
// a hooked function whose later bytes are not the expected ones. This program stands for the game: the functions are
// its own.
#include "game_read.hpp"
#include <MinHook.h>
#include <cstdio>
#include <string>

namespace {
using namespace game;
int failed = 0;

void Check(bool ok, const std::string& name) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", name.c_str());
    if (!ok) {
        ++failed;
    }
}

using Function = int (*)(int, int);

// Two functions long enough to hook, kept out of line and opaque to the optimizer.
__declspec(noinline) int Victim(int a, int b) {
    volatile int total = a * 3;
    for (int i = 0; i < b; ++i) {
        total = total + (i ^ a);
    }
    return total + 7;
}

__declspec(noinline) int Other(int a, int b) {
    volatile int total = a + b;
    for (int i = 0; i < a; ++i) {
        total = total * 3 + i;
    }
    return total - 1;
}

volatile Function victim = Victim;
volatile Function other = Other;

Function ours{};
volatile LONG oursCalls = 0;

int OursDetour(int a, int b) {
    InterlockedIncrement(&oursCalls);
    return ours(a, b) + 100000;
}

bool Write(void* at, const void* bytes, size_t count) {
    DWORD old{};
    if (!VirtualProtect(at, count, PAGE_EXECUTE_READWRITE, &old)) {
        return false;
    }
    memcpy(at, bytes, count);
    VirtualProtect(at, count, old, &old);
    return FlushInstructionCache(GetCurrentProcess(), at, count) != 0;
}
} // namespace

int main() {
    const Function entry = victim;
    const auto target = (uintptr_t)entry;
    uint8_t expected[16];
    memcpy(expected, (void*)target, 16);
    const int plain = entry(3, 4);
    Check(CodeIs(target, expected, 16) && HookTargetIs(target, expected, 16),
          "a function nobody hooked is the expected code for both checks");

    // A jump that stays inside this program is not another client's hook.
    {
        const Function inside = other;
        uint8_t jump[5] = {0xe9};
        const int32_t rel = (int32_t)((intptr_t)inside - (intptr_t)(target + 5));
        memcpy(jump + 1, &rel, 4);
        Check(Write((void*)target, jump, 5) && !HookTargetIs(target, expected, 16),
              "a jump to another function of the program is refused");
        Check(Write((void*)target, expected, 5) && entry(3, 4) == plain, "the function is restored");
    }

    const HMODULE client = LoadLibraryW(L"nickel_other_client_fixture.dll");
    const auto otherHook = client ? (int (*)(void*))GetProcAddress(client, "OtherClientHook") : nullptr;
    const auto otherUnhook = client ? (int (*)(void*))GetProcAddress(client, "OtherClientUnhook") : nullptr;
    const auto otherCalls = client ? (long (*)())GetProcAddress(client, "OtherClientCalls") : nullptr;
    Check(otherHook && otherUnhook && otherCalls, "the other client (fixture DLL with its own MinHook) is loaded");
    if (!otherHook || !otherUnhook || !otherCalls) {
        std::printf("shared hook checks FAILED\n");
        return 1;
    }

    Check(otherHook((void*)target) && entry(3, 4) == plain + 1000 && otherCalls() == 1,
          "the other client hooks the function first");
    Check(!CodeIs(target, expected, 16), "CodeIs alone refuses the hooked function");
    Check(HookTargetIs(target, expected, 16), "HookTargetIs recognises the function behind the other client's hook");
    {
        uint8_t changed[16];
        memcpy(changed, expected, 16);
        changed[15] ^= 0x01;
        Check(!HookTargetIs(target, changed, 16),
              "a hooked function whose later bytes are not the expected ones is refused");
    }
    for (const int build : {0, kAdaptedBuild}) {
        currentBuild = build; // exact comparison, then the comparison of a translated build
        Check(HookTargetIs(target, expected, 16),
              build ? "recognised in an adapted build too" : "recognised in the reference build");
    }
    currentBuild = -1;

    Check(MH_Initialize() == MH_OK && MH_CreateHook((void*)target, (void*)OursDetour, (void**)&ours) == MH_OK
                  && MH_EnableHook((void*)target) == MH_OK,
          "MinHook puts Nickel's hook on top of the other client's");
    const long before = otherCalls();
    Check(entry(3, 4) == plain + 1000 + 100000 && oursCalls == 1 && otherCalls() == before + 1,
          "one call runs Nickel's detour, the other client's detour and the function");

    // Nickel's hook removed (a rollback at installation): the other client's hook is back as it was.
    Check(MH_DisableHook((void*)target) == MH_OK && entry(3, 4) == plain + 1000 && HookTargetIs(target, expected, 16),
          "with Nickel's hook removed the other client's hook still works");
    Check(MH_EnableHook((void*)target) == MH_OK && entry(3, 4) == plain + 1000 + 100000,
          "and Nickel's hook goes back on top");

    // The other client is ejected while Nickel's hook is on top: its bytes replace Nickel's jump, so the game function
    // runs alone again (Nickel's hook on it is off until the game restarts); nothing crashes.
    Check(otherUnhook((void*)target) && entry(3, 4) == plain && CodeIs(target, expected, 16),
          "an ejected other client leaves the function as the game has it");

    std::printf("%s\n", failed ? "shared hook checks FAILED" : "shared hook checks passed");
    return failed ? 1 : 0;
}
