#pragma once
#include "first_boot_page_count.h"
static const wchar_t PeerSlopIntroTitle[]=L"First Boot Introduction";
// Keep every word and the system dialog's normal font. One Q&A per page
// leaves room for the navigation controls without clipping the recovery text.
static const wchar_t* const PeerSlopIntroPages[]={
L"Welcome to Peerlarp!\n\n"
L"Please read every Q&A before continuing. These answers explain how to use Peerlarp, recover from common problems, and avoid changes that could damage your console.\n\n"
L"Peerlarp is for homebrew and software you own. It is not for piracy.\n\n"
L"Q. Where are the softmod settings?\n"
L"A. All softmod settings are in the included DashLaunch application.",
L"Q. How do I open DashLaunch?\n"
L"A. The base package does not include a file explorer or launcher. Add legal homebrew through Homebrew Extras (for example XeXMenu), or use the installer build with XeXMenu included. Open DashLaunch.xex in the DashLaunch folder on your HDD.",
L"Q. What if my console boot-loops, freezes at startup, or has a bad plugin?\n"
L"A. Hold the console's Sync button while pressing Power to boot into Retail Mode. To enter Recovery Mode, hold Sync while pressing Eject. Recovery runs the softmod without loading the DashLaunch configuration or plugins.",
L"Q. Can I install another version of DashLaunch?\n"
L"A. Use the included version. Other DashLaunch installers can write to NAND and brick your console.",
L"Q. Should I keep my original system backup?\n"
L"A. Yes. Keep a copy somewhere safe outside the console. Your original backup is important if the console ever needs recovery or repair.",
L"Q. Where do I configure plugins and my default dashboard?\n"
L"A. Open the included DashLaunch application, choose your plugins and default dashboard, then save your configuration to the HDD.",
L"Helpful tips\n"
L"Offline updates: Put SoftmodData.zip in the root of a USB drive, then open the included DashLaunch application.\n"
L"Configuration priority: DashLaunch checks USB drives for launch.ini before checking the HDD.\n"
L"Recovery priority: Recovery looks for valid softmod files on USB before using the console's HDD.",
L"About this project\n"
L"Peerlarp is an independent community fork of Peer Slop, which extends Grimdoomer's Peer Pressure softmod.\n"
L"It is not supported or endorsed by DarkLimbo, Grimdoomer, cOz, Microsoft, or the other original contributors.\n"
L"Built on work by Grimdoomer, cOz, DarkLimbo, and other credited contributors. For homebrew use only."
};
typedef char PeerSlopIntroTextCountMatches[
    sizeof(PeerSlopIntroPages)/sizeof(PeerSlopIntroPages[0])==PEERSLOP_INTRO_PAGE_COUNT?1:-1];
