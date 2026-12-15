#!/usr/bin/env python3
"""Capture exact tracked source, recursively including checked-out submodules."""
import hashlib, json, pathlib, subprocess, sys, tarfile, os
root=pathlib.Path.cwd(); out=pathlib.Path(sys.argv[1]);out.mkdir(parents=True,exist_ok=True)
def git(*a): return subprocess.check_output(['git',*a])
def digest(p):
 h=hashlib.sha256()
 with p.open('rb') as f:
  for b in iter(lambda:f.read(1048576),b''):h.update(b)
 return h.hexdigest()
assert not git('status','--porcelain','--untracked-files=no'), 'Tracked checkout is dirty'
subs=git('submodule','status','--recursive').decode()
assert all(l.startswith(' ') for l in subs.splitlines()),'Uninitialised or mismatched submodule'
files=git('ls-files','--recurse-submodules','-z').split(b'\0');records=[];seen=set()
with tarfile.open(out/'tracked-source.tar.gz','w:gz',compresslevel=3) as t:
 for raw in files:
  if not raw:continue
  n=os.fsdecode(raw);p=root/n
  assert n not in seen and not pathlib.PurePosixPath(n).is_absolute() and '..' not in pathlib.PurePosixPath(n).parts
  seen.add(n)
  if p.is_symlink():
   link=os.readlink(p);assert not os.path.isabs(link) and (p.parent/link).resolve().is_relative_to(root), 'Escaping source symlink: '+n
   records.append({'path':n,'symlink':link})
  else:
   assert p.is_file(),'Missing tracked file '+n
   records.append({'path':n,'size':p.stat().st_size,'sha256':digest(p)})
  t.add(p,arcname='source/'+n,recursive=False)
meta={'source_commit':git('rev-parse','HEAD').decode().strip(),'submodules':subs,'records':records,'archive_sha256':digest(out/'tracked-source.tar.gz'),'scope':'tracked source snapshot; exact dependency archives and final corresponding-source compliance still required'}
(out/'source-index.json').write_text(json.dumps(meta,indent=2)+'\n')
print('TRACKED_SOURCE_RECORDS',len(records))
