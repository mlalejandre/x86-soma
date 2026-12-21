/* SOMA_932_RECIENTES: prueba del anfitrion de la lista de Recientes del cuadro de abrir y guardar (src/ui/selector_logica.h):
 * lo ultimo usado va primero, no se repite (sin mirar mayusculas), caben 12 y sale el mas antiguo, quitar, leer y escribir el
 * archivo (lineas vacias, relativas, con control o demasiado largas no entran), nombre y carpeta de una ruta; y 100 000 archivos
 * al azar que no rompen nada ni dejan entrar una ruta no valida (con ASan/UBSan). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/ui/selector_logica.h"

static int fallos, n;
#define CK(c, ...) do { n++; if (!(c)) { fallos++; if (fallos < 40) { printf("  FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)

int main(void)
{
    static struct sel_rec l; memset(&l, 0, sizeof l);
    sel_rec_usa(&l, "/usuario/Documentos/a.txt");
    sel_rec_usa(&l, "/usuario/Documentos/b.txt");
    CK(l.n == 2 && !strcmp(l.r[0], "/usuario/Documentos/b.txt"), "el ultimo, primero");
    sel_rec_usa(&l, "/USUARIO/documentos/A.TXT");
    CK(l.n == 2 && !strcmp(l.r[0], "/USUARIO/documentos/A.TXT") && !strcmp(l.r[1], "/usuario/Documentos/b.txt"), "repetido: sube, sin duplicar");
    sel_rec_usa(&l, "relativa.txt"); sel_rec_usa(&l, ""); sel_rec_usa(&l, 0); sel_rec_usa(&l, "/usuario/carpeta/"); sel_rec_usa(&l, "/");
    CK(l.n == 2, "lo que no es una ruta de archivo no entra (%d)", l.n);
    { char r[SEL_RUTA_MAX + 10]; memset(r, 'a', sizeof r); r[0] = '/'; r[sizeof r - 1] = 0; sel_rec_usa(&l, r); CK(l.n == 2, "demasiado larga"); }
    { char r[40] = "/usuario/a\tb.txt"; sel_rec_usa(&l, r); CK(l.n == 2, "con un caracter de control"); }
    for (int i = 0; i < 20; ++i) { char r[64]; snprintf(r, sizeof r, "/usuario/x/%02d.txt", i); sel_rec_usa(&l, r); }
    CK(l.n == SEL_REC_MAX && !strcmp(l.r[0], "/usuario/x/19.txt") && !strcmp(l.r[SEL_REC_MAX - 1], "/usuario/x/08.txt"), "caben 12: sale el mas antiguo");
    sel_rec_usa(&l, "/usuario/x/10.txt");
    CK(l.n == SEL_REC_MAX && !strcmp(l.r[0], "/usuario/x/10.txt") && !strcmp(l.r[1], "/usuario/x/19.txt") && !strcmp(l.r[SEL_REC_MAX - 1], "/usuario/x/08.txt"), "uno del medio sube sin perder a nadie");
    sel_rec_quita(&l, "/usuario/x/19.txt");
    CK(l.n == SEL_REC_MAX - 1 && !strcmp(l.r[1], "/usuario/x/18.txt"), "quitar");
    sel_rec_quita(&l, "/no/esta"); CK(l.n == SEL_REC_MAX - 1, "quitar lo que no esta");

    /* leer y escribir */
    char b[SEL_REC_MAX * (SEL_RUTA_MAX + 1) + 1];
    uint32_t len = sel_rec_escribe(&l, b, sizeof b);
    static struct sel_rec m; sel_rec_lee(&m, b, len);
    CK(m.n == l.n, "lo escrito se lee igual (%d/%d)", m.n, l.n);
    for (int i = 0; i < l.n && i < m.n; ++i) CK(!strcmp(m.r[i], l.r[i]), "linea %d", i);
    const char *t = "/usuario/a.txt\r\n\n\nrelativa\n/usuario/a.txt\n/usuario/b\x01.txt\n/usb/sda1/c.wav\n/usuario/d/\n";
    sel_rec_lee(&m, t, (uint32_t)strlen(t));
    CK(m.n == 2 && !strcmp(m.r[0], "/usuario/a.txt") && !strcmp(m.r[1], "/usb/sda1/c.wav"), "al leer: CRLF, vacias, relativas, repetidas, control y carpetas fuera (%d)", m.n);
    { char small[20]; uint32_t k = sel_rec_escribe(&l, small, sizeof small); CK(k < sizeof small, "no se sale del bufer"); }

    /* nombre y carpeta */
    char c[SEL_RUTA_MAX];
    CK(!strcmp(sel_rec_nombre("/usuario/Audio/grab_3.wav"), "grab_3.wav"), "nombre");
    sel_rec_carpeta("/usuario/Audio/grab_3.wav", c, sizeof c); CK(!strcmp(c, "/usuario/Audio"), "carpeta: %s", c);
    sel_rec_carpeta("/a.txt", c, sizeof c); CK(!strcmp(c, "/"), "carpeta de la raiz: %s", c);

    /* al azar */
    srand(932);
    static char z[6000];
    for (int it = 0; it < 100000; ++it) {
        int L = rand() % (int)sizeof z;
        for (int i = 0; i < L; ++i) { int r = rand() % 10; z[i] = r < 2 ? '\n' : r < 4 ? '/' : r < 5 ? (char)(rand() % 256) : (char)('a' + rand() % 26); }
        sel_rec_lee(&m, z, (uint32_t)L);
        CK(m.n >= 0 && m.n <= SEL_REC_MAX, "n en rango");
        for (int i = 0; i < m.n; ++i) {
            uint32_t k = sel_len(m.r[i]);
            CK(k < SEL_RUTA_MAX && sel_rec_valida(m.r[i], k), "solo rutas validas");
            for (int j = 0; j < i; ++j) CK(!sel_igual_ci(m.r[i], m.r[j]), "sin repetidas");
        }
        if (m.n && (it & 7) == 0) { sel_rec_usa(&m, m.r[m.n - 1]); sel_rec_quita(&m, m.r[0]); CK(m.n <= SEL_REC_MAX, "usar y quitar"); }
        if (fallos > 30) break;
    }
    printf("test_selector_932: %d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
