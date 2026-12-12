#!/usr/bin/env python3
"""SOMA_716_MEGACD: el disco de prueba del Mega-CD.
    python3 tests/mcd_disco_716.py carpeta   -> prueba_716.cue y .bin (datos MODE1/2352 y una pista de audio), prueba_716.iso y
                                                prueba_716.scd (el contenedor que le llega al emulador: disco.h)
El sector 0 lleva la cabecera "SEGADISCSYSTEM" y el IP (tests/asm/mcd_716_ip.s, sin codigo de seguridad); el SP
(tests/asm/mcd_716_sp.s) va en $1000; los sectores 20 y 21 tienen datos para el CDC. Los programas los rehace
tests/asm/mcd_716_hace.py."""
import os, sys
IP = (
    "46fc270023fc00ff00a600fffd0841f900c0000430bc800430bc817430bc870020bcc000000033fc000e00c0000008f9000100a120030839000100a1"
    "200367f633fc12340003000033fc000100a1201046fc2000303900a120200c40c0de66f40839000000a1200367f623f90021000000ff810023f90021"
    "000400ff810423fcc000000000c0000433fc00e000c0000043f900a1202045f900ff8000720734d951c9fffc60ea52b900ff802008f9000000a12000"
    "4e73"
)
SP = (
    "4d41494e2d535542435055000100000000000000000002da0000002000000000000a002800180016000042b90007f00042b90007f0044e7552b90007"
    "f0004e7552b90007f0044e730c79000100ff801066f633f90001000000ff8022303c00894eb85f2213fc000300ff800441fa020c303c00204eb85f22"
    "4eb85f10303c008a4eb85f2265f2303c008b4eb85f2223c00004080041f90004000043f900040804303c008c4eb85f22303c008d4eb85f2233f90004"
    "000000ff802413fc000700ff800433fc200000ff800a41fa01b6303c00204eb85f224eb85f10303c008a4eb85f2265f2303c008b4eb85f2208390007"
    "00ff800467f6303c008d4eb85f2241fa018a303c00114eb85f2213fc008000ff000f41f900ff2001323c07ff10bc00c0548810bc0040548851c9fff2"
    "13fc00c000ff000f13fc00ff00ff000113fc00ff00ff000313fc000000ff000513fc000800ff000713fc000000ff000913fc000000ff000b13fc0000"
    "00ff000d13fc00fe00ff0011303c00004eb85f1641fa010e43fa0118303c00044eb85f1641fa00fe43f900041000303c00034eb85f1633f900041000"
    "00ff802621fc000060405f8413fc000a00ff803113fc000c00ff803346fc200041f900080080323c001f20fc1111111151c9fff841f900081000323c"
    "00ff30fc000151c9fffa41f90008300020fc0000000020bc0800000033fc000000ff805833fc040000ff805a33fc000000ff805c33fc080000ff805e"
    "33fc000000ff806033fc000800ff806233fc000100ff806433fc0c0000ff80660839000700ff805866f633f90008200000ff802808f9000000ff8003"
    "33fcc0de00ff80204eb85f1033f90007f00200ff802e33f90007f00600ff802c60e6000000140000000100000015000000010002534f4d4154455354"
    "5f5f5f000001beef55555555555555555555555555555555555555555555555555555555555555555555555555555555555555555555555555555555"
    "55555555555555555555"
)

def disco():
    img = bytearray(32 * 2048)
    def txt(o, s, n): img[o:o + n] = s.encode().ljust(n)
    txt(0, 'SEGADISCSYSTEM', 16); txt(0x10, 'SOMA_PRUEBA', 11); img[0x1C:0x20] = bytes([1, 0, 0, 1])
    txt(0x20, 'SOMA_SISTEM', 11)
    sp = bytes.fromhex(''.join(SP))
    img[0x30:0x40] = (0x800).to_bytes(4, 'big') + (0).to_bytes(4, 'big') + bytes(8)        # IP: solo lo del sector 0
    img[0x40:0x50] = (0x1000).to_bytes(4, 'big') + len(sp).to_bytes(4, 'big') + bytes(8)
    txt(0x100, 'SEGA MEGA DRIVE', 16); txt(0x110, '(C)SOMA 2026.DIC', 16)
    txt(0x120, 'SOMA PRUEBA MEGA-CD 716', 48); txt(0x150, 'SOMA PRUEBA MEGA-CD 716', 48)
    txt(0x180, 'GM 00000716-00', 14); txt(0x190, 'J', 16); txt(0x1F0, 'JUE', 16)
    ip = bytes.fromhex(''.join(IP))
    img[0x200:0x200 + len(ip)] = ip
    img[0x1000:0x1000 + len(sp)] = sp
    img[20 * 2048:21 * 2048] = bytes([0xA5, 0x5A]) + bytes(i & 0xFF for i in range(2046))
    img[21 * 2048:22 * 2048] = bytes([0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0]) + bytes(2040)
    return bytes(img)

def bcd(v): return ((v // 10) << 4) | (v % 10)
def crudo(datos):
    out = []
    for i in range(0, len(datos), 2048):
        f = i // 2048 + 150
        out.append(b'\x00' + b'\xff' * 10 + b'\x00' + bytes([bcd(f // 4500), bcd(f // 75 % 60), bcd(f % 75), 1]) + datos[i:i + 2048] + bytes(288))
    return b''.join(out)
def audio(sectores):
    m = bytearray()
    for i in range(sectores * 588):
        v = 6000 if (i // 50) % 2 else -6000
        m += v.to_bytes(2, 'little', signed=True) * 2
    return bytes(m)

if __name__ == '__main__':
    d = sys.argv[1]; os.makedirs(d, exist_ok=True)
    img = disco()
    open(os.path.join(d, 'prueba_716.iso'), 'wb').write(img)
    n = len(img) // 2048
    open(os.path.join(d, 'prueba_716.bin'), 'wb').write(crudo(img) + bytes(150 * 2352) + audio(300))
    def t(f): return '%02d:%02d:%02d' % (f // 4500, f // 75 % 60, f % 75)
    open(os.path.join(d, 'prueba_716.cue'), 'w').write('FILE "prueba_716.bin" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n'
        '  TRACK 02 AUDIO\r\n    INDEX 00 %s\r\n    INDEX 01 %s\r\n' % (t(n), t(n + 150)))
    cab = bytearray(4096); cab[0:8] = b'SOMACD01'; cab[8:12] = (1).to_bytes(4, 'little'); cab[12:16] = n.to_bytes(4, 'little')
    cab[64:80] = bytes([1, 0, 0x00, 0x08]) + (0).to_bytes(4, 'little') + (4096).to_bytes(4, 'little') + n.to_bytes(4, 'little')
    cab[2048:2560] = img[:512]
    open(os.path.join(d, 'prueba_716.scd'), 'wb').write(bytes(cab) + img)
