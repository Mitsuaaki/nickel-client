// Auto Lava places one hotbar bucket on a supporting face.
// Trap First: before the bucket, a full block of the hotbar goes on each of the four sides of the target's feet cell,
// one per step, each followed by the same pause as the lava. A side that is not free, holds an entity, has no block to
// lean on or is out of reach stays open, and so do all of them without a block in the hotbar. When the target leaves
// its cell the sequence stops and the original slot comes back. The last look at the target comes before the bucket is
// selected: a stop after that would leave the bucket as the held item on the server when the block slot was the
// player's own, because the game announces a slot only when it changes.
#pragma once
#include "suggestion_rules.hpp"
#include "game_auto_web.hpp"

namespace game {
constexpr int kAutoLava=27;
struct LavaState {
    std::atomic<bool> enabled{false},reset{false},finished{false},playersOnly{true},trapFirst{false},active{false};
    std::atomic<int> delay{250},range{4};
    nickel::practice::Dwell target;
};
inline LavaState& Lava(){static LavaState state;return state;}

// Refuse occupied cells and positions inside the local player's box.
inline bool LavaCell(const Context& c,uintptr_t actor,const float* me,float* best,AbrPlace* cell) {
    if(!CombatTargetValid(c,actor,Lava().playersOnly))return false;
    uint64_t box{};float b[6]{};
    if(!Read(actor+F_ACTOR(0x248),&box)||!box||!Floats(box,b,6))return false;
    const float x=(b[0]+b[3])*.5f,z=(b[2]+b[5])*.5f;
    const float dx=x-me[0],dy=b[1]-me[1],dz=z-me[2],dist=dx*dx+dy*dy+dz*dz;
    if(!(dist<=*best))return false;
    int32_t pos[]={(int)std::floor(x),(int)std::floor(b[1]+.01f),(int)std::floor(z)};
    const auto block=AnchorBlock(c,pos);std::string name;
    if(!block||!XrayBlockName(block,&name)||name!="minecraft:air")return false;   // the game gives full names
    if(!AbrFind(c,c.actor,pos,AbrReach(c,c.actor),cell)||cell->face!=1)return false;
    *best=dist;
    return true;
}
// The target of a running sequence, looked up again before each placement.
inline bool LavaTarget(const ActionCtx& x,uint64_t id,AbrPlace* cell) {
    uintptr_t actor{};float me[3]{};
    const float range=(float)Lava().range.load();float maxDist=range*range;
    return ActorByRuntimeId(x.c->registry,id,&actor)&&actor&&ActionPosition(x.actor,me)
        &&LavaCell(*x.c,actor,me,&maxDist,cell);
}

// Trap First.
inline bool LavaCellHasEntity(const Context& c,const int32_t* pos) {
    bool found=false;
    HitboxEachActor(c,[&](uintptr_t actor){
        uint64_t box{};float b[6]{};
        if(found||!Read(actor+F_ACTOR(0x248),&box)||!box||!Floats(box,b,6))return;
        found=b[0]<pos[0]+1&&b[3]>pos[0]&&b[1]<pos[1]+1&&b[4]>pos[1]&&b[2]<pos[2]+1&&b[5]>pos[2];
    });
    return found;
}
// A stack with enough blocks for the sides still to come goes first: with ping its count drops only later.
// Never TNT: the lava would light it next to the player.
inline ActionStep StepLavaWall(uint64_t id,std::array<int32_t,3> feet,int dx,int dz,int left) {
    auto placed=std::make_shared<int64_t>(0);
    auto blocks=[](int n){return [n](uint64_t stack){uint8_t count{};return BlockStack(stack)&&!ActionNameIs(stack,"tnt")&&Read(stack+0x22,&count)&&count>=n;};};
    return [=](ActionCtx& x) {
        if(*placed)return ActionMs(*placed)>50.0?1:0;
        AbrPlace now{},wall{};int slot{};
        if(!LavaTarget(x,id,&now)||memcmp(now.pos,feet.data(),12))return 2;
        const int32_t side[]={feet[0]+dx,feet[1],feet[2]+dz};
        const float reach=AbrReach(*x.c,x.actor);
        if(!AbrFind(*x.c,x.actor,side,reach,&wall)||LavaCellHasEntity(*x.c,side)
           ||(!ActionFind(*x.c,x.actor,blocks(left),&slot)&&!ActionFind(*x.c,x.actor,blocks(1),&slot)))return 1;
        ActionSwitch(x,slot);
        ActionSwing(*x.c,x.actor,1);
        if(!AbrPlaceBlock(*x.c,x.actor,wall,reach))return 1;
        *placed=ActionNs();
        return 0;
    };
}

inline void LavaWork() {
    auto& s=Lava();
    if(s.reset.exchange(false)){ActionCancel(kAutoLava);s.target={};}
    if(!s.enabled||s.active||s.finished)return;
    Context c{};float me[3]{};
    if(!CombatNoInterface()||!Local(&c)||!StickyHasInput(c)
       ||!ActionPosition(c.actor,me)||!ActionHasItem(c,c.actor,"lava_bucket")){s.target={};return;}
    const float range=(float)s.range.load();
    float best=range*range;uint64_t id=0;std::array<int32_t,3> feet{};
    HitboxEachActor(c,[&](uintptr_t actor){
        AbrPlace cell{};uint64_t rid{};
        if(RuntimeId(actor,&rid)&&rid&&LavaCell(c,actor,me,&best,&cell)){
            id=rid;
            feet={cell.pos[0],cell.pos[1],cell.pos[2]};
        }
    });
    if(!s.target.Ready(id,GetTickCount64(),s.delay.load()))return;
    const bool trap=s.trapFirst;
    ActionSequence q;q.module=kAutoLava;
    q.conditions.push_back([trap](uintptr_t,int64_t start){
        return Lava().enabled && CombatNoInterface() && ActionMs(start)<(trap?1500:750);
    });
    if(trap){
        static const int sides[4][2]={{1,0},{-1,0},{0,1},{0,-1}};
        for(int i=0;i<4;++i)q.steps.push_back(StepLavaWall(id,feet,sides[i][0],sides[i][1],4-i));
        q.steps.push_back([id,feet](ActionCtx& x){AbrPlace now{};return LavaTarget(x,id,&now)&&!memcmp(now.pos,feet.data(),12)?1:2;});
    }
    q.steps.push_back(StepFindName("lava_bucket"));
    q.steps.push_back([id,trap,feet](ActionCtx& x){
        AbrPlace now{};
        if(!ActionNameIs(ActionHeld(*x.c,x.actor),"lava_bucket")||!LavaTarget(x,id,&now)
           ||(trap&&memcmp(now.pos,feet.data(),12)))return 2;
        ActionSwing(*x.c,x.actor,3);
        ActionUseOnBlock(*x.c,x.actor,now.nb,now.face);
        return 1;
    });
    q.steps.push_back(StepWait(50.0));
    q.steps.push_back(StepSwitchBack());
    // Only a placement ends the one-shot module; a failed or cancelled try waits Delay again on the same target.
    q.done=[](int r){auto& l=Lava();if(r==0)l.finished=true;else l.target={};l.active=false;};
    s.active=true;ActionSubmit(std::move(q));
}
inline void LavaTick(){
    static volatile long stopped=0;
    if(!FeatureStopped(&stopped))__try{LavaWork();}
    __except(FeatureFault("AutoLava",&stopped,GetExceptionInformation())){Lava().finished=true;FeatureFlush();}
}
}
