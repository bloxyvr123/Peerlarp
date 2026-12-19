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
