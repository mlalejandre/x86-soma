#!/bin/sh
# SOMA_753_SESION: deja lista una maquina de trabajo nueva (la de una sesion de Claude: Ubuntu 24.04 x86_64, root) para compilar,
# probar y comprobar SOMA como GitHub. Se puede repetir: lo que ya esta, no se vuelve a instalar.
#
#   sh tools/prepara_sesion.sh            instala y comprueba (unos 3 minutos la primera vez)
#   sh tools/prepara_sesion.sh --compila  ademas compila x86_64 y aarch64 con -Werror (unos 8 minutos)
#
# Instala: QEMU de x86_64 y de ARM (las pruebas en QEMU), grub y xorriso (la ISO), el compilador cruzado de aarch64, clang con sus
# bibliotecas de ASan (make ci con clang), los compiladores de GitHub (gcc 12 y gcc 15, tools/compiladores_github.sh) y ntfs-3g
# (SOMA_799_SESION_NTFS: test_ntfsw_428 no se omite sin sus herramientas: falla).
set -e
cd "$(dirname "$0")/.."

PAQ="qemu-system-x86 qemu-system-arm qemu-efi-aarch64 grub-pc-bin grub-efi-amd64-bin grub-common xorriso mtools
     gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu clang libclang-rt-18-dev nasm python3-pil ntfs-3g"   # SOMA_799_SESION_NTFS: ntfs-3g, para test_ntfsw_428
FALTAN=""
for p in $PAQ; do
    dpkg -s "$p" >/dev/null 2>&1 || FALTAN="$FALTAN $p"
done
if [ -n "$FALTAN" ]; then
    echo "== instalando:$FALTAN"
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q $FALTAN >/dev/null 2>&1 || {
        apt-get update -q >/dev/null 2>&1; DEBIAN_FRONTEND=noninteractive apt-get install -y -q $FALTAN >/dev/null; }
else
    echo "== paquetes: ya estan todos"
fi

if [ ! -x /opt/soma-cc/gcc15/bin/gcc ] || [ ! -x /opt/soma-cc/gcc12/bin/gcc ]; then
    echo "== compiladores de GitHub (gcc 12 y gcc 15)"
    sh tools/compiladores_github.sh
else
    echo "== compiladores de GitHub: ya estan en /opt/soma-cc"
fi

# SOMA_757_CI_MAC_ENLAZA: zig (compila y enlaza las pruebas como en el Mac de GitHub: tools/mac_check.py, dentro de github_check)
if python3 -c "import ziglang" >/dev/null 2>&1; then
    echo "== zig (pruebas como en macOS): ya esta"
else
    echo "== instalando zig (pruebas como en macOS)"
    pip install -q --break-system-packages ziglang >/dev/null 2>&1 || pip install -q ziglang >/dev/null 2>&1 || true
fi

echo "== comprobacion"
MAL=0
python3 -c "import ziglang" >/dev/null 2>&1 && echo "   bien  zig (macOS)" || { echo "   FALTA zig (pip install ziglang)"; MAL=1; }
for h in make gcc python3 qemu-system-x86_64 qemu-system-aarch64 grub-mkrescue xorriso aarch64-linux-gnu-gcc clang mkntfs ntfscat ntfsfix ntfsresize; do   # SOMA_799_SESION_NTFS
    if command -v "$h" >/dev/null 2>&1; then echo "   bien  $h"; else echo "   FALTA $h"; MAL=1; fi
done
ls /usr/lib/llvm-*/lib/clang/*/lib/linux/libclang_rt.asan-x86_64.a >/dev/null 2>&1 && echo "   bien  ASan de clang" || { echo "   FALTA ASan de clang"; MAL=1; }
git fetch -q origin 2>/dev/null && echo "   bien  GitHub ($(git rev-parse --short origin/main): $(git log -1 --format=%s origin/main | cut -c1-60))" \
    || echo "   aviso no puedo hablar con GitHub (git fetch)"

if [ "$1" = "--compila" ]; then
    echo "== compilando x86_64 y aarch64 con -Werror"
    make -j"$(nproc)" ARCH=x86_64 WERROR=1 >/tmp/prepara_x86.log 2>&1 && echo "   bien  x86_64" || { echo "   FALLA x86_64 (/tmp/prepara_x86.log)"; MAL=1; }
    make -j"$(nproc)" ARCH=aarch64 WERROR=1 >/tmp/prepara_arm.log 2>&1 && echo "   bien  aarch64" || { echo "   FALLA aarch64 (/tmp/prepara_arm.log)"; MAL=1; }
fi
[ "$MAL" = 0 ] && echo "listo: maquina preparada" || { echo "hay cosas que faltan (arriba)"; exit 1; }
