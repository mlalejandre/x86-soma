#!/usr/bin/env python3
"""SOMA_539_MEDIDA_BASE: cuanto descansa la CPU y cuanta memoria se queda cada aplicacion, medido en QEMU (x86_64, solo Linux).

Uso:  python3 tools/perfil_reposo.py [--escenarios vacio,dibujar,terminal] [--todas] [--medir 8] [--json salida.json]
                                     [--max-activo-vacio PCT] [--max-activo-ventana PCT] [--max-despertares N]

Arranca build/soma.iso con el escritorio y, para cada escenario (el escritorio vacio o una aplicacion abierta y quieta), mide
durante --medir segundos:
  - el reposo: cada ~10 ms se pregunta a QEMU (monitor) si la CPU esta detenida (HLT) y, si no, en que funcion esta; con los
    simbolos de build/x86_64/soma.elf sale el reparto del tiempo activo;
  - los despertares por segundo: cuantas veces se pone en marcha cada hilo (columna de 'ps' antes y despues), sin contar el hilo
    inactivo ni el que lanza las ordenes;
  - la CPU que gasta el proceso QEMU en el anfitrion;
  - la memoria del monticulo del nucleo que cuesta abrir la aplicacion y la que sigue ocupada al cerrarla ('ram -v').
Las esperas entre ordenes son '@ms' del hilo de ordenes de prueba: no retienen el cerrojo de la terminal (un 'sleep' si, y el
hilo del informe de arranque se quedaba esperando a 1 kHz y falseaba la medida).

Las cifras de QEMU sin KVM (TCG) sirven para comparar SOMA consigo mismo (antes y despues de un cambio), no con un equipo real.
Codigos de salida: 0 = dentro de los limites, 1 = algun limite superado o el sistema no respondio, 2 = no se puede medir.
"""
import argparse
import bisect
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# nombre -> orden de la consola que abre la ventana (None = escritorio vacio). Son las que abren una ventana sin mas argumentos.
APLICACIONES = {
    "vacio": None, "dibujar": "paint", "terminal": "terminal", "monitor": "monitor", "navegador": "navegador",
    "archivos": "archivos", "imagenes": "imagen", "memoria": "memview", "programar": "studio", "agentes": "agentes",
    "media": "media gui", "pdf": "pdf", "grabadora": "grabadora", "camara": "camara", "captura": "captura abrir",
    "ajustes": "ajustes", "youtube": "youtube", "calendario": "agenda abrir", "correo": "correo", "discos": "discos",
    "noticias": "noticias", "contactos": "contactos abrir", "hoja": "hoja ventana", "textos": "textos ventana",
    "ssh": "ssh ventana", "vpn": "vpn ventana", "juegos": "megadrive ventana", "calculadora": "calculadora",
    "minero": "minero ventana", "wikipedia": "wiki", "partituras": "partituras", "compresor": "compresor",
    "maquetador": "latex",
    "reposo": "reposo",      # SOMA_584_REPOSO: la pantalla apagada (como con la tapa cerrada); va el ultimo
}
POR_DEFECTO = ["vacio", "dibujar", "terminal", "monitor", "navegador"]
NO_CUENTAN = {"idle", "cmds"}            # hilos que no son despertares del sistema: el inactivo y el que lanza las ordenes


def ordenes(escenarios, medir_s):
    """Texto para -fw_cfg name=opt/soma/cmds."""
    ms = int(medir_s * 1000)
    c = ["@4000"]
    for e in escenarios:
        abrir = APLICACIONES[e]
        c += ["ram base"]
        if abrir:
            c += [abrir]
        c += ["@3000", "echo PERF_MIDE " + e, "ps", "@%d" % ms, "ps", "ram -v", "echo PERF_HECHO " + e, "cerrar todo", "@1200",
              "ram -v", "echo PERF_CERRADO " + e]
    c += ["heap", "echo PERF_FIN"]
    return "\n".join(c) + "\n"


def ticks_ps(bloque):
    """{(tid, nombre): veces que se puso en marcha} de la tabla corta de 'ps'."""
    d = {}
    for m in re.finditer(r"^(\d+)\s+(\S+)\s+(?:READY|SLEEP|RUNNING|DEAD)\s+(\d+)\s", bloque, re.M):
        d[(m.group(1), m.group(2))] = int(m.group(3))
    return d


def despertares(ps0, ps1, segundos):
    """Despertares por segundo de todos los hilos (sin el inactivo ni el de las ordenes) y los 5 que mas."""
    por = {}
    for k, v in ps1.items():
        if k[1] in NO_CUENTAN:
            continue
        d = v - ps0.get(k, 0)
        if d > 0:
            por[k[1]] = por.get(k[1], 0) + d / segundos
    top = sorted(por.items(), key=lambda x: -x[1])[:5]
    return sum(por.values()), top


def kib_delta(bloque, etiqueta):
    m = re.search(re.escape(etiqueta) + r"\s*:\s*([+-]?\d+) KiB", bloque)
    return int(m.group(1)) if m else None


def bloques_cmd(texto):
    """[(orden, salida)] de la consola serie."""
    partes = re.split(r"^\[CMD\] ", texto, flags=re.M)[1:]
    return [(p.split("\n", 1)[0].strip(), p.split("\n", 1)[1] if "\n" in p else "") for p in partes]


def analiza_serie(texto, escenarios, medir_s):
    """Por escenario: despertares, deltas de memoria. Separada para probarla sin QEMU (tests/test_perfil_539.py)."""
    b = bloques_cmd(texto)
    res = {}
    for i, (orden, salida) in enumerate(b):
        m = re.match(r"echo PERF_MIDE (\S+)", orden)
        if not m or i + 4 >= len(b):
            continue
        e = m.group(1)
        if b[i + 1][0] != "ps" or b[i + 2][0] != "ps" or not b[i + 3][0].startswith("ram"):
            continue
        tot, top = despertares(ticks_ps(b[i + 1][1]), ticks_ps(b[i + 2][1]), medir_s)
        r = {"despertares_s": round(tot, 1), "hilos": [[n, round(v, 1)] for n, v in top],
             "heap_abierta_kib": kib_delta(b[i + 3][1], "Heap en uso")}
        for j in range(i + 4, min(i + 9, len(b))):
            if b[j][0] == "echo PERF_CERRADO " + e and b[j - 1][0].startswith("ram"):
                r["heap_cerrada_kib"] = kib_delta(b[j - 1][1], "Heap en uso")
        res[e] = r
    heap = re.search(r"Memoria Usada:\s+(\d+) bytes", texto.rsplit("[CMD] heap", 1)[-1]) if "[CMD] heap" in texto else None
    integ = re.search(r"Integridad:\s+(\S+)", texto.rsplit("[CMD] heap", 1)[-1]) if "[CMD] heap" in texto else None
    return res, (int(heap.group(1)) // 1024 if heap else None), (integ.group(1) if integ else None)


def simbolos(elf):
    out = subprocess.run(["nm", "-n", str(elf)], capture_output=True, text=True).stdout
    s = []
    for l in out.splitlines():
        p = l.split()
        if len(p) == 3 and p[1] in "tT":
            s.append((int(p[0], 16), p[2]))
    return s


def reparto(muestras, syms):
    """muestras: [(rip, cpl, hlt)] -> (% en HLT, [(funcion, % del total)])."""
    if not muestras:
        return 0.0, []
    dirs = [a for a, _ in syms]
    n = len(muestras); hlt = 0; cuenta = {}
    for rip, cpl, h in muestras:
        if h:
            hlt += 1
            continue
        if cpl == 3:
            f = "<ring 3>"
        else:
            i = bisect.bisect_right(dirs, rip) - 1
            f = syms[i][1] if i >= 0 else hex(rip)
        cuenta[f] = cuenta.get(f, 0) + 1
    top = sorted(cuenta.items(), key=lambda x: -x[1])[:8]
    return 100.0 * hlt / n, [(f, 100.0 * c / n) for f, c in top]


class Monitor:
    def __init__(self, ruta):
        self.s = socket.socket(socket.AF_UNIX)
        for _ in range(100):
            try:
                self.s.connect(str(ruta)); break
            except OSError:
                time.sleep(0.1)
        self.s.settimeout(2)
        self.lee()

    def lee(self):
        b = b""
        while not b.endswith(b"(qemu) "):
            try:
                c = self.s.recv(65536)
            except socket.timeout:
                break
            if not c:
                break
            b += c
        return b.decode(errors="replace")

    def muestra(self):
        self.s.sendall(b"info registers\n")
        t = self.lee()
        m = re.search(r"RIP=([0-9a-f]+)", t); c = re.search(r"CPL=(\d)", t); h = re.search(r"HLT=(\d)", t)
        if not m:
            return None
        return int(m.group(1), 16), int(c.group(1)) if c else 0, bool(h and h.group(1) == "1")


def cpu_s(pid):
    f = Path("/proc/%d/stat" % pid).read_text().split(")")[1].split()
    return (int(f[11]) + int(f[12])) / os.sysconf("SC_CLK_TCK")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--escenarios", default=",".join(POR_DEFECTO), help="lista separada por comas: " + ",".join(APLICACIONES))
    ap.add_argument("--todas", action="store_true", help="todas las aplicaciones")
    ap.add_argument("--medir", type=float, default=8.0, help="segundos de medida por escenario")
    ap.add_argument("--memoria", default="512M")
    ap.add_argument("--json", type=Path, help="guarda aqui los resultados")
    ap.add_argument("--registro", type=Path, help="guarda aqui la salida de la consola serie")
    ap.add_argument("--max-activo-vacio", type=float, default=None, help="%% maximo de CPU activa con el escritorio vacio")
    ap.add_argument("--max-activo-ventana", type=float, default=None, help="%% maximo de CPU activa con una ventana quieta")
    ap.add_argument("--max-despertares", type=float, default=None, help="despertares por segundo como mucho (escritorio vacio)")
    ap.add_argument("--root", type=Path, default=Path.cwd())
    a = ap.parse_args()
    root = a.root.resolve()
    escenarios = list(APLICACIONES) if a.todas else [e.strip() for e in a.escenarios.split(",") if e.strip()]
    for e in escenarios:
        if e not in APLICACIONES:
            print("escenario desconocido: %s (hay: %s)" % (e, ", ".join(APLICACIONES))); return 2
    qemu = shutil.which("qemu-system-x86_64")
    iso = root / "build" / "soma.iso"
    elf = root / "build" / "x86_64" / "soma.elf"
    if not sys.platform.startswith("linux"):
        print("SKIP: la medida usa /proc (solo Linux)"); return 2
    if not qemu or not iso.is_file() or not elf.is_file():
        print("SKIP: falta qemu-system-x86_64, build/soma.iso o build/x86_64/soma.elf (compila con 'make')"); return 2
    texto_cmds = ordenes(escenarios, a.medir)
    if len(texto_cmds.encode()) >= 8000:
        print("demasiados escenarios para opt/soma/cmds (8 KiB): mide en dos tandas"); return 2
    syms = simbolos(elf)
    muestras = {e: [] for e in escenarios}; anfitrion = {}
    with tempfile.TemporaryDirectory(prefix="soma_perfil_") as td:
        td = Path(td)
        disco, log, cf, mon = td / "hdd.img", td / "serie.log", td / "cmds.txt", td / "mon.sock"
        with open(disco, "wb") as f:
            f.truncate(64 * 1024 * 1024)
        cf.write_text(texto_cmds)
        proc = subprocess.Popen(
            [qemu, "-machine", "pc", "-cpu", "qemu64,+smep,+smap", "-m", a.memoria, "-no-reboot", "-cdrom", str(iso),
             "-smbios", "type=1,serial=soma-auto", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0",
             "-drive", "file=%s,format=raw,if=virtio" % disco, "-fw_cfg", "name=opt/soma/cmds,file=%s" % cf,
             "-serial", "file:%s" % log, "-display", "none", "-monitor", "unix:%s,server,nowait" % mon],
            stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        try:
            m = Monitor(mon)
            limite = time.time() + 120 + len(escenarios) * (a.medir + 12)
            actual = None; leido = 0; cola = ""; cpu0 = 0.0; t0 = 0.0
            while time.time() < limite and proc.poll() is None:
                if log.exists():
                    with open(log, "rb") as f:
                        f.seek(leido); crudo = f.read()
                    leido += len(crudo); nuevo = crudo.decode("utf-8", "replace")
                    cola = (cola + nuevo)[-6000:]
                    if "KERNEL PANIC" in nuevo:
                        break
                    if actual is None:
                        i = cola.rfind("echo PERF_MIDE ")
                        if i >= 0:
                            e = cola[i + 15:].split("\n", 1)[0].strip()
                            resto = cola[i:]
                            if (e in muestras and e not in anfitrion and resto.count("[CMD] ps") == 1
                                    and "[CMD-FIN]" in resto.split("[CMD] ps", 1)[1]):
                                actual = e; cpu0 = cpu_s(proc.pid); t0 = time.time()
                    elif "[CMD] ps" in nuevo:
                        anfitrion[actual] = 100.0 * (cpu_s(proc.pid) - cpu0) / max(0.1, time.time() - t0)
                        actual = None
                    if "PERF_FIN" in cola and cola.rstrip().endswith("[CMD-FIN]"):
                        break
                if actual is not None:
                    s = m.muestra()
                    if s:
                        muestras[actual].append(s)
                    time.sleep(0.008)
                else:
                    time.sleep(0.05)
        finally:
            proc.kill(); proc.wait()
        texto = log.read_text("utf-8", "replace") if log.exists() else ""
        if a.registro:
            a.registro.write_text(texto, encoding="utf-8")
    if "KERNEL PANIC" in texto:
        i = texto.index("KERNEL PANIC"); print("FALLO: panico durante la medida\n" + texto[max(0, i - 400):i + 1200]); return 1
    por, heap_kib, integ = analiza_serie(texto, escenarios, a.medir)
    resultado = {"medir_s": a.medir, "escenarios": {}, "heap_final_kib": heap_kib, "integridad": integ}
    print("Perfil de reposo en QEMU (TCG, %s, %.0f s por escenario)" % (a.memoria, a.medir))
    print("  %-12s %7s %10s %9s %10s %10s  %s" % ("escenario", "en HLT", "despert/s", "CPU anf.", "heap abre", "heap cierra", "funciones activas"))
    fallos = []
    for e in escenarios:
        hl, top = reparto(muestras[e], syms)
        r = por.get(e)
        if r is None or not muestras[e]:
            print("  %-12s sin datos (el escenario no llego a medirse)" % e); fallos.append(e + ": sin datos"); continue
        r.update({"muestras": len(muestras[e]), "hlt_pct": round(hl, 1), "activo_pct": round(100 - hl, 1),
                  "cpu_anfitrion_pct": round(anfitrion.get(e, -1), 1), "funciones": [[f, round(p, 1)] for f, p in top]})
        resultado["escenarios"][e] = r
        ha = r.get("heap_abierta_kib"); hc = r.get("heap_cerrada_kib")
        print("  %-12s %6.0f%% %10.0f %8.0f%% %9s %10s  %s" % (
            e, hl, r["despertares_s"], r["cpu_anfitrion_pct"], "-" if ha is None else "%+d K" % ha,
            "-" if hc is None else "%+d K" % hc, " ".join("%s %.1f" % (f, p) for f, p in top[:4])))
        if e == "vacio":
            if a.max_activo_vacio is not None and 100 - hl > a.max_activo_vacio:
                fallos.append("vacio: %.0f%% activo (maximo %.0f%%)" % (100 - hl, a.max_activo_vacio))
            if a.max_despertares is not None and r["despertares_s"] > a.max_despertares:
                fallos.append("vacio: %.0f despertares/s (maximo %.0f)" % (r["despertares_s"], a.max_despertares))
        elif a.max_activo_ventana is not None and e != "navegador" and 100 - hl > a.max_activo_ventana:
            fallos.append("%s: %.0f%% activo (maximo %.0f%%)" % (e, 100 - hl, a.max_activo_ventana))
    for e in escenarios:
        r = resultado["escenarios"].get(e)
        if r and r["hilos"]:
            print("  despertares %-10s %s" % (e + ":", ", ".join("%s %.0f" % (n, v) for n, v in r["hilos"])))
    print("  monticulo al final: %s KiB | integridad: %s" % (heap_kib, integ))
    if integ and integ != "OK":
        fallos.append("monticulo: integridad " + integ)
    if a.json:
        a.json.write_text(json.dumps(resultado, indent=1, ensure_ascii=False), encoding="utf-8")
    if fallos:
        print("FALLO: " + "; ".join(fallos)); return 1
    print("PERFIL: OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
