// Position, orientation and palette matching shared by all schematic formats.
#pragma once
#include "game_nbt.hpp"
#include <cctype>
#include <array>
#include <limits>
#include <map>
#include <cstdlib>

namespace game {
inline std::string ScLower(std::string s){for(auto& c:s)c=(char)tolower((unsigned char)c);return s;}

// Keep short names when unique. If two formats share a stem, the extension identifies the file.
template<class File>
void ScDisambiguate(std::vector<File>& files) {
 std::map<std::string,size_t> counts;
 for(const auto& f:files)++counts[ScLower(f.name)];
 // Also distinguish a stem like "house.schem" from the file "house.schem".
 std::vector<size_t> order;
 for(size_t i=0;i<files.size();++i)order.push_back(i);
 std::sort(order.begin(),order.end(),[&](size_t a,size_t b){return files[a].name.size()<files[b].name.size();});
 for(const auto i:order){
  auto& f=files[i];
  if(counts[ScLower(f.name)]>1){
   f.name+="."+f.ext;
   ++counts[ScLower(f.name)];
  }
 }
}

// Sponge and Litematic offsets are relative to the paste point. Only Bedrock stores an absolute world origin.
inline bool ScPlacement(const nbt::Data& d,const int* player,int* out) {
 const bool absolute=d.format==0&&d.hasOrigin&&(d.ox||d.oy||d.oz)
    &&std::abs(int64_t(d.ox)-player[0])<=256&&std::abs(int64_t(d.oz)-player[2])<=256;
 const int offset[]={d.ox,d.oy,d.oz};
 const int size[]={d.sx,d.sy,d.sz};
 for(int i=0;i<3;++i){
  const int64_t value=absolute?offset[i]:int64_t(player[i])+(d.hasOrigin&&(d.format==1||d.format==2)?offset[i]:0);
  const int extent=i==1?size[1]:std::max(size[0],size[2]);
  if(value<std::numeric_limits<int>::min()||value+extent>std::numeric_limits<int>::max())return false;
  out[i]=static_cast<int>(value);
 }
 return true;
}
// ---- Transformations
template<class ScSchem> inline void ScDims(const ScSchem& sc,int* w,int* h,int* d){*h=sc.data.sy;if(sc.rot&1){*w=sc.data.sz;*d=sc.data.sx;}else{*w=sc.data.sx;*d=sc.data.sz;}}
template<class ScSchem> inline void ScToWorld(const ScSchem& sc,int x,int y,int z,int* out){const int sx=sc.data.sx,sz=sc.data.sz;if(sc.mx)x=sx-1-x;if(sc.mz)z=sz-1-z;int tx=x,tz=z;
 switch(sc.rot&3){case 1:tx=sz-1-z;tz=x;break;case 2:tx=sx-1-x;tz=sz-1-z;break;case 3:tx=z;tz=sx-1-x;break;default:break;}out[0]=sc.px+tx;out[1]=sc.py+y;out[2]=sc.pz+tz;}
template<class ScSchem> inline bool ScToLocal(const ScSchem& sc,const int* w,int* out){const int sx=sc.data.sx,sz=sc.data.sz;const int tx=w[0]-sc.px,y=w[1]-sc.py,tz=w[2]-sc.pz;int x=tx,z=tz;
 switch(sc.rot&3){case 1:x=tz;z=sz-1-tx;break;case 2:x=sx-1-tx;z=sz-1-tz;break;case 3:x=sx-1-tz;z=tx;break;default:break;}if(sc.mx)x=sx-1-x;if(sc.mz)z=sz-1-z;
 if(x<0||y<0||z<0||x>=sx||y>=sc.data.sy||z>=sz)return false;out[0]=x;out[1]=y;out[2]=z;return true;}
template<class ScSchem> inline bool ScLayerOk(const ScSchem& sc,int y){return sc.layerMode==0||(sc.layerMode==1&&y==sc.layer)||(sc.layerMode==2&&y<=sc.layer);}
// Oriented states (local mirrors, then clockwise rotation, as in ScToWorld)
inline std::string ScTurnDir(const std::string& v,int rot,bool mx,bool mz){static const char* ring[4]={"north","east","south","west"};std::string r=v;
 if(mx){if(r=="east")r="west";else if(r=="west")r="east";}if(mz){if(r=="north")r="south";else if(r=="south")r="north";}
 for(int i=0;i<4;++i)if(r==ring[i]){r=ring[(i+rot)&3];break;}return r;}
// Bit fields: `ring` gives the bit of north, east, south and west; the others stay.
inline int64_t ScTurnBits(int64_t bits,const int (&ring)[4],int rot,bool mx,bool mz){static const char* const side[4]={"north","east","south","west"};int64_t out=bits;for(const int b:ring)out&=~int64_t(b);
 for(int i=0;i<4;++i)if(bits&ring[i]){const std::string t=ScTurnDir(side[i],rot,mx,mz);for(int j=0;j<4;++j)if(t==side[j])out|=ring[j];}return out;}
// "a_b": both parts are sides (rails, crafters). The value it becomes in `names`, in either order; `at` when none matches.
template<size_t N> inline int64_t ScTurnPair(const char* const (&names)[N],int64_t at,int rot,bool mx,bool mz){const std::string v=names[at];const size_t cut=v.find('_');
 const std::string a=ScTurnDir(v.substr(0,cut),rot,mx,mz),b=ScTurnDir(v.substr(cut+1),rot,mx,mz);for(size_t i=0;i<N;++i)if(a+"_"+b==names[i]||b+"_"+a==names[i])return int64_t(i);return at;}
// States only a few blocks have. Returns false when the key is not one of them.
inline bool ScTurnRare(const std::string& k,nbt::Tag& v,int rot,bool mx,bool mz){const bool number=v.type==nbt::Int||v.type==nbt::Byte;
 if(k=="ground_sign_direction"&&number){int r=int(v.i)&15;if(mx)r=-r;if(mz)r=8-r;v.i=(r+4*rot)&15;return true;}   // signs and banners: 16 steps from south, clockwise
 if(k=="vine_direction_bits"&&number){static const int ring[4]={4,8,1,2};v.i=ScTurnBits(v.i,ring,rot,mx,mz);return true;}
 if(k=="multi_face_direction_bits"&&number){static const int ring[4]={16,32,4,8};v.i=ScTurnBits(v.i,ring,rot,mx,mz);return true;}
 if(k=="rail_direction"&&number){static const char* const names[10]={"north_south","east_west","ascending_east","ascending_west","ascending_north","ascending_south","south_east","south_west","north_west","north_east"};
  if(v.i>=0&&v.i<10)v.i=ScTurnPair(names,v.i,rot,mx,mz);return true;}
 if(k=="coral_direction"&&number){static const char* const names[4]={"west","east","north","south"};if(v.i>=0&&v.i<4){const std::string t=ScTurnDir(names[v.i],rot,mx,mz);for(int i=0;i<4;++i)if(t==names[i]){v.i=i;break;}}return true;}
 if(k=="huge_mushroom_bits"&&number){if(v.i<1||v.i>9)return true;int x=int(v.i-1)%3-1,z=int(v.i-1)/3-1;if(mx)x=-x;if(mz)z=-z;for(int i=0;i<rot;++i){const int t=x;x=-z;z=t;}v.i=(z+1)*3+x+2;return true;}   // the caps, 3 by 3 from the north-west
 if(k=="powered_shelf_type"&&number){if(mx!=mz&&(v.i==1||v.i==3))v.i=4-v.i;return true;}
 if(k=="lever_direction"&&v.type==nbt::String){const size_t cut=v.s.find('_');if(cut==std::string::npos)v.s=ScTurnDir(v.s,rot,mx,mz);else if(rot&1)v.s=v.s.substr(0,cut)+(v.s.substr(cut)=="_north_south"?"_east_west":"_north_south");return true;}
 if(k=="orientation"&&v.type==nbt::String){const size_t cut=v.s.find('_');if(cut!=std::string::npos)v.s=ScTurnDir(v.s.substr(0,cut),rot,mx,mz)+"_"+ScTurnDir(v.s.substr(cut+1),rot,mx,mz);return true;}
 return false;}
inline nbt::Tag ScTurnStates(const nbt::Tag& in,int rot,bool mx,bool mz){if(!rot&&!mx&&!mz)return in;nbt::Tag out=in;
 for(auto& [k,v]:out.comp){if(ScTurnRare(k,v,rot&3,mx,mz))continue;
  if((k=="axis"||k=="pillar_axis"||k=="portal_axis")&&v.type==nbt::String&&(rot&1)){if(v.s=="x")v.s="z";else if(v.s=="z")v.s="x";}
  else if((k=="facing"||k=="minecraft:cardinal_direction"||k=="minecraft:facing_direction"||k=="minecraft:block_face"||k=="torch_facing_direction")&&v.type==nbt::String)v.s=in.get("door_hinge_bit")?ScTurnDir(v.s,rot,mz,mx):ScTurnDir(v.s,rot,mx,mz);   // a door names the side a quarter turn from the one it faces
  else if(mx!=mz&&k=="door_hinge_bit"&&(v.type==nbt::Byte||v.type==nbt::Int))v.i=!v.i;
  else if(mx!=mz&&(k=="hinge"||k=="shape"||k=="minecraft:corner")&&v.type==nbt::String){
   for(const auto* prefix:{"","inner_","outer_"}){
    const std::string left=std::string(prefix)+"left",right=std::string(prefix)+"right";
    if(v.s==left){v.s=right;break;}if(v.s==right){v.s=left;break;}
   }
  }
  else if(k=="facing_direction"&&v.type==nbt::Int){static const char* n[6]={"down","up","north","south","west","east"};if(v.i>=2&&v.i<=5){const std::string t=ScTurnDir(n[v.i],rot,mx,mz);for(int i=2;i<6;++i)if(t==n[i])v.i=i;}}
  else if(k=="weirdo_direction"&&v.type==nbt::Int){static const char* n[4]={"east","west","south","north"};if(v.i>=0&&v.i<4){const std::string t=ScTurnDir(n[v.i],rot,mx,mz);for(int i=0;i<4;++i)if(t==n[i])v.i=i;}}
  else if(k=="direction"&&v.type==nbt::Int){   // trapdoors count the sides in another order
   static const char* const side[4]={"south","west","north","east"};static const char* const trap[4]={"east","west","south","north"};
   const char* const* n=in.get("upside_down_bit")?trap:side;const bool door=in.get("door_hinge_bit")!=nullptr;
   if(v.i>=0&&v.i<4){const std::string t=ScTurnDir(n[v.i],rot,door?mz:mx,door?mx:mz);for(int i=0;i<4;++i)if(t==n[i]){v.i=i;break;}}}}
 // Fences, panes, bars and walls: the side is in the name of the state.
 for(auto& entry:out.comp)for(const std::string prefix:{"minecraft:connection_","wall_connection_type_","pale_moss_carpet_side_","redstone_",""})   // no prefix: Java
  if(entry.first.compare(0,prefix.size(),prefix)==0){entry.first=prefix+ScTurnDir(entry.first.substr(prefix.size()),rot,mx,mz);break;}
 return out;}
inline bool ScSameValue(const nbt::Tag& a,const nbt::Tag& b){
 if(a.type!=nbt::String&&b.type!=nbt::String)return a.i==b.i;
 if(a.type==nbt::String&&b.type==nbt::String)return a.s==b.s;
 const auto& text=a.type==nbt::String?a.s:b.s;
 const auto& number=a.type==nbt::String?b:a;
 if(text=="true"||text=="false")return number.i==(text=="true"?1:0);
 return text==std::to_string(number.i);
}

// Compare Java property names only when the corresponding Bedrock state exists.
inline bool ScPropertyMatches(const nbt::Tag& actual,const std::string& key,const nbt::Tag& value) {
 if(const auto* native=actual.get(key))return ScSameValue(*native,value);
 if(value.type==nbt::Int&&(key=="direction"||key=="facing_direction")){   // older Bedrock files
  static const char* const old[]={"south","west","north","east"};
  static const char* const faces[]={"down","up","north","south","west","east"};
  const auto* cardinal=actual.get("minecraft:cardinal_direction");
  if(!cardinal||cardinal->type!=nbt::String||value.i<0||value.i>=(key=="direction"?4:6))return false;
  return cardinal->s==(key=="direction"?old[value.i]:faces[value.i]);
 }
 if(value.type!=nbt::String)return false;
 auto equals=[&](const char* alias){const auto* tag=actual.get(alias);return tag&&ScSameValue(*tag,value);};
 if(key=="open")return equals("open_bit");
 if(key=="powered"&&actual.get("powered_bit"))return equals("powered_bit");
 if(key=="axis")return equals("pillar_axis")||equals("portal_axis");
 if(key=="type"&&(value.s=="top"||value.s=="bottom")){
  if(equals("minecraft:vertical_half")||equals("vertical_half"))return true;
  const auto* bit=actual.get("top_slot_bit");
  return bit&&bit->i==(value.s=="top"?1:0);
 }
 if(key=="half"&&(value.s=="upper"||value.s=="lower")){
  const auto* bit=actual.get("upper_block_bit");
  return bit&&bit->i==(value.s=="upper"?1:0);
 }
 if(key=="half"&&(value.s=="top"||value.s=="bottom")){
  const auto* bit=actual.get("upside_down_bit");
  return bit&&bit->i==(value.s=="top"?1:0);
 }
 if(key=="hinge"&&(value.s=="left"||value.s=="right")){
  const auto* bit=actual.get("door_hinge_bit");
  return bit&&bit->i==(value.s=="right"?1:0);
 }
 if(key=="shape"){   // corner of a stair
  const auto* corner=actual.get("minecraft:corner");
  return corner&&corner->type==nbt::String&&corner->s==(value.s=="straight"?"none":value.s);
 }
 if(key=="north"||key=="east"||key=="south"||key=="west"){   // side of a fence, pane, bars or wall
  if(const auto* side=actual.get("minecraft:connection_"+key))return ScSameValue(*side,value);
  const auto* wall=actual.get("wall_connection_type_"+key);
  return wall&&wall->type==nbt::String&&wall->s==(value.s=="low"?"short":value.s);
 }
 if(key=="up")return equals("wall_post_bit");
 if(key!="facing")return false;
 if(actual.get("door_hinge_bit")){
  const auto* cardinal=actual.get("minecraft:cardinal_direction");
  return cardinal&&cardinal->type==nbt::String&&cardinal->s==ScTurnDir(value.s,1,false,false);
 }
 if(equals("minecraft:cardinal_direction")||equals("minecraft:facing_direction")||equals("minecraft:block_face"))return true;
 static const char* const stairs[]={"east","west","south","north"};
 static const char* const faces[]={"down","up","north","south","west","east"};
 static const char* const sides[]={"south","west","north","east"};
 auto direction=[&](const char* alias,const auto& names){
  auto* n=actual.get(alias);
  return n&&n->type==nbt::Int&&n->i>=0&&uint64_t(n->i)<sizeof(names)/sizeof(names[0])&&value.s==names[n->i];
 };
 return direction("weirdo_direction",stairs)||direction("facing_direction",faces)||direction("direction",actual.get("upside_down_bit")?stairs:sides);
}
// A Java palette can omit Bedrock-only states. Never equate different species or orientations.
inline bool ScWoodVariant(const nbt::BlockEntry& want,const nbt::Tag& actual){
 if(want.name.compare(0,10,"minecraft:")!=0)return false;
 const auto name=want.name.substr(10);
 bool wood=false;
 for(const char* type:{"oak","dark_oak","pale_oak","spruce","birch","acacia","jungle","mangrove","cherry","bamboo","crimson","warped"}){
  if(name.rfind(std::string(type)+"_",0)==0||name.rfind(std::string("stripped_")+type+"_",0)==0){wood=true;break;}
 }
 if(!wood)return false;
 for(const auto& [key,value]:want.states.comp){
  if(!actual.get(key)&&(key=="waterlogged"||key=="shape"||(key=="powered"&&!actual.get("powered_bit"))))continue;
  if(!ScPropertyMatches(actual,key,value))return false;
 }
 return true;
}
// Prefer the nearest missing material available in the backpack. Skip duplicates in the hotbar.
template<class Requested>
inline int ScRestockSlot(const std::array<uint64_t,36>& families,size_t count,Requested requested){
 for(size_t j=0;j<count;++j){
  const auto family=requested(j);
  if(!family)continue;
  for(int i=0;i<36;++i)if(families[i]==family){
   if(i>=9)return i;
   break;
  }
 }
 return -1;
}
} // namespace game
