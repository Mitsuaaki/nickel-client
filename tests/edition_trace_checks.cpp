// Diagnostics must observe the original packet once, preserve it and survive cancellation by another feature.
#include "edition_connection_trace.hpp"
#include <array>
#include <string>
#include <vector>
#include <cstdio>
using namespace game;
static int id=5;
static int getId(uintptr_t){return id;}
static std::vector<std::string> lines;
static void logLine(const char* line){lines.emplace_back(line);}
static bool hold(void*){return true;}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"Connection trace line %d: %s\n",__LINE__,#x);return 1;}}while(false)
int main(){
    auto& ef=EditionFaker();ef.enabled=true;ef.state=1;ef.logins=7;ef.log=logLine;
    alignas(16) std::array<unsigned char,0x100> bytes{};
    const uintptr_t table[]={0,reinterpret_cast<uintptr_t>(getId)};
    *reinterpret_cast<const uintptr_t**>(bytes.data())=table;
    *reinterpret_cast<int*>(bytes.data()+0x30)=55;
    bytes[0x34]=0;bytes[0x78]=0;
    std::string reason="Touch input only\nplease",filtered="short";
    std::memcpy(bytes.data()+0x38,&reason,sizeof(reason));
    std::memcpy(bytes.data()+0x58,&filtered,sizeof(filtered));
    const auto original=bytes;
    struct Shared {uintptr_t object,control;} shared{reinterpret_cast<uintptr_t>(bytes.data()),0};
    receiveEditionTrace=EditionConnectionTrace;
    receiveLag=hold;
    CHECK(ReceiveFilter(&shared));
    CHECK(lines.size()==1&&lines[0].find("reason=55")!=std::string::npos);
    CHECK(lines[0].find("login=7")!=std::string::npos&&lines[0].find("Touch input only?please")!=std::string::npos);
    CHECK(lines[0].find('\n')==std::string::npos&&original==bytes);
    for(int packet:{0x55,0x0b,0x9c}){
        id=packet;EditionConnectionTrace(shared.object);CHECK(lines.back().find("login=7")!=std::string::npos);
    }
    CHECK(lines.size()==4&&lines[1].find("Transfer")!=std::string::npos);
    const auto size=lines.size();
    for(int packet:{0x90,0x09,0x1e,0x13}){id=packet;EditionConnectionTrace(shared.object);}
    CHECK(lines.size()==size&&original==bytes);
    id=5;bytes[0x78]=255;EditionConnectionTrace(shared.object);
    CHECK(lines.back().find("not supplied")!=std::string::npos);
    ef.enabled=false;EditionConnectionTrace(shared.object);CHECK(lines.size()==size+1);
    ef.enabled=true;ef.state=-1;EditionConnectionTrace(shared.object);CHECK(lines.size()==size+1);
    char unsafe[]="test\r\n\x1b\x7f";
    CleanEditionText(unsafe);CHECK(std::string(unsafe)=="test    ");
    std::puts("Connection diagnostics: original packet, ordering, disabled state and filtered text passed");
}
