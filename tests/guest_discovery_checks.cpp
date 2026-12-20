// Exercise the real capability decision with a recording fetcher and no socket access.
#include "game_guest_join.hpp"
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

using nickel::net::Error;
using nickel::net::Response;
#define CHECK(expr) do{if(!(expr)){std::fprintf(stderr,"Guest discovery check failed at %d: %s\n",__LINE__,#expr);return 1;}}while(false)

static constexpr const char* kOffline=R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true})";
static constexpr const char* kBoth=R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":true})";
static Response Reply(Error error=Error::None,int status=200,std::string body=kBoth){
    Response response;response.error=error;response.status=status;response.body=std::move(body);return response;
}
static game::GuestEndpoint Endpoint(const char* host,uint32_t port){
    game::GuestEndpoint endpoint;std::memcpy(endpoint.host.data(),host,std::strlen(host)+1);endpoint.port=port;return endpoint;
}
struct Call {game::GuestEndpoint endpoint;std::string scheme;};
struct RecordingFetch {
    std::vector<Response> replies;
    std::vector<Call> calls;
    bool overrun=false;
    Response operator()(const game::GuestEndpoint& endpoint,const char* scheme){
        calls.push_back({endpoint,scheme});
        if(calls.size()>replies.size()){overrun=true;return Reply(Error::BadRequest,0,{});}
        return replies[calls.size()-1];
    }
};
static bool Scenario(const game::GuestEndpoint& endpoint,std::vector<Response> replies,bool accepted,size_t callCount){
    RecordingFetch fetch{std::move(replies)};
    const auto original=endpoint;
    const bool actual=game::GuestProbeServerWith(endpoint,fetch);
    if(actual!=accepted||fetch.overrun||fetch.calls.size()!=callCount||!(endpoint==original)){
        std::fprintf(stderr,"Discovery result=%d expected=%d calls=%zu expected=%zu first_error=%u first_status=%d\n",
                     int(actual),int(accepted),fetch.calls.size(),callCount,unsigned(fetch.replies[0].error),fetch.replies[0].status);
        return false;
    }
    for(size_t i=0;i<fetch.calls.size();++i){
        if(!(fetch.calls[i].endpoint==original)||fetch.calls[i].scheme!=(i==0?"https":"http"))return false;
    }
    return true;
}

static int AccountStatusChecks(){
    using nickel::guest::AccountState;
    using namespace game::guest_account71;
    std::array<uint8_t,0xf00> client{};
    std::array<uint8_t,0x500> clientTable{};
    std::array<uint8_t,0x400> profile{};
    std::array<uint8_t,0x100> profileTable{};
    const uintptr_t image=0x10000000;
    const auto at=reinterpret_cast<uintptr_t>(client.data());
    const auto owner=reinterpret_cast<uintptr_t>(profile.data());
    auto store=[](auto& bytes,size_t offset,uintptr_t value){std::memcpy(bytes.data()+offset,&value,sizeof(value));};
    store(client,0,reinterpret_cast<uintptr_t>(clientTable.data()));
    store(clientTable,kClientProfileSlot,image+kProfileAccessor);
    store(client,kClientProfile,owner);
    store(profile,0,reinterpret_cast<uintptr_t>(profileTable.data()));
    store(profileTable,kProfileQuerySlot,image+kProfileQuery);
    store(profile,kProfileProvider,1);
    uint8_t state=0;unsigned calls=0;bool arguments=true;
    auto query=[&](uintptr_t subject,uint32_t provider){++calls;arguments&=subject==owner&&provider==kMicrosoftProvider;return state;};
    CHECK(game::GuestReadAccountWith(at,image,query)==AccountState::SignedOut);
    state=1;CHECK(game::GuestReadAccountWith(at,image,query)==AccountState::SignedIn);
    state=2;CHECK(game::GuestReadAccountWith(at,image,query)==AccountState::Unknown);
    CHECK(calls==3&&arguments);
    store(profileTable,kProfileQuerySlot,image+kProfileQuery+1);
    CHECK(game::GuestReadAccountWith(at,image,query)==AccountState::Unknown&&calls==3);
    store(profileTable,kProfileQuerySlot,image+kProfileQuery);
    auto changed=[&](uintptr_t,uint32_t){store(client,kClientProfile,0);return uint8_t(0);};
    CHECK(game::GuestReadAccountWith(at,image,changed)==AccountState::Unknown);
    CHECK(game::GuestReadAccountWith(at,image,query)==AccountState::Unknown&&calls==3);
    CHECK(game::GuestReadAccountWith(1,image,query)==AccountState::Unknown);
    return 0;
}
int main(){
    CHECK(AccountStatusChecks()==0);
    // Signed-out profiles may use a permitted guest route despite a cached online discovery flag.
    {
        std::array<uint8_t,0x800> client{};
        const uint16_t network=1;const uint32_t port=19132;
        std::memcpy(client.data()+0x708,&network,sizeof(network));
        std::memcpy(client.data()+0x7ac,&port,sizeof(port));
        const std::string peer="127.0.0.1";
        std::memcpy(client.data()+0x728,&peer,sizeof(peer));
        const auto self=reinterpret_cast<uintptr_t>(client.data())+0xa0;
        std::array<uint8_t,0x20> info{};
        unsigned calls=0;
        auto offersGuests=[&](const game::GuestEndpoint& endpoint){++calls;return endpoint.port==port;};
        auto account=nickel::guest::AccountState::SignedIn;
        auto readAccount=[&](uintptr_t){return account;};
        game::guestSelfSigned=true;
        for(auto status:{nickel::guest::AccountState::Unknown,nickel::guest::AccountState::SignedIn})
        for(uint8_t online:{uint8_t(0),uint8_t(1)})for(uint8_t guest:{uint8_t(0),uint8_t(1)}){
            account=status;info[0]=online;info[1]=guest;
            const auto before=info;
            uint16_t flags{};game::GuestEndpoint confirmed;
            CHECK(!game::GuestPermittedSetupWith(self,reinterpret_cast<uintptr_t>(info.data()),&flags,&confirmed,offersGuests,readAccount));
            CHECK(calls==0&&info==before&&uint8_t(flags)==online);
        }
        account=nickel::guest::AccountState::SignedOut;info[0]=1;info[1]=0;
        uint16_t flags{};game::GuestEndpoint confirmed;
        CHECK(game::GuestPermittedSetupWith(self,reinterpret_cast<uintptr_t>(info.data()),&flags,&confirmed,offersGuests,readAccount));
        CHECK(calls==1&&flags==1&&confirmed.port==port);
        CHECK(std::string(confirmed.host.data())==peer);
        auto signsIn=[&](const game::GuestEndpoint&){account=nickel::guest::AccountState::SignedIn;return true;};
        CHECK(!game::GuestPermittedSetupWith(self,reinterpret_cast<uintptr_t>(info.data()),&flags,&confirmed,signsIn,readAccount));
        account=nickel::guest::AccountState::SignedOut;
        auto changesFlags=[&](const game::GuestEndpoint&){info[1]=1;return true;};
        CHECK(!game::GuestPermittedSetupWith(self,reinterpret_cast<uintptr_t>(info.data()),&flags,&confirmed,changesFlags,readAccount));
        auto rejectsGuests=[](const game::GuestEndpoint&){return false;};
        CHECK(!game::GuestPermittedSetupWith(self,reinterpret_cast<uintptr_t>(info.data()),&flags,&confirmed,rejectsGuests,readAccount));
        game::guestSelfSigned=false;
    }
    // HTTPS approval returns immediately; even an available HTTP reply must remain unused.
    for(const auto endpoint:{Endpoint("selected.example.org",19132),Endpoint("192.168.0.102",19146),
                             Endpoint("2001:db8::42",65535),Endpoint("localhost",1)}){
        CHECK(Scenario(endpoint,{Reply(Error::None,200,kOffline),Reply()},true,1));
        CHECK(Scenario(endpoint,{Reply(Error::None,200,kBoth),Reply()},true,1));
        for(const auto failure:{Error::Tls,Error::Connect,Error::Network,Error::Timeout,Error::Cancelled}){
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,200,kOffline)},true,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,200,kBoth)},true,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,200,R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":false})")},false,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,200,"not JSON")},false,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::Connect,0,{})},false,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,302,kBoth)},false,2));
            CHECK(Scenario(endpoint,{Reply(failure,0,{}),Reply(Error::None,403,kBoth)},false,2));
        }
    }
    const auto endpoint=Endpoint("selected.example.org",19132);
    for(const auto body:{R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":false})",
                         R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":false})",
                         R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":"true"})",
                         R"({"protocol":2259,"onlineAuth":"true","selfSignedAuth":true})",
                         R"({"protocol":2259,"selfSignedAuth":true})",
                         R"({"protocol":2259,"onlineAuth":true})",
                         R"({"protocol":2258,"onlineAuth":true,"selfSignedAuth":true})",
                         R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":false,"selfSignedAuth":true})",
                         R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":true,})",
                         "not JSON","","{}","[]"}){
        CHECK(Scenario(endpoint,{Reply(Error::None,200,body),Reply()},false,1));
    }
    CHECK(Scenario(endpoint,{Reply(Error::None,200,std::string(4097,' ')+kBoth),Reply()},false,1));
    for(int status:{0,204,301,302,307,308,400,403,404,429,500,503}){
        const auto body=status==204?"":kBoth;
        CHECK(Scenario(endpoint,{Reply(Error::None,status,body),Reply()},false,1));
    }
    for(const auto error:{Error::BadUrl,Error::HostNotAllowed,Error::BadRequest,Error::TooLarge,
                          Error::RedirectRefused,Error::TooManyRedirects,Error::NotEventStream,Error::StreamFailed}){
        CHECK(Scenario(endpoint,{Reply(error,0,{}),Reply()},false,1));
        CHECK(Scenario(endpoint,{Reply(error,200,kBoth),Reply()},false,1));
    }
    // A received HTTPS response must not be bypassed when reading its body later fails.
    for(const auto error:{Error::Network,Error::Timeout,Error::Cancelled})for(int status:{200,302,403,500}){
        CHECK(Scenario(endpoint,{Reply(error,status,{}),Reply()},false,1));
    }
    std::puts("Guest discovery: same endpoint, HTTPS decisions, guarded HTTP fallback and no-downgrade checks passed");
}
