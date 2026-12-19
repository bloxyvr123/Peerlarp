#pragma once
#include <string.h>
// The file extension identifies the engine; names stored in launch.ini omit it.
static unsigned PeerSlopThemeFileVersion(const char* path)
{
    size_t length=strlen(path);if(length<6)return 0;
    const char* suffix=path+length-5;
    char extension[6];for(unsigned i=0;i<6;++i){char c=suffix[i];extension[i]=c>='A'&&c<='Z'?c+32:c;}
    return !strcmp(extension,".xbat")?9199:!strcmp(extension,".kbat")?17559:0;
}
static const char* PeerSlopThemeExtension(unsigned version){return version==17559?"kbat":"xbat";}
