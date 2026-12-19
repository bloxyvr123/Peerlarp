// Shared native update prompt and verified, disk-backed installer staging.
#pragma once
#include <miniz.h>
#include <stdio.h>
#include <vector>
#include "installer_update_protocol.h"
static DWORD PeerSlopUpdateDialog(const wchar_t* message,const wchar_t** buttons,DWORD count)
{
#ifndef PEERSLOP_RELEASE_DLL
    extern DWORD PeerSlopChoose(const wchar_t*,const wchar_t*,const wchar_t**,DWORD,DWORD);
    return PeerSlopChoose(L"PeerSlop Update",message,buttons,count,0);
#else
    MESSAGEBOX_RESULT answer={0};XOVERLAPPED operation={0};
    operation.hEvent=CreateEvent(NULL,FALSE,FALSE,NULL);
    if(!operation.hEvent)return MAXDWORD;
    DWORD status=XShowMessageBoxUI(XUSER_INDEX_ANY,L"PeerSlop",message,count,buttons,0,XMB_NOICON,&answer,&operation);
    typedef DWORD (WINAPI* Input)(DWORD,DWORD,XINPUT_STATE*);
    Input input=(Input)XamProcedure(401);bool dismissed=false;
    if(status==ERROR_IO_PENDING){
        while(WaitForSingleObject(operation.hEvent,20)==WAIT_TIMEOUT){
            for(DWORD user=0;input&&user<4;++user){XINPUT_STATE state={0};
                if(!input(user,1,&state)&&(state.Gamepad.wButtons&(XINPUT_GAMEPAD_B|0x0400))){
                    dismissed=true;XCancelOverlapped(&operation);break;
                }
            }
            if(dismissed)break;
        }
        DWORD transferred=0;status=XGetOverlappedResult(&operation,&transferred,TRUE);
    }
    CloseHandle(operation.hEvent);
    return !dismissed&&status==ERROR_SUCCESS?answer.dwButtonPressed:MAXDWORD;
#endif
}
#include "release_notes.h"
static void PeerSlopUpdateMessage(const wchar_t* message){const wchar_t* buttons[]={L"OK"};PeerSlopUpdateDialog(message,buttons,1);}
static bool PeerSlopAssetUrl(const std::string& url,std::string& host,std::string& path)
{
    if(url.size()>8192||url.compare(0,8,"https://")||url.find_first_of("\r\n\\ #")!=std::string::npos)return false;
    size_t slash=url.find('/',8);if(slash==std::string::npos)return false;
    host=url.substr(8,slash-8);path=url.substr(slash);
    return host=="gitlab.com";
}
// Atomic progress shared by the download worker and the GUI render thread.
// -1: checking/prompt, 0..100: combined download, 101: staging, 102: launch.
static volatile LONG PeerSlopTransferProgress=-1;
LONG PeerSlopUpdateProgress(){return InterlockedCompareExchange(&PeerSlopTransferProgress,0,0);}
static void PeerSlopSetUpdateProgress(LONG value){InterlockedExchange(&PeerSlopTransferProgress,value);}
void PeerSlopResetUpdateProgress(){PeerSlopSetUpdateProgress(-1);}
static DWORD PeerSlopDownloadInstaller(const PeerSlopRelease::Asset& asset,size_t offset=0,size_t total=0)
{
    DWORD mounted=PeerSlopMountUpdateRoot();if(mounted)return mounted;
    typedef int (*Startup)(DWORD,WORD,WSADATA*,DWORD);typedef int (*Cleanup)(DWORD);
    Startup startup=(Startup)XamProcedure(36);Cleanup cleanup=(Cleanup)XamProcedure(2);
    if(!startup||!cleanup)return ERROR_PROC_NOT_FOUND;
    WSADATA wsa;DWORD result=startup(2,MAKEWORD(2,2),&wsa,0x20530800);if(result)return result;
    XHttps::CertificateStore certificates;
    HANDLE output=INVALID_HANDLE_VALUE;std::string url=asset.url;
    do {
        if(!certificates.LoadCertificate("psupdate:\\PeerSlop\\IncludedRootsPEM.txt")||certificates.anchors.empty()){result=0x800b0109;break;}
        CreateDirectoryA("psupdate:\\PeerSlop\\Update",NULL);
        ULARGE_INTEGER freeSpace={0};
        if(!GetDiskFreeSpaceEx("psupdate:\\",&freeSpace,NULL,NULL)||freeSpace.QuadPart<(ULONGLONG)asset.size+128*1024*1024){result=ERROR_DISK_FULL;break;}
        bool complete=false;
        for(unsigned redirect=0;redirect<5;++redirect){
            std::string host,path;if(!PeerSlopAssetUrl(url,host,path)){result=ERROR_INVALID_DATA;break;}
            XHttps::HttpsClient client(&certificates);BYTE entropy[32];XeCryptRandom(entropy,32);
            br_ssl_engine_inject_entropy(&client.client.eng,entropy,32);
            result=client.OpenConnection(host.c_str(),443);if(result)break;
            std::string request="GET "+path+" HTTP/1.0\r\nHost: "+host+"\r\nUser-Agent: PeerSlop/1.0.477\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n";
            if(br_sslio_write_all(&client.io,request.data(),request.size())<0||br_sslio_flush(&client.io)<0){result=ERROR_READ_FAULT;break;}
            std::string headers;char c;
            while(headers.size()<16384&&headers.find("\r\n\r\n")==std::string::npos){if(br_sslio_read(&client.io,&c,1)!=1)break;headers+=c;}
            unsigned status=0;
            if(headers.size()<14||headers.compare(0,7,"HTTP/1.")||headers[8]!=' '||headers.find("\r\n\r\n")==std::string::npos){result=ERROR_INVALID_DATA;break;}
            for(unsigned digit=9;digit<12;++digit){if(headers[digit]<'0'||headers[digit]>'9'){result=ERROR_INVALID_DATA;break;}status=status*10+headers[digit]-'0';}
            if(result)break;
            // Asset bodies exceed the bounded metadata parser. Parse only the
            // header fields here and require an exact unencoded byte count.
            std::string lower=PeerSlopRelease::Lower(headers),location;size_t length=0;bool gotLength=false,invalid=false;
            size_t at=headers.find("\r\n")+2;
            while(at<headers.size()-2){size_t end=headers.find("\r\n",at),colon=headers.find(':',at);
                if(end==std::string::npos||colon>=end){invalid=true;break;}
                std::string key=lower.substr(at,colon-at),value=headers.substr(colon+1,end-colon-1);
                size_t first=value.find_first_not_of(" \t"),last=value.find_last_not_of(" \t");value=first==std::string::npos?"":value.substr(first,last-first+1);
                if(key=="location"){if(!location.empty())invalid=true;location=value;}
                if(key=="transfer-encoding"||(key=="content-encoding"&&PeerSlopRelease::Lower(value)!="identity"))invalid=true;
                if(key=="content-length"){
                    if(gotLength||value.empty()||value.size()>10)invalid=true;
                    for(size_t i=0;i<value.size();++i)if(value[i]<'0'||value[i]>'9')invalid=true;
                    length=strtoul(value.c_str(),NULL,10);gotLength=true;
                }at=end+2;
            }
            if(invalid){result=ERROR_INVALID_DATA;break;}
            if(status==301||status==302||status==303||status==307||status==308){url=location;continue;}
            if(status!=200||!gotLength||length!=asset.size){result=ERROR_INVALID_DATA;break;}
            output=CreateFileA("psupdate:\\PeerSlop\\Update\\installer.pending",GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
            if(output==INVALID_HANDLE_VALUE){result=GetLastError();break;}
            br_sha256_context hash;br_sha256_init(&hash);size_t received=0;
            DWORD started=GetTickCount();
            while(received<length){char bytes[16384];size_t wanted=length-received;if(wanted>sizeof(bytes))wanted=sizeof(bytes);
                int count=br_sslio_read(&client.io,bytes,wanted);DWORD written=0;
                if(count<=0){result=ERROR_READ_FAULT;break;}
                if(!WriteFile(output,bytes,count,&written,NULL)||written!=(DWORD)count){result=ERROR_WRITE_FAULT;break;}
                br_sha256_update(&hash,bytes,count);received+=count;
                PeerSlopSetUpdateProgress((LONG)(((ULONGLONG)offset+received)*100/(total?total:asset.size)));
                if(GetTickCount()-started>30*60*1000){result=WAIT_TIMEOUT;break;}
            }
            if(!FlushFileBuffers(output)&&!result)result=ERROR_WRITE_FAULT;
            CloseHandle(output);output=INVALID_HANDLE_VALUE;
            BYTE digest[32];br_sha256_out(&hash,digest);char hex[65];
            for(unsigned i=0;i<32;++i)sprintf(hex+i*2,"%02x",digest[i]);hex[64]=0;
            if(!result&&(received!=length||PeerSlopRelease::Lower(asset.digest.substr(7))!=hex))result=ERROR_CRC;
            if(!result)complete=true;break;
        }
        if(!complete&&!result)result=ERROR_INVALID_DATA;
    }while(false);
    if(output!=INVALID_HANDLE_VALUE)CloseHandle(output);
    cleanup(2);if(result)DeleteFileA("psupdate:\\PeerSlop\\Update\\installer.pending");return result;
}
static DWORD PeerSlopStageInstaller()
{
    mz_zip_archive zip;memset(&zip,0,sizeof(zip));
    if(!mz_zip_reader_init_file(&zip,"psupdate:\\PeerSlop\\Update\\installer.pending",0))return ERROR_INVALID_DATA;
    if(mz_zip_reader_get_num_files(&zip)>4096){mz_zip_reader_end(&zip);return ERROR_INVALID_DATA;}
    const char* root="psupdate:\\PeerSlop\\Update\\Ready";CreateDirectoryA(root,NULL);
    std::vector<std::string> selected;bool executable=false,data=false;DWORD result=0;ULONGLONG total=0;
    for(mz_uint i=0;i<mz_zip_reader_get_num_files(&zip);++i){mz_zip_archive_file_stat info;
        if(!mz_zip_reader_file_stat(&zip,i,&info)){result=ERROR_INVALID_DATA;break;}
        std::string name=info.m_filename;if(name.compare(0,17,"BadUpdatePayload/"))continue;
        name.erase(0,17);if(name.empty())continue;
        if(name=="."||name==".."||name.find_first_of("/\\:")!=std::string::npos||name.size()>42||info.m_is_directory||info.m_is_encrypted||info.m_uncomp_size>128*1024*1024){result=ERROR_INVALID_DATA;break;}
        std::string lower=PeerSlopRelease::Lower(name);
        for(size_t j=0;j<selected.size();++j)if(selected[j]==lower)result=ERROR_INVALID_DATA;
        if(result)break;selected.push_back(lower);total+=info.m_uncomp_size;
        if(total>128*1024*1024){result=ERROR_INVALID_DATA;break;}
        std::string destination=std::string(root)+"\\"+name;
        if(!mz_zip_reader_extract_to_file(&zip,i,destination.c_str(),0)){result=ERROR_INVALID_DATA;break;}
        if(lower=="default.xex")executable=true;if(lower=="softmoddata.zip")data=true;
    }
    mz_zip_reader_end(&zip);
    if(!result&&(!executable||!data))result=ERROR_FILE_NOT_FOUND;
    return result;
}
static DWORD PeerSlopStageCompactUpdate(const PeerSlopRelease::Asset& launcher,size_t payloadSize)
{
    const char* folder="psupdate:\\PeerSlop\\Update\\Ready";
    const char* payload="psupdate:\\PeerSlop\\Update\\Ready\\SoftmodData.zip";
    const char* marker="psupdate:\\PeerSlop\\Update\\Ready\\UpdatePayload.flag";
    if(!launcher.size||launcher.size>4*1024*1024)return ERROR_INVALID_DATA;
    mz_zip_archive zip;memset(&zip,0,sizeof(zip));
    if(!mz_zip_reader_init_file(&zip,"psupdate:\\PeerSlop\\Update\\installer.pending",0))return ERROR_INVALID_DATA;
    bool valid=mz_zip_reader_get_num_files(&zip)<=4096 &&
        mz_zip_reader_locate_file(&zip,"softmod.manifest",NULL,0)>=0 &&
        mz_zip_reader_locate_file(&zip,"Updater.xex",NULL,0)>=0;
    mz_zip_reader_end(&zip);if(!valid)return ERROR_INVALID_DATA;
    CreateDirectoryA(folder,NULL);DeleteFileA(marker);
    if(!CopyFileA("psupdate:\\PeerSlop\\Update\\installer.pending",payload,FALSE))return GetLastError();
    DWORD result=PeerSlopDownloadInstaller(launcher,payloadSize,payloadSize+launcher.size);if(result)return result;
    PeerSlopSetUpdateProgress(101);
    HANDLE file=CreateFileA("psupdate:\\PeerSlop\\Update\\installer.pending",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
    BYTE magic[4]={0};DWORD count=0;
    valid=file!=INVALID_HANDLE_VALUE && ReadFile(file,magic,4,&count,NULL) && count==4 && !memcmp(magic,"XEX2",4);
    if(file!=INVALID_HANDLE_VALUE)CloseHandle(file);
    if(!valid)return ERROR_INVALID_DATA;
    if(!CopyFileA("psupdate:\\PeerSlop\\Update\\installer.pending","psupdate:\\PeerSlop\\Update\\Ready\\default.xex",FALSE))return GetLastError();
    file=CreateFileA(marker,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return GetLastError();
    valid=WriteFile(file,"verified-payload",16,&count,NULL) && count==16 && FlushFileBuffers(file);
    CloseHandle(file);if(!valid){DeleteFileA(marker);return ERROR_WRITE_FAULT;}
    return ERROR_SUCCESS;
}
static bool PeerSlopIgnoredRelease(const std::string& identity,bool save)
{
    const char* path="psupdate:\\PeerSlop\\UpdateIgnore.txt";DWORD count=0;
    HANDLE file=CreateFileA(path,save?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ,NULL,save?CREATE_ALWAYS:OPEN_EXISTING,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    bool success=false;if(save){success=WriteFile(file,identity.data(),identity.size(),&count,NULL)&&count==identity.size();if(success)success=FlushFileBuffers(file)!=FALSE;}
    else {char bytes[160];success=ReadFile(file,bytes,sizeof(bytes),&count,NULL)&&count==identity.size()&&!memcmp(bytes,identity.data(),count);}
    CloseHandle(file);return success;
}
// Persistent notification preference; explicit manual checks remain available.
bool PeerSlopStartupPromptsDisabled()
{
    if(PeerSlopMountUpdateRoot())return false;
    return GetFileAttributesA("psupdate:\\PeerSlop\\UpdatePrompts.disabled")!=0xffffffffu;
}
DWORD PeerSlopSetStartupPromptsDisabled(bool disabled)
{
    DWORD status=PeerSlopMountUpdateRoot();if(status)return status;
    const char* path="psupdate:\\PeerSlop\\UpdatePrompts.disabled";
    if(!disabled){
        if(DeleteFileA(path))return 0;
        status=GetLastError();return status==ERROR_FILE_NOT_FOUND||status==ERROR_PATH_NOT_FOUND?0:status;
    }
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,0,NULL);
    if(file==INVALID_HANDLE_VALUE)return GetLastError();
    DWORD count=0;bool ok=WriteFile(file,"disabled",8,&count,NULL)&&count==8&&FlushFileBuffers(file);
    CloseHandle(file);return ok?0:ERROR_WRITE_FAULT;
}

#include "usb_update.h"
static DWORD PeerSlopPromptRelease(bool manual)
{
    PeerSlopSetUpdateProgress(103);
    DWORD mounted=PeerSlopMountUpdateRoot();if(mounted)return mounted;
    if(!manual&&PeerSlopStartupPromptsDisabled())return 0;
    DWORD localResult=0;
    if(PeerSlopTryUsbUpdate(manual,localResult))return localResult;
    PeerSlopSetUpdateProgress(105);
    char tag[65];PeerSlopRelease::Asset asset,launcher;DWORD result=PeerSlopFetchMetadata(tag,sizeof(tag),&asset,&launcher);
    if(result){if(manual){wchar_t error[256];swprintf(error,256,L"Could not check PeerSlop GitLab releases (0x%08X). Check the network connection and console date/time.",result);PeerSlopUpdateMessage(error);}return result;}
    if(!strcmp(tag,PEERSLOP_RELEASE_TAG)){if(manual){wchar_t latest[160];swprintf(latest,160,L"Latest PeerSlop release: %S",tag);PeerSlopUpdateMessage(latest);}return 0;}
    std::string identity=std::string(tag)+"\n"+asset.digest;
    if(!manual&&(PeerSlopStartupPromptsDisabled()||PeerSlopIgnoredRelease(identity,false)))return 0;
    wchar_t text[400];swprintf(text,400,L"PeerSlop has an update %S. Would you like to update?\n\nYes downloads and installs the HDD softmod update. Console NAND and SMC are not updated.",tag);
    const wchar_t* buttons[]={L"Yes, update now",L"Maybe later",L"Never ask again"};PeerSlopSetUpdateProgress(106);DWORD choice=PeerSlopUpdateNotesDialog(text,buttons,3,PeerSlopNotesWide(PeerSlopFetchedNotes));
    if(choice==2){DWORD saved=PeerSlopSetStartupPromptsDisabled(true);if(saved)PeerSlopUpdateMessage(L"Could not save your choice. You may be reminded next boot.");return saved;}
    if(choice!=0)return 0;
    typedef void (*Notify)(DWORD,DWORD,ULONGLONG,PWCHAR,void*);Notify notify=(Notify)XamProcedure(656);
    if(notify)notify(3,XUSER_INDEX_ANY,2,L"PeerSlop update downloading. The installer opens when ready.",NULL);
    bool compact=asset.name=="SoftmodData.zip";
    PeerSlopSetUpdateProgress(0);
    result=PeerSlopDownloadInstaller(asset,0,asset.size+(compact?launcher.size:0));
    if(!result){
        if(!compact)PeerSlopSetUpdateProgress(101);
        result=compact?PeerSlopStageCompactUpdate(launcher,asset.size):PeerSlopStageInstaller();
    }
    DeleteFileA("psupdate:\\PeerSlop\\Update\\installer.pending");
    if(result){swprintf(text,400,L"PeerSlop could not prepare the update (0x%08X). The current installation has not been replaced.",result);PeerSlopUpdateMessage(text);return result;}
    PeerSlopUpdateRequest request={PEERSLOP_UPDATE_MAGIC,1,"-update",PEERSLOP_UPDATE_GUARD};
    result=XSetLaunchData(&request,sizeof(request));
    if(result){PeerSlopUpdateMessage(L"Could not prepare the update-only installer launch.");return result;}
    PeerSlopSetUpdateProgress(102);
    // Use XAPI to resolve our private DOS path and prepare the title mount.
    // A raw XAM launch with a native path returned to dash on hardware even
    // though the exact same verified installer opened through XBDM.
    XLaunchNewImage("psupdate:\\PeerSlop\\Update\\Ready\\default.xex",0);
}
