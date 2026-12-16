// Adapted builds (native/game_resolve.hpp) on real game files: each copy under build/ingame/mc-<version>/ is mapped as
// an image (never run). The addresses AdaptBuild finds must be the ones tools/port_build.py verified offline for
// 1.26.63.1 and 1.26.65.1, and the reference build must map to itself. A byte changed in a function Nickel does not use
// is accepted; a byte changed in one it uses refuses the build. The hook of another program (a second client) over a
// function Nickel uses, a jump out of the game in any of the forms ForeignJump knows, at the start of the function or
// inside it, is accepted and the function keeps its address, even when every function Nickel uses is hooked; a jump
// that stays inside the game, or a hooked function whose later bytes changed, refuses the build. The checks that need
// a game copy are skipped when it is absent (continuous integration has none). 1.26.70.3, a recompiled build, is adapted
// from its own functions: its copy must keep every ported address, data address and code byte of its profile, with a
// byte changed elsewhere too (a launcher's copy), and the reference build's functions are not found in it.
#include "game_read.hpp"
#include <chrono>
#include <cstdio>
#include <string>

namespace {
using namespace game;
int failed=0;
void Check(bool ok,const std::string& name){std::printf("%s %s\n",ok?"ok  ":"FAIL",name.c_str());if(!ok)++failed;}

uint8_t* MapImage(const std::wstring& path){
 const HMODULE h=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_AS_IMAGE_RESOURCE);
 return h?(uint8_t*)((uintptr_t)h&~(uintptr_t)3):nullptr;}

GameBuildProfile ProfileOf(const AdaptedBuild& a){
 GameBuildProfile p{};p.ranges=a.ranges.data();p.rangeCount=(unsigned)a.ranges.size();p.data=a.data.data();p.dataCount=(unsigned)a.data.size();return p;}

AdaptedBuild Timed(const uint8_t* image,const char* what,const SignatureSet& set=kSignatures){
 const auto start=std::chrono::steady_clock::now();AdaptedBuild a=AdaptBuild(image,set);
 std::printf("     %s: %lld ms, %u functions, %u data addresses%s%s\n",what,(long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count(),
  a.functions,a.dataFound,a.error.empty()?"":", refused: ",a.error.c_str());
 return a;}

// Every address the profile of build index has for a signature function, leaf or data address is the adapted one.
template<unsigned N,unsigned M> void SameAsProfile(const AdaptedBuild& a,int index,const RvaPair(&points)[N],const RvaPair(&data)[M],const char* name){
 const GameBuildProfile adapted=ProfileOf(a);bool all=true;unsigned compared=0;
 for(const auto& f:kSignatureFunctions){const uint32_t want=TranslateRva(kGameBuilds[index],f.ref);if(TranslateRva(adapted,f.ref)!=want){all=false;std::printf("     function 0x%x: 0x%x, profile 0x%x\n",f.ref,TranslateRva(adapted,f.ref),want);}++compared;}
 for(const auto& p:points)for(const auto& f:kSignatureFunctions)if(p.from>=f.ref&&p.from<f.ref+f.size){if(TranslateRva(adapted,p.from)!=p.to){all=false;std::printf("     point 0x%x: 0x%x, profile 0x%x\n",p.from,TranslateRva(adapted,p.from),p.to);}++compared;break;}
 for(const auto& d:data)for(const auto& s:kSignatureData)if(s.ref==d.from){if(TranslateRva(adapted,d.from)!=d.to){all=false;std::printf("     data 0x%x: 0x%x, profile 0x%x\n",d.from,TranslateRva(adapted,d.from),d.to);}++compared;break;}
 Check(a.error.empty()&&all&&compared>300,std::string(name)+": "+std::to_string(compared)+" adapted addresses equal the verified profile");}

bool Writable(uint8_t* at,size_t n){DWORD old;return VirtualProtect(at,n,PAGE_WRITECOPY,&old)||VirtualProtect(at,n,PAGE_READWRITE,&old);}
}

int main(){
 const uint16_t v62[4]={1,26,62,1},v65[4]={1,26,65,3},v70[4]={1,26,70,1},v127[4]={1,27,0,1},v52[4]={1,26,52,3},v21[4]={1,21,62,1};
 Check(AdaptableVersion(v62)&&AdaptableVersion(v65)&&AdaptableVersion(v70)&&AdaptableVersion(v127)&&!AdaptableVersion(v52)&&!AdaptableVersion(v21),"adaptable versions are 1.26.60 and later");
 Check(sizeof(kSignatureFunctions)/sizeof(kSignatureFunctions[0])>300&&sizeof(kSignatureData)/sizeof(kSignatureData[0])>=13,"the generated signatures cover Nickel's functions and data");
 {const uint8_t code[]={0xe8,1,2,3,4,0x48,0x8b,0x05,5,6,7,8,0xc3};const auto m=SignatureMask(code,sizeof code);
  Check(m.size()==13&&!m[1]&&!m[4]&&m[0]&&m[5]&&m[7]&&!m[8]&&!m[11]&&m[12],"the mask hides rel32 call targets and RIP-relative displacements only");}
 Check(!AdaptBuild(nullptr).error.empty(),"no image is refused");
 {const uint8_t* self=(const uint8_t*)GetModuleHandleW(nullptr);Check(!AdaptBuild(self).error.empty(),"a program that is not the game is refused");}

 const std::wstring root=NICKEL_SOURCE_DIR L"/build/ingame/";
 uint8_t* ref=MapImage(root+L"mc-1.26.62/Minecraft.Windows.exe");
 if(!ref){std::printf("skip game copies: build/ingame/mc-1.26.62 is absent\n");}
 else{
  const AdaptedBuild same=Timed(ref,"1.26.62.1");bool identity=same.error.empty();
  for(const auto& r:same.ranges)identity=identity&&r.delta==0;for(const auto& d:same.data)identity=identity&&d.from==d.to;
  Check(identity,"the reference build adapts to itself (no address moves)");
  // A byte changed in a function Nickel does not use: from the 1000th entry of the table, the first one no signature overlaps.
  auto nt=(const IMAGE_NT_HEADERS64*)(ref+((const IMAGE_DOS_HEADER*)ref)->e_lfanew);
  const auto* table=(const RUNTIME_FUNCTION*)(ref+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION].VirtualAddress);
  uint32_t other=0;for(int i=1000;!other;++i){bool used=false;for(const auto& f:kSignatureFunctions)used=used||(table[i].BeginAddress<f.ref+f.size&&f.ref<table[i].EndAddress);if(!used)other=table[i].BeginAddress+1;}
  if(Writable(ref+other,1)){const uint8_t keep=ref[other];ref[other]^=0x5a;
   Check(Timed(ref,"1.26.62.1, another function changed").error.empty(),"a byte changed in a function Nickel does not use is accepted");ref[other]=keep;}
  else Check(false,"the mapped game copy could not be made writable");
  // A function Nickel uses (one with a .pdata entry): its first byte changed, then another program's hook over its
  // start in each form, which must leave every address where it is.
  auto unmoved=[](const AdaptedBuild& a){bool same=a.error.empty();for(const auto& r:a.ranges)same=same&&r.delta==0;for(const auto& d:a.data)same=same&&d.from==d.to;return same;};
  const SignatureFunction* used=nullptr;for(const auto& f:kSignatureFunctions)if(!f.leaf&&f.size>=64){used=&f;if(f.ref>0x2000000)break;}
  if(used&&Writable(ref+used->ref,64)){uint8_t keep[64];memcpy(keep,ref+used->ref,64);uint8_t* at=ref+used->ref;
   const uint64_t away=(uint64_t)ref+0x40000000ull;   // an address outside the game image, as another client's code is
   at[0]^=0x01;const AdaptedBuild one=Timed(ref,"1.26.62.1, a used function changed");
   Check(!one.error.empty()&&one.error.find(HexRva(used->ref))!=std::string::npos,"a byte changed in a function Nickel uses refuses the build and names it ("+one.error+")");
   memcpy(at,keep,64);
   const uint8_t jump[5]={0xe9,0x10,0x20,0x30,0x40};memcpy(at,jump,5);
   {const AdaptedBuild a=Timed(ref,"1.26.62.1, a used function hooked (jmp rel32)");Check(unmoved(a)&&a.hooked==1&&a.dataFound==same.dataFound,"another program's hook (jmp rel32 out of the game) over a function Nickel uses is accepted, nothing moves");}
   const uint32_t cut=InstructionEnd(keep,64,5);for(uint32_t i=5;i<cut;++i)at[i]=0x90;
   {const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked, cut instruction filled with nop");Check(cut>=5&&unmoved(a)&&a.hooked==1,"a hook that fills the instruction it cut with nop is accepted");}
   memcpy(at,keep,64);memcpy(at,jump,5);at[cut+1]^=0x01;
   {const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked and changed after the jump");Check(!a.error.empty()&&a.error.find(HexRva(used->ref))!=std::string::npos,"a hooked function whose later code changed refuses the build and names it");}
   memcpy(at,keep,64);
   const uint8_t inside[5]={0xe9,0x00,0x01,0x00,0x00};memcpy(at,inside,5);
   Check(!Timed(ref,"1.26.62.1, a jump that stays in the game").error.empty(),"a jump to another place of the game over a function Nickel uses is not a hook: refused");
   memcpy(at,keep,64);
   {uint8_t absolute[14]={0xff,0x25,0,0,0,0};memcpy(absolute+6,&away,8);memcpy(at,absolute,14);const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked (jmp [rip+0])");
    Check(unmoved(a)&&a.hooked==1,"another program's hook written as jmp [rip+0] and an address is accepted");memcpy(at,keep,64);}
   {uint8_t reg[12]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};memcpy(reg+2,&away,8);memcpy(at,reg,12);const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked (mov rax / jmp rax)");
    Check(unmoved(a)&&a.hooked==1,"another program's hook written as mov rax,address / jmp rax is accepted");memcpy(at,keep,64);}
   // A hook another program placed inside the function (a jump out of the game over whole instructions, the rest of
   // the last one filled with nop), alone, then with a hook on the start of the same function.
   {const uint32_t in=InstructionEnd(keep,64,20),out=in?InstructionEnd(keep,64,in+5):0;const int32_t outside=0x40000000,staying=0x100;
    if(in&&out&&out<=60){at[in]=0xe9;memcpy(at+in+1,&outside,4);for(uint32_t i=in+5;i<out;++i)at[i]=0x90;
     {const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked inside the function");Check(unmoved(a)&&a.hooked==1&&a.dataFound==same.dataFound,"another program's hook placed inside a function Nickel uses is accepted, nothing moves");}
     memcpy(at,jump,5);
     {const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked at its start and inside");Check(unmoved(a)&&a.hooked==1,"a function hooked at its start and inside is accepted");}
     memcpy(at,keep,5);memcpy(at+in+1,&staying,4);
     Check(!Timed(ref,"1.26.62.1, a jump inside the function that stays in the game").error.empty(),"a jump placed inside a function that stays in the game is refused");
     memcpy(at+in+1,&outside,4);at[out+1]^=0x01;
     Check(!Timed(ref,"1.26.62.1, hooked inside and changed after it").error.empty(),"a function hooked inside whose later code changed is refused");}
    else Check(false,"the start of the function could not be decoded for the hook placed inside it");
    memcpy(at,keep,64);}
   if(Writable(at-5,5)){uint8_t above[5];memcpy(above,at-5,5);const int32_t rel=0x40000000;bool padding=true;for(const uint8_t b:above)padding=padding&&(b==0xcc||b==0x90||b==0x00);
    if(padding){at[-5]=0xe9;memcpy(at-4,&rel,4);at[0]=0xeb;at[1]=0xf9;const AdaptedBuild a=Timed(ref,"1.26.62.1, hooked (short jmp to the padding above)");
     Check(unmoved(a)&&a.hooked==1,"another program's hook through the padding above the function is accepted");memcpy(at-5,above,5);memcpy(at,keep,64);}
    else std::puts("skip the hook form through the padding above: this function has none");}}
  // Every function Nickel uses hooked by another program at once (a client that hooks the same game functions).
  {struct Saved{uint32_t rva;uint8_t bytes[5];};std::vector<Saved> saved;bool writable=true;const int32_t rel=0x40000000;
   for(const auto& f:kSignatureFunctions){uint8_t* at=ref+f.ref;if(f.size<5||at[0]==0xe9)continue;   // too short for a jump, or the game's own jump
    if(!Writable(at,5)){writable=false;break;}Saved keep{f.ref,{}};memcpy(keep.bytes,at,5);saved.push_back(keep);at[0]=0xe9;memcpy(at+1,&rel,4);}
   const unsigned hooked=(unsigned)saved.size();const AdaptedBuild all=Timed(ref,"1.26.62.1, every used function hooked");
   Check(writable&&hooked>300&&unmoved(all)&&all.hooked==hooked&&all.dataFound==same.dataFound,"every function Nickel uses hooked by another program ("+std::to_string(hooked)+"): all found where they are, every data address read"+(all.error.empty()?"":" ("+all.error+")"));
   for(const auto& keep:saved)memcpy(ref+keep.rva,keep.bytes,5);}
  Check(unmoved(Timed(ref,"1.26.62.1, restored"))&&Timed(ref,"1.26.62.1, restored again").hooked==0,"the restored copy adapts again, with no hook left");
  FreeLibrary((HMODULE)((uintptr_t)ref|2));
 }
 if(uint8_t* image=MapImage(root+L"mc-1.26.63/Minecraft.Windows.exe")){SameAsProfile(Timed(image,"1.26.63.1"),1,kPoints_1_26_63_1,kData_1_26_63_1,"1.26.63.1");FreeLibrary((HMODULE)((uintptr_t)image|2));}
 else std::printf("skip 1.26.63.1: build/ingame/mc-1.26.63 is absent\n");
 if(uint8_t* image=MapImage(root+L"mc-1.26.65/Minecraft.Windows.exe")){SameAsProfile(Timed(image,"1.26.65.1"),2,kPoints_1_26_65_1,kData_1_26_65_1,"1.26.65.1");FreeLibrary((HMODULE)((uintptr_t)image|2));}
 else std::printf("skip 1.26.65.1: build/ingame/mc-1.26.65 is absent\n");
 Check(!AdaptFrom(v62).base&&AdaptFrom(v62).set==&kSignatures&&!AdaptFrom(v65).base&&AdaptFrom(v70).set==&kSignatures70&&AdaptFrom(v70).base&&AdaptFrom(v70).base->layout==1&&AdaptFrom(v127).set==&kSignatures70,
  "1.26.60 to 1.26.69 adapt from the reference build, 1.26.70 and later from 1.26.70.3 and its profile");
 if(uint8_t* image=MapImage(root+L"mc-1.26.70/Minecraft.Windows.exe")){
  const GameBuildProfile& base=*AdaptFrom(v70).base;
  auto same=[&](AdaptedBuild a,const std::string& name){std::vector<CodeBytes> code;const bool found=a.error.empty();if(found)OntoBuild(base,a,code);const GameBuildProfile adapted=ProfileOf(a);
   bool all=found&&code.size()==base.codeCount;unsigned compared=0;
   for(const auto& p:kPoints_1_26_70_3){if(TranslateRva(adapted,p.from)!=p.to){all=false;std::printf("     point 0x%x: 0x%x, profile 0x%x\n",p.from,TranslateRva(adapted,p.from),p.to);}++compared;}
   for(const auto& d:kData_1_26_70_3){if(TranslateRva(adapted,d.from)!=d.to){all=false;std::printf("     data 0x%x: 0x%x, profile 0x%x\n",d.from,TranslateRva(adapted,d.from),d.to);}++compared;}
   for(unsigned i=0;all&&i<base.codeCount;++i)all=code[i].rva==base.code[i].rva&&!memcmp(code[i].bytes,base.code[i].bytes,32);
   Check(all&&compared>300,name+" ("+std::to_string(compared)+" addresses)");};
  same(Timed(image,"1.26.70.3 from its own functions",kSignatures70),"1.26.70.3 adapted from its own functions keeps every ported address, data address and code byte of its profile");
  {const std::string error=Timed(image,"1.26.70.3 from the reference build's functions").error;Check(!error.empty(),"the reference build's functions are not found in 1.26.70 ("+error+")");}
  auto nt=(const IMAGE_NT_HEADERS64*)(image+((const IMAGE_DOS_HEADER*)image)->e_lfanew);
  const auto* table=(const RUNTIME_FUNCTION*)(image+nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION].VirtualAddress);
  uint32_t other=0;for(int i=1000;!other;++i){bool used=false;for(const auto& f:kSignatureFunctions_1_26_70_3)used=used||(table[i].BeginAddress<f.ref+f.size&&f.ref<table[i].EndAddress);if(!used)other=table[i].BeginAddress+1;}
  if(Writable(image+other,1)){const uint8_t keep=image[other];image[other]^=0x5a;
   Check(!CodeMatches(image,base),"a 1.26.70 copy with a byte changed in a function Nickel does not use is no longer the validated build");
   same(Timed(image,"1.26.70.3, another function changed",kSignatures70),"that changed copy of 1.26.70 (a launcher's copy) is adapted, nothing moves");image[other]=keep;}
  else Check(false,"the mapped 1.26.70 copy could not be made writable");
  FreeLibrary((HMODULE)((uintptr_t)image|2));}
 else std::printf("skip 1.26.70.3: build/ingame/mc-1.26.70 is absent\n");
 // 1.26.71.1 (a hotfix of 1.26.70.3): a copy the profile does not match (a launcher's) is adapted from 1.26.70.3's
 // functions, and gives exactly the addresses and code bytes of the 1.26.71.1 profile (tools/port_relink.py).
 if(uint8_t* image=MapImage(root+L"mc-1.26.71/Minecraft.Windows.exe")){
  const GameBuildProfile& base=*AdaptFrom(v70).base;AdaptedBuild a=Timed(image,"1.26.71.1 from 1.26.70.3's functions",kSignatures70);
  std::vector<CodeBytes> code;const bool found=a.error.empty();if(found)OntoBuild(base,a,code);const GameBuildProfile adapted=ProfileOf(a);
  bool all=found&&code.size()==CountOf(kCode_1_26_71_1);unsigned compared=0;
  for(const auto& p:kPoints_1_26_71_1){if(TranslateRva(adapted,p.from)!=p.to){all=false;std::printf("     point 0x%x: 0x%x, profile 0x%x\n",p.from,TranslateRva(adapted,p.from),p.to);}++compared;}
  for(const auto& d:kData_1_26_71_1){if(TranslateRva(adapted,d.from)!=d.to){all=false;std::printf("     data 0x%x: 0x%x, profile 0x%x\n",d.from,TranslateRva(adapted,d.from),d.to);}++compared;}
  // the adapted copy keeps 1.26.70.3's bytes (CodeIs compares them with relative fields masked): same addresses, and
  // the same bytes once rel32 branch targets and RIP-relative displacements are masked
  for(unsigned i=0;all&&i<code.size();++i){const auto mask=SignatureMask(kCode_1_26_71_1[i].bytes,32);all=code[i].rva==kCode_1_26_71_1[i].rva;
   for(unsigned k=0;all&&k<24;++k)all=!mask[k]||code[i].bytes[k]==kCode_1_26_71_1[i].bytes[k];
   if(!all)std::printf("     code 0x%x differs from the profile's\n",kCode_1_26_71_1[i].rva);}
  Check(all&&compared>300,"1.26.71.1 adapted from 1.26.70.3's functions gives every address and code byte of its profile ("+std::to_string(compared)+" addresses)"+(found?"":" ("+a.error+")"));
  FreeLibrary((HMODULE)((uintptr_t)image|2));}
 else std::printf("skip 1.26.71.1: build/ingame/mc-1.26.71 is absent\n");
 // 1.26.60.5: the function that game_world / game_reach / game_hitbox use changed, so the build is refused.
 if(uint8_t* image=MapImage(root+L"mc-1.26.60/Minecraft.Windows.exe")){const AdaptedBuild a=Timed(image,"1.26.60.5");
  Check(!a.error.empty()&&a.error.find("0x4e09290")!=std::string::npos,"1.26.60.5, whose world function changed, is refused and the function named");FreeLibrary((HMODULE)((uintptr_t)image|2));}
 else std::printf("skip 1.26.60.5: build/ingame/mc-1.26.60 is absent\n");
 std::printf("%s\n",failed?"game resolve checks FAILED":"game resolve checks passed");return failed?1:0;}
