#!/usr/bin/env python3
"""SOMA_1101_RED_SIN_ESPERAS: las webs grabadas con velocidad.py (BANCO_GRABA), servidas como las sirve Internet: HTTPS con HTTP/2 y HTTP/1.1, cada servidor con su
certificado, detras de un intermediario CONNECT que pone la distancia y el ancho de banda. A diferencia de BANCO_REPITE + BANCO_RTT, aqui se abren las conexiones de
verdad: se nota cuantas hay a la vez, cuantas se cierran y lo que cuesta cada apreton de manos. Necesita: pip install h2 trustme.

    python3 tools/banco_web/red_lejana.py CARPETA RTT_MS MBIT PUERTO [CA.pem]
    HTTPS_PROXY=http://127.0.0.1:PUERTO SSL_CERT_FILE=CA.pem BANCO_DNS=25 BANCO_ZOC=32 build/banco/motor https://www.elmundo.es/ -q -f "performance.timing.loadEventEnd>0" ...
    printf 'GET /\n' | nc 127.0.0.1 PUERTO+2      cuantas conexiones y peticiones ha habido

BANCO_DNS=ms y BANCO_ZOC=n ponen lo que tarda el DNS (con el proceso parado) y las conexiones que deja el nucleo; BANCO_NUCLEO=ms imita la red de antes del 1101."""
import asyncio,ssl,sys,os,struct,gzip,time,subprocess,tempfile,heapq
from pathlib import Path
import h2.connection,h2.config,h2.events,trustme
D=Path(sys.argv[1]); RTT=float(sys.argv[2])/1000; BW=float(sys.argv[3])*1e6/8; PORT=int(sys.argv[4]); R=Path(__file__).resolve().parents[2]
C=['ctype','charset','acao','acac','status']
with tempfile.TemporaryDirectory() as t:
    c=Path(t)/'m.c'; c.write_text('#include <stdio.h>\n#include <stddef.h>\n#include "web_net.h"\nint main(void){printf("%zu",sizeof(struct wn_resp));'+''.join('printf(" %%zu",offsetof(struct wn_resp,%s));'%x for x in C)+'}')
    subprocess.run(['gcc','-w']+['-I'+str(R/x) for x in('src','src/apps','src/core','src/net')]+[str(c),'-o',t+'/m'],check=True)
    v=list(map(int,subprocess.run([t+'/m'],capture_output=True,text=True).stdout.split())); SZ=v[0]; O=dict(zip(C,v[1:]))
def H(m,u,b=b''):
    x=1469598103934665603
    for c in m.encode()+u.split('#')[0].encode()+b: x=((x^c)*1099511628211)&(2**64-1)
    return '%016x'%x
CA=trustme.CA(); CA.cert_pem.write_to_path(sys.argv[5] if len(sys.argv)>5 else '/tmp/ca_banco.pem'); CT={}
def ctx(name):
    if name not in CT:
        x=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); CA.issue_cert(name).configure_cert(x); x.set_alpn_protocols(['h2','http/1.1']); CT[name]=x
    return CT[name]
base=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER); CA.issue_cert('x.test').configure_cert(base); base.set_alpn_protocols(['h2','http/1.1'])
def sni(s,name,c):
    if name: s.context=ctx(name)
base.sni_callback=sni
GZ={}; ST={'con':0,'pet':0,'no':0}
CACHE=os.environ.get('CACHE')                                            # CACHE=segundos: lo que no es HTML ni JSON se puede guardar ese tiempo y trae ETag
def responde(m,u,b,si=None):
    if u.startswith('https://medida.banco/'): open(os.environ['MARCA'],'a').write(u[26:]+'\n'); return 204,[],b''
    ST['pet']+=1; k=H(m,u,b); f=D/k
    if not f.exists(): f=D/(k+'v')
    if not f.exists(): ST['no']+=1; return 404,[('content-type','text/plain'),('access-control-allow-origin','*')],b''
    if si and si.strip('"')==k: ST['304']=ST.get('304',0)+1; return 304,[x for x in GZ.get(k,(0,[]))[1] if x[0]!='content-encoding'],b''
    if k in GZ: return GZ[k]
    a=f.read_bytes(); s=lambda o,n: a[o:o+n].split(b'\0')[0].decode('latin-1'); n=struct.unpack_from('I',a,SZ)[0]; body=a[SZ+4:SZ+4+n]; ct=s(O['ctype'],96) or 'text/plain'; cs=s(O['charset'],24)
    h=[('content-type',ct+('; charset='+cs if cs else ''))]; ac=s(O['acao'],200)
    if ac: h.append(('access-control-allow-origin',ac))
    if struct.unpack_from('i',a,O['acac'])[0]: h.append(('access-control-allow-credentials','true'))
    if os.environ.get('MARCA') and ct.startswith('text/html') and not ST.get('doc'):     # MARCA=archivo: la primera pagina apunta ahi sus tiempos
        ST['doc']=1; body+=b"<script>addEventListener('load',function(){setTimeout(function(){var t=performance.timing,s=t.navigationStart,p=performance.getEntriesByType('paint').filter(function(x){return x.name=='first-contentful-paint'})[0];new Image().src='https://medida.banco/fin?FCP='+(p?p.startTime|0:-1)+'&DCL='+(t.domContentLoadedEventEnd-s)+'&load='+(t.loadEventEnd-s)},0)})</script>"
    if not ct.startswith(('image/','font/','video/')) and len(body)>500: body=gzip.compress(body,6); h.append(('content-encoding','gzip'))
    if CACHE and not ct.startswith(('text/html','application/json')): h+=[('cache-control','max-age='+CACHE),('etag','"'+k+'"')]
    GZ[k]=(struct.unpack_from('i',a,O['status'])[0],h,body); return GZ[k]
async def h2srv(r,w):
    c=h2.connection.H2Connection(h2.config.H2Configuration(client_side=False,header_encoding='utf-8')); c.initiate_connection(); w.write(c.data_to_send()); P={}; Q={}
    def empuja():
        for sid in list(Q):
            d=Q[sid]
            while d:
                n=min(len(d),c.local_flow_control_window(sid),c.max_outbound_frame_size)
                if n<=0: break
                c.send_data(sid,bytes(d[:n])); d=d[n:]
            if d: Q[sid]=d
            else: c.end_stream(sid); del Q[sid]
    try:
        while True:
            x=await r.read(65536)
            if not x: break
            for e in c.receive_data(x):
                if isinstance(e,h2.events.RequestReceived): P[e.stream_id]=[dict(e.headers),b'']
                elif isinstance(e,h2.events.DataReceived): P[e.stream_id][1]+=e.data; c.acknowledge_received_data(e.flow_controlled_length,e.stream_id)
                elif isinstance(e,h2.events.StreamReset): Q.pop(e.stream_id,None)
                elif isinstance(e,h2.events.StreamEnded):
                    hd,b=P.pop(e.stream_id); st,h,bd=responde(hd[':method'],'https://'+hd[':authority']+hd[':path'],b,hd.get('if-none-match'))
                    c.send_headers(e.stream_id,[(':status',str(st)),('content-length',str(len(bd)))]+h); Q[e.stream_id]=memoryview(bd)
            empuja(); w.write(c.data_to_send()); await w.drain()
    except Exception as ex: pass
    w.close()
async def h1srv(r,w,host):
    try:
        while True:
            l=(await r.readline()).decode('latin-1').split()
            if len(l)<3: break
            n=0; ho=host; si=None
            while True:
                q=(await r.readline()).decode('latin-1').strip()
                if not q: break
                if q.lower().startswith('content-length:'): n=int(q[15:])
                if q.lower().startswith('if-none-match:'): si=q[14:].strip()
                if q.lower().startswith('host:'): ho=q[5:].strip()
            b=await r.readexactly(n) if n else b''; st,h,bd=responde(l[0],'https://'+ho+l[1],b,si)
            w.write(('HTTP/1.1 %d OK\r\ncontent-length: %d\r\n'%(st,len(bd))+''.join('%s: %s\r\n'%x for x in h)+'\r\n').encode()+bd); await w.drain()
    except Exception: pass
    w.close()
async def tls(r,w):
    o=w.get_extra_info('ssl_object')
    if o.selected_alpn_protocol()=='h2': await h2srv(r,w)
    else: await h1srv(r,w,'')
libre=[0.0]
async def linea(r,w,baja):
    q=asyncio.Queue()
    async def sale():
        while True:
            t,d=await q.get(); z=t-time.monotonic()
            if z>0: await asyncio.sleep(z)
            if d is None: w.close(); return
            w.write(d)
            try: await w.drain()
            except Exception: return
    s=asyncio.ensure_future(sale())
    try:
        while True:
            d=await r.read(16384); a=time.monotonic()
            if not d: break
            if baja and BW>0:
                libre[0]=max(libre[0],a)+len(d)/BW; a=libre[0]
            await q.put((a+RTT/2,d))
            if baja and BW>0 and libre[0]-time.monotonic()>0.05: await asyncio.sleep(libre[0]-time.monotonic()-0.03)
    except Exception: pass
    await q.put((time.monotonic()+RTT/2,None)); await s
async def inter(r,w):
    l=(await r.readline()).decode().split()
    while (await r.readline()).strip(): pass
    ST['con']+=1; await asyncio.sleep(RTT); r2,w2=await asyncio.open_connection('127.0.0.1',PORT+1); w.write(b'HTTP/1.1 200 OK\r\n\r\n')
    await asyncio.gather(linea(r,w2,False),linea(r2,w,True))
async def info(r,w):
    await r.readline(); w.write((str(ST)+'\n').encode()); ST.update(con=0,pet=0,no=0); await w.drain(); w.close()
async def main():
    if os.environ.get('DIRECTO'): await asyncio.start_server(tls,os.environ['DIRECTO'],443,ssl=base)      # para SOMA en QEMU con lazo.c: la distancia la pone el cable
    await asyncio.start_server(tls,'127.0.0.1',PORT+1,ssl=base); await asyncio.start_server(info,'127.0.0.1',PORT+2); s=await asyncio.start_server(inter,'127.0.0.1',PORT); await s.serve_forever()
asyncio.run(main())
