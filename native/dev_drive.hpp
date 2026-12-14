// Dev drive of the test copies (NICKEL_DEV_MODULES=1, ClientTestServer\tools\autotest.py): walking, sprinting, jumps,
// clicks, block breaking, item use and hotbar slots played through the game's own functions, so a test runs with the
// game window in the background (the game reads no GameInput key then). Started by the "do:" words of port70-set
// (menu.cpp DevCommand); never active in a normal session.
#pragma once
namespace game {
struct DevDriveShared{std::atomic<uint64_t> walkUntil{0},sprintUntil{0},jumpUntil{0};};
inline DevDriveShared& DevDrive(){static DevDriveShared s;return s;}
constexpr int kActDevClicks=250,kActDevUse=251,kActDevSlot=252;

// SprintIntent, first in the chain: Speed, Auto Sprint and the other movement modules see it as the player's keys.
// Same input bits as the scripts' move event (script_api21.hpp ScriptsMove) and Path Finder.
inline void DevDriveInputWork(uint64_t input,uint64_t state,uint64_t movement){auto& d=DevDrive();const uint64_t now=GetTickCount64();
 const bool walk=now<d.walkUntil.load(),sprint=walk&&now<d.sprintUntil.load(),jump=now<d.jumpUntil.load();if((!walk&&!jump)||!input)return;
 Context c{};uint64_t mine{};if(!Local(&c)||!Read(c.actor+F_ACTOR(0x240),&mine)||mine!=state)return;
 uint32_t& bits=*(uint32_t*)input;bits&=0xfbfe1e7eu;if(walk)bits|=1u<<13;if(jump)bits|=(1u<<7)|(1u<<26);if(sprint)bits|=1u<<8;
 const float v[2]={0.f,walk?1.f:0.f};memcpy((void*)(input+4),v,8);memcpy((void*)(input+0x24),v,8);if(movement)memcpy((void*)movement,v,8);
 uint8_t& flags=*(uint8_t*)(input+0x60);flags=(uint8_t)((flags&~0x13)|(jump?0x10:0)|(sprint?2:0));}
inline void DevDriveInput(uint64_t input,uint64_t state,uint64_t movement){static volatile long stopped=0;if(FeatureStopped(&stopped))return;
 __try{DevDriveInputWork(input,state,movement);}__except(FeatureFault("Dev drive",&stopped,GetExceptionInformation())){FeatureFlush();}}

// Left button for `ms`: a block under the crosshair is broken (start, then continue every frame, as a held button
// does); otherwise `cps` swings a second, each one attacking the entity under the crosshair.
inline void DevDriveClicks(double ms,int cps){struct S{int64_t start=0,next=0;bool breaking=false;int32_t pos[3]{};};auto s=std::make_shared<S>();
 auto stop=[s](ActionCtx& x){uint64_t gm{};if(s->breaking&&Read(x.actor+F_ACTOR(0xac8),&gm)&&gm)if(const uint64_t f=Virtual0(*x.c,gm,0x20))reinterpret_cast<void(*)(uint64_t,int32_t*)>(f)(gm,s->pos);s->breaking=false;};
 ActionSequence q;q.module=kActDevClicks;
 q.steps.push_back([s,ms,cps,stop](ActionCtx& x){const Context& c=*x.c;const int64_t now=ActionNs();if(!s->start)s->start=now;if(ActionMs(s->start)>=ms){stop(x);return 1;}
  uint64_t hit{},gm{};int32_t kind=-1,pos[3]{};uint8_t face{};
  if(CrosshairHit(c,&hit,&kind)&&kind==0&&Read(hit+0x1c,&face)&&face<=5&&Read(hit+0x20,&pos[0])&&Read(hit+0x24,&pos[1])&&Read(hit+0x28,&pos[2])&&Read(x.actor+F_ACTOR(0xac8),&gm)&&gm){
   bool done=false;
   if(!s->breaking||memcmp(pos,s->pos,sizeof(pos))){stop(x);if(const uint64_t f=Virtual0(c,gm,8))reinterpret_cast<bool(*)(uint64_t,int32_t*,uint8_t,bool*)>(f)(gm,pos,face,&done);memcpy(s->pos,pos,sizeof(pos));s->breaking=true;}
   else{float eye[3]{};ActionPosition(x.actor,eye);if(const uint64_t f=Virtual0(c,gm,0x18))reinterpret_cast<bool(*)(uint64_t,int32_t*,uint8_t,float*,bool*)>(f)(gm,pos,face,eye,&done);}
   ActionSwing(c,x.actor,4);return 0;}
  stop(x);
  if(now>=s->next){s->next=now+1000000000LL/std::max(1,cps);ActionSwing(c,x.actor,4);const uintptr_t t=CrosshairActor(c);if(t&&!ActorSkipAttack(t))AttackActor(c,t);}
  return 0;});
 ActionSubmit(std::move(q));}

// Right button for `ms`: the held item is used (bow draw, food, potion, throwable) and released after `ms`.
inline void DevDriveUse(double ms){ActionSequence q;q.module=kActDevUse;q.steps.push_back(StepUse());q.steps.push_back(StepWait(ms));
 q.steps.push_back([](ActionCtx& x){uint64_t gm{};if(Read(x.actor+F_ACTOR(0xac8),&gm)&&gm)if(const uint64_t f=Virtual0(*x.c,gm,VT_GAMEMODE(0x80)))reinterpret_cast<void(*)(uint64_t)>(f)(gm);return 1;});
 ActionSubmit(std::move(q));}

// Hotbar slot 0..8, as a number key does.
inline void DevDriveSlot(int slot){if(slot<0||slot>8)return;ActionSequence q;q.module=kActDevSlot;q.steps.push_back([slot](ActionCtx& x){ActionSwitch(x,slot);return 1;});ActionSubmit(std::move(q));}

// The pause screen a lost focus opened before the autotest started: closed the way Auto Refill closes the inventory
// (ScreenView+0x40 -> vtable 0x80 with the screen's name), from the screen render like it.
inline void DevDriveScreen(void* view){static ULONGLONG last=0;if(strcmp(currentScreen,"pause_screen")||GetTickCount64()-last<1000)return;last=GetTickCount64();
 Context c{};uint64_t owner{};if(!Local(&c)||!view||!Read((uintptr_t)view+0x40,&owner)||!owner)return;const uint64_t f=Virtual0(c,owner,0x80);if(!f)return;
 static char name[32]="pause_screen";struct{const char* data;uint64_t pad,size,capacity;} text{name,0,12,31};reinterpret_cast<void(*)(uint64_t,void*)>(f)(owner,&text);
 if(actionLog)actionLog("Dev: pause screen closed");}

inline void DevDriveRelease(){auto& d=DevDrive();d.walkUntil=0;d.sprintUntil=0;d.jumpUntil=0;ActionCancel(kActDevClicks);ActionCancel(kActDevUse);}
}
