/* Diagnostic wrappers call each original operation exactly once and preserve
 * its result and Win32 last-error. They do not retry, wait, or edit settings. */
static DWORD PeerBootMountTrace(DWORD drive,char* alias)
{
    DWORD result,error;
    PeerBootTrace("mount-drive-enter",alias,drive);
    result=mountToPath(drive,alias);error=GetLastError();
    PeerBootTrace("mount-drive-return",alias,result);
    PeerBootTrace("mount-drive-error",alias,error);
    SetLastError(error);return result;
}
static HRESULT PeerBootRawMount(const char* alias,const char* path,BOOL both)
{
    HRESULT result;DWORD error;
    PeerBootTrace("mount-native-enter",path,both);
    result=MountPath(alias,path,both);error=GetLastError();
    PeerBootTrace("mount-native-return",path,result);
    SetLastError(error);return result;
}
static BOOL PeerBootFileExists(PCHAR path)
{
    BOOL result;DWORD error;
    PeerBootTrace("file-exists-enter",path,0);
    result=fileExists(path);error=GetLastError();
    PeerBootTrace("file-exists-return",path,result);
    PeerBootTrace("file-exists-error",path,error);
    SetLastError(error);return result;
}
static BOOL PeerBootDriveExists(PCHAR path)
{
    BOOL result;DWORD error;
    PeerBootTrace("drive-exists-enter",path,0);
    result=driveExists(path);error=GetLastError();
    PeerBootTrace("drive-exists-return",path,result);
    PeerBootTrace("drive-exists-error",path,error);
    SetLastError(error);return result;
}
static BOOL PeerBootLoadPatches(char* path)
{
    BOOL result;DWORD error;
    PeerBootTrace("patch-file-enter",path,0);
    result=loadPatches(path);error=GetLastError();
    PeerBootTrace("patch-file-return",path,result);
    SetLastError(error);return result;
}
void PeerBootSetPathOption(const char* name,pkeydata key,DWORD type)
{
    const char* value=iniGetString(name);
    PeerBootTrace("ini-path-key",name,type);
    PeerBootTrace("ini-path-value",value,type);
    setupPkeyPath(value,key,type);
    PeerBootTrace("parsed-path-flags",key->launchpath,key->flags);
    PeerBootTrace("parsed-path-device",name,key->dev);
}
