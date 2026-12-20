// Recognize the local external-server eligibility gate in Bedrock 1.26.71.1.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace nickel::guest {
inline constexpr uint32_t kSetup=0x7978c30u;
inline constexpr std::array<uint8_t,27> kSetupPrologue{{
    0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,
    0x48,0x81,0xec,0xd8,0x01,0x00,0x00,0x48,0x8d,0xac,0x24,0x80,
    0x00,0x00,0x00
}};
inline constexpr uint32_t kSelfSignedBranch=0x797919bu;
inline constexpr std::array<uint8_t,10> kSelfSignedCheck{{
    0x80,0x78,0x01,0x01,0x0f,0x85,0x93,0x01,0x00,0x00
}};
inline bool IsIPv4Host(std::string_view host){
    size_t at=0;unsigned parts=0;
    while(at<host.size()){
        const auto start=at;unsigned value=0;
        while(at<host.size()&&host[at]>='0'&&host[at]<='9'){
            if(at-start>=3)return false;
            value=value*10+unsigned(host[at]-'0');++at;
        }
        if(at==start||value>255||(at-start>1&&host[start]=='0'))return false;
        ++parts;
        if(at==host.size())return parts==4;
        if(host[at]!='.'||parts>=4||++at==host.size())return false;
    }
    return false;
}
namespace endpoint_detail {
inline bool Hex(char c){return (c>='0'&&c<='9')||(c>='a'&&c<='f')||(c>='A'&&c<='F');}
inline bool AlphaNumeric(char c){return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z');}
// Reject legacy IPv4 spellings that URL and native resolvers may interpret differently.
inline bool NumericLabels(std::string_view host){
    size_t start=0;
    while(start<host.size()){
        const auto end=host.find('.',start);
        const auto label=host.substr(start,end==std::string_view::npos?host.size()-start:end-start);
        if(label.empty())return false;
        bool decimal=true;
        for(char c:label)decimal=decimal&&c>='0'&&c<='9';
        bool hex=label.size()>2&&label[0]=='0'&&(label[1]=='x'||label[1]=='X');
        if(hex)for(size_t i=2;i<label.size();++i)hex=hex&&Hex(label[i]);
        if(!decimal&&!hex)return false;
        if(end==std::string_view::npos)return true;
        start=end+1;
    }
    return false;
}
}
inline bool IsIPv6Host(std::string_view host){
    if(host.empty()||host.size()>45||host.find(':')==std::string_view::npos)return false;
    size_t at=0;unsigned groups=0;bool compressed=false;
    if(host[0]==':'){
        if(host.size()<2||host[1]!=':')return false;
        compressed=true;at=2;
        if(at==host.size())return true;
    }
    while(at<host.size()){
        const auto start=at;
        while(at<host.size()&&host[at]!=':')++at;
        const auto part=host.substr(start,at-start);
        if(part.empty())return false;
        if(part.find('.')!=std::string_view::npos){
            if(at!=host.size()||!IsIPv4Host(part))return false;
            groups+=2;break;
        }
        if(part.size()>4)return false;
        for(char c:part)if(!endpoint_detail::Hex(c))return false;
        if(++groups>8)return false;
        if(at==host.size())break;
        ++at;
        if(at<host.size()&&host[at]==':'){
            if(compressed)return false;
            compressed=true;++at;
            if(at==host.size())break;
        }else if(at==host.size())return false;
    }
    return compressed?groups<8:groups==8;
}
// A native host is a bare ASCII DNS name or canonical IP literal, never a URL or authority.
inline bool IsServerHost(std::string_view host){
    if(host.empty()||host.size()>254)return false;
    if(host.find(':')!=std::string_view::npos)return IsIPv6Host(host);
    if(IsIPv4Host(host))return true;
    if(host.back()=='.')host.remove_suffix(1);
    if(host.empty()||host.size()>253||endpoint_detail::NumericLabels(host))return false;
    size_t start=0;
    while(start<host.size()){
        const auto end=host.find('.',start);
        const auto label=host.substr(start,end==std::string_view::npos?host.size()-start:end-start);
        if(label.empty()||label.size()>63||!endpoint_detail::AlphaNumeric(label.front())||
           !endpoint_detail::AlphaNumeric(label.back()))return false;
        for(char c:label)if(!endpoint_detail::AlphaNumeric(c)&&c!='-')return false;
        if(end==std::string_view::npos)return true;
        start=end+1;
    }
    return false;
}
enum class AccountState {Unknown,SignedOut,SignedIn};
// Discovery flags describe the request, not whether the local Microsoft profile is signed in.
inline bool CanProbeSelfSigned(bool enabled,std::string_view host,uint32_t port,
                              uint8_t online,uint8_t selfSigned,uint8_t localWorld,AccountState account) {
    return enabled&&account==AccountState::SignedOut&&port>0&&port<=65535&&
           online<=1&&selfSigned<=1&&localWorld==0&&IsServerHost(host);
}
inline constexpr uint32_t kFunction=0xac1f60u, kWindow=0xac2541u;
inline constexpr size_t kBranch=7;
inline constexpr uint32_t kFailureCallback=0xeecf190u;
inline constexpr std::array<uint8_t,32> kFailurePrologue{{
    0x56,0x48,0x83,0xec,0x20,0x4c,0x8b,0x41,0x10,0x4d,0x85,0xc0,
    0x0f,0x84,0x86,0x00,0x00,0x00,0x8b,0x12,0x41,0x8b,0x40,0x08,
    0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00
}};
inline constexpr std::array<uint8_t,2> kOriginal{{0x74,0x02}}, kAllow{{0x90,0x90}};
inline constexpr std::array<uint8_t,22> kContext{{
    0xbb,0x04,0x00,0x00,0x00,0x84,0xc0,0x74,0x02,0x31,0xdb,
    0x48,0x8b,0xb5,0xb8,0x0a,0x00,0x00,0x48,0x85,0xf6,0x75
}};
inline constexpr std::array<uint8_t,32> kPrologue{{
    0x55,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x53,
    0x48,0x81,0xec,0xa8,0x0b,0x00,0x00,0x48,0x8d,0xac,0x24,0x80,
    0x00,0x00,0x00,0x0f,0x29,0xb5,0x10,0x0b
}};
enum class State { Unknown, Original, Allowed };
inline bool Version(const uint16_t* v) {
    return v&&v[0]==1&&v[1]==26&&v[2]==71&&v[3]==1;
}
// Every adjacent instruction must match, even when the branch is already changed.
inline State Inspect(const uint8_t* bytes,size_t size) {
    if(!bytes||size!=kContext.size())return State::Unknown;
    for(size_t i=0;i<size;++i)
        if((i<kBranch||i>=kBranch+2)&&bytes[i]!=kContext[i])return State::Unknown;
    if(!std::memcmp(bytes+kBranch,kOriginal.data(),2))return State::Original;
    if(!std::memcmp(bytes+kBranch,kAllow.data(),2))return State::Allowed;
    return State::Unknown;
}
}
