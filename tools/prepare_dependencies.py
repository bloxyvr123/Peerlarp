"""Fetch only the pinned upstream files required by the release build."""
from pathlib import Path,PurePosixPath
import argparse,hashlib,io,json,tarfile,urllib.request,shutil
ROOT=Path(__file__).resolve().parents[1]
def prepare(stage=None,seed=None):
 for dep in json.loads((ROOT/'dependencies.lock.json').read_text()):
  cache=ROOT/'dependencies'/dep['name'];missing=[]
  for item in dep['files']:
   p=cache/item['source']
   if not p.is_file() or hashlib.sha256(p.read_bytes()).hexdigest()!=item['sha256']:missing.append(item)
  if missing:
   if seed:
    for item in missing:
     source=seed/dep['name']/item['source'];data=source.read_bytes()
     if hashlib.sha256(data).hexdigest()!=item['sha256']:raise ValueError('Seed hash differs: '+str(source))
     target=cache/item['source'];target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
   else:
    print('Fetching pinned dependency:',dep['name'],flush=True)
    with urllib.request.urlopen(dep['archive_url'],timeout=60) as response:data=response.read(128*1024*1024+1)
    if len(data)>128*1024*1024:raise ValueError('Dependency archive exceeds limit')
    with tarfile.open(fileobj=io.BytesIO(data),mode='r:gz') as archive:
     entries={PurePosixPath(m.name).parts[1:]:m for m in archive.getmembers() if m.isfile()}
     for item in missing:
      member=entries.get(PurePosixPath(item['source']).parts)
      if member is None:raise ValueError('Missing upstream file: '+item['source'])
      if member.size>8*1024*1024:raise ValueError('Upstream member exceeds limit')
      data=archive.extractfile(member).read()
      if hashlib.sha256(data).hexdigest()!=item['sha256']:
       # Git's Windows checkout used CRLF for some text inputs. Both
       # representations must still match the exact recorded file hash.
       windows=data.replace(b'\r\n',b'\n').replace(b'\n',b'\r\n')
       unix=data.replace(b'\r\n',b'\n')
       data=next((variant for variant in [windows,unix] if hashlib.sha256(variant).hexdigest()==item['sha256']),data)
      if hashlib.sha256(data).hexdigest()!=item['sha256']:raise ValueError('Upstream file hash differs: '+item['source'])
      target=cache/item['source'];target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
  if stage:
   for item in dep['files']:
    source=cache/item['source'];data=source.read_bytes()
    if hashlib.sha256(data).hexdigest()!=item['sha256']:raise ValueError('Dependency cache changed')
    target=(stage/item['target']).resolve()
    if not target.is_relative_to(stage.resolve()):raise ValueError('Unsafe dependency target')
    target.parent.mkdir(parents=True,exist_ok=True);target.write_bytes(data)
  print('Verified',dep['name'],len(dep['files']),'required files',flush=True)
if __name__=='__main__':
 parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--seed',type=Path);args=parser.parse_args();prepare(seed=args.seed)
