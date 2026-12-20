// Generate client-declared identifiers from OS entropy, independently of account authentication.
#pragma once
#include <array>
#include <cstdint>
#include <cstring>
#include <string>

namespace nickel::login_ids {
inline constexpr unsigned kDevice=1, kSelfSigned=2, kClientRandom=4, kModel=8, kUuid=16;
inline constexpr uint32_t kSelfSignedReturn=0xe3b7fbu, kClientRandomReturn=0xe3b880u;
inline constexpr uint32_t kDeviceReturn=0xe3bf8fu, kUuidReturn=0x63490f9u;
inline constexpr uint32_t kJsonInt64=0x14c0u, kModelReturn=0xe3bc48u;
using Entropy=std::array<uint8_t,56>;

inline std::string Uuid(const uint8_t* input) {
    std::array<uint8_t,16> bytes{};
    std::memcpy(bytes.data(),input,bytes.size());
    bytes[6]=(bytes[6]&0x0f)|0x40;
    bytes[8]=(bytes[8]&0x3f)|0x80;
    constexpr char hex[]="0123456789abcdef";
    std::string text;
    text.reserve(36);
    for(size_t i=0;i<bytes.size();++i){
        if(i==4||i==6||i==8||i==10)text+='-';
        text+=hex[bytes[i]>>4];text+=hex[bytes[i]&15];
    }
    return text;
}
struct Profile {
    unsigned fields{};
    std::string device,selfSigned,uuid,model;
    int64_t clientRandom{};

    static Profile From(const Entropy& entropy,unsigned mask) {
        Profile p;
        p.fields=mask;
        p.device=Uuid(entropy.data());
        p.selfSigned=Uuid(entropy.data()+16);
        p.uuid=Uuid(entropy.data()+32);
        uint64_t number{};std::memcpy(&number,entropy.data()+48,sizeof(number));
        p.clientRandom=static_cast<int64_t>(number&0x7fffffffffffffffull);
        if(!p.clientRandom)p.clientRandom=1;
        constexpr const char* models[]={"SM-S918B","SM-S928B","Pixel 8","Pixel 9"};
        p.model=models[entropy[55]%4];
        return p;
    }
    // Account tokens never use this path; the UUID site belongs to the native SELF_SIGNED serializer.
    const std::string* String(uintptr_t caller,bool permittedGuest) const {
        if(caller==kDeviceReturn&&(fields&kDevice))return &device;
        if(caller==kSelfSignedReturn&&(fields&kSelfSigned))return &selfSigned;
        if(caller==kUuidReturn&&(fields&kUuid)&&permittedGuest)return &uuid;
        if(caller==kModelReturn&&(fields&kModel))return &model;
        return nullptr;
    }
};
} // namespace nickel::login_ids
