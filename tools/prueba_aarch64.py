#!/usr/bin/env python3
"""SOMA_374_PRUEBAS_RAPIDAS: prueba de la imagen aarch64 (QEMU virt) por la consola serie.

Compila build/aarch64/soma.elf (si falta o con --compila), la arranca en qemu-system-aarch64 sin pantalla y le escribe
ordenes como lo haria una persona en la consola: el motor matematico, la VPN, SSH, la Mega Drive, la hoja y las ventanas
(que sin pantalla deben decir que no hay modo grafico, no caer en panico). Comprueba cada respuesta.

Uso:  python3 tools/prueba_aarch64.py [--compila] [--sin-compilar] [--timeout 120]
Sin compilador cruzado o sin qemu-system-aarch64 la prueba se OMITE (sale con 0 y lo dice).
"""
import argparse
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time

RAIZ = pathlib.Path(__file__).resolve().parent.parent

# (orden, texto que debe salir en su respuesta)
CASOS = [
    ("uptime", "Uptime:"),
    ("src_cat apps/deco_gb.c 0", "SOMA_"),                     # SOMA_836_FUENTES_ARM: solo esta en el modulo (la region del disco ya no lo lleva)
    ("calc 2^100", "= 1267650600228229401496703205376"),
    ("calc integra(x*e^x, x)", "= x*e^x - e^x + C"),
    ("calc resuelve(x^2-5x+6=0, x)", "= [x = 2, x = 3]"),
    ("calc edo(y''+y=0, y(0)=1, y'(0)=0)", "= y = cos(x)"),
    ("calc aprox(pi, 30)", "= 3.14159265358979323846264338328"),
    ("calc factores(2^67-1)", "= 193707721 * 761838257287"),
    ("calc factorial(20000)", "entero de 77338 cifras"),
    ("calc det([[1,2],[3,4]])", "= -2"),
    ("calc a := 7", "a = 7"),
    ("calc a^2", "= 49"),
    ("vpn", "VPN apagada"),
    ("ssh", "ssh ventana"),
    ("megadrive", "megadrive <rom>"),
    ("hoja", "hoja nueva"),
    ("vpn ventana", "No se pudo activar modo grafico"),
    ("calculadora 2+2", "No se pudo activar modo grafico"),
    ("megadrive ventana", "No se pudo activar modo grafico"),
    ("ssh ventana", "No se pudo activar modo grafico"),
    ("hoja ventana", "No se pudo activar modo grafico"),
    ("calc 3^3", "= 27"),
    ("calc grafica(x^2-4)", "corta el eje X en x = -2 y x = 2"),   # SOMA_376_GRAFICAS
]


def limpia(t: str) -> str:
    return re.sub(r"\x1b\[[0-9;]*[A-Za-z]", "", t).replace("\r", "")


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--compila", action="store_true", help="compila aunque ya exista la imagen")
    ap.add_argument("--sin-compilar", action="store_true")
    ap.add_argument("--timeout", type=int, default=240)
    a = ap.parse_args()

    qemu = shutil.which("qemu-system-aarch64")
    cc = shutil.which("aarch64-linux-gnu-gcc") or shutil.which("aarch64-elf-gcc")
    elf = RAIZ / "build" / "aarch64" / "soma.elf"
    if not qemu:
        print("== prueba_aarch64: no hay qemu-system-aarch64: SE OMITE")
        return 0
    if not a.sin_compilar and (a.compila or not elf.exists()):
        if not cc:
            print("== prueba_aarch64: no hay compilador cruzado aarch64: SE OMITE")
            return 0
        r = subprocess.run(["make", "ARCH=aarch64", f"-j{os.cpu_count() or 2}", "build/aarch64/soma.elf"], cwd=RAIZ,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if r.returncode:
            print(r.stdout[-4000:])
            print("prueba_aarch64: FALLA la compilacion")
            return 1
    if not elf.exists():
        print("== prueba_aarch64: no hay build/aarch64/soma.elf: SE OMITE")
        return 0

    with tempfile.TemporaryDirectory() as td:
        disco = pathlib.Path(td) / "disco.img"
        with open(disco, "wb") as f:
            f.truncate(64 << 20)
        cmd = [qemu, "-M", "virt", "-cpu", "cortex-a72", "-m", "512M", "-no-reboot", "-semihosting",
               "-kernel", str(elf), "-drive", f"file={disco},format=raw,if=none,id=hd0",
               *(["-device", f"loader,file={elf.parent / 'fuentes.srcfs'},addr=0x4F000000,force-raw=on"]   # SOMA_836_FUENTES_ARM
                 if (elf.parent / "fuentes.srcfs").exists() else []),
               "-device", "virtio-blk-device,drive=hd0", "-serial", "stdio", "-display", "none", "-monitor", "none"]
        p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        salida = bytearray()
        cerrojo = threading.Lock()

        def lee():
            while True:
                b = p.stdout.read1(4096) if hasattr(p.stdout, "read1") else p.stdout.read(1)
                if not b:
                    return
                with cerrojo:
                    salida.extend(b)

        hilo = threading.Thread(target=lee, daemon=True)
        hilo.start()

        def texto() -> str:
            with cerrojo:
                return limpia(salida.decode("utf-8", "replace"))

        def espera(cond, segundos) -> bool:
            fin = time.time() + segundos
            while time.time() < fin:
                if cond(texto()):
                    return True
                if p.poll() is not None:
                    return False
                time.sleep(0.1)
            return False

        fallos = 0
        try:
            if not espera(lambda t: "[SOMA ready]" in t and "HTTPD" in t, a.timeout):
                print(texto()[-3000:])
                print("prueba_aarch64: FALLA: no llega a [SOMA ready]")
                return 1
            time.sleep(0.5)
            for orden, esperado in CASOS:
                ini = len(texto())
                p.stdin.write((orden + "\r").encode())
                p.stdin.flush()
                # la respuesta termina cuando vuelve el indicador "soma>" tras el eco de la orden
                ok = espera(lambda t: re.search(r"\n[^\n]*soma> *$", t[ini:]) is not None and "\n" in t[ini:], 90)
                bloque = texto()[ini:]
                if "KERNEL PANIC" in bloque:
                    print(bloque[-3000:])
                    print(f"prueba_aarch64: FALLA: panico con '{orden}'")
                    return 1
                if not ok or esperado not in bloque:
                    fallos += 1
                    print(f"  MAL  {orden!r}: se esperaba {esperado!r}; salio: {bloque.strip()[:300]!r}")
                else:
                    print(f"  ok   {orden}")
        finally:
            p.kill()
            p.wait()
        if fallos:
            print(f"prueba_aarch64: FALLA ({fallos} de {len(CASOS)})")
            return 1
        print(f"prueba_aarch64: OK ({len(CASOS)} ordenes por la consola serie de aarch64)")
        return 0


if __name__ == "__main__":
    sys.exit(main())
