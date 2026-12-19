#pragma once
// Replay the original animation's display notification after HUD registration.
// Native scaler normalization remains inside the animation's reviewed helper.
static DWORD PeerSlopPublishBootDisplay(void)
{
    typedef void (WINAPI *GetDisplay)(PVOID);
    typedef void (WINAPI *Notify)(DWORD,PVOID);
    typedef void (__cdecl *SendScaler)(PVOID,DWORD,DWORD,const void*);
    static const DWORD expected[4]={0x7d8802a6,0x48009861,0x9421ff10,0x39000000};
    DWORD display[22],frame,device,width,height;
    GetDisplay get=(GetDisplay)resolveFunct("xboxkrnl.exe",442);
    Notify notify=(Notify)resolveFunct("xboxkrnl.exe",433);
    if(XboxKrnlVersion->Build!=17559 || !get || !notify)return ERROR_NOT_SUPPORTED;
    if(!MmIsAddressValid((PVOID)0x9803a148) ||
       memcmp((PVOID)0x9803a148,expected,sizeof(expected)) ||
       *(DWORD*)0x80183990!=0x816cbfd8)return ERROR_REVISION_MISMATCH;
    frame=*(DWORD*)0x98059080;
    if(!frame || !MmIsAddressValid((PVOID)frame) || !MmIsAddressValid((PVOID)(frame+0xd4)))return ERROR_INVALID_ADDRESS;
    width=*(DWORD*)frame;height=*(DWORD*)(frame+4);device=*(DWORD*)(frame+0xb0);
    if(width!=1280 || height!=720 || !device ||
       !MmIsAddressValid((PVOID)device) || !MmIsAddressValid((PVOID)(device+0x55c7)))return ERROR_NOT_SUPPORTED;
    memset(display,0,sizeof(display));get(display);
    if(*(WORD*)display!=width || *(WORD*)((BYTE*)display+2)!=height)return ERROR_INVALID_DATA;
    // Stock XAM callback copies exactly 0x58 display bytes for event 3.
    // Diagnostic comparison: original scaler notification only.
    // Complete recovered SendScalerNotification: derives, normalizes and
    // publishes its own 64-byte event-1 payload using the device parameters.
    ((SendScaler)0x9803a148)((PVOID)device,width,height,(PVOID)(device+0x3730));
    return ERROR_SUCCESS;
}
