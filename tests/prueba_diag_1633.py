#!/usr/bin/env python3
"""SOMA_1633_DIAGNOSTICO en QEMU, como en un equipo: UEFI, GRUB y SOMA desde una imagen de pendrive. Una sola maquina encendida por caso (la RAM
sobrevive a los reinicios, como en un reinicio en caliente de verdad).
  A. Se cuelga en la etapa 5, antes de tener disco: al reiniciar arranca solo el diagnostico; a los 90 s apunta donde esta parado y reinicia;
     arranca a prueba de fallos, llega al escritorio y INFORME.TXT lleva el registro del arranque que se colgo. GRUB vuelve a lo normal.
  B. Se cuelga en la etapa 9, con disco: ARRANQUE.TXT ya tiene el registro hasta esa etapa aunque se corte la corriente.
  C. Un arranque normal: no toca ARRANQUE.TXT, deja el apunte de GRUB a cero y el siguiente es otra vez normal.
  D. Un panico: el codigo QR de la pantalla se lee y lleva la etapa y la direccion (si hay lector de QR: pyzbar).
    make ARCH=x86_64 && make ARCH=x86_64 PLATFORM=qemu_virt t480s-usb && python3 tests/prueba_diag_1633.py [A B C D] [--guarda DIR]
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar. Tarda unos siete minutos."""
import os, re, shutil, socket, subprocess, sys, tempfile, time, urllib.parse
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(R, "tools"))
import soma_disco as sd   # noqa: E402
EFI = os.path.join(R, "build/usb/EFI/BOOT/BOOTX64.EFI")
CODE, VARS = "/usr/share/OVMF/OVMF_CODE_4M.fd", "/usr/share/OVMF/OVMF_VARS_4M.fd"
if not shutil.which("qemu-system-x86_64") or not shutil.which("grub-mkstandalone") or not all(os.path.isfile(p) for p in (EFI, CODE, VARS)):
    print("no se puede probar: falta QEMU, grub-mkstandalone, OVMF o BOOTX64.EFI (make ARCH=x86_64 PLATFORM=qemu_virt t480s-usb)"); sys.exit(2)
args = sys.argv[1:]; guarda = args[args.index("--guarda") + 1] if "--guarda" in args else None
casos = [a for a in args if a in "ABCD" and len(a) == 1] or list("ABCD")
mal = 0
def ck(c, que):
    global mal
    print(("  bien   " if c else "  FALLO  ") + que)
    if not c: mal += 1

def efi_con(d, extra):
    """el mismo pendrive, con opciones de mas en las entradas Escritorio y Diagnostico"""
    if not extra: return open(EFI, "rb").read()
    g = open(os.path.join(R, "grub/grub-t480s.cfg"), encoding="utf-8").read()
    for t in ("SOMA - Escritorio", "SOMA - Diagnostico del arranque"):
        i = g.index('menuentry "' + t); j = g.index("\n", g.index("multiboot2", i)); g = g[:j] + " " + extra + g[j:]
    c, s = os.path.join(d, "g.cfg"), os.path.join(d, "x.efi"); open(c, "w", encoding="utf-8").write(g); B = os.path.join(R, "build/x86_64")
    subprocess.run(["grub-mkstandalone", "-O", "x86_64-efi", "-o", s, "--modules=part_gpt part_msdos fat multiboot2 all_video gfxterm efi_gop normal test search search_fs_file loadenv chain echo sleep gfxterm_background tga",
                    "boot/grub/grub.cfg=" + c, "boot/soma.elf=" + B + "/soma.elf", "boot/fuentes.srcfs=" + B + "/fuentes.srcfs", "boot/programas.mod=" + B + "/programas.mod"], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return open(s, "rb").read()

class Maquina:
    def __init__(self, d, nombre, extra="", ordenes=()):
        self.img, self.log, mon, nv = (os.path.join(d, nombre + e) for e in (".img", ".log", ".sock", ".fd")); shutil.copy(VARS, nv); self.mon = mon
        open(self.img, "wb").truncate(sd.IMAGEN_SECT * 512)
        with open(self.img, "r+b") as f: sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), efi_con(d, extra), b"SOMA\n", b"\n" * 262144, log=lambda *a: None, imagen=True)
        self.p = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", "2G", "-smp", "2", "-drive", "if=pflash,format=raw,readonly=on,file=" + CODE, "-drive", "if=pflash,format=raw,file=" + nv,
                                   "-device", "qemu-xhci,id=x", "-drive", "if=none,id=u,file=%s,format=raw" % self.img, "-device", "usb-storage,bus=x.0,drive=u,bootindex=1", "-vga", "std", "-display", "none",
                                   "-fw_cfg", "name=opt/soma/cmds,string=" + (";".join(ordenes) or "@1000"), "-serial", "file:" + self.log, "-monitor", "unix:%s,server,nowait" % mon], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    def texto(self): return re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", open(self.log, encoding="utf-8", errors="replace").read().replace("\r", "")) if os.path.exists(self.log) else ""
    def arranques(self): return self.texto().split("PMM: Inicializado")[1:]
    def espera(self, pat, s, desde=0):
        fin = time.time() + s
        while time.time() < fin:
            if re.search(pat, self.texto()[desde:], re.M): return True
            time.sleep(0.5)
        return False
    def manda(self, o):
        s = socket.socket(socket.AF_UNIX); s.connect(self.mon); time.sleep(0.2); s.sendall((o + "\n").encode()); time.sleep(0.6); s.close()
    def fin(self):
        self.p.kill(); self.p.wait(); r = {}
        with open(self.img, "r+b") as f:
            fs = sd.Fat32(sd.Disco(f, sd.IMAGEN_SECT), sd.P1_LBA, sd.SISTEMA_SECT)
            for n in ("INFORME.TXT", "ARRANQUE.TXT", "EFI/SOMA/GRUBENV"): r[n] = (fs.leer("/" + n) or b"").rstrip(b"\n").decode("utf-8", "replace")
        if guarda:
            os.makedirs(guarda, exist_ok=True); b = os.path.join(guarda, os.path.basename(self.img)[:-4])
            open(b + "_serie.txt", "w").write(self.texto())
            for n in ("INFORME.TXT", "ARRANQUE.TXT"): open(b + "_" + n, "w").write(r[n])
        return r
PARA = r"soma\.cuelga: aqui se para"
with tempfile.TemporaryDirectory(prefix="soma_diag1633_") as td:
    if "A" in casos:
        print("A. se cuelga antes de tener disco")
        m = Maquina(td, "a", "soma.cuelga=5", ["@9000", "echo DIAG_FIN"])
        ck(m.espera(PARA, 120), "el primer arranque se queda en la etapa 5"); m.manda("system_reset")
        m.espera(r"^DIAG_FIN", 330); time.sleep(6); a = m.arranques(); r = m.fin()
        ck(len(a) == 3, "tres arranques (%d)" % len(a))
        if len(a) == 3:
            ck("DIAGNOSTICO: el arranque esta parado en la etapa 5/13" in a[1] and "BACKTRACE" in a[1] and "DIAGNOSTICO:" not in a[0], "el segundo es el de diagnostico: dice donde y reinicia solo")
            ck("se quedo arrancando, en la etapa 5" in a[1], "el segundo ya ve el registro del primero")
            ck("acabo en panico, tras la etapa 5" in a[2] and "A PRUEBA DE FALLOS" in a[2] and "DIAG_FIN" in a[2], "el tercero, a prueba de fallos, llega al escritorio")
        i = r["INFORME.TXT"]
        ck("== Registro del arranque ANTERIOR ==" in i and "parado en la etapa 5/13" in i, "INFORME.TXT lleva el registro del que se colgo")
        ck("Mapa de memoria del firmware" in i and re.search(r"0x[0-9A-F]{12} \+ 0x[0-9A-F]{12}  RAM", i) is not None and "== hw ==" in i and "== usb ==" in i, "y lo nuevo del informe (memoria, hw, usb)")
        ck(re.search(r"(?:[0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}", i.replace("00:00:00:00:00:00", "")) is None, "sin una MAC entera")
        ck("soma_arranque=0" in r["EFI/SOMA/GRUBENV"] and "soma_prueba=0" in r["EFI/SOMA/GRUBENV"], "GRUB vuelve a lo normal")
    if "B" in casos:
        print("B. se cuelga con disco")
        m = Maquina(td, "b", "soma.cuelga=9", [])
        ck(m.espera(PARA, 120), "se queda en la etapa 9"); n = len(m.texto()); m.manda("system_reset")
        ck(m.espera(PARA, 120, n), "el diagnostico tambien"); r = m.fin(); i = r["ARRANQUE.TXT"]
        ck("  9. agente" in i and "== Registro de este arranque ==" in i and "[ARRANQUE 8/13]" in i and "Registro del arranque ANTERIOR: se quedo arrancando, en la etapa 9" in i, "ARRANQUE.TXT esta al dia aunque se corte la corriente")
        ck("soma_arranque=2" in r["EFI/SOMA/GRUBENV"], "GRUB sabe que el siguiente va a prueba de fallos")
    if "C" in casos:
        print("C. todo normal")
        m = Maquina(td, "c", "", ["@9000", "echo DIAG_FIN", "@4000", "reboot"])
        m.espera(r"^DIAG_FIN", 150); n = len(m.texto()); ck(m.espera(r"^DIAG_FIN", 150, n), "arranca, reinicia y arranca"); time.sleep(6); a = m.arranques(); r = m.fin()
        ck(all("soma.diag" not in x and "A PRUEBA DE FALLOS" not in x for x in a) and len(a) >= 2, "los dos, normales")
        ck(len(a) > 1 and "CAJA NEGRA" not in a[1], "un reinicio pedido no es un fallo")
        ck(r["ARRANQUE.TXT"].startswith("SOMA - ARRANQUE.TXT\r\n\r\nVacio"), "ARRANQUE.TXT sin tocar"); ck("soma_arranque=0" in r["EFI/SOMA/GRUBENV"], "apunte de GRUB a cero")
    if "D" in casos:
        print("D. panico con codigo QR")
        m = Maquina(td, "d", "", ["@3000", "crash"])
        ck(m.espera(r"codigo QR abre un aviso", 150), "el panico dice que hay un codigo"); time.sleep(2); f = os.path.join(guarda or td, "panico.ppm"); m.manda("screendump " + f); time.sleep(1); r = m.fin()
        try:
            from pyzbar import pyzbar
            from PIL import Image
        except ImportError: print("  (sin lector de QR: no se lee)")
        else:
            q = pyzbar.decode(Image.open(f)); u = q[0].data.decode() if q else ""; v = urllib.parse.parse_qs(urllib.parse.urlparse(u).query)
            ck(u.startswith("https://github.com/mlalejandre/x86-soma/issues/new?") and "Page Fault" in v.get("title", [""])[0], "se lee en la pantalla y abre un aviso en GitHub")
            b = v.get("body", [""])[0]; ck("RIP 0x" in b and "escritorio" in b and "crash" in b, "lleva la direccion, el momento y lo ultimo del registro"); print("\n".join("      | " + x for x in b.split("\n")))
print("prueba_diag_1633: %s" % ("TODO BIEN" if not mal else "%d fallos" % mal)); sys.exit(1 if mal else 0)
