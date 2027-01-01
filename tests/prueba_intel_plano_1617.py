#!/usr/bin/env python3
"""SOMA_1617_INTEL_PLANO: en QEMU, el camino del plano de video y juegos, con un plano de mentira (pc_bochs.c, -fw_cfg opt/soma/plano_prueba).
  - un video a pantalla completa lo ensena el plano: llega de borde a borde y SOMA no vuelca fotogramas; al salir, el escritorio vuelve;
  - un juego a pantalla completa en el modo Suave, igual; en Nitida lo sigue pintando SOMA;
  - con `pantalla plano off`, todo como siempre.
    make ARCH=x86_64 && python3 tests/prueba_intel_plano_1617.py      (deja build/tests/plano_1617_*.png)
Codigos de salida: 0 = bien, 1 = algo falla, 2 = no se puede probar (falta QEMU, la imagen o ffmpeg). Tarda unos dos minutos."""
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
    with tempfile.TemporaryDirectory(prefix="soma_plano1617_") as d:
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
        Image.frombytes("RGB", f[:2], f[2][:f[0] * f[1] * 3]).save(os.path.join(R, "build", "tests", "plano_1617_%s.png" % n))
    except ImportError: pass
def uso(t, m):                                                          # cuadros que ha ensenado el plano y volcados de SOMA hasta la marca
    b = t[:t.find("\n" + m + "\n")]; c = re.findall(r"planos con escala: si \([^)]*\): ([^;]+); (\d+) cuadros", b); return (c[-1][0], int(c[-1][1])) if c else ("", -1)
def volcados(t, a, b):                                                 # lo que ha volcado SOMA entre las dos marcas
    v = [re.findall(r"SOMA ha volcado (\d+) cuadros", t[:t.find("\n" + m + "\n")]) for m in (a, b)]; return int(v[1][-1]) - int(v[0][-1]) if v[0] and v[1] else -1

with tempfile.TemporaryDirectory() as d:                                # el video
    v = os.path.join(d, "m.mp4"); media.genera("mp4-360", v)
    o = ["@9000", "pantalla plano", "big format yes", "media gui", "@1500", "media qemu mp4", "@1500", "pantalla plano on", "media completa", "@3200", "pantalla controlador", "echo V_A", "@2000", "pantalla controlador", "echo V_B", "echo VIDEO",
         "@2500", "echo ESC_V", "@2500", "pantalla controlador", "echo V_C", "echo VUELTA", "@2500", "echo PLANO_FIN"]
    t, f = corre(o, ["-fw_cfg", "name=opt/soma/media,file=" + v], ("VIDEO", "ESC_V", "VUELTA"))
ck("KERNEL PANIC" not in t and "\nPLANO_FIN\n" in t, "video: las ordenes no acabaron")
ck("pantalla plano: apagado" in t and "pantalla plano: encendido" in t, "la orden no contesta")
u = uso(t, "V_A"); ck(u[0] == "en uso" and u[1] > 5, "video: el plano no se usa: %s" % (u,))
vo = volcados(t, "V_A", "V_B"); ck(0 <= vo <= 3, "video: SOMA sigue volcando fotogramas (%d)" % vo)
if f.get("VIDEO"): b = borde(f["VIDEO"]); guarda("video", f["VIDEO"]); ck(b[0] < 60 and b[1] > 1860, "video: no llega de borde a borde %s" % (b,))
else: ck(0, "video: sin foto")
ck("[MEDIA] fin de la pantalla completa" in t and uso(t, "V_C")[0].startswith("para el video"), "video: al salir, el plano sigue puesto")
print("  video: %d cuadros en el plano, %d volcados de SOMA en dos segundos" % (u[1], vo))

with tempfile.TemporaryDirectory() as d:                                # el juego
    r = os.path.join(d, "r.md"); cons.rom_gen("md_rom_718.py")(r)
    o = ["@9000", "pantalla plano on", "megadrive qemu", "@6000", "megadrive imagen suave", "@1500", "megadrive completa", "@4500", "pantalla controlador", "echo J_A", "@2000", "pantalla controlador", "echo J_B", "echo JUEGO",
         "@2500", "megadrive imagen nitida", "@1500", "pantalla controlador", "echo J_C", "echo NITIDA", "@2500", "echo ESC_J", "@2500", "pantalla controlador", "echo J_D", "echo VUELTA", "@2500", "echo PLANO_FIN"]
    t, f = corre(o, ["-fw_cfg", "name=opt/soma/rom,file=" + r], ("JUEGO", "NITIDA", "ESC_J", "VUELTA"))
ck("KERNEL PANIC" not in t and "\nPLANO_FIN\n" in t, "juego: las ordenes no acabaron")
u = uso(t, "J_A"); ck(u[0] == "en uso" and u[1] > 20, "juego: el plano no se usa: %s" % (u,))
vo = volcados(t, "J_A", "J_B"); ck(0 <= vo <= 3, "juego: SOMA sigue volcando fotogramas (%d)" % vo)
ck(uso(t, "J_C")[0].startswith("para el video"), "juego: en Nitida no se ha quitado el plano: %s" % (uso(t, "J_C"),))
if f.get("JUEGO") and f.get("NITIDA"):
    a, b = borde(f["JUEGO"]), borde(f["NITIDA"]); guarda("juego", f["JUEGO"]); guarda("nitida", f["NITIDA"]); ck(all(x[0] >= 238 and x[1] <= 1681 and x[1] - x[0] > 500 for x in (a, b)), "juego: fuera de su sitio (240 a 1680) con el plano o sin el: %s y %s" % (a, b))   # la imagen de la ROM se mueve
else: ck(0, "juego: sin fotos")
ck("[CONSOLAS] fin de la pantalla completa" in t and uso(t, "J_D")[0].startswith("para el video"), "juego: al salir, el plano sigue puesto")
print("  juego: %d cuadros en el plano, %d volcados de SOMA en dos segundos" % (u[1], vo))
print("prueba_intel_plano_1617:", "bien" if not mal else "%d fallos" % mal)
if mal: print(t[-3000:])
sys.exit(1 if mal else 0)
