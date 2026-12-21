/* SOMA_762_MOTOR_ARCHIVOS: el motor de copiar y mover (src/apps/fop.c) sobre un sistema de archivos en memoria con dos volumenes
 * (/a y /b), una carpeta de solo lectura (/ro) y fallos a proposito: sin espacio, cancelar a medias, conflictos y carpetas. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "fop.h"

static int ok_n, fallos_n;
#define CK(c, ...) do { if (c) ok_n++; else { fallos_n++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define NMAX 2048
struct nodo { char ruta[1100]; int usado, dir; unsigned char *d; uint32_t n; };
static struct nodo fs[NMAX];
static long reservas;                     /* reservas sin liberar */
static uint64_t espacio = (uint64_t)-1;   /* bytes que caben en /b */
static int renombres, escrituras;
static int cancela_tras = -1;             /* cancelar tras tantas escrituras */
static struct fop_trabajo *actual;
/* SOMA_941_REEMPLAZO_SEGURO: fallos a proposito en una ruta concreta */
static const char *falla_escribe_en;      /* escribir en esta ruta falla a partir de la escritura falla_tras (0 = la primera) */
static int falla_tras, escritas_en, falla_veces = 1;   /* cuantas escrituras fallan (luego vuelven a ir) */
static const char *falla_renombra_a;      /* renombrar a esta ruta falla una vez */

static struct nodo *busca(const char *r) { for (int i = 0; i < NMAX; i++) if (fs[i].usado && !strcmp(fs[i].ruta, r)) return &fs[i]; return 0; }
static int vol(const char *r) { return !strncmp(r, "/a", 2) ? 1 : !strncmp(r, "/b", 2) ? 2 : 3; }
static void padre(const char *r, char *p) { strcpy(p, r); char *s = strrchr(p, '/'); if (s == p) p[1] = 0; else if (s) *s = 0; }
static uint64_t usado_b(void) { uint64_t t = 0; for (int i = 0; i < NMAX; i++) if (fs[i].usado && vol(fs[i].ruta) == 2) t += fs[i].n; return t; }
static struct nodo *nuevo(const char *r, int dir)
{
    for (int i = 0; i < NMAX; i++) if (!fs[i].usado) { memset(&fs[i], 0, sizeof fs[i]); fs[i].usado = 1; fs[i].dir = dir; strcpy(fs[i].ruta, r); return &fs[i]; }
    return 0;
}
static void borra_nodo(struct nodo *x) { free(x->d); x->d = 0; x->usado = 0; }
static void limpia(void) { for (int i = 0; i < NMAX; i++) if (fs[i].usado) borra_nodo(&fs[i]); espacio = (uint64_t)-1; renombres = escrituras = 0; cancela_tras = -1; falla_escribe_en = falla_renombra_a = 0; falla_tras = escritas_en = 0; falla_veces = 1; }
static void mkd(const char *r) { nuevo(r, 1); }
static void mkf(const char *r, const char *txt) { struct nodo *x = nuevo(r, 0); x->n = (uint32_t)strlen(txt); x->d = malloc(x->n + 1); memcpy(x->d, txt, x->n); }
static void mkf_n(const char *r, uint32_t n, unsigned semilla)
{
    struct nodo *x = nuevo(r, 0); x->n = n; x->d = malloc(n ? n : 1);
    for (uint32_t i = 0; i < n; i++) x->d[i] = (unsigned char)((i * 2654435761u + semilla) >> 13);
}
static int es(const char *r, const char *txt) { struct nodo *x = busca(r); return x && !x->dir && x->n == strlen(txt) && !memcmp(x->d, txt, x->n); }
static int iguales(const char *a, const char *b) { struct nodo *x = busca(a), *y = busca(b); return x && y && !x->dir && x->n == y->n && !memcmp(x->d, y->d, x->n); }
static int cuantos(const char *pre) { int k = 0; size_t l = strlen(pre); for (int i = 0; i < NMAX; i++) if (fs[i].usado && !strncmp(fs[i].ruta, pre, l)) k++; return k; }
static int hay_tmp(void) { for (int i = 0; i < NMAX; i++) if (fs[i].usado && (strstr(fs[i].ruta, ".soma-tmp") || strstr(fs[i].ruta, ".soma-viejo"))) return 1; return 0; }

static void *o_reserva(void *c, uint32_t n) { (void)c; reservas++; return malloc(n); }
static void o_libera(void *c, void *p) { (void)c; if (p) { reservas--; free(p); } }
static int o_info(void *c, const char *r, uint64_t *t, int *d) { (void)c; struct nodo *x = busca(r); if (!x) return -1; *t = x->n; *d = x->dir; return 0; }
static int o_lista(void *c, const char *dir, char *out, uint32_t max)
{
    (void)c; struct nodo *x = busca(dir); if (!x || !x->dir) return -1;
    uint32_t p = 0; size_t l = strlen(dir);
    for (int i = 0; i < NMAX; i++) {
        if (!fs[i].usado || strncmp(fs[i].ruta, dir, l) || fs[i].ruta[l] != '/' || strchr(fs[i].ruta + l + 1, '/')) continue;
        uint32_t n = (uint32_t)strlen(fs[i].ruta + l + 1) + 1;
        if (p + n <= max) memcpy(out + p, fs[i].ruta + l + 1, n);
        p += n;
    }
    return (int)p;
}
static int o_lee(void *c, const char *r, uint64_t off, void *buf, uint32_t n)
{
    (void)c; struct nodo *x = busca(r); if (!x || x->dir) return -1;
    if (off >= x->n) return 0;
    if (n > x->n - off) n = (uint32_t)(x->n - off);
    memcpy(buf, x->d + off, n); return (int)n;
}
static int cedidas, total_mal;
static void o_cede(void *c) { (void)c; cedidas++; }
static int o_escribe(void *c, const char *r, uint64_t off, const void *buf, uint32_t n, uint64_t total, int fin)
{
    (void)c; (void)fin; (void)total; char p[1100]; padre(r, p);
    struct nodo *pd = busca(p); if (!pd || !pd->dir || !strncmp(r, "/ro", 3)) return -1;
    if (++escrituras == cancela_tras && actual) actual->cancelar = 1;
    if (falla_escribe_en && !strcmp(r, falla_escribe_en) && escritas_en++ >= falla_tras && falla_veces > 0) { falla_veces--; return -1; }
    if (vol(r) == 2 && usado_b() + n > espacio) return -1;
    struct nodo *x = busca(r);
    if (off == 0) { if (x && x->dir) return -1; if (!x) x = nuevo(r, 0); free(x->d); x->d = 0; x->n = 0; }
    if (!x || off != x->n) return -1;
    x->d = realloc(x->d, x->n + n + 1); memcpy(x->d + x->n, buf, n); x->n += n;
    if (fin && x->n != total) total_mal++;
    return (int)n;
}
static int o_mkdir(void *c, const char *r) { (void)c; char p[1100]; padre(r, p); struct nodo *pd = busca(p); if (!pd || !pd->dir || busca(r) || !strncmp(r, "/ro", 3)) return -1; mkd(r); return 0; }
static int o_borra(void *c, const char *r, int dir)
{
    (void)c; struct nodo *x = busca(r); if (!x || x->dir != dir || !strncmp(r, "/ro", 3)) return -1;
    if (dir) { size_t l = strlen(r); for (int i = 0; i < NMAX; i++) if (fs[i].usado && !strncmp(fs[i].ruta, r, l) && fs[i].ruta[l] == '/') return -1; }
    borra_nodo(x); return 0;
}
static int o_renombra(void *c, const char *de, const char *a)
{
    (void)c; if (vol(de) != vol(a) || vol(a) == 3 || busca(a) || !busca(de)) return -1;   /* SOMA_941: fuera de /a y /b no se renombra (como RamFS) */
    if (falla_renombra_a && !strcmp(a, falla_renombra_a)) { falla_renombra_a = 0; return -1; }
    char dd[1100], aa[1100]; strcpy(dd, de); strcpy(aa, a); size_t l = strlen(dd);
    for (int i = 0; i < NMAX; i++) if (fs[i].usado && !strncmp(fs[i].ruta, dd, l) && (fs[i].ruta[l] == '/' || !fs[i].ruta[l])) {
        char t[1100]; snprintf(t, sizeof t, "%s%s", aa, fs[i].ruta + l); strcpy(fs[i].ruta, t);
    }
    renombres++; return 0;
}
static int o_mismo(void *c, const char *a, const char *b) { (void)c; return vol(a) == vol(b) && vol(a) != 3; }
static int o_escribible(void *c, const char *r) { (void)c; return strncmp(r, "/ro", 3) != 0; }
static const struct fop_ops OPS = { 0, o_reserva, o_libera, o_info, o_lista, o_lee, o_escribe, o_mkdir, o_borra, o_renombra, o_mismo, o_escribible, o_cede };

static char v_rutas[32][128]; static int n_vistos, tope_vistos = 100;
static int encontrado_f(void *c, const char *r, int d, uint64_t t) { (void)c; (void)d; (void)t; if (n_vistos < 32) snprintf(v_rutas[n_vistos], 128, "%s", r); n_vistos++; return n_vistos >= tope_vistos; }
static int visto(const char *r) { for (int i = 0; i < n_vistos && i < 32; i++) if (!strcmp(v_rutas[i], r)) return 1; return 0; }
static int respuesta, preguntas;
static int pregunta(struct fop_trabajo *t, const char *r, int d) { (void)t; (void)r; (void)d; preguntas++; return respuesta; }

static int haz(int modo, const char *de, const char *a, struct fop_trabajo *t)
{
    static const char *f[8]; f[0] = de;
    memset(t, 0, sizeof *t);
    t->o = &OPS; t->modo = modo; t->fuentes = f; t->nf = 1; t->destino = a; t->pregunta = pregunta; t->trozo = 4096;
    actual = t; preguntas = 0;
    int r = fop_haz(t);
    actual = 0;
    return r;
}
static int haz_n(int modo, const char **f, int n, const char *a, struct fop_trabajo *t)
{
    memset(t, 0, sizeof *t);
    t->o = &OPS; t->modo = modo; t->fuentes = f; t->nf = n; t->destino = a; t->pregunta = pregunta; t->trozo = 4096;
    actual = t; preguntas = 0;
    int r = fop_haz(t);
    actual = 0;
    return r;
}

static void base(void)
{
    limpia();
    mkd("/a"); mkd("/b"); mkd("/ro");
    mkd("/a/Docs"); mkf("/a/Docs/nota.txt", "hola"); mkf("/a/Docs/lista.txt", "uno dos");
    mkd("/a/Docs/Sub"); mkf("/a/Docs/Sub/hondo.txt", "muy abajo"); mkd("/a/Docs/Sub/Vacia");
    mkf_n("/a/Docs/Sub/grande.bin", 1000000, 7);
    mkf("/a/Docs/vacio.txt", "");
    mkd("/ro/Fotos"); mkf("/ro/Fotos/f.jpg", "jpeg");
}

int main(void)
{
    struct fop_trabajo t; int r;

    /* utilidades */
    CK(fop_dentro("/a/b", "/a") && fop_dentro("/a", "/a") && !fop_dentro("/ab", "/a") && fop_dentro("/x", "/") && !fop_dentro("/a", "/a/b"), "fop_dentro");
    CK(!strcmp(fop_base("/a/b/c.txt"), "c.txt") && !strcmp(fop_base("/a/b/"), "b/") && !strcmp(fop_base("x"), "x"), "fop_base");

    /* 1. copiar un archivo a otra carpeta y entre volumenes */
    base();
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "hola") && es("/a/Docs/nota.txt", "hola"), "copiar un archivo: %d", r);
    CK(t.arch_tot == 1 && t.arch_hechos == 1 && t.bytes_tot == 4 && t.bytes_hechos == 4 && t.fase == 2, "progreso de un archivo");
    CK(!strcmp(t.primero, "/b/nota.txt"), "primero: %s", t.primero);
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 2. pegar en la misma carpeta: (copia), (copia 2); y copiar una copia no apila */
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/a/Docs", &t);
    CK(r == FOP_BIEN && es("/a/Docs/nota (copia).txt", "hola"), "misma carpeta: (copia)");
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/a/Docs", &t);
    CK(r == FOP_BIEN && es("/a/Docs/nota (copia 2).txt", "hola"), "misma carpeta: (copia 2)");
    r = haz(FOP_COPIAR, "/a/Docs/nota (copia).txt", "/a/Docs", &t);
    CK(r == FOP_BIEN && es("/a/Docs/nota (copia 3).txt", "hola") && !busca("/a/Docs/nota (copia) (copia).txt"), "copia de una copia: (copia 3)");
    r = haz(FOP_COPIAR, "/a/Docs/Sub", "/a/Docs", &t);
    CK(r == FOP_BIEN && es("/a/Docs/Sub (copia)/hondo.txt", "muy abajo") && iguales("/a/Docs/Sub (copia)/grande.bin", "/a/Docs/Sub/grande.bin"), "carpeta en su misma carpeta");
    char nl[FOP_RUTA];
    CK(fop_nombre_libre(&OPS, "/a/Docs", ".oculto", 0, nl, sizeof nl) == 0 && !strcmp(nl, "/a/Docs/.oculto (copia)"), "punto inicial no es extension: %s", nl);
    CK(fop_nombre_libre(&OPS, "/a", "Docs", 1, nl, sizeof nl) == 0 && !strcmp(nl, "/a/Docs (copia)"), "carpeta: %s", nl);
    CK(fop_nombre_libre(&OPS, "/a", "v1.2.tar", 0, nl, sizeof nl) == 0 && !strcmp(nl, "/a/v1.2 (copia).tar"), "ultima extension: %s", nl);
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 3. copiar una carpeta entera entre volumenes, por trozos */
    base();
    r = haz(FOP_COPIAR, "/a/Docs", "/b", &t);
    CK(r == FOP_BIEN, "copiar carpeta: %d (%s)", r, t.error);
    CK(es("/b/Docs/nota.txt", "hola") && es("/b/Docs/lista.txt", "uno dos") && es("/b/Docs/Sub/hondo.txt", "muy abajo") && es("/b/Docs/vacio.txt", ""), "todo copiado");
    CK(iguales("/b/Docs/Sub/grande.bin", "/a/Docs/Sub/grande.bin") && busca("/b/Docs/Sub/Vacia") && busca("/b/Docs/Sub/Vacia")->dir, "el grande igual y la carpeta vacia");
    CK(cuantos("/a/Docs") == cuantos("/b/Docs"), "mismo numero de elementos");
    CK(t.arch_tot == 8 && t.arch_hechos == 8 && t.bytes_tot == 4 + 7 + 9 + 1000000 && t.bytes_hechos == t.bytes_tot, "progreso: %u/%u %llu/%llu",
       t.arch_hechos, t.arch_tot, (unsigned long long)t.bytes_hechos, (unsigned long long)t.bytes_tot);
    CK(escrituras > 200 && cedidas > 200, "por trozos (%d escrituras, %d cedidas)", escrituras, cedidas);
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 4. mover en el mismo volumen = renombrar */
    base(); mkd("/a/Otra");
    r = haz(FOP_MOVER, "/a/Docs", "/a/Otra", &t);
    CK(r == FOP_BIEN && renombres == 1 && escrituras == 0 && es("/a/Otra/Docs/Sub/hondo.txt", "muy abajo") && !busca("/a/Docs"), "mover = renombrar (%d)", renombres);
    CK(t.arch_tot == 1 && t.arch_hechos == 1, "mover rapido: no cuenta lo de dentro");

    /* 5. mover entre volumenes = copiar y borrar */
    base();
    r = haz(FOP_MOVER, "/a/Docs", "/b", &t);
    CK(r == FOP_BIEN && !busca("/a/Docs") && cuantos("/a/Docs") == 0 && es("/b/Docs/Sub/hondo.txt", "muy abajo") && busca("/b/Docs/Sub/Vacia"), "mover entre volumenes");
    CK(t.sin_borrar == 0 && reservas == 0, "todo borrado del origen, sin fugas");

    /* 6. una carpeta no va dentro de si misma */
    base();
    r = haz(FOP_COPIAR, "/a/Docs", "/a/Docs", &t);
    CK(r == FOP_E_DENTRO && strstr(t.error, "dentro de s"), "dentro de si misma: %d", r);
    r = haz(FOP_MOVER, "/a/Docs", "/a/Docs/Sub", &t);
    CK(r == FOP_E_DENTRO && busca("/a/Docs/Sub/hondo.txt") && !busca("/a/Docs/Sub/Docs"), "mover a una subcarpeta suya: %d", r);
    r = haz(FOP_MOVER, "/a/Docs/Sub", "/a/Docs", &t);
    CK(r == FOP_BIEN && busca("/a/Docs/Sub/hondo.txt") && renombres == 0 && escrituras == 0, "mover a su misma carpeta no hace nada");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 7. conflictos */
    base(); mkf("/b/nota.txt", "vieja");
    respuesta = FOP_D_SALTAR;
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "vieja") && t.saltados == 1 && preguntas == 1, "saltar");
    respuesta = FOP_D_AMBOS;
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "vieja") && es("/b/nota (copia).txt", "hola") && !strcmp(t.primero, "/b/nota (copia).txt"), "conservar los dos: %s", t.primero);
    respuesta = FOP_D_REEMPLAZAR;
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "hola") && !hay_tmp(), "reemplazar (sin temporales)");
    mkf("/b/lista.txt", "x"); mkf("/b/vacio.txt", "y"); mkf("/b/nota.txt.bak", "z");
    const char *tres[] = { "/a/Docs/nota.txt", "/a/Docs/lista.txt", "/a/Docs/vacio.txt" };
    respuesta = FOP_D_REEMPLAZAR | FOP_D_TODOS;
    r = haz_n(FOP_COPIAR, tres, 3, "/b", &t);
    CK(r == FOP_BIEN && preguntas == 1 && es("/b/lista.txt", "uno dos") && es("/b/vacio.txt", "") && es("/b/nota.txt.bak", "z"), "lo mismo para todos: %d preguntas", preguntas);
    respuesta = FOP_D_CANCELAR;
    mkf("/b/otra.txt", "o");
    const char *dos[] = { "/a/Docs/nota.txt", "/a/Docs/Sub/hondo.txt" };
    r = haz_n(FOP_COPIAR, dos, 2, "/b", &t);
    CK(r == FOP_E_CANCELADO && !busca("/b/hondo.txt"), "cancelar en la pregunta para todo");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 8. reemplazar moviendo en el mismo volumen */
    base(); mkd("/a/Dest"); mkf("/a/Dest/nota.txt", "vieja");
    respuesta = FOP_D_REEMPLAZAR;
    r = haz(FOP_MOVER, "/a/Docs/nota.txt", "/a/Dest", &t);
    CK(r == FOP_BIEN && es("/a/Dest/nota.txt", "hola") && !busca("/a/Docs/nota.txt") && !hay_tmp() && escrituras == 0, "mover encima en el mismo volumen");

    /* 9. juntar carpetas: solo preguntan los archivos repetidos */
    base(); mkd("/b/Docs"); mkf("/b/Docs/nota.txt", "vieja"); mkf("/b/Docs/mio.txt", "mio"); mkd("/b/Docs/Sub");
    respuesta = FOP_D_SALTAR;
    r = haz(FOP_COPIAR, "/a/Docs", "/b", &t);
    CK(r == FOP_BIEN && preguntas == 1 && es("/b/Docs/nota.txt", "vieja") && es("/b/Docs/mio.txt", "mio") && es("/b/Docs/Sub/hondo.txt", "muy abajo")
       && es("/b/Docs/lista.txt", "uno dos"), "juntar carpetas (%d preguntas)", preguntas);
    base(); mkd("/b/Docs"); mkf("/b/Docs/nota.txt", "vieja");
    r = haz(FOP_MOVER, "/a/Docs", "/b", &t);
    CK(r == FOP_BIEN && t.saltados == 1 && busca("/a/Docs") && es("/a/Docs/nota.txt", "hola") && !busca("/a/Docs/lista.txt") && es("/b/Docs/lista.txt", "uno dos"),
       "mover juntando: lo saltado se queda en el origen (y su carpeta)");

    /* 10. un archivo y una carpeta con el mismo nombre: nunca se reemplaza uno por otro */
    base(); mkd("/b/nota.txt");
    respuesta = FOP_D_REEMPLAZAR;
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && busca("/b/nota.txt")->dir && es("/b/nota (copia).txt", "hola"), "archivo contra carpeta: otro nombre");
    base(); mkf("/b/Docs", "soy un archivo");
    r = haz(FOP_COPIAR, "/a/Docs", "/b", &t);
    CK(r == FOP_BIEN && es("/b/Docs", "soy un archivo") && es("/b/Docs (copia)/nota.txt", "hola"), "carpeta contra archivo: otro nombre");

    /* 11. sin espacio: falla ese archivo, siguen los demas y no queda nada a medias */
    base(); espacio = 500000;
    r = haz(FOP_COPIAR, "/a/Docs", "/b", &t);
    CK(r == FOP_E_ALGUNOS && t.fallos == 1 && !busca("/b/Docs/Sub/grande.bin") && es("/b/Docs/Sub/hondo.txt", "muy abajo") && es("/b/Docs/nota.txt", "hola"),
       "sin espacio: %d fallos r=%d err=%s grande=%d", t.fallos, r, t.error, busca("/b/Docs/Sub/grande.bin") ? (int)busca("/b/Docs/Sub/grande.bin")->n : -1);
    CK(strstr(t.error, "sin espacio") && strstr(t.error, "grande.bin"), "el error lo dice: %s", t.error);
    base(); espacio = 500000;
    r = haz(FOP_MOVER, "/a/Docs", "/b", &t);
    CK(r == FOP_E_ALGUNOS && busca("/a/Docs/Sub/grande.bin") && !busca("/a/Docs/nota.txt") && busca("/a/Docs/Sub") && !busca("/b/Docs/Sub/grande.bin"),
       "mover sin espacio: el que falla se queda en el origen");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 12. cancelar a mitad de un archivo grande */
    base(); cancela_tras = 30;
    r = haz(FOP_COPIAR, "/a/Docs/Sub/grande.bin", "/b", &t);
    CK(r == FOP_E_CANCELADO && !busca("/b/grande.bin") && t.bytes_hechos < t.bytes_tot, "cancelar: sin archivo a medias");
    base(); cancela_tras = 30; mkf("/b/grande.bin", "vieja");
    respuesta = FOP_D_REEMPLAZAR;
    r = haz(FOP_COPIAR, "/a/Docs/Sub/grande.bin", "/b", &t);
    CK(r == FOP_E_CANCELADO && es("/b/grande.bin", "vieja") && !hay_tmp(), "cancelar al reemplazar: el viejo sigue");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 13. destinos y origenes raros */
    base();
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/ro/Fotos", &t);
    CK(r == FOP_E_DESTINO && strstr(t.error, "solo lectura"), "destino de solo lectura: %d", r);
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b/noexiste", &t);
    CK(r == FOP_E_DESTINO, "destino que no existe");
    r = haz(FOP_COPIAR, "/a/Docs/fantasma.txt", "/b", &t);
    CK(r == FOP_E_ALGUNOS && t.fallos == 1 && strstr(t.error, "fantasma"), "origen que ya no esta");
    r = haz(FOP_MOVER, "/ro/Fotos", "/b", &t);
    CK(r == FOP_BIEN && es("/b/Fotos/f.jpg", "jpeg") && busca("/ro/Fotos/f.jpg") && t.sin_borrar >= 1, "mover desde solo lectura: copia y avisa (%u)", t.sin_borrar);
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 14. carpetas muy hondas: se para sin romper nada */
    base();
    char hondo[1100] = "/a/H";
    mkd(hondo);
    for (int i = 0; i < FOP_PROF + 3; i++) { strcat(hondo, "/h"); mkd(hondo); }
    mkf("/a/H/h/f.txt", "f");
    r = haz(FOP_COPIAR, "/a/H", "/b", &t);
    CK(r == FOP_E_ALGUNOS && es("/b/H/h/f.txt", "f") && t.fallos >= 1, "demasiado hondo: copia lo que puede");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    /* 15. varias fuentes a la vez */
    base();
    const char *va[] = { "/a/Docs/nota.txt", "/a/Docs/Sub", "/ro/Fotos/f.jpg" };
    r = haz_n(FOP_COPIAR, va, 3, "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "hola") && iguales("/b/Sub/grande.bin", "/a/Docs/Sub/grande.bin") && es("/b/f.jpg", "jpeg"), "varias fuentes");
    CK(t.arch_hechos == t.arch_tot && t.arch_tot == 1 + 4 + 1, "progreso de varias: %u/%u", t.arch_hechos, t.arch_tot);

    CK(total_mal == 0, "el tamano final se anuncia bien (%d)", total_mal);

    /* 16. SOMA_767_BUSCAR: buscar en subcarpetas, sin mayusculas ni tildes, sin mirar dentro de las carpetas con punto */
    CK(fop_contiene("Canci\303\263n de Mar\303\255a.mp3", "cancion") && fop_contiene("CANCI\303\223N", "ci\303\263n") && fop_contiene("abc", ""), "tildes y mayusculas");
    CK(!fop_contiene("hola", "holas") && !fop_contiene("", "a") && fop_contiene("a\303\261o", "ano") && fop_contiene("ma\303\221ana", "mana"), "las enes y lo que no esta");
    base(); mkd("/a/Docs/.oculta"); mkf("/a/Docs/.oculta/nota.txt", "x"); mkf("/a/Docs/Sub/Notas viejas.TXT", "y");
    {
        volatile int cancela = 0; volatile uint32_t carp = 0;
        n_vistos = 0;
        r = fop_busca(&OPS, "/a/Docs/", "nota", encontrado_f, 0, &cancela, &carp);
        CK(r == 0 && n_vistos == 2 && carp == 3, "busca: %d encontrados en %u carpetas (Docs, Sub y Vacia)", n_vistos, (unsigned)carp);
        CK(visto("/a/Docs/nota.txt") && visto("/a/Docs/Sub/Notas viejas.TXT") && !visto("/a/Docs/.oculta/nota.txt"), "los de las carpetas con punto no");
        n_vistos = 0; tope_vistos = 1;
        r = fop_busca(&OPS, "/a", "t", encontrado_f, 0, &cancela, &carp);
        CK(r == 0 && n_vistos == 1, "parar al primero");
        n_vistos = 0; tope_vistos = 100; cancela = 1;
        r = fop_busca(&OPS, "/a", "t", encontrado_f, 0, &cancela, &carp);
        CK(r == FOP_E_CANCELADO && n_vistos == 0, "cancelar");
        CK(reservas == 0, "sin fugas (%ld)", reservas);
    }
    /* 17. SOMA_941_REEMPLAZO_SEGURO: reemplazar nunca pierde el original. /c no sabe renombrar (como RamFS y los pendrives FAT) */
    respuesta = FOP_D_REEMPLAZAR;
    base(); mkd("/c"); mkf("/c/nota.txt", "vieja");
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/c", &t);
    CK(r == FOP_BIEN && es("/c/nota.txt", "hola") && !hay_tmp() && cuantos("/c/") == 1, "reemplazar donde no se renombra: %d %s", r, t.error);
    base(); mkd("/c"); mkf("/c/nota.txt", "vieja"); falla_escribe_en = "/c/nota.txt"; falla_veces = 1000;
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/c", &t);
    CK(r == FOP_E_ALGUNOS && t.fallos == 1 && !busca("/c/nota.txt") && es("/c/.~nota.txt.soma-viejo", "vieja") && strstr(t.error, "el original esta en .~nota.txt.soma-viejo"),
       "sin poder escribir el destino ni devolverlo: el original queda aparte y se dice donde (%s)", t.error);
    base(); mkd("/c"); mkf("/c/grande.bin", "vieja"); falla_escribe_en = "/c/grande.bin"; falla_tras = 3;
    r = haz(FOP_COPIAR, "/a/Docs/Sub/grande.bin", "/c", &t);
    CK(r == FOP_E_ALGUNOS && t.fallos == 1 && es("/c/grande.bin", "vieja") && !hay_tmp(), "falla a mitad del nuevo: vuelve el original (%s)", t.error);
    base(); mkd("/c"); mkf_n("/c/grande.bin", 300000, 3); mkf_n("/c/copia_vieja", 300000, 3); cancela_tras = 90;
    r = haz(FOP_COPIAR, "/a/Docs/Sub/grande.bin", "/c", &t);
    CK(r == FOP_E_CANCELADO && iguales("/c/grande.bin", "/c/copia_vieja") && !hay_tmp(), "cancelar a mitad donde no se renombra: el original vuelve entero");
    base(); mkd("/c"); mkf("/c/nota.txt", "vieja"); falla_escribe_en = "/c/.~nota.txt.soma-viejo";
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/c", &t);
    CK(r == FOP_E_ALGUNOS && es("/c/nota.txt", "vieja") && !hay_tmp() && strstr(t.error, "apartar una copia"), "sin sitio para la copia del original: no se toca (%s)", t.error);
    /* donde se renombra: el ultimo paso falla y el original sigue */
    base(); mkf("/b/nota.txt", "vieja"); falla_renombra_a = "/b/nota.txt";
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_E_ALGUNOS && es("/b/nota.txt", "vieja") && !hay_tmp(), "falla el renombrado final: el original sigue (%s)", t.error);
    base(); mkf("/b/nota.txt", "vieja"); falla_renombra_a = "/b/.~nota.txt.soma-viejo";
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_E_ALGUNOS && es("/b/nota.txt", "vieja") && !hay_tmp(), "no se puede apartar el viejo: no se toca");
    /* un temporal que ya estaba (de otro, o de una vez que se corto) no se borra: se usa otro nombre */
    base(); mkf("/b/nota.txt", "vieja"); mkf("/b/.~nota.txt.soma-tmp", "ajeno"); mkf("/b/.~nota.txt.soma-viejo", "ajeno 2");
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/b", &t);
    CK(r == FOP_BIEN && es("/b/nota.txt", "hola") && es("/b/.~nota.txt.soma-tmp", "ajeno") && es("/b/.~nota.txt.soma-viejo", "ajeno 2") && cuantos("/b/") == 3,
       "los temporales ajenos siguen (%d en /b)", cuantos("/b/"));
    base(); mkd("/c"); mkf("/c/nota.txt", "vieja"); mkf("/c/.~nota.txt.soma-viejo", "ajeno");
    r = haz(FOP_COPIAR, "/a/Docs/nota.txt", "/c", &t);
    CK(r == FOP_BIEN && es("/c/nota.txt", "hola") && es("/c/.~nota.txt.soma-viejo", "ajeno") && cuantos("/c/") == 2, "y donde no se renombra");
    /* mover encima en el mismo volumen con el ultimo paso fallando */
    base(); mkd("/a/Dest"); mkf("/a/Dest/nota.txt", "vieja"); falla_renombra_a = "/a/Dest/nota.txt";
    r = haz(FOP_MOVER, "/a/Docs/nota.txt", "/a/Dest", &t);
    CK(r == FOP_E_ALGUNOS && es("/a/Dest/nota.txt", "vieja") && es("/a/Docs/nota.txt", "hola") && !hay_tmp(), "mover encima falla: los dos siguen");
    CK(reservas == 0, "sin fugas (%ld)", reservas);

    limpia();
    printf("test_fop_762: %d comprobaciones, %d fallos\n", ok_n + fallos_n, fallos_n);
    return fallos_n ? 1 : 0;
}
