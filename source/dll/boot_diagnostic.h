/* Logging intentionally removed from this runtime candidate. */
void PeerBootTrace(const char* event,const char* path,DWORD value) {}
#define PeerBootTrace(event,path,value) ((void)0)
#define PeerBootFlush() ((void)0)
