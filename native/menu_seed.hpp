// World Seed window (Dialog mode of the World Seed module): the seed in large type with a Copy button.
// Included by menu.cpp inside namespace overlay, after menu_packs.hpp; it uses menu.cpp's drawing helpers and state
// (seedOpen, seedOwnsMenu, seedShown) and does not compile on its own. The module's key opens it with input captured like
// the menu (HandleKey); Escape, the module's key or the close button closes it.
namespace seedui{
double copiedAt=-10;
}
// Closes the window, and the menu too when the window opened it.
void CloseSeedWindow(){seedOpen=false;seedui::copiedAt=-10;if(seedOwnsMenu){seedOwnsMenu=false;if(gameWindowForKeys)CloseMenu(gameWindowForKeys);}}
void DrawSeedWindow(float opacity){
 using namespace seedui;auto& io=ImGui::GetIO();if(opacity<=0)return;
 const float W=io.DisplaySize.x,H=io.DisplaySize.y,k=std::min(W/1280.f,H/720.f),T=.8436f*k;auto* d=ImGui::GetForegroundDrawList();const ImVec2 mouse=io.MousePos;const bool live=opened;
 auto inside=[&](ImVec2 lo,ImVec2 hi){return mouse.x>=lo.x&&mouse.y>=lo.y&&mouse.x<hi.x&&mouse.y<hi.y;};
 auto text=[&](ImFont* f,float size,ImVec2 pos,const std::string& t,ImU32 c){Label(d,f,size*T,pos,t.c_str(),c);};
 auto width=[&](ImFont* f,float size,const std::string& t){return TextWidth(f,size*T,t.c_str());};
 // window button as in the Pack Switcher window: 0 neutral, 1 accent
 auto button=[&](ImVec2 lo,ImVec2 hi,const char* label,int style){const bool over=live&&inside(lo,hi);
  const ImU32 fill=style==1?(over?AccHover(opacity):AccDeep(opacity)):(over?Rgba(35,35,44,opacity):Rgba(20,20,27,opacity));
  d->AddRectFilled(lo,hi,fill,0);d->AddRect(lo,hi,Rgba(255,255,255,22/255.f*opacity),0,0,k);const float tw=width(semibold,16.392f,label);
  text(semibold,16.392f,ImVec2((lo.x+hi.x-tw)/2,(lo.y+hi.y-16.392f*k)/2),label,Rgba(255,255,255,opacity));return over&&ImGui::IsMouseClicked(0);};
 const nickel::seed::Result r=seedShown;const bool shown=nickel::seed::Shown(r);const std::string seed=nickel::seed::SeedText(r.raw);
 d->AddRectFilled(ImVec2(0,0),ImVec2(W,H),Rgba(0,0,0,110/255.f*opacity));
 const float ww=std::min(W*.86f,k*560),wh=(shown?150:84)*k,x0=(W-ww)/2,y0=(H-wh)/2,x1=x0+ww,y1=y0+wh;
 d->AddRectFilled(ImVec2(x0,y0),ImVec2(x1,y1),Rgba(16,15,22,238/255.f*opacity),0);d->AddRect(ImVec2(x0,y0),ImVec2(x1,y1),Rgba(255,255,255,18/255.f*opacity),0,0,k);
 const bool problem=r.status==nickel::seed::Status::Unsupported||r.status==nickel::seed::Status::Failed||nickel::seed::Hidden(r);
 text(bold,23.222f,ImVec2(x0+20*k,y0+14*k),"World Seed",Rgba(255,255,255,opacity));
 text(regular,16.392f,ImVec2(x0+20*k,y0+14*k+23.222f*k+2*k),nickel::seed::Explain(r),problem?Rgba(246,160,171,opacity):Rgba(148,148,160,opacity));
 const float by0=y0+18*k,by1=by0+28*k;if(button(ImVec2(x1-48*k,by0),ImVec2(x1-20*k,by1),"\xc3\x97",0)){CloseSeedWindow();return;}
 if(!shown)return;
 // the seed in a field (a click copies it) and the Copy button; "Copied" for 1.5 s after a copy
 const ImVec2 flo(x0+20*k,y0+80*k),fhi(x1-20*k-132*k,y1-20*k),blo(x1-20*k-120*k,flo.y),bhi(x1-20*k,fhi.y);
 const bool overField=live&&inside(flo,fhi);d->AddRectFilled(flo,fhi,overField?Rgba(24,24,32,opacity):Rgba(20,20,27,opacity),0);d->AddRect(flo,fhi,Rgba(255,255,255,22/255.f*opacity),0,0,k);
 d->PushClipRect(flo,fhi,true);text(semibold,26.f,ImVec2(flo.x+14*k,(flo.y+fhi.y-26.f*k)/2),seed,Rgba(255,255,255,opacity));d->PopClipRect();
 if(overField)ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
 const bool copied=ImGui::GetTime()-copiedAt<1.5;
 if(button(blo,bhi,copied?"Copied":"Copy",1)||(overField&&ImGui::IsMouseClicked(0))){ImGui::SetClipboardText(seed.c_str());copiedAt=ImGui::GetTime();}
}
