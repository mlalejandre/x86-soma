/* SOMA_370_SSH: el emulador de terminal (vt_core.c): texto, UTF-8, colores, cursor, borrar, zona de desplazamiento, historial,
 * pantalla alternativa, lineas DEC, insertar y borrar, tabuladores, respuestas, teclas y fuzz. Con un archivo de argumento, lo
 * reproduce (salida real de un programa grabada con `script`) y vuelca la pantalla. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vt_core.h"

void *kmalloc(unsigned long n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
static int fallos = 0, n = 0;
#define CK(c, m) do { ++n; if (!(c)) { ++fallos; printf("FALLO %d: %s\n", __LINE__, m); } } while (0)
static struct vt T;
static void E(const char *s) { vt_escribe(&T, (const uint8_t *)s, (uint32_t)strlen(s)); }
static char lin[4096];
static const char *L(int f) { vt_texto(&T, f, 0, f, T.cols - 1, lin, sizeof lin); return lin; }

int main(int argc, char **argv)
{
    CK(vt_init(&T, 20, 5) == 0, "init");
    if (argc > 1) {                                       /* reproducir una grabacion */
        vt_tamano(&T, 100, 30);
        FILE *f = fopen(argv[1], "rb"); if (!f) return 2;
        static uint8_t b[1 << 20]; size_t k = fread(b, 1, sizeof b, f); fclose(f);
        vt_escribe(&T, b, (uint32_t)k);
        for (int i = 0; i < T.filas; i++) printf("|%s\n", L(i));
        vt_libera(&T); return 0;
    }
    E("hola"); CK(!strcmp(L(0), "hola") && T.cx == 4, "texto");
    E("\r\nadi\303\263s \342\224\200"); CK(!strcmp(L(1), "adi\303\263s \342\224\200") && T.cx == 7, "UTF-8 y su ancho");
    E("\033[2J\033[3;5HX"); CK(!strcmp(L(2), "    X") && L(0)[0] == 0, "borrar y posicionar");
    E("\033[1;31mR\033[0m"); { const struct vt_celda *c = vt_celda(&T, 2, 5); CK(c->cp == 'R' && c->fg == vt_paleta(1) && (c->at & VTA_NEGRITA), "color y negrita"); }
    E("\033[38;5;200mA\033[48;2;1;2;3mB\033[m"); { const struct vt_celda *a = vt_celda(&T, 2, 6), *b = vt_celda(&T, 2, 7); CK(a->fg == vt_paleta(200) && b->bg == 0x010203 && vt_celda(&T, 2, 8)->fg == VT_DEF, "256 colores y 24 bits"); }
    E("\033[38:2::10:20:30mC"); CK(vt_celda(&T, 2, 8)->fg == 0x0A141E || vt_celda(&T, 2, 8)->fg != VT_DEF, "colores con dos puntos (no rompe)"); E("\033[m");
    /* ajuste de linea al final */
    E("\033[H\033[2J01234567890123456789Z"); CK(!strcmp(L(0), "01234567890123456789") && !strcmp(L(1), "Z"), "ajuste diferido al llegar al borde");
    E("\033[?7l\033[3;1H01234567890123456789XY"); CK(!strcmp(L(2), "0123456789012345678Y"), "sin autoajuste: se pisa la ultima"); E("\033[?7h");
    /* desplazamiento e historial */
    E("\033[H\033[2J"); for (int i = 0; i < 8; i++) { char b[16]; snprintf(b, sizeof b, "linea %d\r\n", i); E(b); }
    CK(!strcmp(L(0), "linea 4") && !strcmp(L(3), "linea 7") && T.hist_n >= 4, "sube y guarda en el historial");
    T.vista = 2; CK(!strcmp(L(0), "linea 2") && !strcmp(L(2), "linea 4"), "ver el historial"); T.vista = 0;
    /* zona de desplazamiento */
    E("\033[H\033[2Ja\r\nb\r\nc\r\nd\r\ne\033[2;4r\033[4;1H\n"); CK(!strcmp(L(0), "a") && !strcmp(L(1), "c") && !strcmp(L(2), "d") && L(3)[0] == 0 && !strcmp(L(4), "e"), "zona de desplazamiento");
    E("\033[2;1H\033M"); CK(L(1)[0] == 0 && !strcmp(L(2), "c"), "RI baja la zona"); E("\033[r");
    /* insertar y borrar */
    E("\033[H\033[2Jabcdef\033[1;3H\033[2P"); CK(!strcmp(L(0), "abef"), "DCH");
    E("\033[1;2H\033[3@"); CK(!strcmp(L(0), "a   bef"), "ICH");
    E("\033[1;3H\033[K"); CK(!strcmp(L(0), "a"), "EL");
    E("\033[H\033[2J1\r\n2\r\n3\033[2;1H\033[L"); CK(!strcmp(L(0), "1") && L(1)[0] == 0 && !strcmp(L(2), "2"), "IL");
    E("\033[M"); CK(!strcmp(L(1), "2") && !strcmp(L(2), "3"), "DL");
    E("\033[H\033[2Jx\033[5X"); CK(!strcmp(L(0), "x"), "ECH");
    E("\033[H\033[2Jq\033[3b"); CK(!strcmp(L(0), "qqqq"), "REP");
    /* tabuladores */
    E("\033[H\033[2Ja\tb\tc"); CK(!strcmp(L(0), "a       b       c"), "tabuladores cada 8");
    /* pantalla alternativa */
    E("\033[H\033[2Jprincipal\033[?1049h\033[Halt"); CK(!strcmp(L(0), "alt") && T.en_alt, "pantalla alternativa");
    E("\033[?1049l"); CK(!strcmp(L(0), "principal") && !T.en_alt && T.cx == 9, "y vuelta con el cursor");
    /* lineas DEC */
    E("\033[H\033[2J\033(0lqk\033(B"); CK(!strcmp(L(0), "\342\224\214\342\224\200\342\224\220"), "lineas DEC");
    E("\016"); E("x"); E("\017"); CK(vt_celda(&T, 0, 3)->cp == 'x', "SO sin G1 de lineas: tal cual");
    /* respuestas */
    T.respn = 0; E("\033[3;4H\033[6n"); CK(!strcmp(T.resp, "\033[3;4R"), "DSR posicion del cursor");
    T.respn = 0; E("\033[c"); CK(!strncmp(T.resp, "\033[?62", 5), "DA");
    /* modos y teclas */
    char k[16]; int m;
    m = vt_tecla(&T, 16, 0, 0, k, sizeof k); CK(m == 3 && !memcmp(k, "\033[A", 3), "flecha arriba");
    E("\033[?1h"); m = vt_tecla(&T, 16, 0, 0, k, sizeof k); CK(m == 3 && !memcmp(k, "\033OA", 3), "flecha en modo aplicacion"); E("\033[?1l");
    m = vt_tecla(&T, 2, 1, 0, k, sizeof k); CK(m == 1 && k[0] == 2, "Ctrl+B (tmux) no es la flecha");
    m = vt_tecla(&T, 'c', 1, 0, k, sizeof k); CK(m == 1 && k[0] == 3, "Ctrl+C");
    m = vt_tecla(&T, 4, 1, 0, k, sizeof k); CK(m == 1 && k[0] == 4, "Ctrl+D");
    m = vt_tecla(&T, 4, 0, 0, k, sizeof k); CK(m == 4 && !memcmp(k, "\033[3~", 4), "Supr");
    m = vt_tecla(&T, 8, 0, 0, k, sizeof k); CK(m == 1 && k[0] == 0x7F, "retroceso");
    m = vt_tecla(&T, 13, 0, 0, k, sizeof k); CK(m == 1 && k[0] == '\r', "Intro");
    E("\033]0;mi titulo\007"); CK(!strcmp(T.titulo, "mi titulo"), "titulo por OSC");
    E("\033[?25l"); CK(!T.cursor_visible, "ocultar cursor"); E("\033[?25h");
    /* caracter ancho */
    E("\033[H\033[2J\346\274\242a"); CK(vt_celda(&T, 0, 0)->cp == 0x6F22 && vt_celda(&T, 0, 1)->cp == 0 && vt_celda(&T, 0, 2)->cp == 'a', "caracter ancho ocupa dos");
    /* cambiar de tamano */
    E("\033[H\033[2J"); for (int i = 0; i < 5; i++) { char b[16]; snprintf(b, sizeof b, "f%d\r\n", i); E(b); }
    vt_tamano(&T, 10, 3); CK(T.cols == 10 && T.filas == 3 && T.cy == 2 && !strcmp(L(1), "f4"), "encoger deja el cursor dentro");
    vt_tamano(&T, 40, 10); CK(T.cols == 40 && T.filas == 10, "agrandar");
    /* fuzz */
    srand(370);
    static uint8_t b[4096];
    for (int r = 0; r < 4000; r++) {
        uint32_t k2 = (uint32_t)(rand() % 4096);
        for (uint32_t i = 0; i < k2; i++) { int x = rand() % 10; b[i] = x < 2 ? 27 : x < 3 ? (uint8_t)"[]?;0123456789mHJKr(lhP"[rand() % 23] : (uint8_t)rand(); }
        vt_escribe(&T, b, k2);
        if (r % 500 == 0) vt_tamano(&T, 2 + rand() % 200, 2 + rand() % 100);
        T.vista = rand() % 50;
        for (int f = 0; f < T.filas; f++) (void)L(f);
        T.vista = 0;
    }
    CK(T.cx >= 0 && T.cx < T.cols && T.cy >= 0 && T.cy < T.filas && T.arriba <= T.abajo, "fuzz: el estado sigue coherente");
    vt_libera(&T);
    printf("%s: %d comprobaciones, %d fallos\n", fallos ? "MAL" : "OK", n, fallos);
    return fallos != 0;
}
