#!/usr/bin/env python3
"""SOMA_392_PARCHES_IA: en modo desatendido (--sin-aprobar) la IA solo parchea src/apps, src/ui y src/lang.
Se extraen y ejecutan las funciones reales de ejecutar.py (entre las marcas SOMA_392_PARCHES_IA_INICIO y _FIN)."""
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
texto = (ROOT / "ejecutar.py").read_text(encoding="utf-8")
a = texto.index("# SOMA_392_PARCHES_IA_INICIO")
b = texto.index("# SOMA_392_PARCHES_IA_FIN")
ns = {}
exec(texto[a:b], ns)
ok, fallos = 0, 0


def check(cond, msg):
    global ok, fallos
    ok += 1
    if not cond:
        fallos += 1
        print("  FALLO: " + msg)


si = ["apps/notepad.c", "src/apps/paint.c", "ui/gui_cosmos.c", "lang/vm.c", "apps/sub/dir/x.h", "/apps/x.c"]
no = ["core/thread.c", "arch/x86_64/usermode.c", "fs/fs.c", "net/tcp.c", "drivers/fb.c", "agent/agent.c", "user/websvc.c",
      "apps", "apps/", "apps/../core/mem.c", "ui/./../arch/x86_64/idt.c", "appsx/x.c", "lang2/x.c", "", "kernel.c",
      "src/core/kernel.c", "core/apps/x.c"]
for r in si:
    check(ns["ruta_desatendida"](r), f"deberia poderse sin confirmar: {r!r}")
for r in no:
    check(not ns["ruta_desatendida"](r), f"NO deberia poderse sin confirmar: {r!r}")
check(ns["fuera_de_zona"](["apps/a.c", "core/b.c", "ui/c.c"]) == ["core/b.c"], "fuera_de_zona devuelve solo las de fuera")
check(ns["fuera_de_zona"]([]) == [], "sin rutas, nada fuera")
# que handle_mailbox lo usa en el modo desatendido, antes de pedir confirmacion
h = texto[texto.index("def handle_mailbox"):]
h = h[:h.index("\ndef ")]
check("if not approve:" in h and "fuera_de_zona(" in h, "handle_mailbox aplica la regla sin --aprobar")
check(h.index("fuera_de_zona(") < h.index("apply_changes(changes)"), "la regla va antes de aplicar")
print(f"test_parches_ia_392: {ok} comprobaciones, {fallos} fallos")
sys.exit(1 if fallos else 0)
