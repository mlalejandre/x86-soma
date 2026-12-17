"""SOMA_371_VPN: la VPN WireGuard de SOMA.
  - ChaCha20-Poly1305 contra OpenSSL (biblioteca cryptography), BLAKE2s y HMAC-BLAKE2s contra hashlib, Poly1305 suelto
  - tests/test_vpn_371.c: el .conf, la ruta, los perfiles, el transporte (repeticiones, desorden, manipulacion), temporizadores, basura
  - contra wireguard-go de verdad (si hay wireguard-go, wg e ip y se es root): saludo, ping y UDP por el tunel, con y sin clave
    compartida; con la clave compartida mala o la clave del servidor mala no hay saludo
    python3 tests/test_vpn_371.py"""
import os, random, shutil, socket, subprocess, sys, tempfile, threading, time
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="vpn371_")
CRIPTO = ["src/core/wgcrypto.c"]
NUCLEO = ["src/net/wg_core.c", "src/core/wgcrypto.c", "src/core/tlscrypto.c", "src/core/crypto.c"]
FL = [cc, "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-Isrc/core", "-Isrc/net"]

# ---- primitivas contra OpenSSL / hashlib
src = os.path.join(d, "cr.c"); exe = os.path.join(d, "cr")
open(src, "w").write(r'''#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "wgcrypto.h"
static unsigned char *hx(const char*s,size_t*n){*n=strlen(s)/2;unsigned char*o=malloc(*n+1);for(size_t i=0;i<*n;i++){unsigned v;sscanf(s+2*i,"%2x",&v);o[i]=(unsigned char)v;}return o;}
static void ph(const unsigned char*p,size_t n){for(size_t i=0;i<n;i++)printf("%02x",p[i]);}
int main(int c,char**v){(void)c;size_t a,b,e,f;
 if(!strcmp(v[1],"aead")){unsigned char*k=hx(v[2],&a),*no=hx(v[3],&b),*ad=hx(v[4],&e),*pt=hx(v[5],&f),*ct=malloc(f+1),*bk=malloc(f+1),tag[16];
  aead_sella(k,no,ad,e,pt,f,ct,tag);ph(ct,f);ph(tag,16);int r=aead_abre(k,no,ad,e,ct,f,tag,bk);int ig=!memcmp(bk,pt,f);tag[f%16]^=1;int r2=aead_abre(k,no,ad,e,ct,f,tag,bk);printf(" %d %d %d\n",r,ig,r2);return 0;}
 if(!strcmp(v[1],"b2")){unsigned char*k=hx(v[2],&a),*m=hx(v[3],&b),o[32];int ol=atoi(v[4]);blake2s(o,ol,k,a,m,b);ph(o,ol);printf("\n");return 0;}
 if(!strcmp(v[1],"hmac")){unsigned char*k=hx(v[2],&a),*m=hx(v[3],&b),o[32];hmac_blake2s(k,a,m,b,o);ph(o,32);printf("\n");return 0;}
 if(!strcmp(v[1],"poly")){unsigned char*k=hx(v[2],&a),*m=hx(v[3],&b),o[16];poly1305(o,m,b,k);ph(o,16);printf("\n");return 0;}
 return 1;}''')
r = subprocess.run(FL + [src] + CRIPTO + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila primitivas: " + r.stderr[:300])
SIN_FUGAS = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a): return subprocess.run([exe] + list(a), capture_output=True, text=True, env=SIN_FUGAS).stdout.split()
try:
    from cryptography.hazmat.primitives.ciphers.aead import ChaCha20Poly1305
    from cryptography.hazmat.primitives import poly1305
    ok = 0; N = 120
    for i in range(N):
        k = os.urandom(32); no = os.urandom(12); ad = os.urandom(random.choice([0, 1, 16, 32, 33])); pt = os.urandom(random.choice([0, 1, 15, 16, 17, 64, 65, 300, 1420, 1500, 4000]))
        if run("aead", k.hex(), no.hex(), ad.hex(), pt.hex()) == [ChaCha20Poly1305(k).encrypt(no, pt, ad).hex(), "0", "1", "-1"]: ok += 1
    ck(ok == N, "ChaCha20-Poly1305 igual que OpenSSL y rechaza etiquetas alteradas (%d/%d)" % (ok, N))
    ok = 0
    for i in range(80):
        k = os.urandom(32) if i > 4 else b"\xff" * 32; m = os.urandom(random.randint(0, 400)) if i > 4 else b"\xff" * (16 * i + 3)
        if run("poly", k.hex(), m.hex()) == [poly1305.Poly1305.generate_tag(k, m).hex()]: ok += 1
    ck(ok == 80, "Poly1305 igual que OpenSSL (%d/80)" % ok)
except ImportError:
    print("(sin la biblioteca cryptography: se salta ChaCha20-Poly1305 contra OpenSSL)")
import hashlib, hmac
ok = 0
for i in range(120):
    k = os.urandom(random.choice([0, 1, 16, 32])); m = os.urandom(random.choice([0, 1, 63, 64, 65, 128, 129, 1000])); ol = random.choice([16, 32])
    m2 = m.hex() if m else ""
    if run("b2", k.hex(), m2, str(ol)) == [hashlib.blake2s(m, key=k, digest_size=ol).hexdigest()]: ok += 1
ck(ok == 120, "BLAKE2s (con y sin clave, 16 y 32 bytes) igual que hashlib (%d/120)" % ok)
ok = 0
for i in range(60):
    k = os.urandom(random.choice([0, 32, 64, 65, 100])); m = os.urandom(random.randint(0, 200))
    if run("hmac", k.hex(), m.hex()) == [hmac.new(k, m, hashlib.blake2s).hexdigest()]: ok += 1
ck(ok == 60, "HMAC-BLAKE2s igual que hmac/hashlib (%d/60)" % ok)

# ---- las pruebas de wg_core
t = os.path.join(d, "tv")
r = subprocess.run(FL + ["tests/test_vpn_371.c"] + NUCLEO + ["-o", t], cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila test_vpn_371.c: " + r.stderr[:300])
if r.returncode == 0:
    p = subprocess.run([t], capture_output=True, text=True, timeout=300)
    print(p.stdout.strip().splitlines()[-1] if p.stdout.strip() else p.stderr[-500:])
    ck(p.returncode == 0, "test_vpn_371: " + p.stdout[-800:] + p.stderr[-800:])

# ---- contra wireguard-go de verdad
cli = os.path.join(d, "wgcli")
r = subprocess.run(FL + ["tests/wg_cli_371.c"] + NUCLEO + ["-o", cli], cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila wg_cli_371.c: " + r.stderr[:300])
herr = all(shutil.which(x) for x in ("wireguard-go", "wg", "ip"))
if not herr or os.geteuid() != 0:
    print("(sin wireguard-go/wg/ip o sin ser root: se salta la prueba contra un servidor WireGuard de verdad)")
else:
    IF = "wgs371"; PUERTO = random.randint(40000, 50000)
    def wg(*a, entrada=None): return subprocess.run(["wg"] + list(a), input=entrada, capture_output=True, text=True)
    srv_priv = wg("genkey").stdout.strip(); srv_pub = wg("pubkey", entrada=srv_priv).stdout.strip()
    cli_priv = wg("genkey").stdout.strip(); cli_pub = wg("pubkey", entrada=cli_priv).stdout.strip()
    psk = wg("genpsk").stdout.strip()
    kf = os.path.join(d, "srv.key"); open(kf, "w").write(srv_priv + "\n")
    pf = os.path.join(d, "psk"); open(pf, "w").write(psk + "\n")
    subprocess.run(["ip", "link", "del", IF], capture_output=True)
    wgp = subprocess.Popen(["wireguard-go", "-f", IF], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    try:
        for _ in range(50):
            if subprocess.run(["ip", "link", "show", IF], capture_output=True).returncode == 0: break
            time.sleep(0.1)
        wg("set", IF, "listen-port", str(PUERTO), "private-key", kf, "peer", cli_pub, "allowed-ips", "10.78.0.2/32")
        subprocess.run(["ip", "addr", "add", "10.78.0.1/24", "dev", IF]); subprocess.run(["ip", "link", "set", IF, "up"])
        eco = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); eco.bind(("10.78.0.1", 7371)); eco.settimeout(0.5)
        vivo = [True]
        def bucle():
            while vivo[0]:
                try: b, a = eco.recvfrom(2000); eco.sendto(b"eco:" + b, a)
                except OSError: pass
        th = threading.Thread(target=bucle, daemon=True); th.start()
        def conf(clave_srv=srv_pub, con_psk=None):
            c = "[Interface]\nPrivateKey = %s\nAddress = 10.78.0.2/32\n\n[Peer]\nPublicKey = %s\n" % (cli_priv, clave_srv)
            if con_psk: c += "PresharedKey = %s\n" % con_psk
            c += "Endpoint = 127.0.0.1:%d\nAllowedIPs = 10.78.0.0/24\nPersistentKeepalive = 25\n" % PUERTO
            f = os.path.join(d, "c.conf"); open(f, "w").write(c); return f
        def prueba(f):
            p = subprocess.run([cli, f, "10.78.0.1", "7371"], capture_output=True, text=True, timeout=30, env=dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS))
            return p.returncode, p.stdout + p.stderr
        rc, o = prueba(conf())
        ck(rc == 0 and "HS_OK" in o and o.count("PING_OK") >= 3 and o.count("UDP_OK eco:hola por el tunel") >= 3 and "REPLAY_OK" in o and "TAMPER_OK" in o and "KEEPALIVE_OK" in o,
           "wireguard-go: saludo, 3 pings, 3 UDP de ida y vuelta, repeticion y manipulacion rechazadas: " + o[-600:])
        hs = wg("show", IF, "latest-handshakes").stdout
        ck(cli_pub in hs and not hs.strip().endswith("\t0"), "wireguard-go apunta el saludo de SOMA")
        wg("set", IF, "peer", cli_pub, "preshared-key", pf)
        rc, o = prueba(conf(con_psk=psk))
        ck(rc == 0 and "HS_OK" in o and o.count("PING_OK") >= 3, "con clave compartida (PresharedKey): " + o[-400:])
        otra = wg("genpsk").stdout.strip()
        rc, o = prueba(conf(con_psk=otra))
        ck(rc != 0 and "HS_OK" not in o, "clave compartida mala: sin saludo")
        rc, o = prueba(conf(clave_srv=wg("pubkey", entrada=wg("genkey").stdout).stdout.strip(), con_psk=psk))
        ck(rc != 0 and "HS_OK" not in o, "clave publica del servidor mala: sin saludo")
        vivo[0] = False
    finally:
        wgp.terminate()
        try: wgp.wait(5)
        except subprocess.TimeoutExpired: wgp.kill()
        subprocess.run(["ip", "link", "del", IF], capture_output=True)
shutil.rmtree(d, ignore_errors=True)
print("test_vpn_371: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
