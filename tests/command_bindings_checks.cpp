// Exercise command edges, focus loss and transient module states without sending input.
#include "command_bindings.hpp"
#include <cstdio>
#define CHECK(test) do{ if(!(test)){ std::fprintf(stderr,"Binding check failed at %d: %s\n",__LINE__,#test);return 1; } }while(false)

int main(){
    using namespace nickel::bind;
    Command home{'H',Mode::Toggle,"/home",""};
    CHECK(home.edge(true,7)=="/home"&&home.edge(true,7).empty()&&home.edge(false,7).empty());
    CHECK(home.edge(true,7)=="/home");
    Command pair{'J',Mode::Toggle,"&xp start","&xp stop"};
    CHECK(pair.edge(true,1)=="&xp start"&&pair.edge(false,1).empty());
    CHECK(pair.edge(true,1)=="&xp stop"&&pair.edge(true,2)=="&xp start");
    pair.mode=Mode::Hold;pair.reset();
    CHECK(pair.edge(true,3)=="&xp start"&&pair.edge(false,3)=="&xp stop");
    CHECK(pair.edge(true,3)=="&xp start"&&pair.edge(false,4).empty());
    pair.mode=Mode::HoldOff;
    CHECK(pair.edge(true,4)=="&xp stop"&&pair.edge(false,4)=="&xp start");
    home.mode=Mode::HoldOff;
    CHECK(home.edge(true,8).empty()&&home.edge(false,8)=="/home");
    CHECK(!valid("")&&!valid("hello")&&!valid("/")&&!valid("& ")&&!valid("/home\n/list"));
    CHECK(normalize("&help")==".help"&&normalize(".help")==".help"&&normalize("/home")=="/home");
    CHECK(valid(".help")&&!valid(".")&&!valid("&"));
    Request queued{"/home",100,7};
    CHECK(queued.allowed(7,130)&&!queued.allowed(7,601));
    CHECK(!queued.allowed(0,120)&&!queued.allowed(8,120));
    std::vector<Command> saved;
    home.first=u8"/warp \u0441\u043f\u0430\u0432\u043d";
    CHECK(decode(encode({home,pair}),saved)&&saved.size()==2&&saved[0].first==home.first);
    CHECK(saved[1].mode==Mode::HoldOff&&saved[1].key=='J'&&saved[1].second==pair.second&&!saved[1].pressed);
    CHECK(!decode(encode({home,home}),saved)&&!decode("{}",saved)&&!decode("[null]",saved));
    Modules bindings;
    CHECK(bindings.legacy("zoom")&&bindings.legacy("player_list")&&bindings.legacy("jetpack"));
    bool a=false,b=true;
    auto restore=[&](const std::string& id,bool value){(id=="a"?a:b)=value;};
    bindings.modes["a"]=Mode::Hold;bindings.modes["b"]=Mode::HoldOff;
    CHECK(!bindings.press("a",'A',2,a)&&a&&!bindings.press("b",'B',2,b)&&!b);
    CHECK(!bindings.press("a",'A',2,a));
    bindings.release('A',restore);CHECK(!a&&!b);
    bindings.release(0,restore);CHECK(!a&&b&&bindings.held.empty());
    bindings.modes["zoom"]=Mode::Toggle;
    CHECK(!bindings.legacy("zoom")&&bindings.press("zoom",'Z',5,a)&&a);
    CHECK(bindings.press("zoom",'Z',5,a)&&!a);
    return 0;
}
