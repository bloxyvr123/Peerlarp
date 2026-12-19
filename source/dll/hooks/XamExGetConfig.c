/* Read-only parental-control override for Peer Slop softmod sessions.
 * Saved XConfig remains authoritative in retail mode: no setters are used.
 * Share DashLaunch's XAM import hook so toggling nooobe cannot undo this. */
#ifndef PEER_SLOP_HOST_TEST
#include "_hook_includes.h"
#endif
#define XAM_EXGETXCONFIG_ORD 16
#define XAM_OOBE_BIT (1<<6)
static IMPORT_HOOK_SAVE XamExGetXConfigSettingSave;
static BOOL isXamExGetXConfigSettingHooked=FALSE;
static BOOL PeerSlopOobeEnabled=FALSE;

static BOOL PeerSlopReadXConfig(WORD category,WORD setting,PVOID buffer,WORD capacity,PWORD size,BOOL applyOobe)
{
    NTSTATUS status=ExGetXConfigSetting(category,setting,buffer,capacity,size);
    if(status>=0 && buffer && category==XCONFIG_USER_CATEGORY) {
        WORD returned=size?*size:capacity;
        if(returned>capacity)returned=capacity;
        /* Recovery must not advertise a default profile to XAM or dashboard.
         * Change only returned data; retain the user's saved auto-sign-in. */
        if(PeerSlopRecoveryActive()) {
            WORD first=0,last=0,i;
            if(setting==XCONFIG_USER_DEFAULT_PROFILE)last=returned<8?returned:8;
            else if(setting==XCONFIG_USER_DATA){first=0x24;last=returned<0x2c?returned:0x2c;}
            for(i=first;i<last;++i)((BYTE*)buffer)[i]=0;
        }
        /* XCONFIG_USER_PC_FLAGS is a one-byte field; 0x80 enables controls
         * in the original installer. Clear only the caller's returned copy. */
        if(setting==XCONFIG_USER_PC_FLAGS && returned>=1)
            ((BYTE*)buffer)[0]=0;
        /* Whole-category queries contain the same byte at offset 0x41. */
        if(setting==XCONFIG_USER_DATA && returned>0x41)
            ((BYTE*)buffer)[0x41]=0;
        if(applyOobe && PeerSlopOobeEnabled && setting==XCONFIG_USER_RETAIL_FLAGS && returned>=4)
            *(DWORD*)buffer|=XAM_OOBE_BIT;
    }
    return status;
}
BOOL XamExGetXConfigSettingHook(WORD category,WORD setting,PVOID buffer,WORD capacity,PWORD size)
{
    return PeerSlopReadXConfig(category,setting,buffer,capacity,size,TRUE);
}
static BOOL PeerSlopAppGetXConfigSettingHook(WORD category,WORD setting,PVOID buffer,WORD capacity,PWORD size)
{
    return PeerSlopReadXConfig(category,setting,buffer,capacity,size,FALSE);
}

/* Dash and system apps have their own kernel import stubs. The XAM-only
 * hook cannot cover those direct reads. Patch each supported app on load. */
typedef struct {
    char* name;HANDLE module;IMPORT_HOOK_SAVE save;DWORD patched[4];BOOL active;
} PEERSLOP_CONFIG_MODULE;
static PEERSLOP_CONFIG_MODULE PeerSlopConfigModules[]={
    {"dash.xex"},{"signin.xex"},{"createprofile.xex"},{"hud.xex"}
};
void PeerSlopConfigModuleLoaded(const char* path,HANDLE module)
{
    DWORD i;const char* name=path;const char* cursor;
    if(!path)return;
    for(cursor=path;*cursor;++cursor)if(*cursor=='\\'||*cursor=='/')name=cursor+1;
    for(i=0;i<sizeof(PeerSlopConfigModules)/sizeof(PeerSlopConfigModules[0]);++i) {
        PEERSLOP_CONFIG_MODULE* slot=&PeerSlopConfigModules[i];HANDLE current;
        if(_stricmp(name,slot->name))continue;
        current=GetModuleHandle(slot->name);
        if(!module)module=current;
        if(!module||module!=current)return;
        if(slot->active && slot->module==module &&
           !memcmp(slot->save.addr,slot->patched,sizeof(slot->patched)))return;
        slot->active=FALSE;
        if(hookImpStub(slot->name,MODULE_KERNEL,XAM_EXGETXCONFIG_ORD,
                       (DWORD)PeerSlopAppGetXConfigSettingHook,&slot->save)) {
            slot->module=module;slot->active=TRUE;
            memcpy(slot->patched,slot->save.addr,sizeof(slot->patched));
        }
        return;
    }
}
static void PeerSlopConfigRestoreModules(void)
{
    DWORD i;
    for(i=0;i<sizeof(PeerSlopConfigModules)/sizeof(PeerSlopConfigModules[0]);++i) {
        PEERSLOP_CONFIG_MODULE* slot=&PeerSlopConfigModules[i];
        /* Never touch an unloaded image or overwrite a later plugin's hook. */
        if(slot->active && GetModuleHandle(slot->name)==slot->module &&
           !memcmp(slot->save.addr,slot->patched,sizeof(slot->patched)))
            unhookImpStub(&slot->save);
        slot->active=FALSE;slot->module=NULL;
    }
}
void PeerSlopConfigHook(void)
{
    DWORD i;
    for(i=0;i<sizeof(PeerSlopConfigModules)/sizeof(PeerSlopConfigModules[0]);++i)
        PeerSlopConfigModuleLoaded(PeerSlopConfigModules[i].name,NULL);
    if(!isXamExGetXConfigSettingHooked)
        isXamExGetXConfigSettingHooked=hookImpStub(MODULE_XAM,MODULE_KERNEL,
            XAM_EXGETXCONFIG_ORD,(DWORD)XamExGetXConfigSettingHook,&XamExGetXConfigSettingSave);
}
void XamOobeHook(void)
{
    PeerSlopOobeEnabled=TRUE;
    PeerSlopConfigHook();
}
void XamOobeUnhook(void)
{
    /* Changing nooobe must leave the parental-control read override active. */
    PeerSlopOobeEnabled=FALSE;
}
void PeerSlopConfigShutdown(void)
{
    PeerSlopConfigRestoreModules();
    if(isXamExGetXConfigSettingHooked) {
        unhookImpStub(&XamExGetXConfigSettingSave);
        isXamExGetXConfigSettingHooked=FALSE;
    }
    PeerSlopOobeEnabled=FALSE;
}
