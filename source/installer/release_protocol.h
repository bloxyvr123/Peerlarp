// Bounded HTTP decoding and JSON release metadata. No downloads or executable
// installation are performed by this protocol layer.
#pragma once
#include <string>
#include <cctype>
#include <cstdlib>
namespace PeerSlopRelease {
struct Asset {std::string name,url,digest;size_t size;Asset():size(0){} };
static const size_t Limit=262144;
enum Result { Invalid=-1,Incomplete=0,Complete=1 };
inline std::string Lower(std::string s){for(size_t i=0;i<s.size();++i)s[i]=(char)tolower((unsigned char)s[i]);return s;}
inline bool Size(const std::string& s,unsigned base,size_t& value){
    value=0;if(s.empty())return false;
    for(size_t i=0;i<s.size();++i){unsigned char c=s[i];unsigned n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:255;if(n>=base||value>(Limit-n)/base)return false;value=value*base+n;}
    return true;
}
inline Result DecodeHttp(const std::string& wire,bool eof,std::string& body,unsigned& status){
    body.clear();status=0;if(wire.size()>Limit)return Invalid;
    size_t end=wire.find("\r\n\r\n");if(end==std::string::npos)return wire.size()>16384||eof?Invalid:Incomplete;
    if(end>16384)return Invalid;
    size_t first=wire.find("\r\n");
    if(first==std::string::npos||first<12||wire.compare(0,7,"HTTP/1.")||wire[8]!=' ')return Invalid;
    for(size_t i=9;i<12;++i){if(wire[i]<'0'||wire[i]>'9')return Invalid;status=status*10+wire[i]-'0';}
    bool chunked=false,hasLength=false;size_t length=0,cursor=first+2;
    while(cursor<end){size_t line=wire.find("\r\n",cursor),colon=wire.find(':',cursor);if(line==std::string::npos||colon==std::string::npos||colon>=line)return Invalid;
        std::string name=Lower(wire.substr(cursor,colon-cursor)),value=Lower(wire.substr(colon+1,line-colon-1));
        size_t a=value.find_first_not_of(" \t"),b=value.find_last_not_of(" \t");value=a==std::string::npos?"":value.substr(a,b-a+1);
        if(name=="content-length"){if(hasLength||!Size(value,10,length))return Invalid;hasLength=true;}
        if(name=="transfer-encoding"){if(value!="chunked"||chunked)return Invalid;chunked=true;}
        if(name=="content-encoding"&&value!="identity")return Invalid;
        cursor=line+2;
    }
    cursor=end+4;if(chunked&&hasLength)return Invalid;
    if(chunked){
        for(;;){size_t line=wire.find("\r\n",cursor),size=0;if(line==std::string::npos)return eof?Invalid:Incomplete;
            std::string token=wire.substr(cursor,line-cursor);size_t semicolon=token.find(';');if(semicolon!=std::string::npos)token.resize(semicolon);
            if(!Size(token,16,size)||body.size()+size>Limit)return Invalid;
            cursor=line+2;
            if(!size){if(wire.size()<cursor+2)return eof?Invalid:Incomplete;if(wire.compare(cursor,2,"\r\n")==0)return Complete;return wire.find("\r\n\r\n",cursor)!=std::string::npos?Complete:eof?Invalid:Incomplete;}
            if(wire.size()-cursor<size+2)return eof?Invalid:Incomplete;
            body.append(wire,cursor,size);cursor+=size;if(wire.compare(cursor,2,"\r\n"))return Invalid;cursor+=2;
        }
    }
    if(hasLength){if(wire.size()-cursor<length)return eof?Invalid:Incomplete;body=wire.substr(cursor,length);return Complete;}
    if(!eof)return Incomplete;body=wire.substr(cursor);return Complete;
}
class Json {
    const std::string& text;size_t at;
    Asset installer,payload,launcherAsset;
    void Space(){while(at<text.size()&&(text[at]==' '||text[at]=='\t'||text[at]=='\r'||text[at]=='\n'))++at;}
    bool Take(char c){Space();if(at<text.size()&&text[at]==c){++at;return true;}return false;}
    bool String(std::string* out){
        if(!Take('"'))return false;if(out)out->clear();
        while(at<text.size()) {unsigned char c=text[at++];if(c=='"')return true;if(c<32)return false;
            if(c=='\\'){if(at==text.size())return false;c=text[at++];
                if(c=='u'){if(text.size()-at<4)return false;size_t n;if(!Size(text.substr(at,4),16,n))return false;at+=4;c=n<128?(unsigned char)n:'?';}
                else if(c=='b')c='\b';else if(c=='f')c='\f';else if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';else if(c!='"'&&c!='\\'&&c!='/')return false;
            }
            if(out)out->push_back(c);
        }return false;
    }
    bool Value(unsigned depth){
        Space();if(depth>32||at==text.size())return false;
        if(text[at]=='"')return String(NULL);
        if(Take('{')){if(Take('}'))return true;do{if(!String(NULL)||!Take(':')||!Value(depth+1))return false;}while(Take(','));return Take('}');}
        if(Take('[')){if(Take(']'))return true;do{if(!Value(depth+1))return false;}while(Take(','));return Take(']');}
        const char* literals[]={"true","false","null"};for(unsigned i=0;i<3;++i)if(text.compare(at,std::string(literals[i]).size(),literals[i])==0){at+=std::string(literals[i]).size();return true;}
        size_t begin=at;if(text[at]=='-')++at;if(at==text.size())return false;
        if(text[at]=='0')++at;else {if(text[at]<'1'||text[at]>'9')return false;while(at<text.size()&&isdigit((unsigned char)text[at]))++at;}
        if(at<text.size()&&text[at]=='.'){++at;size_t digits=at;while(at<text.size()&&isdigit((unsigned char)text[at]))++at;if(at==digits)return false;}
        if(at<text.size()&&(text[at]=='e'||text[at]=='E')){++at;if(at<text.size()&&(text[at]=='+'||text[at]=='-'))++at;size_t digits=at;while(at<text.size()&&isdigit((unsigned char)text[at]))++at;if(at==digits)return false;}
        return at>begin;
    }
    bool Assets(){
        if(!Take('['))return false;if(Take(']'))return true;
        do {Asset item;if(!Take('{'))return false;
            if(!Take('}')){do {std::string key;if(!String(&key)||!Take(':'))return false;
                if(key=="name"){if(!item.name.empty()||!String(&item.name))return false;}
                else if(key=="browser_download_url"){if(!item.url.empty()||!String(&item.url))return false;}
                else if(key=="digest"){Space();if(at<text.size()&&text[at]=='n'){if(!Value(1))return false;}else if(!item.digest.empty()||!String(&item.digest))return false;}
                else if(key=="size"){Space();size_t start=at;while(at<text.size()&&isdigit((unsigned char)text[at]))++at;
                    std::string token=text.substr(start,at-start);if(token.empty()||token.size()>10)return false;
                    unsigned long size=strtoul(token.c_str(),NULL,10);if(size>1073741824UL)return false;item.size=size;}
                else if(!Value(2))return false;
            }while(Take(','));if(!Take('}'))return false;}
            if(item.name.size()>14&&item.name.compare(item.name.size()-14,14,"-Installer.zip")==0){if(!installer.name.empty())return false;installer=item;}
            if(item.name=="SoftmodData.zip"){if(!payload.name.empty())return false;payload=item;}
            if(item.name.size()>20&&item.name.compare(item.name.size()-20,20,"-UpdateInstaller.xex")==0){if(!launcherAsset.name.empty())return false;launcherAsset=item;}
        }while(Take(','));return Take(']');
    }
public:
    Json(const std::string& input):text(input),at(0){}
    bool Read(std::string& tag,std::string& url,Asset* asset=NULL,Asset* launcher=NULL,std::string* notes=NULL){
        tag.clear();url.clear();if(notes)notes->clear();bool gotTag=false,gotUrl=false,gotAssets=false;if(text.size()>Limit||!Take('{'))return false;
        if(!Take('}')){do{std::string key;if(!String(&key)||!Take(':'))return false;
            if(key=="tag_name"){if(gotTag||!String(&tag))return false;gotTag=true;}
            else if(key=="html_url"){if(gotUrl||!String(&url))return false;gotUrl=true;}
            else if((key=="body"||key=="description")&&notes){if(!String(notes)||notes->size()>65536)return false;}
            else if(key=="assets"&&asset){if(gotAssets||!Assets())return false;gotAssets=true;}
            else if(!Value(1))return false;
        }while(Take(','));if(!Take('}'))return false;}
        Space();if(at!=text.size()||!gotTag||!gotUrl||tag.empty()||tag.size()>64)return false;
        for(size_t i=0;i<tag.size();++i)if(!isalnum((unsigned char)tag[i])&&tag[i]!='.'&&tag[i]!='-'&&tag[i]!='_')return false;
        if(url!="https://gitlab.com/darkkiritov/peerslop/-/releases/"+tag)return false;
        if(asset){
            if(launcher && !payload.name.empty()){
                Asset pair[2]={payload,launcherAsset};
                if(pair[1].name!="PeerSlop-"+tag+"-UpdateInstaller.xex")return false;
                for(unsigned n=0;n<2;++n){
                    if(!pair[n].size||pair[n].digest.size()!=71||pair[n].digest.compare(0,7,"sha256:"))return false;
                    for(size_t i=7;i<71;++i)if(!isxdigit((unsigned char)pair[n].digest[i]))return false;
                    if(pair[n].url!="https://gitlab.com/darkkiritov/peerslop/-/raw/main/downloads/"+pair[n].name+"?inline=false")return false;
                }
                *asset=payload;*launcher=launcherAsset;return true;
            }
            if(installer.name!="PeerSlop-"+tag+"-Installer.zip"||!installer.size||installer.digest.size()!=71||installer.digest.compare(0,7,"sha256:"))return false;
            for(size_t i=7;i<71;++i)if(!isxdigit((unsigned char)installer.digest[i]))return false;
            if(installer.url!="https://gitlab.com/darkkiritov/peerslop/-/raw/main/downloads/"+installer.name+"?inline=false")return false;
            *asset=installer;
        }return true;
    }
};
}
