/* SOMA_1223_MAC_HFS: los discos HFS de SOMA MAC: un volumen con carpetas y archivos hecho y vuelto a leer, lo que el Mac escribe encima, nombres y MacBinary; discos
 * estropeados al azar; y, si estan las hfsutils, lo que ven ellas del nuestro y nosotros del suyo.      test_mac_hfs_1223 carpeta */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mac_hfs.h"
static int fallos;
#define OK(x) do { if (!(x)) { printf("test_mac_hfs_1223: FALLO linea %d: %s\n", __LINE__, #x); if (++fallos > 15) exit(1); } } while (0)
static struct mhf_vol V; static const char *dir = "build/tests/hfs_1223";
static uint8_t dato(uint32_t o, int r, uint32_t i) { return (uint8_t)(i * 7 + o * 31 + (uint32_t)r * 99 + (i >> 9)); }
static int lee(void *x, const struct mhf_ent *e, int r, uint32_t off, uint8_t *b, uint32_t n) { (void)x; for (uint32_t i = 0; i < n; i++) b[i] = dato(e->origen, r, off + i); return 0; }
static int sec_v(void *x, uint32_t s, uint8_t *b) { (void)x; return mhf_lee(&V, s, 1, b); }
static int sec_f(void *x, uint32_t s, uint8_t *b) { return fseek((FILE *)x, (long)s * 512, SEEK_SET) || fread(b, 1, 512, (FILE *)x) != 512 ? -1 : 0; }
static void *pide(uint32_t n) { return malloc(n); }
static struct mhf_ent L[5000]; static int nl; static int cada(void *x, const struct mhf_ent *e) { (void)x; if (nl < 5000) L[nl++] = *e; return 0; }
static const struct mhf_ent *busca(uint32_t padre, const char *n) { for (int i = 0; i < nl; i++) if (L[i].padre == padre && !strcmp(L[i].nom, n)) return &L[i]; return 0; }
static void haz(uint32_t sect, uint32_t n, struct mhf_ent *e, const char *nom) { for (uint32_t i = 0; i < V.n_tr; i++) free(V.tr[i]); free(V.tr); free(V.meta); memset(&V, 0, sizeof V); V.sect = sect; V.e = e; V.n = n; V.lee = lee; uint32_t m = mhf_meta(sect, n); OK(m); V.meta = malloc(m); V.n_tr = (sect + 7) / 8; V.tr = calloc(V.n_tr, sizeof *V.tr); OK(mhf_haz(&V, nom, 0xB0000000) == 0 && V.meta_n == m); }
static void vuelca(const char *r) { char t[300]; snprintf(t, sizeof t, "%s/%s", dir, r); FILE *f = fopen(t, "wb"); if (!f) exit(2); static uint8_t b[512]; for (uint32_t s = 0; s < V.sect; s++) { OK(mhf_lee(&V, s, 1, b) == 0); fwrite(b, 1, 512, f); } fclose(f); }
static int orden(const char *o) { char t[600]; snprintf(t, sizeof t, "cd %s && HOME=$PWD sh -c '%s' > salida.txt 2>&1", dir, o); return system(t); }
static int dice(const char *q) { char t[300]; snprintf(t, sizeof t, "%s/salida.txt", dir); FILE *f = fopen(t, "rb"); static char b[200000]; size_t n = fread(b, 1, sizeof b - 1, f); fclose(f); b[n] = 0; return strstr(b, q) != 0; }

int main(int n, char **v)
{
    if (n > 1) dir = v[1];
    char o[64]; mhf_a_mac("Canci\xC3\xB3n del a\xC3\xB1o: 1.txt", o); OK(!strcmp(o, "Cancion del ano- 1.txt")); mhf_a_mac("un nombre larguisimo que no cabe en el Mac de ninguna manera.sit", o); OK(strlen(o) == 31 && !strcmp(o + 27, ".sit")); mhf_a_mac("", o); OK(!o[0]); mhf_a_mac("\xF0\x9F\x98\x80.txt", o); OK(!strcmp(o, "_.txt"));
    mhf_de_mac("Informaci\x97n 1/2", o, sizeof o); OK(!strcmp(o, "Informaci\xC3\xB3n 1-2")); mhf_de_mac("...", o, sizeof o); OK(!strcmp(o, "_"));
    { uint32_t t, c; mhf_adivina("Hola.TXT", &t, &c); OK(t == 0x54455854); mhf_adivina("raro", &t, &c); OK(t == 0x3F3F3F3F); }
    { struct mhf_ent e = { 0 }, g = { 0 }; strcpy(e.nom, "Aplicacion"); e.tipo = 0x4150504C; e.creador = 0x61626364; e.marcas = 0x2100; e.datos = 5; e.recursos = 1000; e.fecha = 77; uint8_t h[128]; mhf_macbin_haz(&e, h); OK(mhf_macbin(h, 128 + 128 + 1000 + 24, &g) && !strcmp(g.nom, e.nom) && g.tipo == e.tipo && g.creador == e.creador && g.datos == 5 && g.recursos == 1000 && g.marcas == 0x2000 && g.fecha == 77); OK(!mhf_macbin(h, 5000, &g)); h[50] ^= 1; OK(mhf_macbin(h, 128 + 128 + 1000, &g) == 0 || h[122]); }
    /* un volumen con de todo */
    static struct mhf_ent E[1500]; uint32_t k = 0;
#define PON(nn, p, d, a, r) do { struct mhf_ent *e_ = &E[k]; memset(e_, 0, sizeof *e_); strcpy(e_->nom, nn); e_->padre = p; e_->dir = d; e_->datos = a; e_->recursos = r; e_->tipo = 0x54455854; e_->creador = 0x74747874; e_->fecha = 0xB0000001; e_->origen = k; k++; } while (0)
    PON("Zeta", 0, 0, 1000, 0); PON("Carpeta", 0, 1, 0, 0); PON("alfa", 0, 0, 0, 0); PON("Beta.txt", 0, 0, 70000, 3000); PON("Dentro", 2, 1, 0, 0); PON("fondo", 5, 0, 513, 512); PON("Aaa", 2, 0, 1, 1); PON("_raro", 0, 0, 12, 0); PON("1234567890123456789012345678901", 0, 0, 99, 0);
    haz(2880, k, E, "Mi disco"); struct mhf_lector l; memset(&l, 0, sizeof l); l.sector = sec_v; OK(mhf_abre(&l) == 0 && !strcmp(l.nombre, "Mi disco")); nl = 0; OK(mhf_recorre(&l, cada, 0) == (int)k); 
    for (uint32_t i = 0; i < k; i++) { const struct mhf_ent *e = busca(E[i].padre ? E[E[i].padre - 1].id : 2, E[i].nom); OK(e && e->dir == E[i].dir && e->datos == E[i].datos && e->recursos == E[i].recursos); if (!e || e->dir) continue; for (int r = 0; r < 2; r++) { uint32_t t = r ? e->recursos : e->datos; uint8_t *b = malloc(t + 1); OK(mhf_saca(&l, e, r, 0, b, t) == 0); int m = 0; for (uint32_t j = 0; j < t; j++) m += b[j] != dato(i, r, j); OK(!m); free(b); OK(mhf_saca(&l, e, r, t, (uint8_t *)o, 1) == -1); } }
    /* lo que escribe el Mac, encima, y lo demas igual */
    { uint8_t a[1024], b[2048]; memset(a, 0xE7, sizeof a); uint8_t antes[2048]; OK(mhf_lee(&V, 99, 4, antes) == 0); OK(mhf_escribe(&V, 100, 2, a, pide) == 0 && mhf_lee(&V, 99, 4, b) == 0 && !memcmp(b, antes, 512) && !memcmp(b + 512, a, 1024) && !memcmp(b + 1536, antes + 1536, 512)); OK(mhf_escribe(&V, V.sect, 1, a, pide) == -1 && mhf_lee(&V, V.sect - 1, 2, b) == -1); }
    int hay = system("command -v hmount > /dev/null 2>&1") == 0;
    if (hay) { haz(2880, k, E, "Mi disco"); vuelca("nuestro.img"); OK(orden("hmount nuestro.img && hls -alR && hcopy -r :Carpeta:Dentro:fondo f.dat && hcopy -m :Beta.txt b.bin && humount") == 0); OK(dice("Mi disco") && dice("alfa") && dice("1234567890123456789012345678901") && dice("Dentro")); char t[300]; snprintf(t, sizeof t, "%s/f.dat", dir); FILE *f = fopen(t, "rb"); OK(f != 0); if (f) { int m = 0, c, i = 0; while ((c = fgetc(f)) != EOF) m += c != dato(5, 0, (uint32_t)i++); OK(!m && i == 513); fclose(f); }
        snprintf(t, sizeof t, "%s/b.bin", dir); f = fopen(t, "rb"); OK(f != 0); if (f) { static uint8_t z[100000]; size_t q = fread(z, 1, sizeof z, f); fclose(f); struct mhf_ent g; OK(mhf_macbin(z, q, &g) && g.datos == 70000 && g.recursos == 3000 && z[128 + 9] == dato(3, 0, 9)); }
        /* y que ellas puedan meter cosas en el nuestro (el arbol y el mapa estan bien), y nosotros leer uno suyo, partido en trozos */
        PON("relleno", 0, 0, 585000, 0); haz(1600, k, E, "Mi disco"); vuelca("nuestro.img");
        OK(orden("for i in $(seq 1 60); do head -c 900 /dev/urandom > x$i; done; hmount nuestro.img; for i in $(seq 1 60); do hcopy -r x$i :Carpeta:; done; for i in $(seq 2 2 60); do hdel :Carpeta:x$i; done; head -c 90000 /dev/urandom > gordo; hcopy -r gordo :; hls -lR; humount") == 0);
        snprintf(t, sizeof t, "%s/nuestro.img", dir); f = fopen(t, "rb"); struct mhf_lector m; memset(&m, 0, sizeof m); m.sector = sec_f; m.ctx = f; OK(mhf_abre(&m) == 0); nl = 0; OK(mhf_recorre(&m, cada, 0) == (int)k + 31); const struct mhf_ent *e = busca(2, "gordo"); OK(e && e->datos == 90000); if (e) { static uint8_t a[100000], b[100000]; OK(mhf_saca(&m, e, 0, 0, a, 90000) == 0); snprintf(t, sizeof t, "%s/gordo", dir); FILE *g = fopen(t, "rb"); OK(fread(b, 1, 90000, g) == 90000 && !memcmp(a, b, 90000)); fclose(g); OK(e->ext[0][3] != 0); } fclose(f); }
    /* muchos archivos (el arbol, de tres pisos), y un disco duro vacio */
    k = 0; for (int i = 0; i < 1400; i++) { char t[32]; snprintf(t, sizeof t, "%s %04d%s", i % 3 ? "Archivo largo" : "arch", i * 7919 % 10007, i & 1 ? ".documento" : ""); PON(t, 0, 0, (uint32_t)i, 0); } haz(65536, k, E, "Muchos"); OK(mhf_abre(&l) == 0); nl = 0; OK(mhf_recorre(&l, cada, 0) == 1400); if (hay) { vuelca("muchos.img"); OK(orden("hmount muchos.img && hls -l | wc -l && humount") == 0 && dice("1400")); OK(orden("hmount muchos.img; hls -l \"arch 0000\"; hls -l \"Archivo largo 7919.documento\"; humount") == 0 && !dice("no such")); }
    haz(200u * 2048, 0, E, "Disco duro"); OK(mhf_abre(&l) == 0 && mhf_recorre(&l, cada, 0) == 0); if (hay) { vuelca("duro.img"); OK(orden("hmount duro.img && head -c 3000000 /dev/urandom > g && hcopy -r g : && hcopy -r :g g2 && cmp g g2 && humount && rm -f duro.img g g2") == 0); }
    OK(!mhf_meta(100, 0) && !mhf_meta(2880, 5000));
    /* estropeados al azar */
    k = 0; for (int i = 0; i < 40; i++) { char t[32]; snprintf(t, sizeof t, "a%d", i); PON(t, 0, i % 10 == 0, i % 10 ? 700 : 0, 0); } haz(1600, k, E, "Roto"); uint32_t x = 5; for (int i = 0; i < 4000; i++) { uint32_t q = 0; uint8_t g = 0; x = x * 1103515245 + 12345; q = (x >> 8) % V.meta_n; if (q < 1024) continue; g = V.meta[q]; V.meta[q] = (uint8_t)(x >> 24); if (!mhf_abre(&l)) { nl = 0; (void)mhf_recorre(&l, cada, 0); for (int j = 0; j < nl && j < 5; j++) { uint8_t b[600]; (void)mhf_saca(&l, &L[j], 0, 0, b, L[j].datos < 600 ? L[j].datos : 600); } } if (i % 5) V.meta[q] = g; }
    for (uint32_t i = 0; i < V.n_tr; i++) free(V.tr[i]);
    free(V.tr); free(V.meta);
    if (fallos) return 1;
    printf("test_mac_hfs_1223: OK%s\n", hay ? " (y las hfsutils lo leen igual)" : "");
    return 0;
}
