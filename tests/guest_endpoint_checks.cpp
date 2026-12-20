// Exercise the real guarded native endpoint reader with short and heap-backed host strings.
#include "guest_endpoint.hpp"
#include <array>
#include <cstdio>
#include <string>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"Guest endpoint line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(){
    std::array<uint8_t,0x800> client{};
    const uint16_t network=1;const uint32_t port=19132;
    std::memcpy(client.data()+0x708,&network,2);std::memcpy(client.data()+0x7ac,&port,4);
    const auto at=reinterpret_cast<uintptr_t>(client.data());
    game::GuestEndpoint selected;
    for(std::string host:{"127.0.0.1","localhost","PLAY.Example.TEST","a-long-native-server-host.example.test","2001:DB8::1"}){
        std::memcpy(client.data()+0x728,&host,sizeof(host));
        CHECK(game::GuestReadEndpoint(at,&selected));CHECK(selected.port==port);
        for(char& c:host)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
        CHECK(std::string(selected.host.data())==host);
        auto different=selected;++different.port;CHECK(!(different==selected));
        different=selected;different.host[0]='x';CHECK(!(different==selected));
        CHECK(!game::GuestReadEndpoint(at,nullptr));
    }
    for(std::string invalid:{"","user@server.test","server.test/path","server.test:19132","bad\r\nhost"}){
        std::memcpy(client.data()+0x728,&invalid,sizeof(invalid));CHECK(!game::GuestReadEndpoint(at,&selected));
    }
    std::string valid="server.example.test";std::memcpy(client.data()+0x728,&valid,sizeof(valid));
    {
        for(std::string peer:{"127.0.0.1","127.0.0.2","::1","0:0:0:0:0:0:0:1"}){
            std::memcpy(client.data()+0x728,&peer,sizeof(peer));
            for(std::string label:{"19146","Local server","unrelated.example.test"}){
                std::memcpy(client.data()+0x788,&label,sizeof(label));
                CHECK(game::GuestReadEndpoint(at,&selected));
                CHECK(std::string(selected.host.data())==peer);
                CHECK(std::string(selected.peer.data())==peer);
                CHECK(selected.port==port);
            }
        }
        std::memset(client.data()+0x788,0,sizeof(std::string));
    }
    {
        std::string peer="192.0.2.10",authority="PLAY.Example.TEST";
        std::memcpy(client.data()+0x728,&peer,sizeof(peer));std::memcpy(client.data()+0x788,&authority,sizeof(authority));
        CHECK(game::GuestReadEndpoint(at,&selected));CHECK(std::string(selected.host.data())=="play.example.test");
        CHECK(std::string(selected.peer.data())==peer);
        auto different=selected;different.peer[0]='x';CHECK(!(different==selected));
        std::string invalid="user@other.test";std::memcpy(client.data()+0x788,&invalid,sizeof(invalid));
        CHECK(!game::GuestReadEndpoint(at,&selected));
        std::memset(client.data()+0x788,0,sizeof(std::string));
    }
    std::memcpy(client.data()+0x728,&valid,sizeof(valid));
    client[0x708]=0;CHECK(!game::GuestReadEndpoint(at,&selected));client[0x708]=1;
    uint32_t invalidPort=0;std::memcpy(client.data()+0x7ac,&invalidPort,4);CHECK(!game::GuestReadEndpoint(at,&selected));
    invalidPort=65536;std::memcpy(client.data()+0x7ac,&invalidPort,4);CHECK(!game::GuestReadEndpoint(at,&selected));
    std::memcpy(client.data()+0x7ac,&port,4);
    uint64_t badSize=256;std::memcpy(client.data()+0x738,&badSize,8);CHECK(!game::GuestReadEndpoint(at,&selected));
    CHECK(!game::GuestReadEndpoint(0,&selected));CHECK(!game::GuestReadEndpoint(1,&selected));
    std::puts("Guest endpoint: native SSO/heap/DNS/IP, port changes and invalid memory passed");
}
