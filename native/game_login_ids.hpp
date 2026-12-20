// Publish real client ID inputs to the game's existing JSON constructors before native signing.
#pragma once
#include "game_guest_join.hpp"
#include "login_id_rules.hpp"
#include "generated_login_ids_1_26_71_1.hpp"
#include <bcrypt.h>
#include <memory>
#include <mutex>

namespace game {
struct LoginIdsShared {
    std::shared_ptr<const nickel::login_ids::Profile> profile;
    std::mutex profileMutex;
    std::atomic<int> state{0};
    std::atomic<unsigned> applied{0},logins{0};
    std::atomic<unsigned long long> connections{0};
    bool requested=false;
    unsigned fields=0;
    uintptr_t image=0;
    std::atomic<void(*)(const char*)> log{nullptr};
};
inline LoginIdsShared& LoginIds(){static auto* s=new LoginIdsShared;return *s;}
using LoginIdInt64Fn=void*(__fastcall*)(void*,int64_t);
inline LoginIdInt64Fn loginIdInt64Original=nullptr;
inline thread_local std::shared_ptr<const nickel::login_ids::Profile> loginIdPinned;

// Pin the immutable string through the native constructor, including concurrent menu changes.
inline const void* LoginIdString(uintptr_t caller,const void* original,bool permittedGuest){
    using namespace nickel::login_ids;
    if(caller!=kDeviceReturn&&caller!=kSelfSignedReturn&&caller!=kUuidReturn&&caller!=kModelReturn)
        return original;
    auto& s=LoginIds();
    auto profile=std::atomic_load_explicit(&s.profile,std::memory_order_acquire);
    if(!profile)return original;
    const auto* text=profile->String(caller,permittedGuest);
    if(!text)return original;
    loginIdPinned=std::move(profile);
    const unsigned field=caller==kDeviceReturn?kDevice:caller==kSelfSignedReturn?kSelfSigned:caller==kUuidReturn?kUuid:kModel;
    if(!(s.applied.fetch_or(field)&field)){
        if(auto log=s.log.load(std::memory_order_acquire))
            log(field==kDevice?"Spoofer: DeviceId input replaced before native signing":
                field==kSelfSigned?"Spoofer: SelfSignedId input replaced before native signing":
                field==kUuid?"Spoofer: guest UUID input replaced before native signing":
                "Spoofer: DeviceModel input replaced before native signing");
    }
    return text;
}
inline const void* LoginIdStringWork(uintptr_t caller,const void* original){
    using namespace nickel::login_ids;
    bool permitted=false;
    if(caller==kUuidReturn){
        if(!std::atomic_load_explicit(&LoginIds().profile,std::memory_order_acquire))return original;
        uintptr_t client{};uint64_t epoch{};
        if(!GuestNameScope(&client,&epoch))return original;
        void* frames[12]{};const auto count=RtlCaptureStackBackTrace(0,12,frames,nullptr);
        for(USHORT i=0;i<count;++i)
            if(reinterpret_cast<uintptr_t>(frames[i])==guestIdentityImage+kGuestClientClaimsReturn)permitted=true;
        uintptr_t afterClient{};uint64_t afterEpoch{};
        if(!permitted||!GuestNameScope(&afterClient,&afterEpoch)||client!=afterClient||epoch!=afterEpoch)return original;
    }
    return LoginIdString(caller,original,permitted);
}
inline void LoginIdsFault(){
    auto& s=LoginIds();
    std::lock_guard<std::mutex> lock(s.profileMutex);
    std::atomic_store_explicit(&s.profile,std::shared_ptr<const nickel::login_ids::Profile>{},std::memory_order_release);
    s.state=-3;
    if(auto log=s.log.load(std::memory_order_acquire))log("Spoofer: ID inputs stopped after a fault");
}
inline std::shared_ptr<const nickel::login_ids::Profile> GenerateLoginIds(unsigned fields){
    nickel::login_ids::Entropy entropy{};
    if(BCryptGenRandom(nullptr,entropy.data(),static_cast<ULONG>(entropy.size()),BCRYPT_USE_SYSTEM_PREFERRED_RNG)!=0)
        return {};
    return std::make_shared<const nickel::login_ids::Profile>(nickel::login_ids::Profile::From(entropy,fields));
}
// Rotate at setup, before guest UUID signing and the later client-data JSON can observe the profile.
inline void LoginIdsConnectWork(uintptr_t client){
    if(!client)return;
    auto& s=LoginIds();
    std::lock_guard<std::mutex> lock(s.profileMutex);
    const auto previous=std::atomic_load_explicit(&s.profile,std::memory_order_acquire);
    if(s.state!=1||!previous)return;
    auto next=GenerateLoginIds(previous->fields);
    s.applied=0;s.logins=0;
    std::atomic_store_explicit(&s.profile,std::move(next),std::memory_order_release);
    if(!std::atomic_load_explicit(&s.profile,std::memory_order_acquire)){
        if(auto log=s.log.load(std::memory_order_acquire))log("Spoofer: OS random generation failed; native IDs retained for this connection");
        return;
    }
    const auto number=s.connections.fetch_add(1)+1;
    if(auto log=s.log.load(std::memory_order_acquire)){
        char line[128]{};
        std::snprintf(line,sizeof(line),"Spoofer: connection #%llu generated a fresh ID profile",number);
        log(line);
    }
}
inline void LoginIdsConnect(uintptr_t client){
    __try{LoginIdsConnectWork(client);}
    __except(EXCEPTION_EXECUTE_HANDLER){LoginIdsFault();}
}
inline const void* LoginIdStringGuarded(uintptr_t caller,const void* original){
    __try{return LoginIdStringWork(caller,original);}
    __except(EXCEPTION_EXECUTE_HANDLER){LoginIdsFault();return original;}
}
inline int64_t LoginIdInteger(uintptr_t caller,int64_t original){
    using namespace nickel::login_ids;
    if(caller!=kClientRandomReturn)return original;
    auto& s=LoginIds();
    const auto profile=std::atomic_load_explicit(&s.profile,std::memory_order_acquire);
    if(!profile)return original;
    ++s.logins;
    if(!(profile->fields&kClientRandom))return original;
    if(!(s.applied.fetch_or(kClientRandom)&kClientRandom))
        if(auto log=s.log.load(std::memory_order_acquire))log("Spoofer: ClientRandomId input replaced before native signing");
    return profile->clientRandom;
}
inline int64_t LoginIdIntegerGuarded(uintptr_t caller,int64_t original){
    __try{return LoginIdInteger(caller,original);}
    __except(EXCEPTION_EXECUTE_HANDLER){LoginIdsFault();return original;}
}
__declspec(noinline) inline void* __fastcall LoginIdInt64(void* self,int64_t original){
    const uintptr_t caller=reinterpret_cast<uintptr_t>(_ReturnAddress())-LoginIds().image;
    return loginIdInt64Original(self,LoginIdIntegerGuarded(caller,original));
}
// Reuse the owner's validated installation; its entry points now contain MinHook jumps.
inline bool LoginIdsSharedReady(uintptr_t image,uint32_t size,void(*log)(const char*)){
    return InstallGuestName(image,size,log)&&guestNameImage==image;
}
inline bool InstallLoginIds(void(*log)(const char*)){
    auto& s=LoginIds();
    if(s.state)return s.state==1;
    uintptr_t image{};uint32_t size{};
    uint16_t version[4]{};
    if(!Supported(&image,&size)||!GameVersion(reinterpret_cast<HMODULE>(image),version)||
       !nickel::guest::Version(version)){
        s.state=-1;if(log)log("Spoofer: unverified login builder; IDs unchanged");return false;
    }
    for(const auto& p:login_ids71::kProbes)
        if(p.rva>size||p.size>size-p.rva||std::memcmp(reinterpret_cast<const void*>(image+p.rva),p.bytes.data(),p.size)){
            s.state=-1;if(log)log("Spoofer: unverified ID call site; IDs unchanged");return false;
        }
    if(!InstallGuestSetup(image,size,log)){
        s.state=-1;if(log)log("Spoofer: connection setup hook unavailable; IDs unchanged");return false;
    }
    if(!LoginIdsSharedReady(image,size,log)){
        s.state=-1;if(log)log("Spoofer: shared string hook unavailable; IDs unchanged");return false;
    }
    s.image=image;s.log=log;
    void* at=reinterpret_cast<void*>(image+nickel::login_ids::kJsonInt64);
    if(MH_CreateHook(at,reinterpret_cast<void*>(LoginIdInt64),reinterpret_cast<void**>(&loginIdInt64Original))!=MH_OK){s.state=-2;return false;}
    if(MH_EnableHook(at)!=MH_OK){MH_RemoveHook(at);loginIdInt64Original=nullptr;s.state=-2;return false;}
    guestStringIdInput.store(LoginIdStringGuarded,std::memory_order_release);
    connectionBeginCallback.store(LoginIdsConnect,std::memory_order_release);
    s.state=1;
    if(log)log("Spoofer: real client ID inputs ready; reconnect to apply");
    return true;
}
inline void ConfigureLoginIds(bool on,unsigned fields,void(*log)(const char*)){
    auto& s=LoginIds();s.log=log;
    if(s.requested==on&&s.fields==fields)return;
    s.requested=on;s.fields=fields;
    const bool ready=on&&fields&&InstallLoginIds(log);
    std::lock_guard<std::mutex> lock(s.profileMutex);
    s.applied=0;s.logins=0;
    std::shared_ptr<const nickel::login_ids::Profile> next;
    if(ready){
        next=GenerateLoginIds(fields);
        if(!next&&log)log("Spoofer: OS random generation failed; IDs unchanged");
    }
    std::atomic_store_explicit(&s.profile,std::move(next),std::memory_order_release);
}
inline const char* LoginIdsStatus(){
    const auto& s=LoginIds();
    if(!s.requested)return "Off; reconnect to restore native IDs";
    if(!s.fields)return "Select an ID; reconnect after changing settings";
    if(s.state<0)return "Login hooks unavailable; IDs unchanged";
    if(!std::atomic_load_explicit(&s.profile,std::memory_order_acquire))return "ID generation unavailable; IDs unchanged";
    if(!s.logins)return "New IDs on each connection; reconnect to apply";
    if(!(s.applied.load()&s.fields))return "UUID requires a server permitting guest login";
    return "Fresh ID profile applied for this connection";
}
} // namespace game
