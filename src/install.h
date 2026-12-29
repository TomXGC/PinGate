#pragma once
#include "factor.h"

namespace pg {
struct Status {
    bool elevated=false, console=false, hello=false, nativeRecent=false;
    bool provider=false, filter=false, binding=false, belongs=false, matched=false;
    bool canProtect=false, protectedPin=false, passwordMayBeHidden=false, remnants=false;
    bool running=false;
    wchar_t sid[sidChars]{};
};
Status inspect() noexcept;
int installedMode() noexcept;
bool install(const Record& record) noexcept;
bool setProtection(bool on) noexcept;
bool removeInstall() noexcept;
#ifdef PG_COMPAT
int updateTrial(bool revert,bool finishChecks) noexcept;
#endif
}
