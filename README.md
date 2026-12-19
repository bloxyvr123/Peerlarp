# Peerlarp

Peerlarp is a homebrew-focused fork of [Peer Slop](https://gitlab.com/darkkiritov/peerslop),
which in turn extends Grimdoomer's **Peer Pressure** Xbox 360 softmod with DashLaunch
runtime plugins, Live support in softmod mode, and a combined Blades and Kinect
boot-animation editor. Like its upstream, it remains a software exploit rather than an
RGH or JTAG hardware modification.

Peerlarp's goal is to make the softmod **easier to install** and to make it simple to add
your own **legal homebrew** — file managers, dashboards, emulators and media players — on
top of the base install.

## ⚠️ This tool is not for piracy

Peerlarp exists for **homebrew, system preservation, and running software you are legally
entitled to run** on hardware you own. It is **not** a tool for playing pirated games, and
nothing that ships here is intended to help with that.

- Do not use Peerlarp to download, install, or run copies of games you do not own.
- The "Homebrew Extras" system installs applications **you supply yourself**. Peerlarp does
  not bundle, fetch, or recommend any game loader or content manager whose purpose is
  running other people's games.
- Only install homebrew from its official project pages or an established, reputable
  community source.

Modifying your own console carries a real risk of data loss or bricking (see the disclaimer
below). You do so at your own risk.

## Relationship to Peer Slop (naming note)

Peerlarp is a rename and rework of Peer Slop at the **project and documentation** level.
The compiled payload components (the runtime, DashLaunch build, installer, updater and the
reverse-engineered exploit binaries) are reused **unchanged** from upstream and are **not**
recompiled here, because:

- The exploit payloads (`BadUpdateExploit-*`, `PeerPressureExploit-*`, the per-motherboard
  SMC files, NAND/HDD payloads) are reverse-engineered artifacts with no source in this
  repository. They can only be reused, not rebuilt.
- The payload file layout and the signed `softmod.manifest` hardcode `PeerSlop\` paths and
  per-file hashes.

As a result, **on-console text and the HDD folder layout still read "PeerSlop"** until the
components are rebuilt from source on a Windows + Xbox 360 SDK toolchain and re-verified on
real hardware. Source-level display strings have been updated to "Peerlarp" so that a future
rebuild carries the new name; see [BUILDING.md](BUILDING.md).

## Downloads

- **Installer.zip** is the full installation package. Extract it to the root of a FAT32 USB drive.
- **Installer-XeXMenu.zip** is the full package with the XeXMenu file explorer included through
  Homebrew Extras. Leave Install Extras selected to copy it to the HDD.
- **SoftmodData.zip** is the offline update package for an existing installation running
  version -4 or above. Put it on the USB root and open the included DashLaunch application.

The installer still displays version 1.0.477. The release revision is -4.

## Installation

1. Extract one full installer ZIP to the root of a FAT32 USB drive.
2. Start the included Rock Band Blitz demo and exploit save using the original Peer Pressure
   installation procedure.
3. Create the offered system backup and keep a copy somewhere safe outside the console.
4. Install and reboot. On first boot, read the introduction and select Close to continue.
5. Open `Hdd:\PeerSlop\DashLaunch\DashLaunch.xex` to configure plugins and your dashboard, then
   save your own `launch.ini`.

If no `launch.ini` is found on the HDD, one is created automatically. If one already exists on
the HDD, it is used. A `launch.ini` on USB always takes priority over the HDD configuration.

## Homebrew Extras (legal homebrew)

Peerlarp generalizes the old "Install Extras" step into a **Homebrew Extras** system so you can
add the legal homebrew you want at install time. You provide the application binaries; the
installer copies them to the HDD and can register a default dashboard for you.

Common, legitimate homebrew people add:

- **File managers / simple dashboards** — XeXMenu, XeXDash (browse the HDD/USB, FTP, launch apps).
- **Full dashboards** — Aurora (organize and launch your own homebrew and legally-owned content).
- **Emulators** — retro-console emulators for games you own.
- **Media players** — play your own media files.

See **[HOMEBREW-EXTRAS.md](HOMEBREW-EXTRAS.md)** for the folder layout and the `extras.ini`
format used to describe what gets installed. Peerlarp ships the framework empty; you drop in
the apps you are entitled to use.

## Q&A

**Where are the softmod settings?**

Open the included DashLaunch application and select Peerlarp Settings. DashLaunch and plugin
configuration is saved in `launch.ini`.

**How do I open DashLaunch?**

Use a file explorer or launcher from Homebrew Extras (for example XeXMenu), or choose the
installer build with XeXMenu included. Open `DashLaunch.xex` in the DashLaunch folder on the HDD.

**What if the console boot-loops, freezes at startup, or has a bad plugin?**

Hold the console's physical Sync button while pressing Power to boot into Retail Mode. Hold Sync
while pressing Eject to enter Recovery Mode. Recovery skips the DashLaunch configuration and
configured plugins. The controller's Sync button does not activate these shortcuts.

**Can I install another version of DashLaunch?**

Use only the version included with Peerlarp. Standard or incompatible DashLaunch installers can
write to NAND and brick the console. NAND protection is not a substitute for using the supplied
version.

**Should I keep my original system backup?**

Yes. Keep it somewhere safe outside the console. It may be needed for recovery or hardware repair.

**Where do I configure plugins and my default dashboard?**

Open the included DashLaunch application, choose the plugin paths and default dashboard, then save
the configuration to the HDD.

**How do I edit the boot animation?**

Open BootEdit from DashLaunch, or launch `Hdd:\PeerSlop\BootEdit.xex`. Switch between Blades and
Kinect, save the theme, and choose Set As Active Theme.

## Helpful tips

- To update offline, put `SoftmodData.zip` on the USB root and open DashLaunch. USB updates are
  checked before online releases.
- DashLaunch checks USB drives for `launch.ini` before checking the HDD. A USB configuration can
  override your HDD settings.
- Recovery looks for valid softmod files on USB before using the HDD recovery copy.
- Startup Repair resets custom boot-animation settings to stock.
- Use Y to hide or show the installer and recovery UI. Menu controls are disabled while hidden.
- Scroll update release notes with the right stick.
- DashLaunch FTP runs while the application is open. Use plain FTP, the displayed local IP, port
  21, and `xbox` for both username and password.

## Disclaimer and attribution

This software modifies the console's NAND image and HDD security sectors. It can cause data loss
or prevent the console from booting, potentially requiring a hardware NAND flasher to recover. Use
it at your own risk and keep your original system backup.

Peerlarp is an independent community fork of Peer Slop. It is **not** supported or endorsed by
DarkLimbo, Grimdoomer, cOz, Microsoft, Team XeDev, or the other original contributors. It is built
on their credited work.

- **Peer Pressure** — the underlying softmod — is by Grimdoomer and contributors.
- **Peer Slop** — the direct upstream — is directed and hardware-tested by DarkLimbo, with
  substantial AI assistance in coding, debugging, and documentation.
- **DashLaunch** is by cOz (GPL-3.0); the BadUpdate GUI adaptation is by 951261.
- **XeXMenu** is credited to Team XeDev and is included only in the optional XeXMenu package.

See [Licenses-and-Attribution.md](Licenses-and-Attribution.md) and `notices/` for the full
licenses and credits. All upstream licenses, including DashLaunch's GNU General Public License
version 3, continue to apply to the combined distribution.

## Building

This repository contains the modified files and pinned inputs needed for the release build.
Unchanged required dependencies are fetched at pinned versions and checked by SHA-256. See
[BUILDING.md](BUILDING.md) for instructions.
