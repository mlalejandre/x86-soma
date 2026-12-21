#!/usr/bin/env python3
"""SOMA_468_HZ_RED: recorrido del escritorio en QEMU para la serie Horizonte (solo lectura sobre el proyecto).

Uso:  python3 tools/hz_recorrido.py [--capturas DIR] [--solo NOMBRE] [-v] [--root DIR]

Arranca build/soma.iso en QEMU (x86_64, con pantalla virtual) y, con el escritorio ya en marcha, ejecuta las ordenes de cada
escenario por la entrada fw_cfg opt/soma/cmds (SOMA_159: el resultado sale por la consola serie entre [CMD] y [CMD-FIN]).
Cada escenario dice que textos deben salir. Con --capturas guarda una captura de pantalla (monitor de QEMU, screendump) al final
de cada escenario, en PNG si esta Pillow y si no en PPM.

Codigos de salida: 0 = todo bien, 1 = algun escenario falla, 2 = no se puede probar (falta QEMU o la imagen).
Las fases de Horizonte anaden escenarios a ESCENARIOS; los anteriores no se tocan (son la prueba de regresion).
"""
import argparse
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

# (nombre, ordenes separadas por ';' -- '@ms' espera --, textos que deben salir, textos que no deben salir)
ESCENARIOS = [
    ("ventanas", "@9000;escritorio prueba 2",
     ["RESULTADO: correcto"], ["NO VUELVE", "NO SE ABRIO", "DANADA"]),
    ("rendimiento", "@6000;rendimiento reinicia;@8000;rendimiento",
     ["fotogramas:"], []),
    # SOMA_489_HZ_UNICO: el orbe de fondo ya no existe (la orden lo dice); la barra arriba (por defecto) y abajo, con las ventanas dentro
    # SOMA_938_BARRA_ESCONDIDA: la barra se esconde como el dock: maximizada = la pantalla entera; con 'escritorio barra fija', la de antes
    ("orbe", "@8000;escritorio orbe;escritorio barra;monitor;calculadora;@2000;escritorio ventanas 2 maximizar;escritorio ventanas;"
             "escritorio barra fija;escritorio ventanas;escritorio barra abajo;escritorio ventanas;escritorio barra arriba;escritorio barra auto;escritorio ventanas",
     ["el orbe de fondo ya no existe", "la barra esta arriba", "(0,0 1920x1080) activa maximizada", "la barra esta fija",
      "(0,40 1920x1040) activa maximizada", "la barra esta abajo", "(0,0 1920x1040) activa maximizada", "la barra se esconde",
      "todas las ventanas en el area util"],
     ["NO VUELVE", "NO SE ABRIO", "DANADA", "bajo la barra", "WATCHDOG"]),
    # SOMA_470_HZ_IDENT: las 35 aplicaciones (todas menos el asistente) se abren, se apartan, se traen y se cierran; numeros de ventana
    ("todas", "@9000;escritorio prueba todas;monitor;terminal;terminal;@1500;escritorio ventanas",
     ["RESULTADO: correcto (todas", "aplicaciones: 35", "Ventanas: 3 a la vista", "Monitor del sistema  (", "uso reciente: #"],
     ["REVISAR", "NO VUELVE", "DANADA", "WATCHDOG"]),
    # SOMA_471_HZ_BARRA: con la barra, todas las aplicaciones siguen abriendose y cerrandose; ventanas siempre en el area util,
    # tambien a 1280x720 y 1024x768; apagar en caliente deja las ventanas
    ("barra", "@8000;escritorio horizonte on;escritorio prueba todas;escritorio tamano 1280x720;@2500;monitor;terminal;calculadora;"
              "noticias;@1500;escritorio ventanas;escritorio tamano 1024x768;@2500;escritorio ventanas;escritorio barra abajo;@1500;escritorio ventanas",
     ["SOMA Horizonte es el escritorio", "RESULTADO: correcto (todas", "todas las ventanas en el area util", "la barra esta abajo", "Ventanas: 4 a la vista"],
     ["REVISAR", "NO VUELVE", "DANADA", "bajo la barra", "WATCHDOG"]),
    # SOMA_472_HZ_CAMPO: lo que propone el campo (sin IA, siempre igual) y que Inicio no se queda con las peticiones de otros hilos
    ("campo", "@8000;escritorio horizonte on;escritorio buscar calcu;escritorio buscar hoja de calculo;escritorio buscar capital de mongolia;"
              "escritorio buscar terminl;escritorio prueba 2",
     ["92  Calculadora", "100  Hoja de c", "Intro se lo preguntaria a SOMA", "Terminal   (orden: terminal)", "RESULTADO: correcto"],
     ["REVISAR", "NO VUELVE", "DANADA", "WATCHDOG"]),
    # SOMA_473_HZ_VENTANAS: apartar y deshacer, maximizar (area util) y restaurar, cerrar; con Horizonte
    ("botones", "@8000;escritorio barra abajo;monitor;calculadora;@1500;escritorio ventanas 2 apartar;escritorio ventanas deshacer;"
                "escritorio ventanas 1 maximizar;escritorio ventanas;escritorio ventanas 1 maximizar;escritorio ventanas 2 cerrar;escritorio ventanas",
     ["Apartada", "Deshecho: Has apartado Calculadora", "Maximizada", "(0,0 1920x1080) activa maximizada", "Restaurada", "Cerrada", "Ventanas: 1 a la vista"],
     ["WATCHDOG", "bajo la barra"]),
    # SOMA_474_HZ_ABIERTO: «Todo lo abierto» (sin Horizonte no se abre), estado de SOMA, cerrar una apartada desde la consola
    ("abierto", "@8000;youtube;calculadora;@1500;escritorio ventanas 1 apartar;escritorio ventanas;"
                "escritorio abierto;@1500;escritorio ventanas 1 cerrar;escritorio ventanas",
     ["(apartada) video-en-pausa", "SOMA: libre", "en pantalla", "Cerrada", "Ventanas: 1 a la vista, 0 apartadas"],
     ["WATCHDOG", "bajo la barra"]),
    # SOMA_475_HZ_TECLAS: la ayuda de Horizonte (sin Horizonte, la de siempre) y que la consola sigue respondiendo con ella abierta
    ("teclas", "@8000;calculadora;escritorio ayuda;@1500;escritorio ventanas",
     ["la ayuda de Horizonte en pantalla", "Ventanas: 1 a la vista"],
     ["WATCHDOG", "bajo la barra"]),
    # SOMA_476_HZ_COLUMNAS: izquierda y derecha, deshacer, el centro que no cabe, 20 ciclos con el sitio de antes recuperado exacto
    ("columnas", "@8000;escritorio barra abajo;monitor;calculadora;@1500;escritorio columna izquierda 2;escritorio columna derecha 1;escritorio ventanas;"
                 "escritorio columna soltar 2;escritorio ventanas;escritorio columna izquierda 2;escritorio ventanas deshacer;escritorio columna centro 1;" +
                 ";".join(["escritorio columna izquierda 2;escritorio columna soltar 2"] * 20) + ";escritorio ventanas",
     ["(6,6 951x1028) columna izquierda", "Monitor del sistema: columna derecha (963,6 951x1028)", "Deshecho: Has puesto en columna Calculadora",
      "No cabe en esa columna", "#2  Calculadora  (1252,114 620x918)"],
     ["WATCHDOG", "bajo la barra"]),
    # SOMA_477_HZ_PILAS: dos ventanas en la misma columna forman una pila; la de debajo no se aparta; apagar Horizonte las deja flotando
    ("pilas", "@8000;escritorio barra abajo;wiki;calculadora;terminal;@2500;escritorio columna izquierda 1;escritorio columna derecha 2;"
              "escritorio columna derecha 3;escritorio ventanas;escritorio ventanas 2 traer;escritorio ventanas",
     ["#2  Calculadora  (963,6 951x1028) columna derecha en-pila-debajo", "Ventanas: 3 a la vista, 0 apartadas", "#2  Calculadora  (963,6 951x1028) activa columna derecha",
      "#3  Terminal  (963,6 951x1028) columna derecha en-pila-debajo"],
     ["WATCHDOG", "REVISAR"]),
    # SOMA_478_HZ_SOMA: el estado de SOMA en la barra no cambia nada mas (la prueba con un modelo falso esta en docs/PARCHE_478)
    ("soma", "@8000;escritorio horizonte on;calculadora;@3000;escritorio ventanas",
     ["SOMA: libre", "#1  Calculadora", "activa"], ["WATCHDOG"]),
    # SOMA_479_HZ_VALIDA: la matriz de Horizonte (dos veces: la primera llena las caches de cada aplicacion a cada tamano)
    ("matriz", "@8000;escritorio horizonte on;escritorio prueba horizonte;escritorio prueba horizonte",
     ["Matriz de Horizonte", "aplicaciones: 34", "integridad del heap: correcta\nRESULTADO: correcto"], ["REVISAR", "DANADA", "WATCHDOG"]),
    # SOMA_479_HZ_VALIDA; SOMA_489_HZ_UNICO: mover la barra arriba y abajo 50 veces con columnas y pilas, y cambiar de resolucion:
    # ninguna ventana se pierde ni queda bajo la barra
    ("estabilidad", "@8000;wiki;calculadora;terminal;@2500;escritorio columna izquierda 1;escritorio columna derecha 2;escritorio columna derecha 3;" +
                    ";".join(["escritorio barra abajo;escritorio barra arriba"] * 25) +
                    ";escritorio columna izquierda 1;escritorio tamano 1280x720;@2500;escritorio tamano 1920x1080;@2500;escritorio ventanas",
     ["Ventanas: 3 a la vista, 0 apartadas", "todas las ventanas en el area util", "la barra esta arriba"], ["WATCHDOG", "bajo la barra"]),
    # SOMA_484_HZ_PANEL: el panel de SOMA aparta las ventanas (tambien maximizadas y en columna) y las devuelve a su sitio exacto;
    # a 1280x720 tambien (SOMA_489_HZ_UNICO: con la barra arriba)
    ("lateral", "@8000;monitor;calculadora;@2500;escritorio columna izquierda 1;escritorio ventanas 2 maximizar;"
                "escritorio lateral prueba;escritorio tamano 1280x720;@2500;escritorio lateral prueba;escritorio lateral;escritorio ventanas",
     ["PANEL: correcto", "LANZADORES: correcto", "Crear: 11 aplicaciones", "SOMA vive en el panel de la izquierda", "Ventanas: 2 a la vista"],
     ["NO VUELVE", "FUERA DEL AREA", "PANEL: revisar", "LANZADORES: revisar", "FALTA en", "WATCHDOG", "bajo la barra"]),
]

PROHIBIDO = ["KERNEL PANIC", "Fallo critico", "Triple fault", "[ESCRITORIO] tras el fallo"]


def captura(sock: Path, destino: Path) -> Path:
    ppm = destino.with_suffix(".ppm")
    s = socket.socket(socket.AF_UNIX)
    s.connect(str(sock)); s.settimeout(3)
    s.sendall(f"screendump {ppm}\n".encode())
    time.sleep(1.5)
    s.close()
    try:
        from PIL import Image
        Image.open(ppm).save(destino.with_suffix(".png"))
        ppm.unlink()
        return destino.with_suffix(".png")
    except Exception:
        return ppm


def escenario(root: Path, qemu: str, nombre: str, ordenes: str, capdir) -> list:
    fallos = []
    with tempfile.TemporaryDirectory(prefix="soma_hz_") as td:
        td = Path(td)
        disk = td / "hdd.img"
        with open(disk, "wb") as fh:
            fh.truncate(64 * 1024 * 1024)
        cmds = td / "cmds.txt"
        cmds.write_text(ordenes)
        log = td / "serie.log"
        sock = td / "mon.sock"
        iso = root / "build" / "soma.iso"
        cmd = [qemu, "-machine", "pc", "-m", "512M", "-no-reboot",
               "-fw_cfg", "name=opt/soma/sin_asistente,string=1",
               "-fw_cfg", f"name=opt/soma/cmds,file={cmds}",
               "-cdrom", str(iso), "-smbios", "type=1,serial=soma-auto", "-netdev", "user,id=net0", "-device", "virtio-net-pci,netdev=net0",
               "-drive", f"file={disk},format=raw,if=virtio", "-device", "isa-debug-exit,iobase=0xf4,iosize=0x04",
               "-vga", "std", "-display", "none", "-monitor", f"unix:{sock},server,nowait", "-serial", f"file:{log}"]
        proc = subprocess.Popen(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
        try:
            n = sum(1 for o in ordenes.split(";") if o and not o.startswith("@"))
            t0 = time.time()
            texto = ""
            while time.time() - t0 < 240:
                texto = log.read_bytes().decode("utf-8", "replace") if log.exists() else ""
                if texto.count("[CMD-FIN]") >= n or proc.poll() is not None:
                    break
                time.sleep(0.5)
            if texto.count("[CMD-FIN]") < n:
                fallos.append(f"{nombre}: las ordenes no terminaron ({texto.count('[CMD-FIN]')} de {n})")
            for p in PROHIBIDO:
                if p in texto:
                    fallos.append(f"{nombre}: salio '{p}'")
            if capdir:
                time.sleep(1.0)
                capdir.mkdir(parents=True, exist_ok=True)
                try:
                    captura(sock, capdir / nombre)
                except Exception as e:
                    fallos.append(f"{nombre}: no se pudo hacer la captura ({e})")
            salida = texto[texto.find("[CMD]"):] if "[CMD]" in texto else ""
            return fallos, salida
        finally:
            if proc.poll() is None:
                proc.kill(); proc.wait()


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", type=Path, default=Path.cwd())
    ap.add_argument("--capturas", type=Path, default=None)
    ap.add_argument("--solo", default="", help="solo el escenario con este nombre")
    ap.add_argument("-v", "--verbose", action="store_true")
    a = ap.parse_args()
    root = a.root.resolve()
    qemu = shutil.which("qemu-system-x86_64")
    if not qemu or not (root / "build" / "soma.iso").is_file():
        print("hz_recorrido: falta qemu-system-x86_64 o build/soma.iso: NO SE PUEDE PROBAR")
        return 2
    total = []
    for nombre, ordenes, deben, no_deben in ESCENARIOS:
        if a.solo and a.solo != nombre:
            continue
        fallos, salida = escenario(root, qemu, nombre, ordenes, a.capturas)
        for d in deben:
            if d not in salida:
                fallos.append(f"{nombre}: no salio '{d}'")
        for d in no_deben:
            if d in salida:
                fallos.append(f"{nombre}: salio '{d}'")
        print(f"[hz] {nombre}: {'bien' if not fallos else 'FALLA'}")
        if a.verbose or fallos:
            for l in salida.splitlines()[:60]:
                print("     " + l)
        for f in fallos:
            print("     - " + f)
        total += fallos
    print("hz_recorrido: " + ("todo bien" if not total else f"{len(total)} fallo(s)"))
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
