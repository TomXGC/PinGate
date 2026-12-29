#include "phone.h"
#include "session.h"
#include "resource.h"
#include "compat.h"

namespace pg {
namespace {
struct Dialog {
    const wchar_t* sid;
    ULONGLONG end;
    HFONT code=nullptr;
};
INT_PTR CALLBACK handle(HWND h,UINT msg,WPARAM w,LPARAM l) noexcept {
    auto* d=reinterpret_cast<Dialog*>(GetWindowLongPtrW(h,DWLP_USER));
    if(msg==WM_INITDIALOG){
        uiStatus(UiStep::WindowInit,S_OK);
        d=reinterpret_cast<Dialog*>(l);
        SetWindowLongPtrW(h,DWLP_USER,l);
        HWND field=GetDlgItem(h,ID_CODE);
        SendMessageW(field,EM_SETLIMITTEXT,6,0);
        d->code=CreateFontW(-MulDiv(15,GetDpiForWindow(h),72),0,0,0,FW_SEMIBOLD,FALSE,FALSE,
            FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,
            FIXED_PITCH,L"Consolas");
        if(d->code) SendMessageW(field,WM_SETFONT,reinterpret_cast<WPARAM>(d->code),TRUE);
        if(!SetTimer(h,1,500,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SetFocus(field);
        return FALSE;
    }
    if(!d) return FALSE;
    if(msg==WM_DESTROY){
        KillTimer(h,1);
        if(d->code) DeleteObject(d->code);
        SetWindowLongPtrW(h,DWLP_USER,0);
        return TRUE;
    }
    if(msg==WM_TIMER || msg==WM_COMMAND || msg==WM_CLOSE){
        const auto tick=GetTickCount64();
        if(msg==WM_CLOSE || tick>=d->end || (msg==WM_COMMAND && LOWORD(w)==IDCANCEL)){
            EndDialog(h,IDCANCEL); return TRUE;
        }
        if(msg==WM_TIMER){
            wchar_t text[40]{};
            StringCchPrintfW(text,ARRAYSIZE(text),L"剩余 %llu 秒",(d->end-tick+999)/1000);
            SetDlgItemTextW(h,ID_TIMEOUT,text); return TRUE;
        }
        if(LOWORD(w)!=IDOK) return FALSE;
        Wiped<wchar_t[8]> digits;
        if(GetDlgItemTextW(h,ID_CODE,digits.data,8)!=6){
            SetDlgItemTextW(h,ID_RESULT,L"请输入完整的 6 位数字。"); return TRUE;
        }
        SetDlgItemTextW(h,ID_CODE,L"");
        SendDlgItemMessageW(h,ID_CODE,EM_EMPTYUNDOBUFFER,0,0);
        if(!isBoundLock(d->sid)){EndDialog(h,IDCANCEL);return TRUE;}
        DWORD wait=0;
        const auto r=verify(d->sid,digits.data,wait);
        if(r==Result::accepted){
            EndDialog(h,GetTickCount64()<d->end ? IDOK : IDCANCEL); return TRUE;
        }
        if(r==Result::wait){
            wchar_t text[96]{};
            StringCchPrintfW(text,ARRAYSIZE(text),L"尝试次数过多，请在 %lu 秒后重试。",wait);
            SetDlgItemTextW(h,ID_RESULT,text);
        } else if(r==Result::repeated){
            SetDlgItemTextW(h,ID_RESULT,L"验证码已用过，请等手机显示下一组数字。");
        } else if(r==Result::unavailable){
            SetDlgItemTextW(h,ID_RESULT,L"本机无法验证，请取消并使用备用登录方式。");
            EnableWindow(GetDlgItem(h,IDOK),FALSE);
        } else {
            SetDlgItemTextW(h,ID_RESULT,L"验证码无效，请检查手机时间和所选账户。");
        }
        SetFocus(GetDlgItem(h,ID_CODE)); return TRUE;
    }
    return FALSE;
}
}
bool phone(HWND owner,const wchar_t* sid) noexcept {
    if(!owner || !IsWindow(owner) || !isBoundLock(sid)){
        uiStatus(UiStep::WindowInit,E_HANDLE);return false;
    }
    Dialog d{sid,GetTickCount64()+90000};
    auto result=DialogBoxParamW(module,MAKEINTRESOURCEW(IDD_PHONE),owner,handle,
                   reinterpret_cast<LPARAM>(&d));
    if(result==-1){
        DWORD error=GetLastError();
        uiStatus(UiStep::WindowInit,error?HRESULT_FROM_WIN32(error):E_FAIL);
    }
    return result==IDOK && isBoundLock(sid);
}
HBITMAP phoneLogo() noexcept {
    // White phone and check mark on a transparent 48x48 BGRA surface.
    BITMAPINFO info{}; auto& bi=info.bmiHeader;
    bi.biSize=sizeof(bi); bi.biWidth=48; bi.biHeight=-48;
    bi.biPlanes=1; bi.biBitCount=32; bi.biCompression=BI_RGB;
    void* memory=nullptr;
    HBITMAP result=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,&memory,nullptr,0);
    if(!result || !memory) return nullptr;
    auto* pix=static_cast<DWORD*>(memory);
    for(int y=0;y<48;y++) for(int x=0;x<48;x++){
        bool edge=(x>=10 && x<=37 && y>=3 && y<=44 &&
            (y<=6 || y>=41 || x<=13 || x>=34) &&
            !((x<=11 || x>=36) && (y<5 || y>42)));
        bool dot=(x>=22 && x<=25 && y>=36 && y<=38);
        bool tick=(x>=16 && x<=22 && abs(y-x-5)<=2) ||
                  (x>=22 && x<=31 && abs(y+x-49)<=2);
        pix[y*48+x]=(edge||dot||tick)?0xFFFFFFFFU:0;
    }
    return result;
}
}
