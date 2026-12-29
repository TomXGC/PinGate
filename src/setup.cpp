#include "install.h"
#include "session.h"
#include "qr.h"
#include "resource.h"
#include <commctrl.h>
#include <shellapi.h>
#include <memory>
namespace pg {
namespace {
HINSTANCE app;
constexpr wchar_t name[]=L"PinGate · 离线登录保护";
void alert(HWND h,PCWSTR text,bool warning=false){
    MessageBoxW(h,text,name,MB_OK|(warning?MB_ICONWARNING:MB_ICONINFORMATION));
}
bool confirm(HWND h,PCWSTR text){
    return MessageBoxW(h,text,name,MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES;
}
struct Style {
    HFONT title=nullptr,badge=nullptr;
    void init(HWND h){
        auto dpi=GetDpiForWindow(h);
        auto font=[dpi](int pt,int weight){
            return CreateFontW(-MulDiv(pt,dpi,72),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,
                OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Microsoft YaHei UI");
        };
        title=font(15,FW_BOLD);badge=font(10,FW_BOLD);
        if(title) SendDlgItemMessageW(h,ID_HEADING,WM_SETFONT,reinterpret_cast<WPARAM>(title),TRUE);
        if(badge && GetDlgItem(h,ID_BADGE))
            SendDlgItemMessageW(h,ID_BADGE,WM_SETFONT,reinterpret_cast<WPARAM>(badge),TRUE);
        HICON icon=LoadIconW(app,MAKEINTRESOURCEW(IDI_APP));
        SendMessageW(h,WM_SETICON,ICON_BIG,reinterpret_cast<LPARAM>(icon));
        SendMessageW(h,WM_SETICON,ICON_SMALL,reinterpret_cast<LPARAM>(icon));
    }
    ~Style(){if(title) DeleteObject(title);if(badge) DeleteObject(badge);}
};
INT_PTR colors(UINT m,WPARAM w,LPARAM l){
    if(m==WM_CTLCOLORDLG) return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));
    if(m!=WM_CTLCOLORSTATIC) return FALSE;
    HDC dc=reinterpret_cast<HDC>(w);
    auto id=GetDlgCtrlID(reinterpret_cast<HWND>(l));
    HIGHCONTRASTW high{sizeof(high),0,nullptr};
    COLORREF fg=GetSysColor(COLOR_WINDOWTEXT);
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(high),&high,0) &&
       !(high.dwFlags&HCF_HIGHCONTRASTON) && GetSysColor(COLOR_WINDOW)==RGB(255,255,255)){
        fg=RGB(43,56,79);
        if(id==ID_BADGE || id==ID_HEADING) fg=RGB(20,64,144);
        if(id==ID_RESULT) fg=RGB(133,66,14);
    }
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,fg);
    return reinterpret_cast<INT_PTR>(GetSysColorBrush(COLOR_WINDOW));
}
void drawQr(const DRAWITEMSTRUCT& item,const QrBuffer& qr){
    const auto dc=item.hDC;const RECT& r=item.rcItem;
    FillRect(dc,&r,GetSysColorBrush(COLOR_WINDOW));
    const int size=qrcodegen_getSize(qr), total=size+8;
    const LONG w=r.right-r.left,h=r.bottom-r.top;
    const LONG unit=(w<h?w:h)/total;
    if(unit<1) return;
    const LONG left=r.left+(w-unit*total)/2, top=r.top+(h-unit*total)/2;
    RECT paper{left,top,left+unit*total,top+unit*total};
    FillRect(dc,&paper,static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    for(int y=0;y<size;++y) for(int x=0;x<size;++x){
        if(!qrcodegen_getModule(qr,x,y)) continue;
        LONG x0=left+(4+x)*unit,y0=top+(4+y)*unit;
        RECT cell{x0,y0,x0+unit,y0+unit};
        FillRect(dc,&cell,static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
    }
}
struct Pairing {
    Style style;
    Wiped<Record> state;
    Wiped<QrBuffer> image;
    bool preview=true;
    bool ready=false;
    ULONGLONG deadline=0;
};
INT_PTR CALLBACK pairProc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto* d=reinterpret_cast<Pairing*>(GetWindowLongPtrW(h,DWLP_USER));
    if(m==WM_INITDIALOG){
        d=reinterpret_cast<Pairing*>(l); SetWindowLongPtrW(h,DWLP_USER,l);
        d->style.init(h);
        if(!generate(d->state.data.seed) || !makeQr(d->state.data.seed,d->image.data,d->preview)){
            alert(h,L"无法创建绑定信息，未修改登录设置。",true);
            EndDialog(h,IDCANCEL);return TRUE;
        }
        d->ready=true;
        if(d->preview){
            SetDlgItemTextW(h,ID_HEADING,L"扫码体验   ·   不安装插件");
            SetDlgItemTextW(h,IDOK,L"验证测试码");
            SetDlgItemTextW(h,ID_DETAIL,L"本次是临时的 Test 条目。关闭后作废，体验结束可从手机删除。");
        } else {
            SetDlgItemTextW(h,ID_HEADING,L"绑定手机   ·   保留原 PIN");
            SetDlgItemTextW(h,ID_DETAIL,L"仅验证成功后安装试用入口。二维码含密钥，请勿截图或分享。");
        }
        SetWindowDisplayAffinity(h,WDA_EXCLUDEFROMCAPTURE);
        d->deadline=GetTickCount64()+300000;
        if(!SetTimer(h,1,1000,nullptr)){EndDialog(h,IDCANCEL);return TRUE;}
        SendDlgItemMessageW(h,ID_CODE,EM_SETLIMITTEXT,6,0);
        SetFocus(GetDlgItem(h,ID_CODE));
        return FALSE;
    }
    if(m==WM_DRAWITEM && w==ID_QR && d && d->ready){
        drawQr(*reinterpret_cast<DRAWITEMSTRUCT*>(l),d->image.data);return TRUE;
    }
    if(!d) return FALSE;
    if(m==WM_TIMER || m==WM_COMMAND || m==WM_CLOSE){
        if(m==WM_CLOSE || (m==WM_COMMAND && LOWORD(w)==IDCANCEL) || GetTickCount64()>=d->deadline){
            EndDialog(h,IDCANCEL);return TRUE;
        }
        if(m==WM_COMMAND && LOWORD(w)==IDOK && d->ready){
            Wiped<wchar_t[8]> code;
            if(GetDlgItemTextW(h,ID_CODE,code.data,8)!=6){
                SetDlgItemTextW(h,ID_RESULT,L"请输入完整的 6 位动态码。");return TRUE;
            }
            SetDlgItemTextW(h,ID_CODE,L"");
            Result r=check(d->state.data,code.data,now());
            if(r!=Result::accepted){
                SetDlgItemTextW(h,ID_RESULT,r==Result::wait ? L"尝试过多，请稍后再试。" :
                                 L"验证码不匹配。请确认条目和手机时间。");
                SetFocus(GetDlgItem(h,ID_CODE));return TRUE;
            }
            KillTimer(h,1);d->ready=false;
            ShowWindow(GetDlgItem(h,ID_QR),SW_HIDE);
            if(!d->preview && !install(d->state.data)){
                alert(h,L"试用安装未成功。请刷新状态，清理可能的残留，并删除这次扫描的 Windows 条目。",true);
                EndDialog(h,IDCANCEL);return TRUE;
            }
            EndDialog(h,IDOK);return TRUE;
        }
    }
    if(m==WM_DESTROY){KillTimer(h,1);SetWindowLongPtrW(h,DWLP_USER,0);}
    return colors(m,w,l);
}
void beginPairing(HWND h,const Status& s,bool preview){
    Pairing d;
    d.preview=preview;StringCchCopyW(d.state.data.sid,sidChars,s.sid);
    const auto result=DialogBoxParamW(app,MAKEINTRESOURCEW(IDD_PAIR),h,pairProc,reinterpret_cast<LPARAM>(&d));
    SecureZeroMemory(&d.state.data,sizeof(d.state.data));SecureZeroMemory(&d.image.data,sizeof(d.image.data));
    if(result==IDOK) alert(h,preview ?
        L"体验成功。未保存密钥，也未更改登录设置。请将手机上的 PinGate / Test 删除，正式绑定时需重新扫码。" :
        L"已添加试用入口，原 PIN 仍可用。\n\n请先退出设置，双击 PinGate.exe 打开主窗口。保持主窗口运行，按 Win + L 选择手机图标，测试取消和手机码解锁。");
    else if(result==-1) alert(h,L"无法显示绑定窗口。",true);
}
INT_PTR CALLBACK consentProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_INITDIALOG){
        reinterpret_cast<Style*>(l)->init(h);
        EnableWindow(GetDlgItem(h,IDOK),FALSE);
        SetDlgItemTextW(h,ID_RESULT,L"无应急码。遇到手机或组件故障可重启后用原 PIN 登录，可能丢失未保存的工作。密码、指纹等其他方式仍由 Windows 管理。");
        return TRUE;
    }
    if(m==WM_COMMAND){
        bool checked=IsDlgButtonChecked(h,ID_ALTLOGIN)==BST_CHECKED && IsDlgButtonChecked(h,ID_ACK)==BST_CHECKED;
        EnableWindow(GetDlgItem(h,IDOK),checked);
        if(LOWORD(w)==IDOK && checked){EndDialog(h,IDOK);return TRUE;}
        if(LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
    }
    if(m==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
    return colors(m,w,l);
}
struct Home {Style style; Status s{};};
void refresh(HWND h,Home& d){
    d.s=inspect();const Status& s=d.s;
    const bool manage=s.elevated && s.remnants;
    PCWSTR badge=L"尚未安装   ·   系统登录设置未改变";
    PCWSTR body=L"试用期间，打开 PinGate 主窗口后锁屏会增加手机图标。选它输入 PIN 和手机上的 6 位码。原 PIN 仍可用。";
    PCWSTR note=L"Windows 可能在手机验证后才报告 PIN 错误。开机和退出软件后使用普通登录。";
    if(!s.console || !s.hello || !*s.sid){
        badge=L"当前环境未通过检查";
        body=L"请在本机桌面运行。程序需要加载 Windows Hello PIN 的登录与解锁接口。";
        note=L"为保留原登录方式，此处不允许启用保护。";
    } else if(!s.remnants && !s.nativeRecent){
        badge=L"请先确认本机 PIN 登录";
        body=L"请用当前账户通过系统自带的 PIN 登录一次，然后重新打开本程序。";
        note=L"预检只核对 Windows 标记的登录方式，不读取 PIN。";
    } else if(s.remnants && !s.elevated){
        badge=L"检测到 PinGate   ·   请打开管理页";
        body=L"管理页可检查绑定、配置手动保护和卸载插件。";
        note=L"此处不能判断是否已启用保护。请在管理页核实状态。";
    } else if(manage){
        if(!s.matched || !s.binding || !s.belongs || (s.filter && !s.protectedPin)){
            badge=L"请检查安装或绑定账户";
            body=L"可能是安装不完整、程序版本不同，或绑定了另一个 Windows 账户。可以卸载恢复系统入口。";
            note=L"此状态不能启用新的保护。请使用原安装程序和已绑定的账户。";
        } else if(s.protectedPin){
            badge=s.running?L"手动模式已启用   ·   主窗口运行中":L"手动模式已配置   ·   当前未运行";
            body=s.running?L"按 Win + L，确认锁屏只有手机图标可输入 PIN，且须输入手机码才能解锁。":
                L"打开 PinGate.exe 主窗口才保护锁屏。只打开此管理页，普通 PIN 仍可直接解锁。";
            note=L"退出主窗口可暂停保护。点「恢复试用」后，主窗口运行时也保留普通 PIN。";
        } else {
            badge=L"试用模式   ·   原 PIN 仍可直接登录";
            body=s.running?L"按 Win + L 选手机图标。输入 PIN 后取消，确认仍锁定，再用 PIN 和新手机码解锁。":
                L"请在主窗口关闭时验证原 PIN。随后双击 PinGate.exe，保持主窗口运行，再测试手机图标。";
            note=s.canProtect?L"检测到近期手机验证。实际测试通过后，可启用手动模式。":
                L"手机码解锁成功后 10 分钟内刷新，主窗口需保持运行。";
        }
    }
    SetDlgItemTextW(h,ID_BADGE,badge);
    wchar_t info[220]{};
    StringCchPrintfW(info,ARRAYSIZE(info),L"Windows Hello 接口  %s     ·     本机控制台  %s\n%s",
              s.hello?L"可用":L"未通过",s.console?L"是":L"否",
              s.running?L"主窗口正在运行。最小化继续，退出后普通 PIN 可直接解锁。" :
                        L"主窗口未运行。重启后请按需打开，本软件不会自启动。");
    SetDlgItemTextW(h,ID_DETAIL,info); SetDlgItemTextW(h,ID_BODY,body);SetDlgItemTextW(h,ID_RESULT,note);
    ShowWindow(GetDlgItem(h,ID_MODE),manage?SW_SHOW:SW_HIDE);
    ShowWindow(GetDlgItem(h,ID_INSTALL),manage?SW_HIDE:SW_SHOW);
    ShowWindow(GetDlgItem(h,ID_REMOVE),manage?SW_SHOW:SW_HIDE);
    EnableWindow(GetDlgItem(h,ID_PREVIEW),!s.remnants);
    SetDlgItemTextW(h,ID_INSTALL,s.remnants?L"打开管理页":s.elevated?L"绑定并试用":L"进入绑定设置");
    SendDlgItemMessageW(h,ID_INSTALL,BCM_SETSHIELD,0,!s.elevated);
    EnableWindow(GetDlgItem(h,ID_INSTALL),s.remnants || (s.console && s.hello && s.nativeRecent));
    SetDlgItemTextW(h,ID_MODE,s.protectedPin?L"恢复试用":L"启用手动模式");
    EnableWindow(GetDlgItem(h,ID_MODE),s.protectedPin || (s.canProtect && !s.filter));
    SendMessageW(h,DM_SETDEFID,manage?ID_RUNTEST:ID_INSTALL,0);
}
bool elevate(HWND h){
    constexpr DWORD limit=32768;
    std::unique_ptr<wchar_t[]> file(new(std::nothrow) wchar_t[limit]);
    if(!file) return false;
    const auto length=GetModuleFileNameW(nullptr,file.get(),limit);
    if(!length || length>=limit) return false;
    SHELLEXECUTEINFOW exec{sizeof(exec)};
    exec.hwnd=h;exec.lpFile=file.get();exec.lpVerb=L"runas";exec.lpParameters=L"--manage";
    exec.nShow=SW_SHOWNORMAL;
    return ShellExecuteExW(&exec)!=FALSE;
}
#include "runtime_ui.h"
INT_PTR CALLBACK homeProc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto* d=reinterpret_cast<Home*>(GetWindowLongPtrW(h,DWLP_USER));
    if(m==WM_INITDIALOG){
        d=reinterpret_cast<Home*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        d->style.init(h);refresh(h,*d);return TRUE;
    }
    if(!d) return FALSE;
    if(m==WM_CLOSE || (m==WM_COMMAND && LOWORD(w)==IDCANCEL)){EndDialog(h,0);return TRUE;}
    if(m!=WM_COMMAND || HIWORD(w)!=BN_CLICKED) return colors(m,w,l);
    refresh(h,*d);
    const auto& s=d->s;
    switch(LOWORD(w)){
        case ID_PREVIEW:
            if(!s.remnants) beginPairing(h,s,true);
            break;
        case ID_INSTALL:
            if(!s.elevated){
                if(elevate(h)){EndDialog(h,0);return TRUE;}
                alert(h,L"未打开管理页，登录设置未改变。");
            } else if(!s.remnants && s.nativeRecent && s.hello && s.console){
                if(confirm(h,L"试用将注册未签名的 Windows 登录组件，保留原系统入口。组件需转交 PIN 输入给 Windows Hello，不记录或上传 PIN。\n\n系统升级可能影响登录。请先验证备用登录方式，并保留本程序以便卸载。继续扫码绑定吗？"))
                    beginPairing(h,s,false);
            }
            break;
        case ID_MODE:
            if(s.protectedPin){
                if(confirm(h,L"恢复原 PIN 入口？恢复后只输入 PIN 就可以登录。手机绑定和试用入口会保留。"))
                    alert(h,setProtection(false)?L"已恢复原 PIN 入口。":L"未能完整恢复，请检查状态或卸载。",true);
            } else if(s.canProtect && !s.filter){
                Style style;
                if(DialogBoxParamW(app,MAKEINTRESOURCEW(IDD_CONFIRM),h,consentProc,
                    reinterpret_cast<LPARAM>(&style))==IDOK){
                    const bool ok=setProtection(true);
                    alert(h,ok?L"已配置手动模式。保持主窗口运行，按 Win + L 确认普通 PIN 已隐藏。若手机无法验证，请重启后用原 PIN 登录。"
                              :L"未能启用保护。请先通过 PinGate 入口重新登录并刷新状态。",!ok);
                }
            }
            break;
        case ID_REMOVE:
            if(s.elevated && s.remnants && confirm(h,L"卸载 PinGate 并删除本机绑定？所有用户的原生 PIN 入口将恢复。重新安装后需要重新扫码。")){
                bool ok=removeInstall();
                alert(h,ok?L"已卸载并清除本机绑定。可以从手机删除对应的 Windows 条目。"
                          :L"未完全卸载。请保留手机条目。重启后用同一版本重试，并核实状态。",!ok);
            }
            break;
        case ID_RUNTEST: break;
        default: return FALSE;
    }
    refresh(h,*d);return TRUE;
}
}
}
_Use_decl_annotations_ int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR cmd,int){
    using namespace pg;
    app=instance;
    if(FAILED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED))) return 1;
    INITCOMMONCONTROLSEX c{sizeof(c),ICC_STANDARD_CLASSES};InitCommonControlsEx(&c);
    int result=0;
#ifdef PG_COMPAT
    if(same(cmd,L"--update-trial") || same(cmd,L"--restore-trial") || same(cmd,L"--finish-checks")){
        result=updateTrial(same(cmd,L"--restore-trial"),same(cmd,L"--finish-checks"));
        CoUninitialize();return result;
    }
#endif
    if(same(cmd,L"--readiness")){
        const Status s=inspect();
        result=(s.elevated && s.belongs && s.matched ? 1:0) | (s.running?2:0) |
            (s.canProtect?4:0) | (s.protectedPin?8:0) | (s.filter?16:0);
    } else if(same(cmd,L"--check")){
        const Status s=inspect();
        result=(s.console?0:1)|(s.hello?0:2)|(s.nativeRecent?0:4)|(s.remnants?8:0);
    } else if((!*cmd || same(cmd,L"--run")) && installedMode()>=0){
        Runtime runtime;
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(IDD_RUNTIME),nullptr,runtimeProc,
                            reinterpret_cast<LPARAM>(&runtime))==-1) result=1;
    } else {
        Home home;
        if(DialogBoxParamW(app,MAKEINTRESOURCEW(IDD_HOME),nullptr,homeProc,
                            reinterpret_cast<LPARAM>(&home))==-1) result=1;
    }
    CoUninitialize();return result;
}
