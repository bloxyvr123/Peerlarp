#pragma once
// One-use XAPI launch argument. Manual launches carry no request.
struct PeerSlopUpdateRequest {unsigned magic,version;char argument[16];unsigned guard;};
#define PEERSLOP_UPDATE_MAGIC 0x50535550u
#define PEERSLOP_UPDATE_GUARD 0xafacaaafu
static unsigned PeerSlopUpdateRequestMode(const PeerSlopUpdateRequest& request)
{
    if(request.magic!=PEERSLOP_UPDATE_MAGIC||request.version!=1||request.guard!=PEERSLOP_UPDATE_GUARD)return 0;
    const char normal[16]="-update",preview[16]="-update-preview";
    bool isNormal=true,isPreview=true;
    for(unsigned i=0;i<16;++i){if(request.argument[i]!=normal[i])isNormal=false;if(request.argument[i]!=preview[i])isPreview=false;}
    return isNormal?1:isPreview?2:0;
}
static void PeerSlopUpdateHddOnlyFlags(unsigned char* flags)
{
    // Backup, verify, console/NAND, HDD, Extras, disable-Live.
    for(unsigned i=0;i<6;++i)flags[i]=0;
    flags[3]=1;
}
