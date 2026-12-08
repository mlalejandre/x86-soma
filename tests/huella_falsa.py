#!/usr/bin/env python3
"""SOMA_619_HUELLA: un lector de huellas de mentira para QEMU (usbredir): solo los descriptores del Synaptics 06cb:009a del T480s
(clase de fabricante, un extremo bulk de entrada y otro de salida y uno de interrupcion). No contesta a nada mas: sirve para ver
que SOMA lo reconoce y no le manda nada. Usa el transporte de tests/tactil_falso.py."""
import struct
from tactil_falso import Tactil, T_IFINFO, T_EPINFO, T_CONNECT, T_CTRL

DEV = bytes([18, 1, 0x00, 0x02, 0xFF, 0x10, 0xFF, 8]) + struct.pack('<HHH', 0x06CB, 0x009A, 0x0164) + bytes([0, 0, 1, 1])
CFG = bytes([9, 2, 39, 0, 1, 1, 0, 0xA0, 50, 9, 4, 0, 0, 3, 0xFF, 0, 0, 0,
             7, 5, 0x01, 2, 64, 0, 0, 7, 5, 0x81, 2, 64, 0, 0, 7, 5, 0x83, 3, 8, 0, 4])

class Huella(Tactil):
    def __init__(s): super().__init__(1, 1); s.pedidos = []
    def _conecta(s):
        s._manda(T_IFINFO, struct.pack('<I', 1) + bytes([0] + [0] * 31) + bytes([0xFF] + [0] * 31) + bytes([0] + [0] * 31) + bytes([0] + [0] * 31), 0)
        typ = [255] * 32; itv = [0] * 32; mps = [0] * 32
        for idx, t, i, m in ((0, 0, 0, 8), (16, 0, 0, 8), (1, 2, 0, 64), (17, 2, 0, 64), (19, 3, 4, 8)): typ[idx] = t; itv[idx] = i; mps[idx] = m
        s._manda(T_EPINFO, bytes(typ) + bytes(itv) + bytes(32) + struct.pack('<32H', *mps), 0)
        s._manda(T_CONNECT, struct.pack('<BBBBHHH', 1, 0xFF, 0x10, 0xFF, 0x06CB, 0x009A, 0x0164), 0)
    def _control(s, pid, body):
        ep, req, rt, st, val, idx, ln = struct.unpack_from('<BBBBHHH', body, 0)
        resp = b''; status = 0
        if rt == 0x80 and req == 6:
            t = val >> 8
            resp = DEV if t == 1 else CFG if t == 2 else bytes([4, 3, 0x09, 0x04]) if t == 3 and (val & 0xFF) == 0 else b''
            if not resp: status = 4
        elif rt in (0x00, 0x01, 0x02): pass
        else: status = 4; s.pedidos.append((rt, req, val))
        resp = resp[:ln]
        s._manda(T_CTRL, struct.pack('<BBBBHHH', ep, req, rt, status, val, idx, len(resp) if rt & 0x80 else ln) + resp, pid)
