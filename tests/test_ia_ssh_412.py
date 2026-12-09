#!/usr/bin/env python3
"""SOMA_412_IA_SSH: la orden que SOMA manda al servidor por SSH, ejecutada de verdad con sh (como la ejecutaria el servidor).

  1. Sin systemd de usuario: sube el lanzador leyendo exactamente N bytes (lo que venga detras no se lee), para el lanzador viejo
     (un python con soma_lanzador.py), deja vivo lo que no lo es (un proceso que solo lleva "soma_lanzador.py" en sus argumentos),
     lo arranca con nohup y da su clave; el lanzador responde con ella.
  2. Con systemd de usuario (simulado: un systemctl que apunta lo que le piden) y linger: --actualizar-servicio conserva las
     variables del servicio que ya habia, y sale SOMA_SERVICIO y SOMA_LINGER.
pkill va envuelto: elige con el patron de verdad (pgrep -f) pero solo puede matar procesos de esta prueba, asi que no toca un
lanzador real que corra en el equipo. Hace falta sh, pgrep y python3 (Linux y macOS)."""
import os, shutil, signal, socket, subprocess, sys, tempfile, time, urllib.error, urllib.request
sys.dont_write_bytecode = True

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CC = os.environ.get("HOST_CC") or os.environ.get("CC") or "cc"
LANZ = os.path.join(RAIZ, "tools", "soma_lanzador.py")
mal = []

def ck(c, m):
    if not c: mal.append(m); print("FALLA:", m)

def libre():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0)); return s.getsockname()[1]

def estado(puerto, clave):
    req = urllib.request.Request("http://127.0.0.1:%d/v1/estado" % puerto, headers={"Authorization": "Bearer " + clave})
    try:
        with urllib.request.urlopen(req, timeout=2) as r: return r.status
    except urllib.error.HTTPError as e: return e.code
    except Exception: return 0

def herramienta(d, nombre, cuerpo):
    p = os.path.join(d, nombre)
    with open(p, "w") as f: f.write("#!/bin/sh\n" + cuerpo + "\n")
    os.chmod(p, 0o755)

def main():
    if not (shutil.which("sh") and shutil.which("pgrep")):
        print("== test_ia_ssh_412: sin sh o pgrep: SE OMITE"); return 0
    td = tempfile.mkdtemp(prefix="iassh412_")
    exe = os.path.join(td, "t")
    r = subprocess.run([CC, "-std=gnu11", "-O1", "-g", "-fsanitize=address,undefined", "-I" + os.path.join(RAIZ, "src", "agent"),
                        os.path.join(RAIZ, "tests", "test_ia_ssh_412.c"), os.path.join(RAIZ, "src", "agent", "ia_ssh.c"), "-o", exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[-1500:])
        if os.environ.get("HOST_REF"): return 1
        print("== test_ia_ssh_412: no compila aqui (sin ASan?): SE OMITE"); return 0
    r = subprocess.run([exe], capture_output=True, text=True); print(r.stdout.strip()); ck(r.returncode == 0, "piezas: " + r.stderr[-800:])
    datos = open(LANZ, "rb").read()
    orden = subprocess.run([exe, "--orden", str(len(datos))], capture_output=True, text=True).stdout
    procs = []
    try:
        for caso in ("nohup", "systemd"):
            home = os.path.join(td, caso); os.makedirs(home)
            bin_ = os.path.join(td, "bin_" + caso); os.makedirs(bin_)
            puerto = libre()
            # pkill: el patron de verdad, pero solo contra procesos de esta prueba
            herramienta(bin_, "pkill", 'for p in $(pgrep -f "$2"); do case "$(ps -o args= -p $p 2>/dev/null)" in *%s*) kill $p;; esac; done; exit 0' % td)
            herramienta(bin_, "sudo", "exit 1")
            if caso == "nohup":
                herramienta(bin_, "systemctl", "exit 1")
                herramienta(bin_, "loginctl", "exit 1")
                # un lanzador viejo (python ... soma_lanzador.py) y algo que solo lleva el nombre en los argumentos
                viejo_dir = os.path.join(td, "viejo"); os.makedirs(viejo_dir)
                shutil.copyfile(LANZ, os.path.join(viejo_dir, "soma_lanzador.py"))
                env_v = dict(os.environ, HOME=os.path.join(td, "viejo_home"), SOMA_LANZADOR_PORT=str(libre()), SOMA_LANZADOR_HOST="127.0.0.1")
                os.makedirs(env_v["HOME"])
                viejo = subprocess.Popen([sys.executable, os.path.join(viejo_dir, "soma_lanzador.py")], env=env_v,
                                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                inocente = subprocess.Popen(["sh", "-c", "sleep 60; echo %s/soma_lanzador.py" % td])
                procs += [viejo, inocente]
                time.sleep(1.5)
            else:
                log = os.path.join(td, "systemctl.log")
                herramienta(bin_, "systemctl", 'echo "$@" >> %s; exit 0' % log)
                herramienta(bin_, "loginctl", 'echo Linger=yes')
                u = os.path.join(home, ".config", "systemd", "user"); os.makedirs(u)
                with open(os.path.join(u, "soma-lanzador.service"), "w") as f:
                    f.write('[Service]\nEnvironment="MODELS_DIR=/datos/mis modelos"\nEnvironment="LLAMA_SERVER_BIN=/opt/llama/llama-server"\n')
            env = dict(os.environ, HOME=home, USER="prueba", PATH=bin_ + os.pathsep + os.environ.get("PATH", ""),
                       SOMA_IA_TLS="0", SOMA_LANZADOR_PORT=str(puerto), SOMA_LANZADOR_HOST="127.0.0.1", TMPDIR=td)
            for v in ("MODELS_DIR", "LLAMA_SERVER_BIN"): env.pop(v, None)
            # lo que manda SOMA: el lanzador y, detras, mas cosas que no deben acabar en el archivo
            p = subprocess.run(["sh", "-c", orden], input=datos + b"#basura que no es del lanzador\n" * 10, capture_output=True, timeout=60,
                               env=env, cwd=home)
            sal = p.stdout.decode("utf-8", "replace")
            lee = subprocess.run([exe, "--lee"], input=sal, capture_output=True, text=True).stdout.split()
            subido = os.path.join(home, ".local", "share", "soma", "soma_lanzador.py")
            ck(os.path.exists(subido) and open(subido, "rb").read() == datos, "%s: el lanzador no se subio identico" % caso)
            ck(lee and lee[0] == "1", "%s: SOMA no lee una clave en la salida: %r %r" % (caso, sal, p.stderr[-300:]))
            clave = lee[1] if lee else ""
            k = open(os.path.join(home, ".config", "soma", "lanzador.clave")).read().strip() if os.path.exists(os.path.join(home, ".config", "soma", "lanzador.clave")) else "?"
            ck(clave == k, "%s: la clave leida no es la del lanzador" % caso)
            if caso == "nohup":
                ck(lee[3] == "1" and lee[2] == "0", "nohup: deberia arrancarlo con nohup: %r" % sal)
                fin = time.time() + 10
                while estado(puerto, clave) != 200 and time.time() < fin: time.sleep(0.3)
                ck(estado(puerto, clave) == 200, "nohup: el lanzador nuevo no responde con su clave")
                ck(estado(puerto, "otraclave2345678") == 401, "nohup: el lanzador acepta otra clave")
                time.sleep(0.5)
                ck(viejo.poll() is not None, "nohup: el lanzador viejo sigue vivo")
                ck(inocente.poll() is None, "nohup: mato un proceso que no era un lanzador")
                subprocess.run(["pkill", "-f", os.path.join(home, ".local")], capture_output=True)
            else:
                ck(lee[2] == "1" and lee[4] == "1", "systemd: se esperaba SOMA_SERVICIO y SOMA_LINGER: %r" % sal)
                unit = open(os.path.join(home, ".config", "systemd", "user", "soma-lanzador.service")).read()
                ck('Environment="MODELS_DIR=/datos/mis modelos"' in unit and "LLAMA_SERVER_BIN=/opt/llama/llama-server" in unit,
                   "systemd: --actualizar-servicio perdio las variables del servicio")
                ck(subido in unit, "systemd: el servicio no apunta al lanzador nuevo")
                l = open(log).read()
                ck("--user daemon-reload" in l and "--user enable soma-lanzador" in l and "--user restart soma-lanzador" in l,
                   "systemd: no se pidio recargar, activar y reiniciar: %r" % l)
            print("  %s: %s" % (caso, " ".join(x for x in sal.split() if x.startswith("SOMA_") and not x.startswith("SOMA_CLAVE"))))
    finally:
        for q in procs:
            if q.poll() is None: q.kill()
        subprocess.run(["pkill", "-f", td], capture_output=True)
        shutil.rmtree(td, ignore_errors=True)
    print("ia_ssh_412: %s" % ("TODO BIEN" if not mal else "%d FALLOS" % len(mal)))
    return 1 if mal else 0

if __name__ == "__main__":
    sys.exit(main())
