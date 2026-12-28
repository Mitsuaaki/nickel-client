// Fill an empty native self-signed xname from the profile used for ThirdPartyName.
#pragma once
#include "game_guest_identity.hpp"
#include "../include/nickel/guest_name.hpp"

namespace game {
inline constexpr uintptr_t kGuestNameReturn=0x6348ecdu,kGuestClientClaimsReturn=0x2b6fcadu;
inline constexpr uintptr_t kGuestProfileAccessor=0x798ce00u,kGuestProfileNameGetter=0x1860610u;
inline void(*guestNameLog)(const char*)=nullptr;
inline std::atomic<uint64_t> guestNameLoggedEpoch{UINT64_MAX};
inline std::atomic<bool> guestNameEnabled{false};
using GuestNameStringFn=void*(__fastcall*)(void*,const void*);
inline GuestNameStringFn guestNameStringOriginal=nullptr;
inline uintptr_t guestNameImage=0;
using GuestStringInput=const void*(*)(uintptr_t,const void*);
inline std::atomic<GuestStringInput> guestStringIdInput{nullptr};
inline std::atomic<GuestStringInput> loginPlatformModelInput{nullptr};

// These are the same two accessors used by the game's ThirdPartyName serialization.
inline bool GuestProfileName(uintptr_t image,uintptr_t client,std::string* name){
    uintptr_t table{},getter{},profile{},profileTable{},profileGetter{},again{};
    if(!client||!name||!Read(client,&table)||!table||!Read(table+0x4c8,&getter)||
       getter!=image+kGuestProfileAccessor||!Read(client+0xea0,&profile)||!profile||
       !Read(profile,&profileTable)||!profileTable||!Read(profileTable+0x158,&profileGetter)||
       profileGetter!=image+kGuestProfileNameGetter)return false;
    if(!GuestIdentityString(profile+0x520,nickel::guest::kProfileNameLimit,name))return false;
    return Read(client+0xea0,&again)&&again==profile;
}

inline bool GuestNameScope(uintptr_t* client,uint64_t* epoch){
    *epoch=guestIdentityEpoch.load();
    const auto stamp=guestIdentityStamp.load(std::memory_order_acquire);
    *client=guestIdentityClient.load();
    if(!nickel::guest::IdentityWindow(guestIdentityOn.load(),*client,guestIdentityPort.load(),stamp,GetTickCount64()))
        return false;
    GuestEndpoint expected,current;
    {std::lock_guard<std::mutex> lock(guestIdentityEndpointMutex);expected=guestIdentityEndpoint;}
    return GuestReadEndpoint(*client,&current)&&current==expected&&*epoch==guestIdentityEpoch.load();
}

inline const void* GuestNameInput(uintptr_t caller,const void* original){
    if(caller!=kGuestNameReturn||!original||!guestNameEnabled.load(std::memory_order_relaxed))return original;
    uint64_t originalSize{},epoch{};uintptr_t client{};
    if(!Read(reinterpret_cast<uintptr_t>(original)+0x10,&originalSize)||originalSize||!GuestNameScope(&client,&epoch))
        return original;
    // The serializer also handles host assertions. Only the native client call is eligible.
    void* frames[12]{};
    const auto count=RtlCaptureStackBackTrace(0,12,frames,nullptr);
    bool clientCaller=false;
    for(USHORT i=0;i<count;++i)
        if(reinterpret_cast<uintptr_t>(frames[i])==guestIdentityImage+kGuestClientClaimsReturn)clientCaller=true;
    if(!clientCaller)return original;
    thread_local std::string name;
    if(!GuestProfileName(guestIdentityImage,client,&name)||
       !nickel::guest::FillProfileName(true,clientCaller,originalSize,name))return original;
    uintptr_t currentClient{};uint64_t currentEpoch{};
    if(!GuestNameScope(&currentClient,&currentEpoch)||currentClient!=client||currentEpoch!=epoch)return original;
    if(guestNameLoggedEpoch.exchange(epoch)!=epoch&&guestNameLog)
        guestNameLog("Guest servers: empty xname filled from the active ThirdPartyName profile before native signing");
    static_assert(sizeof(std::string)==32,"The native string ABI must match the verified MSVC build");
    return &name;
}
inline const void* GuestNameInputGuarded(uintptr_t caller,const void* original){
    __try{return GuestNameInput(caller,original);}
    __except(EXCEPTION_EXECUTE_HANDLER){
        guestNameEnabled=false;
        if(guestNameLog)guestNameLog("Guest servers: profile name reader stopped after an access fault");
        return original;
    }
}

// All string construction continues through the original game implementation.
__declspec(noinline) inline void* __fastcall GuestNameString(void* self,const void* value){
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress())-guestNameImage;
    value=GuestNameInputGuarded(caller,value);
    if(auto input=guestStringIdInput.load(std::memory_order_acquire))value=input(caller,value);
    if(auto model=loginPlatformModelInput.load(std::memory_order_acquire))value=model(caller,value);
    return guestNameStringOriginal(self,value);
}

struct GuestNameProbe{uint32_t rva;const char* bytes;size_t length;};
inline constexpr GuestNameProbe kGuestNameProbes[]{
        {0x1560u,"\x41\x57\x41\x56\x56\x57\x53\x48\x83\xec\x20\x48\x89\xd3\x48\x89\xce\xc6\x41\x08\x04\xb9\x08\x00\x00\x00\xe8\x11\x35\xbc\x00\x48",32},
        {0x6348ebdu,"\x49\x8d\x96\xc0\x00\x00\x00\x48\x8d\x4d\x30\xe8\x93\x86\xcb\xf9\x90\x48\x8d\x15\x6b\xac\x5a\x0a",24},
        {0x2b6fc99u,"\x48\x89\x54\x24\x20\x4c\x8d\x4d\x20\x48\x89\xf1\x48\x89\xfa\xe8\xf3\x90\x7d\x03\x90",21},
        {0x798ce00u,"\x48\x83\xec\x28\x48\x83\xb9\xa0\x0e\x00\x00\x00\x74\x0f\x48\x81\xc1\xa0\x0e\x00\x00\x48\x89\xc8",24},
        {0x1860610u,"\x41\x57\x41\x56\x56\x57\x53\x48\x83\xec\x20\x48\x89\xd6\x48\x89\xcf\x0f\x57\xc0\x0f\x11\x42\x10\x0f\x11\x02\x48\x8b\x99\x30\x05\x00\x00\x48\x83\xb9\x38\x05\x00\x00\x10",42}
    };

inline bool InstallGuestName(uintptr_t image,uint32_t size,void(*log)(const char*)){
    static int installed=0;if(installed)return installed>0;
    for(const auto& probe:kGuestNameProbes)
        if(probe.rva>size||probe.length>size-probe.rva||
           std::memcmp(reinterpret_cast<const void*>(image+probe.rva),probe.bytes,probe.length)){
            if(log)log("Guest servers: profile name serialization is unverified");
            installed=-1;
            return false;
        }
    auto* target=reinterpret_cast<void*>(image+0x1560);
    if(MH_CreateHook(target,reinterpret_cast<void*>(GuestNameString),reinterpret_cast<void**>(&guestNameStringOriginal))!=MH_OK){
        installed=-1;return false;
    }
    guestNameLog=log;guestNameImage=image;
    if(MH_EnableHook(target)!=MH_OK){
        MH_RemoveHook(target);guestNameStringOriginal=nullptr;installed=-1;return false;
    }
    guestNameEnabled=true;
    installed=1;
    if(log)log("Guest servers: native self-signed profile name binding ready");
    return true;
}
}
