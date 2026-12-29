#pragma once
#include "factor.h"
#include <shlwapi.h>

namespace pg {
using Response=CREDENTIAL_PROVIDER_GET_SERIALIZATION_RESPONSE;
using Packet=CREDENTIAL_PROVIDER_CREDENTIAL_SERIALIZATION;
using StatusIcon=CREDENTIAL_PROVIDER_STATUS_ICON;

// Do not parse, duplicate, log or persist the Windows Hello packet. Windows owns
// it only when this call returns a completed and approved submission.
inline void discard(Packet* packet) noexcept {
    if(packet->rgbSerialization){
        SecureZeroMemory(packet->rgbSerialization,packet->cbSerialization);
        CoTaskMemFree(packet->rgbSerialization);
    }
    *packet={};
}
template<class Native,class Challenge>
HRESULT submit(Native&& native,Challenge&& challenge,Response* response,Packet* packet,
               PWSTR* message,StatusIcon* icon) noexcept {
    if(!response || !packet || !message || !icon) return E_POINTER;
    *response=CPGSR_NO_CREDENTIAL_NOT_FINISHED;
    *packet={}; *message=nullptr; *icon=CPSI_NONE;
    HRESULT hr=native(response,packet,message,icon);
    if(hr!=S_OK || *response!=CPGSR_RETURN_CREDENTIAL_FINISHED){
        discard(packet);
        if(*response==CPGSR_RETURN_CREDENTIAL_FINISHED) *response=CPGSR_NO_CREDENTIAL_NOT_FINISHED;
        return hr;
    }
    if(packet->rgbSerialization && packet->cbSerialization && challenge()){
        packet->clsidCredentialProvider=providerID;
        return S_OK;
    }
    discard(packet);
    *response=CPGSR_NO_CREDENTIAL_NOT_FINISHED;
    *icon=CPSI_ERROR;
    CoTaskMemFree(*message); *message=nullptr;
    return SHStrDupW(L"未完成手机验证。请重新输入 PIN，或选择其他登录方式。",message);
}

// Narrow scope. Only the native Hello PIN is replaced. Never turn on a tile
// which an earlier filter denied, and never touch unknown providers.
inline void applyPolicy(bool local,CREDENTIAL_PROVIDER_USAGE_SCENARIO usage,Mode mode,
                        GUID* ids,BOOL* allowed,DWORD count) noexcept {
    if(!local || !interactive(usage) || mode!=Mode::protectPin || !ids || !allowed) return;
    bool available=false;
    for(DWORD i=0;i<count;++i)
        if(ids[i]==providerID && allowed[i]) available=true;
    if(available)
        for(DWORD i=0;i<count;++i)
            if(ids[i]==helloID) allowed[i]=FALSE;
}
}
