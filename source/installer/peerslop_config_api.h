#pragma once
static const BYTE PeerSlopReadCode[]={0x7d,0x88,0x2,0xa6,0x48,0x0,0xd9,0x4d,0x94,0x21,0xff,0x70,0x3d,0x60,0x80,0x20};
typedef DWORD (*PeerSlopReadType)(DWORD,void*,DWORD*);
static PeerSlopReadType PeerSlopConfigRead=(PeerSlopReadType)0x801f1178;
static const BYTE PeerSlopWriteCode[]={0x7d,0x88,0x2,0xa6,0x48,0x0,0xd7,0x9d,0x94,0x21,0xff,0x70,0x3d,0x60,0x80,0x20};
typedef DWORD (*PeerSlopWriteType)(DWORD,const void*,DWORD);
static PeerSlopWriteType PeerSlopConfigWrite=(PeerSlopWriteType)0x801f1328;
#ifndef PEERSLOP_CONFIG_BUILD_VALID
#define PEERSLOP_CONFIG_BUILD_VALID (XboxKrnlVersion->Build==17559)
#endif
static bool PeerSlopConfigApiValid(){__try {return PEERSLOP_CONFIG_BUILD_VALID && *(BYTE* volatile*)0x80202d7c && !memcmp((void*)PeerSlopConfigRead,PeerSlopReadCode,16) && !memcmp((void*)PeerSlopConfigWrite,PeerSlopWriteCode,16);} __except(EXCEPTION_EXECUTE_HANDLER){return false;}}
