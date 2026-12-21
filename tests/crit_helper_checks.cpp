// Verify the manual timing gate without sending any input or attacks.
#include "crit_helper.hpp"
#include <cstdio>
using namespace nickel::crit;
#define CHECK(expr) do{if(!(expr)){std::fprintf(stderr,"Crit Helper failed at %d: %s\n",__LINE__,#expr);return 1;}}while(false)
static int smartTiming(){
    Policy dps{125};
    Window w{};
    Frame f{};f.now=1000;f.grounded=true;
    auto decide=[&](uint64_t t,float dy,float vy,uint64_t left=0,Space zone=Space::Open,uint64_t click=1000){
        f.now=t;f.descending=descending(dy,vy,f.fall);
        return w.decide(f,dy,vy,zone,left,click,525,dps);
    };
    CHECK(decide(1000,0,0)==Step::Normal);
    CHECK(decide(1001,0,0,200)==Step::Cooling);
    CHECK(decide(1201,0,0)==Step::Normal);
    w={};f.grounded=false;f.motion.sample(64,false,1000);
    f.motion.sample(64.3f,false,1050);
    CHECK(decide(1050,.3f,.27f)==Step::Normal);
    w={};
    CHECK(decide(1100,.11f,.07f)==Step::Rising);
    f.motion.sample(64.4f,false,1100);
    CHECK(decide(1150,.04f,-.02f)==Step::Rising);
    f.motion.sample(64.36f,false,1200);f.fallKnown=true;f.fall=.04f;
    CHECK(decide(1200,-.04f,-.1f)==Step::Critical);
    CHECK(decide(1200,-.04f,-.1f,1)==Step::Cooling);
    // A real descent wins over the proximity fallback.
    dps.risk=true;
    CHECK(decide(1201,-.04f,-.1f)==Step::Critical);
    CHECK(decide(1202,.10f,.05f)==Step::Normal);
    CHECK(decide(1203,.10f,.05f,100)==Step::Cooling);
    dps.risk=false;w={};
    CHECK(decide(1205,.1f,.02f)==Step::Rising);
    CHECK(decide(1265,.1f,.02f,0,Space::Open,1260)==Step::Rising);
    CHECK(decide(1330,.1f,.02f,0,Space::Open,1320)==Step::Normal);
    // A 525 ms click can land on the very next render after immunity expires.
    w={};
    CHECK(decide(1490,.05f,.02f,10)==Step::Cooling);
    CHECK(decide(1510,.05f,.02f)==Step::Normal);
    CHECK(decide(1525,0,0)==Step::Expired);
    f.grounded=true;
    CHECK(decide(1530,0,0,0,Space::Open,1490)==Step::Normal);
    w={};
    CHECK(decide(1050,0,0,0,Space::Web)==Step::Trapped);
    CHECK(decide(1175,0,0,0,Space::Web)==Step::Normal);
    w={};
    CHECK(decide(1250,0,0)==Step::Normal);
    CHECK(decide(1510,0,0)==Step::Normal);
    CHECK(decide(1525,0,0)==Step::Expired);
    Contact contact{};
    CHECK(dps.horizon(.07f)==50&&dps.horizon(.12f)==100&&dps.horizon(.33f)==125);
    CHECK(Policy::forecast(.14f,40)==60&&Policy::forecast(.14f,50)==51);
    CHECK(Policy::forecast(-.03f,40)==0&&Policy::forecast(.24f,0)==150);
    contact.sample(2.95f,3.2f,1000,.15f);
    CHECK(!contact.atRisk(50)&&contact.atRisk(100));
    contact={};
    contact.sample(2.4f,3.2f,1050);CHECK(!contact.atRisk(125));
    contact.sample(2.75f,3.2f,1100);CHECK(contact.atRisk(125));
    contact.sample(2.65f,3.2f,1150);CHECK(!contact.atRisk(125));
    contact.sample(3.12f,3.2f,1400);CHECK(contact.atRisk(0));
    contact={};
    contact.sample(2.6f,3.2f,1500,0,2.6f);
    contact.sample(2.94f,3.2f,1550,0,2.6f);
    CHECK(!contact.atRisk(200)); // A stationary opponent while we jump.
    contact.sample(3.04f,3.2f,1600,0,2.8f);
    CHECK(contact.atRisk(100));  // Moving away at the same time.
    // A small web impulse must not restart the grace period during target immunity.
    w={};f.grounded=false;
    CHECK(decide(1050,0,0,150,Space::Web)==Step::Cooling);
    CHECK(decide(1150,.003f,.003f,50,Space::Web)==Step::Cooling);
    CHECK(decide(1200,0,0,0,Space::Web)==Step::Normal);
    // At 125 ms this was a regular hit. With a 200 ms budget the first
    // downward frame is still usable even after a short sample mismatch.
    w={};f={};dps=Policy{};
    CHECK(dps.budget()==200);
    f.motion.sample(64, false, 950);f.motion.sample(64.25f,false,1000);
    CHECK(decide(1000,.25f,.19f)==Step::Rising);
    f.motion.sample(64.44f,false,1050);
    CHECK(decide(1095,.19f,.11f)==Step::Rising);
    f.motion.sample(64.55f,false,1100);
    CHECK(decide(1146,.11f,.03f)==Step::Rising);
    f.motion.sample(64.58f,false,1150);
    CHECK(decide(1150,.03f,-.05f)==Step::Rising);
    f.motion.sample(64.53f,false,1195);
    CHECK(decide(1195,.03f,-.05f)==Step::Rising);
    f.fallKnown=true;f.fall=.05f;
    CHECK(decide(1200,-.05f,-.1f)==Step::Critical);
    CHECK(decide(1201,.16f,.12f)==Step::Normal); // A second impulse after the deadline.
    return 0;
}
// Holding Space is only a timing hint. The game must supply the entire jump.
static int jumpRhythm(){
    Policy dps{200};dps.jumpHeld=true;
    Window w{};
    Frame f{};f.grounded=true;f.fallKnown=true;
    float y=64.f;
    f.motion.sample(y,false,950);
    auto decide=[&](uint64_t t,float dy,float vy,uint64_t left=0,Space space=Space::Open){
        f.now=t;f.descending=descending(dy,vy,f.fall);
        return w.decide(f,dy,vy,space,left,1000,525,dps);
    };
    CHECK(dps.opener()==350&&dps.horizon(0,true)==350);
    CHECK(decide(1000,0,0)==Step::JumpWait);
    CHECK(decide(1064,0,0)==Step::JumpWait);
    CHECK(decide(1065,0,0)==Step::Normal);
    w={};dps.risk=true;
    CHECK(decide(1000,0,0)==Step::Normal);
    w={};dps.risk=false;dps.extraMs=0;
    CHECK(decide(1000,0,0)==Step::Normal);
    w={};dps.extraMs=200;
    CHECK(decide(1000,0,0)==Step::JumpWait);
    dps.jumpHeld=false;CHECK(decide(1010,0,0)==Step::Normal);
    w={};dps.jumpHeld=true;
    CHECK(decide(1000,0,0,0,Space::Ceiling)==Step::Trapped);
    CHECK(decide(1125,0,0,0,Space::Ceiling)==Step::Normal);
    w={};w.previousHit(475,1000);CHECK(decide(1000,0,0)==Step::Normal);
    w={};w.previousHit(475,1475);CHECK(decide(1000,0,0)==Step::JumpWait);
    w={};CHECK(decide(1000,0,0,50)==Step::Cooling);
    CHECK(decide(1050,0,0)==Step::Normal);
    w={};f.grounded=false;f.motion.sample(64.42f,false,1000);
    CHECK(decide(1000,.42f,.333f)==Step::Rising);
    dps.jumpHeld=false;CHECK(decide(1010,.42f,.333f)==Step::Normal);
    w={};dps.jumpHeld=true;
    CHECK(decide(1000,.42f,.333f)==Step::Rising);
    f.grounded=true;CHECK(decide(1050,0,0)==Step::Normal);

    // Each steady jump needs one more tick after the protected interval.
    // Repeated clicks and a second evaluation before send do not restart it.
    f={};f.fallKnown=true;w={};
    f.motion.sample(y,false,950);
    const float arc[]{0,.42f,.333f,.248f,.165f,.083f,.003f,-.076f,-.152f,-.227f,-.302f,-.375f};
    uint64_t last=0,click=1000;
    int releases=0;
    for(unsigned n=0;n<12*10;++n){
        const auto pos=n%12;
        const uint64_t now=1000+50*n;
        const float dy=arc[pos],vy=pos?arc[(pos+1)%12]:0.f;
        f.now=now;f.grounded=!pos;f.fall=dy<0?-dy:0.f;
        f.descending=descending(dy,vy,f.fall);
        y=pos?y+dy:64.f;
        f.motion.sample(y,false,now);
        if(n%3==0)click=now;
        const auto left=last&&last+550>now?last+550-now:0;
        const auto step=w.decide(f,dy,vy,Space::Open,left,click,525,dps);
        if(left){CHECK(step==Step::Cooling);continue;}
        CHECK(step!=Step::Normal&&step!=Step::Expired);
        if(step==Step::Critical){
            CHECK(pos==7&&now-w.readyAt==(releases?50:350));
            CHECK(w.decide(f,dy,vy,Space::Open,0,click,525,dps)==step);
            ++releases;last=now;w={};
        }
    }
    CHECK(releases==10);
    return 0;
}

static int adaptiveWait(){
    Policy dps{200};
    Window w{};Frame f{};f.fallKnown=true;
    auto decide=[&](uint64_t t,float dy,float vy,uint64_t left=0,Space space=Space::Open){
        f.now=t;f.descending=descending(dy,vy,f.fall);
        return w.decide(f,dy,vy,space,left,1000,525,dps);
    };
    f.motion.sample(64,false,950);f.motion.sample(64,false,1000);
    CHECK(decide(1000,0,0)==Step::Rising);
    for(uint64_t t=1001;t<=1050;++t)CHECK(decide(t,0,0)==Step::Rising);
    f.motion.sample(64,false,1050);
    CHECK(decide(1050,0,0)==Step::Normal);
    CHECK(std::string_view(w.release)=="stationary");
    w={};CHECK(decide(1050,0,0,50)==Step::Cooling);
    CHECK(decide(1100,0,0)==Step::Rising);
    CHECK(decide(1100,0,0,0,Space::Web)==Step::Trapped);
    // A real, slow descent or a cleared sprint wins on the second sample.
    f.motion.sample(63.99f,false,1150);f.fall=.01f;
    CHECK(decide(1150,-.01f,-.02f)==Step::Critical);
    w={};f.sprinting=true;
    f.motion.sample(63.9f,true,1200);
    CHECK(decide(1200,-.09f,-.16f)==Step::Sprint);
    f.motion.sample(63.74f,true,1250);
    CHECK(decide(1250,-.16f,-.24f)==Step::Normal);
    CHECK(std::string_view(w.release)=="sprint");
    f.sprinting=false;f.motion.sample(63.5f,false,1300);
    CHECK(decide(1300,-.24f,-.32f)==Step::Critical);
    CHECK(!f.motion.sprintDrops&&!f.motion.flatSamples);
    w={};
    f.motion.sample(63.5f,false,1350);f.motion.sample(63.5f,false,1400);
    CHECK(decide(1400,0,0)==Step::Rising);
    CHECK(decide(1450,0,0)==Step::Normal);
    f.motion.sample(63.5f,false,1600);CHECK(!f.motion.flatSamples);
    return 0;
}

static int sprintAndRecovery(){
    Frame f{};
    f.grounded=true;
    CHECK(!sprintWindow(f,0,-.08f,0));
    f.grounded=false;
    CHECK(!sprintWindow(f,.24f,.16f,0));
    CHECK(!sprintWindow(f,0,0,0));
    CHECK(!sprintWindow(f,.003f,-.076f,51));
    CHECK(sprintWindow(f,.003f,-.076f,50));
    f.descending=true;
    CHECK(sprintWindow(f,-.09f,-.14f,0));
    CHECK(!sprintWindow(f,-.09f,.23f,0));

    SprintPause p{};
    using I=SprintPause::Input;
    CHECK(p.update(1000,1,1,1,false,true,true)==I::Pass);
    CHECK(p.update(1050,1,1,1,true,true,true)==I::Break);
    CHECK(p.update(1051,1,1,1,true,true,true)==I::Walk);
    CHECK(p.update(1100,1,1,1,true,false,true)==I::Walk);
    CHECK(p.update(1150,1,1,1,false,false,true)==I::Resume);
    CHECK(p.update(1151,1,1,1,false,false,true)==I::Pass);
    CHECK(p.update(1200,1,1,1,true,false,true)==I::Walk);
    CHECK(p.update(1250,1,1,1,false,false,true)==I::Pass);
    for(unsigned n=0;n<6;++n){
        CHECK(p.update(1300,1,1,1,true,true,true)==I::Break);
        CHECK(p.update(n==0?1450:1350,n==1?2:1,n==2?2:1,n==3?2:1,false,n==4,n!=5)==I::Pass);
        CHECK(!p.active());
    }
    CHECK(p.update(1400,1,1,1,true,true,true)==I::Break);
    CHECK(p.update(1450,1,1,1,true,false,false)==I::Walk);
    CHECK(p.update(1500,1,1,1,false,false,true)==I::Pass);

    History history;
    history.note(1,0,1000);history.note(1,2,1078);
    const auto hit=history.read(1);
    for(unsigned dt=0;dt<700;++dt)
        CHECK(remaining(1000+dt,hit,0)==(dt<550?550-dt:0));
    CHECK(remaining(1550,hit,1)==50);
    CHECK(remaining(1550,hit,-1)==0);
    CHECK(remaining(1350,history.read(2),0)==0);
    for(unsigned id=2;id<48;++id)history.note(id,2,1300);
    CHECK(remaining(1500,history.read(1),0)==50);
    Pending q;
    q.arm({1,42,3,2},1000);q.window.readyAt=1170;
    q.arm({1,42,3,2},1200);
    CHECK(q.window.readyAt==1170&&q.created==1000&&q.clicked==1200);
    CHECK(q.current(1200+clickLifetime-1)&&!q.current(1200+clickLifetime));
    CHECK(q.track(false,1200)&&q.track(true,1299)&&!q.missing);
    CHECK(q.track(false,1300)&&!q.track(true,1410));
    CHECK(!q.track(false,1420));
    q.arm({2,42,4,2},1500);
    CHECK(!q.window.readyAt&&q.created==1500);
    CHECK(!q.target.matches({2,42,4,1})&&!q.target.matches({2,42,3,2}));
    // A cached non-sprint state cannot turn a previous drop into a critical.
    Window w{};
    Policy policy{200};policy.pauseSprint=true;
    f={};f.fallKnown=true;f.fall=.09f;f.descending=true;f.sprinting=true;
    f.motion.sample(64,true,1450);f.motion.sample(63.95f,true,1500);
    f.now=1500;
    CHECK(w.decide(f,-.05f,-.12f,Space::Open,50,1300,525,policy)==Step::Cooling);
    f.now=1550;f.motion.sample(63.82f,true,1550);
    CHECK(w.decide(f,-.13f,-.18f,Space::Open,0,1300,525,policy)==Step::Sprint);
    f.sprinting=false;
    CHECK(w.decide(f,-.13f,-.18f,Space::Open,0,1300,525,policy)==Step::Sprint);
    f.now=1600;f.motion.sample(63.64f,false,1600);
    CHECK(w.decide(f,-.18f,-.24f,Space::Open,0,1300,525,policy)==Step::Critical);
    return 0;
}

// No repeat input during recovery. Descent begins after the old click deadline.
static int lateDescent(){
    for(const unsigned wait:{200u,250u}){
        Pending click;
        click.arm({1,42,3,2},1000);
        Frame f{};
        Policy policy{wait};
        policy.jumpHeld=true;
        const auto step=[&](uint64_t time,float y,float vy,unsigned left){
            f.now=time;
            f.motion.sample(y,false,time);
            f.descending=vy<0;
            f.fallKnown=true;
            f.fall=vy<0?.08f:0.f;
            return click.window.decide(f,f.motion.dy,vy,Space::Open,left,click.clicked,clickLifetime,policy);
        };
        CHECK(step(1000,64,0,550)==Step::Cooling);
        CHECK(step(1500,64.1f,.2f,50)==Step::Cooling);
        CHECK(step(1550,64.3f,.14f,0)==Step::Rising);
        CHECK(step(1600,64.4f,.08f,0)==Step::Rising);
        CHECK(step(1650,64.45f,.04f,0)==Step::Rising);
        CHECK(click.current(1700));
        CHECK(step(1700,64.38f,-.07f,0)==Step::Critical);
        CHECK(click.current(1000+recoveryMs+wait));
        CHECK(!click.current(1000+clickLifetime));
    }
    return 0;
}
int main(){
    CHECK(lateDescent()==0);
    CHECK(smartTiming()==0);
    CHECK(jumpRhythm()==0);
    CHECK(adaptiveWait()==0);
    CHECK(sprintAndRecovery()==0);
    Window w{};
    Frame f{};f.now=1000;f.grounded=true;
    float dy=0,vy=0;
    auto decide=[&](Space zone=Space::Open,uint64_t cooldown=0){
        f.descending=descending(dy,vy,f.fall);
        return w.decide(f,dy,vy,zone,cooldown,1000,900);
    };
    auto move=[&](uint64_t t,float y,float velocity,bool sprint=false){
        f.now=t;f.motion.sample(y,sprint,t);dy=f.motion.dy;vy=velocity;
    };
    move(1000,64,0);dy=0;
    CHECK(decide()==Step::Normal);
    f.now=1250;CHECK(decide()==Step::Normal);
    w={};
    f.grounded=false;move(1300,64.4f,.3f);CHECK(decide()==Step::Rising);
    move(1350,64.6f,.2f);CHECK(decide()==Step::Rising);
    move(1400,64.7f,-.02f);CHECK(decide()==Step::Rising);
    f.fallKnown=true;f.fall=.05f;
    move(1450,64.65f,-.1f);CHECK(decide(Space::Open,1)==Step::Cooling);
    CHECK(decide()==Step::Critical);
    // A second knockback invalidates the previous drop without an intermediate landing.
    vy=.33f;CHECK(decide()==Step::Normal);
    CHECK(!w.confirm(f,dy,vy,Space::Open));
    vy=-.1f;CHECK(decide()==Step::Rising);
    CHECK(!w.confirm(f,dy,vy,Space::Open));
    move(1500,65,.2f);CHECK(decide()==Step::Rising);
    move(1550,65.2f,.1f);CHECK(decide()==Step::Rising);
    move(1600,65.1f,-.1f,true);CHECK(decide()==Step::Sprint);
    move(1650,65,-.1f);CHECK(decide()==Step::Critical);
    CHECK(w.confirm(f,dy,vy,Space::Open));
    f.now=1800;CHECK(!w.confirm(f,dy,vy,Space::Open));
    CHECK(decide()==Step::Normal);
    f.now=1900;CHECK(decide()==Step::Expired);
    w={};f={};f.grounded=true;
    move(1000,64,0);dy=0;CHECK(decide(Space::Web)==Step::Trapped);
    f.now=1124;CHECK(decide(Space::Web)==Step::Trapped);
    f.now=1150;CHECK(decide(Space::Web,25)==Step::Cooling);
    CHECK(decide(Space::Web)==Step::Normal);
    CHECK(decide(Space::Open)==Step::Normal);
    CHECK(decide(Space::Ceiling)==Step::Trapped);
    f.now=1300;CHECK(decide(Space::Ceiling)==Step::Normal);
    CHECK(!w.confirm(f,dy,vy,Space::Ceiling));
    f.now=1700;CHECK(decide(Space::Unknown)==Step::Normal);
    w={};f={};move(1000,64,0);f.fallKnown=true;f.fall=.0005f;
    move(1050,63.9995f,-.0005f);
    CHECK(decide(Space::Open)==Step::Rising);
    CHECK(decide(Space::Web)==Step::Critical);
    f.fall=0;CHECK(decide(Space::Web)==Step::Trapped);
    move(1100,64.2f,.1f);CHECK(decide(Space::Web)==Step::Trapped);
    move(1150,64.1f,-.1f);f.fall=.1f;
    CHECK(decide(Space::Web)==Step::Critical);
    float lo[]{-.1f,64.f,.3f},hi[]{.5f,65.8f,.9f};
    CHECK(space(lo,hi,[](int x,int y,int){return x==-1&&y==65?Cell::Web:Cell::Free;})==Space::Web);
    CHECK(space(lo,hi,[](int,int y,int){return y==66?Cell::Solid:Cell::Free;})==Space::Ceiling);
    CHECK(space(lo,hi,[](int,int,int){return Cell::Unknown;})==Space::Unknown);
    CHECK(web("minecraft:web")&&web("cobweb")&&!web("webbing"));
    std::puts("Crit Helper manual jumps, airborne resets, cooldown, webs and ceilings passed");
}
