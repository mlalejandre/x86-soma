#!/usr/bin/env python3
"""SOMA_952_TILDES: lo que se dibuja en las ventanas lleva sus tildes y sus enes. Mira los textos que van directos a las funciones de dibujo
y a los avisos en src/apps y src/ui; no los nombres de ordenes, las claves de los archivos ni lo del terminal. Si falla: escribe la palabra
bien ("p\\303\\241gina"). Solo palabras que siempre llevan tilde (nada de «esta», «solo», «como»...)."""
import re, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent
P = """accion acciones? aplicacion almacen aqui algun animacion anadir anadido anade atras automatico automatica bateria boton busqueda
camara camaras cancion categoria categorias codigo conexion configuracion contrasena contrasenas descripcion despues detras diseno direccion duracion
espanol fisico funcion grabacion grafico graficos indice informacion linea lineas logico maximo microfono minimo musica nucleo ningun numero numeros
operacion opcion ordenes pagina paginas particion pequeno pequena pestana posicion proximo raton rapido rapida region reproduccion resolucion
seleccion segun sesion subtitulos tambien tamano tamanos telefono titulo titulos todavia transicion ultimo ultima unico unica vacio vacia valido
valida version video videos""".split()
P = [p for p in P if p != "acciones?"]
rx = re.compile(r"(?<![\w/.\\<|@-])(" + "|".join(P) + r")(?![\w/=>|-])(?!\.[a-z])", re.I)
dib = re.compile(r'\b(?:si_text(?:_c|_fit|_r)?|tx|txc|txfit|ftx|dice|clip_toast(?:_ms)?|fm_say|status|boton|hz_ay_boton|si_button|chip_b)\s*\(')
lit = re.compile(r'"((?:[^"\\\n]|\\.)*)"')
def textos(l, i):                     # los literales dentro de los parentesis de la llamada que empieza en i
    n, k, com = 1, i, 0
    while k < len(l) and n:
        c = l[k]
        if c == '"':
            m = lit.match(l, k)
            if not m: return
            yield m.group(1); k = m.end(); continue
        n += (c == "(") - (c == ")"); k += 1
fallos = n = 0
for f in sorted([*(R / "src/apps").glob("*.c"), *(R / "src/ui").glob("*.c"), *(R / "src/apps").glob("*.inc")]):
    for num, l in enumerate(f.read_text(encoding="utf-8", errors="replace").split("\n"), 1):
        for m in dib.finditer(l):
            if l.rfind("/*", 0, m.start()) > l.rfind("*/", 0, m.start()): continue
            for t in textos(l, m.end()):
                n += 1
                w = rx.search(t)
                if not w or "<" in t or t.startswith("Imagenes, Video, Audio"): continue     # una orden, o los nombres de las carpetas de Organizar
                if t != t.lower() or " " in t.strip():
                    fallos += 1
                    if fallos <= 40: print(f"  FALLO: {f.relative_to(R)}:{num}: «{w.group(1)}» en \"{t[:70]}\"")
print(f"test_tildes_952.py: {n} textos dibujados, {fallos} sin su tilde")
sys.exit(1 if fallos or n < 1000 else 0)
