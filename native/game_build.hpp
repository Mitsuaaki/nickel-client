// Validated game builds, as seen from inside the game process. The overlay only activates in a Minecraft.Windows.exe
// whose version resource names a validated build, whose code (.text), constants (.rdata), data (.data), unwind table
// (.pdata) and relocations (.reloc) sections sit at that build's addresses with that build's sizes, whose entry point
// and load-time directories (exports, imports, exception table, relocations, TLS, load configuration, import address
// table, delayed imports, .NET header) are the build's, and whose loaded code hashes to the build's code (SHA-256 of .text, which has no relocations). Every
// offset and hook of the overlay depends on that build. The launcher (desktop/GameBuilds.cs) runs the same checks on
// the file and on the loaded code before it loads the overlay. Keep both tables in step (tools/check_game_builds.py).
#pragma once
#include <Windows.h>
#include <bcrypt.h>
#include <cstdint>
#include <cstring>
#include <type_traits>
#pragma comment(lib,"bcrypt.lib")

namespace game {
// Address translation of a build: Nickel's code is written with the addresses of the reference build (1.26.62.1, the
// first profile); another build gives code ranges of the reference moved by a delta and exact pairs for data addresses
// (tools/port_build.py, verified function by function). Rva() turns a reference address into the running build's.
struct RvaRange{uint32_t start,end;int32_t delta;};
struct RvaPair{uint32_t from,to;};
// A recompiled build (1.26.70 and later: other code, other object layouts) has no "identical function" to compare:
// each address ported to it (tools/port_map.py) carries the first bytes of the new build's code there, which CodeIs
// expects in place of the reference build's.
struct CodeBytes{uint32_t rva;uint8_t bytes[32];};
}
#include "generated_build_1_26_63_1.hpp"
#include "generated_build_1_26_65_1.hpp"
#include "generated_build_1_26_70_3.hpp"
#include "generated_build_1_26_71_1.hpp"
namespace game {
struct GameSection{char name[8];uint32_t address,size;};
struct GameDirectory{int index;uint32_t address,size;};
struct GameBuildProfile{const char* name;uint16_t version[3];uint32_t entryPoint;GameDirectory directories[10];GameSection sections[5];uint8_t textSha256[32];
 const RvaRange* ranges;unsigned rangeCount;const RvaPair* data;unsigned dataCount;   // no ranges: the reference build itself
 int layout=0;const CodeBytes* code=nullptr;unsigned codeCount=0;};   // layout: 0 = the reference build's objects, 1 = 1.26.70's
template<class T,unsigned N> constexpr unsigned CountOf(const T(&)[N]){return N;}
inline constexpr GameBuildProfile kGameBuilds[]={
 {"Minecraft 1.26.62.1",{1,26,62},0xeea5e90u,
  {{0,0xf9a4468u,0x162u},{1,0xf9a45ccu,0x6f4u},{3,0x12bdf000u,0xb59b60u},{5,0x13742000u,0xfa3c4u},{9,0xf4f39c0u,0x28u},{10,0xefc6990u,0x140u},{11,0x0u,0x0u},{12,0xf9a6f20u,0x2260u},{13,0x0u,0x0u},{14,0x0u,0x0u}},
  {{".text",0x1000u,0xeec65d6u},{".rdata",0xeec8000u,0x3441284u},{".data",0x1230a000u,0x8d4b68u},{".pdata",0x12bdf000u,0xb59b60u},{".reloc",0x13742000u,0xfa3c4u}},
  {0xa3,0x44,0x3f,0x50,0xff,0x15,0x09,0x94,0xfc,0x0e,0xfd,0x0d,0xc3,0x5a,0xce,0xb2,0x40,0x9d,0x45,0xdd,0x1c,0xd0,0x31,0x11,0xbd,0x1b,0xbf,0xe8,0xde,0x4e,0xca,0x15},
  nullptr,0,nullptr,0},
 {"Minecraft 1.26.63.1",{1,26,63},0xeea6340u,
  {{0,0xf9a4438u,0x162u},{1,0xf9a459cu,0x6f4u},{3,0x12bdf000u,0xb59b78u},{5,0x13742000u,0xfa3c4u},{9,0xf4f39d0u,0x28u},{10,0xefc6990u,0x140u},{11,0x0u,0x0u},{12,0xf9a6ef0u,0x2260u},{13,0x0u,0x0u},{14,0x0u,0x0u}},
  {{".text",0x1000u,0xeec6a86u},{".rdata",0xeec8000u,0x34412bcu},{".data",0x1230a000u,0x8d4b68u},{".pdata",0x12bdf000u,0xb59b78u},{".reloc",0x13742000u,0xfa3c4u}},
  {0x59,0xb8,0xc7,0x27,0xd7,0x34,0xa5,0x19,0x7e,0x7d,0xd2,0x98,0xbb,0x7a,0x93,0x9c,0x0d,0xc6,0xb4,0x7f,0xe5,0x07,0x2d,0x1a,0xf3,0x51,0x87,0x93,0xa7,0x6a,0x79,0x95},
  kRanges_1_26_63_1,CountOf(kRanges_1_26_63_1),kData_1_26_63_1,CountOf(kData_1_26_63_1)},
 {"Minecraft 1.26.65.1",{1,26,65},0xeea6e80u,
  {{0,0xf9a54d8u,0x162u},{1,0xf9a563cu,0x6f4u},{3,0x12be0000u,0xb59ba8u},{5,0x13743000u,0xfa3a4u},{9,0xf4f4a50u,0x28u},{10,0xefc7990u,0x140u},{11,0x0u,0x0u},{12,0xf9a7f90u,0x2260u},{13,0x0u,0x0u},{14,0x0u,0x0u}},
  {{".text",0x1000u,0xeec75c6u},{".rdata",0xeec9000u,0x344143cu},{".data",0x1230b000u,0x8d4b68u},{".pdata",0x12be0000u,0xb59ba8u},{".reloc",0x13743000u,0xfa3a4u}},
  {0x7e,0x23,0xc7,0x7b,0x2f,0x7b,0x5a,0x06,0xb6,0xcf,0x1b,0xa8,0x81,0x98,0x0a,0x5e,0x61,0xf3,0xe2,0xaf,0x0a,0xb5,0x65,0x97,0xcb,0xf6,0x3c,0x6a,0x2e,0x77,0xb2,0xd3},
  kRanges_1_26_65_1,CountOf(kRanges_1_26_65_1),kData_1_26_65_1,CountOf(kData_1_26_65_1)},
 {"Minecraft 1.26.70.3",{1,26,70},0x100ca1b0u,
  {{0,0x10cca0a8u,0x162u},{1,0x10cca20cu,0x6f4u},{3,0x13cad000u,0xc0e760u},{5,0x148c6000u,0xff1dcu},{9,0x107db1a0u,0x28u},{10,0x1026cd00u,0x140u},{11,0x0u,0x0u},{12,0x10cccb70u,0x2270u},{13,0x0u,0x0u},{14,0x0u,0x0u}},
  {{".text",0x1000u,0x100cb3e6u},{".rdata",0x100cd000u,0x37f70b8u},{".data",0x138c5000u,0x3e75f4u},{".pdata",0x13cad000u,0xc0e760u},{".reloc",0x148c6000u,0xff1dcu}},
  {0x4d,0x3d,0xd1,0x39,0xc3,0x94,0x8b,0xb7,0x0f,0x0f,0x49,0x33,0x9c,0xfd,0x23,0x80,0x2e,0x0d,0x1f,0xd1,0x60,0x18,0x9f,0x76,0x92,0x22,0x15,0x7c,0x48,0xfc,0x80,0x5c},
  kRanges_1_26_70_3,CountOf(kRanges_1_26_70_3),kData_1_26_70_3,CountOf(kData_1_26_70_3),1,kCode_1_26_70_3,CountOf(kCode_1_26_70_3)},
 // The December 2026 hotfix: 1.26.70.3's code recompiled with few changes; every ported address of 1.26.70.3 is in a
 // function identical in 1.26.71.1 (relative fields masked), carried over by tools/port_relink.py.
 {"Minecraft 1.26.71.1",{1,26,71},0x100f0260u,
  {{0,0x10cf2dd8u,0x162u},{1,0x10cf2f3cu,0x6f4u},{3,0x13cd5000u,0xc0ec40u},{5,0x148ee000u,0xff3d8u},{9,0x10803440u,0x28u},{10,0x10294f00u,0x140u},{11,0x0u,0x0u},{12,0x10cf58a0u,0x2270u},{13,0x0u,0x0u},{14,0x0u,0x0u}},
  {{".text",0x1000u,0x100f1496u},{".rdata",0x100f3000u,0x37f99a8u},{".data",0x138ed000u,0x3e75f4u},{".pdata",0x13cd5000u,0xc0ec40u},{".reloc",0x148ee000u,0xff3d8u}},
  {0x7e,0x4a,0x8d,0xa4,0xc6,0xa8,0xa1,0xb9,0x81,0x1c,0xe6,0x04,0xa6,0xef,0xb9,0x15,0x47,0x17,0x8c,0x92,0x03,0xd3,0xb7,0x98,0xdd,0xdb,0x8d,0xc7,0x5e,0xcf,0x42,0xe0},
  kRanges_1_26_71_1,CountOf(kRanges_1_26_71_1),kData_1_26_71_1,CountOf(kData_1_26_71_1),1,kCode_1_26_71_1,CountOf(kCode_1_26_71_1)},
};

// The validated build the overlay runs in (index in kGameBuilds), set by Supported() before any game hook; -1 when the
// game is not a validated build (then no game address is used); kAdaptedBuild for a build without a profile whose
// addresses native/game_resolve.hpp found at start (adaptedProfile).
inline int currentBuild=-1;
inline constexpr int kAdaptedBuild=1000;
inline GameBuildProfile adaptedProfile{};
inline const GameBuildProfile& CurrentProfile(){return currentBuild==kAdaptedBuild?adaptedProfile:kGameBuilds[currentBuild<0?0:currentBuild];}

// Address in the profile's build of a reference-build address: code through the ranges, data through the exact pairs.
// 0 when the profile does not know the address (tests/game_build_checks.cpp checks every address Nickel uses).
inline uint32_t TranslateRva(const GameBuildProfile& build,uint32_t rva){
 if(!build.ranges)return rva;
 const GameSection& text=kGameBuilds[0].sections[0];
 if(rva>=text.address&&rva<text.address+text.size){unsigned lo=0,hi=build.rangeCount;
  while(lo<hi){const unsigned mid=(lo+hi)/2;if(build.ranges[mid].end<=rva)lo=mid+1;else hi=mid;}
  return lo<build.rangeCount&&build.ranges[lo].start<=rva?(uint32_t)((int64_t)rva+build.ranges[lo].delta):0u;}
 for(unsigned i=0;i<build.dataCount;++i)if(build.data[i].from==rva)return build.data[i].to;
 return 0u;}
inline uint32_t Rva(uint32_t rva){return currentBuild>0?TranslateRva(CurrentProfile(),rva):rva;}
// A field offset, vtable offset or other constant that 1.26.70 changed: the reference build's value, then 1.26.70's.
inline uint32_t V70(uint32_t reference,uint32_t now){return currentBuild>=0&&CurrentProfile().layout>=1?now:reference;}
}
#include "generated_layout_1_26_70.hpp"
namespace game {
// The new build's bytes at a ported address of a recompiled build (nullptr: the address is not ported, nothing may
// touch it), or `expected` itself in a build whose functions are the reference build's.
inline const uint8_t* ExpectedCode(uintptr_t address,const uint8_t* expected,int* count){
 if(currentBuild<0)return expected;const GameBuildProfile& build=CurrentProfile();if(!build.code)return expected;
 static const uintptr_t image=(uintptr_t)GetModuleHandleW(nullptr);const uintptr_t rva=address-image;
 unsigned lo=0,hi=build.codeCount;while(lo<hi){const unsigned mid=(lo+hi)/2;if(build.code[mid].rva<rva)lo=mid+1;else hi=mid;}
 if(lo>=build.codeCount||build.code[lo].rva!=rva)return nullptr;
 if(*count>32)*count=32;return build.code[lo].bytes;}

// File version (major.minor.build.private) from a module's version resource (VS_FIXEDFILEINFO).
inline bool GameVersion(HMODULE image,uint16_t version[4]){
 const HRSRC found=FindResourceW(image,MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(16));if(!found)return false;   // 16 = RT_VERSION
 const HGLOBAL loaded=LoadResource(image,found);const auto* data=loaded?(const uint8_t*)LockResource(loaded):nullptr;const DWORD size=SizeofResource(image,found);
 if(!data||size<sizeof(VS_FIXEDFILEINFO))return false;
 for(DWORD at=0;at+sizeof(VS_FIXEDFILEINFO)<=size;at+=4){VS_FIXEDFILEINFO info;memcpy(&info,data+at,sizeof info);if(info.dwSignature!=0xFEEF04BDu)continue;
  version[0]=HIWORD(info.dwFileVersionMS);version[1]=LOWORD(info.dwFileVersionMS);version[2]=HIWORD(info.dwFileVersionLS);version[3]=LOWORD(info.dwFileVersionLS);return true;}
 return false;}

// True when the PE image (headers at image) has the profile's entry point, directories and section layout.
inline bool LayoutMatches(const uint8_t* image,const GameBuildProfile& build){
 if(!image)return false;auto dos=(const IMAGE_DOS_HEADER*)image;if(dos->e_magic!=IMAGE_DOS_SIGNATURE||dos->e_lfanew<=0||dos->e_lfanew>0x1000)return false;
 auto nt=(const IMAGE_NT_HEADERS64*)(image+dos->e_lfanew);
 if(nt->Signature!=IMAGE_NT_SIGNATURE||nt->FileHeader.Machine!=IMAGE_FILE_MACHINE_AMD64||nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC)return false;
 if(nt->FileHeader.SizeOfOptionalHeader<sizeof(IMAGE_OPTIONAL_HEADER64)||nt->OptionalHeader.NumberOfRvaAndSizes<16)return false;
 if(nt->OptionalHeader.AddressOfEntryPoint!=build.entryPoint)return false;
 for(const auto& d:build.directories){const auto& have=nt->OptionalHeader.DataDirectory[d.index];if(have.VirtualAddress!=d.address||have.Size!=d.size)return false;}
 const IMAGE_SECTION_HEADER* sections=IMAGE_FIRST_SECTION(nt);const unsigned count=nt->FileHeader.NumberOfSections;if(count==0||count>96)return false;
 for(const auto& want:build.sections){unsigned found=0;
  for(unsigned i=0;i<count;++i)if(!memcmp(sections[i].Name,want.name,8)){++found;if(sections[i].VirtualAddress!=want.address||sections[i].Misc.VirtualSize!=want.size)return false;}
  if(found!=1)return false;}   // missing or duplicated
 return true;}

// SHA-256 of size bytes at data, through Windows CNG (BCryptHash).
inline bool Sha256(const void* data,uint32_t size,uint8_t out[32]){
 return BCRYPT_SUCCESS(BCryptHash(BCRYPT_SHA256_ALG_HANDLE,nullptr,0,(PUCHAR)data,size,out,32));}

// True when the loaded code of the image (its .text, at the profile's address and size) hashes to the profile's code.
inline bool CodeMatches(const uint8_t* image,const GameBuildProfile& build){
 uint8_t digest[32]{};return Sha256(image+build.sections[0].address,build.sections[0].size,digest)&&!memcmp(digest,build.textSha256,32);}

// Index of the validated build the image holds (version, layout and, when checkCode, loaded code), or -1.
inline int MatchBuild(const uint8_t* image,const uint16_t version[4],bool checkCode=true){
 for(int i=0;i<(int)(sizeof(kGameBuilds)/sizeof(kGameBuilds[0]));++i){const auto& b=kGameBuilds[i];
  if(version[0]==b.version[0]&&version[1]==b.version[1]&&version[2]==b.version[2]&&LayoutMatches(image,b)&&(!checkCode||CodeMatches(image,b)))return i;}
 return -1;}
}
