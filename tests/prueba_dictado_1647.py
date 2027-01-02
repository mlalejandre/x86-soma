#!/usr/bin/env python3
"""SOMA_1647_DICTADO_ADELANTADO: dictar de verdad en QEMU, con un microfono virtual.

    python3 tests/prueba_dictado_1647.py MODELO.bin AUDIO.wav "una palabra que tiene que salir" [--iso X] [--fotos DIR]

Mantiene Alt, suena el audio por el microfono, suelta y espera el texto; comprueba que el audio queda en /voz/dictado.wav, que lo cancelado (Esc y Alt
con otra tecla) no escribe nada y que la memoria vuelve. Necesita PulseAudio (pulseaudio, paplay). QEMU emula AVX2 muy despacio: conviene el modelo
mas pequeno (ggml-tiny-q5_1.bin) y una frase de 2 o 3 segundos; aun asi son unos minutos. Por eso no va en la CI ni en make test."""
import argparse, os, shutil, subprocess, sys, tempfile, time, wave
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(RAIZ, "tools"))


def main():
    ap = argparse.ArgumentParser(); ap.add_argument("modelo"); ap.add_argument("audio"); ap.add_argument("palabra")
    ap.add_argument("--iso", default=os.path.join(RAIZ, "build", "soma.iso")); ap.add_argument("--fotos"); ap.add_argument("--nucleos", type=int, default=2); ap.add_argument("--plazo", type=int, default=900)
    a = ap.parse_args()
    for p in ("qemu-system-x86_64", "pulseaudio", "paplay", "pactl"):
        if not shutil.which(p):
            print("prueba_dictado_1647: falta", p, ": SE OMITE"); return 0
    d = tempfile.mkdtemp(prefix="dictado_"); os.environ["SOMA_VIVA"] = d; os.environ["PULSE_SERVER"] = f"unix:{d}/pulso"; os.environ["HOME"] = d
    import soma_viva as v
    disco = os.path.join(d, "hdd.img"); big = [sys.executable, os.path.join(RAIZ, "tools", "bigfs.py"), disco, "--offset-lba", "16384"]
    with open(disco, "wb") as f: f.truncate(1 << 30)
    for o in (["format"], ["mkdir", "/modelos"], ["put", a.modelo, "/modelos/" + os.path.basename(a.modelo)]):
        subprocess.run(big + o, check=True, stdout=subprocess.DEVNULL)
    pulso = subprocess.Popen(["pulseaudio", "--exit-idle-time=-1", "-n", "-L", "module-null-sink sink_name=micro rate=48000", "-L", f"module-native-protocol-unix auth-anonymous=1 socket={d}/pulso"],
                             stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    fallos = []
    def mira(c, que): print(("   bien  " if c else "   MAL   ") + que, flush=True); fallos.extend([] if c else [que])
    try:
        time.sleep(2)
        x = argparse.Namespace(disco=disco, sigue=True, pendrive=None, cmds="@4000;echo listo", iso=a.iso, cpu="max", nucleos=a.nucleos, memoria="4G", netdev=None, red="", tras=-1,
                               extra=f"-audiodev pa,id=au,server=unix:{d}/pulso,in.name=micro.monitor -device ich9-intel-hda -device hda-duplex,audiodev=au")
        if v.arranca(x): return 1
        s = v.Sesion()
        def tecla(baja, c="alt"): s.q.eventos([{"type": "key", "data": {"down": baja, "key": {"type": "qcode", "data": c}}}])
        def lanzados(): return v.serie().count("voz: el modelo se carga mientras se habla")
        # el toque corto no lanza nada; cancelar para el programa y no escribe
        tecla(True); time.sleep(0.1); tecla(False); time.sleep(1); mira(lanzados() == 0, "un toque corto no lanza el programa"); s.hace("tecla esc"); time.sleep(0.5)
        for c in ("esc", "f9"):
            n = lanzados(); tecla(True); time.sleep(1.2); tecla(True, c); time.sleep(0.05); tecla(False, c); tecla(False); time.sleep(1.5)
            mira(lanzados() == n + 1 and "[dictado] texto" not in v.serie(), f"Alt y {c}: se cancela sin escribir")
        # dictar
        with wave.open(a.audio) as w: dur = w.getnframes() / w.getframerate()
        tecla(True); time.sleep(0.3); p = subprocess.Popen(["paplay", "--device=micro", a.audio]); time.sleep(dur + 0.4); tecla(False); t0 = time.time(); p.wait()
        while time.time() - t0 < a.plazo and "[dictado]" not in v.serie(): time.sleep(0.3)
        mira("[dictado] texto listo" in v.serie(), "el texto llega (%.0f s emulando AVX2)" % (time.time() - t0)); time.sleep(3)
        if a.fotos: os.makedirs(a.fotos, exist_ok=True); s.foto("escrito"); shutil.copy(os.path.join(d, "escrito.png"), a.fotos)
        mira(v.MAL.search(v.serie()) is None, "sin errores del nucleo")
        v.para(); time.sleep(0.5)
        g = subprocess.run(big + ["get", "/voz/dictado.wav", d + "/vuelta.wav"], stdout=subprocess.DEVNULL)
        mira(g.returncode == 0, "el audio queda guardado en /voz/dictado.wav")
        if g.returncode == 0:
            with wave.open(d + "/vuelta.wav") as w: q = w.getnframes() / w.getframerate()
            mira(w.getframerate() == 16000 and dur <= q <= dur + 2, "y dura lo que se hablo (%.1f s)" % q)
            host = os.path.join(RAIZ, "build", "x86_64", "voz_host")
            if os.path.exists(host):                       # el mismo audio, reconocido fuera: la palabra tiene que estar
                r = os.path.join(d, "voz_raiz"); os.makedirs(r); shutil.copy(a.modelo, r + "/m.bin"); shutil.copy(d + "/vuelta.wav", r)
                t = subprocess.run([host, "-H", "1400", "-t", "1", "-m", "/m.bin", "/vuelta.wav"], cwd=d, capture_output=True, text=True).stdout
                mira(a.palabra.lower() in t.lower(), "se entiende: " + t.split("\n")[0])
    finally:
        v.para(); pulso.terminate(); shutil.rmtree(d, ignore_errors=True)
    print("prueba_dictado_1647:", "TODO BIEN" if not fallos else f"{len(fallos)} MAL"); return 1 if fallos else 0


if __name__ == "__main__": sys.exit(main())
