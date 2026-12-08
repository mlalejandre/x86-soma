#!/usr/bin/env python3
"""SOMA_620_EMOJI: genera src/fonts/emoji_datos.inc con los emoji de Noto Emoji (Google, licencia Apache 2.0 / OFL 1.1) a 32x32.
Se ejecuta una vez (necesita red y Pillow); el resultado va en el repositorio. Cada imagen: RGBA comprimido por series
(byte n < 128: n+1 pixeles iguales, los 4 bytes siguientes; n >= 128: n-127 pixeles sueltos). Lo transparente se pone a 0.
    python3 tools/emoji_datos.py [carpeta_cache]"""
import io, os, sys, urllib.request
from PIL import Image
CATS = [
 ('Caras', '1F600 1F603 1F604 1F601 1F606 1F605 1F923 1F602 1F642 1F643 1F609 1F60A 1F607 1F970 1F60D 1F929 1F618 1F617 1F61A 1F619 1F60B 1F61B 1F61C 1F92A 1F61D 1F911 1F917 1F92D 1F92B 1F914 1F910 1F928 1F610 1F611 1F636 1F60F 1F612 1F644 1F62C 1F925 1F60C 1F614 1F62A 1F924 1F634 1F637 1F912 1F915 1F922 1F92E 1F927 1F975 1F976 1F974 1F635 1F92F 1F920 1F973 1F60E 1F913 1F9D0 1F615 1F61F 1F641 1F62E 1F62F 1F632 1F633 1F97A 1F626 1F627 1F628 1F630 1F625 1F622 1F62D 1F631 1F616 1F623 1F61E 1F613 1F629 1F62B 1F971 1F624 1F621 1F620 1F92C 1F608 1F47F 1F480 1F4A9 1F921 1F47B 1F47D 1F916'),
 ('Gestos', '1F44B 1F91A 270B 1F596 1F44C 1F90F 270C 1F91E 1F91F 1F918 1F919 1F448 1F449 1F446 1F447 261D 1F44D 1F44E 270A 1F44A 1F91B 1F91C 1F44F 1F64C 1F450 1F932 1F91D 1F64F 270D 1F485 1F4AA 1F440 1F9E0 1F476 1F466 1F467 1F468 1F469 1F474 1F475'),
 ('Corazones', '2764 1F9E1 1F49B 1F49A 1F499 1F49C 1F5A4 1F90D 1F90E 1F494 1F495 1F49E 1F493 1F497 1F496 1F498 1F49D 1F48B 1F4AF 1F4A2 1F4A5 1F4AB 1F4A6 1F4A8 1F4AC 1F4A4'),
 ('Naturaleza', '1F436 1F431 1F42D 1F439 1F430 1F98A 1F43B 1F43C 1F428 1F42F 1F981 1F42E 1F437 1F438 1F435 1F414 1F427 1F426 1F986 1F985 1F989 1F43A 1F417 1F434 1F984 1F41D 1F98B 1F40C 1F41E 1F422 1F40D 1F419 1F420 1F42C 1F433 1F988 1F332 1F333 1F334 1F335 1F337 1F339 1F33B 1F338 1F340 1F341 1F342 2600 1F319 2B50 1F308 2601 26A1 2744 1F525 1F4A7 1F30A'),
 ('Comida', '1F34E 1F350 1F34A 1F34B 1F34C 1F349 1F347 1F353 1F352 1F351 1F96D 1F34D 1F965 1F95D 1F345 1F951 1F346 1F954 1F955 1F33D 1F336 1F952 1F966 1F344 1F95C 1F35E 1F950 1F956 1F9C0 1F95A 1F373 1F953 1F969 1F357 1F354 1F35F 1F355 1F32D 1F96A 1F32E 1F32F 1F957 1F35D 1F35C 1F363 1F364 1F366 1F370 1F382 1F36B 1F36A 1F369 2615 1F375 1F37A 1F377 1F378 1F379'),
 ('Objetos', '26BD 1F3C0 1F3BE 1F3C6 1F3AE 1F3B5 1F3B6 1F3A4 1F3A7 1F3B8 1F3A8 1F4F7 1F4F1 1F4BB 2328 1F5A5 1F4A1 1F4DA 1F4D6 270F 1F4DD 1F4CE 1F4CC 1F4C5 1F4E7 1F4E6 1F381 1F388 1F389 1F38A 1F511 1F512 1F513 1F527 1F528 23F0 231B 1F4B0 1F4B6 1F48E 1F680 2708 1F697 1F6B2 1F3E0 1F3D6 1F30D'),
 ('Símbolos', '2705 274C 2753 2757 26A0 1F6AB 2B55 1F534 1F7E0 1F7E1 1F7E2 1F535 1F7E3 26AB 26AA 2714 2795 2796 27A1 2B05 2B06 2B07 1F504 1F51D 1F195 1F197 1F4F6 267B 1F6A9 1F3C1'),
]
def rle(px):
    out = bytearray(); i = 0; n = len(px)
    while i < n:
        j = i
        while j + 1 < n and px[j + 1] == px[i] and j - i < 127: j += 1
        if j > i: out.append(j - i); out += bytes(px[i]); i = j + 1; continue
        k = i; lit = []
        while k < n and len(lit) < 128 and not (k + 1 < n and px[k + 1] == px[k]): lit.append(px[k]); k += 1
        out.append(127 + len(lit)); [out.extend(p) for p in lit]; i = k
    return out
def main():
    cache = sys.argv[1] if len(sys.argv) > 1 else '/tmp/emoji_noto'
    os.makedirs(cache, exist_ok=True)
    ent = []; blob = bytearray(); vistos = set()
    for ci, (nom, lista) in enumerate(CATS):
        for h in lista.split():
            cp = int(h, 16)
            if cp in vistos: continue
            f = os.path.join(cache, '%x.png' % cp)
            if not os.path.exists(f):
                try: d = urllib.request.urlopen('https://raw.githubusercontent.com/googlefonts/noto-emoji/main/2D/png/32/emoji_u%04x.png' % cp, timeout=30).read()
                except Exception as e: print('falta', h, e); continue
                open(f, 'wb').write(d)
            im = Image.open(f).convert('RGBA').resize((32, 32), Image.LANCZOS)
            px = [(r, g, b, a) if a else (0, 0, 0, 0) for (r, g, b, a) in im.getdata()]
            ent.append((cp, ci, len(blob))); blob += rle(px); vistos.add(cp)
    orden = list(ent)                                       # en el orden de las categorias (el del selector)
    o = ['/* SOMA_620_EMOJI: generado por tools/emoji_datos.py. Imagenes de Noto Emoji (Google LLC), licencia Apache 2.0',
         ' * (https://github.com/googlefonts/noto-emoji). 32x32 RGBA comprimido por series. */',
         '#define EMOJI_N %d' % len(orden), '#define EMOJI_NCAT %d' % len(CATS),
         'static const char *const EMOJI_CAT[EMOJI_NCAT] = { %s };' % ', '.join('"%s"' % n.encode('utf-8').decode('latin-1').encode('unicode_escape').decode().replace('\\x', '\\x') for n, _ in CATS),
         'static const struct { uint32_t cp; uint8_t cat; uint32_t off; } EMOJI_TAB[EMOJI_N] = {']
    for cp, ci, off in orden: o.append('    { 0x%X, %d, %d },' % (cp, ci, off))
    o.append('};'); o.append('static const uint8_t EMOJI_DATOS[%d] = {' % len(blob))
    for i in range(0, len(blob), 32): o.append('    ' + ','.join(str(b) for b in blob[i:i + 32]) + ',')
    o.append('};')
    dst = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), 'src', 'fonts', 'emoji_datos.inc')
    open(dst, 'w').write('\n'.join(o) + '\n')
    print('emoji: %d, %d bytes comprimidos (%d sin comprimir)' % (len(orden), len(blob), len(orden) * 4096))
if __name__ == '__main__':
    main()
