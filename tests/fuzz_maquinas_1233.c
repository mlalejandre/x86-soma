/* SOMA_1233_MAQ_DISCOS: fuzzer de los discos de SOMA PC y SOMA MAC que SOMA abre en el nucleo, y que pueden venir de cualquier sitio (o haberlos escrito un programa de dentro
 * de la maquina): FAT12 y FAT16 (C: y los disquetes, tambien al escribir en ellos), HFS (la carpeta compartida del Mac) y las imagenes de CD (.cue, .iso, .bin). Parte de discos
 * buenos, estropea unos bytes (casi siempre, de los que mandan) y hace todo lo que hace SOMA con ellos, con ASan y UBSan. Mas de 5 s, o leer cien veces el disco, es un fallo.
 *     fuzz_maquinas_1233 vueltas [semilla] */
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "pc_fat.h"
#include "pc_cdimg.h"
#include "mac_hfs.h"
static uint64_t rng; static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (uint32_t)(rng >> 9); }
static uint8_t *img, *sem; static uint32_t nsec; static uint64_t leidos; static long vuelta; static const char *que = "";
static void alarma(int s) { (void)s; printf("fuzz_maquinas_1233: %s, vuelta %ld: mas de 5 s\n", que, vuelta); fflush(stdout); _exit(3); }
static void cuenta(uint32_t n) { leidos += n; if (leidos > (uint64_t)nsec * 100 + 200000) { printf("fuzz_maquinas_1233: %s, vuelta %ld: lee sin fin\n", que, vuelta); fflush(stdout); abort(); } }
static int lee(void *c, uint32_t l, uint32_t n, void *b) { (void)c; cuenta(n); if (l > nsec || n > nsec - l) return -1; memcpy(b, img + (size_t)l * 512, (size_t)n * 512); return 0; }
static int esc(void *c, uint32_t l, uint32_t n, const void *b) { (void)c; if (l > nsec || n > nsec - l) return -1; memcpy(img + (size_t)l * 512, b, (size_t)n * 512); return 0; }
void *kmalloc(size_t n) { return malloc(n ? n : 1); }
void kfree(void *p) { free(p); }
/* ---- FAT */
static uint8_t B[70000];
static void arbol(struct pcf_vol *v, const struct pcf_ent *d, int prof, int *quedan)
{
    uint32_t i = 0; struct pcf_ent *e = malloc(sizeof *e);
    while (*quedan > 0 && pcf_sigue(v, d, &i, e) > 0) {
        --*quedan; if (strlen(e->nombre) >= PCF_NOM || strlen(e->corto) >= 13) abort();
        if (e->carpeta) { if (prof < 6 && strcmp(e->corto, ".") && strcmp(e->corto, "..")) arbol(v, e, prof + 1, quedan); }
        else for (int k = 0; k < 4; k++) (void)pcf_lee(v, e, k == 3 ? e->tam - 100 : (uint32_t)k * 60000u, B, sizeof B);
    }
    free(e);
}
static void fat(void)
{
    struct pcf_io io = { 0, lee, esc, nsec }; struct pcf_vol *v = malloc(sizeof *v); struct pcf_ent *e = malloc(sizeof *e);
    if (!pcf_monta(v, &io)) {
        int q = 400; if (!pcf_busca(v, "/", e)) arbol(v, e, 0, &q);
        static const char *const R[] = { "/JUEGOS/A.EXE", "/un nombre largo.txt", "/JUEGOS", "/JUEGOS/DENTRO/X.DAT", "/F007.DAT", "/nuevo con nombre largo.bin", "/JUEGOS/N", "/" };
        for (int k = 0; k < 10; k++) {
            const char *a = R[rnd() % 8], *b = R[rnd() % 8];
            switch (rnd() % 8) {
            case 0: (void)pcf_escribe(v, a, B, rnd() % sizeof B, 1, 1); break;
            case 1: (void)pcf_pon(v, a, rnd() % 5000, B, rnd() % 9000); break;
            case 2: (void)pcf_carpeta(v, a, 1, 1); break;
            case 3: (void)pcf_borra(v, a); break;
            case 4: (void)pcf_renombra(v, a, b); break;
            case 5: (void)pcf_fecha(v, a, 2, 2); break;
            case 6: (void)pcf_libres(v); break;
            default: if (!pcf_busca(v, a, e)) (void)pcf_lee(v, e, 0, B, sizeof B);
            }
        }
    }
    free(v); free(e);
}
static void fat_hace(int duro)
{
    if (duro) { nsec = 20 * PCF_CIL_SECT; img = calloc(nsec, 512); for (uint32_t s = 0; s < nsec; s++) (void)pcf_nuevo(20, 7, s, img + (size_t)s * 512); }
    else {
        nsec = 2880; img = calloc(nsec, 512); static const uint8_t c[] = { 0xEB, 0x3C, 0x90, 'M', 'S', 'D', 'O', 'S', '5', '.', '0', 0, 2, 1, 1, 0, 2, 224, 0, 0x40, 0x0B, 0xF0, 9, 0, 18, 0, 2, 0 };
        memcpy(img, c, sizeof c); img[510] = 0x55; img[511] = 0xAA; for (int k = 0; k < 2; k++) { uint8_t *f = img + 512 * (1 + 9 * k); f[0] = 0xF0; f[1] = f[2] = 0xFF; }
    }
    struct pcf_io io = { 0, lee, esc, nsec }; struct pcf_vol v; leidos = 0; if (pcf_monta(&v, &io)) { printf("fuzz_maquinas_1233: el disco %d no se monta\n", duro); exit(1); }
    for (uint32_t i = 0; i < sizeof B; i++) B[i] = (uint8_t)(i * 7);
    int m = pcf_carpeta(&v, "/JUEGOS", 1, 1) || pcf_carpeta(&v, "/JUEGOS/DENTRO", 1, 1) || pcf_escribe(&v, "/JUEGOS/A.EXE", B, 60000, 1, 1) || pcf_escribe(&v, "/un nombre largo.txt", B, 900, 1, 1) || pcf_escribe(&v, "/JUEGOS/DENTRO/X.DAT", B, 3000, 1, 1);
    for (int i = 0; i < 30; i++) { char n[20]; snprintf(n, sizeof n, "/F%03d.DAT", i); m |= pcf_escribe(&v, n, B, (uint32_t)i * 100, 1, 1); }
    if (m) { printf("fuzz_maquinas_1233: el disco %d no se llena\n", duro); exit(1); }
}
/* ---- HFS */
static int h_dato(void *x, const struct mhf_ent *e, int r, uint32_t off, uint8_t *b, uint32_t n) { (void)x; (void)e; (void)r; (void)off; memset(b, 0x5A, n); return 0; }
static int h_sec(void *x, uint32_t s, uint8_t *b) { (void)x; cuenta(1); if (s >= nsec) return -1; memcpy(b, img + (size_t)s * 512, 512); return 0; }
static struct mhf_ent H[64]; static int hn; static int h_cada(void *x, const struct mhf_ent *e) { (void)x; if (memchr(e->nom, 0, sizeof e->nom) == 0) abort(); if (hn < 64) H[hn++] = *e; return 0; }
static void hfs(void)
{
    struct mhf_lector *l = calloc(1, sizeof *l); l->sector = h_sec; hn = 0;
    if (!mhf_abre(l)) { (void)mhf_recorre(l, h_cada, 0); for (int i = 0; i < hn; i++) { char o[140]; mhf_de_mac(H[i].nom, o, sizeof o); if (H[i].dir) continue;
        for (int r = 0; r < 2; r++) { uint32_t t = r ? H[i].recursos : H[i].datos; (void)mhf_saca(l, &H[i], r, 0, B, t > sizeof B ? sizeof B : t); if (t > 5000) (void)mhf_saca(l, &H[i], r, t - 5000, B, 5000); } } }
    free(l);
}
static void hfs_hace(void)
{
    static struct mhf_ent E[300]; struct mhf_vol V; memset(&V, 0, sizeof V); nsec = 2880; img = calloc(nsec, 512);
    for (uint32_t i = 0; i < 300; i++) { snprintf(E[i].nom, sizeof E[i].nom, "Archivo %u", (unsigned)i); E[i].dir = i % 25 == 0; E[i].datos = E[i].dir ? 0 : i * 11; E[i].recursos = i % 3 || E[i].dir ? 0 : 300; }
    V.sect = nsec; V.e = E; V.n = 300; V.lee = h_dato; uint32_t m = mhf_meta(nsec, 300); V.meta = calloc(1, m); if (!m || mhf_haz(&V, "Fuzz", 5)) { printf("fuzz_maquinas_1233: el HFS no sale\n"); exit(1); }
    for (uint32_t s = 0; s < nsec; s++) (void)mhf_lee(&V, s, 1, img + (size_t)s * 512);
    free(V.meta); free(V.tr);
}
/* ---- CD: un sistema de archivos de tres, en memoria */
static char cue[4096]; static uint32_t cue_n, bin_n; static uint8_t *bin;
static int cual(const char *r) { const char *p = strrchr(r, '/'); p = p ? p + 1 : r; return !strcmp(p, "a.cue") ? 1 : !strcmp(p, "a.bin") || !strcmp(p, "b.wav") || !strcmp(p, "a.iso") ? 2 : 0; }
int vfs_size(const char *r) { int c = cual(r); return c == 1 ? (int)cue_n : c == 2 ? (int)bin_n : -1; }
int vfs_read_at(const char *r, uint64_t off, void *b, uint32_t n) { int c = cual(r); uint32_t t = c == 1 ? cue_n : bin_n; if (!c || off > t) return -1; if (n > t - off) n = (uint32_t)(t - off); memcpy(b, (c == 1 ? (uint8_t *)cue : bin) + off, n); return (int)n; }
char *vfs_read_alloc(const char *r, uint32_t *n) { int c = cual(r); if (c != 1) return 0; char *p = malloc(cue_n + 1); memcpy(p, cue, cue_n); p[cue_n] = 0; *n = cue_n; return p; }
static const char CUE[] = "FILE \"a.bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n  TRACK 02 AUDIO\r\n    PREGAP 00:02:00\r\n    INDEX 00 00:01:00\r\n    INDEX 01 00:01:20\r\nFILE \"b.wav\" WAVE\r\n  TRACK 03 AUDIO\r\n    INDEX 01 00:00:10\r\n";
static void cd(void)
{
    static const char *const P[] = { "FILE", "TRACK", "INDEX", "PREGAP", "AUDIO", "MODE1/2048", "MODE2/2352", "99", "00:00:00", "99:59:74", "4294967295", "\"", "\n", "-1", "a.bin" };
    cue_n = sizeof CUE - 1; memcpy(cue, CUE, cue_n);
    for (uint32_t k = rnd() % 6; k--; ) { uint32_t p = rnd() % (cue_n + 1); if (rnd() & 1) { if (p < cue_n) cue[p] = (char)rnd(); } else { const char *s = P[rnd() % 15]; uint32_t l = (uint32_t)strlen(s); if (cue_n + l < sizeof cue) { memmove(cue + p + l, cue + p, cue_n - p); memcpy(cue + p, s, l); cue_n += l; } } }
    bin_n = rnd() % 5 ? 2352 * 150 : rnd() % (2352 * 150); const char *er; static uint8_t *D; if (!D) D = malloc(PCR_MAX);
    if (!pci_abre(rnd() % 6 ? "/u/a.cue" : rnd() & 1 ? "/u/a.iso" : "/u/a.bin", &er)) for (int k = 0; k < 30; k++) {
        struct pcr_op o; memset(&o, 0, sizeof o); o.op = PCR_CD_TOC + rnd() % 4; uint32_t f = pci_sectores(); o.off = rnd() % 8 ? rnd() % (f + 2) : rnd(); o.n = rnd() % 8 ? rnd() % 33 : rnd(); pci_atiende(&o, D); if (o.res > (int)PCR_MAX) abort();
    }
    pci_cierra();
}
int main(int n, char **v)
{
    long N = n > 1 ? atol(v[1]) : 2000; rng = 0x9E3779B97F4A7C15ull + (n > 2 ? strtoull(v[2], 0, 10) : 1) * 0x1234567ull; signal(SIGALRM, alarma);
    static const char *const Q[] = { "FAT12", "FAT16", "HFS", "CD" }; bin = malloc(2352 * 150); memset(bin, 0x33, 2352 * 150); memcpy(bin + 16 * 2352 + 17, "CD001", 5); memcpy(bin + 16 * 2048 + 1, "CD001", 5);
    for (int f = 0; f < 4; f++) {
        que = Q[f]; if (f < 2) fat_hace(f); else if (f == 2) hfs_hace(); else { alarm(60); for (vuelta = 0; vuelta < N * 4; vuelta++) cd(); alarm(0); break; }
        sem = malloc((size_t)nsec * 512); memcpy(sem, img, (size_t)nsec * 512); uint32_t *u = malloc(nsec * 4), nu = 0;      /* los sectores que dicen algo: los de datos son todos iguales y sobran */
        for (uint32_t s = 0; s < nsec; s++) { int z = 1; for (int i = 1; i < 512; i++) if (img[s * 512 + i] != img[s * 512]) z = 0; if (!z) u[nu++] = s; }
        for (vuelta = 0; vuelta < N; vuelta++) {
            alarm(5); leidos = 0;
            for (uint32_t k = 1 + rnd() % 12; k--; ) { uint32_t s = rnd() % 4 ? u[rnd() % (nu < 40 ? nu : 40)] : u[rnd() % nu], o = s * 512 + rnd() % 512; uint32_t w = rnd() % 5; if (w < 2) img[o] = (uint8_t)rnd(); else if (w == 2) img[o] ^= (uint8_t)(1u << (rnd() & 7)); else if (w == 3) img[o] = 0xFF; else img[o] = 0; }
            if (f < 2) fat(); else hfs();
            alarm(0); memcpy(img, sem, (size_t)nsec * 512);
        }
        free(img); free(sem); free(u);
    }
    free(bin); printf("fuzz_maquinas_1233: OK (%ld discos de cada clase)\n", N); return 0;
}
