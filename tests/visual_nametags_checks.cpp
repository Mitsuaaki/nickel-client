#include "nickel/visual_nametags.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#include <set>
#include <string>
#include <unordered_map>
int main(){
 using nickel::visual::nametag_target;using nickel::visual::nametag_scale;using nickel::visual::nametag_anchor;using nickel::visual::clean_nametag;using nickel::visual::nametag_name;using nickel::visual::nametag_health_color;using nickel::visual::nametag_hurt;using nickel::visual::nametag_layout;using nickel::visual::nametag_durability_color;using nickel::visual::nametag_frame_usable;
 using nickel::visual::nametag_small;using nickel::visual::nametag_fit;using nickel::visual::nametag_above;using nickel::visual::NametagEnchant;using nickel::visual::NametagCodes;using nickel::visual::nametag_codes;using nickel::visual::nametag_platform;using nickel::visual::nametag_with_platform;using nickel::visual::read_player_platforms;using nickel::visual::NametagEffects;using nickel::visual::nametag_effects;
 int failures=0;
 auto check=[&](bool ok,const char* name){if(!ok){std::fprintf(stderr,"%s failed\n",name);++failures;}};
 auto near=[&](float a,float b){return std::fabs(a-b)<1e-4f;};
 check(nametag_target(true,false,false),"target player no living no mobs");
 check(nametag_target(true,true,false),"target player living no mobs");
 check(!nametag_target(false,true,false),"target mob no mobs");
 check(!nametag_target(false,false,true),"target nonliving mobs");
 check(nametag_target(false,true,true),"target mob with mobs");
 check(nametag_target(false,true,true)&&!nametag_target(false,false,true),"target mob gate");
 check(near(nametag_scale(0,1),1),"scale distance 0");
 check(near(nametag_scale(8,1),1),"scale distance 8");
 check(near(nametag_scale(32,1),14.f/18.f),"scale distance 32");
 check(near(nametag_scale(32,2),1.5f),"scale distance 32 scale 2");
 check(near(nametag_scale(32,.5f),7.f/18.f),"scale distance 32 scale .5");
 check(nametag_scale(-1,1)==0,"scale negative distance");
 check(nametag_scale(std::numeric_limits<float>::quiet_NaN(),1)==0,"scale NaN distance");
 check(nametag_scale(std::numeric_limits<float>::infinity(),1)==0,"scale infinite distance");
 check(nametag_scale(8,0)==0&&nametag_scale(8,-1)==0,"scale bad scale");
 check(nametag_scale(8,std::numeric_limits<float>::quiet_NaN())==0,"scale NaN scale");
 check(nametag_scale(8,std::numeric_limits<float>::infinity())==0,"scale infinite scale");
 {auto a=nametag_anchor({1,2,3},{3,6,7});check(near(a.x,2)&&near(a.y,6.2f)&&near(a.z,5),"anchor bbox");}
 {const char raw[]="Alex" "\xC2\xA7" "a" "Smith";check(clean_nametag(raw,true)=="AlexSmith","formatting strips section");
  check(clean_nametag("Alex\r\nSmith",true)=="Alex  Smith","formatting CRLF two spaces");
  check(clean_nametag("A" "\xC2\xA7" "Z" "B",true)=="AB","formatting section Z removed");
  check(clean_nametag("A" "\xC2\xA7" "!" "B",true)==std::string("A")+"\xC2\xA7" "!B","formatting section bang kept");
  check(clean_nametag("A" "\xC2\xA7",true)==std::string("A")+"\xC2\xA7","formatting bare section kept");
  check(clean_nametag("  pad  ",false)=="pad","plain trim only");
  check(clean_nametag("A" "\xC2\xA7" "a" "  B  ",true)=="A  B","formatting trims edges");}
 {check(nametag_name(true,true,"Plain","Custom")=="Custom","name player display custom");
  check(nametag_name(true,true,"Plain","")=="Plain","name player empty custom falls back");
  check(nametag_name(true,false," Plain ","Custom")=="Plain","name player flag off plain");
  check(nametag_name(true,false,"\xC2\xA7" "aPlain","Custom")=="Plain","name player plain without colour codes");
  check(nametag_name(false,true,"Plain","Custom")=="Custom","name mob custom preferred");
  check(nametag_name(false,true,"Plain","").empty(),"name mob empty custom fallback signal");
  check(nametag_name(false,false,"Plain"," Custom ")=="Custom","name mob custom regardless flag");}
 check(nametag_health_color(6)==0xff5c5cffu,"health color 6");
 check(nametag_health_color(6.01f)==0xff5cc2ffu,"health color 6.01");
 check(nametag_health_color(12)==0xff5cc2ffu,"health color 12");
 check(nametag_health_color(12.01f)==0xff9ae870u,"health color 12.01");
 check(nametag_health_color(std::numeric_limits<float>::quiet_NaN())==0xffffffffu,"health color NaN");
 {const float half=std::log(2.f)/18.f;
  check(near(nametag_hurt(0,10,half),.5f),"hurt 0 to .5 half life");
  check(near(nametag_hurt(1,0,half),.5f),"hurt 1 to .5 half life");
  check(nametag_hurt(.4,10,0)==.4f,"hurt dt zero unchanged");
  check(nametag_hurt(0,10,.5f)>.99f,"hurt dt .5 full response");}
 {check(nametag_frame_usable(true,false,1000,1000,7,7,3,3,0,0),"frame usable same context");
  check(!nametag_frame_usable(true,false,1000,1000,7,8,3,3,0,0),"frame usable actor changed");
  check(!nametag_frame_usable(true,false,1000,1000,7,7,3,4,0,0),"frame usable serial changed");
  check(!nametag_frame_usable(true,false,1000,1000,7,7,3,3,0,1),"frame usable dimension changed");
  check(!nametag_frame_usable(true,false,1000,0,7,7,3,3,0,0),"frame usable zero tick");
  check(!nametag_frame_usable(true,false,1000,1000,0,0,3,3,0,0),"frame usable zero actor");
  check(nametag_frame_usable(true,false,1000,1000,7,7,0,0,0,0),"frame usable serial zero");
  check(!nametag_frame_usable(true,false,1000,1000,7,7,0,1,0,0),"frame usable serial zero mismatch");
  check(nametag_frame_usable(true,false,1250,1000,7,7,3,3,0,0),"frame usable age 250");
  check(!nametag_frame_usable(true,false,1251,1000,7,7,3,3,0,0),"frame usable expired");
  check(!nametag_frame_usable(true,false,999,1000,7,7,3,3,0,0),"frame usable future tick");
  check(!nametag_frame_usable(false,false,1000,1000,7,7,3,3,0,0),"frame usable disabled");
  check(!nametag_frame_usable(true,true,1000,1000,7,7,3,3,0,0),"frame usable fault");}
 {auto l=nametag_layout(100,200,1,40,20,30);
  check(near(l.left,46)&&near(l.top,178)&&near(l.right,154)&&near(l.bottom,200),"layout bounds");
  check(near(l.nameX,50)&&near(l.healthX,95)&&near(l.distanceX,120)&&near(l.textY,180),"layout positions");
  auto m=nametag_layout(100,200,1,40,0,30);
  check(near(m.left,59)&&near(m.distanceX,108),"layout missing health gap");}
 check(nametag_durability_color(0)==0xff0000ffu,"durability ratio 0");
 check(nametag_durability_color(1)==0xff00ff00u,"durability ratio 1");
 check(nametag_durability_color(.5f)==0xff00ffffu,"durability ratio .5");
 check(nametag_durability_color(.25f)==0xff007fffu,"durability ratio .25");
 check(nametag_durability_color(.75f)==0xff00ff7fu,"durability ratio .75");
 check(nametag_small(1)==14&&nametag_small(.75f)==11&&nametag_small(2)==28&&nametag_small(.01f)==1,"small text whole sizes");
 check(nametag_fit(14,24,24)==14&&nametag_fit(14,35,24)==9&&nametag_fit(14,1000,24)==1,"fit shrinks to the room");
 check(nametag_fit(14,300,0)==14,"fit without a limit");
 check(nametag_above(100,14,1)==86&&nametag_above(100,14,2)==72&&nametag_above(100.4f,14,1)==86,"lines stacked upwards");
 auto codes=[&](std::initializer_list<NametagEnchant> list){const NametagCodes c=nametag_codes(list.begin(),(int)list.size());std::string all;for(int i=0;i<c.count;++i){if(i)all+=' ';all+=c.text[i];}return all;};
 check(codes({{17,3},{0,4},{26,1}})=="Pr4 Un3 Me","codes of armour");
 check(codes({{14,3},{26,1},{17,3},{12,2},{13,2},{9,5}})=="Sh5 FA2 Kb2 Un3","codes the four most important");
 check(codes({{16,1},{15,5}})=="Ef5 ST","codes of a tool");
 check(codes({})=="","codes nothing");
 check(codes({{9,0},{17,-3},{42,1},{-1,4},{200,5}})=="","codes without a level or unknown");
 check(codes({{26,2},{9,99},{17,100},{0,32767}})=="Pr99+ Sh99 Un99+ Me2","codes unusual levels");
 check(codes({{9,1},{9,4},{9,2}})=="Sh4","codes the highest of a repeated one");
 {std::set<std::string> seen;bool fits=true;for(int id=0;id<=41;++id){const NametagEnchant one{id,100};const NametagCodes c=nametag_codes(&one,1);fits=fits&&c.count==1&&std::strlen(c.text[0])==5;if(c.count==1)seen.insert(c.text[0]);}
  check(fits&&seen.size()==42,"codes one of its own for every enchantment");}
 check(!std::strcmp(nametag_platform(1),"Android")&&!std::strcmp(nametag_platform(2),"iOS")&&!std::strcmp(nametag_platform(7),"Windows")&&!std::strcmp(nametag_platform(8),"Windows"),"platform names 1 to 8");
 check(!std::strcmp(nametag_platform(11),"PlayStation")&&!std::strcmp(nametag_platform(12),"Switch")&&!std::strcmp(nametag_platform(13),"Xbox")&&!std::strcmp(nametag_platform(15),"Linux"),"platform names 11 to 15");
 check(!nametag_platform(0)&&!nametag_platform(-1)&&!nametag_platform(16)&&!nametag_platform(std::numeric_limits<int>::min())&&!nametag_platform(std::numeric_limits<int>::max()),"platform unknown numbers");
 check(nametag_with_platform("Steve",7)=="Steve (Windows)"&&nametag_with_platform("Steve",0)=="Steve","platform after the name");
 {std::unordered_map<uintptr_t,uint64_t> list{{0x1008,0x2000},{0x1010,2},{0x2000,0x2100},{0x2100,0x2200},{0x2120,101},{0x21b8,7},{0x2200,0x2000},{0x2220,202},{0x22b8,13}};std::unordered_map<uint64_t,int32_t> out;
  auto walk=[&](const std::unordered_map<uintptr_t,uint64_t>& memory){return read_player_platforms(0x1000,0xb8,[&](uintptr_t at,auto* value){auto it=memory.find(at);if(it==memory.end())return false;std::memcpy(value,&it->second,sizeof(*value));return true;},&out);};
  check(walk(list)&&out.size()==2&&out[101]==7&&out[202]==13,"platforms of the list");
  auto bad=list;bad.erase(0x22b8);check(!walk(bad),"platforms unreadable entry");
  bad=list;bad[0x1010]=1;check(!walk(bad),"platforms list longer than its size");
  bad=list;bad[0x1010]=3;check(!walk(bad),"platforms list shorter than its size");
  bad=list;bad[0x2200]=0x2100;check(!walk(bad),"platforms list that never ends");
  bad=list;bad[0x1010]=4097;check(!walk(bad),"platforms absurd size");
  bad=list;bad[0x1008]=0;check(!walk(bad),"platforms no list");
  check(walk({{0x1008,0x2000},{0x1010,0},{0x2000,0x2000}})&&out.empty(),"platforms empty list");
  int reads=0;check(!read_player_platforms(0x1000,0xb8,[&](uintptr_t at,auto* value){uint64_t raw=list[at];if(at==0x1010&&reads++)raw=3;std::memcpy(value,&raw,sizeof(*value));return true;},&out),"platforms list that changed meanwhile");
  check(!read_player_platforms(0,0xb8,[](uintptr_t,auto*){return true;},&out),"platforms no container");}
 auto packed=[](std::initializer_list<int> ids){uint64_t value=0;int at=0;for(int id:ids)value|=(uint64_t)id<<(at++*7+1);return value;};
 {const NametagEffects none=nametag_effects(0);check(none.lines==0,"effects none");
  const NametagEffects one=nametag_effects(packed({1}));check(one.lines==1&&!std::strcmp(one.text[0],"Speed"),"effects one");
  const NametagEffects ambient=nametag_effects(packed({1,5})|1|1<<7);check(ambient.lines==1&&!std::strcmp(ambient.text[0],"Speed, Strength"),"effects ambient bit ignored");
  const NametagEffects full=nametag_effects(packed({1,2,3,4,5,6,7,8}));check(full.lines==3&&!std::strcmp(full.text[0],"Speed, Slowness, Haste")&&!std::strcmp(full.text[1],"Fatigue, Strength, Healing")&&!std::strcmp(full.text[2],"Harming, Jump Boost"),"effects eight on three lines");
  const NametagEffects odd=nametag_effects(packed({39,16,0,16,63,38}));check(odd.lines==1&&!std::strcmp(odd.text[0],"Night Vision, Freezing"),"effects unknown and repeated left out");
  check(nametag_effects(~0ull).lines==0,"effects no known id");
  size_t longest=0;std::set<std::string> names;for(int id=1;id<=38;++id){const NametagEffects e=nametag_effects(packed({id}));if(e.lines!=1||!e.text[0][0])continue;names.insert(e.text[0]);longest=std::max(longest,std::strlen(e.text[0]));}
  check(names.size()==38&&longest*3+4<sizeof(none.text[0]),"effects three names fit a line");}
 if(failures){std::fprintf(stderr,"%d checks failed\n",failures);return 1;}
 std::printf("visual nametags checks passed\n");return 0;
}
