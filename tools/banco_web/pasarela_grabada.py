#!/usr/bin/env python3
"""SOMA_1030: las webs grabadas por velocidad.py, servidas a un SOMA de verdad en QEMU. Hace de pasarela (el invitado la ve en 10.0.2.2:8096, como
tools/web_gateway.py), pero contesta con lo grabado y sin red: la misma web cada vez, tambien en el proceso del navegador y no solo en el banco.
  python3 tools/banco_web/pasarela_grabada.py [ms] &        ms: lo que tarda en contestar cada peticion (0)
  python3 tools/soma_viva.py arranca --cpu max --nucleos 4 --memoria 3G --cmds "navegador https://www.bbc.com/"
Lo que se pide y cuando queda en /tmp/pasarela.log. Hace falta gcc (para saber como esta grabada struct wn_resp)."""
import gzip, http.server, os, struct, subprocess, sys, tempfile, time, urllib.parse
from pathlib import Path
R = Path(__file__).resolve().parent.parent.parent
def medidas():
    with tempfile.TemporaryDirectory() as t:
        c = Path(t) / "m.c"; c.write_text('#include <stdio.h>\n#include <stddef.h>\n#include "web_net.h"\nint main(void) { printf("%zu %zu %zu", sizeof(struct wn_resp), offsetof(struct wn_resp, ctype), offsetof(struct wn_resp, charset)); return 0; }\n')
        subprocess.run(["gcc", "-w"] + ["-I" + str(R / x) for x in ("src", "src/apps", "src/core", "src/net")] + [str(c), "-o", t + "/m"], check=True)
        return map(int, subprocess.run([t + "/m"], capture_output=True, text=True).stdout.split())
SZ, CT, CS = medidas(); D = Path(os.environ.get("SOMA_VELOCIDAD", "/tmp/velocidad")); RTT=float(sys.argv[1])/1000 if len(sys.argv)>1 else 0
def h(m,u,b=b''):
    x=1469598103934665603
    for c in m.encode()+u.split('#')[0].encode()+b: x=((x^c)*1099511628211)&(2**64-1)
    return '%016x'%x
IDX={}
for d in D.iterdir():
    for f in d.iterdir(): IDX.setdefault(f.name,f)
T0=time.time(); LOG=open('/tmp/pasarela.log','w',buffering=1)
def s(b): return b.split(b'\0')[0].decode('latin-1')
class H(http.server.BaseHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(self,*a): pass
    def handle_one_request(self):
        try: super().handle_one_request()
        except OSError: self.close_connection=True
    def r(self):
        n=int(self.headers.get('Content-Length') or 0); b=self.rfile.read(n) if n else b''
        q=dict(urllib.parse.parse_qsl(urllib.parse.urlsplit(self.path).query)); u=q.get('url',''); m=self.headers.get('X-Soma-Method') or 'GET'
        k=h(m,u,b); f=IDX.get(k) or IDX.get(k+'v'); time.sleep(RTT); st=404; body=b''; ct='text/plain'; cab={}
        if f:
            a=f.read_bytes(); st=struct.unpack_from('i',a,0)[0]; ct=s(a[CT:CT+96]) or 'text/plain'; cs=s(a[CS:CS+24]); p=SZ
            def le():
                nonlocal p
                n=struct.unpack_from('I',a,p)[0]; x=a[p+4:p+4+n]; p+=4+n; return x
            body=le(); hd=le()
            if f.name.endswith('v'): st=struct.unpack_from('i',a,p)[0]; p+=4; hd=le(); le(); body=le()
            for l in hd.decode('latin-1').split('\r\n')[1:]:
                if ':' in l:
                    x,y=l.split(':',1)
                    if x.lower().startswith('access-control') or x.lower()=='cache-control': cab[x]=y.strip()
            if cs: ct+='; charset='+cs
        LOG.write('%7.3f %d %s %d %s\n'%(time.time()-T0,st,m,len(body),u[:150]))
        z=gzip.compress(body,1) if len(body)>500 and not ct.startswith(('image','font')) else None
        self.send_response(200); self.send_header('X-Soma-Status',str(st)); self.send_header('X-Soma-Gateway','3 webp svg'); self.send_header('Content-Type',ct)
        for x,y in cab.items(): self.send_header(x,y)
        if z: self.send_header('Content-Encoding','gzip'); body=z
        self.send_header('Content-Length',str(len(body))); self.end_headers(); self.wfile.write(body)
    do_GET=do_POST=r
class S(http.server.ThreadingHTTPServer): daemon_threads=True
S(('0.0.0.0',8096),H).serve_forever()
