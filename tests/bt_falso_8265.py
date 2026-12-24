#!/usr/bin/env python3
"""SOMA_589_BLUETOOTH: un Intel 8265 de mentira para QEMU. Habla usbredir (el protocolo de -device usb-redir, ver usbredirproto.h)
y hace de adaptador Bluetooth USB: descriptores de clase E0/01/01, ordenes HCI por el extremo de control, eventos por el de
interrupcion y ACL por el par bulk. Empieza en el cargador de Intel (fw_variant 0x06) y comprueba el firmware que le mandan contra
el ibt-12-16.sfi de verdad (cabecera, clave, firma y cada trozo, en orden y con Secure Send por bulk como hace Linux, y sus respuestas por bulk como eventos sueltos); al
arrancarlo con el parametro de arranque bueno pasa a operativo (0x23). Despues contesta a la puesta en marcha y, al buscar,
devuelve unos cuantos dispositivos (clasicos y LE), alguno con un nombre con basura y un informe LE malformado.
Uso desde una prueba: f = Falso(sfi, ddc); puerto = f.escucha(); ... -chardev socket,id=bt,host=127.0.0.1,port=PUERTO
-device usb-redir,chardev=bt,bus=x.0 ... f.log (lo que paso), f.estado."""
import os, socket, struct, threading, time

T_HELLO, T_CONNECT, T_RESET, T_IFINFO, T_EPINFO, T_SETCFG, T_GETCFG, T_CFGST, T_SETALT, T_GETALT, T_ALTST = 0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11
T_START_INT, T_STOP_INT, T_INT_ST, T_CANCEL = 15, 16, 17, 21
T_CTRL, T_BULK, T_INT = 100, 101, 103
DEV = bytes([18, 1, 0x00, 0x02, 0xE0, 0x01, 0x01, 64, 0x87, 0x80, 0x2B, 0x0A, 0x10, 0x00, 0, 0, 0, 1])
CFG = bytes([9, 2, 39, 0, 1, 1, 0, 0xE0, 50,
             9, 4, 0, 0, 3, 0xE0, 0x01, 0x01, 0,
             7, 5, 0x81, 3, 64, 0, 1,
             7, 5, 0x82, 2, 64, 0, 0,
             7, 5, 0x02, 2, 64, 0, 0])
BDADDR = bytes([0x89, 0x67, 0x45, 0x23, 0x01, 0xC0])

def ev(code, par): return bytes([code, len(par)]) + par
def cc(op, par=b'\x00'): return ev(0x0E, bytes([1]) + struct.pack('<H', op) + par)
def cs(op, st=0): return ev(0x0F, bytes([st, 1]) + struct.pack('<H', op))

class Falso:
    def __init__(s, sfi, ddc=b''):
        s.sfi, s.ddc = sfi, ddc
        s.log = []; s.estado = 'cargador'; s.ids64 = False
        s.intq = []; s.bulkq = []; s.bulk_pend = []; s.int_on = False
        s.recibido = bytearray(); s.cab = {}; s.mal = []; s.ddc_rec = bytearray(); s.boot_param = None
        s.blanca = set(); s.creando = False; s.perifs = []
        s.lock = threading.RLock(); s.sock = None; s.vivo = True; s.inq_hasta = None; s.le_on = False; s.le_n = 0
        s.entorno = []; s.le_tipo = 1; s.le_dup = 1; s.preguntas = []; s.t0 = time.time()   # SOMA_1064_OBS_BLUETOOTH: lo que se oye con la exploracion pasiva (_oye) y las ordenes que habrian emitido algo mientras tanto
        o = 644; s.bootp = None
        while o < len(sfi):
            op, pl = struct.unpack_from('<HB', sfi, o)
            if op == 0xFC0E: s.bootp = struct.unpack_from('<I', sfi, o + 3)[0]
            o += 3 + pl

    # ---------------------------------------------------------------- red
    def escucha(s):
        s.srv = socket.socket(); s.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.srv.bind(('127.0.0.1', 0)); s.srv.listen(1)
        threading.Thread(target=s._acepta, daemon=True).start()
        return s.srv.getsockname()[1]
    def _acepta(s):
        s.sock, _ = s.srv.accept()
        s.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)      # sin Nagle: cada respuesta sale al momento
        s._manda(T_HELLO, b'soma-bt-falso'.ljust(64, b'\0') + struct.pack('<I', (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6)), 0)
        threading.Thread(target=s._reloj, daemon=True).start()
        buf = b''; conectado = False
        while s.vivo:
            try: d = s.sock.recv(65536)
            except OSError: break
            if not d: break
            buf += d
            while True:
                hl = 16 if s.ids64 else 12
                if len(buf) < 12: break
                typ, ln = struct.unpack_from('<II', buf, 0)
                if typ == T_HELLO: hl = 12
                if len(buf) < hl + ln: break
                pid = struct.unpack_from('<Q' if hl == 16 else '<I', buf, 8)[0]
                body = buf[hl:hl + ln]; buf = buf[hl + ln:]
                with s.lock: s._paquete(typ, pid, body)
                if typ == T_HELLO and not conectado:
                    conectado = True
                    with s.lock: s._conecta()
    def _manda(s, typ, body, pid):
        hl = struct.pack('<IIQ', typ, len(body), pid) if (s.ids64 and typ != T_HELLO) else struct.pack('<III', typ, len(body), pid & 0xFFFFFFFF)
        try: s.sock.sendall(hl + body)
        except OSError: pass
    def _conecta(s):
        s._manda(T_IFINFO, struct.pack('<I', 1) + bytes([0] + [0] * 31) + bytes([0xE0] + [0] * 31) + bytes([1] + [0] * 31) + bytes([1] + [0] * 31), 0)
        typ = [255] * 32; itv = [0] * 32; ifc = [0] * 32; mps = [0] * 32
        for idx, t, i, m in ((0, 0, 0, 64), (16, 0, 0, 64), (17, 3, 1, 64), (18, 2, 0, 64), (2, 2, 0, 64)):
            typ[idx] = t; itv[idx] = i; mps[idx] = m
        s._manda(T_EPINFO, bytes(typ) + bytes(itv) + bytes(ifc) + struct.pack('<32H', *mps), 0)   # sin max_streams: no se anuncia cap_bulk_streams
        s._manda(T_CONNECT, struct.pack('<BBBBHHH', 1, 0xE0, 1, 1, 0x8087, 0x0A2B, 0x0010), 0)

    def _paquete(s, typ, pid, body):
        if typ == T_HELLO:
            caps = struct.unpack_from('<I', body, 64)[0] if len(body) >= 68 else 0
            s.ids64 = bool(caps & (1 << 5))
        elif typ in (T_SETCFG, T_GETCFG): s._manda(T_CFGST, bytes([0, 1]), pid)
        elif typ in (T_SETALT, T_GETALT): s._manda(T_ALTST, bytes([0, body[0], 0]), pid)
        elif typ == T_START_INT: s.int_on = True; s._manda(T_INT_ST, bytes([0, body[0]]), pid); s._vacia_int()
        elif typ == T_STOP_INT: s.int_on = False; s._manda(T_INT_ST, bytes([0, body[0]]), pid)
        elif typ == T_CANCEL:
            cid = pid                                         # el id del paquete a cancelar va en la cabecera
            for p in list(s.bulk_pend):
                if p[0] == cid: s.bulk_pend.remove(p); s._manda(T_BULK, struct.pack('<BBHIH', p[1], 1, 0, 0, 0), cid)
        elif typ == T_CTRL: s._control(pid, body)
        elif typ == T_BULK:
            ep, st, ln, sid, lh = struct.unpack_from('<BBHIH', body, 0)
            ln |= lh << 16
            if ep & 0x80: s.bulk_pend.append((pid, ep, ln)); s._vacia_bulk()
            else:
                d = body[10:]
                s._manda(T_BULK, struct.pack('<BBHIH', ep, 0, len(d) & 0xFFFF, 0, len(d) >> 16), pid)
                s._bulk_out(d)

    def _control(s, pid, body):
        ep, req, rt, st, val, idx, ln = struct.unpack_from('<BBBBHHH', body, 0)
        data = body[10:]; resp = b''; status = 0
        if rt == 0x80 and req == 6:
            t = val >> 8
            resp = DEV if t == 1 else CFG if t == 2 else bytes([4, 3, 0x09, 0x04]) if t == 3 and (val & 0xFF) == 0 else b''
            if not resp: status = 4
            resp = resp[:ln]
        elif rt == 0x20 and req == 0: s._orden(bytes(data), False)
        elif rt in (0x00, 0x01, 0x02): pass
        else: status = 4
        s._manda(T_CTRL, struct.pack('<BBBBHHH', ep, req, rt, status, val, idx, len(resp) if rt & 0x80 else ln) + resp, pid)

    # ---------------------------------------------------------------- salida hacia el ordenador
    def _evento(s, e, por_bulk=False):
        s.log.append(('evento', e[:3].hex()))
        if por_bulk: s.bulkq.append(e); s._vacia_bulk()            # SOMA_592: como el de verdad (btusb_recv_bulk_intel): el evento tal cual
        else:
            for i in range(0, len(e), 64): s.intq.append(e[i:i + 64])
            s._vacia_int()
    def _vacia_int(s):
        while s.int_on and s.intq:
            d = s.intq.pop(0); s._manda(T_INT, struct.pack('<BBH', 0x81, 0, len(d)) + d, 0)
    def _vacia_bulk(s):
        while s.bulk_pend and s.bulkq:
            pid, ep, ln = s.bulk_pend[0]
            d = s.bulkq[0]
            parte, resto = d[:min(ln, 64)], d[min(ln, 64):]
            if resto: s.bulkq[0] = resto
            else: s.bulkq.pop(0)
            s.bulk_pend.pop(0)
            s._manda(T_BULK, struct.pack('<BBHIH', ep, 0, len(parte), 0, 0) + parte, pid)

    # ---------------------------------------------------------------- el adaptador
    def _bulk_out(s, d):
        if len(d) >= 3 and struct.unpack_from('<H', d, 0)[0] == 0xFC09: s._orden(d, True)
        else:
            s.log.append(('acl', d[:8].hex()))
            for per in s.perifs: per.rx(d)
    def _orden(s, d, por_bulk):
        if len(d) < 3 or len(d) != 3 + d[2]: s.mal.append('orden mal formada'); return
        op = struct.unpack_from('<H', d, 0)[0]; p = d[3:]
        s.log.append(('orden', '%04x' % op, por_bulk))
        boot = s.estado == 'cargador'
        if op == 0xFC09:
            if not boot or not por_bulk: s.mal.append('Secure Send fuera del cargador o no por bulk'); s._evento(cc(op, b'\x01'), por_bulk); return
            t, frag = p[0], p[1:]
            if t in (0, 3, 2): s.cab[t] = s.cab.get(t, b'') + frag
            elif t == 1: s.recibido += frag
            s._evento(cc(op), True)
            if t == 1 and len(s.recibido) >= len(s.sfi) - 644:
                ok = (s.cab.get(0) == s.sfi[:128] and s.cab.get(3) == s.sfi[128:384] and s.cab.get(2) == s.sfi[388:644] and bytes(s.recibido) == s.sfi[644:])
                if not ok: s.mal.append('el firmware recibido no es el ibt-12-16.sfi')
                s.estado = 'comprobado' if ok else 'cargador'
                s._evento(ev(0xFF, bytes([0x06, 0 if ok else 1])))
            return
        if op == 0xFC05:
            var = 0x06 if s.estado in ('cargador', 'comprobado') else 0x23
            s._evento(cc(op, bytes([0, 0x37, 12, 0x10, var, 0x10, 1, 40, 18, 0]))); return
        if op == 0xFC0D:
            s._evento(cc(op, bytes([0, 0, 0, 0]) + struct.pack('<H', 16) + bytes([1, 0, 0, 0, 0, 0]) + BDADDR + bytes([0, 0, 0, 0, 0]))); return
        if op == 0xFC01:
            if s.estado != 'comprobado': s.mal.append('Intel Reset sin firmware comprobado'); return
            bp = struct.unpack_from('<I', p, 4)[0] if len(p) >= 8 else None
            s.boot_param = bp
            if bp != s.bootp: s.mal.append('parametro de arranque %r (deberia ser %#x)' % (bp, s.bootp)); return
            s.estado = 'operativo'
            if not os.environ.get('BT_SIN_AVISO'):            # SOMA_595: para probar que se sigue aunque el aviso se pierda
                threading.Timer(0.3, lambda: s._con_lock(lambda: s._evento(ev(0xFF, bytes([0x02, 0x00])), True))).start()   # SOMA_594: por bulk, aun en el cargador

            return
        if boot: s.mal.append('orden %04x en el cargador' % op); s._evento(cc(op, b'\x01')); return
        if s._le_hci(op, p): return
        if op == 0xFC8B: s.ddc_rec += p; s._evento(cc(op)); return
        if op == 0x0C03:
            for per in s.perifs: per.con = False; per.cif = False   # el adaptador se reinicia: se cae todo
        if op == 0x1001: s._evento(cc(op, bytes([0, 8]) + struct.pack('<H', 0x1000) + bytes([8, 2, 0]) + struct.pack('<H', 0x1000))); return
        if op == 0x1009: s._evento(cc(op, b'\x00' + BDADDR)); return
        if op == 0x0401:
            s._evento(cs(op)); s.inq_hasta = time.time() + min(p[3] * 1.28, 4.0); s.inq_paso = 0; return
        if op == 0x0402: s.inq_hasta = None; s._evento(cc(op)); return
        if op == 0x0419:
            s._evento(cs(op))
            addr = p[:6]
            nombre = b'Teclado K380' if addr == bytes([0x11, 0x22, 0x33, 0x44, 0x55, 0x66]) else None
            st = 0 if nombre else 4
            s._evento(ev(0x07, bytes([st]) + addr + (nombre or b'').ljust(248, b'\0'))); return
        if s.le_on and s.le_tipo == 0 and op in (0x0401, 0x0419, 0x200A, 0x200D, 0x0405): s.preguntas.append(hex(op))
        if op == 0x200B: s.le_tipo = p[0]
        if op == 0x200C: s.le_dup = p[1] if len(p) > 1 else 1
        if op == 0x200C: s.le_on = p[0] == 1; s.le_n = 0; s._evento(cc(op)); return
        s._evento(cc(op))
    def _con_lock(s, f):
        with s.lock: f()
    def _oye(s):                                  # SOMA_1064_OBS_BLUETOOTH: entorno = [(addr MSB primero, aleatoria, datos, f(segundos) -> dBm o None)]
        t = time.time() - s.t0
        for addr, alea, ad, f, *rsp in s.entorno:               # rsp: su respuesta de sondeo, que solo da si se le pregunta (exploracion activa)
            db = f(t)
            if db is not None and rsp and s.le_tipo == 1: s._evento(ev(0x3E, bytes([0x02, 1, 0x04, alea]) + bytes(reversed(addr)) + bytes([len(rsp[0])]) + rsp[0] + struct.pack('b', int(db))))
            if db is not None: s._evento(ev(0x3E, bytes([0x02, 1, 0x00, alea]) + bytes(reversed(addr)) + bytes([len(ad)]) + ad + struct.pack('b', int(db))))
    def _reloj(s):
        while s.vivo:
            time.sleep(0.2)
            with s.lock:
                if s.inq_hasta:
                    if s.inq_paso == 0:          # auriculares con EIR (nombre completo y una apariencia de relleno)
                        eir = bytes([17, 0x09]) + 'Auriculares Soma'.encode()
                        r = bytes([0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03, 1, 0]) + bytes([0x04, 0x04, 0x24]) + struct.pack('<H', 0) + bytes([0xC4]) + eir.ljust(240, b'\0')
                        s._evento(ev(0x2F, bytes([1]) + r))
                    elif s.inq_paso == 1:        # teclado sin nombre (con RSSI): habra que preguntarselo
                        s._evento(ev(0x22, bytes([1, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 1, 0, 0x40, 0x25, 0x00, 0, 0, 0xB0])))
                    elif s.inq_paso == 2:        # un resultado que miente sobre su numero: se ignora
                        s._evento(ev(0x22, bytes([9, 1, 2, 3])))
                    s.inq_paso += 1
                    if time.time() > s.inq_hasta: s.inq_hasta = None; s._evento(ev(0x01, b'\x00'))
                if s.le_on and s.le_n == 3 and any(per.addr == TECLADO for per in s.perifs):
                    ad = bytes([2, 0x01, 0x06, 11, 0x09]) + b'Teclado K3' + bytes([3, 0x19, 0xC1, 0x03])
                    s._evento(ev(0x3E, bytes([0x02, 1, 0x00, 0x01]) + TECLADO + bytes([len(ad)]) + ad + bytes([0xC0]))); s.le_n += 1
                if s.le_on and s.le_dup == 0: s._oye(); continue   # la exploracion del Observatorio: sin quitar repetidos
                if s.le_on and s.le_n < 3:
                    if s.le_n == 0:              # raton LE con nombre y apariencia de raton
                        ad = bytes([2, 0x01, 0x06, 9, 0x09]) + b'Raton MX' + bytes([3, 0x19, 0xC2, 0x03])
                        s._evento(ev(0x3E, bytes([0x02, 1, 0x00, 0x01]) + bytes([0x10, 0x20, 0x30, 0x40, 0x50, 0xD0]) + bytes([len(ad)]) + ad + bytes([0xC8])))
                    elif s.le_n == 1:            # nombre con caracteres de control y UTF-8 roto
                        nm = b'Mal\x07o\x1b[2J\xff\xfe' + 'ñ'.encode()
                        ad = bytes([len(nm) + 1, 0x09]) + nm
                        s._evento(ev(0x3E, bytes([0x02, 1, 0x00, 0x00]) + bytes([1, 2, 3, 4, 5, 6]) + bytes([len(ad)]) + ad + bytes([0xA0])))
                    else:                        # informe con longitudes imposibles
                        s._evento(ev(0x3E, bytes([0x02, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 200, 200])))
                    s.le_n += 1

# ==================================================================== SOMA_590_BLUETOOTH_LE: un raton de bajo consumo
from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes
def aes_e(k, p):                       # e() de la especificacion: todo en orden MSB (como se escribe en el texto)
    c = Cipher(algorithms.AES(k), modes.ECB()).encryptor(); return c.update(p) + c.finalize()
def c1_msb(k, r, preq, pres, iat, ia, rat, ra):   # preq/pres/ia/ra en MSB (al reves de como van por el aire)
    p1 = pres + preq + bytes([rat]) + bytes([iat]); p2 = bytes(4) + ia + ra
    x = bytes(a ^ b for a, b in zip(r, p1)); x = aes_e(k, x); x = bytes(a ^ b for a, b in zip(x, p2)); return aes_e(k, x)
def s1_msb(k, r1, r2): return aes_e(k, r1[8:] + r2[8:])
def aire(b): return bytes(reversed(b))    # MSB <-> orden del aire
assert c1_msb(bytes(16), bytes.fromhex('5783D52156AD6F0E6388274EC6702EE0'), bytes.fromhex('07071000000101'), bytes.fromhex('05000800000302'),
              1, bytes.fromhex('A1A2A3A4A5A6'), 0, bytes.fromhex('B1B2B3B4B5B6')).hex() == '1e1e3fef878988ead2a74dc5bef13b86'
assert s1_msb(bytes(16), bytes.fromhex('000F0E0D0C0B0A091122334455667788'), bytes.fromhex('010203040506070899AABBCCDDEEFF00')).hex() == '9a1fe1f0e8b0f49b5b4216ae796da062'


from cryptography.hazmat.primitives.cmac import CMAC
from cryptography.hazmat.primitives.asymmetric import ec
def cmac(k, m): c = CMAC(algorithms.AES(k)); c.update(m); return c.finalize()
def f4(u, v, x, z): return cmac(x, u + v + bytes([z]))
def f5(w, n1, n2, a1, a2):
    t = cmac(bytes.fromhex('6C888391AAF5A53860370BDB5A6083BE'), w); m = b'btle' + n1 + n2 + a1 + a2 + b'\x01\x00'
    return cmac(t, b'\x00' + m), cmac(t, b'\x01' + m)
def f6(w, n1, n2, r, io, a1, a2): return cmac(w, n1 + n2 + r + io + a1 + a2)
assert f4(bytes.fromhex('20b003d2f297be2c5e2c83a7e9f9a5b9eff49111acf4fddbcc0301480e359de6'), bytes.fromhex('55188b3d32f6bb9a900afcfbeed4e72a59cb9ac2f19d7cfb6b4fdd49f47fc5fd'),
          bytes.fromhex('d5cb8454d177733effffb2ec712baeab'), 0).hex() == 'f2c916f107a9bd1cf1eda1bea974872d'

def _le_hci(s, op, p):                    # lo comun del controlador LE; lo de cada dispositivo, en Perif.hci
    if op == 0x200D:
        filtro, tipo, addr = p[4], p[5], bytes(p[6:12])
        s._evento(cs(op))
        for per in s.perifs:
            if not per.con and ((filtro == 0 and addr == per.addr) or (filtro == 1 and per.addr in s.blanca and per.anuncia)):
                threading.Timer(0.3, lambda per=per: s._con_lock(per.conecta)).start(); return 1
        s.creando = True; return 1
    if op == 0x200E:
        if s.creando: s.creando = False; s._evento(cc(op)); s._evento(ev(0x3E, bytes([0x01, 0x02]) + bytes(17)))
        else: s._evento(cc(op, b'\x0c'))
        return 1
    if op == 0x2010: s.blanca = set(); s._evento(cc(op)); return 1
    if op == 0x2011: s.blanca.add(bytes(p[1:7])); s._evento(cc(op)); return 1
    for per in s.perifs:
        if op in (0x2013, 0x2019, 0x0406) and struct.unpack_from('<H', p, 0)[0] == per.h and per.hci(op, p): return 1
    return 0
Falso._le_hci = _le_hci

RATON = bytes([0x10, 0x20, 0x30, 0x40, 0x50, 0xD0])          # por el aire (aleatoria estatica)
TECLADO = bytes([0x21, 0x43, 0x65, 0x87, 0xA9, 0xCB])
MAPA = bytes([0x05,0x01,0x09,0x02,0xA1,0x01,0x85,0x01,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x03,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x03,0x81,0x02,
              0x95,0x05,0x81,0x01,0x05,0x01,0x09,0x30,0x09,0x31,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x02,0x81,0x06,0x09,0x38,0x95,0x01,0x81,0x06,0xC0,0xC0])
MAPA_TECLADO = bytes([0x05,0x01,0x09,0x06,0xA1,0x01,0x85,0x01,0x05,0x07,0x19,0xE0,0x29,0xE7,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,
              0x95,0x01,0x75,0x08,0x81,0x01,0x95,0x06,0x75,0x08,0x15,0x00,0x25,0x65,0x05,0x07,0x19,0x00,0x29,0x65,0x81,0x00,0xC0])
class Perif:
    """Un raton o teclado LE: GATT con el servicio HID (handles fijos) y SMP de respondedor: legacy Just Works (raton) o
    Secure Connections con codigo de 6 cifras que 'teclea' quien lo use (teclado: clave() devuelve el codigo cuando se sabe)."""
    def __init__(s, f, addr=RATON, nombre=b'Raton MX', mapa=MAPA, h=0x0040, sc=False, io=0x03, informes=None, clave=None, se_va=True):
        s.trozo = bytearray()
        s.f = f; s.addr = addr; s.h = h; s.sc = sc; s.io = io; s.clave = clave; s.se_va = se_va
        s.con = False; s.cif = False; s.cccd = 0; s.anuncia = True
        s.ltk = bytes(range(0x30, 0x40)); s.ediv = 0x1234; s.rand = bytes([9, 8, 7, 6, 5, 4, 3, 2]); s.vinculado = False
        s.preq = s.pres = s.mconf = s.srand = s.stk = None
        s.sesiones = 0; s.enviados = 0; s.cifrados = []; s.mal = f.mal; s.param_ok = False; s.att_err = False; s.metodo = None
        s.informes = informes or (bytes([1, 10, 5, 0]), bytes([0, 0xF6, 0xFB, 0xFF]), bytes([0, 1, 1, 1]))
        s.db = {1: ('s', 0x1800), 2: ('c', bytes([0x02, 3, 0, 0x00, 0x2A])), 3: ('v', nombre),
                4: ('s', 0x1812), 5: ('c', bytes([0x02, 6, 0, 0x4B, 0x2A])), 6: ('v', mapa),
                7: ('c', bytes([0x12, 8, 0, 0x4D, 0x2A])), 8: ('v', bytes(4)), 9: ('d', 0x2902), 10: ('d', 0x2908),
                11: ('c', bytes([0x04, 12, 0, 0x4E, 0x2A])), 12: ('v', b'\x01'),
                13: ('s', 0x180A), 14: ('c', bytes([0x02, 15, 0, 0x29, 0x2A])), 15: ('v', b'Fabricante de Prueba'), 16: ('c', bytes([0x02, 17, 0, 0x24, 0x2A])), 17: ('v', b'Modelo X1')}   # SOMA_1067_OBS_PREGUNTA
        s.fin = {1: 3, 4: 12, 13: 17}; s.leidos = []
        f.perifs.append(s)
    def acl(s, cid, p):
        b = struct.pack('<HHHH', s.h | 0x2000, len(p) + 4, len(p), cid) + p
        s.f.bulkq.append(b); s.f._vacia_bulk()
    def conecta(s):
        s.f.creando = False
        s.con = True; s.cif = False; s.cccd = 0; s.sesiones += 1
        s.f._evento(ev(0x3E, bytes([0x01, 0x00]) + struct.pack('<H', s.h) + bytes([0x00, 0x01]) + s.addr + struct.pack('<HHH', 12, 0, 500) + b'\x00'))
        s.acl(5, bytes([0x12, 0x07, 8, 0]) + struct.pack('<HHHH', 6, 9, 0, 300))
        s.acl(4, bytes([0x10, 0x01, 0x00, 0xFF, 0xFF, 0x00, 0x28]))
    def desconecta(s, razon=0x13):
        if not s.con: return
        s.con = False; s.cif = False
        s.f._evento(ev(0x05, bytes([0]) + struct.pack('<H', s.h) + bytes([razon])))
    def hci(s, op, p):
        f = s.f
        if op == 0x2013: s.param_ok = True; f._evento(cs(op)); return 1
        if op == 0x2019:
            f._evento(cs(op))
            rnd, ediv, ltk = p[2:10], struct.unpack_from('<H', p, 10)[0], p[12:28]
            primera = s.stk is not None and not s.vinculado
            s.cifrados.append((primera, ltk == (s.stk if primera else s.ltk_aire())))
            if primera and rnd == bytes(8) and ediv == 0 and ltk == s.stk:
                s.cif = True; f._evento(ev(0x08, bytes([0]) + struct.pack('<H', s.h) + b'\x01'))
                if not s.sc: s.acl(6, bytes([0x06]) + aire(s.ltk)); s.acl(6, bytes([0x07]) + struct.pack('<H', s.ediv) + s.rand)
                s.vinculado = True
            elif s.vinculado and ltk == s.ltk_aire() and ((s.sc and rnd == bytes(8) and ediv == 0) or (not s.sc and rnd == s.rand and ediv == s.ediv)):
                s.cif = True; f._evento(ev(0x08, bytes([0]) + struct.pack('<H', s.h) + b'\x01'))
            else:
                s.mal.append('cifrado con una clave que no es'); f._evento(ev(0x08, bytes([0x06]) + struct.pack('<H', s.h) + b'\x00'))
            return 1
        if op == 0x0406: f._evento(cs(op)); s.desconecta(0x16); return 1
        return 0
    def ltk_aire(s): return s.stk if s.sc else aire(s.ltk)    # SC: la LTK es la de f5 (la que se uso al emparejar)
    def rx(s, b):
        h, ln = struct.unpack_from('<HH', b, 0)
        if (h & 0xFFF) != s.h or not s.con: return
        if ln > 27: s.mal.append('ACL de %d bytes (LE: 27 como mucho)' % ln)
        if (h >> 12) & 3 == 1: s.trozo += b[4:4 + ln]
        else: s.trozo = bytearray(b[4:4 + ln])
        if len(s.trozo) < 4 or len(s.trozo) < 4 + struct.unpack_from('<H', s.trozo, 0)[0]: return
        pl, cid = struct.unpack_from('<HH', s.trozo, 0); p = bytes(s.trozo[4:4 + pl]); s.trozo = bytearray()
        if cid == 6: threading.Thread(target=s.smp, args=(p,), daemon=True).start() if (s.sc and p[0] == 0x03 and s.metodo == 'clave') else s.smp(p)
        elif cid == 4: s.att(p)
    # ---------------------------------------------------------------- SMP de respondedor
    def smp(s, p):
        if p[0] == 0x01:
            s.preq = p[:7]
            sc = s.sc and (p[3] & 0x08)
            s.pres = bytes([0x02, s.io, 0x00, 0x0D if sc else 0x01, 16, 0x00, 0x00 if sc else 0x01]); s.acl(6, s.pres)
            s.modo_sc = bool(sc)
            s.metodo = 'clave' if (s.io in (2, 4) and (p[3] | s.pres[3]) & 4) else 'jw'
            return
        if not s.modo_sc: return s.smp_legacy(p)
        if p[0] == 0x0C:
            s.pka = aire(p[1:33]) + aire(p[33:65])
            s.kpriv = ec.generate_private_key(ec.SECP256R1()); n = s.kpriv.public_key().public_numbers()
            s.pkb = n.x.to_bytes(32, 'big') + n.y.to_bytes(32, 'big')
            pub = ec.EllipticCurvePublicNumbers(int.from_bytes(s.pka[:32], 'big'), int.from_bytes(s.pka[32:], 'big'), ec.SECP256R1()).public_key()
            s.dh = s.kpriv.exchange(ec.ECDH(), pub)
            s.acl(6, b'\x0c' + aire(s.pkb[:32]) + aire(s.pkb[32:]))
            s.ronda = 0
            if s.metodo == 'jw':
                s.nb = bytes(range(0x50, 0x60)); s.acl(6, b'\x03' + aire(f4(s.pkb[:32], s.pka[:32], s.nb, 0)))
            return
        if p[0] == 0x03 and s.metodo == 'clave':           # Cai: hace falta saber el codigo (lo teclea "la persona")
            s.cai = aire(p[1:17])
            t0 = time.time()
            while s.clave() is None and time.time() - t0 < 30: time.sleep(0.1)
            k = s.clave()
            if k is None: s.mal.append('nadie tecleo el codigo'); return
            s.k = int(k)
            with s.f.lock:
                r = 0x80 | ((s.k >> s.ronda) & 1)
                s.nbi = bytes([s.ronda]) * 16
                s.acl(6, b'\x03' + aire(f4(s.pkb[:32], s.pka[:32], s.nbi, r)))
            return
        if p[0] == 0x04:
            if s.metodo == 'jw': s.na = aire(p[1:17]); s.acl(6, b'\x04' + aire(s.nb)); return
            nai = aire(p[1:17]); r = 0x80 | ((s.k >> s.ronda) & 1)
            if f4(s.pka[:32], s.pkb[:32], nai, r) != s.cai: s.mal.append('el codigo no cuadra en la vuelta %d' % s.ronda); s.acl(6, bytes([0x05, 0x04])); return
            s.acl(6, b'\x04' + aire(s.nbi)); s.na, s.nb = nai, s.nbi; s.ronda += 1
            return
        if p[0] == 0x0D:
            A = bytes([0]) + aire(BDADDR); B = bytes([1]) + aire(s.addr)
            r = (s.k.to_bytes(16, 'big') if s.metodo == 'clave' else bytes(16))
            mk, ltk = f5(s.dh, s.na, s.nb, A, B)
            ioa = bytes([s.preq[3], s.preq[2], s.preq[1]]); iob = bytes([s.pres[3], s.pres[2], s.pres[1]])
            if aire(p[1:17]) != f6(mk, s.na, s.nb, r, ioa, A, B): s.mal.append('Ea no cuadra'); s.acl(6, bytes([0x05, 0x0B])); return
            s.acl(6, b'\x0d' + aire(f6(mk, s.nb, s.na, r, iob, B, A)))
            s.stk = aire(ltk)
            return
    def smp_legacy(s, p):
        if p[0] == 0x03: s.mconf = p[1:17]; s.srand = bytes(range(0xA0, 0xB0)); s.acl(6, b'\x03' + aire(s.conf(aire(s.srand))))
        elif p[0] == 0x04:
            mr = aire(p[1:17])
            if aire(s.conf(mr)) != s.mconf: s.mal.append('Mconfirm no cuadra'); s.acl(6, bytes([0x05, 0x04])); return
            s.acl(6, b'\x04' + s.srand)
            s.stk = aire(s1_msb(bytes(16), aire(s.srand), mr))
    def conf(s, r_msb):
        return c1_msb(bytes(16), r_msb, aire(s.preq), aire(s.pres), 0, aire(BDADDR), 1, aire(s.addr))
    # ---------------------------------------------------------------- ATT
    def att(s, p):
        op = p[0]
        def err(e, h=0): s.acl(4, bytes([0x01, op]) + struct.pack('<H', h) + bytes([e]))
        if op == 0x01: s.att_err = True; return
        if op == 0x10:
            a, b = struct.unpack_from('<HH', p, 1); out = b''
            for h in sorted(s.fin):
                if a <= h <= b and len(out) + 6 <= 20: out += struct.pack('<HHH', h, s.fin[h], s.db[h][1])
            return s.acl(4, bytes([0x11, 6]) + out) if out else err(0x0A, a)
        if op == 0x08:
            a, b = struct.unpack_from('<HH', p, 1); out = b''
            uuid = struct.unpack_from('<H', p, 5)[0] if len(p) >= 7 else 0x2803
            if uuid != 0x2803:                       # SOMA_1067_OBS_PREGUNTA: leer por tipo el valor de una caracteristica (su nombre, su modelo...)
                for h in range(a, b + 1):
                    if h in s.db and s.db[h][0] == 'c' and struct.unpack_from('<H', s.db[h][1], 3)[0] == uuid:
                        vh = struct.unpack_from('<H', s.db[h][1], 1)[0]; v = s.db[vh][1][:19]; s.leidos.append(uuid)
                        return s.acl(4, bytes([0x09, 2 + len(v)]) + struct.pack('<H', vh) + v)
                return err(0x0A, a)
            for h in range(a, b + 1):
                if h in s.db and s.db[h][0] == 'c' and len(out) + 7 <= 21: out += struct.pack('<H', h) + s.db[h][1]
            return s.acl(4, bytes([0x09, 7]) + out) if out else err(0x0A, a)
        if op == 0x04:
            a, b = struct.unpack_from('<HH', p, 1); out = b''
            for h in range(a, b + 1):
                if h in s.db and s.db[h][0] == 'd' and len(out) + 4 <= 20: out += struct.pack('<HH', h, s.db[h][1])
            return s.acl(4, bytes([0x05, 1]) + out) if out else err(0x0A, a)
        if op in (0x0A, 0x0C):
            h = struct.unpack_from('<H', p, 1)[0]; off = struct.unpack_from('<H', p, 3)[0] if op == 0x0C else 0
            if h == 6 and not s.cif: return err(0x0F, h)
            v = s.db[h][1] if h in s.db and s.db[h][0] == 'v' else (bytes([1, 1]) if h == 10 else None)
            if v is None: return err(0x01, h)
            return s.acl(4, bytes([op + 1]) + v[off:off + 22])
        if op == 0x12:
            h = struct.unpack_from('<H', p, 1)[0]
            if h == 9: s.cccd = struct.unpack_from('<H', p, 3)[0]; s.acl(4, b'\x13')
            if s.cccd == 1:
                def manda_informes():
                    for rep in s.informes:
                        time.sleep(0.4)
                        with s.f.lock:
                            if s.con and s.cccd: s.acl(4, bytes([0x1B, 8, 0]) + rep); s.enviados += 1
                    time.sleep(1.5)
                    with s.f.lock:
                        if s.sesiones == 1 and s.se_va: s.desconecta()
                threading.Thread(target=manda_informes, daemon=True).start()
            return
def RatonLE(f): return Perif(f)
def TecladoLE(f, clave):
    # pulsa "h" (0x0B), suelta, mayusculas + "o" (0x12), suelta
    return Perif(f, addr=TECLADO, nombre=b'Teclado K3', mapa=MAPA_TECLADO, h=0x0041, sc=True, io=0x02, clave=clave, se_va=False,
                 informes=(bytes([0, 0, 0x0B, 0, 0, 0, 0, 0]), bytes(8), bytes([0x02, 0, 0x12, 0, 0, 0, 0, 0]), bytes(8)))
