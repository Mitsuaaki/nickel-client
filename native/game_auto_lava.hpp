// Auto Lava places one hotbar bucket on a supporting face.
#pragma once
#include "suggestion_rules.hpp"
#include "game_auto_web.hpp"

namespace game {
constexpr int kAutoLava=27;
struct LavaState {
    std::atomic<bool> enabled{false},reset{false},finished{false},playersOnly{true},active{false};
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

inline void LavaWork() {
    auto& s=Lava();
    if(s.reset.exchange(false)){ActionCancel(kAutoLava);s.target={};}
    if(!s.enabled||s.active||s.finished)return;
    Context c{};float me[3]{};
    if(!CombatNoInterface()||!Local(&c)||!StickyHasInput(c)
       ||!ActionPosition(c.actor,me)||!ActionHasItem(c,c.actor,"lava_bucket")){s.target={};return;}
    const float range=(float)s.range.load();
    float best=range*range;uint64_t id=0;
    HitboxEachActor(c,[&](uintptr_t actor){
        AbrPlace cell{};uint64_t rid{};
        if(RuntimeId(actor,&rid)&&rid&&LavaCell(c,actor,me,&best,&cell))id=rid;
    });
    if(!s.target.Ready(id,GetTickCount64(),s.delay.load()))return;
    ActionSequence q;q.module=kAutoLava;
    q.conditions.push_back([](uintptr_t,int64_t start){
        return Lava().enabled && CombatNoInterface() && ActionMs(start)<750;
    });
    q.steps.push_back(StepFindName("lava_bucket"));
    q.steps.push_back([id](ActionCtx& x){
        uintptr_t actor{};float me[3]{};AbrPlace now{};
        const float range=(float)Lava().range.load();float maxDist=range*range;
        if(!ActorByRuntimeId(x.c->registry,id,&actor)||!actor||!ActionPosition(x.actor,me)
           ||!ActionNameIs(ActionHeld(*x.c,x.actor),"lava_bucket")||!LavaCell(*x.c,actor,me,&maxDist,&now))return 2;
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
