// Preserve native signatures while naming an explicitly permitted self-signed provider.
#pragma once
#include "game_read.hpp"
#include "../include/nickel/guest_identity.hpp"
#include "json_value.hpp"
#include "guest_endpoint.hpp"
#include <MinHook.h>
#include <atomic>
#include <mutex>

namespace game {
using GuestIdentityFn=void*(__fastcall*)(void*,void*,void*);
inline GuestIdentityFn guestIdentityOriginal=nullptr;
inline std::atomic<bool> guestIdentityOn{false};
inline std::atomic<uintptr_t> guestIdentityClient{0};
inline std::atomic<uint32_t> guestIdentityPort{0};
inline std::atomic<uint64_t> guestIdentityStamp{0};
inline std::atomic<uint64_t> guestIdentityEpoch{0};
inline std::mutex guestIdentityEndpointMutex;
inline GuestEndpoint guestIdentityEndpoint;
inline uintptr_t guestIdentityImage=0;
inline void(*guestIdentityLog)(const char*)=nullptr;
inline void GuestIdentityReset(){guestIdentityStamp.store(0,std::memory_order_release);guestIdentityEpoch.fetch_add(1);}
inline void GuestIdentityConfirm(uintptr_t client,const GuestEndpoint& endpoint){
    {std::lock_guard<std::mutex> lock(guestIdentityEndpointMutex);guestIdentityEndpoint=endpoint;}
    guestIdentityClient=client;guestIdentityPort=endpoint.port;
    guestIdentityStamp.store(GetTickCount64(),std::memory_order_release);
}
// Recheck the live endpoint and the retained native self-signed mode before changing metadata.
struct GuestIdentitySnapshot {uint64_t epoch{};uintptr_t client{},auth{};uint32_t port{};};
inline bool GuestIdentityScope(GuestIdentitySnapshot* snapshot){
    const auto epoch=guestIdentityEpoch.load();
    const auto stamp=guestIdentityStamp.load(std::memory_order_acquire);
    const auto client=guestIdentityClient.load();const auto port=guestIdentityPort.load();
    if(!nickel::guest::IdentityWindow(guestIdentityOn.load(),client,port,stamp,GetTickCount64()))return false;
    uint32_t mode{};uint64_t holder{},task{},auth{},table{};
    GuestEndpoint expected,current;
    {std::lock_guard<std::mutex> lock(guestIdentityEndpointMutex);expected=guestIdentityEndpoint;}
    if(expected.port!=port||!GuestReadEndpoint(client,&current)||!(current==expected)||
       !Read(client+0x1e0,&holder)||!holder||!Read(holder+0xe0,&task)||!task||
       !Read(task+0x50,&auth)||!auth||!Read(auth,&table)||table!=guestIdentityImage+0x104840f0u||
       !Read(auth+0x3d0,&mode)||mode!=2)return false;
    if(epoch!=guestIdentityEpoch.load()||stamp!=guestIdentityStamp.load(std::memory_order_acquire)||!guestIdentityOn.load())return false;
    *snapshot={epoch,client,auth,port};return true;
}
inline bool GuestIdentityString(uintptr_t text,size_t limit,std::string* out){
    uint64_t length{},capacity{},data=text,again{};
    if(!Read(text+0x10,&length)||!length||length>limit||!Read(text+0x18,&capacity)||capacity<length||
       (capacity>15&&(!Read(text,&data)||!data)))return false;
    out->assign(size_t(length),'\0');
    return ReadBytes(data,reinterpret_cast<uint8_t*>(out->data()),int(length))&&Read(text+0x10,&again)&&length==again;
}
// Match the existing signed assertion's identity; neither signed string is edited or logged.
inline bool GuestIdentityMatches(uintptr_t out,uintptr_t auth){
    std::string assertion,token;
    if(!GuestIdentityString(out,65536,&assertion)||!GuestIdentityString(auth+0x3d8,4096,&token))return false;
    nickel::json::Value value;
    return nickel::json::Parse(assertion,&value,nullptr,{65536,4,16})&&value.IsObject()&&
           value["token"].IsString()&&value["token"].AsString()==token&&
           value["fingerprints"].IsString()&&!value["fingerprints"].AsString().empty();
}
inline void* __fastcall GuestIdentityBuild(void* out,void* provider,void* sdp){
    const auto caller=reinterpret_cast<uintptr_t>(_ReturnAddress());
    GuestIdentitySnapshot before{};bool permitted=false;
    __try {
        using namespace nickel::guest;
        permitted=(caller==guestIdentityImage+kIdentityCallerA||caller==guestIdentityImage+kIdentityCallerB)&&GuestIdentityScope(&before);
    }__except(EXCEPTION_EXECUTE_HANDLER){guestIdentityOn=false;GuestIdentityReset();}
    void* value=guestIdentityOriginal(out,provider,sdp);
    __try {
        using namespace nickel::guest;
        GuestIdentitySnapshot after{};uint8_t complete{};
        if(permitted&&value==out&&Read((uintptr_t)out+0x80,&complete)&&complete==1&&
           GuestIdentityScope(&after)&&before.epoch==after.epoch&&
           before.client==after.client&&before.auth==after.auth&&before.port==after.port&&
           GuestIdentityMatches((uintptr_t)out,after.auth)&&guestIdentityEpoch.load()==before.epoch&&
           NormalizeIdentityDomain(static_cast<uint8_t*>(out),kIdentityResultSize,true)&&guestIdentityLog)
            guestIdentityLog("Guest servers: permitted SELF_SIGNED provider named self; native signatures preserved");
    }__except(EXCEPTION_EXECUTE_HANDLER){
        guestIdentityOn=false;GuestIdentityReset();
        if(guestIdentityLog)guestIdentityLog("Guest servers: identity metadata stopped after an access fault");
    }
    return value;
}
inline bool InstallGuestIdentity(uintptr_t image,uint32_t size,void(*log)(const char*)){
    static int installed=0;if(installed)return installed>0;
    using namespace nickel::guest;
    if(kIdentityBuilder>size||kIdentityPrologue.size()>size-kIdentityBuilder||
       std::memcmp((const void*)(image+kIdentityBuilder),kIdentityPrologue.data(),kIdentityPrologue.size())){
        installed=-1;if(log)log("Guest servers: identity envelope build is unverified");return false;
    }
    void* at=(void*)(image+kIdentityBuilder);guestIdentityImage=image;guestIdentityLog=log;
    if(MH_CreateHook(at,(void*)GuestIdentityBuild,(void**)&guestIdentityOriginal)!=MH_OK){installed=-1;return false;}
    if(MH_EnableHook(at)!=MH_OK){MH_RemoveHook(at);guestIdentityOriginal=nullptr;installed=-1;return false;}
    installed=1;if(log)log("Guest servers: permitted self-signed identity provider hook ready");return true;
}
}
