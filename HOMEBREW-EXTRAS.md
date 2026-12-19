# Homebrew Extras

Homebrew Extras is Peerlarp's system for installing **legal homebrew applications you supply
yourself** alongside the base softmod. It generalizes the old single-purpose "Install XeXMenu"
step into a folder you can fill with any homebrew you are entitled to use.

Peerlarp ships this framework **empty**. It does not bundle, download, or recommend any specific
application. In particular it does not include anything whose purpose is running games you do not
own. See the anti-piracy note in [README.md](README.md).

## How it works

At install time (and during offline updates), the installer looks for a `HomebrewExtras` folder
on the **USB root**, reads its `extras.ini`, presents each entry as a checkbox in the Extras
step, and copies the checked entries to the HDD. Optionally it can register one entry as the
default dashboard in your DashLaunch configuration.

```
USB root/
├─ Installer files...
└─ HomebrewExtras/
   ├─ extras.ini
   ├─ XeXMenu/
   │  └─ default.xex
   ├─ Aurora/
   │  ├─ default.xex
   │  └─ ...supporting files...
   └─ MyEmulator/
      └─ default.xex
```

## extras.ini format

Plain UTF-8 / ASCII INI. One `[section]` per application. Lines starting with `;` are comments.
Paths are relative to the `HomebrewExtras` folder (source) and to `Hdd:\` (destination).

```ini
; Peerlarp Homebrew Extras manifest.
; Each [section] is one installable homebrew app that YOU provide the files for.
; Only list software you are legally entitled to install and run.

[XeXMenu]
; Human-readable name shown in the Extras checklist.
Name        = "XeXMenu File Explorer"
; One-line description shown under the name.
Description = "Browse the HDD/USB, FTP, and launch homebrew. By Team XeDev."
; Folder inside HomebrewExtras\ holding this app's files.
Source      = "XeXMenu"
; Destination folder on the HDD. Created if missing.
Destination = "xexmenu"
; The app's entry point relative to Destination (used if SetAsDashboard = true).
Launch      = "default.xex"
; Pre-tick this entry in the checklist.
Default     = true
; Offer to set this app as the DashLaunch default dashboard.
SetAsDashboard = false

[Aurora]
Name        = "Aurora Dashboard"
Description = "Organize and launch your own homebrew and legally-owned content."
Source      = "Aurora"
Destination = "Aurora"
Launch      = "default.xex"
Default     = false
SetAsDashboard = false
```

### Field reference

| Field            | Required | Meaning                                                                 |
| ---------------- | -------- | ----------------------------------------------------------------------- |
| `Name`           | yes      | Label in the Extras checklist.                                          |
| `Description`    | no       | One-line help text shown under the name.                                |
| `Source`         | yes      | Subfolder of `HomebrewExtras\` containing the app's files.              |
| `Destination`    | yes      | HDD folder (under `Hdd:\`) the files are copied to.                     |
| `Launch`         | no       | Entry `.xex` relative to `Destination`; required if `SetAsDashboard`.   |
| `Default`        | no       | `true` pre-checks the entry (default `false`).                          |
| `SetAsDashboard` | no       | If `true`, offer to point the DashLaunch default dashboard at `Launch`. |

If no `extras.ini` is present but subfolders exist, the installer falls back to listing each
subfolder by name and copying it to a same-named HDD folder (no dashboard registration).

## Setting a default dashboard

If you check an entry with `SetAsDashboard = true`, the installer offers to write its launch path
as the DashLaunch default dashboard (the `[Paths] Default` value consumed from `launch.ini`). You
can always change this later in DashLaunch → Peerlarp Settings. A USB `launch.ini` overrides the
HDD configuration, so a bad choice is easy to recover from.

## Where to get legal homebrew

Download homebrew only from its official project page or an established, reputable community. Do
not use Peerlarp with "all-in-one" packs that bundle copyrighted games. Peerlarp deliberately
does not link to or fetch any application — the choice, and the responsibility for using it
lawfully, is yours.

## Implementation status

The `HomebrewExtras` / `extras.ini` convention above is the Peerlarp design. The installer-side
code that enumerates `extras.ini` and renders the checklist is a source change in
`source/installer/` and must be compiled on a Windows + Xbox 360 SDK toolchain and verified on
real hardware before a release build behaves exactly as documented here. Until then, the upstream
single-entry XeXMenu Extras path continues to work as before. See [BUILDING.md](BUILDING.md).
