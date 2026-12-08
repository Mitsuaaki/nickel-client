// Zip Line (Movement, Nickel): builds a floor under you and a roof right above your head while you move, so that
// every jump is cut short by the roof and you travel at head-hitter speed.
// - Screen render (action thread), while enabled. The line's level is taken when you stand on the ground: floor =
//   the cell under your feet (y), roof = y + 3 (a player is 1.8 tall, so the roof leaves 0.2 above the head). Standing
//   on the ground at another height moves the level there.
// - Auto Jump: on the ground, moving, with a solid roof block above -> jump request (JumpRequest, consumed on the next
//   input update).
// - Cells: 2*Extend+1 points in 0.5 steps along the horizontal velocity (look direction when standing still). For each
//   point the floor cell, then the roof cell (Roof), is taken when it is placeable (AbrFind: replaceable, outside your
//   box, a solid neighbour whose click point is within reach), up to Placements cells per sequence.
// - First roof block: in open air the roof cell has no neighbour to click. When no roof cell could be taken and the
//   one above you is still empty, one support block is placed beside you instead (never on the side you move towards),
//   the highest placeable of y+3 .. y in that column: a few sequences later the column reaches the roof level and the
//   roof starts from it.
// - Sequence (Ghost Place = silent switching): per cell, find a block stack, check the cell again, place it without
//   rotation (as Scaffold); then switch back. Delay separates two sequences. Disabling cancels the sequence.
#pragma once
#include "game_actions.hpp"
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace game {
constexpr int kZipLine=17;   // action planner module id
struct ZipLineShared{std::atomic<bool> enabled{false},roof{true},autoJump{true},ghost{true},resetPending{false},active{false};std::atomic<int> extend{2},placements{2},delay{0};
 int32_t y=0;bool hasY=false;int64_t last=0;bool hasLast=false;volatile long fault=0;};   // y / hasY / last / hasLast: action thread only
inline ZipLineShared& ZipLine(){static auto* s=new ZipLineShared;return *s;}

inline void ZipLineWork(){auto& s=ZipLine();if(s.resetPending.exchange(false)){ActionCancel(kZipLine);s.active=false;s.hasY=false;}if(!s.enabled)return;
 Context c{};if(!Local(&c))return;uint64_t st{};float pos[6]{},lift=0;if(!Read(c.actor+F_ACTOR(0x240),&st)||!st)return;for(int i=0;i<6;++i)Read(st+0x18*(i/3)+(i%3)*4,&pos[i]);
 uintptr_t off{};if(Element(c.registry,c.entity,"OffsetsComponent",0x44,&off))Read(off,&lift);const int feetY=(int)floorf(pos[1]-lift+0.01f);
 const bool ground=ActionOnGround(c.actor);if(ground){s.y=feetY-1;s.hasY=true;}if(!s.hasY)return;
 const uint64_t region=ActorRegion(c);if(!region)return;const float reach=AbrReach(c,c.actor);if(!(reach>0.f))return;
 float pitch{},yaw{};RotRead(c.actor,&pitch,&yaw);const float speed=sqrtf(pos[3]*pos[3]+pos[5]*pos[5]);const float yr=yaw*0.017453292f;
 const float dirx=speed>0.01f?pos[3]/speed:-sinf(yr),dirz=speed>0.01f?pos[5]/speed:cosf(yr);
 const int32_t mx=(int32_t)floorf(pos[0]),mz=(int32_t)floorf(pos[2]);const int32_t above[3]={mx,s.y+3,mz};
 if(s.autoJump&&ground&&speed>0.05f&&BlockSolid(RegionBlock(c,region,above)))JumpRequest(c.actor);
 if(s.active)return;if(s.hasLast&&ActionMs(s.last)<(double)s.delay.load())return;
 {int slot{};if(!ActionFind(c,c.actor,[](uint64_t k){return BlockStack(k);},&slot))return;}
 const bool roof=s.roof.load();const int extend=std::max(0,s.extend.load());const size_t limit=(size_t)std::max(1,s.placements.load());
 std::vector<AbrPlace> chosen;bool roofChosen=false;auto taken=[&](const int32_t* p){for(auto& q:chosen)if(!memcmp(q.pos,p,12))return true;return false;};
 auto take=[&](const int32_t* p){if(chosen.size()>=limit||taken(p))return false;AbrPlace a{};if(!AbrFind(c,c.actor,p,reach,&a))return false;chosen.push_back(a);return true;};
 for(int k=0;k<=extend*2&&chosen.size()<limit;++k){const int32_t x=(int32_t)floorf(k*0.5f*dirx+pos[0]),z=(int32_t)floorf(k*0.5f*dirz+pos[2]);
  const int32_t f[3]={x,s.y,z};take(f);if(roof){const int32_t r[3]={x,s.y+3,z};if(take(r))roofChosen=true;}}
 if(roof&&!roofChosen&&chosen.size()<limit&&BlockReplaceable(RegionBlock(c,region,above))){   // nothing to click for the roof yet: raise a support beside the player
  static const int sides[4][2]={{1,0},{-1,0},{0,1},{0,-1}};int order[4]={0,1,2,3};
  auto dot=[&](int i){return sides[i][0]*dirx+sides[i][1]*dirz;};for(int i=0;i<4;++i)for(int j=i+1;j<4;++j)if(dot(order[j])<dot(order[i]))std::swap(order[i],order[j]);
  bool done=false;for(int i=0;i<4&&!done;++i){const int* d=sides[order[i]];if(dot(order[i])>0.5f)continue;
   for(int h=3;h>=0;--h){const int32_t p[3]={mx+d[0],s.y+h,mz+d[1]};if(!BlockReplaceable(RegionBlock(c,region,p)))break;if(take(p)){done=true;break;}}}}
 if(chosen.empty())return;s.active=true;s.last=ActionNs();s.hasLast=true;
 ActionSequence q;q.module=kZipLine;q.silent=s.ghost.load()?1:0;
 q.conditions.push_back([](uintptr_t,int64_t start){return ActionMs(start)<=1500.0;});
 for(auto& cell:chosen){q.steps.push_back(StepFindBlock(1));q.steps.push_back(StepScaffoldCheck(cell,reach));q.steps.push_back(StepAbrPlace(cell,reach,false));}
 q.steps.push_back(StepSwitchBack());q.done=[](int){ZipLine().active=false;};ActionSubmit(std::move(q));}
inline void ZipLineTick(){auto& s=ZipLine();if(s.fault)return;__try{ZipLineWork();}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.fault,1);s.active=false;if(actionLog)actionLog("Zip Line: fault caught, module stopped until restart");}}
}
