// Local module tests. Synthetic labels are shared only with the test plugin on this PC.
#pragma once
#include <windows.h>
#include <string>
#include <string_view>
#include <cstdio>

namespace nickel::trials {
enum class Scope { Other, Solo, Loopback };

inline Scope ScopeOf(bool known, bool solo, std::string_view host) {
    if (!known) return Scope::Other;
    if (solo) return Scope::Solo;
    return host=="127.0.0.1" || host=="::1" || host=="[::1]" || host=="localhost"
        ? Scope::Loopback : Scope::Other;
}

inline bool Pause(Scope scope, bool enabled, bool includeLoopback) {
    return enabled && (scope==Scope::Solo || (scope==Scope::Loopback && includeLoopback));
}

struct Profile {
    bool active=false, paused=false, saved=false;
    Scope scope=Scope::Other;
    unsigned port=0, fields=0, generation=0;
    ULONGLONG updated=0;
    std::string platform, preview, labels;

    // Reuse a profile until a toggle, platform change or new local session.
    void Update(Scope next, unsigned nextPort, unsigned mask, const std::string& os,
                const std::wstring& folder, ULONGLONG now) {
        const bool enabled=next!=Scope::Other && (mask!=0 || !os.empty());
        const bool changed=active!=enabled || scope!=next || port!=nextPort || fields!=mask || platform!=os;
        if (!changed && (!enabled || now-updated<3000)) return;
        const bool withdraw=active && scope==Scope::Loopback && (!enabled || next!=scope);
        active=enabled; scope=next; port=nextPort; fields=mask; platform=os; updated=now;
        if (changed) {
            saved=false;
            labels.clear();
            preview.clear();
            if (active) {
                char tag[32]{};
                std::snprintf(tag,sizeof(tag),"%08X-%04X",unsigned(now),++generation);
                preview=std::string("Test ")+tag+"  "+os;
                if (mask&1) labels+="device=TEST-D-"+std::string(tag)+"\n";
                if (mask&2) labels+="self=TEST-S-"+std::string(tag)+"\n";
                if (mask&4) labels+="client=TEST-C-"+std::string(tag)+"\n";
                if (mask&8) labels+="model=TEST-M-"+std::string(tag)+"\n";
                if (!os.empty()) labels+="platform="+os+"\n";
            }
        }
        if (folder.empty() || (!withdraw && !(active && scope==Scope::Loopback))) return;
        const std::wstring file=folder+L"\\test-profile.properties";
        const std::wstring tmp=file+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
        const std::string data=withdraw?"version=0\n":"version=1\nport="+std::to_string(port)+"\n"+labels;
        HANDLE f=CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        saved=false;
        if (f==INVALID_HANDLE_VALUE) return;
        DWORD bytes=0;
        bool ok=WriteFile(f,data.data(),DWORD(data.size()),&bytes,nullptr) && bytes==data.size();
        CloseHandle(f);
        if (ok && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING)) saved=!withdraw;
        else DeleteFileW(tmp.c_str());
    }
};
inline Profile& Current() { static Profile p; return p; }
} // namespace nickel::trials
