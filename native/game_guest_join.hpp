// Select native self-signed authentication only when the selected server advertises it.
#pragma once
#include "game_read.hpp"
#include "../include/nickel/guest_join.hpp"
#include "guest_server_info.hpp"
#include "game_guest_identity.hpp"
#include "game_guest_name.hpp"
#include "guest_account.hpp"
#include "https_client.hpp"
#include <windows.h>
#include <MinHook.h>
#include <atomic>
#include <cstdio>
#include <cstring>

namespace game {
using GuestSetupFn=void*(__fastcall*)(void*,void*,void*);
inline GuestSetupFn guestSetupOriginal=nullptr;
inline std::atomic<bool> guestSelfSigned{false};
inline void(*guestSetupLog)(const char*)=nullptr;
using ConnectionBeginCallback=void(*)(uintptr_t);
inline std::atomic<ConnectionBeginCallback> connectionBeginCallback{nullptr};
// Notify subscribers once before the native setup starts constructing authentication and client data.
inline void ConnectionBegin(uintptr_t client){
    if(client)if(auto callback=connectionBeginCallback.load(std::memory_order_acquire))callback(client);
}
inline void CALLBACK GuestProbeDeadline(void* context,BOOLEAN) {
    static_cast<nickel::net::CancelToken*>(context)->Cancel();
}
inline constexpr DWORD kGuestDiscoveryTimeoutMs=1500;
// Probe the selected server only; redirects, cookies and automatic credentials stay disabled.
inline nickel::net::Response GuestDiscoveryRequest(const GuestEndpoint& endpoint,const char* scheme) {
    const auto end=std::find(endpoint.host.begin(),endpoint.host.end(),'\0');
    if(!endpoint.port||endpoint.port>65535||end==endpoint.host.end()||
       !nickel::guest::IsServerHost(std::string_view(endpoint.host.data(),size_t(end-endpoint.host.begin())))){
        nickel::net::Response failed;failed.error=nickel::net::Error::BadUrl;return failed;
    }
    nickel::net::ClientOptions options;
    nickel::net::Url origin{scheme,endpoint.host.data(),static_cast<uint16_t>(endpoint.port),"/v1/join"};
    options.policy.exactUrls.push_back(origin);
    nickel::net::HttpsClient client(options);
    nickel::net::CancelToken cancel;
    HANDLE timer{};
    if(!CreateTimerQueueTimer(&timer,nullptr,GuestProbeDeadline,&cancel,kGuestDiscoveryTimeoutMs,0,WT_EXECUTEONLYONCE)){
        nickel::net::Response failed;failed.error=nickel::net::Error::Network;return failed;
    }
    struct Deadline {
        HANDLE timer;
        ~Deadline(){DeleteTimerQueueTimer(nullptr,timer,INVALID_HANDLE_VALUE);}
    } deadline{timer};
    nickel::net::Request request;
    request.url=nickel::net::ExactUrlText(origin);
    request.maxBytes=4096;request.timeoutMs=kGuestDiscoveryTimeoutMs;
    return client.Send(request,&cancel);
}
template<class Fetch>
inline bool GuestProbeServerWith(const GuestEndpoint& endpoint,Fetch&& fetch){
    const auto secure=fetch(endpoint,"https");
    if(secure.error==nickel::net::Error::None)
        return secure.Ok()&&nickel::guest::ServerOffersSelfSigned(secure.body);
    if(secure.status!=0)return false;
    using nickel::net::Error;
    if(secure.error!=Error::Tls&&secure.error!=Error::Connect&&secure.error!=Error::Network&&
       secure.error!=Error::Timeout&&secure.error!=Error::Cancelled)return false;
    const auto plain=fetch(endpoint,"http");
    return plain.Ok()&&nickel::guest::ServerOffersSelfSigned(plain.body);
}
inline bool GuestProbeServer(const GuestEndpoint& endpoint){return GuestProbeServerWith(endpoint,GuestDiscoveryRequest);}
// The setup interface is at ClientInstance + 0xa0 in this verified build.
template<class Probe,class AccountReader>
inline bool GuestPermittedSetupWith(uintptr_t self,uintptr_t info,uint16_t* flags,GuestEndpoint* confirmed,Probe&& probe,AccountReader&& accountReader) {
    if(self<0xa0)return false;
    const uintptr_t client=self-0xa0;GuestEndpoint endpoint,current;uint8_t localWorld{};
    if(!GuestReadEndpoint(client,&endpoint)||!Read(info,flags)||!Read(info+0x10,&localWorld))return false;
    const auto account=accountReader(client);
    if(guestSetupLog)guestSetupLog(account==nickel::guest::AccountState::SignedIn?
        "Guest servers: Microsoft profile signed in; native authentication retained":
        account==nickel::guest::AccountState::SignedOut?"Guest servers: Microsoft profile signed out":
        "Guest servers: Microsoft profile status unavailable; native authentication retained");
    if(!nickel::guest::CanProbeSelfSigned(guestSelfSigned.load(std::memory_order_relaxed),
                                        endpoint.host.data(),endpoint.port,
                                        uint8_t(*flags),uint8_t(*flags>>8),localWorld,account))return false;
    if(!probe(endpoint)) {
        if(guestSetupLog)guestSetupLog("Guest servers: server did not confirm self-signed capability; original setup retained");
        return false;
    }
    uint16_t currentFlags{};uint8_t currentWorld{};
    if(!guestSelfSigned.load()||!GuestReadEndpoint(client,&current)||!(current==endpoint)||
       !Read(info,&currentFlags)||currentFlags!=*flags||!Read(info+0x10,&currentWorld)||currentWorld!=localWorld||
       accountReader(client)!=nickel::guest::AccountState::SignedOut)return false;
    *confirmed=endpoint;
    return true;
}
inline bool GuestPermittedSetup(uintptr_t self,uintptr_t info,uint16_t* flags,GuestEndpoint* confirmed){
    return GuestPermittedSetupWith(self,info,flags,confirmed,GuestProbeServer,GuestReadAccount);
}
// Forward to the game's token generator, preserving its owned setup object and result.
inline void* __fastcall GuestSetup(void* self,void* result,void* info) {
    GuestIdentityReset();
    bool changed=false;uint16_t originalFlags{};
    __try {
        if(reinterpret_cast<uintptr_t>(self)>=0xa0)ConnectionBegin(reinterpret_cast<uintptr_t>(self)-0xa0);
        if(guestSelfSigned.load(std::memory_order_relaxed)) {
            uint8_t flags[2]{};
            if(ReadBytes((uintptr_t)info,flags,2)&&guestSetupLog) {
                char line[128]{};
                std::snprintf(line,sizeof(line),"Guest servers: native setup onlineAuth=%u selfSignedAuth=%u",unsigned(flags[0]),unsigned(flags[1]));
                guestSetupLog(line);
            }
            GuestEndpoint endpoint;
            if(GuestPermittedSetup((uintptr_t)self,(uintptr_t)info,&originalFlags,&endpoint)) {
                *static_cast<uint16_t*>(info)=0x0100;changed=true;
                GuestIdentityConfirm((uintptr_t)self-0xa0,endpoint);
                if(guestSetupLog)guestSetupLog("Guest servers: selected server permits self-signed authentication; using native SELF_SIGNED");
            }
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        guestSelfSigned=false;
        guestIdentityOn=false;GuestIdentityReset();
        if(guestSetupLog)guestSetupLog("Guest servers: local session selection stopped after a read fault");
    }
    void* value=nullptr;
    __try { value=guestSetupOriginal(self,result,info); }
    __finally { if(changed)*static_cast<uint16_t*>(info)=originalFlags; }
    return value;
}
inline bool InstallGuestSetup(uintptr_t image,uint32_t size,void(*log)(const char*)) {
    static int installed=0;if(installed)return installed>0;
    using namespace nickel::guest;
    if(kSetup>size||kSetupPrologue.size()>size-kSetup||
       kSelfSignedBranch>size||kSelfSignedCheck.size()>size-kSelfSignedBranch||
       std::memcmp((const void*)(image+kSetup),kSetupPrologue.data(),kSetupPrologue.size())||
       std::memcmp((const void*)(image+kSelfSignedBranch),kSelfSignedCheck.data(),kSelfSignedCheck.size())) {
        installed=-1;if(log)log("Guest servers: native setup is unverified; self-signed selection unavailable");return false;
    }
    void* at=(void*)(image+kSetup);guestSetupLog=log;
    if(!GuestAccountImage(image,size)){
        installed=-1;if(log)log("Guest servers: account state query is unverified; native authentication retained");return false;
    }
    guestAccountImage=image;
    if(MH_CreateHook(at,(void*)GuestSetup,(void**)&guestSetupOriginal)!=MH_OK) {
        installed=-1;return false;
    }
    if(MH_EnableHook(at)!=MH_OK) {
        MH_RemoveHook(at);guestSetupOriginal=nullptr;installed=-1;return false;
    }
    installed=1;if(log)log("Guest servers: server-permitted self-signed selection ready");return true;
}
using GuestFailureFn=void(__fastcall*)(void*,const int*);
inline GuestFailureFn guestFailureOriginal=nullptr;
inline std::atomic<bool> guestFailureObserve{false};
inline void(*guestFailureLog)(const char*)=nullptr;
inline void __fastcall GuestFailure(void* closure,const int* result) {
    if(guestFailureObserve.load(std::memory_order_relaxed)) {
        __try {
            int code{};
            if(Read((uintptr_t)result,&code)&&guestFailureLog) {
                char text[96]{};
                std::snprintf(text,sizeof(text),"Guest servers: external join returned error %d",code);
                guestFailureLog(text);
            }
        } __except(EXCEPTION_EXECUTE_HANDLER) {
            guestFailureObserve=false;
        }
    }
    guestFailureOriginal(closure,result);
}
// Observe the original async result; never replace it or retry a join.
inline bool ObserveGuestFailure(uintptr_t image,uint32_t size,void(*log)(const char*)) {
    static int installed=0;
    if(installed)return installed>0;
    using namespace nickel::guest;
    if(kFailureCallback>size||kFailurePrologue.size()>size-kFailureCallback||
       std::memcmp((const void*)(image+kFailureCallback),kFailurePrologue.data(),kFailurePrologue.size())) {
        installed=-1;
        if(log)log("Guest servers: external join diagnostics unavailable");
        return false;
    }
    void* at=(void*)(image+kFailureCallback);
    guestFailureLog=log;
    if(MH_CreateHook(at,(void*)GuestFailure,(void**)&guestFailureOriginal)!=MH_OK) {
        installed=-1;return false;
    }
    if(MH_EnableHook(at)!=MH_OK) {
        MH_RemoveHook(at);guestFailureOriginal=nullptr;installed=-1;return false;
    }
    installed=1;return true;
}
inline bool GuestJoinImage(uintptr_t image,uint32_t size) {
    using namespace nickel::guest;
    uint16_t version[4]{};
    if(!image||!GameVersion((HMODULE)image,version)||!Version(version)||
       kFunction>size||kPrologue.size()>size-kFunction||
       kWindow>size||kContext.size()>size-kWindow)return false;
    return !std::memcmp((const void*)(image+kFunction),kPrologue.data(),kPrologue.size());
}
// Atomically replace one aligned branch after exact version and instruction checks.
inline bool GuestServers(bool on,void(*log)(const char*)) {
    static int applied=-1;
    static bool refused=false;
    if(refused)return false;
    if(applied==int(on)||(applied<0&&!on))return true;
    __try {
        uintptr_t image{};uint32_t size{};
        if(!Supported(&image,&size)||!GuestJoinImage(image,size)) {
            refused=true;
            guestSelfSigned=false;guestIdentityOn=false;GuestIdentityReset();
            if(log)log("Guest servers: unverified game build; account eligibility unchanged");
            return false;
        }
        if(on){ObserveGuestFailure(image,size,log);InstallGuestSetup(image,size,log);InstallGuestIdentity(image,size,log);InstallGuestName(image,size,log);}
        guestIdentityOn=on&&guestIdentityOriginal!=nullptr;
        if(!on)GuestIdentityReset();
        guestSelfSigned=on&&guestSetupOriginal!=nullptr;
        guestFailureObserve=on;
        using namespace nickel::guest;
        const auto state=Inspect((const uint8_t*)(image+kWindow),kContext.size());
        if(state==State::Unknown) {
            refused=true;
            guestSelfSigned=false;guestIdentityOn=false;GuestIdentityReset();
            if(log)log("Guest servers: unexpected eligibility code; setting unavailable");
            return false;
        }
        if(state!=(on?State::Allowed:State::Original)) {
            auto* at=(volatile short*)(image+kWindow+kBranch);
            DWORD protection{};
            if(!VirtualProtect((void*)at,2,PAGE_EXECUTE_READWRITE,&protection))return false;
            short value{};const auto& bytes=on?kAllow:kOriginal;
            std::memcpy(&value,bytes.data(),2);
            InterlockedExchange16(at,value);
            DWORD unused{};
            const bool restored=VirtualProtect((void*)at,2,protection,&unused)!=FALSE;
            FlushInstructionCache(GetCurrentProcess(),(const void*)at,2);
            if(!restored&&log)log("Guest servers: could not restore code page protection");
        }
        applied=int(on);
        if(log)log(on?"Guest servers: local signed-in gate disabled; server authentication unchanged":
                     "Guest servers: original signed-in gate restored");
        return true;
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        guestSelfSigned=false;
        guestIdentityOn=false;GuestIdentityReset();
        refused=true;
        if(log)log("Guest servers: eligibility access fault; setting stopped");
        return false;
    }
}
}
