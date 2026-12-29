#include "common.h"
#include <stdio.h>
#include <initializer_list>
// Confirm the registered class and the two public scenario interfaces.
// This probe never creates a tile, asks for a PIN or submits credentials.
static int probe(bool preflight) {
    using namespace pg;
    int result=0;
    for(auto s:{CPUS_LOGON,CPUS_UNLOCK_WORKSTATION}){
        ComPtr<ICredentialProvider> p;
        HRESULT hr=CoCreateInstance(providerID,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&p));
        printf("COM activation %08lX\n",hr);
        if(FAILED(hr)) return 1;
        ComPtr<ICredentialProviderSetUserArray> v2;
        if(FAILED(p.As(&v2))) return 2;
        if(!preflight) continue;
        hr=p->SetUsageScenario(s,0);
        printf("Scenario %i HRESULT %08lX\n",s,hr);
        // The desktop probe is never expected to be running inside a lock
        // screen. The provider must decline both usages on the desktop.
        if(hr!=E_NOTIMPL) result|=(s==CPUS_LOGON?4:8);
    }
    return result;
}
static int filterCheck(){
    using namespace pg;
    ComPtr<ICredentialProviderFilter> f;
    const HRESULT hr=CoCreateInstance(filterID,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f));
    printf("Filter activation %08lX\n",hr);
    if(FAILED(hr)) return 64;
    for(auto scenario:{CPUS_LOGON,CPUS_UNLOCK_WORKSTATION,CPUS_CREDUI,CPUS_CHANGE_PASSWORD,CPUS_PLAP}){
        GUID list[]={helloID,providerID,GUID_NULL,filterID};
        BOOL allowed[]={TRUE,TRUE,TRUE,FALSE};
        if(f->Filter(scenario,0,list,allowed,4)!=S_OK || !allowed[0] || !allowed[1] ||
           !allowed[2] || allowed[3]) return 128;
    }
    puts("Registered filter preserved Windows providers outside the locked desktop.");
    return 0;
}
int wmain(int argc,wchar_t** argv){
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 32;
    const bool policy=argc==2 && pg::same(argv[1],L"--filter");
    int code=probe(policy || (argc==2 && pg::same(argv[1],L"--preflight")));
    if(!code && policy) code=filterCheck();
    CoUninitialize();return code;
}
