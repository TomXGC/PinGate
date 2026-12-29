#pragma once
#include "gate.h"
#include "phone.h"
#include "compat.h"
#include <new>

namespace pg {
inline LONG objects=0;
struct Lifetime {
    LONG refs=1;
    Lifetime(){ InterlockedIncrement(&objects); }
    ~Lifetime(){ InterlockedDecrement(&objects); }
    Lifetime(const Lifetime&)=delete;
};
#define PG_REFCOUNT() \
    ULONG STDMETHODCALLTYPE AddRef() override {return InterlockedIncrement(&refs);} \
    ULONG STDMETHODCALLTYPE Release() override {const LONG n=InterlockedDecrement(&refs); if(!n) delete this; return n;}

// LogonUI requires the same credential identity it originally advised.
// Field data always passes straight through to the system implementation.
class Events final : public ICredentialProviderCredentialEvents2,private Lifetime {
    ComPtr<ICredentialProviderCredentialEvents> ui;
    ComPtr<ICredentialProviderCredentialEvents2> ui2;
    ICredentialProviderCredential* outer; // weak; detached by UnAdvise
public:
    Events(ICredentialProviderCredentialEvents* e,ICredentialProviderCredential* tile)
        :ui(e),outer(tile){ui.As(&ui2);}
    void detach() noexcept {outer=nullptr;ui2.Reset();ui.Reset();}
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id==IID_IUnknown || id==__uuidof(ICredentialProviderCredentialEvents) ||
                      (id==__uuidof(ICredentialProviderCredentialEvents2) && ui2))
            *out=static_cast<ICredentialProviderCredentialEvents2*>(this);
        // Hello can request a newer UI callback than the installed public
        // SDK describes. Only the original LogonUI event sink can supply it.
        // Never delegate the credential object's own QueryInterface.
        else return ui?ui->QueryInterface(id,out):E_NOINTERFACE;
        AddRef();return S_OK;
    }
    using C=ICredentialProviderCredential*;
    HRESULT STDMETHODCALLTYPE SetFieldState(C,DWORD i,CREDENTIAL_PROVIDER_FIELD_STATE v) override {
        return ui?ui->SetFieldState(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldInteractiveState(C,DWORD i,CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE v) override {
        return ui?ui->SetFieldInteractiveState(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldString(C,DWORD i,PCWSTR v) override {
        return ui?ui->SetFieldString(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldCheckbox(C,DWORD i,BOOL b,PCWSTR v) override {
        return ui?ui->SetFieldCheckbox(outer,i,b,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldBitmap(C,DWORD i,HBITMAP v) override {
        return ui?ui->SetFieldBitmap(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldComboBoxSelectedItem(C,DWORD i,DWORD v) override {
        return ui?ui->SetFieldComboBoxSelectedItem(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE DeleteFieldComboBoxItem(C,DWORD i,DWORD v) override {
        return ui?ui->DeleteFieldComboBoxItem(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE AppendFieldComboBoxItem(C,DWORD i,PCWSTR v) override {
        return ui?ui->AppendFieldComboBoxItem(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldSubmitButton(C,DWORD i,DWORD v) override {
        return ui?ui->SetFieldSubmitButton(outer,i,v):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE OnCreatingWindow(HWND* owner) override {
        return ui?ui->OnCreatingWindow(owner):E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE BeginFieldUpdates() override {
        return ui2?ui2->BeginFieldUpdates():E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE EndFieldUpdates() override {
        return ui2?ui2->EndFieldUpdates():E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE SetFieldOptions(C,DWORD id,CREDENTIAL_PROVIDER_CREDENTIAL_FIELD_OPTIONS v) override {
        return ui2?ui2->SetFieldOptions(outer,id,v):E_UNEXPECTED;
    }
};

struct Fields {DWORD logo=MAXDWORD, title=MAXDWORD;};
class Tile final : public ICredentialProviderCredential2,
                   public ICredentialProviderCredentialWithFieldOptions,
                   public IConnectableCredentialProviderCredential,private Lifetime {
    ComPtr<ICredentialProviderCredential2> hello;
    ComPtr<ICredentialProviderCredentialWithFieldOptions> options;
    ComPtr<IConnectableCredentialProviderCredential> connection;
    ComPtr<Events> events;
    wchar_t sid[sidChars]{};
    Fields fields;
    ULONG generation=0;
    bool busy=false;
    bool advisedNative=false;
    bool stillBound() noexcept {
        PWSTR s=nullptr;
        bool match=hello->GetUserSid(&s)==S_OK && same(sid,s);
        CoTaskMemFree(s);
        return match;
    }
public:
    Tile(ICredentialProviderCredential2* sys,PCWSTR account,Fields f):hello(sys),fields(f){
        StringCchCopyW(sid,ARRAYSIZE(sid),account);
        hello.As(&options);
        hello.As(&connection);
    }
    ~Tile(){ if(events) UnAdvise(); }
    PG_REFCOUNT()
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(id==IID_IUnknown || id==__uuidof(ICredentialProviderCredential) ||
            id==__uuidof(ICredentialProviderCredential2))
            *out=static_cast<ICredentialProviderCredential2*>(this);
        else if(id==__uuidof(ICredentialProviderCredentialWithFieldOptions) && options)
            *out=static_cast<ICredentialProviderCredentialWithFieldOptions*>(this);
        else if(id==__uuidof(IConnectableCredentialProviderCredential) && connection)
            *out=static_cast<IConnectableCredentialProviderCredential*>(this);
        else return E_NOINTERFACE;
        AddRef(); return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Advise(ICredentialProviderCredentialEvents* e) override {
        if(!e) return E_POINTER;
        if(events) UnAdvise();
        events.Attach(new(std::nothrow) Events(e,static_cast<ICredentialProviderCredential2*>(this)));
        if(!events) return E_OUTOFMEMORY;
        HRESULT hr=hello->Advise(events.Get());
        uiStatus(UiStep::Advice,hr);
        advisedNative=SUCCEEDED(hr);
        // Windows explicitly permits a credential to opt out of notifications.
        // Our own dialog still needs the outer LogonUI parent in that case.
        if(hr==E_NOTIMPL || hr==E_NOINTERFACE) return S_OK;
        if(FAILED(hr) && events){events->detach();events.Reset();}
        return hr;
    }
    HRESULT STDMETHODCALLTYPE UnAdvise() override {
        ++generation;
        ComPtr<Events> old;
        old.Swap(events);
        if(!old) return S_OK;
        old->detach();
        if(!advisedNative) return S_OK;
        advisedNative=false;
        return hello->UnAdvise();
    }
    HRESULT STDMETHODCALLTYPE SetSelected(BOOL* automatic) override {
        ++generation;
        const auto hr=hello->SetSelected(automatic);
        uiStatus(UiStep::Selected,hr);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE SetDeselected() override {
        ++generation;
        return hello->SetDeselected();
    }
    HRESULT STDMETHODCALLTYPE GetFieldState(DWORD i,CREDENTIAL_PROVIDER_FIELD_STATE* a,
                                     CREDENTIAL_PROVIDER_FIELD_INTERACTIVE_STATE* b) override {
        return hello->GetFieldState(i,a,b);
    }
    HRESULT STDMETHODCALLTYPE GetStringValue(DWORD i,PWSTR* v) override {
        return i==fields.title ? SHStrDupW(label,v) : hello->GetStringValue(i,v);
    }
    HRESULT STDMETHODCALLTYPE GetBitmapValue(DWORD i,HBITMAP* v) override {
        if(i!=fields.logo) return hello->GetBitmapValue(i,v);
        if(!v) return E_POINTER;
        *v=phoneLogo();
        return *v?S_OK:E_OUTOFMEMORY;
    }
    HRESULT STDMETHODCALLTYPE GetCheckboxValue(DWORD i,BOOL* b,PWSTR* v) override {
        return hello->GetCheckboxValue(i,b,v);
    }
    HRESULT STDMETHODCALLTYPE GetSubmitButtonValue(DWORD i,DWORD* adj) override {
        return hello->GetSubmitButtonValue(i,adj);
    }
    HRESULT STDMETHODCALLTYPE GetComboBoxValueCount(DWORD i,DWORD* n,DWORD* selected) override {
        return hello->GetComboBoxValueCount(i,n,selected);
    }
    HRESULT STDMETHODCALLTYPE GetComboBoxValueAt(DWORD i,DWORD item,PWSTR* v) override {
        return hello->GetComboBoxValueAt(i,item,v);
    }
    HRESULT STDMETHODCALLTYPE SetStringValue(DWORD i,PCWSTR v) override {
        // No inspection, comparison, retention or reproduction of any system field.
        return hello->SetStringValue(i,v);
    }
    HRESULT STDMETHODCALLTYPE SetCheckboxValue(DWORD i,BOOL b) override {
        return hello->SetCheckboxValue(i,b);
    }
    HRESULT STDMETHODCALLTYPE SetComboBoxSelectedValue(DWORD i,DWORD v) override {
        return hello->SetComboBoxSelectedValue(i,v);
    }
    HRESULT STDMETHODCALLTYPE CommandLinkClicked(DWORD i) override {return hello->CommandLinkClicked(i);}
    HRESULT STDMETHODCALLTYPE GetUserSid(PWSTR* s) override {return hello->GetUserSid(s);}
    HRESULT STDMETHODCALLTYPE GetFieldOptions(DWORD i,CREDENTIAL_PROVIDER_CREDENTIAL_FIELD_OPTIONS* v) override {
        return options?options->GetFieldOptions(i,v):E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE Connect(IQueryContinueWithStatus* v) override {
        const auto hr=connection?connection->Connect(v):E_NOINTERFACE;
        uiStatus(UiStep::Connect,hr);
        return hr;
    }
    HRESULT STDMETHODCALLTYPE Disconnect() override {
        ++generation;
        return connection?connection->Disconnect():E_NOINTERFACE;
    }
    HRESULT STDMETHODCALLTYPE ReportResult(NTSTATUS s,NTSTATUS sub,PWSTR* text,StatusIcon* icon) override {
        if(s<0) clearFailedTrial(sid);
        return hello->ReportResult(s,sub,text,icon);
    }
    HRESULT STDMETHODCALLTYPE GetSerialization(Response* r,Packet* p,PWSTR* text,StatusIcon* icon) override {
        if(!r || !p || !text || !icon){
            uiStatus(UiStep::Submit,E_POINTER);return E_POINTER;
        }
        *r=CPGSR_NO_CREDENTIAL_NOT_FINISHED; *p={}; *text=nullptr; *icon=CPSI_NONE;
        if(busy){uiStatus(UiStep::Submit,E_PENDING);return E_PENDING;}
        if(!events){
            uiStatus(UiStep::Submit,E_UNEXPECTED);
            *icon=CPSI_ERROR;
            SHStrDupW(L"手机验证窗口未就绪，请切换到原 PIN 入口。",text);
            return E_UNEXPECTED;
        }
        if(!localConsole() || !stillBound()){
            uiStatus(UiStep::Submit,E_ACCESSDENIED);return E_ACCESSDENIED;
        }
        uiStatus(UiStep::Submit,S_OK);
        // The modal dialog runs a nested message loop. Hold this object alive
        // and invalidate the request if LogonUI changes tiles/cancels meanwhile.
        ComPtr<ICredentialProviderCredential2> hold(static_cast<ICredentialProviderCredential2*>(this));
        const auto selection=generation;
        busy=true;
        bool challenged=false;
        auto native=[this](Response* a,Packet* b,PWSTR* c,StatusIcon* d){
            HRESULT hr=hello->GetSerialization(a,b,c,d);
            uiStatus(UiStep::SystemResponse,hr==S_OK?static_cast<HRESULT>(*a):hr);
            return hr;
        };
        auto challenge=[&](){
            challenged=true;
            HWND owner=nullptr;
            if(selection!=generation || !events || !stillBound()){
                uiStatus(UiStep::WindowOwner,E_ABORT);return false;
            }
            HRESULT h=events->OnCreatingWindow(&owner);
            uiStatus(UiStep::WindowOwner,FAILED(h)?h:owner?S_OK:E_HANDLE);
            return SUCCEEDED(h) &&
                phone(owner,sid) && selection==generation && events && localConsole() && stillBound();
        };
        HRESULT hr=submit(native,challenge,r,p,text,icon);
        if(challenged && *r!=CPGSR_RETURN_CREDENTIAL_FINISHED && selection==generation && events){
            clearFailedTrial(sid);
            hello->SetDeselected();
            BOOL ignored=FALSE;
            if(selection==generation && events) hello->SetSelected(&ignored);
        }
        busy=false;
        if(FAILED(hr) && !*text && *r==CPGSR_NO_CREDENTIAL_NOT_FINISHED){
            *icon=CPSI_ERROR;
            wchar_t msg[112]{};
            StringCchPrintfW(msg,ARRAYSIZE(msg),L"PinGate 无法提交本次登录 (0x%08lX)。请切换到原 PIN 入口。",hr);
            return SHStrDupW(msg,text);
        }
        return hr;
    }
};
}
