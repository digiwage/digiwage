#!/usr/bin/env python3
import hashlib,json,pathlib,sys,tarfile,subprocess
host,out=sys.argv[1:];out=pathlib.Path(out);out.mkdir(exist_ok=True)
paths=['src/digiwaged','src/digiwage-cli','src/qt/digiwage-qt'];paths=[pathlib.Path(p+('.exe' if 'mingw' in host else '')) for p in paths]
assert all(p.is_file() and p.stat().st_size for p in paths)
with tarfile.open(out/'compiled-executables.tar.gz','w:gz',compresslevel=3) as t:
 for p in paths:t.add(p,arcname=str(p),recursive=False)
def sha(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for b in iter(lambda:f.read(1048576),b''):h.update(b)
 return h.hexdigest()
(out/'compiled-executables.json').write_text(json.dumps({'host':host,'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),'archive_sha256':sha(out/'compiled-executables.tar.gz'),'files':[{'path':str(p),'sha256':sha(p),'bytes':p.stat().st_size} for p in paths]},indent=2)+'\n')
