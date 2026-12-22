#!/usr/bin/env python3
"""SOMA_1000_HTTP2: hace src/apps/web_hpack.h (la tabla fija de cabeceras y el codigo de Huffman de la RFC 7541). Uso: python3 tools/hpack_h.py   (pip install hpack)"""
import os
from hpack.huffman_constants import REQUEST_CODES as C, REQUEST_CODES_LENGTH as L
from hpack.table import HeaderTable
o = ["/* hecho con tools/hpack_h.py: tablas de la RFC 7541 (HPACK) */", "static const char *const HP_FIJA[61][2] = {"]
o += ['    { "%s", "%s" },' % (a.decode(), b.decode()) for a, b in HeaderTable.STATIC_TABLE]
o += ["};", "static const uint32_t HP_COD[257] = { " + ", ".join("0x%x" % c for c in C) + " };", "static const uint8_t HP_LAR[257] = { " + ", ".join(map(str, L)) + " };"]
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "src", "apps", "web_hpack.h"), "w").write("\n".join(o) + "\n")
