// Exercise the installer inside an unregistered, process-private app hive.
// All paths point at a fresh, randomly named directory in build\. This test
// does NOT redirect the system registry, elevate privileges or install a DLL.
#include "install.h"
#include "session.h"
#include <shlobj.h>
#include <shlguid.h>
#include <wincrypt.h>
#include <stdio.h>
#include <initializer_list>
namespace {
HKEY privateRoot=nullptr;
wchar_t tempRoot[MAX_PATH]{};
bool aclSeen=false,dirSeen=false;
bool openApp=false;
bool fakeRunning(PCWSTR sid){return sid && *sid && openApp;}
bool sampleUser(wchar_t (&out)[pg::sidChars]){
    return SUCCEEDED(StringCchCopyW(out,pg::sidChars,L"S-1-5-21-1111-2222-3333-1001"));
}
HRESULT testFolder(REFKNOWNFOLDERID id,DWORD,HANDLE,PWSTR* out){
    if(id!=FOLDERID_ProgramFilesX64 || !*tempRoot) return E_FAIL;
    *out=static_cast<PWSTR>(CoTaskMemAlloc(sizeof(tempRoot)));
    if(!*out) return E_OUTOFMEMORY;
    return StringCchCopyW(*out,MAX_PATH,tempRoot);
}
BOOL testToken(HANDLE h,TOKEN_INFORMATION_CLASS kind,LPVOID out,DWORD size,DWORD* written){
    if(kind==TokenElevation && size==sizeof(TOKEN_ELEVATION)){
        static_cast<TOKEN_ELEVATION*>(out)->TokenIsElevated=TRUE;*written=size;return TRUE;
    }
    return GetTokenInformation(h,kind,out,size,written);
}
LSTATUS newKey(HKEY h,PCWSTR path,DWORD r,PWSTR clazz,DWORD opts,REGSAM access,
               const SECURITY_ATTRIBUTES* sa,PHKEY key,DWORD* disp){
    if(!privateRoot || h!=privateRoot) return ERROR_ACCESS_DENIED;
    if(sa){
        if(!IsValidSecurityDescriptor(sa->lpSecurityDescriptor)) return ERROR_INVALID_SECURITY_DESCR;
        PACL dacl=nullptr;BOOL present=FALSE,def=FALSE;
        if(!GetSecurityDescriptorDacl(sa->lpSecurityDescriptor,&present,&dacl,&def) ||
           !present || !dacl || dacl->AceCount!=2) return ERROR_INVALID_ACL;
        aclSeen=true;
    }
    // App hives use a common security descriptor. Do not require real admin rights here.
    return RegCreateKeyExW(h,path,r,clazz,opts,access,nullptr,key,disp);
}
BOOL makeDir(PCWSTR dir,const SECURITY_ATTRIBUTES* sa){
    if(!*tempRoot || wcsncmp(tempRoot,dir,wcslen(tempRoot)) ||
        !sa || !IsValidSecurityDescriptor(sa->lpSecurityDescriptor)) return FALSE;
    dirSeen=true;return CreateDirectoryW(dir,nullptr);
}
}
#undef HKEY_LOCAL_MACHINE
#define HKEY_LOCAL_MACHINE privateRoot
#define SHGetKnownFolderPath testFolder
#define selfSid sampleUser
#define GetTokenInformation testToken
#define RegCreateKeyExW newKey
#define CreateDirectoryW makeDir
#define desktopReady fakeRunning
#include "../src/storage.cpp"
#include "../src/install.cpp"
#undef SHGetKnownFolderPath
#undef selfSid
#undef GetTokenInformation
#undef RegCreateKeyExW
#undef CreateDirectoryW
#undef desktopReady
using namespace pg;
#define T(x) do { if(!(x)){fprintf(stderr,"FAIL line %d %s (Win32 %lu)\n",__LINE__,#x,GetLastError());return 1;} }while(0)

int wmain(){
    T(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    wchar_t build[MAX_PATH]{},guid[64]{},hive[MAX_PATH]{};
    GUID id{};
    T(SUCCEEDED(CoCreateGuid(&id)));
    T(StringFromGUID2(id,guid,64));
    T(GetFullPathNameW(L"build",MAX_PATH,build,nullptr)<MAX_PATH && build[0]);
    T(SUCCEEDED(StringCchPrintfW(tempRoot,MAX_PATH,L"%s\\isolated-%s",build,guid)));
    T(CreateDirectoryW(tempRoot,nullptr));
    T(SUCCEEDED(StringCchPrintfW(hive,MAX_PATH,L"%s\\test.hiv",tempRoot)));
    LONG r=RegLoadAppKeyW(hive,&privateRoot,KEY_ALL_ACCESS,REG_PROCESS_APPKEY,0);
    if(r){printf("Private app hive unavailable, error %ld\n",r);return 2;}
    T(privateRoot);
    Key ui;
    T(makeKey(uiPath,ui));
    Status s=inspect();
    T(s.elevated && s.console && s.hello && !s.remnants);
    T(putText(ui.h,L"LastLoggedOnUserSID",s.sid));
    T(putText(ui.h,L"LastLoggedOnProvider",helloStr));
    T(inspect().nativeRecent);
    Wiped<Record> v;
    auto& data=v.data;
    T(SUCCEEDED(StringCchCopyW(data.sid,sidChars,s.sid)));
    // Fixed public test data only.
    memcpy(data.seed,"12345678901234567890",20);
    T(!install(data));
    data.usedStep=now()/30-1;
    T(install(data));
    T(aclSeen && dirSeen);
    T(!install(data));
    s=inspect();
    T(s.provider && s.binding && s.matched && s.belongs && !s.filter && !s.protectedPin);
    T(!setProtection(true));
#ifdef PG_COMPAT
    Key pin;
    wchar_t pathBuffer[224]{};
    T(SUCCEEDED(StringCchPrintfW(pathBuffer,224,L"%sCredential Providers\\%s",authPath,helloStr)));
    T(makeKey(pathBuffer,pin));
    T(updateTrial(true,false)==0);
    T(inspect().provider && inspect().binding && !inspect().matched && !inspect().filter);
    T(updateTrial(true,false)==16);
    T(updateTrial(false,false)==0);
    T(inspect().matched && inspect().belongs && !inspect().filter && !inspect().protectedPin);
    T(updateTrial(false,true)==0);
    T(RegCloseKey(pin.h)==ERROR_SUCCESS);pin.h=nullptr;
    puts("Isolated trial-only upgrade and rollback verified.");
#endif
    puts("Private install, readback, ACL syntax and no premature activation passed.");
    DWORD value=0,wait=0;
    T(otp(data.seed,now()/30,value));
    wchar_t code[7]{}; T(SUCCEEDED(StringCchPrintfW(code,7,L"%06lu",value)));
    T(verify(L"S-1-5-21-123",code,wait)==Result::unavailable);
    T(verify(s.sid,code,wait)==Result::accepted);
    T(verify(s.sid,code,wait)==Result::repeated);
    T(!setProtection(true));
    openApp=true;
    T(inspect().canProtect && installedMode()==0);
    T(putText(ui.h,L"LastLoggedOnProvider",providerStr));
    T(inspect().canProtect);
    clearFailedTrial(s.sid);
    T(!inspect().canProtect && !setProtection(true));
    Record success{};
    T(load(success));
    success.lastChallenge=now();
    T(store(success));
    T(setProtection(true));
    T(inspect().protectedPin && installedMode()==1);
    openApp=false;
    T(!inspect().running && inspect().protectedPin);
    openApp=true;
    T(!setProtection(true));
    T(setProtection(false));
    s=inspect();
    T(!s.filter && !s.protectedPin && !s.canProtect && s.belongs);
    T(!setProtection(true));
    puts("DPAPI storage, replay, trial, simulated login record and PIN policy reversal passed.");
    Record stored{};
    T(load(stored));
    stored.lastChallenge=now()-601;
    T(store(stored));
    T(!inspect().canProtect);
    for(int i=0;i<4;i++) verify(s.sid,L"bad",wait);
    T(wait && verify(s.sid,code,wait)==Result::wait);
    {
        Key config;
        T(RegOpenKeyExW(privateRoot,storePath,0,KEY_SET_VALUE,&config.h)==ERROR_SUCCESS);
        const BYTE dummy[4]={1,2,3,4};
        T(RegSetValueExW(config.h,L"Binding",0,REG_BINARY,dummy,sizeof(dummy))==ERROR_SUCCESS);
    }
    T(!load(stored));
    T(verify(s.sid,code,wait)==Result::unavailable);
    T(removeInstall());
    T(!inspect().remnants && installedMode()==-1);
    T(removeInstall());
    T(RegCloseKey(ui.h)==ERROR_SUCCESS);ui.h=nullptr;
    T(RegCloseKey(privateRoot)==ERROR_SUCCESS);privateRoot=nullptr;
    for(auto tail:{L"test.hiv.LOG1",L"test.hiv.LOG2",L"test.hiv"}){
        wchar_t copy[MAX_PATH]{};
        if(SUCCEEDED(StringCchPrintfW(copy,MAX_PATH,L"%s\\%s",tempRoot,tail))) DeleteFileW(copy);
    }
    RemoveDirectoryW(tempRoot);
    CoUninitialize();
    puts("Clock, persistent throttle, invalid data and repeat uninstallation passed.");
    return 0;
}
