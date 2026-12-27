/* SOMA_1219_PC_CD: ver pc_cdimg.h. El .cue lo entiende disco.c, el mismo de las consolas con CD. */
#include <stddef.h>
#include "pc_cdimg.h"
#include "disco.h"
#include "fs.h"
#include "mem.h"

#define RUTA 512
struct archivo { char r[RUTA]; uint64_t ini, tam; uint32_t salta; };      /* ini: donde empieza en el disco seguido; salta: cabecera de un .wav */
static struct { struct archivo *a; int na, n; uint32_t fin; struct disco_pista p[DISCO_PISTAS]; } g;
static uint32_t l32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int acaba(const char *r, const char *e) { uint32_t n = 0, k = 0; while (r[n]) n++; while (e[k]) k++; if (n < k) return 0; for (uint32_t i = 0; i < k; i++) if ((r[n - k + i] | 32) != e[i] && r[n - k + i] != e[i]) return 0; return 1; }
static void une(char *o, const char *dir, const char *s)        /* la carpeta de dir y el archivo s (sin su ruta: la que tenia al grabarse no vale aqui) */
{
    uint32_t n = 0, b = 0, i = 0; const char *q = s; for (; dir[i] && i + 1 < RUTA; i++) if (dir[i] == '/') b = i + 1;
    for (; *s; s++) if (*s == '/' || *s == '\\') q = s + 1;
    for (; n < b; n++) o[n] = dir[n];
    while (*q && n + 1 < RUTA) o[n++] = *q++;
    o[n] = 0;
}
void pci_cierra(void) { if (g.a) kfree(g.a); g.a = 0; g.na = g.n = 0; g.fin = 0; }
uint32_t pci_sectores(void) { return g.n ? g.fin : 0; }
int pci_audio(void) { int n = 0; for (int i = 0; i < g.n; i++) n += g.p[i].tipo == DP_AUDIO; return n; }
static int mira(const char *r, uint32_t off) { uint8_t b[6]; return vfs_read_at(r, off, b, 6) == 6 && !memcmp(b + 1, "CD001", 5); }
int pci_abre(const char *ruta, const char **error)
{
    pci_cierra(); *error = "No se encuentra la imagen del CD.";
    int t = vfs_size(ruta); if (t < 0) return -1;
    struct disco_cue *c = 0; uint8_t *cab = (uint8_t *)kmalloc(DISCO_CAB); uint64_t tam[DISCO_ARCH]; int mal = 1, cue = acaba(ruta, ".cue"), na = 1;
    *error = "No hay memoria para leer el CD."; if (!cab) return -1;
    if (cue || !mira(ruta, 16u * 2048)) {                          /* un .cue, o un volcado de 2352 sin el suyo */
        c = (struct disco_cue *)kmalloc(sizeof *c); if (!c) { kfree(cab); return -1; }
        if (cue) {
            uint32_t n = 0; char *b = t <= 65536 ? vfs_read_alloc(ruta, &n) : 0; *error = "Ese .cue no se entiende."; mal = !b || disco_cue(b, n, c); if (b) kfree(b);
        } else {
            int m1 = mira(ruta, 16u * 2352 + 16), m2 = mira(ruta, 16u * 2352 + 24); *error = "Esa imagen no es de un CD-ROM de datos."; memset(c, 0, sizeof *c);
            if ((m1 || m2) && t % 2352 == 0) { mal = 0; c->narch = c->n = 1; c->p[0].num = 1; c->p[0].tipo = m1 ? DP_MODO1 : DP_MODO2; c->p[0].tam_sector = 2352; }
        }
        na = c->narch;
    } else mal = 0;
    if (!mal && !(g.a = (struct archivo *)kmalloc((uint32_t)na * sizeof *g.a))) { *error = "No hay memoria para leer el CD."; mal = 1; }
    for (int i = 0; !mal && i < na; i++) {
        struct archivo *a = &g.a[i]; if (cue) une(a->r, ruta, c->arch[i]); else { uint32_t k = 0; for (; ruta[k] && k + 1 < RUTA; k++) a->r[k] = ruta[k]; a->r[k] = 0; }
        int s = vfs_size(a->r); if (s < 0) { *error = "Falta alg\303\272n archivo de los que dice el .cue: tienen que estar en su carpeta."; mal = 1; break; }
        a->salta = acaba(a->r, ".wav") && s > 44 ? 44 : 0; a->tam = (uint32_t)s - a->salta; if (!c) a->tam -= a->tam % 2048;
        tam[i] = a->tam;
    }
    if (!mal) { *error = "Las pistas de ese CD no cuadran con sus archivos."; mal = !disco_arma(c, tam, cab); }
    if (!mal) {
        uint64_t o = 0; for (int i = 0; i < na; i++) { g.a[i].ini = o; o += g.a[i].tam; }
        g.na = na; g.n = (int)l32(cab + 8); g.fin = l32(cab + 12); if (g.n > DISCO_PISTAS) g.n = DISCO_PISTAS;
        for (int i = 0; i < g.n; i++) { const uint8_t *q = cab + 64 + i * 16; struct disco_pista *p = &g.p[i]; p->num = q[0]; p->tipo = q[1]; p->tam_sector = (uint16_t)(q[2] | q[3] << 8); p->lba = l32(q + 4); p->off = l32(q + 8) - DISCO_CAB; p->sectores = l32(q + 12); }
        *error = 0;
    }
    if (c) kfree(c);
    kfree(cab);
    if (mal) pci_cierra();
    return mal ? -1 : 0;
}
/* n bytes del disco seguido, todos del mismo archivo */
static int crudo(uint64_t off, uint8_t *b, uint32_t n)
{
    for (int i = 0; i < g.na; i++) if (off >= g.a[i].ini && off + n <= g.a[i].ini + g.a[i].tam) return vfs_read_at(g.a[i].r, off - g.a[i].ini + g.a[i].salta, b, n) == (int)n ? 0 : -1;
    return -1;
}
static const struct disco_pista *pista(uint32_t lba) { for (int i = 0; i < g.n; i++) if (lba >= g.p[i].lba && lba - g.p[i].lba < g.p[i].sectores) return &g.p[i]; return 0; }
void pci_atiende(struct pcr_op *o, uint8_t *d)
{
    uint32_t lba = o->off, n = o->n; o->res = -1; if (!g.n) return;
    if (o->op == PCR_CD_TOC) {
        struct pcr_toc t; memset(&t, 0, sizeof t); t.n = (uint32_t)g.n; t.fin = g.fin; for (int i = 0; i < g.n; i++) { t.p[i].lba = g.p[i].lba; t.p[i].num = g.p[i].num; t.p[i].audio = g.p[i].tipo == DP_AUDIO; }
        memcpy(d, &t, sizeof t); o->res = (int32_t)sizeof t; return;
    }
    if (o->op != PCR_CD_LEE && o->op != PCR_CD_CRUDO) return;
    uint32_t t = o->op == PCR_CD_LEE ? 2048 : 2352; if (!n || n > PCR_MAX / t || lba >= g.fin || n > g.fin - lba) return;
    const struct disco_pista *p = pista(lba);
    if (p && p->tam_sector == t && n <= p->sectores - (lba - p->lba)) { if (!crudo(p->off + (uint64_t)(lba - p->lba) * t, d, n * t)) o->res = (int32_t)(n * t); return; }      /* seguidos, de una vez */
    for (uint32_t i = 0; i < n; i++, d += t) {
        p = pista(lba + i); uint32_t salta = 0;
        if (t == 2048) { if (!p || p->tipo == DP_AUDIO) return; salta = p->tipo == DP_MODO1 ? 16 : p->tipo == DP_MODO2 ? 24 : 0; }
        else if (!p || p->tam_sector != 2352) { memset(d, 0, t); continue; }            /* los huecos entre pistas y los datos, en silencio */
        if (crudo(p->off + (uint64_t)(lba + i - p->lba) * p->tam_sector + salta, d, t)) return;
    }
    o->res = (int32_t)(n * t);
}
