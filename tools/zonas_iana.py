#!/usr/bin/env python3
"""SOMA_1122: escribe src/apps/web_zonas.h, las zonas horarias que conoce el JavaScript de las paginas: los nombres de la base de IANA y la regla que siguen hoy (la ultima linea de cada
archivo de /usr/share/zoneinfo, en la forma de POSIX). Uso: python3 tools/zonas_iana.py  (en un Linux con tzdata)"""
import re, zoneinfo
from pathlib import Path
Z = Path("/usr/share/zoneinfo"); SAL = Path(__file__).resolve().parents[1] / "src/apps/web_zonas.h"
def hora(s):                                           # "3", "-1", "3:45" -> minutos
    m = re.fullmatch(r"([+-]?)(\d+)(?::(\d+))?", s); v = int(m[2]) * 60 + int(m[3] or 0); return -v if m[1] == "-" else v
def regla(t):
    N = r"(?:<[^>]+>|[A-Za-z]+)"; H = r"[+-]?\d+(?::\d+)?"
    m = re.fullmatch("%s(%s)(?:%s(%s)?,(.*),(.*))?" % (N, H, N, H), t); std = -hora(m[1])
    if not m[3]: return (std, std, 0, 0, 0, 0, 0, 0, 0, 0)
    dst = -hora(m[2]) if m[2] else std + 60; r = [std, dst]
    for x in (m[3], m[4]): a = re.fullmatch(r"M(\d+)\.(\d)\.(\d)(?:/(.*))?", x); r += [int(a[1]), int(a[2]), int(a[3]), hora(a[4]) if a[4] else 120]
    return tuple(r)
R, N = [], []
for z in sorted(zoneinfo.available_timezones(), key=str.lower):
    if not (Z / z).exists() or z in ("localtime", "Factory") or z.startswith(("posix", "right")): continue
    r = regla((Z / z).read_bytes().split(b"\n")[-2].decode())
    if r not in R: R.append(r)
    N.append((z, R.index(r)))
s = "/* SOMA_1122: hecho por tools/zonas_iana.py: no se toca a mano. Las %d zonas de IANA, por orden alfabetico, y la regla que sigue hoy cada una.\n * std y dst: minutos al este de UTC; m, w, d, t: mes, semana (5 = la ultima), dia (0 = domingo) y minuto local del cambio. */\n" % len(N)
s += "struct zreg { int16_t std, dst; uint8_t m1, w1, d1; int16_t t1; uint8_t m2, w2, d2; int16_t t2; };\nstatic const struct zreg ZREG[] = {\n" + "".join("    { %s },\n" % ", ".join(map(str, r)) for r in R) + "};\n"
s += "static const uint8_t ZCUAL[] = {" + ",".join(str(k) for _, k in N) + "};\n#define ZIANA_N %d\nstatic const char ZNOM[] =\n" % len(N) + "".join('    "%s\\0"\n' % z for z, _ in N) + "    ;\n"
SAL.write_text(s); print(SAL.name, len(N), "zonas,", len(R), "reglas,", len(s), "octetos")
