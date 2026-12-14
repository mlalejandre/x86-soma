#!/usr/bin/env python3
"""SOMA_797_IA_API: baja LFM2.5-350M (GGUF, LiquidAI) a la carpeta modelos/ del proyecto.

    python3 tools/baja_lfm2.py          Q4_K_M (229 MiB, el que usa la imagen)
    python3 tools/baja_lfm2.py --q8     Q8_0 (379 MiB)

Comprueba el tamano y el SHA-256 del archivo oficial (se puede cortar y reintentar). Luego:

  - `python3 construyeimagen.py` lo mete en la particion MODELOS del pendrive (construyeimagen.py copia los .gguf de modelos/)
  - o se copia el .gguf a la carpeta MODELOS a mano
  - en SOMA: Ajustes > IA > En SOMA > lfm2   (la primera vez lo instala solo en /modelos desde el pendrive)

El modelo no va en git: pesa demasiado. Licencia LFM Open (lfm1.0), se guarda junto al .gguf.
"""
from __future__ import annotations

import argparse
import hashlib
import os
import sys
import time
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = "https://huggingface.co/LiquidAI/LFM2.5-350M-GGUF/resolve/main/"
MODELOS = {
    "q4": ("LFM2.5-350M-Q4_K_M.gguf", 229312224, "7e6f72643caafc9a68256686638c4d7916f2cec76d1df478d4c3ddcd95a6aed4"),
    "q8": ("LFM2.5-350M-Q8_0.gguf", 379217632, "be036a757295e550098b85e13f6af2735d0fa73b41e1156a40c7d8e8e32a5766"),
}
LICENCIA = ("LICENSE", "LFM2.5-350M-LICENSE.txt")


def _sha256(p: Path) -> str:
    h = hashlib.sha256()
    with open(p, "rb") as f:
        for b in iter(lambda: f.read(1 << 20), b""):
            h.update(b)
    return h.hexdigest()


def _baja(nombre: str, destino: Path, tam: int | None, sha: str | None) -> int:
    """Descarga `nombre` de BASE a `destino` (reanudando si hay un .part). Comprueba tamano y SHA-256 si se dan."""
    if destino.exists() and tam is not None and destino.stat().st_size == tam and (sha is None or _sha256(destino) == sha):
        print(f"  ya esta: {destino.name} ({tam >> 20} MiB, SHA-256 correcto)")
        return 0
    url = BASE + nombre
    tmp = destino.with_name(destino.name + ".part")
    hechos = tmp.stat().st_size if tmp.exists() else 0
    req = urllib.request.Request(url, headers={"User-Agent": "SOMA-baja-lfm2/1.0"})
    if hechos:
        req.add_header("Range", f"bytes={hechos}-")
    try:
        r = urllib.request.urlopen(req, timeout=60)
    except Exception as e:
        print(f"  no se pudo abrir {url}: {e}", file=sys.stderr)
        return 1
    if hechos and getattr(r, "status", 200) != 206:
        hechos = 0                                   # el servidor no reanuda: se empieza de cero
    total = int(r.headers.get("Content-Length") or 0) + hechos
    if tam is not None and total and total != tam:
        print(f"  AVISO: el servidor dice {total} bytes, se esperaban {tam}", file=sys.stderr)
    t0 = time.time(); ult = -1
    with open(tmp, "ab" if hechos else "wb") as f:
        while True:
            b = r.read(1 << 20)
            if not b:
                break
            f.write(b); hechos += len(b)
            if tam:
                pc = hechos * 100 // tam
                if pc != ult:
                    ult = pc
                    print(f"\r  {destino.name}: {pc:3d} %  ({hechos >> 20} / {tam >> 20} MiB)", end="", flush=True)
    r.close()
    if tam is not None and hechos != tam:
        print(f"\n  ERROR: bajaron {hechos} bytes y se esperaban {tam}; se deja {tmp.name} para reintentar", file=sys.stderr)
        return 1
    os.replace(tmp, destino)
    if sha is not None and _sha256(destino) != sha:
        print(f"  ERROR: el SHA-256 de {destino.name} no coincide (descarga danada); se borra", file=sys.stderr)
        destino.unlink()
        return 1
    print(f"\r  {destino.name}: listo ({hechos >> 20} MiB en {time.time() - t0:.0f} s, SHA-256 correcto)          ")
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Baja el modelo local LFM2.5-350M a modelos/")
    ap.add_argument("--q8", action="store_true", help="la cuantizacion Q8_0 (379 MiB) en vez de Q4_K_M (229 MiB)")
    ap.add_argument("--solo-licencia", action="store_true", help="solo la licencia")
    a = ap.parse_args()
    d = ROOT / "modelos"
    d.mkdir(exist_ok=True)
    if not a.solo_licencia:
        nombre, tam, sha = MODELOS["q8" if a.q8 else "q4"]
        if _baja(nombre, d / nombre, tam, sha) != 0:
            return 1
    if _baja(LICENCIA[0], d / LICENCIA[1], None, None) != 0:
        print("  (aviso: no se pudo bajar la licencia; esta en " + BASE + "LICENSE)", file=sys.stderr)
    print("Hecho. Siguiente paso: python3 construyeimagen.py (lo copia a MODELOS del pendrive).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
