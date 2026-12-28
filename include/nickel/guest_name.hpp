// Decide when an empty self-signed player name can use the active profile name.
#pragma once
#include <cstddef>
#include <string_view>

namespace nickel::guest {
inline constexpr size_t kProfileNameLimit=64;
inline bool FillProfileName(bool permitted,bool clientCaller,size_t originalSize,std::string_view name){
    if(!permitted||!clientCaller||originalSize||name.empty()||name.size()>kProfileNameLimit)return false;
    for(unsigned char c:name)if(c<32||c==127)return false;
    return true;
}
}
