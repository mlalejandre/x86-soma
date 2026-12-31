#!/bin/sh
# SOMA_959_BANCO: compila el motor web de SOMA para esta maquina (build/banco/motor). Solo recompila lo que cambia.
#   sh tools/banco_web/motor.sh && build/banco/motor www/pagina.html -o /tmp/x.ppm
# SAN=1 lo compila con ASan y UBSan (build/banco_san/motor).
set -e
cd "$(dirname "$0")/../.."
D=build/banco; F="-O2 -g -fno-stack-protector"; L=; P="-DBANCO_PILA_KB=2048"
[ -n "$SAN" ] && { D=build/banco_san; P="-DBANCO_PILA_KB=65536 -DWDL_STACK=1048576u"; L=-Wl,--wrap=__asan_handle_no_return; F="-O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fwrapv -fno-sanitize=signed-integer-overflow,shift,nonnull-attribute"; }
[ -n "$ENTEROS" ] && { D=build/banco_ent; F="$F -DBANCO_ENT"; }    # ENTEROS=1 (SOMA_1113): lo que en el equipo va sin SSE, sin SSE (pintar, imagenes)
[ -n "$OBJP" ] && { D=build/banco_objp; F="$F -DOBJ_PRUEBA=1"; }    # OBJP=1 (SOMA_1344): con basura detras de los objetos y ambitos cortos
[ -n "$PILAS" ] && { D=build/banco_pila; F="$F -fno-omit-frame-pointer -fno-optimize-sibling-calls -DBANCO_PILAS"; }    # PILAS=1 (SOMA_1302): para tools/banco_web/parones.py: que hay dentro de cada paron
mkdir -p $D
L="$L -Wl,--wrap=wn_fetch"   # BANCO_CAMBIA=carpeta: lo que se llame igual que un archivo de ella sale de ella
CC=${HOST_CC:-gcc}
# SOMA_1305_SCROLL: como publica los fotogramas el proceso de la pagina, tal cual, para tools/banco_web/rueda.c
{ sed -n '/^static int s_mx = -1/,/^static int scan_flags(void);/p' src/user/websvc.c; sed -n '/^#include "..\/core\/web_anillo.h"/,/^\/\* SOMA_523_NAVEGADOR: DESPLAZAMIENTO EN MITAD/p' src/user/websvc.c | sed '1d;$d'; grep '^static int now_falta' src/user/websvc.c; } > $D/publica.new
cmp -s $D/publica.new $D/publica.inc || mv $D/publica.new $D/publica.inc
# SOMA_992_REAL: con OpenSSL en la maquina, el banco habla https
if echo "#include <openssl/ssl.h>" | $CC -E - >/dev/null 2>&1; then F="$F -DBANCO_TLS"; L="$L -lssl -lcrypto"; fi
INC="-Isrc -Isrc/core -Isrc/apps -Isrc/arch/x86_64 -Isrc/drivers -Isrc/fs -Isrc/lang -Isrc/ui -Isrc/net -Isrc/fonts -Isrc/icons -Isrc/user -Ithird_party/brotli/include"
{
  echo "D := $D"; echo "CC := $CC"
  echo "FL := $F -std=gnu11 -w -MMD -MP -fno-strict-aliasing -DSOMA_WEBSVC=1 -DSOMA_HILOS=1 -DWEB_HOST_TEST=1 -DBANCO_BROTLI -DSOMA_F64_HW=1 $P -DSOMA_WEB_ASYNC_IMAGES=0 -DSOMA_GL=1 $INC -I$D"
  printf 'O :='; for f in src/apps/web_page.c src/apps/nav_agente.c src/apps/web_html.c src/apps/web_css.c src/apps/web_layout.c src/apps/web_js_*.c src/apps/web_regex.c src/apps/web_font.c src/apps/web_net.c src/apps/web_inflate.c \
    src/apps/web_img.c src/apps/web_jpeg.c src/core/jpeg.c src/core/crypto.c src/apps/bmp_dec.c src/ui/soma_fonts.c src/apps/web_wfont.c src/apps/web_hcache.c src/apps/web_f64.c src/user/web_dl.c src/user/web_letras.c src/drivers/fb.c src/ui/gui_font.c src/user/gl/*.c tools/banco_web/motor.c tools/banco_web/rueda.c third_party/brotli/common/*.c third_party/brotli/dec/*.c; do
printf ' %s' "$D/$(echo $f | tr / _ | sed 's/\.c$/.o/')"; done; echo
  echo '$D/motor: $O'; printf '\t$(CC) $(FL) $^ %s -lpthread -lm -o $@\n' "$L"
  for f in src/apps/*.c src/core/crypto.c src/user/web_dl.c src/user/web_letras.c src/core/jpeg.c src/ui/soma_fonts.c src/ui/gui_font.c src/drivers/fb.c src/user/gl/*.c tools/banco_web/motor.c tools/banco_web/rueda.c third_party/brotli/common/*.c third_party/brotli/dec/*.c; do
    X=; case $f in third_party*) X="-Ithird_party/brotli/include";; */gl/vm8.c) X=-mavx2;; esac
    [ -n "$ENTEROS" ] && case $f in *web_js_*|*web_f64*|*/gl/*|*motor.c|*rueda.c) ;; *) X="$X -mgeneral-regs-only";; esac
    echo "\$D/$(echo $f | tr / _ | sed 's/\.c$/.o/'): $f"; printf '\t$(CC) $(FL) %s -c $< -o $@\n' "$X"; done
  echo '-include $(O:.o=.d)'
} > $D/mk
make --no-print-directory -s -j"$(getconf _NPROCESSORS_ONLN)" -f $D/mk $D/motor
