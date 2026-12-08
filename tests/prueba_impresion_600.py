#!/usr/bin/env python3
"""SOMA_600_IMPRESION: de punta a punta en QEMU contra dos impresoras IPP Everywhere falsas en el anfitrion:
  A) acepta PDF: SOMA le manda el PDF del documento tal cual;
  B) solo PWG Raster (como muchas de oficina): SOMA dibuja las paginas a 300 ppp y se las manda en PWG Raster, en gris si se pide.
Las dos leen la peticion IPP de verdad (Get-Printer-Attributes, Print-Job, Get-Job-Attributes) y comprueban lo que reciben.

    python3 tests/prueba_impresion_600.py        (necesita build/x86_64/soma.iso)
"""
import os
import re
import socket
import struct
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
fallos = 0


def ck(ok, desc):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), desc)


def ipp_lee(b):
    """(version, op, req_id, {grupo: {nombre: [valores]}}, resto)"""
    ver, op, rid = b[0:2], struct.unpack(">H", b[2:4])[0], struct.unpack(">I", b[4:8])[0]
    p, grupos, g, nombre = 8, {}, None, None
    while p < len(b):
        t = b[p]; p += 1
        if t == 3:
            return ver, op, rid, grupos, b[p:]
        if t < 0x10:
            g = t; grupos.setdefault(g, {}); continue
        nl = struct.unpack(">H", b[p:p + 2])[0]; p += 2
        if nl:
            nombre = b[p:p + nl].decode(); p += nl
        vl = struct.unpack(">H", b[p:p + 2])[0]; p += 2
        v = b[p:p + vl]; p += vl
        grupos[g].setdefault(nombre, []).append((t, v))
    raise ValueError("sin fin")


def attr(t, nombre, v):
    if isinstance(v, str):
        v = v.encode()
    return bytes([t]) + struct.pack(">H", len(nombre)) + nombre.encode() + struct.pack(">H", len(v)) + v


def respuesta(rid, attrs, estado=0):
    b = b"\x02\x00" + struct.pack(">HI", estado, rid) + b"\x01" + attr(0x47, "attributes-charset", "utf-8") + attr(0x48, "attributes-natural-language", "es")
    b += b"\x04" + b"".join(attrs) + b"\x03"
    return b


def lee_pwg(b):
    assert b[:4] == b"RaS2"
    p, paginas = 4, []
    while p + 1796 <= len(b):
        h = b[p:p + 1796]; p += 1796
        W, H = struct.unpack(">II", h[372:380]); B = struct.unpack(">I", h[388:392])[0] // 8
        res = struct.unpack(">I", h[276:280])[0]; esp = struct.unpack(">I", h[400:404])[0]
        oscuros, y = 0, 0
        while y < H:
            rep = b[p] + 1; p += 1; x = 0; linea = 0
            while x < W:
                c = b[p]; p += 1
                if c < 128:
                    px = b[p:p + B]; p += B; n = c + 1
                    if px[0] < 128: linea += n
                    x += n
                else:
                    n = 257 - c
                    for i in range(n):
                        if b[p + i * B] < 128: linea += 1
                    p += n * B; x += n
            oscuros += linea * rep; y += rep
        paginas.append({"w": W, "h": H, "bpp": B, "ppp": res, "esp": esp, "oscuros": oscuros, "papel": h[1732:1796].split(b"\0")[0].decode()})
    return paginas


def impresora(pdf):
    estado = {"trabajos": [], "consultas": 0}

    class H(BaseHTTPRequestHandler):
        protocol_version = "HTTP/1.0"

        def log_message(self, *x):
            pass

        def do_POST(self):
            cuerpo = self.rfile.read(int(self.headers.get("Content-Length", "0")))
            ok_ct = self.headers.get("Content-Type", "") == "application/ipp"
            ver, op, rid, g, doc = ipp_lee(cuerpo)
            opa = g.get(1, {})
            if op == 0x0B:
                estado["consultas"] += 1
                fmts = [attr(0x49, "document-format-supported", "application/octet-stream"), attr(0x49, "", "image/pwg-raster")]
                if pdf:
                    fmts.append(attr(0x49, "", "application/pdf"))
                a = [attr(0x41, "printer-make-and-model", "Impresora Falsa " + ("PDF" if pdf else "Raster")), attr(0x23, "printer-state", struct.pack(">I", 3))] + fmts
                a += [attr(0x32, "pwg-raster-document-resolution-supported", struct.pack(">IIB", 300, 300, 3)),
                      attr(0x44, "pwg-raster-document-type-supported", "sgray_8"), attr(0x44, "", "srgb_8"),
                      attr(0x22, "color-supported", b"\x01"), attr(0x44, "media-default", "iso_a4_210x297mm")]
                r = respuesta(rid, a)
            elif op == 0x02:
                fmt = opa.get("document-format", [(0, b"")])[0][1].decode()
                copias = struct.unpack(">i", g.get(2, {}).get("copies", [(0, b"\0\0\0\1")])[0][1])[0]
                estado["trabajos"].append({"fmt": fmt, "doc": doc, "copias": copias, "ct": ok_ct, "charset": list(opa)[0] if opa else "",
                                           "uri": opa.get("printer-uri", [(0, b"")])[0][1].decode(), "color": g.get(2, {}).get("print-color-mode", [(0, b"")])[0][1].decode()})
                r = respuesta(rid, [attr(0x21, "job-id", struct.pack(">i", len(estado["trabajos"]))), attr(0x23, "job-state", struct.pack(">I", 3))]) \
                    if (fmt == "image/pwg-raster" or (pdf and fmt == "application/pdf")) else respuesta(rid, [], 0x040A)
            elif op == 0x09:
                r = respuesta(rid, [attr(0x23, "job-state", struct.pack(">I", 9))])
            else:
                r = respuesta(rid, [], 0x0501)
            self.send_response(200); self.send_header("Content-Type", "application/ipp"); self.send_header("Content-Length", str(len(r))); self.end_headers()
            self.wfile.write(r)

    s = ThreadingHTTPServer(("0.0.0.0", 0), H)
    threading.Thread(target=s.serve_forever, daemon=True).start()
    return s, estado


def main():
    if not os.path.exists(ISO):
        print("falta", ISO)
        return 2
    sa, ea = impresora(True)
    sb, eb = impresora(False)
    pa, pb = sa.server_address[1], sb.server_address[1]
    with tempfile.TemporaryDirectory() as d:
        ordenes = [f"imprimir usar 10.0.2.2:{pa}", "imprimir /workspace/README.txt copias 2", "@40000", "imprimir estado",
                   f"imprimir usar 10.0.2.2:{pb}", "imprimir /workspace/README.txt gris", "@90000", "imprimir estado", "@1000"]
        hdd, raw = d + "/hdd.img", d + "/serie.txt"
        with open(hdd, "wb") as f:
            f.truncate(64 << 20)
        a = ["qemu-system-x86_64", "-machine", "pc", "-m", "2G", "-cdrom", ISO, "-drive", f"file={hdd},format=raw,if=virtio",
             "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0", "-vga", "std",
             "-fw_cfg", "name=opt/soma/cmds,string=big format yes;" + ";".join(ordenes),
             "-serial", f"file:{raw}", "-display", "none", "-no-reboot"]
        try:
            subprocess.run(a, timeout=int(os.environ.get("PLAZO", "320")), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except subprocess.TimeoutExpired:
            pass
        sal = re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace").replace("\r", ""))
    sa.shutdown(); sb.shutdown()

    def bloque(o, n=0):
        p = sal.split("[CMD] " + o + "\n")
        return p[n + 1].split("[CMD-FIN]")[0] if len(p) > n + 1 else ""
    ck("Impresora Falsa PDF" in bloque(f"imprimir usar 10.0.2.2:{pa}") and "acepta PDF" in bloque(f"imprimir usar 10.0.2.2:{pa}"), "elige la impresora A y dice que acepta PDF")
    ck(len(ea["trabajos"]) == 1, "A recibe un trabajo (%d)" % len(ea["trabajos"]))
    if ea["trabajos"]:
        t = ea["trabajos"][0]
        ck(t["fmt"] == "application/pdf" and t["doc"][:5] == b"%PDF-" and b"%%EOF" in t["doc"][-64:] and t["copias"] == 2 and t["ct"],
           "A: el PDF del documento entero, 2 copias, application/ipp (%s, %d bytes)" % (t["fmt"], len(t["doc"])))
        ck(t["charset"] == "attributes-charset" and t["uri"].startswith("ipp://10.0.2.2:"), "peticion IPP bien formada (charset primero, uri ipp://)")
    ck("Impreso" in bloque("imprimir estado"), "SOMA sigue el trabajo hasta 'Impreso'")
    ck(len(eb["trabajos"]) == 1, "B recibe un trabajo (%d)" % len(eb["trabajos"]))
    if eb["trabajos"]:
        t = eb["trabajos"][0]
        pags = lee_pwg(t["doc"]) if t["fmt"] == "image/pwg-raster" else []
        ck(t["fmt"] == "image/pwg-raster" and len(pags) >= 1, "B: PWG Raster con %d pagina(s)" % len(pags))
        if pags:
            p = pags[0]
            ck(p["ppp"] == 300 and 2400 < p["w"] < 2560 and 3400 < p["h"] < 3600 and p["papel"] == "iso_a4_210x297mm", "A4 a 300 ppp: %dx%d" % (p["w"], p["h"]))
            ck(p["bpp"] == 1 and p["esp"] == 18 and t["color"] == "monochrome", "en gris (sgray_8), como se pidio")
            ck(p["oscuros"] > 500, "con el texto dibujado (%d pixeles oscuros)" % p["oscuros"])
    ck("Impreso" in bloque("imprimir estado", 1), "y tambien se imprime en B")
    if fallos:
        for o in (f"imprimir usar 10.0.2.2:{pa}", "imprimir /workspace/README.txt copias 2", "imprimir estado"):
            print("----", o, "\n", bloque(o)[:500])
        print("----", "\n".join(l for l in sal.split("\n") if "[imprimir]" in l))
    print("prueba_impresion_600:", "TODO BIEN" if not fallos else f"{fallos} fallos")
    return 1 if fallos else 0


if __name__ == "__main__":
    sys.exit(main())
