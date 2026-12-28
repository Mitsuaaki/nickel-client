// Reject instruction corruption and verify the reversible guest eligibility branch.
#include <nickel/guest_join.hpp>
#include "../native/guest_server_info.hpp"
#include <cstdio>
#include <string>
using namespace nickel::guest;
#define CHECK(expr) do{if(!(expr)){std::fprintf(stderr,"Guest join check failed at %d: %s\n",__LINE__,#expr);return 1;}}while(false)
int main() {
    for(auto account:{AccountState::Unknown,AccountState::SignedIn})
        for(uint8_t online:{uint8_t(0),uint8_t(1)})for(uint8_t guest:{uint8_t(0),uint8_t(1)})
            CHECK(!CanProbeSelfSigned(true,"127.0.0.1",19146,online,guest,0,account));
    CHECK(CanProbeSelfSigned(true,"127.0.0.1",19146,1,0,0,AccountState::SignedOut));
    CHECK(CanProbeSelfSigned(true,"127.0.0.1",19146,1,1,0,AccountState::SignedOut));
    CHECK(CanProbeSelfSigned(true,"127.0.0.1",19146,0,1,0,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(false,"127.0.0.1",19146,0,1,0,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(true,"127.0.0.1",0,0,1,0,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(true,"127.0.0.1",65536,0,1,0,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(true,"127.0.0.1",19146,0,1,1,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(true,"127.0.0.1",19146,2,1,0,AccountState::SignedOut));
    CHECK(!CanProbeSelfSigned(true,"127.0.0.1",19146,0,2,0,AccountState::SignedOut));
    for(const auto host:{"localhost","mine-lan","example.org","mc.example.org","MC.Example.ORG.",
                         "127.0.0.1.example","192.168.0.1","10.204.31.3","1.1.1.1","xn--e1afmkfd.xn--p1ai",
                         "::ffff:192.168.0.1","::1","2001:db8::1","fd00:ab:cd::42","2001:db8:0:1:2:3:4:5"}){
        CHECK(IsServerHost(host));
        CHECK(CanProbeSelfSigned(true,host,19146,0,1,0,AccountState::SignedOut));
        CHECK(CanProbeSelfSigned(true,host,19146,1,1,0,AccountState::SignedOut));
    }
    for(const auto host:{"",".","..","example..org","-server.example","server-.example","_minecraft.example",
                         "example.org:19132","example.org/path","example.org?x=1","example.org#fragment","user@example.org",
                         "http://example.org","https://example.org","//example.org","example.org\\path",
                         " example.org","example.org ","example.org\t","example.org\r\nHost:x","[::1]","[::1]:19132",
                         "fe80::1%12","fe80::1%25eth0","127.0.0.1:19132","127.1","2130706433","0x7f000001",
                         "0x7f.0.0.1","0177.0.0.1","127.00.0.1","256.1.2.3","1.2.3.4.5","1.2.3.4.",
                         ":1","1:",":::1","1::2::3","2001:db8:1:2:3:4:5:6:7","1:2:3:4:5:6:7",
                         "1:2:3:4:5:6::192.0.2.1","::ffff:192.0.2.1:80","::ffff:192.0.2.999","::ffff:192.0.02.1",
                         "gggg::1","12345::1","example%2eorg","example%00.org","example;cmd","example\".org"}){
        CHECK(!IsServerHost(host));
        CHECK(!CanProbeSelfSigned(true,host,19146,0,1,0,AccountState::SignedOut));
    }
    CHECK(!IsServerHost(std::string_view("good.org\0.bad",13)));
    CHECK(!IsServerHost(std::string("bad\x7f.org")));
    CHECK(!IsServerHost(std::string("bad\x80.org")));
    for(unsigned byte=0;byte<256;++byte){
        std::string host="a";host.push_back(char(byte));host+="b.example";
        const bool valid=(byte>='0'&&byte<='9')||(byte>='a'&&byte<='z')||
                         (byte>='A'&&byte<='Z')||byte=='-'||byte=='.';
        CHECK(IsServerHost(host)==valid);
    }
    CHECK(IsServerHost(std::string(63,'a')+".org"));
    CHECK(!IsServerHost(std::string(64,'a')+".org"));
    const std::string maximum=std::string(63,'a')+"."+std::string(63,'b')+"."+std::string(63,'c')+"."+std::string(61,'d');
    CHECK(maximum.size()==253&&IsServerHost(maximum)&&IsServerHost(maximum+"."));
    CHECK(!IsServerHost(maximum+"e")&&!IsServerHost(maximum+"e."));
    for(const auto host:{"0.0.0.0","127.0.0.1","192.168.0.102","255.255.255.255"})CHECK(IsIPv4Host(host));
    for(const auto host:{"127.1","01.2.3.4","1.2.3.256","1.2.3.4.","example.org","::1"})CHECK(!IsIPv4Host(host));
    for(const auto host:{"::","::1","2001:db8::","1:2:3:4:5:6:7:8","1:2:3:4:5:6:192.0.2.1","::ffff:192.0.2.1"})CHECK(IsIPv6Host(host));
    for(const auto host:{":",":::","1:2:3:4:5:6:7::8","::1::","[::1]","127.0.0.1",""})CHECK(!IsIPv6Host(host));
    CHECK(CanProbeSelfSigned(true,"example.org",1,0,0,0,AccountState::SignedOut));
    CHECK(CanProbeSelfSigned(true,"example.org",65535,0,1,0,AccountState::SignedOut));
    for(unsigned value=2;value<256;++value){
        CHECK(!CanProbeSelfSigned(true,"example.org",19132,uint8_t(value),1,0,AccountState::SignedOut));
        CHECK(!CanProbeSelfSigned(true,"example.org",19132,0,uint8_t(value),0,AccountState::SignedOut));
    }
    for(unsigned value=1;value<256;++value)CHECK(!CanProbeSelfSigned(true,"example.org",19132,0,1,uint8_t(value),AccountState::SignedOut));
    CHECK(ServerOffersOffline(R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true})"));
    CHECK(ServerOffersSelfSigned(R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":true})"));
    CHECK(ServerOffersSelfSigned(R"({"name":"Native server","players":1,"protocol":2259,"onlineAuth":false,"selfSignedAuth":true})"));
    CHECK(!ServerOffersSelfSigned(std::string(4097,' ')+R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true})"));
    CHECK(!ServerOffersSelfSigned(R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true,"extra":[[[[[1]]]]]})"));
    for(const auto invalid:{R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":false})",
                           R"({"protocol":2259,"onlineAuth":true,"selfSignedAuth":false})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":"true"})",
                           R"({"protocol":2259,"onlineAuth":"false","selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":1,"selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":1})",
                           R"({"protocol":2259,"selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":false})",
                           R"({"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":2258,"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":"2259","onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":2259.5,"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":true,"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true,"selfSignedAuth":false})",
                           R"({"protocol":2259,"onlineAuth":true,"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":2258,"protocol":2259,"onlineAuth":false,"selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true,"\u0073elfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":null,"selfSignedAuth":true})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":null})",
                           R"({"protocol":2259,"onlineAuth":false,"selfSignedAuth":true,})",
                           "{}","[]","not json"})CHECK(!ServerOffersOffline(invalid));
    const uint16_t version[4]={1,26,71,1};
    CHECK(Version(version)&&!Version(nullptr));
    for(size_t i=0;i<4;++i){auto changed=std::array<uint16_t,4>{{1,26,71,1}};++changed[i];CHECK(!Version(changed.data()));}
    CHECK((kWindow+kBranch)%2==0);
    CHECK(Inspect(nullptr,kContext.size())==State::Unknown);
    CHECK(Inspect(kContext.data(),kContext.size()-1)==State::Unknown);
    CHECK(Inspect(kContext.data(),kContext.size()+1)==State::Unknown);
    CHECK(Inspect(kContext.data(),kContext.size())==State::Original);
    auto active=kContext;
    for(size_t i=0;i<2;++i)active[kBranch+i]=kAllow[i];
    CHECK(Inspect(active.data(),active.size())==State::Allowed);
    // Include changed branch targets and partially written instruction pairs.
    for(const auto& accepted:{kContext,active})for(size_t i=0;i<accepted.size();++i)
        for(unsigned b=0;b<256;++b) {
            auto bytes=accepted;bytes[i]=uint8_t(b);
            CHECK(Inspect(bytes.data(),bytes.size())==(b==accepted[i]?
                  Inspect(accepted.data(),accepted.size()):State::Unknown));
        }
    for(size_t i=0;i<2;++i)active[kBranch+i]=kOriginal[i];
    CHECK(active==kContext&&Inspect(active.data(),active.size())==State::Original);
    std::puts("Guest join: version, bounds, instruction corruption and restoration checks passed");
}
