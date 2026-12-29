// This harness uses only hidden, in-process dialog templates and public data.
// It never reads the screen or launches LogonUI.
#include "qr.h"
#include "install.h"
#include "session.h"
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <gdiplus.h>
#include <initializer_list>
bool sampleSeed(pg::Seed& key) noexcept {
    memcpy(key,"12345678901234567890",20);return true;
}
static int calls=0;
static int displayMode=0;
static int fakeMode() noexcept {return displayMode;}
struct FakeApp {
    bool event=false;
    bool start(PCWSTR){event=true;return true;}
    void stop(){event=false;}
};
static bool testOnlyInstall(const pg::Record& record) noexcept {
    ++calls;
    return record.mode==pg::Mode::trial && record.usedStep>0 &&
           !memcmp(record.seed,"12345678901234567890",20);
}
#define install testOnlyInstall
#define generate sampleSeed
#define RunningApp FakeApp
#define installedMode fakeMode
#include "../src/setup.cpp"
#undef installedMode
#undef RunningApp
#undef generate
#undef install
#include "../src/phone.cpp"
namespace pg { HINSTANCE module=nullptr; }
using namespace pg;
#define T(x) do{ if(!(x)){fprintf(stderr,"FAIL %d %s (%lu)\n",__LINE__,#x,GetLastError());return 1;}}while(0)

static bool render(HWND dialog,PCWSTR path){
    RECT client{};GetClientRect(dialog,&client);
    HDC dc=CreateCompatibleDC(nullptr);
    BITMAPINFO info{};auto& b=info.bmiHeader;
    b.biSize=sizeof(b);b.biWidth=client.right;b.biHeight=-client.bottom;
    b.biPlanes=1;b.biBitCount=32;b.biCompression=BI_RGB;
    void* pixels=nullptr;
    HBITMAP dib=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(!dib || !pixels) return false;
    HGDIOBJ old=SelectObject(dc,dib);
    FillRect(dc,&client,GetSysColorBrush(dialog && GetDlgItem(dialog,ID_TIMEOUT)?COLOR_BTNFACE:COLOR_WINDOW));
    RECT outer{}; POINT pt{};
    GetWindowRect(dialog,&outer);ClientToScreen(dialog,&pt);
    SetViewportOrgEx(dc,outer.left-pt.x,outer.top-pt.y,nullptr);
    SendMessageW(dialog,WM_PRINT,reinterpret_cast<WPARAM>(dc),PRF_CLIENT|PRF_CHILDREN|PRF_ERASEBKGND);
    GdiFlush();
    auto ok=true;
    {
        Gdiplus::Bitmap frame(client.right,client.bottom,client.right*4,PixelFormat32bppRGB,
                              static_cast<BYTE*>(pixels));
        constexpr CLSID png{0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
        ok=frame.Save(path,&png,nullptr)==Gdiplus::Ok;
    }
    SelectObject(dc,old); DeleteObject(dib);DeleteDC(dc);
    return ok;
}
int wmain(){
    T(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)));
    Gdiplus::GdiplusStartupInput start;ULONG_PTR token=0;
    T(Gdiplus::GdiplusStartup(&token,&start,nullptr)==Gdiplus::Ok);
    INITCOMMONCONTROLSEX c{sizeof(c),ICC_STANDARD_CLASSES};InitCommonControlsEx(&c);
    app=module=GetModuleHandleW(nullptr);
    Home home;
    HWND h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_HOME),nullptr,homeProc,reinterpret_cast<LPARAM>(&home));
    T(h && !IsWindowVisible(h));T(render(h,L"build\\home.png"));DestroyWindow(h);
    Runtime runtime;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_RUNTIME),nullptr,runtimeProc,reinterpret_cast<LPARAM>(&runtime));
    T(h && !IsWindowVisible(h) && runtime.live.event && runtime.displayed==0);
    T(render(h,L"build\\manual-trial.png"));
    displayMode=1;SendMessageW(h,WM_TIMER,1,0);
    T(runtime.displayed==1 && runtime.live.event);
    T(render(h,L"build\\manual-protected.png"));
    SendMessageW(h,WM_COMMAND,IDCANCEL,reinterpret_cast<LPARAM>(GetDlgItem(h,IDCANCEL)));
    T(!runtime.live.event);
    if(IsWindow(h)) DestroyWindow(h);
    puts("Hidden manual-mode status and exit tests passed with a simulated process signal.");
    Pairing pair;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_PAIR),nullptr,pairProc,reinterpret_cast<LPARAM>(&pair));
    T(h && !IsWindowVisible(h) && pair.ready && pair.preview);
    T(render(h,L"build\\preview.png"));
    T(SendDlgItemMessageW(h,ID_CODE,EM_GETLIMITTEXT,0,0)==6);
    SetDlgItemTextW(h,ID_CODE,L"123");
    SendMessageW(h,WM_COMMAND,IDOK,0);
    T(GetWindowTextLengthW(GetDlgItem(h,ID_RESULT))>0);
    DestroyWindow(h);
    // Simulate the two distinct buttons with a public test vector. Never
    // invoke installation or automation on any other application's window.
    for(bool preview:{true,false}){
        Pairing localPair;
        localPair.preview=preview;
        h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_PAIR),nullptr,pairProc,reinterpret_cast<LPARAM>(&localPair));
        T(h && !IsWindowVisible(h) && localPair.ready);
        DWORD answer=0;
        T(otp(localPair.state.data.seed,now()/30,answer));
        wchar_t digits[7]{};
        T(SUCCEEDED(StringCchPrintfW(digits,7,L"%06lu",answer)));
        SetDlgItemTextW(h,ID_CODE,digits);
        SendMessageW(h,WM_COMMAND,IDOK,0);
        T(!localPair.ready && localPair.state.data.usedStep>0);
        T(calls==(preview?0:1));
        if(IsWindow(h)) DestroyWindow(h);
    }
    puts("Public-vector QR trial routing and verification passed. No live registration.");
    Style style;
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_CONFIRM),nullptr,consentProc,reinterpret_cast<LPARAM>(&style));
    T(h && !IsWindowVisible(h) && !IsWindowEnabled(GetDlgItem(h,IDOK)));
    T(render(h,L"build\\confirm.png"));
    SendDlgItemMessageW(h,ID_ALTLOGIN,BM_CLICK,0,0);T(!IsWindowEnabled(GetDlgItem(h,IDOK)));
    SendDlgItemMessageW(h,ID_ACK,BM_CLICK,0,0);T(IsWindowEnabled(GetDlgItem(h,IDOK)));
    DestroyWindow(h);
    Dialog phoneUI{L"",GetTickCount64()+90000};
    h=CreateDialogParamW(app,MAKEINTRESOURCEW(IDD_PHONE),nullptr,handle,reinterpret_cast<LPARAM>(&phoneUI));
    T(h && !IsWindowVisible(h));T(render(h,L"build\\phone.png"));
    T(SendDlgItemMessageW(h,ID_CODE,EM_GETLIMITTEXT,0,0)==6);
    T(GetWindowLongPtrW(GetDlgItem(h,ID_CODE),GWL_STYLE)&ES_PASSWORD);
    DestroyWindow(h);
    Gdiplus::GdiplusShutdown(token);CoUninitialize();
    puts("Hidden dialog construction, input limits and confirmation logic passed."); return 0;
}
