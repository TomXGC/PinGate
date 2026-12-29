#pragma once
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <credentialprovider.h>
#include <wrl/client.h>
#include <sddl.h>
#include <stdint.h>
#include <strsafe.h>

namespace pg {
using Microsoft::WRL::ComPtr;
inline constexpr GUID helloID{0xd6886603,0x9d2f,0x4eb2,{0xb6,0x67,0x19,0x71,0x04,0x1f,0xa9,0x6b}};
inline constexpr GUID providerID{0x5c3deeb4,0x4f2e,0x4198,{0xa9,0x40,0x02,0x81,0x51,0x19,0xb8,0xce}};
inline constexpr GUID filterID{0x3e51f28b,0x6052,0x462f,{0x84,0x30,0xb5,0xb5,0x46,0x38,0x14,0x15}};
inline constexpr wchar_t providerStr[]=L"{5C3DEEB4-4F2E-4198-A940-02815119B8CE}";
inline constexpr wchar_t filterStr[]=L"{3E51F28B-6052-462F-8430-B5B546381415}";
inline constexpr wchar_t helloStr[]=L"{D6886603-9D2F-4EB2-B667-1971041FA96B}";
inline constexpr wchar_t authPath[]=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\";
inline constexpr wchar_t storePath[]=L"SOFTWARE\\PinGateOffline";
inline constexpr wchar_t label[]=L"PinGate · PIN + 手机验证码";
inline constexpr size_t sidChars=188;
struct Key {
    HKEY h=nullptr;
    Key()=default;
    Key(const Key&)=delete;
    ~Key(){ if(h) RegCloseKey(h); }
};
template<typename T> struct Wiped {
    T data{};
    Wiped()=default;
    Wiped(const Wiped&)=delete;
    Wiped& operator=(const Wiped&)=delete;
    ~Wiped(){ SecureZeroMemory(&data,sizeof(data)); }
};
inline bool same(const wchar_t* a,const wchar_t* b) noexcept {
    return a && b && *a && *b && CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL;
}
inline bool interactive(CREDENTIAL_PROVIDER_USAGE_SCENARIO usage) noexcept {
    return usage==CPUS_LOGON || usage==CPUS_UNLOCK_WORKSTATION;
}
inline bool localConsole() noexcept {
    DWORD session=0;
    return !GetSystemMetrics(SM_CLEANBOOT) && !GetSystemMetrics(SM_REMOTESESSION) &&
        ProcessIdToSessionId(GetCurrentProcessId(),&session) && session!=0 &&
        session==WTSGetActiveConsoleSessionId();
}
inline uint64_t now() noexcept {
    FILETIME f{}; GetSystemTimeAsFileTime(&f);
    ULARGE_INTEGER n{}; n.LowPart=f.dwLowDateTime; n.HighPart=f.dwHighDateTime;
    return n.QuadPart/10000000ULL-11644473600ULL;
}
inline bool getText(HKEY root,const wchar_t* sub,const wchar_t* name, wchar_t* out,DWORD count) noexcept {
    DWORD size=count*sizeof(wchar_t);
    return RegGetValueW(root,sub,name,RRF_RT_REG_SZ|RRF_ZEROONFAILURE,nullptr,out,&size)==ERROR_SUCCESS &&
        size>=2*sizeof(wchar_t) && out[0]!=0;
}
inline bool selfSid(wchar_t (&out)[sidChars]) noexcept {
    HANDLE token=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)) return false;
    alignas(TOKEN_USER) BYTE bytes[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]{};
    DWORD length=0;
    BOOL ok=GetTokenInformation(token,TokenUser,bytes,sizeof(bytes),&length);
    CloseHandle(token);
    if(!ok) return false;
    LPWSTR s=nullptr;
    if(!ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(bytes)->User.Sid,&s)) return false;
    HRESULT r=StringCchCopyW(out,sidChars,s);
    LocalFree(s); return SUCCEEDED(r);
}
}
