#pragma once
#define NOD3D
#include <xtl.h>
#include <vector>
#include <bearssl.h>

extern "C" ULONG DbgPrint(const char*,...);

namespace XHttps {
typedef std::vector<unsigned char> DistinguishedName;
typedef std::vector<br_x509_trust_anchor> TrustAnchors;
extern "C" void AppendDistinguishedName(void* context,const void* bytes,size_t length);
class CertificateStore {
public:
    TrustAnchors anchors;
    CertificateStore();
    ~CertificateStore();
    bool DecodeCertificate(const void* encoded,size_t length,br_x509_trust_anchor* anchor);
    bool LoadCertificate(const char* path);
};
}
