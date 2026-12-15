// Trajectories: computed on the render thread (LevelRenderPrep, hook #21).
// - held item (without "minecraft:"): bow/arrow 0 (only the bow counts), snowball 1, egg/blue_egg/brown_egg 2,
// ender_pearl 3, fishing_rod/fishing_hook 4; Dynamic mode uses the default (BDS) parameters;
// - bow: speed = 3 * power/3, power = Item->vtable[0x28](item, stack, use duration (actor->vtable[0x498]), alpha),
// nothing if duration <= 0 or power <= 0; alpha = *(*(ClientInstance+0xe8)+8) clamped to [0,1];
// - local player origin: game function 0x2ceda40(&out, actor, alpha); other players: RenderPosition - Offsets + 1.62001;
// angles *(actor+0x250): [0] pitch, [1] yaw; direction (-sin yaw*cos pitch, -sin pitch, cos yaw*cos pitch);
// - at most 200 steps, distance <= 256; water drag if the material (*(BlockLegacy+0x28)) == 5 at block floor(pos)
// (block = region->vtable[0x28](region, &pos)); order 0: move with the old velocity; order 1: with the new one;
// - block collision: BlockSource::clip = region->vtable[0x198] (liquids 0, second flag 1, steps = floor(length)+1,
// shooter actor, std::function filter that always returns true); mobs: boxes *(actor+0x248) of living actors
// (ActorTypeComponent & 0x100) within 256, inflated by 0.3; block hit -> the cell; mob hit -> point +/- 0.1;
// - drawing: polyline with Color / Thickness and impact box (12 edges) if Impact, material name_tag_depth_tested; the
// first point is dropped when the origin is closer to the camera than "speed" blocks.
// - Learn Custom Items: a right-click with an item that is not one of these arms the learner for 1 s; the first new actor
// (not a mob, not a dropped item) that appears within 4 blocks of the player, moving within 50 degrees of where the
// player looked, is followed until it disappears, stops for
// 300 ms, or after 1.5 s / 40 positions. Its motion when it appears (StateVector actor+0x240 -> +0x18, sent by the server
// with the actor) is the launch velocity: speed = its length, pitch offset = its pitch minus the player's pitch at the
// click. Each new position (StateVector +0) is kept; gravity (0..0.2) and drag (0.80..1.00) are the pair whose simulated
// path (move then velocity x drag minus gravity, or the other order, as the drawing does) from the first position
// passes closest to the others (shape only: the positions arrive at uneven times). Kept when the mean distance is below 0.25 block, saved per
// item name in %APPDATA%\Nickel\projectiles.ini (averaged over up to 4 throws), then drawn with these values.
// "Other Players" only walks PlayerComponent entities (mobs' held items are not read), and other players' yaw comes
// from *(actor+0x250) rather than their head rotation.
// 1.26.70 (reports/port-1.26.70/combatb.md): actor +0x240 / +0x248 / +0x250 -> +8 and +0x5e0 -> +0x5f8 (F_ACTOR), use
// duration actor->vtable[0x498] -> [0x4a8], BlockSource::clip region->vtable[0x198] -> [0x1a0] (same arguments, same
// hit result); Item vtable[0x28], region vtable[0x28], Block +0x68, material +0x28 (water 5), the dimension chain
// *(actor+0x1f0) -> vtable[0x68] and the component sizes did not move.
#pragma once
#include "game_hand.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <ShlObj.h>
#include <string>
#include <vector>

namespace game {
struct TrajectoryShared{SRWLOCK lock=SRWLOCK_INIT;volatile long enabled=0,fault=0,seen=0;float color[4]{.298f,.8f,1,1},thickness=1.5f;bool impact=true,others=false,learn=true;void(*log)(const char*)=nullptr;};
inline TrajectoryShared& Trajectory(){static TrajectoryShared* shared=new TrajectoryShared;return *shared;}
struct TrajectoryParams{float speed,gravity,air,water;bool order;float extra,factor;bool normalized;float pitch=0;};   // pitch: launch angle added (learned items)
// ---- Learned add-on throwables
struct LearnedThrow{float speed=0,gravity=0,drag=1,pitch=0;int throws=0,order=0;};   // order: as TrajectoryParams
struct TrajectoryLearnShared{std::mutex guard;std::map<std::string,LearnedThrow> items;bool loaded=false;
 // render thread only
 bool wasDown=false,armed=false;double armedAt=0,firstAt=0,movedAt=0;std::string item;float look=0,lookYaw=0;std::set<uint32_t> before;uint32_t entity=0;std::vector<std::array<double,4>> samples;float launch[3]{};};
inline TrajectoryLearnShared& TrajectoryLearn(){static auto* s=new TrajectoryLearnShared;return *s;}
inline double TrajectoryNowMs(){return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();}
inline std::wstring TrajectoryLearnFile(){PWSTR base=nullptr;std::wstring out;if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData,0,nullptr,&base))&&base){out=std::wstring(base)+L"\\Nickel";CreateDirectoryW(out.c_str(),nullptr);out+=L"\\projectiles.ini";}if(base)CoTaskMemFree(base);return out;}
inline void TrajectoryLearnLoad(TrajectoryLearnShared& L){if(L.loaded)return;L.loaded=true;const std::wstring file=TrajectoryLearnFile();if(file.empty())return;
 std::vector<wchar_t> buf(32768);const DWORD n=GetPrivateProfileSectionW(L"items",buf.data(),(DWORD)buf.size(),file.c_str());
 for(const wchar_t* at=buf.data();at<buf.data()+n&&*at;at+=wcslen(at)+1){std::wstring line=at;const size_t eq=line.find(L'=');if(eq==std::wstring::npos)continue;
  std::string name;for(wchar_t ch:line.substr(0,eq))name+=(char)ch;LearnedThrow t{};if(swscanf_s(line.c_str()+eq+1,L"%f %f %f %f %d %d",&t.speed,&t.gravity,&t.drag,&t.pitch,&t.throws,&t.order)>=5&&t.speed>0)L.items[name]=t;}}
inline void TrajectoryLearnSave(const std::string& name,const LearnedThrow& t){const std::wstring file=TrajectoryLearnFile();if(file.empty())return;wchar_t value[128];
 swprintf_s(value,L"%.4f %.5f %.4f %.2f %d %d",t.speed,t.gravity,t.drag,t.pitch,t.throws,t.order);WritePrivateProfileStringW(L"items",std::wstring(name.begin(),name.end()).c_str(),value,file.c_str());}
inline std::string TrajectoryLower(const char* s){std::string n=s;for(auto& ch:n)ch=(char)tolower((unsigned char)ch);return n;}
inline bool TrajectoryKind(const char* name,int* kind){
 const char* n=!strncmp(name,"minecraft:",10)?name+10:name;
 if(!strcmp(n,"bow")||!strcmp(n,"arrow"))*kind=0;else if(!strcmp(n,"snowball"))*kind=1;else if(!strcmp(n,"egg")||!strcmp(n,"blue_egg")||!strcmp(n,"brown_egg"))*kind=2;
 else if(!strcmp(n,"ender_pearl"))*kind=3;else if(!strcmp(n,"fishing_rod")||!strcmp(n,"fishing_hook"))*kind=4;else return false;return true;
}
inline TrajectoryParams TrajectoryBds(int kind){
 switch(kind){case 0:return {3.f,.05f,.99f,.6f,false,0,0,false};case 1:case 2:return {1.5f,.03f,.99f,.6f,false,0,0,false};case 3:return {1.5f,.025f,1.f,1.f,false,0,0,false};
  case 4:return {1.5f,.036799997f,.92f,.828f,true,.0075f,.4f,true};default:return {0,.05f,.99f,.6f,false,0,0,false};}
}
// Launch speed of a drawn bow. The item's power function (vtable[0x28]) is used when it answers; on the builds where
// it returns 0 the speed is computed from the draw time: the use duration counts down from 72000 ticks, t = ticks drawn
// / 20, power = (t*t + 2t) / 3 capped at 1, speed = 3 * power (a full draw takes one second).
inline float BowLaunchSpeed(float power,int duration){if(power>0&&std::isfinite(power))return power;
 const int drawn=duration>36000?72000-duration:duration;if(drawn<=0)return 0;const float t=(float)drawn/20.f;const float f=std::min(1.f,(t*t+2.f*t)/3.f);return 3.f*f;}
// Item in the selected slot (*(actor+0x5e0): slot +0x10, container *(+0xb8), vtable[0x38])
inline bool TrajectoryPrepare(const Context& context,uint64_t actor,float alpha,TrajectoryParams* out){
 uint64_t supplies{},inventory{};int32_t selected{};if(!Read(actor+F_ACTOR(0x5e0),&supplies)||!supplies||!Read(supplies+0x10,&selected)||selected<0||selected>40||!Read(supplies+0xb8,&inventory)||!inventory)return false;
 const uint64_t get=Virtual(context,inventory,0x38);if(!get)return false;const uint64_t stack=reinterpret_cast<uint64_t(*)(uint64_t,int)>(get)(inventory,selected);if(!ValidStack(stack))return false;
 const uint64_t item=ItemOf(stack);char full[64]{};if(!item||!Text(item+0xd8,full,sizeof(full)))return false;int kind{};
 if(!TrajectoryKind(full,&kind)){bool learn;auto& shared=Trajectory();AcquireSRWLockShared(&shared.lock);learn=shared.learn;ReleaseSRWLockShared(&shared.lock);if(!learn)return false;
  auto& L=TrajectoryLearn();std::lock_guard<std::mutex> g(L.guard);TrajectoryLearnLoad(L);auto f=L.items.find(TrajectoryLower(full));if(f==L.items.end())return false;
  *out={f->second.speed,f->second.gravity,f->second.drag,.6f,f->second.order!=0,0,0,false,f->second.pitch};return true;}
 TrajectoryParams params=TrajectoryBds(kind);
 if(kind==0){const char* n=!strncmp(full,"minecraft:",10)?full+10:full;if(strcmp(n,"bow"))return false;
  const uint64_t useOf=Virtual(context,actor,VT_ACTOR(0x498));const int duration=useOf?reinterpret_cast<int(*)(uint64_t)>(useOf)(actor):0;if(duration<=0)return false;
  const uint64_t powerOf=Virtual(context,item,VT_ITEM(0x28));if(!powerOf)return false;const float power=reinterpret_cast<float(*)(uint64_t,uint64_t,int,float)>(powerOf)(item,stack,duration,alpha);
  params.speed=BowLaunchSpeed(power,duration);if(!(params.speed>0))return false;}
 *out=params;return true;
}
struct TrajectoryBody{float box[6];uint64_t actor;};
// Ray [from,to] against a box; entry t in [0,1]
inline bool TrajectoryRay(const float* box,const float* from,const float* to,float* t){
 float lo=0,hi=1;for(int i=0;i<3;++i){const float d=to[i]-from[i];if(std::fabs(d)>=1e-6f){float a=(box[i]-from[i])/d,b=(box[i+3]-from[i])/d;if(a>b)std::swap(a,b);lo=std::max(lo,a);hi=std::min(hi,b);if(lo>hi)return false;}
  else if(from[i]<box[i]||from[i]>box[i+3])return false;}*t=lo;return true;
}
// Living actors other than the shooter, with a box within 256 of the origin, inflated by 0.3
inline void TrajectoryBodies(const Context& context,uint64_t shooter,const float* start,std::vector<TrajectoryBody>& out){
 out.clear();uintptr_t owners{};if(!Storage(context.registry,Fnv("ActorOwnerComponent"),&owners))return;uint64_t begin{},end{};if(!Read(owners+0x20,&begin)||!Read(owners+0x28,&end)||end<begin||(end-begin)>4*65536)return;
 for(uint64_t at=begin;at<end;at+=4){uint32_t entity{};uintptr_t slot{},element{};uint64_t actor{},box{};float b[6];if(!Read(at,&entity)||entity>=0xfffc0000u)continue;
  if(!InStorage(owners,entity,8,&slot)||!Read(slot,&actor)||!actor||actor==shooter)continue;int32_t type{};if(!Element(context.registry,entity,"ActorTypeComponent",4,&element)||!Read(element,&type)||!(type&0x100))continue;
  if(!Read(actor+F_ACTOR(0x248),&box)||!box||!Floats(box,b,6))continue;float d2=0;for(int i=0;i<3;++i){const float c=std::clamp(start[i],b[i],b[i+3])-start[i];d2+=c*c;}if(std::sqrt(d2)>256)continue;
  TrajectoryBody body{{b[0]-.3f,b[1]-.3f,b[2]-.3f,b[3]+.3f,b[4]+.3f,b[5]+.3f},actor};out.push_back(body);}
}
struct TrajectoryPath{std::vector<std::array<float,3>> points;bool hit=false;float box[6]{};uint64_t actor=0;};   // actor: the mob hit, 0 for a block
// Flight simulation
inline void TrajectorySimulate(const Context& context,uint64_t shooter,uint64_t region,const TrajectoryParams& p,const float* start,const float* velocity,const std::vector<TrajectoryBody>& bodies,TrajectoryPath& path){
 path.points.clear();path.hit=false;path.actor=0;for(int i=0;i<3;++i)if(!std::isfinite(start[i])||!std::isfinite(velocity[i]))return;
 const uint64_t clipOf=Virtual(context,region,VT_BLOCKSOURCE(0x198)),blockOf=Virtual(context,region,VT_BLOCKSOURCE(0x28));if(!clipOf||!blockOf)return;
 using Clip=void*(*)(uint64_t,void*,const float*,const float*,bool,bool,int,bool,bool,uint64_t,const std::function<bool()>*,bool);
 static const std::function<bool()> accept=[]{return true;};
 float pos[3]={start[0],start[1],start[2]},v[3]={velocity[0],velocity[1],velocity[2]},travelled=0;path.points.push_back({pos[0],pos[1],pos[2]});
 for(int step=0;step<200&&travelled<256.f;++step){
  int cell[3]={(int)std::floor(pos[0]),(int)std::floor(pos[1]),(int)std::floor(pos[2])};const uint64_t block=reinterpret_cast<uint64_t(*)(uint64_t,int*)>(blockOf)(region,cell);
  uint64_t legacy{};uint8_t material{};const bool water=block&&Read(block+0x68,&legacy)&&legacy&&Read(legacy+0x28,&material)&&material==5;const float f=water?p.water:p.air;
  const float nv[3]={v[0]*f,v[1]*f-p.gravity,v[2]*f};const float d[3]={p.order?nv[0]:v[0],p.order?nv[1]:v[1],p.order?nv[2]:v[2]};v[0]=nv[0];v[1]=nv[1];v[2]=nv[2];
  float length=std::sqrt(d[0]*d[0]+d[1]*d[1]+d[2]*d[2]);if(length<=1e-6f)continue;const float scale=std::min(1.f,(256.f-travelled)/length);
  const float to[3]={pos[0]+d[0]*scale,pos[1]+d[1]*scale,pos[2]+d[2]*scale};const float span=std::sqrt((to[0]-pos[0])*(to[0]-pos[0])+(to[1]-pos[1])*(to[1]-pos[1])+(to[2]-pos[2])*(to[2]-pos[2]));
  alignas(16) uint8_t result[0x200]{};reinterpret_cast<Clip>(clipOf)(region,result,pos,to,false,true,(int)std::floor(span)+1,false,false,shooter,&accept,false);
  uint64_t weak{};memcpy(&weak,result+0x40,8);if(weak){if(InterlockedDecrement((volatile long*)(weak+0xc))==0){uint64_t table{},release{};if(Read(weak,&table)&&Read(table+8,&release)&&release)reinterpret_cast<void(*)(uint64_t)>(release)(weak);}}
  int type{};memcpy(&type,result+0x18,4);bool any=false,onBlock=false;float best=0;
  if(type==0){float hp[3];memcpy(hp,result+0x2c,12);const float a=std::sqrt((hp[0]-pos[0])*(hp[0]-pos[0])+(hp[1]-pos[1])*(hp[1]-pos[1])+(hp[2]-pos[2])*(hp[2]-pos[2]));best=span>0?a/span:0;any=true;onBlock=true;}
  uint64_t struck=0;for(const auto& body:bodies){float t{};if(TrajectoryRay(body.box,pos,to,&t)&&(!any||t<best)){best=t;any=true;onBlock=false;struck=body.actor;}}
  if(any){const float hit[3]={pos[0]+(to[0]-pos[0])*best,pos[1]+(to[1]-pos[1])*best,pos[2]+(to[2]-pos[2])*best};
   if(onBlock){int b[3];memcpy(b,result+0x20,12);for(int i=0;i<3;++i){path.box[i]=(float)b[i];path.box[i+3]=(float)b[i]+1;}}else for(int i=0;i<3;++i){path.box[i]=hit[i]-.1f;path.box[i+3]=hit[i]+.1f;}
   path.hit=true;path.actor=onBlock?0:struck;path.points.push_back({hit[0],hit[1],hit[2]});return;}
  pos[0]=to[0];pos[1]=to[1];pos[2]=to[2];path.points.push_back({pos[0],pos[1],pos[2]});travelled+=span;
 }
}
// Initial velocity of a throw along (yaw, pitch) in degrees: the type's speed, or for the fishing hook (normalized) the
// shooter's motion plus factor x direction, renormalized to the speed.
inline void TrajectoryVelocity(const TrajectoryParams& p,const float* motion,float yaw,float pitch,float* vel){
 const float r=.017453292f,cp=std::cos(pitch*r),sy=std::sin(yaw*r),sp=std::sin(pitch*r),cy=std::cos(yaw*r);const float dir[3]={-sy*cp,-sp,cy*cp};
 if(!p.normalized){for(int i=0;i<3;++i)vel[i]=dir[i]*p.speed;return;}
 float w[3];for(int i=0;i<3;++i)w[i]=motion[i]+p.factor*dir[i];const float l=std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);if(l>1e-6f)for(int i=0;i<3;++i)vel[i]=w[i]/l*p.speed;else vel[0]=vel[1]=vel[2]=0;}
// Script trace (projectile.trace): flight of a `kind` projectile thrown by the local player from `start` along (yaw,
// pitch), with the type's default (BDS) parameters; mobs are hit as in the drawing.
inline bool TrajectoryTrace(const Context& c,int kind,const float* start,float yaw,float pitch,TrajectoryPath* path){
 uint64_t owner{};if(!Read(c.actor+F_ACTOR(0x1f0),&owner)||!owner)return false;const uint64_t regionOf=Virtual(c,owner,0x68);if(!regionOf)return false;const uint64_t region=reinterpret_cast<uint64_t(*)(uint64_t)>(regionOf)(owner);if(!region)return false;
 const TrajectoryParams p=TrajectoryBds(kind);float motion[3]{};uint64_t state{};if(Read(c.actor+F_ACTOR(0x240),&state)&&state)Floats(state+0x18,motion,3);
 float vel[3];TrajectoryVelocity(p,motion,yaw,pitch,vel);std::vector<TrajectoryBody> bodies;TrajectoryBodies(c,c.actor,start,bodies);TrajectorySimulate(c,c.actor,region,p,start,vel,bodies,*path);return path->hit;}
// Lines for one shooter, appended to `out` (world coordinates)
template<class Emit> inline void TrajectoryShooter(const Context& context,uint64_t actor,const TrajectoryParams& p,const float* start,float yaw,float pitch,const float* camera,Emit emit){
 uint64_t owner{};if(!Read(actor+F_ACTOR(0x1f0),&owner)||!owner)return;const uint64_t regionOf=Virtual(context,owner,0x68);if(!regionOf)return;const uint64_t region=reinterpret_cast<uint64_t(*)(uint64_t)>(regionOf)(owner);if(!region)return;
 std::vector<TrajectoryBody> bodies;TrajectoryBodies(context,actor,start,bodies);pitch=std::clamp(pitch+p.pitch,-90.f,90.f);
 uint64_t state{};float motion[3]{};if(Read(actor+F_ACTOR(0x240),&state)&&state)Floats(state+0x18,motion,3);
 const float r=.017453292f,cp=std::cos(pitch*r),sy=std::sin(yaw*r),sp=std::sin(pitch*r),cy=std::cos(yaw*r);const float dir[3]={-sy*cp,-sp,cy*cp};float vel[3];
 if(!p.normalized){for(int i=0;i<3;++i)vel[i]=dir[i]*p.speed;}
 else{float w[3];for(int i=0;i<3;++i)w[i]=motion[i]+p.factor*dir[i];const float l=std::sqrt(w[0]*w[0]+w[1]*w[1]+w[2]*w[2]);if(l>1e-6f)for(int i=0;i<3;++i)vel[i]=w[i]/l*p.speed;else vel[0]=vel[1]=vel[2]=0;}
 TrajectoryPath path;TrajectorySimulate(context,actor,region,p,start,vel,bodies,path);
 if(!path.points.empty()){const float dx=start[0]-camera[0],dy=start[1]-camera[1],dz=start[2]-camera[2];if(std::sqrt(dx*dx+dy*dy+dz*dz)<p.speed)path.points.erase(path.points.begin());}
 emit(path);
}
// Shape fit of a followed flight (samples: ms, x, y, z; launch: velocity at the first) -> gravity and drag.
inline bool TrajectoryFit(const std::vector<std::array<double,4>>& s,const float* launch,float look,LearnedThrow* out,double* error){
 *error=0;const double sp=std::sqrt((double)launch[0]*launch[0]+(double)launch[1]*launch[1]+(double)launch[2]*launch[2]);if(s.size()<4||!(sp>.05&&sp<10))return false;
 double low=s[0][2];for(auto& q:s)low=std::min(low,q[2]);double best=1e30;float bg=0,bd=1;int bo=0;std::vector<std::array<double,3>> path;path.reserve(160);
 for(int order=0;order<2;++order)for(int di=0;di<=40;++di)for(int gi=0;gi<=80;++gi){const double d=.80+di*.005,g=gi*.0025;path.clear();double p[3]={s[0][1],s[0][2],s[0][3]},v[3]={launch[0],launch[1],launch[2]};path.push_back({p[0],p[1],p[2]});
  for(int k=0;k<150&&p[1]>low-4;++k){if(!order)for(int i=0;i<3;++i)p[i]+=v[i];for(int i=0;i<3;++i)v[i]*=d;v[1]-=g;if(order)for(int i=0;i<3;++i)p[i]+=v[i];path.push_back({p[0],p[1],p[2]});}
  double e=0;for(size_t i=1;i<s.size();++i){double m=1e30;for(size_t j=1;j<path.size();++j){const auto& a=path[j-1];const auto& b=path[j];double ab[3],ap[3],l=0,t=0;
    for(int k=0;k<3;++k){ab[k]=b[k]-a[k];ap[k]=s[i][1+k]-a[k];l+=ab[k]*ab[k];t+=ab[k]*ap[k];}t=l>1e-12?std::clamp(t/l,0.0,1.0):0;double q=0;for(int k=0;k<3;++k){const double r=ap[k]-ab[k]*t;q+=r*r;}m=std::min(m,q);}e+=std::sqrt(m);}
  e/=(double)(s.size()-1);if(e<best){best=e;bg=(float)g;bd=(float)d;bo=order;}}
 *error=best;if(best>.25)return false;out->speed=(float)sp;out->gravity=bg;out->drag=bd;out->order=bo;out->pitch=std::clamp((float)(-std::asin(std::clamp(launch[1]/sp,-1.0,1.0))/.017453292)-look,-45.f,45.f);return true;}
// Learn Custom Items, once per frame on the render thread (see the header).
inline void TrajectoryLearnFrame(const Context& c){auto& L=TrajectoryLearn();const double now=TrajectoryNowMs();const bool down=(overlay::AsyncKey(VK_RBUTTON)&0x8000)!=0;const bool press=down&&!L.wasDown;L.wasDown=down;
 uintptr_t owners{};uint64_t begin{},end{};const bool walk=Storage(c.registry,Fnv("ActorOwnerComponent"),&owners)&&Read(owners+0x20,&begin)&&Read(owners+0x28,&end)&&end>=begin&&(end-begin)<=4*65536;
 auto state=[&](uint64_t actor,float* p,float* m){uint64_t sv{};return Read(actor+F_ACTOR(0x240),&sv)&&sv&&Floats(sv,p,3)&&(!m||Floats(sv+0x18,m,3));};
 auto log=[&](const std::string& m){auto& t=Trajectory();if(t.log)t.log(m.c_str());};
 if(press&&!L.entity&&walk){uint64_t supplies{},inventory{};int32_t selected{};char full[64]{};
  if(Read(c.actor+F_ACTOR(0x5e0),&supplies)&&supplies&&Read(supplies+0x10,&selected)&&selected>=0&&selected<=40&&Read(supplies+0xb8,&inventory)&&inventory)
   if(const uint64_t get=Virtual(c,inventory,0x38)){const uint64_t stack=reinterpret_cast<uint64_t(*)(uint64_t,int)>(get)(inventory,selected);int kind{};
    if(ValidStack(stack))if(const uint64_t item=ItemOf(stack))if(Text(item+0xd8,full,sizeof(full))&&!TrajectoryKind(full,&kind)){uint64_t rotation{};float angles[2]{};
     L.armed=true;L.armedAt=now;L.item=TrajectoryLower(full);if(Read(c.actor+F_ACTOR(0x250),&rotation)&&rotation&&Floats(rotation,angles,2)){L.look=angles[0];L.lookYaw=angles[1];}else{L.look=L.lookYaw=0;}L.before.clear();
     for(uint64_t at=begin;at<end;at+=4){uint32_t e{};if(Read(at,&e))L.before.insert(e);}}}}
 if(L.armed&&!L.entity){if(now-L.armedAt>1000.0||!walk){L.armed=false;return;}float me[3]{};if(!state(c.actor,me,nullptr))return;
  for(uint64_t at=begin;at<end;at+=4){uint32_t e{};uintptr_t slot{},element{};uint64_t actor{};int32_t type{};float p[3]{},m[3]{};if(!Read(at,&e)||e>=0xfffc0000u||e==c.entity||L.before.count(e))continue;
   if(!InStorage(owners,e,8,&slot)||!Read(slot,&actor)||!actor||Has(c.registry,e,"PlayerComponent"))continue;if(Element(c.registry,e,"ActorTypeComponent",4,&element)&&Read(element,&type)&&((type&0x100)||type==64||type==69))continue;
   if(!state(actor,p,m))continue;const float dx=p[0]-me[0],dy=p[1]-me[1],dz=p[2]-me[2];if(dx*dx+dy*dy+dz*dz>16.f){L.before.insert(e);continue;}
   {const float r=.017453292f,cp=std::cos(L.look*r);const float dir[3]={-std::sin(L.lookYaw*r)*cp,-std::sin(L.look*r),std::cos(L.lookYaw*r)*cp};const float l=std::sqrt(m[0]*m[0]+m[1]*m[1]+m[2]*m[2]);
    if(!(l>.05f)||(m[0]*dir[0]+m[1]*dir[1]+m[2]*dir[2])/l<.64f){L.before.insert(e);continue;}}   // not thrown where the player looks (50 degrees)
   L.entity=e;L.firstAt=L.movedAt=now;L.samples.clear();L.samples.push_back({now,p[0],p[1],p[2]});memcpy(L.launch,m,12);return;}
  return;}
 if(!L.entity)return;
 uintptr_t slot{};uint64_t actor{};float p[3]{};const bool alive=walk&&InStorage(owners,L.entity,8,&slot)&&Read(slot,&actor)&&actor&&state(actor,p,nullptr);
 if(alive){const auto& last=L.samples.back();if(std::fabs(p[0]-last[1])+std::fabs(p[1]-last[2])+std::fabs(p[2]-last[3])>1e-4){L.samples.push_back({now,p[0],p[1],p[2]});L.movedAt=now;}}
 if(alive&&now-L.movedAt<300.0&&now-L.firstAt<1500.0&&L.samples.size()<40)return;
 LearnedThrow t{};double error=0;const bool ok=TrajectoryFit(L.samples,L.launch,L.look,&t,&error);char line[256];
 if(ok){std::lock_guard<std::mutex> g(L.guard);TrajectoryLearnLoad(L);auto& kept=L.items[L.item];const int n=std::min(kept.throws,3);
  if(n>0){kept.speed=(kept.speed*n+t.speed)/(n+1);kept.gravity=(kept.gravity*n+t.gravity)/(n+1);kept.drag=(kept.drag*n+t.drag)/(n+1);kept.pitch=(kept.pitch*n+t.pitch)/(n+1);}
  else{const int throws=kept.throws;kept=t;kept.throws=throws;}if(n>0&&kept.order!=t.order){const int throws=kept.throws;kept=t;kept.throws=throws;}++kept.throws;TrajectoryLearnSave(L.item,kept);
  snprintf(line,sizeof(line),"Trajectories: learned %s from %d positions (off by %.3f): speed %.3f gravity %.4f drag %.3f pitch %+.1f order %d, throw %d",L.item.c_str(),(int)L.samples.size(),error,kept.speed,kept.gravity,kept.drag,kept.pitch,kept.order,kept.throws);}
 else snprintf(line,sizeof(line),"Trajectories: %s not learned (%d positions, launch speed %.3f, off by %.3f)",L.item.c_str(),(int)L.samples.size(),std::sqrt(L.launch[0]*L.launch[0]+L.launch[1]*L.launch[1]+L.launch[2]*L.launch[2]),error);
 log(line);L.entity=0;L.armed=false;L.samples.clear();}
}
