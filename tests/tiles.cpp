// Use a synthetic Windows provider and a simulated second-factor answer only.
// No native user data, registry entries, Windows login, or desktop input.
#include "credential.h"
#include "session.h"
#include <shlguid.h>
#include <stdio.h>

namespace pg {
void clearFailedTrial(const wchar_t*) noexcept {}
namespace fixture {
constexpr wchar_t user[]=L"S-1-5-21-1024-1024-1024-1001";
constexpr wchar_t secondUser[]=L"S-1-5-21-1024-1024-1024-1002";
Mode mode=Mode::trial;
bool healthy=true,allow=false,ready=true;
bool sessionLocked=true,appOpen=true;
bool locked(PCWSTR sid){return sessionLocked && appOpen && same(sid,user);}
bool noNativeEvents=false,requestUpdate=false;
bool requireExtraUi=false,extraUiSupported=false;
constexpr GUID sampleUiExtension{0x6718f60b,0x9ee6,0x4172,{0x87,0x15,0x94,0xe8,0x10,0x32,0xc2,0x99}};
bool invalidate=false,wrongAccount=false;
unsigned prompts=0;
ICredentialProviderCredential* selected=nullptr;
ICredentialProviderCredential* notified=nullptr;
bool read(Record& r){
    r.mode=mode;
    StringCchCopyW(r.sid,sidChars,user);
    return healthy;
}
bool ask(HWND,PCWSTR target){
    if(!same(target,user)) return false;
    ++prompts;
    if(invalidate) selected->SetDeselected();
    return allow;
}
#define STUB(METHOD,PARAM) HRESULT STDMETHODCALLTYPE METHOD PARAM override {return E_NOTIMPL;}
class Screen final : public ICredentialProviderCredentialEvents,private Lifetime {
public:
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** v) override {
        *v=nullptr;
        if(id!=IID_IUnknown && id!=__uuidof(ICredentialProviderCredentialEvents) &&
           !(extraUiSupported && id==sampleUiExtension)) return E_NOINTERFACE;
        *v=static_cast<ICredentialProviderCredentialEvents*>(this);
        AddRef();return S_OK;
    }
    using C=ICredentialProviderCredential*;
    STUB(SetFieldState,(C,DWORD,CREDENTIAL_PROVIDER_FIELD_STATE))
    STUB(SetFieldInteractiveState,(C,DWORD,CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE))
    HRESULT STDMETHODCALLTYPE SetFieldString(C c,DWORD,PCWSTR) override {notified=c;return S_OK;}
    STUB(SetFieldCheckbox,(C,DWORD,BOOL,PCWSTR))
    STUB(SetFieldBitmap,(C,DWORD,HBITMAP))
    STUB(SetFieldComboBoxSelectedItem,(C,DWORD,DWORD))
    STUB(DeleteFieldComboBoxItem,(C,DWORD,DWORD))
    STUB(AppendFieldComboBoxItem,(C,DWORD,PCWSTR))
    STUB(SetFieldSubmitButton,(C,DWORD,DWORD))
    HRESULT STDMETHODCALLTYPE OnCreatingWindow(HWND* h) override {*h=nullptr;return S_OK;}
};
class Sample final : public ICredentialProviderCredential2,private Lifetime {
    PCWSTR sid;
    ComPtr<ICredentialProviderCredentialEvents> screen;
public:
    explicit Sample(PCWSTR s):sid(s){}
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** v) override {
        *v=nullptr;
        if(id!=IID_IUnknown && id!=__uuidof(ICredentialProviderCredential) &&
           id!=__uuidof(ICredentialProviderCredential2)) return E_NOINTERFACE;
        *v=static_cast<ICredentialProviderCredential2*>(this);AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Advise(ICredentialProviderCredentialEvents* v) override {
        if(noNativeEvents) return E_NOTIMPL;
        if(requireExtraUi){
            IUnknown* extra=nullptr;
            HRESULT hr=v->QueryInterface(sampleUiExtension,reinterpret_cast<void**>(&extra));
            if(FAILED(hr)) return hr;
            extra->Release();
        }
        screen=v;
        return screen->SetFieldString(this,1,L"test");
    }
    HRESULT STDMETHODCALLTYPE UnAdvise() override {screen.Reset();return S_OK;}
    HRESULT STDMETHODCALLTYPE GetUserSid(PWSTR* out) override {
        *out=nullptr;
        if(!sid) return S_FALSE;
        return SHStrDupW(wrongAccount?secondUser:sid,out);
    }
    HRESULT STDMETHODCALLTYPE SetSelected(BOOL* automatic) override {*automatic=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE SetDeselected() override {return S_OK;}
    STUB(GetFieldState,(DWORD,CREDENTIAL_PROVIDER_FIELD_STATE*,CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE*))
    STUB(GetStringValue,(DWORD,PWSTR*))
    STUB(GetBitmapValue,(DWORD,HBITMAP*))
    STUB(GetCheckboxValue,(DWORD,BOOL*,PWSTR*))
    STUB(GetSubmitButtonValue,(DWORD,DWORD*))
    STUB(GetComboBoxValueCount,(DWORD,DWORD*,DWORD*))
    STUB(GetComboBoxValueAt,(DWORD,DWORD,PWSTR*))
    STUB(SetStringValue,(DWORD,PCWSTR))
    STUB(SetCheckboxValue,(DWORD,BOOL))
    STUB(SetComboBoxSelectedValue,(DWORD,DWORD))
    STUB(CommandLinkClicked,(DWORD))
    STUB(ReportResult,(NTSTATUS,NTSTATUS,PWSTR*,StatusIcon*))
    HRESULT STDMETHODCALLTYPE GetSerialization(Response* r,Packet* p,PWSTR*,StatusIcon*) override {
        if(!ready) return S_OK;
        *r=CPGSR_RETURN_CREDENTIAL_FINISHED;
        p->cbSerialization=1;
        p->rgbSerialization=static_cast<BYTE*>(CoTaskMemAlloc(1));
        if(!p->rgbSerialization) return E_OUTOFMEMORY;
        *p->rgbSerialization=0;
        return S_OK;
    }
};
class Source final : public ICredentialProvider,public ICredentialProviderSetUserArray,private Lifetime {
public:
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** v) override {
        *v=nullptr;
        if(id==IID_IUnknown || id==__uuidof(ICredentialProvider)) *v=static_cast<ICredentialProvider*>(this);
        else if(id==__uuidof(ICredentialProviderSetUserArray)) *v=static_cast<ICredentialProviderSetUserArray*>(this);
        else return E_NOINTERFACE;
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO,DWORD) override {return S_OK;}
    STUB(SetSerialization,(const Packet*))
    HRESULT STDMETHODCALLTYPE SetUserArray(ICredentialProviderUserArray*) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE Advise(ICredentialProviderEvents*,UINT_PTR) override {return S_OK;}
    HRESULT STDMETHODCALLTYPE UnAdvise() override {return S_OK;}
    HRESULT STDMETHODCALLTYPE GetFieldDescriptorCount(DWORD* n) override {*n=2;return S_OK;}
    HRESULT STDMETHODCALLTYPE GetFieldDescriptorAt(DWORD i,CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** v) override {
        auto d=static_cast<CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR*>(CoTaskMemAlloc(sizeof(**v)));
        if(!d) return E_OUTOFMEMORY;
        *d={};d->dwFieldID=i;d->guidFieldType=i?CPFG_CREDENTIAL_PROVIDER_LABEL:CPFG_CREDENTIAL_PROVIDER_LOGO;
        *v=d;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCredentialCount(DWORD* n,DWORD* index,BOOL* signIn) override {
        *n=3;*index=1;*signIn=requestUpdate;return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCredentialAt(DWORD i,ICredentialProviderCredential** c) override {
        *c=new Sample(i==0?secondUser:i==1?user:nullptr);return S_OK;
    }
};
HRESULT activate(REFCLSID id,IUnknown*,DWORD,REFIID iid,void** v){
    if(id!=helloID) return E_UNEXPECTED;
    Source* s=new Source();
    HRESULT r=s->QueryInterface(iid,v);
    s->Release();return r;
}
#undef STUB
}
HBITMAP phoneLogo() noexcept {return CreateBitmap(1,1,1,1,nullptr);}
}
namespace pg { bool phone(HWND owner,const wchar_t* sid) noexcept {return fixture::ask(owner,sid);} }
// Substitute the system provider and store only within this executable.
#define CoCreateInstance fixture::activate
#define load fixture::read
#define isBoundLock fixture::locked
#include "../src/provider.cpp"
#undef isBoundLock
#undef load
#undef CoCreateInstance
using namespace pg;
using namespace pg::fixture;
#define T(t) do {if(!(t)){fprintf(stderr,"Tile failure at %d: %s\n",__LINE__,#t);return 1;}}while(0)

static int run(){
    Provider provider;
    T(provider.SetUsageScenario(CPUS_CREDUI,0)==E_NOTIMPL);
    healthy=false;T(provider.SetUsageScenario(CPUS_LOGON,0)==E_NOTIMPL);healthy=true;
    T(provider.SetUsageScenario(CPUS_LOGON,0)==S_OK);
    DWORD n=0,index=0;BOOL automatic=TRUE;
    T(provider.GetCredentialCount(&n,&index,&automatic)==S_OK && n==1 && !automatic);
    T(index==CREDENTIAL_PROVIDER_NO_DEFAULT);
    ComPtr<ICredentialProviderCredential> c;
    T(provider.GetCredentialAt(0,&c)==S_OK);
    selected=c.Get();
    PWSTR text=nullptr;
    T(c->GetStringValue(1,&text)==S_OK && same(text,label));CoTaskMemFree(text);
    ComPtr<Screen> ui;ui.Attach(new Screen());
    T(c->Advise(ui.Get())==S_OK && notified==selected);
    T(c->SetSelected(&automatic)==S_OK && !automatic);
    Response r{};Packet p{};StatusIcon icon{};
    auto request=[&](){
        HRESULT hr=c->GetSerialization(&r,&p,&text,&icon);
        CoTaskMemFree(text);text=nullptr;return hr;
    };
    ready=false;T(request()==S_OK && !p.rgbSerialization && prompts==0);
    ready=true;allow=false;T(request()==S_OK && !p.rgbSerialization && prompts==1);
    allow=true;invalidate=true;T(request()==S_OK && !p.rgbSerialization && prompts==2);
    invalidate=false;wrongAccount=true;T(FAILED(request()) && !p.rgbSerialization && prompts==2);
    wrongAccount=false;T(request()==S_OK && p.rgbSerialization && p.clsidCredentialProvider==providerID && prompts==3);
    discard(&p);
    T(c->UnAdvise()==S_OK);T(FAILED(request()) && prompts==3);
    c.Reset();
    requestUpdate=true;noNativeEvents=true;allow=false;
    T(provider.GetCredentialCount(&n,&index,&automatic)==S_OK && n==1 && index==0 && automatic);
    T(provider.GetCredentialAt(0,&c)==S_OK);
    selected=c.Get();
    T(c->Advise(ui.Get())==S_OK);
    T(request()==S_OK && !p.rgbSerialization && prompts==4);
    allow=true;
    T(request()==S_OK && p.rgbSerialization && p.clsidCredentialProvider==providerID && prompts==5);
    discard(&p);
    T(c->UnAdvise()==S_OK);
    c.Reset();noNativeEvents=false;requestUpdate=false;
    // Reproduce the E_NOINTERFACE returned on this machine, then test a
    // system that does implement the optional UI extension. The second
    // factor must be required in both cases, including after a cancellation.
    requireExtraUi=true;
    for(int available=0;available<=1;++available){
        extraUiSupported=available!=0;
        T(provider.GetCredentialCount(&n,&index,&automatic)==S_OK && n==1);
        T(provider.GetCredentialAt(0,&c)==S_OK);
        notified=nullptr;
        selected=c.Get();
        T(c->Advise(ui.Get())==S_OK);
        T(extraUiSupported?notified==selected:notified==nullptr);
        const auto before=prompts;
        allow=false;
        T(request()==S_OK && !p.rgbSerialization && prompts==before+1);
        allow=true;
        T(request()==S_OK && p.rgbSerialization && prompts==before+2);
        discard(&p);
        T(c->UnAdvise()==S_OK);
        c.Reset();
    }
    requireExtraUi=false;
    puts("Optional UI integration and E_NOINTERFACE regression passed.");
    mode=Mode::protectPin;
    T(provider.SetUsageScenario(CPUS_UNLOCK_WORKSTATION,0)==S_OK);
    T(provider.GetCredentialCount(&n,&index,&automatic)==S_OK && n==2 && index==1 && !automatic);
    T(provider.GetCredentialAt(0,&c)==S_OK);
    T(c->GetStringValue(1,&text)==E_NOTIMPL);
    c.Reset();
    PinPolicy policy;
    GUID ids[]={helloID,providerID,GUID_NULL};BOOL allowed[]={TRUE,TRUE,TRUE};
    healthy=false;
    T(policy.Filter(CPUS_LOGON,0,ids,allowed,3)==S_OK && allowed[0]);
    healthy=true;
    T(policy.Filter(CPUS_LOGON,0,ids,allowed,3)==S_OK && !allowed[0] && allowed[1] && allowed[2]);
    allowed[0]=TRUE;
    sessionLocked=false;
    T(provider.GetCredentialCount(&n,&index,&automatic)==S_OK && !n);
    T(provider.SetUsageScenario(CPUS_LOGON,0)==E_NOTIMPL);
    T(provider.SetUsageScenario(CPUS_UNLOCK_WORKSTATION,0)==E_NOTIMPL);
    T(policy.Filter(CPUS_LOGON,0,ids,allowed,3)==S_OK && allowed[0] && allowed[1] && allowed[2]);
    T(policy.Filter(CPUS_UNLOCK_WORKSTATION,0,ids,allowed,3)==S_OK && allowed[0]);
    puts("A normal sign-in never replaces the built-in PIN, including in protected mode.");
    sessionLocked=true;
    appOpen=false;
    T(provider.SetUsageScenario(CPUS_LOGON,0)==E_NOTIMPL);
    T(policy.Filter(CPUS_LOGON,0,ids,allowed,3)==S_OK && allowed[0]);
    T(policy.Filter(CPUS_UNLOCK_WORKSTATION,0,ids,allowed,3)==S_OK && allowed[0]);
    appOpen=true;
    T(policy.Filter(CPUS_UNLOCK_WORKSTATION,0,ids,allowed,3)==S_OK && !allowed[0] && allowed[1] && allowed[2]);
    puts("Exiting the app restores the original PIN, reopening it restores lock protection.");
    return 0;
}
int wmain(){
    T(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    T(run()==0);T(objects==0);
    CoUninitialize();
    puts("Synthetic credential flow, SID isolation, reentrant cancellation and recovery passed.");
    return 0;
}
