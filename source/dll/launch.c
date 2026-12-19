/*
	Dash Launch 2 main core code
	[cOz]
*/

#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <ppcintrinsics.h>
#include "xkelib.h"
#include "../_common.h"
#include "utility.h"
#include "iniparse.h"
#include "tasks/_all_tasks.h"
#include "hooks/_all_hooks.h"
#include "launch.h"
#include "opts.h"
#include "optsHandlers.h"
#include "boot_diagnostic.h"
#include "startup_readiness_state.h"

static DWORD PeerBootMountTrace(DWORD,char*);
static HRESULT PeerBootRawMount(const char*,const char*,BOOL);
static BOOL PeerBootFileExists(PCHAR);
static BOOL PeerBootDriveExists(PCHAR);
static BOOL PeerBootLoadPatches(char*);


#define  _HAS_EXCEPTIONS  0

#define XEXLOAD_DASH	"\\Device\\Flash\\dash.xex"
#define XEXLOAD_DASH2	"\\SystemRoot\\dash.xex"
static char dashHdd[MAX_PATH];
static char dashStartup[MAX_PATH];

// a place to export plugin path pointer
extern PLUGIN_LOAD_PATH dlaunchPluginPath = {0, NULL, NULL};

// yeah this method sucks, but it also makes constants more easily accessible
#include "launch_constants.h"

DWORD getButtons(DWORD reps, BOOL stall, WORD debounce)
{
	BOOL bUnk;
	DWORD buttons = 0;
	DWORD cnt = 0;
	DWORD devcontx = 0;
	DWORD packet;
	XINPUT_GAMEPAD Gamepad;
	NTSTATUS contx = -1;
	//ULARGE_INTEGER tbStart;
	//ULARGE_INTEGER tbEnd;
	//DbgPrint("\nstart reps %d stall: %d bounce: %04x\n", reps, stall, bounce);
	//tbStart.QuadPart = __mftb();
	while(cnt < reps)
	{
		if(contx < 0)
		{
			contx = XamUserGetDeviceContext(0, 0, &devcontx);
			cnt++;
		}
		else if(XInputdReadState(devcontx, &packet, &Gamepad, &bUnk) >= 0)
		{
			if(Gamepad.wButtons != 0)
			{
				buttons = (DWORD)(Gamepad.wButtons&0xFFFF);
				if(stall == FALSE)
					return buttons;
			}
		}
		cnt++;
		Sleep(35);
	}
	//tbEnd.QuadPart = __mftb();
	//DbgPrint("rep cnt %d\n", reps);
	//DbgPrint("start tb: %08x %08x\n", tbStart.HighPart, tbStart.LowPart);
	//DbgPrint("end tb  : %08x %08x diff: %08x %08x\n", tbEnd.HighPart, tbEnd.LowPart, (tbEnd.HighPart-tbStart.HighPart), (tbEnd.LowPart-tbStart.LowPart));
	return buttons;
}
//DWORD getButtons(DWORD reps, BOOL stall, WORD debounce)
//{
//	DWORD buttons = 0;
//	WORD bounce;
//	DWORD cnt = 0;
//	PDWORD devcontx = NULL;
//	DWORD packet;
//	XINPUT_GAMEPAD Gamepad;
//	NTSTATUS contx = -1;
//	bounce = debounce; // gonna use this to filter held buttons
//	//ULARGE_INTEGER tbStart;
//	//ULARGE_INTEGER tbEnd;
//	//DbgPrint("\nstart reps %d stall: %d bounce: %04x\n", reps, stall, bounce);
//	//tbStart.QuadPart = __mftb();
//	while(cnt < reps)
//	{
//		if(contx < 0)
//		{
//			contx = XamUserGetDeviceContext(0, 0, &devcontx);
//			cnt++;
//		}
//		else if(XInputdReadState(devcontx, &packet, &Gamepad) >= 0)
//		{
//			if(bounce == 0)
//			{
//				if(Gamepad.wButtons != 0)
//				{
//					buttons = (DWORD)(Gamepad.wButtons&0xFFFF);
//					if(stall == 0)
//						return buttons;
//				}
//				cnt++;
//			}
//			else if((Gamepad.wButtons&bounce) == 0)
//			{
//				bounce = 0;
//				cnt++;
//			}
//		}
//		//YieldProcessor(); // db16cyc
//		//KeStallExecutionProcessor(32500);
//		Sleep(35);
//	}
//	//tbEnd.QuadPart = __mftb();
//	//DbgPrint("rep cnt %d\n", reps);
//	//DbgPrint("start tb: %08x %08x\n", tbStart.HighPart, tbStart.LowPart);
//	//DbgPrint("end tb  : %08x %08x diff: %08x %08x\n", tbEnd.HighPart, tbEnd.LowPart, (tbEnd.HighPart-tbStart.HighPart), (tbEnd.LowPart-tbStart.LowPart));
//	return buttons;
//}

char* enumButtons(DWORD pad, char* xex)
{
// 	char* xexname = xex;
	DWORD item = 0;
// 	if(xex != NULL)
// 		dbgPrintFake("enumbuttons pad %08x g_bootSubvert %08x xex %s firstbut %d\n", pad, g_bootSubvert, xex, ((ldat.lhelpOpts&LHELPOPT_FIRSTBUT) != 0));
// 	else
// 		dbgPrintFake("enumbuttons pad %08x g_bootSubvert %08x firstbut %d\n", pad, g_bootSubvert, ((ldat.lhelpOpts&LHELPOPT_FIRSTBUT) != 0));
	if(g_bootSubvert != 0)
	{
		if((ldat.lhelpOpts&LHELPOPT_FIRSTBUT) == 0)
		{
			if((pad == 0) || (pad == 0xFFFF))
				pad = g_bootSubvert;
			g_bootSubvert = 0;
		}
	}
	if((pad == 0) || (pad == 0xFFFF)) // no controller or no button pressed
		item = DEFAULT;
	else if(pad & XINPUT_GAMEPAD_A) // 0x1000
		item = BUT_A;
	else if(pad & XINPUT_GAMEPAD_B) // 0x2000
		item = BUT_B;
	else if(pad & XINPUT_GAMEPAD_X) // 0x4000
		item = BUT_X;
	else if(pad & XINPUT_GAMEPAD_Y) // 0x8000
		item = BUT_Y;
	else if(pad & XINPUT_GAMEPAD_START) // 0x10
		item = START;
	else if(pad & XINPUT_GAMEPAD_BACK) // 0x20
		item = BACK;
	else if(pad & XINPUT_GAMEPAD_LEFT_SHOULDER) // 0x100
		item = LBUMP;
	else if(pad & XINPUT_GAMEPAD_LEFT_THUMB) // 0x40
		item = LTHUMB;
	else if(pad & XINPUT_GAMEPAD_RIGHT_THUMB) // 0x80
		item = RTHUMB;
	else if(pad & XINPUT_DUMMY_CONSPWR) // 0x10000
		item = CONSPWR;
	else if(pad & XINPUT_DUMMY_GUIDEPWR) // 0x20000
		item = GUIDEPWR;
	else if(pad & XINPUT_DUMMY_CONFIG) // 0x40000
		item = CONFIGFILE;
	else if(pad & XINPUT_DUMMY_FAKEANIM) // 0x80000
		item = BOOTANIM;
	else if(pad & XINPUT_DUMMY_FORCE_DASH) // 0x100000
	{
		ldat.ltype = LHELPER_XEX;
		strcpy_s(ldat.link, MAX_PATH, MOUNT_NAME);
		strcat_s(ldat.link, MAX_PATH, "\\dash.xex");
		strcpy_s(ldat.dev, MAX_PATH, dashStartup);
		return helper;
	}
	// in case user was holding an unconfigured button
	if((launch[item].launchpath[0] == 0) || (launch[item].flags == INVALID_ITEM))
		item = DEFAULT;
	if(launch[item].launchpath[0] != 0)
	{
		if(mountToPath(launch[item].dev, MOUNT_NAME))
		{
			strcpy_s(ldat.link, MAX_PATH, MOUNT_NAME);
			strcat_s(ldat.link, MAX_PATH, launch[item].launchpath);
			//dbgPrintFake("checking exists %s\n", ldat.link);
			if(fileExists(ldat.link))
			{
				if(launch[item].flags == CON_PATH)
				{
					ldat.ltype = LHELPER_CON;
					strcpy_s(ldat.link, MAX_PATH, MOUNT_OBJECT);
					strcat_s(ldat.link, MAX_PATH, launch[item].launchpath);
					strcpy_s(ldat.dev, MAX_PATH, drives[launch[item].dev].mountPath);
					return helper;
				}
				else if(launch[item].flags == XEX_PATH)
				{
					ldat.ltype = LHELPER_XEX;
					strcpy_s(ldat.dev, MAX_PATH, drives[launch[item].dev].mountPath);
					return helper;
				}
			}
			//else
			//	dbgPrintFake("file %s does not exist\n", ldat.link);
		}
		//else
		//	DbgPrint("could not mount %s\n", launch[item].dev);
	}
	return xex;
}

BOOL isXexDash(const char* xexName)
{
	if(xexName != NULL)
	{
		if(stricmp(xexName, XEXLOAD_DASH2) == 0)
			return TRUE;
		else if(stricmp(xexName, XEXLOAD_DASH) == 0)
			return TRUE;
		else if(stricmp(xexName, dashHdd) == 0)
			return TRUE;
	}
	return FALSE;
}

// returns 1 on success
DWORD mountToPath(DWORD mountItem, char* mountName)
{
	DWORD sta;
	if(mountItem >= MOUNT_MAX_ITEMS)
		return 0;
	if(mountItem == MOUNT_HDD)
	{
		if((XboxHardwareInfo->Flags && XBOX_HW_FLAG_HDD) == 0)
			return 0;
	}
	sta = (MountPath(mountName, drives[mountItem].mountPath, FALSE) == S_OK);
	if(sta == 0)
		sta = (MountPath(mountName, drives[mountItem].mountPath, FALSE) == S_OK);
	//DbgPrint("launch.xex: mount %s to %s (%s)\n", mountPath[mountItem], mountName, (sta == 0 ? "Failed" : "Success"));
	return sta;
}

const char* getMountPathItem(int num)
{
	return drives[num].mountPath;
}

void showLaunchData(void)
{
	DWORD dwLaunchDataSize = 0;
	DWORD dwStatus = XGetLaunchDataSize(&dwLaunchDataSize);
	dbgPrintFake("ldata sz: 0x%x ret: 0x%08x\n", dwLaunchDataSize, dwStatus);
	if((dwStatus == ERROR_SUCCESS)&&(dwLaunchDataSize != 0))
	{
		BYTE* pLaunchData = (BYTE*)ExAllocatePoolTypeWithTag(((dwLaunchDataSize+0xFFFF)&~0xFFFF), 'DLND', PoolTypeSystem);
		if(pLaunchData != NULL)
		{
			dwStatus = XGetLaunchData(pLaunchData, dwLaunchDataSize);
			if(dwStatus == ERROR_SUCCESS)
			{
				DWORD i;
				for(i = 0; i < dwLaunchDataSize; i++)
				{
					if(pLaunchData[i] != 0x0)
						dbgPrintFake("i:%x %02x\n", i, pLaunchData[i]);
				}
				dwStatus = XSetLaunchData(pLaunchData, dwLaunchDataSize);
				if(dwStatus != ERROR_SUCCESS)
					dbgPrintFake("set launchdata fail 0x%x!\n", dwStatus);
			}
			else
				dbgPrintFake("get launchdata failed!\n");
			ExFreePool(pLaunchData);
		}
	}
}

BOOL getLaunchData(void)
{
	DWORD dwLaunchDataSize = 0;
	DWORD dwStatus = XGetLaunchDataSize(&dwLaunchDataSize);
	BOOL ret = TRUE, sysset = FALSE;
//	dbgPrintFake("getLaunchData ret %x size %x\n", dwStatus, dwLaunchDataSize);
	if(dwStatus == ERROR_SUCCESS)
	{
		if(dwLaunchDataSize != 0)
		{
			BYTE* pLaunchData = (BYTE*)ExAllocatePoolTypeWithTag(((dwLaunchDataSize+0xFFFF)&~0xFFFF), 'DLND', PoolTypeSystem);// = new(std::nothrow) BYTE[dwLaunchDataSize];
			if(pLaunchData != NULL)
			{
				dwStatus = XGetLaunchData(pLaunchData, dwLaunchDataSize);
				if(dwStatus == ERROR_SUCCESS)
				{
					BYTE cmd = pLaunchData[7]&0xFF;
					/* system settings
					ld: 00000000 00000000 00000000 00000000
					ldata sz: 0x3fc
					i:7 2f
					*/
					//DWORD i;
					//dbgPrintFake("ldata sz: 0x%x\n", dwLaunchDataSize);
					//for(i = 0; i < dwLaunchDataSize; i++)
					//{
					//	if(pLaunchData[i] != 0x0)
					//		dbgPrintFake("i:%x %02x\n", i, pLaunchData[i]);
					//}
					//when dash loads, it sets byte 0x7 of launch data for the specific mode/screen to return to
					//byte 0x4 of launch data is set to 0x10 when returning from dvd to dash (and from nxemini to dash)
					if(cmd != 0x0)
					{
						//dbgPrintFake("ldata command %x\n", cmd);
						if(!getOpt(OPT_NOSYSEXIT))
						{
							ret = FALSE; // causes it to go to dash settings options
							if(cmd == XDASHLAUNCHDATA_COMMAND_SYSTEM_SETTINGS)
							{
								if(launch[CONFIGFILE].flags != INVALID_ITEM)
								{
									sysset = TRUE;
								}
							}
						}
					}
					//else if(pLaunchData[4] == 0x10)  //  livepack.xex and dashnui.xex aren't running when a dvd is playing
					//{
						// dvd was played from NXE, so exit to NXE if user wants that
					if(g_DvdLastLaunch)
					{
						if((getOpt(OPT_DVDEXIT))&&(!getOpt(OPT_NOSYSEXIT)))
						{
							ret = FALSE;
						}
						g_DvdLastLaunch = FALSE;
					}
					//}
					//if(!g_LaunchDashNoExcept) // only set launchdata when going to dash
					// only set launchdata when option is set to true OR going to dash.xex
					if((getOpt(OPT_PASS_LAUNCHD))||(!ret))
					{
						dwStatus = XSetLaunchData(pLaunchData, dwLaunchDataSize);
					}
				}
				ExFreePool(pLaunchData);
			}
		}
	}
	if(XamGetCurrentTitleId() != INSTALLER_TID)
		g_DashSystemSettings = sysset;
	else
		g_DashSystemSettings = FALSE;
	doLightSync(&g_DashSystemSettings);

	return ret;
}

BOOL checkLaunchData(const char * szLaunchPath, const char * szMountPath, const char * szCmdLine, DWORD flags)
{
	g_LaunchDashNoExcept = TRUE;
	if(ldat.lhelpOpts&LHELPOPT_FIRSTBUT)
	{
		ldat.lhelpOpts=ldat.lhelpOpts&~LHELPOPT_FIRSTBUT;
		g_LaunchDashNoExcept = FALSE;
		return FALSE;
	}
//	dbgPrintFake("lpath: %s\nmpath: %s\ncmd: %s\nflag: 0x%08x\n\n", (szLaunchPath != NULL)?szLaunchPath:"NULL", (szMountPath != NULL)?szMountPath:"NULL", (szCmdLine != NULL)?szCmdLine:"NULL", flags);
	// when straight dash loads, all three args are NULL
	// when a natal or other games load, flags is 0x4 szLaunchPath is a pointer, szMountPath if a con is used, szCmdLine 0x0
	// launching a normal game or dvd video, flags set to 0x12, other 0x0
	// eject game, szLaunchPath set and flags 0x2000, other 0x0
	// eject dvd vid all args 0x0
	// when exiting arcade to dashboard, flags is set to 0x104, other 0x0
// 	dbgPrintFake("ld: %08x %08x %08x %08x\n", szLaunchPath, szMountPath, szCmdLine, flags);
// 	showLaunchData();
	//if(szLaunchPath != NULL)
	//	dbgPrintFake("szLaunchPath: %s %02x %02x %02x\n", szLaunchPath, szLaunchPath[0], szLaunchPath[1], szLaunchPath[2]);
	// system settings case - does not set launchdata when done internally in dash
	//ld: 00000000 00000000 00000000 00000000
	//ldata sz: 0x3fc
	//i:7 2f

	// media center case
	//ld: fdd53000 00699000 92031004 00000001
	//szLaunchPath: XEX2 58 45 58
	if((flags == 1)&&(szCmdLine != NULL))
	{
		g_LaunchDashNoExcept = FALSE;
	}
	// check for kinect game launches which call on dash.xex
	else if((flags == 0x4)&&(szLaunchPath != NULL))
	{
		if(szLaunchPath[0] != 0) // when homebrew exits it went to NXE, szLaunchPath[0]=0x0
		{
			g_LaunchDashNoExcept = FALSE;
		}
	}
	else if(szMountPath != NULL)
	{
		if(strnicmp(szMountPath, "XSYSLAUNCH", strlen("XSYSLAUNCH")) == 0)
			g_LaunchDashNoExcept = FALSE;
// 		DbgPrint("szMountPath: %s\n", szMountPath);
	}
	else if((szLaunchPath == NULL)&&(szCmdLine == NULL)) // &&(szMountPath == NULL)
	{
		// when dvd player loads a dvd (game or movie), flags is 0x12 and 3 args are NULL
		if((flags&0x2) != 0) // ((flags == 0x12)||(flags == 0x2))
		{
// 			dbgPrintFake("dvd load detected\n");
			g_LaunchDashNoExcept = FALSE;
			g_DvdLastLaunch = TRUE;
		}
		else
		{
			// arcade exit
			if((flags == 0x104)&&(getOpt(OPT_XBLAEXIT)))
			{
				g_LaunchDashNoExcept = FALSE;
			}
			else
			{
				g_LaunchDashNoExcept = getLaunchData();
// 				dbgPrintFake("launch no execpt: %d\n", g_LaunchDashNoExcept);
			}
		}
	}
	return g_LaunchDashNoExcept;
}

static void PeerSlopPluginTrace(const char* path,DWORD status,BOOL starting)
{
    PeerBootTrace(starting?"plugin-or-stage-BEGIN":"plugin-or-stage-RETURN",path,status);
}

void PeerSlopEditorTrace(const char* step,DWORD status){PeerSlopPluginTrace(step,status,FALSE);}
static void PeerSlopLiveTrace(const char*,DWORD);
static BOOL PeerSlopCaptureActive(void);
void loadPlugins(void)
{
	DWORD i;
    PeerBootTrace("plugins-enter",NULL,g_SkipPlugins);
	for(i = 0; i < NUM_PLUGINS_SUPPORTED; i++)
	{
		DWORD keyItem = PLUGIN1+i;
        PeerBootTrace("plugin-slot-flags",launch[keyItem].launchpath,launch[keyItem].flags);
        PeerBootTrace("plugin-slot-device",NULL,launch[keyItem].dev);
		if(launch[keyItem].flags == ITEM_FOUND)
		{
			if(PeerBootMountTrace(launch[keyItem].dev, "ppplug:"))
			{
				DWORD sta;
				char tempName[MAX_PATH] = "ppplug:";
				strcat_s(tempName, MAX_PATH, launch[keyItem].launchpath);
				if(PeerBootFileExists(tempName))
				{
					dlaunchPluginPath.devicePath = drives[(launch[keyItem].dev)].mountPath;
					dlaunchPluginPath.iniPath = launch[keyItem].launchpath;
					dlaunchPluginPath.magic = PLUGIN_LOAD_PATH_MAGIC;
					PeerSlopPluginTrace(tempName, 0, TRUE);
					sta = XexLoadImage(tempName, 8, 0, NULL);
                    PeerSlopLiveTrace(launch[keyItem].launchpath,sta);
                    /* No debugger attachment delay in this build. */
					PeerSlopPluginTrace(tempName, sta, FALSE);
					dlaunchPluginPath.magic = 0;
					dlaunchPluginPath.devicePath = NULL;
					dlaunchPluginPath.iniPath = NULL;
					if(sta == 0)
					{
						launch[keyItem].flags = PLUGIN_LOADED;
					}
// 					else
// 						dbgPrintFake("loading '%s%s' returned %08x\n", drives[launch[keyItem].dev].iniName, launch[keyItem].launchpath, sta);
				}
				//else
				//	dbgPrintFake("plugin file not exist: %s\n", tempName);
			}
			//else
			//	dbgPrintFake("plugin drive mount failed!\n");
		}
	}
}

/* Boot plugins run only after a same-value kernel store succeeds in the
 * system worker. Sleep below is a polling interval, not a startup delay. */
BOOL PeerSlopSkipBootPlugins(void);
static DWORD PeerSlopProbeKernelWrite(void)
{
    volatile DWORD* target = (volatile DWORD*)ldat.DebugStepPatch;
    DWORD original;
    if (XboxKrnlVersion->Build != 17559 || (DWORD)target != 0x800727DC)
        return 0xC000000D;
    __try {
        original = *target;
        *target = original;
        if (*target != original) return 0xC0000001;
    }
    __except(EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
    return 0;
}


// The disk file is PeerSlopRuntime.xex. Keep the established module lookup
// name used by DashLaunch helpers and third-party plugins.
static PLDR_DATA_TABLE_ENTRY PeerSlopRuntimeModule = NULL;
static WCHAR PeerSlopLegacyName[] = L"launch.xex";
static BOOL PeerSlopPreserveRuntimeIdentity(void)
{
    if (!PeerSlopRuntimeModule) return FALSE;
    __try {
        PeerSlopRuntimeModule->BaseDllName.Buffer = PeerSlopLegacyName;
        PeerSlopRuntimeModule->BaseDllName.Length = sizeof(PeerSlopLegacyName)-sizeof(WCHAR);
        PeerSlopRuntimeModule->BaseDllName.MaximumLength = sizeof(PeerSlopLegacyName);
        return TRUE;
    }
    __except(EXCEPTION_EXECUTE_HANDLER) { return FALSE; }
}

/* 17559 experiment: invalidate cached translations after rbtr protection-off.
 * MmSetAddressProtect rejects this 0x800... alias, so do not use it here. */
static DWORD PeerSlopPrepareKernelWrites(void)
{
    typedef void (*FLUSH_ENTIRE_TB)(void);
    FLUSH_ENTIRE_TB flush=(FLUSH_ENTIRE_TB)resolveFunct(MODULE_KERNEL,99);
    DWORD status=PeerSlopProbeKernelWrite(),hvStatus=0;
    PeerSlopLiveTrace("kernel-write-before-refresh",status);
    if(status==0xc000000d || (DWORD)flush!=0x80073940)return 0xc000000d;
    // A writable probe page does not establish that every kernel code page
    // has a current writable translation on every processor. ReLive's worker
    // faults repeatedly on a different page after the live introduction.
    // Reuse the runtime's existing protection-off operation, followed by its
    // verified global translation flush, even when the probe already succeeds.
    __try {
        hvStatus=HvxSetState(SYSCALL_KEY,SET_PROT_OFF,0,0,0);
        PeerSlopLiveTrace("kernel-write-protection-refresh",hvStatus);
        if(hvStatus!=1)return 0xc0000001;
        flush();
        status=PeerSlopProbeKernelWrite();
        PeerSlopLiveTrace("kernel-write-after-global-flush",status);
    }
    __except(EXCEPTION_EXECUTE_HANDLER){status=GetExceptionCode();}
    return status;
}

static void PeerSlopStartBootPlugins(void)
{
    DWORD status;
    if(InterlockedCompareExchange(&PeerSlopBootPluginsAttempted,1,0)){
        PeerBootTrace("plugins-already-attempted",NULL,0);return;
    }
    status=PeerSlopPrepareKernelWrites();
    if (status == 0) {
        PeerSlopPreserveRuntimeIdentity();
        if (!PeerSlopSkipBootPlugins()) {
            PeerSlopPluginTrace("EARLY-synchronous-plugins", 0, FALSE);
            loadPlugins();
            PeerSlopPluginTrace("EARLY-synchronous-plugins-returned", 0, FALSE);
        }
        return;
    }
    /* Do not turn a failed early test into a delayed dashboard takeover. */
    PeerSlopPluginTrace("EARLY-write-blocked-plugins-skipped", status, FALSE);
}

void doPatches(void)
{
	u32 * addr;
	u32 len;
	DWORD i=1, j;
	BOOL doPatches = TRUE;

	if(g_patches != NULL)
	{
		while(doPatches)
		{
			if((g_patches[i] == 0x0)||(g_patches[i] == 0xFFFFFFFF)) // invalid address, end of file marker
			{
				doPatches = FALSE;
			}
			else
			{
				addr = (u32*)(g_patches[i]);
				if(MmIsAddressValid(addr))
				{
					i++;
					len = g_patches[i];
					i++;
					for(j = 0; j < len; j++)
					{
						addr[j] = g_patches[i];
						i++;
					}
					doSync(addr);
				}
				else // abort on invalid address
				{
					doPatches = FALSE;
				}
			}
		}
		ExFreePool(g_patches);
	}
}

BOOL loadPatches(char* path)
{
	HANDLE file;
	if(!(fileExists(path)))
		return FALSE;
	file = CreateFile(path,GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(file != INVALID_HANDLE_VALUE)
	{
		g_patches = (PDWORD)ExAllocatePoolTypeWithTag(((MAX_PATCH_SZ+0xFFFF)&~0xFFFF), 'DLNP', PoolTypeSystem);
		if(g_patches != NULL)
		{
			DWORD bRead = 0;
			ZeroMemory(g_patches, MAX_PATCH_SZ*4);
			ReadFile(file, g_patches, 0x1000*4, &bRead, NULL);
			CloseHandle(file);

			if(bRead > 12)
			{
				if(((bRead %4) == 0))
				{
					if(g_patches[0] == ldat.targetKernel)
					{
						//DbgPrint("Patches loaded, version 0x%08x == 0x%08x(%d)\n", g_patches[0], ldat.targetKernel, ldat.targetKernel);
						return TRUE;
					}
					//else
					//	DbgPrint("Patches not loaded, version 0x%08x != 0x%08x(%d)\n", g_patches[0], ldat.targetKernel, ldat.targetKernel);
				}
			}

			//if(bRead < 12) // not enough data for a patch
			//	ExFreePool(g_patches);
			//else if((bRead %4) != 0) // unaligned, not valid patch file
			//	ExFreePool(g_patches);
			ExFreePool(g_patches);
			g_patches = NULL;
		}
	}
	return FALSE;
}

DWORD checkXexCon(char* fileName)
{
	DWORD typeBuf, bRead;
	HANDLE hFile = CreateFile(fileName, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
	if(hFile != INVALID_HANDLE_VALUE)
	{
		ReadFile(hFile, &typeBuf, 0x4, &bRead, NULL);
		CloseHandle(hFile);
		if(typeBuf == 'XEX2')
			return XEX_PATH;
		else if(typeBuf == 'LIVE')
			return CON_PATH;
	}
	return INVALID_ITEM;
}

void setupPkeyPath(const char* inistr, pkeydata pkey, DWORD type)
{
	//typedef struct _keydata {
	//	char launchpath[MAX_PATH];
	//	DWORD flags;
	//	DWORD dev;
	//} keydata, *pkeydata;
	pkey->flags = INVALID_ITEM;
	pkey->rootDev = INVALID_ITEM;
	if((inistr != NULL)&&(inistr[0] != 0))
	{
		//if(stricmp(inistr, "noplugins") == 0)
		//{
		//	pkey->dev = INVALID_ITEM;
		//	strcpy(pkey->launchpath, inistr);
		//	dbgPrintFake("setting skipplugins\n");
		//	g_SkipPlugins = TRUE;
		//}
		//else
		//{
			DWORD j;
			DWORD devNum = INVALID_ITEM;
			DWORD testNum = 0;
			// figure out which mount point was used
			for(j = 0; j < MOUNT_MAX_ITEMS;)
			{
				int namelen = strlen(drives[j].iniName);
				if(strnicmp(inistr, drives[j].iniName, namelen) == 0)
				{
					devNum = j;
					testNum = drives[j].nextCat;
					pkey->rootDev = j;
					strcpy_s(pkey->launchpath, MAX_PATH, (inistr+namelen));
					j = MOUNT_MAX_ITEMS;
				}
				else
					j+=drives[j].nextCat;
			}
			// check if the file exists
			if(devNum != INVALID_ITEM)
			{
				char tempName[MAX_PATH];
				strcpy(tempName, MOUNT_NAME);
				strcat_s(tempName, MAX_PATH, pkey->launchpath);
				for(j = 0; j < testNum; j++)
				{
					PeerBootMountTrace(devNum, MOUNT_NAME);
					if(PeerBootDriveExists(MOUNT_DRIVE))
					{
						pkey->dev = devNum;
						if(PeerBootFileExists(tempName))
						{
							if(type == DL_OPT_TYPE_PATHQLB)
								pkey->flags = checkXexCon(tempName);
							else
								pkey->flags = ITEM_FOUND;
							j = testNum;
						}
						else
						{
							if(type != DL_OPT_TYPE_PATH) // PATH type items need not exist for them to be valid
								pkey->dev = INVALID_ITEM;
						}
					}
					devNum++;
				}
			}
		//}
	}
}

void seekIniPatch(PBOOL config, PBOOL patch)
{
	char tmp[MAX_PATH];
	DWORD i;
	BOOL patchLoaded = *patch;
	BOOL configLoaded = *config;
	for(i=0; i < MOUNT_MAX_INI; i++)
	{
		if((!patchLoaded)||(!configLoaded))
		{
			PeerBootTrace("ini-mount-attempt",drives[i].mountPath,i);
			if(PeerBootMountTrace(i, MOUNT_NAME))
			{
				if(!patchLoaded)
				{
					strcpy_s(tmp, MAX_PATH, MOUNT_NAME);
					strcat_s(tmp, MAX_PATH, PATCH_NAME);
					patchLoaded = PeerBootLoadPatches(tmp);
				}
				if(!configLoaded)
				{
					strcpy_s(tmp, MAX_PATH, MOUNT_NAME);
					strcat_s(tmp, MAX_PATH, INI_NAME);
					configLoaded = iniStart(tmp);
                    PeerBootTrace("ini-search-result",drives[i].mountPath,configLoaded);
					if(configLoaded)
					{
						ldat.iniPathSel = i;
					}
				}
			}
		}
	}
	*patch = patchLoaded;
	*config = configLoaded;
    PeerBootTrace("ini-search-finished",NULL,configLoaded);
}

BOOL seekIniOnPath(PCHAR path)
{
	char tmp[MAX_PATH];
	if(PeerBootRawMount(MOUNT_NAME, path, FALSE) == S_OK)
	{
		strcpy_s(tmp, MAX_PATH, MOUNT_NAME);
		strcat_s(tmp, MAX_PATH, INI_NAME);
		return iniStart(tmp);
	}
	return FALSE;
}

static void PeerSlopRuntimeRunTasksOriginal(PCHAR path)
{
	BOOL configLoaded = FALSE;
	BOOL patchLoaded = TRUE; // dummy so it doesn't look for it
    PeerBootTrace("ini-runtime-reload",path,g_FirstRun);
	ldat.iniPathSel = INVALID_ITEM;
	PeerBootTrace("first-run-cleared",NULL,ldat.iniPathSel);
	g_FirstRun = FALSE;
    PeerBootFlush();

	// look for patches and ini on usb/hdd/flash in that order
	if(path != NULL)
	{
		if(seekIniOnPath(path))
		{
			int i;
			configLoaded = TRUE;
			ldat.iniPathSel = FORCED_ITEM;
			for(i = 0; i < MOUNT_MAX_ITEMS; i++)
			{
				if(strcmp(drives[i].mountPath, path) == 0)
				{
					ldat.iniPathSel = i;
					i = MOUNT_MAX_ITEMS;
				}
			}
		}
	}
	if(!configLoaded)
		seekIniPatch(&configLoaded, &patchLoaded);
	// parse and unload config ini if it was found
	if(configLoaded)
	{
		initOpts(); // reset all the options
		PeerBootTrace("ini-options-before",NULL,ldat.iniPathSel);
		setOptsFromIni();
		PeerBootTrace("ini-options-after",NULL,ldat.iniPathSel);
		iniEnd(); // deallocate everything ini parser used
	}
}

void runtimeRunTasks(PCHAR path)
{
    if(InterlockedCompareExchange(&PeerSlopStartupParserBusy,1,0)){
        PeerBootTrace("manual-config-parser-busy",path,0);return;
    }
    if(PeerSlopStartupOwner==1){
        InterlockedExchange(&PeerSlopStartupParserBusy,0);
        PeerBootTrace("manual-config-startup-busy",path,0);return;
    }
    PeerSlopRuntimeRunTasksOriginal(path);
    InterlockedExchange(&PeerSlopStartupOwner,2);
    InterlockedExchange(&PeerSlopStartupParserBusy,0);
}

void getPowerOnCause(void)
{
	BYTE smcresp[0x10];
	ZeroMemory(smcresp, 0x10);
	HalGetPowerUpCause(smcresp);
	g_PowerOnReason = smcresp[1]; 
}

void firstRunAutoSignin(void)
{
	DWORD flag;
	WORD fsz;
	NTSTATUS ret;
	ret = ExGetXConfigSetting(XCONFIG_USER_CATEGORY, XCONFIG_USER_RETAIL_FLAGS, &flag, 4, &fsz);
	if(ret >= 0)
	{
		if(flag&0x40)
		{
			XUID usr;
// 			dbgPrintFake("0x40 flag set\n");
			ret = ExGetXConfigSetting(XCONFIG_USER_CATEGORY, XCONFIG_USER_DEFAULT_PROFILE, &usr, 8, &fsz);
			if(ret >= 0)
			{
				ldat.lhelpOpts = ldat.lhelpOpts|LHELPOPT_SIGNIN;
			}
		}
// 		else
// 			dbgPrintFake("0x40 flag not set\n");
	}
// 	else
// 		dbgPrintFake("attempt to get user flags failed, ret %08x\n", ret);
}

//static DWORD patchSocketStartKey[] = {0x897E0001, 0x716B00F6, 0x997E0001};
//static DWORD patchSocketStartData[] = {ASM_NOP, ASM_NOP, ASM_NOP};
BOOL PeerSlopSkipBootPlugins(void)
{
    DWORD i;
    for (i = 0; i < 3; ++i) {
        if (mountToPath(i, "ppsafe:")) {
            BOOL skip = fileExists("ppsafe:\\noplugins");
            deleteLink("ppsafe:", FALSE);
            if (skip) return TRUE;
        }
    }
    return (getButtons(15, FALSE, 0) & XINPUT_GAMEPAD_RIGHT_SHOULDER) != 0;
}

// Physical console buttons, captured by the persistent SMC boot path.
// The expansion's StartupSmcFlag is checked against its frozen symbol layout
// by boot_shortcuts.py. Do not substitute a controller button for this latch.
#ifndef PEERSLOP_SMC_SYNC_LATCH
#define PEERSLOP_SMC_SYNC_LATCH 0x80202D40
#endif
#ifndef PEERSLOP_BOOT_SNAPSHOT
#define PEERSLOP_BOOT_SNAPSHOT 0x801F1988
#endif
#define PEERSLOP_RECOVERY_NATIVE "\\Device\\Harddisk0\\Partition1\\PeerSlop\\Recovery\\default.xex"
#define PEERSLOP_XELL_NATIVE "\\Device\\Harddisk0\\Partition1\\Xell\\BootXell.xex"
BOOL PeerSlopRecoveryActive(void)
{
    return *(volatile BYTE*)PEERSLOP_SMC_SYNC_LATCH!=0;
}
#ifndef PEERSLOP_RECOVERY_WAIT_USB
#define PEERSLOP_RECOVERY_WAIT_USB() KeWaitForSingleObject(UsbdBootEnumerationDoneEvent,UserRequest,PROC_USER,0,NULL)
#endif

// A recovery executable without its data archive cannot repair an installation.
// Inspect only file headers here; the installer validates the complete archive.
static BOOL PeerSlopRecoveryFile(const char* path, BOOL archive)
{
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    BYTE header[28]={0};DWORD read=0;
    BOOL ok;
    if(file==INVALID_HANDLE_VALUE)return FALSE;
    ok=ReadFile(file,header,sizeof(header),&read,NULL) && read>=4;
    CloseHandle(file);
    if(!ok)return FALSE;
    if(archive) {
        // Installer archives carry SHA-1 (20 bytes) and version (4 bytes).
        if(header[0]=='P' && header[1]=='K' && header[2]==3 && header[3]==4)return TRUE;
        return read==28 && header[24]=='P' && header[25]=='K' && header[26]==3 && header[27]==4;
    }
    return header[0]=='X' && header[1]=='E' && header[2]=='X' && header[3]=='2';
}

static char* PeerSlopRetailFallback()
{
    // Same one-boot retail request used by the installer. Merely returning the
    // stock dashboard would leave the patched kernel and runtime active.
    BYTE message[16]={0};
    message[0]=0x82;message[1]=4;message[2]=0x31;message[4]=4;
    HalSendSMCMessage(message,NULL);
    // If firmware unexpectedly returns, do not resume title/plugin loading.
    for(;;)Sleep(1000);
}

static char* PeerSlopFindRecovery()
{
    const char* devices[]={"\\Device\\Mass0","\\Device\\Mass1","\\Device\\Mass2",
        "\\Device\\Harddisk0\\Partition1"};
    const char* directories[]={"BadUpdatePayload\\","","PeerSlop\\Recovery\\"};
    static char native[MAX_PATH];
    DWORD drive,candidate;
    PeerSlopPluginTrace("BOOT-recovery-usb-wait",0,FALSE);
    PEERSLOP_RECOVERY_WAIT_USB();
    PeerSlopPluginTrace("BOOT-recovery-usb-ready",0,FALSE);
    for(drive=0;drive<4;++drive) {
        if(FAILED(MountPath("pprecover:",devices[drive],FALSE)))continue;
        for(candidate=0;candidate<3;++candidate) {
            char executable[MAX_PATH],archive[MAX_PATH];
            // HDD recovery is deliberately restricted to its managed folder.
            if(drive==3 && candidate!=2)continue;
            _snprintf(executable,sizeof(executable),"pprecover:\\%sdefault.xex",directories[candidate]);
            _snprintf(archive,sizeof(archive),"pprecover:\\%sSoftmodData.zip",directories[candidate]);
            if(PeerSlopRecoveryFile(executable,FALSE) && PeerSlopRecoveryFile(archive,TRUE)) {
                PeerSlopPluginTrace("BOOT-recovery-found-drive",drive,FALSE);
                _snprintf(native,sizeof(native),"%s\\%sdefault.xex",devices[drive],directories[candidate]);
                native[sizeof(native)-1]=0;
                deleteLink("pprecover:",FALSE);
                return native;
            }
        }
        deleteLink("pprecover:",FALSE);
    }
    return NULL;
}

static char* PeerSlopBootShortcut(const char* dashboard)
{
    BYTE request[16] = {1};
    BYTE response[16] = {0};
    DWORD cause = g_PowerOnReason;
    BOOL sync = *(volatile BYTE*)PEERSLOP_SMC_SYNC_LATCH != 0;
    BOOL earlyValid = FALSE;
    volatile DWORD* snapshot = (volatile DWORD*)PEERSLOP_BOOT_SNAPSHOT;
    if (snapshot[0] == 0x50534254) {
        volatile BYTE* early = (volatile BYTE*)(snapshot+2);
        PeerSlopPluginTrace("BOOT-early-xell-state", snapshot[1], FALSE);
        PeerSlopPluginTrace("BOOT-early-xell-stage", snapshot[7], FALSE);
        PeerSlopPluginTrace("BOOT-early-xell-status", snapshot[6], FALSE);
        if (early[0] == 1) {
            earlyValid = TRUE;
            if (early[1]) cause = early[1];
            if (early[6]) sync = TRUE;
        }
    }
    PeerSlopPluginTrace("BOOT-cached-power", cause, FALSE);
    PeerSlopPluginTrace("BOOT-expansion-sync", sync, FALSE);
    // Ask the physical SMC directly as well: the kernel's cached power-up
    // result is not evidence that it preserved the persistent SMC extensions.
    HalSendSMCMessage(request, response);
    PeerSlopPluginTrace("BOOT-smc-reply", ((DWORD)response[0]<<24) |
        ((DWORD)response[1]<<16) | ((DWORD)response[5]<<8) | response[6], FALSE);
    if (response[0] == 1) {
        if (response[1] && !earlyValid) cause = response[1];
        if (response[6]) sync = TRUE;
    }
    if (sync) {
        char* recovery;
        g_FirstRun = FALSE;
        g_SkipPlugins = TRUE;
        if(cause != SMC_PWR_REAS_12_EJECT) {
            PeerSlopPluginTrace("BOOT-sync-retail-selected",0,FALSE);
            return PeerSlopRetailFallback();
        }
        PeerSlopPluginTrace("BOOT-recovery-selected", 0, FALSE);
        // Recovery must not depend on a valid launch.ini or a working plugin.
        recovery=PeerSlopFindRecovery();
        if(recovery)return recovery;
        PeerSlopPluginTrace("BOOT-recovery-missing", 0, FALSE);
        return PeerSlopRetailFallback();
    }
    MountPath("pponce:", "\\Device\\Harddisk0\\Partition1", FALSE);
    if (fileExists("pponce:\\PeerSlop\\skip-config.once")) {
        DWORD error=0;
        if (!DeleteFileA("pponce:\\PeerSlop\\skip-config.once")) error=GetLastError();
        deleteLink("pponce:", FALSE);
        PeerSlopPluginTrace("BOOT-one-boot-configuration-bypass", error, FALSE);
        g_FirstRun=FALSE;
        g_SkipPlugins=TRUE;
        return (char*)dashboard;
    }
    deleteLink("pponce:", FALSE);
    if (cause == SMC_PWR_REAS_12_EJECT) {
        // XeLL was attempted in the original pre-animation kernel context.
        // Never nest a second DLL entry invocation inside XAM's title loader.
        PeerSlopPluginTrace("BOOT-early-xell-fallback", 0, FALSE);
        g_SkipPlugins = TRUE;
        // XeLL normally never returns; failure falls back without plugins.
        g_FirstRun = FALSE;
        return (char*)dashboard;
    }
    return NULL;
}

#define PEERSLOP_INSTALL_NAND_PROTECTION
// Retained Peer Slop flash-filesystem filters. Pointer guards prevent replacing
// another component's dispatch hooks. Recovery intentionally skips installation.
static const DWORD PeerSlopNandSites[4]={0x80042a5c,0x80042a80,0x80042a68,0x80042a70};
static const DWORD PeerSlopNandOriginal[4]={0x80092458,0x80094828,0x80093990,0x80093ed8};
static const DWORD PeerSlopNandHandlers[4]={0x801f3758,0x801f3828,0x801f3880,0x801f38b8};
#ifndef PEERSLOP_NAND_READ_SITE
#define PEERSLOP_NAND_READ_SITE(address) (*(volatile DWORD*)(address))
#endif
static BOOL PeerSlopNandInstalled()
{
    DWORD i;
    if(XboxKrnlVersion->Build!=17559)return FALSE;
    for(i=0;i<4;++i)if(PEERSLOP_NAND_READ_SITE(PeerSlopNandSites[i])!=PeerSlopNandHandlers[i])return FALSE;
    return TRUE;
}
#ifdef PEERSLOP_INSTALL_NAND_PROTECTION
static BOOL PeerSlopInstallNandProtection()
{
    DWORD i;
    if(PeerSlopNandInstalled())return TRUE;
    if(XboxKrnlVersion->Build!=17559)return FALSE;
    for(i=0;i<4;++i)if(PEERSLOP_NAND_READ_SITE(PeerSlopNandSites[i])!=PeerSlopNandOriginal[i])return FALSE;
    for(i=0;i<4;++i)patchInDword(PeerSlopNandSites[i],PeerSlopNandHandlers[i]);
    return PeerSlopNandInstalled();
}
#endif

// The DashLaunch bootstrap retires StartupLoadConfiguration for the early
// XeLL handoff. Restore the retained API's data/lock prerequisites separately;
// never invoke that retired code slot or acquire an uninitialized lock.
#ifndef PEERSLOP_CONFIG_STORAGE
#define PEERSLOP_CONFIG_STORAGE (*(BYTE* volatile*)0x80202d7c)
#define PEERSLOP_CONFIG_ALLOCATE(size) ExAllocatePool(size)
#define PEERSLOP_CONFIG_INIT_LOCK() ExInitializeReadWriteLock((PERWLOCK)0x80202d44)
#define PEERSLOP_CONFIG_PARSE(data) ((BOOL (*)(const char*,void*,const void*,DWORD))0x801f1700)("\\Device\\Harddisk0\\Partition1\\PeerSlop\\Config.ini",data,(const void*)0x801ff738,6)
#endif
static BOOL PeerSlopInitializeConfig(void)
{
    BYTE* data;
    BOOL parsed;
    if(XboxKrnlVersion->Build!=17559)return FALSE;
    if(PEERSLOP_CONFIG_STORAGE)return TRUE;
    data=(BYTE*)PEERSLOP_CONFIG_ALLOCATE(0x170);
    if(!data)return FALSE;
    memset(data,0,0x170);data[297]=1;
    PEERSLOP_CONFIG_INIT_LOCK();
    PeerSlopPluginTrace("SETTINGS-config-parse-begin",0,FALSE);
    parsed=PEERSLOP_CONFIG_PARSE(data);
    PeerSlopPluginTrace("SETTINGS-config-parse-end",parsed,FALSE);
    if(!parsed){memset(data,0,0x170);data[297]=1;}
    // Publish only after the lock and entire configuration are ready. This
    // pool allocation belongs to the kernel API for the remainder of the boot.
    PEERSLOP_CONFIG_STORAGE=data;
    return TRUE;
}


// Parse only PeerSlop keys from the same device selected by DashLaunch.
// Missing keys preserve the legacy configuration for migration.
static void PeerSlopLoadActiveIni(void) {
    struct PeerField {const char* section;DWORD hash;const char* name;WORD size,type;DWORD offset;};
    static const struct PeerField fields[]={
        {"PeerSlop",0x74090f50,"BootAnimationType",0,1,0},
        {"PeerSlop",0x529534db,"BootAnimationThemeName",37,0,4},
        {"PeerSlop",0x6682f927,"CheckForUpdatesOnStartup",0,2,41},
        {"PeerSlop",0,"NandWriteProtection",0,2,42},
        {"PeerSlop",0,"VideoBootEnabled",0,2,43}};
    BYTE values[44];DWORD size;char path[MAX_PATH];BOOL parsed;
    if(!*(BYTE* volatile*)0x80202d7c||ldat.iniPathSel>=MOUNT_MAX_INI)return;
    memset(values,0,sizeof(values));values[41]=1;values[42]=1;
    MountPath("pscfg:","\\Device\\Harddisk0\\Partition1",FALSE);
    values[43]=PEERSLOP_VIDEO_BOOT_ENABLED&&fileExists("pscfg:\\PeerSlop\\VideoBoot.enabled")?1:0;
    deleteLink("pscfg:",FALSE);
    size=4;((DWORD (*)(DWORD,void*,DWORD*))0x801f1178)(0x74090f50,values,&size);
    size=37;((DWORD (*)(DWORD,void*,DWORD*))0x801f1178)(0x529534db,values+4,&size);
    size=1;((DWORD (*)(DWORD,void*,DWORD*))0x801f1178)(0x6682f927,values+41,&size);
    strcpy_s(path,MAX_PATH,drives[ldat.iniPathSel].mountPath);strcat_s(path,MAX_PATH,"\\launch.ini");
    parsed=((BOOL (*)(const char*,void*,const void*,DWORD))0x801f1700)(path,values,fields,5);
    if(!parsed)return;
    if(*(DWORD*)values!=0&&*(DWORD*)values!=1&&*(DWORD*)values!=2&&*(DWORD*)values!=4&&*(DWORD*)values!=5)return;
    values[40]=0;
    if(strpbrk((char*)values+4,"/\\:"))return;
    ((DWORD (*)(DWORD,const void*,DWORD))0x801f1328)(0x74090f50,values,4);
    ((DWORD (*)(DWORD,const void*,DWORD))0x801f1328)(0x529534db,values+4,37);
    ((DWORD (*)(DWORD,const void*,DWORD))0x801f1328)(0x6682f927,values+41,1);
    if(PeerSlopNandInstalled())((void (*)(BOOL))0x801f14b8)(!values[42]);
    if(SUCCEEDED(MountPath("pscfg:","\\Device\\Harddisk0\\Partition1",FALSE))){
        if(PEERSLOP_VIDEO_BOOT_ENABLED&&values[43]){HANDLE marker=CreateFile("pscfg:\\PeerSlop\\VideoBoot.enabled",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
            if(marker!=INVALID_HANDLE_VALUE)CloseHandle(marker);}
        else DeleteFile("pscfg:\\PeerSlop\\VideoBoot.enabled");
        deleteLink("pscfg:",FALSE);
    }
}

static BOOL PeerSlopReleaseCheckerLoaded=FALSE;
static BOOL PeerSlopSettingsReady=FALSE;
static DWORD WINAPI PeerSlopReleaseWorker(LPVOID unused)
{
    HANDLE module=NULL;
    DWORD status;
    typedef DWORD (WINAPI *CHECK_RELEASE)(void*);
    CHECK_RELEASE check=NULL;
    // The first-title loader must be allowed to return. Image loading takes
    // its normal loader lock on this independent system thread.
    while(g_FirstRun)Sleep(10);
    while(PeerSlopStartupOwner!=2){if(g_SkipPlugins)return 0;Sleep(100);}
    PeerSlopPluginTrace("SETTINGS-update-load-begin",0,FALSE);
    status=XexLoadImage("\\Device\\Harddisk0\\Partition1\\PeerSlop\\PeerSlopUpdate.xex",8,0,&module);
    PeerSlopPluginTrace("SETTINGS-update-load-end",status,FALSE);
    if((LONG)status<0||!module)return status;
    status=XexGetProcedureAddress(module,1,(void**)&check);
    if((LONG)status<0||!check)return status;
    PeerSlopPluginTrace("SETTINGS-update-check-begin",0,FALSE);
    status=check(NULL);
    PeerSlopPluginTrace("SETTINGS-update-check-end",status,FALSE);
    return status;
}
static void PeerSlopLoadReleaseChecker(void)
{
    HANDLE thread=NULL;DWORD threadId=0,status;
    if(PeerSlopReleaseCheckerLoaded)return;
    PeerSlopReleaseCheckerLoaded=TRUE;
    status=ExCreateThread(&thread,0x20000,&threadId,(PVOID)XapiThreadStartup,
        PeerSlopReleaseWorker,NULL,EX_CREATE_FLAG_SYSTEM|EX_CREATE_FLAG_SUSPENDED);
    PeerSlopPluginTrace("SETTINGS-update-worker-created",status,FALSE);
    if((LONG)status<0||!thread)return;
    ResumeThread(thread);CloseHandle(thread);
}

static void PeerSlopInitializeBootSettings(void)
{
    PeerSlopPluginTrace("SETTINGS-prepare-begin",0,FALSE);
    PeerSlopSettingsReady=PeerSlopPrepareKernelWrites()==0;
    PeerSlopPluginTrace("SETTINGS-prepare-end",PeerSlopSettingsReady,FALSE);
    if(PeerSlopSettingsReady)PeerSlopSettingsReady=PeerSlopInitializeConfig();
    PeerSlopPluginTrace("SETTINGS-config-ready",PeerSlopSettingsReady,FALSE);
    PeerSlopPluginTrace("SETTINGS-nand-begin",0,FALSE);
    if(PeerSlopSettingsReady)PeerSlopInstallNandProtection();
    if(PeerSlopSettingsReady)PeerSlopLoadActiveIni();
    PeerSlopPluginTrace("SETTINGS-nand-end",0,FALSE);
    /* Update checks run only when the DashLaunch GUI opens. */
}

static char* PeerSlopFirstRunOriginal(const char* xex)
{
	BOOL configLoaded = FALSE;
	BOOL patchLoaded = FALSE;
	DWORD pad = 0;
	const char * cptr = strrchr(xex, '\\');
    char* shortcut;
    PeerBootTrace("first-run-enter",xex,g_FirstRun);
    shortcut = PeerSlopBootShortcut(xex);
    PeerBootTrace("first-run-shortcut",shortcut,shortcut!=NULL);
    if (shortcut) return shortcut;
	g_bootSubvert = 0;
	ldat.iniPathSel = INVALID_ITEM;
	doSync(&ldat.lhelpOpts);
	//dbgPrintFake("startup xex is %s\n", xex);
	strncpy(dashStartup, xex, ((DWORD)(cptr-xex)+1));
	// always first run helper to ensure button catch and login
	ldat.lhelpOpts = ldat.lhelpOpts|LHELPOPT_FIRSTBUT;
	//dbgPrintFake("startup is %s\n", dashStartup);
	if(g_PowerOnReason == SMC_PWR_REAS_24_WINBTN)
		pad = XINPUT_DUMMY_FORCE_DASH;
	// debugging powerup cause
	//dbgPrintFake("powerup cause: %02x\n", g_PowerOnReason);
	//for(i=0; i<0x10; i++)
	//{
	//	DbgPrint("%02x ", smcresp[i]);
	//}
	//DbgPrint("\n");
	
	//if(mountToPath(MOUNT_HDD, MOUNT_NAME)) // XBDMLOAD this shouldn't be here
	//{
	//	DWORD sta;
	//	sta = XexLoadImage("dlaunch:\\xbdm.xex", 8, 0, NULL);
	//	dbgPrintFake("attempt to load xbdm.xex from hdd ret 0x%08x\n", sta);
	//}
	//else
	//	dbgPrintFake("mount hdd failed!\n");
// 	dbgPrintFake("firstRunTasks\n");
	// wait for usb to come up... UsbdDriverLoadRequiredEvent 753
	PeerBootTrace("usb-enumeration-wait",NULL,0);
	KeWaitForSingleObject(UsbdBootEnumerationDoneEvent, UserRequest, PROC_USER, 0, NULL);
	PeerBootTrace("usb-enumeration-return",NULL,0);
	Sleep(1000);
	// look for patches and ini on usb/hdd/flash in that order
	seekIniPatch(&configLoaded, &patchLoaded);
    PeerSlopStartupConfigLoaded=configLoaded;

	// check to see if there was patchdata and execute patches if there were
	if(patchLoaded)
		doPatches();

	// parse and unload config ini if it was found
	if(configLoaded == TRUE)
	{
		DWORD remNxe = 0;
		PeerBootTrace("ini-options-before",NULL,ldat.iniPathSel);
		setOptsFromIni();
		PeerBootTrace("ini-options-after",NULL,ldat.iniPathSel);
		dlaunchGetOptValByName("remotenxe", &remNxe);

		if(remNxe)
		{
			if((g_PowerOnReason == SMC_PWR_REAS_20_REMOPWR)||(g_PowerOnReason == SMC_PWR_REAS_22_REMOX))
				pad = XINPUT_DUMMY_FORCE_DASH;
		}

		// last but not least, load the parsed plugins
		if(!g_SkipPlugins && !PeerSlopSkipBootPlugins())
			PeerSlopStartBootPlugins();
		iniEnd(); // deallocate everything ini parser used
	}
    PeerSlopInitializeBootSettings();
	PeerBootTrace("first-run-cleared",NULL,ldat.iniPathSel);
	g_FirstRun = FALSE;
    PeerBootFlush();

	if(pad == 0)
	{
		// console power button pushed
		if((g_PowerOnReason==SMC_PWR_REAS_11_PWRBTN)||(g_PowerOnReason==SMC_PWR_REAS_20_REMOPWR))
		{
			if(launch[CONSPWR].flags != INVALID_ITEM)
				pad = XINPUT_DUMMY_CONSPWR;
		}
		// guide button pushed, controller or remote
		else if((g_PowerOnReason==SMC_PWR_REAS_22_REMOX)||((g_PowerOnReason>=SMC_PWR_REAS_55_WIRELESS)&&(g_PowerOnReason<=SMC_PWR_REAS_5A_WIRED_R1)))
		{
			if(launch[GUIDEPWR].flags != INVALID_ITEM)
				pad = XINPUT_DUMMY_GUIDEPWR;
		}
	}
	//if(pad == XINPUT_DUMMY_FORCE_DASH)
	//	ldat.lhelpOpts |= LHELPOPT_FORCEDASH;
		g_bootSubvert = pad;

    {
    DWORD peerMode=0,peerSize=4,peerStatus;
    PeerSlopPluginTrace("SETTINGS-video-query-begin",0,FALSE);
    peerStatus=PeerSlopSettingsReady?((DWORD (*)(DWORD,void*,DWORD*))0x801f1178)(0x74090f50,&peerMode,&peerSize):0xc0000001;
    PeerSlopPluginTrace("SETTINGS-video-query-end",peerStatus,FALSE);
    MountPath("psvideo:","\\Device\\Harddisk0\\Partition1",FALSE);
    if(PEERSLOP_VIDEO_BOOT_ENABLED && !peerStatus && peerMode==4 && fileExists("psvideo:\\PeerSlop\\VideoBoot.enabled") && fileExists("psvideo:\\PeerSlop\\customboot.wmv") && fileExists("psvideo:\\PeerSlop\\VideoBoot.xex")) {
        strcpy(launch[BOOTANIM].launchpath,"\\PeerSlop\\VideoBoot.xex");
        launch[BOOTANIM].dev=MOUNT_HDD;launch[BOOTANIM].rootDev=INVALID_ITEM;launch[BOOTANIM].flags=XEX_PATH;
    }
    deleteLink("psvideo:",FALSE);
    if(!PEERSLOP_VIDEO_BOOT_ENABLED){
        const char* leaf=strrchr(launch[BOOTANIM].launchpath,'\\');
        leaf=leaf?leaf+1:launch[BOOTANIM].launchpath;
        if(!_stricmp(leaf,"VideoBoot.xex"))launch[BOOTANIM].flags=INVALID_ITEM;
    }
    }
	if(launch[BOOTANIM].flags != INVALID_ITEM)
	{
		pad = XINPUT_DUMMY_FAKEANIM;
		ldat.lhelpOpts |= LHELPOPT_FAKEANIM;
	}
	//dbgPrintFake("CONSPWR %d GUIDEPWR %d BOOTANIM %d g_bootSubvert %08x pad %08x\n", launch[CONSPWR].flags, launch[GUIDEPWR].flags, launch[BOOTANIM].flags, g_bootSubvert, pad);
	// verify auto signin will complete...
	firstRunAutoSignin();
	enumButtons(pad, NULL);
	//if(!patchModuleSearchkeyByName(MODULE_XAM, patchSocketStartKey, 3, 0, patchSocketStartData, 3))
	//	dbgPrintFake("warning could not patch socket startup in xam!!\n");
// 	dbgPrintFake("lhelpOpts are %x\n", ldat.lhelpOpts);
	return helper;
}

#include "boot_diagnostic_paths.h"
#include "startup_readiness.h"

extern void dlaunchBootParseButtons(DWORD buttons)
{
	if(ldat.lhelpOpts & LHELPOPT_FAKEANIM)
	{
		ldat.lhelpOpts &= ~LHELPOPT_FAKEANIM;
	}
	else
	{
		ldat.link[0] = 0;
		if(ldat.lhelpOpts & LHELPOPT_FORCEDASH)
		{
			ldat.lhelpOpts &= ~LHELPOPT_FORCEDASH;
		}
		else
		{
			if(ldat.lhelpOpts & LHELPOPT_FIRSTBUT)
				ldat.lhelpOpts &= ~LHELPOPT_FIRSTBUT;
			if((buttons&XINPUT_GAMEPAD_RIGHT_SHOULDER) == 0)
				enumButtons(buttons, NULL);
			else
				g_bootSubvert = 0; // in case held right shoulder at boot
		}
		if((ldat.link[0] == 0)||(ldat.dev[0] == 0))
		{
			enumButtons(XINPUT_DUMMY_FORCE_DASH, NULL);
		}
	}
//  	dbgPrintFake("dlaunchBootParseButtons pad %08x\n", pad);
}

extern void dlaunchForceIniLoad(PCHAR path)
{
	runtimeRunTasks(path);
}

// ** for export to load system dll **
void launchSysModThread(char* modPath)
{
	g_status[0] = XexLoadImage(modPath,8,0,NULL);
	g_status[1] = 1;
	//DbgPrint("launch: load returns %x", g_status[0]);
	doLightSync(g_status);
}

// ** for export to load system dll **
extern DWORD dlaunchStartSysModule(char* modPath)
{
	HANDLE pthread;
	DWORD pthreadid;
	g_status[0] = 0;
	g_status[1] = 0;
	doLightSync(g_status);
	//DbgPrint("launch: attempting to load %s", modPath);
	// DISABLED WARNING ABOUT FUNCTION CAST (4057) for XapiThreadStartup
	ExCreateThread(&pthread, 0, &pthreadid, (PVOID) XapiThreadStartup , (LPTHREAD_START_ROUTINE)launchSysModThread, modPath, 0x2);
	XSetThreadProcessor(pthread, 4);
	SetThreadPriority(pthread, THREAD_PRIORITY_TIME_CRITICAL);
	ResumeThread(pthread);
	CloseHandle(pthread);

	// wait for thread to run it's course
	while(g_status[1] == 0)
	{
		Sleep(100);
	}

	return g_status[0];
}

extern void PeerSlopEditorExecutableLoaded(const char*);
#define _EARLY_DEBUG_OUT 1
#ifdef _EARLY_DEBUG_OUT
#define XEX_LOAD_EXECUTEABLE_ORD		0x198 // 408
#define XEX_LOAD_IMAGE_ORD				0x199 // 409
static IMPORT_HOOK_SAVE loadExecSave;
DWORD XexLoadExecutableHook(PCHAR xexName, PHANDLE handle, DWORD typeInfo, DWORD ver)
{
    DWORD ret;
    PeerBootTrace("executable-load",xexName,g_FirstRun);
    PeerSlopPluginTrace("EDITOR-executable-begin",typeInfo,FALSE);
    PeerSlopPluginTrace(xexName?xexName:"EDITOR-null-executable-path",ver,TRUE);
    ret=XexLoadExecutable(xexName,handle,typeInfo,ver);
    PeerSlopPluginTrace(xexName?xexName:"EDITOR-null-executable-path",ret,FALSE);
    PeerSlopPluginTrace("EDITOR-executable-result",ret,FALSE);
    if((LONG)ret>=0)PeerSlopEditorExecutableLoaded(xexName);
    PeerBootFlush();
    return ret;
}

static IMPORT_HOOK_SAVE loadImageSave;
DWORD XexLoadImageHook(PCHAR xexName, DWORD typeInfo, DWORD ver, PHANDLE modHandle)
{
	DWORD ret;
	ret = XexLoadImage(xexName, typeInfo, ver, modHandle);
	dbgPrintFake("xam loadimage: %s t:%08x v:%08x h:%08x ret: %08x\n", xexName, typeInfo, ver, modHandle, ret);
	return ret;
}
#endif

//if(sta == 0xC0000102)
//{
//	HvxSetState(SYSCALL_KEY, SET_DEV_KEY, 0, 0, 0);
//	sta = XexLoadImage(plugpath, 8, 0, NULL);
//	DbgPrint("loading plugin %s (dev) returned %08x\n", plugpath, sta);
//	HvxSetState(SYSCALL_KEY, SET_RETAIL_KEY, 0, 0, 0);
//}

static DWORD dlaunchShutdownSta;
void dlaunchDoShutdown(void)
{
	PLDR_DATA_TABLE_ENTRY self;
	if(g_usePatch < KVERS_SUPPORTED)
	{
		DWORD pbNeg = 0, pbPos = 1;
		genericRevokeCheckUnpatch();
		genericNxeInstallUnpatch();

		optsHandlePingPatch(&pbNeg);
		optsHandleNoHud(&pbNeg);
		optsHandleNoUpdater(&pbNeg);
		optsHandleXhttp(&pbNeg);

		/* ********* SHUTDOWN TASKS ********* */
		// hdalive.c
		endHdAliveTask();
		// tempbcast.c
		endTempBroadcast();

		/* ********* UNHOOK EVERYTHING ********* */
		// except.c
		optsHandleExchandler(&pbNeg); // exceptTrapUnhook();
		optsHandleFatalFreeze(&pbNeg); // exceptBugcheckUnhook
		// XexHook.h
		XexUnhook();
		// LaunchTitleEx.c
		launchTitleExUnhook();
		// loadPrep.h
		loadPrepUnhook();
		optsHandleRegionSpoof(&pbNeg); //loadPrepRegionUnhook();
		// privs.h
		privsUnhook();
		// signin_state.h
		optsHandleFakeLive(&pbNeg); // signinStateUnhook();
		// XamAppLoad.h
		optsHandleSignNotice(&pbNeg); // xamAppLoadUiUnhook();
		xamAppLoadUnhook();
		// xamLicense.h
		xamLicenseUnhook();
		// xnetDns.h
		XNetDnsUnhook();
		// XNotifyBroadcast.h
		XNotifyBroadcastUnhook();
		// XSecurity.h
		XSecurityUnhook();
		// HalReboot.h
		optsHandleSafeReboot(&pbPos); // HalRebootUnhook();
		// XamObfuscate.h
		optsHandleDevProfiles(&pbNeg); // xamObfuscateUnhook();
		optsHandleDevSyslink(&pbNeg); // xamObfuscateSyslinkUnook();
		// multidisk.h
		optsHandleMultidisk(&pbNeg); // multidiskHook();
		// XamExGetConfig.h
		optsHandleOobe(&pbNeg); // XamOobeUnhook();
        PeerSlopConfigShutdown();
		// misc
		optsHandlePreview(&pbNeg); // XamSetStagingMode();
		disableFakeLive();
#ifdef _EARLY_DEBUG_OUT
		unhookImpStub(&loadExecSave);
		unhookImpStub(&loadImageSave);
#endif
	}
	deleteLink(MOUNT_DUMP, TRUE);
	deleteLink(MOUNT_NAME, TRUE);
	deleteLink(MOUNT_ALIVE, TRUE);
	self = (PLDR_DATA_TABLE_ENTRY)GetModuleHandle(MODULE_LAUNCH);
	if(self != NULL)
	{
		self->LoadCount = 1;
		//*(WORD*)((DWORD)self + 64) = 1;
	}
	dbgPrintFake("DashLaunch V%d.%02d.%d shutdown!\n", VER_MAJ, VER_MIN, VER_SVN);
	dlaunchShutdownSta = 1;
	doLightSync(&dlaunchShutdownSta);
}

extern void dlaunchShutdown(void)
{
	HANDLE pthread;
	DWORD pthreadid;
	DWORD sta;
	dlaunchShutdownSta = 0;
	doLightSync(&dlaunchShutdownSta);
	sta = ExCreateThread(&pthread, 0, &pthreadid, (PVOID) XapiThreadStartup , (LPTHREAD_START_ROUTINE)dlaunchDoShutdown, NULL, 0x2);
	XSetThreadProcessor(pthread, 4);
	ResumeThread(pthread);
	CloseHandle(pthread);

	// wait for thread to run it's course
	while(dlaunchShutdownSta == 0)
	{
		Sleep(50);
	}
}

extern DWORD dlaunchGetDriveInfo(PDWORD maxIniDrives, PDWORD maxDevLen)
{
	if(maxIniDrives)
		*maxIniDrives = MOUNT_MAX_INI;
	if(maxDevLen)
	{
		DWORD len = 0;
		int i;
		for(i = 0; i < MOUNT_MAX_ITEMS; i++)
		{
			if(strlen(drives[i].mountPath) > len)
				len = strlen(drives[i].mountPath);
		}
		*maxDevLen = len;
	}
	return MOUNT_MAX_ITEMS;
}

extern DWORD dlaunchGetDriveList(DWORD dev, PCHAR devDest, PCHAR mountName, PCHAR friendlyName)
{
	if(dev < MOUNT_MAX_ITEMS)
	{
		if(devDest)
			strcpy(devDest, drives[dev].mountPath);
		if(mountName)
			strcpy(mountName, drives[dev].iniName);
		if(friendlyName)
			strcpy(friendlyName, drives[dev].friendlyName);
	}
	else
		return 0;
	return MOUNT_MAX_ITEMS;
}

BOOL LhelperExists(VOID)
{
    BOOL found;
    MountPath("pplh:", "\\Device\\Harddisk0\\Partition1\\", FALSE);
    found = fileExists("pplh:\\lhelper.xex");
    deleteLink("pplh:", FALSE);
    return found;
}

VOID launchStartup(int i)
{
    PeerBootTrace("runtime-startup",NULL,i);
	//HANDLE hListen;
	//BOOL bPos = TRUE; //, bNeg = FALSE;
	g_usePatch = i;
	g_DvdLastLaunch = FALSE;
	ldat.targetKernel = pats[g_usePatch].kernelBuild;
	ldat.DebugRoutine = kernpat[pats[g_usePatch].kpatch].DebugRoutine;
	ldat.DebugStepPatch = kernpat[pats[g_usePatch].kpatch].DebugStepPatch;
	genericKHealthSetAddr(pats[g_usePatch].XamKinectHealth);

	//dbgPrintFake("launch entry!\nusing patches for %d:%d!\n", pats[g_usePatch].kernelBuild, XboxKrnlVersion->Build);
	PeerSlopConfigHook(); // read-only softmod parental-control override
	initOpts(); // reset all the options
	// using this to catch exit from miniblade while in NXE, first hook because it needs to be done before hud loads up
	XNotifyBroadcastHook();

	// using this to catch dash.xex and xbox emu loading
	loadPrepHook((PDWORD)pats[g_usePatch].LoaderPrepare); // patch hv relocate
	// using this to catch launch data to find out if we are returning to dash or not
	// by the time LoaderPrepare fires launchdata has already been dealt with by xam
	launchTitleExHook();
	XexHook();

	// removes xex header flag revoke check, hv patch required!
	genericRevokeCheckPatch((PDWORD)(pats[g_usePatch].XamRevokePatch)); // patch hv

	XNetDnsHook();

#ifdef _EARLY_DEBUG_OUT
    PeerSlopPluginTrace("EDITOR-executable-hook-installed",hookImpStub(MODULE_XAM, MODULE_KERNEL, XEX_LOAD_EXECUTEABLE_ORD, (DWORD)XexLoadExecutableHook, &loadExecSave),FALSE);
	//				hookImpStub(MODULE_XAM, MODULE_KERNEL, XEX_LOAD_IMAGE_ORD, (DWORD)XexLoadImageHook, &loadImageSave);
	//DbgPrint("DashLaunch V%d.%02d.%d started!\n", VER_MAJ, VER_MIN, VER_SVN);
#endif

	// to modify privileges more easily...
	privsHook();
	xamAppLoadHook(); // unpatch relocation

	// turning off CIV...
	XSecurityHook();
	scheduleTempBroadcast(); // start up the temp monitor with defaults
	genericNxeInstallPatch(pats[g_usePatch].XamContLivePirs, pats[g_usePatch].XamContDevice);

	// some logging functions
	getPowerOnCause();
	RtlSnprintf(dashHdd, 0x100,"\\Device\\Harddisk0\\SystemExtPartition\\%08X\\dash.xex", XamUpdateGetCurrentSystemVersion());
	genericNoNewUpdateSetAddr(pats[g_usePatch].NoNewUpdate);
	xamLicenseHook((PDWORD)pats[g_usePatch].LicenseCheck);

	dbgPrintFake("DashLaunch V%d.%02d.%d started!\n", VER_MAJ, VER_MIN, VER_SVN);

	//dbgPrintFake("dashHdd %s\n", dashHdd);
	g_kernSupported = TRUE;
    PeerBootTrace("runtime-hooks-ready",NULL,XboxKrnlVersion->Build);
    PeerSlopInstallLiveIntroTest();
    PeerSlopScheduleReadiness();
    PeerSlopPluginTrace("READY-v6-runtime-hooks-ready",XboxKrnlVersion->Build,FALSE);
	//hListen = XNotifyCreateListener()
}

BOOL APIENTRY DllMain(HANDLE hInstDLL, DWORD reason, LPVOID lpReserved)
{
	if(reason == DLL_PROCESS_ATTACH)
	{
		int i;
		BOOL mainAtch = FALSE;
        PeerSlopRuntimeModule=(PLDR_DATA_TABLE_ENTRY)hInstDLL;
        PeerSlopPreserveRuntimeIdentity();

		for(i = 0; i < KVERS_SUPPORTED; i++)
		{
//  		dbgPrintFake("checking %d == %d\n", pats[i].kernelBuild, XboxKrnlVersion->Build);
			if(pats[i].kernelBuild == XboxKrnlVersion->Build)
			{
				if(LhelperExists())
				{
					launchStartup(i);
					i = KVERS_SUPPORTED;
					mainAtch = TRUE;
				}
			}
		}
		if(mainAtch == FALSE) return FALSE;
	}
	else if(reason == DLL_PROCESS_DETACH)
	{
		dbgPrintFake("DashLaunch V%d.%02d.%d unloading!\n", VER_MAJ, VER_MIN, VER_SVN);
	}
	return TRUE;
}

