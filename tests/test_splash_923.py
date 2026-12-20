#!/usr/bin/env python3
"""SOMA_923_SPLASH: el logo de arranque. Los dos menus de GRUB lo ponen nada mas empezar (antes de cualquier otra orden: con
"set default" e "insmod test" delante, GRUB no llegaba a pintar el fondo), con el menu escondido y la tecla m para sacarlo; las
pruebas automaticas siguen sin esperar; las tres imagenes llevan grub/soma_splash.tga. Y el logo del nucleo
(src/arch/x86_64/splash_logo.spl) es el mismo dibujo: descomprimido por tramos como en bootfb.c, coincide con la imagen de GRUB."""
import re, struct, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
fallos = 0; n = 0
def ck(c, que):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
for nombre in ("grub/grub.cfg", "grub/grub-t480s.cfg"):
    t = (R / nombre).read_text()
    ordenes = [l.strip() for l in t.split("\n") if l.strip() and not l.strip().startswith("#")]
    i_fondo = next((i for i, l in enumerate(ordenes) if l.startswith("background_image")), -1)
    ck(i_fondo >= 0 and ordenes[i_fondo] == "background_image /boot/grub/soma_splash.tga", f"{nombre}: pone el logo")
    ck(i_fondo + 1 < len(ordenes) and ordenes[i_fondo + 1] == "clear", f"{nombre}: clear justo despues (si no, no se pinta)")
    antes = ordenes[:i_fondo]
    ck(not any(l.startswith("set default") or l == "insmod test" or l.startswith("search") for l in antes), f"{nombre}: el logo antes que todo lo demas")
    ck("terminal_output $soma_gfx" in antes and "insmod tga" in antes and "insmod gfxterm_background" in antes, f"{nombre}: gfxterm, png y el fondo cargados")
    ck(not any(l.startswith("if terminal_output") for l in ordenes), f"{nombre}: terminal_output fuera de un if (dentro no pintaba)")
    ck("set timeout_style=hidden" in ordenes and re.search(r"^\s*set timeout=2$", t, re.M), f"{nombre}: sin menu, 2 s para pulsar m")
    ck(re.search(r'menuentry "Menu de arranque \(tecla m\)" --hotkey=m \{[^}]*set soma_menu=1[^}]*export soma_menu[^}]*terminal_output console[^}]*configfile \$prefix/grub.cfg', t) is not None,
       f"{nombre}: la tecla m vuelve a leer el menu con soma_menu=1, en texto")
    ck(re.search(r'if \[ "\$soma_menu" = "1" \]; then\n\s*set timeout_style=menu\n\s*set timeout=-1', t) is not None, f"{nombre}: con m, el menu de siempre y sin cuenta atras")
usb = (R / "grub/grub-t480s.cfg").read_text()
ck('"$grub_platform" = "efi" -a "$soma_menu" != "1"' in usb, "pendrive: abrir el menu no cuenta como otro arranque de prueba (SOMA_586)")
q = (R / "grub/grub.cfg").read_text()
ck(q.index('set timeout=0') > q.index('set timeout=2'), "QEMU: las pruebas automaticas (soma-auto) siguen sin esperar")
mk = (R / "Makefile").read_text()
ck(mk.count("grub/soma_splash.tga") >= 4, "Makefile: el logo va en las dos ISO y en el BOOTX64.EFI del pendrive")
ck("gfxterm_background tga" in mk, "Makefile: el pendrive lleva los modulos del fondo")
# el logo del nucleo
d = (R / "src/arch/x86_64/splash_logo.spl").read_bytes()
ck(d[:4] == b"SPL1", "splash_logo.spl: cabecera")
lw, lh, x0, y0, rw, rh = struct.unpack_from("<HHHHHH", d, 4)
ck((rw, rh) == (1920, 1080) and 0 < lw <= 1024 and x0 + lw <= rw and y0 + lh <= rh, "splash_logo.spl: el recuadro cabe en el dibujo")
fondo = tuple(d[16:19]); pal = d[20:20 + 768]; p = 20 + 768
filas = []
for y in range(lh):
    f = bytearray(); 
    while len(f) < lw and p + 1 < len(d): f += bytes([d[p + 1]]) * d[p]; p += 2
    ck(len(f) == lw, f"fila {y}: los tramos no se pasan de la fila") if len(f) != lw else None
    filas.append(f)
ck(p == len(d), "splash_logo.spl: los tramos acaban justo al final")
try:
    from PIL import Image
    im = Image.open(R / "grub/soma_splash.tga").convert("RGB")
    ck(im.size == (rw, rh), "soma_splash.tga: 1920x1080")
    ck(im.getpixel((5, 5)) == fondo and im.getpixel((rw - 5, rh - 5)) == fondo, "el fondo del nucleo es el de la imagen")
    dif = 0; cuenta = 0
    for y in range(0, lh, 7):
        for x in range(0, lw, 7):
            a = im.getpixel((x0 + x, y0 + y)); b = pal[3 * filas[y][x]:3 * filas[y][x] + 3]
            dif += sum(abs(a[k] - b[k]) for k in range(3)); cuenta += 1
    ck(dif / cuenta < 6, f"el logo del nucleo es el de GRUB (diferencia media {dif / cuenta:.2f})")
    ck(all(im.getpixel((x, y)) == fondo for x, y in ((x0 - 3, y0 + lh // 2), (x0 + lw + 2, y0 + lh // 2), (rw // 2, y0 - 3), (rw // 2, y0 + lh + 2))), "fuera del recuadro, solo fondo")
except ImportError:
    print("  (sin Pillow: no se compara con la imagen de GRUB)")
b = (R / "src/arch/x86_64/bootfb.c").read_text()
ck('bootinfo_has_option("soma.texto")' in b and "SOMA_923_SPLASH" in b, "bootfb.c: soma.texto ensena el texto de siempre")
ck("if (con_splash) { con_splash = 0; con_on = 1; con_attr = 15; pinta_negro(); con_redraw(); return; }" in b, "bootfb.c: un panico quita el logo y ensena el texto")
k = (R / "src/core/kernel.c").read_text()
ck(k.index("bootfb_splash_quita();") < k.index("Preparando la terminal de SOMA"), "kernel.c: la terminal (menu de arranque) quita el logo")
print(f"{'FALLO' if fallos else 'ok '} test_splash_923: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
