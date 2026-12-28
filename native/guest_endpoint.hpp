// Read the selected server endpoint without interpreting server text as a URL.
#pragma once
#include "game_read.hpp"
#include "../include/nickel/guest_join.hpp"
#include <array>

namespace game {
struct GuestEndpoint {
    std::array<char,256> host{};
    std::array<char,256> peer{};
    uint32_t port{};
    bool operator==(const GuestEndpoint& other)const{return port==other.port&&host==other.host&&peer==other.peer;}
};
inline bool GuestReadHost(uintptr_t text,std::array<char,256>* out,bool optional=false){
    uint64_t length{},capacity{},again{},data=text;
    if(!Read(text+0x10,&length)||length>=out->size())return false;
    if(!length)return optional;
    if(!Read(text+0x18,&capacity)||capacity<length||
       (capacity>15&&(!Read(text,&data)||!data))||
       !ReadBytes(data,reinterpret_cast<uint8_t*>(out->data()),int(length))||
       !Read(text+0x10,&again)||length!=again)return false;
    for(size_t i=0;i<length;++i){auto& c=(*out)[i];if(c>='A'&&c<='Z')c=char(c-'A'+'a');}
    return nickel::guest::IsServerHost(std::string_view(out->data(),size_t(length)));
}
inline bool GuestReadEndpoint(uintptr_t client,GuestEndpoint* out){
    uint16_t network{};
    GuestEndpoint endpoint;
    if(!client||!out||!Read(client+0x708,&network)||!network||
       !Read(client+0x7ac,&endpoint.port)||!endpoint.port||endpoint.port>65535||
       !GuestReadHost(client+0x728,&endpoint.peer))return false;
    // A numeric loopback peer is its own authority; a nearby display label must not replace it.
    const std::string_view peer(endpoint.peer.data());
    if((peer.substr(0,4)=="127."&&nickel::guest::IsIPv4Host(peer))||peer=="::1"||peer=="0:0:0:0:0:0:0:1")
        endpoint.host=endpoint.peer;
    else if(!GuestReadHost(client+0x788,&endpoint.host,true))return false;
    // HTTPS needs the original DNS authority for SNI and certificate matching, not its resolved peer IP.
    if(!endpoint.host[0])endpoint.host=endpoint.peer;
    *out=endpoint;return true;
}
}
