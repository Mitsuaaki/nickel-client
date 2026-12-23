// Command shortcut rows in Settings, using the existing menu row and button metrics. A Nickel command is stored as
// ".name args" and shown with the sign the player chose for the chat (game_chat_commands.hpp).
#pragma once
namespace binds {
template<class Row,class Button,class At>
static void draw(ImDrawList* d,float s,float areaW,float U,Row row,Button button,At at){
    const float right=areaW-12*U;
    const char* warning=refusedMenuKey<0?refusal():nullptr;
    const char sign=nickel::command::prefix.load();
    const auto example=nickel::command::Shown(lang::Tr("Server /home or Nickel .help."));
    const auto intro=row("cmd-add","Command binds",warning?warning:example.c_str());
    if(button("cmd-add-button","Add",right,76*U,1,entries.size()<nickel::bind::limit,intro)){
        recording=-1;listening=-1;focus=int(entries.size());entries.emplace_back();
    }
    int remove=-1;
    for(int i=0;i<int(entries.size());++i){
        auto& c=entries[i];
        const std::string id="cmd-slot"+std::to_string(i);
        const auto a=row(id,"","");
        ImGui::PushID(id.c_str());
        const float x=12*U,modeX=right-202*U,keyX=right-116*U;
        const float w=(modeX-x-16*U)/2;
        auto edit=[&](const char* field,std::string& value,float left,const char* hint,bool first){
            char buffer[513]{};memcpy(buffer,value.data(),value.size());if(buffer[0]=='.')buffer[0]=sign;
            ImGui::SetCursorScreenPos(at(left,12*U));ImGui::SetNextItemWidth(w*s);
            const bool bad=!value.empty()&&!nickel::bind::valid(value);
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha,a);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*U*s,std::max(0.f,(28*U*s-ImGui::GetFontSize())*.5f)});
            ImGui::PushStyleColor(ImGuiCol_FrameBg,bad?IM_COL32(79,35,42,255):IM_COL32(27,28,37,255));
            if(first&&focus==i){ImGui::SetKeyboardFocusHere();focus=-1;}
            if(ImGui::InputTextWithHint(field,lang::Tr(hint),buffer,sizeof(buffer))){
                std::string line=buffer;if(!line.empty()&&line[0]==sign)line[0]='.';
                if(line!=value){value=line;c.reset();saveAt=GetTickCount64()+400;}   // "." stays valid beside the chosen sign
            }
            if(ImGui::IsItemActivated()){recording=-1;listening=-1;}
            if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",bad?nickel::command::Shown(lang::Tr("Use / for server commands or . for Nickel commands")).c_str():lang::Tr(hint));
            if(ImGui::IsItemDeactivatedAfterEdit()&&saveAt)save();
            ImGui::PopStyleColor();ImGui::PopStyleVar(2);
        };
        edit("##first",c.first,x,c.mode==Mode::HoldOff?"On release":c.mode==Mode::Hold?"On press":"Command",true);
        edit("##second",c.second,x+w+8*U,c.mode==Mode::HoldOff?"On press (optional)":c.mode==Mode::Hold?"On release (optional)":"Next press (optional)",false);
        const bool wait=recording==i;
        const auto label=wait?std::string("..."):keyName(c.key);
        if(button("key"+std::to_string(i),Fit(semibold,15,label,68*U).c_str(),right-36*U,80*U,wait?1:0,true,a)){
            recording=wait?-1:i;listening=-1;listeningSetting=nullptr;listeningModule=nullptr;
        }
        if(choose("##commandMode",d,c.mode,at(modeX,12*U),at(keyX-6*U,40*U),s,a)){
            recording=-1;c.reset();save();
        }
        if(button("remove"+std::to_string(i),"x",right,30*U,3,true,a))remove=i;
        ImGui::PopID();
    }
    if(remove>=0){entries.erase(entries.begin()+remove);recording=-1;focus=-1;save();}
}
} // namespace binds
