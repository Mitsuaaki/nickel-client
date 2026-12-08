// Auto Crouch Reset (Movement, Nickel): sneaks for a moment right after each of your hits.
// - Packet send (CombatSend): an InventoryTransaction (0x1e) of type 3 (use item on entity) with action 1 (attack)
//   is one of our hits. Chance is rolled, then the sneak window [now + Delay, now + Delay + Duration] is stored; a hit
//   during a window still running does not move it.
// - SprintIntent (input update, game thread): inside the window the sneak bits are set in the effective input word
//   (bit 0 and bit 21 of *(input), bit 0 of the flag byte at input+0x60, the bits Path Finder writes). The first update
//   after the window clears them unless the player holds sneak himself (bit 0 of the held-keys word at input+0x10).
// - Disabling ends the window; the next input update releases the sneak.
// 1.26.70: same packet (+0x170), same transaction (+8, +0x70) and same MoveInputComponent (0x64 bytes, +0, +0x10, +0x60);
// only the actor state pointer moved (F_ACTOR).
#pragma once
#include "game_actions.hpp"
#include <atomic>
#include <cstdlib>

namespace game {
struct AutoCrouchShared{std::atomic<bool> enabled{false};std::atomic<int> delay{0},duration{100},chance{100};std::atomic<int64_t> from{0},until{0};
 bool pressed=false;volatile long sendFault=0,inputFault=0;};   // pressed: game thread only
inline AutoCrouchShared& AutoCrouch(){static auto* s=new AutoCrouchShared;return *s;}

inline void AutoCrouchSendWork(uintptr_t packet){auto& s=AutoCrouch();if(!s.enabled||!packet)return;
 uint64_t table{},get{};if(!Read(packet,&table)||!table||!Read(table+8,&get)||!get)return;if(reinterpret_cast<int(*)(uintptr_t)>(get)(packet)!=0x1e)return;
 uint64_t tr{};int32_t type{},action{};if(!Read(packet+0x170,&tr)||!tr||!Read(tr+8,&type)||type!=3||!Read(tr+0x70,&action)||action!=1)return;
 const int64_t now=ActionNs();if(now<s.until.load())return;
 const int chance=s.chance.load();if(chance<100&&rand()%100>=chance)return;
 const int64_t from=now+(int64_t)s.delay.load()*1000000;s.from=from;s.until=from+(int64_t)std::max(1,s.duration.load())*1000000;}
inline void AutoCrouchSend(uintptr_t packet){auto& s=AutoCrouch();if(s.sendFault)return;__try{AutoCrouchSendWork(packet);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.sendFault,1);if(actionLog)actionLog("Auto Crouch Reset: fault caught (send), module stopped until restart");}}

inline void AutoCrouchInputWork(uint64_t input,uint64_t state){auto& s=AutoCrouch();if(!input)return;if(!s.enabled&&!s.pressed)return;
 Context c{};uint64_t mine{};if(!Local(&c)||!Read(c.actor+F_ACTOR(0x240),&mine)||mine!=state)return;
 uint32_t& bits=*(uint32_t*)input;uint8_t& flags=*(uint8_t*)(input+0x60);const bool held=(*(uint32_t*)(input+0x10))&1u;
 const int64_t now=ActionNs();const bool want=s.enabled&&now>=s.from.load()&&now<s.until.load();
 if(want){bits|=1u|(1u<<21);flags|=1;s.pressed=true;}
 else if(s.pressed){s.pressed=false;if(!held){bits&=~(1u|(1u<<21));flags&=0xfe;}}}
inline void AutoCrouchInput(uint64_t input,uint64_t state){auto& s=AutoCrouch();if(s.inputFault)return;__try{AutoCrouchInputWork(input,state);}__except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&s.inputFault,1);if(actionLog)actionLog("Auto Crouch Reset: fault caught (input), module stopped until restart");}}
}
