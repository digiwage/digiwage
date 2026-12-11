#!/usr/bin/env python3
"""Stage same-run release materials; never publish a release from this helper."""
import hashlib, json, os, pathlib, re, shutil, sys, tarfile
P = pathlib.Path
HOSTS = {'x86_64-pc-linux-gnu','aarch64-linux-gnu','x86_64-w64-mingw32','x86_64-apple-darwin','arm64-apple-darwin'}
def need(ok, msg):
    if not ok: raise RuntimeError(msg)
def sha(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()
def regular(p):
    need(p.is_file() and not p.is_symlink() and p.stat().st_size>0, 'Missing or invalid '+str(p)); return p
def load(p): return json.loads(regular(p).read_text())
def rows():
    data=load(P('contrib/release/dependency-sources.json')); seen=set()
    for r in data:
        n=r['file']; need(re.fullmatch(r'[A-Za-z0-9_.+-]+',n) and n not in {'.','..'} and n not in seen, 'Bad dependency name '+n)
        need(re.fullmatch('[0-9a-f]{64}',r['sha256']) and set(r['hosts'])<=HOSTS,'Invalid dependency pin '+n); seen.add(n)
    need(data,'Empty dependency list'); return data
def verified(p,digest):
    need(sha(regular(p))==digest,'SHA mismatch '+str(p)); return p
def capture(host):
    need(host in HOSTS,'Unknown target'); out=P('release-dependency-sources'); out.mkdir()
    selected=[r for r in rows() if host in r['hosts']]; need(selected,'No dependencies')
    for r in selected:
        p=verified(P('depends/sources')/r['file'],r['sha256']); shutil.copyfile(p,out/p.name)
    print('DEPENDENCY_SOURCES_CAPTURED',host,len(selected))
def assemble():
    out=P('release-assets'); version=os.environ['RELEASE_VERSION']; commit=os.environ['GITHUB_SHA']
    need(re.fullmatch(r'3\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?',version),'Invalid release version')
    provenance=load(out/'BUILD_PROVENANCE.json'); need(provenance['GITHUB_SHA']==commit,'Wrong package commit')
    packages=provenance['packages']; need(len(packages)==7 and len({r['name'] for r in packages})==7,'Wrong package inventory')
    for r in packages: verified(out/r['name'],r['sha256'])
    src=P('downloaded-source'); si=load(src/'source-index.json'); need(si['source_commit']==commit,'Wrong source commit')
    tracked=verified(src/'tracked-source.tar.gz',si['archive_sha256']); need(si['records'],'Empty tracked source index')
    dep=rows(); droot=P('downloaded-dependencies'); rroot=P('downloaded-relink')
    need({p.name for p in droot.iterdir()}=={'release-dependency-sources-'+h for h in HOSTS},'Missing dependency target')
    need({p.name for p in rroot.iterdir()}=={'relink-materials-'+h for h in HOSTS},'Missing relink target')
    paths={}
    for host in sorted(HOSTS):
        folder=droot/('release-dependency-sources-'+host); target=[r for r in dep if host in r['hosts']]
        need({p.name for p in folder.iterdir()}=={r['file'] for r in target},'Unexpected dependency inventory '+host)
        for r in target: paths[r['file']]=verified(folder/r['file'],r['sha256'])
    need(set(paths)=={r['file'] for r in dep},'Incomplete dependency source union')
    scope=out/'SOURCE-MATERIALS-SCOPE.txt'
    scope.write_text('Exact tracked source snapshot, checksum-pinned upstream source archives, and per-target candidate relinking inputs. Review redistribution rights, required installation information and actual relinking capability before publishing. Build and automated tests do not establish all native GUI or historical mainnet upgrade behaviour.\n')
    with tarfile.open(out/f'digiwage-{version}-source-materials.tar','w') as t:
        for p,n in [(tracked,'tracked-source.tar.gz'),(src/'source-index.json','source-index.json'),(P('contrib/release/dependency-sources.json'),'dependency-sources.json'),(scope,scope.name)]: t.add(regular(p),arcname=n,recursive=False)
        for n,p in sorted(paths.items()): t.add(p,arcname='upstream/'+n,recursive=False)
    for host in sorted(HOSTS):
        folder=rroot/('relink-materials-'+host); index=load(folder/'relink-index.json')
        need(index['source_commit']==commit and index['host']==host and index['application_objects']>0,'Wrong relink identity '+host)
        verified(folder/'relink-inputs.tar.gz',index['archive_sha256'])
        names={'relink-inputs.tar.gz','relink-index.json','compile.log','target-toolchain.json','dependency-sources.json','RELINK-SCOPE.txt'}
        need({p.name for p in folder.iterdir()}==names,'Unexpected relink inventory '+host)
        with tarfile.open(out/f'digiwage-{version}-relink-{host}.tar','w') as t:
            for n in sorted(names): t.add(regular(folder/n),arcname=n,recursive=False)
    provenance['source_materials_scope']='Candidate source and relinking materials; legal and relinking review required before publication.'
    provenance['material_assets']=[{'name':p.name,'size':p.stat().st_size,'sha256':sha(p)} for p in sorted(out.iterdir()) if p.name not in {'SHA256SUMS.txt','BUILD_PROVENANCE.json'} and p.name not in {r['name'] for r in packages}]
    (out/'BUILD_PROVENANCE.json').write_text(json.dumps(provenance,indent=2)+'\n')
    assets=[p for p in sorted(out.iterdir()) if p.name!='SHA256SUMS.txt']
    for p in assets: need(regular(p).stat().st_size<2*1024**3,'GitHub asset exceeds limit '+p.name)
    (out/'SHA256SUMS.txt').write_text(''.join(sha(p)+'  '+p.name+'\n' for p in assets))
    print('STAGED_ASSETS',len(assets)+1)
if __name__=='__main__':
    if len(sys.argv)==3 and sys.argv[1]=='capture': capture(sys.argv[2])
    elif sys.argv[1:]==['assemble']: assemble()
    else: raise SystemExit('Usage: stage-release-materials.py capture HOST | assemble')
