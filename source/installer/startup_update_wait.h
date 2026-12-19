// Called on the existing independent runtime update thread, after plugin
// initialization and XexLoadImage have returned. Never call from DllMain.
#include "startup_update_delay.h"
static bool PeerSlopStartupCheckEnabled()
{
    BYTE enabled=0;DWORD size=1;
    return PeerSlopConfigApiValid() &&
        !PeerSlopConfigRead(0x6682f927,&enabled,&size) && enabled &&
        !PeerSlopStartupPromptsDisabled();
}
static bool PeerSlopWaitForStartupNetwork()
{
    typedef DWORD (WINAPI* Address)(DWORD,XNADDR*);
    typedef DWORD (WINAPI* Title)();
    typedef int (*Startup)(DWORD,WORD,WSADATA*,DWORD);
    typedef int (*Cleanup)(DWORD);
    Address address=(Address)XamProcedure(73);
    Title title=(Title)XamProcedure(463);
    Startup startup=(Startup)XamProcedure(36);
    Cleanup cleanup=(Cleanup)XamProcedure(2);
    if(!address||!title||!startup||!cleanup)return false;
    // SYSAPP networking has its own reference count. The dashboard's title
    // connection does not initialize this caller context for our worker.
    WSADATA wsa={0};
    if(startup(2,MAKEWORD(2,2),&wsa,0x20530800))return false;
    bool completed=false;
    PeerSlopStartupUpdateDelay delay;
    while(PeerSlopStartupCheckEnabled()){
        XNADDR local={0};DWORD status=address(2,&local);
        bool ready=status!=XNET_GET_XNADDR_PENDING &&
            !(status&(XNET_GET_XNADDR_NONE|XNET_GET_XNADDR_TROUBLESHOOT)) &&
            (status&XNET_GET_XNADDR_DNS) && local.ina.s_addr!=0;
        // A disconnect, changed address or dashboard/title transition restarts
        // the quiet period. This check does not initiate a Live sign-in.
        if(delay.Ready(GetTickCount(),ready,title(),local.ina.s_addr)){completed=true;break;}
        Sleep(500);
    }
    cleanup(2);
    return completed;
}
