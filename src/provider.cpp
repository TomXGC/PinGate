#include "credential.h"
#include "session.h"
#include <shlguid.h>
namespace pg {
HINSTANCE module=nullptr;
namespace {
using Credential=ICredentialProviderCredential;
class Provider final : public ICredentialProvider,public ICredentialProviderSetUserArray,private Lifetime {
    ComPtr<ICredentialProvider> hello;
    ComPtr<ICredentialProviderSetUserArray> users;
    ComPtr<Credential> visible[64];
    DWORD count=0;
    Fields fields{};
    bool advised=false;
    void reset() noexcept {
        for(auto& c:visible) c.Reset();
        count=0;
    }
    HRESULT identifyFields() noexcept {
        fields={};
        DWORD n=0;
        if(FAILED(hello->GetFieldDescriptorCount(&n)) || n>128) return E_UNEXPECTED;
        for(DWORD i=0;i<n;++i){
            CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* d=nullptr;
            HRESULT hr=hello->GetFieldDescriptorAt(i,&d);
            if(FAILED(hr) || !d) return E_UNEXPECTED;
            if(d->guidFieldType==CPFG_CREDENTIAL_PROVIDER_LOGO) fields.logo=d->dwFieldID;
            if(d->guidFieldType==CPFG_CREDENTIAL_PROVIDER_LABEL) fields.title=d->dwFieldID;
            CoTaskMemFree(d->pszLabel); CoTaskMemFree(d);
        }
        return (fields.logo==MAXDWORD || fields.title==MAXDWORD)?E_NOTIMPL:S_OK;
    }
public:
    ~Provider(){if(advised) UnAdvise();}
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id==IID_IUnknown || id==__uuidof(ICredentialProvider))
            *out=static_cast<ICredentialProvider*>(this);
        else if(id==__uuidof(ICredentialProviderSetUserArray))
            *out=static_cast<ICredentialProviderSetUserArray*>(this);
        else return E_NOINTERFACE;
        AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetUsageScenario(CREDENTIAL_PROVIDER_USAGE_SCENARIO scenario,DWORD flags) override {
        if(advised) UnAdvise();
        reset(); users.Reset(); hello.Reset();
        if(!interactive(scenario) || !localConsole()) return E_NOTIMPL;
        Wiped<Record> record;
        if(!load(record.data) || !isBoundLock(record.data.sid)) return E_NOTIMPL;
        HRESULT hr=CoCreateInstance(helloID,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&hello));
        if(FAILED(hr)) return hr;
        if(FAILED(hr=hello.As(&users)) || FAILED(hr=hello->SetUsageScenario(scenario,flags)) ||
           FAILED(hr=identifyFields())){
            hello.Reset();users.Reset();return hr;
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE SetUserArray(ICredentialProviderUserArray* a) override {
        if(!users) return E_UNEXPECTED;
        reset();
        return users->SetUserArray(a);
    }
    HRESULT STDMETHODCALLTYPE SetSerialization(const Packet*) override {return E_NOTIMPL;}
    HRESULT STDMETHODCALLTYPE Advise(ICredentialProviderEvents* e,UINT_PTR ctx) override {
        if(!hello) return E_UNEXPECTED;
        HRESULT hr=hello->Advise(e,ctx); advised=SUCCEEDED(hr); return hr;
    }
    HRESULT STDMETHODCALLTYPE UnAdvise() override {
        reset();
        if(!advised || !hello) return S_OK;
        advised=false;
        return hello->UnAdvise();
    }
    HRESULT STDMETHODCALLTYPE GetFieldDescriptorCount(DWORD* n) override {
        return hello?hello->GetFieldDescriptorCount(n):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE GetFieldDescriptorAt(DWORD i,CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR** d) override {
        return hello?hello->GetFieldDescriptorAt(i,d):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE GetCredentialCount(DWORD* n,DWORD* def,BOOL* automatic) override {
        if(!n || !def || !automatic) return E_POINTER;
        *n=0; *def=CREDENTIAL_PROVIDER_NO_DEFAULT; *automatic=FALSE;
        reset();
        Wiped<Record> record;
        if(!hello || !localConsole() || !load(record.data) || !isBoundLock(record.data.sid)) return S_OK;
        DWORD total=0, originalDefault=0; BOOL requested=FALSE;
        HRESULT hr=hello->GetCredentialCount(&total,&originalDefault,&requested);
        if(FAILED(hr)) return hr;
        uiStatus(UiStep::Reenumerate,requested?S_OK:S_FALSE);
        if(total>ARRAYSIZE(visible)) return E_BOUNDS;
        for(DWORD i=0;i<total;i++){
            ComPtr<Credential> native;
            ComPtr<ICredentialProviderCredential2> tile;
            if(FAILED(hello->GetCredentialAt(i,&native)) || !native || FAILED(native.As(&tile))) continue;
            PWSTR sid=nullptr;
            const bool named=tile->GetUserSid(&sid)==S_OK && sid && *sid;
            const bool target=named && needsPhone(sid,record.data);
            CoTaskMemFree(sid);
            if(target){
                auto* wrapped=new(std::nothrow) Tile(tile.Get(),record.data.sid,fields);
                if(!wrapped){reset();return E_OUTOFMEMORY;}
                visible[count].Attach(static_cast<ICredentialProviderCredential2*>(wrapped));
            } else if(named && record.data.mode==Mode::protectPin){
                // Windows filters are provider-wide. Other named users retain
                // their native tile, never this account's second factor.
                visible[count]=native;
            } else continue;
            // Windows Hello can request another submission after it finishes
            // work asynchronously. Preserve that request only for our wrapped
            // tile. GetSerialization still requires the second factor.
            if(target && requested && i==originalDefault){
                *def=count; *automatic=TRUE;
            } else if(i==originalDefault && record.data.mode==Mode::protectPin) *def=count;
            ++count;
        }
        *n=count;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCredentialAt(DWORD i,Credential** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(i>=count) return E_INVALIDARG;
        return visible[i].CopyTo(out);
    }
};

class PinPolicy final : public ICredentialProviderFilter,private Lifetime {
public:
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown && id!=__uuidof(ICredentialProviderFilter)) return E_NOINTERFACE;
        *out=static_cast<ICredentialProviderFilter*>(this);
        AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Filter(CREDENTIAL_PROVIDER_USAGE_SCENARIO usage,DWORD,GUID* ids,
                                     BOOL* allowed,DWORD count) override {
        if(!interactive(usage) || !localConsole()) return S_OK;
        Wiped<Record> state;
        if(!load(state.data) || state.data.mode!=Mode::protectPin || !isBoundLock(state.data.sid)) return S_OK;
        // If this build of Windows can no longer provide the documented Hello
        // UI contract, leave the built-in recovery routes undisturbed.
        Provider probe;
        if(SUCCEEDED(probe.SetUsageScenario(usage,0)))
            applyPolicy(true,usage,state.data.mode,ids,allowed,count);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE UpdateRemoteCredential(const Packet*,Packet*) override {return E_NOTIMPL;}
};

class Factory final : public IClassFactory,private Lifetime {
    bool forFilter;
public:
    explicit Factory(bool f):forFilter(f){}
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id!=IID_IUnknown && id!=IID_IClassFactory) return E_NOINTERFACE;
        *out=static_cast<IClassFactory*>(this); AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* parent,REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(parent) return CLASS_E_NOAGGREGATION;
        IUnknown* obj=forFilter ? static_cast<IUnknown*>(new(std::nothrow) PinPolicy()) :
                                  static_cast<ICredentialProvider*>(new(std::nothrow) Provider());
        if(!obj) return E_OUTOFMEMORY;
        HRESULT hr=obj->QueryInterface(id,out);obj->Release();return hr;
    }
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override {
        if(lock) InterlockedIncrement(&objects); else InterlockedDecrement(&objects);
        return S_OK;
    }
};
}
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){
    if(why==DLL_PROCESS_ATTACH) pg::module=h;
    return TRUE;
}
extern "C" _Use_decl_annotations_ HRESULT WINAPI DllGetClassObject(REFCLSID id,REFIID iid,void** out){
    if(!out) return E_POINTER;
    *out=nullptr;
    if(id!=pg::providerID && id!=pg::filterID) return CLASS_E_CLASSNOTAVAILABLE;
    auto* factory=new(std::nothrow) pg::Factory(id==pg::filterID);
    if(!factory) return E_OUTOFMEMORY;
    HRESULT hr=factory->QueryInterface(iid,out);
    factory->Release();return hr;
}
extern "C" _Use_decl_annotations_ HRESULT WINAPI DllCanUnloadNow(){return pg::objects==0 ? S_OK:S_FALSE;}
