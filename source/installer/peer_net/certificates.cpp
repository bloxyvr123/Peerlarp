#include "certificates.h"

namespace XHttps {

extern "C" void AppendDistinguishedName(void* context,const void* bytes,size_t length)
{
    DistinguishedName* name=static_cast<DistinguishedName*>(context);
    const unsigned char* source=static_cast<const unsigned char*>(bytes);
    name->insert(name->end(),source,source+length);
}

CertificateStore::CertificateStore() {}

CertificateStore::~CertificateStore()
{
    DbgPrint("XHttps::CertificateStore::~CertificateStore: free'ing %d certificates\n",anchors.size());
    for(TrustAnchors::iterator it=anchors.begin();it!=anchors.end();++it) {
        if(it->dn.data)free(it->dn.data);
        if(it->pkey.key_type==BR_KEYTYPE_RSA) {
            if(it->pkey.key.rsa.e)free(it->pkey.key.rsa.e);
            if(it->pkey.key.rsa.n)free(it->pkey.key.rsa.n);
        } else if(it->pkey.key_type==BR_KEYTYPE_EC) {
            if(it->pkey.key.ec.q)free(it->pkey.key.ec.q);
        }
    }
}

bool CertificateStore::DecodeCertificate(const void* encoded,size_t length,br_x509_trust_anchor* anchor)
{
    DistinguishedName name;
    br_x509_decoder_context decoder;
    bool success=false;
    memset(anchor,0,sizeof(*anchor));
    br_x509_decoder_init(&decoder,AppendDistinguishedName,&name);
    br_x509_decoder_push(&decoder,encoded,length);
    br_x509_pkey* key=br_x509_decoder_get_pkey(&decoder);
    if(!key) {
        DbgPrint("XHttps::CertificateStore::DecodeCertificate: failed to decode certificate %d\n",br_x509_decoder_last_error(&decoder));
        return false;
    }
    anchor->dn.data=static_cast<unsigned char*>(malloc(name.size()));
    if(!anchor->dn.data)return false;
    memcpy(anchor->dn.data,&name[0],name.size());
    anchor->dn.len=name.size();
    if(br_x509_decoder_isCA(&decoder))anchor->flags|=BR_X509_TA_CA;
    switch(key->key_type) {
    case BR_KEYTYPE_RSA: {
        anchor->pkey.key_type=BR_KEYTYPE_RSA;
        anchor->pkey.key.rsa.elen=key->key.rsa.elen;
        anchor->pkey.key.rsa.nlen=key->key.rsa.nlen;
        anchor->pkey.key.rsa.e=static_cast<unsigned char*>(malloc(key->key.rsa.elen));
        anchor->pkey.key.rsa.n=static_cast<unsigned char*>(malloc(key->key.rsa.nlen));
        if(anchor->pkey.key.rsa.e && anchor->pkey.key.rsa.n) {
            memcpy(anchor->pkey.key.rsa.e,key->key.rsa.e,key->key.rsa.elen);
            memcpy(anchor->pkey.key.rsa.n,key->key.rsa.n,key->key.rsa.nlen);
            success=true;
        }
    break;
    }
    case BR_KEYTYPE_EC: {
        anchor->pkey.key_type=BR_KEYTYPE_EC;
        anchor->pkey.key.ec.qlen=key->key.ec.qlen;
        anchor->pkey.key.ec.curve=key->key.ec.curve;
        anchor->pkey.key.ec.q=static_cast<unsigned char*>(malloc(key->key.ec.qlen));
        if(anchor->pkey.key.ec.q) {
            memcpy(anchor->pkey.key.ec.q,key->key.ec.q,key->key.ec.qlen);
            success=true;
        }
    break;
    }
    default: {
        DbgPrint("XHttps::CertificateStore::DecodeCertificate: unsupported public key %d type in CA\n",key->key_type);
    }
    }
    if(!success) {
        if(anchor->dn.data)free(anchor->dn.data);
        if(anchor->pkey.key_type==BR_KEYTYPE_RSA) {
            if(anchor->pkey.key.rsa.e)free(anchor->pkey.key.rsa.e);
            if(anchor->pkey.key.rsa.n)free(anchor->pkey.key.rsa.n);
        } else if(anchor->pkey.key_type==BR_KEYTYPE_EC) {
            if(anchor->pkey.key.ec.q)free(anchor->pkey.key.ec.q);
        }
    }
    return success;
}

bool CertificateStore::LoadCertificate(const char* path)
{
    bool success=false;
    char name[128]={0};
    int loaded=0;
    DistinguishedName decoded;
    HANDLE file=CreateFile(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE) {
        DbgPrint("XHttps::CertificateStore::LoadCertificate: failed to open '%s' 0x%08x\n",path,GetLastError());
        return false;
    }
    int remaining=GetFileSize(file,NULL);
    unsigned char* data=static_cast<unsigned char*>(malloc(remaining));
    if(!data) {
        DbgPrint("XHttps::CertificateStore::LoadCertificate: failed to allocate %d bytes for certificate data\n",remaining);
    } else {
        DWORD bytes_read;
        if(!ReadFile(file,data,remaining,&bytes_read,NULL)) {
            DbgPrint("XHttps::CertificateStore::LoadCertificate: failed to read '%s' 0x%08x\n",path,GetLastError());
        } else {
            br_pem_decoder_context decoder;
            br_pem_decoder_init(&decoder);
            DWORD started=GetTickCount();
            unsigned char* cursor=data;
            while(remaining>0) {
                decoded.clear();
                size_t consumed=br_pem_decoder_push(&decoder,cursor,remaining);
                cursor+=consumed;
                remaining-=consumed;
                int event=br_pem_decoder_event(&decoder);
                switch(event) {
                case BR_PEM_BEGIN_OBJ: {
                    strncpy(name,br_pem_decoder_name(&decoder),sizeof name);
                    br_pem_decoder_setdest(&decoder,AppendDistinguishedName,&decoded);
                    break;
                }
                case BR_PEM_END_OBJ: {
                    if(strcmp(name,"CERTIFICATE")!=0 && strcmp(name,"X509 CERTIFICATE")!=0) {
                        DbgPrint("XHttps::CertificateStore::LoadCertificate: unsupported certificate type '%s', skipping...\n",name);
                        continue;
                    }
                    br_x509_trust_anchor anchor;
                    if(DecodeCertificate(&decoded[0],decoded.size(),&anchor)==true) {
                        anchors.push_back(anchor);
                        ++loaded;
                    }
                    break;
                }
                case BR_PEM_ERROR: {
                    DbgPrint("XHttps::CertificateStore::LoadCertificate: invalid PEM encoding\n");
                    goto cleanup;
                }
                }
            }
            DbgPrint("XHttps::CertificateStore::LoadCertificate: loaded %d certificates from '%s' (%dms)\n",loaded,path,GetTickCount()-started);
            success=true;
        }
cleanup:
        free(data);
    }
    CloseHandle(file);
    return success;
}
}
