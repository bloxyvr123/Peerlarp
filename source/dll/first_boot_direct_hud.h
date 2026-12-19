#pragma once
// These are the native activation APIs and the exact 17559 HUD parameter
// layout, corroborated by xamp.h, XAM export 665/580 and the stock HUD callback.
typedef BOOL (WINAPI *PeerHudRequest)(XHUDOPENSTATE);
typedef HRESULT (WINAPI *PeerHudLoad)(LPCSTR,DWORD,PVOID,DWORD,PXOVERLAPPED,PVOID);
typedef VOID (WINAPI *PeerHudUnrequest)(void);
static volatile LONG PeerHudDirectBusy;
static MESSAGEBOX_PARAMS PeerHudDirectParams;
static MESSAGEBOX_RESULT PeerHudDirectAnswer;
static DWORD PeerSlopHudUser(void)
{
    DWORD user;XINPUT_STATE state;
    for(user=0;user<4;++user)if(XInputGetState(user,&state)==ERROR_SUCCESS)return user;
    return 0;
}
static DWORD PeerSlopShowHudDirect(LPCWSTR title,LPCWSTR body,DWORD count,LPCWSTR* buttons,DWORD focus,MESSAGEBOX_RESULT* answer)
{
    PeerHudRequest request=(PeerHudRequest)resolveFunct("xam.xex",665);
    PeerHudLoad load=(PeerHudLoad)resolveFunct("xam.xex",580);
    PeerHudUnrequest unrequest=(PeerHudUnrequest)resolveFunct("xam.xex",585);
    DWORD user=PeerSlopHudUser(),i,selected;HRESULT status;
    if(!request||!load||!unrequest||count<1||count>3)return ERROR_NOT_SUPPORTED;
    if(wcslen(title)>=43 || wcslen(body)>=384)return ERROR_INSUFFICIENT_BUFFER;
    for(i=0;i<count;++i)if(wcslen(buttons[i])>=43)return ERROR_INSUFFICIENT_BUFFER;
    if(InterlockedCompareExchange(&PeerHudDirectBusy,1,0))return ERROR_BUSY;
    memset(&PeerHudDirectParams,0,sizeof(PeerHudDirectParams));
    PeerHudDirectParams.dwUserIndex=user;PeerHudDirectParams.eHudType=1;
    wcscpy_s(PeerHudDirectParams.szTitle,43,title);wcscpy_s(PeerHudDirectParams.szText,384,body);
    PeerHudDirectParams.cButtons=count;PeerHudDirectParams.dwFocusButton=focus;
    PeerHudDirectParams.dwFlags=XMB_NOICON;
    for(i=0;i<count;++i)wcscpy_s(PeerHudDirectParams.rgButtons[i],43,buttons[i]);
    PeerHudDirectAnswer.dwButtonPressed=0xfffffffe;
    PeerHudDirectParams.pResult=&PeerHudDirectAnswer;
    // No private inter-app IO completion object is manufactured. The stock
    // HUD callback writes this shared system-module result before unloading.
    PeerHudDirectParams.pOverlapped=NULL;
    PeerSlopLiveTrace("direct-hud-user",user);
    if(!request(XHUDOPENSTATE_ERROR)){
        InterlockedExchange(&PeerHudDirectBusy,0);return ERROR_BUSY;
    }
    PeerSlopLiveTrace("direct-hud-activation-requested",0);
    status=load("hud.xex",user,&PeerHudDirectParams,sizeof(PeerHudDirectParams),NULL,NULL);
    PeerSlopLiveTrace("direct-hud-load-result",status);
    if(FAILED(status)){unrequest();InterlockedExchange(&PeerHudDirectBusy,0);return status;}
    do{
        // Keep the startup deadline only until the native scene is visible.
        // The 17559 root address is also validated by the unchanged adapter.
        if(PeerSlopLiveActive && XamIsUIActive() && *(volatile DWORD*)0x81A9DE6C)
            InterlockedExchange(&PeerSlopLivePopupSeen,1);
        selected=(DWORD)InterlockedCompareExchange((volatile LONG*)&PeerHudDirectAnswer.dwButtonPressed,0xfffffffe,0xfffffffe);
        if(selected==0xfffffffe)Sleep(20);
    }while(selected==0xfffffffe);
    answer->dwButtonPressed=selected;
    PeerSlopLiveTrace("direct-hud-answer",selected);
    InterlockedExchange(&PeerHudDirectBusy,0);
    return selected==0xffffffff?ERROR_CANCELLED:ERROR_SUCCESS;
}
static DWORD WINAPI PeerSlopDirectHudPreviewWorker(void* unused)
{
    LPCWSTR buttons[]={L"Close"};MESSAGEBOX_RESULT answer={0};
    DWORD status=PeerSlopShowHudDirect(L"Direct HUD path test",
        L"This popup is activated directly by the runtime. Select Close to verify that the result reaches the runtime.",1,buttons,0,&answer);
    PeerSlopLiveTrace("direct-hud-preview-finished",status);return status;
}
DWORD PeerSlopPreviewHudDirect(void)
{
    HANDLE thread=NULL;DWORD id=0,status;
    if(XboxKrnlVersion->Build!=17559)return ERROR_NOT_SUPPORTED;
    status=ExCreateThread(&thread,0x20000,&id,(PVOID)XapiThreadStartup,
        PeerSlopDirectHudPreviewWorker,NULL,EX_CREATE_FLAG_SYSTEM|EX_CREATE_FLAG_SUSPENDED);
    if((LONG)status<0||!thread)return status;
    ResumeThread(thread);CloseHandle(thread);return 0;
}
