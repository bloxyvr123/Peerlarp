/* Shared by the original hooks and the fallback. Never wait while holding
 * the loader lock: a competing hook returns its original executable path. */
static volatile LONG PeerSlopStartupOwner; /* 0 pending, 1 busy, 2 completed */
static volatile LONG PeerSlopStartupParserBusy;
static volatile LONG PeerSlopBootPluginsAttempted;
static void PeerSlopScheduleReadiness(void);

static BOOL PeerSlopClaimStartup(void)
{
    if(InterlockedCompareExchange(&PeerSlopStartupOwner,1,0)!=0)return FALSE;
    if(InterlockedCompareExchange(&PeerSlopStartupParserBusy,1,0)!=0){
        InterlockedCompareExchange(&PeerSlopStartupOwner,0,1);return FALSE;
    }
    return TRUE;
}
static void PeerSlopReleaseStartup(BOOL completed)
{
    InterlockedExchange(&PeerSlopStartupParserBusy,0);
    if(completed)InterlockedExchange(&PeerSlopStartupOwner,2);
    else InterlockedCompareExchange(&PeerSlopStartupOwner,0,1);
}

static volatile LONG PeerSlopStartupConfigLoaded;
