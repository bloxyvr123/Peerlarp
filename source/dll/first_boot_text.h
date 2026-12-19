#pragma once
#include "first_boot_page_count.h"
static const wchar_t PeerSlopIntroTitle[]=L"Welcome to Peerlarp";
// Keep every word and the system dialog's normal font. One Q&A per page
// leaves room for the navigation controls without clipping the recovery text.
static const wchar_t* const PeerSlopIntroPages[]={
L"Welcome to Peerlarp!\n\n"
L"Your console is now softmodded. Please read every page with Next before you select Close - these answers explain how to use Peerlarp, how to recover from common problems, and which changes can damage your console.\n\n"
L"Peerlarp is for homebrew and software you own. It is not for piracy.",
L"Where are the softmod settings?\n\n"
L"Open the included DashLaunch application and choose Peerlarp Settings. Your plugin and dashboard choices are saved in launch.ini.",
L"How do I open DashLaunch?\n\n"
L"You need a file explorer or launcher. Add one with Homebrew Extras (see the next page), or use the installer build that includes XeXMenu. Then open DashLaunch.xex in the DashLaunch folder on your HDD.",
L"Adding homebrew (Homebrew Extras)\n\n"
L"To add legal homebrew you already have - a file explorer, a dashboard, an emulator, a media player - put it in a HomebrewExtras folder on a USB drive, then open DashLaunch, choose Peerlarp Settings, and select Install Homebrew Extras. Peerlarp copies what you pick to the HDD.\n\n"
L"Peerlarp does not download or include any homebrew. Use only software you are allowed to run.",
L"What if my console boot-loops, freezes, or has a bad plugin?\n\n"
L"Use the console's physical Sync button, not the controller:\n"
L"- Sync + Power: start in stock Retail Mode for one boot.\n"
L"- Sync + Eject: start in Recovery Mode, which runs the softmod without your DashLaunch configuration or plugins.",
L"Can I install another version of DashLaunch?\n\n"
L"No. Use only the version included with Peerlarp. Other DashLaunch installers can write to NAND and permanently brick your console.",
L"Should I keep my original system backup?\n\n"
L"Yes. Keep a copy somewhere safe away from the console. Your original backup is what makes recovery or repair possible if anything ever goes wrong.",
L"Where do I set my plugins and default dashboard?\n\n"
L"Open the included DashLaunch application, choose your plugin paths and your default dashboard, then save the configuration to the HDD.\n\n"
L"Tips:\n"
L"- Offline update: put SoftmodData.zip on a USB root, then open DashLaunch.\n"
L"- A launch.ini on USB overrides the one on the HDD, so a bad setting is easy to undo.",
L"About Peerlarp\n\n"
L"Peerlarp is an independent community fork of Peer Slop, which extends Grimdoomer's Peer Pressure softmod.\n"
L"It is not supported or endorsed by DarkLimbo, Grimdoomer, cOz, Microsoft, or the other original contributors.\n"
L"Built on their credited work. For homebrew use only.\n\n"
L"Select Close to finish and start using your console."
};
typedef char PeerSlopIntroTextCountMatches[
    sizeof(PeerSlopIntroPages)/sizeof(PeerSlopIntroPages[0])==PEERSLOP_INTRO_PAGE_COUNT?1:-1];
