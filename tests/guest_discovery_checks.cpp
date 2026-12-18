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

int main(){
    // HTTPS approval returns immediately; even an available HTTP reply must remain unused.
    for(const auto endpoint:{Endpoint("selected.example.org",19132),Endpoint("192.168.1.25",19146),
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
