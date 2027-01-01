#!/usr/bin/env python3
"""SOMA_1634_QR_PANICO: lo que dibuja src/core/qr.c lo lee un lector de QR de verdad (ZBar, si esta instalado): textos de todos los
tamanos, de la version 1 a la 20.   python3 tests/test_qr_1634.py build/tests/test_qr_1634"""
import random, subprocess, sys
try:
    from pyzbar import pyzbar
    from PIL import Image
except ImportError:                                          # pyzbar tambien falla asi si falta la biblioteca libzbar
    print("test_qr_1634: sin lector de QR: SE OMITE la lectura (apt install libzbar0; pip install pyzbar pillow)"); sys.exit(0)
random.seed(1634); mal = n = 0
for t in [1, 17, 18, 32, 53, 78, 106, 134, 154, 192, 230, 231, 271, 321, 367, 425, 458, 520, 586, 644, 718, 792, 858] + [random.randint(1, 858) for _ in range(25)]:
    s = "".join(random.choice("abcdefghijklmnopqrstuvwxyzABCDEF0123456789 :/?=&%+-._") for _ in range(t))
    p = subprocess.run([sys.argv[1], "--pbm"], input=s.encode(), capture_output=True).stdout.split()
    l = int(p[1]); im = Image.frombytes("L", (l, l), bytes(0 if x == b"1" else 255 for x in p[3:])).resize((l * 4, l * 4), Image.NEAREST)
    r = pyzbar.decode(im); r = r[0].data.decode() if r else ""; n += 1
    if r != s:
        mal += 1; print("FALLO: %d octetos (lado %d): se lee %r" % (t, l - 8, r[:40]))
print("[qr_1634] %d codigos leidos, %d fallos" % (n, mal)); sys.exit(1 if mal else 0)
