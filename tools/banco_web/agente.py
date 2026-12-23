#!/usr/bin/env python3
"""SOMA_1024_AGENTE: el banco (motor -G) con un modelo de verdad contestando, para ver como maneja una web sin arrancar SOMA.
  python3 tools/banco_web/agente.py https://es.wikipedia.org/ "busca el lince iberico" [--servidor http://127.0.0.1:8087/v1] [--modelo nombre] [--asistido] [--fotos carpeta]
El servidor es cualquiera que hable como OpenAI (/chat/completions): el lanzador de Seppia, llama.cpp... Si pide clave, SOMA_LLM_CLAVE.
Los permisos y las preguntas los contesta la persona en la terminal."""
import argparse, json, os, re, subprocess, sys, urllib.request
from pathlib import Path
R = Path(__file__).resolve().parents[2]


def sistema():
    """las instrucciones, de nav_agente.c: un solo sitio"""
    c = (R / "src/apps/nav_agente.c").read_text(encoding="utf-8"); c = c[c.index("const char NA_SISTEMA[] ="):]; c = c[:c.index('";\n') + 1]
    return "".join(json.loads(s) for s in re.findall(r'"(?:[^"\\]|\\.)*"', c))


def pregunta(a, sis, turno):
    q = {"messages": [{"role": "system", "content": sis}, {"role": "user", "content": turno}], "temperature": 0, "max_tokens": 700}
    if a.modelo: q["model"] = a.modelo
    c = {"Content-Type": "application/json"}
    if os.environ.get("SOMA_LLM_CLAVE"): c["Authorization"] = "Bearer " + os.environ["SOMA_LLM_CLAVE"]
    with urllib.request.urlopen(urllib.request.Request(a.servidor.rstrip("/") + "/chat/completions", json.dumps(q).encode(), c), timeout=600) as r:
        t = json.load(r)["choices"][0]["message"]["content"] or ""
    return re.sub(r"<think>.*?</think>", "", t, flags=re.S).strip()


def main():
    p = argparse.ArgumentParser(); p.add_argument("web"); p.add_argument("encargo"); p.add_argument("--servidor", default="http://127.0.0.1:8087/v1"); p.add_argument("--modelo", default="")
    p.add_argument("--asistido", action="store_true"); p.add_argument("--fotos", default=""); a = p.parse_args(); sis = sistema()
    subprocess.run(["sh", str(R / "tools/banco_web/motor.sh")], check=True)
    e = dict(os.environ, BANCO_AGENTE_MODO="asistido" if a.asistido else "autonomo"); e.pop("BANCO_AGENTE_ES", None)
    if a.fotos: os.makedirs(a.fotos, exist_ok=True); e["BANCO_AGENTE_FOTOS"] = a.fotos
    m = subprocess.Popen([str(R / "build/banco/motor"), a.web, "-q", "-G", a.encargo], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, errors="replace", env=e)
    di = lambda t: (m.stdin.write("\n".join(" ." if l == "." else l for l in t.split("\n")) + "\n.\n"), m.stdin.flush())
    turno = None
    for l in m.stdout:
        if re.match(r"=== TURNO \d+ ===", l): turno = []
        elif re.match(r"=== FIN TURNO \d+ ===", l): t = pregunta(a, sis, "".join(turno)); turno = None; print(t); di(t)
        elif turno is not None: turno.append(l)
        else:
            print(l, end="")
            if l.startswith("=== PERMISO"): di(input("  [s/n] "))
            elif l.startswith("=== PREGUNTA"): di(input("  > "))
    return m.wait()


if __name__ == "__main__": sys.exit(main())
