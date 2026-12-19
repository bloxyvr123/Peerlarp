# Peer Slop

Peer Slop was developed with heavy AI assistance in coding, debugging, and documentation, directed and hardware-tested by DarkLimbo, and extends Grimdoomer's Peer Pressure Xbox 360 softmod with DashLaunch runtime plugins, Live support in softmod mode, and a combined Blades and Kinect boot-animation editor. It remains a software exploit rather than an RGH or JTAG modification.

[Download PeerSlop v1.0.477-4](https://gitlab.com/darkkiritov/peerslop/-/releases/v1.0.477-4)

## Downloads

- **Installer.zip** is the full installation package. Extract it to the root of a FAT32 USB drive.
- **Installer-XeXMenu.zip** is the full package with XeXMenu included through USB Extras. Leave Install Extras selected to copy XeXMenu to the HDD.
- **SoftmodData.zip** is the offline update package for an existing installation running version -4 or above. Put it on the USB root and open the included DashLaunch application.

The installer still displays version 1.0.477. The release revision is -4.

## Installation

1. Extract one full installer ZIP to the root of a FAT32 USB drive.
2. Start the included Rock Band Blitz demo and exploit save using the original Peer Pressure installation procedure.
3. Create the offered system backup and keep a copy outside the console.
4. Install and reboot. On first boot, read the introduction and select Close to continue.
5. Open `Hdd:\DashLaunch\DashLaunch.xex` to configure plugins and your dashboard, then save your own `launch.ini`.

If no `launch.ini` is found on the HDD, one is created automatically. If one already exists on the HDD, it is used. A `launch.ini` on USB always takes priority over the HDD configuration.

## Q&A

**Where are the softmod settings?**

Open the included DashLaunch application and select PeerSlop Settings. DashLaunch and plugin configuration is saved in `launch.ini`.

**How do I open DashLaunch?**

Use your own file explorer or launcher, or choose the installer with XeXMenu. Open `DashLaunch.xex` in the DashLaunch folder on the HDD.

**What if the console boot-loops, freezes at startup, or has a bad plugin?**

Hold the console's physical Sync button while pressing Power to boot into Retail Mode. Hold Sync while pressing Eject to enter Recovery Mode. Recovery skips the DashLaunch configuration and configured plugins. The controller's Sync button does not activate these shortcuts.

**Can I install another version of DashLaunch?**

Use only the version included with PeerSlop. Standard or incompatible DashLaunch installers can write to NAND and brick the console. NAND protection is not a substitute for using the supplied version.

**Should I keep my original system backup?**

Yes. Keep it somewhere safe outside the console. It may be needed for recovery or hardware repair.

**Where do I configure plugins and my default dashboard?**

Open the included DashLaunch application, choose the plugin paths and default dashboard, then save the configuration to the HDD.

**How do I edit the boot animation?**

Open BootEdit from DashLaunch, or launch `Hdd:\PeerSlop\BootEdit.xex`. Switch between Blades and Kinect, save the theme, and choose Set As Active Theme.

## Helpful tips

- To update offline, put `SoftmodData.zip` on the USB root and open DashLaunch. USB updates are checked before online releases.
- DashLaunch checks USB drives for `launch.ini` before checking the HDD. A USB configuration can override your HDD settings.
- Recovery looks for valid softmod files on USB before using the HDD recovery copy.
- Startup Repair resets custom boot-animation settings to stock.
- Use Y to hide or show the installer and recovery UI. Menu controls are disabled while hidden.
- Scroll update release notes with the right stick.
- DashLaunch FTP runs while the application is open. Use plain FTP, the displayed local IP, port 21, and `xbox` for both username and password.

## Changes in -4

- Added a first-boot introduction with setup and recovery guidance.
- Improved plugin loading on consoles where HDD startup timing caused plugins to be skipped.
- Added offline USB updates, progress indicators, and automatic installation.
- Added scrollable release notes.
- Added installer UI visibility controls and button icons.
- Added the local IP display and fixed passive FTP.
- Fixed various UI and update issues.

## Disclaimer and attribution

This software modifies the console's NAND image and HDD security sectors. It can cause data loss or prevent the console from booting, potentially requiring a hardware NAND flasher to recover. Use it at your own risk and keep your original system backup.

Peer Slop is directed and hardware-tested by DarkLimbo, with substantial AI assistance in coding, debugging, and documentation.

Peer Slop is an independent project. It is not supported or endorsed by Grimdoomer, cOz, Microsoft, Team XeDev, or the other original contributors. It is built on their credited work. XeXMenu is credited to Team XeDev and is included only in the optional XeXMenu package.

See [Licenses-and-Attribution.md](Licenses-and-Attribution.md) and `notices/` for licenses and credits.

## Building

This repository contains the modified files and pinned inputs needed for the release build. Unchanged required dependencies are fetched at pinned versions and checked by SHA-256. See [BUILDING.md](BUILDING.md) for instructions.
