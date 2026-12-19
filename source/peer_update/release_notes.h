#pragma once
// Notes are display-only, bounded UTF-8 text. They are never executed.
static std::wstring PeerSlopNotesWide(const std::string& text)
{
    if(text.empty()||text.size()>65536)return L"Release notes are not available for this package.";
    const char* bytes=text.data();int size=(int)text.size();
    if(size>=3 && (BYTE)bytes[0]==0xef && (BYTE)bytes[1]==0xbb && (BYTE)bytes[2]==0xbf){bytes+=3;size-=3;}
    if(memchr(bytes,0,size))return L"Release notes are not available for this package.";
    int count=MultiByteToWideChar(CP_UTF8,0,bytes,size,NULL,0);
    if(count<=0)return L"Release notes could not be read.";
    std::wstring result(count,L' ');MultiByteToWideChar(CP_UTF8,0,bytes,size,&result[0],count);return result;
}
static std::wstring PeerSlopPackageNotes(const char* path)
{
mz_zip_archive zip;memset(&zip,0,sizeof(zip));std::string text;
    if(mz_zip_reader_init_file(&zip,path,0)){
        const char* names[]={"ChangeLog.txt","CHANGELOG.md","changelog.txt","changelog.md"};
        for(unsigned i=0;i<4;++i){
            int index=mz_zip_reader_locate_file(&zip,names[i],NULL,0);mz_zip_archive_file_stat info;
            if(index<0||!mz_zip_reader_file_stat(&zip,index,&info)||info.m_is_directory||info.m_is_encrypted||info.m_uncomp_size>65536)continue;
            size_t size=0;char* bytes=(char*)mz_zip_reader_extract_to_heap(&zip,index,&size,0);
            if(bytes){text.assign(bytes,size);free(bytes);}break;
        }
        mz_zip_reader_end(&zip);
    }
    return PeerSlopNotesWide(text);
}
static DWORD PeerSlopUpdateNotesDialog(const wchar_t* message,const wchar_t** buttons,DWORD count,const std::wstring& notes)
{
#ifndef PEERSLOP_RELEASE_DLL
    extern void PeerSlopSetReleaseNotes(const wchar_t*);
    PeerSlopSetReleaseNotes(notes.c_str());
#endif
    return PeerSlopUpdateDialog(message,buttons,count);
}
