// Check the local-only profile handoff and pack selection in a temporary directory.
#include "local_trials.hpp"
#include "suggestion_rules.hpp"
#include "ore_reference.hpp"
#include "local_presence.hpp"
#include "menu_fit.hpp"
#include "pack_selection.hpp"
#include "catalog/module_catalog.hpp"
#include <filesystem>
#include <iostream>

#define CHECK(x) do { if(!(x)) {std::cerr << "Failed at " << __LINE__ << ": " #x "\n"; return 1;} } while(false)

int main(int argc, char** argv) {
    namespace fs=std::filesystem;
    using namespace nickel::practice;
    CHECK(BowExtra(0,100,3)==0 && BowExtra(19,100,8)==1 && BowExtra(20,100,10)==0);
    CHECK(BowExtra(5,2,10)==1 && BowExtra(4,100,3)==2 && BowExtra(6,0,4)==0);
    CHECK(Equip(false,false,0,1) && !Equip(true,false,0,1));
    CHECK(!Equip(false,false,-1,1) && !Equip(false,false,1,0) && !Equip(false,true,1,1));

    Dwell target;
    CHECK(!target.Ready(1,100,250) && !target.Ready(2,340,250));
    CHECK(!target.Ready(2,589,250) && target.Ready(2,590,250));
    CHECK(!target.Ready(0,600,0) && !target.Ready(2,610,250) && target.Ready(2,610,0));
    CHECK(Turn(40,0,120,.1f)==0 && Turn(40,.5f,120,.1f)<=9.f);
    CHECK(Turn(-10,.5f,120,.016f)<0 && Turn(-10,.5f,120,.016f)>-10.f);
    CHECK(Turn(5,1,40,.016f)>Turn(5,1,400,.016f));
    float error=90.f;
    for(int i=0;i<120;i++){error-=Turn(error,.5f,120,1.f/60.f);CHECK(error>=0);}
    CHECK(error<.01f);

    MouseBuffer input;
    input.Configure(30);
    input.Feed(1,100);input.Feed(2,105);
    CHECK(input.Sample(0,109)==1 && input.Sample(0,109)==0);
    input.Feed(4,200);CHECK(input.Sample(2,201)==2);input.Feed(8,202);
    CHECK(input.Sample(0,203)==0);
    input.Feed(15,300);CHECK(input.Sample(4,301)==7 && input.Sample(4,302)==4);
    input.Feed(3,400);CHECK(input.Sample(0,431)==0);
    input.Feed(3,500);input.Reset();CHECK(input.Sample(0,501)==0);
    input.Configure(0);input.Feed(3,600);CHECK(input.Sample(0,601)==0 && input.Sample(3,602)==3);

    using namespace nickel::ores;
    CHECK(Kind("minecraft:deepslate_diamond_ore")==0 && Kind("diamond_block")==-1);
    CHECK(Kind("lit_deepslate_redstone_ore")==7 && Kind("ancient_debris")==8);
    CHECK(Kind("nether_gold_ore")==2 && Kind("quartz_ore")==9 && Kind("stone")==-1);
    Reference ref;
    Key ore{1234,0,{-10,-60,14}};
    CHECK(ref.Observe(ore,0,true,true)==0 && ref.entries.size()==1);
    CHECK(ref.Observe(ore,-1,false,true)==-1 && ref.Observe(ore,-1,false,false)==0);
    CHECK(ref.Observe({1234,1,{-10,-60,14}},-1,false,false)==-1);
    CHECK(ref.Observe({1235,0,{-10,-60,14}},-1,false,false)==-1);
    CHECK(ref.Observe(ore,0,false,true,true)==0 && ref.Observe(ore,1,false,true,true)==-1);
    CHECK(ref.Observe(ore,-1,false,false,true)==0);
    CHECK(ref.Observe({9999,0,{-10,-60,14}},0,false,true,true)==-1);
    CHECK(ref.Observe(ore,-1,true,false)==-1 && ref.entries.empty());
    CHECK(Distance2({-1,-1,0},{2,3,0})==25 && Distance2({30000000,0,0},{-30000000,0,0})>24*24);

    const std::string alias="qa-"+std::to_string(GetCurrentProcessId());
    CHECK(Marker(0,alias).empty() && Marker(29152,"").empty());
    {
        Presence owner;
        owner.Share(29152,alias,false);CHECK(!Presence::Visible(29152,alias));
        owner.Share(29152,alias,true);CHECK(Presence::Visible(29152,alias));
        CHECK(!Presence::Visible(29153,alias) && !Presence::Visible(29152,"different"));
        owner.Share(29153,alias,true);CHECK(!Presence::Visible(29152,alias));
        owner.Share(29153,alias,false);CHECK(!Presence::Visible(29153,alias));
        owner.Share(29152,alias,true);
    }
    CHECK(!Presence::Visible(29152,alias));

    using namespace nickel::trials;
    using namespace nickel::packs;
    CHECK(nickel::menu::WorldSeconds(0)==21600 && nickel::menu::WorldSeconds(18000)==0 && nickel::menu::WorldSeconds(30000)==43200);
    CHECK(ScopeOf(false,true,"127.0.0.1")==Scope::Other);
    CHECK(ScopeOf(true,false,"127.0.0.1.example")==Scope::Other);
    CHECK(ScopeOf(true,false,"192.168.1.2")==Scope::Other);
    CHECK(ScopeOf(true,false,"::1")==Scope::Loopback);
    CHECK(ScopeOf(true,false,"127.0.0.1")==Scope::Loopback);
    CHECK(ScopeOf(true,true,"")==Scope::Solo);
    CHECK(Pause(Scope::Solo,true,false));
    CHECK(!Pause(Scope::Other,true,true));
    CHECK(!Pause(Scope::Solo,false,true));
    CHECK(!Pause(Scope::Loopback,true,false));
    CHECK(Pause(Scope::Loopback,true,true));

    const auto dir=fs::temp_directory_path()/("Nickel-local-"+std::to_string(GetCurrentProcessId()));
    CHECK(fs::create_directory(dir));
    Profile p;
    const auto path=dir/"test-profile.properties";
    p.Update(Scope::Other,19132,15,"Android",dir.wstring(),101);
    CHECK(!p.active && !fs::exists(path));
    p.Update(Scope::Solo,0,15,"Android",dir.wstring(),102);
    CHECK(p.active && !p.saved && !fs::exists(path));
    p.Update(Scope::Loopback,19132,15,"Android",dir.wstring(),103);
    CHECK(p.saved && fs::exists(path));
    const auto first=p.labels;
    CHECK(first.find("device=TEST-D-")!=std::string::npos && first.find("platform=Android")!=std::string::npos);
    if(argc==2) fs::copy_file(path,argv[1],fs::copy_options::overwrite_existing);
    p.Update(Scope::Loopback,19132,15,"Android",dir.wstring(),3105);
    CHECK(p.saved && p.labels==first);
    p.Update(Scope::Loopback,19132,1,"",dir.wstring(),3106);
    CHECK(p.labels.find("device=TEST-D-")==0 && p.labels.find("model=")==std::string::npos && p.labels.find("platform=")==std::string::npos);
    p.Update(Scope::Other,0,0,"",dir.wstring(),3107);
    CHECK(!p.saved && !p.active);
    std::string raw;
    bool missing=false;
    CHECK(ReadSelection(path.wstring(),raw,missing) && raw=="version=0\n");
    const auto file=(dir/"packs.json").wstring();
    Value entries;
    const std::string data=R"([{"pack_id":"aaaaaaaa-bbbb-cccc-dddd-eeeeeeeeeeee","subpack":"night","version":[1,2,3],"custom":true}])";
    CHECK(Selection("\xef\xbb\xbf"+data,entries) && entries.At(0)["custom"].AsBool());
    CHECK(!Selection("[{",entries) && !Selection("{}",entries));
    CHECK(!Selection("[{}]",entries) && !Selection("[{\"pack_id\":\"x\"}]",entries));
    CHECK(ReadSelection(file,raw,missing) && missing);
    CHECK(Replace(file,raw,true,data));
    CHECK(!Replace(file,raw,true,"[]"));
    CHECK(!Replace(file,"[]",false,"[]"));
    CHECK(!Replace(file,data,false,"not-json"));
    CHECK(ReadSelection(file,raw,missing) && raw==data && !missing);
    CHECK(Replace(file,raw,false,"[]"));
    CHECK(ReadSelection(file,raw,missing) && raw=="[]");
    fs::remove(file); fs::remove(path); fs::remove(dir);
    for(const auto& m:overlay::modules) for(const auto& s:m.settings)
        if(s.kind=="number"||s.kind=="range")
            CHECK(s.minimum<=s.number && s.number<=s.maximum && s.step>0);
    std::cout<<"Local profile, scope, pack file and slider checks passed\n";
}
