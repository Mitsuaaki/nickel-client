// Strict capability parsing for the selected server's native discovery endpoint.
#pragma once
#include "json_value.hpp"

namespace nickel::guest {
inline bool ServerOffersSelfSigned(std::string_view body) {
    json::Value info;
    if(!json::Parse(body,&info,nullptr,{4096,4,96})||!info.IsObject())return false;
    const auto& online=info["onlineAuth"];
    const auto& selfSigned=info["selfSignedAuth"];
    return info["protocol"].AsInt64(-1)==2259&&online.IsBool()&&
           selfSigned.IsBool()&&selfSigned.AsBool();
}
inline bool ServerOffersOffline(std::string_view body){return ServerOffersSelfSigned(body);}
}
