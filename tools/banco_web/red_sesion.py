#!/usr/bin/env python3
"""SOMA_1020_RED_SESION: que un SOMA en QEMU abra webs de verdad, con su propio TLS, desde una sesion de Claude: alli solo se sale por el
proxy de la sesion (HTTPS_PROXY). Hace de DNS (todo nombre vale 198.18.0.80) y de rele de los puertos 443 y 80: lee el nombre (SNI o Host)
y pide el tunel al proxy. No descifra nada ni quita ninguna comprobacion. Necesita ser root.

    python3 tools/banco_web/red_sesion.py &                 deja el rele en marcha (LOG en /tmp/red_sesion.log)
    echo 'nameserver 198.18.0.80' > /tmp/resolv_sesion
    unshare -m sh -c "mount --bind /tmp/resolv_sesion /etc/resolv.conf && exec python3 tools/soma_viva.py arranca --iso build/soma.iso \\
        --cpu max --nucleos 2 --memoria 4G --red 10.0.3.0/24 --cmds '@6000;dhcp;navegador diagnostico www.elmundo.es www.rtve.es'"
    python3 tools/soma_viva.py serie 60                      lo que dice el diagnostico de cada web

Con la red 10.0.2.x de siempre, SOMA usaria la pasarela del anfitrion en vez de su TLS; por eso --red. Si el proxy de la sesion firma los
certificados con una autoridad suya, se le da a SOMA en /etc/tls_confianza.pem (descargar http://10.0.3.2:PUERTO/ca.pem ...)."""
import asyncio, socket, os, urllib.parse, sys, time
P=urllib.parse.urlsplit(os.environ['HTTPS_PROXY']); IP=bytes([198,18,0,80]); LOG=open('/tmp/red_sesion.log','a',1)
class D(asyncio.DatagramProtocol):
    def connection_made(s,t): s.t=t
    def datagram_received(s,d,a):
        i=12
        while d[i]: i+=d[i]+1
        q=d[12:i+5]; t=int.from_bytes(d[i+1:i+3],'big'); an=b'\xc0\x0c\0\1\0\1\0\0\0\x3c\0\4'+IP if t==1 else b''
        s.t.sendto(d[:2]+b'\x81\x80\0\1'+(b'\0\1' if an else b'\0\0')+b'\0\0\0\0'+q+an,a)
def sni(b):
    try:
        i=43; i+=1+b[i]; i+=2+int.from_bytes(b[i:i+2],'big'); i+=1+b[i]; e=i+2+int.from_bytes(b[i:i+2],'big'); i+=2
        while i<e:
            t=int.from_bytes(b[i:i+2],'big'); l=int.from_bytes(b[i+2:i+4],'big')
            if t==0: n=int.from_bytes(b[i+7:i+9],'big'); return b[i+9:i+9+n].decode()
            i+=4+l
    except IndexError: pass
async def pasa(r,w):
    try:
        while (d:=await r.read(65536)): w.write(d); await w.drain()
    except OSError: pass
    finally:
        try: w.close()
        except Exception: pass
async def cli(r,w):
    try:
        port=w.get_extra_info('sockname')[1]; b=await asyncio.wait_for(r.read(4096),20)
        if port==443:
            while len(b)<5 or len(b)<5+int.from_bytes(b[3:5],'big'): b+=await asyncio.wait_for(r.read(4096),20)
            n=sni(b)
        else:
            n=[x.split(b':')[1].strip().decode() for x in b.split(b'\r\n') if x.lower().startswith(b'host:')][0]
        LOG.write('%s %s %d\n'%(time.strftime('%H:%M:%S'),n,port))
        if not n: w.close(); return
        R,W=await asyncio.open_connection(P.hostname,P.port); W.write(('CONNECT %s:%d HTTP/1.1\r\nHost: %s:%d\r\n\r\n'%(n,port,n,port)).encode()); h=await R.readuntil(b'\r\n\r\n')
        if b' 200' not in h.split(b'\r\n')[0]: LOG.write('NO %s %s\n'%(n,h[:60])); w.close(); W.close(); return
        W.write(b); await asyncio.gather(pasa(r,W),pasa(R,w))
    except Exception as e: LOG.write('ERR %r\n'%e); w.close()
def direccion():                                                      # 198.18.0.80 en lo:1
    import fcntl, struct
    q=lambda ip: struct.pack('16sH2s4s8s',b'lo:1',socket.AF_INET,b'\0\0',socket.inet_aton(ip),b'\0'*8); k=socket.socket()
    fcntl.ioctl(k,0x8916,q('198.18.0.80')); fcntl.ioctl(k,0x891c,q('255.255.255.255'))
async def main():
    direccion()
    l=asyncio.get_running_loop(); await l.create_datagram_endpoint(D,local_addr=('198.18.0.80',53))
    for p in(443,80): await asyncio.start_server(cli,'198.18.0.80',p,backlog=100)
    print('listo',flush=True); await asyncio.Event().wait()
asyncio.run(main())
