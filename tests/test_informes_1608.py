#!/usr/bin/env python3
"""SOMA_1608_INFORMES: todo informe que SOMA guarda en la particion de arranque del pendrive tiene su hueco en la imagen.
SOMA solo reescribe archivos que ya existen alli (usbdisk_bootfile_write): el 1600 y el 1601 guardaban GRAFICA.TXT y BANCO.TXT sin que
nadie los creara, y en el portatil no se habrian guardado. Compila la lista de los nombres que usa el nucleo y mira que la imagen de
tools/soma_disco.py los traiga, con su tamano, y que ejecutar.py ponga los mismos."""
import io, os, re, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402
n = fallos = 0
def ck(c, que):
    global n, fallos
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
usados = set()
for d, _, fs in os.walk(os.path.join(R, "src")):
    for f in fs:
        if f.endswith((".c", ".inc")): usados |= set(re.findall(r'usbdisk_bootfile_write\("([^"]+)"', open(os.path.join(d, f), encoding="utf-8", errors="replace").read()))
# IA.TXT lo pone el usuario (y SOMA lo borra); INFORME.TXT va siempre
ck({"BANCO.TXT", "GRAFICA.TXT", "INFORME.TXT"} <= usados, "no se encuentran los informes en el codigo: %s" % sorted(usados))
ck(usados - {"IA.TXT", "INFORME.TXT"} == set(sd.INFORMES), "informes sin hueco en la imagen, o huecos de mas: %s y %s" % (sorted(usados), sorted(sd.INFORMES)))
with tempfile.TemporaryDirectory() as td:
    p = os.path.join(td, "i.img")
    with open(p, "wb") as f: f.truncate(sd.IMAGEN_SECT * 512)
    with open(p, "r+b") as f:
        dev = sd.Disco(f, sd.IMAGEN_SECT)
        sd.grabar(dev, b"E" * 5000, b"L", b"\n" * 262144, log=lambda *a: None, imagen=True)
        fs = sd.Fat32(dev, sd.P1_LBA, sd.SISTEMA_SECT)
        for nombre, tam in sd.INFORMES.items():
            b = fs.leer("/" + nombre) or b""
            ck(len(b) == tam and tam >= 4096, "%s: %d bytes en la imagen, de %d" % (nombre, len(b), tam))
            ck(b.startswith(b"SOMA - ") and b.endswith(b"\n" * 100), "%s: empieza diciendo que aun no se ha medido, y el resto vacio" % nombre)
        ck(len(fs.leer("/INFORME.TXT")) == 262144 and fs.leer("/EFI/BOOT/BOOTX64.EFI") == b"E" * 5000, "lo de siempre sigue en la imagen")
ej = open(os.path.join(R, "ejecutar.py"), encoding="utf-8").read()
ck("soma_disco.huecos_informes().items()" in ej, "ejecutar.py pone los mismos huecos")
ba = open(os.path.join(R, "src/core/banco_esc.c"), encoding="utf-8").read()
ck("gui_banco_ajenas() > 0" in ba and "her_capa_on = capa0; hz_late_tr_on = tr0;" in ba, "el banco deja la Terminal abierta y devuelve los ajustes")
print("%s test_informes_1608: %d comprobaciones, %d fallos" % ("FALLO" if fallos else "ok ", n, fallos))
sys.exit(1 if fallos else 0)
