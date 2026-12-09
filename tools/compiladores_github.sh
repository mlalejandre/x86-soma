#!/bin/sh
# SOMA_645_GITHUB_ESTABLE: instala, sin tocar el compilador del sistema, los compiladores con los que se comprueba que GitHub no
# va a fallar (tools/github_check.py). Pensado para Ubuntu 24.04 x86_64 (la maquina de las comprobaciones de GitHub y la de las
# sesiones con Claude). Necesita root y acceso a archive.ubuntu.com.
#
#   gcc 12            el del contenedor Debian del Dockerfile (bookworm). Paquetes gcc-12/g++-12 de Ubuntu 24.04.
#   gcc 15 + binutils el de Ubuntu 26.04 (la comprobacion «aviso» de GitHub, y ubuntu-latest desde noviembre de 2026).
#                     Se bajan los .deb de Ubuntu 26.04 y se desempaquetan en $DEST (no se instalan): ejecutan con la glibc
#                     del sistema; si un dia piden una glibc mas nueva, este guion lo dice y github_check los da por ausentes.
#
#   sh tools/compiladores_github.sh            (deja $DEST/gcc12/bin y $DEST/gcc15/bin; DEST=/opt/soma-cc por defecto)
set -e
DEST=${DEST:-/opt/soma-cc}
SERIE=${SERIE:-resolute}        # Ubuntu 26.04
mkdir -p "$DEST"

echo "== gcc 12 (contenedor Debian)"
if ! command -v gcc-12 >/dev/null 2>&1; then
    DEBIAN_FRONTEND=noninteractive apt-get install -y -q gcc-12 g++-12 >/dev/null || { apt-get update -q >/dev/null; DEBIAN_FRONTEND=noninteractive apt-get install -y -q gcc-12 g++-12 >/dev/null; }
fi
mkdir -p "$DEST/gcc12/bin"
for p in gcc cc; do ln -sf "$(command -v gcc-12)" "$DEST/gcc12/bin/$p"; done
for p in g++ c++; do ln -sf "$(command -v g++-12)" "$DEST/gcc12/bin/$p"; done
"$DEST/gcc12/bin/gcc" --version | head -1

echo "== gcc 15 y binutils de Ubuntu 26.04 ($SERIE)"
T="$DEST/apt-$SERIE"; R="$DEST/gcc15/raiz"; B="$DEST/gcc15/bin"
mkdir -p "$T/lists/partial" "$T/debs" "$R" "$B"
echo "deb [trusted=yes] http://archive.ubuntu.com/ubuntu $SERIE main universe" > "$T/sources.list"
A="-o Dir::Etc::sourcelist=$T/sources.list -o Dir::Etc::sourceparts=- -o Dir::State::Lists=$T/lists -o Debug::NoLocking=1"
apt-get $A update -q >/dev/null
V=$(apt-cache $A show gcc-15 | sed -n 's/^Version: //p' | head -1)
echo "   gcc-15 $V"
PAQ="gcc-15 gcc-15-x86-64-linux-gnu cpp-15 cpp-15-x86-64-linux-gnu g++-15 g++-15-x86-64-linux-gnu gcc-15-base libgcc-15-dev
     libstdc++-15-dev libstdc++6 libgcc-s1 libisl23 libmpfr6 libmpc3 libasan8 libubsan1 libhwasan0 liblsan0 libtsan2 libgomp1
     libitm1 libatomic1 libquadmath0 libcc1-0 gcc-15-aarch64-linux-gnu cpp-15-aarch64-linux-gnu libgcc-15-dev-arm64-cross
     gcc-15-aarch64-linux-gnu-base binutils binutils-x86-64-linux-gnu binutils-aarch64-linux-gnu libbinutils libsframe2 libsframe3
     libctf0 libctf-nobfd0 libgprofng0 libjansson4 libzstd1"
cd "$T/debs"
for p in $PAQ; do apt-get $A download -q "$p" >/dev/null 2>&1 || true; done
for f in *.deb; do dpkg -x "$f" "$R"; done
LIBS="$R/usr/lib/x86_64-linux-gnu"
U="$R/usr"
mkdir -p "$U/aarch64-linux-gnu/bin"
envolver() {   # envolver <nombre> <binario>
    printf '#!/bin/sh\nLD_LIBRARY_PATH=%s${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH} exec %s "$@"\n' "$LIBS" "$2" > "$B/$1"; chmod +x "$B/$1"
}
envolver gcc "$U/bin/x86_64-linux-gnu-gcc-15"; envolver cc "$U/bin/x86_64-linux-gnu-gcc-15"
envolver g++ "$U/bin/x86_64-linux-gnu-g++-15"; envolver c++ "$U/bin/x86_64-linux-gnu-g++-15"
envolver aarch64-linux-gnu-gcc "$U/bin/aarch64-linux-gnu-gcc-15"
for t in as ld ld.bfd ar nm objcopy objdump readelf strip ranlib size; do
    [ -e "$U/bin/x86_64-linux-gnu-$t" ] && { envolver "$t" "$U/bin/x86_64-linux-gnu-$t"; envolver "x86_64-linux-gnu-$t" "$U/bin/x86_64-linux-gnu-$t"; }
    [ -e "$U/bin/aarch64-linux-gnu-$t" ] && envolver "aarch64-linux-gnu-$t" "$U/bin/aarch64-linux-gnu-$t"
done
ln -sf "$B/aarch64-linux-gnu-as" "$U/aarch64-linux-gnu/bin/as"
ln -sf "$B/aarch64-linux-gnu-ld" "$U/aarch64-linux-gnu/bin/ld"
echo 'int main(void){return 0;}' > "$T/t.c"
if PATH="$B:$PATH" gcc "$T/t.c" -o "$T/t" 2>"$T/err.txt" && "$T/t" && PATH="$B:$PATH" aarch64-linux-gnu-gcc -c "$T/t.c" -o "$T/t.o" 2>>"$T/err.txt"; then
    PATH="$B:$PATH" gcc --version | head -1; PATH="$B:$PATH" as --version | head -1
    echo "listo: $DEST/gcc12/bin y $DEST/gcc15/bin (tools/github_check.py los encuentra solos)"
else
    echo "AVISO: gcc 15 de $SERIE no funciona en este sistema (quiza pide una glibc mas nueva):"; head -3 "$T/err.txt"
    rm -rf "$B"; exit 1
fi
