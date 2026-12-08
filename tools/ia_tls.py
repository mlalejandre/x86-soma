#!/usr/bin/env python3
"""SOMA_573_IA_CIFRADA: delante del servidor de IA local, un puerto con TLS (1.2 y 1.3) que reenvia a su puerto HTTP de siempre.

Asi lo que se pregunta a SOMA ya no viaja en claro por la red local. El servidor de IA (llama-server, Strata, Seppia...) no cambia:
este proxy descifra y reenvia a 127.0.0.1:PUERTO. El certificado es propio (autofirmado, ECDSA P-256, valido para la IP y el nombre
del equipo) y SOMA lo fija: lo guarda en /etc/tls_confianza.pem y solo confia en ese.

Uso (en el equipo de la IA):
    python3 tools/ia_tls.py                              8443 -> 127.0.0.1:8087; crea el certificado si no existe y dice que hacer
    python3 tools/ia_tls.py --puerto 8443 --destino 8087 --ip 192.168.1.200
    python3 tools/ia_tls.py --certificado                imprime el certificado (PEM) y su huella SHA-256, y sale
Lo arranca solo tools/soma_lanzador.py (SOMA_IA_TLS=0 lo evita; SOMA_IA_TLS_PORT cambia el puerto; SOMA_IA_TLS_IPS anade IP al certificado). Los archivos van a ~/.config/soma/ia_tls.{crt,key} (la clave, solo legible por el usuario).
En SOMA:  llm-config tls <ip>:8443   (pide el certificado al lanzador, lo fija y cambia el servidor a https://).
HTTP sigue funcionando igual en su puerto."""
from __future__ import annotations

import argparse
import hashlib
import ipaddress
import os
import select
import socket
import ssl
import subprocess
import sys
import threading
from pathlib import Path

DIR = Path(os.environ.get("SOMA_IA_TLS_DIR", str(Path.home() / ".config" / "soma")))
CRT, KEY = DIR / "ia_tls.crt", DIR / "ia_tls.key"


def ips_locales() -> list[str]:
    out = {"127.0.0.1"}
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM); s.connect(("192.0.2.1", 9)); out.add(s.getsockname()[0]); s.close()
    except OSError:
        pass
    try:
        for i in socket.getaddrinfo(socket.gethostname(), None, socket.AF_INET):
            out.add(i[4][0])
    except OSError:
        pass
    out.update(i.strip() for i in os.environ.get("SOMA_IA_TLS_IPS", "").split(",") if i.strip())   # mas IP (otra tarjeta, NAT)
    return sorted(out)


def crea_certificado(ips: list[str], forzar: bool = False) -> None:
    if CRT.exists() and KEY.exists() and not forzar:
        return
    DIR.mkdir(parents=True, exist_ok=True)
    san = ",".join(["DNS:" + socket.gethostname(), "DNS:localhost"] + ["IP:" + i for i in ips if ipaddress.ip_address(i).version == 4])
    r = subprocess.run(["openssl", "req", "-x509", "-newkey", "ec", "-pkeyopt", "ec_paramgen_curve:P-256", "-nodes", "-sha256",
                        "-days", "3650", "-subj", "/CN=SOMA IA local", "-addext", "subjectAltName=" + san,
                        "-addext", "basicConstraints=critical,CA:TRUE", "-keyout", str(KEY), "-out", str(CRT)],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit("ia_tls: no se pudo crear el certificado con openssl: " + r.stderr.strip())
    os.chmod(KEY, 0o600)


def huella(pem: str) -> str:
    der = ssl.PEM_cert_to_DER_cert(pem)
    h = hashlib.sha256(der).hexdigest().upper()
    return ":".join(h[i:i + 2] for i in range(0, len(h), 2))


def _atiende(cli: socket.socket, ctx: ssl.SSLContext, destino: tuple[str, int]) -> None:
    """una conexion: TLS con el cliente y en claro con el servidor de IA, en un solo hilo (un SSLSocket no se lee y escribe a la vez
    desde dos hilos)"""
    t = s = None
    try:
        cli.settimeout(30)
        t = ctx.wrap_socket(cli, server_side=True)
        s = socket.create_connection(destino, timeout=10)
        t.settimeout(None); s.settimeout(None)
        while True:
            listos = [t] if t.pending() else select.select([t, s], [], [], 600)[0]
            if not listos:
                break                                         # 10 minutos sin nada
            if t in listos:
                d = t.recv(65536)
                if not d:
                    break
                s.sendall(d)
            if s in listos:
                d = s.recv(65536)
                if not d:
                    break
                t.sendall(d)
    except (OSError, ssl.SSLError):
        pass
    finally:
        for x in (t, s, cli):
            try:
                if x is not None:
                    x.close()
            except OSError:
                pass


def sirve(puerto: int, destino: tuple[str, int], escucha: str = "0.0.0.0", solo_lan: bool = True) -> None:
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.load_cert_chain(str(CRT), str(KEY))
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((escucha, puerto)); srv.listen(32)
    while True:
        cli, dir_ = srv.accept()
        if solo_lan:
            ip = ipaddress.ip_address(dir_[0])
            if not (ip.is_private or ip.is_loopback or ip.is_link_local):
                cli.close(); continue
        threading.Thread(target=_atiende, args=(cli, ctx, destino), daemon=True).start()


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--puerto", type=int, default=8443, help="puerto con TLS (8443)")
    ap.add_argument("--destino", default="8087", help="puerto (o host:puerto) del servidor de IA en claro (8087)")
    ap.add_argument("--ip", action="append", default=[], help="IP para la que vale el certificado (por defecto, las del equipo)")
    ap.add_argument("--certificado", action="store_true", help="imprime el certificado y su huella, y sale")
    ap.add_argument("--nuevo", action="store_true", help="hace un certificado nuevo (SOMA tendra que volver a fijarlo)")
    ap.add_argument("--toda-la-red", action="store_true", help="atiende tambien a direcciones que no son de la red local")
    a = ap.parse_args()
    crea_certificado(a.ip or ips_locales(), a.nuevo)
    pem = CRT.read_text()
    if a.certificado:
        print(pem, end=""); print("huella SHA-256:", huella(pem)); return
    h, _, p = a.destino.rpartition(":")
    destino = (h or "127.0.0.1", int(p))
    print("ia_tls: TLS en el puerto %d -> %s:%d | huella SHA-256 del certificado: %s" % (a.puerto, destino[0], destino[1], huella(pem)))
    print("ia_tls: en SOMA:  llm-config tls <ip-de-este-equipo>:%d" % a.puerto, flush=True)
    sirve(a.puerto, destino, solo_lan=not a.toda_la_red)


if __name__ == "__main__":
    main()
