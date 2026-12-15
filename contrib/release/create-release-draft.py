#!/usr/bin/env python3
"""Create a populated draft only, on a separately authorised future version tag."""
import hashlib,json,os,pathlib,re,subprocess
P=pathlib.Path
repo=os.environ['GITHUB_REPOSITORY']; tag=os.environ['GITHUB_REF_NAME']; commit=os.environ['GITHUB_SHA']; root=P('release-assets')
def need(ok,msg):
    if not ok: raise RuntimeError(msg)
def gh(*a): return subprocess.check_output(['gh',*a],text=True).strip()
def api(path): return json.loads(gh('api',path))
def digest(p):
    h=hashlib.sha256()
    with p.open('rb') as f:
        for b in iter(lambda:f.read(1024*1024),b''): h.update(b)
    return h.hexdigest()
need(os.environ['GITHUB_EVENT_NAME']=='push' and os.environ['GITHUB_REF']=='refs/tags/'+tag and re.fullmatch(r'v3\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?',tag),'Not a release tag push')
need(tag not in {'v3.0.0','v3.0.1'},'Protected historical release')
need(tag==os.environ['APPROVED_TAG'] and commit==os.environ['APPROVED_SHA'],'Release not authorised')
need(api(f'repos/{repo}/commits/{tag}')['sha']==commit,'Tag moved')
need(api(f'repos/{repo}/compare/{commit}...digiwage-v3')['status'] in {'identical','ahead'},'Release not on production ancestry')
files={p.name:p for p in root.iterdir()}; checks={}
for line in (root/'SHA256SUMS.txt').read_text().splitlines():
    h,n=line.split('  ',1); need(re.fullmatch('[0-9a-f]{64}',h) and n not in checks,'Invalid checksum inventory'); checks[n]=h
need(set(files)==set(checks)|{'SHA256SUMS.txt'},'Unexpected asset inventory')
for n,h in checks.items(): need(files[n].is_file() and not files[n].is_symlink() and digest(files[n])==h,'Checksum mismatch '+n)
need(json.loads(files['BUILD_PROVENANCE.json'].read_text())['GITHUB_SHA']==commit,'Wrong staged commit')
# Enumerate drafts as well as published releases. Never overwrite or delete a release.
releases=json.loads(gh('api','--paginate','--slurp',f'repos/{repo}/releases?per_page=100'))
need(not any(r['tag_name']==tag or r['name']=='DigiWage Core '+tag for page in releases for r in page),'Existing draft/release; manual inspection required')
args=['release','create',tag,'--repo',repo,'--verify-tag','--draft','--title','DigiWage Core '+tag,'--notes','Automated release candidate. Review all wallet packages, SHA256SUMS, source and relinking materials and licensing obligations before publishing. No full native GUI or historical-chain acceptance implied.']
if '-' in tag: args.append('--prerelease')
print(gh(*args,*[str(p) for p in sorted(files.values())]),flush=True)
releases=json.loads(gh('api','--paginate','--slurp',f'repos/{repo}/releases?per_page=100'))
matches=[r for page in releases for r in page if r['name']=='DigiWage Core '+tag and r['draft']]
need(len(matches)==1,'Cannot identify unique draft; inspect manually')
r=matches[0]; need(r['tag_name']==tag or r['tag_name'].startswith('untagged-'),'Unexpected draft tag')
assets=json.loads(gh('api','--paginate','--slurp',f'repos/{repo}/releases/{r["id"]}/assets?per_page=100'))
assets=[a for page in assets for a in page]; need(len(assets)==len(files) and {a['name'] for a in assets}==set(files),'Draft asset inventory mismatch')
for a in assets:
    p=files[a['name']]; need(a['state']=='uploaded' and a['size']==p.stat().st_size and a.get('digest')=='sha256:'+digest(p),'Remote asset mismatch '+p.name)
print('DRAFT_ASSETS_VERIFIED',len(assets),'RELEASE_ID',r['id'],'URL',r['html_url'],flush=True)
print('PUBLICATION=MANUAL_REVIEW_REQUIRED; EXISTING_TAG='+tag,flush=True)
