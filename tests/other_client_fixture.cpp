// Stands for another client loaded in the same game (tests/shared_hook_checks.cpp): a DLL with its own copy of MinHook
// that hooks a function of the program that loaded it, as a second client hooks a game function Nickel also uses.
#include <Windows.h>
#include <MinHook.h>

namespace {
using Function = int (*)(int, int);
Function original{};
volatile LONG calls = 0;

int Detour(int a, int b) {
    InterlockedIncrement(&calls);
    return original(a, b) + 1000;
}
} // namespace

extern "C" __declspec(dllexport) int OtherClientHook(void* target) {
    const MH_STATUS started = MH_Initialize();
    if (started != MH_OK && started != MH_ERROR_ALREADY_INITIALIZED) {
        return 0;
    }
    return MH_CreateHook(target, (void*)Detour, (void**)&original) == MH_OK && MH_EnableHook(target) == MH_OK;
}

// What a client does when it is ejected: its own bytes go back over the start of the function.
extern "C" __declspec(dllexport) int OtherClientUnhook(void* target) {
    return MH_DisableHook(target) == MH_OK && MH_RemoveHook(target) == MH_OK;
}

extern "C" __declspec(dllexport) long OtherClientCalls() {
    return calls;
}
