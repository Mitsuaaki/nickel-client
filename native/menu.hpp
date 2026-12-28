#pragma once
#include <Windows.h>
#include <imgui.h>
#include <atomic>
namespace overlay {
void InitializeMenu(HMODULE module);
void SetWindow(HWND hwnd);   // game window, used to open the full-screen map from a key
void DrawMenu(float progress,ImTextureID logo);
void ToggleMenu(HWND hwnd);
bool MenuIsOpen();
bool ScreenInputAllowed();   // foreground Minecraft, Nickel menus closed; a game screen may be open
bool GameplayInputAllowed();   // foreground Minecraft world input, with all game and Nickel menus closed
void NoteGameCursor(bool lock);   // the game asked to lock (ClipCursor area, SetCursorPos) or release the cursor while the menu is open
bool Playing();   // the game owns the mouse (in the world, no game screen with a cursor)
bool CanToggleNow();   // false when another game UI is open and "Open in menus" is off
void CloseMenu(HWND hwnd);
float MenuProgress(float dt);
bool FontsRebuild();   // renderer, before NewFrame: true when sizes were added and the font texture must be recreated
bool RecordingKey();
bool TypingInMenu();   // a text field of the menu takes the keys (read on the window thread)
bool MenuKeyMatches(unsigned long long wparam,long long lparam);   // the key message is the menu key (Right Shift by default)
// A zero generation means the key was captured outside gameplay.
unsigned long long BindGeneration();
void CancelBindInput();
void HandleKey(unsigned vk,long long lparam,unsigned long long generation);
void ReleaseKey(unsigned vk,unsigned long long generation);
// Provided by the renderer: adds the game blur to a draw list and returns the blurred texture (0 = unavailable)
extern ImTextureID (*RequestBlur)(ImDrawList*);
// Render motion blur and shadow lift once, before the overlay widgets.
extern bool (*RequestPostProcess)(ImDrawList*,const float*,float,int,float,float);
// Provided by the renderer: one line in overlay.log (nullptr until the renderer is ready)
extern void (*WriteLog)(const char*);
// Provided by the renderer: dynamic HUD images (0 Target HUD head, 1 album art, 2 MiniMap terrain,
// 3 full-screen map, 4 faces); 0 = unavailable
extern ImTextureID (*UpdateImage)(int slot,const unsigned char* rgba,int width,int height);
extern ImTextureID (*GetImage)(int slot);
extern const char* backendName;
// Vsync Disabler: read by the renderer's Present hook
extern std::atomic<bool> vsyncDisabled;
// Only accessed under the renderer lock. Zero disables pacing.
inline int minimizedFps = 0;
// Mouse buttons forced by click modules: press or release for a duration (ns, 0 = a single pass);
// SyntheticButtons is applied by the renderer's GetMouseState hook.
void ForceButton(int button,bool press,long long durationNs);
void ClearButton(int button);
unsigned SyntheticButtons(unsigned buttons);
void RecordClick(int button);   // counted by the CPS HUD
int TakeSyntheticClicks(int button);
// Sticky Aim: scale of each new camera movement (1 = unchanged), applied by the GetMouseState hook (overlay.cpp).
void SetLookScale(float scale);
void SetZoomLookScale(float scale);   // Zoom: its own factor, multiplied with the one of Sticky Aim
float LookScale();
// Dev input of the test copies (NICKEL_DEV_MODULES=1, driven by ClientTestServer\tools\autotest.py through "port70-set"):
// keys, clicks and view turns that reach the game through its GameInput readings, and a focus that lets the game run its
// in-world features while its window is in the background. Never active in a normal session.
bool DevFocus();                    // the autotest says "in game" whatever window is in front
bool DevKey(int vk);                // a key or mouse button (VK_LBUTTON / VK_RBUTTON) the autotest holds
SHORT AsyncKey(int vk);             // GetAsyncKeyState plus the dev keys: use it for every key the player holds
bool DevCommand(const std::string& word);   // "do:..." words of port70-set; false for any other word
int DevGameKeys(void* states,int written,int capacity);   // appends held dev keys to a GameInputKeyState array
unsigned DevButtons();              // GameInput mouse buttons held by the autotest
void DevLook(long long* x,long long* y);   // cumulative view turn added to the mouse position
extern std::atomic<bool> streamHide;   // Stream Hide: the UI is drawn in a window excluded from screen capture
inline std::atomic<int> streamHideState{0};   // set by the renderer: 0 off, 1 captures are covered, 2 this renderer cannot do it
}
