#!/usr/bin/env python3
"""SOMA_1104_CIFRADO_RAPIDO: X25519, RSA, P-256, P-384 y la cadena de TLS 1.3 de SOMA contra la biblioteca cryptography (OpenSSL), con claves al azar, firmas buenas y firmas
estropeadas, y los casos raros de X25519 (puntos sin reducir, cero, el orden pequeno). Sin la biblioteca, no se hace."""
import datetime, os, random, subprocess, sys, tempfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent
try:
    from cryptography import x509
    from cryptography.x509.oid import NameOID
    from cryptography.hazmat.primitives import hashes, serialization as S
    from cryptography.hazmat.primitives.asymmetric import rsa, ec, padding, x25519
    from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature as rs
except ImportError:
    print("test_cifrado_1104: falta la biblioteca cryptography; no se hace"); sys.exit(0)
N = int(os.environ.get("VECES", "40")); rnd = random.Random(1104); mal = bien = 0
d = tempfile.mkdtemp(); exe = d + "/c"
cc = [os.environ.get("HOST_CC", "gcc"), "-std=gnu11", "-O2", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-I", str(R / "src/core"), "-I", str(R / "src")]
subprocess.run(cc + [str(R / "tests/cifrado_1104.c")] + [str(R / "src/core" / x) for x in ("x509.c", "tlscrypto.c", "crypto.c")] + ["-o", exe], check=True)
p = subprocess.Popen([exe], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
def di(*a):
    p.stdin.write(" ".join(x if isinstance(x, str) else x.hex() for x in a) + "\n"); p.stdin.flush(); return p.stdout.readline().strip()
def ck(que, a, b):
    global mal, bien
    if a == b: bien += 1
    else: mal += 1; print("FALLO", que, a, "!=", b)
P = 2**255 - 19
# RFC 7748, 5.2: los dos vectores y mil vueltas
ck("rfc1", di("x", "a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4", "e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c"), "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552")
k = u = (9).to_bytes(32, "little")
for i in range(1000): k, u = bytes.fromhex(di("x", k, u)), k
ck("rfc mil", k.hex(), "684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51")
def lad(k, u):                                              # la escalera de la RFC con enteros de Python: la verdad
    k = bytearray(k); k[0] &= 248; k[31] = k[31] & 127 | 64; k = int.from_bytes(k, "little"); x1 = int.from_bytes(u, "little") % 2**255 % P; x2, z2, x3, z3 = 1, 0, x1, 1
    for t in range(254, -1, -1):
        b = k >> t & 1
        if b: x2, x3, z2, z3 = x3, x2, z3, z2
        A, B, C, D = x2 + z2, x2 - z2, x3 + z3, x3 - z3; AA, BB = A * A % P, B * B % P; E = AA - BB; DA, CB = D * A % P, C * B % P
        x3, z3, x2, z2 = (DA + CB) ** 2 % P, x1 * (DA - CB) ** 2 % P, AA * BB % P, E * (AA + 121665 * E) % P
        if b: x2, x3, z2, z3 = x3, x2, z3, z2
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")
raros = [0, 1, 2, 9, P - 1, P, P + 1, P + 18, 2**255 - 1, 2**256 - 1, 2**255 + 5, 325606250916557431795983626356110631294008115727848805560023387167927233504, 39382357235489614581723060781553021112529911719440698176882885853963445705823] + [2**51 * i - 1 for i in (1, 3, 7)] + [(1 << s) - 1 for s in (51, 102, 153, 204)]
for i in range(N * 10):
    k = rnd.randbytes(32) if i % 7 else rnd.choice([b"\xff" * 32, bytes(32), b"\xf8" + b"\xff" * 30 + b"\x7f"]); u = (raros[i % len(raros)] if i % 2 else rnd.getrandbits(256)).to_bytes(32, "little"); ck("x25519 %d" % i, di("x", k, u), lad(k, u).hex())
def sucio(b, i=None):
    b = bytearray(b); i = rnd.randrange(len(b)) if i is None else i; b[i] ^= 1 << rnd.randrange(8); return bytes(b)
H = [hashes.SHA256(), hashes.SHA384(), hashes.SHA512()]
def huella(h, m): x = hashes.Hash(h); x.update(m); return x.finalize()
for bits in (2048, 3072, 4096, 2080, 2056):                 # 2080: longitud impar en palabras de 32 bits
    k = rsa.generate_private_key(65537, bits); n = k.public_key().public_numbers().n.to_bytes((bits + 7) // 8, "big")
    for i in range(N // 4):
        m = rnd.randbytes(50); a = i % 2; h = H[2 if a else 0]; f = k.sign(m, padding.PKCS1v15(), h); hh = huella(h, m)
        ck("rsa", di("r", n, b"\1\0\1", bytes([a]), hh, f), "1"); ck("rsa mala", di("r", n, b"\1\0\1", bytes([a]), hh, sucio(f)), "0"); ck("rsa otra huella", di("r", n, b"\1\0\1", bytes([a]), sucio(hh), f), "0")
I = lambda v, l: v.to_bytes(l, "big")
for i in range(N):
    k = ec.generate_private_key(ec.SECP256R1()); q = k.public_key().public_bytes(S.Encoding.X962, S.PublicFormat.UncompressedPoint); m = rnd.randbytes(40); r, s = rs(k.sign(m, ec.ECDSA(H[0]))); hh = huella(H[0], m)
    ck("p256", di("p", q, hh, I(r, 32), I(s, 32)), "1"); ck("p256 mala", di("p", q, hh, I(r, 32), sucio(I(s, 32))), "0"); ck("p256 clave", di("p", sucio(q, rnd.randrange(1, 65)), hh, I(r, 32), I(s, 32)), "0")
    ck("p256 k*G", di("k", I(k.private_numbers().private_value, 32)), q[1:].hex())
ck("k = n", di("k", I(0xFFFFFFFF00000000FFFFFFFFFFFFFFFFBCE6FAADA7179E84F3B9CAC2FC632551, 32)), "no")
hoy = datetime.datetime(2026, 1, 1); nm = lambda c: x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, c)]); der = lambda c: c.public_bytes(S.Encoding.DER)
def cert(cn, key, iss, ik, ca, h):
    b = x509.CertificateBuilder().subject_name(nm(cn)).issuer_name(nm(iss)).public_key(key.public_key()).serial_number(x509.random_serial_number()).not_valid_before(hoy).not_valid_after(datetime.datetime(2035, 1, 1)).add_extension(x509.BasicConstraints(ca, None), True)
    return (b if ca else b.add_extension(x509.SubjectAlternativeName([x509.DNSName("prueba.es")]), False)).sign(ik, h)
G = {"r2": lambda: rsa.generate_private_key(65537, 2048), "r4": lambda: rsa.generate_private_key(65537, 4096), "p2": lambda: ec.generate_private_key(ec.SECP256R1()), "p3": lambda: ec.generate_private_key(ec.SECP384R1())}
for rk, ik, lk, h1, h2 in (("r4", "p3", "p2", 0, 1), ("r4", "r2", "r2", 0, 0), ("p3", "p2", "p2", 1, 0), ("p3", "p3", "p3", 1, 1), ("r2", "p2", "r2", 2, 0)) * max(1, N // 20):
    a, b, c = G[rk](), G[ik](), G[lk](); ra, im, ho = cert("raiz", a, "raiz", a, True, H[h1]), cert("inter", b, "raiz", a, True, H[h1]), cert("hoja", c, "inter", b, False, H[h2])
    def msg(*l): m = b"".join(len(x).to_bytes(3, "big") + x + b"\0\0" for x in l); return b"\0" + len(m).to_bytes(3, "big") + m
    sd = b" " * 64 + b"TLS 1.3, server CertificateVerify\0" + bytes(32)
    if lk[0] == "r": al, f = 0x0804, c.sign(sd, padding.PSS(padding.MGF1(H[0]), 32), H[0])
    else: al, f = (0x0403, c.sign(sd, ec.ECDSA(H[0]))) if lk == "p2" else (0x0503, c.sign(sd, ec.ECDSA(H[1])))
    cv = al.to_bytes(2, "big") + len(f).to_bytes(2, "big") + f; ck("raiz", di("a", der(ra)), "0")
    for v in range(2): ck("cadena %s %d" % (rk + ik + lk, v), di("t", msg(der(ho), der(im)), cv), "0 0")      # la segunda, de memoria
    x = di("t", msg(der(ho)[:-3] + sucio(der(ho)[-3:]), der(im)), cv); ck("hoja estropeada", x.split()[0] != "0", True)
    x = di("t", msg(der(ho), der(im)[:-3] + sucio(der(im)[-3:])), cv); ck("intermedia estropeada", x.split()[0] != "0", True)
    ck("saludo estropeado", di("t", msg(der(ho), der(im)), cv[:-2] + sucio(cv[-2:])) != "0 0", True)
    otra = cert("raiz", G[rk](), "raiz", a, True, H[h1]); di("a", der(otra)); ck("otra raiz con el mismo nombre", di("t", msg(der(ho), der(im)), cv).split()[0] != "0", True)
p.stdin.close(); ck("ASan y UBSan", p.wait(), 0)
print("test_cifrado_1104: %d bien, %d mal" % (bien, mal)); sys.exit(mal != 0)
