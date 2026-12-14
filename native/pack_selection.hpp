// Read and replace a global pack selection without discarding unknown fields or external edits.
#pragma once
#include "json_value.hpp"
#include <windows.h>
#include <fstream>
#include <iterator>
#include <set>

namespace nickel::packs {
using json::Value;
// Strict by default (what Replace writes): an entry without a usable pack_id, or a repeated one, refuses the list.
// skipBad drops such entries instead, as 2.6.2 did, so one broken line in the game's file does not lock the window.
inline bool Selection(const std::string& raw, Value& entries, bool skipBad=false) {
    std::string_view text(raw);
    if (text.substr(0,3)=="\xef\xbb\xbf") text.remove_prefix(3);
    // The game may leave the file empty when no global pack is active.
    if (text.find_first_not_of(" \t\r\n")==std::string_view::npos) { entries=Value::MakeArray(); return true; }
    if (!json::Parse(text,&entries) || !entries.IsArray()) return false;
    std::set<std::string> seen;
    Value kept=Value::MakeArray();
    for (size_t i=0;i<entries.size();++i) {
        auto id=entries.At(i)["pack_id"].AsString();
        for (auto& ch:id) if(ch>='A'&&ch<='F') ch+='a'-'A';
        const bool bad=id.size()<32 || id.find_first_not_of("0123456789abcdef-")!=std::string::npos || !seen.insert(id).second;
        if (bad && !skipBad) return false;
        if (!bad) kept.Push(entries.At(i));
    }
    if (skipBad) entries=std::move(kept);
    return true;
}

inline bool ReadSelection(const std::wstring& file, std::string& raw, bool& missing) {
    missing=false;
    std::ifstream input(file,std::ios::binary);
    if (!input) {
        if (GetFileAttributesW(file.c_str())!=INVALID_FILE_ATTRIBUTES || GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
        raw="[]"; missing=true; return true;
    }
    raw.assign(std::istreambuf_iterator<char>(input),{});
    return !input.bad();
}

// Keep the previous selection until the replacement has been fully written.
inline bool Replace(const std::wstring& file, const std::string& old, bool missing, const std::string& data) {
    std::string current;
    bool absent=false;
    Value checked;
    if (!Selection(data,checked) || !ReadSelection(file,current,absent) || missing!=absent || old!=current) return false;
    const auto temp=file+L".nickel-"+std::to_wstring(GetCurrentProcessId())+L".tmp";
    HANDLE f=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if (f==INVALID_HANDLE_VALUE) return false;
    DWORD size=0;
    bool ok=WriteFile(f,data.data(),DWORD(data.size()),&size,nullptr) && size==data.size() && FlushFileBuffers(f);
    CloseHandle(f);
    if (ok && MoveFileExW(temp.c_str(),file.c_str(),MOVEFILE_WRITE_THROUGH|(missing?0:MOVEFILE_REPLACE_EXISTING))) return true;
    DeleteFileW(temp.c_str());
    return false;
}
} // namespace nickel::packs
