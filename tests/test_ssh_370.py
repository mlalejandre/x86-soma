"""SOMA_370_SSH: el cliente SSH de SOMA contra un sshd de verdad (OpenSSH), si hay uno en el equipo.
  - claves de servidor ed25519, ecdsa-sha2-nistp256 y rsa (rsa-sha2-512/256), con la huella igual a la de ssh-keygen
  - cifrado aes128-gcm@openssh.com y aes128-ctr + hmac-sha2-256; strict KEX
  - entrar con contrasena, con keyboard-interactive y con la clave Ed25519 de SOMA (authorized_keys); contrasena mala
  - orden (exec) con su codigo de salida; terminal (pty) con cambio de tamano; mucha salida (ventanas); renegociacion de claves
  - Ed25519 contra OpenSSL; servidor falso que manda basura (fuzz) sin romper nada (ASan)
Hace falta: /usr/sbin/sshd, ssh-keygen y poder crear un usuario (root). Si no, se salta con aviso.
    python3 tests/test_ssh_370.py"""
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
d = tempfile.mkdtemp(prefix="ssh370_")
exe = os.path.join(d, "ssh_cli")
S = ["tests/ssh_cli_370.c", "src/net/ssh_proto.c", "src/core/ed25519.c", "src/core/x509.c", "src/core/tlscrypto.c", "src/core/crypto.c"]
r = subprocess.run([cc, "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-Isrc/core", "-Isrc/net"] + S + ["-o", exe], cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila: " + r.stderr[:400])
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)

def cli(port, user, clave="-", semilla="-", orden=None, entrada=None, t=90):
    a = [exe, "127.0.0.1", str(port), user, clave, semilla] + ([orden] if orden is not None else [])
    p = subprocess.run(a, input=entrada, capture_output=True, timeout=t, env=env)
    err = p.stderr.decode(errors="replace")
    info = {}
    for l in err.splitlines():
        k, _, v = l.partition(" ")
        info[k] = v
    return p.returncode, p.stdout, info, err

# ---- Ed25519 contra OpenSSL (vectores al azar)
try:
    from cryptography.hazmat.primitives.asymmetric.ed25519 import Ed25519PrivateKey
    from cryptography.hazmat.primitives import serialization
    t = os.path.join(d, "ed")
    src = os.path.join(d, "ed.c")
    open(src, "w").write(r'''#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ed25519.h"
void *kmalloc(size_t n){return malloc(n?n:1);} void kfree(void*p){free(p);}
static void hx(const char*s,unsigned char*o){for(int i=0;s[2*i];i++){unsigned v;sscanf(s+2*i,"%2x",&v);o[i]=(unsigned char)v;}}
int main(int c,char**v){unsigned char s[32],m[4096],pub[32],sig[64];hx(v[1],s);size_t n=strlen(v[2])/2;hx(v[2],m);
ed25519_publica(s,pub);ed25519_firma(s,m,n,sig);for(int i=0;i<32;i++)printf("%02x",pub[i]);printf(" ");for(int i=0;i<64;i++)printf("%02x",sig[i]);
printf(" %d",ed25519_verifica(pub,m,n,sig));sig[n%64]^=4;printf(" %d\n",ed25519_verifica(pub,m,n,sig));return 0;}''')
    r = subprocess.run([cc, "-O1", "-w", "-Isrc/core", src, "src/core/ed25519.c", "src/core/x509.c", "src/core/tlscrypto.c", "src/core/crypto.c", "-o", t], cwd=RAIZ, capture_output=True, text=True)
    ok = 0
    for i in range(60):
        s = os.urandom(32); m = os.urandom(i * 13 % 300)
        k = Ed25519PrivateKey.from_private_bytes(s)
        pub = k.public_key().public_bytes(serialization.Encoding.Raw, serialization.PublicFormat.Raw)
        o = subprocess.run([t, s.hex(), m.hex()], capture_output=True, text=True).stdout.split()
        if o == [pub.hex(), k.sign(m).hex(), "1", "0"]: ok += 1
    ck(ok == 60, "Ed25519 igual que OpenSSL y rechaza firmas alteradas (%d/60)" % ok)
except ImportError:
    print("(sin la biblioteca cryptography: se salta Ed25519 contra OpenSSL)")

# ---- servidor falso: basura y paquetes rotos (no se puede romper el cliente)
def falso(port, guion):
    s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("127.0.0.1", port)); s.listen(8)
    def srv():
        for g in guion:
            try:
                c, _ = s.accept(); c.settimeout(3)
                try: c.recv(4096)
                except Exception: pass
                c.sendall(g)
                time.sleep(0.2); c.close()
            except Exception: pass
        s.close()
    th = threading.Thread(target=srv, daemon=True); th.start(); return th
random.seed(370)
guion = [b"", b"HTTP/1.1 200 OK\r\n\r\n", b"SSH-1.5-viejo\r\n", b"x" * 300 + b"\r\n", b"SSH-2.0-falso\r\n" + b"\x00\x00\x00\x00",
         b"SSH-2.0-falso\r\n" + b"\xff\xff\xff\xff" + os.urandom(64), b"SSH-2.0-falso\r\n" + b"\x00\x00\x00\x0c\x04\x14" + b"\x00" * 10]
for k in range(25):
    pl = bytes([20]) + os.urandom(16) + b"".join(len(x).to_bytes(4, "big") + x for x in [os.urandom(random.randint(0, 40)) for _ in range(10)]) + b"\x00\x00\x00\x00\x00"
    if k % 3 == 0: pl = pl[:random.randint(1, len(pl))]
    pad = 8 - (5 + len(pl)) % 8
    if pad < 4: pad += 8
    guion.append(b"SSH-2.0-falso\r\n" + (1 + len(pl) + pad).to_bytes(4, "big") + bytes([pad]) + pl + bytes(pad))
th = falso(22370, guion)
rotos = 0
for g in guion:
    rc, out, info, err = cli(22370, "x", t=20)
    if rc in (2, 3) and "AddressSanitizer" not in err and "runtime error" not in err: rotos += 1
    else: print("   servidor falso:", rc, err[-300:])
ck(rotos == len(guion), "servidor falso: %d/%d errores ordenados" % (rotos, len(guion)))
th.join(5)

# ---- sshd de verdad
sshd = "/usr/sbin/sshd"
if not (os.path.exists(sshd) and shutil.which("ssh-keygen") and os.geteuid() == 0):
    print("(sin sshd, ssh-keygen o sin ser root: se saltan las pruebas contra OpenSSH)")
else:
    os.makedirs("/run/sshd", exist_ok=True)
    for t in ("ed25519", "ecdsa", "rsa"):
        subprocess.run(["ssh-keygen", "-q", "-t", t, "-N", "", "-f", os.path.join(d, "hk_" + t)], check=True)
    if subprocess.run(["id", "somassh"], capture_output=True).returncode:
        subprocess.run(["useradd", "-m", "-s", "/bin/bash", "somassh"], check=True)
    subprocess.run(["chpasswd"], input=b"somassh:Clave-370\n", check=True)
    home = os.path.expanduser("~somassh")
    semilla = os.urandom(32)
    # la clave publica de SOMA: la saca el propio cliente (ssh_linea_publica) por un programa de una linea
    lp = os.path.join(d, "lp.c")
    open(lp, "w").write(r'''#include <stdio.h>
#include <stdlib.h>
#include "ssh_proto.h"
#include "ed25519.h"
void *kmalloc(size_t n){return malloc(n?n:1);} void kfree(void*p){free(p);}
int main(int c,char**v){unsigned char s[32],p[32];for(int i=0;i<32;i++){unsigned x;sscanf(v[1]+2*i,"%2x",&x);s[i]=(unsigned char)x;}
ed25519_publica(s,p);char o[200];ssh_linea_publica(p,"soma@prueba",o,sizeof o);puts(o);return 0;}''')
    subprocess.run([cc, "-O1", "-w", "-Isrc/core", "-Isrc/net", lp, "src/net/ssh_proto.c", "src/core/ed25519.c", "src/core/x509.c", "src/core/tlscrypto.c", "src/core/crypto.c", "-o", lp + ".x"], cwd=RAIZ, check=True)
    linea = subprocess.run([lp + ".x", semilla.hex()], capture_output=True, text=True).stdout.strip()
    ck(linea.startswith("ssh-ed25519 AAAAC3NzaC1lZDI1NTE5AAAAI") and linea.endswith(" soma@prueba"), "linea de clave publica")
    os.makedirs(home + "/.ssh", exist_ok=True)
    open(home + "/.ssh/authorized_keys", "w").write(linea + "\n")
    subprocess.run(["chown", "-R", "somassh:somassh", home + "/.ssh"]); os.chmod(home + "/.ssh", 0o700); os.chmod(home + "/.ssh/authorized_keys", 0o600)
    procs = []
    def arranca(port, extra):
        conf = os.path.join(d, "sshd_%d" % port)
        open(conf, "w").write("Port %d\nListenAddress 127.0.0.1\nPidFile %s.pid\nUsePAM yes\nPubkeyAuthentication yes\nLogLevel ERROR\n%s\n" % (port, conf, extra))
        p = subprocess.Popen([sshd, "-D", "-f", conf, "-E", conf + ".log"]); procs.append(p)
        for _ in range(50):
            try: socket.create_connection(("127.0.0.1", port), 0.2).close(); return True
            except OSError: time.sleep(0.1)
        return False
    def huella(t):
        return subprocess.run(["ssh-keygen", "-lf", os.path.join(d, "hk_%s.pub" % t)], capture_output=True, text=True).stdout.split()[1]
    try:
        hk = lambda t: "HostKey %s/hk_%s" % (d, t)
        ok = arranca(23701, hk("ed25519") + "\n" + hk("ecdsa") + "\n" + hk("rsa") + "\nPasswordAuthentication yes\nKbdInteractiveAuthentication no")
        ok &= arranca(23702, hk("ecdsa") + "\nPasswordAuthentication yes")
        ok &= arranca(23703, hk("rsa") + "\nPasswordAuthentication yes\nCiphers aes128-ctr\nMACs hmac-sha2-256\nRekeyLimit 256K")
        ok &= arranca(23704, hk("ed25519") + "\nPasswordAuthentication no\nKbdInteractiveAuthentication yes")
        ok &= arranca(23705, hk("ed25519") + "\nPasswordAuthentication no\nKbdInteractiveAuthentication no\nRekeyLimit 128K")
        ok &= arranca(23706, hk("rsa") + "\nPasswordAuthentication yes\nHostKeyAlgorithms rsa-sha2-256")
        ck(ok, "arrancan los sshd de prueba")
        rc, out, info, err = cli(23701, "somassh", "Clave-370", orden="echo hola; whoami; exit 7")
        ck(rc == 0 and out == b"hola\nsomassh\n" and info.get("SALIDA") == "7", "orden con contrasena y codigo de salida: " + err[-300:])
        ck(info.get("HUELLA") == "ssh-ed25519 " + huella("ed25519"), "huella Ed25519 igual que ssh-keygen: %s" % info.get("HUELLA"))
        ck(info.get("CIFRADO") == "gcm" and info.get("ESTRICTO") == "1", "aes128-gcm y strict KEX")
        rc, out, info, err = cli(23701, "somassh", "mala", orden="true")
        ck(rc == 4 and "incorrectos" in info.get("ENTRA", ""), "contrasena mala: " + err[-200:])
        rc, out, info, err = cli(23701, "somassh", "-", semilla.hex(), orden="echo con clave")
        ck(rc == 0 and out == b"con clave\n" and "ENTRA" in info and info["ENTRA"] == "ok" and "pide" not in err, "entrar con la clave de SOMA: " + err[-300:])
        rc, out, info, err = cli(23702, "somassh", "Clave-370", orden="echo ecdsa")
        ck(rc == 0 and out == b"ecdsa\n" and info.get("HUELLA") == "ecdsa-sha2-nistp256 " + huella("ecdsa"), "clave ECDSA P-256: " + err[-300:])
        rc, out, info, err = cli(23703, "somassh", "Clave-370", orden="head -c 3000000 /dev/zero | base64 -w 0 | md5sum")
        esperado = subprocess.run("head -c 3000000 /dev/zero | base64 -w 0 | md5sum", shell=True, capture_output=True).stdout
        ck(rc == 0 and out == esperado and info.get("CIFRADO") == "ctr" and info.get("HUELLA") == "ssh-rsa " + huella("rsa"), "RSA + aes128-ctr/hmac-sha2-256: " + err[-300:])
        rc, out, info, err = cli(23703, "somassh", "Clave-370", orden="head -c 2000000 /dev/urandom | base64")
        ck(rc == 0 and len(out) > 2600000 and int(info.get("BYTES", "0")) == len(out), "mucha salida con renegociaciones (RekeyLimit 256K, CTR): %d bytes %s" % (len(out), err[-300:]))
        rc, out, info, err = cli(23705, "somassh", "-", semilla.hex(), orden="head -c 1500000 /dev/urandom | base64 | tail -c 20 | wc -c")
        ck(rc == 0 and out.strip() == b"20", "renegociacion con GCM y strict KEX: " + err[-300:])
        rc, out, info, err = cli(23704, "somassh", "Clave-370", orden="echo kbd")
        ck(rc == 0 and out == b"kbd\n", "keyboard-interactive: " + err[-300:])
        rc, out, info, err = cli(23705, "somassh", "Clave-370", orden="true")
        ck(rc == 4 and "authorized_keys" in info.get("ENTRA", ""), "solo clave y no la tenemos: lo dice: " + err[-300:])
        rc, out, info, err = cli(23706, "somassh", "Clave-370", orden="echo rsa256")
        ck(rc == 0 and out == b"rsa256\n", "rsa-sha2-256: " + err[-300:])
        # terminal: pty, eco, tamano y el TERM que pedimos
        rc, out, info, err = cli(23701, "somassh", "Clave-370", entrada=b"sleep 1; echo TERM=$TERM; stty size; tty; exit\n")
        ck(rc == 0 and b"TERM=xterm-256color" in out and b"40 132" in out and b"/dev/pts/" in out, "terminal con pty y cambio de tamano: %r %s" % (out[-300:], err[-200:]))
    finally:
        for p in procs: p.terminate()
        for p in procs:
            try: p.wait(5)
            except Exception: p.kill()
shutil.rmtree(d, ignore_errors=True)
print("%s: %d comprobaciones, %d fallos" % ("OK" if not fallos else "MAL", n, fallos))
sys.exit(1 if fallos else 0)
