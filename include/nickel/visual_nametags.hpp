#pragma once
#include "visual_world.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>
namespace nickel::visual {
inline bool nametag_target(bool player,bool living,bool mobs){return player||(mobs&&living);}
inline float nametag_scale(float distance,float settingScale){
 if(!std::isfinite(distance)||distance<0||!std::isfinite(settingScale)||settingScale<=0)return 0;
 return std::round(18.f*std::max(.75f,std::sqrt(8.f/std::max(8.f,distance)))*settingScale)/18.f;
}
inline Vec3 nametag_anchor(Vec3 low,Vec3 high){return {(low.x+high.x)*.5f,high.y+.2f,(low.z+high.z)*.5f};}
inline bool tag_space(char c){return c==' '||c=='\t'||c=='\n'||c=='\v'||c=='\f'||c=='\r';}
inline bool tag_alnum(unsigned char c){return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z');}
inline std::string clean_nametag(std::string_view raw,bool formatted){
 if(!formatted){size_t a=0,b=raw.size();while(a<b&&tag_space(raw[a]))++a;while(b>a&&tag_space(raw[b-1]))--b;return std::string(raw.substr(a,b-a));}
 std::string out;out.reserve(raw.size());
 for(size_t i=0;i<raw.size();++i){const unsigned char c=(unsigned char)raw[i];
  if(c==0xc2&&i+2<raw.size()&&(unsigned char)raw[i+1]==0xa7&&tag_alnum((unsigned char)raw[i+2])){i+=2;continue;}
  out+=(c=='\r'||c=='\n')?' ':(char)c;}
 size_t a=0,b=out.size();while(a<b&&tag_space(out[a]))++a;while(b>a&&tag_space(out[b-1]))--b;return std::string(out.substr(a,b-a));
}
inline std::string nametag_name(bool player,bool useDisplay,std::string_view plain,std::string_view display){
 if(player){if(useDisplay){std::string custom=clean_nametag(display,true);if(!custom.empty())return custom;}return clean_nametag(plain,true);}
 return clean_nametag(display,true);
}
inline uint32_t nametag_health_color(float hp){
 if(!std::isfinite(hp))return 0xffffffffu;
 if(hp<=6)return 0xff5c5cffu;if(hp<=12)return 0xff5cc2ffu;return 0xff9ae870u;
}
inline float nametag_hurt(float previous,int ticks,float dt){
 const float prev=std::isfinite(previous)?std::clamp(previous,0.f,1.f):0.f;
 const float f=std::isfinite(dt)&&dt>0?1.f-std::exp(-18.f*dt):0.f;
 return prev+(std::clamp(ticks/10.f,0.f,1.f)-prev)*f;
}
struct NametagLayout{float left,top,right,bottom,nameX,healthX,distanceX,textY;};
inline NametagLayout nametag_layout(float anchorX,float anchorY,float k,float nameW,float healthW,float distanceW){
 const float content=nameW+(healthW>0?5*k+healthW:0)+(distanceW>0?5*k+distanceW:0);
 NametagLayout l{};l.left=std::round(anchorX-content*.5f-4*k);l.top=std::round(anchorY-22*k);l.right=l.left+content+8*k;l.bottom=l.top+22*k;
 l.nameX=l.left+4*k;l.textY=l.top+2*k;l.healthX=l.nameX+nameW+5*k;l.distanceX=l.nameX+nameW+(healthW>0?5*k+healthW:0)+5*k;return l;
}
inline uint32_t nametag_durability_color(float ratio){
 if(!std::isfinite(ratio))ratio=0;ratio=std::clamp(ratio,0.f,1.f);
 return 0xff000000u|(uint32_t)(std::min(1.f,2.f*ratio)*255.f)<<8|(uint32_t)(std::min(1.f,2.f*(1.f-ratio))*255.f);
}
// ---- Small text above a tag: the enchantment codes over each equipment icon, then the effects. Font size (the name has 18).
inline float nametag_small(float k){return std::max(1.f,std::round(14*k));}
// Font size that keeps a text of this width in its room.
inline float nametag_fit(float size,float width,float room){return width>room&&room>0?std::max(1.f,std::floor(size*room/width)):size;}
// Top of the n-th line of text (1 = the lowest) stacked on `bottom`.
inline float nametag_above(float bottom,float size,int line){return std::round(bottom-size*line);}
struct NametagEnchant{int id,level;};
struct NametagCodes{int count=0;char text[4][6]{};};
// Codes of an item: two letters and the level, for its four most important enchantments, in the order of this table. The ids
// are those the game registers. `single`: made for one level, which is then not written. An unknown id is left out.
inline NametagCodes nametag_codes(const NametagEnchant* list,int count){
 struct Entry{int id;char code[3];bool single;};
 static constexpr Entry order[]={
  {0,"Pr",false},{1,"FP",false},{3,"BP",false},{4,"PP",false},{9,"Sh",false},{10,"Sm",false},{11,"BA",false},{39,"De",false},{40,"Br",false},{19,"Po",false},{29,"Im",false},
  {41,"Lu",false},{38,"WB",false},{13,"FA",false},{12,"Kb",false},{5,"Th",false},{20,"Pu",false},{21,"Fl",true},{22,"In",true},{35,"QC",false},{33,"Mu",true},{34,"Pi",false},
  {30,"Ri",false},{31,"Ly",false},{32,"Ch",true},{15,"Ef",false},{16,"ST",true},{18,"Fo",false},{17,"Un",false},{26,"Me",true},{2,"FF",false},{7,"DS",false},{36,"SS",false},
  {37,"Sw",false},{6,"Re",false},{8,"AA",true},{14,"Lo",false},{25,"FW",false},{23,"LS",false},{24,"Lr",false},{28,"CV",true},{27,"CB",true}};
 NametagCodes out{};
 for(const Entry& entry:order){int level=0;for(int i=0;i<count;++i)if(list[i].id==entry.id)level=std::max(level,list[i].level);
  if(level<1)continue;char* text=out.text[out.count];constexpr size_t room=sizeof(out.text[0]);
  if(entry.single&&level==1)std::snprintf(text,room,"%s",entry.code);else if(level>99)std::snprintf(text,room,"%s99+",entry.code);else std::snprintf(text,room,"%s%d",entry.code,level);
  if(++out.count==4)break;}
 return out;
}
// Name of the platform number in the game's player list. nullptr: not a known platform, nothing is shown.
inline const char* nametag_platform(int value){
 static constexpr const char* names[16]={nullptr,"Android","iOS","macOS","Fire OS","Gear VR","HoloLens","Windows","Windows","Dedicated","tvOS","PlayStation","Switch","Xbox","Windows Phone","Linux"};
 return value>0&&value<16?names[value]:nullptr;
}
inline std::string nametag_with_platform(std::string name,int value){if(const char* platform=nametag_platform(value)){name+=" (";name+=platform;name+=')';}return name;}
// Platform of every entry of the game's player list, by unique id. Linked list: head node at container+8, entries at +0x10;
// in a node the next one is at +0, the unique id at +0x20 and the platform at `offset`. False when the list cannot be read, does
// not end where it started or changed meanwhile; `out` is then incomplete.
template<class Read> bool read_player_platforms(uintptr_t container,uint32_t offset,Read read,std::unordered_map<uint64_t,int32_t>* out){
 uint64_t head=0,count=0,node=0;out->clear();
 if(!container||!read(container+8,&head)||!head||!read(container+0x10,&count)||count>4096||!read(head,&node))return false;
 for(uint64_t i=0;i<count;++i){uint64_t id=0,next=0;int32_t platform=0;
  if(!node||node==head||!read(node+0x20,&id)||!read(node+offset,&platform)||!read(node,&next))return false;
  (*out)[id]=platform;node=next;}
 uint64_t sameHead=0,sameCount=0;return node==head&&read(container+8,&sameHead)&&sameHead==head&&read(container+0x10,&sameCount)&&sameCount==count;
}
struct NametagEffects{int lines=0;char text[3][48]{};};
// Names of the effects a server shows on an actor, three on a line. The value holds up to 8 of them, 7 bits each from the
// lowest: 1 bit for "ambient" (beacon, conduit), 6 for the effect id. It has neither levels nor durations.
inline NametagEffects nametag_effects(uint64_t value){
 static constexpr const char* names[39]={"","Speed","Slowness","Haste","Fatigue","Strength","Healing","Harming","Jump Boost","Nausea","Regen","Resistance","Fire Res","Breathing","Invisible","Blindness",
  "Night Vision","Hunger","Weakness","Poison","Wither","Health Boost","Absorption","Saturation","Levitation","Fatal Poison","Conduit","Slow Fall","Bad Omen","Hero","Darkness","Trial Omen","Wind Charged",
  "Weaving","Oozing","Infested","Raid Omen","Nautilus","Freezing"};
 NametagEffects out{};uint64_t seen=0;int shown=0;
 for(int i=0;i<8;++i,value>>=7){const int id=(int)(value>>1&63);if(id<1||id>38||(seen>>id&1))continue;seen|=1ull<<id;
  char* line=out.text[shown/3];const size_t used=std::strlen(line);std::snprintf(line+used,sizeof(out.text[0])-used,"%s%s",used?", ":"",names[id]);out.lines=shown++/3+1;}
 return out;
}
inline bool nametag_frame_usable(bool enabled,bool fault,uint64_t now,uint64_t tick,uintptr_t actor,uintptr_t currentActor,uint32_t serial,uint32_t currentSerial,int dimension,int currentDimension){
 return enabled&&!fault&&world_frame_fresh(now,tick,actor,currentActor,serial,currentSerial,dimension,currentDimension);
}
}
