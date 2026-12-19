// GUI-owned pending values. Selecting a menu entry must not write Config.ini.
#include "boot_features.h"
struct PeerPendingSettings {
    DWORD mode;char theme[37];BYTE updates;bool loaded,video;
    PeerPendingSettings():mode(0),updates(1),loaded(false),video(false){memset(theme,0,sizeof(theme));}
    bool Load(){
        if(loaded)return true;
        DWORD size=4;if(!PeerSlopConfigApiValid()||PeerSlopConfigRead(0x74090f50,&mode,&size))return false;
        size=37;if(PeerSlopConfigRead(0x529534db,theme,&size))return false;theme[36]=0;
        size=1;if(PeerSlopConfigRead(0x6682f927,&updates,&size))return false;
        video=PEERSLOP_VIDEO_BOOT_ENABLED&&GetFileAttributesA("Hdd:\\PeerSlop\\VideoBoot.enabled")!=MAXDWORD;loaded=true;return true;
    }
    DWORD Read(DWORD key,void* data,DWORD* size){
        if(!Load())return 1;
        const void* value;DWORD length;
        if(key==0x74090f50){value=&mode;length=4;}
        else if(key==0x529534db){value=theme;length=37;}
        else if(key==0x6682f927){value=&updates;length=1;}
        else return 1;
        if(*size<length)return 1;memcpy(data,value,length);*size=length;return 0;
    }
    DWORD Stage(DWORD key,const void* data,DWORD size){
        if(!Load())return 1;
        if(key==0x74090f50&&size==4){DWORD next=*(const DWORD*)data;if(next!=0&&next!=1&&next!=2&&next!=4&&next!=5)return 1;mode=next;return 0;}
        if(key==0x529534db&&size==37){memcpy(theme,data,37);theme[36]=0;return 0;}
        if(key==0x6682f927&&size==1){updates=*(const BYTE*)data?1:0;return 0;}
        return 1;
    }
};
