# Peerlarp v0.1.0 (source release)

**Source-only release — no installer binaries are attached.** Build them yourself per [`BUILDING.md`](https://github.com/bloxyvr123/Peerlarp/blob/claude/magical-maxwell-lg2tnu/BUILDING.md).

Peerlarp is an independent, **homebrew-focused** fork of [Peer Slop](https://gitlab.com/darkkiritov/peerslop), which extends Grimdoomer's **Peer Pressure** Xbox 360 softmod.

## ⚠️ Not for piracy
Peerlarp is for homebrew, system preservation, and software you are entitled to run on hardware you own. It does not bundle, fetch, or recommend any game loader or content manager for running games you do not own.

## What's in this release
- Rebrand to Peerlarp with a clear lineage to Peer Slop and Peer Pressure, plus a prominent anti-piracy stance.
- **Homebrew Extras**: install legal homebrew you supply yourself (file managers, dashboards, emulators, media players) from a USB `HomebrewExtras\extras.ini`. See [`HOMEBREW-EXTRAS.md`](https://github.com/bloxyvr123/Peerlarp/blob/claude/magical-maxwell-lg2tnu/HOMEBREW-EXTRAS.md).
- Reworked first-boot introduction for clarity (friendlier welcome, dedicated Homebrew Extras page, clearer Sync-button recovery steps).
- Build now falls back to the stock XDK headers when the Jul12 Compiler Tech Preview is absent.
- All upstream licenses and attribution preserved verbatim (DashLaunch GPL-3.0, et al.).

## Building
Requires Windows + Xbox 360 SDK + a XexTool-compatible tool, and an upstream Peer Slop installer ZIP for the Rock Band Blitz demo input. These are not included. Binaries built from source are unproven and **must be hardware-tested** (this touches NAND/boot) before use.

## ⚠️ Disclaimer
This software modifies the console's NAND image and HDD security sectors. It can cause data loss or prevent the console from booting, potentially requiring a hardware NAND flasher to recover. Use at your own risk and keep your original system backup.

## Credits
Peerlarp is not endorsed by the original contributors. Built on the credited work of Grimdoomer (Peer Pressure), DarkLimbo (Peer Slop), cOz (DashLaunch, GPL-3.0), 951261 (BadUpdate GUI), and Team XeDev (XeXMenu). See [`Licenses-and-Attribution.md`](https://github.com/bloxyvr123/Peerlarp/blob/claude/magical-maxwell-lg2tnu/Licenses-and-Attribution.md).

---
🤖 Generated with [Claude Code](https://claude.com/claude-code)

https://claude.ai/code/session_01MzrFUdPEH7G1RMq3YhRBjq
