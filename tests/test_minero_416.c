/* SOMA_416_MINERO: pruebas de src/core/minero_img.c (imagen de disco con mapa) y de exfat_pwrite, en el anfitrion.
 *   test_minero_416            todo en memoria: limpia, con sectores malos e intermitentes, cortada y seguida (varias veces y
 *                              en cada fase), imagen que no cuadra con el mapa, mapa de otro disco, sin sitio, mapas rotos
 *   test_minero_416 img ORIGEN IMAGEN [malos a-b,c-d]   imagen de un archivo a otro (para compararla con dd y sha256sum) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "minero_img.h"
#include "exfat.h"

static int fallos;
#define OK(c, ...) do { if (!(c)) { fallos++; printf("MAL  %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint64_t semilla = 0x9E3779B97F4A7C15ULL;
static uint64_t azar(void) { semilla ^= semilla << 13; semilla ^= semilla >> 7; semilla ^= semilla << 17; return semilla; }
static void *al(uint32_t n) { return malloc(n ? n : 1); }

/* ---------------------------------------------------------------- el origen: un disco en memoria con sectores malos */
struct origen { uint8_t *d; uint64_t n; uint8_t *malo; uint8_t *flojo; uint64_t lecturas; };
static int o_lee(void *c, uint64_t lba, uint32_t n, void *b)
{
    struct origen *o = c; o->lecturas++;
    if (lba + n > o->n) return -1;
    for (uint32_t i = 0; i < n; i++) {
        if (o->malo[lba + i]) return -1;
        if (o->flojo[lba + i]) { o->flojo[lba + i]--; return -1; }    /* falla unas veces y luego se lee */
    }
    memcpy(b, o->d + lba * 512, (size_t)n * 512); return 0;
}
/* ---------------------------------------------------------------- el destino: la imagen y el mapa en memoria */
struct destino { uint8_t *img; uint64_t n, cap; char *mapa; int64_t mapa_n; uint64_t libre; int falla_anade; uint32_t guardados; };
static int64_t d_tam(void *u) { struct destino *d = u; return d->img ? (int64_t)d->n : -1; }
static int d_anade(void *u, const void *p, uint32_t n)
{
    struct destino *d = u;
    if (d->falla_anade && --d->falla_anade == 0) return -1;
    if (d->n + n > d->cap) { d->cap = (d->n + n) * 2; d->img = realloc(d->img, d->cap); }
    if (!d->img) d->img = malloc(d->cap = 1);
    memcpy(d->img + d->n, p, n); d->n += n; return 0;
}
static int d_escribe_en(void *u, uint64_t off, const void *p, uint32_t n) { struct destino *d = u; if (off + n > d->n || (off & 511) || (n & 511)) return -1; memcpy(d->img + off, p, n); return 0; }
static int64_t d_lee_img(void *u, uint64_t off, void *b, uint32_t n) { struct destino *d = u; if (off >= d->n) return 0; if (off + n > d->n) n = (uint32_t)(d->n - off); memcpy(b, d->img + off, n); return n; }
static int d_guarda(void *u, const char *t, uint32_t n) { struct destino *d = u; free(d->mapa); d->mapa = malloc(n + 1); memcpy(d->mapa, t, n); d->mapa[n] = 0; d->mapa_n = n; d->guardados++; return 0; }
static int d_lee_mapa(void *u, char *t, uint32_t cap) { struct destino *d = u; if (!d->mapa) return -1; if ((uint64_t)d->mapa_n > cap) return -1; memcpy(t, d->mapa, (size_t)d->mapa_n); return (int)d->mapa_n; }
static uint64_t d_libre(void *u) { struct destino *d = u; return d->libre ? (d->libre > d->n ? d->libre - d->n : 1) : 0; }

static void prepara(struct mi_trabajo *t, struct origen *o, struct destino *d, const char *ident)
{
    memset(t, 0, sizeof *t);
    t->lee = o_lee; t->ctx = o; t->sectores = o->n; snprintf(t->ident, sizeof t->ident, "%s", ident);
    t->u = d; t->tam = d_tam; t->anade = d_anade; t->escribe_en = d_escribe_en; t->lee_img = d_lee_img; t->guarda_mapa = d_guarda;
    t->lee_mapa = d_lee_mapa; t->libre = d_libre; t->alloc = al; t->free = free;
}
static struct origen *origen_nuevo(uint64_t n)
{
    struct origen *o = calloc(1, sizeof *o);
    o->n = n; o->d = malloc(n * 512); o->malo = calloc(n, 1); o->flojo = calloc(n, 1);
    for (uint64_t i = 0; i < n * 512; i += 8) { uint64_t v = azar(); memcpy(o->d + i, &v, 8); }
    return o;
}
static void origen_libra(struct origen *o) { free(o->d); free(o->malo); free(o->flojo); free(o); }
/* corre hasta el final (o hasta parar `cortar` pasos despues); devuelve lo ultimo de mi_paso */
static int corre(struct mi_trabajo *t, int cortar)
{
    for (int k = 0;; k++) {
        if (cortar >= 0 && k == cortar) t->cancelar = 1;
        int r = mi_paso(t);
        if (r) return r;
        if (k > 10000000) return -99;
    }
}
/* lo que deberia haber en la imagen: el origen con los malos a ceros */
static int compara(const struct origen *o, const struct destino *d, uint64_t *distintos)
{
    if (d->n != o->n * 512) return 0;
    uint64_t x = 0;
    for (uint64_t s = 0; s < o->n; s++) {
        static const uint8_t cero[512];
        const uint8_t *esp = o->malo[s] ? cero : o->d + s * 512;
        if (memcmp(esp, d->img + s * 512, 512)) x++;
    }
    *distintos = x; return x == 0;
}
static uint64_t ilegibles_en_mapa(const char *m)
{
    uint64_t tot = 0; const char *p = m;
    while ((p = strstr(p, "\nr ")) != NULL) { unsigned long long a, b; char e[16]; if (sscanf(p + 3, "%llu %llu %15s", &a, &b, e) == 3 && !strcmp(e, "ilegible")) tot += b; p++; }
    return tot;
}

static void limpia(void)
{
    struct origen *o = origen_nuevo(5000);                             /* no es multiplo de 2048 */
    struct destino d = { 0 }; struct mi_trabajo t;
    prepara(&t, o, &d, "prueba limpia");
    OK(mi_empieza(&t) == 0, "empieza");
    int r = corre(&t, -1);
    uint64_t x = 0;
    OK(r == 1, "termina (%d %s)", r, mi_error(r));
    OK(compara(o, &d, &x), "imagen igual (%llu distintos)", (unsigned long long)x);
    uint8_t h[32]; sha256(o->d, (size_t)o->n * 512, h);
    OK(!memcmp(h, t.sha, 32), "SHA-256 de la imagen");
    OK(t.sha_igual == 1, "comparada con lo leido: %d", t.sha_igual);
    OK(strstr(d.mapa, "fase 4") && strstr(d.mapa, "sha256 ") && strstr(d.mapa, " igual"), "mapa final:\n%s", d.mapa);
    /* empezar otra vez con el mapa terminado: no hace nada */
    struct mi_trabajo t2; prepara(&t2, o, &d, "prueba limpia");
    OK(mi_empieza(&t2) == 0 && t2.fase == MI_FASE_HECHA && mi_paso(&t2) == 1, "ya terminada");
    mi_libera(&t2); mi_libera(&t);
    /* el mapa de otro disco */
    struct mi_trabajo t3; prepara(&t3, o, &d, "otro disco");
    OK(mi_empieza(&t3) == MI_E_MAPA, "mapa de otro disco");
    mi_libera(&t3);
    /* una imagen con ese nombre y sin mapa */
    free(d.mapa); d.mapa = 0;
    struct mi_trabajo t4; prepara(&t4, o, &d, "prueba limpia");
    OK(mi_empieza(&t4) == MI_E_DESTINO, "imagen sin mapa");
    mi_libera(&t4);
    printf("  limpia: 5000 sectores, igual y con el mismo SHA-256 que el disco\n");
    free(d.img); free(d.mapa); origen_libra(o);
}

static void malos(void)
{
    struct origen *o = origen_nuevo(9000);
    uint64_t malos_esp = 0;
    const uint64_t m[][2] = { { 100, 2 }, { 2100, 11 }, { 4095, 3 }, { 8999, 1 }, { 6000, 200 } };
    for (unsigned i = 0; i < sizeof m / sizeof m[0]; i++) for (uint64_t s = m[i][0]; s < m[i][0] + m[i][1]; s++) { o->malo[s] = 1; malos_esp++; }
    o->flojo[3000] = 1; o->flojo[7001] = 2; o->flojo[7002] = 9;       /* 3000 sale a la segunda, 7001 en el rescate (2 intentos); 7002 no */
    malos_esp++;
    struct destino d = { 0 }; struct mi_trabajo t;
    prepara(&t, o, &d, "con malos");
    OK(mi_empieza(&t) == 0, "empieza");
    int r = corre(&t, -1);
    OK(r == 1, "termina (%d)", r);
    o->malo[7002] = 1;                                                   /* para comparar: el 7002 queda a ceros */
    uint64_t x = 0;
    OK(compara(o, &d, &x), "imagen: los buenos iguales y los malos a ceros (%llu distintos)", (unsigned long long)x);
    OK(t.ilegibles == malos_esp, "ilegibles %llu, esperados %llu", (unsigned long long)t.ilegibles, (unsigned long long)malos_esp);
    OK(ilegibles_en_mapa(d.mapa) == malos_esp, "en el mapa %llu", (unsigned long long)ilegibles_en_mapa(d.mapa));
    OK(t.sha_igual == -1, "con malos no se compara: %d", t.sha_igual);
    uint8_t h[32]; sha256(d.img, (size_t)d.n, h);
    OK(!memcmp(h, t.sha, 32), "SHA-256 de la imagen tal cual");
    OK(strstr(d.mapa, "r 6000 200 ilegible") != NULL, "rango 6000+200:\n%s", d.mapa);
    printf("  sectores malos: %llu ilegibles a ceros, los intermitentes rescatados, el mapa los lista\n", (unsigned long long)malos_esp);
    mi_libera(&t); free(d.img); free(d.mapa); origen_libra(o);
}

/* se corta en cualquier momento (en cada fase) y se sigue con un trabajo nuevo: al final, lo mismo que sin cortar */
static void cortes(void)
{
    int casos = 0;
    for (int ronda = 0; ronda < 40; ronda++) {
        struct origen *o = origen_nuevo(3000 + azar() % 9000);
        int con_malos = ronda % 2;
        if (con_malos) for (int k = 0; k < 6; k++) { uint64_t a = azar() % o->n, n = 1 + azar() % 300; for (uint64_t s = a; s < a + n && s < o->n; s++) o->malo[s] = 1; }
        struct destino d = { 0 };
        int r = 0, vueltas = 0;
        do {
            struct mi_trabajo t; prepara(&t, o, &d, "cortes");
            r = mi_empieza(&t);
            if (r) { OK(0, "ronda %d: empieza %d %s", ronda, r, mi_error(r)); mi_libera(&t); break; }
            if (vueltas) OK(t.seguida, "ronda %d: sigue", ronda);
            r = corre(&t, (int)(azar() % 12));
            mi_libera(&t); vueltas++; casos++;
            if (r == MI_E_CANCELA && ronda % 5 == 0 && d.img && d.n >= 512 * 4096 && strstr(d.mapa, "fase 1")) d.n -= 512 * 2048;   /* lo apuntado no llego a escribirse (no pasa, pero que no rompa) */
            if (r == MI_E_CANCELA && ronda % 7 == 3 && d.img) {           /* escrito y sin apuntar: la imagen va por delante del mapa */
                const char *f = strstr(d.mapa, "fase 1");
                if (f && d.n + 2048 * 512 <= o->n * 512) { uint8_t *b = malloc(2048 * 512); for (int s = 0; s < 2048; s++) { uint64_t lba = d.n / 512 + (uint64_t)s; if (o->malo[lba]) memset(b + s * 512, 0, 512); else memcpy(b + s * 512, o->d + lba * 512, 512); } d_anade(&d, b, 2048 * 512); free(b); }
            }
        } while (r == MI_E_CANCELA && vueltas < 200);
        OK(r == 1, "ronda %d: termina (%d)", ronda, r);
        uint64_t x = 0;
        OK(compara(o, &d, &x), "ronda %d: imagen (%llu distintos, %d vueltas)", ronda, (unsigned long long)x, vueltas);
        if (!con_malos && strstr(d.mapa, " distinto")) OK(0, "ronda %d: dice que no coincide\n%s", ronda, d.mapa);
        free(d.img); free(d.mapa); origen_libra(o);
    }
    printf("  cortada y seguida: 40 discos, %d arranques, siempre la misma imagen\n", casos);
}

static void sin_sitio(void)
{
    struct origen *o = origen_nuevo(6000);
    struct destino d = { 0 }; d.libre = 3000 * 512;
    struct mi_trabajo t; prepara(&t, o, &d, "sitio");
    OK(mi_empieza(&t) == 0, "empieza");
    int r = corre(&t, -1);
    OK(r == MI_E_SITIO, "sin sitio: %d", r);
    OK(d.n < 3000 * 512 && d.n % (512 * 2048) == 0, "para antes de llenarlo: %llu", (unsigned long long)d.n);
    mi_libera(&t);
    d.libre = 0;                                                        /* se hace sitio */
    prepara(&t, o, &d, "sitio");
    OK(mi_empieza(&t) == 0 && t.seguida, "sigue");
    r = corre(&t, -1);
    uint64_t x = 0;
    OK(r == 1 && compara(o, &d, &x) && t.sha_igual == 1, "termina igual (%d)", r);
    mi_libera(&t);
    /* el destino falla al escribir */
    struct destino e = { 0 }; e.falla_anade = 2;
    prepara(&t, o, &e, "falla");
    OK(mi_empieza(&t) == 0, "empieza");
    OK(corre(&t, -1) == MI_E_DESTINO, "destino que falla");
    mi_libera(&t);
    printf("  sin sitio: para a tiempo y sigue cuando lo hay; el destino que falla para con su error\n");
    free(d.img); free(d.mapa); free(e.img); free(e.mapa); origen_libra(o);
}

static void mapas_rotos(void)
{
    struct origen *o = origen_nuevo(4000);
    for (uint64_t s = 1000; s < 1010; s++) o->malo[s] = 1;
    struct destino d = { 0 }; struct mi_trabajo t; prepara(&t, o, &d, "roto");
    mi_empieza(&t); corre(&t, 1); mi_libera(&t);
    char *bueno = strdup(d.mapa); size_t n = strlen(bueno);
    int rechazados = 0;
    for (int k = 0; k < 3000; k++) {
        char *m = malloc(n + 8); memcpy(m, bueno, n + 1);
        int cambios = 1 + (int)(azar() % 4);
        for (int c = 0; c < cambios; c++) { size_t i = azar() % n; m[i] = (char)(azar() % 3 == 0 ? '\n' : azar() % 2 ? '0' + azar() % 10 : 32 + azar() % 95); }
        struct mi_trabajo x; prepara(&x, o, &d, "roto");
        x.alloc = al; x.free = free;
        int r = mi_mapa_lee(&x, m, (uint32_t)(azar() % (n + 1)));
        if (r) rechazados++;
        OK(x.nr <= MI_RANGOS_MAX + 64u, "rangos");
        for (uint32_t i = 0; i < x.nr; i++) OK(x.r[i].lba + x.r[i].n <= o->n, "rango fuera");
        free(x.r); free(m);
    }
    printf("  mapas estropeados: 3000 (%d rechazados), ninguno se sale del disco\n", rechazados);
    free(bueno); free(d.img); free(d.mapa); origen_libra(o);
}

/* ---------------------------------------------------------------- exfat_pwrite */
static uint8_t *disco; static uint64_t disco_sec;
static int rd_mem(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(b, disco + lba * 512, (size_t)n * 512); return 0; }
static int wr_mem(void *c, uint64_t lba, uint32_t n, const void *b) { (void)c; if (lba + n > disco_sec) return -1; memcpy(disco + lba * 512, b, (size_t)n * 512); return 0; }
static uint32_t ahora(void) { return (46u << 25) | (11u << 21) | (30u << 16); }
static void pwrite_exfat(void)
{
    disco_sec = 64 * 2048; disco = calloc(disco_sec, 512);
    struct exfat_io io = { rd_mem, wr_mem, 0, al, free, ahora };
    OK(exfat_format(&io, 0, disco_sec, "PRUEBA", 1234) == 0, "formatear");
    struct exfat_vol v; OK(exfat_mount(&v, &io, 0, disco_sec) == 0, "montar");
    /* un archivo seguido y otro troceado (dos que crecen a la vez) */
    uint8_t *a = malloc(40 * 4096), *b = malloc(40 * 4096);
    for (int i = 0; i < 40 * 4096; i++) { a[i] = (uint8_t)azar(); b[i] = (uint8_t)azar(); }
    OK(exfat_write(&v, "/seguido.img", a, 40 * 4096) == 0, "seguido");
    for (int k = 0; k < 40; k++) { OK(exfat_append(&v, "/t1.img", b + k * 4096, 4096) == 0, "t1"); OK(exfat_append(&v, "/t2.img", a + k * 4096, 4096) == 0, "t2"); }
    const char *f[3] = { "/seguido.img", "/t1.img", "/t2.img" };
    uint8_t *esp[3] = { malloc(40 * 4096), malloc(40 * 4096), malloc(40 * 4096) };
    memcpy(esp[0], a, 40 * 4096); memcpy(esp[1], b, 40 * 4096); memcpy(esp[2], a, 40 * 4096);
    uint8_t s[8192];
    for (int k = 0; k < 300; k++) {
        int i = (int)(azar() % 3); uint32_t off = (uint32_t)(azar() % (40 * 8)) * 512, len = (uint32_t)(1 + azar() % 16) * 512;
        if (off + len > 40 * 4096) len = 40 * 4096 - off;
        for (uint32_t j = 0; j < len; j++) s[j] = (uint8_t)azar();
        OK(exfat_pwrite(&v, f[i], off, s, len) == 0, "pwrite %s %u %u", f[i], off, len);
        memcpy(esp[i] + off, s, len);
    }
    OK(exfat_pwrite(&v, "/t1.img", 100, s, 512) == EXFAT_E_ARG, "sin alinear");
    OK(exfat_pwrite(&v, "/t1.img", 40 * 4096 - 512, s, 1024) == EXFAT_E_ARG, "pasado el final");
    OK(exfat_pwrite(&v, "/t1.img", 0, s, 100) == EXFAT_E_ARG, "medio sector, sin ser el ultimo");   /* SOMA_1230 */
    OK(exfat_pwrite(&v, "/no.img", 0, s, 512) == EXFAT_E_NOENT, "no existe");
    OK(exfat_pwrite(&v, "/", 0, s, 512) == EXFAT_E_ISDIR, "carpeta");
    exfat_umount(&v);
    OK(exfat_mount(&v, &io, 0, disco_sec) == 0, "montar otra vez");
    uint8_t *x = malloc(40 * 4096);
    for (int i = 0; i < 3; i++) {
        struct exfat_dirent e; OK(exfat_stat(&v, f[i], &e) == 0 && e.size == 40 * 4096, "tamano %s", f[i]);
        OK(exfat_read(&v, f[i], 0, x, 40 * 4096) == 40 * 4096 && !memcmp(x, esp[i], 40 * 4096), "contenido %s", f[i]);
    }
    exfat_umount(&v);
    printf("  exfat_pwrite: 300 escrituras en un archivo seguido y en dos troceados, iguales al volver a montar; errores\n");
    free(a); free(b); free(x); for (int i = 0; i < 3; i++) free(esp[i]); free(disco);
}

/* ---------------------------------------------------------------- de archivo a archivo (para el .py) */
static FILE *g_src; static uint64_t g_src_n;
static char g_malos[4096];
static int en_malos(uint64_t s)
{
    const char *p = g_malos;
    while (*p) { unsigned long long a, b; if (sscanf(p, "%llu-%llu", &a, &b) == 2 && s >= a && s <= b) return 1; p = strchr(p, ','); if (!p) break; p++; }
    return 0;
}
static int f_lee(void *c, uint64_t lba, uint32_t n, void *b) { (void)c; for (uint32_t i = 0; i < n; i++) if (en_malos(lba + i)) return -1; if (fseeko(g_src, (off_t)(lba * 512), SEEK_SET)) return -1; return fread(b, 512, n, g_src) == n ? 0 : -1; }
static const char *g_img, *g_mapa_ruta;
static int64_t f_tam(void *u) { (void)u; FILE *f = fopen(g_img, "rb"); if (!f) return -1; fseeko(f, 0, SEEK_END); int64_t n = ftello(f); fclose(f); return n; }
static int f_anade(void *u, const void *p, uint32_t n) { (void)u; FILE *f = fopen(g_img, "ab"); if (!f) return -1; int ok = fwrite(p, 1, n, f) == n; fclose(f); return ok ? 0 : -1; }
static int f_esc(void *u, uint64_t off, const void *p, uint32_t n) { (void)u; FILE *f = fopen(g_img, "r+b"); if (!f) return -1; fseeko(f, (off_t)off, SEEK_SET); int ok = fwrite(p, 1, n, f) == n; fclose(f); return ok ? 0 : -1; }
static int64_t f_lee_img(void *u, uint64_t off, void *b, uint32_t n) { (void)u; FILE *f = fopen(g_img, "rb"); if (!f) return -1; fseeko(f, (off_t)off, SEEK_SET); size_t k = fread(b, 1, n, f); fclose(f); return (int64_t)k; }
static int f_guarda(void *u, const char *t, uint32_t n) { (void)u; FILE *f = fopen(g_mapa_ruta, "wb"); if (!f) return -1; fwrite(t, 1, n, f); fclose(f); return 0; }
static int f_lee_mapa(void *u, char *t, uint32_t cap) { (void)u; FILE *f = fopen(g_mapa_ruta, "rb"); if (!f) return -1; size_t k = fread(t, 1, cap, f); fclose(f); return (int)k; }

int main(int argc, char **argv)
{
    if (argc >= 4 && !strcmp(argv[1], "img")) {
        g_src = fopen(argv[2], "rb"); if (!g_src) return 2;
        fseeko(g_src, 0, SEEK_END); g_src_n = (uint64_t)ftello(g_src) / 512;
        g_img = argv[3]; static char mp[4096]; snprintf(mp, sizeof mp, "%s.mapa", argv[3]); g_mapa_ruta = mp;
        if (argc >= 6 && !strcmp(argv[4], "malos")) snprintf(g_malos, sizeof g_malos, "%s", argv[5]);
        int cortar = argc >= 7 ? atoi(argv[6]) : -1;
        struct mi_trabajo t; memset(&t, 0, sizeof t);
        t.lee = f_lee; t.sectores = g_src_n; snprintf(t.ident, sizeof t.ident, "archivo %llu", (unsigned long long)g_src_n);
        t.tam = f_tam; t.anade = f_anade; t.escribe_en = f_esc; t.lee_img = f_lee_img; t.guarda_mapa = f_guarda; t.lee_mapa = f_lee_mapa;
        t.alloc = al; t.free = free;
        int r = mi_empieza(&t);
        if (!r) r = corre(&t, cortar);
        char h[65]; mi_hex(t.sha, 32, h);
        printf("R %d %s\nSHA %s %d\nILEGIBLES %llu\n", r, mi_error(r), h, t.sha_igual, (unsigned long long)t.ilegibles);
        mi_libera(&t);
        return 0;
    }
    limpia();
    malos();
    cortes();
    sin_sitio();
    mapas_rotos();
    pwrite_exfat();
    printf(fallos ? "minero_416: %d FALLOS\n" : "minero_416: TODO BIEN\n", fallos);
    return fallos ? 1 : 0;
}
