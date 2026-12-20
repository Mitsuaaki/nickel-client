// Xbox account decisions shared by the overlay and offline tests. No credentials or persistent identifiers.
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace nickel::accounts {
enum class Action { Refresh, Pick, SignOut, Xbox };
enum class State {
    Idle, Ready, NoProfile, Picked, OtherDefault, PickUnconfirmed, ConfirmedSignOut,
    XboxOpened, SignOutInXbox, XboxUnavailable, Cancelled, Unavailable, Changed, GameBusy, Failed
};
struct Profile {
    std::string tag;
    uint64_t localId=0; // Gaming Runtime session identifier, never saved to settings or logs.
    bool signOutSupported=false;
};
struct Report {
    State state=State::Idle;
    Profile profile;
    std::string picked;
    uint32_t error=0;
};
inline bool entryScreen(std::string_view name){
    return name=="start_screen"||name=="settings_screen"||name=="options_screen"||
           name=="account_screen"||name=="settings_account_screen"||name=="profile_screen";
}
inline bool allowed(bool foreground,bool inWorld,bool supported,std::string_view screen){
    return foreground&&!inWorld&&supported&&entryScreen(screen);
}
inline bool sameProfile(const Profile& a,const Profile& b){
    return a.localId&&a.localId==b.localId&&!a.tag.empty()&&a.tag==b.tag;
}
inline bool fromSystem(State result){
    return result==State::XboxOpened||result==State::SignOutInXbox||result==State::Picked||
           result==State::OtherDefault||result==State::PickUnconfirmed||result==State::ConfirmedSignOut;
}
struct Dialog {
    bool open=false,shortcut=false,confirm=false;
    Profile expected;
    void enter(bool direct){
        open=true;shortcut=direct;confirm=false;expected={};
    }
    void close(){*this={};}
    void cancelConfirm(){confirm=false;expected={};}
    bool ask(const Report& report,bool safe,bool busy){
        if(!open||!safe||busy||report.state==State::NoProfile||report.state==State::ConfirmedSignOut)return false;
        confirm=true;expected=report.profile;return true;
    }
    bool approve(bool safe,bool busy)const{return open&&confirm&&safe&&!busy;}
};
// The picker returning a handle does not prove that Minecraft has switched its own active player.
template<class Provider>
Report perform(Provider& api,Action action,const Profile& expected={}){
    if(!api.permitted())return {State::GameBusy};
    if(action==Action::Xbox)return api.openXbox(State::XboxOpened);
    if(action==Action::Refresh)return api.current();
    if(action==Action::Pick){
        auto choice=api.pick();
        if(choice.state!=State::Ready)return choice;
        auto after=api.current();
        after.picked=choice.profile.tag;
        after.state=after.state!=State::Ready?State::PickUnconfirmed:
                    sameProfile(choice.profile,after.profile)?State::Picked:State::OtherDefault;
        return after;
    }
    if(action!=Action::SignOut)return {State::Failed};
    if(!expected.signOutSupported||!expected.localId){
        // Gaming Services on a Windows PC owns sign-out. Only the player can confirm it there.
        return api.openXbox(State::SignOutInXbox);
    }
    auto now=api.current();
    if(now.state!=State::Ready)return now;
    if(!sameProfile(expected,now.profile)){now.state=State::Changed;return now;}
    if(!api.permitted())return {State::GameBusy};
    if(!now.profile.signOutSupported)return api.openXbox(State::SignOutInXbox);
    return api.signOut(expected);
}
} // namespace nickel::accounts
