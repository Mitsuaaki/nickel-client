// Exercise every account transition without contacting a user service or opening a system dialog.
#include <nickel/account_actions.hpp>
#include <nickel/account_input.hpp>
#include <cstdio>
using namespace nickel::accounts;
#define CHECK(test) do{if(!(test)){std::fprintf(stderr,"Account check failed at %d: %s\n",__LINE__,#test);return 1;}}while(false)
struct FakeProvider {
    bool safe=true,loseFocus=false,app=true;
    int reads=0,picks=0,exits=0,opens=0;
    Report local{State::Ready,{"Alex",10,false}},selection{State::Ready,{"Sam",11,false}};
    bool permitted()const{return safe;}
    Report current(){++reads;if(loseFocus)safe=false;return local;}
    Report pick(){++picks;return selection;}
    Report openXbox(State result){++opens;return {app?result:State::XboxUnavailable};}
    Report signOut(const Profile&){++exits;return {State::ConfirmedSignOut};}
};
int main(){
    for(const char* screen:{"hud_screen","pause_screen","chat_screen","inventory_screen","disconnect_screen",
                           "world_loading_progress_screen","toast_screen","anvil_screen","unknown",""})
        CHECK(!allowed(true,false,true,screen));
    for(auto screen:{"start_screen","settings_screen","account_screen","options_screen","profile_screen"}){
        CHECK(allowed(true,false,true,screen));
        CHECK(!allowed(false,false,true,screen)&&!allowed(true,true,true,screen)&&!allowed(true,false,false,screen));
    }
    SurfaceTracker screen;
    CHECK(screen.current()==Route::None);
    screen.observe("start_screen");
    for(auto pass:{"toast_screen","debug_screen",""})screen.observe(pass);
    CHECK(screen.current()==Route::Title);
    screen.observe("settings_screen");CHECK(screen.current()==Route::Settings);
    screen.observe("chat_screen");CHECK(screen.current()==Route::None);
    Shortcuts input;
    CHECK(!input.key(10,true,false)&&!input.mouse(10,true,true));
    input.frame(Route::Title,1000,false,false,false,false);
    CHECK(!input.key(1001,true,true)); // Alt+F4 and modified keys always pass through.
    CHECK(input.key(1002,true,false));
    CHECK(input.key(1002,true,false)&&input.key(1003,true,false,true)); // same key from three input paths
    CHECK(input.frame(Route::Title,1004,true,false,false,false)==Trigger::Key);
    CHECK(input.frame(Route::Panel,1012,true,false,false,false)==Trigger::None);
    CHECK(input.key(1014,true,false,true));
    CHECK(input.frame(Route::Panel,1120,true,false,false,false)==Trigger::None);
    CHECK(input.frame(Route::Panel,1350,false,false,false,false)==Trigger::None);
    CHECK(input.frame(Route::Panel,1500,true,false,false,false)==Trigger::Back);
    input.frame(Route::Title,1600,false,false,false,false);
    CHECK(input.key(1700,true,false)&&input.key(1701,false,false));
    CHECK(input.frame(Route::Title,1710,false,false,false,false)==Trigger::Key);
    CHECK(input.frame(Route::Title,2000,true,false,false,false)==Trigger::Key); // polling alone
    input.frame(Route::Title,2100,false,false,false,false);
    CHECK(input.frame(Route::Title,2400,true,true,false,false)==Trigger::None);
    CHECK(input.frame(Route::Title,2420,true,false,false,false)==Trigger::None);
    input.frame(Route::Title,2600,false,false,false,false);
    CHECK(input.mouse(2601,true,true)&&input.capturesLeft(2601));
    CHECK(input.mouse(2620,false,true)&&!input.capturesLeft(2620));
    CHECK(input.frame(Route::Title,2621,false,false,false,true)==Trigger::Button);
    CHECK(input.frame(Route::Title,2700,false,false,true,true)==Trigger::None);
    CHECK(input.frame(Route::Title,2720,false,false,true,false)==Trigger::None);
    CHECK(input.frame(Route::Title,2740,false,false,false,true)==Trigger::None);
    CHECK(input.frame(Route::Title,2800,false,false,true,true)==Trigger::None);
    CHECK(input.frame(Route::Title,2850,false,false,false,true)==Trigger::Button);
    CHECK(!input.mouse(2851,true,false)&&!input.mouse(2852,false,true));
    input.frame(Route::Settings,3000,false,false,false,false);
    CHECK(!input.mouse(3001,true,true)&&input.key(3002,true,false));
    input.cancel();
    CHECK(input.frame(Route::None,3004,true,false,true,true)==Trigger::None);
    CHECK(!input.key(3005,true,false)&&!input.mouse(3005,true,true));
    input.frame(Route::Title,3100,false,false,false,false);
    CHECK(!input.key(4000,true,false)); // no recent game frame
    screen.observe("start_screen");
    for(uint64_t ms=5000;ms<=65000;ms+=50)
        CHECK(input.frame(screen.current(),ms,false,false,false,false)==Trigger::None);
    CHECK(input.key(65004,true,false)); // no new screen name for a minute, game still draws
    CHECK(input.frame(Route::Title,65010,true,false,false,false)==Trigger::Key);
    screen.observe("world_loading_progress_screen");
    input.frame(screen.current(),65025,true,false,false,false);
    CHECK(!input.key(65026,true,false));
    for(auto w:{320.f,640.f,1280.f,1918.f,1920.f,2560.f,3840.f}){
        for(auto h:{240.f,600.f,800.f,1080.f,1200.f,1440.f,2160.f}){
            const auto r=entryRect(w,h);
            CHECK(r.w>0&&r.x>=0&&r.y>=0&&r.x+r.w<=w&&r.y+r.h<=h);
            CHECK(r.hits(w*.5f,r.y+r.h*.5f)&&!r.hits(r.x-1,r.y)&&!r.hits(r.x,r.y+r.h));
        }
    }
    std::puts("Xbox entry: F4, combined Win32/raw/GameInput, click, drag cancellation, cached screen and 49 sizes passed");
    Dialog d;
    FakeProvider xbox;
    CHECK(!d.ask(xbox.local,true,false));
    d.enter(true);
    CHECK(d.open&&d.shortcut&&!d.confirm&&!d.approve(true,false));
    CHECK(!d.ask(xbox.local,true,true)&&!d.ask(xbox.local,false,false));
    CHECK(!d.ask({State::NoProfile},true,false));
    CHECK(d.ask(xbox.local,true,false)&&d.confirm&&d.expected.tag=="Alex");
    CHECK(!d.approve(false,false)&&!d.approve(true,true)&&d.approve(true,false));
    d.cancelConfirm();CHECK(!d.approve(true,false)&&!d.expected.localId);
    d.close();CHECK(!d.open&&!d.confirm);
    xbox.safe=false;
    for(auto op:{Action::Refresh,Action::Pick,Action::SignOut,Action::Xbox})
        CHECK(perform(xbox,op).state==State::GameBusy);
    CHECK(!(xbox.reads+xbox.picks+xbox.exits+xbox.opens));
    xbox.safe=true;
    CHECK(perform(xbox,Action::Refresh).profile.tag=="Alex");
    CHECK(perform(xbox,Action::SignOut,xbox.local.profile).state==State::SignOutInXbox);
    CHECK(xbox.opens==1&&!xbox.exits);
    xbox.app=false;
    CHECK(perform(xbox,Action::Xbox).state==State::XboxUnavailable);
    xbox.app=true;CHECK(perform(xbox,Action::Xbox).state==State::XboxOpened);
    auto other=perform(xbox,Action::Pick);
    CHECK(other.state==State::OtherDefault&&other.picked=="Sam"&&other.profile.tag=="Alex");
    xbox.local=xbox.selection;
    CHECK(perform(xbox,Action::Pick).state==State::Picked);
    xbox.local={State::NoProfile};
    CHECK(perform(xbox,Action::Pick).state==State::PickUnconfirmed);
    xbox.selection={State::Cancelled};
    const int count=xbox.reads;
    CHECK(perform(xbox,Action::Pick).state==State::Cancelled&&count==xbox.reads);
    xbox.selection={State::Failed};CHECK(perform(xbox,Action::Pick).state==State::Failed);
    const Profile confirmed{"Sam",11,true};
    xbox.local={State::Ready,{"Sam",12,true}};
    CHECK(perform(xbox,Action::SignOut,confirmed).state==State::Changed&&!xbox.exits);
    xbox.local={State::Ready,{"Alex",11,true}};
    CHECK(perform(xbox,Action::SignOut,confirmed).state==State::Changed&&!xbox.exits);
    xbox.local={State::Ready,confirmed};xbox.loseFocus=true;
    CHECK(perform(xbox,Action::SignOut,confirmed).state==State::GameBusy&&!xbox.exits);
    xbox.safe=true;xbox.loseFocus=false;
    xbox.local.profile.signOutSupported=false;
    CHECK(perform(xbox,Action::SignOut,confirmed).state==State::SignOutInXbox&&!xbox.exits);
    xbox.local.profile=confirmed;
    CHECK(perform(xbox,Action::SignOut,confirmed).state==State::ConfirmedSignOut&&xbox.exits==1);
    std::puts("Xbox: safe screens, consent, changed profile, focus, picker, cancellation, fallback and native sign-out passed");
}
