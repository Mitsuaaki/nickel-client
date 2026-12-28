// Auto Anchor: charges and detonates a respawn anchor right after the player places it.
// - BuildBlock: with "respawn_anchor" held, the placed cell (clicked block + face offset, or the clicked block itself
//   when it is replaceable, such as grass) is remembered with the time, unless it is the anchor being handled or already
//   remembered. With Ghost Use off, the game's own placement of glowstone is cancelled while a sequence runs: glowstone
//   is then the selected item, and the player's next click would place it.
// - Screen render (action thread): without a local player with external input data, everything is cancelled and
//   forgotten. Cells older than 1000 ms are dropped. While no anchor is being handled, the first remembered cell that
//   holds a respawn anchor is taken and one sequence is submitted (Ghost Use = silent switching, 1500 ms limit):
//   find glowstone, check the cell, use the item on its top face, wait until it is charged, wait Switch Delay, switch
//   back to the original item, check it is still charged, use the item on its top face (detonation). The detonation is
//   given up with glowstone in hand (it would add a charge).
// - The player may pick another slot meanwhile: the sequence goes on and ends on that slot.
// - While waiting for the charge, an anchor missing for more than 200 ms (refused, or already detonated) ends the sequence.
// - Safe Anchor (shield): once it is charged and still there, with glowstone still in hand, a glowstone block is placed next to the anchor
//   on the side facing the player (the larger of the X / Z distances to its centre, same height), by using the
//   glowstone on the top face of the block under that cell; only when that cell is air, the one under it is not, it is
//   not a cell the player stands in, and the player is at least 1 block from the anchor's centre. The detonation is sent
//   right after it, without waiting for the server, so the block is there when the anchor explodes.
// - Use on a block: arm swing (kind 3) unless silent, then an ItemUseInventoryTransaction of type 0 on the cell, the
//   click point random within +-0.2 of the face centre.
// - Disabling cancels the module's sequence and forgets everything.
#pragma once
#include "game_actions.hpp"
#include "game_sticky_aim.hpp"
#include "game_sus.hpp"
#include "game_utility_packets.hpp"
#include <algorithm>
#include <array>
#include <random>
#include <mutex>
#include <vector>

namespace game {
constexpr int kAutoAnchor=12;
struct AutoAnchorShared{std::mutex guard;std::atomic<bool> enabled{false},ghost{true},shield{false},resetPending{false};std::atomic<int> switchDelay{50};
 struct Cell{int32_t pos[3];int64_t at;};std::vector<Cell> cells;bool active=false;int32_t target[3]{};volatile long fault=0;};
inline AutoAnchorShared& AutoAnchor(){static auto* s=new AutoAnchorShared;return *s;}

// Block of the local region at a cell.
inline uint64_t AnchorBlock(const Context& c,const int32_t* pos){const uint64_t region=ActorRegion(c);return region?RegionBlock(c,region,pos):0;}
inline bool AnchorIs(const Context& c,const int32_t* pos){uint64_t legacy{};char name[96]{};const uint64_t block=AnchorBlock(c,pos);
 return block&&Read(block+0x68,&legacy)&&legacy&&Text(legacy+F_BLOCKLEGACY(0xe8),name,sizeof(name))&&strstr(name,"respawn_anchor");}
// respawn_anchor_charge of the block's states (CompoundTag at block+0xf0; 1.26.70: +0xf8); false when the state is missing.
inline bool AnchorCharge(const Context& c,const int32_t* pos,int32_t* charge){const uint64_t block=AnchorBlock(c,pos);if(!block)return false;
 const uint64_t states=SusTag(c,block+F_BLOCK(0xf0),"states",10);const uint64_t tag=states?SusTag(c,states,"respawn_anchor_charge",3):0;return tag&&Read(tag+8,charge);}
// Name of the block at a cell ("" without one).
inline std::string AnchorBlockName(const Context& c,const int32_t* pos){uint64_t legacy{};char name[96]{};const uint64_t block=AnchorBlock(c,pos);
 return block&&Read(block+0x68,&legacy)&&legacy&&Text(legacy+F_BLOCKLEGACY(0xe8),name,sizeof(name))?std::string(name):std::string();}
inline bool AnchorAir(const Context& c,const int32_t* pos){const std::string n=AnchorBlockName(c,pos);return n.empty()||AirBlockName(n.c_str());}
inline bool AnchorCharged(const Context& c,const int32_t* pos){int32_t charge{};return AnchorIs(c,pos)&&AnchorCharge(c,pos,&charge)&&charge>0;}

// Use the held item on a block face (game transaction type 0), as the original's use-on-block helper.
inline void ActionUseOnBlock(const Context& c,uintptr_t actor,const int32_t* pos,uint8_t face){int32_t* sel=ActionSelected(actor);float me[3]{};if(!sel||!ActionPosition(actor,me))return;
 static const float n[6][3]={{0,-1,0},{0,1,0},{0,0,-1},{0,0,1},{-1,0,0},{1,0,0}};static std::mt19937 rng{std::random_device{}()};float rel[3]{};
 for(int k=0;k<3;++k){const float v=face<6?n[face][k]:0.0f;const float r=(float)(rng()>>8)*5.9604645e-08f*0.4f-0.2f;rel[k]=v*0.5f+0.5f+(1.0f-std::fabs(v))*r;}
 const uint64_t stack=ActionHeld(c,actor);int32_t runtime{};if(const uint64_t block=AnchorBlock(c,pos))Read(block+F_BLOCK(0x114),&runtime);
 uint8_t* t=NewUseTransaction(c,stack);*(int32_t*)(t+0x68)=0;memcpy(t+0x70,pos,12);*(int32_t*)(t+0x7c)=runtime;*(int32_t*)(t+0x84)=*sel;*(uint8_t*)(t+0x88)=0;*(uint8_t*)(t+0x80)=face;
 memcpy(t+0xf0,me,12);memcpy(t+0xfc,rel,12);SendUseTransaction(c,actor,t);}
inline ActionStep StepUseOnBlock(std::array<int32_t,3> pos,uint8_t face){return [pos,face](ActionCtx& x){ActionSilentBegin(x);if(x.silent!=1)ActionSwing(*x.c,x.actor,3);
 ActionUseOnBlock(*x.c,x.actor,pos.data(),face);ActionSilentEnd(x);return 1;};}

inline bool AnchorSame(const int32_t* a,const int32_t* b){return a[0]==b[0]&&a[1]==b[1]&&a[2]==b[2];}
inline void AutoAnchorBuild(const int32_t* clicked,uint8_t face){auto& s=AutoAnchor();if(!s.enabled)return;Context c{};if(!Local(&c)||!ActionNameIs(ActionHeld(c,c.actor),"respawn_anchor"))return;
 static const int dx[6]={0,0,0,0,-1,1},dy[6]={-1,1,0,0,0,0},dz[6]={0,0,-1,1,0,0};
 const uint64_t region=ActorRegion(c);const int step=face<6&&!(region&&BlockReplaceable(RegionBlock(c,region,clicked)))?1:0;
 const int32_t pos[3]={clicked[0]+(step?dx[face]:0),clicked[1]+(step?dy[face]:0),clicked[2]+(step?dz[face]:0)};
 std::lock_guard<std::mutex> lock(s.guard);if(s.active&&AnchorSame(s.target,pos))return;for(auto& cell:s.cells)if(AnchorSame(cell.pos,pos))return;
 s.cells.push_back({{pos[0],pos[1],pos[2]},ActionNs()});}
inline void AutoAnchorBuildGuarded(const int32_t* pos,uint8_t face){if(AutoAnchor().fault)return;__try{AutoAnchorBuild(pos,face);}__except(FaultTraceFilter("Auto Anchor (AutoAnchorBuild)",GetExceptionInformation())){FaultTraceFlush();InterlockedExchange(&AutoAnchor().fault,1);}}

inline void AutoAnchorForget(){auto& s=AutoAnchor();ActionCancel(kAutoAnchor);std::lock_guard<std::mutex> lock(s.guard);s.cells.clear();s.active=false;}
inline void AutoAnchorWork(){auto& s=AutoAnchor();if(s.resetPending.exchange(false))AutoAnchorForget();if(!s.enabled)return;
 Context c{};if(!Local(&c)||!StickyHasInput(c)){AutoAnchorForget();return;}
 std::array<int32_t,3> target{};
 {std::lock_guard<std::mutex> lock(s.guard);const int64_t now=ActionNs();
  s.cells.erase(std::remove_if(s.cells.begin(),s.cells.end(),[&](const AutoAnchorShared::Cell& cell){return (double)(now-cell.at)/1000000.0>1000.0;}),s.cells.end());
  if(s.active||s.cells.empty())return;
  auto it=std::find_if(s.cells.begin(),s.cells.end(),[&](const AutoAnchorShared::Cell& cell){return AnchorIs(c,cell.pos);});if(it==s.cells.end())return;
  target={it->pos[0],it->pos[1],it->pos[2]};s.cells.erase(it);memcpy(s.target,target.data(),12);s.active=true;}
 ActionSequence q;q.module=kAutoAnchor;q.silent=s.ghost?1:0;q.keepOnSwitch=true;
 q.conditions.push_back([](uintptr_t,int64_t start){return ActionMs(start)<=1500.0;});
 auto stillTarget=[target](){auto& a=AutoAnchor();std::lock_guard<std::mutex> lock(a.guard);return a.active&&AnchorSame(a.target,target.data());};
 q.steps.push_back(StepFindName("glowstone"));
 q.steps.push_back([target,stillTarget](ActionCtx& x){return stillTarget()&&AnchorIs(*x.c,target.data())?1:2;});
 q.steps.push_back(StepUseOnBlock(target,1));
 q.steps.push_back([target,missing=std::make_shared<int64_t>(0)](ActionCtx& x){if(AnchorCharged(*x.c,target.data()))return 1;
   if(AnchorIs(*x.c,target.data())){*missing=0;return 0;}if(!*missing)*missing=ActionNs();return ActionMs(*missing)>200.0?2:0;});
 if(s.shield)q.steps.push_back([target](ActionCtx& x){float me[3]{};if(!AnchorCharged(*x.c,target.data())||!ActionPosition(x.actor,me))return 1;
   const float dx=me[0]-(target[0]+.5f),dz=me[2]-(target[2]+.5f);if(std::max(std::fabs(dx),std::fabs(dz))<1.f)return 1;
   int32_t cell[3]={target[0],target[1],target[2]};if(std::fabs(dx)>=std::fabs(dz))cell[0]+=dx>0?1:-1;else cell[2]+=dz>0?1:-1;
   const int32_t under[3]={cell[0],cell[1]-1,cell[2]};
   const int fx=(int)std::floor(me[0]),fz=(int)std::floor(me[2]),fy=(int)std::floor(me[1]);
   if(cell[0]==fx&&cell[2]==fz&&cell[1]<=fy&&cell[1]>=fy-2)return 1;   // the player stands there
   if(!AnchorAir(*x.c,cell)||AnchorAir(*x.c,under))return 1;
   ActionSilentBegin(x);if(ActionNameIs(ActionHeld(*x.c,x.actor),"glowstone")){if(x.silent!=1)ActionSwing(*x.c,x.actor,3);ActionUseOnBlock(*x.c,x.actor,under,1);}ActionSilentEnd(x);return 1;});
 if(const int delay=s.switchDelay;delay>0)q.steps.push_back(StepWait((double)delay));
 q.steps.push_back(StepSwitchBack());
 q.steps.push_back([target,stillTarget](ActionCtx& x){return stillTarget()&&AnchorCharged(*x.c,target.data())&&!ActionNameIs(ActionHeld(*x.c,x.actor),"glowstone")?1:2;});
 q.steps.push_back(StepUseOnBlock(target,1));
 q.done=[target](int){auto& a=AutoAnchor();std::lock_guard<std::mutex> lock(a.guard);if(a.active&&AnchorSame(a.target,target.data()))a.active=false;};
 ActionSubmit(std::move(q));}
// BuildBlock: true cancels the game's own placement of the glowstone selected by a visible sequence.
inline bool AutoAnchorBuildCancel(){auto& s=AutoAnchor();if(!s.enabled||s.ghost)return false;{std::lock_guard<std::mutex> lock(s.guard);if(!s.active)return false;}
 Context c{};return Local(&c)&&ActionNameIs(ActionHeld(c,c.actor),"glowstone");}
inline bool AutoAnchorBuildCancelGuarded(){if(AutoAnchor().fault)return false;__try{return AutoAnchorBuildCancel();}__except(FaultTraceFilter("Auto Anchor (AutoAnchorBuildCancel)",GetExceptionInformation())){FaultTraceFlush();InterlockedExchange(&AutoAnchor().fault,1);return false;}}
inline void AutoAnchorTick(){auto& s=AutoAnchor();if(s.fault)return;__try{AutoAnchorWork();}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.fault,1);if(actionLog)actionLog("Auto Anchor: fault caught, module stopped until restart");}}
}
