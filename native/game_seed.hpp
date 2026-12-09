// World Seed (Utility): reads the seed of the world you are in once, on the client level tick, then turns itself off.
// - Level = *(player+0x200), as Skin Stealer. Level vtable slot 0x438 is Level::getLevelSeed64. It returns a class, so
//   the MSVC caller passes a hidden 8-byte return buffer (rdx) and gets the same address back (rax). The getter asks
//   Level->vtable[0x560] for the LevelData and returns its "RandomSeed" value (signed 64-bit; older worlds' 32-bit seeds
//   are sign-extended when the world loads). Slot 0x430 next to it is the 32-bit getSeed and is not used.
// - Before the call, its first 18 bytes (push rsi; sub rsp,20h; mov rsi,rdx; mov rax,[rcx]; mov rax,[rax+560h]) must
//   be the expected ones; otherwise the module refuses and logs it once. They hold no relative field, so CodeIs compares
//   them as they are in the builds that share the reference code.
// - 1.26.70: the getter is one slot further (+0x440, MC 0x2b21a80) and asks vtable[0x568]; it is compared with
//   kLevelSeed64Code70, byte for byte (no relative field).
// - On a server the client level holds what the server's StartGame packet sent: servers that hide the seed send 0.
// - Chat mode writes the result in chat from this thread; the menu (menu.cpp, menu_seed.hpp) copies the seed and shows
//   the seed window.
#pragma once
#include "game_packets.hpp"
#include "world_seed_rules.hpp"
#include <atomic>
#include <string>

namespace game {
struct WorldSeedShared{
 std::atomic<bool> request{false},done{false};   // request: set by the menu, taken by the tick; done: the result is ready
 std::atomic<bool> chat{true},copy{false};        // settings snapshot: write in chat; the menu copies the seed (said in chat)
 nickel::seed::Result result;                     // written by the tick before done, read by the menu after done
};
inline WorldSeedShared& WorldSeed(){static auto* s=new WorldSeedShared;return *s;}
inline void(*seedLog)(const char*)=nullptr;
inline constexpr uint32_t kLevelSeed64Slot=0x438;
inline constexpr uint8_t kLevelSeed64Code[18]={0x56,0x48,0x83,0xec,0x20,0x48,0x89,0xd6,0x48,0x8b,0x01,0x48,0x8b,0x80,0x60,0x05,0x00,0x00};
inline constexpr uint8_t kLevelSeed64Code70[18]={0x56,0x48,0x83,0xec,0x20,0x48,0x89,0xd6,0x48,0x8b,0x01,0x48,0x8b,0x80,0x68,0x05,0x00,0x00};
inline bool LevelSeed64CodeIs(uint64_t get){if(!V70(0,1))return CodeIs(get,kLevelSeed64Code,sizeof(kLevelSeed64Code));uint8_t now[sizeof(kLevelSeed64Code70)];return ReadBytes(get,now,sizeof(now))&&!memcmp(now,kLevelSeed64Code70,sizeof(now));}

inline void WorldSeedWork(nickel::seed::Result* r){using nickel::seed::Status;Context c{};if(!Local(&c)){r->status=Status::NoWorld;return;}
 uint64_t level{};if(!Read(c.actor+F_ACTOR(0x200),&level)||!level){r->status=Status::NoWorld;return;}
 const uint64_t get=Virtual0(c,level,VT_LEVEL(kLevelSeed64Slot));
 if(!get||!LevelSeed64CodeIs(get)){r->status=Status::Unsupported;static bool told=false;if(!told&&seedLog){told=true;seedLog("World Seed: Level::getLevelSeed64 (vtable +0x438) does not hold the expected code; not called");}return;}
 uint64_t value=0;const uint64_t* back=reinterpret_cast<uint64_t*(*)(uint64_t,uint64_t*)>(get)(level,&value);
 if(!nickel::seed::ReturnedBuffer(back,&value)){r->status=Status::Unsupported;return;}
 Server server{};r->server=ReadServer(&server)&&!server.singleplayer;r->raw=value;r->status=Status::Read;}
// Chat lines for a finished read (Chat mode). copied: the menu copies the seed when it gets the result.
inline void WorldSeedSay(const nickel::seed::Result& r,bool copied){Context c{};if(!Local(&c))return;
 if(!nickel::seed::Shown(r)){ClientMessage(c,std::string("\xc2\xa7""7World Seed: ")+nickel::seed::Explain(r));return;}
 ClientMessage(c,"World seed: \xc2\xa7""a"+nickel::seed::SeedText(r.raw)+(copied?"\xc2\xa7r \xc2\xa7""7(copied to the clipboard)":""));
 if(r.server)ClientMessage(c,std::string("\xc2\xa7""7")+nickel::seed::Explain(r));}
inline void WorldSeedRun(nickel::seed::Result* r,bool chat,bool copy){WorldSeedWork(r);if(chat)WorldSeedSay(*r,copy&&nickel::seed::Shown(*r));}
// A fault (in the read or in chat) ends the read as Failed, which the menu reports; the feature stays off for this world.
inline void WorldSeedGuarded(nickel::seed::Result* r,bool chat,bool copy){static volatile long stopped_=0;r->status=nickel::seed::Status::Failed;if(!FeatureStopped(&stopped_))__try{WorldSeedRun(r,chat,copy);}__except(FeatureFault("WorldSeedGuarded",&stopped_,GetExceptionInformation())){r->status=nickel::seed::Status::Failed;FeatureFlush();}}
inline void WorldSeedTick(){auto& s=WorldSeed();if(!s.request.exchange(false))return;nickel::seed::Result r{};WorldSeedGuarded(&r,s.chat,s.copy);s.result=r;s.done=true;}
}
