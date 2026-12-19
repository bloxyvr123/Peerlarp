/* HDD-only startup fallback. Runs on XAM's scheduled task workers, outside
 * DLL attach and loader callbacks. No reboot, SMC patch or NAND image write. */
static HXAMTASK PeerSlopReadinessTask=INVALID_HANDLE_VALUE;
static volatile LONG PeerSlopReadinessRunning;
static BOOL PeerSlopReadinessStopped;
static DWORD PeerSlopReadinessLastReason=MAXDWORD;
// Disable the temporary readiness retry without changing normal startup hooks.
#ifndef PEERSLOP_STARTUP_RETRY
#define PEERSLOP_STARTUP_RETRY 1
#endif

#include "first_boot_intro.h"

static BOOL PeerSlopFallbackBootBlocked(void)
{
    return PeerSlopRecoveryActive() || g_SkipPlugins ||
           g_PowerOnReason==SMC_PWR_REAS_12_EJECT;
}

/* Probe uses its own alias and no parser globals. A readable nonempty INI,
 * USB enumeration completion and a live dashboard are readiness conditions.
 * Win32 calls can themselves block; the timeout bounds polling, not OS I/O. */
static DWORD PeerSlopStartupReadinessProbe(void)
{
    DWORD drive;LARGE_INTEGER timeout;NTSTATUS status;BOOL found=FALSE;
    if(PeerSlopFallbackBootBlocked())return 10;
    if(!g_kernSupported)return 1;
    if(PeerSlopLiveArmed)return 11;
    if(PeerSlopIntroPending()){PeerSlopBeginIntroduction();return 11;}
    if(XamGetCurrentTitleId()!=0xfffe07d1 || XamLoaderGetState()!=XamLoaderStateTitleRunning)return 2;
    timeout.QuadPart=0;
    status=KeWaitForSingleObject(UsbdBootEnumerationDoneEvent,UserRequest,PROC_USER,FALSE,&timeout);
    if(status!=0)return 3;
    if(MountPath("ppready:","\\Device\\Harddisk0\\Partition1",FALSE)!=S_OK)return 4;
    {
        DWORD attributes=GetFileAttributes("ppready:\\PeerSlop\\skip-config.once");
        DWORD error=GetLastError();
        deleteLink("ppready:",FALSE);
        if(attributes!=MAXDWORD)return 10;
        if(error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND)return 4;
    }
    for(drive=0;drive<MOUNT_MAX_INI;++drive){
        HANDLE file;DWORD size,read=0;BYTE byte;
        if(MountPath("ppready:",drives[drive].mountPath,FALSE)!=S_OK)continue;
        file=CreateFileA("ppready:\\launch.ini",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
        if(file!=INVALID_HANDLE_VALUE){
            size=GetFileSize(file,NULL);
            found=size>=2 && size<=65536 && ReadFile(file,&byte,1,&read,NULL) && read==1;
            CloseHandle(file);
        }
        deleteLink("ppready:",FALSE);
        if(found)return 0;
    }
    return 5;
}

static BOOL PeerSlopFallbackInitialize(void)
{
    BOOL configLoaded=FALSE,patchLoaded=TRUE;
    /* No late application of patches.bin. Plugin failures are never retried. */
    seekIniPatch(&configLoaded,&patchLoaded);
    PeerBootTrace("fallback-ini-result",NULL,configLoaded);
    if(!configLoaded)return FALSE;
    setOptsFromIni();
    iniEnd();
    if(!g_SkipPlugins && !PeerSlopSkipBootPlugins())PeerSlopStartBootPlugins();
    PeerSlopInitializeBootSettings();
    g_FirstRun=FALSE;
    PeerBootTrace("fallback-initialized",NULL,ldat.iniPathSel);
    return TRUE;
}

static HRESULT WINAPI PeerSlopReadinessTick(PVOID unused)
{
    DWORD reason;BOOL completed;
    if(InterlockedCompareExchange(&PeerSlopReadinessRunning,1,0))return S_OK;
    if(PeerSlopReadinessStopped)goto done;
    if(PeerSlopStartupOwner==2){PeerSlopReadinessStopped=TRUE;goto done;}
    if(PeerSlopStartupOwner==1)goto done;
    reason=PeerSlopStartupReadinessProbe();
    if(reason!=PeerSlopReadinessLastReason){
        PeerBootTrace("fallback-readiness",NULL,reason);
        if(reason==2){
            PeerBootTrace("fallback-current-title",NULL,XamGetCurrentTitleId());
            PeerBootTrace("fallback-loader-state",NULL,XamLoaderGetState());
        }
        PeerSlopReadinessLastReason=reason;
    }
    if(reason==10){
        PeerBootTrace("fallback-bypassed",NULL,reason);
        PeerSlopReadinessStopped=TRUE;PeerBootFlush();goto done;
    }
    if(reason!=0 || !PeerSlopClaimStartup())goto done;
    /* A loader callback may have completed while the readiness probe ran. */
    if(PeerSlopStartupOwner==2 || PeerSlopFallbackBootBlocked()){
        PeerSlopReleaseStartup(FALSE);PeerSlopReadinessStopped=TRUE;goto done;
    }
    if(XamGetCurrentTitleId()!=0xfffe07d1 || XamLoaderGetState()!=XamLoaderStateTitleRunning){
        PeerSlopReleaseStartup(FALSE);goto done;
    }
    PeerBootTrace("fallback-owner-claimed",NULL,0);
    __try {completed=PeerSlopFallbackInitialize();}
    __except(EXCEPTION_EXECUTE_HANDLER){
        PeerBootTrace("fallback-exception-no-retry",NULL,GetExceptionCode());
        /* A plugin could have partially initialized. Never load it twice. */
        g_FirstRun=FALSE;completed=TRUE;
    }
    PeerSlopReleaseStartup(completed);
    if(completed)PeerSlopReadinessStopped=TRUE;
    PeerBootFlush();
done:
    InterlockedExchange(&PeerSlopReadinessRunning,0);return S_OK;
}

static void PeerSlopScheduleReadiness(void)
{
    XAMTASKATTRIBUTES attributes;HRESULT status;
    if(!PEERSLOP_STARTUP_RETRY)return;
    if(PeerSlopReadinessTask!=INVALID_HANDLE_VALUE)return;
    memset(&attributes,0,sizeof(attributes));
    attributes.dwProperties=XAMPROPERTY_TYPE_PERIODIC | XAMPROPERTY_CPUUSAGE_LO |
        XAMPROPERTY_DURATION_LONG | XAMPROPERTY_PRI_NORMAL | XAMPROPERTY_MISC_ONSYSTEMBEHALF;
    attributes.typ.dwPeriod=1000;

    status=XamTaskSchedule(PeerSlopReadinessTick,NULL,&attributes,&PeerSlopReadinessTask);
    PeerBootTrace("fallback-task-scheduled",NULL,status);
}

char* firstRunTasks(const char* xex)
{
    char* result;
    if(InterlockedExchange(&PeerSlopLiveRoutePending,0)){g_FirstRun=FALSE;return PeerSlopLiveRoute;}
    if(PeerSlopLiveArmed && !PeerSlopLiveActive){g_FirstRun=FALSE;return (char*)xex;}
    if(PeerSlopIntroState==1 || PeerSlopIntroPending()){PeerSlopBeginIntroduction();return (char*)PeerSlopIntroDashboard;}
    if(!PeerSlopClaimStartup()){
        PeerBootTrace("hook-initialization-already-owned",xex,PeerSlopStartupOwner);
        return (char*)xex;
    }
    PeerBootTrace("hook-owner-claimed",xex,0);
    result=PeerSlopFirstRunOriginal(xex);
    PeerSlopReleaseStartup(PeerSlopStartupConfigLoaded || PeerSlopFallbackBootBlocked());
    return result;
}
