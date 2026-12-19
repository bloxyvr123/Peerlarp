#pragma once
#include "certificates.h"
#include <string>
#ifndef XHTTPS_NETWORK_CALLER
#define XHTTPS_NETWORK_CALLER 2
#endif
#ifndef XHTTPS_RECEIVE_SIZE
#define XHTTPS_RECEIVE_SIZE 512
#endif

namespace XHttps {
class HttpsResponseBuffer;
// The wrapper supplies the BearSSL vtable at offset zero. Its underlying
// minimal validator has the library's native eight-byte alignment.
struct CertificateValidator {
    const br_x509_class* vtable;
    br_x509_minimal_context minimal;
};
class HttpsClient {
public:
    SOCKET socket_handle;
    std::string hostname;
    char receive_buffer[XHTTPS_RECEIVE_SIZE];
    br_ssl_client_context client;
    CertificateValidator validator;
    br_sslio_context io;
    unsigned char tls_buffer[BR_SSL_BUFSIZE_BIDI];
    HttpsClient(CertificateStore* certificates);
    ~HttpsClient();
    void CloseConnection();
    DWORD OpenConnection(const char* host,unsigned short port);
    std::string BuildRequest(const char* method,const char* host,const char* path,const char** headers,DWORD count,bool keep_alive);
    DWORD SubmitGETRequest(const char* url,const char** headers,DWORD count,HttpsResponseBuffer* response,bool keep_alive);
};
}
