#pragma once
// Languages of the menu. English is the source: every text is written in English in the code and in the catalog, and
// is translated at the moment it is drawn or measured (Label, TextWidth, Fit, WrapText) by looking the English text
// up in the table of the chosen language. A text that has no translation stays in English.
//
// (The Arabic name in kLanguages is written joined too, and Visual() works in every language, for the selector.)
// Tables are resources 140.. (one per language, i18n/out/<code>.bin written by tools/i18n_build.py): UTF-8 records
// "english\x1Ftranslation\x1E". Arabic is stored already joined (presentation forms) in reading order; Visual()
// puts a line in drawing order (right to left, Latin words and numbers kept left to right), since the text renderer
// only draws left to right.
//
// The choice is [menu] language in module-preferences.ini, shared with the launcher.
#include <windows.h>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
namespace overlay::lang {
struct Language{const char* code;const char* name;const char* english;int script;};   // script: 0 Latin, 1 Cyrillic, 2 Chinese, 3 Japanese, 4 Arabic
inline constexpr Language kLanguages[]={
 {"en","English","English",0},{"es","Espa\xC3\xB1ol","Spanish",0},{"fr","Fran\xC3\xA7""ais","French",0},
 {"zh","\xE4\xB8\xAD\xE6\x96\x87","Chinese",2},{"ja","\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E","Japanese",3},
 {"pt","Portugu\xC3\xAAs","Portuguese",0},{"it","Italiano","Italian",0},{"de","Deutsch","German",0},{"pl","Polski","Polish",0},
 {"ru","\xD0\xA0\xD1\x83\xD1\x81\xD1\x81\xD0\xBA\xD0\xB8\xD0\xB9","Russian",1},{"tr","T\xC3\xBCrk\xC3\xA7""e","Turkish",0},
 {"ar","\xEF\xBA\x8D\xEF\xBB\x9F\xEF\xBB\x8C\xEF\xBA\xAE\xEF\xBA\x91\xEF\xBB\xB4\xEF\xBA\x94","Arabic",4}};
inline constexpr int kCount=(int)(sizeof kLanguages/sizeof kLanguages[0]);
inline constexpr int kFirstResource=140;   // language n (1..) is resource kFirstResource+n-1; English has none

struct State{int current=0;std::unordered_map<std::string_view,std::string_view> table;std::unordered_map<std::string,std::string> visual;

 unsigned long generation=0;};
inline State& S(){static State s;return s;}
inline int Current(){return S().current;}
inline const Language& Info(){return kLanguages[S().current];}
inline bool RightToLeft(){return Info().script==4;}
inline int Find(std::string_view code){for(int i=0;i<kCount;++i)if(code==kLanguages[i].code)return i;return 0;}

// Loads the table of a language (index into kLanguages). The resource memory stays mapped for the life of the DLL,
// so the table only holds views into it.
inline void Set(HMODULE module,int index){auto& s=S();if(index<0||index>=kCount)index=0;s.current=index;s.table.clear();s.visual.clear();++s.generation;
 if(index==0)return;HRSRC resource=FindResourceW(module,MAKEINTRESOURCEW(kFirstResource+index-1),MAKEINTRESOURCEW(10));if(!resource)return;
 const char* data=(const char*)LockResource(LoadResource(module,resource));const size_t size=SizeofResource(module,resource);if(!data)return;
 size_t at=0;while(at<size){const void* mid=memchr(data+at,0x1F,size-at);if(!mid)break;const size_t m=(const char*)mid-data;const void* end=memchr(data+m,0x1E,size-m);if(!end)break;const size_t e=(const char*)end-data;
  if(e>m+1)s.table.emplace(std::string_view(data+at,m-at),std::string_view(data+m+1,e-m-1));at=e+1;}}

// Every character the current table uses, as UTF-8 (the fonts bake exactly these glyphs).
inline std::string Characters(){std::string all;for(auto& [k,v]:S().table){(void)k;all.append(v);}for(auto& l:kLanguages)all.append(l.name);return all;}

inline bool Decode(std::string_view text,std::vector<char32_t>& out){out.clear();bool wide=false;size_t i=0;while(i<text.size()){unsigned char c=(unsigned char)text[i];char32_t cp=c;int extra=0;
  if(c>=0xF0){cp=c&7;extra=3;}else if(c>=0xE0){cp=c&15;extra=2;}else if(c>=0xC0){cp=c&31;extra=1;}
  for(int k=1;k<=extra&&i+k<text.size();++k)cp=(cp<<6)|((unsigned char)text[i+k]&63);i+=1+extra;if(cp>=0x590)wide=true;out.push_back(cp);}return wide;}
inline void Encode(const std::vector<char32_t>& in,std::string& out){out.clear();for(char32_t c:in){if(c<0x80)out+=(char)c;else if(c<0x800){out+=(char)(0xC0|(c>>6));out+=(char)(0x80|(c&63));}
  else if(c<65536){out+=(char)(0xE0|(c>>12));out+=(char)(0x80|((c>>6)&63));out+=(char)(0x80|(c&63));}else{out+=(char)(0xF0|(c>>18));out+=(char)(0x80|((c>>12)&63));out+=(char)(0x80|((c>>6)&63));out+=(char)(0x80|(c&63));}}}
inline bool Arabic(char32_t c){return (c>=0x590&&c<=0x8FF)||(c>=0xFB1D&&c<=0xFDFF)||(c>=0xFE70&&c<=0xFEFF);}
inline bool Strong(char32_t c){return (c>='0'&&c<='9')||(c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>=0xC0&&c<0x590);}

// Chinese and Japanese put no space between words: a line may also end between two characters when one of them is wide.
inline bool Wide(char32_t c){return (c>=0x2E80&&c<=0x9FFF)||(c>=0xF900&&c<=0xFAFF)||(c>=0xFF00&&c<=0xFFEF);}
inline bool Among(char32_t c,const char32_t* set){for(;*set;++set)if(*set==c)return true;return false;}
// Never first on a line: closing punctuation, small kana, the long vowel mark. Never last: opening brackets.
inline bool Closing(char32_t c){return Among(c,U"!),.:;?]}\u2026\u201D\u3001\u3002\u3005\u3009\u300B\u300D\u300F\u3011\u3015\u3041\u3043\u3045\u3047\u3049\u3063\u3083\u3085\u3087\u30A1\u30A3\u30A5\u30A7\u30A9\u30C3\u30E3\u30E5\u30E7\u30FB\u30FC\uFF01\uFF09\uFF0C\uFF0E\uFF1A\uFF1B\uFF1F\uFF3D\uFF5D");}
inline bool Opening(char32_t c){return Among(c,U"([{\u201C\u3008\u300A\u300C\u300E\u3010\u3014\uFF08\uFF3B\uFF5B");}
// End of the piece of `text` that starts at `at` and stays on one line: up to the next space, line break or such a place.
inline size_t PieceEnd(std::string_view text,size_t at){char32_t before=0;while(at<text.size()&&text[at]!=' '&&text[at]!='\n'){const unsigned char c=(unsigned char)text[at];
  size_t length=c>=0xF0?4:c>=0xE0?3:c>=0xC0?2:1;if(length>text.size()-at)length=text.size()-at;char32_t cp=length==1?c:c&(0x7F>>length);
  for(size_t k=1;k<length;++k)cp=(cp<<6)|((unsigned char)text[at+k]&63);
  if(before&&(Wide(before)||Wide(cp))&&!Closing(cp)&&!Opening(before))return at;
  before=cp;at+=length;}return at;}

// Drawing order of one line that contains Arabic: the whole line reversed, then each run of Latin letters and
// digits (with the spaces and punctuation between them) put back in its own order; brackets are mirrored.
inline const char* Visual(const char* text){if(!text)return text;bool high=false;for(const char* p=text;*p;++p)if((unsigned char)*p>=0xD6){high=true;break;}if(!high)return text;
 auto& s=S();auto hit=s.visual.find(text);if(hit!=s.visual.end())return hit->second.c_str();
 std::vector<char32_t> cp;Decode(text,cp);bool any=false;for(char32_t c:cp)if(Arabic(c)){any=true;break;}
 if(s.visual.size()>4096)s.visual.clear();if(!any)return s.visual.emplace(text,text).first->second.c_str();
 std::vector<char32_t> out(cp.rbegin(),cp.rend());const size_t n=out.size();size_t i=0;
 while(i<n){if(!Strong(out[i])){char32_t& c=out[i];c=c=='('?')':c==')'?'(':c=='['?']':c==']'?'[':c=='<'?'>':c=='>'?'<':c;++i;continue;}
  size_t last=i;for(size_t j=i;j<n&&!Arabic(out[j]);++j)if(Strong(out[j]))last=j;
  for(size_t a=i,b=last;a<b;++a,--b)std::swap(out[a],out[b]);i=last+1;}
 std::string encoded;Encode(out,encoded);return s.visual.emplace(text,std::move(encoded)).first->second.c_str();}

// Translation of an English text, in reading order (measure and wrap this; Label draws Visual() of it).
inline const char* Tr(const char* text){auto& s=S();if(!text||s.table.empty())return text;auto hit=s.table.find(std::string_view(text));if(hit==s.table.end())return text;
 // table values are not NUL-terminated: they end at the 0x1E separator, which is replaced by NUL in a private copy
 static std::unordered_map<const char*,std::string> owned;static unsigned long generation=0;if(generation!=s.generation){owned.clear();generation=s.generation;}
 auto it=owned.find(hit->second.data());if(it==owned.end())it=owned.emplace(hit->second.data(),std::string(hit->second)).first;return it->second.c_str();}
inline std::string Tr(const std::string& text){return Tr(text.c_str());}
}
