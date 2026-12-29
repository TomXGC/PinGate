#include "factor.h"
#include <wincrypt.h>
namespace pg {
namespace {
constexpr wchar_t acl[]=L"O:BAG:BAD:P(A;;KA;;;SY)(A;;KA;;;BA)";
struct Guard {
    HANDLE m=nullptr;
    bool held=false;
    Guard() {
        PSECURITY_DESCRIPTOR sd=nullptr;
        if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
               L"D:P(A;;GA;;;SY)(A;;GA;;;BA)",SDDL_REVISION_1,&sd,nullptr)) return;
        SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
        m=CreateMutexExW(&sa,L"Global\\PinGateOffline-5C3DEEB4-4F2E-4198-A940-02815119B8CE",
                         0,SYNCHRONIZE|MUTEX_MODIFY_STATE);
        LocalFree(sd);
        if(!m) return;
        DWORD status=WaitForSingleObject(m,1500);
        held=(status==WAIT_OBJECT_0 || status==WAIT_ABANDONED);
    }
    ~Guard(){if(held) ReleaseMutex(m); if(m) CloseHandle(m);}
    Guard(const Guard&)=delete;
};
bool writeTo(HKEY key,const Record& state) noexcept {
    if(!valid(state)) return false;
    DATA_BLOB plain{sizeof(state),reinterpret_cast<BYTE*>(const_cast<Record*>(&state))};
    DATA_BLOB sealed{};
    if(!CryptProtectData(&plain,L"PinGate Offline v1",nullptr,nullptr,nullptr,
                         CRYPTPROTECT_LOCAL_MACHINE|CRYPTPROTECT_UI_FORBIDDEN,&sealed)) return false;
    auto r=RegSetValueExW(key,L"Binding",0,REG_BINARY,sealed.pbData,sealed.cbData);
    LocalFree(sealed.pbData);
    return r==ERROR_SUCCESS && RegFlushKey(key)==ERROR_SUCCESS;
}
}
bool valid(const Record& state) noexcept {
    if(state.version!=1 || (state.mode!=Mode::trial && state.mode!=Mode::protectPin) ||
       state.failures>10 || state.sid[sidChars-1]!=0 || wcsncmp(state.sid,L"S-1-5-21-",9)!=0)
        return false;
    PSID sid=nullptr;
    if(!ConvertStringSidToSidW(state.sid,&sid)) return false;
    const bool ok=IsValidSid(sid)!=FALSE;
    LocalFree(sid);
    BYTE test=0;
    for(BYTE b:state.seed) test|=b;
    return ok && test!=0;
}
bool load(Record& state) noexcept {
    BYTE payload[4096]{};
    DWORD bytes=sizeof(payload);
    if(RegGetValueW(HKEY_LOCAL_MACHINE,storePath,L"Binding",
                    RRF_RT_REG_BINARY,nullptr,payload,&bytes)!=ERROR_SUCCESS) return false;
    DATA_BLOB sealed{bytes,payload}, plain{};
    if(!CryptUnprotectData(&sealed,nullptr,nullptr,nullptr,nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN,&plain)) return false;
    const bool correctSize=(plain.cbData==sizeof(Record));
    if(correctSize) CopyMemory(&state,plain.pbData,sizeof(state));
    SecureZeroMemory(plain.pbData,plain.cbData);
    LocalFree(plain.pbData);
    return correctSize && valid(state);
}
bool store(const Record& state) noexcept {
    Key key;
    return RegOpenKeyExW(HKEY_LOCAL_MACHINE,storePath,0,KEY_SET_VALUE|KEY_QUERY_VALUE,&key.h)==ERROR_SUCCESS
           && writeTo(key.h,state);
}
bool createStore(const Record& state) noexcept {
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(acl,SDDL_REVISION_1,&sd,nullptr)) return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
    Key key;
    DWORD disp=0;
    const auto r=RegCreateKeyExW(HKEY_LOCAL_MACHINE,storePath,0,nullptr,0,
                            KEY_READ|KEY_WRITE,&sa,&key.h,&disp);
    LocalFree(sd);
    if(r!=ERROR_SUCCESS || disp!=REG_CREATED_NEW_KEY) return false;
    Wiped<Record> reread;
    if(writeTo(key.h,state) && load(reread.data) &&
       same(state.sid,reread.data.sid) && memcmp(state.seed,reread.data.seed,sizeof(Seed))==0) return true;
    RegDeleteKeyW(HKEY_LOCAL_MACHINE,storePath);
    return false;
}
Result verify(const wchar_t* expectedSid,const wchar_t* input,DWORD& remaining) noexcept {
    remaining=0;
    Guard lock;
    Wiped<Record> record;
    auto& s=record.data;
    if(!lock.held || !load(s) || !needsPhone(expectedSid,s)) return Result::unavailable;
    const uint64_t t=now();
    const auto r=check(s,input,t);
    if(r==Result::unavailable) return r;
    if(r==Result::accepted) s.lastChallenge=t;
    if(r!=Result::wait && !store(s)) return Result::unavailable;
    if(s.waitUntil>t){
        uint64_t delta=s.waitUntil-t;
        remaining=static_cast<DWORD>(delta>UINT32_MAX ? UINT32_MAX : delta);
        return Result::wait;
    }
    return r;
}
bool recentLogin(const Record& s) noexcept {
    constexpr wchar_t path[]=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI";
    wchar_t logged[sidChars]{};
    const auto t=now();
    // LastLoggedOnProvider can stay at the native PIN on a successful
    // Windows 11 unlock. The owner must also confirm actual unlock in UI.
    return s.mode==Mode::trial && s.lastChallenge && t>=s.lastChallenge && t-s.lastChallenge<=600 &&
        getText(HKEY_LOCAL_MACHINE,path,L"LastLoggedOnUserSID",logged,ARRAYSIZE(logged)) &&
        same(logged,s.sid);
}
void clearFailedTrial(const wchar_t* sid) noexcept {
    Guard lock;
    Wiped<Record> record;
    auto& s=record.data;
    if(lock.held && load(s) && needsPhone(sid,s) && s.mode==Mode::trial && s.lastChallenge){
        s.lastChallenge=0;
        store(s);
    }
}
bool changeMode(const wchar_t* sid,Mode next) noexcept {
    Guard lock;
    Wiped<Record> record;
    auto& s=record.data;
    if(!lock.held || !load(s) || !needsPhone(sid,s) ||
       (next==Mode::protectPin && !recentLogin(s))) return false;
    s.mode=next;
    s.lastChallenge=0;
    return store(s);
}
}
