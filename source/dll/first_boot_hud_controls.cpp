// Narrow native-HUD adapter. Uses XAM's XUI instance, never a second renderer.
// Ordinals and enable-state messages are corroborated by xkelib and XDK headers.
#include <xtl.h>
#include <stdio.h>
#include <wchar.h>
#include <xui.h>
#include "xkelib.h"
extern "C" {
#include "utility.h"
DWORD relinkGPLR(int,PDWORD,PDWORD);
}
#include "first_boot_policy.h"
#include "first_boot_text.h"

typedef HRESULT (APIENTRY *SceneCreate)(LPCWSTR,LPCWSTR,void*,HXUIOBJ*);
typedef HRESULT (APIENTRY *BeginRender)(HXUIOBJ,XUIMessageRender*,XUIRenderStruct*);
typedef HRESULT (APIENTRY *SendMessage)(HXUIOBJ,XUIMessage*);
typedef HRESULT (APIENTRY *GetObject)(HXUIOBJ,HXUIOBJ*);
typedef HXUIOBJ (APIENTRY *GetOuter)(HXUIOBJ);
typedef HRESULT (APIENTRY *GetId)(HXUIOBJ,LPCWSTR*);
typedef HRESULT (APIENTRY *PropertyId)(HXUIOBJ,LPCWSTR,DWORD*);
typedef HRESULT (APIENTRY *PropertyGet)(HXUIOBJ,DWORD,DWORD,XUIElementPropVal*);
typedef void (APIENTRY *PropertyValue)(XUIElementPropVal*);
typedef HXUICLASS (APIENTRY *FindClass)(LPCWSTR);
typedef HXUIOBJ (APIENTRY *CastObject)(HXUIOBJ,HXUICLASS);
static SceneCreate realScene;
static BeginRender realRender;
static SendMessage sendMessage;
static GetObject firstChild,nextSibling,parent;
static GetOuter outer;
static GetId getId;
typedef HRESULT (APIENTRY *ChildById)(HXUIOBJ,LPCWSTR,HXUIOBJ*);
static ChildById childById;static BOOL nativeLayout;
static PropertyId propertyId;static PropertyGet propertyGet;
static PropertyValue propertyConstruct,propertyClear;
static FindClass findClass;static CastObject castObject;
static IMPORT_HOOK_SAVE sceneSave,renderSave;
static HANDLE hudModule;
static volatile LONG active,page,inside,configured;
static volatile LONG scenes,renders,matched,nextStatus,previousStatus,sceneHooked,renderHooked;
static volatile LONG textReplies,labelReplies;
static char ids[64][64];static unsigned idCount;
static PDWORD renderAddress;
static DWORD renderOriginal[4],renderPatched[4],scenePatched[4];
__declspec(naked) static void RenderOriginalStub(void)
{
    __asm {li r3,0x5053;nop;nop;nop;nop;nop;nop;nop;blr}
}

static BOOL Text(HXUIOBJ object,wchar_t* text,unsigned count)
{
    XUIMessage message;XUIMessageGetSourceText data;
    text[0]=0;
    XuiMessageGetSourceText(&message,&data,0,0,FALSE);
    if(SUCCEEDED(sendMessage(outer(object),&message))&&data.szText&&*data.szText){
        wcsncpy_s(text,count,data.szText,_TRUNCATE);
    }else if(propertyId&&propertyGet&&propertyConstruct&&propertyClear){
        DWORD id=0;
        if(SUCCEEDED(propertyId(outer(object),L"Text",&id))){
            // Use XAM's allocator/value lifetime, never the standalone SDK XUI
            // constructor/destructor against the running system UI instance.
            DWORD storage[8]={0};XUIElementPropVal* value=(XUIElementPropVal*)storage;
            propertyConstruct(value);
            if(SUCCEEDED(propertyGet(outer(object),id,0,value))&&value->type==XUI_EPT_STRING&&value->szVal)
                wcsncpy_s(text,count,value->szVal,_TRUNCATE);
            propertyClear(value);
        }
    }
    if(text[0])InterlockedIncrement(&textReplies);
    return text[0]!=0;
}
static HXUIOBJ Button(HXUIOBJ object)
{
    HXUICLASS button=findClass?findClass(L"XuiButton"):NULL;
    HXUICLASS item=findClass?findClass(L"XuiListItem"):NULL;
    for(unsigned i=0;i<8&&object;++i){
        if(castObject&&((button&&castObject(object,button))||(item&&castObject(object,item))))return outer(object);
        HXUIOBJ up=NULL;if(FAILED(parent(object,&up))||up==object)break;object=up;
    }
    return NULL;
}
struct Buttons {HXUIOBJ next,previous;unsigned visited;};
static void Find(HXUIOBJ object,Buttons& result,unsigned depth)
{
    if(!object||depth>12||result.visited++>=192)return;
    wchar_t text[256];
    if(Text(object,text,256)){
        if(!wcscmp(text,L"Next page"))result.next=Button(object);
        else if(!wcscmp(text,L"Previous page"))result.previous=Button(object);
    }
    HXUIOBJ child=NULL;
    if(SUCCEEDED(firstChild(object,&child))){
        while(child&&result.visited<192){
            Find(child,result,depth+1);
            HXUIOBJ next=NULL;if(FAILED(nextSibling(child,&next))||next==child)break;child=next;
        }
    }
}
static HRESULT Enable(HXUIOBJ object,BOOL enabled)
{
    XUIMessage message;XUIMessageEnableState data;
    XuiMessageSetEnablestate(&message,&data,enabled);
    return sendMessage(object,&message);
}
static void Apply(HXUIOBJ root)
{
    if(!active||configured||!root||!sendMessage||InterlockedCompareExchange(&inside,1,0))return;
    __try {
        Buttons buttons={0};Find(root,buttons,0);
        // Both exact labels must occur in the same subtree. Never modify a
        // generic Close/OK button, another app's dialog, or Guide navigation.
        if(buttons.next&&buttons.previous){
            InterlockedIncrement(&matched);
            nextStatus=Enable(buttons.next,PeerSlopIntroButtonEnabled(page,0));
            previousStatus=Enable(buttons.previous,PeerSlopIntroButtonEnabled(page,1));
            if(SUCCEEDED(nextStatus)&&SUCCEEDED(previousStatus))InterlockedExchange(&configured,TRUE);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {nextStatus=GetExceptionCode();}
    InterlockedExchange(&inside,0);
}
// Kernel 17559 native message-box ownership was traced from export 745 to
// 81694058. That path publishes its scene at 81A9DE6C and looks up Button0/1
// with export 810. Read it only on the UI render thread during our own dialog.

static volatile LONG persistent;
static HXUIOBJ persistentRoot,persistentNext,persistentPrevious,persistentClose,persistentBody;
static SendMessage realBubble;
static PDWORD bubbleAddress;
static DWORD bubbleOriginal[4],bubblePatched[4];
static volatile LONG bubbleHooked,pageChanges;
static HRESULT (APIENTRY *setFocus)(HXUIOBJ);
__declspec(naked) static void BubbleOriginalStub(void)
{
    __asm {li r3,0x5054;nop;nop;nop;nop;nop;nop;nop;blr}
}
static HRESULT PersistentText(HXUIOBJ object,LPCWSTR text)
{
    XUIMessage message;XUIMessageSetSourceText data;
    XuiMessageSetSourceText(&message,&data,0,0,FALSE,text);
    return sendMessage(outer(object),&message);
}
static BOOL PersistentApply(HXUIOBJ root)
{
    HXUIOBJ next=NULL,previous=NULL,close=NULL,body=NULL;
    wchar_t a[32],b[32],c[32];
    if(!persistent || !root || !childById)return FALSE;
    if(FAILED(childById(root,L"Button0",&next))||FAILED(childById(root,L"Button1",&previous))||
       FAILED(childById(root,L"Button2",&close))||FAILED(childById(root,L"MessageText",&body))||
       !next||!previous||!close||!body)return FALSE;
    if(!Text(next,a,32)||!Text(previous,b,32)||!Text(close,c,32)||
       wcscmp(a,L"Next page")||wcscmp(b,L"Previous page")||wcscmp(c,L"Close"))return FALSE;
    if(page<0||page>=PEERSLOP_INTRO_PAGE_COUNT)return FALSE;
    static wchar_t pageTitle[96];
    swprintf_s(pageTitle,96,L"%s (%lu/%u)",PeerSlopIntroTitle,(DWORD)page+1,PEERSLOP_INTRO_PAGE_COUNT);
    PersistentText(root,pageTitle);
    if(FAILED(PersistentText(body,PeerSlopIntroPages[page])))return FALSE;
    nextStatus=Enable(next,PeerSlopIntroButtonEnabled(page,0));
    previousStatus=Enable(previous,PeerSlopIntroButtonEnabled(page,1));
    Enable(close,page==PEERSLOP_INTRO_PAGE_COUNT-1);
    XUIMessage message;XUIMessageShowstate show;
    XuiMessageSetShowstate(&message,&show,page==PEERSLOP_INTRO_PAGE_COUNT-1);
    sendMessage(close,&message);
    persistentRoot=root;persistentNext=outer(next);persistentPrevious=outer(previous);
    persistentClose=outer(close);persistentBody=body;
    InterlockedIncrement(&matched);
    InterlockedExchange(&configured,SUCCEEDED(nextStatus)&&SUCCEEDED(previousStatus));
    return configured!=0;
}
static HRESULT APIENTRY BubbleHook(HXUIOBJ object,XUIMessage* message)
{
    if(persistent&&active&&persistentRoot&&message&&message->dwMessage==XM_NOTIFY&&message->pvData){
        XUINotify* notification=(XUINotify*)message->pvData;
        if(notification->dwNotify==XN_PRESS){
            HXUIOBJ source=notification->hObjSource;
            if(source)source=outer(source);
            LONG action=source==persistentNext?0:source==persistentPrevious?1:source==persistentClose?2:-1;
            if(action>=0){
                // Only our exact, validated introduction controls are handled.
                // Close is passed to the original native completion callback.
                if(action==2&&page==PEERSLOP_INTRO_PAGE_COUNT-1)return realBubble(object,message);
                message->bHandled=TRUE;
                if(action<2&&PeerSlopIntroButtonEnabled(page,action)){
                    InterlockedExchange(&page,PeerSlopIntroNavigate(page,action));
                    InterlockedExchange(&configured,FALSE);
                    if(PersistentApply(persistentRoot)&&setFocus)
                        setFocus(page==PEERSLOP_INTRO_PAGE_COUNT-1?persistentClose:persistentNext);
                    InterlockedIncrement(&pageChanges);
                }
                return S_OK;
            }
        }
    }
    return realBubble(object,message);
}
static void InstallPersistentHook(void)
{
    bubbleAddress=(PDWORD)resolveFunct("xam.xex",802);
    setFocus=(HRESULT(APIENTRY*)(HXUIOBJ))resolveFunct("xam.xex",823);
    static const DWORD expected[]={0x7d8802a6,0x4bf79629,0x9421ff80,0x7c9b2378};
    if((DWORD)bubbleAddress!=0x817b3d98 || memcmp(bubbleAddress,expected,sizeof(expected)))return;
    if(!relinkGPLR(bubbleAddress[1]&~0x48000003,((PDWORD)BubbleOriginalStub)+4,bubbleAddress+1))return;
    realBubble=(SendMessage)BubbleOriginalStub;
    hookFunctionStart(bubbleAddress,(PDWORD)BubbleOriginalStub,bubbleOriginal,(DWORD)BubbleHook);
    memcpy(bubblePatched,bubbleAddress,sizeof(bubblePatched));bubbleHooked=2;
}
extern "C" BOOL PeerSlopIntroPersistentEnable(BOOL enabled)
{
    persistentRoot=persistentNext=persistentPrevious=persistentClose=persistentBody=NULL;
    InterlockedExchange(&persistent,enabled&&bubbleHooked==2);
    return persistent!=0;
}
extern "C" DWORD PeerSlopIntroPersistentPage(void){return (DWORD)page;}
static void ApplyNativeDialog(void)
{
    if(!nativeLayout||!active||configured||!childById)return;
    __try {
        HXUIOBJ root=*(HXUIOBJ volatile*)0x81A9DE6C;
        HXUIOBJ next=NULL,previous=NULL;
        if(!root||FAILED(childById(root,L"Button0",&next))||
           FAILED(childById(root,L"Button1",&previous))||!next||!previous)return;
        wchar_t a[256],b[256];
        if(!Text(next,a,256)||!Text(previous,b,256)||
           wcscmp(a,L"Next page")||wcscmp(b,L"Previous page"))return;
        if(persistent && PersistentApply(root))return;
        InterlockedIncrement(&matched);
        nextStatus=Enable(next,PeerSlopIntroButtonEnabled(page,0));
        previousStatus=Enable(previous,PeerSlopIntroButtonEnabled(page,1));
        if(SUCCEEDED(nextStatus)&&SUCCEEDED(previousStatus))InterlockedExchange(&configured,TRUE);
    } __except(EXCEPTION_EXECUTE_HANDLER) {nextStatus=GetExceptionCode();}
}
static HRESULT APIENTRY SceneHook(LPCWSTR base,LPCWSTR name,void* data,HXUIOBJ* scene)
{
    HRESULT status=realScene(base,name,data,scene);
    if(active&&SUCCEEDED(status)&&scene&&*scene){InterlockedIncrement(&scenes);Apply(*scene);}
    return status;
}
static HRESULT APIENTRY RenderHook(HXUIOBJ object,XUIMessageRender* data,XUIRenderStruct* render)
{
    HRESULT status=realRender(object,data,render);
    if(active&&!configured&&SUCCEEDED(status)&&!inside){
        InterlockedIncrement(&renders);
        ApplyNativeDialog();
        // Only examine ancestors when this object carries one of our labels.
        wchar_t text[256];
        if(Text(object,text,256)&&(!wcscmp(text,L"Next page")||!wcscmp(text,L"Previous page"))){
            InterlockedIncrement(&labelReplies);
            HXUIOBJ root=object;
            for(unsigned i=0;i<5&&root&&!configured;++i){Apply(root);HXUIOBJ up=NULL;if(FAILED(parent(root,&up))||up==root)break;root=up;}
        }
        if(getId&&idCount<64){
            LPCWSTR id=NULL;
            if(SUCCEEDED(getId(object,&id))&&id&&
               (wcsstr(id,L"utton")||wcsstr(id,L"essage")||wcsstr(id,L"ext"))){
                char name[64];unsigned n=0;
                for(;n<63&&id[n];++n)name[n]=id[n]<128?(char)id[n]:'?';name[n]=0;
                BOOL known=FALSE;for(unsigned j=0;j<idCount;++j)if(!strcmp(ids[j],name))known=TRUE;
                if(!known)strcpy_s(ids[idCount++],64,name);
            }
        }
    }
    return status;
}
extern "C" void PeerSlopIntroHudLoaded(const char* path,HANDLE module)
{
    const char* leaf=path?strrchr(path,'\\'):NULL;leaf=leaf?leaf+1:path;
    if(!leaf||_stricmp(leaf,"hud.xex")||!module||module==hudModule)return;
    realScene=(SceneCreate)resolveFunct("xam.xex",855);
    realRender=(BeginRender)resolveFunct("xam.xex",936);
    sendMessage=(SendMessage)resolveFunct("xam.xex",863);
    firstChild=(GetObject)resolveFunct("xam.xex",811);
    nextSibling=(GetObject)resolveFunct("xam.xex",816);
    parent=(GetObject)resolveFunct("xam.xex",817);
    outer=(GetOuter)resolveFunct("xam.xex",831);
    getId=(GetId)resolveFunct("xam.xex",814);
    childById=(ChildById)resolveFunct("xam.xex",810);
    nativeLayout=(DWORD)resolveFunct("xam.xex",745)==0x816CB168 &&
        (DWORD)childById==0x817BD708 && (DWORD)realRender==0x817BE1C8;
    propertyId=(PropertyId)resolveFunct("xam.xex",840);
    propertyGet=(PropertyGet)resolveFunct("xam.xex",839);
    propertyConstruct=(PropertyValue)resolveFunct("xam.xex",889);
    propertyClear=(PropertyValue)resolveFunct("xam.xex",923);
    findClass=(FindClass)resolveFunct("xam.xex",826);
    castObject=(CastObject)resolveFunct("xam.xex",807);
    if(!realScene||!realRender||!sendMessage||!firstChild||!nextSibling||!parent||!outer)return;
    hudModule=module;
    InstallPersistentHook();
    sceneHooked=hookImpStub("hud.xex","xam.xex",855,(DWORD)SceneHook,&sceneSave);
    if(sceneHooked)memcpy(scenePatched,sceneSave.addr,sizeof(scenePatched));
    // HUD's message-box controls render inside XAM, not through a HUD import.
    // The linked reference therefore detours export 936 itself. Refuse an
    // existing branch/detour rather than overwriting another plugin's hook.
    renderAddress=(PDWORD)realRender;
    BOOL relocatable=TRUE;
    for(unsigned i=0;i<4;++i){
        DWORD instruction=renderAddress[i],opcode=instruction>>26;
        if(opcode==16||opcode==19)relocatable=FALSE;
        if(opcode==18){
            // The existing trampoline relocates only known register-save BLs.
            // Reject every other branch instead of copying a PC-relative call.
            if((instruction&3)!=1||!relinkGPLR(instruction&~0x48000003,
                ((PDWORD)RenderOriginalStub)+i+3,renderAddress+i))relocatable=FALSE;
        }
    }
    if(relocatable){
        realRender=(BeginRender)RenderOriginalStub;
        hookFunctionStart(renderAddress,(PDWORD)RenderOriginalStub,renderOriginal,(DWORD)RenderHook);
        memcpy(renderPatched,renderAddress,sizeof(renderPatched));renderHooked=2;
    }
}
extern "C" void PeerSlopIntroHudPage(DWORD current,BOOL visible)
{
    InterlockedExchange(&active,FALSE);InterlockedExchange(&configured,FALSE);
    InterlockedExchange(&page,current);InterlockedExchange(&active,visible);
}
extern "C" void PeerSlopIntroHudStop(void)
{
    InterlockedExchange(&active,FALSE);
    InterlockedExchange(&persistent,FALSE);
    if(bubbleHooked==2&&bubbleAddress&&!memcmp(bubbleAddress,bubblePatched,sizeof(bubblePatched)))unhookFunctionStart(bubbleAddress,bubbleOriginal);
    // Called after the native dialog is dismissed, before user plugins load.
    if(renderHooked==2&&renderAddress&&!memcmp(renderAddress,renderPatched,sizeof(renderPatched)))
        unhookFunctionStart(renderAddress,renderOriginal);
    if(sceneHooked&&GetModuleHandle("hud.xex")==hudModule&&sceneSave.addr&&
       !memcmp(sceneSave.addr,scenePatched,sizeof(scenePatched)))unhookImpStub(&sceneSave);
}
extern "C" void PeerSlopIntroHudReport(void)
{
    // Diagnostic output disabled in release builds.
}
