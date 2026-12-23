#!/usr/bin/env python3
"""SOMA_393_PRUEBA_LARGA: uso prolongado en QEMU (x86_64) buscando fugas de memoria y corrupcion del monticulo.

Uso:  python3 tools/soak_check.py [--rondas 12] [--fuga-kib 96] [--fuga-bloques 24] [--root DIR]

Arranca build/soma.iso con el escritorio y repite RONDAS veces la misma tanda de trabajo (abrir y cerrar todas las ventanas,
Python, JavaScript, compilar y ejecutar C, la hoja de calculo, archivos y servicios aislados). Tras cada ronda lee el estado del
monticulo (orden heap). La primera mitad de las rondas es de calentamiento (caches, fuentes, primeras reservas); en todas:
  - el monticulo debe seguir integro (Integridad: OK) y no debe haber ningun panico;
  - y en la segunda mitad, lo usado y los bloques vivos no pueden crecer de media mas de --fuga-kib y --fuga-bloques por ronda.
Codigos de salida: 0 = OK, 1 = fuga, corrupcion o panico, 2 = no se puede probar (falta qemu o la imagen)."""
import argparse
import re
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

TANDA = [
    "escritorio prueba 2",
    'python -c "print(sum(range(1000)))"',
    'js -c "console.log([1,2,3].map(function(x){return x*2}).join(\',\'))"',
    "write /workspace/soak.c int main(void){if(1){}}",          # sin ';' (el shell separa ordenes con ';')
    "cc -run /workspace/soak.c",
    "hoja nueva soak",
    "hoja pon A1 21",
    "hoja calcula =A1*2",
    "hoja cerrar",
    "write /tmp/soak.txt una linea de prueba",
    "cat /tmp/soak.txt",
    "rm /tmp/soak.txt",
    "sbx",
]


def lee_heap(bloque: str):
    usada = re.search(r"Memoria Usada:\s+(\d+) bytes", bloque)
    vivos = re.search(r"Bloques vivos:\s+(\d+)", bloque)
    integ = re.search(r"Integridad:\s+(\S+)", bloque)
    if not (usada and vivos and integ):
        return None
    return int(usada.group(1)), int(vivos.group(1)), integ.group(1)


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--rondas", type=int, default=12)
    ap.add_argument("--fuga-kib", type=float, default=96.0, help="crecimiento medio maximo de lo usado por ronda (KiB)")
    ap.add_argument("--fuga-bloques", type=float, default=24.0, help="crecimiento medio maximo de bloques vivos por ronda")
    ap.add_argument("--timeout", type=int, default=900)
    ap.add_argument("--root", type=Path, default=Path.cwd())
    ap.add_argument("--registro", type=Path, help="guarda aqui la salida de la consola serie")
    a = ap.parse_args()
    root = a.root.resolve()
    qemu = shutil.which("qemu-system-x86_64")
    iso = root / "build" / "soma.iso"
    if not iso.is_file():
        iso = root / "build" / "x86_64" / "soma.iso"
    if not qemu or not iso.is_file():
        print("SKIP: falta qemu-system-x86_64 o build/soma.iso (compila primero con 'make')")
        return 2
    rondas = max(6, a.rondas)                            # SOMA_542_PRUEBA_DUENOS: dos parejas de rondas en la segunda mitad
    cmds = ["@1500"]
    for r in range(rondas):
        cmds += TANDA + [f"echo SOAK_RONDA {r}", "heap"]
    cmds.append("echo SOAK_FIN")
    texto_cmds = "\n".join(cmds) + "\n"
    if len(texto_cmds.encode()) >= 8000:
        print("FALLO: demasiadas rondas para opt/soma/cmds (8 KiB); usa menos")
        return 2
    with tempfile.TemporaryDirectory(prefix="soma_soak_") as td:
        td = Path(td)
        disk, log, cf = td / "hdd.img", td / "serie.log", td / "cmds.txt"
        with open(disk, "wb") as f:
            f.truncate(64 * 1024 * 1024)
        cf.write_text(texto_cmds)
        out = open(log, "wb")
        proc = subprocess.Popen(
            [qemu, "-machine", "pc", "-cpu", "qemu64,+smep,+smap,vendor=GenuineIntel", "-m", "512M", "-no-reboot", "-cdrom", str(iso), "-smbios", "type=1,serial=soma-auto",
             "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0",
             "-drive", f"file={disk},format=raw,if=virtio", "-device", "isa-debug-exit,iobase=0xf4,iosize=0x04",
             "-fw_cfg", f"name=opt/soma/cmds,file={cf}",
             "-serial", "stdio", "-display", "none"],
            stdin=subprocess.DEVNULL, stdout=out, stderr=subprocess.DEVNULL)
        t0 = time.time()
        try:
            while time.time() - t0 < a.timeout and proc.poll() is None:
                t = log.read_bytes()
                if b"SOAK_FIN" in t.split(b"[CMD] echo SOAK_FIN", 1)[-1] or b"KERNEL PANIC" in t:
                    break
                time.sleep(1)
        finally:
            proc.kill()
            proc.wait()
            out.close()
        texto = log.read_bytes().decode("utf-8", "replace")
        if a.registro:
            a.registro.write_text(texto, encoding="utf-8")
    dur = time.time() - t0
    rc, informe = analiza(texto, rondas, a.fuga_kib, a.fuga_bloques, dur)
    print(informe)
    return rc


def analiza(texto: str, rondas: int, fuga_kib: float, fuga_bloques: float, dur: float = 0.0):
    """Decide a partir de la salida de la serie. -> (codigo, informe). Separada para probarla sin QEMU (tests/test_soak_393.py)."""
    if "KERNEL PANIC" in texto:
        i = texto.index("KERNEL PANIC")
        return 1, "FALLO: panico durante la prueba larga\n" + texto[max(0, i - 600):i + 1500]
    medidas = []
    for r in range(rondas):
        m = re.search(r"SOAK_RONDA %d\b.*?\[CMD\] heap(.*?)\[CMD-FIN\]" % r, texto, re.S)
        h = lee_heap(m.group(1)) if m else None
        if h is None:
            return 1, f"FALLO: no se pudo leer el monticulo tras la ronda {r} (una orden se colgo o el sistema se paro)"
        medidas.append(h)
    malas = [i for i, h in enumerate(medidas) if h[2] != "OK"]
    errores_orden = len(re.findall(r"\[USER\] proceso terminado por excepcion|KHEAP: CORRUPCION", texto))
    mitad = rondas // 2                                  # la primera mitad llena caches (fuentes, plantillas, ventanas): se mide la segunda
    # SOMA_542_PRUEBA_DUENOS: el minimo de dos rondas seguidas al principio y al final de la segunda mitad. Una cache que se reserva y
    # se suelta (el navegador: 4,4 MiB que van y vienen entre rondas) hacia saltar la prueba si caia justo en la ultima ronda; una fuga
    # de verdad crece en todas las rondas y sigue viendose en el minimo.
    # SOMA_641_NUCLEO_96: esa cache puede quedarse varias rondas seguidas (se ha visto hasta cuatro): con dos, a veces caia entera en
    # el final y la prueba fallaba sin fuga. Ahora el minimo de la primera mitad de la segunda mitad frente al de su ultima mitad
    # (5 rondas con las 20 de la CI); una fuga de verdad sigue creciendo en todas y se ve igual.
    w = max(2, (rondas - mitad) // 2)
    suelo = lambda a, b: (min(m[0] for m in medidas[a:b]), min(m[1] for m in medidas[a:b]))
    base, fin, n = suelo(mitad, mitad + w), suelo(rondas - w, rondas), rondas - w - mitad
    # SOMA_1017_SUELO_Y_TECHO: esa cache llega a quedarse siete rondas seguidas, hasta la ultima: el minimo del final la llevaba dentro
    # y el del principio no. Una fuga sube a la vez el minimo y el maximo; una cache que va y viene, solo uno de los dos: cuenta el menor.
    techo = lambda a, b: (max(m[0] for m in medidas[a:b]), max(m[1] for m in medidas[a:b]))
    tbase, tfin = techo(mitad, mitad + w), techo(rondas - w, rondas)
    kib = min(fin[0] - base[0], tfin[0] - tbase[0]) / 1024.0 / n
    blq = min(fin[1] - base[1], tfin[1] - tbase[1]) / n
    lineas = [f"SOAK x86_64: {rondas} rondas en {dur:.0f} s | usado {base[0] // 1024}..{tbase[0] // 1024} -> {fin[0] // 1024}..{tfin[0] // 1024} KiB ({kib:+.1f} KiB/ronda) | "
              f"bloques {base[1]}..{tbase[1]} -> {fin[1]}..{tfin[1]} ({blq:+.1f}/ronda) | integridad {'OK' if not malas else 'MAL en ' + str(malas)}"]
    for i, h in enumerate(medidas):
        lineas.append(f"  ronda {i:2d}: usado {h[0] // 1024:7d} KiB  bloques {h[1]:6d}  integridad {h[2]}")
    if malas or errores_orden:
        lineas.append("FALLO: el monticulo no esta integro o un programa murio por una excepcion")
        return 1, "\n".join(lineas)
    # SOMA_542_PRUEBA_DUENOS: la prueba de ventanas de cada ronda ('escritorio prueba 2') marca la aplicacion cuya memoria no vuelve;
    # desde el 542 descuenta lo que reservan las demas aplicaciones en segundo plano, asi que una marca en la segunda mitad es un fallo
    corte = re.search(r"SOAK_RONDA %d\b" % (mitad - 1), texto)
    marcas = re.findall(r"^ *([^\n:]+):[^\n]*<- (NO VUELVE|NO SE ABRIO)", texto[corte.end():] if corte else "", re.M)
    if marcas:
        lineas.append("FALLO: la prueba de ventanas marca: " + ", ".join(sorted({"%s (%s)" % (a.strip(), m) for a, m in marcas})))
        return 1, "\n".join(lineas)
    if kib > fuga_kib or blq > fuga_bloques:
        lineas.append(f"FALLO: en la segunda mitad crece mas de {fuga_kib} KiB o {fuga_bloques} bloques por ronda: hay una fuga")
        return 1, "\n".join(lineas)
    lineas.append("SOAK: OK")
    return 0, "\n".join(lineas)

if __name__ == "__main__":
    sys.exit(main())
