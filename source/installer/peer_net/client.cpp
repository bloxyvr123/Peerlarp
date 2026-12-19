#include "client.h"
#include "network.h"

namespace XHttps {
extern "C" int HttpsSocketRead(void* context,unsigned char* data,size_t length)
{
    int result=NetDll_recv(XHTTPS_NETWORK_CALLER,(SOCKET)context,(char*)data,length,0);
    return result<=0?-1:result;
}
extern "C" int HttpsSocketWrite(void* context,const unsigned char* data,size_t length)
{
    int result=NetDll_send(XHTTPS_NETWORK_CALLER,(SOCKET)context,(const char*)data,length,0);
    return result<=0?-1:result;
}

HttpsClient::HttpsClient(CertificateStore* certificates)
{
    socket_handle=INVALID_SOCKET;
    memset(&client,0,sizeof(client));
    memset(&validator,0,sizeof(validator));
    memset(&io,0,sizeof(io));
    memset(tls_buffer,0,sizeof(tls_buffer));
    br_ssl_client_init_full(&client,&validator.minimal,&certificates->anchors[0],certificates->anchors.size());
    br_ssl_engine_set_buffer(&client.eng,tls_buffer,sizeof(tls_buffer),1);
}

HttpsClient::~HttpsClient()
{
    if(socket_handle!=INVALID_SOCKET)CloseConnection();
}

void HttpsClient::CloseConnection()
{
    if(socket_handle!=INVALID_SOCKET) {
        NetDll_closesocket(XHTTPS_NETWORK_CALLER,socket_handle);
        socket_handle=INVALID_SOCKET;
        hostname.clear();
    }
}

DWORD HttpsClient::OpenConnection(const char* host,unsigned short port)
{
    DWORD error=0;
    XNDNS* dns=NULL;
    HANDLE event=NULL;
    sockaddr_in address={0};
    DWORD started=GetTickCount();
    socket_handle=NetDll_socket(XHTTPS_NETWORK_CALLER,AF_INET,SOCK_STREAM,IPPROTO_TCP);
    if(socket_handle==INVALID_SOCKET) {
        DbgPrint("XHttps::HttpsClient::OpenConnection: socket failed 0x%08x\n",WSAGetLastError());
        error=1;
    } else {
        BOOL option=TRUE;
        DWORD timeout=5000;
        NetDll_setsockopt(XHTTPS_NETWORK_CALLER,socket_handle,SOL_SOCKET,SO_RCVTIMEO,(const char*)&timeout,sizeof(timeout));
        NetDll_setsockopt(XHTTPS_NETWORK_CALLER,socket_handle,SOL_SOCKET,SO_SNDTIMEO,(const char*)&timeout,sizeof(timeout));
        int result=NetDll_setsockopt(XHTTPS_NETWORK_CALLER,socket_handle,SOL_SOCKET,0x5801,(const char*)&option,sizeof(option));
        if(result!=0) {
            DbgPrint("XHttps::HttpsClient::OpenConnection: setsockopt failed 0x%08x\n",result);
            return 1;
        }
        address.sin_family=AF_INET;
        address.sin_port=port;
        address.sin_addr.s_addr=inet_addr(host);
        if(address.sin_addr.s_addr==INADDR_NONE) {
            event=CreateEvent(NULL,FALSE,FALSE,NULL);
            result=NetDll_XNetDnsLookup(XHTTPS_NETWORK_CALLER,host,event,&dns);
            if(result!=0) {
lookup_failed:
                DbgPrint("XHttps::HttpsClient::OpenConnection: XNetDnsLookup failed 0x%08x\n",result);
                error=2;
            } else {
                if(dns->iStatus==WSAEINPROGRESS && WaitForSingleObject(event,5000)!=WAIT_OBJECT_0){error=WAIT_TIMEOUT;goto cleanup;}
                if(dns->iStatus!=0) {
                    result=0;
                    goto lookup_failed;
                }
                bool connected=false;
                for(UINT i=0;i<dns->cina;++i) {
                    address.sin_addr=dns->aina[i];
                    if(NetDll_connect(XHTTPS_NETWORK_CALLER,socket_handle,(sockaddr*)&address,sizeof(address))==0) {
                        connected=true;
                        break;
                    }
                }
                if(connected)goto connected;
                DbgPrint("XHttps::HttpsClient::OpenConnection: failed to connect to '%s'\n",host);
                error=3;
            }
        } else {
            result=NetDll_connect(XHTTPS_NETWORK_CALLER,socket_handle,(sockaddr*)&address,sizeof(address));
            if(result!=0) {
                DbgPrint("XHttps::HttpsClient::OpenConnection: connect failed 0x%08x\n",result);
                error=3;
            } else {
connected:
                DbgPrint("XHttps::HttpsClient::OpenConnection: DNS time %d ms\n",GetTickCount()-started);
                br_ssl_client_reset(&client,host,0);
                br_sslio_init(&io,&client.eng,HttpsSocketRead,(void*)socket_handle,HttpsSocketWrite,(void*)socket_handle);
                hostname=host;
                goto cleanup;
            }
        }
    }
    if(socket_handle!=INVALID_SOCKET) {
        NetDll_closesocket(XHTTPS_NETWORK_CALLER,socket_handle);
        socket_handle=INVALID_SOCKET;
    }
cleanup:
    if(event)CloseHandle(event);
    if(dns)NetDll_XNetDnsRelease(XHTTPS_NETWORK_CALLER,dns);
    return error;
}
}
