"""Read-only audit of completed installer, update and recovery output files."""
from pathlib import Path,PureWindowsPath
import hashlib,io,json,zipfile
import build as release
ROOT=Path(__file__).resolve().parents[1]
def main():
 report=json.loads((ROOT/'build/build-report.json').read_text());pins=json.loads((ROOT/'input-hashes.json').read_text())
 for name,digest in report['outputs'].items():assert release.sha((ROOT/'build'/name).read_bytes())==digest,name
 payload=(ROOT/'build/SoftmodData.zip').read_bytes();release.verify_payload(payload)
 with zipfile.ZipFile(io.BytesIO(payload)) as z:
  names=z.namelist()
  assert not any(PureWindowsPath(n).name.lower() in ['launch.ini','firstboot.completed','firstboot.live.once'] for n in names)
  assert z.read('PeerSlop/PeerSlop/FirstBoot.pending')==b'pending-v1'
  assert z.read('PeerSlop/DashLaunch/DashLaunch.xex')==z.read('PeerSlop/PeerSlop/SettingsApp.xex')
  assert z.read('PeerSlop/DashLaunch/skin.xzp')==z.read('PeerSlop/PeerSlop/skin.xzp')
  for path in (ROOT/'assets/payload').rglob('*'):
   if path.is_file():
    name=path.relative_to(ROOT/'assets/payload').as_posix()
    if name!='softmod.manifest':assert z.read(name)==path.read_bytes(),name
  recovery=z.read('PeerSlop/PeerSlop/Recovery/SoftmodData.zip');release.verify_payload(recovery)
  with zipfile.ZipFile(io.BytesIO(recovery)) as nested:
   assert not any('/Recovery/' in n for n in nested.namelist())
   for n in names:
    if '/Recovery/' not in n and n!='softmod.manifest':assert nested.read(n)==z.read(n),n
 with zipfile.ZipFile(ROOT/'build'/('PeerSlop-'+release.TAG+'-Installer.zip')) as z:
  assert z.testzip() is None
  assert release.sha(z.read('BadUpdatePayload/default.xex'))==pins['assets/bootstrap/default.xex']
  assert z.read('BadUpdatePayload/default.xex')!=z.read('BadUpdatePayload/SoftmodData.zip')
  assert z.read('BadUpdatePayload/default.xex')!=(ROOT/'assets/components/UpdateInstaller.xex').read_bytes()
  assert z.read('BadUpdatePayload/SoftmodData.zip')==payload
  assert z.read('BadUpdatePayload/ChangeLog.txt')==(ROOT/'assets/ChangeLog.txt').read_bytes()
 result={'full_installer_verified':True,'stock_entry_separate_from_update_mode':True,'firmware_assets_unchanged':True,'configuration_not_bundled':True,'first_boot_completion_not_bundled':True,'matching_gui_aliases':True,'finite_recovery_verified':True,'components_recompiled':report['components_recompiled'],'hardware_retest_required_for_recompiled_binaries':report['components_recompiled'],'published':False}
 (ROOT/'build/audit-report.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
