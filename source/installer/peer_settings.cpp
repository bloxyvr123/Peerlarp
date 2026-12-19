// Native Peer Slop controls hosted by the existing DashLaunch settings list.
#include <xtl.h>
#include <vector>
#include <string>
#include <stdio.h>
#include "boot_video_format.h"
#include "xkelib.h"
#include "optionsData.h"
#include "peerslop_config_api.h"
#include "nand_protection.h"
#include "peer_release_version.h"
#include "dlDrives.h"
#include "XboxUtil.h"
#include "SimpleIni.h"
#include "peer_pending_settings.h"
#include "editor_launch_data.h"
#include "theme_file_format.h"
#include "peer_extras.h"
static PeerPendingSettings pendingSettings;
DWORD PeerSlopReadPending(DWORD key,void* data,DWORD* size){return pendingSettings.Read(key,data,size);}
void PeerSlopDiscardPending(){pendingSettings.loaded=false;}
bool PeerSlopPendingVideo(){pendingSettings.Load();return pendingSettings.video;}
extern DWORD PeerSlopFetchRelease(char*,DWORD);
extern DWORD PeerSlopRunUpdatePrompt();
extern DWORD PeerSlopRunAutomaticUpdatePrompt();
extern LONG PeerSlopUpdateProgress();
extern void PeerSlopResetUpdateProgress();
extern bool PeerSlopStartupPromptsDisabled();
extern DWORD PeerSlopSetStartupPromptsDisabled(bool);
extern DWORD PeerSlopChoose(const wchar_t*,const wchar_t*,const wchar_t**,DWORD,DWORD);
static volatile LONG PeerSlopCheckingRelease=0,PeerSlopReleaseRefresh=0;
const wchar_t* PeerSlopUpdateStatusText()
{
    if(!PeerSlopCheckingRelease)return NULL;
    LONG progress=PeerSlopUpdateProgress();
    if(progress==106)return NULL;
    static LONG previous=-999;static DWORD started=0;
    if(progress!=previous){previous=progress;started=GetTickCount();}
    const wchar_t* dots[]={L".",L"..",L"..."};
    const wchar_t* suffix=dots[((GetTickCount()-started)/400)%3];
    static wchar_t text[96];
    if(progress==103||progress<0)swprintf(text,96,L"Reading USB%s",suffix);
    else if(progress==105)swprintf(text,96,L"Checking for updates%s",suffix);
    else if(progress==101||progress==102||progress==104)swprintf(text,96,L"Loading updater%s",suffix);
    else swprintf(text,96,L"Downloading update: %ld%%",progress);
    return text;
}
static void UiTrace(const char* step,DWORD status)
{
    if(FAILED(XboxUtil::GetInstance().MountPath("pslog:","\\Device\\Harddisk0\\Partition1",FALSE)))return;
    HANDLE file=CreateFileA("pslog:\\PeerSlop-settings.log",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_ALWAYS,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return;
    char text[192];DWORD written;int length=_snprintf(text,sizeof(text),"%s status=%08X\r\n",step,status);
    SetFilePointer(file,0,NULL,FILE_END);
    if(length>0&&length<sizeof(text)){WriteFile(file,text,length,&written,NULL);FlushFileBuffers(file);}
    CloseHandle(file);
}

static bool IsRow(const char* name){return !strncmp(name,"ps_",3);}
bool PeerSlopIsSettingsRow(const char* name){return IsRow(name);}

static DWORD Dialog(const wchar_t* message,const wchar_t** buttons,DWORD count)
{
    return PeerSlopChoose(L"PeerSlop Settings",message,buttons,count,0);
}
static void Message(const wchar_t* text){const wchar_t* buttons[]={L"OK"};Dialog(text,buttons,1);}
static bool ReadSetting(DWORD key,void* data,DWORD size)
{
    if(!PeerSlopConfigApiValid()) {Message(L"The installed Peer Slop configuration service does not match this build.");return false;}
    DWORD status=PeerSlopReadPending(key,data,&size);
    if(status) {Message(L"Could not read the Peer Slop setting.");return false;}
    return true;
}
static bool WriteSetting(DWORD key,const void* data,DWORD size)
{
    if(!PeerSlopConfigApiValid())return false;
    DWORD status=pendingSettings.Stage(key,data,size);
    if(status){Message(L"Could not save the Peer Slop setting. The change was not confirmed saved.");return false;}
    return true;
}

static bool Exists(const char* path)
{
    // Use our own root mapping: the browser may mount/unmount friendly drive names.
    const char* checked=path;std::string rooted;
    if(!_strnicmp(path,"Hdd:\\",5)){
        HRESULT status=XboxUtil::GetInstance().MountPath("psasset:","\\Device\\Harddisk0\\Partition1",FALSE);
        if(FAILED(status)){UiTrace("asset-mount",status);return false;}
        rooted=std::string("psasset:\\")+(path+5);checked=rooted.c_str();
    }
    HANDLE file=CreateFileA(checked,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE){UiTrace("asset-open",GetLastError());return false;}
    DWORD size=GetFileSize(file,NULL);CloseHandle(file);
    if(size==INVALID_FILE_SIZE||size==0){UiTrace("asset-size",size);return false;}
    return true;
}
static DWORD WINAPI CheckRelease(void*)
{
    DWORD status=PeerSlopRunUpdatePrompt();
    InterlockedExchange(&PeerSlopCheckingRelease,0);InterlockedExchange(&PeerSlopReleaseRefresh,1);return status;
}
static DWORD WINAPI CheckReleaseOnOpen(void*)
{
    // Automatic checks stay quiet when offline or already up to date.
    PeerSlopRunAutomaticUpdatePrompt();
    InterlockedExchange(&PeerSlopCheckingRelease,0);
    InterlockedExchange(&PeerSlopReleaseRefresh,1);
    return 0;
}
static void AutoUpdate()
{
    BYTE enabled=0;if(!ReadSetting(0x6682f927,&enabled,1))return;
    if(PeerSlopStartupPromptsDisabled())enabled=0;
    for(;;) {
        wchar_t text[512];swprintf(text,512,L"PeerSlop GitLab releases\nCheck when DashLaunch opens: %s",enabled?L"Enabled":L"Disabled");
        const wchar_t* buttons[]={L"Check now",enabled?L"Disable automatic checks":L"Enable automatic checks",L"Back"};
        DWORD action=Dialog(text,buttons,3);
        if(action==MAXDWORD||action==2)return;
        if(action==1){BYTE next=!enabled;if(next&&PeerSlopSetStartupPromptsDisabled(false)){Message(L"Could not enable startup notifications.");continue;}if(WriteSetting(0x6682f927,&next,1))enabled=next;}
        else {
            if(InterlockedCompareExchange(&PeerSlopCheckingRelease,1,0))return;
            PeerSlopResetUpdateProgress();
            HANDLE thread=CreateThread(NULL,0x20000,CheckRelease,NULL,0,NULL);
            if(thread)CloseHandle(thread);else {InterlockedExchange(&PeerSlopCheckingRelease,0);Message(L"Could not start the release check.");}
            return;
        }
    }
}
static bool AnimationTheme();
static int AnimationMode()
{
    const DWORD modes[]={0,1,1,2,4};
    const wchar_t* names[]={L"Default",L"Blades",L"Theme",L"Select a file (.xex)",L"None"};
    DWORD mode=0,index=0;
    if(!ReadSetting(0x74090f50,&mode,4))return 1;
    for(DWORD i=0;i<5;++i)if(modes[i]==mode)index=i;
    if(mode==4&&PeerSlopPendingVideo())index=3;
    if(mode==1){char theme[37]={0};if(!ReadSetting(0x529534db,theme,sizeof(theme)))return 1;index=theme[0]?2:1;}
    if(mode==5)index=2;
    for(;;) {
        DWORD action=PeerSlopChoose(L"Boot Animation",L"Choose the animation for normal startup. A selects; save the current options on the INI screen. B goes back.",names,5,index);
        if(action==MAXDWORD)return 1;
        index=action;
        {
            if(index==1&&!Exists("Hdd:\\PeerSlop\\Themes\\BootAnim\\9199\\bootanim.xex")) {Message(L"The Blades animation files are missing. Install the complete Peer Slop package first.");return 1;}
            if(index==3)return 3; // Open DashLaunch's existing XEX file browser.
            if(index==2){AnimationTheme();return 1;}
            if(index==1){char empty[37]={0};if(!WriteSetting(0x529534db,empty,sizeof(empty)))return 1;}
            if(WriteSetting(0x74090f50,&modes[index],4)){pendingSettings.video=false;}
            return 1;
        }
    }
}
static bool AnimationTheme()
{
    std::vector<std::string> names;names.push_back("");std::vector<DWORD> modes;modes.push_back(1);
    if(FAILED(XboxUtil::GetInstance().MountPath("pstheme:","\\Device\\Harddisk0\\Partition1",FALSE))){Message(L"Could not mount the theme directory.");return false;}
    WIN32_FIND_DATAA item;HANDLE search=FindFirstFileA("pstheme:\\PeerSlop\\Themes\\BootAnim\\*",&item);
    if(search!=INVALID_HANDLE_VALUE) {
        do {
            size_t length=strlen(item.cFileName);
            unsigned engine=PeerSlopThemeFileVersion(item.cFileName);
            if(!(item.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&engine&&length>5&&length-5<=36)
            {CSimpleIniA theme(false,false,false);std::string path=std::string("pstheme:\\PeerSlop\\Themes\\BootAnim\\")+item.cFileName;
                if(theme.LoadFile(path.c_str())>=0){long version=theme.GetLongValue("Theme","Version",0);
                    if((engine==9199&&(version==9199||version==17559))||(engine==17559&&version==17559)){names.push_back(std::string(item.cFileName,length-5));modes.push_back(version==17559?5:1);}}}
        }while(FindNextFileA(search,&item));
        FindClose(search);
    }
    char saved[37]={0};DWORD index=0;
    if(!ReadSetting(0x529534db,saved,sizeof(saved)))return false;
    saved[36]=0;
    DWORD selectedMode=1,selectedSize=4;PeerSlopReadPending(0x74090f50,&selectedMode,&selectedSize);
    for(DWORD i=0;i<names.size();++i)if(!_stricmp(saved,names[i].c_str())&&modes[i]==selectedMode)index=i;
    std::vector<std::wstring> labels;std::vector<const wchar_t*> options;
    for(DWORD i=0;i<names.size();++i){wchar_t name[64];swprintf(name,64,L"%S (%s)",i?names[i].c_str():"Default",modes[i]==5?L"Kinect":L"Blades");labels.push_back(name);}
    for(DWORD i=0;i<labels.size();++i)options.push_back(labels[i].c_str());
    DWORD action=PeerSlopChoose(L"Animation Theme",L"Saved Blades and Kinect themes. A selects; save the current options on the INI screen. B goes back. Create themes with Theme Editor.",&options[0],options.size(),index);
    if(action==MAXDWORD)return false;
    index=action;
        {char theme[37]={0};strncpy(theme,names[index].c_str(),36);DWORD mode=modes[index];
            if(!WriteSetting(0x529534db,theme,sizeof(theme))||!WriteSetting(0x74090f50,&mode,4))return false;
            pendingSettings.video=false;return true;}
}
void PeerSlopSelectAnimation(DWORD device,const char* path)
{
    if(!PeerSlopConfigApiValid())return;
    if(!dlDrives::GetInstance().MountDrive(device,"psanim:")){Message(L"Could not open the selected drive.");return;}
    std::string source=std::string("psanim:")+path;
    HANDLE file=CreateFileA(source.c_str(),GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    BYTE magic[16]={0};DWORD count=0;
    bool read=file!=INVALID_HANDLE_VALUE&&ReadFile(file,magic,sizeof(magic),&count,NULL)&&count==sizeof(magic);
    const BYTE asf[16]={0x30,0x26,0xb2,0x75,0x8e,0x66,0xcf,0x11,0xa6,0xd9,0,0xaa,0,0x62,0xce,0x6c};
    bool video=PEERSLOP_VIDEO_BOOT_ENABLED&&read&&!memcmp(magic,asf,16);
    if(video){
        std::vector<BYTE> header(65536);DWORD headerRead=0;
        SetFilePointer(file,0,NULL,FILE_BEGIN);
        video=ReadFile(file,&header[0],(DWORD)header.size(),&headerRead,NULL)&&BootVideoSupported(&header[0],headerRead);
    }
    bool valid=read&&!memcmp(magic,"XEX2",4)&&
        magic[4]==0&&magic[5]==0&&magic[6]==0&&(magic[7]&0x59)==9;
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    const char* temporary="Hdd:\\PeerSlop\\customboot.pending";
    const char* destination=video?"Hdd:\\PeerSlop\\customboot.wmv":"Hdd:\\PeerSlop\\customboot.xex";
    const char* backup="Hdd:\\PeerSlop\\customboot.previous";
    if(video&&!Exists("Hdd:\\PeerSlop\\VideoBoot.xex")){Message(L"The video player is missing. Install the complete PeerSlop package first.");video=false;valid=false;}
    if(!valid&&!video)Message(PEERSLOP_VIDEO_BOOT_ENABLED?
        L"Select a boot-animation XEX or WMV9/VC-1 video. WMV7/8, MP4, and other unsupported codecs must be converted first.":
        L"Select a boot-animation XEX file.");
    else if(!CopyFileA(source.c_str(),temporary,FALSE))Message(L"Could not copy the selected animation to the HDD.");
    else {
        bool hadPrevious=Exists(destination),ready=true;
        if(hadPrevious){DeleteFileA(backup);ready=MoveFileA(destination,backup)!=FALSE;}
        if(!ready||!MoveFileA(temporary,destination)) {
            if(ready&&hadPrevious)MoveFileA(backup,destination);
            Message(L"Could not replace the animation. The mode was not changed.");
        } else {
            DWORD mode=video?4:2;
            if(WriteSetting(0x74090f50,&mode,4)){
                bool enabled=true;
                pendingSettings.video=video;
                DeleteFileA(backup);if(!enabled)Message(L"Video copied, but enabling video playback failed. Select the file again.");
            }
            else {DeleteFileA(destination);if(hadPrevious)MoveFileA(backup,destination);}
        }
    }
    DeleteFileA(temporary);
    dlDrives::GetInstance().UnMountDrive("psanim:");
}
void PeerSlopAddSettingsRows(std::vector<OPTS_LIST>& rows)
{
    const char* names[]={"ps_boot","ps_theme","ps_editor","ps_extras","ps_update","ps_nand"};
    for(DWORD i=0;i<sizeof(names)/sizeof(names[0]);++i) {
        OPTS_LIST row;ZeroMemory(&row,sizeof(row));strcpy(row.optName,names[i]);
        row.optType=!strcmp(names[i],"ps_nand")?DL_OPT_TYPE_BOOL:DL_OPT_TYPE_DWORD;row.optCategory=OPT_CAT_PEERSLOP;
        rows.push_back(row);
    }
}
bool PeerSlopSettingsDisplay(OPTS_SHOWN* row,const char* name)
{
    if(!IsRow(name))return false;
    row->wval=L"Open";
    if(!strcmp(name,"ps_boot")){
        row->wname=L"Boot Animation";row->wdesc=L"Default, Blades, Theme, Select a file (.xex), or None. Save the current options to launch.ini using the INI screen.";
        DWORD mode=0,size=4;char theme[37]={0};
        row->wval=L"Unavailable";
        if(PeerSlopConfigApiValid()&&!PeerSlopReadPending(0x74090f50,&mode,&size)){
            size=sizeof(theme);PeerSlopReadPending(0x529534db,theme,&size);
            row->wval=mode==0?L"Default":mode==1?(theme[0]?L"Theme":L"Blades"):mode==5?L"Theme (Kinect)":mode==2?L"Select a file (.xex)":mode==4?(PeerSlopPendingVideo()?L"Select a file (.xex)":L"None"):L"Unknown";
        }
    }
    else if(!strcmp(name,"ps_theme")){
        row->wname=L"Animation Theme";row->wdesc=L"Choose a saved Blades/9199 theme or the Kinect lighting and final-glow palette.";
        char theme[37]={0};DWORD size=sizeof(theme);wchar_t label[96];
        row->wval=L"Unavailable";
        if(PeerSlopConfigApiValid()&&!PeerSlopReadPending(0x529534db,theme,&size)){
            theme[36]=0;swprintf(label,96,L"%S",theme[0]?theme:"Default");row->wval=label;
            DWORD mode=0;size=4;if(!PeerSlopReadPending(0x74090f50,&mode,&size)&&mode==5){swprintf(label,96,L"Kinect / %S",theme);row->wval=label;}
        }
    }
    else if(!strcmp(name,"ps_editor")){row->wname=L"Theme Editor";row->wdesc=L"Edit 9199 materials/textures or Kinect lighting/final-glow colors. The 9199 editor returns to DashLaunch when opened here.";}
    else if(!strcmp(name,"ps_extras")){row->wname=L"Install Homebrew Extras";row->wdesc=L"Install legal homebrew you place in HomebrewExtras\\ on USB (file managers, dashboards, emulators, media players). See HOMEBREW-EXTRAS.md. Not for piracy.";}
    else if(!strcmp(name,"ps_info")){row->wname=L"System Information";row->wdesc=L"Open the existing DashLaunch system-information page.";}
    else if(!strcmp(name,"ps_update")){row->wname=L"Update Settings";row->wdesc=L"Check darkkiritov/peerslop releases and configure background startup notifications. No automatic NAND writes.";if(!PeerSlopCheckingRelease)row->wval=L"";
        else {LONG progress=PeerSlopUpdateProgress();wchar_t value[64];
            if(progress<0)row->wval=L"Checking...";
            else if(progress>=101)row->wval=PeerSlopUpdateStatusText()?PeerSlopUpdateStatusText():L"Waiting for selection...";
            else {swprintf(value,64,L"Downloading: %ld%%",progress);row->wval=value;}}}
    else if(!strcmp(name,"ps_startup")){row->wname=L"Startup Buttons";row->wdesc=L"View the physical console startup-button shortcuts.";}
    else if(!strcmp(name,"ps_nand")){row->wname=L"NAND Write Protection";row->wdesc=L"Protect Flash filesystem writes. Save to launch.ini to retain the choice after reboot. Recovery can still repair the installation.";row->wval=PeerSlopNandInstalled()?(*(volatile BYTE*)0x802037f4?L"enabled":L"disabled"):L"Unavailable";}
    else if(!strcmp(name,"ps_retail")){row->wname=L"Reboot in Retail Mode";row->wdesc=L"Restart in stock retail mode for one boot, without Peer Slop or DashLaunch.";}
    return true;
}
// 0: ordinary DashLaunch option; 1: handled; 2: open its system-info scene.
int PeerSlopHandleSettings(const char* name)
{
    UiTrace(name,0);
    if(!IsRow(name))return 0;
    if(!strcmp(name,"ps_boot"))return AnimationMode();
    else if(!strcmp(name,"ps_theme"))AnimationTheme();
    else if(!strcmp(name,"ps_info"))return 2;
    else if(!strcmp(name,"ps_extras"))return PeerSlopInstallHomebrewExtras();
    else if(!strcmp(name,"ps_update"))AutoUpdate();
    else if(!strcmp(name,"ps_startup"))Message(L"Power: normal Peer Slop boot.\nSync + Power: retail.\nEject: XeLL.\nSync + Eject: recovery, preferring USB files. Missing recovery files reboot into retail.\n\nUse the Sync button on the console.");
    else if(!strcmp(name,"ps_nand")) {
        if(!PeerSlopNandInstalled()||!PeerSlopConfigApiValid()) {Message(L"The Peer Slop NAND protection filters are unavailable for this boot. No protection setting was changed.");return 1;}
        bool protectedNow=*(volatile BYTE*)0x802037f4!=0;
        if(protectedNow) {
            const wchar_t* buttons[]={L"Cancel",L"Disable protection"};
            if(Dialog(L"Allow NAND writes for this boot? Incorrect NAND changes can prevent the console from booting and require a hardware flasher to repair.\n\nThe console must retain its stock boot chain and system files.",buttons,2)!=1)return 1;
        }
        typedef void (*SetWrites)(bool);
        ((SetWrites)0x801f14b8)(protectedNow);
        Message(protectedNow?L"NAND write protection disabled for this boot.":L"NAND write protection enabled.");
    }
    else if(!strcmp(name,"ps_editor")) {
        if(!PeerSlopConfigApiValid()){Message(L"The installed Peer Slop configuration service does not match this editor build.");return 1;}
        if(!Exists("Hdd:\\PeerSlop\\BootEdit.xex")){Message(L"The Peer Slop Theme Editor is missing.");return 1;}
        {
            STRING path;OBJECT_ATTRIBUTES attributes;IO_STATUS_BLOCK io;HANDLE file;
            RtlInitAnsiString(&path,"\\Device\\Harddisk0\\Partition1\\PeerSlop\\editor-probe.bin");
            InitializeObjectAttributes(&attributes,&path,0x40,NULL);
            NTSTATUS probe=NtCreateFile(&file,0x100002,&attributes,&io,NULL,0x80,3,5,0x62);
            UiTrace("editor-native-open",probe);
            if(probe>=0){NTSTATUS closeStatus=NtClose(file);UiTrace("editor-native-close",closeStatus);}
        }
        PeerSlopEditorLaunchData request={PEERSLOP_EDITOR_LAUNCH_MAGIC,1,1,PEERSLOP_EDITOR_LAUNCH_GUARD};
        DWORD status=XSetLaunchData(&request,sizeof(request));UiTrace("editor-launch-data",status);
        if(status){Message(L"Could not prepare the Theme Editor launch request.");return 1;}
        if(FAILED(XboxUtil::GetInstance().MountPath("pseditor:","\\Device\\Harddisk0\\Partition1",FALSE))){Message(L"Could not mount the Theme Editor drive.");return 1;}
        UiTrace("editor-sdk-launch",0);
        XLaunchNewImage("pseditor:\\PeerSlop\\BootEdit.xex",0);
    } else if(!strcmp(name,"ps_reboot")) {
        HalReturnToFirmware(HalRebootRoutine);
    } else if(!strcmp(name,"ps_retail")) {
        BYTE message[16]={0x82,4,0x31,0,4};HalSendSMCMessage(message,NULL);
    }
    return 1;
}

// Never wait for native system UI from an XUI notification/render callback.
// Only the timer callback consumes completion and changes XUI scenes.
static volatile LONG actionState=0,actionResult=0;
static char actionName[32],actionFile[MAX_PATH];static DWORD actionDevice;
static DWORD WINAPI SettingsActionWorker(void*)
{
    int result=1;
    __try {
        if(actionFile[0])PeerSlopSelectAnimation(actionDevice,actionFile);
        else result=PeerSlopHandleSettings(actionName);
    }__except(EXCEPTION_EXECUTE_HANDLER){UiTrace("action-exception",GetExceptionCode());}
    InterlockedExchange(&actionResult,result);
    InterlockedExchange(&actionState,2);return 0;
}
bool PeerSlopSettingsBusy(){return InterlockedCompareExchange(&actionState,0,0)!=0;}
static int StartSettingsWorker()
{
    HANDLE thread=CreateThread(NULL,0x20000,SettingsActionWorker,NULL,0,NULL);
    if(thread)CloseHandle(thread);
    else {UiTrace("action-create-failed",GetLastError());InterlockedExchange(&actionState,0);}
    return 1;
}
int PeerSlopBeginSettings(const char* name)
{
    if(!IsRow(name))return 0;
    if(PeerSlopSettingsBusy())return 1;
    if(!strcmp(name,"ps_info"))return 2;
    if(InterlockedCompareExchange(&actionState,1,0))return 1;
    strncpy(actionName,name,sizeof(actionName)-1);actionName[sizeof(actionName)-1]=0;actionFile[0]=0;
    UiTrace("action-queued",0);return StartSettingsWorker();
}
void PeerSlopBeginAnimationFile(DWORD device,const char* file)
{
    if(InterlockedCompareExchange(&actionState,1,0))return;
    actionDevice=device;strncpy(actionFile,file,sizeof(actionFile)-1);actionFile[sizeof(actionFile)-1]=0;
    StartSettingsWorker();
}
int PeerSlopPollSettings()
{
    // This timer runs after the existing XUI scene is initialized. Queue once
    // per GUI launch; the worker never blocks the render/input thread.
    static bool launchCheckQueued=false;
    if(!launchCheckQueued){
        launchCheckQueued=true;
        BYTE enabled=0;DWORD size=1;
        if(PeerSlopConfigApiValid()&&!PeerSlopConfigRead(0x6682f927,&enabled,&size)&&enabled&&
           !PeerSlopStartupPromptsDisabled()&&!InterlockedCompareExchange(&PeerSlopCheckingRelease,1,0)){
            PeerSlopResetUpdateProgress();
            HANDLE thread=CreateThread(NULL,0x20000,CheckReleaseOnOpen,NULL,0,NULL);
            if(thread)CloseHandle(thread);else InterlockedExchange(&PeerSlopCheckingRelease,0);
        }
    }
    static LONG lastProgress=-1;
    LONG progress=PeerSlopCheckingRelease?PeerSlopUpdateProgress():-1;
    bool progressChanged=progress!=lastProgress;lastProgress=progress;
    if(InterlockedCompareExchange(&actionState,2,2)!=2){
        LONG refresh=InterlockedExchange(&PeerSlopReleaseRefresh,0);
        return refresh||progressChanged?1:0;
    }
    int result=InterlockedExchange(&actionResult,0);InterlockedExchange(&actionState,0);return result;
}

