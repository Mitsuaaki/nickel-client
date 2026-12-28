// Read-only connection diagnostics before packet cancellation or delay.
#pragma once
#include "game_edition_faker.hpp"
#include "game_events.hpp"
#include <cstdio>

namespace game {
inline void CleanEditionText(char* text){
    for(auto* c=text;*c;c++)if(static_cast<unsigned char>(*c)<32||*c==127)*c=' ';
}
inline void EditionConnectionTrace(uintptr_t packet){
    auto& s=EditionFaker();
    if(!s.enabled||s.state!=1||!s.log)return;
    uintptr_t table{},getter{};
    if(!Read(packet,&table)||!table||!Read(table+8,&getter)||!getter)return;
    const int id=reinterpret_cast<int(*)(uintptr_t)>(getter)(packet);
    if(id!=5&&id!=0x55&&id!=0x0b&&id!=0x9c)return;
    const unsigned attempt=s.logins.load();
    char line[800]{};
    if(id==5){
        int32_t reason=-1;uint8_t hidden=0,variant=255;
        Read(packet+0x30,&reason);Read(packet+0x34,&hidden);Read(packet+0x78,&variant);
        char message[512]{},filtered[192]{};
        if(variant==0){Text(packet+0x38,message,sizeof(message));Text(packet+0x58,filtered,sizeof(filtered));}
        CleanEditionText(message);CleanEditionText(filtered);
        snprintf(line,sizeof(line),"Edition Faker: login=%u Disconnect reason=%d hidden=%u text=%s filtered=%s",
                 attempt,reason,unsigned(hidden),message[0]?message:"<not supplied or unavailable>",
                 filtered[0]?filtered:"<none>");
    }else{
        const char* event=id==0x55?"Transfer received":id==0x0b?"StartGame received":"PacketViolationWarning received";
        snprintf(line,sizeof(line),"Edition Faker: login=%u %s",attempt,event);
    }
    s.log(line);
}
}
