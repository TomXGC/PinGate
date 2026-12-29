#pragma once
#include "factor.h"
#include "qrcodegen.h"
namespace pg {
using QrBuffer=uint8_t[qrcodegen_BUFFER_LEN_FOR_VERSION(10)];
inline bool makeQr(const Seed& seed,QrBuffer& out,bool preview=false) noexcept {
    Wiped<QrBuffer> scratch;
    Wiped<char[33]> encoded;
    Wiped<char[192]> url;
    base32(seed,encoded.data);
    if(FAILED(StringCchPrintfA(url.data,ARRAYSIZE(url.data),
          "otpauth://totp/PinGate:%s?secret=%s&issuer=PinGate&algorithm=SHA1&digits=6&period=30",
          preview?"Test":"Windows",encoded.data))) return false;
    return qrcodegen_encodeText(url.data,scratch.data,out,qrcodegen_Ecc_MEDIUM,
          qrcodegen_VERSION_MIN,10,qrcodegen_Mask_AUTO,true);
}
}
