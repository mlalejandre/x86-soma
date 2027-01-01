#!/usr/bin/env python3
"""SOMA_1643_BIOS_ANTIGUA: lo que anade al pendrive el arranque en equipos sin UEFI, y que todo lo que ve una UEFI sigue octeto a octeto igual: la tabla de particiones, la firma del
disco, los archivos de la particion SISTEMA y las otras tres particiones. Sin QEMU y sin GRUB (con un boot.img y un core.img de mentira)."""
import io
import os
import struct
import sys
import tempfile

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402

n = mal = 0


def ck(c, t):
    global n, mal
    n += 1
    if not c:
        mal += 1; print("FALLO:", t)


def falla(f):
    try:
        f()
    except sd.ErrorDisco:
        return True
    return False


NUCLEO = bytes(range(256)) * 700
EFI = b"MZ" + b"e" * 70001 + NUCLEO + b"fin"
boot = bytearray(512); boot[0:2] = b"\xEB\x63"; boot[0x5C:0x64] = struct.pack("<Q", 1); boot[0x66:0x68] = b"\xEB\x05"; boot[0x180:0x184] = b"GRUB"; boot[440:446] = b"XXXXXX"; boot[510:] = b"\x55\xAA"
with tempfile.TemporaryDirectory() as td:
    p = lambda *a: os.path.join(td, *a)      # noqa: E731
    os.makedirs(p("B", "boot", "grub")); ck(sd.lee_bios(p("B")) is None, "sin compilar, no hay")
    for ruta, b in (("boot.img", bytes(boot)), ("core.img", b"C" * 30001), ("boot/soma.elf", NUCLEO), ("boot/programas.mod", b"P" * 5000), ("boot/fuentes.srcfs", b"F" * 5000), ("boot/grub/grub.cfg", b"set x=1\n")):
        with open(p("B", ruta), "wb") as f:
            f.write(b)
    bios = sd.lee_bios(p("B"), EFI)
    ck(len(bios["codigo"]) == 440 and bios["codigo"][0x66:0x68] == b"\x90\x90", "el arranque no se fia del numero de disco de la BIOS")
    ck(len(bios["core"]) == 59 * 512 and struct.unpack_from("<QHH", bios["core"], 500) == (2, 58, 0x820), "el nucleo de GRUB sabe donde esta el resto de si mismo")
    ck(falla(lambda: sd.lee_bios(p("B"), b"otro SOMA")), "no mezcla dos versiones")
    with open(p("B", "core.img"), "wb") as f:
        f.write(b"C" * (2048 * 512))
    ck(falla(lambda: sd.lee_bios(p("B"))), "un nucleo de GRUB que no cabe en el hueco")

    def pen(nombre, **k):
        with open(p(nombre), "wb") as f:
            f.truncate(sd.IMAGEN_SECT * 512)
        graba(nombre, imagen=True, **k)

    def graba(nombre, efi=EFI, **k):
        with open(p(nombre), "r+b") as f:
            return sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), efi, b"L", b"\n" * 4096, log=lambda *a: None, **k)

    def mira(nombre):
        f = open(p(nombre), "r+b"); d = sd.Disco(f, sd.IMAGEN_SECT); fs = sd.Fat32(d, sd.P1_LBA, sd.SISTEMA_SECT)
        return d, {r: fs.leer(r) for r, es_dir, _ in fs.recorrer() if not es_dir}, f

    azar = os.urandom; os.urandom = lambda k: b"\x12\x34\x56\x78"[:k].ljust(k, b"\x9A")        # las dos imagenes, con los mismos numeros de serie
    pen("sin"); pen("con", bios=bios); os.urandom = azar
    (ds, fsin, h1), (dc, fcon, h2) = mira("sin"), mira("con")
    ck(ds.leer(0, 1)[440:] == dc.leer(0, 1)[440:] and ds.leer(0, 1)[:440] == bytes(440), "la tabla de particiones y la firma, iguales; sin el parche no hay codigo")
    ck(dc.leer(0, 1)[:440] == bios["codigo"] and dc.leer(1, 59) == bios["core"] and not any(dc.leer(60, sd.P1_LBA - 60)), "el arranque, en el sector 0 y el hueco")
    ck(not any(ds.leer(1, sd.P1_LBA - 1)), "sin el, el hueco vacio, como siempre")
    ck(all(fcon[r] == b for r, b in fsin.items()) and set(fcon) - set(fsin) == {"/" + r for r in bios["archivos"]}, "los archivos de siempre, iguales; y solo se anade /boot")
    ck(fcon["/EFI/BOOT/BOOTX64.EFI"] == EFI and fcon["/boot/soma.elf"] == NUCLEO, "los dos arranques, el mismo SOMA")
    p2 = sd.P1_LBA + sd.SISTEMA_SECT
    ck(all(ds.leer(l, 4096) == dc.leer(l, 4096) for l in range(p2, sd.IMAGEN_SECT - 4096, 400000)), "las otras tres particiones, iguales")
    b0 = dc.leer(0, 1)
    # actualizar: DATOS y lo demas, intactos; se guarda la version anterior; y sin lo de BIOS no queda un arranque que no lleva a nada
    dc.escribir(p2 + 5000, b"MIS DATOS".ljust(512, b"!")); h1.close(); h2.close()
    graba("con", efi=EFI + b"2", bios=bios); d, a, h = mira("con")
    ck(d.leer(0, 1) == b0 and a["/EFI/SOMA/ANTERIOR.EFI"] == EFI and a["/boot/soma.elf"] == NUCLEO and d.leer(p2 + 5000, 1).startswith(b"MIS DATOS"), "actualizar conserva todo"); h.close()
    graba("con", efi=EFI + b"3"); d, a, h = mira("con")
    ck(d.leer(0, 1) == bytes(440) + b0[440:] and "/boot/soma.elf" not in a and d.leer(p2 + 5000, 1).startswith(b"MIS DATOS"), "sin ella, queda como un pendrive solo UEFI"); h.close()
    graba("sin", bios=bios); d, a, h = mira("sin")
    ck(d.leer(0, 1)[:440] == bios["codigo"] and a["/boot/soma.elf"] == NUCLEO, "un pendrive de antes lo gana al actualizar"); h.close()
g = io.BytesIO(bytes(512) + b"EFI PART".ljust(512, b"\0") + bytes(512 * 100)); d = sd.Disco(g, 102); antes = g.getvalue()
ck(sd.pon_bios(d, bios, lambda *a: None) is False and g.getvalue() == antes, "un disco con GPT no se toca")
mk, ci = (open(os.path.join(R, f), encoding="utf-8").read() for f in ("Makefile", "construyeimagen.py"))
i = mk.index("t480s-usb: $(BUILD)"); j = mk.index("SOMA_1643", i); ck("-o build/usb/EFI/BOOT/BOOTX64.EFI" in mk[i:j] and "build/usb/EFI" not in mk[j:mk.index("@echo", j)], "el BOOTX64.EFI se hace antes y no se vuelve a tocar")
ck(ci.count("bios=arranque_bios()") == 2 and "1 << 20" in ci and "64 << 20" in ci, "construyeimagen.py lo pone al grabar y en la imagen publicada, que no crece")
print("%s test_bios_1643: %d comprobaciones, %d fallos" % ("FALLO" if mal else "ok ", n, mal))
sys.exit(1 if mal else 0)
