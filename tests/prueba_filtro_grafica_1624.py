#!/usr/bin/env python3
"""SOMA_1624_FILTRO_GRAFICA: en QEMU, los modos de imagen de Consolas hechos por la grafica a pantalla completa, con un plano de mentira que usa las
cuentas de referencia de sus programas (pc_bochs.c, -fw_cfg opt/soma/plano_prueba; los programas se prueban en tests/test_intel_calculo_1623.c).
  - apagado, CRT lo pinta SOMA; con `pantalla filtro on`, CRT, Lineas, LCD y Nitida los ensena el plano y SOMA no vuelca fotogramas;
  - Pixel art sigue siendo del procesador; al salir, el escritorio vuelve.
    make ARCH=x86_64 && python3 tests/prueba_filtro_grafica_1624.py      (deja build/tests/filtro_1624_*.png)
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU, la imagen o ffmpeg). Tarda un minuto y medio."""
import importlib.util, os, re, shutil, socket, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(R, "build", "x86_64", "soma.iso")
if not shutil.which("qemu-system-x86_64") or not shutil.which("ffmpeg") or not os.path.isfile(ISO):
    print("no se puede probar: falta qemu-system-x86_64, ffmpeg o la imagen (make ARCH=x86_64)"); sys.exit(2)
def modulo(n):
    e = importlib.util.spec_from_file_location(n, os.path.join(R, "tests", n + ".py")); m = importlib.util.module_from_spec(e); e.loader.exec_module(m); return m
media, cons = modulo("prueba_media_579"), modulo("prueba_consolas_577")
os.makedirs(os.path.join(R, "build", "tests"), exist_ok=True)
mal = 0
def ck(c, que):
    global mal
    if not c: mal += 1; print("  FALLO:", que)
def corre(ordenes, extra, marcas, tope=240):
    """devuelve la serie y una foto en cada marca; tras la marca ESC_x pulsa Esc"""
    with tempfile.TemporaryDirectory(prefix="soma_plano1624_") as d:
        hdd, raw, mon, cf = (os.path.join(d, n) for n in ("hdd.img", "serie.txt", "mon.sock", "cmds.txt"))
        open(hdd, "wb").truncate(256 << 20); open(cf, "w").write("\n".join(ordenes) + "\n")
        q = subprocess.Popen(["qemu-system-x86_64", "-machine", "pc", "-m", "1G", "-smp", "2", "-cdrom", ISO, "-boot", "d", "-drive", "file=%s,format=raw,if=virtio" % hdd,
                              "-smbios", "type=1,serial=soma-auto", "-fw_cfg", "name=opt/soma/cmds,file=" + cf, "-fw_cfg", "name=opt/soma/plano_prueba,string=1", "-fw_cfg", "name=opt/soma/sin_cambio,string=1",
                              *extra, "-serial", "file:" + raw, "-display", "none", "-vga", "std", "-monitor", "unix:%s,server,nowait" % mon, "-no-reboot"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        lee = lambda: re.sub(r"\x1b\[[0-9;]*[a-zA-Z]", "", open(raw, "rb").read().decode("utf-8", "replace").replace("\r", "")) if os.path.exists(raw) else ""
        def monitor(o, espera):
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + "\n").encode()); time.sleep(espera); s.close()
        fotos, hechas, t, fin = {}, set(), "", time.time() + tope
        while time.time() < fin and q.poll() is None:
            t = lee()
            for m in marcas:
                if m in hechas or "\n" + m + "\n" not in t: continue
                hechas.add(m)
                if m.startswith("ESC"): monitor("sendkey esc", 0.5)
                else: p = os.path.join(d, m + ".ppm"); monitor("screendump " + p, 1.5); fotos[m] = media.ppm(p)
            if "\nPLANO_FIN\n" in t or "KERNEL PANIC" in t: break
            time.sleep(0.3)
        q.kill(); q.wait()
    return t, fotos
def borde(f):
    w, h, px = f; y = h // 2; v = [x for x in range(0, w, 2) if sum(px[(y * w + x) * 3:(y * w + x) * 3 + 3]) > 30]; return (min(v), max(v)) if v else (w, 0)
def guarda(n, f):
    try:
        from PIL import Image
        Image.frombytes("RGB", f[:2], f[2][:f[0] * f[1] * 3]).save(os.path.join(R, "build", "tests", "filtro_1624_%s.png" % n))
    except ImportError: pass
def uso(t, m):                                                          # cuadros que ha ensenado el plano y volcados de SOMA hasta la marca
    b = t[:t.find("\n" + m + "\n")]; c = re.findall(r"planos con escala: si \([^)]*\): ([^;]+); (\d+) cuadros", b); return (c[-1][0], int(c[-1][1])) if c else ("", -1)
def volcados(t, a, b):                                                 # lo que ha volcado SOMA entre las dos marcas
    v = [re.findall(r"SOMA ha volcado (\d+) cuadros", t[:t.find("\n" + m + "\n")]) for m in (a, b)]; return int(v[1][-1]) - int(v[0][-1]) if v[0] and v[1] else -1

with tempfile.TemporaryDirectory() as d:
    r = os.path.join(d, "r.md"); cons.rom_gen("md_rom_718.py")(r); MIRA = ["pantalla controlador"]
    o = ["@9000", "pantalla plano on", "megadrive qemu", "@6000", "megadrive imagen crt", "@1500", "megadrive completa", "@3500"] + MIRA + ["echo CPU", "@2500", "pantalla filtro on", "@2500"] + MIRA + ["echo G_A", "@2000"] + MIRA + ["echo G_B", "echo CRT", "@2500"]
    for m in ("lineas", "lcd", "nitida"): o += ["megadrive imagen " + m, "@2500"] + MIRA + ["echo " + m.upper(), "@2500"]
    o += ["megadrive imagen pixel", "@2500"] + MIRA + ["echo PIXEL", "@2500", "pantalla filtro off", "megadrive imagen crt", "@2000"] + MIRA + ["echo OFF", "@1000", "echo ESC_J", "@2500"] + MIRA + ["echo VUELTA", "@2500", "echo PLANO_FIN"]
    t, f = corre(o, ["-fw_cfg", "name=opt/soma/rom,file=" + r], ("CPU", "CRT", "LINEAS", "LCD", "NITIDA", "PIXEL", "ESC_J", "VUELTA"))
ck("KERNEL PANIC" not in t and "\nPLANO_FIN\n" in t, "las ordenes no acabaron")
ck(not uso(t, "CPU")[0].startswith("en uso"), "apagado, lo ensena el plano: %s" % (uso(t, "CPU"),)); ck("pantalla filtro: encendido" in t and "pantalla filtro: apagado" in t, "la orden no contesta")
u = uso(t, "G_B"); ck(u[0] == "en uso" and u[1] > 20, "CRT: el plano no se usa: %s" % (u,)); vo = volcados(t, "G_A", "G_B"); ck(0 <= vo <= 3, "CRT: SOMA sigue volcando fotogramas (%d)" % vo)
ant = u[1]
for m in ("LINEAS", "LCD", "NITIDA"): u = uso(t, m); ck(u[0] == "en uso" and u[1] > ant + 20, "%s: el plano no se usa: %s" % (m, u)); ant = u[1]
ck(not uso(t, "PIXEL")[0].startswith("en uso") and not uso(t, "OFF")[0].startswith("en uso"), "Pixel art, o apagado, lo sigue ensenando el plano")
for n, x in f.items():
    if n != "ESC_J": guarda(n.lower(), x)
for n in ("CPU", "CRT", "LINEAS", "LCD", "NITIDA", "PIXEL"):
    if not f.get(n): ck(0, "sin foto de " + n); continue
    a = borde(f[n]); ck(a[0] >= 238 and a[1] <= 1681 and a[1] - a[0] > 200, "%s: fuera de su sitio (240 a 1680): %s" % (n, a))
ck("[CONSOLAS] fin de la pantalla completa" in t and uso(t, "VUELTA")[0].startswith("para el video"), "al salir, el plano sigue puesto")
print("  CRT: %d volcados de SOMA en dos segundos con la grafica" % vo)
print("prueba_filtro_grafica_1624:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-3000:])
sys.exit(1 if mal else 0)
