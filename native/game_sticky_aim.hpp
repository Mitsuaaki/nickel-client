// Sticky Aim: slows the camera while the crosshair is on an entity.
// - GameUpdate: with a local player whose external input data is present and an entity under the crosshair (only the
//   last attacked one with Target Only), each new mouse movement is multiplied by 1 - Reduction / 100; otherwise it
//   is left as it is.
// - The scale is applied by the GameInput mouse filter (overlay.cpp FilterMouse), which already owns the positions the
//   game reads. Seen in game on 1.26.70 (15/12): lowering the value of option #0x18d (the layer Aim Assist reads) did
//   not slow the camera: the same sweep turned the other way, or three times further, depending on the value.
// - Disabling sets the scale back to 1 and forgets the last target.
#pragma once
#include "game_aim_assist.hpp"
#include "game_events.hpp"
#include <atomic>

namespace overlay { void SetLookScale(float scale); }   // menu.hpp
namespace game {
struct StickyAimShared{std::atomic<bool> enabled{false},targetOnly{false},resetPending{false};std::atomic<int> reduction{40};
 bool applied=false;uint64_t serial=0;volatile long fault=0;};   // game thread only below the atomics
inline StickyAimShared& StickyAim(){static auto* s=new StickyAimShared;return *s;}

// Scale of the camera movement, applied by the GameInput mouse filter (overlay.cpp) to each new movement.
inline void StickyRestore(StickyAimShared& s){if(!s.applied)return;overlay::SetLookScale(1.0f);s.applied=false;}
inline void StickyApply(StickyAimShared& s){overlay::SetLookScale(1.0f-(float)s.reduction.load()/100.0f);s.applied=true;}   // each update: Reduction may change

// External input data present and its object reports true (virtual +8), as the original checks before acting.
inline bool StickyHasInput(const Context& c){uint64_t owner{},buckets{},end{},nodes{},last{};if(!Read(c.actor+8,&owner)||!owner||!Read(owner+0x30,&buckets)||!Read(owner+0x38,&end)||!Read(owner+0x50,&nodes)||!Read(owner+0x58,&last)||end<=buckets||!nodes)return false;
 const uint32_t key=0xa8a30f19u;uint64_t cell=buckets+(uint64_t)(((uint32_t)((end-buckets)>>3)-1u)&key)*8;
 for(int i=0;i<4096;++i){int64_t index{};if(!Read(cell,&index)||index==-1||index<0||index>1048576)return false;const uint64_t node=nodes+(uint64_t)index*0x30;uint32_t id{};if(!Read(node+8,&id))return false;
  if(id==key){uint64_t value{},object{};uint8_t state{};int32_t tag{};if(node==last||!Read(node+0x10,&value)||!value||!Read(node+0x2c,&state)||state==4||!Read(node+0x28,&tag)||tag!=(int32_t)key||!Read(value,&object)||!object)return false;
   const uint64_t f=Virtual0(c,object,8);return f&&reinterpret_cast<bool(*)(uint64_t)>(f)(object);}
  cell=node;}
 return false;}

inline void StickyAimWork(){auto& s=StickyAim();
 if(s.resetPending.exchange(false)){StickyRestore(s);s.serial=Shared().attackSerial;}   // enable or disable: scale back to 1, forget the target
 if(!s.enabled)return;
 Context c{};if(!Local(&c)||!StickyHasInput(c)){StickyRestore(s);return;}
 const uintptr_t actor=CrosshairActor(c);
 if(!actor){StickyRestore(s);return;}
 if(s.targetOnly){uint64_t id{},last{},serial{};{auto& e=Shared();std::lock_guard<std::mutex> lock(e.guard);last=e.attackTarget;serial=e.attackSerial;}
  if(!RuntimeId(actor,&id)||serial==s.serial||id!=last){StickyRestore(s);return;}}
 StickyApply(s);}
inline void StickyAimTick(){auto& s=StickyAim();if(s.fault)return;__try{StickyAimWork();}__except(FaultTraceFilter("Sticky Aim (StickyAimWork)",GetExceptionInformation())){FaultTraceFlush();InterlockedExchange(&s.fault,1);}}
}
