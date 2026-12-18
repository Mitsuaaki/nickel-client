// Path Finder geometry, mining bounds, timing and selection rules independent of the game.
#pragma once

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace game {
// A mined ore can yield its block (Silk Touch), a raw material or a processed drop.
struct PfLoot {
 std::string block,raw,product;
 static std::string_view bare(std::string_view id){
  if(id.substr(0,10)=="minecraft:")id.remove_prefix(10);
  return id;
 }
 bool known()const{return !product.empty();}
 bool accepts(std::string_view name)const{
  const auto id=bare(name);
  return !known()||id==block||id==product||(!raw.empty()&&id==raw);
 }
 static PfLoot selection(const std::string& pattern){
  if(pattern.empty()||pattern.find('*')!=std::string::npos)return {};
  auto loot=expected(pattern);
  return loot.known()?loot:expected(pattern+"_ore");
 }
 bool partialProduct(std::string_view item,int count)const{
  return known()&&count>0&&count<64&&bare(item)==product;
 }
 static PfLoot expected(std::string_view name){
  const auto id=bare(name);
  if(id.find(':')!=std::string_view::npos)return {};
  auto base=id;
  if(base.substr(0,10)=="deepslate_")base.remove_prefix(10);
  if(base=="emerald_ore")return {std::string(id),{},"emerald"};
  if(base=="diamond_ore")return {std::string(id),{},"diamond"};
  if(base=="coal_ore")return {std::string(id),{},"coal"};
  if(base=="iron_ore")return {std::string(id),"raw_iron","iron_ingot"};
  if(base=="gold_ore")return {std::string(id),"raw_gold","gold_ingot"};
  if(base=="copper_ore")return {std::string(id),"raw_copper","copper_ingot"};
  if(base=="redstone_ore"||base=="lit_redstone_ore")return {std::string(id),"redstone_ore","redstone"};
  if(base=="lapis_ore")return {std::string(id),"dye","lapis_lazuli"};
  if(base=="nether_gold_ore")return {std::string(id),"gold_nugget","gold_ingot"};
  if(base=="quartz_ore"||base=="nether_quartz_ore")return {std::string(id),{},"quartz"};
  return {};
 }
};
struct PfP{int x=0,y=0,z=0;};
inline bool operator==(const PfP& a,const PfP& b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
inline bool operator!=(const PfP& a,const PfP& b){return !(a==b);}
inline PfP PfAdd(const PfP& a,int dx,int dy,int dz){return PfP{a.x+dx,a.y+dy,a.z+dz};}
inline uint64_t PfKey(const PfP& p){return ((uint64_t)(uint32_t)(p.x&0x3ffffff)<<38)|((uint64_t)(uint32_t)(p.z&0x3ffffff)<<12)|(uint64_t)((p.y+64)&0xfff);}
inline float PfAngleDelta(float a,float b){return std::remainder(a-b,360.f);}

// Only ore selection is bounded. A player can walk around the box to reach a face.
struct PfMineArea {
    PfP lo{},hi{};
    bool enabled=false;
    bool contains(const PfP& p) const {
        return !enabled||(lo.x<=p.x&&p.x<=hi.x&&lo.y<=p.y&&p.y<=hi.y&&lo.z<=p.z&&p.z<=hi.z);
    }
    bool overlapsChunk(int x,int z) const {
        return !enabled||(x*16<=hi.x&&x*16+15>=lo.x&&z*16<=hi.z&&z*16+15>=lo.z);
    }
};

inline bool PfParseArea(const std::vector<std::string>& words,PfMineArea& area){
    if(words.size()!=8)return false;
    int a[6]{};
    for(int i=0;i<6;++i){
        const auto& w=words[i+2];
        const char* end=w.data()+w.size();
        const auto parsed=std::from_chars(w.data(),end,a[i]);
        const int limit=i%3==1?2048:30000000;
        if(parsed.ec!=std::errc{}||parsed.ptr!=end||a[i]<-limit||a[i]>limit)return false;
    }
    for(int i=0;i<3;++i)if(a[i]>a[i+3])std::swap(a[i],a[i+3]);
    area={{a[0],a[1],a[2]},{a[3],a[4],a[5]},true};
    return true;
}

// Count only active time, including time spent waiting for a respawn.
struct PfSessionTime {
    int64_t elapsed=0,last=0;
    void update(int64_t now,bool paused){
        if(last&&now>last)elapsed+=now-last;
        last=paused?0:now;
    }
    std::string stats(int mined) const {
        const int64_t sec=elapsed/1000000000;
        std::string s=std::to_string(sec/60)+(sec%60<10?":0":":")+std::to_string(sec%60);
        if(sec>=10)s+="  |  "+std::to_string((int64_t)mined*3600/sec)+"/h";
        return s;
    }
};

// Project steady ground motion a few ticks ahead. Discard stale samples and teleports.
struct PfFollowMotion {
    float x=0,z=0,vx=0,vz=0;
    int64_t tick=-1;
    PfP sample(const PfP& feet,float px,float pz,int64_t now){
        const int64_t dt=now-tick;
        const float dx=px-x,dz=pz-z;
        if(tick<0||dt<=0||dt>4||dx*dx+dz*dz>dt*dt||dx*vx+dz*vz<0){
            vx=vz=0;
        }else{
            vx=.55f*vx+.45f*dx/dt;
            vz=.55f*vz+.45f*dz/dt;
        }
        x=px;z=pz;tick=now;
        const float scale=std::min(5.f,1.8f/std::max(.01f,std::hypot(vx,vz)));
        return PfAdd(feet,(int)std::round(vx*scale),0,(int)std::round(vz*scale));
    }
};

// Estimate ticks to turn and approach. Fast Mine favours short turns over proximity.
inline float PfMineScore(float distance,float reach,float angle,float turnSpeed,bool fast,bool exposed){
    const float walk=std::max(0.f,distance-reach)*4.f;
    const float turn=angle/std::max(1.f,turnSpeed);
    return walk+turn*(fast?2.f:1.f)+distance*(fast?.08f:.45f)+(exposed?0.f:8.f);
}

// Work in reach first, then supported placements, proximity and reuse of the held material.
inline float PfBuildScore(float distance,bool inReach,bool supported,bool sameMaterial){
    return (inReach?0.f:10000.f)+(supported?0.f:1000.f)+std::min(900.f,distance)-(sameMaterial?1.5f:0.f);
}
} // namespace game
