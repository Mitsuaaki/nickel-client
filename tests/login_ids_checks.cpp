// Exercise per-connection ID rotation through the existing guest string and setup dispatchers.
#include "game_guest_join.hpp"
namespace login_id_test {inline uintptr_t image=0;inline uint32_t size=0;inline bool versionValid=true;}
namespace game {
inline bool LoginIdTestSupported(uintptr_t* image,uint32_t* size){
    *image=login_id_test::image;*size=login_id_test::size;return *image!=0;
}
inline bool LoginIdTestVersion(HMODULE,uint16_t* version){
    const uint16_t known[]={1,26,71,1};std::memcpy(version,known,sizeof(known));
    return login_id_test::versionValid;
}
}
// Supply isolated verified code without starting a game or an account session.
#define Supported LoginIdTestSupported
#define GameVersion LoginIdTestVersion
#include "game_login_ids.hpp"
#undef GameVersion
#undef Supported
#include <iostream>
#include <limits>
using namespace game;
using namespace nickel::login_ids;
#define CHECK(x) do{if(!(x)){std::cerr<<"Login IDs check "<<__LINE__<<": " #x "\n";return 1;}}while(false)

static void* CopyString(void* self,const void* source){*static_cast<std::string*>(self)=*static_cast<const std::string*>(source);return self;}
static void* CopyInteger(void* self,int64_t value){*static_cast<int64_t*>(self)=value;return self;}
static std::shared_ptr<const Profile> profileAtNativeSetup;
static void* __fastcall NativeSetup(void*,void* result,void*){profileAtNativeSetup=std::atomic_load(&LoginIds().profile);return result;}
struct Caller {
    uint8_t* code{};
    explicit Caller(uintptr_t target){
        uint8_t bytes[]={0x48,0x83,0xec,0x28,0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xd0,0x48,0x83,0xc4,0x28,0xc3};
        std::memcpy(bytes+6,&target,8);
        code=static_cast<uint8_t*>(VirtualAlloc(nullptr,sizeof(bytes),MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
        if(code){std::memcpy(code,bytes,sizeof(bytes));DWORD old{};
            if(!VirtualProtect(code,sizeof(bytes),PAGE_EXECUTE_READ,&old)){VirtualFree(code,0,MEM_RELEASE);code=nullptr;}
            else FlushInstructionCache(GetCurrentProcess(),code,sizeof(bytes));}
    }
    ~Caller(){if(code)VirtualFree(code,0,MEM_RELEASE);}
    uintptr_t Image(uintptr_t caller)const{return reinterpret_cast<uintptr_t>(code+16)-caller;}
};
static bool ValidUuid(const std::string& value){
    if(value.size()!=36||value[14]!='4'||std::string("89ab").find(value[19])==std::string::npos)return false;
    for(size_t i=0;i<36;++i){const bool dash=i==8||i==13||i==18||i==23;
        if(dash?value[i]!='-':std::string("0123456789abcdef").find(value[i])==std::string::npos)return false;}
    return true;
}
int main(){
    static_assert(sizeof(std::string)==32,"Match the game's release string ABI");
    Entropy entropy{};for(size_t i=0;i<entropy.size();++i)entropy[i]=static_cast<uint8_t>(i+8);
    auto profile=std::make_shared<const Profile>(Profile::From(entropy,31));
    CHECK(ValidUuid(profile->device)&&ValidUuid(profile->selfSigned)&&ValidUuid(profile->uuid));
    CHECK(profile->device!=profile->selfSigned&&profile->uuid!=profile->selfSigned&&profile->clientRandom>UINT32_MAX);
    CHECK(Profile::From(Entropy{},31).clientRandom==1);
    entropy.fill(0xff);CHECK(Profile::From(entropy,31).clientRandom==std::numeric_limits<int64_t>::max());
    for(unsigned mask=0;mask<32;++mask){const auto p=Profile::From(entropy,mask);
        CHECK(bool(p.String(kDeviceReturn,false))==bool(mask&kDevice));
        CHECK(bool(p.String(kSelfSignedReturn,false))==bool(mask&kSelfSigned));
        CHECK(!p.String(kUuidReturn,false));CHECK(bool(p.String(kUuidReturn,true))==bool(mask&kUuid));
        CHECK(!p.String(kUuidReturn+1,true));}
    auto& ids=LoginIds();std::atomic_store(&ids.profile,profile);
    const std::string original="original client ID";
    CHECK(LoginIdString(kUuidReturn,&original,false)==&original);
    CHECK(LoginIdString(kUuidReturn,&original,true)==&profile->uuid);
    const void* pinned=LoginIdString(kDeviceReturn,&original,false);
    const auto expected=profile->device;
    std::atomic_store(&ids.profile,std::shared_ptr<const Profile>{});profile.reset();
    CHECK(*static_cast<const std::string*>(pinned)==expected);

    profile=std::make_shared<const Profile>(Profile::From(entropy,31));std::atomic_store(&ids.profile,profile);
    Caller stringCaller(reinterpret_cast<uintptr_t>(GuestNameString));CHECK(stringCaller.code);
    guestNameStringOriginal=CopyString;guestStringIdInput=LoginIdStringGuarded;
    const auto callString=reinterpret_cast<void*(*)(void*,const void*)>(stringCaller.code);
    for(auto site:{kDeviceReturn,kSelfSignedReturn,kModelReturn}){
        guestNameImage=stringCaller.Image(site);std::string output;
        CHECK(callString(&output,&original)==&output&&output==*profile->String(site,false));
        guestNameImage=stringCaller.Image(site+1);callString(&output,&original);CHECK(output==original);
    }
    Caller intCaller(reinterpret_cast<uintptr_t>(LoginIdInt64));CHECK(intCaller.code);
    loginIdInt64Original=CopyInteger;ids.image=intCaller.Image(kClientRandomReturn);
    const auto callInteger=reinterpret_cast<void*(*)(void*,int64_t)>(intCaller.code);
    constexpr int64_t source=0x71234567deadbeefll;int64_t output=0;
    CHECK(callInteger(&output,source)==&output&&output==profile->clientRandom);
    ids.image=intCaller.Image(kClientRandomReturn+1);callInteger(&output,source);CHECK(output==source);
    std::atomic_store(&ids.profile,std::shared_ptr<const Profile>{});

    // Install the exact short native int64 constructor and verify its JSON type and full-width value.
    const auto& ctor=login_ids71::kProbes.front();
    auto* native=static_cast<uint8_t*>(VirtualAlloc(nullptr,32,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));CHECK(native);
    std::memset(native,0xcc,32);std::memcpy(native,ctor.bytes.data(),ctor.size);
    FlushInstructionCache(GetCurrentProcess(),native,32);
    Caller nativeCaller(reinterpret_cast<uintptr_t>(native));CHECK(nativeCaller.code);
    CHECK(MH_Initialize()==MH_OK);
    CHECK(MH_CreateHook(native,reinterpret_cast<void*>(LoginIdInt64),reinterpret_cast<void**>(&loginIdInt64Original))==MH_OK);
    CHECK(MH_EnableHook(native)==MH_OK);
    ids.image=nativeCaller.Image(kClientRandomReturn);std::atomic_store(&ids.profile,profile);
    struct JsonInteger {int64_t value=0;uint8_t type=0;uint8_t pad[7]{};} json;
    const auto nativeInteger=reinterpret_cast<void*(*)(void*,int64_t)>(nativeCaller.code);
    CHECK(nativeInteger(&json,source)==&json&&json.type==1&&json.value==profile->clientRandom);
    CHECK(MH_DisableHook(native)==MH_OK&&MH_RemoveHook(native)==MH_OK&&MH_Uninitialize()==MH_OK);
    VirtualFree(native,0,MEM_RELEASE);

    const uint32_t fixtureSize=0x9a79000;
    auto* fixture=static_cast<uint8_t*>(VirtualAlloc(nullptr,fixtureSize,MEM_COMMIT|MEM_RESERVE,PAGE_EXECUTE_READWRITE));CHECK(fixture);
    for(const auto& probe:login_ids71::kProbes)std::memcpy(fixture+probe.rva,probe.bytes.data(),probe.size);
    for(const auto& probe:guest_account71::kProbes)std::memcpy(fixture+probe.rva,probe.bytes.data(),probe.size);
    for(const auto& probe:kGuestNameProbes)std::memcpy(fixture+probe.rva,probe.bytes,probe.length);
    std::memcpy(fixture+nickel::guest::kSetup,nickel::guest::kSetupPrologue.data(),nickel::guest::kSetupPrologue.size());
    std::memcpy(fixture+nickel::guest::kSelfSignedBranch,nickel::guest::kSelfSignedCheck.data(),nickel::guest::kSelfSignedCheck.size());
    login_id_test::image=reinterpret_cast<uintptr_t>(fixture);login_id_test::size=fixtureSize;ids.state=0;
    CHECK(MH_Initialize()==MH_OK);
    CHECK(InstallGuestName(login_id_test::image,fixtureSize,nullptr));
    CHECK(fixture[0x1560]==0xe9);
    CHECK(LoginIdsSharedReady(login_id_test::image,fixtureSize,nullptr));
    CHECK(!LoginIdsSharedReady(login_id_test::image+0x1000,fixtureSize,nullptr));
    login_id_test::versionValid=false;CHECK(!InstallLoginIds(nullptr));ids.state=0;login_id_test::versionValid=true;
    const auto& deviceProbe=login_ids71::kProbes[3];fixture[deviceProbe.rva]^=1;
    CHECK(!InstallLoginIds(nullptr));ids.state=0;fixture[deviceProbe.rva]^=1;
    CHECK(InstallLoginIds(nullptr)&&ids.state==1);
    CHECK(guestStringIdInput.load()==LoginIdStringGuarded&&connectionBeginCallback.load()==LoginIdsConnect);
    CHECK(InstallLoginIds(nullptr)&&MH_EnableHook(fixture+kJsonInt64)==MH_ERROR_ENABLED);
    ConfigureLoginIds(true,31,nullptr);CHECK(std::atomic_load(&ids.profile));
    guestSelfSigned=false;guestSetupOriginal=NativeSetup;
    auto previous=std::atomic_load(&ids.profile);const auto count=ids.connections.load();
    for(unsigned attempt=0;attempt<3;++attempt){int result=0;
        CHECK(GuestSetup(reinterpret_cast<void*>(0x10a0),&result,nullptr)==&result);
        const auto current=std::atomic_load(&ids.profile);CHECK(current&&current==profileAtNativeSetup&&current->fields==31);
        CHECK(current->device!=previous->device&&current->selfSigned!=previous->selfSigned);
        CHECK(current->uuid!=previous->uuid&&current->clientRandom!=previous->clientRandom);
        CHECK(LoginIdInteger(kClientRandomReturn,source)==current->clientRandom);
        CHECK(LoginIdInteger(kClientRandomReturn,source)==current->clientRandom);
        CHECK(std::atomic_load(&ids.profile)==current);previous=current;
    }
    CHECK(ids.connections==count+3);
    ConnectionBegin(0);CHECK(std::atomic_load(&ids.profile)==previous);
    ConfigureLoginIds(false,31,nullptr);ConnectionBegin(0x1000);
    CHECK(!std::atomic_load(&ids.profile)&&ids.connections==count+3);
    CHECK(MH_Uninitialize()==MH_OK);VirtualFree(fixture,0,MEM_RELEASE);
    std::cout<<"Login IDs: connection rotation, stable values, shared guest hook and native constructor ABIs passed\n";
}
