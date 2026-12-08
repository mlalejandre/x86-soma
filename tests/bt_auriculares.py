#!/usr/bin/env python3
"""SOMA_608_BLUETOOTH_AUDIO: unos auriculares Bluetooth clasicos de mentira para el Intel 8265 de mentira (tests/bt_falso_8265.py).

Lo que hace el adaptador y lo que hacen los auriculares, juntos:
  - conexion ACL (la pide SOMA, o la piden los auriculares al "encenderse" si ya estaban vinculados);
  - autenticacion: si SOMA tiene su clave de enlace (Link Key Request Reply) se comprueba que es la buena; si no, emparejamiento
    seguro simple Just Works (IO Capability, User Confirmation) y la clave nueva (Link Key Notification); despues, cifrado;
  - L2CAP basico con su configuracion (MTU de medios 895) y creditos de verdad: el adaptador admite 8 paquetes ACL sin confirmar y
    los confirma poco a poco (Number Of Completed Packets); si SOMA manda de mas, o un ACL de mas de 1021 bytes, se apunta en f.mal;
  - AVDTP de aceptor: un sumidero SBC (44,1 y 48 kHz, todos los modos, 8 subbandas, bitpool 2-53); DISCOVER, GET_CAPABILITIES,
    SET_CONFIGURATION, OPEN, START, SUSPEND, CLOSE;
  - el canal de medios: cada paquete RTP se comprueba (version, tipo 96, numero de secuencia seguido, marca de tiempo que avanza en
    las muestras de las tramas) y las tramas SBC se guardan por sesion (de START a SUSPEND) para decodificarlas con ffmpeg.
Tras la primera pausa (SUSPEND), a los 3 s se "apagan" y a los 2 s se "encienden": piden ellos la conexion (reconectar = misma clave)."""
import struct, threading, time
from bt_falso_8265 import Falso, ev, cc, cs

DIR = bytes([0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03])        # por el aire; se escribe 03:02:01:CC:BB:AA
CLASE = bytes([0x04, 0x04, 0x24])                        # audio, auriculares
H = 0x000B
CAPS = bytes([0x01, 0x00, 0x07, 0x06, 0x00, 0x00, 0x3F, 0xFF, 2, 53])

class Auriculares:
    clasico = True
    def __init__(s, f, reconectar=True):
        s.f = f; s.addr = DIR; s.h = H; s.reconectar = reconectar
        s.con = False; s.cif = False; s.clave = None; s.clave_ok = None; s.auth_rem = False
        s.anuncia = False
        s.trozo = bytearray(); s.canales = {}; s.prox = 0x0050; s.id = 0x40
        s.conf = None; s.abierto = False; s.sonando = False; s.sesiones = []; s.actual = None
        s.seq = None; s.ts = None; s.rtp_mal = []; s.sin_conf = 0; s.pendientes = 0; s.max_pend = 0; s.vino_media = 0
        s.emparejados = 0; s.reconexiones = 0; s.suspendidos = 0; s.claves_vistas = []; s.av_ord = []
        s.lock = f.lock; s.ya_reconecto = False
        f.perifs.append(s)

    # ------------------------------------------------------------------ HCI
    def hci(s, op, p):
        f = s.f
        if op == 0x0405 and p[:6] == s.addr:
            f._evento(cs(op)); threading.Timer(0.3, lambda: f._con_lock(s.conecta)).start(); return 1
        if op in (0x0409, 0x040A) and p[:6] == s.addr:
            f._evento(cs(op))
            if op == 0x0409: threading.Timer(0.2, lambda: f._con_lock(s.conecta_entrante)).start()
            else: f.mal.append('SOMA rechazo la conexion de los auriculares vinculados')
            return 1
        if op == 0x0411 and struct.unpack_from('<H', p, 0)[0] == s.h:
            f._evento(cs(op)); f._evento(ev(0x17, s.addr)); return 1      # Link Key Request
        if op == 0x040B and p[:6] == s.addr:
            k = bytes(p[6:22]); s.claves_vistas.append(k)
            f._evento(cc(op, b'\x00' + s.addr))
            ok = s.clave is not None and k == s.clave
            if not ok: f.mal.append('clave de enlace que no es')
            if s.auth_rem: f._evento(ev(0x08, bytes([0]) + struct.pack('<H', s.h) + b'\x01')); s.cif = ok; s.auth_rem = False
            else: f._evento(ev(0x06, bytes([0 if ok else 0x05]) + struct.pack('<H', s.h)))
            return 1
        if op == 0x040C and p[:6] == s.addr:                          # no hay clave: emparejamiento seguro simple
            f._evento(cc(op, b'\x00' + s.addr)); f._evento(ev(0x31, s.addr)); return 1
        if op == 0x042B and p[:6] == s.addr:
            f._evento(cc(op, b'\x00' + s.addr))
            f._evento(ev(0x32, s.addr + bytes([0x03, 0x00, 0x00])))
            f._evento(ev(0x33, s.addr + struct.pack('<I', 123456))); return 1
        if op == 0x042C and p[:6] == s.addr:
            f._evento(cc(op, b'\x00' + s.addr))
            s.clave = bytes(range(0x70, 0x80)); s.emparejados += 1
            f._evento(ev(0x36, b'\x00' + s.addr))
            f._evento(ev(0x18, s.addr + s.clave + b'\x04'))
            f._evento(ev(0x06, b'\x00' + struct.pack('<H', s.h))); return 1
        if op in (0x042F, 0x040D) and p[:6] == s.addr:
            f.mal.append('SOMA contesto con codigo a unos auriculares sin codigo'); f._evento(cc(op, b'\x00' + s.addr)); return 1
        if op == 0x0413 and struct.unpack_from('<H', p, 0)[0] == s.h:
            f._evento(cs(op)); s.cif = True; f._evento(ev(0x08, bytes([0]) + struct.pack('<H', s.h) + b'\x01')); return 1
        if op == 0x0406 and struct.unpack_from('<H', p, 0)[0] == s.h:
            f._evento(cs(op)); s.desconecta(0x16); return 1
        return 0

    def conecta(s):
        s.con = True; s.cif = False; s.canales = {}; s.trozo = bytearray(); s.pendientes = 0
        s.f._evento(ev(0x03, bytes([0]) + struct.pack('<H', s.h) + s.addr + bytes([0x01, 0x00])))
    def conecta_entrante(s):
        s.conecta(); s.reconexiones += 1
        s.auth_rem = True; s.f._evento(ev(0x17, s.addr))             # los auriculares piden autenticarse: Link Key Request
    def desconecta(s, razon=0x13):
        if not s.con: return
        s.con = False; s.cif = False; s.abierto = False; s.sonando = False; s.conf = None; s.cierra_sesion()
        s.f._evento(ev(0x05, bytes([0]) + struct.pack('<H', s.h) + bytes([razon])))
    def apaga_y_enciende(s):
        time.sleep(3.0)
        with s.lock: s.desconecta(0x13)
        time.sleep(2.0)
        with s.lock: s.f._evento(ev(0x04, s.addr + CLASE + b'\x01'))   # Connection Request: ACL

    # ------------------------------------------------------------------ ACL
    def acl(s, cid, p):
        b = struct.pack('<HHHH', s.h | 0x2000, len(p) + 4, len(p), cid) + p
        s.f.bulkq.append(b); s.f._vacia_bulk()
    def sig(s, code, ident, d):
        s.acl(1, bytes([code, ident]) + struct.pack('<H', len(d)) + d)
    def completa(s):
        with s.lock:
            if s.con and s.pendientes > 0:
                s.pendientes -= 1
                s.f._evento(ev(0x13, bytes([1]) + struct.pack('<HH', s.h, 1)))
    def rx(s, b):
        h, ln = struct.unpack_from('<HH', b, 0)
        if (h & 0xFFF) != s.h or not s.con: return
        if ln > 1021: s.f.mal.append('ACL de %d bytes (el adaptador admite 1021)' % ln)
        s.pendientes += 1; s.max_pend = max(s.max_pend, s.pendientes)
        if s.pendientes > 8: s.f.mal.append('SOMA mando sin creditos (%d sin confirmar)' % s.pendientes)
        threading.Timer(0.015, s.completa).start()
        if not s.cif: s.sin_conf += 1
        if (h >> 12) & 3 == 1: s.trozo += b[4:4 + ln]
        else: s.trozo = bytearray(b[4:4 + ln])
        if len(s.trozo) < 4 or len(s.trozo) < 4 + struct.unpack_from('<H', s.trozo, 0)[0]: return
        pl, cid = struct.unpack_from('<HH', s.trozo, 0); p = bytes(s.trozo[4:4 + pl]); s.trozo = bytearray()
        if cid == 1: s.senal(p)
        elif cid in s.canales:
            c = s.canales[cid]
            if c['tipo'] == 'sig': s.avdtp(cid, p)
            else: s.medios(p)

    def senal(s, p):
        while len(p) >= 4:
            code, ident, l = p[0], p[1], struct.unpack_from('<H', p, 2)[0]; d = p[4:4 + l]; p = p[4 + l:]
            if code == 0x02:                                          # Connection Request
                psm, scid = struct.unpack_from('<HH', d, 0)
                if psm != 0x19: s.sig(0x03, ident, struct.pack('<HHHH', 0, scid, 2, 0)); continue
                dcid = s.prox; s.prox += 1
                tipo = 'sig' if not any(c['tipo'] == 'sig' for c in s.canales.values()) else 'med'
                s.canales[dcid] = {'tipo': tipo, 'rem': scid, 'mtu_suyo': 672}
                s.sig(0x03, ident, struct.pack('<HHHH', dcid, scid, 0, 0))
                s.id += 1; s.sig(0x04, s.id, struct.pack('<HH', scid, 0) + bytes([0x01, 2]) + struct.pack('<H', 895 if tipo == 'med' else 672))
            elif code == 0x04:                                        # Configuration Request de SOMA
                dcid = struct.unpack_from('<H', d, 0)[0]
                c = s.canales.get(dcid)
                if not c: s.f.mal.append('configura un canal que no existe'); continue
                o = 4
                while o + 2 <= len(d):
                    t, ol = d[o] & 0x7F, d[o + 1]
                    if t == 1: c['mtu_suyo'] = struct.unpack_from('<H', d, o + 2)[0]
                    o += 2 + ol
                s.sig(0x05, ident, struct.pack('<HHH', c['rem'], 0, 0))
            elif code == 0x05: pass
            elif code == 0x06:
                dcid, scid = struct.unpack_from('<HH', d, 0); s.canales.pop(dcid, None); s.sig(0x07, ident, d[:4])
            elif code == 0x0A: s.sig(0x0B, ident, d[:2] + b'\x01\x00')
            elif code in (0x03, 0x07, 0x0B, 0x01): pass
            else: s.f.mal.append('senalizacion L2CAP desconocida %02x' % code)

    def avdtp(s, cid, p):
        if len(p) < 2: return
        tl, tipo, sig = p[0] >> 4, p[0] & 3, p[1] & 0x3F; d = p[2:]
        rem = s.canales[cid]['rem']
        def resp(cuerpo=b'', t=2): s.acl(rem, bytes([tl << 4 | t, sig]) + cuerpo)
        if tipo != 0: return
        s.av_ord.append(sig)
        if sig == 0x01: resp(bytes([1 << 2, 0x00 << 4 | 1 << 3]))                     # un sumidero de audio, libre
        elif sig in (0x02, 0x0C): resp(CAPS)
        elif sig == 0x03:
            o = 2; cfg = None
            while o + 2 <= len(d):
                cat, l = d[o], d[o + 1]
                if cat == 7: cfg = d[o + 4:o + 8]
                o += 2 + l
            if not cfg or len(cfg) != 4: resp(bytes([0x07, 0x29]), 3); return
            s.conf = cfg; resp()
        elif sig == 0x06: s.abierto = True; resp()
        elif sig == 0x07:
            s.sonando = True; s.seq = None; s.ts = None; s.actual = bytearray(); s.sesiones.append(s.actual); resp()
        elif sig == 0x09:
            s.sonando = False; s.cierra_sesion(); s.suspendidos += 1; resp()
            if s.reconectar and not s.ya_reconecto:
                s.ya_reconecto = True; threading.Thread(target=s.apaga_y_enciende, daemon=True).start()
        elif sig in (0x08, 0x0A): s.abierto = False; s.sonando = False; s.cierra_sesion(); resp()
        else: resp(b'', 1)

    def cierra_sesion(s): s.actual = None

    def medios(s, p):
        s.vino_media += 1
        if not s.sonando or s.actual is None: s.rtp_mal.append('medios sin START'); return
        if len(p) < 13 or p[0] != 0x80 or (p[1] & 0x7F) != 96: s.rtp_mal.append('cabecera RTP mala'); return
        seq, ts = struct.unpack_from('>HI', p, 2)
        nfr = p[12] & 0x0F; cuerpo = p[13:]
        if s.seq is not None and seq != (s.seq + 1) & 0xFFFF: s.rtp_mal.append('secuencia %d tras %d' % (seq, s.seq))
        if s.ts is not None and ts != s.ts_esp: s.rtp_mal.append('marca de tiempo %d (se esperaba %d)' % (ts, s.ts_esp))
        s.seq = seq
        # cada trama: 9C ...; su tamano sale de la cabecera
        o = 0; n = 0; mues = 0
        while o + 4 <= len(cuerpo) and n < nfr:
            if cuerpo[o] != 0x9C: s.rtp_mal.append('trama SBC sin palabra de sincronia'); return
            b1 = cuerpo[o + 1]; bl = [4, 8, 12, 16][(b1 >> 4) & 3]; modo = (b1 >> 2) & 3; sb = 8 if b1 & 1 else 4; bp = cuerpo[o + 2]
            nch = 1 if modo == 0 else 2
            if modo in (0, 1): tam = 4 + (4 * sb * nch) // 8 + -(-(bl * nch * bp) // 8)
            else: tam = 4 + (4 * sb * 2) // 8 + -(-((sb if modo == 3 else 0) + bl * bp) // 8)
            if (b1 >> 6) != {0x80: 0, 0x40: 1, 0x20: 2, 0x10: 3}.get(s.conf[0] & 0xF0, -1) or bp > s.conf[3]:
                s.rtp_mal.append('trama con otra configuracion'); return
            s.actual += cuerpo[o:o + tam]; o += tam; n += 1; mues += bl * sb
        if n != nfr or o != len(cuerpo): s.rtp_mal.append('el numero de tramas no cuadra (%d de %d)' % (n, nfr))
        s.ts = ts; s.ts_esp = (ts + mues) & 0xFFFFFFFF

_le_hci_viejo = Falso._le_hci
def _le_hci(s, op, p):
    if op == 0x1005: s._evento(cc(op, b'\x00' + struct.pack('<HBHH', 1021, 64, 8, 0))); return 1
    for per in s.perifs:
        if getattr(per, 'clasico', False) and per.hci(op, p): return 1
    return _le_hci_viejo(s, op, p)
Falso._le_hci = _le_hci
