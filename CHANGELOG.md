# Peerlarp (fork of Peer Slop v1.0.477-4)

Peerlarp is a homebrew-focused fork of Peer Slop. This revision reworks the project
identity and documentation; the compiled payload components are reused unchanged from
upstream and still require a Windows + Xbox 360 SDK rebuild and hardware testing to carry
the new name on-console (see BUILDING.md).

- Rebranded the project to Peerlarp with a clear lineage to Peer Slop and Peer Pressure.
- Added a prominent anti-piracy statement; Peerlarp is for homebrew and software you own.
- Added the Homebrew Extras framework (HOMEBREW-EXTRAS.md): install the legal homebrew you
  supply yourself (file managers, dashboards, emulators, media players) via a USB
  `HomebrewExtras\extras.ini`, generalizing the old single-entry XeXMenu Extras step.
- Updated rebuildable UI display strings (first-boot intro, settings label, installer title)
  to read "Peerlarp". Functional paths and update-source strings left unchanged for accuracy.
- Reworked the first-boot introduction for clarity: friendlier "Welcome to Peerlarp" title,
  a dedicated Homebrew Extras page, clearer Sync-button recovery steps, and a plain-language
  backup/anti-piracy note (9 pages; page indicator updates automatically).
- Preserved all upstream licenses and attribution verbatim.

# Peer Slop v1.0.477-4 (upstream baseline)

- Added a first-boot introduction with setup and recovery guidance.
- Improved plugin loading on consoles where HDD startup timing caused plugins to be skipped.
- Added offline USB updates, progress indicators, and automatic installation.
- Added scrollable release notes.
- Added installer UI visibility controls and button icons.
- Added the local IP display and fixed passive FTP.
- Fixed various UI and update issues.
