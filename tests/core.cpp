#include "gate.h"
#include "qr.h"
#include <stdio.h>
#include <initializer_list>
using namespace pg;
static unsigned passed=0;
#define T(test) do { if(!(test)){fprintf(stderr,"FAIL %s:%d %s\n",__FILE__,__LINE__,#test);return 1;} ++passed; } while(0)
static void sample(Record& r){
    memcpy(r.seed,"12345678901234567890",20);
    StringCchCopyW(r.sid,sidChars,L"S-1-5-21-112233-112233-112233-1001");
}
static int factor(){
    constexpr uint64_t times[]={59,1111111109,1111111111,1234567890,2000000000,20000000000};
    constexpr DWORD answers[]={287082,81804,50471,5924,279037,353130};
    Record a{};
    sample(a);
    for(size_t i=0;i<ARRAYSIZE(times);i++){
        DWORD value=0;
        T(otp(a.seed,times[i]/30,value)); T(value==answers[i]);
    }
    char encoded[33]{};
    base32(a.seed,encoded);
    T(!strcmp(encoded,"GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ"));
    DWORD n=0;
    T(parse(L"000017",n) && n==17);
    for(auto bad:{L"00000",L"0000000",L"",L"１２３４５６",L" 00000",L"00000A",L"-20000"}) T(!parse(bad,n));
    T(!parse(nullptr,n));
    constexpr uint64_t when=1234567890;
    for(int j=-2;j<=2;j++){
        Record r=a;
        auto v=check(r,L"005924",when+30LL*j);
        T(v==((j>=-1 && j<=1)?Result::accepted:Result::rejected));
    }
    T(check(a,L"005924",when)==Result::accepted);
    T(check(a,L"005924",when)==Result::repeated);
    T(check(a,L"005924",when+30)==Result::repeated);
    for(int i=0;i<3;i++) T(check(a,L"000000",when+30)==Result::rejected);
    T(a.waitUntil==when+60);
    T(check(a,L"005924",when+31)==Result::wait);
    T(a.failures==5);
    T(check(a,L"123",when+60)==Result::rejected && a.waitUntil==when+120);
    for(int i=0;i<15;i++){
        auto before=a.waitUntil;
        T(check(a,L"123",before)==Result::rejected);
        T(a.waitUntil-before<=300 && a.waitUntil>before);
    }
    wchar_t digits[7]{};
    T(otp(a.seed,a.waitUntil/30,n));
    StringCchPrintfW(digits,7,L"%06lu",n);
    T(check(a,digits,a.waitUntil)==Result::accepted && a.waitUntil==0 && a.failures==0);
    T(valid(a));
    T(needsPhone(a.sid,a) && !needsPhone(nullptr,a) && !needsPhone(L"S-1-5-21-1",a));
    a.version=99; T(!valid(a));
    a.version=1; a.sid[0]=0; T(!valid(a));
    Seed x{},y{}; T(generate(x)); T(generate(y)); T(memcmp(x,y,sizeof(x))!=0);
    QrBuffer q{};
    T(makeQr(a.seed,q)); const auto w=qrcodegen_getSize(q); T(w>=21 && w<=57);
    // Only the public RFC test vector goes into the image used by the optional independent reader.
    FILE* f=nullptr; T(!_wfopen_s(&f,L"build\\rfc-qr.pgm",L"wb"));
    const int width=8*(w+8);
    fprintf(f,"P5\n%d %d\n255\n",width,width);
    for(int j=0;j<width;j++) for(int i=0;i<width;i++)
        fputc(qrcodegen_getModule(q,i/8-4,j/8-4)?0:255,f);
    fclose(f);
    puts("TOTP, replay, throttling, SID and QR passed");
    return 0;
}
static int policy(){
    GUID ids[]={providerID,helloID,filterID,GUID_NULL};
    for(auto usage:{CPUS_LOGON,CPUS_UNLOCK_WORKSTATION,CPUS_CREDUI,CPUS_PLAP,CPUS_CHANGE_PASSWORD})
    for(bool local:{true,false}) for(auto mode:{Mode::trial,Mode::protectPin})
    for(BOOL available:{TRUE,FALSE}){
        BOOL allow[]={available,TRUE,FALSE,TRUE};
        applyPolicy(local,usage,mode,ids,allow,4);
        const bool shouldBlock=local && (usage==CPUS_LOGON || usage==CPUS_UNLOCK_WORKSTATION)
             && available && mode==Mode::protectPin;
        T(allow[0]==available && (allow[1]!=0)==!shouldBlock && !allow[2] && allow[3]);
    }
    BOOL allowed=TRUE;
    applyPolicy(true,CPUS_LOGON,Mode::protectPin,ids+1,&allowed,1);
    T(allowed);
    puts("Provider scope and recovery policy passed"); return 0;
}
static int gate(){
    for(bool phone:{true,false}) for(auto hr:{S_OK,E_FAIL,S_FALSE})
    for(auto action:{CPGSR_NO_CREDENTIAL_NOT_FINISHED,CPGSR_NO_CREDENTIAL_FINISHED,
                     CPGSR_RETURN_CREDENTIAL_FINISHED,CPGSR_RETURN_NO_CREDENTIAL_FINISHED})
    for(bool present:{true,false}){
        bool prompted=false;
        auto system=[&](Response* r,Packet* p,PWSTR*,StatusIcon*){
            *r=action;
            if(present){
                p->rgbSerialization=static_cast<BYTE*>(CoTaskMemAlloc(8));
                p->cbSerialization=8;
            }
            return hr;
        };
        auto dialog=[&]() {prompted=true; return phone;};
        Response response{};Packet packet{}; PWSTR msg=nullptr; StatusIcon icon{};
        auto returned=submit(system,dialog,&response,&packet,&msg,&icon);
        T(returned==hr);
        bool ready=hr==S_OK && action==CPGSR_RETURN_CREDENTIAL_FINISHED && present;
        T(ready==prompted);
        T((response==CPGSR_RETURN_CREDENTIAL_FINISHED)==(ready && phone));
        T((packet.rgbSerialization!=nullptr)==(ready && phone));
        if(ready && phone) T(packet.clsidCredentialProvider==providerID);
        discard(&packet); CoTaskMemFree(msg);
    }
    puts("Simulated Windows submission, cancellation and error paths passed"); return 0;
}
int wmain(){
    if(factor() || policy() || gate()) return 1;
    printf("%u checks passed. No installation or real authentication.\n",passed);
    return 0;
}
