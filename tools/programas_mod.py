#!/usr/bin/env python3
"""SOMA_643_PROGRAMAS_MODULO: el modulo de arranque "programas.mod" con lo grande que no tiene por que ir dentro del nucleo
x86_64: los programas de ring 3 comprimidos (ia, vplay, websvc, voz, jsrun, cc, python y, desde el 1630, decosvc, pcsvc, macsvc y emusvc: los .elf.z de tools/progz.py) y el modelo
del traductor de ordenes (LCM, src/agent/lcm_ordenes_pesos.inc). GRUB lo carga junto al nucleo (como fuentes.srcfs, 607).

Formato (little endian):
    "SOMAPRG1" | u32 n | u32 tamano total | n x { nombre[24] (cero al final) | u32 desplazamiento | u32 largo } | datos
Cada dato empieza en una frontera de 4096 bytes. El nucleo lleva compiladas la lista y la huella SHA-256 de cada entrada
(programas_huellas.h, que escribe esta misma herramienta): solo acepta el modulo que se hizo con el, entrada a entrada.

    python3 tools/programas_mod.py <salida.mod> <huellas.h> nombre=archivo [nombre=archivo ...]
    (un archivo .inc se lee como el arreglo de C que escribe tools/lcm_ordenes/exporta_c.py)"""
import hashlib, os, re, struct, sys

MAGIA = b"SOMAPRG1"
NOMBRE = 24


def lee(ruta):
    if ruta.endswith(".inc"):
        txt = open(ruta, encoding="utf-8").read()
        m = re.search(r"\[(\d+)\][^=]*=\s*\{", txt)
        if not m:
            sys.exit("programas_mod: %s no es un arreglo de C" % ruta)
        n = int(m.group(1))
        cuerpo = txt[m.end():txt.rindex("}")]
        datos = bytes(int(x) for x in re.findall(r"\d+", cuerpo))
        if len(datos) != n:
            sys.exit("programas_mod: %s: %d bytes leidos, el arreglo dice %d" % (ruta, len(datos), n))
        return datos
    return open(ruta, "rb").read()


def cabe(nombre, ruta):
    """SOMA_1133_CHINO: el nucleo no lanza un programa que ocupe mas que USER_CODE_AREA (el navegador se paso al crecer y solo se veia al abrirlo, con la
    pagina en blanco). Tiene que quedar ademas algo libre, que es donde se elige al azar el sitio en que se carga."""
    elf, h = ruta[:-2] if ruta.endswith(".elf.z") else "", os.path.join(os.path.dirname(os.path.abspath(__file__)), "../src/arch/x86_64/usermode.h")
    if not elf or not os.path.exists(elf) or not os.path.exists(h):
        return
    tope = int(re.search(r"#define USER_CODE_AREA\s+(0x[0-9A-Fa-f]+)", open(h, encoding="utf-8").read()).group(1), 16)
    d = open(elf, "rb").read(); off, tam, n = struct.unpack_from("<Q", d, 32)[0], *struct.unpack_from("<HH", d, 54)
    s = [struct.unpack_from("<IIQQQQQQ", d, off + i * tam) for i in range(n)]; s = [x for x in s if x[0] == 1]
    ocupa = max(x[3] + x[6] for x in s) - min(x[3] for x in s)
    if ocupa > tope - (128 << 10):
        sys.exit("programas_mod: %s ocupa %.2f MiB y el tope es %.1f (USER_CODE_AREA, menos 128 KiB): el nucleo no lo lanzaria. Lo grande y vacio, con kmalloc" % (nombre, ocupa / 1048576, tope / 1048576))


def construye(entradas):
    n = len(entradas)
    cab = 16 + n * (NOMBRE + 8)
    pos = (cab + 4095) // 4096 * 4096
    tabla, cuerpos = b"", []
    for nombre, datos in entradas:
        if len(nombre.encode()) >= NOMBRE:
            sys.exit("programas_mod: nombre demasiado largo: " + nombre)
        tabla += nombre.encode().ljust(NOMBRE, b"\0") + struct.pack("<II", pos, len(datos))
        cuerpos.append((pos, datos))
        pos = (pos + len(datos) + 4095) // 4096 * 4096
    total = pos
    out = bytearray(total)
    out[0:16] = MAGIA + struct.pack("<II", n, total)
    out[16:16 + len(tabla)] = tabla
    for p, d in cuerpos:
        out[p:p + len(d)] = d
    return bytes(out)


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2
    salida, cabecera = argv[1], argv[2]
    entradas = []
    for a in argv[3:]:
        nombre, ruta = a.split("=", 1)
        cabe(nombre, ruta)
        entradas.append((nombre, lee(ruta)))
    mod = construye(entradas)
    h = ["/* SOMA_643_PROGRAMAS_MODULO: lo escribe tools/programas_mod.py junto a programas.mod; no editar. */",
         "#define PROGMOD_N %d" % len(entradas), "#define PROGMOD_TOTAL %du" % len(mod),
         "static const struct { const char *nombre; uint32_t largo; uint8_t sha256[32]; } PROGMOD_LISTA[PROGMOD_N] = {"]
    for nombre, datos in entradas:
        d = hashlib.sha256(datos).digest()
        h.append('    { "%s", %du, { %s } },' % (nombre, len(datos), ", ".join("0x%02x" % b for b in d)))
    h.append("};")
    texto = "\n".join(h) + "\n"
    # solo se reescriben si cambian: asi el nucleo no se recompila sin motivo
    for ruta, contenido, modo in ((salida, mod, "wb"), (cabecera, texto, "w")):
        viejo = open(ruta, "rb" if modo == "wb" else "r").read() if os.path.exists(ruta) else None
        if viejo != contenido:
            with open(ruta, modo) as f:
                f.write(contenido)
    print("programas.mod: %d entradas, %.1f MiB (%s)" % (len(entradas), len(mod) / 1048576, ", ".join(n for n, _ in entradas)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
