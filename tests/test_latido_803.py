#!/usr/bin/env python3
# SOMA_803_LATIDO_TRANSPARENTE: con las ventanas translucidas, el latido del escritorio tambien se ahorra la recomposicion cuando no
# cambio nada (antes la transparencia lo apagaba: cada latido recomponia todas las ventanas). Pero si la ventana de arriba se pinta
# sola estando translucida, el latido siguiente es completo, como antes (su mezcla en el bufer no queda igual que recomponiendo).
# Prueba de fuente; la de verdad es make banco-escritorio BANCO_ARGS="--compara --antes 'escritorio opacidad 85'" (sin el Monitor,
# que cambia solo y se ve a traves): la pantalla, identica a la de un latido completo.
import os
import sys

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ok = fallos = 0


def ck(cond, msg):
    global ok, fallos
    if cond:
        ok += 1
    else:
        fallos += 1
        print("FALLO:", msg)


def lee(r):
    with open(os.path.join(RAIZ, r), encoding="utf-8", errors="replace") as f:
        return f.read()


def funcion(src, cab):
    i = src.find(cab)
    if i < 0:
        return ""
    j = src.find("\n}\n", i)
    return src[i:j + 3]


lat = lee("src/ui/gui_latido.c")
firma = funcion(lat, "static int hz_lq_firma_(uint64_t *k, uint64_t now, int sust, uint32_t sust_wid, uint32_t sust_ver)\n{")
ck(firma != "", "esta la firma del latido")
ck("settings_opacity()" not in firma, "la transparencia ya no impide la firma")
ck("her_bc_gen()" in firma, "la opacidad cuenta en la firma (her_bc_gen)")
gen = lee("src/ui/gui_fotograma.c")
ck("settings_opacity() << 20" in gen and "settings_active_opaque() << 28" in gen, "her_bc_gen lleva la opacidad y la activa opaca")
arr = funcion(lat, "static void hz_lq_arriba_pintada(uint64_t now)\n{")
ck("settings_opacity() < 100 && !settings_active_opaque()" in arr and "hz_lq_fallo[6]++" in arr,
   "translucida, la ventana que se pinta sola no pone la firma al dia")
sh = lee("src/agent/shell_apps.c")
ck("settings_pon_opacidad(v)" in sh and '"transparencia" }' in sh, "escritorio opacidad N, y el motivo en escritorio latido")
st = lee("src/apps/settings.c")
ck("void settings_pon_opacidad(int v)" in st and "st_ver++" in funcion(st, "void settings_pon_opacidad(int v)"), "la opacidad, de 40 a 100, y Ajustes se repinta")
banco = lee("tools/escritorio_banco.py")
ck("--quieto" in banco and "--ventanas" in banco and "--fotos" in banco, "el banco del escritorio: en reposo, otras ventanas y las capturas")
print("test_latido_803: %d comprobaciones, %d fallos" % (ok + fallos, fallos))
sys.exit(1 if fallos else 0)
