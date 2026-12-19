"""Import only the externally supplied demo, with exact hash validation."""
from pathlib import Path
import argparse,zipfile,json,hashlib
ROOT=Path(__file__).resolve().parents[1]
def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('installer',type=Path);args=p.parse_args()
 name='Content/0000000000000000/5841122D/000D0000/DD774F20C36263F22AFD0A8B6FD742AC9E400B0A58'
 target=ROOT/'inputs'/Path(name).name;key=target.relative_to(ROOT).as_posix();expected=json.loads((ROOT/'input-hashes.json').read_text())[key]
 with zipfile.ZipFile(args.installer) as z:data=z.read(name)
 if hashlib.sha256(data).hexdigest()!=expected:raise ValueError('Demo does not match the release input')
 target.parent.mkdir(exist_ok=True);target.write_bytes(data);print('Imported and verified',target)
if __name__=='__main__':main()
