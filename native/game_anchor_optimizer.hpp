// Anchor Optimizer (Combat, Nickel): removes a respawn anchor client-side as soon as the click that detonates it is
// sent, like Crystal Optimizer does for end crystals, so the next anchor can be placed without waiting for the server.
// - PacketSend: an InventoryTransactionPacket (0x1e) whose transaction (+0x170) is an item use (type 2 at +8) with
//   action "click block" (0 at +0x68) on a cell (+0x70) that holds a charged respawn anchor is a detonation, unless
//   the held item is glowstone and the anchor is not full (that click charges it) or the player is in the Nether
//   (dimension 1: the anchor sets the spawn point there). The cell is queued once.
// - Screen render (action thread): for each queued cell younger than 500 ms that still holds an anchor, an
//   UpdateBlockPacket (0x15) is handled locally: position at +0x30, layer 0 at +0x3c, flags 3 at +0x40, block network id
//   at +0x44 (payload layout read from the game's own description of the packet: Block Position +0, Layer +0xc,
//   Flags +0x10, Block Runtime ID +0x14). The network id is read from an air block found next to the anchor
//   (*(block+0x114), 1.26.70: +0x11c; the id the game puts in its own transactions); without one nothing is done.
// - If the server refuses the click, its own block update is not sent again: the anchor comes back when the chunk is
//   reloaded or the block is touched.
#pragma once
#include "game_actions.hpp"
#include "game_auto_anchor.hpp"
#include "game_events.hpp"
#include "game_packets.hpp"
#include <atomic>
#include <cstring>
#include <mutex>
#include <vector>

namespace game {
struct AnchorOptimizerShared{std::mutex guard;std::atomic<bool> enabled{false};struct Cell{int32_t pos[3];int64_t at;};std::vector<Cell> pending;volatile long sendFault=0,fault=0;};
inline AnchorOptimizerShared& AnchorOptimizer(){static auto* s=new AnchorOptimizerShared;return *s;}
inline void AnchorOptimizerClear(){auto& s=AnchorOptimizer();std::lock_guard<std::mutex> lock(s.guard);s.pending.clear();}

inline bool AnchorOptimizerIsAir(const Context& c,const int32_t* pos,int32_t* id){uint64_t legacy{};char name[96]{};const uint64_t block=AnchorBlock(c,pos);
 if(!block||!Read(block+0x68,&legacy)||!legacy||!Text(legacy+F_BLOCKLEGACY(0xe8),name,sizeof(name)))return false;if(strcmp(name,"air")&&strcmp(name,"minecraft:air"))return false;return Read(block+F_BLOCK(0x114),id);}
// Network id of air, read from an air block around the cell (above first: an anchor that can be clicked has air near it).
inline bool AnchorOptimizerAir(const Context& c,const int32_t* pos,int32_t* id){
 static const int around[][3]={{0,1,0},{0,2,0},{1,0,0},{-1,0,0},{0,0,1},{0,0,-1},{1,1,0},{-1,1,0},{0,1,1},{0,1,-1},{0,3,0},{0,-1,0}};
 for(auto& d:around){const int32_t p[3]={pos[0]+d[0],pos[1]+d[1],pos[2]+d[2]};if(AnchorOptimizerIsAir(c,p,id))return true;}return false;}

inline void AnchorOptimizerSendWork(uintptr_t packet){auto& s=AnchorOptimizer();if(!s.enabled||!packet)return;
 uint64_t table{},get{};if(!Read(packet,&table)||!table||!Read(table+8,&get)||!get)return;if(reinterpret_cast<int(*)(uintptr_t)>(get)(packet)!=0x1e)return;
 uint64_t tr{};int32_t type{},action{},pos[3]{};if(!Read(packet+0x170,&tr)||!tr||!Read(tr+8,&type)||type!=2||!Read(tr+0x68,&action)||action!=0)return;
 if(!Read(tr+0x70,&pos[0])||!Read(tr+0x74,&pos[1])||!Read(tr+0x78,&pos[2]))return;
 Context c{};if(!Local(&c))return;int32_t charge{};if(!AnchorIs(c,pos)||!AnchorCharge(c,pos,&charge)||charge<=0)return;
 if(charge<4&&ActionNameHas(ActionHeld(c,c.actor),"glowstone"))return;
 int dimension{};if(!ReadDimension(&dimension)||dimension==1)return;
 std::lock_guard<std::mutex> lock(s.guard);for(auto& q:s.pending)if(!memcmp(q.pos,pos,12))return;
 if(s.pending.size()<16){AnchorOptimizerShared::Cell cell{};memcpy(cell.pos,pos,12);cell.at=ActionNs();s.pending.push_back(cell);}}
inline void AnchorOptimizerSend(uintptr_t packet){auto& s=AnchorOptimizer();if(s.sendFault)return;__try{AnchorOptimizerSendWork(packet);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.sendFault,1);if(actionLog)actionLog("Anchor Optimizer: fault caught (send), module stopped until restart");}}

inline void AnchorOptimizerWork(){auto& s=AnchorOptimizer();std::vector<AnchorOptimizerShared::Cell> cells;{std::lock_guard<std::mutex> lock(s.guard);cells.swap(s.pending);}
 if(cells.empty()||!s.enabled)return;Context c{};if(!Local(&c))return;
 for(auto& cell:cells){if(ActionMs(cell.at)>500.0||!AnchorIs(c,cell.pos))continue;int32_t air{};if(!AnchorOptimizerAir(c,cell.pos,&air))continue;
  GamePacket p=CreatePacket(c,0x15);
  if(p.object){memcpy(reinterpret_cast<void*>(p.object+0x30),cell.pos,12);*reinterpret_cast<uint32_t*>(p.object+0x3c)=0;*reinterpret_cast<uint8_t*>(p.object+0x40)=3;*reinterpret_cast<int32_t*>(p.object+0x44)=air;ReceivePacket(c,&p);
   static bool told=false;if(!told&&actionLog){told=true;actionLog("Anchor Optimizer: first detonated anchor removed client-side");}}
  ReleasePacket(p);}}
inline void AnchorOptimizerTick(){auto& s=AnchorOptimizer();if(s.fault)return;__try{AnchorOptimizerWork();}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.fault,1);if(actionLog)actionLog("Anchor Optimizer: fault caught, module stopped until restart");}}
}
