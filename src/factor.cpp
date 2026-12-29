#include "factor.h"
#include <bcrypt.h>
#include <wincrypt.h>
namespace pg {
bool generate(Seed& key) noexcept {
    return BCryptGenRandom(nullptr,key,sizeof(key),BCRYPT_USE_SYSTEM_PREFERRED_RNG)==0;
}
void base32(const Seed& seed,char (&encoded)[33]) noexcept {
    static constexpr char alphabet[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ234567";
    unsigned int acc=0, count=0, index=0;
    for(BYTE b:seed){
        acc=(acc<<8)|b; count+=8;
        while(count>=5){
            count-=5;
            encoded[index++]=alphabet[(acc>>count)&31];
        }
    }
    encoded[index]=0;
}
bool otp(const Seed& key,uint64_t step,DWORD& code) noexcept {
    BYTE counter[8]{};
    for(unsigned i=0;i<8;i++) counter[7-i]=static_cast<BYTE>(step>>(i*8));
    Wiped<BYTE[20]> mac;
    // CNG's one-shot API uses a non-const input type for the HMAC key.
    if(BCryptHash(BCRYPT_HMAC_SHA1_ALG_HANDLE,const_cast<BYTE*>(key),
        sizeof(key),counter,sizeof(counter),mac.data,sizeof(mac.data))!=0) return false;
    const BYTE* p=mac.data+(mac.data[19]&15);
    code=((DWORD(p[0]&127)<<24)|(DWORD(p[1])<<16)|(DWORD(p[2])<<8)|p[3])%1000000U;
    return true;
}
bool parse(const wchar_t* input,DWORD& code) noexcept {
    code=0;
    if(!input) return false;
    for(int k=0;k<6;++k){
        if(input[k]<L'0' || input[k]>L'9') return false;
        code=10*code+(input[k]-L'0');
    }
    return !input[6];
}
Result check(Record& state,const wchar_t* input,uint64_t at) noexcept {
    if(at<state.waitUntil) return Result::wait;
    DWORD value=0;
    const bool formatted=parse(input,value);
    const uint64_t t=at/30;
    if(!t || t>UINT64_MAX/30-1) return Result::unavailable;
    uint64_t match=0;
    for(uint64_t step=t-1;step<=t+1;step++){
        DWORD expected=0;
        if(!otp(state.seed,step,expected)) return Result::unavailable;
        if(formatted && expected==value) match=step;
    }
    if(match>state.usedStep){
        state.usedStep=match;
        state.failures=0;
        state.waitUntil=0;
        return Result::accepted;
    }
    if(state.failures<10) ++state.failures;
    if(state.failures>=5){
        DWORD seconds=30U<<(state.failures-5);
        state.waitUntil=at+(seconds>300?300:seconds);
    }
    return match ? Result::repeated : Result::rejected;
}
}
