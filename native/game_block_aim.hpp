// A visible nudge towards a nearby support face. All placement stays manual.
#pragma once
#include "game_aim_assist.hpp"
#include "block_aim_rules.hpp"

namespace game {
constexpr int kRotBlockAim=23;
struct BlockAimSettings {
    std::atomic<float> fov{4},strength{.45f},smooth{60};
    std::atomic<bool> useOnly{true},blocksOnly{true};
};
inline BlockAimSettings blockAim;
inline bool BlockAimAllowed(const Context& c){
    if(menuPause||!overlay::GameplayInputAllowed()||!CombatNoInterface()||
       (blockAim.useOnly&&!(overlay::AsyncKey(VK_RBUTTON)&0x8000))||
       (blockAim.blocksOnly&&!BlockStack(ActionHeld(c,c.actor))))return false;
    uint64_t hit{};int32_t kind{};
    return CrosshairHit(c,&hit,&kind)&&kind!=0&&kind!=1;
}
inline void BlockAimWork(){
    struct Last {
        uintptr_t actor=0;
        uint64_t stamp=0;
        float yaw=0,pitch=0;
        std::array<int,4> face{};
    };
    static thread_local Last last;
    Context c{};AimView view{};
    if(!Local(&c)||!BlockAimAllowed(c)||!ActionPosition(c.actor,view.eye)||!RotRead(c.actor,&view.pitch,&view.yaw)){
        if(last.actor)RotRelease(kRotBlockAim);
        last={};return;
    }
    const auto now=GetTickCount64();
    const bool fresh=last.actor==c.actor&&now-last.stamp<120;
    if(fresh&&now-last.stamp<15)return;
    const auto region=ActorRegion(c);
    const float reach=std::min(AbrReach(c,c.actor),6.f);
    if(!region||!(reach>.5f)||!std::isfinite(view.pitch)||!std::isfinite(view.yaw))return;
    for(float v:view.eye)if(!std::isfinite(v)||std::abs(v)>32000000)return;
    const float mx=fresh?placement::angleDelta(view.yaw,last.yaw):0,my=fresh?view.pitch-last.pitch:0;
    const float a=view.yaw*.017453293f,b=view.pitch*.017453293f;
    const float dir[3]={-std::sin(a)*std::cos(b),-std::sin(b),std::cos(a)*std::cos(b)};
    std::array<int,4> bestFace{};
    float best=1000,dx=0,dy=0;
    int32_t prior[3]{};bool havePrior=false;
    // Visit each empty cell along the view once. Only its exposed neighbour faces can attract the cursor.
    for(float t=.25f;t<=reach;t+=.2f){
        int32_t cell[3];
        for(int j=0;j<3;++j)cell[j]=int32_t(std::floor(view.eye[j]+dir[j]*t));
        if(havePrior&&std::equal(cell,cell+3,prior))continue;
        havePrior=true;std::copy(cell,cell+3,prior);
        if(!BlockReplaceable(RegionBlock(c,region,cell)))break;
        AbrPlace valid{};
        if(!AbrFind(c,c.actor,cell,reach,&valid))continue;
        for(int axis=0;axis<3;++axis)for(int side:{-1,1}){
            int32_t support[3]={cell[0],cell[1],cell[2]};support[axis]+=side;
            const float edge=cell[axis]+(side>0?1.f:0.f);
            if((edge-view.eye[axis])*side<=0||!BlockSolid(RegionBlock(c,region,support)))continue;
            float point[3]{},distance=0;
            const float along=std::clamp((cell[0]+.5f-view.eye[0])*dir[0]+(cell[1]+.5f-view.eye[1])*dir[1]+
                                         (cell[2]+.5f-view.eye[2])*dir[2],.1f,reach);
            for(int j=0;j<3;++j){
                point[j]=j==axis?edge-side*.002f:std::clamp(view.eye[j]+dir[j]*along,cell[j]+.055f,cell[j]+.945f);
                distance+=(point[j]-view.eye[j])*(point[j]-view.eye[j]);
            }
            if(distance>reach*reach)continue;
            float yaw,pitch;AimAngles(view,point,&yaw,&pitch);
            const float x=placement::angleDelta(yaw,view.yaw),y=pitch-view.pitch;
            const std::array<int,4> key{support[0],support[1],support[2],(axis+1)*side};
            const auto rank=placement::score(x,y,blockAim.fov,mx,my,fresh&&key==last.face);
            if(rank<0||rank>=best||!AimVisible(c,point))continue;
            best=rank;dx=x;dy=y;bestFace=key;
        }
    }
    const auto gain=placement::gain(blockAim.strength,blockAim.smooth,fresh?float(now-last.stamp):16.f);
    last={c.actor,now,view.yaw,view.pitch,bestFace};
    if(best==1000){RotRelease(kRotBlockAim);return;}
    RotRequest request;request.module=kRotBlockAim;request.relative=true;request.mode=0;request.priority=0;
    request.yaw=dx*gain;request.pitch=dy*gain;
    request.predicate=[owner=c.actor,now](uintptr_t){
        Context check{};
        return GetTickCount64()-now<75&&Local(&check)&&check.actor==owner&&BlockAimAllowed(check);
    };
    RotSubmit(std::move(request));
}
inline void BlockAimTick(){
    static volatile long fault=0;
    if(RotEnabled(kRotBlockAim))GuardVoid("Block Aim Assist",&fault,BlockAimWork);
}
}
