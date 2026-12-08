// Auto Web (Combat, Nickel): places a cobweb from the hotbar at the feet of nearby enemies.
// - Screen render (action thread), while enabled: needs a local player with external input data, a cobweb ("web" /
//   "cobweb") in the hotbar, no sequence of this module running and Delay elapsed since the last one.
// - Targets: every actor accepted by the common combat filter (Players Only, Anti Bot, Teams, local player skipped)
//   whose box centre is within Range of the player. The closest one whose feet cell can take a web wins.
// - Feet cell: the block cell under the centre of the target's box *(actor+0x248; 1.26.70: +0x250), at its lowest y. It must not
//   already hold a web and must be placeable (AbrFind: replaceable, outside the local player's box, a solid neighbour
//   whose click point is within the game's reach). Double Web adds the cell above when it is placeable too.
// - Sequence (Ghost Place = silent switching, 1000 ms limit): find the web, use it on the neighbour face of each
//   cell (ItemUseInventoryTransaction type 0, as Auto Anchor), switch back.
// - Disabling cancels the module's sequence.
#pragma once
#include "game_actions.hpp"
#include "game_auto_anchor.hpp"
#include "game_combat.hpp"
#include "game_hitbox.hpp"
#include "game_sticky_aim.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace game {
constexpr int kAutoWeb=15;   // action planner module id
struct AutoWebShared{std::atomic<bool> enabled{false},ghost{true},doubleWeb{false},playersOnly{true},resetPending{false},active{false};
 std::atomic<float> range{4.5f};std::atomic<int> delay{250};int64_t last=0;bool hasLast=false;volatile long fault=0;};   // last / hasLast: action thread only
inline AutoWebShared& AutoWeb(){static auto* s=new AutoWebShared;return *s;}

inline bool AutoWebItem(uint64_t stack){return ActionNameIs(stack,"web")||ActionNameIs(stack,"cobweb");}
inline bool AutoWebIsWeb(const Context& c,const int32_t* pos){uint64_t legacy{};char name[96]{};const uint64_t block=AnchorBlock(c,pos);
 return block&&Read(block+0x68,&legacy)&&legacy&&Text(legacy+F_BLOCKLEGACY(0xe8),name,sizeof(name))&&strstr(name,"web");}
// A cell that can take a web now: no web there yet, and a face to click within reach.
inline bool AutoWebCell(const Context& c,const int32_t* pos,float reach,AbrPlace* out){return !AutoWebIsWeb(c,pos)&&AbrFind(c,c.actor,pos,reach,out);}

inline void AutoWebWork(){auto& s=AutoWeb();if(s.resetPending.exchange(false)){ActionCancel(kAutoWeb);s.active=false;}if(!s.enabled||s.active)return;
 Context c{};if(!Local(&c)||!StickyHasInput(c))return;
 if(s.hasLast&&ActionMs(s.last)<(double)s.delay.load())return;
 {int slot{};if(!ActionFind(c,c.actor,[](uint64_t k){return AutoWebItem(k);},&slot))return;}
 float me[3]{};if(!ActionPosition(c.actor,me))return;const float reach=AbrReach(c,c.actor);if(!(reach>0.f))return;
 const float range=s.range.load();const bool playersOnly=s.playersOnly.load(),two=s.doubleWeb.load();
 float bestD=range*range;bool found=false;AbrPlace first{},second{};bool hasSecond=false;
 HitboxEachActor(c,[&](uintptr_t actor){if(!CombatTargetValid(c,actor,playersOnly))return;uint64_t bb{};float b[6];if(!Read(actor+F_ACTOR(0x248),&bb)||!bb||!Floats(bb,b,6))return;
  const float cx=(b[0]+b[3])*0.5f,cz=(b[2]+b[5])*0.5f,dx=cx-me[0],dy=b[1]-me[1],dz=cz-me[2];const float d=dx*dx+dy*dy+dz*dz;if(!(d<=bestD))return;
  const int32_t feet[3]={(int32_t)std::floor(cx),(int32_t)std::floor(b[1]+0.01f),(int32_t)std::floor(cz)};AbrPlace a{};if(!AutoWebCell(c,feet,reach,&a))return;
  bestD=d;found=true;first=a;hasSecond=false;
  if(two){const int32_t head[3]={feet[0],feet[1]+1,feet[2]};AbrPlace h{};if(AutoWebCell(c,head,reach,&h)){second=h;hasSecond=true;}}});
 if(!found)return;
 s.active=true;s.last=ActionNs();s.hasLast=true;
 ActionSequence q;q.module=kAutoWeb;q.silent=s.ghost.load()?1:0;
 q.conditions.push_back([](uintptr_t,int64_t start){return ActionMs(start)<=1000.0;});
 auto find=[](ActionCtx& x){int slot{};if(!ActionFind(*x.c,x.actor,[](uint64_t k){return AutoWebItem(k);},&slot))return 2;ActionSwitch(x,slot);return 1;};
 auto place=[reach](AbrPlace cell){return [cell,reach](ActionCtx& x){AbrPlace now{};   // the cell is checked again: the enemy or a block may have moved
  if(!AutoWebCell(*x.c,cell.pos,reach,&now))return 1;if(!AutoWebItem(ActionHeld(*x.c,x.actor))&&x.silent!=1)return 2;
  ActionSilentBegin(x);if(x.silent!=1)ActionSwing(*x.c,x.actor,3);ActionUseOnBlock(*x.c,x.actor,now.nb,now.face);ActionSilentEnd(x);return 1;};};
 q.steps.push_back(find);q.steps.push_back(place(first));if(hasSecond)q.steps.push_back(place(second));
 q.steps.push_back(StepWait(50.0));q.steps.push_back(StepSwitchBack());
 q.done=[](int){AutoWeb().active=false;};ActionSubmit(std::move(q));}
inline void AutoWebTick(){auto& s=AutoWeb();if(s.fault)return;__try{AutoWebWork();}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.fault,1);s.active=false;if(actionLog)actionLog("Auto Web: fault caught, module stopped until restart");}}
}
