#!/usr/bin/env python3
"""SOMA_1018_TLS12: el cliente TLS 1.2 (src/core/tls12.inc) contra `openssl s_server`: combinaciones buenas, servidores que solo ofrecen
cifrados viejos, y un intermediario que toca los mensajes del saludo uno a uno (cada cambio tiene que cortar la conexion)."""
import os, shutil, socket, subprocess, sys, tempfile, threading, time
from pathlib import Path
R = Path(__file__).resolve().parent.parent
if not shutil.which("openssl"):
    print("test_tls12_1018: no hay openssl: SE OMITE"); sys.exit(0)
cc = os.environ.get("HOST_CC", "cc"); ok = mal = 0
D = Path(tempfile.mkdtemp(prefix="tls12_"))


def di(c, m, x=""):
    global ok, mal
    if c: ok += 1
    else: mal += 1; print("  MAL:", m, x)


def ssl(*a): subprocess.run(["openssl", *a], cwd=D, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)


subprocess.run(cc.split() + ["-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", f"-I{R}/src/core", f"-I{R}/src", str(R / "tests/tls_live_176.c")]
               + [f"{R}/src/core/{f}.c" for f in ("tls13", "tlscrypto", "crypto", "x509", "tls_roots")] + ["-o", str(D / "cli")], check=True)
(D / "muchas.pem").touch()
(D / "ext").write_text("subjectAltName=DNS:localhost\nbasicConstraints=critical,CA:FALSE\n")
ssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", "ca.key", "-out", "ca.pem", "-days", "30", "-subj", "/CN=Prueba", "-addext", "basicConstraints=critical,CA:TRUE")
ssl("req", "-x509", "-newkey", "rsa:2048", "-nodes", "-keyout", "ca2.key", "-out", "ca2.pem", "-days", "30", "-subj", "/CN=Otra", "-addext", "basicConstraints=critical,CA:TRUE")
for i in range(40): ssl("req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-keyout", "x.key", "-out", "x.pem", "-days", "30", "-subj", "/O=%s/CN=Autoridad %d" % ("o" * 60, i)); (D / "muchas.pem").write_text((D / "muchas.pem").read_text() + (D / "x.pem").read_text())      # nombres para varios registros
CLAVES = {"rsa": ["-newkey", "rsa:2048"], "p256": ["-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256"]}
for k, a in CLAVES.items():
    ssl("req", "-new", *a, "-nodes", "-keyout", k + ".key", "-out", k + ".csr", "-subj", "/CN=localhost")
    ssl("x509", "-req", "-in", k + ".csr", "-CA", "ca.pem", "-CAkey", "ca.key", "-CAcreateserial", "-out", k + ".pem", "-days", "20", "-extfile", "ext")


def libre():
    s = socket.socket(); s.bind(("127.0.0.1", 0)); p = s.getsockname()[1]; s.close(); return p


class Srv:
    def __init__(self, *a, cert="rsa"):
        self.p = libre(); self.pr = subprocess.Popen(["openssl", "s_server", "-accept", str(self.p), "-cert", cert + ".pem", "-key", cert + ".key", "-www", "-quiet", *a], cwd=D, stdin=subprocess.PIPE, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(100):
            try: socket.create_connection(("127.0.0.1", self.p), 1).close(); break
            except OSError: time.sleep(0.05)
    def __enter__(self): return self
    def __exit__(self, *_): self.pr.kill(); self.pr.wait()


def cli(p, modo="1", sni="localhost", ca="ca.pem"):
    e = {k: v for k, v in os.environ.items() if k.upper() != "HTTPS_PROXY"}; e.update(TLS12=modo, TLS_CA=ca)
    r = subprocess.run([str(D / "cli"), "127.0.0.1", str(p), "/", sni], cwd=D, env=e, capture_output=True, text=True, timeout=60)
    if "ERROR: " in r.stderr or "runtime error" in r.stderr: di(False, "el saneador se queja", r.stderr[-1500:])
    return r.stdout


# ---- lo que tiene que ir
for c, cif, g, extra in [("rsa", "ECDHE-RSA-AES128-GCM-SHA256", "X25519", []), ("rsa", "ECDHE-RSA-AES128-GCM-SHA256", "P-256", []), ("p256", "ECDHE-ECDSA-AES128-GCM-SHA256", "X25519", []),
                         ("rsa", "ECDHE-RSA-AES128-GCM-SHA256", "X25519", ["-sigalgs", "RSA+SHA256"]), ("rsa", "ECDHE-RSA-AES128-GCM-SHA256", "X25519", ["-sigalgs", "RSA-PSS+SHA384"]), ("rsa", "ECDHE-RSA-AES128-GCM-SHA256", "X25519", ["-sigalgs", "RSA+SHA512"])]:
    with Srv("-tls1_2", "-cipher", cif, "-groups", g, *extra, cert=c) as s:
        o = cli(s.p); di("TLS 1.2 verificado=1" in o and "OK: " in o, f"{c} {cif} {g} {extra}", o)
with Srv("-tls1_2", "-alpn", "h2,http/1.1") as s:
    di("TLS 1.2 h2" in cli(s.p, "2"), "HTTP/2 sobre 1.2"); di("TLS 1.2 verificado" in cli(s.p, "1"), "sin ofrecer HTTP/2 no se elige")
with Srv() as s:
    di("TLS 1.3 verificado=1" in cli(s.p), "si el servidor sabe 1.3, se usa 1.3")
# ---- lo que no
with Srv("-tls1_2") as s:
    di("FALLO" in cli(s.p, "0"), "quien no pide 1.2 (tunel, correo) no lo acepta")
    di("FALLO" in cli(s.p, sni="otro.es") , "certificado de otro sitio"); di("FALLO" in cli(s.p, ca="ca2.pem"), "autoridad desconocida")
for n, a in [("intercambio RSA", ["-cipher", "AES128-GCM-SHA256"]), ("CBC", ["-cipher", "ECDHE-RSA-AES128-SHA256"]), ("DHE", ["-cipher", "DHE-RSA-AES128-GCM-SHA256"])]:
    with Srv("-tls1_2", *a) as s: di("FALLO" in cli(s.p), n)
with Srv("-tls1_2", "-Verify", "1") as s: o = cli(s.p); di("FALLO" in o and "exige un certificado" in o, "exige certificado de cliente", o)
# ---- SOMA_1040: el servidor pregunta por un certificado de cliente y sigue si no lo hay (alsa.es)
for v in ("-tls1_2", "-tls1_3"):
    for a in ([], ["-CAfile", "ca2.pem"], ["-CAfile", "muchas.pem"], ["-cert_chain", "ca.pem"]):
        with Srv(v, "-verify", "1", *a) as s: o = cli(s.p); di("TLS 1.%s verificado=1" % v[-1] in o and "OK: " in o, f"pregunta por el certificado {v} {a}", o)
    with Srv(v, "-verify", "1", "-alpn", "h2", cert="p256") as s: o = cli(s.p, "2"); di("TLS 1.%s h2" % v[-1] in o, f"pregunta, ECDSA y HTTP/2 {v}", o)
with Srv("-tls1_3", "-Verify", "1") as s: o = cli(s.p); di("OK: " not in o, "1.3: exige certificado", o)


# ---- un intermediario que cambia los registros del servidor (o el saludo del cliente)
def en_medio(p, srv=None, cliente=None):
    l = socket.socket(); l.bind(("127.0.0.1", 0)); l.listen(1)
    def lee(f):
        h = f.recv(5, socket.MSG_WAITALL)
        return None if len(h) < 5 else [h[0], h[1:3], bytearray(f.recv(h[3] << 8 | h[4], socket.MSG_WAITALL))]
    def pasa(a, b, f):
        est = {"n": 0, "ccs": 0}
        try:
            while (r := lee(a)) is not None:
                for t, v, d in (f(r, est) if f else [r]): b.sendall(bytes([t]) + v + len(d).to_bytes(2, "big") + bytes(d))
                est["n"] += 1
        except OSError: pass
        for x in (a, b):
            try: x.shutdown(socket.SHUT_RDWR)
            except OSError: pass
    def corre():
        c, _ = l.accept(); s = socket.create_connection(("127.0.0.1", p)); threading.Thread(target=pasa, args=(c, s, cliente), daemon=True).start(); pasa(s, c, srv)
    threading.Thread(target=corre, daemon=True).start(); return l.getsockname()[1]


def mensajes(d):
    o = []
    while d: n = int.from_bytes(d[1:4], "big") + 4; o.append(bytearray(d[:n])); d = d[n:]
    return o


def junta(cambia):
    """agrupa todo el vuelo sin cifrar del servidor (de ServerHello a ServerHelloDone), lo cambia y lo manda en un registro o en los que diga"""
    def f(r, e):
        if e["ccs"] or r[0] == 20: e["ccs"] = 1; return [r]
        if r[0] != 22: return [r]
        e["b"] = e.get("b", b"") + bytes(r[2])
        if not e["b"].endswith(b"\x0e\0\0\0"): return []
        m = cambia(mensajes(e["b"])); return m if m and isinstance(m[0], list) else [[22, b"\x03\x03", b"".join(m)]]
    return f


def toca(i, pos, xor=1):
    def g(m): m[i][pos] ^= xor; return m
    return g


def otro_orden(m): m[1], m[2] = m[2], m[1]; return m
def marca(b):
    def g(m): m[0][4 + 2 + 24:4 + 2 + 32] = b"DOWNGRD" + b; return m
    return g


def trozos(k): return lambda m: [[22, b"\x03\x03", m[0]]] + [[22, b"\x03\x03", b[i:i + k]] for b in [b"".join(m[1:])] for i in range(0, len(b), k)]
CASOS = {"version 1.1 en el ServerHello": toca(0, 5, 1), "cifrado que no se ofrecio": toca(0, 4 + 2 + 32 + 1 + 32 + 1, 0x40), "numero aleatorio del servidor": toca(0, 10), "un byte del certificado": toca(1, 300), "la curva": toca(2, 6, 1),
         "un byte del punto": toca(2, 20), "un byte de la firma": toca(2, -9), "esquema SHA-1": lambda m: (m[2].__setitem__(slice(4 + 36, 4 + 38), b"\x02\x01"), m)[1], "sin ServerKeyExchange": lambda m: [m[0], m[1], m[3]], "sin Certificate": lambda m: [m[0], m[2], m[3]],
         "orden cambiado": otro_orden, "Certificate dos veces": lambda m: [m[0], m[1], m[1], m[2], m[3]], "sin ServerHelloDone": lambda m: m[:3] + [bytearray(b"\x14\0\0\x0c" + bytes(12))], "algo pegado detras del final": lambda m: m + [bytearray(b"\0\0\0\0")],
         "marca de bajada a 1.2": marca(b"\1"), "marca de bajada a 1.1": marca(b"\0"), "tique que no se pidio": lambda m: m[:3] + [bytearray(b"\x04\0\0\x06" + bytes(6)), m[3]],
         "registro vacio": lambda m: [[22, b"\x03\x03", b""], [22, b"\x03\x03", b"".join(m)]], "una pregunta por el certificado que no es del servidor": lambda m: m[:3] + [bytearray(b"\x0d\0\0\x08\1\1\0\2\4\1\0\0"), m[3]], "esa pregunta antes de tiempo": lambda m: m[:2] + [bytearray(b"\x0d\0\0\x08\1\1\0\2\4\1\0\0")] + m[2:],
         "certificado vacio": lambda m: [m[0], bytearray(b"\x0b\0\0\3\0\0\0"), m[2], m[3]], "certificado mas largo de lo que dice": toca(1, 6, 1), "punto a cero": lambda m: (m[2].__setitem__(slice(8, 40), bytes(32)), m)[1]}
with Srv("-tls1_2", "-groups", "X25519") as s:
    di("OK: " in cli(en_medio(s.p)), "el intermediario que no toca nada deja pasar"); di("OK: " in cli(en_medio(s.p, junta(lambda m: m))), "todo el vuelo en un registro")
    for k in (1, 7, 100): di("OK: " in cli(en_medio(s.p, junta(trozos(k)))), f"el vuelo en trozos de {k} bytes")
    for n, c in CASOS.items(): o = cli(en_medio(s.p, junta(c))); di("TLS FALLO" in o, "tenia que cortar: " + n, o)

    def tras(que):                                                                # registros cifrados: 0 = Finished, 1... = datos
        def f(r, e):
            if r[0] == 20: e["ccs"] = 1; return [] if que == "sin ccs" else [r]
            if not e["ccs"]: return [r]
            e["k"] = e.get("k", -1) + 1
            if que == "fin" and e["k"] == 0: r[2][12] ^= 1
            if que == "dato" and e["k"] == 1: r[2][30] ^= 1
            if que == "tipo" and e["k"] == 1: r[0] = 22
            if que == "repite" and e["k"] == 1: return [r, r]
            if que == "corto" and e["k"] == 1: r[2] = r[2][:20]
            if que == "claro" and e["k"] == 1: return [[23, b"\x03\x03", b"HTTP/1.1 200 OK\r\n\r\nfalso y sin cifrar"]]
            return [r]
        return f
    for q in ("fin", "sin ccs"): o = cli(en_medio(s.p, tras(q))); di("TLS FALLO" in o, "tenia que cortar: " + q, o)
    for q in ("dato", "tipo", "repite", "corto", "claro"): o = cli(en_medio(s.p, tras(q))); di("TLS 1.2" in o and "recv error" in o and "falso" not in o, "datos cambiados: " + q, o)
with Srv() as s:                                                                  # sabe 1.3, pero alguien borra el 1.3 de nuestro saludo
    def quita(r, e):
        if r[0] == 22 and not e["n"]: r[2] = r[2].replace(b"\0\x2b\0\5\4\3\4\3\3", b"\0\x2b\0\5\4\3\3\3\3")
        return [r]
    o = cli(en_medio(s.p, None, quita)); di("TLS FALLO" in o and "no admite" in o, "bajada de 1.3 a 1.2 a la fuerza", o)
shutil.rmtree(D, ignore_errors=True)
print(f"test_tls12_1018: {ok} bien, {mal} mal"); sys.exit(1 if mal else 0)
