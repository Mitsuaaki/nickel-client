// Read and replace a global pack selection without discarding unknown fields or external edits.
#pragma once
#include "json_value.hpp"
#include <windows.h>
#include <fstream>
#include <iterator>
#include <set>

namespace nickel::packs {
using json::Value;
inline bool Selection(const std::string& raw, Value& entries) {
    std::string_view text(raw);
    if (text.substr(0,3)=="\xef\xbb\xbf") text.remove_prefix(3);
    if (!json::Parse(text,&entries) || !entries.IsArray()) return false;
    std::set<std::string> seen;
    for (size_t i=0;i<entries.size();++i) {
        auto id=entries.At(i)["pack_id"].AsString();
        if (id.size()<32 || id.find_first_not_of("0123456789abcdefABCDEF-")!=std::string::npos) return false;
        for (auto& ch:id) if(ch>='A'&&ch<='F') ch+='a'-'A';
        if (!seen.insert(id).second) return false;
    }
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
