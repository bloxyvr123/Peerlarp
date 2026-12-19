#pragma once
#include <xtl.h>

// The softmod calls the system networking exports directly with a caller ID.
// Public XDK socket declarations omit this leading selector and are not the
// same imported ABI. The remaining arguments use the SDK's public types.
extern "C" {
SOCKET NetDll_socket(DWORD caller,int af,int type,int protocol);
int NetDll_recv(DWORD caller,SOCKET socket,char* buffer,int length,int flags);
int NetDll_send(DWORD caller,SOCKET socket,const char* buffer,int length,int flags);
int NetDll_closesocket(DWORD caller,SOCKET socket);
int NetDll_setsockopt(DWORD caller,SOCKET socket,int level,int option,const char* value,int size);
int NetDll_connect(DWORD caller,SOCKET socket,const sockaddr* address,int length);
int NetDll_XNetDnsLookup(DWORD caller,const char* host,HANDLE event,XNDNS** result);
int NetDll_XNetDnsRelease(DWORD caller,XNDNS* dns);
}
