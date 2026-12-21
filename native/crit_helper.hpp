// Time a requested attack against current motion and per-target recovery.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace nickel::crit {
constexpr uint64_t motionAge=130;
constexpr float apexStep=.08f, minStep=.001f;
constexpr unsigned recoveryMs=550, maxExtraWaitMs=250;
// Vertical displacement between two actual movement updates, not the next tick's predicted velocity.
struct Motion {
    uint64_t at=0;
    float height=0,dy=0;
    bool valid=false,sprinting=false;
    uint64_t serial=0;
    float drop=0;
    unsigned fallingSamples=0,flatSamples=0,sprintDrops=0;
    void sample(float y,bool sprint,uint64_t now){
        if(!std::isfinite(y)){*this={};return;}
        ++serial;
        dy=y-height;
        valid=at&&now>=at&&now-at<=motionAge&&std::abs(dy)<2.f;
        // Count movement updates only. Render frames can repeat the same height many times.
        flatSamples=valid&&std::abs(dy)<=minStep?std::min(flatSamples+1,2u):0;
        sprintDrops=valid&&sprint&&dy < -minStep?std::min(sprintDrops+1,2u):0;
        if(valid&&dy < -minStep){
            drop=std::min(drop-dy,8.f);
            fallingSamples=std::min(fallingSamples+1,8u);
        }else{drop=0;fallingSamples=0;}
        at=now;height=y;sprinting=sprint;
    }
    bool recent(uint64_t now)const{return valid&&now>=at&&now-at<=motionAge;}
};
struct Frame {
    uint64_t now=0;
    Motion motion{};
    bool grounded=false,sprinting=false,descending=false;
    float fall=0;
    bool fallKnown=false;
    // Both the local actor and a recent movement update must agree on downward motion.
    bool criticalWindow()const{
        if(grounded||sprinting||motion.sprinting||!descending||!motion.recent(now)||
           now-motion.at>95||motion.dy>=-minStep)return false;
        if(fallKnown)return std::isfinite(fall)&&fall>minStep;
        return motion.fallingSamples>=2&&motion.drop>=.055f;
    }
};
// Grounded pauses and level transitions may deliver the local and network samples on different frames.
inline bool descending(float dy,float velocity,float fall){
    return std::isfinite(dy)&&(dy<-minStep||(std::abs(dy)<=minStep&&
        std::isfinite(velocity)&&velocity<-.01f&&std::isfinite(fall)&&fall>0.f));
}
enum class Step { JumpWait, Rising, Cooling, Sprint, Trapped, Critical, Normal, Expired };
enum class Space { Unknown, Open, Web, Ceiling };
// Only used to shorten the wait. The live range and visibility checks still
// decide whether the selected actor can be hit.
struct Contact {
    uint64_t stamp=0;
    float last=0,margin=0,away=0;
    void sample(float distance,float range,uint64_t now,float separationPerTick=0,float horizontal=-1){
        margin=range-distance;
        // Vertical movement changes actual reach, but is not a retreat.
        const float gap=horizontal>=0?horizontal:distance;
        if(!stamp||now<stamp||now-stamp>150){
            last=gap;stamp=now;
            away=std::isfinite(separationPerTick)?std::clamp(separationPerTick/50.f,0.f,.02f):0.f;
            return;
        }
        // Render frames between two movement samples carry the same position.
        if(now-stamp<25||(std::abs(gap-last)<.005f&&now-stamp<80))return;
        const float delta=std::clamp((gap-last)/float(now-stamp),0.f,.02f);
        away=delta>0&&away>0?(delta+away)*.5f:delta;
        last=gap;stamp=now;
    }
    bool atRisk(unsigned wait)const{
        return stamp&&(margin<=.09f||margin<=away*(wait+20.f));
    }
};

struct Policy {
    static constexpr unsigned tickMs=50,launchMs=65,firstDropMs=350,exchangeMs=1000;
    static constexpr unsigned defaultWaitMs=200,tightWaitMs=125;
    unsigned extraMs=defaultWaitMs;
    bool risk=false,jumpHeld=false,pauseSprint=false;
    // At most half a regular interval can pay for a bonus of one half hit.
    unsigned budget()const{return std::min(extraMs,maxExtraWaitMs);}
    // One voluntary takeoff can precede the very first recovery interval.
    // Short custom limits and a zero wait must still shorten this allowance.
    unsigned opener()const{return std::min(firstDropMs,budget()+std::min(budget(),3*tickMs));}
    static unsigned forecast(float vy,unsigned sampleAge=0){
        if(!std::isfinite(vy))return 300;
        if(vy<=0.f)return 0;
        // Multiple render frames can share a movement sample. Charge only
        // the time left in this tick instead of another full tick per frame.
        return 50u*unsigned(std::ceil(std::min(vy,.48f)/.08f))-std::min(sampleAge,49u);
    }
    unsigned horizon(float vy,bool launch=false)const{
        if(launch)return opener();
        return std::min(jumpHeld?opener():budget(),std::max(tickMs,forecast(vy)));
    }
};

// Interrupt sprint for the input just before a possible descending swing.
// The rise and the bulk of the previous hit's recovery remain at running speed.
inline bool sprintWindow(const Frame& f,float dy,float vy,uint64_t left){
    if(f.grounded||left>Policy::tickMs||vy>0.f||!std::isfinite(vy))return false;
    return f.descending||(vy<-.01f&&dy<=apexStep);
}

// Release once per attack and restore only while forward is still held.
struct SprintPause {
    enum class Input { Pass, Walk, Break, Resume };
    uint64_t at=0;
    uintptr_t owner=0;
    long world=0;
    unsigned epoch=0;
    bool restart=false,interrupted=false;
    bool active()const{return owner!=0;}
    Input update(uint64_t now,uintptr_t actor,long scene,unsigned revision,
                 bool pause,bool sprinting,bool forward){
        if(!actor||owner!=actor||scene!=world||revision!=epoch||now<at||now-at>125)
            *this={};
        if(!actor)return Input::Pass;
        if(!pause){
            const bool resume=restart&&forward&&!sprinting;
            *this={};
            return resume?Input::Resume:Input::Pass;
        }
        owner=actor;world=scene;epoch=revision;at=now;
        if(!forward)restart=false;
        if(forward&&sprinting&&!interrupted){
            interrupted=true;
            restart=true;
            return Input::Break;
        }
        return Input::Walk;
    }
};

inline const char* reason(Step step){
    switch(step){
    case Step::JumpWait:return "waiting for jump";
    case Step::Rising:return "waiting for descent";
    case Step::Cooling:return "waiting for recovery";
    case Step::Sprint:return "waiting for sprint";
    case Step::Trapped:return "limited space";
    case Step::Critical:return "descent";
    case Step::Normal:return "regular";
    default:return "expired";
    }
}
inline bool web(std::string_view s){
    if(s.substr(0,10)=="minecraft:")s.remove_prefix(10);
    return s=="web"||s=="cobweb";
}
enum class Cell { Unknown, Free, Solid, Web };
// Feet alone miss a web touching the shoulders. Do not infer a ceiling from an unloaded cell.
template<class Read> Space space(const float* lo,const float* hi,Read read){
    for(int i=0;i<3;i++)if(!std::isfinite(lo[i])||!std::isfinite(hi[i])||
        !(hi[i]>lo[i])||hi[i]-lo[i]>4||std::abs(lo[i])>32000000.f)return Space::Unknown;
    bool ceiling=false,unknown=false;
    for(int x=int(std::floor(lo[0]+.001f));x<=int(std::floor(hi[0]-.001f));++x)
        for(int z=int(std::floor(lo[2]+.001f));z<=int(std::floor(hi[2]-.001f));++z)
            for(int y=int(std::floor(lo[1]+.001f));y<=int(std::floor(hi[1]+.30f));++y){
                const auto block=read(x,y,z);
                if(block==Cell::Web&&y<hi[1]-.001f)return Space::Web;
                if(block==Cell::Solid&&y>=hi[1]-.001f)ceiling=true;
                if(block==Cell::Unknown)unknown=true;
            }
    return ceiling?Space::Ceiling:unknown?Space::Unknown:Space::Open;
}


// Keep the recovery margin on the original target when the player changes aim.
struct History {
    struct Entry {uint64_t id=0,attack=0,hurt=0,death=0;};
    std::array<Entry,16> entries{};
    size_t cursor=0;
    void note(uint64_t id,int event,uint64_t now){
        if(!id)return;
        for(auto& e:entries)if(e.id==id){
            if(event==2)e.hurt=now;
            else if(event==3)e.death=now;
            else e.attack=now;
            return;
        }
        // Unrelated actor events cannot evict recently attacked targets.
        if(!event)entries[cursor++%entries.size()]={id,now};
    }
    Entry read(uint64_t id)const{
        for(auto& e:entries)if(e.id==id)return e;
        return {};
    }
};
inline uint64_t remaining(uint64_t now,History::Entry e,int hurt){
    auto start=e.attack;
    if(hurt<0&&e.hurt>start&&e.hurt-start>200)start=e.hurt;
    const auto since=start&&now>=start?now-start:recoveryMs;
    const auto delay=since<recoveryMs?recoveryMs-since:0;
    return std::max<uint64_t>(delay,std::clamp(hurt,0,10)*Policy::tickMs);
}

struct Target {
    uint64_t id=0,item=0;
    uint32_t entity=0;
    int slot=-1;
    bool matches(const Target& other)const{
        return id&&id==other.id&&entity==other.entity&&slot==other.slot&&item==other.item;
    }
};
struct Window {
    uint64_t blockedAt=0,invalidSerial=0,readyAt=0,sprintAt=0;
    bool opening=true,airborne=false;
    float lastRise=0;
    const char* release="pending";
    Step ordinary(const char* why){release=why;return Step::Normal;}
    void previousHit(uint64_t attack,uint64_t created){
        if(attack&&(attack>=created||created-attack<Policy::exchangeMs))opening=false;
    }
    // A predicted velocity alone cannot authorize a critical hit.
    bool confirm(const Frame& f,float dy,float vy,Space zone)const{
        const auto& m=f.motion;
        if(f.grounded||f.sprinting||m.sprinting||m.serial<=invalidSerial||
           dy>minStep||vy>.01f||!std::isfinite(dy)||!std::isfinite(vy))return false;
        if(f.criticalWindow())return true;
        return zone==Space::Web&&m.recent(f.now)&&f.now-m.at<=95&&m.dy<0&&dy<=0&&vy<=0&&
               (dy<0||vy<0)&&f.fallKnown&&std::isfinite(f.fall)&&f.fall>0;
    }
    Step decide(const Frame& f,float dy,float vy,Space zone,uint64_t remainingMs,
                uint64_t created,unsigned lifetime,Policy policy={}){
        if(f.now<created||f.now-created>=lifetime)return Step::Expired;
        const auto& m=f.motion;
        const bool rising=dy>minStep||vy>.01f;
        const bool fresh=m.recent(f.now)&&f.now-m.at<=95;
        if(policy.pauseSprint&&(f.sprinting||m.sprinting)){
            if(!sprintAt)sprintAt=f.now;
            invalidSerial=m.serial;
        }else sprintAt=0;
        // The movement sample may arrive one frame before the local position
        // catches up. A new upward impulse still cancels any older descent.
        if(f.grounded||vy>.01f||(rising&&m.dy>=0))invalidSerial=m.serial;
        const bool tight=zone==Space::Web||zone==Space::Ceiling;
        if(!tight)blockedAt=0;
        else if(!blockedAt)blockedAt=f.now;
        if(remainingMs){opening=false;readyAt=0;return Step::Cooling;}
        if(!readyAt)readyAt=f.now;
        if(confirm(f,dy,vy,zone)){release="fall";return Step::Critical;}
        // Only time after recovery spends the budget. A new click never resets it.
        const auto used=f.now>=readyAt?f.now-readyAt:0;
        if(!policy.jumpHeld||zone!=Space::Open)opening=false;
        if(!f.grounded){
            // Only a real jump earns a longer opening window.
            if((!airborne&&std::max(dy,vy)<.15f)||(airborne&&vy>lastRise+apexStep))opening=false;
            airborne=true;
            lastRise=vy;
        }
        const auto budget=opening?policy.opener():policy.budget();
        const auto lifeLeft=lifetime-(f.now-created);
        if(policy.risk)return ordinary("range");
        if(lifeLeft<=20)return ordinary("lifetime");
        if(used>=budget)return ordinary("limit");
        if(tight){
            if(f.now>=blockedAt&&f.now-blockedAt>=Policy::tightWaitMs)return ordinary("tight");
            return Step::Trapped;
        }
        if(f.grounded&&!rising){
            if(opening&&!airborne&&used<Policy::launchMs&&lifeLeft>Policy::launchMs)
                return Step::JumpWait;
            return ordinary("ground");
        }
        if(used>=Policy::tickMs&&fresh&&!rising){
            if(m.flatSamples>=2&&std::abs(dy)<=minStep&&std::abs(vy)<=.01f)
                return ordinary("stationary");
            const bool settling=sprintAt&&f.now>=sprintAt&&f.now-sprintAt<Policy::launchMs;
            if(!settling&&f.descending&&(m.sprintDrops>=2||(f.sprinting&&m.fallingSamples>=2)))
                return ordinary("sprint");
        }
        if(!m.recent(f.now)&&used>=2*Policy::tickMs)return ordinary("stale");
        const auto available=std::min<uint64_t>(budget-used,lifeLeft);
        const unsigned age=fresh?unsigned(f.now-m.at):0;
        const auto tolerance=policy.jumpHeld&&vy<=apexStep?Policy::tickMs:15u;
        if(Policy::forecast(vy,age)>available+tolerance)return ordinary("rise");
        if(f.grounded)return Step::JumpWait;
        if(f.sprinting||m.sprinting)return Step::Sprint;
        return Step::Rising;
    }
};

// Leave a full recovery, the largest configured wait and one movement tick for sampling.
// Window::decide still enforces the selected shorter budget as soon as recovery ends.
constexpr unsigned clickLifetime=recoveryMs+maxExtraWaitMs+Policy::tickMs;
// Renew only the click lifetime. Recovery and the extra wait keep running.
struct Pending {
    Target target;
    uint64_t created=0,clicked=0,missing=0,spaceAt=0;
    Space space=Space::Unknown;
    Window window;
    Contact contact;
    bool current(uint64_t now)const{return target.id&&now>=clicked&&now-clicked<clickLifetime;}
    bool track(bool picked,uint64_t now){
        if(!picked&&!missing)missing=now;
        if(missing&&(now<missing||now-missing>=110))return false;
        if(picked)missing=0;
        return true;
    }
    void arm(Target key,uint64_t now){
        if(!current(now)||!target.matches(key)){
            *this={};target=key;created=now;
        }
        clicked=now;
    }
};
} // namespace nickel::crit
