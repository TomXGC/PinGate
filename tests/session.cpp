#include "session.h"
#include <stdio.h>
using namespace pg;
#define T(x) do{if(!(x)){printf("FAIL line %d %s\n",__LINE__,#x);return 1;}}while(0)
int wmain(int argc,wchar_t** argv){
    if(argc==2 && same(argv[1],L"--state")){
        wchar_t sid[sidChars]{};
        if(!selfSid(sid)) return 8;
        SessionMark mark{};
        const bool desktop=sessionOwner(sid,false,&mark);
        const bool locked=!desktop && sessionOwner(sid,true,&mark);
        const bool live=(desktop || locked) && marked(sid,mark);
        return (desktop?1:0)|(locked?2:0)|(live?4:0);
    }
    WTSINFOEXW v{}; auto& s=v.Data.WTSInfoExLevel1;
    auto lock=[&](){return sessionMatches(v,2,L"Account",L"Computer",true);};
    T(!lock());
    v.Level=1;s.SessionId=2;s.SessionFlags=WTS_SESSIONSTATE_LOCK;s.SessionState=WTSActive;
    T(!lock());
    s.LogonTime.QuadPart=1;
    T(!lock());
    StringCchCopyW(s.UserName,ARRAYSIZE(s.UserName),L"account");
    StringCchCopyW(s.DomainName,ARRAYSIZE(s.DomainName),L"COMPUTER");
    T(lock());
    T(!sessionMatches(v,2,L"other",L"Computer",true));
    T(!sessionMatches(v,2,L"account",L"other",true));
    T(!sessionMatches(v,3,L"account",L"Computer",true));
    T(!sessionMatches(v,0,L"account",L"Computer",true));
    s.SessionState=WTSDisconnected;
    T(!lock());
    s.SessionState=WTSActive;s.SessionFlags=WTS_SESSIONSTATE_UNLOCK;
    T(!lock() && sessionMatches(v,2,L"Account",L"Computer",false));
    s.SessionFlags=-1;
    T(!lock());
    SessionMark current{100,2,1};
    wchar_t a[320]{},b[320]{};
    T(signalName(L"S-1-5-21-1",current,a));
    T(signalName(L"S-1-5-21-1",SessionMark{99,2,1},b) && !same(a,b));
    T(signalName(L"S-1-5-21-1",SessionMark{100,3,1},b) && !same(a,b));
    T(signalName(L"S-1-5-21-2",current,b) && !same(a,b));
    T(!signalName(L"S-1-5-21-1",SessionMark{},b));
    puts("Lock, cold sign-in, session switch, unknown state and other user tests passed.");
    wchar_t sid[sidChars]{};
    T(selfSid(sid));
    printf("Local console=%d active desktop matched=%d active lock matched=%d\n",
           localConsole(),sessionOwner(sid,false),isBoundLock(sid));
    printf("Manual app signal in this session=%d\n",desktopReady(sid) || isBoundLock(sid));
    if(argc==2 && same(argv[1],L"--lifecycle")){
        T(sessionOwner(sid,false) && !desktopReady(sid));
        RunningApp first,second;
        T(!first.start(L"S-1-5-21-111-222-333-1100"));
        T(first.start(sid) && desktopReady(sid) && !isBoundLock(sid));
        T(!second.start(sid) && desktopReady(sid));
        first.stop();
        T(!desktopReady(sid) && second.start(sid) && desktopReady(sid));
        second.stop();T(!desktopReady(sid));
        puts("Open, duplicate, exit, reopen and final cleanup passed.");
    }
    return 0;
}
