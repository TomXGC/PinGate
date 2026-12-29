#include "gate.h"
#include "resource.h"
#include <stdio.h>
#include <initializer_list>
using namespace pg;
#define T(x) do{ if(!(x)){fprintf(stderr,"FAIL line %d %s (%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)
int wmain(){
    T(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    wchar_t dll[MAX_PATH]{};
    T(GetFullPathNameW(L"build\\PinGate.dll",MAX_PATH,dll,nullptr)<MAX_PATH);
    HMODULE module=LoadLibraryExW(dll,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    T(module);
    T(FindResourceW(module,MAKEINTRESOURCEW(IDD_PHONE),RT_DIALOG));
    using Make=HRESULT (WINAPI*)(REFCLSID,REFIID,void**);
    using Unload=HRESULT (WINAPI*)();
    auto makeProc=GetProcAddress(module,"DllGetClassObject"),unloadProc=GetProcAddress(module,"DllCanUnloadNow");
    Make make=nullptr; Unload unload=nullptr;
    memcpy(&make,&makeProc,sizeof(make));memcpy(&unload,&unloadProc,sizeof(unload));
    T(make && unload && unload()==S_OK);
    for(unsigned k=0;k<30;k++){
        ComPtr<IClassFactory> create;
        T(make(GUID_NULL,IID_PPV_ARGS(&create))==CLASS_E_CLASSNOTAVAILABLE);
        T(make(providerID,IID_PPV_ARGS(&create))==S_OK && unload()==S_FALSE);
        ComPtr<ICredentialProvider> p;
        T(create->CreateInstance(nullptr,IID_PPV_ARGS(&p))==S_OK);
        ComPtr<ICredentialProviderSetUserArray> a;
        T(p.As(&a)==S_OK);
        T(p->SetUsageScenario(CPUS_CREDUI,0)==E_NOTIMPL);
        T(p->SetUsageScenario(CPUS_PLAP,0)==E_NOTIMPL);
        T(p->SetUsageScenario(CPUS_CHANGE_PASSWORD,0)==E_NOTIMPL);
        T(p->SetSerialization(nullptr)==E_NOTIMPL);
        ComPtr<ICredentialProviderCredential> cred;
        T(p->GetCredentialAt(0,&cred)==E_INVALIDARG && !cred);
        a.Reset();p.Reset();create.Reset();T(unload()==S_OK);
        T(make(filterID,IID_PPV_ARGS(&create))==S_OK);
        ComPtr<ICredentialProviderFilter> f;
        T(create->CreateInstance(nullptr,IID_PPV_ARGS(&f))==S_OK);
        GUID ids[]={helloID,providerID,GUID_NULL};
        for(auto usage:{CPUS_CREDUI,CPUS_PLAP,CPUS_CHANGE_PASSWORD}){
            BOOL allow[]={TRUE,TRUE,FALSE};
            T(f->Filter(usage,0,ids,allow,3)==S_OK && allow[0] && allow[1] && !allow[2]);
        }
        T(f->UpdateRemoteCredential(nullptr,nullptr)==E_NOTIMPL);
    }
    T(unload()==S_OK);
    FreeLibrary(module);CoUninitialize();
    puts("30 unregistered COM load/use/release cycles passed.");
    return 0;
}
