// Peerlarp Homebrew Extras.
//
// Installs legal homebrew the user supplies themselves from a USB
// "HomebrewExtras" folder described by HomebrewExtras\extras.ini. See
// HOMEBREW-EXTRAS.md for the folder layout and the extras.ini format.
//
// This is a user-populated installer: Peerlarp ships no applications and
// fetches nothing. It copies the files you place on the USB drive to the HDD.
#pragma once
#include <string>

// One installable entry described by a [section] in extras.ini.
struct PeerExtra
{
    std::string name;        // Display label.
    std::string description; // One-line help text.
    std::string source;      // Subfolder of HomebrewExtras\ holding the files.
    std::string destination; // HDD folder under Hdd:\ to copy into.
    std::string launch;      // Entry .xex relative to destination (optional).
    bool enabledByDefault;   // Pre-selects the entry.
    bool setAsDashboard;     // Offer to make it the DashLaunch default dashboard.
};

// Runs the interactive Homebrew Extras install flow using the shared
// PeerSlopChoose/Message dialogs. Safe to call only from the settings worker
// thread (it blocks on system UI and performs file I/O). Returns 1 (handled).
int PeerSlopInstallHomebrewExtras();
