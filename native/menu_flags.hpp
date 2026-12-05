#pragma once
// Language flags drawn with the menu's draw list (no image): the same simplified drawings as tools/make_flags.py
// (Spain and Portugal without their arms, Saudi Arabia as a band and a sword). Index = lang::kLanguages.
#include "imgui.h"
#include <cmath>
namespace overlay {
inline constexpr unsigned K(unsigned r,unsigned g,unsigned b){return r<<16|g<<8|b;}   // a colour, written per channel
inline void FlagStar(ImDrawList* d,ImVec2 c,float r,ImU32 color,float rotation=-1.5707963f){ImVec2 p[10];for(int i=0;i<10;++i){const float a=rotation+i*.62831853f,rr=i%2?r*.382f:r;p[i]=ImVec2(c.x+rr*std::cos(a),c.y+rr*std::sin(a));}
 for(int i=0;i<5;++i){const ImVec2 tri[3]={p[(i*2+9)%10],p[i*2],p[(i*2+1)%10]};d->AddTriangleFilled(tri[0],tri[1],tri[2],color);}d->AddConvexPolyFilled(std::initializer_list<ImVec2>{p[1],p[3],p[5],p[7],p[9]}.begin(),5,color);}
inline void DrawFlag(ImDrawList* d,int language,ImVec2 lo,ImVec2 hi,float alpha){const float w=hi.x-lo.x,h=hi.y-lo.y;const int A=(int)(255*(alpha<0?0:alpha>1?1:alpha));
 auto C=[&](unsigned rgb){return IM_COL32((rgb>>16)&255,(rgb>>8)&255,rgb&255,A);};auto R=[&](float x0,float y0,float x1,float y1,unsigned rgb){d->AddRectFilled(ImVec2(lo.x+w*x0,lo.y+h*y0),ImVec2(lo.x+w*x1,lo.y+h*y1),C(rgb));};
 auto H3=[&](unsigned a,unsigned b,unsigned c){R(0,0,1,1/3.f,a);R(0,1/3.f,1,2/3.f,b);R(0,2/3.f,1,1,c);};auto V3=[&](unsigned a,unsigned b,unsigned c){R(0,0,1/3.f,1,a);R(1/3.f,0,2/3.f,1,b);R(2/3.f,0,1,1,c);};
 d->PushClipRect(lo,hi,true);
 switch(language){
  case 0:{R(0,0,1,1,K(0x01,0x21,0x69));const ImVec2 a=lo,b=hi,c(lo.x,hi.y),e(hi.x,lo.y);d->AddLine(a,b,C(K(0xFF,0xFF,0xFF)),h*.2f);d->AddLine(c,e,C(K(0xFF,0xFF,0xFF)),h*.2f);d->AddLine(a,b,C(K(0xC8,0x10,0x2E)),h*.07f);d->AddLine(c,e,C(K(0xC8,0x10,0x2E)),h*.07f);
   const float t=h*.17f/w,u=.17f,t2=h*.1f/w,u2=.1f;R(.5f-t,0,.5f+t,1,K(0xFF,0xFF,0xFF));R(0,.5f-u,1,.5f+u,K(0xFF,0xFF,0xFF));R(.5f-t2,0,.5f+t2,1,K(0xC8,0x10,0x2E));R(0,.5f-u2,1,.5f+u2,K(0xC8,0x10,0x2E));break;}
  case 1:R(0,0,1,.25f,K(0xAA,0x15,0x1B));R(0,.25f,1,.75f,K(0xF1,0xBF,0x00));R(0,.75f,1,1,K(0xAA,0x15,0x1B));break;
  case 2:V3(K(0x00,0x55,0xA4),K(0xFF,0xFF,0xFF),K(0xEF,0x41,0x35));break;
  case 3:{R(0,0,1,1,K(0xDE,0x29,0x10));const float u=h/20;FlagStar(d,ImVec2(lo.x+5*u,lo.y+5*u),3*u,C(K(0xFF,0xDE,0x00)));const float at[4][2]={{10,2},{12,4},{12,7},{10,9}};
   for(auto& s:at)FlagStar(d,ImVec2(lo.x+s[0]*u,lo.y+s[1]*u),u,C(K(0xFF,0xDE,0x00)),std::atan2(5-s[1],5-s[0]));break;}
  case 4:R(0,0,1,1,K(0xFF,0xFF,0xFF));d->AddCircleFilled(ImVec2(lo.x+w/2,lo.y+h/2),h*.3f,C(K(0xBC,0x00,0x2D)),24);break;
  case 5:{R(0,0,.4f,1,K(0x04,0x6A,0x38));R(.4f,0,1,1,K(0xDA,0x29,0x1C));const ImVec2 c(lo.x+w*.4f,lo.y+h/2);d->AddCircleFilled(c,h*.25f,C(K(0xFF,0xE9,0x00)),24);const float r=h*.14f;d->AddRectFilled(ImVec2(c.x-r,c.y-r),ImVec2(c.x+r,c.y+r*1.15f),C(K(0xFF,0xFF,0xFF)),r*.5f);
   d->AddRectFilled(ImVec2(c.x-r*.72f,c.y-r*.72f),ImVec2(c.x+r*.72f,c.y+r*.87f),C(K(0xDA,0x29,0x1C)),r*.4f);break;}
  case 6:V3(K(0x00,0x92,0x46),K(0xFF,0xFF,0xFF),K(0xCE,0x2B,0x37));break;
  case 7:H3(K(0x00,0x00,0x00),K(0xDD,0x00,0x00),K(0xFF,0xCE,0x00));break;
  case 8:R(0,0,1,.5f,K(0xFF,0xFF,0xFF));R(0,.5f,1,1,K(0xDC,0x14,0x3C));break;
  case 9:H3(K(0xFF,0xFF,0xFF),K(0x00,0x39,0xA6),K(0xD5,0x2B,0x1E));break;
  case 10:{R(0,0,1,1,K(0xE3,0x0A,0x17));const ImVec2 c(lo.x+w*.36f,lo.y+h/2);const float r=h*.25f;d->AddCircleFilled(c,r,C(K(0xFF,0xFF,0xFF)),24);d->AddCircleFilled(ImVec2(c.x+r*.25f,c.y),r*.8f,C(K(0xE3,0x0A,0x17)),24);FlagStar(d,ImVec2(c.x+r*1.2f,c.y),r*.5f,C(K(0xFF,0xFF,0xFF)),3.14159265f);break;}
  default:{R(0,0,1,1,K(0x00,0x6C,0x35));R(.2f,.3f,.8f,.48f,K(0xFF,0xFF,0xFF));for(float x:{.3f,.42f,.54f,.66f})R(x,.22f,x+.035f,.5f,K(0xFF,0xFF,0xFF));R(.24f,.64f,.76f,.69f,K(0xFF,0xFF,0xFF));R(.68f,.59f,.705f,.74f,K(0xFF,0xFF,0xFF));break;}}
 d->PopClipRect();d->AddRect(lo,hi,IM_COL32(255,255,255,(int)(A*.16f)));}
}
