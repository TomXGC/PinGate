#pragma once
#include "common.h"
namespace pg {
using Seed=BYTE[20];
enum class Result { accepted, rejected, wait, unavailable, repeated };
enum class Mode : DWORD { trial=0, protectPin=1 };
struct Record {
    DWORD version=1;
    Mode mode=Mode::trial;
    wchar_t sid[sidChars]{};
    Seed seed{};
    DWORD failures=0;
    uint64_t waitUntil=0;
    uint64_t usedStep=0;
    uint64_t lastChallenge=0;
};
bool generate(Seed& key) noexcept;
void base32(const Seed& seed,char (&encoded)[33]) noexcept;
bool otp(const Seed& key,uint64_t step,DWORD& code) noexcept;
bool parse(const wchar_t* input,DWORD& code) noexcept;
Result check(Record& state,const wchar_t* input,uint64_t at) noexcept;
bool load(Record& state) noexcept;
bool store(const Record& state) noexcept;
bool createStore(const Record& state) noexcept;
Result verify(const wchar_t* expectedSid,const wchar_t* input,DWORD& remaining) noexcept;
bool changeMode(const wchar_t* sid,Mode next) noexcept;
void clearFailedTrial(const wchar_t* sid) noexcept;
bool recentLogin(const Record& state) noexcept;
bool valid(const Record& state) noexcept;
inline bool needsPhone(const wchar_t* sid,const Record& state) noexcept {
    return same(sid,state.sid);
}
}
