// Non-blocking, explicit account requests from the desktop overlay.
#pragma once
#include "../include/nickel/account_actions.hpp"
#include <windows.h>
namespace nickel::accounts {
inline bool foreground(HWND window){
    const HWND root=window?GetAncestor(window,GA_ROOT):nullptr;
    DWORD pid{};
    return root&&GetForegroundWindow()==root&&!IsIconic(root)&&
           GetWindowThreadProcessId(root,&pid)&&pid==GetCurrentProcessId();
}
inline bool modified(){
    return (GetAsyncKeyState(VK_MENU)&0x8000)||(GetAsyncKeyState(VK_CONTROL)&0x8000)||
           (GetAsyncKeyState(VK_SHIFT)&0x8000)||(GetAsyncKeyState(VK_LWIN)&0x8000)||(GetAsyncKeyState(VK_RWIN)&0x8000);
}
struct Snapshot {
    bool busy=false;
    Action action=Action::Refresh;
    Report result;
    uint64_t revision=0;
};
// Read the launcher marker once on startup, never write game files from the overlay.
bool profileMenuInstalled() noexcept;
Snapshot snapshot();
bool start(HWND window,Action action,const Profile& confirmed={});
void setAccountSurface(bool eligible);
void forget();
} // namespace nickel::accounts
