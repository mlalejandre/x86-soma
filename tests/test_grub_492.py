#!/usr/bin/env python3
"""SOMA_492_ARRANQUE: los menus de GRUB (QEMU y pendrive) ofrecen, en este orden, el escritorio, la terminal y el modo a prueba de
fallos, con las opciones que lee src/core/arranque.h; las pruebas automaticas no esperan al menu de QEMU; nada se ha perdido de
las opciones de antes del pendrive (otro PC, desde RAM, teclado, resolucion, un solo nucleo)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
fallos = 0; n = 0
def ck(c, que):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("FALLO:", que)
def entradas(t):
    """(titulo, linea multiboot, profundidad de submenu) de cada menuentry"""
    out = []; prof = 0
    for l in t.split("\n"):
        s = l.strip()
        if s.startswith("submenu "): prof += 1
        m = re.match(r'menuentry "([^"]+)"', s)
        if m: out.append([m.group(1), "", prof])
        if s.startswith("multiboot") and out: out[-1][1] = s
        if s == "}" and l.startswith("}") and prof: prof -= 1
    return out
for nombre, mb in (("grub/grub.cfg", "multiboot "), ("grub/grub-t480s.cfg", "multiboot2 ")):
    t = (R / nombre).read_text()
    # SOMA_586_ACTUALIZA_SEGURA: "Version anterior" solo aparece tras una actualizacion (dentro de un if) y encadena la EFI de antes
    e = [x for x in entradas(t) if not x[0].startswith("SOMA - Version anterior") and not x[0].startswith("Menu de arranque") and not x[0].startswith("SOMA - Diagnostico")]   # SOMA_923: la del menu (tecla m); SOMA_1633: la de diagnostico, abajo
    top = [x for x in e if x[2] == 0]
    ck(len(top) == 3, f"{nombre}: tres entradas principales ({len(top)})")
    ck([x[0] for x in top] == ["SOMA - Escritorio", "SOMA - Terminal (modo texto)", "SOMA - Modo a prueba de fallos"], f"{nombre}: escritorio, terminal y a prueba de fallos, en ese orden")
    ck(re.search(r"^set default=0$", t, re.M) is not None, f"{nombre}: sin tocar nada, el escritorio")
    ck(all(x[1].startswith(mb + "/boot/soma.elf") for x in e), f"{nombre}: todas cargan el nucleo con {mb.strip()}")
    ck("soma.inicio=" not in top[0][1] and "soma.seguro" not in top[0][1], f"{nombre}: el escritorio sin opciones de modo")
    ck("soma.inicio=terminal" in top[1][1] and "soma.seguro" not in top[1][1], f"{nombre}: la terminal")
    ck("soma.inicio=seguro" in top[2][1] and "soma.seguro" in top[2][1], f"{nombre}: a prueba de fallos")
    ck("soma.usbdisk=on" in top[2][1], f"{nombre}: a prueba de fallos conserva el disco USB (los archivos)")
    ck(all(len(x[1]) < 200 for x in e), f"{nombre}: la linea de ordenes cabe (256 bytes en bootfb.c)")
ant = (R / "grub/grub-t480s.cfg").read_text()
ck(re.search(r'if \[ -n "\$soma_ant" \]; then\n\s+menuentry "SOMA - Version anterior[^{]*\{[^}]*chainloader \$soma_ant', ant) is not None,
   "pendrive: la version anterior solo si la hay, y encadenando su EFI (SOMA_586)")
qemu = (R / "grub/grub.cfg").read_text()
ck(re.search(r"^\s*set timeout=[1-9]$", qemu, re.M) is not None and "timeout_style=hidden" in qemu and "--hotkey=m" in qemu, "QEMU: el logo unos segundos; el menu con la tecla m (SOMA_923_SPLASH)")
ck('smbios --type 1 --get-string 7 --set soma_serie' in qemu and '"$soma_serie" = "soma-auto"' in qemu, "QEMU: las pruebas automaticas no esperan")
# SOMA_543_RAM_MINIMA: si el nucleo no carga (poca RAM), el menu de QEMU lo explica y no intenta arrancar
ck("function soma_no_carga" in qemu and "64 MiB" in qemu and "terminal_output --append serial" in qemu, "QEMU: mensaje de carga fallida, tambien por la serie")
ck(len(re.findall(r'if \[ "\$\?" = "0" \]; then\n(?:\s*if \[ -f /boot/(?:fuentes\.srcfs|programas\.mod) \][^\n]*\n)*\s*boot\n\s*fi\n\s*soma_no_carga', qemu)) == 3
   or qemu.count('if [ "$?" = "0" ]; then boot; fi\n    soma_no_carga') == 3, "QEMU: las tres entradas arrancan solo si el nucleo cargo")   # SOMA_618_PRUEBAS: con el modulo de fuentes (607)   # SOMA_645: y el de programas (643)
for herr in ("tools/boot_smoke.py", "tools/hz_recorrido.py"):
    ck("type=1,serial=soma-auto" in (R / herr).read_text(), f"{herr} arranca sin esperar al menu")
usb = (R / "grub/grub-t480s.cfg").read_text()
e = entradas(usb)
ck("soma.maquina=t480s" in e[0][1], "pendrive: el escritorio es la entrada por defecto de antes (T480s, teclado espanol)")
ck("soma.usbdisk=on" in e[2][1], "pendrive: a prueba de fallos conserva el disco USB (los archivos)")
ck(re.search(r"^submenu ", usb, re.M) is not None, "pendrive: lo demas en un submenu")
diag = [x for x in e if x[0].startswith("SOMA - Diagnostico del arranque")]   # SOMA_1633_DIAGNOSTICO
ck(len(diag) == 1 and diag[0][2] == 0 and "soma.maquina=t480s" in diag[0][1] and "soma.diag=1" in diag[0][1] and "soma.texto" in diag[0][1] and "soma.seguro" not in diag[0][1], "pendrive: el diagnostico arranca lo mismo que el escritorio")
for t in re.findall(r'set default="([^"]+)"', usb): ck(any(x[0] == t for x in e), "GRUB elige una entrada que no existe: " + t)
viejas = ["", "soma.maquina=t480s soma.ram=1", "soma.ram=1", "soma.teclado=es", "soma.teclado=us", "soma.maquina=t480s soma.smp=off"]
opts = [x[1][len("multiboot2 /boot/soma.elf"):].strip() for x in e]
ck(all(v in opts for v in viejas), "pendrive: siguen todas las opciones de antes")
ck(any("gfxpayload=keep" in b for b in usb.split("menuentry")) and usb.count("1024x768x32,1024x768,auto") >= 2, "pendrive: resolucion nativa y segura")
print(f"{'FALLO' if fallos else 'ok '} test_grub_492: {n} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
