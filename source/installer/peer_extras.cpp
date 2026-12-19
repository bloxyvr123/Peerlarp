// Peerlarp Homebrew Extras implementation.
//
// Reads HomebrewExtras\extras.ini from a USB drive, presents each legal
// homebrew entry the user supplied, and copies the selected ones to the HDD.
// Nothing is bundled, downloaded, or recommended by Peerlarp itself; the user
// provides every file. See HOMEBREW-EXTRAS.md.
//
// USB mass storage is reached with the same kernel symlink approach the USB
// updater uses (\Device\Mass0..2); the HDD target is mounted through XboxUtil.
#include <xtl.h>
#include <vector>
#include <string>
#include <stdio.h>
#include "xkelib.h"
#include "XboxUtil.h"
#include "SimpleIni.h"
#include "peer_extras.h"

// Shared three-button chooser defined alongside the other native settings.
// Returns the selected index, or MAXDWORD if the user backed out.
extern DWORD PeerSlopChoose(const wchar_t*, const wchar_t*, const wchar_t**, DWORD, DWORD);

namespace {

DWORD Dialog(const wchar_t* message, const wchar_t** buttons, DWORD count, DWORD selected)
{
    return PeerSlopChoose(L"Homebrew Extras", message, buttons, count, selected);
}
void Message(const wchar_t* text)
{
    const wchar_t* buttons[] = {L"OK"};
    Dialog(text, buttons, 1, 0);
}

// Kernel ANSI string + symbolic-link helpers (xboxkrnl ordinals), matching the
// USB updater. Used to map a drive letter onto a USB mass-storage device.
struct Ansi { USHORT length, maximum; char* buffer; };
typedef LONG (*AnsiInit)(Ansi*, const char*);
typedef LONG (*LinkCreate)(Ansi*, Ansi*);
typedef LONG (*LinkRemove)(Ansi*);

struct UsbMount
{
    AnsiInit init;
    LinkCreate create;
    LinkRemove remove;
    Ansi link;
    bool linked;

    UsbMount() : init(0), create(0), remove(0), linked(false)
    {
        HANDLE kernel = NULL;
        if (XexGetModuleHandle("xboxkrnl.exe", &kernel) < 0) return;
        XexGetProcedureAddress(kernel, 300, (void**)&init);
        XexGetProcedureAddress(kernel, 259, (void**)&create);
        XexGetProcedureAddress(kernel, 260, (void**)&remove);
        if (ok()) init(&link, "\\??\\pshbx:");
    }
    ~UsbMount() { release(); }
    bool ok() const { return init && create && remove; }
    // Point pshbx: at the given device, replacing any previous mapping.
    bool attach(const char* device)
    {
        if (!ok()) return false;
        remove(&link);
        linked = false;
        Ansi dev;
        init(&dev, device);
        if (create(&link, &dev) < 0) return false;
        linked = true;
        return true;
    }
    void release()
    {
        if (ok() && linked) { remove(&link); linked = false; }
    }
};

// Recursively copy a directory tree. Returns true if every file copied.
bool CopyTree(const std::string& src, const std::string& dst)
{
    CreateDirectoryA(dst.c_str(), NULL); // Ensure the destination exists.
    WIN32_FIND_DATAA item;
    std::string pattern = src + "\\*";
    HANDLE search = FindFirstFileA(pattern.c_str(), &item);
    if (search == INVALID_HANDLE_VALUE) return false;
    bool ok = true;
    do {
        if (!strcmp(item.cFileName, ".") || !strcmp(item.cFileName, "..")) continue;
        std::string from = src + "\\" + item.cFileName;
        std::string to = dst + "\\" + item.cFileName;
        if (item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (!CopyTree(from, to)) ok = false;
        } else {
            if (!CopyFileA(from.c_str(), to.c_str(), FALSE)) ok = false;
        }
    } while (FindNextFileA(search, &item));
    FindClose(search);
    return ok;
}

// Copy one entry to the HDD and report the result. hddRoot already mounted.
void InstallEntry(const PeerExtra& e, const std::string& hddRoot)
{
    wchar_t prompt[1024];
    if (e.description.empty())
        swprintf(prompt, 1024, L"%S\n\nInstall to Hdd:\\%S ?", e.name.c_str(), e.destination.c_str());
    else
        swprintf(prompt, 1024, L"%S\n\n%S\n\nInstall to Hdd:\\%S ?",
                 e.name.c_str(), e.description.c_str(), e.destination.c_str());
    const wchar_t* buttons[] = {L"Install", L"Skip"};
    DWORD choice = Dialog(prompt, buttons, 2, e.enabledByDefault ? 0 : 1);
    if (choice != 0) return; // Skip or backed out.

    std::string from = std::string("pshbx:\\HomebrewExtras\\") + e.source;
    std::string to = hddRoot + e.destination;
    if (!CopyTree(from, to)) {
        wchar_t fail[512];
        swprintf(fail, 512, L"Could not copy %S. Check that HomebrewExtras\\%S exists on the USB drive and the HDD has space.",
                 e.name.c_str(), e.source.c_str());
        Message(fail);
        return;
    }
    if (e.setAsDashboard && !e.launch.empty()) {
        // Peerlarp does not silently rewrite your boot path. Show the exact
        // path so you can set it as the DashLaunch default dashboard yourself.
        wchar_t note[640];
        swprintf(note, 640,
                 L"%S installed.\n\nTo boot it as your dashboard, open DashLaunch, set Paths > default to:\nHdd:\\%S\\%S\nthen save launch.ini.",
                 e.name.c_str(), e.destination.c_str(), e.launch.c_str());
        Message(note);
    } else {
        wchar_t done[256];
        swprintf(done, 256, L"%S installed to Hdd:\\%S.", e.name.c_str(), e.destination.c_str());
        Message(done);
    }
}

// Read extras.ini into a list of entries. Returns false if the file is absent.
bool LoadManifest(const char* path, std::vector<PeerExtra>& out)
{
    CSimpleIniA ini(false, false, false);
    if (ini.LoadFile(path) < 0) return false;
    CSimpleIniA::TNamesDepend sections;
    ini.GetAllSections(sections);
    for (CSimpleIniA::TNamesDepend::const_iterator it = sections.begin(); it != sections.end(); ++it) {
        const char* sec = it->pItem;
        if (!sec || !sec[0]) continue;
        PeerExtra e;
        e.name = ini.GetValue(sec, "Name", sec);
        e.description = ini.GetValue(sec, "Description", "");
        e.source = ini.GetValue(sec, "Source", sec);
        e.destination = ini.GetValue(sec, "Destination", e.source.c_str());
        e.launch = ini.GetValue(sec, "Launch", "");
        e.enabledByDefault = ini.GetBoolValue(sec, "Default", false);
        e.setAsDashboard = ini.GetBoolValue(sec, "SetAsDashboard", false);
        if (!e.source.empty() && !e.destination.empty()) out.push_back(e);
    }
    return true;
}

// Fallback when no extras.ini exists: treat each subfolder as an entry.
bool LoadSubfolders(std::vector<PeerExtra>& out)
{
    WIN32_FIND_DATAA item;
    HANDLE search = FindFirstFileA("pshbx:\\HomebrewExtras\\*", &item);
    if (search == INVALID_HANDLE_VALUE) return false;
    bool any = false;
    do {
        if (!(item.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) continue;
        if (!strcmp(item.cFileName, ".") || !strcmp(item.cFileName, "..")) continue;
        PeerExtra e;
        e.name = item.cFileName;
        e.source = item.cFileName;
        e.destination = item.cFileName;
        e.enabledByDefault = false;
        e.setAsDashboard = false;
        out.push_back(e);
        any = true;
    } while (FindNextFileA(search, &item));
    FindClose(search);
    return any;
}

} // namespace

int PeerSlopInstallHomebrewExtras()
{
    // Mount the HDD target root once; entries copy into Hdd:\<destination>.
    if (FAILED(XboxUtil::GetInstance().MountPath("pshdd:", "\\Device\\Harddisk0\\Partition1", FALSE))) {
        Message(L"Could not open the console HDD.");
        return 1;
    }
    const std::string hddRoot = "pshdd:\\";

    UsbMount usb;
    if (!usb.ok()) {
        Message(L"Could not access USB storage on this console.");
        return 1;
    }

    const char* devices[] = {"\\Device\\Mass0", "\\Device\\Mass1", "\\Device\\Mass2"};
    bool foundFolder = false, installedAny = false;
    for (unsigned d = 0; d < 3; ++d) {
        if (!usb.attach(devices[d])) continue;

        std::vector<PeerExtra> entries;
        bool haveIni = LoadManifest("pshbx:\\HomebrewExtras\\extras.ini", entries);
        if (!haveIni && entries.empty()) {
            if (!LoadSubfolders(entries)) { usb.release(); continue; } // No folder on this drive.
        }
        foundFolder = true;

        if (entries.empty()) {
            Message(L"The HomebrewExtras folder on USB has no installable entries. See HOMEBREW-EXTRAS.md.");
            usb.release();
            break;
        }

        for (size_t i = 0; i < entries.size(); ++i) {
            InstallEntry(entries[i], hddRoot);
            installedAny = true;
        }
        usb.release();
        break; // Use the first USB drive that has a HomebrewExtras folder.
    }

    if (!foundFolder) {
        Message(L"No HomebrewExtras folder was found on USB.\n\nCreate HomebrewExtras\\extras.ini on the USB root and add the legal homebrew you want. See HOMEBREW-EXTRAS.md.");
    } else if (installedAny) {
        Message(L"Homebrew Extras finished. Open your file explorer or dashboard to use the installed apps.");
    }
    return 1;
}
