#!/usr/bin/env python3
"""Capture candidate application/depends link inputs. Not proof of complete relinkability."""
import argparse, hashlib, json, pathlib, subprocess, tarfile, os
p=argparse.ArgumentParser(); p.add_argument('--host',required=True); p.add_argument('--output',required=True); a=p.parse_args()
root=pathlib.Path.cwd(); out=pathlib.Path(a.output); out.mkdir(exist_ok=True); prefix=root/'depends'/a.host
if not prefix.is_dir(): raise SystemExit('Missing target depends prefix')
# Capture build objects, archives, generated headers and metadata; do not capture
# credentials, environment dumps, wallet files, or unrelated runner files.
files=[]; external_aliases=[]
for base in [root/'src',prefix]:
    for f in base.rglob('*'):
        if '.git' in f.parts: continue
        selected = f.suffix in ('.o','.obj','.lo','.a','.lib','.la','.prl','.pc','.h','.hpp','.rsp','.d','.pro','.pri','.prf','.cmake','.dll','.dylib','.so') or '.so.' in f.name or f.name in ('Makefile','config.site','qmake.conf','libtool')
        if not selected and (prefix/'include') not in f.parents: continue
        if f.is_symlink() and (not f.is_file() or not f.resolve().is_relative_to(root)):
            external_aliases.append({'path':str(f.relative_to(root)),'target':os.readlink(f)}); continue
        if f.is_file(): files.append(f)
for n in ('Makefile','config.status','libtool','test/config.ini'):
    f=root/n
    if f.is_file() and not f.is_symlink(): files.append(f)
files=sorted(set(files)); objects=[f for f in files if f.suffix in ('.o','.obj','.lo') and root/'src' in f.parents]
if not objects: raise SystemExit('No application object files retained')
def digest(f):
    h=hashlib.sha256()
    with f.open('rb') as s:
        for b in iter(lambda:s.read(1024*1024),b''): h.update(b)
    return h.hexdigest()
records=[{'path':str(f.relative_to(root)),'size':f.stat().st_size,'sha256':digest(f)} for f in files]
with tarfile.open(out/'relink-inputs.tar.gz','w:gz',compresslevel=3,dereference=True) as t:
    for f in files: t.add(f,arcname=str(f.relative_to(root)),recursive=False)
meta={'source_commit':subprocess.check_output(['git','rev-parse','HEAD'],text=True).strip(),'host':a.host,'records':records,'application_objects':len(objects),'external_or_broken_aliases':external_aliases,'archive_sha256':digest(out/'relink-inputs.tar.gz'),'scope':'candidate relink inputs only; no modified-library relinking proof; final corresponding source and legal review pending'}
(out/'relink-index.json').write_text(json.dumps(meta,indent=2)+'\n')
print('RELINK_INPUTS_COLLECTED',len(files),'APPLICATION_OBJECTS',len(objects))
