// Bind state belongs to the menu thread. Only validated command requests cross to the level tick.
#pragma once
namespace binds {
using nickel::bind::Mode;
using nickel::bind::Command;
using nickel::bind::Request;
static std::atomic<uint64_t> generation{1};
static nickel::bind::Modules module;
static std::vector<Command> entries;
static std::atomic<int> recording{-1};
static std::mutex guard;
static std::vector<Request> pending;
static const char* error=nullptr;
static uint64_t errorUntil=0,saveAt=0;
static int refusedMenuKey=-1;   // row of the Settings page whose new key was refused
static const char* refusal(){return error&&GetTickCount64()<errorUntil?error:nullptr;}
static int focus=-1;
static void tick();
static void warn(const char* label){error=label;errorUntil=GetTickCount64()+3000;refusedMenuKey=-1;}
static bool eligible(const std::string& id){
    return id!="click_gui"&&id!="world_seed"&&!(id.rfind("script.",0)==0&&ScriptFollowsKey(id));
}
static void restore(int vk){
    module.release(vk,[](const std::string& id,bool value){
        if(auto* item=ModuleById(id.c_str())){item->enabled=value;++settingsRevision;}
    });
}
static void clear(){
    restore(0);
    for(auto& c:entries)c.reset();
    std::lock_guard<std::mutex> lock(guard);pending.clear();
}
static std::wstring path(){
    return configPath.substr(0,configPath.find_last_of(L"\\/"))+L"\\command-bindings.json";
}
static void save(){
    if(!nickel::pub::detail::ReplaceFile(path(),nickel::bind::encode(entries))){
        warn("Could not save command bindings");saveAt=GetTickCount64()+3000;
    }else saveAt=0;
}
static void load(){
    recording=-1;module.modes.clear();
    for(const auto& item:modules)if(eligible(item.id)){
        const auto mode=GetPrivateProfileIntW(Wide(item.id).c_str(),L"bind_mode",99,configPath.c_str());
        if(mode<=2)module.modes[item.id]=Mode(mode);
    }
    // Private commands live outside imported and exported configs.
    static bool loaded=false;
    if(loaded)return;
    loaded=true;std::string data;
    if(nickel::pub::detail::ReadAll(path(),&data,128*1024)&&!nickel::bind::decode(data,entries))
        warn("Could not read command bindings");
}
static std::string keyName(int vk){
    if(!vk)return lang::Tr("None");
    if((vk>='A'&&vk<='Z')||(vk>='0'&&vk<='9'))return std::string(1,char(vk));
    wchar_t text[64]{};
    const UINT scan=MapVirtualKeyW(vk,MAPVK_VK_TO_VSC_EX);
    const LONG param=LONG((scan&255)<<16)|((scan&0xff00)?1L<<24:0);
    if(GetKeyNameTextW(param,text,64))return Utf8(text);
    return "Key "+std::to_string(vk);
}
// Block the reverse assignment as well as command recording.
static bool reserved(int vk){
    if(!nickel::bind::commandKey(entries,vk))return false;
    warn("Shortcut already used");
    if(notices.size()<16)notices.push_back({8,"Keybind",lang::Tr("Shortcut already used")});
    return true;
}
// Keys that open a window of an enabled module act before any command.
static bool opener(int vk){
    static constexpr const char* windows[][2]={{"minimap","world_map_key"},{"waypoints","manager_key"},{"pack_switcher","manager_key"}};
    for(auto& window:windows){
        const auto* item=ModuleById(window[0]);
        if(!item||!item->enabled)continue;
        for(const auto& setting:item->settings)if(setting.id==window[1]){
            const auto bar=setting.text.find('|');
            if(bar!=std::string::npos&&atoi(setting.text.c_str()+bar+1)==vk)return true;
        }
    }
    return false;
}
static bool mapped(int vk){
    return vk==menuKeys[0].code||vk==menuKeys[1].code||
        nickel::bind::mappedKey(configKeys,vk)||nickel::bind::mappedKey(keycodes,vk);
}
static bool record(unsigned vk,long long param){
    const int row=recording.load();
    if(row<0||row>=int(entries.size()))return false;
    if(vk==VK_ESCAPE){recording=-1;return true;}
    const int key=vk==VK_DELETE||vk==VK_BACK?0:int(vk);
    if(key){
        if(MenuKeyIs(vk,param)||mapped(key)||opener(key)||nickel::bind::commandKey(entries,key,&entries[row])){warn("Shortcut already used");return true;}
    }
    entries[row].key=key;entries[row].reset();recording=-1;error=nullptr;save();
    return true;
}
static void edge(int vk,bool down,uint64_t epoch){
    for(auto& c:entries)if(c.key==vk){
        // Old imported profiles can have a module on this key. Keep the module local.
        if(!epoch||epoch!=BindGeneration()||mapped(vk)){c.interrupt();return;}
        auto request=c.edge(down,epoch,GetTickCount64());
        if(request.line.empty()||OwnProbe())return;
        if(!game::utilityTick)return;
        std::lock_guard<std::mutex> lock(guard);
        if(pending.size()<32)pending.push_back(std::move(request));
        game::commandBindTick.store(tick,std::memory_order_release);
        return;
    }
}
static void frame(bool playing){
    if(saveAt&&GetTickCount64()>=saveAt)save();
    if(module.held.empty()&&entries.empty())return;
    if(!playing){
        if(!module.held.empty())restore(0);
        for(auto& c:entries)if(c.pressed)c.interrupt();
        return;
    }
    const auto now=generation.load();
    for(auto it=module.held.begin();it!=module.held.end();){
        auto h=it->second;
        if(h.generation!=now||!(GetAsyncKeyState(h.key)&0x8000)){restore(h.key);it=module.held.begin();}
        else ++it;
    }
    for(auto& c:entries)if(c.pressed&&c.generation!=now)c.interrupt();
}
static bool modulePress(Module& item,unsigned vk,uint64_t epoch){
    if(module.mode(item.id)!=Mode::Toggle&&(!epoch||epoch!=BindGeneration()))return false;
    bool persistent=module.press(item.id,int(vk),epoch,item.enabled);
    if(!persistent&&!module.legacy(item.id))++settingsRevision;
    return persistent;
}
// Use the same short mode names in the chip and in its popup at every language scale. The colours are those of the
// other settings: the value pill of a slider for the chip, the theme's accent for the mode in use.
static bool choose(const char* id,ImDrawList* d,Mode& mode,ImVec2 low,ImVec2 high,float s,float opacity){
    const bool over=ImGui::IsMouseHoveringRect(low,high);
    d->AddRectFilled(low,high,AccDim(opacity),0);
    if(over)d->AddRectFilled(low,high,Rgba(255,255,255,.07f*opacity),0);
    const auto text=nickel::bind::name(mode);
    const float size=std::min((high.y-low.y)*.60f,14.f*s)*FontEmFactor;
    auto* font=Sized(semibold,size);
    const auto extent=font->CalcTextSizeA(size,FLT_MAX,0,text);
    const float x=low.x+(high.x-low.x-extent.x)*.5f-4*s,y=(low.y+high.y)*.5f;
    d->AddText(font,size,{std::round(x),std::round(y-extent.y*.5f)},Rgba(255,255,255,opacity),text);
    d->AddTriangleFilled({high.x-11*s,y-1*s},{high.x-5*s,y-1*s},{high.x-8*s,y+2*s},Rgba(255,255,255,.7f*opacity));
    if(Hit("##bindType",low,{high.x-low.x,high.y-low.y})&&opened)ImGui::OpenPopup(id);
    bool changed=false;
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding,0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{7*s,7*s});
    ImGui::PushStyleColor(ImGuiCol_PopupBg,IM_COL32(23,23,29,253));
    ImGui::PushStyleColor(ImGuiCol_Header,AccDeep(1));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered,AccDim(1));
    ImGui::PushStyleColor(ImGuiCol_HeaderActive,AccDeep(1));
    if(ImGui::BeginPopup(id)){
        for(Mode value:{Mode::Toggle,Mode::Hold,Mode::HoldOff}){
            if(ImGui::Selectable(nickel::bind::name(value),mode==value,0,{106*s,22*s})){
                mode=value;changed=true;
            }
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleColor(4);ImGui::PopStyleVar(2);
    return changed;
}
} // namespace binds
