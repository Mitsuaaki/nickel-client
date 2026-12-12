// Check the local-only profile handoff and pack selection in a temporary directory.
#include "local_trials.hpp"
#include "menu_fit.hpp"
#include "pack_selection.hpp"
#include "generated_catalog.hpp"
#include <filesystem>
#include <iostream>

#define CHECK(x) do { if(!(x)) {std::cerr << "Failed at " << __LINE__ << ": " #x "\n"; return 1;} } while(false)

int main(int argc, char** argv) {
    namespace fs=std::filesystem;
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
