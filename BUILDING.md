# Release build

> **Peerlarp note.** This is a fork of Peer Slop. The rebranding to "Peerlarp" is applied to
> documentation and to rebuildable source display strings (first-boot intro, settings label,
> installer title). The on-console name and the `Hdd:\PeerSlop\` folder layout only change once
> the affected components are recompiled here and re-verified on real hardware. The signed
> `softmod.manifest` and the reverse-engineered exploit payloads are **not** rebuilt by this
> project and are reused as-is. Newly compiled binaries require hardware testing before release.

Requirements: Windows, Python 3.10+, `pip install -r requirements.txt`, a separately obtained Xbox 360 SDK, and XexTool.

> **Release packages.** The installable ZIPs (`downloads/*.zip`) are build outputs and are not
> vendored in this repository. They are produced by the build below, or taken from a release.
> The retained component binaries and `.xex` files under `assets/` and `downloads/` are kept.

Import the pinned Rock Band Blitz demo from an existing installer ZIP:

```powershell
python tools/import_inputs.py "C:\path\PeerSlop-v1.0.477-4-Installer.zip"
```

Compile the runtime, DashLaunch UI and updater, then assemble the installer:

```powershell
python tools/build.py --sdk "C:\path\XDK" --xextool "C:\path\XexTool.exe"
```

To assemble packages using the supplied tested component binaries:

```powershell
python tools/build.py --package-only
```

Add `--xexmenu "C:\path\C0DE99990F586558"` to also build the optional XeXMenu installer. This optional input is hash-checked.

Verify all outputs with `python tools/audit_release.py`.

`source/` contains modified and added files. Required unchanged upstream files are fetched into the ignored `dependencies/` folder at pinned versions. Every consumed upstream file has a SHA-256 hash in `dependencies.lock.json`. An already verified cache also permits offline compilation.

`assets/` contains pinned base files and retained binary modules, including the stock installer, update-mode installer, editor and renderer modules, and original boot assets. Those retained modules are not recompiled by this build. The full stock installer and update-mode installer remain separate.

Recompiling can change binary layout and metadata. Newly compiled binaries require hardware testing before publication. `--package-only` uses the supplied component binaries.

The SDK, XexTool, game demo, optional XeXMenu content, console backups, keys, logs and generated outputs are not committed to this repo.
