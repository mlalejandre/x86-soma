#!/usr/bin/env python3
"""SOMA_617_TACTIL: una pantalla tactil USB de mentira para QEMU (por usbredir, como tests/bt_falso_8265.py). Se presenta como la
Melfas/LG del T480s: HID sin protocolo boot, dos dedos por informe con Contact Count (modo hibrido de Windows), Input Mode en una
coleccion Device Configuration y un raton de emulacion. Apunta el Input Mode que le ponen y manda los gestos que se le piden
(coordenadas de pantalla en pixeles). Uso: f = Tactil(1920, 1080); puerto = f.escucha(); ... -chardev socket,id=ts,host=127.0.0.1,
port=PUERTO -device usb-redir,chardev=ts,bus=x.0 ... f.toque(x, y); f.arrastra(...); f.mantiene(...); f.dos_dedos(...)"""
import socket, struct, threading, time

T_HELLO, T_CONNECT, T_RESET, T_IFINFO, T_EPINFO, T_SETCFG, T_GETCFG, T_CFGST, T_SETALT, T_GETALT, T_ALTST = 0, 1, 3, 4, 5, 6, 7, 8, 9, 10, 11
T_START_INT, T_STOP_INT, T_INT_ST, T_CANCEL = 15, 16, 17, 21
T_CTRL, T_INT = 100, 103
DEDO = bytes([0x09, 0x22, 0xA1, 0x02, 0x09, 0x42, 0x15, 0x00, 0x25, 0x01, 0x75, 0x01, 0x95, 0x01, 0x81, 0x02,
              0x09, 0x32, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, 0x75, 0x08, 0x09, 0x51, 0x95, 0x01, 0x25, 0x0A, 0x81, 0x02,
              0x05, 0x01, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x01, 0x09, 0x30, 0x81, 0x02, 0x09, 0x31, 0x81, 0x02, 0x05, 0x0D, 0xC0])
REPDESC = (bytes([0x05, 0x0D, 0x09, 0x04, 0xA1, 0x01, 0x85, 0x01]) + DEDO + DEDO +
           bytes([0x05, 0x0D, 0x09, 0x54, 0x25, 0x7F, 0x95, 0x01, 0x75, 0x08, 0x81, 0x02,
                  0x85, 0x02, 0x09, 0x55, 0x25, 0x0A, 0xB1, 0x02, 0xC0,
                  0x09, 0x0E, 0xA1, 0x01, 0x85, 0x03, 0x09, 0x23, 0xA1, 0x02, 0x09, 0x52, 0x09, 0x53, 0x15, 0x00, 0x25, 0x0A, 0x75, 0x08, 0x95, 0x02, 0xB1, 0x02, 0xC0, 0xC0,
                  0x05, 0x01, 0x09, 0x02, 0xA1, 0x01, 0x85, 0x04, 0x09, 0x01, 0xA1, 0x00, 0x05, 0x09, 0x19, 0x01, 0x29, 0x02, 0x15, 0x00, 0x25, 0x01,
                  0x95, 0x02, 0x75, 0x01, 0x81, 0x02, 0x95, 0x06, 0x81, 0x03, 0x05, 0x01, 0x09, 0x30, 0x09, 0x31, 0x26, 0xFF, 0x7F, 0x75, 0x10, 0x95, 0x02, 0x81, 0x02, 0xC0, 0xC0]))
VID, PID = 0x1FD2, 0x8102
DEV = bytes([18, 1, 0x00, 0x02, 0, 0, 0, 64]) + struct.pack('<HHH', VID, PID, 0x0100) + bytes([0, 0, 0, 1])
CFG = (bytes([9, 2, 34, 0, 1, 1, 0, 0xA0, 50, 9, 4, 0, 0, 1, 3, 0, 0, 0]) + bytes([9, 0x21, 0x11, 0x01, 0, 1, 0x22]) + struct.pack('<H', len(REPDESC)) +
       bytes([7, 5, 0x81, 3, 64, 0, 1]))

class Tactil:
    def __init__(s, ancho, alto):
        s.ancho, s.alto = ancho, alto
        s.lock = threading.RLock(); s.sock = None; s.ids64 = False; s.int_on = False; s.intq = []; s.vivo = True
        s.modo = None; s.log = []; s.desc_pedido = False
    def escucha(s):
        s.srv = socket.socket(); s.srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.srv.bind(('127.0.0.1', 0)); s.srv.listen(1)
        threading.Thread(target=s._acepta, daemon=True).start()
        return s.srv.getsockname()[1]
    def _acepta(s):
        s.sock, _ = s.srv.accept(); s.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        s._manda(T_HELLO, b'soma-tactil-falso'.ljust(64, b'\0') + struct.pack('<I', (1 << 1) | (1 << 4) | (1 << 5) | (1 << 6)), 0)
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
        s._manda(T_IFINFO, struct.pack('<I', 1) + bytes([0] + [0] * 31) + bytes([3] + [0] * 31) + bytes([0] + [0] * 31) + bytes([0] + [0] * 31), 0)
        typ = [255] * 32; itv = [0] * 32; mps = [0] * 32
        for idx, t, i, m in ((0, 0, 0, 64), (16, 0, 0, 64), (17, 3, 1, 64)): typ[idx] = t; itv[idx] = i; mps[idx] = m
        s._manda(T_EPINFO, bytes(typ) + bytes(itv) + bytes(32) + struct.pack('<32H', *mps), 0)
        s._manda(T_CONNECT, struct.pack('<BBBBHHH', 1, 0, 0, 0, VID, PID, 0x0100), 0)
    def _paquete(s, typ, pid, body):
        if typ == T_HELLO:
            caps = struct.unpack_from('<I', body, 64)[0] if len(body) >= 68 else 0
            s.ids64 = bool(caps & (1 << 5))
        elif typ in (T_SETCFG, T_GETCFG): s._manda(T_CFGST, bytes([0, 1]), pid)
        elif typ in (T_SETALT, T_GETALT): s._manda(T_ALTST, bytes([0, body[0], 0]), pid)
        elif typ == T_START_INT: s.int_on = True; s._manda(T_INT_ST, bytes([0, body[0]]), pid); s._vacia()
        elif typ == T_STOP_INT: s.int_on = False; s._manda(T_INT_ST, bytes([0, body[0]]), pid)
        elif typ == T_CTRL: s._control(pid, body)
    def _control(s, pid, body):
        ep, req, rt, st, val, idx, ln = struct.unpack_from('<BBBBHHH', body, 0)
        data = body[10:]; resp = b''; status = 0
        if rt == 0x80 and req == 6:
            t = val >> 8
            resp = DEV if t == 1 else CFG if t == 2 else bytes([4, 3, 0x09, 0x04]) if t == 3 and (val & 0xFF) == 0 else b''
            if not resp: status = 4
        elif rt == 0x81 and req == 6 and (val >> 8) == 0x22: resp = REPDESC; s.desc_pedido = True
        elif rt == 0xA1 and req == 1 and val == 0x0302: resp = bytes([2, 2])            # GET_REPORT: Contact Count Maximum
        elif rt == 0x21 and req == 9 and (val >> 8) == 3:                                  # SET_REPORT feature
            s.log.append(('set_report', val & 0xFF, bytes(data).hex()))
            if (val & 0xFF) == 3 and len(data) >= 2: s.modo = data[1]
        elif rt == 0x21 and req in (0x0A, 0x0B): pass                                     # SET_IDLE / SET_PROTOCOL
        elif rt in (0x00, 0x01, 0x02): pass
        else: status = 4
        resp = resp[:ln]
        s._manda(T_CTRL, struct.pack('<BBBBHHH', ep, req, rt, status, val, idx, len(resp) if rt & 0x80 else ln) + resp, pid)
    def _vacia(s):
        while s.int_on and s.intq:
            d = s.intq.pop(0); s._manda(T_INT, struct.pack('<BBH', 0x81, 0, len(d)) + d, 0)
    # ---------------------------------------------------------------- gestos (pixeles de pantalla)
    def _informe(s, dedos, cuenta):
        r = bytearray(14); r[0] = 1
        for k, (cid, tip, x, y) in enumerate(dedos[:2]):
            X = int(x * 32767 / (s.ancho - 1)); Y = int(y * 32767 / (s.alto - 1))
            r[1 + k * 6:7 + k * 6] = bytes([tip | (tip << 1), cid]) + struct.pack('<HH', X, Y)
        r[13] = cuenta
        with s.lock: s.intq.append(bytes(r)); s._vacia()
    def marco(s, dedos):          # dedos: [(id, x, y)]; vacio = se levantan
        if not dedos: s._informe([], 0); return
        s._informe([(c, 1, x, y) for c, x, y in dedos], len(dedos))
    def toque(s, x, y):
        s.marco([(1, x, y)]); time.sleep(0.05); s.marco([(1, x, y)]); time.sleep(0.05); s.marco([])
    def arrastra(s, x0, y0, x1, y1, pasos=10):
        for k in range(pasos + 1):
            s.marco([(2, x0 + (x1 - x0) * k // pasos, y0 + (y1 - y0) * k // pasos)]); time.sleep(0.03)
        s.marco([])
    def mantiene(s, x, y, seg=1.0):
        t = time.time()
        while time.time() - t < seg: s.marco([(3, x, y)]); time.sleep(0.1)
        s.marco([])
    def dos_dedos(s, x, y0, y1, pasos=10):
        for k in range(pasos + 1):
            y = y0 + (y1 - y0) * k // pasos; s.marco([(4, x, y), (5, x + 80, y)]); time.sleep(0.03)
        s.marco([])
