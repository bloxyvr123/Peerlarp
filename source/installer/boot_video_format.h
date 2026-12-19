#pragma once
#include <string.h>
inline unsigned BootVideoLe32(const unsigned char* p){return p[0]|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);}
// ASF container alone is insufficient: the XMedia boot player needs WMV9/VC-1.
inline bool BootVideoSupported(const unsigned char* data,unsigned length){
    const unsigned char asf[]={0x30,0x26,0xb2,0x75,0x8e,0x66,0xcf,0x11,0xa6,0xd9,0,0xaa,0,0x62,0xce,0x6c};
    const unsigned char stream[]={0x91,7,0xdc,0xb7,0xb7,0xa9,0xcf,0x11,0x8e,0xe6,0,0xc0,0x0c,0x20,0x53,0x65};
    const unsigned char video[]={0xc0,0xef,0x19,0xbc,0x4d,0x5b,0xcf,0x11,0xa8,0xfd,0,0x80,0x5f,0x5c,0x44,0x2b};
    if(!data||length<30||memcmp(data,asf,16)||BootVideoLe32(data+20))return false;
    unsigned header=BootVideoLe32(data+16),count=BootVideoLe32(data+24),offset=30;
    if(header>length||header<30||count>128)return false;
    for(unsigned i=0;i<count;++i){
        if(offset>header||header-offset<24)return false;
        const unsigned char* object=data+offset;
        if(BootVideoLe32(object+20))return false;unsigned size=BootVideoLe32(object+16);
        if(size<24||size>header-offset)return false;
        if(!memcmp(object,stream,16)&&size>=118&&!memcmp(object+24,video,16)){
            unsigned typeSize=BootVideoLe32(object+64);
            if(typeSize<51||typeSize>size-78)return false;
            return !memcmp(object+105,"WMV3",4)||!memcmp(object+105,"WVC1",4);
        }
        offset+=size;
    }return false;
}
