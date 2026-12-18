// Auto Block: right click on a block with an empty hand, a sword, a pickaxe or a mace places a hotbar block on the
// clicked face, then goes back to the held item. Bows, food, pearls and any other item with its own use are left alone.
// Level tick, right click read on the render thread (menu.cpp). Target: the game's crosshair hit (level->vtable[0xa78],
// kind 0, face +0x1c, cell +0x20); the cell next to that face must be replaceable and outside the player's box.
// Block: the first hotbar slot holding a block named in Blocks, in list order ("minecraft:" optional); an empty list
// takes the first block of the hotbar. The block slot is announced (MobEquipmentPacket), used on the face (transaction
// type 0), then the held slot is announced again; with Switch Back off the block stays selected.
// Held right click: one placement, then one every Delay ms.
#pragma once
#include "game_actions.hpp"
#include "player/temporary_slot.hpp"
#include "game_auto_anchor.hpp"
#include "game_combat.hpp"
#include <atomic>
#include <mutex>
#include <string>
#include <vector>

namespace game {
struct AutoBlockShared{std::mutex guard;bool enabled=false,switchBack=true;int delay=200;std::vector<std::string> blocks;std::atomic<bool> rightHeld{false},fault{false};int64_t lastNs=0;bool wasHeld=false;};
inline AutoBlockShared& AutoBlock(){static auto* s=new AutoBlockShared;return *s;}
inline std::string AutoBlockBare(std::string name){if(name.rfind("minecraft:",0)==0)name.erase(0,10);return name;}
// Hands without a use of their own on a block.
inline bool AutoBlockFreeHand(uint64_t stack){if(!ActionItem(stack))return true;std::string n;if(!ActionName(stack,&n))return false;n=AutoBlockBare(n);
 return n.find("_sword")!=std::string::npos||n.find("_pickaxe")!=std::string::npos||n=="mace";}
// Blocks the game uses on a right click (the server uses them instead of placing, and the click would toggle a door,
// lever or gate twice). shortcut: name list, not the block's own use flag; extend it when a usable block is missed.
inline bool AutoBlockUsable(uint64_t block){std::string n;if(!XrayBlockName(block,&n))return false;n=AutoBlockBare(n);if(n=="bed")return true;
 static const char* uses[]={"door","gate","button","lever","chest","shulker_box","barrel","furnace","smoker","table","anvil","hopper","dispenser","dropper","crafter","lectern","loom","stonecutter",
  "grindstone","brewing_stand","beacon","repeater","comparator","noteblock","jukebox","cake","bell","respawn_anchor","composter","daylight_detector","sign","frame","flower_pot","campfire",
  "command_block","chiseled_bookshelf","decorated_pot"};
 for(const char* u:uses)if(n.find(u)!=std::string::npos)return true;return false;}
inline int AutoBlockSlot(const Context& c,uintptr_t actor,const std::vector<std::string>& want){const uint64_t box=ActionContainer(actor);if(!box)return -1;const int size=ActionSize(c,box);const int n=size>9?9:size;
 if(want.empty()){for(int i=0;i<n;++i)if(BlockStack(ActionStackAt(c,box,i)))return i;return -1;}
 for(const auto& w:want){const std::string b=AutoBlockBare(w);for(int i=0;i<n;++i){const uint64_t s=ActionStackAt(c,box,i);std::string name;if(BlockStack(s)&&ActionName(s,&name)&&AutoBlockBare(name)==b)return i;}}
 return -1;}
// Do not write to a replaced inventory or undo a different slot chosen during placement.
inline bool AutoBlockRestore(const Context& c,uint64_t region,int32_t* selected,int slot,int original){
 __try{
  Context live{};
  if(!Local(&live)||live.actor!=c.actor||live.entity!=c.entity||live.registry!=c.registry||
     ActorRegion(live)!=region||ActionSelected(live.actor)!=selected)return true;
  if(*selected!=slot&&*selected!=original)return true;
  *selected=original;
  SendMobEquipment(live,live.actor,original);
  return true;
 }__except(EXCEPTION_EXECUTE_HANDLER){return false;}
}
inline void AutoBlockWork(){
 auto& s=AutoBlock();bool on,back;int delay;std::vector<std::string> want;{std::lock_guard<std::mutex> l(s.guard);on=s.enabled;back=s.switchBack;delay=s.delay;want=s.blocks;
  if(!on||menuPause.load()||!s.rightHeld.load()){s.wasHeld=false;return;}if(s.wasHeld&&ActionMs(s.lastNs)<=(double)delay)return;}
 Context c{};if(!Local(&c)||!AbrCanAct(c.actor))return;int32_t* sel=ActionSelected(c.actor);if(!sel)return;const int32_t original=*sel;if(original<0||original>8)return;
 if(!AutoBlockFreeHand(ActionHeld(c,c.actor)))return;
 uint64_t hit{};int32_t kind=-1;uint8_t face{};int32_t pos[3]{};
 if(!CrosshairHit(c,&hit,&kind)||kind!=0||!Read(hit+0x1c,&face)||face>5||!Read(hit+0x20,&pos[0])||!Read(hit+0x24,&pos[1])||!Read(hit+0x28,&pos[2]))return;
 static const int normal[6][3]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};const int32_t cell[3]={pos[0]+normal[face][0],pos[1]+normal[face][1],pos[2]+normal[face][2]};
 const uint64_t region=ActorRegion(c);if(!region||!BlockReplaceable(RegionBlock(c,region,cell))||AutoBlockUsable(RegionBlock(c,region,pos)))return;
 uint64_t box{};float bb[6]{};if(Read(c.actor+F_ACTOR(0x248),&box)&&box)for(int i=0;i<6;++i)Read(box+i*4,&bb[i]);
 if(cell[0]<bb[3]&&cell[1]<bb[4]&&cell[2]<bb[5]&&cell[0]+1>bb[0]&&cell[1]+1>bb[1]&&cell[2]+1>bb[2])return;
 const int slot=AutoBlockSlot(c,c.actor,want);if(slot<0)return;
 if(ActionSelected(c.actor)!=sel||*sel!=original||!BlockStack(ActionStackAt(c,ActionContainer(c.actor),slot)))return;
 bool restored=true;
 WithBlockSlot(original,slot,back,[&]{
  *sel=slot;
  SendMobEquipment(c,c.actor,slot);
  return ActionSelected(c.actor)==sel&&*sel==slot;
 },[&]{
  ActionSwing(c,c.actor,1);
  if(ActionSelected(c.actor)!=sel||*sel!=slot||!BlockStack(ActionHeld(c,c.actor))||ActorRegion(c)!=region)return false;
  ActionUseOnBlock(c,c.actor,pos,face);
  return true;
 },[&]{restored=AutoBlockRestore(c,region,sel,slot,original);});
 if(!restored){s.fault=true;if(actionLog)actionLog("Auto Block stopped: could not restore the previous slot");return;}
 std::lock_guard<std::mutex> l(s.guard);s.lastNs=ActionNs();s.wasHeld=true;}
inline void AutoBlockTick(){static volatile long stopped_=0;if(!AutoBlock().fault&&!game::FeatureStopped(&stopped_))__try{AutoBlockWork();}__except(game::FeatureFault("AutoBlockTick",&stopped_,GetExceptionInformation())){game::FeatureFlush();}}
}
