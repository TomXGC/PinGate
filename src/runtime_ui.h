// The main window owns the session signal. Settings, diagnostics and the
// updater never create a signal. Closing this window drops it immediately.
struct Runtime {
    Style style;
    RunningApp live;
    wchar_t sid[sidChars]{};
    int displayed=-2;
};
void paintRuntime(HWND h,Runtime& d,int mode){
    if(d.displayed==mode) return;
    d.displayed=mode;
    if(mode==1){
        SetDlgItemTextW(h,ID_BADGE,L"手动保护运行中   ·   仅限本次登录");
        SetDlgItemTextW(h,ID_BODY,L"按 Win + L 锁屏后，用 PIN 和手机上的 6 位码解锁。请确认登录选项里没有普通 PIN。");
    } else if(mode==0){
        SetDlgItemTextW(h,ID_BADGE,L"试用中   ·   原 PIN 仍可直接解锁");
        SetDlgItemTextW(h,ID_BODY,L"按 Win + L，在登录选项中测试手机图标。确认手机码能解锁后，点「管理设置」启用手动模式。");
    } else {
        SetDlgItemTextW(h,ID_BADGE,L"未能确认锁屏保护");
        SetDlgItemTextW(h,ID_BODY,L"组件未就绪或版本不匹配，普通 PIN 可能仍可直接解锁。请打开管理设置检查。");
    }
}
INT_PTR CALLBACK runtimeProc(HWND h,UINT m,WPARAM w,LPARAM l){
    auto* d=reinterpret_cast<Runtime*>(GetWindowLongPtrW(h,DWLP_USER));
    if(m==WM_INITDIALOG){
        d=reinterpret_cast<Runtime*>(l);SetWindowLongPtrW(h,DWLP_USER,l);
        d->style.init(h);
        if(!selfSid(d->sid) || !d->live.start(d->sid)){
            alert(h,desktopReady(d->sid)?L"PinGate 已运行，请从任务栏打开现有主窗口。":
                L"未能开启本次锁屏验证。请在本机已登录的桌面手动打开。",true);
            EndDialog(h,1);return TRUE;
        }
        paintRuntime(h,*d,installedMode());
        SetTimer(h,1,4000,nullptr);
        SendDlgItemMessageW(h,ID_MANAGE,BCM_SETSHIELD,0,TRUE);
        SetFocus(GetDlgItem(h,ID_MINIMIZE));
        return FALSE;
    }
    if(!d) return FALSE;
    if(m==WM_CLOSE || (m==WM_COMMAND && LOWORD(w)==IDCANCEL)){
        // Windows sends IDCANCEL with no control for Escape. Do not
        // accidentally switch protection off when dismissing with Escape.
        if(m==WM_COMMAND && !l){ShowWindow(h,SW_MINIMIZE);return TRUE;}
        d->live.stop();EndDialog(h,0);return TRUE;
    }
    if(m==WM_DESTROY){
        KillTimer(h,1);d->live.stop();SetWindowLongPtrW(h,DWLP_USER,0);return TRUE;
    }
    if((m==WM_TIMER || (m==WM_ACTIVATE && LOWORD(w)!=WA_INACTIVE)) && d->live.event){
        if(!IsIconic(h)) paintRuntime(h,*d,installedMode());
        return TRUE;
    }
    if(m==WM_COMMAND && LOWORD(w)==ID_MINIMIZE){
        ShowWindow(h,SW_MINIMIZE);return TRUE;
    }
    if(m==WM_COMMAND && LOWORD(w)==ID_MANAGE){
        if(!elevate(h)) alert(h,L"未打开管理页。当前保护设置保持不变。");
        return TRUE;
    }
    return colors(m,w,l);
}
