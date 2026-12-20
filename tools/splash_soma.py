#!/usr/bin/env python3
# SOMA_923_SPLASH: la pantalla de arranque de SOMA (el orbe del escritorio y SOMA debajo), de un solo dibujo para los dos que la
# ensenan: GRUB (grub/soma_splash.tga, 1920x1080 en TGA por tramos, que GRUB estira a la pantalla; con PNG, GRUB tardaba en
# descomprimirlo: 8 s mas de arranque en QEMU) y el nucleo (src/arch/x86_64/splash_logo.spl:
# el recuadro del logo con 256 colores y por tramos, que el nucleo pinta en el mismo sitio y a la misma escala, asi no salta).
# Solo hace falta para cambiar el dibujo (los dos archivos van en el repositorio). Necesita cairocffi, Pillow y la letra Inter.
#   python3 tools/splash_soma.py
import math, struct, sys, os
import cairocffi as cairo
from PIL import Image

W, H = 1920, 1080
FONDO = (0x07, 0x0B, 0x16)
CAJA = (660, 150, 1260, 760)          # el recuadro del logo (con el halo); fuera, solo el fondo


def dibuja():
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, W, H)
    c = cairo.Context(s)
    c.set_source_rgb(*(v / 255 for v in FONDO)); c.paint()
    cx, cy, r = W / 2, H / 2 - 60, 86
    ea, eb, incl = r * 2.0, r * 2.0 / 3, math.radians(-18)            # como el orbe de la barra (gui_orbe_min.c)
    cian = (0x52 / 255, 0xD6 / 255, 0xDE / 255); aro = (0xE3 / 255, 0xEA / 255, 0xF3 / 255)
    g = cairo.RadialGradient(cx, cy, r * 0.8, cx, cy, r * 3.2)
    g.add_color_stop_rgba(0, *cian, 0.10); g.add_color_stop_rgba(1, *cian, 0)
    c.set_source(g); c.arc(cx, cy, r * 3.2, 0, 2 * math.pi); c.fill()

    def orbita(desde, hasta, alfa, ancho):
        c.save(); c.translate(cx, cy); c.rotate(incl); c.scale(ea, eb); c.arc(0, 0, 1, desde, hasta); c.restore()
        c.set_source_rgba(*cian, alfa); c.set_line_width(ancho); c.set_line_cap(cairo.LINE_CAP_ROUND); c.stroke()
    orbita(math.pi, 2 * math.pi, 0.45, 5)                              # la mitad de detras
    c.arc(cx, cy, r, 0, 2 * math.pi); c.set_source_rgb(0, 0, 0); c.fill_preserve()
    c.set_source_rgba(*aro, 0.88); c.set_line_width(4); c.stroke()
    orbita(0, math.pi, 1.0, 6)                                         # la de delante
    c.select_font_face("Inter", cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD); c.set_font_size(64)
    t, esp = "SOMA", 18
    ws = [c.text_extents(ch)[4] for ch in t]
    x = cx - (sum(ws) + esp * (len(t) - 1)) / 2; y = cy + r + 150
    c.set_source_rgb(0.95, 0.97, 1.0)
    for ch, w in zip(t, ws):
        c.move_to(x, y); c.show_text(ch); x += w + esp
    s.flush()
    return Image.frombuffer("RGBA", (W, H), bytes(s.get_data()), "raw", "BGRA", 0, 1).convert("RGB")


def logo_bin(im):
    cr = im.crop(CAJA)
    q = cr.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    pal = (q.getpalette() + [0] * 768)[:768]
    w, h = q.size; d = q.tobytes()
    rle = bytearray()
    for y in range(h):                                                 # cada fila por su cuenta: (cuantos, color)
        fila = d[y * w:(y + 1) * w]; x = 0
        while x < w:
            v = fila[x]; n = 1
            while x + n < w and fila[x + n] == v and n < 255: n += 1
            rle += bytes((n, v)); x += n
    cab = b"SPL1" + struct.pack("<HHHHHH", w, h, CAJA[0], CAJA[1], W, H) + bytes(FONDO) + b"\0" + bytes(pal)
    return cab + bytes(rle)


def main():
    raiz = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    im = dibuja()
    im.save(os.path.join(raiz, "grub", "soma_splash.tga"), compression="tga_rle")
    with open(os.path.join(raiz, "src", "arch", "x86_64", "splash_logo.spl"), "wb") as f:
        f.write(logo_bin(im))
    print("grub/soma_splash.tga y src/arch/x86_64/splash_logo.spl")


if __name__ == "__main__":
    sys.exit(main())
