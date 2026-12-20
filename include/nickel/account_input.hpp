// Route account shortcuts only on the game's signed-out-of-world screens.
#pragma once
#include "account_actions.hpp"
#include <algorithm>
#include <atomic>
#include <cmath>

namespace nickel::accounts {
enum class Route : unsigned { None, Title, Settings, Panel };
enum class Trigger : unsigned { None, Key, Button, Back };
struct EntryRect {
    float x=0,y=0,w=0,h=0;
    bool hits(float px,float py)const{
        return w>0&&h>0&&px>=x&&py>=y&&px<x+w&&py<y+h;
    }
};
inline EntryRect entryRect(float width,float height){
    if(!(width>=300&&height>=195))return {};
    const float k=std::clamp(height/900.f,.78f,1.35f);
    const float w=std::min(width-18.f,std::round(222.f*k)),h=std::round(38.f*k);
    return {std::round((width-w)*.5f),height-std::round(55.f*k),w,h};
}
// Ignore transient auxiliary passes. A static title screen can remain unchanged for minutes.
class SurfaceTracker {
    std::atomic<Route> last{Route::None};
public:
    void observe(std::string_view screen){
        if(screen.empty()||screen=="toast_screen"||screen=="debug_screen")return;
        last.store(screen=="start_screen"?Route::Title:entryScreen(screen)?Route::Settings:Route::None,
                   std::memory_order_relaxed);
    }
    Route current()const{return last.load(std::memory_order_relaxed);}
    void clear(){last=Route::None;}
};
inline SurfaceTracker& surface(){static SurfaceTracker current;return current;}

// WM_KEYDOWN, raw input and GameInput may report one physical key several times.
// Only the render thread consumes actions. Nothing here opens the platform picker.
class Shortcuts {
    std::atomic<Route> mode{Route::None};
    std::atomic<uint64_t> refreshed{0},lastKey{0},lastMouse{0};
    std::atomic<Trigger> pending{Trigger::None};
    std::atomic<bool> ownedKey{false},ownedMouse{false},outside{false};
    bool priorKey=false,priorMouse=false;
    Route sampled=Route::None;
    void queue(Trigger event){
        Trigger expected=Trigger::None;
        pending.compare_exchange_strong(expected,event);
    }
public:
    Route route(uint64_t now)const{
        const auto stamp=refreshed.load();
        return stamp&&now<=stamp+750?mode.load():Route::None;
    }
    void cancel(){
        mode=Route::None;refreshed=0;pending=Trigger::None;
        ownedKey=false;ownedMouse=false;outside=false;
    }
    void publish(Route next,uint64_t now){
        if(next==Route::None){if(mode.load()!=Route::None)cancel();return;}
        if(mode.exchange(next)!=next){pending=Trigger::None;ownedMouse=false;outside=false;}
        refreshed=now;
    }
    bool key(uint64_t now,bool pressed,bool modified,bool repeat=false){
        if(!pressed)return ownedKey.exchange(false);
        const auto context=route(now);
        if(modified||context==Route::None)return false;
        if(!ownedKey.exchange(true)&&!repeat){
            const auto prior=lastKey.exchange(now);
            if(!prior||now>=prior+140)queue(context==Route::Panel?Trigger::Back:Trigger::Key);
        }
        return true;
    }
    bool mouse(uint64_t now,bool down,bool inside){
        if(route(now)!=Route::Title)return false;
        if(down){
            if(ownedMouse.load()){
                if(!inside)outside=true;
                return true;
            }
            if(!inside)return false;
            outside=false;ownedMouse=true;lastMouse=now;
            return true;
        }
        if(!ownedMouse.exchange(false))return false;
        if(inside&&!outside.exchange(false)&&now<=lastMouse.load()+2500)queue(Trigger::Button);
        return true;
    }
    bool capturesLeft(uint64_t now)const{return route(now)==Route::Title&&ownedMouse.load();}
    // Also cover clients which send GameInput readings without Win32 key or button events.
    Trigger frame(Route context,uint64_t now,bool f4,bool modified,bool left,bool inside){
        publish(context,now);
        // Release can coincide with closing the panel or a title-screen transition.
        if(!f4)ownedKey=false;
        if(context!=Route::None&&context==sampled){
            if(f4&&!priorKey)key(now,true,modified);
            if(context==Route::Title){
                if(left&&!priorMouse)mouse(now,true,inside);
                if(capturesLeft(now))mouse(now,left,inside);
            }
        }
        priorKey=f4;priorMouse=left;sampled=context;
        return pending.exchange(Trigger::None);
    }
};
inline Shortcuts& shortcuts(){static Shortcuts state;return state;}
} // namespace nickel::accounts
