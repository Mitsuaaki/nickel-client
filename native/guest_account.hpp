// Read the current Minecraft profile's Microsoft login state without inspecting credentials.
#pragma once
#include "game_read.hpp"
#include "generated_guest_account_1_26_71_1.hpp"
#include "../include/nickel/guest_join.hpp"

namespace game {
inline uintptr_t guestAccountImage=0;
inline bool GuestAccountImage(uintptr_t image,uint32_t size){
    if(!image)return false;
    for(const auto& probe:guest_account71::kProbes)
        if(probe.rva>size||probe.size>size-probe.rva||
           std::memcmp(reinterpret_cast<const void*>(image+probe.rva),probe.bytes.data(),probe.size))return false;
    return true;
}
// The client retains the profile during setup; reject a changed pointer before using the result.
template<class Query>
inline nickel::guest::AccountState GuestReadAccountWith(uintptr_t client,uintptr_t image,Query&& query){
    using nickel::guest::AccountState;
    using namespace guest_account71;
    uintptr_t table{},getter{},profile{},again{},profileTable{},status{},provider{};
    if(!client||!image||!Read(client,&table)||!table||!Read(table+kClientProfileSlot,&getter)||
       getter!=image+kProfileAccessor||!Read(client+kClientProfile,&profile)||!profile)return AccountState::Unknown;
    if(!Read(profile,&profileTable)||!profileTable||!Read(profileTable+kProfileQuerySlot,&status)||
       status!=image+kProfileQuery||!Read(profile+kProfileProvider,&provider)||!provider)return AccountState::Unknown;
    const uint8_t signedIn=query(profile,kMicrosoftProvider);
    if(signedIn>1||!Read(client+kClientProfile,&again)||again!=profile)return AccountState::Unknown;
    return signedIn?AccountState::SignedIn:AccountState::SignedOut;
}
// Called only inside the guarded setup detour, on the same thread as the native profile query.
inline nickel::guest::AccountState GuestReadAccount(uintptr_t client){
    using Query=uint8_t(__fastcall*)(uintptr_t,uint32_t);
    return GuestReadAccountWith(client,guestAccountImage,[](uintptr_t profile,uint32_t provider){
        return reinterpret_cast<Query>(guestAccountImage+guest_account71::kProfileQuery)(profile,provider);
    });
}
} // namespace game
