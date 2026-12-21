// Queue one click on the original target and release it on the action thread.
#pragma once
#include "crit_helper.hpp"
#include "game_aim_assist.hpp"
#include "game_criticals.hpp"
#include "game_reach.hpp"
#include "movement/glide_and_vehicles.hpp"
#include "movement/knockback_and_landing.hpp"

namespace game {
namespace crit=nickel::crit;

struct CritHelperState {
    std::atomic<bool> enabled{false},playersOnly{true},pause{false};
    std::atomic<unsigned> wait{crit::Policy::defaultWaitMs},epoch{0};
    std::atomic<crit::Step> phase{crit::Step::Expired};
    std::atomic<unsigned> remainingMs{0};
    std::atomic<uint64_t> showUntil{0};
    volatile long fault=0;
    std::mutex guard;
    long world=0;
    uintptr_t local=0;
    uint64_t revision=0;
    crit::Motion motion;
    crit::Pending pending;

    void clear(){
        pending={};pause=false;++revision;
    }
};
inline CritHelperState& CritHelper(){static auto* state=new CritHelperState;return *state;}

inline void ConfigureCritHelper(bool on,bool players,unsigned wait){
    auto& s=CritHelper();
    s.wait=wait;
    if(s.enabled==on&&s.playersOnly==players)return;
    std::lock_guard<std::mutex> lock(s.guard);
    s.enabled=false;++s.epoch;
    s.clear();s.motion={};s.showUntil=0;
    s.playersOnly=players;s.enabled=on;
}

// Observe only movement the game actually sends. Never generate a jump.
inline void CritMotion(uintptr_t packet){
    auto& s=CritHelper();
    if(!s.enabled||PacketIdOf(packet)!=0x90)return;
    float height{};uint64_t flags{};
    if(!Read(packet+0x3c,&height)||!Read(packet+0x88,&flags))return;
    std::lock_guard<std::mutex> lock(s.guard);
    if(s.world!=faultWorld){
        s.clear();s.world=faultWorld;s.local=0;s.motion={};
    }
    s.motion.sample(height,(flags&((1ull<<20)|(1ull<<25)))!=0,GetTickCount64());
}

inline bool CritSprint(uintptr_t input,uintptr_t state,uintptr_t intent,bool* interrupt){
    static thread_local crit::SprintPause sprint;
    auto& s=CritHelper();
    if(!s.enabled||FeatureStopped(&s.fault)){sprint={};return false;}
    if(!s.pause&&!sprint.active())return false;
    Context c{};uint64_t mine{};uint32_t keys{};
    if(!input||!intent||!state||!Local(&c)||!Read(c.actor+F_ACTOR(0x240),&mine)||mine!=state)return false;
    if(!CombatNoInterface()||FreeCameraActive()||!Read(input+0x10,&keys)){sprint={};return false;}
    const bool forward=(keys&(1u<<13))&&!(keys&((1u<<14)|1u));
    bool pause=false;
    const auto now=GetTickCount64();
    {
        std::lock_guard<std::mutex> lock(s.guard);
        pause=s.pause&&s.world==faultWorld&&s.local==c.actor&&s.pending.current(now);
    }
    const auto action=sprint.update(now,c.actor,faultWorld,s.epoch,pause&&!ActionOnGround(c.actor),
                                    ActorSprinting(c.actor),forward);
    using Input=crit::SprintPause::Input;
    if(action==Input::Pass)return false;
    if(action==Input::Resume){
        *reinterpret_cast<uint8_t*>(input+0x11)|=1;
        *reinterpret_cast<int32_t*>(intent)=7;
        return false;
    }
    *interrupt=action==Input::Break;
    *reinterpret_cast<uint8_t*>(input+1)&=0xfe;
    *reinterpret_cast<uint8_t*>(input+0x11)&=0xfe;
    *reinterpret_cast<uint8_t*>(input+0x60)&=0xfd;
    *reinterpret_cast<int32_t*>(intent)=0;
    return true;
}

inline bool CritTarget(const Context& c,uintptr_t actor,crit::Target& key){
    uintptr_t registry{};
    if(!actor||actor==c.actor||!ActorEntity(actor,&registry,&key.entity)||registry!=c.registry||
       !RuntimeId(actor,&key.id)||!key.id)return false;
    const auto slot=ActionSelected(c.actor);
    if(!slot||*slot<0||*slot>8)return false;
    key.slot=*slot;
    key.item=ActionItem(ActionHeld(c,c.actor));
    return true;
}

inline bool CritAllowed(const Context& c){
    if(!CombatNoInterface()||FreeCameraActive()||KillAura().enabled||!CriticalsAllowed(c,{})||
       MdInWaterOrLava(c)||MoveCGliding(c)||LocalFlying(c)||EffectLevel(c.registry,c.entity,0xf)>=0)return false;
    const auto region=ActorRegion(c);
    int32_t cell[3]{};std::string block;
    return region&&(!MdBlockName(MdFeetBlock(c,region,cell),&block)||!AjrLadderFamily(block));
}

inline bool CritArmWork(uintptr_t local,uintptr_t actor){
    auto& s=CritHelper();
    Context c{};crit::Target key{};
    if(!Local(&c)||c.actor!=local||!actor||actor==local||!CritAllowed(c)||
       !CombatTargetValid(c,actor,s.playersOnly))return false;
    // Capture the selected sword for this click. A later manual slot change still cancels it.
    ChooseAttackSword(local,actor);
    if(!CritTarget(c,actor,key))return false;
    std::lock_guard<std::mutex> lock(s.guard);
    if(!s.enabled)return false;
    if(s.world!=faultWorld||s.local!=local){
        if(s.world!=faultWorld||s.local)s.motion={};
        s.clear();s.world=faultWorld;s.local=local;
    }
    const auto now=GetTickCount64();
    if(!s.pending.current(now)||!s.pending.target.matches(key)||!s.pending.track(true,now))s.clear();
    s.pending.arm(key,now);
    return true;
}
inline bool CritArm(uintptr_t local,uintptr_t actor){
    auto& s=CritHelper();
    return s.enabled&&GuardBool("Crit Helper: click",&s.fault,CritArmWork,local,actor);
}

inline crit::Space CritSpace(const Context& c){
    const auto region=ActorRegion(c);
    float lo[3]{},hi[3]{};
    if(!region||!ActorBox(c.actor,lo,hi))return crit::Space::Unknown;
    return crit::space(lo,hi,[&](int x,int y,int z){
        const int32_t pos[3]{x,y,z};
        const auto block=RegionBlock(c,region,pos);
        if(!block)return crit::Cell::Unknown;
        std::string name;
        if(MdBlockName(block,&name)&&crit::web(name))return crit::Cell::Web;
        return BlockSolid(block)?crit::Cell::Solid:crit::Cell::Free;
    });
}

inline float CritRange(){
    auto& s=Reach();
    std::lock_guard<std::mutex> lock(s.guard);
    const auto& d=ReachData();
    return s.enabled&&d.enabled?d.reach:d.fallback;
}

// Copy under the lock, re-resolve through the live pick, then commit only
// if no other click, world transition or settings change replaced the request.
inline void CritUpdateWork(){
    auto& s=CritHelper();
    crit::Pending q;crit::Frame f{};
    uint64_t now{};
    uint64_t revision{};uintptr_t local{};
    {
        std::lock_guard<std::mutex> lock(s.guard);
        if(!s.pending.target.id)return;
        f.now=now=GetTickCount64();
        if(!s.pending.current(now)||s.world!=faultWorld){s.clear();return;}
        q=s.pending;f.motion=s.motion;revision=s.revision;local=s.local;
    }
    auto cancel=[&](){
        std::lock_guard<std::mutex> lock(s.guard);
        if(revision==s.revision)s.clear();
    };
    Context c{};
    if(!Local(&c)||c.actor!=local||!CritAllowed(c))return cancel();
    const auto actor=CrosshairActor(c);
    if(!actor){
        std::lock_guard<std::mutex> lock(s.guard);
        if(revision!=s.revision)return;
        s.pause=false;
        if(!s.pending.track(false,now))s.clear();
        return;
    }
    if(!q.track(true,now))return cancel();
    crit::Target live{};
    if(!CritTarget(c,actor,live)||!q.target.matches(live)||!CombatTargetValid(c,actor,s.playersOnly))return cancel();
    Player player{};float lo[3]{},hi[3]{},point[3]{};
    if(!ReadPlayer(&player)||!ActorBox(actor,lo,hi))return cancel();
    float horizontal=0,distance=0;
    for(int i=0;i<3;++i){
        if(!(lo[i]<hi[i]))return cancel();
        point[i]=std::clamp(player.position[i],lo[i],hi[i]);
        const float delta=point[i]-player.position[i];
        if(i!=1)horizontal+=delta*delta;
        distance+=delta*delta;
    }
    const float range=CritRange();
    if(!(range>0&&distance<=range*range))return cancel();
    const float flat=std::sqrt(horizontal);
    float speed=0,velocity[3]{};
    if(!q.contact.stamp&&flat>.01f&&AimVelocity(actor,velocity)){
        for(int i:{0,2})speed+=(velocity[i]-player.velocity[i])*(point[i]-player.position[i])/flat;
    }
    q.contact.sample(std::sqrt(distance),range,now,speed,flat);
    crit::History::Entry history;
    {auto& e=Shared();std::lock_guard<std::mutex> lock(e.guard);history=e.critHistory.read(live.id);}
    if(history.death&&history.death>=q.created)return cancel();
    uintptr_t element{};int32_t hurt=-1;
    if(Element(c.registry,live.entity,"MobHurtTimeComponent",4,&element)){
        int32_t value{};if(Read(element,&value))hurt=value;
    }
    const auto left=crit::remaining(now,history,hurt);
    f.grounded=player.onGround;f.sprinting=ActorSprinting(c.actor);
    const float dy=player.position[1]-player.previous[1],vy=player.velocity[1];
    if(!f.grounded)f.fallKnown=ActorFallDistance(c.actor,&f.fall);
    f.descending=crit::descending(dy,vy,f.fall);
    crit::Policy policy{s.wait.load()};
    policy.jumpHeld=(overlay::AsyncKey(VK_SPACE)&0x8000)!=0;
    policy.pauseSprint=crit::sprintWindow(f,dy,vy,left);
    q.window.previousHit(history.attack,q.created);
    policy.risk=q.contact.atRisk(policy.horizon(vy,policy.jumpHeld&&q.window.opening&&f.grounded));
    if(!q.spaceAt||now-q.spaceAt>=35){
        q.space=CritSpace(c);q.spaceAt=now;
    }
    const auto step=q.window.decide(f,dy,vy,q.space,left,q.clicked,crit::clickLifetime,policy);
    const bool send=step==crit::Step::Critical||step==crit::Step::Normal;
    if(send&&(!AimVisible(c,point)||HitSelectCancel(c.actor,actor)))return cancel();
    {
        std::lock_guard<std::mutex> lock(s.guard);
        if(revision!=s.revision||!s.enabled||s.world!=faultWorld)return;
        s.phase=step;s.remainingMs=unsigned(left);s.showUntil=now+180;
        if(!send){
            q.clicked=s.pending.clicked;
            s.pending=q;
            s.pause=policy.pauseSprint;
            return;
        }
        s.clear();
    }
    crit::Target finalTarget{};
    if(!CombatNoInterface()||CrosshairActor(c)!=actor||
       !CritTarget(c,actor,finalTarget)||!live.matches(finalTarget))return;
    ActionSwing(c,c.actor,4);
    if(AttackActor(c,actor)){
        if(auto redraw=combatAttack)redraw();
    }
}
inline void CritUpdate(){
    auto& s=CritHelper();
    if(s.enabled)GuardVoid("Crit Helper: update",&s.fault,CritUpdateWork);
}
} // namespace game
