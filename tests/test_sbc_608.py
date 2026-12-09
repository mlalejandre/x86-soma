#!/usr/bin/env python3
"""SOMA_608_BLUETOOTH_AUDIO: el codificador SBC de SOMA (src/core/sbc_enc.c) contra un decodificador de verdad (el de ffmpeg).
Para cada configuracion (las que se usan con auriculares: 44,1 y 48 kHz, estereo conjunto y estereo, mono, sonoridad y SNR,
bitpool 53 y 35): ffmpeg decodifica lo que sale sin un error, la senal vuelve con su retardo fijo y la relacion senal/ruido es
buena; si esta libsbc en el equipo, se compara con lo que logra su codificador con la misma entrada.
    python3 tests/test_sbc_608.py [compilador]"""
import shutil
import ctypes, math, os, struct, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
fallos = 0
def ck(ok, d):
    global fallos
    fallos += not ok
    print(("  ok   " if ok else "  FALLO"), d)

def senal(fs, n, nch):
    out = []
    for i in range(n):
        t = i / fs
        l = 9000 * math.sin(2 * math.pi * 440 * t) + 4000 * math.sin(2 * math.pi * 3150 * t) + 2500 * math.sin(2 * math.pi * (200 + 6000 * t) * t)
        r = 8000 * math.sin(2 * math.pi * 660 * t + 1) + 3000 * math.sin(2 * math.pi * 9000 * t)
        out.append(int(l))
        if nch == 2: out.append(int(r))
    return out

def decodifica(sbc, nch):
    with tempfile.TemporaryDirectory() as d:
        p = os.path.join(d, 'a.sbc'); open(p, 'wb').write(sbc)
        r = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'sbc', '-i', p, '-f', 's16le', '-ac', str(nch), '-'], capture_output=True)
        if r.returncode or r.stderr.strip(): return None, r.stderr.decode()[:200]
        return list(struct.unpack('<%dh' % (len(r.stdout) // 2), r.stdout)), ''

def snr(ref, got, nch):
    best = None
    for retardo in range(0, 200):                                  # el retardo del banco de filtros, en muestras por canal
        a = ref[:len(ref) - retardo * nch]; b = got[retardo * nch: retardo * nch + len(a)]
        m = min(len(a), len(b)) - 2000 * nch
        if m <= 0: break
        a, b = a[2000 * nch: m], b[2000 * nch: m]
        e = sum((x - y) ** 2 for x, y in zip(a, b)) or 1
        s = sum(x * x for x in a)
        v = 10 * math.log10(s / e)
        if best is None or v > best[0]: best = (v, retardo)
    return best

LIB = None
try: LIB = ctypes.CDLL('libsbc.so.1')
except OSError: pass
class SBC(ctypes.Structure):
    _fields_ = [('flags', ctypes.c_ulong), ('frequency', ctypes.c_uint8), ('blocks', ctypes.c_uint8), ('subbands', ctypes.c_uint8), ('mode', ctypes.c_uint8),
                ('allocation', ctypes.c_uint8), ('bitpool', ctypes.c_uint8), ('endian', ctypes.c_uint8), ('priv', ctypes.c_void_p), ('priv_alloc_base', ctypes.c_void_p)]
def libsbc(pcm, frec, bloques, modo, reparto, bp):
    s = SBC(); LIB.sbc_init(ctypes.byref(s), 0)
    s.frequency, s.blocks, s.subbands, s.mode, s.allocation, s.bitpool, s.endian = frec, bloques // 4 - 1, 1, modo, reparto, bp, 0
    nch = 1 if modo == 0 else 2; raw = struct.pack('<%dh' % len(pcm), *pcm); blk = bloques * 8 * 2 * nch
    out = ctypes.create_string_buffer(4096); w = ctypes.c_ssize_t(0); res = bytearray()
    for i in range(0, len(raw) - blk + 1, blk):
        LIB.sbc_encode(ctypes.byref(s), raw[i:i + blk], blk, out, len(out), ctypes.byref(w)); res += out.raw[:w.value]
    LIB.sbc_finish(ctypes.byref(s))
    return bytes(res)

def main():
    cc = sys.argv[1] if len(sys.argv) > 1 else 'cc'
    exe = os.path.join(RAIZ, 'build', 'tests', 'sbc_cli_608')
    os.makedirs(os.path.dirname(exe), exist_ok=True)
    subprocess.run([cc, '-O2', '-Wall', '-Wextra', '-Werror', '-I' + os.path.join(RAIZ, 'src', 'core'), os.path.join(RAIZ, 'tests', 'sbc_cli_608.c'),
                    os.path.join(RAIZ, 'src', 'core', 'sbc_enc.c'), '-o', exe], check=True)
    if not shutil.which('ffmpeg') or subprocess.run(['ffmpeg', '-v', 'error', '-decoders'], capture_output=True).returncode != 0:   # SOMA_645: Ubuntu 26.04 de GitHub ya no trae ffmpeg
        print('sin ffmpeg: SE OMITE'); return 0
    casos = [(2, 16, 3, 0, 53), (3, 16, 3, 0, 51), (2, 16, 2, 1, 53), (2, 16, 0, 0, 31), (2, 16, 3, 0, 35), (3, 8, 3, 1, 45)]
    for frec, bl, modo, rep, bp in casos:
        fs = [16000, 32000, 44100, 48000][frec]; nch = 1 if modo == 0 else 2
        pcm = senal(fs, fs, nch)
        sbc = subprocess.run([exe, str(frec), str(bl), str(modo), str(rep), str(bp)], input=struct.pack('<%dh' % len(pcm), *pcm), capture_output=True).stdout
        dec, err = decodifica(sbc, nch)
        nombre = f'{fs} Hz, {bl} bloques, modo {modo}, reparto {rep}, bitpool {bp}'
        if dec is None: ck(False, f'{nombre}: ffmpeg no lo decodifica: {err}'); continue
        v, ret = snr(pcm, dec, nch)
        ref = ''
        lim = 20.0
        if LIB:
            dl, _ = decodifica(libsbc(pcm, frec, bl, modo, rep, bp), nch)
            if dl: vl, _r = snr(pcm, dl, nch); ref = f' (libsbc: {vl:.1f} dB)'; lim = max(lim, vl - 3.0)
        ck(v >= lim, f'{nombre}: {len(sbc)} bytes, retardo {ret}, senal/ruido {v:.1f} dB{ref}')
        if LIB:                                                     # libsbc comprueba el CRC de cada trama (ffmpeg no)
            d = SBC(); LIB.sbc_init(ctypes.byref(d), 0); buf = ctypes.create_string_buffer(8192); w = ctypes.c_size_t(0); o = 0; malas = 0; n = 0
            while o < len(sbc):
                k = LIB.sbc_decode(ctypes.byref(d), sbc[o:], len(sbc) - o, buf, len(buf), ctypes.byref(w))
                if k <= 0: malas += 1; break
                o += k; n += 1
            ck(malas == 0 and o == len(sbc), f'{nombre}: libsbc acepta las {n} tramas (CRC bien)')
    print('fallos:', fallos)
    return 1 if fallos else 0

if __name__ == '__main__':
    sys.exit(main())
