// Explicit Xbox profile operations. This file owns all GDK objects and never handles account credentials.
#include "xbox_accounts.hpp"
#include <atomic>
#include <mutex>
#include <thread>
#include <cstring>
#include <cwchar>
#include <string>
#include <utility>
#include <shobjidl.h>
#include <roapi.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.System.h>
#ifdef NICKEL_ACCOUNT_GDK
#include <XGameRuntime.h>
#endif

namespace nickel::accounts {
namespace {
struct Shared {
    std::mutex guard;
    Snapshot data{};
    std::atomic<ULONGLONG> allowedUntil{0};
    std::atomic<bool> fault{false};
    uint64_t generation=0;
};
Shared& shared(){static auto* state=new Shared;return *state;}
bool safe(HWND window){
    if(!window||GetTickCount64()>=shared().allowedUntil.load(std::memory_order_relaxed))return false;
    const auto root=GetAncestor(window,GA_ROOT);
    DWORD pid=0;
    return root&&GetForegroundWindow()==root&&!IsIconic(root)&&GetWindowThreadProcessId(root,&pid)&&pid==GetCurrentProcessId();
}
struct Apartment {
    HRESULT status=RoInitialize(RO_INIT_MULTITHREADED);
    ~Apartment(){if(SUCCEEDED(status))RoUninitialize();}
};
Report failure(HRESULT hr){
    if(hr==E_ABORT||hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))return {State::Cancelled};
    return {State::Failed,{}, {},uint32_t(hr)};
}
// A package target prevents an unrelated application from handling the settings action.
bool xboxSettings(){
    using namespace winrt::Windows::System;
    try{
        const winrt::Windows::Foundation::Uri uri(L"xbox-settings:");
        const winrt::hstring family(L"Microsoft.GamingApp_8wekyb3d8bbwe");
        if(Launcher::QueryUriSupportAsync(uri,LaunchQuerySupportType::Uri,family).get()!=LaunchQuerySupportStatus::Available)
            return false;
        LauncherOptions options;
        options.TargetApplicationPackageFamilyName(family);
        return Launcher::LaunchUriAsync(uri,options).get();
    }catch(const winrt::hresult_error&){return false;}
}
bool xboxHome(){
    winrt::com_ptr<IApplicationActivationManager> manager;
    if(FAILED(CoCreateInstance(CLSID_ApplicationActivationManager,nullptr,CLSCTX_LOCAL_SERVER,
                               IID_PPV_ARGS(manager.put()))))return false;
    DWORD pid{};
    return SUCCEEDED(manager->ActivateApplication(L"Microsoft.GamingApp_8wekyb3d8bbwe!Microsoft.Xbox.App",
                                                  nullptr,AO_NONE,&pid));
}

#ifdef NICKEL_ACCOUNT_GDK
struct User {
    XUserHandle value=nullptr;
    ~User(){if(value)XUserCloseHandle(value);}
    User()=default;
    User(const User&)=delete;
    User& operator=(const User&)=delete;
};
struct Runtime {
    bool initialized=false;
    XTaskQueueHandle queue=nullptr;
    HRESULT ensure(){
        if(queue)return S_OK;
        if(!initialized){
            auto hr=XGameRuntimeInitialize();
            if(FAILED(hr))return hr;
            initialized=true;
        }
        if(!XGameRuntimeIsFeatureAvailable(XGameRuntimeFeature::XUser))return E_NOTIMPL;
        // A private queue prevents a game-owned manual queue from blocking this worker.
        return XTaskQueueCreate(XTaskQueueDispatchMode::ThreadPool,XTaskQueueDispatchMode::ThreadPool,&queue);
    }
    ~Runtime(){
        if(queue)XTaskQueueCloseHandle(queue);
        if(initialized)XGameRuntimeUninitialize();
    }
    HRESULT add(User& user,XUserAddOptions options){
        XAsyncBlock async{};async.queue=queue;
        auto hr=XUserAddAsync(options,&async);
        if(FAILED(hr))return hr;
        hr=XAsyncGetStatus(&async,true);
        return FAILED(hr)?hr:XUserAddResult(&async,&user.value);
    }
    Report describe(const User& user){
        if(!user.value)return {State::NoProfile};
        XUserState state{};
        HRESULT hr=XUserGetState(user.value,&state);
        if(FAILED(hr))return failure(hr);
        if(state!=XUserState::SignedIn)return {State::NoProfile};
        XUserLocalId id{};
        hr=XUserGetLocalId(user.value,&id);
        if(FAILED(hr))return failure(hr);
        char tag[XUserGamertagComponentUniqueModernMaxBytes]{};
        hr=XUserGetGamertag(user.value,XUserGamertagComponent::UniqueModern,sizeof(tag),tag,nullptr);
        if(FAILED(hr))return failure(hr);
        tag[sizeof(tag)-1]=0;
        return {State::Ready,{tag,id.value,XUserIsSignOutPresent()}};
    }
};
#endif
struct Provider {
    HWND window;
    explicit Provider(HWND owner):window(owner){}
    bool permitted()const{return safe(window);}
    Report openXbox(State result){
        if(!permitted())return {State::GameBusy};
        const bool ok=(result==State::SignOutInXbox&&xboxSettings())||(permitted()&&xboxHome());
        return {ok?result:State::XboxUnavailable};
    }
#ifdef NICKEL_ACCOUNT_GDK
    Runtime runtime;
    User picked;
    Report current(){
        auto hr=runtime.ensure();
        if(FAILED(hr))return {State::Unavailable,{}, {},uint32_t(hr)};
        User user;
        hr=runtime.add(user,XUserAddOptions::AddDefaultUserSilently);
        if(hr==E_GAMEUSER_NO_DEFAULT_USER||hr==E_GAMEUSER_SIGNED_OUT||hr==E_GAMEUSER_NO_AUTH_USER)
            return {State::NoProfile};
        if(FAILED(hr))return failure(hr);
        return runtime.describe(user);
    }
    Report pick(){
        auto hr=runtime.ensure();
        if(FAILED(hr))return {State::Unavailable,{}, {},uint32_t(hr)};
        if(!permitted())return {State::GameBusy};
        hr=runtime.add(picked,XUserAddOptions::None);
        if(FAILED(hr))return failure(hr);
        return runtime.describe(picked);
    }
    Report signOut(const Profile& expected){
        // Never substitute another user for the one confirmed in the dialog.
        if(!runtime.queue||!XUserIsSignOutPresent())return openXbox(State::SignOutInXbox);
        User user;
        if(FAILED(XUserFindUserByLocalId({expected.localId},&user.value)))return {State::Changed};
        const auto verified=runtime.describe(user);
        if(verified.state!=State::Ready||!sameProfile(expected,verified.profile))return {State::Changed};
        if(!permitted())return {State::GameBusy};
        XAsyncBlock async{};async.queue=runtime.queue;
        auto hr=XUserSignOutAsync(user.value,&async);
        if(SUCCEEDED(hr))hr=XAsyncGetStatus(&async,true);
        if(SUCCEEDED(hr))hr=XUserSignOutResult(&async);
        if(FAILED(hr))return failure(hr);
        XUserState state{};
        if(SUCCEEDED(XUserGetState(user.value,&state))&&state==XUserState::SignedOut)
            return {State::ConfirmedSignOut};
        return current();
    }
#else
    Report current(){return {State::Unavailable};}
    Report pick(){return openXbox(State::XboxOpened);}
    Report signOut(const Profile&){return openXbox(State::SignOutInXbox);}
#endif
};
void run(HWND window,Action action,const Profile& confirmed,Report& out){
    Apartment apartment;
    if(FAILED(apartment.status)){out=failure(apartment.status);return;}
    Provider provider(window);
    out=perform(provider,action,confirmed);
}
// Keep faults inside the account adapter. No retries on a native fault.
bool guarded(HWND window,Action action,const Profile& confirmed,Report& out){
    __try{run(window,action,confirmed,out);return true;}
    __except(GetExceptionCode()==EXCEPTION_ACCESS_VIOLATION||GetExceptionCode()==EXCEPTION_ILLEGAL_INSTRUCTION
             ?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){return false;}
}
void work(HWND window,Action action,Profile confirmed,uint64_t generation){
    Report result;
    try{
        if(!guarded(window,action,confirmed,result)){
            shared().fault=true;
            result={State::Unavailable};
        }
    }catch(...){result={State::Failed};}
    auto& s=shared();
    std::lock_guard<std::mutex> lock(s.guard);
    s.data.busy=false;
    if(generation==s.generation){
        if(result.state==State::Cancelled)result.profile=std::move(s.data.result.profile);
        s.data.result=std::move(result);
        ++s.data.revision;
    }
}
} // namespace
bool profileMenuInstalled() noexcept{
    static const bool enabled=[]() noexcept {
        wchar_t game[32768]{};
        const auto size=GetModuleFileNameW(nullptr,game,DWORD(_countof(game)));
        if(!size||size>=_countof(game))return false;
        auto* leaf=wcsrchr(game,L'\\');
        if(!leaf||_wcsicmp(leaf+1,L"Minecraft.Windows.exe"))return false;
        constexpr wchar_t name[]=L"data\\gui\\dist\\hbui\\index-a4f182116a64afbf2657.js";
        if(size_t(leaf+1-game)+_countof(name)>_countof(game))return false;
        std::memcpy(leaf+1,name,sizeof(name));
        const auto file=CreateFileW(game,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                                    nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(file==INVALID_HANDLE_VALUE)return false;
        constexpr char label[]="/* Nickel logout */";
        char actual[sizeof(label)-1]{};DWORD count=0;
        LARGE_INTEGER length{},offset{};offset.QuadPart=2448092;
        const bool ok=GetFileSizeEx(file,&length)&&length.QuadPart==2513167&&
                      SetFilePointerEx(file,offset,nullptr,FILE_BEGIN)&&ReadFile(file,actual,sizeof(actual),&count,nullptr)&&
                      count==sizeof(actual)&&std::memcmp(label,actual,sizeof(actual))==0;
        CloseHandle(file);
        return ok;
    }();
    return enabled;
}
void setAccountSurface(bool eligible){
    shared().allowedUntil.store(eligible?GetTickCount64()+400:0,std::memory_order_relaxed);
}
Snapshot snapshot(){
    auto& s=shared();std::lock_guard<std::mutex> lock(s.guard);return s.data;
}
bool start(HWND window,Action action,const Profile& confirmed){
    auto& s=shared();
    if(!safe(window))return false;
    std::lock_guard<std::mutex> lock(s.guard);
    if(s.data.busy)return false;
    if(s.fault){s.data.result={State::Unavailable};return false;}
    s.data.busy=true;s.data.action=action;
    const auto ticket=++s.generation;
    try{
        std::thread(work,window,action,confirmed,ticket).detach();
    }catch(...){s.data.busy=false;s.data.result={State::Failed};return false;}
    return true;
}
void forget(){
    auto& s=shared();std::lock_guard<std::mutex> lock(s.guard);
    ++s.generation;s.data.result={};++s.data.revision;
}
} // namespace nickel::accounts
