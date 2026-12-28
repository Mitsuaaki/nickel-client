// Constructor overrides must only affect verified platform claim call sites.
#include "edition_faker_rules.hpp"
#include <cstdio>
#include <cstring>
using namespace nickel::edition;
using namespace game::edition71;
#define CHECK(x) do { if(!(x)) { std::fprintf(stderr,"Edition Faker line %d: %s\n",__LINE__,#x);return 1; } } while(false)
int main() {
    CHECK(ClaimInteger(kDeviceOsReturn,7,false,true)==7);
    CHECK(ClaimInteger(kDeviceOsReturn,7,true,false)==1);
    CHECK(ClaimInteger(kDeviceOsReturn,8,true,true)==1);
    CHECK(ClaimInteger(kDefaultInputReturn,1,true,true)==2);
    CHECK(ClaimInteger(kCurrentInputReturn,3,true,true)==2);
    CHECK(ClaimInteger(kDefaultInputReturn,1,true,false)==1);
    CHECK(ClaimInteger(kCurrentInputReturn,3,false,true)==3);
    CHECK(ClaimInteger(kDeviceOsReturn-1,7,true,true)==7);
    CHECK(ClaimInteger(kCurrentInputReturn+1,19,true,true)==19);
    // The shared settings serializer is unchanged outside the login scope.
    constexpr uint32_t uiProfileCaller=kUiProfileReturn;
    for(bool enabled:{false,true})for(bool touch:{false,true})for(int profile:{0,1,2,17}){
        CHECK(ClaimInteger(uiProfileCaller,profile,enabled,touch)==profile);
        CHECK(ClaimInteger(uiProfileCaller+1,profile,enabled,touch)==profile);
    }
    for(bool enabled:{false,true})for(bool touch:{false,true})for(bool scope:{false,true})
    for(int source:{-1,0,1,2,22,80}){
        CHECK(ClaimInteger(kGuiScaleReturn,source,enabled,touch,scope)==(enabled?0:source));
        CHECK(ClaimInteger(kGuiScaleReturn+1,source,enabled,touch,scope)==source);
        CHECK(ClaimInteger(kUiProfileReturn,source,enabled,touch,scope)==(enabled&&scope?1:source));
        CHECK(ClaimInteger(kMaxViewDistanceReturn,source,enabled,touch,scope)==(enabled&&scope?22:source));
        CHECK(ClaimInteger(kMaxViewDistanceReturn-1,source,enabled,touch,scope)==source);
    }
    for(bool enabled:{false,true})for(bool touch:{false,true})for(int source:{0,1,2,17}){
        CHECK(ClaimInteger(kPlatformTypeReturn,source,enabled,touch)==(enabled?1:source));
        CHECK(ClaimInteger(kEditorIntentReturn,source,enabled,touch)==(enabled?0:source));
        CHECK(ClaimInteger(kEditorCapableReturn,source,enabled,touch)==source);
        CHECK(ClaimInteger(kPlatformTypeReturn+1,source,enabled,touch)==source);
        CHECK(ClaimInteger(kEditorIntentReturn-1,source,enabled,touch)==source);
    }
    for(bool enabled:{false,true})for(uint8_t source:{uint8_t(0),uint8_t(1),uint8_t(0x7f),uint8_t(0xff)}){
        CHECK(ClaimBoolean(kEditorCapableReturn,source,enabled)==(enabled?0:source));
        CHECK(ClaimBoolean(kEditorCapableReturn+1,source,enabled)==source);
        CHECK(ClaimBoolean(uiProfileCaller,source,enabled)==source);
    }
    int original{};
    CHECK(ClaimModel(kDeviceModelReturn,&original,false)==&original);
    CHECK(ClaimModel(kDeviceModelReturn-1,&original,true)==&original);
    const auto* model=static_cast<const ModelString*>(ClaimModel(kDeviceModelReturn,&original,true));
    CHECK(model==&kDefaultPlatform.model && model->size==std::strlen(model->data) && model->capacity==15);
    CHECK(!std::strcmp(model->data,"SM-S918B"));
    CHECK(&PlatformFor("unknown")==&kDefaultPlatform);
    for (const auto& platform : kPlatforms) {
        CHECK(&PlatformFor(platform.name)==&platform);
        CHECK(ClaimInteger(kDeviceOsReturn,99,false,true,true,platform)==99);
        CHECK(ClaimInteger(kDeviceOsReturn,99,true,false,false,platform)==platform.deviceOs);
        CHECK(ClaimInteger(kDeviceOsReturn+1,99,true,true,true,platform)==99);
        CHECK(ClaimModel(kDeviceModelReturn,&original,false,platform)==&original);
        CHECK(ClaimModel(kDeviceModelReturn+1,&original,true,platform)==&original);
        const auto* label=static_cast<const ModelString*>(ClaimModel(kDeviceModelReturn,&original,true,platform));
        CHECK(label==&platform.model && label->size==std::strlen(label->data) && label->size<=label->capacity);
        const bool phone=platform.deviceOs==1||platform.deviceOs==2;
        const int family=phone?1:(platform.deviceOs==8?0:2);
        CHECK(ClaimInteger(kPlatformTypeReturn,77,true,false,false,platform)==family);
        CHECK(ClaimInteger(kPlatformTypeReturn,77,false,true,true,platform)==77);
        CHECK(ClaimInteger(kUiProfileReturn,0,true,true,true,platform)==(phone?1:0));
        CHECK(ClaimInteger(kMaxViewDistanceReturn,48,true,true,true,platform)==(phone?22:48));
        for (const auto caller : {kCurrentInputReturn,kDefaultInputReturn}) {
            for (int input : {1,2,3}) {
                CHECK(ClaimInteger(caller,input,true,true,false,platform)==kTouch);
                CHECK(ClaimInteger(caller,input,true,false,false,platform)==input);
                CHECK(ClaimInteger(caller,input,false,true,false,platform)==input);
            }
        }
        CHECK(ClaimBoolean(kEditorCapableReturn,1,true,platform)==(phone?0:1));
    }
    for(int id:{0x90,0x13,0x1e,0x73,-1})for(int mode:{0,1,2,3,4,91})
    for(bool enabled:{false,true})for(bool touch:{false,true})for(bool verified:{false,true}){
        const int expected=id==0x90&&enabled&&touch&&verified?2:mode;
        CHECK(PacketInput(id,mode,enabled,touch,verified)==expected);
    }
    std::puts("Edition Faker login and live input rules passed");
    return 0;
}
