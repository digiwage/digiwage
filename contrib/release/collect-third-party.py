#!/usr/bin/env python3
"""Collect dependency notices from checksum-pinned source archives. Not a legal compliance certification."""
import argparse,hashlib,json,pathlib,re,tarfile
p=argparse.ArgumentParser(); p.add_argument('--sources',required=True); p.add_argument('--host',required=True); p.add_argument('--output',required=True); p.add_argument('--index'); a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[2]
rows=json.loads((root/'contrib/release/dependency-sources.json').read_text())
rows=[r for r in rows if a.host=='all' or a.host in r['hosts']]
if not rows: raise SystemExit('No dependency inventory for host '+a.host)
pat=re.compile(r'^(licen[cs]e(?:[._-].*)?|copying(?:[._-].*)?|copyright(?:[._-].*)?|notice(?:[._-].*)?|authors(?:[._-].*)?|legal(?:[._-].*)?|ftl\.txt|ofl\.txt|qt_attribution\.json|license\.terms)$',re.I)
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()
index=[]; groups=[]; failures=[]
for r in sorted(rows,key=lambda x:x['file']):
    name=r['file']; path=pathlib.Path(a.sources)/name
    if not path.is_file() or sha(path)!=r['sha256']: failures.append('missing/mismatched '+name); continue
    byhash={}; skipped=[]; found=0
    with tarfile.open(path,'r:*') as t:
        for m in t:
            pp=pathlib.PurePosixPath(m.name)
            if pp.is_absolute() or '..' in pp.parts or '\\' in m.name or any(ord(c)<32 for c in m.name): raise SystemExit('Unsafe archive member '+name)
            if not (pat.fullmatch(pp.name) or any(x.lower() in ('licenses','licences') for x in pp.parts[:-1])): continue
            if m.isdir(): continue
            if not m.isfile() or m.size>4*1024*1024:
                skipped.append({'member':m.name,'type':m.type.decode(errors='replace'),'size':m.size,'linkname':m.linkname}); continue
            b=t.extractfile(m).read(); digest=hashlib.sha256(b).hexdigest(); found+=1
            if digest not in byhash: byhash[digest]=[[],b]
            byhash[digest][0].append(m.name)
    # Old XCB keysyms releases place the licence in the actual C source.
    # SQLite's public-domain dedication is carried in its amalgamation header.
    if name == 'xcb-util-keysyms-0.4.0.tar.bz2' or name == 'sqlite-autoconf-3550000.tar.gz':
        header_found=False
        with tarfile.open(path,'r:*') as t:
            for m in t:
                pp=pathlib.PurePosixPath(m.name)
                if not m.isfile() or pp.is_absolute() or '..' in pp.parts: continue
                if name.startswith('xcb-') and not m.name.endswith('/keysyms/keysyms.c'): continue
                if name.startswith('sqlite-') and pp.name != 'sqlite3.c': continue
                raw=t.extractfile(m).read(65536)
                for match in re.finditer(rb'/\*.*?\*/',raw,re.S):
                    block=match.group(0); lower=block.lower()
                    if name.startswith('xcb-'):
                        # X11/MIT text can be split into copyright and permission paragraphs inside one block.
                        if b'permission is hereby granted' not in lower or b'copyright' not in lower or b'as is' not in lower: continue
                    else:
                        if b'the author disclaims copyright' not in lower and not (b'public domain' in lower and b'copyright' in lower): continue
                    digest=hashlib.sha256(block).hexdigest(); byhash[digest]=[[m.name+' [verbatim source header]'],block]; found+=1; header_found=True
                    break
        if not header_found: failures.append('required source-header notice not found in '+name)
    for digest,(names,b) in sorted(byhash.items()):
        groups.append(('===== '+name+' : '+', '.join(sorted(names))+' =====\n').encode()+b+b'\n')
        index.append({'archive':name,'paths':sorted(names),'sha256':digest,'size':len(b)})
    if not found:
        # SQLite is explicitly public domain; its release may not include a standalone notice.
        # Preserve the source archive and require legal review rather than inventing a licence.
        failures.append('no selected notice text in '+name)
    if skipped: index.append({'archive':name,'nonregular_or_oversize':skipped})
output=pathlib.Path(a.output); output.parent.mkdir(parents=True,exist_ok=True)
output.write_bytes(b'External dependency notice inventory (includes build-time sources; not proof of linkage or licence compliance).\n\n'+b'\n'.join(groups))
if a.index: pathlib.Path(a.index).write_text(json.dumps({'entries':index,'failures':failures},indent=2)+'\n')
if failures: raise SystemExit('\n'.join(failures))
