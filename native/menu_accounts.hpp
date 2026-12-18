// The PC-only profile dialog. It never routes a click or a keystroke into the Xbox picker.
#pragma once
namespace accountpanel {
namespace api=nickel::accounts;
using A=api::Action;
using S=api::State;
static api::Dialog dialog;
static uint64_t keepUntil=0;
static bool showResult=false;
static bool localExit(){
    return OwnProbe()?GetEnvironmentVariableW(L"NICKEL_REVIEW_PROFILE_EXIT",nullptr,0)>0:api::profileMenuInstalled();
}
static bool inWorld(){game::Context ctx{};return game::Local(&ctx);}
static bool eligible(){
    if(!gameWindowForKeys||OwnProbe()||inWorld()||!api::foreground(gameWindowForKeys))return false;
    if(api::surface().current()==api::Route::None)return false;
    uintptr_t base{};uint32_t length{};game::Context ctx{};
    return game::Supported(&base,&length)&&!game::Local(&ctx);
}
static void leave(){
    if(!showing.exchange(false))return;
    dialog.close();
    api::setAccountSurface(false);
    if(!showResult)api::forget();
    api::shortcuts().cancel();
}
static void back(){
    if(dialog.confirm){dialog.cancelConfirm();return;}
    const bool direct=dialog.shortcut;
    leave();
    if(direct&&opened)CloseMenu(gameWindowForKeys);
}
static bool run(A op,const api::Profile& verified={}){
    const bool safe=eligible();
    api::setAccountSurface(safe);
    if(!safe||!api::start(gameWindowForKeys,op,verified))return false;
    if(op!=A::Refresh){
        showResult=true;
        keepUntil=GetTickCount64()+90000;
    }else showResult=false;
    return true;
}
static void open(bool direct){
    if(showing||(!opened&&!direct))return;
    const bool safe=eligible();
    if(direct&&!safe&&!OwnProbe())return;
    dialog.enter(direct);showing=true;
    if(direct&&!opened)ToggleMenu(gameWindowForKeys);
    if(!opened){leave();return;}
    if(WriteLog)WriteLog(direct?"Xbox: account panel opened from title":"Xbox: account panel opened from settings");
    listening=-1;listeningSetting=nullptr;typing.clear();typingValue=false;dragMode=0;
    const auto previous=api::snapshot();
    const bool keep=showResult&&GetTickCount64()<keepUntil&&previous.action==A::Pick;
    if(!previous.busy){
        showResult=false;
        // After a local sign-out, querying the default Xbox user is an explicit action.
        if(safe&&!keep&&!localExit())run(A::Refresh);
    }
}
static bool key(unsigned vk,long long param){
    if(opened&&showing){
        if(vk==VK_ESCAPE||vk==VK_F4||MenuKeyIs(vk,param))back();
        return true;
    }
    // Early key-down before the first published hit area. Normal F4 handling lives in Shortcuts.
    if(vk!=VK_F4||opened||OwnProbe()||(param&(1LL<<29))||api::modified()||!eligible())return false;
    open(true);
    return showing;
}
static void blurb(const api::Report& r,bool allowed,bool busy,A action,const char*& one,const char*& two){
    one="Choose an Xbox profile for Minecraft.";
    two="You can sign out from the profile menu in Xbox.";
    if(!allowed){
        one="Return to the Minecraft title screen first.";
        two="Press F4 there to open this panel.";
        return;
    }
    if(busy){
        one=action==A::Pick?"Choose a profile in the Xbox window.":action==A::Refresh?"Checking the Xbox profile...":
            action==A::Xbox?"Opening Xbox...":"Waiting for Xbox...";
        two="";return;
    }
    if(dialog.confirm){
        if(localExit()){
            one="Minecraft Settings > Account > Sign out";
            two="Xbox may sign you back in when the game restarts.";
            return;
        }
        if(dialog.expected.signOutSupported){
            one="Sign out of this Xbox profile?";two="Your local worlds and Nickel settings will stay here.";
        }else{
            one="In Xbox, open your profile and select Sign out.";
            two="Windows manages sign-out for PC games.";
        }
        return;
    }
    if(localExit()&&(r.state==S::Ready||r.state==S::Idle||r.state==S::Failed||r.state==S::Unavailable||r.state==S::NoProfile)){
        one="In Minecraft, open Settings > Account > Sign out.";
        two="This panel shows the Xbox profile, not the game session.";
        return;
    }
    switch(r.state){
    case S::ConfirmedSignOut:one="Xbox confirmed sign-out.";two="Choose a profile to play online again.";break;
    case S::NoProfile:one="No default Xbox profile.";two="Select a profile or sign in with Microsoft.";break;
    case S::Picked:one="Xbox confirmed the selected profile.";two="Check the gamertag in Minecraft before joining a world.";break;
    case S::OtherDefault:case S::PickUnconfirmed:
        one="Xbox has not confirmed the new default profile.";two="Switch in Xbox, then reopen Minecraft.";break;
    case S::Cancelled:one="Account selection cancelled.";two="";break;
    case S::SignOutInXbox:one="In Xbox, open your profile and select Sign out.";two="Return here and refresh the profile.";break;
    case S::XboxOpened:one="Finish switching accounts in Xbox.";two="If the old name is still shown, restart Minecraft.";break;
    case S::XboxUnavailable:one="The Xbox app could not be opened.";two="Open Xbox from the Windows Start menu.";break;
    case S::Changed:one="The profile changed. Sign-out was cancelled.";two="Refresh and check the gamertag.";break;
    case S::GameBusy:one="Account changes are paused.";two="Press F4 on the Minecraft title screen.";break;
    case S::Unavailable:case S::Failed:
        one="The Xbox profile could not be verified.";two="Open Xbox to sign out or choose a different account.";break;
    default:break;
    }
}
// Keep the target in the free bottom strip, using the same client coordinates as WindowProc.
static void entryButton(ImVec2 size,bool hovered,bool pressed){
    const auto box=api::entryRect(size.x,size.y);
    if(box.w<=0)return;
    const float k=box.h/38.f;
    auto* list=ImGui::GetForegroundDrawList();
    const float x=box.x,y=box.y+(pressed?1.f:0.f);
    auto at=[&](float a,float b){return ImVec2(x+a*k,y+b*k);};
    const auto caption=lang::Tr(showResult?"Check Xbox profile":"Xbox account");
    list->AddRectFilled({x,y+3*k},{x+box.w,y+box.h+3*k},Rgba(0,0,0,.33f),8*k);
    list->AddRectFilled({x,y},{x+box.w,y+box.h},hovered?Rgba(35,51,54,.99f):Rgba(17,21,29,.97f),8*k);
    list->AddRect({x,y},{x+box.w,y+box.h},Rgba(142,239,206,hovered?.91f:.46f),8*k,0,1.3f*k);
    list->AddCircleFilled(at(21,14),4.6f*k,Rgba(144,243,210),20);
    list->AddBezierCubic(at(13,27),at(14,19),at(28,19),at(29,27),Rgba(144,243,210),2.5f*k);
    const auto fs=std::min(14.f*k,131.f*k*14.f/std::max(1.f,TextWidth(semibold,14,caption)));
    Label(list,semibold,fs,at(38,19-.5f*fs/k),caption,Rgba(236,245,248));
    list->AddRectFilled(at(177,7),at(214,31),Rgba(122,238,196,.16f),4*k);
    Label(list,bold,13*k,at(187,12),"F4",Rgba(153,244,218));
}
static void draw(){
    const uint64_t now=GetTickCount64();
    const auto size=ImGui::GetIO().DisplaySize;
    const bool preview=OwnProbe();
    if(preview&&GetEnvironmentVariableW(L"NICKEL_REVIEW_XBOX_ENTRY",nullptr,0)){
        entryButton(size,true,false);return;
    }
    const bool usable=(!opened||showing)&&!preview&&eligible();
    const auto route=!usable?api::Route::None:showing?api::Route::Panel:api::surface().current();
    auto& input=api::shortcuts();
    bool hover=false;
    if(route==api::Route::Title){
        POINT pos{};RECT client{};
        if(GetCursorPos(&pos)&&ScreenToClient(gameWindowForKeys,&pos)&&GetClientRect(gameWindowForKeys,&client))
            hover=api::entryRect(float(client.right),float(client.bottom)).hits(float(pos.x),float(pos.y));
    }
    const bool f4=usable&&(GetAsyncKeyState(VK_F4)&0x8000);
    const bool left=usable&&(GetAsyncKeyState(VK_LBUTTON)&0x8000);
    const auto event=input.frame(route,now,f4,f4&&api::modified(),left,hover);
    if(event==api::Trigger::Back&&showing){back();return;}
    if(!showing&&usable&&(event==api::Trigger::Key||event==api::Trigger::Button)){
        if(WriteLog)WriteLog(event==api::Trigger::Key?"Xbox: F4 accepted":"Xbox: title button accepted");
        open(true);
    }
    if(!showing){
        if(showResult&&(now>=keepUntil||inWorld())){api::forget();showResult=false;}
        if(route==api::Route::Title)entryButton(size,hover,input.capturesLeft(now));
        return;
    }
    if(!opened||size.x<300||size.y<195){leave();return;}
    const bool safe=usable;
    api::setAccountSurface(safe);
    if(dialog.shortcut&&!safe&&!preview){back();return;}
    if(dialog.confirm&&!safe&&!preview)dialog.cancelConfirm();
    auto snap=api::snapshot();
    if(preview)snap.result={S::Ready,{"Alex",1,false}};
    const auto& r=snap.result;
    const bool resolved=r.state==S::Ready||r.state==S::Picked||r.state==S::OtherDefault||r.state==S::Cancelled;
    const bool enabled=(safe||preview)&&!snap.busy;
    const bool systemExit=dialog.confirm&&!dialog.expected.signOutSupported;
    const bool inProfile=localExit();
    const bool showSignOut=inProfile||(r.state!=S::NoProfile&&r.state!=S::ConfirmedSignOut);
    const float k=std::max(.45f,std::min({(size.x-26)/472.f,(size.y-24)/306.f,
                                         std::clamp(size.y/830.f,.92f,1.42f)}));
    const float w=472*k,h=306*k,x=std::round((size.x-w)*.5f),y=std::round((size.y-h)*.5f);
    auto at=[&](float a,float b){return ImVec2(x+k*a,y+k*b);};
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize(size);
    ImGui::Begin("##NickelXbox",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
                 ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoScrollWithMouse);
    auto* d=ImGui::GetWindowDrawList();
    const auto primary=Rgba(237,241,247),muted=Rgba(166,176,194),mint=Rgba(144,241,207);
    auto text=[&](const char* value,float a,float b,float fs,float width,ImU32 color,ImFont* font,bool raw=false){
        if(!value||!*value)return;
        const char* t=raw?value:lang::Visual(lang::Tr(value));
        const auto fontSize=fs*k*FontEmFactor;
        const auto span=font->CalcTextSizeA(fontSize,FLT_MAX,0,t).x;
        const float actual=span>width*k?fontSize*width*k/span:fontSize;
        auto pos=at(a,b);
        pos.x=std::round(pos.x);pos.y=std::round(pos.y+(fs*k-actual)*.5f);
        d->AddText(font,actual,pos,color,t);
    };
    d->AddRectFilled({0,0},size,Rgba(6,9,14,.60f));
    d->AddRectFilled(at(0,6),at(472,313),Rgba(0,0,0,.24f),15*k);
    d->AddRectFilled(at(0,0),at(472,306),Rgba(19,22,30,.989f),13*k);
    d->AddRect(at(0,0),at(472,306),Rgba(88,100,121,.7f),13*k);
    text("Xbox account",24,18,23,367,primary,bold);
    const bool close=Hit("##accountBack",at(414,11),{40*k,38*k});
    const auto cross=ImGui::IsItemHovered()?primary:muted;
    d->AddLine(at(429,24),at(441,36),cross,1.6f*k);
    d->AddLine(at(441,24),at(429,36),cross,1.6f*k);
    d->AddRectFilled(at(22,60),at(450,125),Rgba(37,43,54),8*k);
    d->AddCircleFilled(at(56,92),21*k,Rgba(59,76,80),32);
    d->AddCircleFilled(at(56,86),6.5f*k,mint,24);
    d->AddBezierCubic(at(45,102),at(46,91),at(66,91),at(67,102),mint,3.8f*k);
    const bool otherChoice=(safe||preview)&&!dialog.confirm&&
                           (r.state==S::OtherDefault||r.state==S::PickUnconfirmed)&&!r.picked.empty();
    text(otherChoice?"Selected in Xbox":"Xbox profile",90,70,13,328,muted,regular);
    const bool showTag=(safe||preview)&&resolved&&!r.profile.tag.empty();
    const char* heading=otherChoice?r.picked.c_str():showTag?r.profile.tag.c_str():
                        !enabled&&!snap.busy?"Unavailable in a world":snap.busy?"Checking...":
                        showSignOut?"Check profile in Xbox":"No default Xbox profile.";
    text(heading,90,89,18,335,primary,semibold,showTag||otherChoice);
    const char* first=nullptr;const char* second=nullptr;
    blurb(r,safe||preview,snap.busy,snap.action,first,second);
    text(first,24,142,15,424,dialog.confirm?Rgba(255,204,173):primary,semibold);
    text(second,24,165,14,424,muted,regular);
    auto button=[&](const char* id,const char* caption,float left,float top,float span,float height,int style,bool interactive){
        const auto a=at(left,top),b=at(left+span,top+height);
        const bool hover=interactive&&Hover(a,{span*k,height*k});
        const float alpha=interactive?1.f:.46f;
        const ImU32 bg=style==1?Rgba(134,235,201,alpha):style==2?Rgba(211,82,92,(hover?.34f:.22f)*alpha):
                       Rgba(75,86,111,(hover?.55f:.30f)*alpha);
        const ImU32 fg=style==1?Rgba(11,39,35,alpha):style==2?Rgba(255,177,177,alpha):Rgba(222,232,245,alpha);
        d->AddRectFilled(a,b,bg,7*k);
        if(hover)d->AddRect(a,b,Rgba(238,246,255,.55f),7*k,0,1.2f*k);
        const float fs=height>34?16.f:13.f;
        const float len=std::min(span-14,semibold->CalcTextSizeA(fs*FontEmFactor,FLT_MAX,0,lang::Tr(caption)).x);
        text(caption,left+(span-len)*.5f,top+(height-fs)*.5f,fs,span-14,fg,semibold);
        return interactive&&Hit(id,a,{span*k,height*k});
    };
    const bool select=button("##accountSelect",dialog.confirm?"Cancel":!showSignOut?"Sign in":"Switch account",
                             22,202,234,41,dialog.confirm?0:1,dialog.confirm||enabled);
    const auto exitLabel=inProfile?(dialog.confirm?"Close panel":"How to sign out"):
                                   systemExit?"Open Xbox":dialog.confirm?"Confirm sign out":"Sign out";
    const bool logout=button("##accountExit",exitLabel,
                           264,202,186,41,2,enabled&&showSignOut);
    bool refresh=false,external=false;
    if(!dialog.confirm){
        refresh=button("##accountRefresh","Refresh",22,257,112,29,0,enabled);
        external=button("##accountApp","Xbox app",142,257,151,29,0,enabled);
    }
    text("Esc  /  Back",354,265,13,94,muted,regular);
    ImGui::End();
    if(close){back();return;}
    if(select){
        if(dialog.confirm)dialog.cancelConfirm();
        else if(!preview)run(A::Pick);
    }else if(logout){
        if(inProfile){
            // The player must press Minecraft's own action. Never forward a local exit to Xbox.
            if(dialog.confirm){leave();CloseMenu(gameWindowForKeys);}
            else if(enabled)dialog.confirm=true;
        }else if(!dialog.confirm)dialog.ask(r,safe||preview,snap.busy);
        else if(!preview&&dialog.approve(safe,snap.busy)){
            run(A::SignOut,dialog.expected);
            dialog.cancelConfirm();
        }
    }else if(refresh&&!preview)run(A::Refresh);
    else if(external&&!preview)run(A::Xbox);
}
} // namespace accountpanel
