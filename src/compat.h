#pragma once
#include "common.h"
namespace pg {
// Trial compatibility checks only. One fixed status per API, overwritten in
// place. No text from the OS or user, input events, SIDs, timestamps, counts
// of attempts, phone results or authentication results are accepted here.
enum class UiStep : unsigned {
    Advice, Selected, Connect, Submit, SystemResponse, WindowOwner, WindowInit, Reenumerate
};
inline void uiStatus(UiStep point,HRESULT hr) noexcept {
#if defined(PG_UI_TRACE) && !defined(PG_TEST)
    constexpr PCWSTR values[]={L"UiAdvice",L"UiSelected",L"UiConnect",L"UiSubmit",
        L"UiResponse",L"UiOwner",L"UiDialog",L"UiRefresh"};
    constexpr PCWSTR key=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\Credential Providers\\{5C3DEEB4-4F2E-4198-A940-02815119B8CE}";
    DWORD previous=GetLastError();
    const auto i=static_cast<unsigned>(point);
    Key reg;
    if(i<ARRAYSIZE(values) && RegOpenKeyExW(HKEY_LOCAL_MACHINE,key,0,
             KEY_SET_VALUE|KEY_QUERY_VALUE,&reg.h)==ERROR_SUCCESS){
        DWORD enabled=0,cb=sizeof(enabled);
        if(RegGetValueW(reg.h,nullptr,L"CheckTrialUI",RRF_RT_REG_DWORD,nullptr,&enabled,&cb)==ERROR_SUCCESS && enabled==1)
            RegSetValueExW(reg.h,values[i],0,REG_DWORD,reinterpret_cast<const BYTE*>(&hr),sizeof(hr));
    }
    SetLastError(previous);
#else
    (void)point; (void)hr;
#endif
}
}
