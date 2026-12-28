// Override self-declared client platform claims before the game signs its normal login JWT.
#pragma once
#include "game_read.hpp"
#include "game_guest_name.hpp"
#include "edition_touch_controls.hpp"
#include "game_packet_hooks.hpp"
#include <MinHook.h>
#include <intrin.h>
#include <atomic>
#include <cstring>
#include <mutex>

namespace game {
struct EditionFakerShared {
    std::atomic<bool> enabled{false}, touch{true}, playing{false};
    std::atomic<unsigned> localControls{0};
    std::mutex sampleLock;
    nickel::edition::StickSample sample{};
    nickel::edition::StickSample stickSample(){
        std::lock_guard<std::mutex> guard(sampleLock);
        return sample;
    }
    void publishStick(const nickel::edition::StickSample& next){
        std::lock_guard<std::mutex> guard(sampleLock);
        sample=next;
    }
    std::atomic<int> swingState{0};
    std::atomic<nickel::edition::Interaction> interaction{nickel::edition::Interaction::Crosshair};
    using Platform = nickel::edition::Platform;
    std::atomic<const Platform*> selected{&nickel::edition::kDefaultPlatform}, reported{nullptr};
    std::atomic<int> state{0};
    std::atomic<unsigned> logins{0}, models{0}, inputs{0}, packets{0}, platforms{0}, editorIntents{0}, editorFlags{0};
    std::atomic<unsigned> guiScales{0}, maxViews{0}, uiProfiles{0};
    std::atomic<bool> sendReady{false}, persistLogged{false};
    void(*log)(const char*)=nullptr;
    uintptr_t image = 0;
};
inline EditionFakerShared& EditionFaker() { static auto* s = new EditionFakerShared; return *s; }
using EditionJsonInt = void*(__fastcall*)(void*,int);
using EditionJsonBool = void*(__fastcall*)(void*,uint8_t);
using EditionUiSerializer = void(*)(void*,void*,bool);
inline EditionUiSerializer editionUiOriginal=nullptr;
inline thread_local bool editionLoginSettings=false;
inline EditionJsonBool editionBoolOriginal = nullptr;
inline EditionJsonInt editionIntOriginal = nullptr;

__declspec(noinline) inline void* __fastcall EditionInteger(void* self,int value) {
    auto& s = EditionFaker();
    const uintptr_t caller = reinterpret_cast<uintptr_t>(_ReturnAddress()) - s.image;
    const bool enabled = s.enabled.load(std::memory_order_relaxed);
    if (caller <= UINT32_MAX) {
        const uint32_t at = static_cast<uint32_t>(caller);
        const auto* platform = s.selected.load(std::memory_order_relaxed);
        const int mapped = nickel::edition::ClaimInteger(at,value,enabled,s.touch.load(std::memory_order_relaxed),editionLoginSettings,*platform);
        if (enabled && at == edition71::kDeviceOsReturn) {
            s.reported = platform;
            ++s.logins;
        }
        const bool mobile = enabled && platform->mobile();
        if(mobile&&at==edition71::kPlatformTypeReturn&&!s.platforms.fetch_add(1)&&s.log)
            s.log("Edition Faker: mobile platform");
        if(mobile&&at==edition71::kEditorIntentReturn&&!s.editorIntents.fetch_add(1)&&s.log)
            s.log("Edition Faker: login ClientEditorConnectionIntent=0");
        if(mobile&&at==edition71::kGuiScaleReturn&&!s.guiScales.fetch_add(1)&&s.log)
            s.log("Edition Faker: login GuiScale=0");
        if(mobile&&editionLoginSettings&&at==edition71::kMaxViewDistanceReturn&&!s.maxViews.fetch_add(1)&&s.log)
            s.log("Edition Faker: login MaxViewDistance=22");
        if(mobile&&editionLoginSettings&&at==edition71::kUiProfileReturn&&!s.uiProfiles.fetch_add(1)&&s.log)
            s.log("Edition Faker: login UIProfile=1");
        if(mapped!=value&&(at==edition71::kDefaultInputReturn||at==edition71::kCurrentInputReturn)) ++s.inputs;
        value = mapped;
    }
    return editionIntOriginal(self,value);
}
__declspec(noinline) inline void* __fastcall EditionBoolean(void* self,uint8_t value){
    auto& s=EditionFaker();
    const uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress())-s.image;
    const bool enabled=s.enabled.load(std::memory_order_relaxed);
    if(caller<=UINT32_MAX){
        const auto at=static_cast<uint32_t>(caller);
        const auto* platform=s.selected.load(std::memory_order_relaxed);
        value=nickel::edition::ClaimBoolean(at,value,enabled,*platform);
        if(enabled&&platform->mobile()&&at==edition71::kEditorCapableReturn&&!s.editorFlags.fetch_add(1)&&s.log)
            s.log("Edition Faker: login ClientIsEditorCapable=false");
    }
    return editionBoolOriginal(self,value);
}
// Run after the shared string subscribers. This callback only owns DeviceModel.
inline const void* EditionModelInput(uintptr_t caller,const void* original){
    if(caller!=edition71::kDeviceModelReturn)return original;
    auto& s=EditionFaker();
    if(!s.enabled.load(std::memory_order_acquire)||s.state!=1)return original;
    const auto* platform=s.selected.load(std::memory_order_relaxed);
    const auto result=nickel::edition::ClaimModel(static_cast<uint32_t>(caller),original,true,*platform);
    if(result!=original)++s.models;
    return result;
}

// The shared serializer may change JSON claims only when called by the login builder.
inline void EditionSerializeUi(uintptr_t caller,void* self,void* json,bool includeUi){
    const bool previous=editionLoginSettings;
    editionLoginSettings=caller==edition71::kUiLoginReturn&&EditionFaker().enabled.load(std::memory_order_relaxed);
    __try{editionUiOriginal(self,json,includeUi);}
    __finally{editionLoginSettings=previous;}
}
__declspec(noinline) inline void EditionUi(void* self,void* json,bool includeUi){
    EditionSerializeUi(reinterpret_cast<uintptr_t>(_ReturnAddress())-EditionFaker().image,self,json,includeUi);
}

// Keep the new hook limited to the exact build and call instructions examined in the local executable.
inline bool EditionFakerImage(const uint8_t* image, uint32_t size) {
    uint16_t version[4]{};
    if (!image || !GameVersion((HMODULE)image,version) || version[0]!=1 || version[1]!=26 ||
        version[2]!=71 || version[3]!=1) return false;
    for (const auto& probe : edition71::kProbes)
        if (probe.rva > size || probe.size > size-probe.rva ||
            std::memcmp(image+probe.rva,probe.bytes.data(),probe.size)) return false;
    return true;
}

inline int InstallEditionFaker(void(*log)(const char*)) {
    auto& s = EditionFaker();
    if (s.state) return s.state;
    uintptr_t image{}; uint32_t size{};
    if (!Supported(&image,&size) || !EditionFakerImage((const uint8_t*)image,size)) {
        if(log) log("Edition Faker: this login builder is not verified; claims left unchanged");
        s.state=-1;return -1;
    }
    // The string constructor is verified and installed once by the shared owner.
    if(!InstallGuestName(image,size,log)||guestNameImage!=image){
        if(log)log("Edition Faker: shared model hook unavailable");
        s.state=-2;return -2;
    }
    s.image=image;
    s.log=log;
    void* integer=(void*)(image+edition71::kJsonIntRva);
    if (MH_CreateHook(integer,(void*)EditionInteger,(void**)&editionIntOriginal)!=MH_OK) {
        s.state=-2;return -2;
    }
    void* boolean=(void*)(image+edition71::kJsonBoolRva);
    if(MH_CreateHook(boolean,(void*)EditionBoolean,(void**)&editionBoolOriginal)!=MH_OK){
        MH_RemoveHook(integer);s.state=-2;
        if(log)log("Edition Faker: boolean claim hook unavailable; claims left unchanged");
        return -2;
    }
    void* ui=(void*)(image+edition71::kUiSerializerRva);
    if(MH_CreateHook(ui,(void*)EditionUi,(void**)&editionUiOriginal)!=MH_OK){
        MH_RemoveHook(integer);MH_RemoveHook(boolean);s.state=-2;
        if(log)log("Edition Faker: login settings hook unavailable; claims left unchanged");
        return -2;
    }
    // All trampolines must exist before any can run.
    if (MH_QueueEnableHook(integer)!=MH_OK || MH_QueueEnableHook(boolean)!=MH_OK || MH_QueueEnableHook(ui)!=MH_OK || MH_ApplyQueued()!=MH_OK) {
        MH_DisableHook(integer);MH_DisableHook(boolean);MH_DisableHook(ui);
        MH_RemoveHook(integer);MH_RemoveHook(boolean);MH_RemoveHook(ui);s.state=-2;
        if(log)log("Edition Faker: login hooks unavailable; claims left unchanged");
        return -2;
    }
    loginPlatformModelInput.store(EditionModelInput,std::memory_order_release);
    s.state=1;
    if(log)log("Edition Faker: platform selection ready");
    return 1;
}

// Translate the final controls after other movement subscribers have resolved the player's intent.
inline void EditionTouchMovement(uintptr_t packet,nickel::edition::Interaction interaction){
    using namespace edition71;
    int32_t play{},model{};
    uint64_t flags{};
    nickel::edition::Stick move{},raw{};
    if(!Read(packet+kAuthPlayOffset,&play)||play!=nickel::edition::kScreenPlay||
       !Read(packet+kAuthModelOffset,&model)||model<0||model>2||
       !Read(packet+kAuthMoveOffset,&move)||!move.valid()||
       !Read(packet+kAuthRawMoveOffset,&raw)||!Read(packet+kAuthFlagsOffset,&flags))return;
    auto& settings=EditionFaker();
    if((settings.localControls.load(std::memory_order_acquire)&nickel::edition::kSmoothStick) &&
       settings.playing && settings.stickSample().adjust(move,raw,GetTickCount64(),faultWorld)){
        std::memcpy(reinterpret_cast<void*>(packet+kAuthMoveOffset),&move,sizeof(move));
        std::memcpy(reinterpret_cast<void*>(packet+kAuthRawMoveOffset),&raw,sizeof(raw));
    }
    const auto stick=nickel::edition::TouchStick(move,raw);
    std::memcpy(reinterpret_cast<void*>(packet+kAuthAnalogOffset),&stick,sizeof(stick));
    if(flags&nickel::edition::kDigitalDirections)
        *reinterpret_cast<uint64_t*>(packet+kAuthFlagsOffset)=flags&~nickel::edition::kDigitalDirections;
    const int32_t desired=static_cast<int32_t>(interaction);
    if(model!=desired)*reinterpret_cast<int32_t*>(packet+kAuthModelOffset)=desired;
}

// Only outgoing control fields change. Leave the local pose, world motion and tick untouched.
inline void EditionInput(uintptr_t packet){
    auto& s=EditionFaker();
    if(!s.enabled||s.state!=1)return;
    // The mobile sneak flag follows the connected platform, independently of Touch Input.
    const auto* platform=s.reported.load(std::memory_order_relaxed);
    const bool touch=s.touch.load(std::memory_order_relaxed);
    if(!platform || (!platform->mobile() && !touch))return;
    uint64_t table{},getter{};
    if(!Read(packet,&table)||!table||!Read(table+8,&getter)||!getter)return;
    const int id=reinterpret_cast<int(*)(uintptr_t)>(getter)(packet);
    if(id!=0x90)return;
    if(platform->mobile()){
        *reinterpret_cast<uint64_t*>(packet+edition71::kAuthFlagsOffset)|=1ull<<nickel::edition::kPersistSneakBit;
        if(!s.persistLogged.load(std::memory_order_relaxed)&&s.log&&!s.persistLogged.exchange(true))
            s.log("Edition Faker: PlayerAuthInput PERSIST_SNEAK active");
    }
    if(!touch)return;
    int32_t original{};
    if(!Read(packet+edition71::kAuthInputOffset,&original))return;
    const int next=nickel::edition::PacketInput(id,original,true,true,true);
    // A previous subscriber or the game can already have selected Touch.
    EditionTouchMovement(packet,s.interaction.load(std::memory_order_relaxed));
    if(next==original)return;
    *reinterpret_cast<int32_t*>(packet+edition71::kAuthInputOffset)=next;
    if(!s.packets.fetch_add(1)&&s.log){
        char line[160]{};
        snprintf(line,sizeof(line),"Edition Faker: PlayerAuthInput input=%d->2 (Touch)",original);
        s.log(line);
    }
}
inline const char* EditionFakerStatus() {
    const auto& s=EditionFaker();
    if (!s.enabled) return "Off";
    if (s.state<0) return "Platform selection unavailable";
    const auto* selected=s.selected.load();
    if (s.state==0 || s.reported.load()!=selected) return "Reconnect to apply platform";
    if (s.touch && !s.sendReady) return "Touch input unavailable";
    return "Platform used on last connection";
}
}
