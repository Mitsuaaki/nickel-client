// Normalize only the unsigned provider label in a successful native identity envelope.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nickel::guest {
inline constexpr uint32_t kIdentityBuilder=0x2989cf0u;
inline constexpr uint32_t kIdentityCallerA=0x29b404du,kIdentityCallerB=0x29b6971u;
inline constexpr size_t kIdentityResultSize=0x88;
inline constexpr uint64_t kIdentityWindowMs=30000;
inline constexpr std::array<uint8_t,27> kIdentityPrologue{{
    0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,
    0x48,0x81,0xec,0x78,0x01,0x00,0x00,0x48,0x8d,0xac,0x24,0x80,
    0x00,0x00,0x00
}};
inline bool IdentityWindow(bool on,uintptr_t client,uint32_t port,uint64_t confirmed,uint64_t now){
    return on&&client&&port>0&&port<=65535&&confirmed&&now>=confirmed&&now-confirmed<=kIdentityWindowMs;
}
inline bool NormalizeIdentityDomain(uint8_t* result,size_t size,bool permitted){
    if(!permitted||!result||size<kIdentityResultSize||result[0x80]!=1)return false;
    uint64_t assertionSize{},domainSize{},domainCapacity{},protocolSize{},protocolCapacity{};
    std::memcpy(&assertionSize,result+0x10,8);
    std::memcpy(&domainSize,result+0x30,8);std::memcpy(&domainCapacity,result+0x38,8);
    std::memcpy(&protocolSize,result+0x50,8);std::memcpy(&protocolCapacity,result+0x58,8);
    if(!assertionSize||assertionSize>65536||domainSize||domainCapacity!=15||result[0x20]||
       protocolSize!=7||protocolCapacity!=15||std::memcmp(result+0x40,"default",8))return false;
    std::memcpy(result+0x20,"self",5);
    const uint64_t labelSize=4;std::memcpy(result+0x30,&labelSize,8);
    return true;
}
}
