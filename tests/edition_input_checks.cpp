// Exercise the shared outgoing dispatcher, including subscribers that rewrite or cancel input.
#include "game_edition_faker.hpp"
#include "edition_touch_controls.hpp"
#include <array>
#include <cstdio>
#include <limits>
using namespace game;
static int id=0x90,sent=0,mode=-1,observed=-1,model=-1;
static std::array<unsigned char,0x100> sentPacket{};
static int packetId(uintptr_t){return id;}
static void original(void*,void* p){++sent;std::memcpy(sentPacket.data(),p,sentPacket.size());
    mode=*reinterpret_cast<int*>(static_cast<unsigned char*>(p)+0x98);
    model=*reinterpret_cast<int*>(static_cast<unsigned char*>(p)+0xa0);}
static void gamepad(uintptr_t p){
    *reinterpret_cast<int*>(p+0x98)=3;
    *reinterpret_cast<uint8_t*>(p+0x8b)&=0xfe;
}
static void motion(uintptr_t p){observed=*reinterpret_cast<int*>(p+0x98);}
static bool cancel(uintptr_t){return true;}
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"Edition input check %d: %s\n",__LINE__,#x);return 1;}}while(false)
static int LocalTouchChecks(){
    using namespace nickel::edition;
    for(bool active:{false,true})for(bool local:{false,true})for(bool known:{false,true})
    for(int source=0;source<=8;++source)for(int hand:{0,1})for(int kind:{-1,0,1,2,3,4,99}){
        const bool quiet=active&&local&&known&&source==4&&hand==0&&kind==3;
        CHECK(airAttack(active,local,known,uint8_t(source),uint8_t(hand),kind)==quiet);
    }
    for(uintptr_t caller:{0x2106c58u,0x2107095u,0x2107c14u}){
        CHECK(edition71::AttackSite(caller));
        CHECK(!edition71::AttackSite(caller+1)&&!edition71::AttackSite(caller-1));
    }
    CHECK(!edition71::AttackSite(0x37b1372u)&&!edition71::AttackSite(0u));
    StickTravel motion{};
    const Stick forward{0,1},right{-1,0},back{0,-1};
    const auto first=motion.update(forward,0);
    CHECK(first.z>0&&first.z<1&&first.x==0);
    const auto mid=motion.update(forward,60);
    CHECK(mid.z>first.z&&mid.z<1&&mid.x==0);
    CHECK(sameStick(motion.update(forward,120),forward));
    CHECK(sameStick(motion.update(right,130),forward));
    const auto diagonal=motion.update(right,190);
    CHECK(diagonal.x<0&&diagonal.z>0&&magnitude(diagonal)<=1.f);
    CHECK(sameStick(motion.update(right,250),right));
    CHECK(motion.update({},251).idle());
    CHECK(sameStick(motion.update(forward,260),first));
    CHECK(motion.update(back,280).z<0);
    CHECK(sameStick(motion.update(forward,600),first));
    CHECK(motion.update({INFINITY,1},605).idle());
    CHECK(sameStick(motion.update(forward,20),first));
    CHECK(sameStick(steer({0,.3f},forward,diagonal),scale(diagonal,.3f)));
    CHECK(steer({},forward,diagonal).idle());
    CHECK(sameStick(steer(back,forward,diagonal),back));
    CHECK(sameStick(steer(forward,{},diagonal),forward));
    for(int i=1;i<200;++i){
        const auto v=motion.update({float(i%3-1),float((i/3)%3-1)},1000+17*i);
        CHECK(v.valid()&&magnitude(v)<=1.00001f);
    }
    TapCrouch latch{};
    const uint32_t others=0x5a5a5a5a&~kSneakHeld;
    CHECK(latch.sample(false,true)==CrouchChange::None);
    CHECK(latch.sample(true,true)==CrouchChange::None);
    CHECK(latch.sample(true,false)==CrouchChange::None);
    for(int tick=0;tick<4;++tick)CHECK(latch.sample(true,true)==CrouchChange::None);
    // Replay the game's release clearing bits 0 and 21 before the next simulation.
    for(int tick=0;tick<100;++tick){
        const auto change=latch.sample(true,false);
        CHECK(change==CrouchChange::Hold);
        CHECK(TapCrouch::apply(others,change)==(others|kSneakHeld));
        CHECK(TapCrouch::apply(others|kSneakHeld,change)==(others|kSneakHeld));
    }
    CHECK(latch.sample(true,true)==CrouchChange::None);
    CHECK(latch.sample(true,false)==CrouchChange::None&&!latch.latched);
    CHECK(latch.sample(true,true)==CrouchChange::None);
    CHECK(latch.sample(true,false)==CrouchChange::Hold);
    CHECK(TapCrouch::apply(others|kSneakHeld,latch.sample(false,false))==others);
    CHECK(!latch.owned&&!latch.latched);
    CHECK(latch.sample(false,false)==CrouchChange::None);
    CHECK(latch.sample(true,false)==CrouchChange::None);
    CHECK(latch.sample(true,true)==CrouchChange::None);
    CHECK(latch.sample(true,false)==CrouchChange::Hold);
    CHECK(latch.sample(false,true)==CrouchChange::None);
    CHECK(!latch.owned&&!latch.latched);
    CHECK(keyboardStick((1u<<13)|(1u<<14)).idle());
    CHECK(sameStick(keyboardStick(1u<<13),forward));
    CHECK(sameStick(keyboardStick(1u<<16),right));
    CHECK(std::abs(magnitude(keyboardStick((1u<<16)|(1u<<13)))-1.f)<.00001f);
    const StickSample sample{forward,diagonal,1000,7};
    Stick mv{0,.3f},raw=forward;
    CHECK(!sample.adjust(mv,raw,1000,8));
    CHECK(!sample.adjust(mv,raw,1101,7));
    CHECK(!sample.adjust(mv,raw,999,7));
    CHECK(sample.adjust(mv,raw,1001,7));
    CHECK(sameStick(mv,scale(diagonal,.3f))&&sameStick(raw,diagonal));
    CHECK(!sample.adjust(mv,raw,1001,7));
    mv=back;raw=forward;
    CHECK(!sample.adjust(mv,raw,1001,7));
    mv={};
    CHECK(!sample.adjust(mv,raw,1001,7));
    return 0;
}
// Use the packet layout independently of the production constants and compare every byte.
static int TouchMovementChecks(){
    auto& s=EditionFaker();
    s.enabled=true;s.touch=true;s.state=1;id=0x90;
    gameSendOriginal=original;sendEditionInput=EditionInput;
    using Bytes=std::array<unsigned char,0x100>;
    using Pair=std::array<float,2>;
    const uint64_t table[]={0,reinterpret_cast<uint64_t>(&packetId)};
    const auto put=[](Bytes& b,size_t at,const auto& value){std::memcpy(b.data()+at,&value,sizeof(value));};
    constexpr uint64_t directions=(0x3full<<10)|(3ull<<51);
    constexpr uint64_t other=(1ull<<3)|(1ull<<6)|(1ull<<8)|(1ull<<20)|(1ull<<24)|(1ull<<25)|
                             (1ull<<31)|(1ull<<49)|(1ull<<50)|(1ull<<61)|(1ull<<63);
    constexpr float diag=0.70710677f;
    struct Example{Pair move,raw,want;};
    const Example samples[]={
        {{0,1},{0,1},{0,1}}, {{-diag,diag},{-diag,diag},{-diag,diag}},
        {{0,.3f},{0,1},{0,1}}, {{-.3f*diag,.3f*diag},{-diag,diag},{-diag,diag}},
        {{.2f,-.5f},{0,0},{.2f,-.5f}}, {{0,0},{0,0},{0,0}},
        {{0,0},{0,1},{0,0}}, {{0,1},{std::numeric_limits<float>::quiet_NaN(),0},{0,1}}
    };
    for(const auto& platform:nickel::edition::kPlatforms)
    for(int selected:{0,1})for(int sourceModel:{0,1,2})
    for(const auto& sample:samples)for(int initial:{1,2,3})for(bool touch:{false,true}){
        s.reported=&platform;s.touch=touch;
        s.interaction=nickel::edition::InteractionFor(selected==1?"Crosshair":"Touch");
        alignas(16) Bytes b{};b.fill(0x35);
        put(b,0,reinterpret_cast<uintptr_t>(table));
        put(b,0x5c,Pair{0.25f,0.5f});put(b,0x64,sample.move);put(b,0x80,sample.raw);
        put(b,0x88,directions|other);put(b,0x98,initial);put(b,0x9c,2);put(b,0xa0,sourceModel);
        auto expected=b;
        if(touch){
            put(expected,0x5c,sample.want);put(expected,0x88,other);
            put(expected,0x98,2);put(expected,0xa0,selected);
        }
        GameSendDispatch(nullptr,b.data());
        CHECK(sentPacket==expected);
        GameSendDispatch(nullptr,b.data());
        CHECK(sentPacket==expected);
        if(touch){
            s.interaction=nickel::edition::InteractionFor(selected==1?"Touch":"Crosshair");
            put(expected,0xa0,1-selected);
            GameSendDispatch(nullptr,b.data());
            CHECK(sentPacket==expected);
        }
    }
    alignas(16) Bytes b{};
    put(b,0,reinterpret_cast<uintptr_t>(table));
    put(b,0x64,Pair{1,0});put(b,0x80,Pair{1,0});put(b,0x88,directions|other);
    put(b,0x98,1);put(b,0x9c,2);
    const auto unchanged=b;
    s.touch=true;s.reported=nullptr;GameSendDispatch(nullptr,b.data());CHECK(unchanged==sentPacket);
    s.reported=&nickel::edition::kDefaultPlatform;
    s.enabled=false;GameSendDispatch(nullptr,b.data());CHECK(unchanged==sentPacket);
    s.enabled=true;id=0x13;GameSendDispatch(nullptr,b.data());CHECK(unchanged==sentPacket);
    id=0x90;sendUtility=cancel;const int before=sent;
    GameSendDispatch(nullptr,b.data());CHECK(sent==before&&b==unchanged);sendUtility=nullptr;
    // A non-screen mode retains its own movement and interaction rules.
    put(b,0x9c,4);put(b,0x98,2);const auto vr=b;
    GameSendDispatch(nullptr,b.data());CHECK(vr==sentPacket);
    s.localControls=nickel::edition::kSmoothStick;s.playing=true;
    s.interaction=nickel::edition::Interaction::Crosshair;
    s.publishStick({{1,0},{.75f,0},GetTickCount64(),faultWorld});
    b=unchanged;
    auto wanted=b;
    put(wanted,0x5c,Pair{.75f,0});put(wanted,0x64,Pair{.75f,0});put(wanted,0x80,Pair{.75f,0});
    put(wanted,0x88,other);put(wanted,0x98,2);put(wanted,0xa0,1);
    GameSendDispatch(nullptr,b.data());CHECK(sentPacket==wanted);
    s.localControls=0;s.playing=false;
    return 0;
}
struct UiSettings{int distance=76,profile=0,arm=37;};
struct UiOutput{int distance=-1,profile=-1;bool include=false;};
static bool uiSeen=false;
static void uiOriginal(void* self,void* json,bool include){
    const auto& input=*static_cast<const UiSettings*>(self);
    auto& output=*static_cast<UiOutput*>(json);
    const auto& s=EditionFaker();
    uiSeen=editionLoginSettings;output.include=include;
    output.distance=nickel::edition::ClaimInteger(edition71::kMaxViewDistanceReturn,input.distance,s.enabled,s.touch,editionLoginSettings);
    if(include)output.profile=nickel::edition::ClaimInteger(edition71::kUiProfileReturn,input.profile,s.enabled,s.touch,editionLoginSettings);
}
static void uiFault(void*,void*,bool){RaiseException(0xe0001234,0,0,nullptr);}
static bool guardUi(bool previous){
    editionLoginSettings=previous;
    __try{EditionSerializeUi(edition71::kUiLoginReturn,nullptr,nullptr,true);}
    __except(EXCEPTION_EXECUTE_HANDLER){return editionLoginSettings==previous;}
    return false;
}
static int UiScopeChecks(){
    auto& s=EditionFaker();editionUiOriginal=uiOriginal;
    for(bool enabled:{false,true})for(bool touch:{false,true})for(bool include:{false,true})
    for(bool previous:{false,true})for(uintptr_t caller:{uintptr_t(edition71::kUiLoginReturn),uintptr_t(edition71::kUiLoginReturn+1)}){
        s.enabled=enabled;s.touch=touch;editionLoginSettings=previous;
        const UiSettings input{};const UiSettings snapshot=input;UiOutput output{};
        EditionSerializeUi(caller,const_cast<UiSettings*>(&input),&output,include);
        const bool login=enabled&&caller==edition71::kUiLoginReturn;
        CHECK(uiSeen==login&&editionLoginSettings==previous);
        CHECK(output.include==include&&output.distance==(login?22:input.distance));
        CHECK(output.profile==(include?(login?1:input.profile):-1));
        CHECK(std::memcmp(&input,&snapshot,sizeof(input))==0);
    }
    s.enabled=true;editionUiOriginal=uiFault;
    CHECK(guardUi(false));CHECK(guardUi(true));
    editionLoginSettings=false;editionUiOriginal=nullptr;
    return 0;
}
static uint8_t boolSent=0;
static void* fakeBoolean(void* self,uint8_t value){boolSent=value;return self;}
static int BooleanDetourChecks(){
    // A real x64 caller exercises _ReturnAddress and the byte-valued trampoline ABI.
    uint8_t stub[]={0x48,0x83,0xec,0x28,0x48,0xb8,0,0,0,0,0,0,0,0,
                    0xff,0xd0,0x48,0x83,0xc4,0x28,0xc3};
    auto* code=static_cast<uint8_t*>(VirtualAlloc(nullptr,sizeof(stub),MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));
    CHECK(code!=nullptr);
    const uintptr_t target=reinterpret_cast<uintptr_t>(&EditionBoolean);
    std::memcpy(stub+6,&target,8);
    std::memcpy(code,stub,sizeof(stub));
    FlushInstructionCache(GetCurrentProcess(),code,sizeof(stub));
    using Call=void*(*)(void*,uint8_t);
    const auto call=reinterpret_cast<Call>(code);
    auto& s=EditionFaker();
    editionBoolOriginal=fakeBoolean;
    int cookie{};
    for(bool on:{false,true})for(bool touch:{false,true})for(bool site:{false,true})
    for(uint8_t input:{uint8_t(0),uint8_t(1),uint8_t(0x7f),uint8_t(0xff)}){
        s.enabled=on;s.touch=touch;
        const auto caller=site?edition71::kEditorCapableReturn:edition71::kEditorCapableReturn+1;
        s.image=reinterpret_cast<uintptr_t>(code+16)-caller;
        CHECK(call(&cookie,input)==&cookie);
        CHECK(boolSent==((on&&site)?0:input));
    }
    CHECK(VirtualFree(code,0,MEM_RELEASE)!=0);
    s.image=0;editionBoolOriginal=nullptr;
    return 0;
}
// Only the model field of the shared string constructor belongs to this module.
static int SharedModelChecks(){
    auto& s=EditionFaker();
    const auto* original=s.selected.load();
    int untouched{};
    for(const auto& platform:nickel::edition::kPlatforms){
        s.selected=&platform;
        for(bool on:{false,true})for(int state:{-2,-1,0,1}){
            s.state=state;
            s.enabled=on;
            const auto before=s.models.load();
            CHECK(EditionModelInput(kGuestNameReturn,&untouched)==&untouched);
            CHECK(EditionModelInput(edition71::kDeviceModelReturn-1,&untouched)==&untouched);
            CHECK(EditionModelInput(UINTPTR_MAX,&untouched)==&untouched);
            const void* expected=on&&state==1?static_cast<const void*>(&platform.model):&untouched;
            CHECK(EditionModelInput(edition71::kDeviceModelReturn,&untouched)==expected);
            CHECK(s.models.load()==before+unsigned(on&&state==1));
        }
    }
    s.selected=original;s.enabled=false;s.state=0;s.models=0;
    return 0;
}
int main(){
    CHECK(SharedModelChecks()==0);
    CHECK(LocalTouchChecks()==0);
    CHECK(BooleanDetourChecks()==0);
    CHECK(UiScopeChecks()==0);
    auto& s=EditionFaker();
    s.enabled=true;s.touch=true;s.state=1;
    s.reported=&nickel::edition::kDefaultPlatform;
    alignas(16) std::array<unsigned char,0x100> bytes{};
    bytes.fill(0x5a);
    const uint64_t table[]={0,reinterpret_cast<uint64_t>(&packetId)};
    *reinterpret_cast<const uint64_t**>(bytes.data())=table;
    const auto set=[&](int value){
        *reinterpret_cast<int*>(bytes.data()+0x98)=value;
        *reinterpret_cast<int*>(bytes.data()+0xa0)=1;
    };
    // The earlier subscriber overwrites the mode and clears bit 24 before final dispatch.
    set(1);bytes[0x8b]=0x5b;
    gameSendOriginal=original;sendEditionInput=EditionInput;
    observeCritMotion=motion;sendCombat=gamepad;
    GameSendDispatch(nullptr,bytes.data());
    CHECK(sent==1&&mode==2&&model==1&&observed==3&&s.packets==1);
    CHECK(sentPacket[0x8b]==0x5b);
    sendCombat=nullptr;
    sendUtility=cancel;
    set(1);bytes[0x8b]=0x5a;
    const auto cancelled=bytes;
    GameSendDispatch(nullptr,bytes.data());
    CHECK(sent==1&&s.packets==1&&bytes==cancelled);
    sendUtility=nullptr;
    for(const auto& platform:nickel::edition::kPlatforms)
    for(bool enabled:{false,true})for(bool touch:{false,true})for(int state:{-1,0,1})
    for(int packet:{0x90,0x13,0x1e,0x73})for(int interaction:{0,1,2,3,17})
    for(int input:{1,2,3})for(int flags:{0x00,0x01,0x5a,0xfe,0xff}){
        s.reported=&platform;
        s.enabled=enabled;s.touch=touch;s.state=state;id=packet;
        set(input);*reinterpret_cast<int*>(bytes.data()+0xa0)=interaction;
        bytes[0x8b]=static_cast<unsigned char>(flags);
        auto expected=bytes;
        if(enabled&&state==1&&packet==0x90){
            if(platform.mobile())expected[0x8b]|=1; // First flags word at +0x88, little-endian bit 24.
            if(touch)expected[0x98]=2;
        }
        const int beforeSend=sent;
        GameSendDispatch(nullptr,bytes.data());
        CHECK(sent==beforeSend+1&&sentPacket==expected&&model==interaction);
    }
    s.reported=&nickel::edition::kDefaultPlatform;
    s.enabled=true;s.touch=true;s.state=1;id=0x90;set(2);
    bytes[0x8b]=0;
    *reinterpret_cast<int*>(bytes.data()+0xa0)=0;
    const auto before=s.packets.load();
    GameSendDispatch(nullptr,bytes.data());
    CHECK(mode==2&&s.packets==before&&sentPacket[0x8b]==1);
    // A pending selection must not change the controls for the current connection.
    s.sendReady=true;
    s.selected=&nickel::edition::PlatformFor("iOS");
    for(const char* name : {"Windows","Xbox","PlayStation","Nintendo Switch"}){
        s.reported=&nickel::edition::PlatformFor(name);
        set(3);bytes[0x8b]=0;
        GameSendDispatch(nullptr,bytes.data());
        CHECK(mode==2&&sentPacket[0x8b]==0);
        CHECK(!std::strcmp(EditionFakerStatus(),"Reconnect to apply platform"));
    }
    s.reported=s.selected.load();
    CHECK(!std::strcmp(EditionFakerStatus(),"Platform used on last connection"));
    s.selected=&nickel::edition::PlatformFor("Xbox");
    set(1);GameSendDispatch(nullptr,bytes.data());
    CHECK(mode==2&&sentPacket[0x8b]==1);
    s.reported=s.selected.load();
    s.sendReady=false;
    CHECK(!std::strcmp(EditionFakerStatus(),"Touch input unavailable"));
    s.touch=false;
    CHECK(!std::strcmp(EditionFakerStatus(),"Platform used on last connection"));
    s.touch=true;
    sendEditionInput=nullptr;set(1);bytes[0x8b]=0;
    GameSendDispatch(nullptr,bytes.data());CHECK(mode==1&&sentPacket[0x8b]==0);
    CHECK(TouchMovementChecks()==0);
    std::puts("Edition input dispatch passed: touch movement, interaction, flags, ordering and cancellation");
}
