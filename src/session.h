#pragma once
#include "common.h"
#include <wtsapi32.h>
#pragma comment(lib,"wtsapi32.lib")

namespace pg {
// Windows 10+ can report CPUS_LOGON for both actions. Only an existing,
// locked local desktop belonging to our enrolled account is in scope.
inline bool sessionMatches(const WTSINFOEXW& entry,DWORD session,PCWSTR name,PCWSTR domain,
                           bool requireLocked) noexcept {
    if(entry.Level!=1 || !session || session==MAXDWORD) return false;
    const auto& s=entry.Data.WTSInfoExLevel1;
    return s.SessionId==session && s.SessionState==WTSActive && s.LogonTime.QuadPart>0 &&
        (requireLocked ? s.SessionFlags==WTS_SESSIONSTATE_LOCK : s.SessionFlags==WTS_SESSIONSTATE_UNLOCK) &&
        s.UserName[ARRAYSIZE(s.UserName)-1]==0 && s.DomainName[ARRAYSIZE(s.DomainName)-1]==0 &&
        same(s.UserName,name) && same(s.DomainName,domain);
}
struct SessionMark {
    LONGLONG logon=0;
    DWORD session=0;
    DWORD version=1;
};
inline bool sessionOwner(PCWSTR sid,bool requireLocked,SessionMark* out=nullptr) noexcept {
    if(!localConsole() || !sid || !*sid) return false;
    const DWORD session=WTSGetActiveConsoleSessionId();
    if(!session || session==MAXDWORD) return false;
    PWSTR data=nullptr; DWORD size=0;
    if(!WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,session,WTSSessionInfoEx,&data,&size))
        return false;
    WTSINFOEXW info{};
    if(data && size>=sizeof(info)) CopyMemory(&info,data,sizeof(info));
    WTSFreeMemory(data);
    if(info.Level!=1 || !info.Data.WTSInfoExLevel1.UserName[0]) return false;
    PSID account=nullptr;
    if(!ConvertStringSidToSidW(sid,&account)) return false;
    wchar_t name[256]{},domain[256]{};
    DWORD n=ARRAYSIZE(name),d=ARRAYSIZE(domain);
    SID_NAME_USE type{};
    const bool resolved=LookupAccountSidW(nullptr,account,name,&n,domain,&d,&type) && type==SidTypeUser;
    LocalFree(account);
    if(!resolved || !sessionMatches(info,session,name,domain,requireLocked) ||
       WTSGetActiveConsoleSessionId()!=session) return false;
    if(out) *out={info.Data.WTSInfoExLevel1.LogonTime.QuadPart,session,1};
    return true;
}
// This kernel object exists only while the manually opened desktop app is
// running. A name is scoped to one account, logon and local Windows session.
// There is never an auto-start entry or a persisted 'running' flag.
inline bool signalName(PCWSTR sid,const SessionMark& current,wchar_t (&name)[320]) noexcept {
    return sid && *sid && current.logon>0 && current.session && current.version==1 &&
        SUCCEEDED(StringCchPrintfW(name,ARRAYSIZE(name),L"Local\\PinGate.Lock.%s.%lu.%lld",
            sid,current.session,current.logon));
}
inline bool marked(PCWSTR sid,const SessionMark& current) noexcept {
    wchar_t name[320]{};
    if(!signalName(sid,current,name)) return false;
    HANDLE h=OpenEventW(SYNCHRONIZE,FALSE,name);
    if(!h) return false;
    const bool ready=WaitForSingleObject(h,0)==WAIT_OBJECT_0;
    CloseHandle(h);return ready;
}
struct RunningApp {
    HANDLE event=nullptr;
    RunningApp()=default;
    RunningApp(const RunningApp&)=delete;
    RunningApp& operator=(const RunningApp&)=delete;
    void stop() noexcept {
        if(event){ResetEvent(event);CloseHandle(event);event=nullptr;}
    }
    ~RunningApp(){stop();}
    bool start(PCWSTR sid) noexcept {
        SessionMark active{};
        wchar_t self[sidChars]{},name[320]{},acl[320]{};
        if(event || !selfSid(self) || !same(self,sid) || !sessionOwner(sid,false,&active) ||
           !signalName(sid,active,name)) return false;
        if(FAILED(StringCchPrintfW(acl,ARRAYSIZE(acl),
            L"D:P(A;;0x00100000;;;SY)(A;;0x00100002;;;%s)",sid))) return false;
        PSECURITY_DESCRIPTOR sd=nullptr;
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(acl,SDDL_REVISION_1,&sd,nullptr)) return false;
        SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
        SetLastError(ERROR_SUCCESS);
        HANDLE fresh=CreateEventExW(&sa,name,CREATE_EVENT_MANUAL_RESET|CREATE_EVENT_INITIAL_SET,
                                    SYNCHRONIZE|EVENT_MODIFY_STATE);
        DWORD error=GetLastError();
        LocalFree(sd);
        if(!fresh) return false;
        if(error==ERROR_ALREADY_EXISTS){CloseHandle(fresh);return false;}
        event=fresh;
        if(marked(sid,active)) return true;
        stop();return false;
    }
};
inline bool desktopReady(PCWSTR sid) noexcept {
    SessionMark active{};
    return sessionOwner(sid,false,&active) && marked(sid,active);
}
inline bool isBoundLock(PCWSTR sid) noexcept {
    SessionMark active{};
    return sessionOwner(sid,true,&active) && marked(sid,active);
}
}
