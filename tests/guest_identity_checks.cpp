// Preserve native identity proofs while changing only an empty local provider label.
#include <nickel/guest_identity.hpp>
#include <array>
#include <cstdio>
#include <limits>

using namespace nickel::guest;
#define CHECK(expr) do{if(!(expr)){std::fprintf(stderr,"Guest identity check failed at %d: %s\n",__LINE__,#expr);return 1;}}while(false)

using Envelope=std::array<uint8_t,kIdentityResultSize+32>;
static void Put(Envelope& bytes,size_t at,uint64_t value){std::memcpy(bytes.data()+at,&value,8);}
static uint64_t Get(const Envelope& bytes,size_t at){uint64_t value{};std::memcpy(&value,bytes.data()+at,8);return value;}
static Envelope EmptyDomain(const void* assertion){
    Envelope bytes{};
    for(size_t i=0;i<bytes.size();++i)bytes[i]=uint8_t(0x51u+i*73u);
    Put(bytes,0x00,reinterpret_cast<uintptr_t>(assertion));
    Put(bytes,0x10,883);Put(bytes,0x18,895);
    bytes[0x20]=0;Put(bytes,0x30,0);Put(bytes,0x38,15);
    std::memcpy(bytes.data()+0x40,"default",8);
    Put(bytes,0x50,7);Put(bytes,0x58,15);
    bytes[0x80]=1;
    return bytes;
}
static bool RejectedUnchanged(Envelope bytes,size_t size=kIdentityResultSize,bool permitted=true){
    const auto before=bytes;
    return !NormalizeIdentityDomain(bytes.data(),size,permitted)&&bytes==before;
}

int main(){
    // The native helper must not follow the assertion pointer or touch its payload.
    std::array<uint8_t,65536> proof{};
    for(size_t i=0;i<proof.size();++i)proof[i]=uint8_t(i*29u+0x9du);
    const auto proofBefore=proof;
    const auto original=EmptyDomain(proof.data());
    auto active=original;
    CHECK(NormalizeIdentityDomain(active.data(),kIdentityResultSize,true));
    CHECK(std::memcmp(active.data()+0x20,"self",5)==0&&Get(active,0x30)==4);
    CHECK(proof==proofBefore);
    // Inspect every byte, including string capacities, opaque fingerprint storage and tail guards.
    for(size_t i=0;i<active.size();++i){
        const bool domainBytes=i>=0x20&&i<0x25;
        const bool domainLength=i>=0x30&&i<0x38;
        if(!domainBytes&&!domainLength)CHECK(active[i]==original[i]);
    }
    auto expected=original;
    const uint8_t label[5]={'s','e','l','f',0};
    for(size_t i=0;i<5;++i)expected[0x20+i]=label[i];
    Put(expected,0x30,4);
    CHECK(active==expected);
    CHECK(RejectedUnchanged(active));
    CHECK(Get(active,0x00)==reinterpret_cast<uintptr_t>(proof.data()));
    CHECK(Get(active,0x10)==883&&Get(active,0x18)==895&&Get(active,0x38)==15);
    CHECK(Get(active,0x50)==7&&Get(active,0x58)==15);
    auto larger=original;
    CHECK(NormalizeIdentityDomain(larger.data(),larger.size(),true)&&larger==expected);

    CHECK(!NormalizeIdentityDomain(nullptr,kIdentityResultSize,true));
    CHECK(!NormalizeIdentityDomain(nullptr,0,false));
    CHECK(RejectedUnchanged(original,kIdentityResultSize,false));
    for(size_t size=0;size<kIdentityResultSize;++size)CHECK(RejectedUnchanged(original,size));
    for(unsigned flag=0;flag<256;++flag)if(flag!=1){
        auto bytes=original;bytes[0x80]=uint8_t(flag);CHECK(RejectedUnchanged(bytes));
    }
    for(uint64_t capacity:{0ull,1ull,14ull,16ull,31ull,65536ull,std::numeric_limits<uint64_t>::max()}){
        auto domain=original;Put(domain,0x38,capacity);CHECK(RejectedUnchanged(domain));
        auto protocol=original;Put(protocol,0x58,capacity);CHECK(RejectedUnchanged(protocol));
    }
    for(uint64_t size:{1ull,4ull,16ull,std::numeric_limits<uint64_t>::max()}){
        auto bytes=original;Put(bytes,0x30,size);CHECK(RejectedUnchanged(bytes));
    }
    auto nonempty=original;nonempty[0x20]='x';CHECK(RejectedUnchanged(nonempty));
    Put(nonempty,0x30,1);CHECK(RejectedUnchanged(nonempty));
    auto named=original;std::memcpy(named.data()+0x20,"self",5);Put(named,0x30,4);CHECK(RejectedUnchanged(named));
    for(size_t i=0;i<8;++i){
        auto bytes=original;bytes[0x40+i]^=0x40;CHECK(RejectedUnchanged(bytes));
    }
    for(uint64_t size:{0ull,1ull,6ull,8ull,16ull,std::numeric_limits<uint64_t>::max()}){
        auto bytes=original;Put(bytes,0x50,size);CHECK(RejectedUnchanged(bytes));
    }
    for(uint64_t size:{0ull,65537ull,std::numeric_limits<uint64_t>::max()}){
        auto bytes=original;Put(bytes,0x10,size);CHECK(RejectedUnchanged(bytes));
    }
    for(uint64_t size:{1ull,65536ull}){
        auto bytes=original;Put(bytes,0x10,size);Put(bytes,0x18,65536);
        const auto before=bytes;
        CHECK(NormalizeIdentityDomain(bytes.data(),bytes.size(),true));
        CHECK(Get(bytes,0x10)==size&&Get(bytes,0x18)==65536&&proof==proofBefore);
        for(size_t i=0;i<bytes.size();++i)if(!(i>=0x20&&i<0x25)&&!(i>=0x30&&i<0x38))CHECK(bytes[i]==before[i]);
    }

    constexpr uint64_t stamp=1000;
    CHECK(IdentityWindow(true,1,1,stamp,stamp));
    CHECK(IdentityWindow(true,1,65535,stamp,stamp+kIdentityWindowMs));
    CHECK(!IdentityWindow(true,1,19146,stamp,stamp+kIdentityWindowMs+1));
    CHECK(!IdentityWindow(true,1,19146,stamp,stamp-1));
    CHECK(!IdentityWindow(false,1,19146,stamp,stamp));
    CHECK(!IdentityWindow(true,0,19146,stamp,stamp));
    CHECK(!IdentityWindow(true,1,0,stamp,stamp));
    CHECK(!IdentityWindow(true,1,65536,stamp,stamp));
    CHECK(!IdentityWindow(true,1,19146,0,0));
    CHECK(!IdentityWindow(true,1,19146,0,stamp));
    const auto max=std::numeric_limits<uint64_t>::max();
    CHECK(IdentityWindow(true,1,19146,max-10,max));
    CHECK(IdentityWindow(true,1,19146,max,max));
    CHECK(!IdentityWindow(true,1,19146,1,max));
    CHECK(!IdentityWindow(true,1,19146,max,0));
    CHECK(RejectedUnchanged(original,kIdentityResultSize,IdentityWindow(true,1,19146,stamp,stamp+kIdentityWindowMs+1)));
    std::puts("Guest identity: domain-only bytes, proof preservation, malformed buffers and confirmation lifetime passed");
}
