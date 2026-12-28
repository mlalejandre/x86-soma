#!/bin/sh
# SOMA_1295_TRASPASO: compila el laboratorio de SOMA PC (tools/lab_pc.c) y hace un disquete de FreeDOS para el.
#   sh tools/lab_pc.sh [SALIDA]                                     compila; sin SALIDA, en build/lab_pc
#   sh tools/lab_pc.sh disquete FD.img KERNEL.SYS COMMAND.COM [mas archivos]   un disquete de arranque (nasm y mtools)
set -e
cd "$(dirname "$0")/.."
if [ "$1" = disquete ]; then
    f=$2; shift 2; t=$(mktemp -d); nasm -f bin -o "$t/a.bin" tests/asm/pc_arranque_1202.asm; rm -f "$f"; mformat -C -f 1440 -i "$f" -B "$t/a.bin" ::
    printf '@echo off\r\nprompt $p$g\r\nver\r\n' > "$t/AUTOEXEC.BAT"; printf 'files=20\r\nbuffers=20\r\n' > "$t/CONFIG.SYS"; mcopy -i "$f" "$@" "$t/AUTOEXEC.BAT" "$t/CONFIG.SYS" ::; rm -r "$t"; mdir -i "$f" ::; exit
fi
s=${1:-build/lab_pc}; mkdir -p "$(dirname "$s")"
A=src/apps
gcc -std=gnu11 -O2 -w -fwrapv -Isrc -Isrc/core -I$A -o "$s" tools/lab_pc.c $A/pc_comparte.c src/core/unidades.c src/core/exfat.c $A/pc_fat.c $A/pc_cpu.c $A/pc_fpu.c $A/pc_maq.c $A/pc_bios.c $A/pc_motor.c $A/pc_red.c \
    $A/pc_vga.c $A/pc_svga.c $A/pc_cirrus.c $A/pc_cd.c $A/pc_ide.c $A/pc_vudu.c $A/pc_raton.c $A/pc_son.c $A/pc_opl.c -lm
echo "$s"
