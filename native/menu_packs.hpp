// Pack window of the Pack Switcher module (its Manager Key, or turning the module on from the menu): the resource packs
// installed on this PC, which ones are active and in which order, and an Apply button that reloads them at once.
// Included by menu.cpp inside namespace overlay, after menu_waypoints.hpp; it uses menu.cpp's drawing helpers and state.
// - Installed packs: every folder with a manifest.json holding a "resources" module, in resource_packs and
//   development_resource_packs of the game's data folder (the one of the active packs file, and Users\Shared), and in
//   premium_cache\resource_packs. A pack named "pack.name" takes its name from texts\en_US.lang.
// - Active packs: the game's global_resource_packs.json (top of the list = applied last, it wins), kept in its order.
//   An active pack whose folder is not found stays in the list so that Apply does not drop it.
// - Apply rewrites that file and asks game_pack_switcher.hpp to make the game load it.
// - Add pack: a Windows file dialog (its own thread) for a .mcpack or .zip file. The file is
//   unpacked into resource_packs (Unpack) and the game is asked to read its packs again (game_pack_switcher.hpp,
//   `rescan`), since Apply only takes packs the game knows. Handing the file to the game as a double-click would do
//   (file activation) is not used: on a PC it was tried on, it closed the running game.
namespace packui{
std::string originalSelection;bool wasMissing=false;
struct Pack{nickel::json::Value original;std::string id,name,detail,about;std::wstring dir;int version[3]{},icon=-1;bool active=false,known=true;};
std::vector<Pack> packs;bool loaded=false,changed=false,applied=false;float scroll=0;std::string error;
// Pack icons (pack_icon.png, scaled to 64 x 64) share one 512 x 512 image (overlay slot 6): 64 packs at most, the rest show a letter.
constexpr int kIconCell=64,kIconsPerRow=8,kIconSheet=kIconCell*kIconsPerRow;std::vector<unsigned char> iconSheet;bool iconDirty=false,namesRaw=false;
bool LoadIcon(const std::wstring& path,unsigned char* cell){using Microsoft::WRL::ComPtr;CoInitializeEx(nullptr,COINIT_MULTITHREADED);ComPtr<IWICImagingFactory> f;ComPtr<IWICBitmapDecoder> dec;ComPtr<IWICBitmapFrameDecode> frame;ComPtr<IWICBitmapScaler> scaler;ComPtr<IWICFormatConverter> conv;
 if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)))||FAILED(f->CreateDecoderFromFilename(path.c_str(),nullptr,GENERIC_READ,WICDecodeMetadataCacheOnDemand,&dec))||FAILED(dec->GetFrame(0,&frame)))return false;
 UINT w=0,h=0;if(FAILED(frame->GetSize(&w,&h))||!w||!h||w>4096||h>4096)return false;
 if(FAILED(f->CreateBitmapScaler(&scaler))||FAILED(scaler->Initialize(frame.Get(),kIconCell,kIconCell,w<kIconCell?WICBitmapInterpolationModeNearestNeighbor:WICBitmapInterpolationModeFant)))return false;
 if(FAILED(f->CreateFormatConverter(&conv))||FAILED(conv->Initialize(scaler.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom)))return false;
 return SUCCEEDED(conv->CopyPixels(nullptr,kIconCell*4,kIconCell*kIconCell*4,cell));}
void LoadIcons(){iconSheet.assign((size_t)kIconSheet*kIconSheet*4,0);int n=0;std::vector<unsigned char> cell((size_t)kIconCell*kIconCell*4);
 for(auto& p:packs){p.icon=-1;if(p.dir.empty()||n>=kIconsPerRow*kIconsPerRow||!LoadIcon(p.dir+L"\\pack_icon.png",cell.data()))continue;
  const int cx=n%kIconsPerRow*kIconCell,cy=n/kIconsPerRow*kIconCell;for(int y=0;y<kIconCell;++y)memcpy(&iconSheet[((size_t)(cy+y)*kIconSheet+cx)*4],&cell[(size_t)y*kIconCell*4],(size_t)kIconCell*4);p.icon=n++;}
 iconDirty=true;}
// Keeps what the font can draw: pack names are full of emoji and symbols the menu font does not have.
std::string Drawable(ImFont* font,const std::string& s){std::string out;const char* at=s.c_str();const char* end=at+s.size();
 while(at<end){unsigned int c=(unsigned char)*at;int n=c<0x80?1:(c>>5)==6?2:(c>>4)==14?3:(c>>3)==30?4:0;if(!n||at+n>end){++at;continue;}if(n>1){c&=0xff>>(n+1);for(int j=1;j<n;++j)c=(c<<6)|((unsigned char)at[j]&0x3f);}const bool ok=c==' '||(c>32&&c<0x10000&&c!=0xFFFD&&font&&font->FindGlyphNoFallback((ImWchar)c));
  if(ok){if(!(c==' '&&(out.empty()||out.back()==' ')))out.append(at,n);}at+=n;}
 while(!out.empty()&&out.back()==' ')out.pop_back();return out;}
std::string Lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char ch){return (char)std::tolower(ch);});return s;}
// pack names carry Minecraft colour codes (section sign + one character) and line breaks
std::string Plain(const std::string& s){std::string out;for(size_t i=0;i<s.size();++i){const unsigned char ch=(unsigned char)s[i];
  if(ch==0xc2&&i+1<s.size()&&(unsigned char)s[i+1]==0xa7){i+=2;continue;}if(ch<32){if(!out.empty()&&out.back()!=' ')out+=' ';continue;}out+=(char)ch;}
 while(!out.empty()&&out.front()==' ')out.erase(out.begin());while(!out.empty()&&out.back()==' ')out.pop_back();return out;}
std::string ReadAll(const std::wstring& path){std::ifstream in(path,std::ios::binary);if(!in)return {};std::stringstream ss;ss<<in.rdbuf();std::string all=ss.str();
 if(all.size()>=3&&(unsigned char)all[0]==0xef&&(unsigned char)all[1]==0xbb&&(unsigned char)all[2]==0xbf)all.erase(0,3);return all;}
std::wstring JsonPath(){std::string p;{auto& s=game::PackSwitcher();std::lock_guard<std::mutex> lock(s.guard);p=s.path;}if(p.empty())return {};std::wstring w=Wide(p);for(auto& ch:w)if(ch==L'/')ch=L'\\';
 wchar_t full[1024]{};const DWORD n=GetFullPathNameW(w.c_str(),1024,full,nullptr);return n&&n<1024?std::wstring(full):w;}
std::vector<std::wstring> Folders(const std::wstring& json){std::vector<std::wstring> out;auto up=[](const std::wstring& p){const size_t s=p.find_last_of(L'\\');return s==std::wstring::npos?std::wstring():p.substr(0,s);};
 const std::wstring mojang=up(up(json));if(mojang.empty())return out;auto add=[&](const std::wstring& root){out.push_back(root+L"\\resource_packs");out.push_back(root+L"\\development_resource_packs");};add(mojang);
 const size_t users=Lower(Utf8(mojang)).rfind("\\users\\");   // the game's own Users folder, not the Windows one
 if(users!=std::string::npos){const std::wstring root=Wide(Utf8(mojang).substr(0,users));const std::wstring shared=root+L"\\Users\\Shared\\games\\com.mojang";if(_wcsicmp(shared.c_str(),mojang.c_str()))add(shared);out.push_back(root+L"\\premium_cache\\resource_packs");}
 return out;}
void Version(const icons::Json* v,int* out){out[0]=out[1]=out[2]=0;if(!v)return;
 if(v->kind==icons::Json::Array){for(size_t i=0;i<3&&i<v->items.size();++i)out[i]=std::clamp(atoi(v->items[i].text.c_str()),0,65535);}
 else{int a=0,b=0,c=0;sscanf_s(v->text.c_str(),"%d.%d.%d",&a,&b,&c);out[0]=std::clamp(a,0,65535);out[1]=std::clamp(b,0,65535);out[2]=std::clamp(c,0,65535);}}
// pack ids go back into the game's file: hexadecimal digits and dashes only
std::string CleanId(const std::string& id){std::string out;for(char ch:Lower(id))if(std::isxdigit((unsigned char)ch)||ch=='-')out+=ch;return out;}
bool ReadPack(const std::wstring& dir,const std::string& folder,Pack* out){std::string all=ReadAll(dir+L"\\manifest.json");if(all.empty())return false;for(size_t at;(at=all.find("\\u0026"))!=std::string::npos;)all.replace(at,6,"&");const icons::Json m=icons::ParseText(all);
 const icons::Json* h=m.get("header");if(!h)return false;const icons::Json* id=h->get("uuid");if(!id)return false;Pack p;p.id=CleanId(id->text);if(p.id.size()<32)return false;
 bool resources=false;if(const icons::Json* mods=m.get("modules"))for(auto& mod:mods->items)if(const icons::Json* t=mod.get("type"))if(Lower(t->text)=="resources")resources=true;if(!resources)return false;
 Version(h->get("version"),p.version);p.dir=dir;if(const icons::Json* n=h->get("name"))p.name=n->text;if(const icons::Json* a=h->get("description")){p.about=Plain(a->text);if(p.about=="pack.description")p.about.clear();}
 if(p.name.empty()||p.name=="pack.name"){p.name.clear();std::istringstream lang(ReadAll(dir+L"\\texts\\en_US.lang"));std::string line;
  while(std::getline(lang,line))if(line.rfind("pack.name=",0)==0){p.name=line.substr(10);const size_t tab=p.name.find('\t');if(tab!=std::string::npos)p.name.resize(tab);break;}}
 p.name=Plain(p.name);if(p.name.empty())p.name=folder;
 char v[48];snprintf(v,sizeof(v),"v%d.%d.%d",p.version[0],p.version[1],p.version[2]);p.detail=std::string(v)+"  \xc2\xb7  "+Plain(folder);*out=p;return true;}
void Load(){packs.clear();changed=false;scroll=0;error.clear();loaded=false;const std::wstring json=JsonPath();if(json.empty())return;std::vector<Pack> found;
 for(auto& folder:Folders(json)){WIN32_FIND_DATAW f{};const HANDLE h=FindFirstFileW((folder+L"\\*").c_str(),&f);if(h==INVALID_HANDLE_VALUE)continue;
  do{if(!(f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||f.cFileName[0]==L'.')continue;Pack p;if(!ReadPack(folder+L"\\"+f.cFileName,Utf8(f.cFileName),&p))continue;
   bool twice=false;for(auto& o:found)if(o.id==p.id)twice=true;if(!twice)found.push_back(p);}while(FindNextFileW(h,&f));FindClose(h);}
 nickel::json::Value entries;
 if(!nickel::packs::ReadSelection(json,originalSelection,wasMissing)||!nickel::packs::Selection(originalSelection,entries,true)){
  error="Cannot read the active pack list. Check the file, then press Refresh.";return;}
 for(size_t i=0;i<entries.size();++i){
  const auto& entry=entries.At(i);
  const auto want=Lower(entry["pack_id"].AsString());
  Pack p;auto it=std::find_if(found.begin(),found.end(),[&](const Pack& o){return o.id==want;});
  if(it!=found.end()){p=*it;found.erase(it);}else{p.id=want;p.known=false;p.name="Pack not found on this PC";p.detail=want;}
  p.original=entry;p.active=true;packs.push_back(std::move(p));}
 std::sort(found.begin(),found.end(),[](const Pack& a,const Pack& b){return Lower(a.name)<Lower(b.name);});for(auto& p:found)packs.push_back(p);loaded=true;namesRaw=true;LoadIcons();}
// import: 0 idle, 1 choosing a file, 3 failed (not a resource pack, or it could not be unpacked), 4 unpacked into resource_packs
std::atomic<int> importState{0};double importAt=0;int importReads=0;
std::wstring Stem(const std::wstring& path){const size_t slash=path.find_last_of(L"\\/");std::wstring name=slash==std::wstring::npos?path:path.substr(slash+1);const size_t dot=name.find_last_of(L'.');if(dot!=std::wstring::npos)name.resize(dot);
 for(auto& ch:name)if(ch<32||wcschr(L"<>:\"|?*",ch))ch=L'_';return name.empty()?std::wstring(L"pack"):name;}
void RemoveTree(const std::wstring& dir){WIN32_FIND_DATAW f{};const HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);
 if(h!=INVALID_HANDLE_VALUE){do{if(!wcscmp(f.cFileName,L".")||!wcscmp(f.cFileName,L".."))continue;const std::wstring one=dir+L"\\"+f.cFileName;
   if((f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(f.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT))RemoveTree(one);else{SetFileAttributesW(one.c_str(),FILE_ATTRIBUTE_NORMAL);DeleteFileW(one.c_str());}}while(FindNextFileW(h,&f));FindClose(h);}
 RemoveDirectoryW(dir.c_str());}
std::wstring FreeName(const std::wstring& parent,const std::wstring& name){std::wstring dir=parent+L"\\"+name;for(int n=2;GetFileAttributesW(dir.c_str())!=INVALID_FILE_ATTRIBUTES&&n<1000;++n)dir=parent+L"\\"+name+L" "+std::to_wstring(n);return dir;}
// Unpacks a .mcpack / .zip (both are zip files) into a new folder of resource_packs with Windows' own tar.exe, which
// refuses entries that would leave the folder. A file whose pack sits in a single sub-folder is moved up one level.
// Anything that does not end as a folder with a resource pack manifest is removed again.
bool Unpack(const std::wstring& file,const std::wstring& json){const size_t a=json.find_last_of(L'\\');const size_t b=a==std::wstring::npos||!a?std::wstring::npos:json.find_last_of(L'\\',a-1);if(b==std::wstring::npos)return false;
 std::wstring mojang=json.substr(0,b);{const size_t users=Lower(Utf8(mojang)).rfind("\\users\\");   // the game only discovers packs of Users\\Shared, not of the profile's own folder
  if(users!=std::string::npos){const std::wstring shared=Wide(Utf8(mojang).substr(0,users))+L"\\Users\\Shared\\games\\com.mojang";if(GetFileAttributesW(shared.c_str())!=INVALID_FILE_ATTRIBUTES)mojang=shared;}}
 const std::wstring packsDir=mojang+L"\\resource_packs";CreateDirectoryW(packsDir.c_str(),nullptr);std::wstring dir=FreeName(packsDir,Stem(file));if(!CreateDirectoryW(dir.c_str(),nullptr))return false;
 wchar_t system[MAX_PATH]{};GetSystemDirectoryW(system,MAX_PATH);std::wstring line=L"\""+std::wstring(system)+L"\\tar.exe\" -xf \""+file+L"\" -C \""+dir+L"\"";
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};if(!CreateProcessW(nullptr,line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi)){RemoveTree(dir);return false;}
 const bool ended=WaitForSingleObject(pi.hProcess,120000)==WAIT_OBJECT_0;DWORD code=1;if(ended)GetExitCodeProcess(pi.hProcess,&code);else TerminateProcess(pi.hProcess,1);CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
 Pack p;bool ok=code==0&&ReadPack(dir,Utf8(Stem(dir)),&p);
 if(code==0&&!ok){std::wstring inner;int folders=0;WIN32_FIND_DATAW f{};const HANDLE h=FindFirstFileW((dir+L"\\*").c_str(),&f);
  if(h!=INVALID_HANDLE_VALUE){do{if((f.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&f.cFileName[0]!=L'.'){++folders;inner=f.cFileName;}}while(FindNextFileW(h,&f));FindClose(h);}
  if(folders==1&&ReadPack(dir+L"\\"+inner,Utf8(inner),&p)){const std::wstring moved=FreeName(packsDir,inner);if(MoveFileW((dir+L"\\"+inner).c_str(),moved.c_str())){RemoveTree(dir);return true;}}}
 if(!ok)RemoveTree(dir);return ok;}
void ImportThread(HWND owner,std::wstring json){int result=0;
 if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE))){IFileOpenDialog* dialog=nullptr;
  if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))){
   const COMDLG_FILTERSPEC types[1]={{L"Minecraft resource packs (*.mcpack, *.zip)",L"*.mcpack;*.zip"}};dialog->SetFileTypes(1,types);dialog->SetTitle(L"Add a resource pack");
   IShellItem* chosen=nullptr;wchar_t* path=nullptr;
   if(SUCCEEDED(dialog->Show(owner))&&SUCCEEDED(dialog->GetResult(&chosen))&&SUCCEEDED(chosen->GetDisplayName(SIGDN_FILESYSPATH,&path))&&path){const std::wstring file=path;CoTaskMemFree(path);result=Unpack(file,json)?4:3;}
   if(chosen)chosen->Release();dialog->Release();}
  CoUninitialize();}
 if(result==4)game::PackSwitcher().rescan=1;importState=result;}
bool Write(){
 const std::wstring file=JsonPath();if(file.empty())return false;
 using nickel::json::Value;
 // The game may rewrite the file itself after a reload. Its new text becomes the base when it holds the same packs in
 // the same order (its entries win, so fields it changed are kept); any other change was made outside this window and
 // is refused below until Refresh shows it.
 {std::string now;bool absent=false;Value fresh,before;auto ids=[](const Value& e){std::vector<std::string> out;for(size_t i=0;i<e.size();++i)out.push_back(Lower(e.At(i)["pack_id"].AsString()));return out;};
  if(nickel::packs::ReadSelection(file,now,absent)&&(now!=originalSelection||absent!=wasMissing)&&nickel::packs::Selection(now,fresh)
     &&nickel::packs::Selection(originalSelection,before,true)&&ids(fresh)==ids(before)){
   for(auto& p:packs)for(size_t i=0;i<fresh.size();++i)if(Lower(fresh.At(i)["pack_id"].AsString())==p.id)p.original=fresh.At(i);
   originalSelection=now;wasMissing=absent;}}
 Value order=Value::MakeArray();
 for(const auto& p:packs)if(p.active){
  if(p.original.IsObject()){order.Push(p.original);continue;}
  auto entry=Value::MakeObject(),version=Value::MakeArray();
  for(int n:p.version)version.Push(Value::MakeInt(n));
  entry.Set("pack_id",Value::MakeString(p.id));entry.Set("version",std::move(version));order.Push(std::move(entry));
 }
 const auto data=nickel::json::Serialize(order);
 if(!nickel::packs::Replace(file,originalSelection,wasMissing,data))return false;
 originalSelection=data;wasMissing=false;return true;}

}
void DrawPackManager(float opacity){
 using namespace packui;auto& io=ImGui::GetIO();auto& shared=game::PackSwitcher();if(opacity<=0)return;
 const float W=io.DisplaySize.x,H=io.DisplaySize.y,k=std::min(W/1280.f,H/720.f),T=.8436f*k;auto* d=ImGui::GetForegroundDrawList();const ImVec2 mouse=io.MousePos;const bool live=opened;
 auto inside=[&](ImVec2 lo,ImVec2 hi){return mouse.x>=lo.x&&mouse.y>=lo.y&&mouse.x<hi.x&&mouse.y<hi.y;};
 auto text=[&](ImFont* f,float size,ImVec2 pos,const std::string& t,ImU32 c){Label(d,f,size*T,pos,t.c_str(),c);};
 auto width=[&](ImFont* f,float size,const std::string& t){return TextWidth(f,size*T,t.c_str());};
 // window button: 0 neutral, 1 purple, 2 red, 3 neutral and switched off
 auto button=[&](ImVec2 lo,ImVec2 hi,const char* label,int style){const bool over=live&&style!=3&&inside(lo,hi);ImU32 fill,ink;
  if(style==2){fill=over?Rgba(90,30,36,opacity):Rgba(60,24,28,opacity);ink=Rgba(246,160,171,opacity);}else if(style==1){fill=over?AccHover(opacity):AccDeep(opacity);ink=Rgba(255,255,255,opacity);}
  else{fill=over?Rgba(35,35,44,opacity):Rgba(20,20,27,opacity);ink=Rgba(235,235,240,(style==3?.35f:1.f)*opacity);}
  d->AddRectFilled(lo,hi,fill,0);d->AddRect(lo,hi,Rgba(255,255,255,22/255.f*opacity),0,0,k);const float tw=width(semibold,16.392f,label);text(semibold,16.392f,ImVec2((lo.x+hi.x-tw)/2,(lo.y+hi.y-16.392f*k)/2),label,ink);
  return over&&ImGui::IsMouseClicked(0);};
 if(packsReload){packsReload=false;loaded=false;error.clear();packs.clear();applied=false;if(importState!=1)importState=0;}
 // after an import the game needs a moment: the list is read again 2, 5, 10 and 20 s later (not over unsaved changes)
 {const int state=importState;static int seen=0;if(state!=seen){seen=state;if(state==4){importAt=ImGui::GetTime();importReads=0;}}
  static const double waits[4]={2,5,10,20};if(state==4&&importReads<4&&ImGui::GetTime()-importAt>waits[importReads]){++importReads;if(!changed){const size_t before=packs.size();Load();if(packs.size()>before)importReads=4;}}}
 if(!loaded&&error.empty()&&shared.pathTried)Load();
 d->AddRectFilled(ImVec2(0,0),ImVec2(W,H),Rgba(0,0,0,110/255.f*opacity));
 const float ww=std::min(W*.86f,k*960),wh=H*.8f,x0=(W-ww)/2,y0=(H-wh)/2,x1=x0+ww,y1=y0+wh;
 d->AddRectFilled(ImVec2(x0,y0),ImVec2(x1,y1),Rgba(16,15,22,238/255.f*opacity),0);d->AddRect(ImVec2(x0,y0),ImVec2(x1,y1),Rgba(255,255,255,18/255.f*opacity),0,0,k);
 int active=0;for(auto& p:packs)active+=p.active;
 // one line under the title: what happened to the last Apply, else what the list holds
 std::string sub;ImU32 subInk=Rgba(148,148,160,opacity);const int status=shared.status;
 if(shared.fault)sub="Pack reload stopped. Restart the game before trying again.";
 else if(!shared.pathTried)sub="Waiting for the game...";
 else if(!loaded&&error.empty())sub="The game did not say where it keeps its active packs. Pack Switcher cannot work on this game version.";
 else if(!error.empty()){sub=error;subInk=Rgba(246,160,171,opacity);}
 else if(importState==1)sub="Choose a .mcpack or .zip file in the window that opened.";
 else if(importState==3){sub="That file is not a resource pack (.mcpack or .zip), or it could not be unpacked.";subInk=Rgba(246,160,171,opacity);}
 else if(importState==4&&importReads<4){sub=shared.scanned==3?"Pack added. The game will see it after a restart.":shared.scanned==1?"Pack added. You can switch it on once you are back in the game's main menu.":"Pack added. Switch it on with Add, then press Apply.";subInk=Rgba(125,220,160,opacity);}
 else if(shared.busy||shared.request)sub="Reloading packs...";
 else if(applied&&!changed){
  if(status==1){sub=shared.included==0?"Reloaded, but this world or server does not let your own packs show.":"Reloaded. Held items may keep their old texture until you rejoin.";if(shared.included!=0)subInk=Rgba(125,220,160,opacity);}
  else if(status==6){sub="Saved. The game was busy and could not redraw now; they apply when you leave the world.";subInk=Rgba(246,200,120,opacity);}
  else if(status==3){sub="Saved, but the game is not using your own packs here. They will apply once you leave.";subInk=Rgba(246,200,120,opacity);}
  else if(status==4||status==5){sub="Saved for the next start, but the game could not reload them now.";subInk=Rgba(246,160,171,opacity);}
  else sub="Reloading...";}
 else if(packs.empty())sub="No resource pack is installed. Press Add pack to import a .mcpack file.";
 else sub=std::to_string(active)+" active of "+std::to_string(packs.size())+". The pack at the top wins."+(changed?" Press Apply to reload.":"");
 text(bold,23.222f,ImVec2(x0+20*k,y0+14*k),"Resource Packs",Rgba(255,255,255,opacity));text(regular,16.392f,ImVec2(x0+20*k,y0+14*k+23.222f*k+2*k),Fit(regular,16.392f*T,sub,ww-40*k-410*k),subInk);
 const float by0=y0+18*k,by1=by0+28*k;if(button(ImVec2(x1-48*k,by0),ImVec2(x1-20*k,by1),"\xc3\x97",0)){packsOpen=false;if(gameWindowForKeys)CloseMenu(gameWindowForKeys);return;}
 float bx=x1-48*k-8*k;
 if(button(ImVec2(bx-100*k,by0),ImVec2(bx,by1),"Apply",loaded&&changed&&!shared.busy&&!shared.fault&&!shared.request&&importState!=1?1:3)){error.clear();if(Write()){changed=false;applied=true;shared.status=0;shared.included=-1;shared.request=1;}else error="Could not save. Refresh the list and check file access.";}bx-=100*k+8*k;
 if(button(ImVec2(bx-100*k,by0),ImVec2(bx,by1),"Refresh",shared.pathTried?0:3)){applied=false;if(importState!=1)importState=0;Load();return;}bx-=100*k+8*k;
 if(button(ImVec2(bx-110*k,by0),ImVec2(bx,by1),"Add pack",loaded&&!shared.busy&&!shared.fault&&importState!=1?1:3)){applied=false;error.clear();importState=1;std::thread(ImportThread,gameWindowForKeys?GetAncestor(gameWindowForKeys,GA_ROOT):nullptr,JsonPath()).detach();}
 if(packs.empty())return;
 if(namesRaw){namesRaw=false;for(auto& p:packs){const std::string was=p.name;p.name=Drawable(semibold,p.name);if(p.name.empty())p.name=Drawable(semibold,was.empty()?p.detail:p.id);p.about=Drawable(regular,p.about);p.detail=Drawable(regular,p.detail);}}
 if(iconDirty&&UpdateImage&&!iconSheet.empty()&&UpdateImage(6,iconSheet.data(),kIconSheet,kIconSheet))iconDirty=false;
 const ImTextureID sheet=GetImage&&!iconDirty?GetImage(6):0;
 const ImVec2 clo(x0+16*k,y0+72*k),chi(x1-16*k,y1-16*k);
 // Two groups, ACTIVE then AVAILABLE, each under a 26 u caption; rows of 68 u + 6 u with the pack's icon (52 u); 48 u scroll per notch
 const float rh=68*k,gap=6*k,cap=26*k,side=52*k;const int rest=(int)packs.size()-active;
 const float total=(active?cap+active*(rh+gap):0)+(rest?cap+rest*(rh+gap):0)-gap;
 if(live&&inside(clo,chi)&&io.MouseWheel!=0)scroll-=io.MouseWheel*48*k;scroll=std::clamp(scroll,0.f,std::max(0.f,total-(chi.y-clo.y)));
 d->PushClipRect(clo,chi,true);int toggle=-1,move=-1,by=0,place=0;float y=clo.y-scroll;
 auto caption=[&](const char* word,int count){const std::string c=std::string(word)+"  "+std::to_string(count);text(semibold,13.2f,ImVec2(clo.x+2*k,y+6*k),c,Rgba(120,120,132,opacity));y+=cap;};
 for(size_t i=0;i<packs.size();++i){const Pack& p=packs[i];if(i==0&&p.active)caption("ACTIVE",active);if(!p.active&&(i==0||packs[i-1].active))caption("AVAILABLE",rest);
  if(p.active)++place;const float top=y,bottom=top+rh;y+=rh+gap;if(bottom<clo.y||top>chi.y)continue;const float a=(p.active?1.f:.72f)*opacity,mid=(top+bottom)/2;
  const bool over=live&&inside(ImVec2(clo.x,std::max(top,clo.y)),ImVec2(chi.x,std::min(bottom,chi.y)));d->AddRectFilled(ImVec2(clo.x,top),ImVec2(chi.x,bottom),over?Rgba(28,28,36,235/255.f*opacity):Rgba(19,19,26,225/255.f*opacity),0);
  d->AddRect(ImVec2(clo.x,top),ImVec2(chi.x,bottom),p.active?ToU32(themeLive.accent,.35f*opacity):Rgba(255,255,255,12/255.f*opacity),0,0,k);
  if(p.active)d->AddRectFilled(ImVec2(clo.x,top),ImVec2(clo.x+3*k,bottom),AccDeep(opacity),0);
  // icon, or the pack's first letter on a plain tile
  const ImVec2 ilo(clo.x+12*k,mid-side/2),ihi(ilo.x+side,ilo.y+side);
  if(p.icon>=0&&sheet){const float u=(p.icon%kIconsPerRow)/(float)kIconsPerRow,v=(p.icon/kIconsPerRow)/(float)kIconsPerRow,step=1.f/kIconsPerRow;d->AddImage(sheet,ilo,ihi,ImVec2(u,v),ImVec2(u+step,v+step),Rgba(255,255,255,a));}
  else{d->AddRectFilled(ilo,ihi,Rgba(34,33,44,a),0);std::string letter;for(char ch:p.name)if(std::isalnum((unsigned char)ch)){letter=std::string(1,(char)std::toupper((unsigned char)ch));break;}if(letter.empty())letter="?";
   text(bold,23.222f,ImVec2((ilo.x+ihi.x-width(bold,23.222f,letter))/2,mid-23.222f*k/2),letter,Rgba(150,150,165,a));}
  d->AddRect(ilo,ihi,Rgba(255,255,255,20/255.f*opacity),0,0,k);
  if(p.active){const std::string n=std::to_string(place);const float bw=std::max(18*k,width(bold,12.5f,n)+8*k);const ImVec2 blo(ihi.x-bw+4*k,ilo.y-4*k),bhi(ihi.x+4*k,ilo.y+12*k);d->AddRectFilled(blo,bhi,AccDeep(opacity),0);text(bold,12.5f,ImVec2((blo.x+bhi.x-width(bold,12.5f,n))/2,blo.y+(16*k-12.5f*k)/2),n,Rgba(255,255,255,opacity));}
  const float tx=ihi.x+16*k;float right=chi.x-12*k;
  if(p.active){
   {const ImVec2 lo(right-84*k,mid-14*k),hi(right,mid+14*k);if(button(lo,hi,"Remove",2))toggle=(int)i;right-=84*k+gap;}
   {const bool can=i+1<packs.size()&&packs[i+1].active;const ImVec2 lo(right-64*k,mid-14*k),hi(right,mid+14*k);if(button(lo,hi,"Down",can?0:3)){move=(int)i;by=1;}right-=64*k+gap;}
   {const bool can=i>0;const ImVec2 lo(right-64*k,mid-14*k),hi(right,mid+14*k);if(button(lo,hi,"Up",can?0:3)){move=(int)i;by=-1;}right-=64*k+gap;}}
  else{const ImVec2 lo(right-84*k,mid-14*k),hi(right,mid+14*k);if(button(lo,hi,"Add",1))toggle=(int)i;right-=84*k+gap;}
  const float room=right-8*k-tx;const ImU32 nameInk=p.known?Rgba(238,238,243,a):Rgba(246,200,120,a);
  if(p.about.empty()){text(semibold,17.075f,ImVec2(tx,mid-21*k),Fit(semibold,17.075f*T,p.name,room),nameInk);text(regular,14.2f,ImVec2(tx,mid+3*k),Fit(regular,14.2f*T,p.detail,room),Rgba(140,140,152,a));}
  else{text(semibold,17.075f,ImVec2(tx,top+9*k),Fit(semibold,17.075f*T,p.name,room),nameInk);text(regular,14.2f,ImVec2(tx,top+30*k),Fit(regular,14.2f*T,p.about,room),Rgba(176,176,188,a));text(regular,12.8f,ImVec2(tx,top+48*k),Fit(regular,12.8f*T,p.detail,room),Rgba(120,120,132,a));}}
 d->PopClipRect();
 // active packs stay together at the top: a pack switched on goes under the last active one, one switched off goes right under them
 if(toggle>=0){Pack p=packs[toggle];packs.erase(packs.begin()+toggle);p.active=!p.active;size_t at=0;while(at<packs.size()&&packs[at].active)++at;packs.insert(packs.begin()+at,p);changed=true;}
 if(move>=0&&move+by>=0&&move+by<(int)packs.size()&&packs[move+by].active){std::swap(packs[move],packs[move+by]);changed=true;}
}
