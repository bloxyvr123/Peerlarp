#pragma once
#include "first_boot_page_count.h"
// Persistent acknowledgement is independent of the per-power-cycle startup
// flag. Updates may restore the pending file, but must retain acknowledgement.
static int PeerSlopIntroNeeded(int pending,int acknowledged,int bypass)
{
    return pending&&!acknowledged&&!bypass;
}

// Navigation never acknowledges the introduction. Only Close on the final
// page may commit the first-boot flag and release plugin initialization.
static int PeerSlopIntroButtonEnabled(unsigned page,unsigned button)
{
    if(page>=PEERSLOP_INTRO_PAGE_COUNT)return 0;
    if(button==0)return page<PEERSLOP_INTRO_PAGE_COUNT-1;
    if(button==1)return page>0;
    return button==2&&page==PEERSLOP_INTRO_PAGE_COUNT-1;
}
static unsigned PeerSlopIntroNavigate(unsigned page,unsigned button)
{
    if(!PeerSlopIntroButtonEnabled(page,button))return page;
    if(button==0)return page+1;
    if(button==1)return page-1;
    return page;
}
