// Client-side regressions that can be exercised without a running game.
#include <cstdlib>
#include <iostream>
#include "schematic_rules.hpp"
#include "movement/air_jump_press.hpp"
#include "movement/inventory_handoff.hpp"
#include "player/use_rules.hpp"
#include "block_aim_rules.hpp"
#include "player/temporary_slot.hpp"

namespace {
using namespace game;
#define REQUIRE(condition) do { if(!(condition)){std::cerr<<"line "<<__LINE__<<": "<<#condition<<"\n";std::exit(1);} } while(0)

void CheckSlot(){
 int selected=1,returns=0;
 auto select=[&]{selected=4;return true;};
 auto use=[&]{return selected==4;};
 auto restore=[&]{++returns;selected=1;};
 REQUIRE(WithBlockSlot(1,4,true,select,use,restore));
 REQUIRE(selected==1&&returns==1);
 REQUIRE(WithBlockSlot(1,4,false,select,use,restore));
 REQUIRE(selected==4&&returns==1);
 selected=1;
 REQUIRE(!WithBlockSlot(1,4,false,select,[]{return false;},restore));
 REQUIRE(selected==1&&returns==2);
 try {WithBlockSlot(1,4,true,select,[]()->bool{throw 1;},restore);}
 catch(int){}
 REQUIRE(selected==1&&returns==3);
 try {WithBlockSlot(1,4,true,[&]()->bool{selected=4;throw 2;},use,restore);}
 catch(int){}
 REQUIRE(selected==1&&returns==4);
 REQUIRE(!WithBlockSlot(-1,4,true,select,use,restore));
 REQUIRE(!WithBlockSlot(1,9,true,select,use,restore));
 REQUIRE(WithBlockSlot(1,1,true,select,[&]{return selected==1;},restore));
 REQUIRE(returns==4);
 std::cout<<"PASS temporary hotbar selection, failure and exception paths\n";
}
void CheckJump(){
 AirJumpPress p;
 const unsigned held=0x80,pulse=1u<<25;
 auto step=[&](unsigned bits,bool ground=false){return p.read(1,2,3,bits)&&!ground;};
 REQUIRE(!step(0,true));
 REQUIRE(!step(held|pulse,true));
 REQUIRE(!step(held));
 REQUIRE(!step(0));
 REQUIRE(step(held));
 REQUIRE(!step(held|pulse));
 for(int i=0;i<30;++i)REQUIRE(!step(held));
 REQUIRE(!step(0));
 REQUIRE(step(pulse));
 REQUIRE(!step(held));
 REQUIRE(!step(0));
 REQUIRE(step(held|pulse));
 REQUIRE(!step(held|pulse));
 p.reset();
 REQUIRE(!step(held));
 REQUIRE(!step(0));
 REQUIRE(!p.read(8,2,3,held));
 REQUIRE(!p.read(8,2,3,0));
 REQUIRE(!p.read(8,2,4,held));
 std::cout<<"PASS jump onset without pulse, no repeat while held, no carry across entities\n";
}
void CheckFiles(){
 struct File {std::string name,ext;};
 std::vector<File> files={{"House","schem"},{"house","litematic"},{"other","nbt"},{"House.schem","nbt"},{"other.v2","schem"}};
 ScDisambiguate(files);
 REQUIRE(files[0].name=="House.schem"&&files[1].name=="house.litematic");
 REQUIRE(files[2].name=="other"&&files[3].name!="House.schem"&&files[4].name=="other.v2");
 std::cout<<"PASS independent selection of files sharing a stem\n";
}
void CheckOffsets(){
 using namespace nbt;
 Tag root=MakeCompound(),palette=MakeCompound(),cells,offset;
 root.add("Version",MakeInt(2));root.add("Width",MakeInt(2));root.add("Length",MakeInt(3));root.add("Height",MakeInt(1));
 palette.add("minecraft:air",MakeInt(0));palette.add("minecraft:oak_stairs[facing=east,half=top]",MakeInt(1));
 cells.type=ByteArray;cells.array={0,1,1,0,0,0};
 offset.type=IntArray;offset.array={-2,1,3};root.add("Offset",offset);
 Tag plain=root;plain.add("Palette",palette);plain.add("BlockData",cells);
 Tag v3=MakeCompound(),blocks=MakeCompound();blocks.add("Palette",palette);blocks.add("Data",cells);
 for(auto& entry:root.comp)if(entry.first=="Version")entry.second.i=3;
 root.add("Blocks",blocks);v3.add("Schematic",root);
 for(const auto& tag:{plain,v3}){
  Data d;REQUIRE(ReadSponge(tag,d));
  REQUIRE(d.l0[Index(d,1,0,0)]==1&&d.l0[Index(d,0,0,1)]==1&&d.l0[Index(d,0,0,0)]==0);
  int out[3]{};
  for(int x:{90,880,-880}){
   const int player[]={x,64,-50};
   REQUIRE(ScPlacement(d,player,out));
   REQUIRE(out[0]==x-2&&out[1]==65&&out[2]==-47);
  }
  d.ox=2147483647;
  const int at[]={90,64,100};
  REQUIRE(!ScPlacement(d,at,out));
 }
 // WorldEdit version 2: Offset is a place in the world, Metadata holds the paste offset. Version 3 is left as it is.
 for(const int version:{2,3}){Tag we=plain;for(auto& entry:we.comp)if(entry.first=="Version")entry.second.i=version;
  Tag meta=MakeCompound();meta.add("WEOffsetX",MakeInt(-7));meta.add("WEOffsetY",MakeInt(0));meta.add("WEOffsetZ",MakeInt(4));we.add("Metadata",meta);
  Data d;if(version==3){Tag v=MakeCompound(),b=MakeCompound();b.add("Palette",palette);b.add("Data",cells);we.add("Blocks",b);v.add("Schematic",we);REQUIRE(ReadSponge(v,d));REQUIRE(d.ox==-2&&d.oy==1&&d.oz==3);}
  else{REQUIRE(ReadSponge(we,d));REQUIRE(d.ox==-7&&d.oy==0&&d.oz==4);}}
 {Data d;d.sx=d.sy=d.sz=1;d.hasOrigin=true;d.format=1;d.ox=-3;d.oy=2;d.oz=5;const int player[]={10,64,10};int out[3]{};
  REQUIRE(ScPlacement(d,player,out)&&out[0]==7&&out[1]==66&&out[2]==15);}
 Data bed;bed.sx=1;bed.sy=1;bed.sz=1;bed.l0={0};bed.l1={-1};bed.palette.push_back(JavaEntry("minecraft:stone"));
 bed.ox=101;bed.oy=70;bed.oz=22;
 Data decoded;REQUIRE(Decode(EncodeMcstructure(bed),decoded));
 const int nearPlayer[]={100,64,15},farPlayer[]={1000,64,-900};int out[3]{};
 REQUIRE(ScPlacement(decoded,nearPlayer,out)&&out[0]==101&&out[1]==70&&out[2]==22);
 REQUIRE(ScPlacement(decoded,farPlayer,out)&&out[0]==1000&&out[1]==64&&out[2]==-900);
 for(const auto& bytes:std::vector<std::vector<int64_t>>{{0,1},{0,1,1,0,0,128},{0,1,1,0,0,2}}){
  Tag bad=plain;bad.comp.back().second.array=bytes;
  Data discarded;REQUIRE(!ReadSponge(bad,discarded));
 }
 std::cout<<"PASS Sponge v2/v3 offsets, block order, Bedrock origin, malformed inputs\n";
}
void CheckOrientation(){
 struct Model {nbt::Data data;int px=15,py=68,pz=-32,rot=0;bool mx=false,mz=false;} sc;
 sc.data.sx=2;sc.data.sy=3;sc.data.sz=5;
 for(int rot=0;rot<4;rot++)for(int flags=0;flags<4;flags++){
  sc.rot=rot;sc.mx=(flags&1)!=0;sc.mz=(flags&2)!=0;
  int width,height,depth;ScDims(sc,&width,&height,&depth);
  for(int x=0;x<2;x++)for(int y=0;y<3;y++)for(int z=0;z<5;z++){
   int world[3]{},local[3]{};ScToWorld(sc,x,y,z,world);
   REQUIRE(world[0]>=sc.px&&world[0]<sc.px+width&&world[2]>=sc.pz&&world[2]<sc.pz+depth);
   REQUIRE(ScToLocal(sc,world,local)&&local[0]==x&&local[1]==y&&local[2]==z);
  }
  int a[3]{},b[3]{};ScToWorld(sc,0,0,0,a);ScToWorld(sc,1,0,0,b);
  std::string side=b[0]>a[0]?"east":b[0]<a[0]?"west":b[2]>a[2]?"south":"north";
  auto states=nbt::JavaEntry("mod:oak_stairs[facing=east,half=top,shape=inner_left]").states;
  auto result=ScTurnStates(states,sc.rot,sc.mx,sc.mz);
  REQUIRE(result.get("facing")->s==side);
  REQUIRE(result.get("shape")->s==(sc.mx!=sc.mz?"inner_right":"inner_left"));
  nbt::Tag actual=nbt::MakeCompound();
  actual.add("weirdo_direction",nbt::MakeInt(side=="east"?0:side=="west"?1:side=="south"?2:3));
  actual.add("upside_down_bit",nbt::MakeInt(1));
  REQUIRE(ScPropertyMatches(actual,"facing",*result.get("facing")));
  REQUIRE(ScPropertyMatches(actual,"half",*result.get("half")));
  auto door=nbt::MakeCompound();door.add("door_hinge_bit",nbt::MakeInt(1));
  REQUIRE(ScTurnStates(door,rot,sc.mx,sc.mz).get("door_hinge_bit")->i==(sc.mx==sc.mz?1:0));
 }
 std::cout<<"PASS 16 rotation and mirror combinations, 480 local/world round trips, stairs and hinges\n";
}
}
// Blocks whose side is written in their own way: every rotation and mirror, and the Java names.
void CheckSides(){
 auto text=[](const char* key,const std::string& value){auto t=nbt::MakeCompound();t.add(key,nbt::MakeString(value));return t;};
 const char* ring[]={"north","east","south","west"};
 const char* trap[]={"east","west","south","north"};
 for(int rot=0;rot<4;++rot)for(int flags=0;flags<4;++flags)for(const char* side:ring){
  const bool mx=(flags&1)!=0,mz=(flags&2)!=0;const std::string turned=ScTurnDir(side,rot,mx,mz);
  // trapdoor: direction counts east, west, south, north
  auto states=nbt::MakeCompound();states.add("upside_down_bit",nbt::MakeInt(0));int at=0;while(trap[at]!=std::string(side))++at;
  states.add("direction",nbt::MakeInt(at));
  REQUIRE(trap[ScTurnStates(states,rot,mx,mz).get("direction")->i]==turned);
  // door: the state names the side one step clockwise from the one it faces
  auto door=nbt::MakeCompound();door.add("door_hinge_bit",nbt::MakeInt(0));door.add("minecraft:cardinal_direction",nbt::MakeString(ScTurnDir(side,1,false,false)));
  REQUIRE(ScTurnStates(door,rot,mx,mz).get("minecraft:cardinal_direction")->s==ScTurnDir(turned,1,false,false));
  REQUIRE(ScPropertyMatches(ScTurnStates(door,rot,mx,mz),"facing",nbt::MakeString(turned)));
  // fences, panes and walls: the side is in the key
  for(const std::string prefix:{"minecraft:connection_","wall_connection_type_"}){
   auto wall=nbt::MakeCompound();for(const char* s:ring)wall.add(prefix+s,nbt::MakeInt(s==side?1:0));
   const auto out=ScTurnStates(wall,rot,mx,mz);REQUIRE(out.comp.size()==4);for(const char* s:ring)REQUIRE(out.get(prefix+s)&&out.get(prefix+s)->i==(turned==s?1:0));
  }
 }
 REQUIRE(ScTurnStates(text("minecraft:corner","inner_left"),0,true,false).get("minecraft:corner")->s=="inner_right");
 REQUIRE(ScTurnStates(text("minecraft:corner","outer_right"),1,true,true).get("minecraft:corner")->s=="outer_right");
 REQUIRE(ScTurnStates(text("minecraft:corner","none"),0,true,false).get("minecraft:corner")->s=="none");
 REQUIRE(ScPropertyMatches(text("minecraft:corner","outer_left"),"shape",nbt::MakeString("outer_left")));
 REQUIRE(!ScPropertyMatches(text("minecraft:corner","none"),"shape",nbt::MakeString("outer_left")));
 REQUIRE(ScPropertyMatches(text("minecraft:corner","none"),"shape",nbt::MakeString("straight")));
 // older Bedrock files count the sides
 REQUIRE(ScPropertyMatches(text("minecraft:cardinal_direction","north"),"direction",nbt::MakeInt(2)));
 REQUIRE(!ScPropertyMatches(text("minecraft:cardinal_direction","south"),"direction",nbt::MakeInt(2)));
 REQUIRE(ScPropertyMatches(text("minecraft:cardinal_direction","west"),"facing_direction",nbt::MakeInt(4)));
 REQUIRE(!ScPropertyMatches(text("minecraft:cardinal_direction","west"),"facing_direction",nbt::MakeInt(9)));
 auto fence=nbt::MakeCompound();fence.add("minecraft:connection_north",nbt::MakeInt(1));fence.add("minecraft:connection_east",nbt::MakeInt(0));
 REQUIRE(ScPropertyMatches(fence,"north",nbt::MakeString("true"))&&!ScPropertyMatches(fence,"east",nbt::MakeString("true")));
 auto wall=nbt::MakeCompound();wall.add("wall_connection_type_south",nbt::MakeString("short"));wall.add("wall_post_bit",nbt::MakeInt(1));
 REQUIRE(ScPropertyMatches(wall,"south",nbt::MakeString("low"))&&!ScPropertyMatches(wall,"south",nbt::MakeString("none"))&&ScPropertyMatches(wall,"up",nbt::MakeString("true")));
 const auto java=ScTurnStates(nbt::JavaEntry("mod:oak_fence[north=true,east=false,south=false,west=false]").states,1,false,false);
 REQUIRE(java.get("east")->s=="true"&&java.get("north")->s=="false"&&java.comp.size()==4);
 // Java blocks in Bedrock terms: name, then states; what the table does not know keeps its Java text
 auto state=[](const char* java,const char* key){const auto e=nbt::JavaEntry(java);const nbt::Tag* t=e.states.get(key);return !t?std::string("-"):t->type==nbt::String?t->s:std::to_string(t->i);};
 REQUIRE(state("piston[extended=false,facing=north]","facing_direction")=="3");
 REQUIRE(state("end_rod[facing=up]","facing_direction")=="1");
 REQUIRE(state("stone_button[face=floor,facing=north,powered=false]","facing_direction")=="1");
 REQUIRE(state("stone_button[face=wall,facing=north,powered=false]","facing_direction")=="2");
 REQUIRE(state("oak_stairs[facing=east,half=top,shape=straight,waterlogged=false]","weirdo_direction")=="0");
 REQUIRE(state("oak_stairs[facing=east,half=top,shape=outer_right,waterlogged=false]","minecraft:corner")=="outer_right");
 REQUIRE(state("oak_stairs[facing=east,half=top,shape=straight,waterlogged=false]","minecraft:corner")=="none");
 REQUIRE(state("oak_fence[east=false,north=true,south=false,waterlogged=false,west=false]","minecraft:connection_north")=="1");
 REQUIRE(state("glass_pane[east=false,north=true,south=false,waterlogged=false,west=false]","minecraft:connection_east")=="0");
 REQUIRE(state("redstone_wire[east=up,north=side,power=3,south=none,west=none]","redstone_east")=="up");
 REQUIRE(nbt::JavaEntry("oak_door[facing=north,half=lower,hinge=left,open=false,powered=false]").name=="minecraft:wooden_door");
 REQUIRE(nbt::JavaEntry("mod:thing[facing=north]").name=="mod:thing"&&state("mod:thing[facing=north]","facing")=="north");
 // the same turn before and after the conversion
 auto same=[&](const char* before,int rot,bool mx,bool mz,const char* after){const auto a=nbt::JavaEntry(before),b=nbt::JavaEntry(after);const auto t=ScTurnStates(a.states,rot,mx,mz);
  REQUIRE(a.name==b.name&&!b.states.comp.empty());for(auto& [k,v]:b.states.comp){const nbt::Tag* h=t.get(k);REQUIRE(h&&h->s==v.s&&h->i==v.i);}};
 same("oak_sign[rotation=1,waterlogged=false]",1,false,false,"oak_sign[rotation=5,waterlogged=false]");
 same("oak_sign[rotation=1,waterlogged=false]",0,true,false,"oak_sign[rotation=15,waterlogged=false]");
 same("rail[shape=south_east,waterlogged=false]",1,false,false,"rail[shape=south_west,waterlogged=false]");
 same("rail[shape=ascending_east,waterlogged=false]",0,true,false,"rail[shape=ascending_west,waterlogged=false]");
 same("vine[east=false,north=true,south=false,up=false,west=true]",1,false,false,"vine[east=true,north=true,south=false,up=false,west=false]");
 same("glow_lichen[down=true,east=false,north=true,south=false,up=false,waterlogged=false,west=false]",0,false,true,"glow_lichen[down=true,east=false,north=false,south=true,up=false,waterlogged=false,west=false]");
 same("lever[face=wall,facing=north,powered=false]",1,false,false,"lever[face=wall,facing=east,powered=false]");
 std::puts("PASS trapdoors, doors, fences, walls, stair corners, signs, rails, vines, Java blocks, 16 orientations");
}
void CheckWood(){
 nbt::BlockEntry log{"minecraft:oak_log",nbt::MakeCompound()};
 log.states.add("axis",nbt::MakeString("z"));
 auto states=nbt::MakeCompound();
 states.add("pillar_axis",nbt::MakeString("z"));states.add("extra",nbt::MakeInt(1));
 REQUIRE(ScWoodVariant(log,states));
 log.states=ScTurnStates(log.states,1,false,false);
 REQUIRE(!ScWoodVariant(log,states));
 nbt::BlockEntry slab{"minecraft:dark_oak_slab",nbt::MakeCompound()};
 slab.states.add("type",nbt::MakeString("top"));
 auto half=nbt::MakeCompound();half.add("minecraft:vertical_half",nbt::MakeString("top"));
 REQUIRE(ScWoodVariant(slab,half));
 auto bottom=nbt::MakeCompound();bottom.add("top_slot_bit",nbt::MakeInt(0));
 REQUIRE(!ScWoodVariant(slab,bottom));
 REQUIRE(!ScWoodVariant({"mod:oak_log",nbt::MakeCompound()},states));
 nbt::BlockEntry door{"minecraft:spruce_door",nbt::MakeCompound()};
 door.states.add("open",nbt::MakeString("true"));
 door.states.add("powered",nbt::MakeString("false"));
 auto live=nbt::MakeCompound();live.add("open_bit",nbt::MakeInt(1));
 REQUIRE(ScWoodVariant(door,live));
 live.add("powered_bit",nbt::MakeInt(1));
 REQUIRE(!ScWoodVariant(door,live));
 std::array<uint64_t,36> bag{};
 auto wanted=[](size_t j){return j+1;};
 REQUIRE(ScRestockSlot(bag,3,wanted)==-1);
 bag[35]=2;bag[9]=3;
 REQUIRE(ScRestockSlot(bag,3,wanted)==35);
 bag[0]=2;
 REQUIRE(ScRestockSlot(bag,3,wanted)==9);
 bag[8]=3;
 REQUIRE(ScRestockSlot(bag,3,wanted)==-1);
 std::puts("PASS wood states and restock priority, missing items and hotbar duplicates");
}
void CheckHandoff(){
 InventoryHandoff h;
 h.capture(42,5);
 REQUIRE(h.resume(42,true,true,5,0)==5);
 REQUIRE(h.resume(42,true,true,9,0)==1);
 REQUIRE(!h.resume(42,true,true,0,0));
 REQUIRE(!h.resume(42,true,true,5,0));
 h.capture(42,1);REQUIRE(!h.resume(42,true,false,1,0));
 h.capture(42,1);REQUIRE(!h.resume(42,false,true,1,0));
 h.capture(42,1);REQUIRE(!h.resume(43,true,true,1,0));
 h.capture(42,1);REQUIRE(!h.resume(42,true,true,1,1));
 REQUIRE(!h.resume(42,true,true,1,0));
 h.capture(42,1);REQUIRE(h.resume(42,true,true,5,4)==5);   // W kept from the inventory, A pressed afterwards
 REQUIRE(h.resume(42,true,true,1,0)==1);
 REQUIRE(!h.resume(42,true,true,4,4));
}
void CheckItems(){
 REQUIRE(placement::angleDelta(-179,179)==2);
 REQUIRE(placement::score(5,0,4,0,0,false)<0);
 REQUIRE(placement::score(2,0,4,1,0,false)<placement::score(-2,0,4,1,0,false));
 REQUIRE(placement::score(2,0,4,0,0,true)<placement::score(1.9f,0,4,0,0,false));
 REQUIRE(placement::gain(0,40,16)==0);
 REQUIRE(placement::gain(.5f,40,16)<.5f);
 UseTimer timer;
 REQUIRE(!timer.ready(1,100,10,75));
 REQUIRE(!timer.ready(1,100,84,75));
 REQUIRE(timer.ready(1,100,85,75));
 REQUIRE(!timer.ready(1,101,86,75));
 REQUIRE(!timer.ready(2,101,400,75));
 REQUIRE(timer.ready(2,101,401,0));
 REQUIRE(PreserveUse("minecraft:bow",false,false,true));
 REQUIRE(PreserveUse("crossbow",false,false,true));
 REQUIRE(PreserveUse("custom:golden_head",true,true,false));
 REQUIRE(PreserveUse("minecraft:golden_apple",false,true,false));
 REQUIRE(!PreserveUse("fishing_rod",false,true,true));
 REQUIRE(PreferSword(9,3,false,7,5));
 REQUIRE(PreferSword(7,3,true,7,3));
 REQUIRE(!PreferSword(6,5,true,7,3));
 REQUIRE(UsableFlight(1.3f,.03f,.99f,5,1));
 REQUIRE(!UsableFlight(1.3f,.03f,.99f,5,0));
 REQUIRE(!UsableFlight(1.3f,.03f,1.3f,5,2));
 REQUIRE(!UsableFlight(NAN,.03f,.99f,5,2));
}
int main(){CheckSlot();CheckJump();CheckFiles();CheckOffsets();CheckOrientation();CheckSides();CheckHandoff();CheckWood();CheckItems();std::puts("PASS movement handoff, item timers and selection, learned flight and placement angles");}
