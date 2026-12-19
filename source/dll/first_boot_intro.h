extern BOOL PeerSlopIntroPersistentEnable(BOOL);
extern DWORD PeerSlopIntroPersistentPage(void);
#pragma once
#include "first_boot_policy.h"
#include "first_boot_text.h"

extern void PeerSlopIntroHudLoaded(const char*,HANDLE);
extern void PeerSlopIntroHudPage(DWORD,BOOL);
extern void PeerSlopIntroHudReport(void);
extern void PeerSlopIntroHudStop(void);
static volatile LONG PeerSlopLiveArmed,PeerSlopLiveActive,PeerSlopLiveExited;
static volatile LONG PeerSlopLiveRoutePending;
static volatile LONG PeerSlopLivePopupSeen;
static volatile LONG PeerSlopLiveWorkerPrepared;
static DWORD PeerSlopLiveStarted,PeerSlopLiveResult;
static char* PeerSlopLiveRoute;
static IMPORT_HOOK_SAVE PeerSlopLiveWaitSave;
static DWORD PeerSlopLiveWaitPatched[4];
static void (*PeerSlopLiveWaitOriginal)(void);
static volatile LONG PeerSlopIntroState; // 0 not started, 1 waiting, 2 resumed
static const char PeerSlopIntroDashboard[]="\\Device\\Flash\\dash.xex";
static BOOL PeerSlopIntroAcknowledged(void)
{
    HANDLE file=CreateFileA("ppintro:\\PeerSlop\\FirstBoot.completed",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    char bytes[15];DWORD read=0;BOOL ok;
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    ok=GetFileSize(file,NULL)==15&&ReadFile(file,bytes,15,&read,NULL)&&read==15&&!memcmp(bytes,"acknowledged-v1",15);
    CloseHandle(file);return ok;
}

static BOOL PeerSlopIntroBypass(void)
{
    return PeerSlopRecoveryActive()||g_SkipPlugins||g_PowerOnReason==SMC_PWR_REAS_12_EJECT;
}
static BOOL PeerSlopIntroPending(void)
{
    BOOL pending,acknowledged,bypass;
    // Do not remount the worker's alias from loader/readiness callbacks while
    // it is reading or writing the completion file.
    if(PeerSlopIntroState!=0||PeerSlopIntroBypass())return FALSE;
    if(MountPath("ppintro:","\\Device\\Harddisk0\\Partition1",FALSE)!=S_OK)return FALSE;
    pending=fileExists("ppintro:\\PeerSlop\\FirstBoot.pending");
    acknowledged=PeerSlopIntroAcknowledged();
    bypass=fileExists("ppintro:\\PeerSlop\\skip-config.once");
    deleteLink("ppintro:",FALSE);
    return PeerSlopIntroNeeded(pending!=FALSE,acknowledged!=FALSE,bypass!=FALSE);
}
static BOOL PeerSlopIntroAcknowledge(void)
{
    HANDLE file;DWORD written=0;BOOL ok;
    if(MountPath("ppintro:","\\Device\\Harddisk0\\Partition1",FALSE)!=S_OK)return FALSE;
    file=CreateFileA("ppintro:\\PeerSlop\\FirstBoot.completed",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
    if(file==INVALID_HANDLE_VALUE){deleteLink("ppintro:",FALSE);return FALSE;}
    ok=WriteFile(file,"acknowledged-v1",15,&written,NULL)&&written==15&&FlushFileBuffers(file);
    CloseHandle(file);
    if(!ok)DeleteFileA("ppintro:\\PeerSlop\\FirstBoot.completed");
    else DeleteFileA("ppintro:\\PeerSlop\\FirstBoot.pending");
    deleteLink("ppintro:",FALSE);return ok;
}
// Release builds retain no diagnostic buffers or filesystem trace output.
static void PeerSlopLiveTrace(const char* stage,DWORD status){}
static void PeerSlopLiveFlushTrace(void){}
static void PeerSlopLiveRemoveWaitHook(void)
{
    InterlockedExchange(&PeerSlopLiveArmed,0);
    if(PeerSlopLiveWaitSave.addr){
        // Never restore over another component's subsequent detour.
        if(!memcmp(PeerSlopLiveWaitSave.addr,PeerSlopLiveWaitPatched,sizeof(PeerSlopLiveWaitPatched)))
            unhookImpStub(&PeerSlopLiveWaitSave);
        PeerSlopLiveWaitSave.addr=NULL;
    }
}
#include "first_boot_direct_hud.h"
#include "first_boot_publish_display.h"
static DWORD WINAPI PeerSlopIntroWorker(void* unused)
{
    DWORD status,started=GetTickCount(),postCloseStarted=0;HANDLE event;
    unsigned page=0;char* selected;BOOL persistent=FALSE;
    const wchar_t* buttons[]={L"Next page",L"Previous page",L"Close"};
    if(PeerSlopLiveActive){
        PeerSlopLiveTrace("worker-start",0);
        // Keep the real frame loop running: no pause bit, repeated animation,
        // captured picture, stop request, or static replacement is involved.
        while(GetTickCount()-PeerSlopLiveStarted<11000)Sleep(50);
        PeerSlopLiveTrace("republish-original-display",PeerSlopPublishBootDisplay());
        PeerSlopLiveTrace("show-live-introduction",0);
    }else{
        while(XamGetCurrentTitleId()!=0xfffe07d1||XamLoaderGetState()!=XamLoaderStateTitleRunning){
            if(PeerSlopIntroBypass()||GetTickCount()-started>60000)return 0;
            Sleep(100);
        }
    }
    PeerSlopIntroHudLoaded("hud.xex",GetModuleHandle("hud.xex"));
    persistent=PeerSlopIntroPersistentEnable(TRUE);
    for(;;){
        MESSAGEBOX_RESULT answer={0};XOVERLAPPED operation={0};
        PeerSlopIntroHudPage(page,TRUE);
        event=CreateEvent(NULL,FALSE,FALSE,NULL);if(!event)return GetLastError();
        operation.hEvent=event;
        // The system message-box API has no per-button enabled property.
        // Boundary actions are rejected below; disabled visual styling still
        // requires the custom XUI control adapter before this is deployed.
        status=XShowMessageBoxUI(XUSER_INDEX_ANY,PeerSlopIntroTitle,PeerSlopIntroPages[page],persistent?3:(page==PEERSLOP_INTRO_PAGE_COUNT-1?3:2),buttons,page==PEERSLOP_INTRO_PAGE_COUNT-1?2:0,XMB_NOICON,&answer,&operation);
        if(status==ERROR_IO_PENDING){DWORD transferred=0;status=XGetOverlappedResult(&operation,&transferred,TRUE);}
        CloseHandle(event);
        if(persistent)page=PeerSlopIntroPersistentPage();
        if(PeerSlopLiveActive)PeerSlopLiveTrace("page-return",status);
        PeerSlopIntroHudReport();
        PeerSlopIntroHudPage(page,FALSE);
        // Cancel/Guide never acknowledges the introduction or starts plugins.
        if(status==ERROR_SUCCESS&&PeerSlopIntroButtonEnabled(page,answer.dwButtonPressed)){
            if(answer.dwButtonPressed==2){
                if(PeerSlopIntroAcknowledge())break;
            }else page=PeerSlopIntroNavigate(page,answer.dwButtonPressed);
        }else if(status!=ERROR_CANCELLED&&status!=ERROR_SUCCESS){
            if(GetTickCount()-started>60000)return status;
        }
        Sleep(500);
    }
    PeerSlopIntroHudPage(page,FALSE);
    PeerSlopIntroPersistentEnable(FALSE);
    // Completion has been flushed. Latch it before plugin callbacks can
    // request another title, and let the native dialog finish dismissing.
    InterlockedExchange(&PeerSlopIntroState,2);
    started=GetTickCount();
    while(XamIsUIActive()&&GetTickCount()-started<5000)Sleep(100);
    Sleep(250);
    PeerSlopIntroHudStop();
    if(PeerSlopLiveActive){postCloseStarted=GetTickCount();PeerSlopLiveTrace("ending-grace-start",0);}
    // Persist the first-boot flag before touching launch.ini or plugin loaders.
    // Reuse the original startup sequence, outside the title-loader callback.
    PeerSlopFirstRunOriginal(PeerSlopIntroDashboard);
    // The animation already played. The Close press must not become an INI
    // quick-launch shortcut, and the helper must not replay a fake animation.
    ldat.lhelpOpts&=~(LHELPOPT_FAKEANIM|LHELPOPT_FIRSTBUT);
    ldat.link[0]=0;ldat.dev[0]=0;
    selected=enumButtons(g_bootSubvert,NULL);
    if(PeerSlopLiveActive){
        // Keep the original animation thread, device and moving shine alive
        // during configuration/plugin initialization and a bounded grace.
        // This does not restart the animation, pause it or capture a picture.
        while(GetTickCount()-postCloseStarted<15000)Sleep(50);
        PeerSlopLiveTrace("ending-grace-finished",0);
        // Leave animation-module cleanup to the original title startup
        // thread. Plugin unload hooks must not acquire its loader ownership
        // indirectly from this system worker while that owner waits for us.
        PeerSlopLiveTrace("ending-ready-for-owner-cleanup",0);
    }
    PeerSlopReleaseStartup(TRUE);
    if(PeerSlopLiveActive){
        PeerSlopLiveRoute=selected?selected:(char*)PeerSlopIntroDashboard;
        InterlockedExchange(&PeerSlopLiveRoutePending,1);g_FirstRun=TRUE;
        PeerSlopLiveTrace("plugins-loaded-release-dashboard",0);return 0;
    }
    // Without a configured replacement dashboard there is nothing to launch:
    // stock dash is already running underneath the introduction.
    if(selected && ldat.link[0] && ldat.dev[0] &&
       _stricmp(ldat.dev,"\\Device\\Flash") && _stricmp(ldat.dev,"\\Device\\Flash\\") &&
       MountPath("ppintro:","\\Device\\Harddisk0\\Partition1",FALSE)==S_OK){
        if(fileExists("ppintro:\\lhelper.xex"))XLaunchNewImage("ppintro:\\lhelper.xex",0);
        deleteLink("ppintro:",FALSE);
    }
    return 0;
}
static DWORD WINAPI PeerSlopLiveWorkerEntry(void* unused)
{
    DWORD result;
    if(PeerSlopLiveWorkerPrepared){
        PeerSlopLiveTrace("early-worker-entered",0);
        while(!PeerSlopLiveActive || PeerSlopIntroState!=1)Sleep(10);
    }
    result=PeerSlopIntroWorker(unused);
    PeerSlopLiveResult=result;
    InterlockedExchange(&PeerSlopLiveExited,1);return result;
}
#include "first_boot_graphics_probe.h"
static BOOL PeerSlopBeginIntroduction(void)
{
    HANDLE thread=NULL;DWORD id=0,status;
    if(InterlockedCompareExchange(&PeerSlopIntroState,1,0))return TRUE;
    // Reserve startup ownership before the fallback can load plugins.
    InterlockedExchange(&PeerSlopStartupOwner,1);
    if(PeerSlopLiveActive && PeerSlopLiveWorkerPrepared){g_FirstRun=FALSE;return TRUE;}
    if(PeerSlopLiveActive)PeerSlopLiveTrace("worker-create-enter",0);
    status=ExCreateThread(&thread,0x20000,&id,(PVOID)XapiThreadStartup,
        PeerSlopLiveWorkerEntry,NULL,EX_CREATE_FLAG_SYSTEM|EX_CREATE_FLAG_SUSPENDED);
    if(PeerSlopLiveActive)PeerSlopLiveTrace("worker-create-return",status);
    if((LONG)status<0||!thread){InterlockedExchange(&PeerSlopStartupOwner,0);InterlockedExchange(&PeerSlopIntroState,0);return FALSE;}
    g_FirstRun=FALSE;
    status=ResumeThread(thread);
    if(PeerSlopLiveActive)PeerSlopLiveTrace("worker-resume-return",status);
    CloseHandle(thread);return TRUE;
}

// Only an explicitly armed diagnostic boot may take this path. Consume the
// marker before hooking anything; a failed test is not retried on next boot.
#include "first_boot_live_once.h"
void PeerSlopLiveAnimationWait(DWORD caller)
{
    if(PeerSlopLiveArmed && caller==0x816CE120){
        // Let the system compositor initialize without requesting animation
        // teardown. The animation keeps ownership of its own frame loop.
        PeerSlopLiveTrace("ui-thread-released",caller);return;
    }
    if(PeerSlopLiveArmed && caller==0x816A02A4 &&
       InterlockedCompareExchange(&PeerSlopLiveActive,1,0)==0){
        PeerSlopLiveStarted=GetTickCount();PeerSlopGraphicsSampleOnce(0);PeerSlopLiveTrace("title-entry-held",caller);
        if(PeerSlopBeginIntroduction()){
            while(!InterlockedCompareExchange(&PeerSlopLiveExited,0,0)){
                if(XamIsUIActive() && *(volatile DWORD*)0x81A9DE6C){InterlockedExchange(&PeerSlopLivePopupSeen,1);PeerSlopGraphicsSampleOnce(1);}
                else if(PeerSlopLivePopupSeen)PeerSlopGraphicsSampleOnce(2);
                PeerSlopLiveFlushTrace();
                if(PeerSlopIntroState==1 && !PeerSlopLivePopupSeen && GetTickCount()-PeerSlopLiveStarted>35000){
                    // Keep the same in-flight native introduction, but let
                    // normal title/UI initialization finish if HUD cannot.
                    PeerSlopLiveTrace("live-hold-deadline-dashboard-fallback",0);
                    if(XamIsUIActive() && *(volatile DWORD*)0x81A9DE6C){InterlockedExchange(&PeerSlopLivePopupSeen,1);PeerSlopGraphicsSampleOnce(1);}
                else if(PeerSlopLivePopupSeen)PeerSlopGraphicsSampleOnce(2);
                PeerSlopLiveFlushTrace();
                    PeerSlopLiveWaitOriginal();
                    InterlockedExchange(&PeerSlopLiveActive,0);
                    InterlockedExchange(&PeerSlopLiveArmed,0);
                    PeerSlopLiveRemoveWaitHook();
                    return;
                }
                Sleep(50);
            }
            PeerSlopLiveFlushTrace();
        }
        if(PeerSlopIntroState==2 && PeerSlopLiveActive){
            PeerSlopLiveTrace("defer-cleanup-until-initial-entry",0);
        }
        if(PeerSlopIntroState!=2){
            PeerSlopIntroHudPage(0,FALSE);PeerSlopIntroHudStop();
            PeerSlopLiveWaitOriginal();
            InterlockedExchange(&PeerSlopIntroState,2);
            InterlockedExchange(&PeerSlopStartupOwner,0);g_FirstRun=TRUE;
        }
        PeerSlopLiveRemoveWaitHook();
        PeerSlopLiveTrace("title-gate-return",PeerSlopLiveResult);PeerSlopLiveFlushTrace();
        return;
    }
    PeerSlopLiveWaitOriginal();
}
void* _ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)
static volatile DWORD PeerSlopLiveReturnFence;
static void PeerSlopLiveAnimationWaitEntry(void)
{
    PeerSlopLiveAnimationWait((DWORD)_ReturnAddress());
    PeerSlopLiveReturnFence++;
}
static void PeerSlopInstallLiveIntroTest(void)
{
    if(XboxKrnlVersion->Build!=17559 || !PeerSlopIntroPending())return;
    // Production eligibility is the pending/completed policy checked above.
    PeerSlopLiveTrace("one-shot-consumed",0);
    if(*(DWORD*)0x816A02A0!=0x483D2825 || *(DWORD*)0x816CE11C!=0x483A49A9)return;
    PeerSlopLiveWaitOriginal=(void(*)(void))resolveFunct("xboxkrnl.exe",610);
    if((DWORD)PeerSlopLiveWaitOriginal!=0x80061810)return;
    if(hookImpStub("xam.xex","xboxkrnl.exe",610,(DWORD)PeerSlopLiveAnimationWaitEntry,&PeerSlopLiveWaitSave))
    {
        memcpy(PeerSlopLiveWaitPatched,PeerSlopLiveWaitSave.addr,sizeof(PeerSlopLiveWaitPatched));
        InterlockedExchange(&PeerSlopLiveArmed,1);
    }
    PeerSlopLiveTrace("hook-installed",PeerSlopLiveArmed);
    if(PeerSlopLiveArmed){
        HANDLE thread=NULL;DWORD id=0,status;
        // Create before title-startup owns the loader synchronization. The
        // thread waits for the hold gate instead of being created inside it.
        InterlockedExchange(&PeerSlopLiveWorkerPrepared,1);
        // XBDM's system workers use the kernel-provided startup routine.
        // Avoid this module's XAPI thread-notification wrapper during boot.
        // Background scheduling is disabled at this stage. A foreground
        // system worker was hardware-verified to run before animation exit.
        status=ExCreateThread(&thread,0x20000,&id,NULL,
            PeerSlopLiveWorkerEntry,NULL,EX_CREATE_FLAG_SYSTEM|EX_CREATE_FLAG_SUSPENDED|EX_CREATE_FLAG_PRIORITY1);
        PeerSlopLiveTrace("early-worker-created",status);
        if((LONG)status<0||!thread){
            InterlockedExchange(&PeerSlopLiveWorkerPrepared,0);
            InterlockedExchange(&PeerSlopLiveArmed,0);
            PeerSlopLiveRemoveWaitHook();
        }else{ResumeThread(thread);CloseHandle(thread);}
    }
    PeerSlopLiveFlushTrace();
}

static BOOL PeerSlopCaptureActive(void){return PeerSlopLiveActive!=0;}

#pragma once
// The stock dashboard is already mapped before the introduction starts.
// After Close, give newly loaded dashboard plugins one ordinary launch to
// redirect. Run at executable entry, after XAM's startup callback returns.
// This never reboots the console or repeats plugin initialization.
#pragma once
// One-shot 17559 experiment. Drain the native shutdown serial queue while
// the animation owner still retains its original renderer. No queue mutation.
static volatile LONG PeerSlopShutdownQueueReady;
static HRESULT WINAPI PeerSlopShutdownQueueBarrier(void* unused)
{
    InterlockedExchange(&PeerSlopShutdownQueueReady,1);
    return S_OK;
}
static void PeerSlopWaitShutdownQueueWithAnimation(void)
{
    HXAMTASK task=NULL;XAMTASKATTRIBUTES attributes={0};DWORD started=GetTickCount();HRESULT status;
    static const DWORD guard[]={0x3d6081aa,0x39410058,0x3d201000};
    if(XboxKrnlVersion->Build!=17559 ||
       (DWORD)resolveFunct("xam.xex",431)!=0x816ba440 ||
       (DWORD)resolveFunct("xam.xex",433)!=0x816b7b80 ||
       !MmIsAddressValid((PVOID)0x816d91e0) ||
       memcmp((PVOID)0x816d91e0,guard,sizeof(guard)))return;
    attributes.dwProperties=XAMPROPERTY_MISC_SERIALQUEUE;
    attributes.typ.hxamtaskqueue=*(HXAMTASKQUEUE*)0x81aa3e90;
    if(!attributes.typ.hxamtaskqueue || !MmIsAddressValid(attributes.typ.hxamtaskqueue))return;
    InterlockedExchange(&PeerSlopShutdownQueueReady,0);
    status=XamTaskSchedule(PeerSlopShutdownQueueBarrier,NULL,&attributes,&task);
    PeerSlopLiveTrace("pre-cleanup-serial-barrier-queued",status);
    if(FAILED(status)||!task)return;
    while(!PeerSlopShutdownQueueReady && GetTickCount()-started<30000)Sleep(10);
    PeerSlopLiveTrace(PeerSlopShutdownQueueReady?"pre-cleanup-serial-barrier-ready":"pre-cleanup-serial-barrier-timeout",GetTickCount()-started);
    XamTaskCloseHandle(task);
}

typedef DWORD (*PeerSlopInitialDashEntry)(DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD);
static PLDR_DATA_TABLE_ENTRY PeerSlopInitialDashModule;
static PeerSlopInitialDashEntry PeerSlopInitialDashOriginal;
static volatile LONG PeerSlopInitialDashRelaunched;
static DWORD PeerSlopInitialDashStart(DWORD a,DWORD b,DWORD c,DWORD d,DWORD e,DWORD f,DWORD g,DWORD h)
{
    if(PeerSlopInitialDashModule->EntryPoint==(PVOID)PeerSlopInitialDashStart)
        PeerSlopInitialDashModule->EntryPoint=(PVOID)PeerSlopInitialDashOriginal;
    if(PeerSlopLiveActive && PeerSlopIntroState==2 &&
       InterlockedCompareExchange(&PeerSlopInitialDashRelaunched,1,0)==0 &&
       InterlockedExchange(&PeerSlopLiveRoutePending,0)){
        const char* destination=PeerSlopLiveRoute?PeerSlopLiveRoute:PeerSlopIntroDashboard;
        // Startup/configuration is already complete. The ordinary launch must
        // traverse the current plugin hooks, not start the introduction again.
        PeerSlopWaitShutdownQueueWithAnimation();
        PeerSlopLiveTrace("initial-entry-animation-cleanup-enter",KeGetCurrentProcessType());
        PeerSlopLiveFlushTrace();
        PeerSlopLiveWaitOriginal();
        PeerSlopLiveTrace("initial-entry-animation-cleanup-return",0);
        g_FirstRun=FALSE;
        PeerSlopLiveTrace("post-intro-dashboard-relaunch",XamLoaderGetState());
        PeerSlopLiveFlushTrace();
        InterlockedExchange(&PeerSlopLiveActive,0);
        XLaunchNewImage(destination,0);
    }
    return PeerSlopInitialDashOriginal(a,b,c,d,e,f,g,h);
}
void PeerSlopInitialDashboardLoaded(const char* path,void* module)
{
    PLDR_DATA_TABLE_ENTRY entry=(PLDR_DATA_TABLE_ENTRY)module;const char* leaf;
    static const DWORD expected[]={0x7d8802a6,0x48002615,0x3be1fe10,0x9421fe10};
    if(XboxKrnlVersion->Build!=17559 || !PeerSlopLiveArmed ||
       PeerSlopInitialDashModule || !module || !path)return;
    leaf=strrchr(path,'\\');leaf=leaf?leaf+1:path;
    if(_stricmp(leaf,"dash.xex"))return;
    if(!MmIsAddressValid(entry) || (DWORD)entry->ImageBase!=0x92000000 ||
       (DWORD)entry->EntryPoint!=0x92196610 || !MmIsAddressValid(entry->EntryPoint) ||
       memcmp(entry->EntryPoint,expected,sizeof(expected)))return;
    PeerSlopInitialDashModule=entry;
    PeerSlopInitialDashOriginal=(PeerSlopInitialDashEntry)entry->EntryPoint;
    entry->EntryPoint=(PVOID)PeerSlopInitialDashStart;
    PeerSlopLiveTrace("post-intro-dashboard-entry-armed",0);
}
