#!/usr/bin/env python3
import http.server, pathlib, tempfile, subprocess, ssl, threading, shutil, sys, os, json, socket
root=pathlib.Path.cwd();out=(root/sys.argv[1]).resolve();out.mkdir(parents=True,exist_ok=True)
def call(args,cwd,log):
 with (out/log).open('wb') as f: subprocess.run(args,cwd=cwd,stdout=f,stderr=subprocess.STDOUT,check=True,timeout=180)
with tempfile.TemporaryDirectory(prefix='digiwage-https-') as tmp:
 p=pathlib.Path(tmp);(p/'qt').mkdir();(p/'broken-ca-link').symlink_to(p/'missing-ca-directory')
 for n in ['digiwageversionchecker.cpp','digiwageversionchecker.h']:shutil.copyfile(root/'src/qt'/n,p/'qt'/n)
 # Start a loopback-only listener with an OS-assigned port; compile only the checker and its moc.
 server=http.server.ThreadingHTTPServer(('127.0.0.1',0),http.server.BaseHTTPRequestHandler)
 port=server.server_address[1];server.server_close()
 hdr=p/'qt/digiwageversionchecker.h';s=hdr.read_text();orig='https://api.github.com/repos/digiwage/digiwage/releases?per_page=30';assert s.count(orig)==1;hdr.write_text(s.replace(orig,f'https://localhost:{port}/releases'))
 (p/'probe.cpp').write_text(r"""#include <QCoreApplication>
#include <QSslConfiguration>
#include <QSslCertificate>
#include <QSslSocket>
#include <QFileInfo>
#include <QTimer>
#include <QDebug>
#include <QStringList>
#include <qt/digiwageversionchecker.h>
int main(int argc,char **argv) {
 QCoreApplication app(argc,argv);
 if (argc!=3 || !QSslSocket::supportsSsl()) return 3;
 const auto certs=QSslCertificate::fromPath(QString::fromLocal8Bit(argv[1]));
 if(certs.isEmpty()) return 4;
 auto cfg=QSslConfiguration::defaultConfiguration(); cfg.setCaCertificates(certs); QSslConfiguration::setDefaultConfiguration(cfg);
 if (!QSslCertificate::fromPath(QString()).isEmpty()) return 5;
 const QFileInfo broken(QStringLiteral("broken-ca-link"));
 if (!broken.isSymLink() || !broken.canonicalFilePath().isEmpty()) return 8;
 if (!QSslCertificate::fromPath(broken.canonicalFilePath()).isEmpty()) return 9;
 bool expect=QString::fromLocal8Bit(argv[2])==QStringLiteral("yes");
 DigiWageVersionChecker checker;
 QObject::connect(&checker,&DigiWageVersionChecker::newVersionAvailable,&app,[&](const QString &v){qInfo()<<"VERSION_SIGNAL"<<v; app.exit(expect && v==QStringLiteral("99.0.0") ? 0:6);});
 QTimer::singleShot(7000,&app,[&]{app.exit(expect?7:0);});
 QTimer::singleShot(0,&checker,&DigiWageVersionChecker::checkAsync);
 qInfo()<<"TLS_BACKEND"<<QSslSocket::sslLibraryVersionString(); return app.exec();
}
""")
 # Use the actual generated Makefile, retained MOC object, and exact static libraries.
 # No qmake, new Qt build, or system Qt installation is needed.
 import shlex
 mf={}
 for line in (root/'src/Makefile').read_text().splitlines():
  match=__import__('re').fullmatch(r'([A-Za-z_][A-Za-z0-9_]*) = (.*)',line)
  if match: mf[match[1]]=match[2]
 oldroot=mf['abs_top_builddir']
 def flags(name):
  value=mf[name].replace(oldroot,str(root))
  if '$' in value or '`' in value: raise RuntimeError('Unexpanded Makefile flags: '+name)
  return shlex.split(value)
 moc=root/'src/qt/libbitcoinqt_a-moc_digiwageversionchecker.o'
 if not moc.is_file(): raise RuntimeError('Original compiled MOC object not retained')
 prefix=root/'depends/x86_64-pc-linux-gnu/lib'
 for name in ['libQt5Network.a','libQt5Core.a','libssl.a','libcrypto.a','libqtpcre2.a']:
  if not (prefix/name).is_file(): raise RuntimeError('Missing original static library: '+name)
 args=flags('CXX')+flags('CXXFLAGS')+flags('CPPFLAGS')+flags('QT_NETWORK_CFLAGS')+['-DHAVE_CONFIG_H','-fPIC','-I'+str(p),'-I'+str(root/'src'),str(p/'probe.cpp'),str(p/'qt/digiwageversionchecker.cpp'),str(moc)]+flags('LDFLAGS')+flags('QT_NETWORK_LIBS')+['-o',str(p/'probe')]
 (out/'https-link-command.json').write_text(json.dumps(args,indent=2)+'\n')
 call(args,p,'https-compile.log')
 def openssl(args):subprocess.run(['openssl',*args],cwd=p,check=True,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,timeout=30)
 for name in ['trusted','untrusted']:
  openssl(['req','-x509','-newkey','rsa:2048','-nodes','-days','1','-subj','/CN='+name+' test CA','-keyout',name+'.key','-out',name+'.pem','-addext','basicConstraints=critical,CA:TRUE'])
 for name,ca,hostname in [('valid','trusted','localhost'),('bad-host','trusted','wrong.invalid'),('untrusted-leaf','untrusted','localhost')]:
  openssl(['req','-new','-newkey','rsa:2048','-nodes','-subj','/CN='+hostname,'-keyout',name+'.key','-out',name+'.csr']);(p/(name+'.ext')).write_text('subjectAltName=DNS:'+hostname+'\nextendedKeyUsage=serverAuth\n');openssl(['x509','-req','-in',name+'.csr','-CA',ca+'.pem','-CAkey',ca+'.key','-CAcreateserial','-days','1','-extfile',name+'.ext','-out',name+'.pem'])
 body=b'[{"tag_name":"v99.0.0","draft":false,"prerelease":false}]';records=[]
 for name,cert,expected in [('valid','valid',True),('wrong-host','bad-host',False),('untrusted','untrusted-leaf',False),('redirect','valid',False),('oversized','valid',False)]:
  requests=[]
  class Handler(http.server.BaseHTTPRequestHandler):
   def do_GET(self):
    requests.append(self.path)
    if name=='redirect' and self.path=='/releases':self.send_response(302);self.send_header('Location','/other');self.end_headers();return
    b=body+(b' '*(2*1024*1024) if name=='oversized' else b'')
    self.send_response(200);self.send_header('Content-Length',str(len(b)));self.send_header('Content-Type','application/json');self.end_headers()
    try:self.wfile.write(b)
    except (BrokenPipeError,ConnectionResetError,ssl.SSLError):pass
   def log_message(self,*a):pass
  srv=http.server.ThreadingHTTPServer(('127.0.0.1',port),Handler);ctx=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);ctx.minimum_version=ssl.TLSVersion.TLSv1_2;ctx.load_cert_chain(str(p/(cert+'.pem')),str(p/(cert+'.key')));srv.socket=ctx.wrap_socket(srv.socket,server_side=True)
  th=threading.Thread(target=srv.serve_forever,daemon=True);th.start()
  try:
   env={k:v for k,v in os.environ.items() if 'proxy' not in k.lower()};env.update(HOME=str(p),NO_PROXY='localhost,127.0.0.1',no_proxy='localhost,127.0.0.1')
   result=subprocess.run([str(p/'probe'),str(p/'trusted.pem'),'yes' if expected else 'no'],cwd=p,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=20)
   (out/('https-'+name+'.log')).write_bytes(result.stdout)
  finally:srv.shutdown();srv.server_close();th.join()
  expected_requests=['/releases'] if name in ('valid','redirect','oversized') else []
  record={'case':name,'rc':result.returncode,'requests':requests,'expected_signal':expected};records.append(record);(out/'https-results.json').write_text(json.dumps(records,indent=2)+'\n')
  assert result.returncode==0 and requests==expected_requests,(record,result.stdout.decode(errors='replace'))
print('HTTPS_RELEASE_CHECKER_CONTROLLED_TESTS=PASS 5/5')
