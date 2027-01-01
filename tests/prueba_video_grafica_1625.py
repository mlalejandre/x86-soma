#!/usr/bin/env python3
"""SOMA_1625_VIDEO_GRAFICA: en QEMU, un video a pantalla completa con los colores puestos por la grafica (un plano de mentira que usa la cuenta de
referencia de su programa: pc_bochs.c, -fw_cfg opt/soma/plano_prueba; el programa se prueba en tests/test_video_grafica_1625.py).
  - con `pantalla filtro on` los fotogramas llegan en YUV, los ensena el plano y SOMA no vuelca ninguno; los colores son los de siempre;
  - al salir, el ultimo fotograma vuelve a estar en XRGB en la ventana.
    make ARCH=x86_64 && python3 tests/prueba_video_grafica_1625.py      (deja build/tests/video_1625_*.png)
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU, la imagen o ffmpeg). Tarda un minuto."""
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
    with tempfile.TemporaryDirectory(prefix="soma_video1625_") as d:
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
        Image.frombytes("RGB", f[:2], f[2][:f[0] * f[1] * 3]).save(os.path.join(R, "build", "tests", "video_1625_%s.png" % n))
    except ImportError: pass
def uso(t, m):                                                          # cuadros que ha ensenado el plano y volcados de SOMA hasta la marca
    b = t[:t.find("\n" + m + "\n")]; c = re.findall(r"planos con escala: si \([^)]*\): ([^;]+); (\d+) cuadros", b); return (c[-1][0], int(c[-1][1])) if c else ("", -1)
def volcados(t, a, b):                                                 # lo que ha volcado SOMA entre las dos marcas
    v = [re.findall(r"SOMA ha volcado (\d+) cuadros", t[:t.find("\n" + m + "\n")]) for m in (a, b)]; return int(v[1][-1]) - int(v[0][-1]) if v[0] and v[1] else -1

def medio(f):                                                           # el color medio de la pantalla, por cuadrantes
    w, h, px = f; r = []
    for q in range(4):
        x0, y0 = (q & 1) * w // 2, (q >> 1) * h // 2; n = 0; a = [0, 0, 0]
        for y in range(y0 + 40, y0 + h // 2 - 40, 23):
            for x in range(x0 + 20, x0 + w // 2 - 20, 17):
                o = (y * w + x) * 3; n += 1
                for c in range(3): a[c] += px[o + c]
        r += [c / n for c in a]
    return r
fotos = {}
with tempfile.TemporaryDirectory() as d:
    v = os.path.join(d, "m.mp4"); media.genera("mp4-360", v)
    for modo in ("off", "on"):
        o = ["@9000", "pantalla plano on", "pantalla filtro " + modo, "big format yes", "media gui", "@1500", "media qemu mp4", "@1500", "media completa", "@3200", "pantalla controlador", "echo V_A", "@1000", "media pausa", "@3500", "echo VIDEO", "@2500",
             "media pausa", "@1500", "echo ESC_V", "@2500", "pantalla controlador", "echo V_C", "echo VUELTA", "@2500", "echo PLANO_FIN"]
        t, f = corre(o, ["-fw_cfg", "name=opt/soma/media,file=" + v], ("VIDEO", "ESC_V", "VUELTA")); fotos[modo] = f
        ck("KERNEL PANIC" not in t and "\nPLANO_FIN\n" in t, modo + ": las ordenes no acabaron")
        u = uso(t, "V_A"); ck(u[0] == "en uso" and u[1] > 5, "%s: el plano no se usa: %s" % (modo, u))
        g = re.findall(r"colores del video por la grafica: (\w+)[^,]*, (\d+) cuadros, (\d+) veces", t); g = g[-1] if g else ("", "0", "0")
        ck((g[0] == "encendidos" and int(g[1]) > 5 and g[2] == "0") if modo == "on" else (g[0] == "apagados" and g[1] == "0"), "%s: los colores: %s" % (modo, g)); print("  %s: %s cuadros en el plano, %s con los colores de la grafica" % (modo, u[1], g[1]))
        for n, x in f.items():
            if n != "ESC_V": guarda(modo + "_" + n.lower(), x)
        ck("[MEDIA] fin de la pantalla completa" in t, modo + ": no sale")
for n in ("VUELTA",):
    a, b = fotos["off"].get(n), fotos["on"].get(n)
    if a and b: dif = max(abs(x - y) for x, y in zip(medio(a), medio(b))); ck(dif < 12, "%s: los colores no son los mismos (%.1f)" % (n, dif)); print("  %s: %.1f de diferencia media" % (n, dif))
    else: ck(0, "sin fotos")
print("prueba_video_grafica_1625:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-2500:])
sys.exit(1 if mal else 0)
