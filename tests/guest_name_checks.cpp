// Exercise the real profile reader and the name fallback's admission conditions.
#include "game_guest_name.hpp"
#include <array>
#include <cstdio>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"Guest name line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(){
    constexpr uintptr_t image=0x10000000;
    std::array<uint8_t,0xec0> client{};
    std::array<uint8_t,0x540> profile{};
    std::array<uintptr_t,0x4d0/8> table{};
    std::array<uintptr_t,0x160/8> profileTable{};
    table[0x4c8/8]=image+game::kGuestProfileAccessor;
    profileTable[0x158/8]=image+game::kGuestProfileNameGetter;
    const auto at=reinterpret_cast<uintptr_t>(client.data());
    const auto tableAt=reinterpret_cast<uintptr_t>(table.data()),profileAt=reinterpret_cast<uintptr_t>(profile.data());
    const auto profileTableAt=reinterpret_cast<uintptr_t>(profileTable.data());
    std::memcpy(client.data(),&tableAt,8);
    std::memcpy(client.data()+0xea0,&profileAt,8);
    std::memcpy(profile.data(),&profileTableAt,8);
    std::string read;
    for(std::string name:{"asdasdasd","SixteenCharsName","SixteenCharsName1","Player One"}){
        std::memcpy(profile.data()+0x520,&name,sizeof(name));
        CHECK(game::GuestProfileName(image,at,&read));CHECK(read==name);
        CHECK(nickel::guest::FillProfileName(true,true,0,read));
        CHECK(!nickel::guest::FillProfileName(false,true,0,read));
        CHECK(!nickel::guest::FillProfileName(true,false,0,read));
        CHECK(!nickel::guest::FillProfileName(true,true,5,read));
    }
    CHECK(!nickel::guest::FillProfileName(true,true,0,""));
    CHECK(!nickel::guest::FillProfileName(true,true,0,"bad\nname"));
    CHECK(!nickel::guest::FillProfileName(true,true,0,std::string(65,'n')));
    std::string empty;
    std::memcpy(profile.data()+0x520,&empty,sizeof(empty));
    CHECK(!game::GuestProfileName(image,at,&read));
    table[0x4c8/8]++;
    CHECK(!game::GuestProfileName(image,at,&read));
    table[0x4c8/8]--;
    profileTable[0x158/8]++;
    CHECK(!game::GuestProfileName(image,at,&read));
    CHECK(!game::GuestProfileName(image,1,&read));
    std::puts("Guest name: active profile, short/heap names, scope and nonempty original passed");
}
