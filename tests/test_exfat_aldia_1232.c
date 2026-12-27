/* SOMA_1232_EXFAT_AL_DIA: el indice de nombres de una carpeta se pone al dia al crear y borrar, en vez de rehacerse. Se comprueba:
 *  - 60 series de operaciones al azar (crear, borrar, renombrar, mover, carpetas dentro de carpetas que se borran y vuelven, nombres
 *    de 1 a 200 letras), y cada poco se compara lo que contesta el indice con lo que hay en el disco, montado aparte y sin indice;
 *  - lo mismo con errores de escritura del disco por el camino: el indice nunca dice algo distinto del disco;
 *  - un error en cada escritura de crear y renombrar: no desaparece el archivo que venga detras ni quedan dos nombres para uno;
 *  - ninguna entrada pisa a otra: todos los archivos conservan su contenido;
 *  - copiar 6.000 archivos a una carpeta: apenas se rehacen indices;
 *  - la memoria que se coge se devuelve al desmontar, y crear y borrar una carpeta muchas veces no la hace crecer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "exfat.h"
static uint8_t *disco; static uint64_t sec; static int rompe; static long vivos;
static int rd_mem(void *c, uint64_t l, uint32_t n, void *b) { (void)c; if (l + n > sec) return -1; memcpy(b, disco + l * 512, (size_t)n * 512); return 0; }
static int wr_mem(void *c, uint64_t l, uint32_t n, const void *b) { (void)c; if (l + n > sec) return -1; if (rompe && !--rompe) return -1; memcpy(disco + l * 512, b, (size_t)n * 512); return 0; }
static void *al(uint32_t n) { vivos++; return malloc(n); }
static void *al_sin(uint32_t n) { if (n == EXFAT_DIX_N * (uint32_t)sizeof(struct exfat_dix)) return 0; vivos++; return malloc(n); }
static void fr(void *p) { if (p) vivos--; free(p); }
static uint32_t ahora(void) { return (46u << 25) | (12u << 21) | (27u << 16); }
static struct exfat_io IO = { rd_mem, wr_mem, 0, al, fr, ahora }, SIN = { rd_mem, 0, 0, al_sin, fr, ahora };
static int fallos, compr;
#define CHECK(c, ...) do { compr++; if (!(c)) { fallos++; if (fallos < 12) { printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } } while (0)
static uint64_t rnd;
static uint32_t az(void) { rnd ^= rnd << 13; rnd ^= rnd >> 7; rnd ^= rnd << 17; return (uint32_t)(rnd >> 11); }
#define ND 6
#define NN 40
static char dir[ND][64], nom[NN][208];
static void prepara(void)
{
    for (int i = 0; i < ND; i++) snprintf(dir[i], sizeof dir[i], i < 3 ? "/carpeta%d" : "/carpeta%d/dentro", i % 3);
    for (int i = 0; i < NN; i++) {
        uint32_t n = i % 4 == 0 ? 1 + az() % 14 : i % 4 == 1 ? 15 + az() % 16 : 30 + az() % 170;
        nom[i][0] = 'n'; nom[i][1] = (char)('0' + i / 10); nom[i][2] = (char)('0' + i % 10); for (uint32_t k = 3; k < n + 3; k++) nom[i][k] = (char)('a' + az() % 26); nom[i][n + 3] = 0;
    }
}
static void ruta(char *r, int d, int n) { snprintf(r, 300, "%s/%s", dir[d], nom[n]); }
/* lo que contesta el indice, frente al disco leido de nuevo sin indice */
static int compara(struct exfat_vol *v)
{
    static struct exfat_vol w; memset(&w, 0, sizeof w); char r[300]; int mal = 0; static uint8_t a[3000], b[3000];
    if (exfat_mount(&w, &SIN, 0, sec)) return 1000;
    for (int d = 0; d < ND; d++) {
        struct exfat_dirent x, y; int e = exfat_stat(v, dir[d], &x), f = exfat_stat(&w, dir[d], &y); if (e != f) { mal++; continue; } if (e) continue;
        for (int n = 0; n < NN; n++) {
            ruta(r, d, n); e = exfat_stat(v, r, &x); f = exfat_stat(&w, r, &y);
            if (e != f || (!e && (x.size != y.size || x.first_cluster != y.first_cluster))) { mal++; continue; }
            if (e || x.is_dir) continue;
            int i = exfat_read(v, r, 0, a, sizeof a), j = exfat_read(&w, r, 0, b, sizeof b);
            if (i != j || (i > 0 && memcmp(a, b, (size_t)i))) mal++;
            for (int k = 0; !rompe && k < i; k++) if (a[k] != (uint8_t)(n * 7 + 1)) { mal++; break; }
        }
    }
    exfat_umount(&w);
    return mal;
}
static void serie(int s, int con_errores)
{
    rnd = 88172645463325252ull + (uint64_t)s * 7919u; prepara();
    sec = (16ull << 20) / 512; disco = calloc(sec, 512); rompe = 0;
    CHECK(exfat_format(&IO, 0, sec, "PRUEBA", 0x1232) == 0, "formatear");
    static struct exfat_vol v; memset(&v, 0, sizeof v); CHECK(exfat_mount(&v, &IO, 0, sec) == 0 && v.dix, "montar");
    static uint8_t dat[3000]; char r[300], t[300]; int mal = 0;
    for (int paso = 0; paso < 700 && !mal; paso++) {
        int d = (int)(az() % ND), n = (int)(az() % NN), op = (int)(az() % 12);
        if (con_errores && az() % 25 == 0) rompe = 1 + (int)(az() % 6);
        ruta(r, d, n);
        if (op == 0) exfat_mkdir(&v, dir[d]);
        else if (op == 1) {                                           /* vaciar la carpeta y borrarla: su sitio lo coge otra */
            for (int k = 0; k < NN; k++) { ruta(t, d, k); exfat_remove(&v, t); }
            exfat_remove(&v, dir[d]);
        } else if (op <= 6) { memset(dat, n * 7 + 1, sizeof dat); exfat_write(&v, r, dat, az() % sizeof dat); }
        else if (op <= 8) exfat_remove(&v, r);
        else if (op == 9) { ruta(t, (int)(az() % ND), n); exfat_rename(&v, r, t); }
        else if (op == 10) { char g[300]; snprintf(g, sizeof g, "%s", r); for (char *q = strrchr(g, '/'); *q; q++) if (*q >= 'a' && *q <= 'z') *q = (char)(*q - 32); exfat_rename(&v, r, g); }
        rompe = 0;
        if (paso % 9 == 0) mal = compara(&v);
    }
    CHECK(!mal, "serie %d (%s): %d distintos", s, con_errores ? "con errores" : "sin errores", mal);
    CHECK(compara(&v) == 0, "serie %d al final", s);
    exfat_umount(&v); CHECK(vivos == 0, "quedan %ld bloques", vivos); vivos = 0;
    free(disco);
}
/* un error de escritura en cada punto posible de crear y de renombrar: ni se pierde lo que venga detras ni quedan dos nombres */
static void cortes(void)
{
    char a[260], b[260]; for (int i = 0; i < 200; i++) { a[i] = 'a'; b[i] = 'b'; } a[0] = b[0] = '/'; a[1] = b[1] = 'c'; a[2] = b[2] = '/'; a[200] = b[200] = 0;
    for (int hueco = 0; hueco < 14; hueco++) for (int que = 0; que < 2; que++) for (int k = 1; k < 14; k++) {
        sec = (16ull << 20) / 512; disco = calloc(sec, 512); rompe = 0; struct exfat_dirent x; char p[40];
        static struct exfat_vol v, w; memset(&v, 0, sizeof v); memset(&w, 0, sizeof w);
        CHECK(exfat_format(&IO, 0, sec, "PRUEBA", 1) == 0 && exfat_mount(&v, &IO, 0, sec) == 0 && exfat_mkdir(&v, "/c") == 0, "montar");
        for (int i = 0; i < hueco; i++) { snprintf(p, sizeof p, "/c/%d", i); exfat_write(&v, p, p, 5); }
        if (que) CHECK(exfat_write(&v, a, "hola", 4) == 0, "a");
        rompe = k; int r = que ? exfat_rename(&v, a, b) : exfat_write(&v, a, "hola", 4); rompe = 0;
        CHECK(exfat_write(&v, "/c/detras", "adios", 5) == 0, "detras"); CHECK(exfat_write(&v, "/c/otro", "x", 1) == 0, "otro");
        CHECK(exfat_mount(&w, &SIN, 0, sec) == 0, "otra vez");
        CHECK(exfat_stat(&w, "/c/detras", &x) == 0 && x.size == 5 && exfat_stat(&w, "/c/otro", &x) == 0, "hueco %d, corte %d: se pierde el de detras", hueco, k);
        if (que) { int n = (exfat_stat(&w, a, &x) == 0) + (exfat_stat(&w, b, &x) == 0); CHECK(n == 1, "hueco %d, corte %d (%d): %d nombres", hueco, k, r, n); }
        else CHECK((exfat_stat(&w, a, &x) == 0) == (r == 0), "hueco %d, corte %d (%d): creado a medias", hueco, k, r);
        exfat_umount(&v); exfat_umount(&w); free(disco);
    }
    CHECK(vivos == 0, "quedan %ld", vivos); vivos = 0;
}
int main(void)
{
    cortes();
    for (int s = 0; s < 40; s++) serie(s, 0);
    for (int s = 0; s < 20; s++) serie(100 + s, 1);
    sec = (256ull << 20) / 512; disco = calloc(sec, 512); static struct exfat_vol v; memset(&v, 0, sizeof v);
    CHECK(exfat_format(&IO, 0, sec, "MUCHOS", 1) == 0 && exfat_mount(&v, &IO, 0, sec) == 0 && exfat_mkdir(&v, "/roms") == 0, "preparar");
    char p[100]; int mal = 0;
    for (int i = 0; i < 6000; i++) { snprintf(p, sizeof p, "/roms/Juego numero %05d (Europe).bin", i); if (exfat_write(&v, p, p, 40)) mal++; }
    struct exfat_dirent de; for (int i = 0; i < 6000; i += 3) { snprintf(p, sizeof p, "/roms/JUEGO NUMERO %05d (europe).bin", i); if (exfat_stat(&v, p, &de) || de.size != 40) mal++; }
    uint32_t h = 0, q = 0; exfat_indices(&v, &h, &q); CHECK(!mal && h < 60, "6000 archivos: %d mal, %u indices hechos", mal, h);
    static struct exfat_dirent *l; l = malloc(6100 * sizeof *l); int tot = 0; CHECK(exfat_readdir(&v, "/roms", l, 6100, &tot) == 6000 && tot == 6000, "lista %d", tot); free(l);
    long antes = 0;
    for (int i = 0; i < 300; i++) {
        exfat_mkdir(&v, "/roms/quita"); for (int k = 0; k < 5; k++) { snprintf(p, sizeof p, "/roms/quita/%d", k); exfat_write(&v, p, p, 9); }
        for (int k = 0; k < 5; k++) { snprintf(p, sizeof p, "/roms/quita/%d", k); if (exfat_remove(&v, p)) mal++; }
        if (exfat_remove(&v, "/roms/quita")) mal++;
        if (i == 3) antes = vivos;
    }
    CHECK(!mal && vivos == antes, "crear y borrar una carpeta: de %ld a %ld bloques", antes, vivos);
    exfat_umount(&v); CHECK(vivos == 0, "quedan %ld", vivos); free(disco);
    printf("[exfat_aldia_1232] %d comprobaciones, %d fallos\n", compr, fallos);
    return fallos ? 1 : 0;
}
