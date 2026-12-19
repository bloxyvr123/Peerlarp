#ifndef _XAMHEALTHOOBE_H
#define _XAMHEALTHOOBE_H

void XamOobeHook(void);
void XamOobeUnhook(void);
#endif // _XAMHEALTHOOBE_H

void PeerSlopConfigHook(void);
void PeerSlopConfigShutdown(void);
void PeerSlopConfigModuleLoaded(const char* path,HANDLE module);
