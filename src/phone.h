#pragma once
#include "factor.h"
namespace pg {
extern HINSTANCE module;
bool phone(HWND owner,const wchar_t* sid) noexcept;
HBITMAP phoneLogo() noexcept;
}
