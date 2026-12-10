#!/usr/bin/env python3
import hashlib,json,pathlib,subprocess,sys,platform,shutil
host,out=sys.argv[1:];out=pathlib.Path(out)
def run(args):
 p=subprocess.run(args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True);return {'rc':p.returncode,'output':p.stdout}
commands=[['git','rev-parse','HEAD'],['git','submodule','status','--recursive'],['make','--version'],['uname','-a']]
for c in [host+'-g++','g++','clang++','ld','ar','xcodebuild','xcrun','sw_vers','dpkg-query','brew']:
 if shutil.which(c):commands.append([c,'-W'] if c=='dpkg-query' else [c,'list','--versions'] if c=='brew' else [c,'--show-sdk-path'] if c=='xcrun' else [c] if c=='sw_vers' else [c,'-version'] if c=='xcodebuild' else [c,'--version'])
(out/'target-toolchain.json').write_text(json.dumps({'host':host,'platform':platform.platform(),'commands':{' '.join(c):run(c) for c in commands}},indent=2)+'\n')
# Retain target depends source hashes; verified full cache lives separately on Mac.
inv=json.loads(pathlib.Path('contrib/release/dependency-sources.json').read_text());(out/'dependency-sources.json').write_text(json.dumps(inv,indent=2)+'\n')
(out/'RELINK-SCOPE.txt').write_text('Candidate inputs and exact verbose build log; not final proof of relinking or licensing. Reconstruct linker command and replace/rebuild libraries using corresponding source. System development files and platform toolchains may be required.\n')
