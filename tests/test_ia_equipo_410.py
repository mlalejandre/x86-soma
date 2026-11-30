#!/usr/bin/env python3
"""SOMA_410_IA_EQUIPO: lo que hace el Mac para que la IA funcione en el portatil.

- tools/ia_equipo.py preparar() contra un "servidor" simulado: el SSH se ejecuta aqui mismo con un HOME temporal, sin systemd (asi
  prueba el camino de nohup) y con el lanzador REAL; tiene que dejarlo en marcha, leer su clave y comprobar que responde con ella.
  Sin SSH tiene que decir como arreglarlo (ssh-copy-id) y no inventarse nada.
- IA.TXT: formato (4 KiB, texto, la clave) y que construyeimagen/soma_disco lo ponen en la particion SISTEMA del pendrive.
- ejecutar.py y construyeimagen.py tienen las opciones nuevas.
Nada de esto toca el equipo: ni systemd, ni sudo, ni procesos que no sean suyos."""
import os, shutil, socket, subprocess, sys, tempfile, time
sys.dont_write_bytecode = True                                        # no deja __pycache__ en tools/

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
mal = []

def ck(c, m):
    if not c: mal.append(m); print("FALLA:", m)

def libre():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0)); return s.getsockname()[1]

def main():
    td = tempfile.mkdtemp(prefix="ia410_")
    home = os.path.join(td, "home"); os.makedirs(home)
    falso = os.path.join(td, "bin"); os.makedirs(falso)
    for n in ("systemctl", "loginctl", "sudo"):                       # sin systemd de usuario ni sudo: camino de nohup
        with open(os.path.join(falso, n), "w") as f: f.write("#!/bin/sh\nexit 1\n")
        os.chmod(os.path.join(falso, n), 0o755)
    with open(os.path.join(falso, "pkill"), "w") as f: f.write("#!/bin/sh\nexit 0\n")   # no mata nada del equipo
    os.chmod(os.path.join(falso, "pkill"), 0o755)
    puerto = libre()
    os.environ.update(SERVER_IP="127.0.0.1", SERVER_USER="prueba", SOMA_LANZADOR_PORT=str(puerto), SERVER_PORT=str(libre()),
                      MODELS_DIR=os.path.join(td, "modelos"), LLAMA_SERVER_BIN="/bin/false")
    os.makedirs(os.environ["MODELS_DIR"] + "/a")
    open(os.environ["MODELS_DIR"] + "/a/A-1B.gguf", "wb").write(b"GGUF")
    sys.path.insert(0, os.path.join(RAIZ, "tools"))
    import ia_equipo
    import soma_disco as sd

    def ssh(cmd, timeout=60):
        env = dict(os.environ, HOME=home, PATH=falso + os.pathsep + os.environ.get("PATH", ""), SOMA_LANZADOR_HOST="127.0.0.1",
                   STRATA_PERFILES=os.path.join(td, "nada"))
        return subprocess.run(["sh", "-c", cmd], capture_output=True, text=True, timeout=timeout, env=env, cwd=home)

    def scp(local, remoto):
        dst = os.path.join(home, remoto); os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(local, dst)
        return subprocess.CompletedProcess([], 0, "", "")

    log = []
    try:
        d = ia_equipo.preparar(log=log.append, ssh=ssh, scp=scp, espera_s=15)
        print("\n".join("  " + l for l in log))
        ck(d is not None, "preparar() no devolvio nada: " + " | ".join(log))
        if d:
            ck(ia_equipo.clave_valida(d["clave"]), "la clave no tiene el formato del lanzador: %r" % d["clave"])
            k = open(os.path.join(home, ".config/soma/lanzador.clave")).read().strip()
            ck(d["clave"] == k, "la clave no es la que guardo el lanzador")
            ck(d["responde"], "el lanzador no respondia con su clave")
            ck(ia_equipo.lanzador_responde(d["clave"], "127.0.0.1", puerto)[0] == 200, "el lanzador no responde con la clave")
            ck(ia_equipo.lanzador_responde("otraclavemala234", "127.0.0.1", puerto)[0] == 401, "el lanzador acepta otra clave")
            ck(d["servidor"] == "http://127.0.0.1:%s" % os.environ["SERVER_PORT"], "servidor: %s" % d["servidor"])
            ck(any("nohup" in a for a in d["avisos"]), "deberia avisar de que va con nohup (sin systemd)")
            # IA.TXT
            t = ia_equipo.ia_txt(d["servidor"], d["clave"], d["modelo"])
            ck(len(t) == 4096 and t.count(b"=") == 3 and b"clave-lanzador=" + d["clave"].encode() + b"\r\n" in t, "IA.TXT mal formado")
            # en la particion SISTEMA de un pendrive (imagen dispersa de 4,5 GiB)
            img = os.path.join(td, "pendrive.img")
            with open(img, "wb") as f: f.truncate(4608 << 20)
            sd.SISTEMA_EXTRA["IA.TXT"] = t
            try:
                with open(img, "r+b") as f:
                    dv = sd.Disco(f, (4608 << 20) // 512)
                    sd.grabar(dv, b"EFI", b"leeme", b"\n" * (256 * 1024), log=lambda m: None, imagen=True)
                    dv.vacia()
            finally:
                sd.SISTEMA_EXTRA.clear()
            with open(img, "rb") as f:
                dv = sd.Disco(f, (4608 << 20) // 512, solo_lectura=True)
                _, ps = sd.leer_mbr(dv)
                fat = sd.Fat32(dv, ps[0].lba, ps[0].n)
                ck(fat.leer("IA.TXT") == t, "IA.TXT no esta (igual) en SISTEMA")
                ck(fat.leer("INFORME.TXT")[:1] == b"\n", "INFORME.TXT deberia seguir ahi")
        # sin SSH: explica como arreglarlo y no sigue
        log2 = []
        r = ia_equipo.preparar(log=log2.append, ssh=lambda c, t=60: subprocess.CompletedProcess([], 255, "", "Permission denied (publickey)"),
                               scp=scp)
        ck(r is None and any("ssh-copy-id" in l for l in log2), "sin SSH deberia explicar ssh-copy-id: %s" % log2)
        ck(ia_equipo.lanzador_responde("x", "127.0.0.1", libre())[0] == 0, "un puerto sin nadie deberia dar 0")
        # opciones nuevas
        for prog, op in (("ejecutar.py", "--preparar-ia"), ("ejecutar.py", "--sin-ia"), ("construyeimagen.py", "--ia-txt")):
            h = subprocess.run([sys.executable, os.path.join(RAIZ, prog), "--help"], capture_output=True, text=True, timeout=60, cwd=RAIZ,
                               env=dict(os.environ, PYTHONDONTWRITEBYTECODE="1"))
            ck(op in h.stdout, "%s --help no tiene %s" % (prog, op))
    finally:
        subprocess.run(["pkill", "-f", home], capture_output=True)       # el lanzador de la prueba (su ruta lleva este HOME)
        shutil.rmtree(td, ignore_errors=True)
    print("ia_equipo_410: %s" % ("TODO BIEN" if not mal else "%d FALLOS" % len(mal)))
    return 1 if mal else 0

if __name__ == "__main__":
    sys.exit(main())
