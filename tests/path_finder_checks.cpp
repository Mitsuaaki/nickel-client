// Path Finder search regressions, run on a synthetic world: every cell the search can query is pre-filled in the world
// cache (PfWorld::cells), so no game memory is read. Checks:
// - a goal inside a breakable block is reached by digging into it, and the break-aware estimate (PfGoalEntry) stays a
//   lower bound of the real entry cost;
// - a goal behind a long wall is found through the detour, never reported as proven unreachable;
// - a sealed goal is proven unreachable (every reachable cell expanded without touching the edge of the known world);
// - PfGoalProblem refuses goals in unbreakable blocks and in the air, and accepts a goal inside a breakable block;
// - walk first: the pass without breaking goes around a wall the full search digs through, and is refused when shut in;
// - sprint jump (PfHopRun) only on a straight level run of plain steps;
// - regenerating mines, blocked sight lines, retry limits and automatic pickup.
#include "movement/path_finder_and_pearl_chaser.hpp"
#include <cstdio>

namespace {
using namespace game;
constexpr int kHalf=40,kLow=-4,kHigh=12;   // the pre-filled box: x, z in [-kHalf, kHalf], y in [kLow, kHigh]
PfRec Air(){PfRec r;r.known=1;r.passable=1;r.replace=1;r.hard=-1.f;return r;}
PfRec Stone(float hard){PfRec r;r.known=1;r.solid=1;r.top=1.f;r.place=1;r.hard=hard;return r;}
struct TestWorld{
 PfWorld w;
 TestWorld(){w.chunkAt=0;w.ocx=w.ocz=0;w.radius=64;w.minY=-64;w.maxY=319;
  // flat world: unbreakable floor at y = -1 and below, air above
  for(int x=-kHalf;x<=kHalf;++x)for(int z=-kHalf;z<=kHalf;++z)for(int y=kLow;y<=kHigh;++y)Set({x,y,z},y<0?Stone(-1.f):Air());}
 void Set(const PfP& p,const PfRec& r){w.cells[PfKey(p)]=r;}
};
PfSearch Run(TestWorld& world,const PfGoal& goal,const PfP& start,bool brk,double ms=20000){
 PfSearch S;S.view.w=&world.w;S.view.o=PfOpt();S.view.o.brk=brk;S.view.o.place=false;S.view.o.parkour=false;S.goal=goal;S.goal.extra=PfGoalEntry(S.view,S.goal);
 S.start=start;S.grounded=true;S.greed=1.25;S.maxMs=ms;S.cap=0;world.w.edge=false;PfSearchBegin(S);
 while(S.status==0&&ActionMs(S.began)<S.maxMs)PfSearchStep(S,256);return S;}
PfGoal Block(const PfP& p){PfGoal g;g.kind=0;g.p=p;return g;}
bool Same(const PfP& a,const PfP& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
}

int main(){
 int failed=0;auto check=[&](bool ok,const char* name){std::printf("%s %s\n",ok?"ok  ":"FAIL",name);if(!ok)++failed;};

 {  // 1. dig-in goal: (6,0,0) and (6,1,0) are breakable stone (hardness 1.5), the player walks on the floor
  TestWorld world;world.Set({6,0,0},Stone(1.5f));world.Set({6,1,0},Stone(1.5f));
  PfView v;v.w=&world.w;v.o=PfOpt();v.o.brk=true;v.o.place=false;
  check(PfGoalProblem(v,{6,0,0}).empty(),"a goal inside a breakable block is accepted");
  PfSearch S=Run(world,Block({6,0,0}),{0,0,0},true);
  check(S.status==1&&Same(S.nodes[S.endNode].p,{6,0,0}),"a goal inside a block is reached by digging into it");
  const double entry=PfBreakCost(v,{6,0,0})+PfBreakCost(v,{6,1,0});
  check(S.goal.extra>0&&S.goal.extra<=entry+1e-9,"the break-aware estimate stays a lower bound of the entry cost");
  check(S.status==1&&S.nodes[S.endNode].g>=S.goal.extra,"the path into the goal pays at least the estimated entry");
  PfSearch none=Run(world,Block({6,0,0}),{0,0,0},false);
  check(none.status!=1,"without Allow Break the block goal is not reached");
  PfView off=v;off.o.brk=false;check(!PfGoalProblem(off,{6,0,0}).empty(),"without Allow Break the goal is refused with a reason");}

 {  // 2. long detour: an unbreakable wall at x = 3 from z = -30 to z = 30, the goal behind it; the way round is ~70 blocks
  TestWorld world;for(int z=-30;z<=30;++z)for(int y=0;y<=6;++y)world.Set({3,y,z},Stone(-1.f));
  PfSearch S=Run(world,Block({6,0,0}),{0,0,0},true);
  check(S.status==1&&Same(S.nodes[S.endNode].p,{6,0,0}),"a goal behind a long wall is reached through the detour");
  check(!PfProven(S,world.w,false),"a goal with a detour is never proven unreachable");
  PfSearch quick=Run(world,Block({6,0,0}),{0,0,0},true,0.01);   // a search that runs out of time proves nothing
  check(!PfProven(quick,world.w,false),"a timed-out search does not prove the goal unreachable");}

 {  // 3. sealed: the goal sits in a closed unbreakable room inside the player's closed area (all walls unbreakable)
  TestWorld world;
  for(int x=-kHalf;x<=kHalf;++x)for(int z=-kHalf;z<=kHalf;++z)for(int y=0;y<=kHigh;++y){
   const bool area=std::abs(x)<=10&&std::abs(z)<=10&&y<=4,shell=x>=4&&x<=8&&z>=-2&&z<=2,room=x>=5&&x<=7&&z>=-1&&z<=1&&y<=2;
   world.Set({x,y,z},(area&&!shell)||room?Air():Stone(-1.f));}
  PfSearch S=Run(world,Block({6,0,0}),{0,0,0},true);
  check(PfProven(S,world.w,false),"a sealed goal is proven unreachable");
  check(!PfProven(S,world.w,true),"a later segment's search proves nothing (it does not start at the player)");
  {PfSearch air=S;air.grounded=false;check(!PfProven(air,world.w,false),"a search from a cell in the air proves nothing");}
  {PfSearch placing=S;placing.cap=2;placing.view.o.place=true;check(!PfProven(placing,world.w,false),"a search limited by a placement budget proves nothing");}
  TestWorld open;   // the same room in the open world: the search reaches the edge of the known box, so nothing is proven
  for(int x=4;x<=8;++x)for(int z=-2;z<=2;++z)for(int y=0;y<=kHigh;++y){const bool room=x>=5&&x<=7&&z>=-1&&z<=1&&y<=2;open.Set({x,y,z},room?Air():Stone(-1.f));}
  PfSearch distant=Run(open,Block({6,0,0}),{0,0,0},true,3000);
  check(!PfProven(distant,open.w,false),"an unreachable goal in a world that goes on is not proven unreachable");}

 {  // 4. goal problems
  TestWorld world;world.Set({2,0,2},Stone(-1.f));PfView v;v.w=&world.w;v.o=PfOpt();v.o.brk=true;v.o.place=false;
  check(!PfGoalProblem(v,{2,0,2}).empty(),"a goal in an unbreakable block is refused");
  check(!PfGoalProblem(v,{2,5,2}).empty(),"a goal in the air is refused");
  check(PfGoalProblem(v,{2,0,3}).empty(),"a goal on the ground is accepted");}

 {  // 5. merging a finished search into the controller's path (PfFinishSearch): a complete path with no step left
    //    means "arrived", so a finished continuation search must never leave the path empty or unjoined but complete
  TestWorld world;
  auto finish=[&](PfController& k,bool cont){k.world=world.w;k.search=std::make_unique<PfSearch>(Run(world,Block({6,0,0}),{3,0,0},true));
   k.contSearch=cont;PfFinishSearch(k,PfSelf{},PfConfig{},false);};
  PfStep before;before.from={0,0,0};before.to={3,0,0};
  {PfController k;k.hasPath=true;k.path={before};k.contSearch=true;finish(k,true);
   check(k.path.size()>1&&k.path.front().from==PfP{0,0,0}&&k.path.back().to==PfP{6,0,0}&&k.pathComplete,
         "a next segment that starts where the path ends is appended and completes the path");}
  {PfController k;k.hasPath=true;k.path.clear();finish(k,true);   // the player already walked the partial path
   check(!(k.pathComplete&&k.path.empty()),"a next segment found after the player walked the partial path does not report arrival");
   check(!k.path.empty()&&k.path.front().from==PfP{3,0,0}&&k.path.back().to==PfP{6,0,0}&&k.pathComplete,
         "that segment becomes the path, from where the partial path ended to the goal");}
  {PfController k;k.hasPath=true;PfStep other;other.from={0,0,0};other.to={1,0,5};k.path={other};finish(k,true);
   check(!k.pathComplete,"a next segment that no longer joins the path does not complete it");
   check(k.path.size()==1&&k.path.front().to==PfP{1,0,5},"the current path is kept as it is");
   check(k.contPending,"the next segment is searched again");}
  {PfController k;k.hasPath=true;k.path={before};finish(k,false);   // a new search (not a continuation) replaces the path
   check(!k.path.empty()&&k.path.front().from==PfP{3,0,0}&&k.pathComplete,"a new search replaces the path");}}

 {  // 6. walk first: a wall across the way is walked around, and broken only when there is no way on foot
  TestWorld world;for(int z=-12;z<=12;++z)for(int y=0;y<=2;++y)world.Set({5,y,z},Stone(0.5f));
  PfOpt walk;walk.brk=true;walk.place=false;
  check(PfWalkOpt(walk)&&!walk.brk&&!walk.place,"the walk pass turns breaking and placing off");
  PfOpt none;none.brk=false;none.place=false;check(!PfWalkOpt(none),"with nothing to turn off there is no walk pass");
  PfSearch direct=Run(world,Block({10,0,0}),{0,0,0},true);int broken=0;if(direct.status==1){PfBuildPath(direct,direct.endNode);for(auto& st:direct.moves)broken+=st.nbrk;}
  check(direct.status==1&&broken>0,"the full search alone digs through the wall (cheaper than the detour)");
  PfSearch first=Run(world,Block({10,0,0}),{0,0,0},false);const bool kept=PfWalkAccept(first);broken=0;for(auto& st:first.moves)broken+=st.nbrk;
  check(kept&&broken==0&&!first.moves.empty()&&first.moves.back().to==PfP{10,0,0},"the walk pass goes around it without breaking anything");
  TestWorld longWall;for(int z=-kHalf;z<kHalf;++z)for(int y=0;y<=2;++y)longWall.Set({5,y,z},Stone(0.5f));   // the only gap is 40 blocks away
  PfSearch detour=Run(longWall,Block({6,0,0}),{0,0,0},false);
  check(detour.status==1&&!PfWalkAccept(detour),"a detour of more than 3 times the straight way plus 200 ticks is left to the full search");
  TestWorld box;for(int x=-2;x<=2;++x)for(int z=-2;z<=2;++z)for(int y=0;y<=3;++y)if(std::abs(x)==2||std::abs(z)==2||y==3)box.Set({x,y,z},Stone(0.5f));
  PfSearch shut=Run(box,Block({10,0,0}),{0,0,0},false);
  check(!PfWalkAccept(shut),"shut in, the walk pass is refused and the full search takes over");}

 {  // 7. sprint jump: only on a straight level run of plain steps with 6 blocks left, on the line and facing along it
  auto run=[](int steps,int turnAt){std::vector<PfStep> path;PfP at{0,0,0};for(int i=0;i<steps;++i){PfStep st;st.from=at;at=i>=turnAt?PfP{at.x,at.y,at.z+1}:PfP{at.x+1,at.y,at.z};st.to=at;path.push_back(st);}return path;};
  PfSelf s;s.pos[0]=0.5f;s.pos[1]=0.f;s.pos[2]=0.5f;const float east=PfYawFromTo(0.f,0.f,1.f,0.f);
  check(PfHopRun(run(8,99),s,east),"a straight run of 8 blocks is sprint jumped");
  check(!PfHopRun(run(4,99),s,east),"a run of 4 blocks is not");
  check(!PfHopRun(run(8,3),s,east),"a turn 3 blocks ahead is not jumped into");
  check(!PfHopRun(run(8,99),s,east+30.f),"not while facing 30 degrees off the run");
  {PfSelf off=s;off.pos[2]=1.f;check(!PfHopRun(run(8,99),off,east),"not half a block off its line");}
  {auto path=run(8,99);path[2].nbrk=1;check(!PfHopRun(path,s,east),"not into a step that breaks a block");}
  {auto path=run(8,99);path[0].to.y=1;check(!PfHopRun(path,s,east),"not on a step up");}
  {PfSelf air=s;air.pos[0]=1.5f;air.pos[1]=1.2f;const auto path=run(8,99);check(PfReachedStep(path[0],air),"a walk step is reached in the air at jump height");
   air.pos[1]=2.f;check(!PfReachedStep(path[0],air),"but not 2 blocks above it");}}

 {  // A protected mine replaces emerald ore directly with stone, then respawns it in the same cell.
  PfController k;PfConfig cfg;PfSelf s;PfProcOut o;k.proc=kPfMine;k.hasPath=true;k.path.emplace_back();
  PfMineMode(k,s,cfg,o);auto& m=k.mine;
  check(m.visible&&!o.brk&&!o.place&&!k.hasPath&&k.path.empty(),"Visible Only discards digging paths and walks without breaking or placing");
  const PfP ore{0,0,0},next{1,0,0};m.patterns={"emerald"};m.target=ore;m.fixed=m.started=m.anyGoal=true;
  m.targets={ore,next};k.exec.hasLook=true;
  auto live=[&](const std::string& id){return PfMineMatch(m.patterns,id)?PfMineBlock::Target:PfMineBlock::Other;};
  check(PfMineNext(m,live("minecraft:emerald_ore"),true,1)==PfMineAction::Break,"keep breaking the exposed emerald");
  const auto stone=live("minecraft:stone");
  check(PfMineNext(m,stone,true,1)==PfMineAction::Release,"do not continue a break into a stone replacement");
  PfMineFinish(k,s,s.cell,false,stone);
  check(!m.fixed&&!k.exec.hasLook&&!m.collecting&&m.mined==1&&m.skip.empty(),"direct replacement releases aim and avoids a pickup path into stone");
  check(m.targets.size()==1&&m.targets.front()==next,"the adjacent ore is available immediately");
  m.anyGoal=true;m.targets={ore,next};
  PfMinePrune(m,[&](const PfP& p){return p==ore?stone:live("minecraft:deepslate_emerald_ore");});
  check(!m.anyGoal&&m.targets.size()==1&&m.targets.front()==next,"a stale scan cannot retarget stone");
  m.targets={ore};PfMinePrune(m,[&](const PfP&){return live("minecraft:emerald_ore");});
  check(m.targets.size()==1&&PfMineNext(m,live("minecraft:emerald_ore"),false,1)==PfMineAction::Break,"respawn can be mined at the same coordinates");
  PfMineFinish(k,s,s.cell,false,stone);
  check(m.mined==1,"a replacement while still aiming does not count as a harvest");
  m.started=true;PfMineFinish(k,s,s.cell,false,PfMineInspect(m,0));
  check(m.mined==1&&!m.collecting,"a failed live read never counts as a harvest");
  cfg.visibleOnly=false;PfProcOut normal;PfMineMode(k,s,cfg,normal);
  check(!m.visible&&normal.brk&&normal.place,"disabling Visible Only restores normal mining");
  cfg.visibleOnly=true;k.proc=kPfChop;PfProcOut chop;PfMineMode(k,s,cfg,chop);
  check(!m.visible&&chop.brk,"Visible Only does not change Chop");}

 {  // The only face pointing towards the player is covered, then exposed.
  const float eye[3]={.5f,3.f,.5f};const PfP ore{0,0,0};
  check(PfMineFace(eye,ore,[](const float*,int face){return face!=1;})<0,"a block behind a cover is rejected even with an open side");
  check(PfMineFace(eye,ore,[](const float* to,int face){return face==1&&to[1]>.98f&&to[1]<1.f;})==1,"aim at the exposed top face");
  PfController k;PfSelf s;auto& m=k.mine;m.visible=true;m.target=ore;m.started=true;
  check(PfMineNext(m,PfMineBlock::Target,true,-1)==PfMineAction::Release,"stop if the line of sight is blocked mid-break");
  bool waited=true;for(int i=0;i<5;++i)waited&=PfMineNext(m,PfMineBlock::Target,false,1)==PfMineAction::Wait;
  check(waited&&PfMineNext(m,PfMineBlock::Target,false,1)==PfMineAction::Release,"a finished action waits for the server without starting again");
  PfMineFinish(k,s,s.cell,false,PfMineBlock::Target);
  check(m.mined==0&&m.skip[PfKey(ore)]>m.tick,"a rejected break is temporarily skipped without credit");
  m.workTicks=100;check(PfMineNext(m,PfMineBlock::Target,true,1)==PfMineAction::Release,"a protected block cannot hold the miner indefinitely");}

 {  // Stack merges and a new inventory slot both count. Moving an item between slots does not.
  PfMineInventory before,after;before.valid=after.valid=true;before.add(1,2);before.add(2,1);before.add(1,5);
  after.add(2,1);after.add(1,7);check(!after.gainedSince(before),"reordering and merging stacks is not a pickup");
  after.add(1,1);check(after.gainedSince(before),"one emerald added to an existing stack is detected");
  after=before;after.add(3,1);check(after.gainedSince(before),"a new item type is detected");
  const auto emerald=PfLoot::expected("minecraft:deepslate_emerald_ore");
  check(emerald.known()&&emerald.accepts("minecraft:emerald")&&emerald.accepts("deepslate_emerald_ore")&&!emerald.accepts("stone"),"emerald and Silk Touch are valid, stone is unrelated");
  const auto selected=PfLoot::selection("emerald");
  check(selected.partialProduct("emerald",63)&&!selected.partialProduct("emerald",64)&&
        !selected.partialProduct("stone",12),"inventory with a compatible partial stack still has room");
  check(!PfLoot::selection("*ore*").partialProduct("emerald",2),"ambiguous targets keep the conservative full check");
  check(PfJunkProtected({"minecraft:deepslate_emerald_ore"},"emerald")&&PfJunkProtected({"iron_ore"},"raw_iron"),"reward items cannot be discarded by the junk filter");
  check(!PfLoot::expected("custom:emerald_ore").known()&&PfLoot::expected("custom:block").accepts("coins"),"custom blocks retain the generic fallback");
  check(PfLoot::expected("iron_ore").accepts("raw_iron")&&PfLoot::expected("iron_ore").accepts("iron_ingot"),"raw and smelted rewards are recognised");
  check(after.increase(before,[](int i){return i==0;})==0,"an unrelated inventory gain is ignored");
  after.add(1,3);
  check(after.increase(before,[](int i){return i==0;})==3,"several expected items in a merged stack are counted");
  PfDropSnapshot nearby;nearby.stacks.emplace_back(100,4);
  check(!nearby.fresh(100,4)&&!nearby.fresh(100,3)&&nearby.fresh(100,5)&&nearby.fresh(101,1),"old drops are ignored until the pile grows");
  PfMineState m;m.pickupTicks=59;
  check(PfMinePickupAction(m,true,false)==PfMinePickup::Skip,"auto-inventory starts no pickup path");
  check(PfMinePickupAction(m,false,false)==PfMinePickup::Wait,"wait in place for a delayed drop");
  m.pickupTicks=55;check(PfMinePickupAction(m,false,false)==PfMinePickup::Skip,"no visible drop means no walk");
  m.visible=true;
  check(PfMinePickupAction(m,false,false)==PfMinePickup::Wait,"respawning mines allow a delayed reward without moving");
  m.pickupTicks=51;
  check(PfMinePickupAction(m,false,false)==PfMinePickup::Skip,"late rewards have a bounded wait");
  check(PfMinePickupAction(m,false,true)==PfMinePickup::Walk,"walk to an actual drop");
  check(PfMinePickupAction(m,true,true)==PfMinePickup::Skip&&PfMinePickupAction(m,false,false)==PfMinePickup::Skip,"stop walking on inventory gain or drop disappearance");}

 { // Wrapped rotations and turn anticipation must not cut across an interaction.
  PfSelf s;s.yaw=179.f;
  check(PfWithin(s,-179.f,0,3)&&!PfWithin(s,-155.f,0,3),"aim crosses the 180 degree boundary by the short arc");
  PfStep a,b;a.to={0,0,1};b.from=a.to;b.to={1,0,1};bool slow=false;
  const float yaw=PfCornerYaw(a,b,.55f,0,&slow);
  check(slow&&yaw<0&&yaw>-45,"a sharp turn slows down and turns the camera before the corner");
  slow=false;b.hasDoor=true;
  check(PfCornerYaw(a,b,.55f,0,&slow)==0&&!slow,"do not smooth across a door");
  PfExec e;e.doorOn=true;e.doorPos=b.to;e.doorTries=3;e.doorCooldown=1;
  check(!PfDoorBlocked(e,b.to),"wait for the final door update");
  e.doorCooldown=0;
  check(PfDoorBlocked(e,b.to)&&!PfDoorBlocked(e,a.to),"stop after three unanswered door uses, scoped to one door");
  PfController k;k.tick=20;PfStuckAdd(k,b.to,true);
  check(k.stuck.size()==1&&k.stuck.front().blockedUntil==60,"a refused interaction gets a temporary exclusion");
  TestWorld world;PfSearch route;route.view.w=&world.w;route.view.o.parkour=false;
  route.goal=Block({4,0,0});route.start={0,0,0};route.blocked.insert(PfKey({1,0,0}));PfSearchBegin(route);
  for(int step=0;step<64&&route.status==0;++step)PfSearchStep(route,128);
  check(route.status==1&&PfBuildPath(route,route.endNode)&&std::none_of(route.moves.begin(),route.moves.end(),
        [](const PfStep& move){return move.to==PfP{1,0,0};}),"the new path avoids the rejected step");
  route.status=2;route.grounded=true;
  check(!PfProven(route,world.w,false),"a temporary exclusion never proves a goal impossible");
  const auto air=Air(),stone=Stone(1.f);auto lava=air;lava.cls=2;
  check(PfWalkOpen(air,air,stone)&&!PfWalkOpen(stone,air,stone)&&!PfWalkOpen(air,stone,stone)&&
        !PfWalkOpen(air,air,air)&&!PfWalkOpen(lava,air,stone),"fresh walking checks catch a new obstacle, lost floor and lava");
  PfMove m;m.pos=a.to;
  check(PfStepMatches(a,m),"unchanged walk is valid");
  m.res.nbreaks=1;
  check(!PfStepMatches(a,m),"a new break is a route change even when destination and move type match");
  m.res={};m.res.support=true;
  check(!PfStepMatches(a,m),"a missing support block invalidates the plan");}

 { // A mining area accepts either order, negative coordinates and both boundary cells.
  PfMineArea area;
  check(PfParseArea({".path","area","15","70","-1","-2","64","-17"},area)&&
        area.contains({-2,64,-17})&&area.contains({15,70,-1})&&!area.contains({15,71,-1})&&!area.contains({16,70,-1}),
        "inclusive area works across negative chunk boundaries");
  check(!PfParseArea({".path","area","5x","1","2","3","4","5"},area)&&
        !PfParseArea({".path","area","99999999999","1","2","3","4","5"},area)&&
        !PfParseArea({".path","area","1"},area)&&area.lo==PfP{-2,64,-17},"invalid input leaves the previous area intact");
  PfController k;auto& m=k.mine;k.area=area;k.proc=kPfMine;PfMineChunks(m,{0,65,-1},area);
  check(m.chunks.size()==4&&m.chunks.back()==PfP{0,0,-1},"scan only intersecting chunks, starting with the player's chunk");
  PfSelf s;PfProcOut o;PfConfig cfg;cfg.visibleOnly=false;PfMineMode(k,s,cfg,o);
  check(!o.brk&&!o.place,"area mining never digs a path outside the selection");
  for(int i=0;i<100;++i)m.candidates.push_back({i,65,0});
  m.skip[PfKey({96,65,0})]=100;
  auto visible=[](const PfP& t){return t.x>=96;};
  PfMineBatch(m,visible);
  check(m.targets.empty()&&m.cursor==96,"a covered batch leaves a continuation");
  PfMineBatch(m,visible);
  check(m.targets.size()==3&&m.targets.front().x==97,"a later visible ore is found without retrying skipped ore");
  m.candidates={{200,65,0}};m.cursor=0;m.chunks.push_back({1,0,0});
  PfMineBatch(m,[](const PfP&){return false;},true);
  check(m.targets.size()==3,"an empty first batch keeps the route while the pass is still reading");
  m.chunks.clear();m.candidates={{200,65,0}};m.cursor=0;
  PfMineBatch(m,[](const PfP&){return true;});
  check(m.targets.size()==4&&m.targets.front().x==97,"a later batch adds to the targets instead of replacing them");
  m.candidates={{5,65,0}};m.cursor=0;
  PfMineBatch(m,[](const PfP&){return true;},true);
  check(m.targets.size()==1&&m.targets.front().x==5,"a new pass replaces the targets");
  m.candidates={{0,0,10},{0,0,-2},{0,0,2}};m.cursor=0;
  s.eye[0]=s.eye[1]=s.eye[2]=.5f;PfRankBatch(m,s,cfg,4.5f);
  check(m.candidates.front()==PfP{0,0,2}&&m.candidates.back().z==10,"reachable ore ahead beats a U-turn and a long walk");
  check(PfMineScore(3,4,0,45,false,true)<PfMineScore(2,4,0,45,false,false),"smart mining accounts for blocked faces");
  m.fixed=true;m.mined=6;k.hasPath=true;k.path.emplace_back();k.search=std::make_unique<PfSearch>();
  PfDropPlan(k,s);
  check(!m.fixed&&m.mined==6&&k.proc==kPfMine&&k.area.enabled&&!k.hasPath&&!k.search&&m.targets.empty(),
        "interruption drops stale interactions but preserves progress and area");}

 { PfMineState m;PfP p{4,70,2};for(int i=0;i<30;++i)PfRememberOre(m,{i,70,2});
  PfRememberOre(m,p);PfRememberOre(m,p);
  check(m.recent.size()==24&&std::count(m.recent.begin(),m.recent.end(),p)==1,"respawn memory is bounded and unique");
  PfMineArea area{p,p,true};m.skip[PfKey(p)]=10;
  PfCheckRespawns(m,area,[](const PfP&){return true;});
  check(m.targets.empty(),"the area and temporary cooldown also apply to remembered ore");
  m.tick=10;PfCheckRespawns(m,area,[](const PfP&){return false;});
  check(m.targets.empty(),"remembering a location never authorizes a break");
  PfCheckRespawns(m,area,[](const PfP&){return true;});
  check(m.targets.size()==1&&m.targets.front()==p,"live respawn becomes eligible without rescanning all chunks");}

 { // Follow leads a steady walk but must not extrapolate teleports or direction reversals.
  PfFollowMotion f;const PfP p{10,64,5};
  check(f.sample(p,10,5,0)==p,"first sighting does not guess the player's direction");
  f.sample(p,10.3f,5,1);
  check(f.sample(p,10.6f,5,2).x>10,"steady ground motion gets a short lead");
  check(f.sample(p,10.3f,5,3)==p&&f.sample({40,64,5},40,5,4)==PfP{40,64,5},"turnaround and teleport discard the lead");
  check(PfBuildScore(4,true,true,false)<PfBuildScore(1,false,true,true)&&
        PfBuildScore(3,true,true,true)<PfBuildScore(2,true,true,false)&&
        PfBuildScore(5,false,true,false)<PfBuildScore(3,false,false,true),
        "build prioritizes reach, support and reusing a nearby material");}

 { // Active wall time and the HUD share a snapshot, including the actual mine goal.
  PfSessionTime time;constexpr int64_t sec=1000000000;
  time.update(sec,false);time.update(6*sec,true);time.update(66*sec,true);time.update(76*sec,false);time.update(81*sec,false);
  check(time.stats(2)=="0:10  |  720/h","manual pause time is excluded from mining rate");
  PfController k;PfConfig cfg;k.proc=kPfMine;k.mine.time=time;k.mine.mined=2;
  k.hasGoal=true;k.goal.kind=4;k.goal.list={{12,64,0},{3,64,4}};PfP cell{0,64,0},p;
  check(PfDisplayGoal(k,cell,p)&&p==PfP{3,64,4},"the HUD targets a real ore instead of the world origin");
  PfNote(k,"Target blocked");auto lines=PfHudLines(k,cell,cfg);
  check(lines.size()==3&&lines.front().find("5 m")!=std::string::npos&&lines.back()=="Target blocked","HUD includes distance, statistics and recovery reason");
  k.tick+=61;cfg.mineStats=false;
  check(PfHudLines(k,cell,cfg).size()==1,"recovery notice expires and statistics can be hidden");
  cfg.pathHud=false;check(PfHudLines(k,cell,cfg).empty(),"the HUD can be disabled");}

 std::printf("%s\n",failed?"path finder checks FAILED":"path finder checks passed");return failed?1:0;}
