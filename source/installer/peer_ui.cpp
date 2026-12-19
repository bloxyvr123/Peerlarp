// Worker-to-XUI rendezvous. XUI objects are touched only by the main timer.
#include <xtl.h>
#include <vector>
#include <string>
static volatile LONG state=0;
static HANDLE answered=NULL;
static std::wstring title,description;
static std::vector<std::wstring> choices;
static DWORD current=0,result=MAXDWORD;
static std::wstring releaseNotes;
void PeerSlopSetReleaseNotes(const wchar_t* text){if(InterlockedCompareExchange(&state,0,0)==0)releaseNotes=text?text:L"";}
const wchar_t* PeerSlopUiReleaseNotes(){return releaseNotes.c_str();}
DWORD PeerSlopChoose(const wchar_t* heading,const wchar_t* body,const wchar_t** labels,DWORD count,DWORD selected)
{
    if(!count||count>256||InterlockedCompareExchange(&state,1,0))return MAXDWORD;
    answered=CreateEvent(NULL,FALSE,FALSE,NULL);
    if(!answered){InterlockedExchange(&state,0);return MAXDWORD;}
    title=heading;description=body;choices.clear();
    for(DWORD i=0;i<count;++i)choices.push_back(labels[i]);
    current=selected<count?selected:0;result=MAXDWORD;
    InterlockedExchange(&state,2);
    WaitForSingleObject(answered,INFINITE);
    DWORD answer=result;CloseHandle(answered);answered=NULL;
    choices.clear();releaseNotes.clear();InterlockedExchange(&state,0);return answer;
}
bool PeerSlopUiTake(){return InterlockedCompareExchange(&state,3,2)==2;}
bool PeerSlopUiActive(){return InterlockedCompareExchange(&state,0,0)==3;}
const wchar_t* PeerSlopUiTitle(){return title.c_str();}
const wchar_t* PeerSlopUiBody(){return description.c_str();}
DWORD PeerSlopUiCount(){return choices.size();}
DWORD PeerSlopUiCurrent(){return current;}
const wchar_t* PeerSlopUiLabel(DWORD index){return choices.at(index).c_str();}
void PeerSlopUiAnswer(DWORD choice)
{
    if(InterlockedCompareExchange(&state,4,3)!=3)return;
    result=choice<choices.size()?choice:MAXDWORD;
    SetEvent(answered);
}
