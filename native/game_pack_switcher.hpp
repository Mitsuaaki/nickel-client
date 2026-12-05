// Pack Switcher: reloads the player's own resource packs (the "global" packs of Settings > Global Resources) without
// leaving the world or the server.
// - The list of active packs lives in the game's own file, global_resource_packs.json. Its path comes from the game
//   (reference RVA 0x17ce790, std::string* out), read once on the game thread. The returned string is copied and never
//   freed (it belongs to the game's allocator; a few bytes, once per session).
// - The pack window (menu_packs.hpp) rewrites that file and sets `request`. On the next MinecraftGame::update (hook #30,
//   game thread) the game's own function (0x837e60, game, false) is called: it reads the file again, gives the stack to
//   ResourcePackManager::setStack(stack, 1 = global) and recomposes the full stack, which starts the game's asynchronous
//   resource reload. Server and world packs (the other stack types) are not touched.
// - The game decides whether own packs count: when its vt[0x700] answers true, that function empties the global stack,
//   so the request is refused here instead (status 3) and nothing changes.
// - In a world the game refuses to recompose: MinecraftGame's answer to the manager's "may I recompose" question
//   (0x8c1af0, asked at the start of the recompose, 0x17cbf00) is no while a level is loaded, so the new stack would
//   wait until the player leaves. That function is hooked: during this module's own recompose (`forcing`, game thread
//   only) a no becomes a yes, unless the game's resource loader says it is busy (listener+0x5e8 -> +0x48 != 1), in which
//   case the refusal stands. Nothing changes for the game's own recomposes.
// - While the manager stays dirty (manager+0x179) the recompose is retried, for 600 updates.
// - Any fault stops the module until restart.
#pragma once
#include "game_read.hpp"
#include "game_render.hpp"
#include <MinHook.h>
#include <atomic>
#include <mutex>
#include <string>

namespace game {
// status: 0 nothing yet / reload pending, 1 reloaded, 3 the game keeps own packs out here, 4 fault, 5 game function not found
struct PackSwitcherShared{std::atomic<bool> enabled{false},pathTried{false};std::atomic<int> request{0},status{0},included{-1},rescan{0};std::atomic<int> scanned{0};std::atomic<bool> quiet{false};bool forcing=false,forced=false;int hook=0,atlasIn=0;uint64_t repo=0,packsBefore=0;
 std::mutex guard;std::string path;volatile long fault=0;int settle=0;void(*log)(const char*)=nullptr;};
inline PackSwitcherShared& PackSwitcher(){static auto* s=new PackSwitcherShared;return *s;}

struct PackGameString{union{char small[16];char* far_;};uint64_t size,capacity;};
inline bool PackPathRaw(uintptr_t function,char* out,int room){PackGameString text{};reinterpret_cast<void*(*)(PackGameString*)>(function)(&text);
 const char* from=text.capacity>=16?text.far_:text.small;if(!from||!text.size||text.size>=(uint64_t)room)return false;memcpy(out,from,(size_t)text.size);out[text.size]=0;return true;}
inline uint64_t PackManager(const Context& c,uintptr_t game){const uint64_t get=Virtual(c,game,0x260);uint64_t manager{};return get&&CallGetter(get,game,&manager)?manager:0;}
// MinecraftGame's "may the manager recompose now" (self = its ResourcePackListener part).
using PackMayRecompose=bool(*)(uintptr_t);inline PackMayRecompose packMayRecomposeOriginal=nullptr;
inline bool PackMayRecomposeDetour(uintptr_t self){const bool yes=packMayRecomposeOriginal(self);auto& s=PackSwitcher();if(yes||!s.forcing)return yes;
 uint64_t loader{};uint8_t ready{};if(!Read(self+0x5e8,&loader)||!loader||!Read(loader+0x48,&ready)||ready!=1)return false;s.forced=true;return true;}
// 1: hook installed; -1: refused (then packs still reload outside a world, and wait for the player to leave inside one).
inline int InstallPackHook(void(*log)(const char*)){auto& s=PackSwitcher();if(s.hook)return s.hook;s.hook=-1;uintptr_t base{};uint32_t size{};if(!Supported(&base,&size))return s.hook;
 static const uint8_t bytes[16]={0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0x88};const uint32_t rva=Rva(0x8c1af0);
 if(!rva||(uint64_t)rva+16>size||!HookTargetIs(base+rva,bytes,16)){if(log)log("Pack Switcher: unexpected game code; packs will not change inside a world");return s.hook;}
 if(MH_CreateHook((void*)(base+rva),(void*)PackMayRecomposeDetour,(void**)&packMayRecomposeOriginal)!=MH_OK||MH_EnableHook((void*)(base+rva))!=MH_OK){MH_RemoveHook((void*)(base+rva));if(log)log("Pack Switcher: could not install its hook; packs will not change inside a world");return s.hook;}
 s.hook=1;if(log)log("Pack Switcher: recompose hook installed (prologue verified)");return s.hook;}
// Inside a world the game's full reload must not run: its listener (MinecraftGame::onActiveResourcePacksChanged)
// replaces the resource groups, empties the per-client caches and resets every skin, and what a level builds when it
// starts is never built again (seen: players and custom entities no longer drawn, a server's fonts and interface
// textures lost). So there the stack is recomposed with the manager's own "skip the notification" byte (+0x178, cleared
// by the recompose) and only colormaps and the terrain and item atlases are built again through the new stack, with a
// re-mesh of the chunks (0x92aa20, the game's own hot reload of its atlases; it only reads the game from its first
// argument, +8). Interface, entity and font textures, models, sounds and texts follow at the game's next own reload.
// Outside a world the game's complete reload runs as before.
struct PackAtlasCall{void* unused;uintptr_t game;};
inline bool PackQuietCompose(const Context& c,uintptr_t game,uint64_t manager,bool viaFile){auto& s=PackSwitcher();const uint32_t reload=Rva(0x837e60),compose=Rva(0x17cbf00);if(!reload||!compose)return false;
 auto* quiet=reinterpret_cast<volatile uint8_t*>(manager+0x178);*quiet=1;s.forcing=true;
 if(viaFile)reinterpret_cast<void(*)(uintptr_t,bool)>(c.base+reload)(game,false);else reinterpret_cast<void(*)(uint64_t)>(c.base+compose)(manager);
 s.forcing=false;*quiet=0;return true;}
// Colormaps first (grass and leaf tints, baked when chunks are meshed): the game's own task 0x95f720, which takes
// nothing but a 16-byte result. Then, 40 updates later, the atlases. The texture group (0x8c44a0: interface, entities,
// font pages) is NOT reloaded here: called from this hook it crashed the graphics driver a few seconds later, with
// its "upload at once" argument on and off (1.26.65, twice); the game only resets those textures after tearing down
// everything that holds them.
struct PackTaskResult{uint64_t a,b;};
inline void PackTexturesRaw(const Context& c,uintptr_t game,uint64_t manager){(void)game;(void)manager;const uint32_t colormaps=Rva(0x95f720);
 if(colormaps){PackTaskResult done{};reinterpret_cast<PackTaskResult*(*)(PackTaskResult*)>(c.base+colormaps)(&done);}}
inline void PackAtlasesRaw(const Context& c,uintptr_t game){const uint32_t atlases=Rva(0x92aa20);if(!atlases)return;
 PackAtlasCall call{nullptr,game};reinterpret_cast<void(*)(PackAtlasCall*)>(c.base+atlases)(&call);}
// 1 reloaded (the game's own reload), 2 textures swapped inside a world, 3 the game keeps own packs out, 5 function missing
inline int PackReloadRaw(const Context& c,uintptr_t game){
 const uint64_t keepsOut=Virtual(c,game,0x700),manager=PackManager(c,game);const uint32_t reload=Rva(0x837e60);if(!keepsOut||!reload||!manager)return 5;
 if(reinterpret_cast<bool(*)(uintptr_t)>(keepsOut)(game))return 3;
 auto& s=PackSwitcher();Context world{};
 if(Local(&world)){if(!Rva(0x92aa20)||!PackQuietCompose(c,game,manager,true))return 5;
  uint8_t dirty{};if(Read(manager+0x179,&dirty)&&dirty==1)PackQuietCompose(c,game,manager,false);PackTexturesRaw(c,game,manager);s.atlasIn=40;return 2;}
 s.forcing=true;reinterpret_cast<void(*)(uintptr_t,bool)>(c.base+reload)(game,false);s.forcing=false;return 1;}
inline void PackSettleRaw(const Context& c,uintptr_t game){auto& s=PackSwitcher();const uint64_t manager=PackManager(c,game);const uint32_t compose=Rva(0x17cbf00);uint8_t dirty{},included{};
 if(!manager||!compose)return;if(Read(manager+0x17a,&included))s.included=included?1:0;
 if(Read(manager+0x179,&dirty)&&dirty==1){s.forcing=true;reinterpret_cast<void(*)(uint64_t)>(c.base+compose)(manager);s.forcing=false;}}

// The game's list of known packs (ResourcePackRepository, game vt[0x250]): its vector's buffer is replaced by every refresh.
inline uint64_t PackRepoBuffer(uint64_t repo){uint64_t packs{},first{};return Read(repo+0x38,&packs)&&packs&&Read(packs,&first)?first:0;}
// Asks the game to read the player's pack folders again (repository vt[0x128], reference RVA 0x17d8900: it drops the
// user packs it knows and discovers them anew; the game calls it itself, on this thread, from a platform callback).
// It returns once the work is done (it runs the main-thread scheduler meanwhile). The slot is only called when it holds
// that very function and the repository says it is initialized (queue state +0x60).
inline bool PackRescanRaw(const Context& c,uintptr_t game){auto& s=PackSwitcher();const uint64_t get=Virtual(c,game,0x250);uint64_t repo{};if(!get||!CallGetter(get,game,&repo)||!repo)return false;
 const uint64_t reload=Virtual(c,repo,0x128);const uint32_t expected=Rva(0x17d8900);if(!reload||!expected||reload!=c.base+expected)return false;
 uint64_t queue{},state{};uint8_t ready{};if(!Read(repo+0x190,&queue)||!queue||!Read(queue,&state)||!state||!Read(state+0x60,&ready)||ready!=1)return false;
 s.repo=repo;s.packsBefore=PackRepoBuffer(repo);reinterpret_cast<void(*)(uint64_t)>(reload)(repo);return true;}
// One log line with the manager's state: packs in each of its four stacks (the second is the global one) and in the composed one, its flags (no notification, dirty, global included).
inline void PackDiag(const Context& c,uintptr_t game,const char* when){auto& s=PackSwitcher();if(!s.log)return;const uint64_t manager=PackManager(c,game);if(!manager)return;
 auto count=[&](uint32_t offset){uint64_t stack{},first{},last{};return Read(manager+offset,&stack)&&stack&&Read(stack+8,&first)&&Read(stack+0x10,&last)&&last>=first?(int)((last-first)/0x128):-1;};
 uint8_t flags[3]{};ReadBytes(manager+0x178,flags,3);const uint64_t keepsOut=Virtual(c,game,0x700);uint64_t out{};const bool asked=keepsOut&&CallGetter(keepsOut,game,&out);
 char line[240];snprintf(line,sizeof(line),"Pack Switcher: %s: packs per stack %d / %d (global) / %d / %d, composed %d; flags %d %d %d; keeps own packs out %d; forced %d",when,count(0x130),count(0x138),count(0x140),count(0x148),count(0x58),flags[0],flags[1],flags[2],asked?(int)(out&1):-1,(int)s.forced);s.log(line);}
inline void PackSwitcherWork(uintptr_t game){auto& s=PackSwitcher();if(!s.enabled||!game)return;Context c{};if(!Supported(&c.base,&c.size))return;
 if(!s.pathTried){char text[1024]{};const uint32_t function=Rva(0x17ce790);const bool ok=function&&PackPathRaw(c.base+function,text,sizeof(text));
  {std::lock_guard<std::mutex> lock(s.guard);s.path=ok?text:"";}s.pathTried=true;
  if(s.log){char line[1200];snprintf(line,sizeof(line),ok?"Pack Switcher: active packs file %s":"Pack Switcher: the game did not give the active packs file%s",ok?text:"");s.log(line);}}
  // Reading the folders again drops and rediscovers every user pack, the packs a server sent included (seen: a level stack
 // of 9 packs left with 7), so it only happens while no world is loaded; until then it stays asked for (scanned 1).
 if(s.rescan.load()){Context world{};if(Local(&world)){s.scanned=1;}else{s.rescan=0;const bool ok=PackRescanRaw(c,game);s.scanned=ok?2:3;if(ok)s.request=1;   // the game empties its stack of own packs when it reads the folders again: it is rebuilt from the active packs file right away
  if(s.log){char line[160];uint64_t packs{},first{},last{};const bool counted=ok&&Read(s.repo+0x38,&packs)&&packs&&Read(packs,&first)&&Read(packs+8,&last);
   snprintf(line,sizeof(line),ok?"Pack Switcher: the game read the player's pack folders again (%d packs known, list %s)":"Pack Switcher: this game build cannot be asked to read its pack folders again",counted?(int)((last-first)/0x20):-1,first!=s.packsBefore?"renewed":"unchanged");s.log(line);}}}
 if(s.request.exchange(0)){PackDiag(c,game,"before");const int result=PackReloadRaw(c,game);PackDiag(c,game,"after");s.settle=result==1?600:0;if(result==1)PackSettleRaw(c,game);else if(result==2){uint8_t included{};if(Read(PackManager(c,game)+0x17a,&included))s.included=included?1:0;}s.quiet=result==2;s.status=result==2?1:result;
  if(s.log)s.log(result==1?"Pack Switcher: packs reloaded from the active packs file":result==2?"Pack Switcher: inside a world, stack recomposed quietly and atlases built again":result==3?"Pack Switcher: the game keeps own packs out here, nothing changed":"Pack Switcher: reload function not found in this game build");}
 else if(s.atlasIn>0){if(--s.atlasIn==0){PackAtlasesRaw(c,game);if(s.log)s.log("Pack Switcher: atlases built again");}}
 else if(s.settle>0){--s.settle;PackSettleRaw(c,game);if(s.settle==480)PackDiag(c,game,"120 updates later");}}
inline void PackSwitcherGameUpdate(void* game){auto& s=PackSwitcher();if(s.fault)return;
 __try{PackSwitcherWork((uintptr_t)game);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.fault,1);s.forcing=false;s.status=4;if(s.log)s.log("Pack Switcher: fault caught, module stopped until restart");}}
}
