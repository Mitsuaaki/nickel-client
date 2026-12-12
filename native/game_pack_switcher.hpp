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
// - 1.26.70: MinecraftGame part +0x88 -> +0x90, platform +0x180 -> +0x188 and its slot +0x8a8 -> +0x8c0, manager flags
//   +0x178.. -> +0x188.., pack record 0x128 -> 0x120 bytes, repository queue +0x190 -> +0x188 (reports/port-1.26.70/packsw.md).
#pragma once
#include "game_read.hpp"
#include "game_render.hpp"
#include "game_world.hpp"
#include <MinHook.h>
#include <atomic>
#include <mutex>
#include <string>

namespace game {
// status: 0 nothing yet / reload pending, 1 reloaded, 3 the game keeps own packs out here, 4 fault, 5 game function not found
struct PackSwitcherShared{std::atomic<bool> enabled{false},pathTried{false},busy{false};std::atomic<int> request{0},status{0},included{-1},rescan{0};std::atomic<int> scanned{0};std::atomic<bool> quiet{false};bool forcing=false,forced=false;int hook=0,stage=0;uint64_t stepSince=0,platform=0,platformTable=0;uint64_t repo=0,packsBefore=0;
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
// by the recompose), then everything drawn is rebuilt through the new stack by the game's own suspend/resume of its
// graphics, the path consoles take in a world when the game comes back from the background:
// - first the graphics steps of MinecraftGame::onAppSuspended (reference 0x8a4e70), each the game's own step
//   (`bool step(lambda*)`, the game at +8): game renderer, every texture unloaded, client graphics caches, resource
//   loader paused, Minecraft and gameplay graphics. Reloading textures while they are still loaded and drawn loses the
//   graphics device (seen on 1.26.65: D3D12 lost a fraction of a second later, the game fell back to OpenGL and crashed);
// - then the game's own MinecraftGame::onAppResumed (game+0x88, vtable +0x28), which reinitialises the renderer and
//   queues its steps (textures, atlases, fonts, particles, animations, actors, lighting, client), run by the game's
//   update until it marks itself resumed again (game+0x2dc = 3). On Windows the platform (game+0x180) answers no to
//   "reload graphics on resume" (vtable +0x8a8), which skips those steps; for that one resume the platform object points
//   at a copy of its vtable whose +0x8a8 slot is the game's own "return true" (reference 0xea8b520), then gets its own
//   vtable back. Outside a world the game's complete reload runs as before.
struct PackStepCall{void* unused;uintptr_t game;};
inline bool PackQuietCompose(const Context& c,uintptr_t game,uint64_t manager,bool viaFile){auto& s=PackSwitcher();const uint32_t reload=Rva(0x837e60),compose=Rva(0x17cbf00);if(!reload||!compose)return false;
 auto* quiet=reinterpret_cast<volatile uint8_t*>(manager+V70(0x178,0x188));*quiet=1;s.forcing=true;
 if(viaFile)reinterpret_cast<void(*)(uintptr_t,bool)>(c.base+reload)(game,false);else reinterpret_cast<void(*)(uint64_t)>(c.base+compose)(manager);
 s.forcing=false;*quiet=0;return true;}
// Colormaps (grass and leaf tints, baked when chunks are meshed): the game's own task 0x95f720, which takes nothing but
// a 16-byte result.
struct PackTaskResult{uint64_t a,b;};
inline void PackColormapsRaw(const Context& c){const uint32_t colormaps=Rva(0x95f720);
 if(colormaps){PackTaskResult done{};reinterpret_cast<PackTaskResult*(*)(PackTaskResult*)>(c.base+colormaps)(&done);}}
// What the resume leaves behind, taken from the game's own in-world reload of its item atlas (its developer hot
// reloader, per client: 0x95a5d0): the first-person hand keeps one render object per held item (ItemInHandRenderer,
// a map emptied by the game's 0x53323b0), the item renderer keeps its textures and the client a cache of item meshes.
inline bool PackHeldRaw(const Context& c,uintptr_t client){static const uint8_t bytes[16]={0x56,0x48,0x83,0xec,0x20,0x48,0x89,0xd6,0x48,0x8b,0x02,0x48,0x8b,0x80,0xe8,0x0a};
 if(V70(0,1)){   // 1.26.70 has no per-client function: its loop over the clients (0xd8f5e0) holds the same three calls, made here
  const uint32_t hand=Rva(0x53323b0),items=Rva(0x6e6da30),meshes=Rva(0x68b03f0);if(!hand||!items||!meshes||!client)return false;
  const uint64_t getHand=Virtual(c,client,VT_CLIENT(0xae8)),getItems=Virtual(c,client,VT_CLIENT(0xaf0)),getMeshes=Virtual(c,client,VT_CLIENT(0xac8));uint64_t object{};if(!getHand||!getItems||!getMeshes)return false;
  if(CallGetter(getHand,client,&object)&&object)reinterpret_cast<void(*)(uint64_t)>(c.base+hand)(object);object=0;
  if(CallGetter(getItems,client,&object)&&object)reinterpret_cast<void(*)(uint64_t)>(c.base+items)(object);object=0;
  if(CallGetter(getMeshes,client,&object)&&object)reinterpret_cast<void(*)(uint64_t)>(c.base+meshes)(object);return true;}
 const uint32_t each=Rva(0x95a5d0);if(!each||!client||!HookTargetIs(c.base+each,bytes,16))return false;reinterpret_cast<void(*)(void*,uintptr_t)>(c.base+each)(nullptr,client);return true;}
// The item renderer keeps the textures it fetched once (unordered_map at +0x1b0, filled only while empty, 0x6e6da30);
// the game empties it (0x6e6fb10) only when it rebuilds the client's renderers. Emptied here, then the game's per-client
// hot reload (0x95a5d0) fetches them again and drops the held item's render objects and the item mesh cache.
inline bool PackItemTexturesRaw(const Context& c,uintptr_t client){static const uint8_t bytes[16]={0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x28,0x48,0x8b,0x41,0x10,0x48,0x85,0xc0};
 const uint32_t clear=Rva(0x6e6fb10);const uint64_t get=client?Virtual(c,client,VT_CLIENT(0xaf0)):0;uint64_t renderer{};
 if(!clear||!get||!HookTargetIs(c.base+clear,bytes,16)||!CallGetter(get,client,&renderer)||!renderer)return false;
 reinterpret_cast<void(*)(uint64_t)>(c.base+clear)(renderer+0x1b0);return true;}
// The item renderer and the held item's render objects reach the item registry through a thread-local weak pointer
// that the game sets for the length of its own work: a guard (0x18d7620, undone by 0x18d7980) fed by the weak pointer
// its object at game+0x38 gives (vtable +0x18, written to the second argument). Outside such a guard the item renderer
// stops the game on purpose (seen: 0x6e6db9d, and its 1.26.65 and 1.26.70 places), so the item steps run inside one.
struct PackRegistryScope{uint8_t guard[0x18];uint64_t weak[2];bool entered;};
inline bool PackRegistryEnter(const Context& c,uintptr_t game,PackRegistryScope* scope){static const uint8_t enter[16]={0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x48,0x89,0xd6,0x80,0x39};
 static const uint8_t leave[16]={0x56,0x57,0x53,0x48,0x83,0xec,0x20,0x80,0x39,0x01,0x0f,0x85,0x5d,0x01,0x00,0x00};*scope={};const uint32_t in=Rva(0x18d7620),out=Rva(0x18d7980);const uint64_t get=Virtual(c,game+0x38,0x18);
 if(!in||!out||!get||!CodeIs(c.base+in,enter,16)||!CodeIs(c.base+out,leave,16))return false;
 reinterpret_cast<void*(*)(uintptr_t,uint64_t*)>(get)(game+0x38,scope->weak);if(!scope->weak[1])return false;
 reinterpret_cast<void(*)(uint8_t*,uint64_t*)>(c.base+in)(scope->guard,scope->weak);scope->entered=true;return true;}
// What the game itself does for one client when its packs change: the body of its "for each client" (0x956820), which
// takes {vtable, game} and the client. It empties the held item, the item renderer, the block meshes and the client's
// own caches; the game fills them again as it draws.
inline bool PackClientRaw(const Context& c,uintptr_t game,uintptr_t client){static const uint8_t bytes[24]={0x55,0x56,0x57,0x48,0x83,0xec,0x40,0x48,0x8d,0x6c,0x24,0x40,0x48,0xc7,0x45,0xf8,0xfe,0xff,0xff,0xff,0x48,0x89,0xd6,0x48};
 const uint32_t rva=Rva(0x956910);if(!rva||!client||!CodeIs(c.base+rva,bytes,24))return false;uint64_t closure[2]={0,game};reinterpret_cast<void(*)(uint64_t*,uintptr_t)>(c.base+rva)(closure,client);return true;}
// The guard takes its weak pointer by value and releases it itself (end of 0x18d7620): releasing it here too
// underflowed the weak count and stopped the game at the third switch.
inline void PackRegistryLeave(const Context& c,PackRegistryScope* scope){if(scope->entered)reinterpret_cast<void(*)(uint8_t*)>(c.base+Rva(0x18d7980))(scope->guard);scope->entered=false;}
// The game's own hot reload of its atlases (0x92aa20, {nullptr, game}): builds the terrain and item atlases again from
// the current stack and re-meshes the chunks. The resume above only uploads the atlases it already had (built from the
// old stack, with the old layout), so it runs after the resume, then the game's own wait for the atlas loads (0x88df10).
inline void PackAtlasesRaw(const Context& c,uintptr_t game){const uint32_t atlases=Rva(0x92aa20);if(!atlases)return;
 PackStepCall call{nullptr,game};reinterpret_cast<void(*)(PackStepCall*)>(c.base+atlases)(&call);}
inline int PackAtlasWaitRaw(const Context& c,uintptr_t game){static const uint8_t code[16]={0x55,0x56,0x53,0x48,0x83,0xec,0x40,0x48,0x8d,0x6c,0x24,0x40,0x48,0xc7,0x45,0xf8};
 const uint32_t rva=Rva(0x88df10);if(!rva||!CodeIs(c.base+rva,code,16))return -1;return reinterpret_cast<bool(*)(uintptr_t)>(c.base+rva)(game)?1:0;}
inline constexpr uint64_t kPackAtlasLimitMs=10000;
// What the game makes once, at its start, and the resume does not make again (all on the game thread):
// - its generated item and environment textures, the startup task 0x95c230 ({vtable, game}, 16-byte result): watch,
//   compass, lodestone and recovery compass atlases and the clouds, which otherwise keep the old pack's size;
// - the sky of the world, chosen when the world renderer is made: LevelRendererPlayer (LevelRenderer+0x480) asks the
//   stack for "<dimension>_cubemap/cubemap_N" (0x5363a00, with its dimension at +0x988), as on a dimension change.
//   Without it a removed sky pack leaves the missing-texture sky and an added one is not drawn.
inline bool PackGeneratedTexturesRaw(const Context& c,uintptr_t game){static const uint8_t code[16]={0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0x58};
 const uint32_t rva=Rva(0x95c230);if(!rva||!CodeIs(c.base+rva,code,16))return false;PackTaskResult done{};PackStepCall call{nullptr,game};
 reinterpret_cast<PackTaskResult*(*)(PackTaskResult*,PackStepCall*)>(c.base+rva)(&done,&call);return true;}
inline bool PackSkyRaw(const Context& c){static const uint8_t code[16]={0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,0x48,0x81,0xec,0xa8};
 const uint32_t rva=Rva(0x5363a00);const uintptr_t levelRenderer=lastLevelRenderer;uint64_t player{},dimension{};
 if(!rva||!levelRenderer||!CodeIs(c.base+rva,code,16)||!Read(levelRenderer+F_LEVELRENDERER(0x480),&player)||!player||!Read(player+F_LEVELRENDERERPLAYER(0x988),&dimension)||!dimension)return false;
 reinterpret_cast<void(*)(uint64_t,uint64_t)>(c.base+rva)(player,dimension);return true;}
struct PackSuspendStep{uint32_t reference;uint8_t code[16];};
inline const PackSuspendStep kPackSuspendSteps[]={   // onAppSuspended's order
 {0x94c5c0,{0x48,0x83,0xec,0x28,0x48,0x8b,0x41,0x08,0x48,0x8b,0x88,0x28,0x16,0x00,0x00,0x48}},   // SuspendGameRenderer
 {0x94c6f0,{0x55,0x56,0x57,0x48,0x83,0xec,0x40,0x48,0x8d,0x6c,0x24,0x40,0x48,0xc7,0x45,0xf8}},   // unloadAllTextures
 {0x94c8b0,{0x48,0x83,0xec,0x68,0x48,0x8b,0x49,0x08,0x48,0x8d,0x05,0x31,0xc8,0x74,0x0e,0x48}},   // clearGraphicsCache
 {0x94cab0,{0x48,0x83,0xec,0x28,0x48,0x8b,0x41,0x08,0x48,0x8b,0x88,0xa0,0x06,0x00,0x00,0xb2}},   // SuspendResourceLoadManager
 {0x94cb00,{0x55,0x41,0x56,0x56,0x57,0x53,0x48,0x83,0xec,0x40,0x48,0x8d,0x6c,0x24,0x40,0x48}},   // SuspendMinecraftGraphics
 {0x94cd30,{0x55,0x56,0x57,0x53,0x48,0x83,0xec,0x48,0x48,0x8d,0x6c,0x24,0x40,0x48,0xc7,0x45}},   // SuspendGameplayGraphics
};
inline constexpr uint32_t kPackResumed=3;            // game+0x2dc once onResumeFinish ran
inline constexpr uint64_t kPackResumeLimitMs=60000;  // the platform gets its own vtable back after this whatever happens
alignas(16) inline uint64_t packPlatformTable[0x202]{};   // [0] = the complete object locator, [1..] = the slots
inline void PackPlatformRestore(){auto& s=PackSwitcher();if(!s.platform)return;
 *reinterpret_cast<volatile uint64_t*>(s.platform)=s.platformTable;s.platform=0;s.platformTable=0;}
// true: the game's resume is queued (stage 1 until its first step runs, stage 2 until it reports resumed)
inline bool PackGraphicsRestartRaw(const Context& c,uintptr_t game){auto& s=PackSwitcher();
 static const uint8_t resumeCode[16]={0x55,0x41,0x57,0x41,0x56,0x56,0x57,0x53,0x48,0x81,0xec,0x08,0x05,0x00,0x00,0x48};static const uint8_t yesCode[3]={0xb0,0x01,0xc3};
 const uint32_t resume=Rva(0x8917d0),yes=Rva(0xea8b520);uint32_t state{};   // yes: must be a function the game may call through its control flow guard (1.26.70: see map.d/packsw.json)
 if(!resume||!yes||!CodeIs(c.base+resume,resumeCode,16)||!CodeIs(c.base+yes,yesCode,3)||Virtual(c,game+V70(0x88,0x90),0x28)!=c.base+resume)return false;
 if(!Read(game+0x2dc,&state)||state!=kPackResumed)return false;   // already suspended or resuming: the game is busy
 uint64_t platform{},table{};if(!Read(game+V70(0x180,0x188),&platform)||!platform||!Read(platform,&table)||table<c.base||table>=c.base+c.size)return false;
 if(!ReadBytes(table-8,reinterpret_cast<uint8_t*>(packPlatformTable),(int)sizeof packPlatformTable))return false;
 for(const auto& step:kPackSuspendSteps){const uint32_t rva=Rva(step.reference);if(!rva||!CodeIs(c.base+rva,step.code,16))return false;}
 PackColormapsRaw(c);
 PackStepCall call{nullptr,game};for(const auto& step:kPackSuspendSteps)reinterpret_cast<bool(*)(PackStepCall*)>(c.base+Rva(step.reference))(&call);
 packPlatformTable[1+V70(0x8a8,0x8c0)/8]=c.base+yes;s.platform=platform;s.platformTable=table;
 *reinterpret_cast<volatile uint64_t*>(platform)=(uint64_t)&packPlatformTable[1];
 reinterpret_cast<void(*)(uintptr_t)>(c.base+resume)(game+V70(0x88,0x90));
 s.stage=1;s.stepSince=GetTickCount64();return true;}
// 1 reloaded (the game's own reload), 2 graphics restarted inside a world, 3 the game keeps own packs out, 5 function
// missing, 6 recomposed inside a world but the graphics not restarted
inline int PackReloadRaw(const Context& c,uintptr_t game){
 const uint64_t keepsOut=Virtual(c,game,0x700),manager=PackManager(c,game);const uint32_t reload=Rva(0x837e60);if(!keepsOut||!reload||!manager)return 5;
 if(reinterpret_cast<bool(*)(uintptr_t)>(keepsOut)(game))return 3;
 auto& s=PackSwitcher();Context world{};
 if(Local(&world)){if(!PackQuietCompose(c,game,manager,true))return 5;
  uint8_t dirty{};if(Read(manager+V70(0x179,0x189),&dirty)&&dirty==1)PackQuietCompose(c,game,manager,false);return PackGraphicsRestartRaw(c,game)?2:6;}
 s.forcing=true;reinterpret_cast<void(*)(uintptr_t,bool)>(c.base+reload)(game,false);s.forcing=false;return 1;}
inline void PackSettleRaw(const Context& c,uintptr_t game){auto& s=PackSwitcher();const uint64_t manager=PackManager(c,game);const uint32_t compose=Rva(0x17cbf00);uint8_t dirty{},included{};
 if(!manager||!compose)return;if(Read(manager+V70(0x17a,0x18a),&included))s.included=included?1:0;
 if(Read(manager+V70(0x179,0x189),&dirty)&&dirty==1){s.forcing=true;reinterpret_cast<void(*)(uint64_t)>(c.base+compose)(manager);s.forcing=false;}}

// The game's list of known packs (ResourcePackRepository, game vt[0x250]): its vector's buffer is replaced by every refresh.
inline uint64_t PackRepoBuffer(uint64_t repo){uint64_t packs{},first{};return Read(repo+0x38,&packs)&&packs&&Read(packs,&first)?first:0;}
// Asks the game to read the player's pack folders again (repository vt[0x128], reference RVA 0x17d8900: it drops the
// user packs it knows and discovers them anew; the game calls it itself, on this thread, from a platform callback).
// It returns once the work is done (it runs the main-thread scheduler meanwhile). The slot is only called when it holds
// that very function and the repository says it is initialized (queue state +0x60).
inline bool PackRescanRaw(const Context& c,uintptr_t game){auto& s=PackSwitcher();const uint64_t get=Virtual(c,game,0x250);uint64_t repo{};if(!get||!CallGetter(get,game,&repo)||!repo)return false;
 const uint64_t reload=Virtual(c,repo,0x128);const uint32_t expected=Rva(0x17d8900);if(!reload||!expected||reload!=c.base+expected)return false;
 uint64_t queue{},state{};uint8_t ready{};if(!Read(repo+V70(0x190,0x188),&queue)||!queue||!Read(queue,&state)||!state||!Read(state+0x60,&ready)||ready!=1)return false;
 s.repo=repo;s.packsBefore=PackRepoBuffer(repo);reinterpret_cast<void(*)(uint64_t)>(reload)(repo);return true;}
// One log line with the manager's state: packs in each of its four stacks (the second is the global one) and in the composed one, its flags (no notification, dirty, global included).
inline void PackDiag(const Context& c,uintptr_t game,const char* when){auto& s=PackSwitcher();if(!s.log)return;const uint64_t manager=PackManager(c,game);if(!manager)return;
 auto count=[&](uint32_t offset){uint64_t stack{},first{},last{};return Read(manager+offset,&stack)&&stack&&Read(stack+8,&first)&&Read(stack+0x10,&last)&&last>=first?(int)((last-first)/V70(0x128,0x120)):-1;};
 uint8_t flags[3]{};ReadBytes(manager+V70(0x178,0x188),flags,3);const uint64_t keepsOut=Virtual(c,game,0x700);uint64_t out{};const bool asked=keepsOut&&CallGetter(keepsOut,game,&out);
 char line[240];snprintf(line,sizeof(line),"Pack Switcher: %s: packs per stack %d / %d (global) / %d / %d, composed %d; flags %d %d %d; keeps own packs out %d; forced %d",when,count(0x130),count(0x138),count(0x140),count(0x148),count(0x58),flags[0],flags[1],flags[2],asked?(int)(out&1):-1,(int)s.forced);s.log(line);}
inline void PackSwitcherWork(uintptr_t game){auto& s=PackSwitcher();if(!game)return;
 // Complete the outstanding graphics restore even when the user has switched the module off.
 if(!s.enabled&&!s.stage&&!s.request&&!s.settle)return;
 Context c{};if(!Supported(&c.base,&c.size)){if(s.stage){PackPlatformRestore();s.stage=0;s.busy=false;s.status=5;}return;}
 if(!s.pathTried){char text[1024]{};const uint32_t function=Rva(0x17ce790);const bool ok=function&&PackPathRaw(c.base+function,text,sizeof(text));
  {std::lock_guard<std::mutex> lock(s.guard);s.path=ok?text:"";}s.pathTried=true;
  if(s.log){char line[1200];snprintf(line,sizeof(line),ok?"Pack Switcher: active packs file %s":"Pack Switcher: the game did not give the active packs file%s",ok?text:"");s.log(line);}}
  // Reading the folders again drops and rediscovers every user pack, the packs a server sent included (seen: a level stack
 // of 9 packs left with 7), so it only happens while no world is loaded; until then it stays asked for (scanned 1).
 if(s.enabled&&!s.stage&&s.rescan.load()){Context world{};if(Local(&world)){s.scanned=1;}else{s.rescan=0;const bool ok=PackRescanRaw(c,game);s.scanned=ok?2:3;if(ok)s.request=1;   // the game empties its stack of own packs when it reads the folders again: it is rebuilt from the active packs file right away
  if(s.log){char line[160];uint64_t packs{},first{},last{};const bool counted=ok&&Read(s.repo+0x38,&packs)&&packs&&Read(packs,&first)&&Read(packs+8,&last);
   snprintf(line,sizeof(line),ok?"Pack Switcher: the game read the player's pack folders again (%d packs known, list %s)":"Pack Switcher: this game build cannot be asked to read its pack folders again",counted?(int)((last-first)/0x20):-1,first!=s.packsBefore?"renewed":"unchanged");s.log(line);}}}
 if(!s.stage&&s.request.load()){s.busy=true;s.request.exchange(0);PackDiag(c,game,"before");const int result=PackReloadRaw(c,game);PackDiag(c,game,"after");s.settle=result==1?600:0;if(result==1)PackSettleRaw(c,game);else if(result==2||result==6){uint8_t included{};if(Read(PackManager(c,game)+V70(0x17a,0x18a),&included))s.included=included?1:0;}s.quiet=result==2||result==6;s.status=result==2?0:result;s.busy=result==2;
  if(s.log)s.log(result==1?"Pack Switcher: packs reloaded from the active packs file":result==2?"Pack Switcher: inside a world, stack recomposed quietly; the game suspends and resumes its graphics":result==3?"Pack Switcher: the game keeps own packs out here, nothing changed":result==6?"Pack Switcher: inside a world, stack recomposed but the graphics could not be restarted (busy or unexpected game code); packs follow when the world is left":"Pack Switcher: reload function not found in this game build");}
 else if(s.stage){uint32_t state{};const bool read=Read(game+0x2dc,&state),late=GetTickCount64()-s.stepSince>kPackResumeLimitMs;
  // stage 1: the resume is queued, the game's first step (onResumeBegin) sets the state away from resumed; stage 2: until it is back
  if(s.stage==1&&read&&state!=kPackResumed){s.stage=2;if(s.log){char line[96];snprintf(line,sizeof(line),"Pack Switcher: the game is resuming its graphics (state %u)",state);s.log(line);}}
  if(s.stage<3&&!late&&!(s.stage==2&&read&&state==kPackResumed))return;
  if(s.stage==3){const int r=PackAtlasWaitRaw(c,game);if(r==0&&GetTickCount64()-s.stepSince<kPackAtlasLimitMs)return;
   s.stage=0;if(r!=1){s.status=6;s.busy=false;if(s.log)s.log("Pack Switcher: texture atlases unavailable, leave the world to finish loading");return;}if(s.log){char line[96];snprintf(line,sizeof(line),"Pack Switcher: atlases %s after %u ms",r==1?"loaded":r<0?"built (wait skipped, unexpected code)":"still loading",(unsigned)(GetTickCount64()-s.stepSince));s.log(line);}}
  else{PackPlatformRestore();if(s.log){char line[96];snprintf(line,sizeof(line),"Pack Switcher: resume over after %u ms (state %u)",(unsigned)(GetTickCount64()-s.stepSince),state);s.log(line);}
   if(late){s.stage=0;s.status=6;s.busy=false;if(s.log)s.log("Pack Switcher: the game's graphics resume did not finish in time; platform answer restored");return;}
   Context here{};if(!Local(&here)){s.stage=0;s.status=6;s.busy=false;return;}   // the world was left meanwhile: nothing drawn to rebuild
   PackColormapsRaw(c);const bool generated=PackGeneratedTexturesRaw(c,game);PackAtlasesRaw(c,game);const bool sky=PackSkyRaw(c);
   if(s.log&&(!generated||!sky)){char line[120];snprintf(line,sizeof(line),"Pack Switcher: generated textures %s, sky %s",generated?"made again":"skipped",sky?"chosen again":"skipped");s.log(line);}
   s.stage=3;s.stepSince=GetTickCount64();return;}
  Context world{};PackRegistryScope scope{};const bool scoped=PackRegistryEnter(c,game,&scope);
  const bool items=scoped&&Local(&world)&&PackClientRaw(c,game,world.client),held=items;PackRegistryLeave(c,&scope);s.status=held?1:6;s.busy=false;
  if(s.log)s.log(held?"Pack Switcher: the game resumed its graphics (textures, atlases, fonts, particles, animations, actors, lighting, held items)":"Pack Switcher: the game resumed its graphics, held items not cleared (no world, no item registry or function not found)");}
 else if(s.settle>0){--s.settle;PackSettleRaw(c,game);if(s.settle==480)PackDiag(c,game,"120 updates later");}}
inline int PackFaultFilter(EXCEPTION_POINTERS* info,uintptr_t* where){*where=info&&info->ExceptionRecord?(uintptr_t)info->ExceptionRecord->ExceptionAddress:0;return EXCEPTION_EXECUTE_HANDLER;}
inline void PackSwitcherGameUpdate(void* game){auto& s=PackSwitcher();if(s.fault)return;uintptr_t where=0;
 __try{PackSwitcherWork((uintptr_t)game);}__except(PackFaultFilter(GetExceptionInformation(),&where)){InterlockedExchange(&s.fault,1);s.forcing=false;PackPlatformRestore();s.status=4;s.busy=false;
  if(s.log){HMODULE module{};char name[MAX_PATH]{};char line[400];GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,(LPCSTR)where,&module);if(module)GetModuleFileNameA(module,name,MAX_PATH);
   const char* file=strrchr(name,'\\');snprintf(line,sizeof(line),"Pack Switcher: fault caught at %s+0x%llx (stage %d), module stopped until restart",file?file+1:"?",(unsigned long long)(where-(uintptr_t)module),s.stage);s.log(line);}}}
}
