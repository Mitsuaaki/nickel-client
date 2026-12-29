// Local touch controls for the shared movement callback and the local hand animation.
#pragma once
#include "game_edition_faker.hpp"
#include "edition_touch_controls.hpp"

namespace game {
inline bool EditionControlsActive(){
    auto& s=EditionFaker();
    // The animation callback already comes from the game's attack path. The HUD's
    // 250 ms focus grace period after closing a screen must not let a miss through.
    return s.enabled && s.state==1 && s.touch && s.reported.load() &&
           !menuPause && !FreeCameraActive();
}

inline bool EditionEmptyPick(const Context& c){
    uint64_t hit{};
    int32_t kind=-1;
    return EditionControlsActive() && CrosshairHit(c,&hit,&kind) && kind==3;
}

inline bool EditionSkipSwing(uintptr_t actor,uint8_t source,uint8_t hand,uintptr_t caller){
    auto& s=EditionFaker();
    const bool nativeInput=edition71::AttackSite(caller-s.image);
    if(!nativeInput||source!=4||hand!=0)return false;
    const bool playing=EditionControlsActive();
    if(!playing)return false;
    Context c{};
    const bool local=Local(&c)&&actor==c.actor;
    uint64_t hit{};
    int32_t kind=-1;
    if(!local||!CrosshairHit(c,&hit,&kind)||
       !nickel::edition::airAttack(playing,local,nativeInput,source,hand,kind))return false;
    static std::atomic<bool> noted{false};
    if(s.log&&!noted.exchange(true))s.log("Edition Faker: skipped the first empty hand swing");
    return true;
}

// The game records a miss separately from starting the hand animation. Leave that input path intact.
using EditionSwingFn=bool(__fastcall*)(uintptr_t,uint8_t,uint8_t);
inline EditionSwingFn editionSwingOriginal=nullptr;
__declspec(noinline) inline bool __fastcall EditionSwingDetour(uintptr_t actor,uint8_t source,uint8_t hand){
    static volatile long stopped=0;
    const uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    if(GuardBool("Edition Faker: swing",&stopped,EditionSkipSwing,actor,source,hand,caller))return false;
    return editionSwingOriginal(actor,source,hand);
}

// The animation depends on an exact local vtable and three input callers. Refuse any other build.
inline int InstallEditionSwing(void(*log)(const char*)){
    auto& s=EditionFaker();
    if(s.swingState.load()!=0)return s.swingState.load();
    if(s.state!=1||!s.image)return 0;
    using namespace edition71;
    const auto checked=[&](const Probe& p){
        uint8_t bytes[32]{};
        return p.size<=sizeof(bytes)&&ReadBytes(s.image+p.rva,bytes,int(p.size))&&
               std::memcmp(bytes,p.bytes.data(),p.size)==0;
    };
    const auto refuse=[&](){
        s.swingState=-1;
        if(log)log("Edition Faker: hand animation unavailable, using native swings");
        return -1;
    };
    uintptr_t target{};
    if(!Read(s.image+kLocalPlayerTable+VT_ACTOR(0x368),&target) ||
       target!=s.image+kLocalSwing.rva || !checked(kLocalSwing))return refuse();
    for(const auto& site:kAttackSites)if(!checked(site))return refuse();
    auto* entry=reinterpret_cast<void*>(target);
    if(MH_CreateHook(entry,reinterpret_cast<void*>(EditionSwingDetour),
                     reinterpret_cast<void**>(&editionSwingOriginal))!=MH_OK)return refuse();
    if(MH_EnableHook(entry)!=MH_OK){
        MH_RemoveHook(entry);
        return refuse();
    }
    touchSkipEmptyClick.store(EditionEmptyPick,std::memory_order_release);
    s.swingState=1;
    if(log)log("Edition Faker: local touch hand ready");
    return 1;
}

// Track only the active player's binding. A stored pointer is an identity, never a write destination.
struct EditionShift {
    std::mutex guard;
    nickel::edition::TapCrouch latch{};
    uintptr_t owner=0;
    long world=0;
    unsigned connection=0;
    std::atomic<bool> pending{false};
};

// Bedrock rebuilds the effective crouch from the held word. Update that source before simulation,
// leaving the game's own press, release, posture and movement processing in charge.
inline void EditionCrouchUpdate(){
    using namespace nickel::edition;
    auto& s=EditionFaker();
    static EditionShift button{};
    const bool wanted=(s.localControls.load(std::memory_order_acquire)&kTapCrouch)!=0;
    if(!wanted&&!button.pending.load(std::memory_order_acquire))return;
    Context c{};
    const uintptr_t input=Local(&c)?Move3Input(c):0;
    const unsigned connection=s.logins.load(std::memory_order_relaxed);
    const bool canPlay=input&&s.playing&&EditionControlsActive();
    const bool down=(overlay::AsyncKey(VK_LSHIFT)&0x8000)!=0;
    std::lock_guard<std::mutex> lock(button.guard);
    if(button.owner!=input||button.world!=faultWorld||button.connection!=connection){
        button.latch={};button.owner=input;button.world=faultWorld;button.connection=connection;
    }
    const auto edit=button.latch.sample(wanted&&canPlay,down);
    button.pending.store(button.latch.armed||button.latch.owned,std::memory_order_release);
    if(!input||edit==CrouchChange::None)return;
    const uintptr_t word=input+0x10;
    uint32_t previous{};
    if(!Read(word,&previous)||TapCrouch::apply(previous,edit)==previous)return;
    auto* held=reinterpret_cast<volatile long*>(word);
    if(edit==CrouchChange::Hold){
        InterlockedOr(held,long(kSneakHeld));
        static std::atomic<bool> noted{false};
        if(!noted.exchange(true)&&s.log)s.log("Edition Faker: holding crouch after Shift release");
    }else{
        InterlockedAnd(held,~long(kSneakHeld));
    }
}

// The render thread advances the stick. The input and send callbacks share its sample.
struct EditionPad {
    uintptr_t actor=0;
    long world=0;
    unsigned connection=0;
    nickel::edition::StickTravel stick{};
};

inline void EditionControlsWork(unsigned options){
    using namespace nickel::edition;
    static EditionPad pad{};
    auto& s=EditionFaker();
    const bool smooth=(options&kSmoothStick)!=0;
    if(!smooth&&!pad.actor)return;
    Context c{};
    const auto reset=[&](){
        if(pad.actor)s.publishStick({});
        pad={};
    };
    if(!smooth||!s.playing||!EditionControlsActive()||!Local(&c)){reset();return;}
    const unsigned connection=s.logins.load(std::memory_order_relaxed);
    if(pad.actor!=c.actor||pad.world!=faultWorld||pad.connection!=connection){
        reset();
        pad.actor=c.actor;pad.world=faultWorld;pad.connection=connection;
    }
    const auto input=Move3Input(c);
    uint32_t held{};
    const Stick aim=input && Read(input+0x10,&held) ? keyboardStick(held) : Stick{};
    const auto now=GetTickCount64();
    const Stick previous=pad.stick.target;
    const auto value=pad.stick.update(aim,now);
    if(!aim.idle()||!previous.idle())s.publishStick({aim,value,now,pad.world});
}
inline void UpdateEditionControls(unsigned options){
    static volatile long stopped=0;
    if(FeatureStopped(&stopped))return;
    __try{EditionControlsWork(options);}
    __except(FeatureFault("Edition Faker: input sample",&stopped,GetExceptionInformation())){
        EditionFaker().localControls=0;
        FeatureFlush();
    }
}

// Scale effective movement only for the local keyboard. Keep controller input and automated paths intact.
inline void EditionLocalInput(uint64_t input,uint64_t state,uint64_t movement,bool controlled){
    using namespace nickel::edition;
    auto& s=EditionFaker();
    if(controlled||!(s.localControls.load(std::memory_order_acquire)&kSmoothStick)||
       !input||!movement||!state||!s.playing||!EditionControlsActive())return;
    const auto sample=s.stickSample();
    uint32_t held{};
    if(!Read(input+0x10,&held)||!sample.applies(keyboardStick(held),GetTickCount64(),faultWorld))return;
    Context c{};
    uint64_t own{};
    if(!Local(&c)||!Read(c.actor+F_ACTOR(0x240),&own)||own!=state||StickyHasInput(c))return;
    Stick source{},walk{};
    if(!Read(input+0x24,&source)||!Read(movement,&walk)||!source.valid()||!walk.valid())return;
    const Stick next=steer(source,sample.target,sample.value);
    const Stick scaled=steer(walk,sample.target,sample.value);
    if(!sameStick(next,source))std::memcpy(reinterpret_cast<void*>(input+0x24),&next,sizeof(next));
    if(!sameStick(scaled,walk))std::memcpy(reinterpret_cast<void*>(movement),&scaled,sizeof(scaled));
}
}
