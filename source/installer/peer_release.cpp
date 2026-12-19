// Read-only, certificate-verified GitLab release checks for Peer Slop.
#include <xtl.h>
#include "peer_net/client.h"
#include "peer_net/network.h"
#include "release_protocol.h"
#include "peer_release_version.h"
#include <string>
extern "C" LONG XexGetModuleHandle(const char*,HANDLE*);
extern "C" LONG XexGetProcedureAddress(HANDLE,DWORD,void**);
extern "C" void XeCryptRandom(BYTE*,DWORD);
static void* XamProcedure(DWORD ordinal)
{
    HANDLE module=NULL;void* procedure=NULL;
    if(XexGetModuleHandle("xam.xex",&module)>=0)XexGetProcedureAddress(module,ordinal,&procedure);
    return procedure;
}

// Friendly Hdd: mappings are owned by the GUI/browser and may be unmounted.
// Use a private native HDD mapping for roots and all updater file operations.
static DWORD PeerSlopMountUpdateRoot()
{
    struct Ansi {USHORT length,maximum;char* buffer;};
    typedef LONG (*Init)(Ansi*,const char*);
    typedef LONG (*Create)(Ansi*,Ansi*);
    HANDLE kernel=NULL;Init init=NULL;Create create=NULL;
    if(XexGetModuleHandle("xboxkrnl.exe",&kernel)<0 ||
       XexGetProcedureAddress(kernel,300,(void**)&init)<0 ||
       XexGetProcedureAddress(kernel,259,(void**)&create)<0 || !init||!create)return ERROR_PROC_NOT_FOUND;
    Ansi link,device;init(&link,"\\??\\psupdate:");
    init(&device,"\\Device\\Harddisk0\\Partition1");
    LONG status=create(&link,&device);
    return status>=0 || (DWORD)status==0xc0000035?ERROR_SUCCESS:(DWORD)status;
}

static std::string PeerSlopFetchedNotes;
static DWORD PeerSlopFetchMetadata(char* tag,DWORD capacity,PeerSlopRelease::Asset* asset,PeerSlopRelease::Asset* launcher=NULL)
{
    DWORD mounted=PeerSlopMountUpdateRoot();if(mounted)return mounted;
    typedef int (*Startup)(DWORD,WORD,WSADATA*,DWORD);
    typedef int (*Cleanup)(DWORD);
    Startup startup=(Startup)XamProcedure(36);Cleanup cleanup=(Cleanup)XamProcedure(2);
    if(!startup||!cleanup)return ERROR_PROC_NOT_FOUND;
    WSADATA wsa;DWORD result=startup(2,MAKEWORD(2,2),&wsa,0x20530800);
    if(result)return result;
    tag[0]=0;PeerSlopFetchedNotes.clear();
    XHttps::CertificateStore* certificates=new XHttps::CertificateStore;
    XHttps::HttpsClient* client=NULL;
    do {
        if(!certificates->LoadCertificate("psupdate:\\PeerSlop\\IncludedRootsPEM.txt")||certificates->anchors.empty()){result=0x800b0109;break;}
        client=new XHttps::HttpsClient(certificates);
        BYTE entropy[32];XeCryptRandom(entropy,sizeof(entropy));
        br_ssl_engine_inject_entropy(&client->client.eng,entropy,sizeof(entropy));
        result=client->OpenConnection("gitlab.com",443);
        if(result)break;
        const char request[]="GET /darkkiritov/peerslop/-/raw/main/update/release.json HTTP/1.0\r\nHost: gitlab.com\r\nUser-Agent: PeerSlop/1.0.477\r\nAccept: application/json\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n";
        if(br_sslio_write_all(&client->io,request,sizeof(request)-1)<0||br_sslio_flush(&client->io)<0){result=0x80072efe;break;}
        std::string wire,body,url,latest;unsigned status=0;DWORD started=GetTickCount();
        PeerSlopRelease::Result decoded=PeerSlopRelease::Incomplete;
        while(decoded==PeerSlopRelease::Incomplete) {
            char buffer[1024];int count=br_sslio_read(&client->io,buffer,sizeof(buffer));
            if(count>0)wire.append(buffer,count);
            decoded=PeerSlopRelease::DecodeHttp(wire,count<=0,body,status);
            if(GetTickCount()-started>15000){result=WAIT_TIMEOUT;break;}
            if(count<=0)break;
        }
        if(result)break;
        if(decoded!=PeerSlopRelease::Complete){result=0x80072efe;break;}
        if(status!=200){result=0x80190000|status;break;}
        PeerSlopRelease::Json json(body);
        if(!json.Read(latest,url,asset,launcher,&PeerSlopFetchedNotes)||latest.size()+1>capacity){result=0x8007000d;break;}
        memcpy(tag,latest.c_str(),latest.size()+1);
    }while(false);
    delete client;delete certificates;
    cleanup(2);
    return result;
}
DWORD PeerSlopFetchRelease(char* tag,DWORD capacity){return PeerSlopFetchMetadata(tag,capacity,NULL);}

#include "peer_update_flow.h"
DWORD PeerSlopRunUpdatePrompt(){return PeerSlopPromptRelease(true);}
DWORD PeerSlopRunAutomaticUpdatePrompt(){return PeerSlopPromptRelease(false);}

#ifdef PEERSLOP_RELEASE_DLL
static bool PeerSlopReleaseKernelValid()
{
    HANDLE module=NULL;USHORT* version=NULL;
    return XexGetModuleHandle("xboxkrnl.exe",&module)>=0 &&
        XexGetProcedureAddress(module,344,(void**)&version)>=0 && version && version[2]==17559;
}
#define PEERSLOP_CONFIG_BUILD_VALID PeerSlopReleaseKernelValid()
#include "peerslop_config_api.h"
#include "startup_update_wait.h"
static volatile LONG PeerSlopStartupCheckStarted=0;
extern "C" DWORD WINAPI PeerSlopCheckNow(void*)
{
    if(InterlockedCompareExchange(&PeerSlopStartupCheckStarted,1,0))return 0;
    if(!PeerSlopWaitForStartupNetwork())return 0;
    return PeerSlopPromptRelease(false);
}
extern "C" BOOL WINAPI DllMain(HANDLE,DWORD reason,void*)
{
    // The runtime worker calls the exported check after XexLoadImage returns.
    // Do not start XAPI threads or network work from the DLL attach callback.
    return TRUE;
}
#endif
