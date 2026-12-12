#!/usr/bin/env python3
"""SOMA_736_AMSTRAD_CPC: lo que usan las pruebas del Amstrad CPC (sin la ROM de Amstrad):
  - prueba_736.sna: una instantanea v1 de 64 KB con el programa de tests/asm/cpc_736.s en 0x4000 (modo 1, rayas, interrupcion,
    tono del AY y teclado);
  - sistema_736.rom: una "ROM del sistema" de 32 KB vacia (la instantanea no la usa: quita las ROM);
  - datos_736.dsk: un .dsk normal de 40 pistas (formato DATA, sectores C1-C9) con JUEGO.BAS en el directorio;
  - sistema_736.dsk: uno extendido de 3 pistas (formato SYSTEM, 41-49), sin archivos (arranca con |CPM) y con un sector raro
    (F0: de 1024 bytes guardados 512, con error de datos).
Fuente del programa: tests/asm/cpc_736.s (sdasz80, sdldz80 y makebin; aqui sus bytes de 0x4000)."""
import os, sys
PROG = bytes.fromhex(
    "f331f0bf018d7fed4921e6401e007bed797eed79231c7bfe0420f33e10ed793e54ed7921ea401e0006bced5906bd7eed79231c7bfe0e20f02100c07d"
    "e6300f0f0f0f110042835f1a77237cb720ed3ec332380021c640223900af32028016001e8ecd7f4016011e00cd7f4016071e3ecd7f4016081e0fcd7f"
    "40ed56fb7618fd06f4ed5106f63ec0ed79afed7906f4ed5906f63e80ed79afed79c95f010ef4ed4906f63ec0ed79afed790192f7ed4906f67bf640ed"
    "7906f4ed78570182f7ed4906f6afed797ac9f5c5d53a02803c3202803e09cd9a403200803e05cd9a40320180d1c1f1fbed4d444a4c4b3f282e8e2600"
    "191e000700003000ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff"
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff00f00fff")

def sna():
    h = bytearray(256)
    h[0:8] = b"MV - SNA"; h[0x10] = 1
    h[0x21:0x23] = (0xBFF0).to_bytes(2, "little"); h[0x23:0x25] = (0x4000).to_bytes(2, "little"); h[0x25] = 1
    h[0x2F:0x40] = bytes([0x14] * 17); h[0x40] = 0x8D
    crtc = [63, 40, 46, 0x8E, 38, 0, 25, 30, 0, 7, 0, 0, 0x30, 0, 0, 0, 0, 0]
    h[0x43:0x55] = bytes(crtc); h[0x59] = 0x82; h[0x6B] = 64
    ram = bytearray(65536); ram[0x4000:0x4000 + len(PROG)] = PROG
    return bytes(h) + bytes(ram)

def dato(p, s, i): return (p * 16 + s + i) & 255

def dsk_normal():
    pistas, ns = 40, 9
    tam = 0x100 + ns * 512
    h = bytearray(256); h[0:34] = b"MV - CPCEMU Disk-File\r\nDisk-Info\r\n"; h[0x30] = pistas; h[0x31] = 1; h[0x32:0x34] = tam.to_bytes(2, "little")
    out = bytearray(h)
    for p in range(pistas):
        t = bytearray(0x100); t[0:12] = b"Track-Info\r\n"; t[0x10] = p; t[0x14] = 2; t[0x15] = ns; t[0x16] = 0x4E; t[0x17] = 0xE5
        datos = bytearray()
        for k in range(ns):
            r = 0xC1 + k
            t[0x18 + k * 8: 0x18 + k * 8 + 4] = bytes([p, 0, r, 2])
            sec = bytearray(dato(p, r, i) for i in range(512))
            if p == 0 and r == 0xC1:                                   # el directorio
                sec = bytearray([0xE5] * 512)
                e = bytearray(32); e[0] = 0; e[1:12] = b"JUEGO   BAS"; sec[0:32] = e
                e2 = bytearray(32); e2[0] = 0xE5; e2[1:12] = b"BORRADO BIN"; sec[32:64] = e2
                e3 = bytearray(32); e3[0] = 0; e3[1:12] = b"DATOS   BIN"; sec[64:96] = e3
            datos += sec
        out += t + datos
    return bytes(out)

def dsk_extendido():
    pistas = 3
    h = bytearray(256); h[0:34] = b"EXTENDED CPC DSK File\r\nDisk-Info\r\n"; h[0x30] = pistas; h[0x31] = 1
    bloques = []
    for p in range(pistas):
        ns = 10 if p == 1 else 9
        t = bytearray(0x100); t[0:12] = b"Track-Info\r\n"; t[0x10] = p; t[0x14] = 2; t[0x15] = ns
        datos = bytearray()
        for k in range(ns):
            if p == 1 and k == 9:                                      # el raro: N = 3 (1024) con 512 guardados y error de datos
                t[0x18 + k * 8: 0x18 + k * 8 + 8] = bytes([p, 0, 0xF0, 3, 0x20, 0x20]) + (512).to_bytes(2, "little")
                datos += bytes([0x5A] * 512); continue
            r = 0x41 + k
            t[0x18 + k * 8: 0x18 + k * 8 + 8] = bytes([p, 0, r, 2, 0, 0]) + (512).to_bytes(2, "little")
            datos += bytes([0xE5] * 512) if p == 2 else bytes(dato(p, r, i) for i in range(512))
        b = t + datos
        b += bytes((-len(b)) % 256)
        h[0x34 + p] = len(b) // 256
        bloques.append(b)
    return bytes(h) + b"".join(bloques)

if __name__ == "__main__":
    d = sys.argv[1] if len(sys.argv) > 1 else "."
    os.makedirs(d, exist_ok=True)
    open(os.path.join(d, "prueba_736.sna"), "wb").write(sna())
    open(os.path.join(d, "sistema_736.rom"), "wb").write(bytes(32768))
    open(os.path.join(d, "datos_736.dsk"), "wb").write(dsk_normal())
    open(os.path.join(d, "sistema_736.dsk"), "wb").write(dsk_extendido())
