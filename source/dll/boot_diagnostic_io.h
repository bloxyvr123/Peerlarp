/* Included only by the diagnostic parser; never logs file contents. */
static HANDLE PeerBootIniOpen(const char* path)
{
    HANDLE file;DWORD error;
    file=CreateFile(path,GENERIC_READ,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    error=GetLastError();
    PeerBootTrace("ini-open-success",path,file!=INVALID_HANDLE_VALUE);
    if(file==INVALID_HANDLE_VALUE)PeerBootTrace("ini-open-error",path,error);
    SetLastError(error);return file;
}
static BOOL PeerBootIniRead(HANDLE file,void* data,DWORD count,DWORD* read,LPOVERLAPPED overlapped)
{
    BOOL result;DWORD error;
    result=ReadFile(file,data,count,read,overlapped);error=GetLastError();
    PeerBootTrace("ini-read-request",NULL,count);
    PeerBootTrace("ini-read-success",NULL,result);
    if(result)PeerBootTrace("ini-read-bytes",NULL,*read);
    else PeerBootTrace("ini-read-error",NULL,error);
    SetLastError(error);return result;
}
