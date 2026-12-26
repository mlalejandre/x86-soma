#!/usr/bin/env python3
"""SOMA_1210_PC_COMPLETA: SOMA PC a pantalla completa en QEMU: la misma prueba del raton que tests/prueba_somapc_vga_1206.py, sin escritorio alrededor, y
Alt+Intro para volver.   PC_DOS=dos.img python3 tests/prueba_somapc_completa_1210.py [CARPETA de capturas]"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import prueba_somapc_vga_1206
sys.exit(prueba_somapc_vga_1206.main(True))
