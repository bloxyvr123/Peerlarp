#pragma once
// Local packages use the same envelope/manifest checks as the installer.
static DWORD PeerSlopUsbWord(const BYTE* p){return ((DWORD)p[0]<<24)|((DWORD)p[1]<<16)|((DWORD)p[2]<<8)|p[3];}
static bool PeerSlopUsbEnvelope(const char* path,BYTE digest[20],DWORD& version)
{
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    BYTE header[24];DWORD n=0;bool ok=ReadFile(file,header,24,&n,NULL)&&n==24;
    DWORD size=GetFileSize(file,NULL);
    ok=ok&&size>=24&&size<=128*1024*1024;
    br_sha1_context hash;br_sha1_init(&hash);
    if(ok){version=PeerSlopUsbWord(header+20);br_sha1_update(&hash,header+20,4);}
    BYTE buffer[16384];DWORD received=24;
    while(ok&&received<size){
        DWORD want=size-received;if(want>sizeof(buffer))want=sizeof(buffer);
        ok=ReadFile(file,buffer,want,&n,NULL)&&n==want;
        if(ok){br_sha1_update(&hash,buffer,n);received+=n;}
    }
    CloseHandle(file);br_sha1_out(&hash,digest);
    return ok&&!memcmp(digest,header,20);
}
static bool PeerSlopUsbManifest(mz_zip_archive& zip,DWORD version,const char* member,BYTE expected[20])
{
    mz_zip_archive_file_stat stat;int index=mz_zip_reader_locate_file(&zip,"softmod.manifest",NULL,0);
    if(index<0||!mz_zip_reader_file_stat(&zip,index,&stat)||stat.m_uncomp_size<48||stat.m_uncomp_size>1024*1024)return false;
    size_t size=0;BYTE* bytes=(BYTE*)mz_zip_reader_extract_to_heap(&zip,index,&size,0);
    if(!bytes)return false;
    if(size<48){free(bytes);return false;}
    BYTE hash[20];br_sha1_context sha;br_sha1_init(&sha);br_sha1_update(&sha,bytes+28,size-28);br_sha1_out(&sha,hash);
    bool ok=size>=48&&!memcmp(bytes,"XBPP",4)&&PeerSlopUsbWord(bytes+4)==size&&
        !memcmp(bytes+8,hash,20)&&PeerSlopUsbWord(bytes+36)==version&&PeerSlopUsbWord(bytes+40)==48;
    DWORD count=ok?PeerSlopUsbWord(bytes+44):0;size_t at=48;bool found=false;
    if(count>4096)ok=false;
    for(DWORD i=0;ok&&i<count;++i){
        if(at+25>size){ok=false;break;}
        unsigned length=bytes[at+24];size_t end=at+25+length;
        if(end>size||(end&3)){ok=false;break;}
        const char* name=(const char*)bytes+at+25;const char* zero=(const char*)memchr(name,0,length);
        if(!zero){ok=false;break;}
        for(const char* p=zero;p<(const char*)bytes+end;++p)if(*p)ok=false;
        std::string normalized(name);for(size_t j=0;j<normalized.size();++j)if(normalized[j]=='\\')normalized[j]='/';
        if(normalized==member){memcpy(expected,bytes+at,20);found=true;}
        at=end;
    }
    free(bytes);return ok&&at==size&&found;
}
static bool PeerSlopUsbLauncher(const char* payload,DWORD version,const char* output)
{
    mz_zip_archive zip;memset(&zip,0,sizeof(zip));
    if(!mz_zip_reader_init_file(&zip,payload,0))return false;
    const char* member="PeerSlop/PeerSlop/Recovery/default.xex";
    BYTE expected[20];bool ok=mz_zip_reader_get_num_files(&zip)<=4096&&PeerSlopUsbManifest(zip,version,member,expected);
    int index=ok?mz_zip_reader_locate_file(&zip,member,NULL,0):-1;mz_zip_archive_file_stat stat;
    ok=ok&&index>=0&&mz_zip_reader_file_stat(&zip,index,&stat)&&stat.m_uncomp_size>=4&&stat.m_uncomp_size<=4*1024*1024;
    size_t size=0;BYTE* bytes=ok?(BYTE*)mz_zip_reader_extract_to_heap(&zip,index,&size,0):NULL;
    if(bytes){
        BYTE hash[20];br_sha1_context sha;br_sha1_init(&sha);br_sha1_update(&sha,bytes,size);br_sha1_out(&sha,hash);
        ok=size>=4&&!memcmp(bytes,"XEX2",4)&&!memcmp(hash,expected,20);
        if(ok&&output){
            HANDLE file=CreateFileA(output,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);DWORD written=0;
            ok=file!=INVALID_HANDLE_VALUE;
            if(ok){ok=WriteFile(file,bytes,(DWORD)size,&written,NULL)&&written==size&&FlushFileBuffers(file);CloseHandle(file);}
        }
        free(bytes);
    }else ok=false;
    mz_zip_reader_end(&zip);return ok;
}
static bool PeerSlopTryUsbUpdate(bool manual,DWORD& result)
{
    struct Ansi {USHORT length,maximum;char* buffer;};
    typedef LONG (*Init)(Ansi*,const char*);typedef LONG (*Create)(Ansi*,Ansi*);typedef LONG (*Remove)(Ansi*);
    HANDLE kernel=NULL;Init init=NULL;Create create=NULL;Remove remove=NULL;
    if(XexGetModuleHandle("xboxkrnl.exe",&kernel)<0)return false;
    XexGetProcedureAddress(kernel,300,(void**)&init);XexGetProcedureAddress(kernel,259,(void**)&create);XexGetProcedureAddress(kernel,260,(void**)&remove);
    if(!init||!create||!remove)return false;
    Ansi link,device;init(&link,"\\??\\psusbupdate:");
    const char* devices[]={"\\Device\\Mass0","\\Device\\Mass1","\\Device\\Mass2"};
    const char* paths[]={"psusbupdate:\\BadUpdatePayload\\SoftmodData.zip","psusbupdate:\\SoftmodData.zip"};
    for(unsigned drive=0;drive<3;++drive){
        remove(&link);init(&device,devices[drive]);if(create(&link,&device)<0)continue;
        for(unsigned candidate=0;candidate<2;++candidate){
            BYTE digest[20];DWORD version=0;
            if(!PeerSlopUsbEnvelope(paths[candidate],digest,version)||!PeerSlopUsbLauncher(paths[candidate],version,NULL))continue;
            // This is an offered local package, not an assertion it is newer:
            // historical manifests do not encode the release's -N suffix.
            wchar_t text[384];swprintf(text,384,L"USB update package found (v%u.%u.%u). Install it now?\n\nThe HDD update will be installed without downloading it.",version>>24,(version>>16)&255,version&65535);
            const wchar_t* buttons[]={L"Yes, update now",L"Maybe later",L"Never ask again"};
            PeerSlopSetUpdateProgress(106);
            DWORD choice=PeerSlopUpdateNotesDialog(text,buttons,3,PeerSlopPackageNotes(paths[candidate]));result=0;
            if(choice==2)result=PeerSlopSetStartupPromptsDisabled(true);
            if(choice!=0){remove(&link);return true;}
            const char* folder="psupdate:\\PeerSlop\\Update\\Ready";
            const char* payload="psupdate:\\PeerSlop\\Update\\Ready\\SoftmodData.zip";
            const char* marker="psupdate:\\PeerSlop\\Update\\Ready\\UpdatePayload.flag";
            CreateDirectoryA("psupdate:\\PeerSlop\\Update",NULL);CreateDirectoryA(folder,NULL);DeleteFileA(marker);
            PeerSlopSetUpdateProgress(104);
            if(!CopyFileA(paths[candidate],payload,FALSE))result=GetLastError();
            BYTE copied[20];DWORD copiedVersion=0;
            if(!result&&(!PeerSlopUsbEnvelope(payload,copied,copiedVersion)||memcmp(copied,digest,20)||copiedVersion!=version||
                !PeerSlopUsbLauncher(payload,version,"psupdate:\\PeerSlop\\Update\\Ready\\default.xex")))result=ERROR_INVALID_DATA;
            remove(&link);
            if(!result){
                HANDLE flag=CreateFileA(marker,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);DWORD written=0;
                if(flag==INVALID_HANDLE_VALUE)result=GetLastError();
                else {if(!WriteFile(flag,"verified-payload",16,&written,NULL)||written!=16||!FlushFileBuffers(flag))result=ERROR_WRITE_FAULT;CloseHandle(flag);}
            }
            if(result){PeerSlopUpdateMessage(L"Could not prepare the USB update. No update was installed.");return true;}
            PeerSlopUpdateRequest request={PEERSLOP_UPDATE_MAGIC,1,"-update",PEERSLOP_UPDATE_GUARD};
            result=XSetLaunchData(&request,sizeof(request));
            if(!result){PeerSlopSetUpdateProgress(102);XLaunchNewImage("psupdate:\\PeerSlop\\Update\\Ready\\default.xex",0);}
            return true;
        }
    }
    remove(&link);return false;
}
