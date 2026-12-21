// Press/release semantics and local storage format for module and command shortcuts.
#pragma once
#include "json_value.hpp"
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace nickel::bind {
enum class Mode { Toggle, Hold, HoldOff };
inline const char* name(Mode mode){
    return mode==Mode::Hold?"Hold":mode==Mode::HoldOff?"Hold Off":"Toggle";
}
inline bool nativeHold(std::string_view id){
    return id=="player_list"||id=="zoom"||id=="jetpack";
}
inline bool valid(std::string_view text){
    if(text.size()<2||text.size()>512||text[1]==' ')return false;
    if(text.front()!='/'&&text.front()!='.')return false;
    for(unsigned char c:text)if(c<32||c==127)return false;
    return true;
}
// A queued press advances a pair only after the level tick accepts the request.
// Only the level tick reads or writes the shared flag. Editing a binding replaces it.
struct Request {
    std::string line;
    uint64_t stamp=0,origin=0;
    std::string second;
    std::shared_ptr<bool> alternate;
    bool allowed(uint64_t now,uint64_t time)const{
        return origin&&origin==now&&time>=stamp&&time-stamp<=500&&valid(line)&&
            (!alternate||valid(second));
    }
    const std::string& take()const{
        if(!alternate)return line;
        *alternate=!*alternate;
        return *alternate?line:second;
    }
};
struct Command {
    int key=0;
    Mode mode=Mode::Toggle;
    std::string first,second;
    bool pressed=false;
    uint64_t generation=0;
    std::shared_ptr<bool> alternate;
    bool ready()const{return key>0&&key<256&&valid(first)&&(second.empty()||valid(second));}
    void interrupt(){pressed=false;generation=0;}
    void reset(){interrupt();alternate.reset();}
    Request edge(bool down,uint64_t epoch,uint64_t stamp){
        if(!ready()||!epoch)return {};
        if(generation!=epoch){interrupt();generation=epoch;}
        if(pressed==down)return {};
        pressed=down;
        if(mode!=Mode::Toggle)return {down==(mode==Mode::Hold)?first:second,stamp,epoch};
        if(!down)return {};
        if(second.empty())return {first,stamp,epoch};
        if(!alternate)alternate=std::make_shared<bool>(false);
        return {first,stamp,epoch,second,alternate};
    }
};
inline bool commandKey(const std::vector<Command>& commands,int key,const Command* except=nullptr){
    if(key>0)for(const auto& row:commands)if(&row!=except&&row.key==key)return true;
    return false;
}
inline bool mappedKey(const std::map<std::string,int>& keys,int key){
    if(key>0)for(const auto& item:keys)if(item.second==key)return true;
    return false;
}
constexpr size_t limit=32;
inline std::string encode(const std::vector<Command>& commands){
    using V=json::Value;
    auto list=V::MakeArray();
    for(const auto& c:commands){
        auto row=V::MakeObject();
        row.Set("key",V::MakeInt(c.key));row.Set("mode",V::MakeInt(int(c.mode)));
        row.Set("first",V::MakeString(c.first));row.Set("second",V::MakeString(c.second));
        list.Push(std::move(row));
    }
    return json::Serialize(list);
}
inline bool decode(const std::string& data,std::vector<Command>& out){
    json::Value list;
    if(!json::Parse(data,&list)||!list.IsArray()||list.size()>limit)return false;
    std::vector<Command> entries;
    std::array<bool,256> used{};
    for(size_t i=0;i<list.size();++i){
        const auto& row=list.At(i);
        const auto key=row["key"].AsInt64(-1),mode=row["mode"].AsInt64(-1);
        if(key<0||key>255||mode<0||mode>2||(key&&used[key]))return false;
        used[key]=true;
        if(!row["first"].IsString()||!row["second"].IsString())return false;
        Command c{int(key),Mode(mode),row["first"].AsString(),row["second"].AsString()};
        for(auto* value:{&c.first,&c.second})if(value->size()>512||value->find('\0')!=std::string::npos)return false;
        entries.push_back(std::move(c));
    }
    out.swap(entries);return true;
}
struct Temporary {
    int key;
    bool original;
    uint64_t generation;
};
struct Modules {
    std::map<std::string,Mode> modes;
    std::map<std::string,Temporary> held;
    Mode mode(const std::string& id)const{
        auto it=modes.find(id);
        return it!=modes.end()?it->second:nativeHold(id)?Mode::Hold:Mode::Toggle;
    }
    bool legacy(const std::string& id)const{return nativeHold(id)&&mode(id)==Mode::Hold;}
    // The return value identifies persistent toggles, not temporary state changes.
    bool press(const std::string& id,int key,uint64_t epoch,bool& enabled){
        if(legacy(id))return false;
        const auto action=mode(id);
        if(action==Mode::Toggle){enabled=!enabled;return true;}
        if(held.emplace(id,Temporary{key,enabled,epoch}).second)enabled=action==Mode::Hold;
        return false;
    }
    template<class Restore> void release(int key,Restore restore){
        for(auto it=held.begin();it!=held.end();){
            if(!key||it->second.key==key){
                restore(it->first,it->second.original);
                it=held.erase(it);
            }else ++it;
        }
    }
};
} // namespace nickel::bind
