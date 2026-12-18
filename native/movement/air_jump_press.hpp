// Track a physical jump press independently of transient movement input flags.
#pragma once
#include <cstdint>
namespace game {
struct AirJumpPress {
 uintptr_t player=0,world=0;
 uint32_t entity=0;
 bool held=false,wasPulse=false,usedEdge=false;
 void reset(){*this={};}
 bool read(uintptr_t actor,uintptr_t registry,uint32_t id,uint32_t bits){
  const bool same=player==actor&&world==registry&&entity==id;
  const bool down=(bits&0x80u)!=0, pulse=(bits&(1u<<25))!=0;
  // A down transition can survive a missing one-tick pulse. A held key must never auto-repeat.
  const bool edge=!pulse&&same&&down&&!held&&!wasPulse;
  const bool press=edge||(pulse&&(!same||(!wasPulse&&!(usedEdge&&down))));
  usedEdge=edge;
  player=actor;world=registry;entity=id;held=down;wasPulse=pulse;
  return press;
 }
};
}
