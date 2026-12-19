#include "_hook_includes.h"
extern void PeerSlopEditorTrace(const char*,DWORD);
//#include "LaunchTitleEx.h"

typedef DWORD (*LAUNCHTITLEEXSAVEFUN)(const char * arg1, const char * arg2, const char * arg3, DWORD flags);

void __declspec(naked) LaunchTitleExSaveVar(void)
{
	__asm{
		li r3, LAUNCHTITLEEX_VAL
		nop
		nop
		nop
		nop
		nop
		nop
		blr
	}
}
LAUNCHTITLEEXSAVEFUN LaunchTitleExSave = (LAUNCHTITLEEXSAVEFUN)LaunchTitleExSaveVar;
// Explicit opt-in return routing. Ordinary BootEdit launches keep their normal
// dashboard exit; the request is consumed once and is never written to disk.
static BOOL PeerSlopEditorReturnPending=FALSE;
static BOOL PeerSlopEditorPrepReturn=FALSE;
static void PeerSlopEditorArmSdkReturn(){PeerSlopEditorReturnPending=TRUE;PeerSlopEditorPrepReturn=TRUE;}
static const char* PeerSlopEditorRoutePrepExit(const char* path,BOOL isDash)
{
    if(!PeerSlopEditorPrepReturn||!PeerSlopEditorReturnPending)return NULL;
    PeerSlopEditorReturnPending=FALSE;PeerSlopEditorPrepReturn=FALSE;
    return isDash?"\\Device\\Harddisk0\\Partition1\\DashLaunch\\DashLaunch.xex":NULL;
}
static const char* PeerSlopEditorReturn(const char* path,const char* command)
{
    const char* editor="\\Device\\Harddisk0\\Partition1\\PeerSlop\\BootEdit.xex";
    if(path && !stricmp(path,editor)) {
        PeerSlopEditorReturnPending=command && !strcmp(command,"--return-dashlaunch");
        return NULL;
    }
    if(PeerSlopEditorReturnPending && !PeerSlopEditorPrepReturn) {
        PeerSlopEditorReturnPending=FALSE;
        if(!path || !path[0] || !stricmp(path,"\\Device\\Flash\\dash.xex"))
            return "\\Device\\Harddisk0\\Partition1\\DashLaunch\\DashLaunch.xex";
    }
    return NULL;
}


DWORD LaunchTitleEx(const char * szLaunchPath, const char * szMountPath, const char * szCmdLine, DWORD flags)
{
    const char* peerReturn=PeerSlopEditorReturn(szLaunchPath,szCmdLine);
    if(peerReturn) {szLaunchPath=peerReturn;szMountPath=NULL;szCmdLine=NULL;flags=4;}
    if(szLaunchPath && strstr(szLaunchPath,"BootEdit.xex"))PeerSlopEditorTrace("EDITOR-title-request",flags);
	checkLaunchData(szLaunchPath, szMountPath, szCmdLine, flags);
// 	dbgPrintFake("LaunchTitleEx: %08x %08x %08x %08x\n", arg1, arg2, arg3, flags);
	return LaunchTitleExSave(szLaunchPath, szMountPath, szCmdLine, flags);
}

DWORD LaunchTitleExSaveCall(const char * arg1, const char * arg2, const char * arg3, DWORD flags)
{
	return LaunchTitleExSave(arg1, arg2, arg3, flags);
}

static BOOL isTitleExHooked = FALSE;
static DWORD launchTitleExOld[4];
void launchTitleExHook(void)
{
	if(!isTitleExHooked)
	{
		hookFunctionStartOrd(MODULE_XAM, xamExp_XamLoaderLaunchTitleEx, (PDWORD)LaunchTitleExSaveVar, launchTitleExOld, (DWORD)LaunchTitleEx);
		isTitleExHooked = TRUE;
	}
}

void launchTitleExUnhook(void)
{
	if(isTitleExHooked)
	{
		unhookFunctionStartOrd(MODULE_XAM, xamExp_XamLoaderLaunchTitleEx, launchTitleExOld);
		isTitleExHooked = FALSE;
	}
}

#include "editor_launch_data.h"
void PeerSlopEditorExecutableLoaded(const char* path)
{
    const char* name=path?strrchr(path,'\\'):NULL;
    name=name?name+1:path;
    if(name&&!stricmp(name,"BootEdit.xex"))PeerSlopEditorTrace("EDITOR-token-deferred-to-editor",0);
}
const char* PeerSlopEditorPrepareExit(const char* path,BOOL isDash){return PeerSlopEditorRoutePrepExit(path,isDash);}
