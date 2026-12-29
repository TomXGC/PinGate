#include "install.h"
#include "session.h"
#include "resource.h"
#include <shlobj.h>
#include <shlguid.h>
#include <initializer_list>
namespace pg {
namespace {
constexpr wchar_t uiPath[]=L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Authentication\\LogonUI";
struct Registration {
    wchar_t cls[160]{}, inproc[196]{}, entry[224]{};
    explicit Registration(bool policy) {
        auto id=policy?filterStr:providerStr;
        StringCchPrintfW(cls,ARRAYSIZE(cls),L"SOFTWARE\\Classes\\CLSID\\%s",id);
        StringCchPrintfW(inproc,ARRAYSIZE(inproc),L"%s\\InprocServer32",cls);
        StringCchPrintfW(entry,ARRAYSIZE(entry),L"%s%s\\%s",authPath,
                   policy?L"Credential Provider Filters":L"Credential Providers",id);
    }
};
struct Location {
    wchar_t dir[MAX_PATH]{}, dll[MAX_PATH]{};
    bool valid=false;
    Location(){
        PWSTR root=nullptr;
        if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_ProgramFilesX64,KF_FLAG_DEFAULT,nullptr,&root))){
            valid=SUCCEEDED(StringCchPrintfW(dir,MAX_PATH,L"%s\\PinGate Offline",root)) &&
                 SUCCEEDED(StringCchPrintfW(dll,MAX_PATH,L"%s\\PinGate.dll",dir));
        }
        CoTaskMemFree(root);
    }
    bool directory() const {
        if(!valid) return false;
        const auto attr=GetFileAttributesW(dir);
        return attr!=INVALID_FILE_ATTRIBUTES && (attr&FILE_ATTRIBUTE_DIRECTORY) &&
               !(attr&FILE_ATTRIBUTE_REPARSE_POINT);
    }
};
bool exists(PCWSTR name) noexcept {
    Key key;
    LONG r=RegOpenKeyExW(HKEY_LOCAL_MACHINE,name,0,KEY_READ,&key.h);
    return r!=ERROR_FILE_NOT_FOUND && r!=ERROR_PATH_NOT_FOUND;
}
bool eraseKey(PCWSTR name) noexcept {
    const auto r=RegDeleteKeyW(HKEY_LOCAL_MACHINE,name);
    return r==ERROR_SUCCESS || r==ERROR_FILE_NOT_FOUND || r==ERROR_PATH_NOT_FOUND;
}
bool removeClass(const Registration& reg) noexcept {
    // Always remove the LogonUI selection first. Do not delete subtrees.
    return eraseKey(reg.entry) && eraseKey(reg.inproc) && eraseKey(reg.cls);
}
bool makeKey(PCWSTR path,Key& key) noexcept {
    DWORD disp=0;
    return RegCreateKeyExW(HKEY_LOCAL_MACHINE,path,0,nullptr,0,KEY_READ|KEY_WRITE,
               nullptr,&key.h,&disp)==ERROR_SUCCESS && disp==REG_CREATED_NEW_KEY;
}
bool putText(HKEY key,PCWSTR name,PCWSTR value) noexcept {
    return RegSetValueExW(key,name,0,REG_SZ,reinterpret_cast<const BYTE*>(value),
               static_cast<DWORD>((wcslen(value)+1)*sizeof(wchar_t)))==ERROR_SUCCESS;
}
bool addClass(const Registration& reg,const Location& path,PCWSTR name) noexcept {
    if(!path.valid || exists(reg.entry) || exists(reg.cls)) return false;
    Key cls,inproc,entry;
    if(!makeKey(reg.cls,cls)) return false;
    if(putText(cls.h,nullptr,name) && makeKey(reg.inproc,inproc) &&
       putText(inproc.h,nullptr,path.dll) && putText(inproc.h,L"ThreadingModel",L"Apartment") &&
       makeKey(reg.entry,entry) && putText(entry.h,nullptr,name)) return true;
    removeClass(reg); return false;
}
bool resource(const void*& bytes,DWORD& length,WORD id=IDR_PLUGIN) noexcept {
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
    if(!r) return false;
    length=SizeofResource(nullptr,r);
    HGLOBAL h=LoadResource(nullptr,r);
    bytes=h?LockResource(h):nullptr;
    return bytes && length>4096;
}
bool sameBuild(const Location& path,WORD id=IDR_PLUGIN) noexcept {
    if(!path.directory()) return false;
    const void* data=nullptr; DWORD size=0;
    if(!resource(data,size,id)) return false;
    HANDLE f=CreateFileW(path.dll,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                            FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(f==INVALID_HANDLE_VALUE) return false;
    BY_HANDLE_FILE_INFORMATION info{};
    bool ok=GetFileInformationByHandle(f,&info) && !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT) &&
        info.nFileSizeHigh==0 && info.nFileSizeLow==size;
    BYTE buffer[4096]{};
    for(DWORD at=0;ok && at<size;){
        const DWORD chunk=(size-at>sizeof(buffer))?static_cast<DWORD>(sizeof(buffer)):size-at;
        DWORD read=0;
        ok=ReadFile(f,buffer,chunk,&read,nullptr) && read==chunk &&
              !memcmp(buffer,static_cast<const BYTE*>(data)+at,chunk);
        at+=chunk;
    }
    CloseHandle(f); return ok;
}
bool writePlugin(const Location& path) noexcept {
    const void* data=nullptr; DWORD size=0;
    if(!path.valid || !resource(data,size)) return false;
    PSECURITY_DESCRIPTOR sd=nullptr;
    if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(
       L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;GRGX;;;BU)",
       SDDL_REVISION_1,&sd,nullptr)) return false;
    SECURITY_ATTRIBUTES sa{sizeof(sa),sd,FALSE};
    const BOOL made=CreateDirectoryW(path.dir,&sa);
    LocalFree(sd);
    if(!made || !path.directory()) return false;
    HANDLE f=CreateFileW(path.dll,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE){RemoveDirectoryW(path.dir);return false;}
    DWORD written=0;
    const bool ok=WriteFile(f,data,size,&written,nullptr) && written==size && FlushFileBuffers(f);
    CloseHandle(f);
    if(ok && sameBuild(path)) return true;
    DeleteFileW(path.dll); RemoveDirectoryW(path.dir); return false;
}
bool removeFile(const Location& path) noexcept {
    if(!path.valid) return false;
    if(!path.directory()) return GetFileAttributesW(path.dir)==INVALID_FILE_ATTRIBUTES &&
                                    GetLastError()==ERROR_FILE_NOT_FOUND;
    const DWORD a=GetFileAttributesW(path.dll);
    if(a==INVALID_FILE_ATTRIBUTES){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND) return false;
    } else {
        if((a&FILE_ATTRIBUTE_REPARSE_POINT) || !sameBuild(path)) return false;
        if(!DeleteFileW(path.dll)) return false;
    }
    return RemoveDirectoryW(path.dir)!=FALSE;
}
bool matchesClass(const Registration& reg,const Location& path) noexcept {
    wchar_t actual[MAX_PATH]{};
    return path.valid && getText(HKEY_LOCAL_MACHINE,reg.inproc,nullptr,actual,MAX_PATH) &&
        same(actual,path.dll) && exists(reg.entry);
}
bool helloAvailable() noexcept {
    for(auto scenario:{CPUS_LOGON,CPUS_UNLOCK_WORKSTATION}){
        ComPtr<ICredentialProvider> system;
        ComPtr<ICredentialProviderSetUserArray> userList;
        if(FAILED(CoCreateInstance(helloID,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&system))) ||
           FAILED(system.As(&userList)) || FAILED(system->SetUsageScenario(scenario,0))) return false;
        DWORD count=0;
        if(FAILED(system->GetFieldDescriptorCount(&count)) || count>128) return false;
        bool hasTitle=false,hasLogo=false;
        for(DWORD i=0;i<count;i++){
            CREDENTIAL_PROVIDER_FIELD_DESCRIPTOR* d=nullptr;
            if(FAILED(system->GetFieldDescriptorAt(i,&d)) || !d) return false;
            if(d->guidFieldType==CPFG_CREDENTIAL_PROVIDER_LABEL) hasTitle=true;
            if(d->guidFieldType==CPFG_CREDENTIAL_PROVIDER_LOGO) hasLogo=true;
            CoTaskMemFree(d->pszLabel);CoTaskMemFree(d);
        }
        if(!hasTitle || !hasLogo) return false;
    }
    return true;
}
bool elevated() noexcept {
    HANDLE h=nullptr;
    if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&h)) return false;
    TOKEN_ELEVATION e{};DWORD bytes=0;
    const bool ok=GetTokenInformation(h,TokenElevation,&e,sizeof(e),&bytes) && e.TokenIsElevated;
    CloseHandle(h); return ok;
}
}
int installedMode() noexcept {
    Registration p(false),f(true);Location path;
    if(!matchesClass(p,path) || !sameBuild(path)) return -1;
    if(!exists(f.entry)) return 0;
    return matchesClass(f,path)?1:-1;
}
Status inspect() noexcept {
    Status r{};
    r.elevated=elevated();r.console=localConsole();r.hello=helloAvailable();
    selfSid(r.sid);
    r.running=desktopReady(r.sid);
    wchar_t last[sidChars]{}, id[48]{};
    r.nativeRecent=getText(HKEY_LOCAL_MACHINE,uiPath,L"LastLoggedOnUserSID",last,sidChars) &&
        getText(HKEY_LOCAL_MACHINE,uiPath,L"LastLoggedOnProvider",id,ARRAYSIZE(id)) &&
        same(last,r.sid) && same(id,helloStr);
    DWORD hidden=0,bytes=sizeof(hidden);
    r.passwordMayBeHidden=RegGetValueW(HKEY_LOCAL_MACHINE,
        L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\PasswordLess\\Device",
        L"DevicePasswordLessBuildVersion",RRF_RT_REG_DWORD,nullptr,&hidden,&bytes)==ERROR_SUCCESS && hidden==2;
    Registration p(false),f(true);Location path;
    r.provider=exists(p.entry);r.filter=exists(f.entry);
    r.remnants=r.provider || r.filter || exists(p.cls) || exists(f.cls) || exists(storePath) ||
                (path.valid && GetFileAttributesW(path.dir)!=INVALID_FILE_ATTRIBUTES);
    r.matched=matchesClass(p,path) && sameBuild(path) && (!r.filter || matchesClass(f,path));
    if(r.elevated){
        Wiped<Record> record;
        r.binding=load(record.data);
        r.belongs=r.binding && same(record.data.sid,r.sid);
        r.protectedPin=r.filter && r.binding && record.data.mode==Mode::protectPin;
        r.canProtect=r.belongs && r.matched && r.console && r.hello && r.running && !r.filter && recentLogin(record.data);
    }
    return r;
}
bool install(const Record& record) noexcept {
    const Status s=inspect();
    if(!s.elevated || !s.console || !s.hello || !s.nativeRecent || s.remnants ||
       !same(record.sid,s.sid) || !valid(record) || !record.usedStep || record.lastChallenge ||
       record.mode!=Mode::trial) return false;
    Location path;
    if(!writePlugin(path)) return false;
    if(!createStore(record)){removeFile(path);return false;}
    if(!addClass(Registration(false),path,label)){
        eraseKey(storePath);removeFile(path);return false;
    }
    auto status=inspect();
    if(status.matched && status.belongs && !status.filter) return true;
    removeInstall();return false;
}
bool setProtection(bool on) noexcept {
    auto s=inspect();
    if(!s.elevated) return false;
    Registration policy(true);
    if(!on){
        if(!removeClass(policy)) return false;
        if(s.belongs && !changeMode(s.sid,Mode::trial)) return false;
        return !exists(policy.entry);
    }
    if(!s.canProtect || s.filter) return false;
    if(!addClass(policy,Location(),L"PinGate Offline PIN policy")) return false;
    if(changeMode(s.sid,Mode::protectPin) && inspect().protectedPin) return true;
    removeClass(policy);
    changeMode(s.sid,Mode::trial);
    return false;
}
bool removeInstall() noexcept {
    if(!elevated()) return false;
    if(!removeClass(Registration(true)) || !removeClass(Registration(false))) return false;
    const bool cleared=eraseKey(storePath);
    const bool deleted=removeFile(Location());
    return cleared && deleted;
}
#ifdef PG_COMPAT
// Replace only a byte-identical, registered trial instance. Do not change
// provider registration, authentication policy, or the enrolled factor.
int updateTrial(bool revert,bool finishChecks) noexcept {
    if(!elevated() || !localConsole()) return 10;
    Location path;
    Registration reg(false),policy(true);
    if(!path.directory() || !matchesClass(reg,path) || exists(policy.entry) || exists(policy.cls)) return 11;
    wchar_t pinKey[224]{},sid[sidChars]{};
    if(FAILED(StringCchPrintfW(pinKey,ARRAYSIZE(pinKey),L"%sCredential Providers\\%s",authPath,helloStr)) ||
       !exists(pinKey) || !selfSid(sid)) return 12;
    Wiped<Record> record;
    if(!load(record.data) || !same(record.data.sid,sid) || record.data.mode!=Mode::trial) return 13;
    Key diag;
    if(RegOpenKeyExW(HKEY_LOCAL_MACHINE,reg.entry,0,KEY_SET_VALUE,&diag.h)!=ERROR_SUCCESS) return 14;
    auto clear=[&](){
        for(auto name:{L"CheckTrialUI",L"UiAdvice",L"UiSelected",L"UiConnect",L"UiSubmit",
                       L"UiResponse",L"UiOwner",L"UiDialog",L"UiRefresh"}){
            auto r=RegDeleteValueW(diag.h,name);
            if(r!=ERROR_SUCCESS && r!=ERROR_FILE_NOT_FOUND) return false;
        }
        return true;
    };
    if(finishChecks) return clear()?0:15;
    const WORD original=revert?IDR_PLUGIN:IDR_BASELINE;
    const WORD next=revert?IDR_BASELINE:IDR_PLUGIN;
    if(!sameBuild(path,original)) return 16;
    const void* data=nullptr;DWORD size=0;
    if(!resource(data,size,next)) return 17;
    Location temp=path;
    if(FAILED(StringCchPrintfW(temp.dll,MAX_PATH,L"%s\\PinGate.pending",path.dir))) return 18;
    HANDLE f=CreateFileW(temp.dll,GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(f==INVALID_HANDLE_VALUE) return 19;
    DWORD written=0;
    const bool writtenOK=WriteFile(f,data,size,&written,nullptr) && written==size && FlushFileBuffers(f);
    CloseHandle(f);
    if(!writtenOK || !sameBuild(temp,next) || !sameBuild(path,original) || exists(policy.entry)){
        DeleteFileW(temp.dll);return 20;
    }
    if(!MoveFileExW(temp.dll,path.dll,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(temp.dll);return 21;
    }
    if(!sameBuild(path,next)) return 22;
    if(!clear()) return 23;
    clearFailedTrial(sid);
    return 0;
}
#endif
}
