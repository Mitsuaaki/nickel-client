// Exercise command edges, focus loss and transient module states without sending input.
#include "command_bindings.hpp"
#include <cstdio>
#define CHECK(test) do{ if(!(test)){ std::fprintf(stderr,"Binding check failed at %d: %s\n",__LINE__,#test);return 1; } }while(false)

int main(){
    using namespace nickel::bind;
    const auto press=[](Command& c,bool down,uint64_t epoch)->std::string{
        const auto req=c.edge(down,epoch,100);
        return req.allowed(epoch,100)?req.take():"";
    };
    Command home{'H',Mode::Toggle,"/home",""};
    CHECK(press(home,true,7)=="/home"&&press(home,true,7).empty()&&press(home,false,7).empty());
    CHECK(press(home,true,7)=="/home");
    Command pair{'J',Mode::Toggle,".path pause",".path resume"};
    CHECK(press(pair,true,1)==".path pause"&&press(pair,false,1).empty());
    CHECK(press(pair,true,1)==".path resume"&&press(pair,true,2)==".path pause");
    pair.interrupt();
    CHECK(press(pair,true,3)==".path resume");
    pair.reset();
    CHECK(press(pair,true,4)==".path pause"&&press(pair,false,4).empty());
    CHECK(press(pair,true,5)==".path resume");
    pair.reset();
    auto stale=pair.edge(true,6,10);
    CHECK(!stale.allowed(7,11)&&!stale.allowed(6,511));
    CHECK(press(pair,true,7)==".path pause");
    std::vector<Command> keys{home,pair};
    CHECK(commandKey(keys,'J')&&!commandKey(keys,'J',&keys[1]));
    CHECK(!commandKey(keys,0)&&!commandKey(keys,'X'));
    CHECK(mappedKey({{"zoom",'J'}},'J')&&!mappedKey({{"zoom",'J'}},'K'));
    pair.mode=Mode::Hold;pair.reset();
    CHECK(press(pair,true,3)==".path pause"&&press(pair,false,3)==".path resume");
    CHECK(press(pair,true,3)==".path pause"&&press(pair,false,4).empty());
    pair.mode=Mode::HoldOff;
    CHECK(press(pair,true,4)==".path resume"&&press(pair,false,4)==".path pause");
    home.mode=Mode::HoldOff;
    CHECK(press(home,true,8).empty()&&press(home,false,8)=="/home");
    CHECK(!valid("")&&!valid("hello")&&!valid("/")&&!valid(".")&&!valid("/home\n/list"));
    for(char prefix=' ';prefix<127;++prefix){
        const auto line=std::string(1,prefix)+"help";
        const bool supported=prefix=='/'||prefix=='.';
        CHECK(valid(line)==supported);
        Command bound{'K',Mode::Toggle,line,""};
        CHECK(press(bound,true,1)==(supported?line:""));
    }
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
