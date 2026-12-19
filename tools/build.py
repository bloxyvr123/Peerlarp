"""Build release components and assemble a complete installer without research outputs."""
from pathlib import Path, PureWindowsPath
import argparse,hashlib,io,json,os,re,shutil,struct,subprocess,sys,zipfile
from concurrent.futures import ThreadPoolExecutor
import xml.etree.ElementTree as ET
import manifest
ROOT=Path(__file__).resolve().parents[1]
TAG=json.loads((ROOT/'release.json').read_text())['tag']
OUT=ROOT/'build';NS={'m':'http://schemas.microsoft.com/developer/msbuild/2003'}

def sha(data):return hashlib.sha256(data).hexdigest()
def run(args,name,cwd=ROOT):
 p=subprocess.run([str(x) for x in args],cwd=cwd,capture_output=True,text=True,errors='replace')
 (OUT/'logs').mkdir(parents=True,exist_ok=True);(OUT/'logs'/(name+'.log')).write_text(p.stdout+p.stderr,encoding='utf-8')
 if p.returncode:raise RuntimeError(name+' failed:\n'+(p.stdout+p.stderr)[-4000:])
 return p.stdout

def verify_inputs():
 pins=json.loads((ROOT/'input-hashes.json').read_text())
 for name,digest in pins.items():
  if not name.startswith(('assets/','inputs/')):continue
  p=ROOT/name
  if not p.is_file():raise FileNotFoundError('Required input missing: '+name)
  if sha(p.read_bytes())!=digest:raise ValueError('Pinned input differs: '+name)
 return pins

def compile_components(sdk,tool):
 stage=OUT/'source';shutil.copytree(ROOT/'source',stage,dirs_exist_ok=True)
 from prepare_dependencies import prepare
 prepare(stage)
 objects=OUT/'obj';objects.mkdir(exist_ok=True)
 # The build pins the Jul12 Compiler Tech Preview headers. Some XDK installs do
 # not have them; fall back to the stock XDK headers when that folder is absent.
 jul12=sdk/'TechPreview/Jul12Compiler/include/xbox'
 techprev=[jul12] if jul12.is_dir() else []
 if not techprev:print('NOTE: Jul12 Compiler Tech Preview headers not found; using stock XDK headers only. Hardware testing is mandatory for the resulting binaries.')
 def compile_one(source,includes,defines=(),name=None):
  stem=name or source.relative_to(stage).as_posix().replace('/','_');obj=objects/(stem+'.obj')
  run([sdk/'bin/win32/cl.exe','/nologo','/showIncludes','/c','/O1','/Gy','/GS-','/GF','/MT','/D_XBOX','/DXBOX','/DNDEBUG',*['/D'+d for d in defines],'/I'+str(sdk/'include/xbox'),*['/I'+str(p) for p in techprev],*['/I'+str(p) for p in includes],'/Fo'+str(obj),source],stem)
  return obj
 def project_objects(project,includes,defines=()):
  return [compile_one(project.parent/item.attrib['Include'].replace('\\','/'),includes,defines) for item in ET.parse(project).findall('.//m:ClCompile[@Include]',NS)]
 def link(objs,name,libs,dll=False,definition=None,base=0x91f00000):
  args=[sdk/'bin/win32/link.exe','/nologo','/subsystem:xbox','/machine:ppcbe','/xex:no','/align:128,4096','/incremental:no','/opt:ref','/opt:icf','/release','/include:XboxKrnlBuildNumber','/out:'+str(OUT/(name+'.exe')),'/map:'+str(OUT/(name+'.map')),'/libpath:'+str(sdk/'lib/xbox'),'/libpath:'+str(OUT),*objs,*libs,'xapilib.lib','xboxkrnl.lib','xamext.lib','kernelext.lib']
  if dll:args+=['/dll','/entry:_DllMainCRTStartup','/base:'+hex(base),'/def:'+str(definition)]
  run(args,name+'-link')
 def xex(name,config):
  run([sdk/'bin/win32/imagexex.exe','/in:'+str(OUT/(name+'.exe')),'/out:'+str(OUT/(name+'.dev.xex')),'/config:'+str(config)],name+'-image')
  run([tool,'-m','r','-e','d','-r','a','-o',OUT/(name+'.xex'),OUT/(name+'.dev.xex')],name+'-retail')
 for name,folder,library in [('xamext','xam','xapilib'),('kernelext','kernel','xboxkrnl')]:
  headers=run([sdk/'bin/win32/dumpbin.exe','/headers',sdk/('lib/xbox/'+library+'.lib')],name+'-sdk')
  module=re.search(r'DLL name\s*:\s*(\S+)',headers).group(1)
  path=stage/'xkelib'/folder/(name+'21256.0.def');path.write_text(re.sub(r'^LIBRARY[^\n]*','LIBRARY '+module,path.read_text(),count=1))
  run([sdk/'bin/win32/lib.exe','/nologo','/machine:ppcbe','/def:'+str(path),'/out:'+str(OUT/(name+'.lib'))],name+'-imports')
 crypto=stage/'peer_crypto';inc=[stage/'crt_compat',crypto/'inc',crypto/'src',*techprev,sdk/'include/xbox']
 def crypto_compile(source):
  name='crypto_'+source.stem;obj=objects/(name+'.obj')
  run([sdk/'bin/win32/cl.exe','/nologo','/showIncludes','/c','/O1','/Os','/Oi','/MT','/GS-','/Gy','/TC','/D_XBOX','/Dinline=__inline','/DBR_USE_WIN32_RAND=0','/DBR_USE_WIN32_TIME=1',*['/I'+str(p) for p in inc],'/Fo'+str(obj),source],name)
  return obj
 with ThreadPoolExecutor(max_workers=4) as pool:crypto_objects=list(pool.map(crypto_compile,sorted((crypto/'src').rglob('*.c'))))
 for name in ['miniz.c','miniz_tinfl.c','miniz_zip.c']:
  source=stage/'peer_miniz'/name;obj=objects/(name+'.obj')
  run([sdk/'bin/win32/cl.exe','/nologo','/showIncludes','/c','/O1','/MT','/GS-','/Gy','/TC','/D_XBOX','/DMINIZ_NO_ARCHIVE_WRITING_APIS','/DMINIZ_NO_DEFLATE_APIS','/DMINIZ_NO_TIME','/I'+str(stage/'crt_compat'),*['/I'+str(p) for p in techprev],'/I'+str(sdk/'include/xbox'),'/Fo'+str(obj),source],name)
  crypto_objects.append(obj)
 rsp=OUT/'crypto.rsp';rsp.write_text('\n'.join('"'+str(p)+'"' for p in crypto_objects));run([sdk/'bin/win32/lib.exe','/nologo','/machine:ppcbe','/out:'+str(OUT/'peer_tls.lib'),'@'+str(rsp)],'crypto-library')
 runtime=project_objects(stage/'dll/launch.vcxproj',[stage/'xkelib',stage/'dll'])
 runtime.append(compile_one(stage/'dll/first_boot_hud_controls.cpp',[stage/'xkelib',stage/'dll'],name='first-boot-hud-controls'))
 link(runtime,'launch',['xnet.lib'],True,stage/'dll/launch.def');xex('launch',stage/'dll/xex.xml')
 gui=stage/'installer';includes=[stage/'xkelib',gui,gui/'Common',gui/'Application',gui/'Util',gui/'ftpd',crypto/'inc',stage/'peer_miniz']
 run([sdk/'bin/win32/xuipkg.exe','/nologo','/o',OUT/'skin.xzp','/c','xzp.txt'],'skin',gui/'Media')
 if not (OUT/'skin.xzp').is_file():raise RuntimeError('Skin compiler produced no output')
 config=OUT/'settings.xml';config.write_text((ROOT/'config/settings.xml').read_text().replace('INI_TEMPLATE',str(gui/'ini-template.ini').replace('\\','/')))
 link(project_objects(gui/'installer.vcxproj',includes),'settings',['xact3.lib','xuirun.lib','xuirender.lib','xaudio2.lib','xmcore.lib','xmedia2.lib','d3d9.lib','d3dx9.lib','xgraphics.lib','x3daudio.lib','xnet.lib',OUT/'peer_tls.lib']);xex('settings',config)
 import root_paths
 root_paths.TOOL=tool;work=OUT/'root-paths';work.mkdir(exist_ok=True)
 (OUT/'DashLaunch.xex').write_bytes(root_paths.patch_xex((OUT/'settings.xex').read_bytes(),'PeerPressure__DashLaunch__settings.xex',work))
 updater=stage/'peer_update';link(project_objects(updater/'peer_update.vcxproj',includes,('PEERSLOP_RELEASE_DLL',)),'peerupdate',['xnet.lib',OUT/'peer_tls.lib'],True,updater/'peer_update.def',0x91b00000);xex('peerupdate',ROOT/'config/peerupdate.xml')
 return {'PeerSlopRuntime.xex':OUT/'launch.xex','DashLaunch.xex':OUT/'DashLaunch.xex','skin.xzp':OUT/'skin.xzp','PeerSlopUpdate.xex':OUT/'peerupdate.xex','UpdateInstaller.xex':ROOT/'assets/components/UpdateInstaller.xex'}

def zip_bytes(members,envelope=False):
 stream=io.BytesIO()
 if envelope:stream.write(bytes(20)+struct.pack('>I',0x010001dd))
 with zipfile.ZipFile(stream,'a',zipfile.ZIP_DEFLATED,compresslevel=6) as z:
  for name,data in members.items():
   info=zipfile.ZipInfo(name,(2026,10,14,0,0,0));info.compress_type=zipfile.ZIP_DEFLATED;info.create_system=0;info.external_attr=0x20;z.writestr(info,data,compresslevel=6)
 data=stream.getvalue()
 return hashlib.sha1(data[20:]).digest()+data[20:] if envelope else data

def verify_payload(data):
 assert hashlib.sha1(data[20:]).digest()==data[:20]
 with zipfile.ZipFile(io.BytesIO(data)) as z:
  assert z.testzip() is None
  for e in manifest.parse(z.read('softmod.manifest'))['entries']:
   assert hashlib.sha1(z.read(PureWindowsPath(e['path']).as_posix())).hexdigest()==e['sha1'],e['path']

def package(components,pins,xexmenu=None):
 root=ROOT/'assets/payload';members={p.relative_to(root).as_posix():p.read_bytes() for p in root.rglob('*') if p.is_file()}
 spec=manifest.parse(members.pop('softmod.manifest'));spec['entries']=[e for e in spec['entries'] if '/Recovery/' not in PureWindowsPath(e['path']).as_posix()]
 overrides={'PeerSlop/PeerSlopRuntime.xex':'PeerSlopRuntime.xex','PeerSlop/DashLaunch/DashLaunch.xex':'DashLaunch.xex','PeerSlop/PeerSlop/SettingsApp.xex':'DashLaunch.xex','PeerSlop/DashLaunch/skin.xzp':'skin.xzp','PeerSlop/PeerSlop/skin.xzp':'skin.xzp','PeerSlop/PeerSlop/PeerSlopUpdate.xex':'PeerSlopUpdate.xex'}
 for target,name in overrides.items():members[target]=components[name].read_bytes()
 members['ChangeLog.txt']=(ROOT/'assets/ChangeLog.txt').read_bytes()
 assert not any(PureWindowsPath(n).name.lower() in ['launch.ini','firstboot.completed','firstboot.live.once'] for n in members)
 def payload():
  for e in spec['entries']:e['sha1']=hashlib.sha1(members[PureWindowsPath(e['path']).as_posix()]).hexdigest()
  members['softmod.manifest']=manifest.encode(spec);data=zip_bytes(members,True);verify_payload(data);return data
 recovery=payload();(OUT/'Recovery-SoftmodData.zip').write_bytes(recovery)
 for name,data in {'PeerSlop/PeerSlop/Recovery/default.xex':components['UpdateInstaller.xex'].read_bytes(),'PeerSlop/PeerSlop/Recovery/SoftmodData.zip':recovery}.items():
  members[name]=data;spec['entries'].append({'path':str(PureWindowsPath(name)),'flags':0})
 data=payload();(OUT/'SoftmodData.zip').write_bytes(data)
 outer={'BadUpdatePayload/'+p.name:p.read_bytes() for p in (ROOT/'assets/bootstrap').iterdir() if p.is_file()}
 for p in (ROOT/'assets/Content').rglob('*'):
  if p.is_file():outer[p.relative_to(ROOT/'assets').as_posix()]=p.read_bytes()
 demo='Content/0000000000000000/5841122D/000D0000/DD774F20C36263F22AFD0A8B6FD742AC9E400B0A58';outer[demo]=(ROOT/'inputs'/PureWindowsPath(demo).name).read_bytes()
 outer.update({'BadUpdatePayload/SoftmodData.zip':data,'BadUpdatePayload/ChangeLog.txt':members['ChangeLog.txt'],'Licenses-and-Attribution.md':(ROOT/'Licenses-and-Attribution.md').read_bytes()})
 assert sha(outer['BadUpdatePayload/default.xex'])==pins['assets/bootstrap/default.xex']
 archive=OUT/('Peerlarp-'+TAG+'-Installer.zip');archive.write_bytes(zip_bytes(outer));shutil.copy2(components['UpdateInstaller.xex'],OUT/('Peerlarp-'+TAG+'-UpdateInstaller.xex'))
 with zipfile.ZipFile(archive) as z:assert z.testzip() is None;verify_payload(z.read('BadUpdatePayload/SoftmodData.zip'))
 optional=None
 if xexmenu:
  xe=xexmenu.read_bytes();expected=json.loads((ROOT/'release.json').read_text())['xexmenu_sha256']
  if sha(xe)!=expected:raise ValueError('Optional XeXMenu content hash differs')
  extra=dict(outer);extra['Extras/Content/0000000000000000/C0DE9999/00080000/C0DE99990F586558']=xe
  extra['notices/XeXMenu-README.txt']=(ROOT/'notices/XeXMenu-README.txt').read_bytes()
  optional=OUT/('Peerlarp-'+TAG+'-Installer-XeXMenu.zip');optional.write_bytes(zip_bytes(extra))
  with zipfile.ZipFile(optional) as z:
   assert z.testzip() is None;assert sha(z.read('Extras/Content/0000000000000000/C0DE9999/00080000/C0DE99990F586558'))==expected
   for name,data in outer.items():assert z.read(name)==data,name
 report={'published':False,'stock_exploit_entry':'released -3 executable, three user-confirmed successful launches','nand_smc_assets_modified':False,'components_recompiled':components['DashLaunch.xex'].parent==OUT,'components':{n:sha(p.read_bytes()) for n,p in components.items()},'outputs':{p.name:sha(p.read_bytes()) for p in [archive,OUT/'SoftmodData.zip',OUT/'Recovery-SoftmodData.zip']}}
 if optional:report['outputs'][optional.name]=sha(optional.read_bytes())
 (OUT/'build-report.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))

def main():
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--package-only',action='store_true',help='Package the exact pinned tested components without recompiling');parser.add_argument('--sdk',type=Path,default=os.environ.get('XEDK'));parser.add_argument('--xextool',type=Path,default=os.environ.get('XEXTOOL'));parser.add_argument('--xexmenu',type=Path);args=parser.parse_args();OUT.mkdir(exist_ok=True);pins=verify_inputs()
 if args.package_only:components={p.name:p for p in (ROOT/'assets/components').iterdir() if p.is_file()}
 else:
  if not args.sdk or not args.xextool:parser.error('Compilation requires --sdk / XEDK and --xextool / XEXTOOL. Use --package-only for exact tested binaries.')
  components=compile_components(args.sdk.resolve(),args.xextool.resolve())
 package(components,pins,args.xexmenu)
if __name__=='__main__':main()
