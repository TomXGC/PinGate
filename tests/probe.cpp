#include "../src/common.h"
#include <stdio.h>
#include <initializer_list>

// Inspect only documented COM metadata. Never enumerate user tiles, enter a
// credential, request serialization, or install anything on this computer.
int wmain(){
    HRESULT r=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(r)) return 1;
    int result=0;
    for(auto usage: {CPUS_LOGON,CPUS_UNLOCK_WORKSTATION}){
        pg::ComPtr<ICredentialProvider> p;
        r=CoCreateInstance(pg::helloID,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&p));
        printf("Usage %d. Hello COM activation 0x%08lx",usage,r);
        if(FAILED(r)){puts("");result=1;continue;}
        pg::ComPtr<ICredentialProviderSetUserArray> users;
        printf(", V2 SetUserArray 0x%08lx",p.As(&users));
        r=p->SetUsageScenario(usage,0);
        printf(", scenario 0x%08lx",r);
        if(SUCCEEDED(r)){
            DWORD count=0;
            r=p->GetFieldDescriptorCount(&count);
            printf(", descriptors 0x%08lx (%lu)",r,count);
            if(usage==CPUS_LOGON && SUCCEEDED(r) && count<128){
                for(DWORD i=0;i<count;i++){
                    CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* d=nullptr;
                    if(FAILED(p->GetFieldDescriptorAt(i,&d)) || !d) continue;
                    printf("\n  field %lu: type %d, tag %08lx",d->dwFieldID,d->cpft,d->guidFieldType.Data1);
                    CoTaskMemFree(d->pszLabel);
                    CoTaskMemFree(d);
                }
            }
        }
        puts("");
    }
    CoUninitialize();
    return result;
}
