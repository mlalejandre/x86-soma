/* SOMA_1219_PC_CD: ver pc_cd.h. Escrito a partir de ISO 9660 (ECMA-119), la especificacion de MSCDEX y la lista de interrupciones de Ralf Brown. */
#include "pc_cd.h"
#include "pc_son.h"

static uint32_t l32(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static int pide(struct pc_cd *d, uint32_t op, uint32_t lba, uint32_t n, uint8_t *b) { d->o.op = op; d->o.off = lba; d->o.n = n; d->o.res = -1; return !d->pide || d->pide(d->ctx, &d->o, b) ? -1 : d->o.res; }
void pcd_reinicia(struct pc_cd *d) { static const uint8_t K[8] = { 0, 255, 1, 255, 2, 0, 3, 0 }; d->letra = -1; d->suena = d->pausa = 0; d->ult[0] = d->ult[1] = 0; __builtin_memcpy(d->canal, K, 8); }
void pcd_disco(struct pc_cd *d, int hay)
{
    d->hay = 0; d->cambiado = 1; d->veces++; d->suena = d->pausa = 0; d->a_n = 0; d->u_ruta[0] = 1; d->u_ruta[1] = 0; for (int i = 0; i < PCD_CACHE; i++) d->c[i].uso = 0;
    if (!hay || pide(d, PCR_CD_TOC, 0, 0, d->d) != (int)sizeof d->toc) return;
    __builtin_memcpy(&d->toc, d->d, sizeof d->toc); if (d->toc.n < 1 || d->toc.n > 99) return;
    d->hay = 1;
}
static const uint8_t *sector(struct pc_cd *d, uint32_t lba)
{
    int k = 0; if (!d->hay) return 0;
    for (int i = 0; i < PCD_CACHE; i++) { if (d->c[i].uso && d->c[i].lba == lba) { d->c[i].uso = ++d->uso; return d->c[i].d; } if (d->c[i].uso < d->c[k].uso) k = i; }
    d->c[k].uso = 0; if (pide(d, PCR_CD_LEE, lba, 1, d->d) != 2048) return 0;
    __builtin_memcpy(d->c[k].d, d->d, 2048); d->c[k].lba = lba; d->c[k].uso = ++d->uso; return d->c[k].d;
}

/* ---------------------------------------------------------------- ISO 9660 */
static const uint8_t *volumen(struct pc_cd *d) { const uint8_t *v = sector(d, 16); return v && v[0] == 1 && !__builtin_memcmp(v + 1, "CD001", 5) ? v : 0; }
int pcd_etiqueta(struct pc_cd *d, uint8_t *t) { const uint8_t *v = volumen(d); if (!v || v[40] == ' ') return -1; __builtin_memcpy(t, v + 40, 11); return 0; }
/* de un registro de carpeta a una entrada de DOS; 0 si no es un archivo que ensenar (. y ..) */
static int entrada(const uint8_t *r, struct pcr_ent *e)
{
    uint32_t n = r[32]; const uint8_t *s = r + 33; if (r[0] < 34 || 33 + n > r[0] || !n || (n == 1 && s[0] < 2)) return 0;
    int i = 0; uint32_t k = 0, p = n; for (uint32_t j = 0; j < n; j++) if (s[j] == ';') { n = j; break; }
    for (uint32_t j = 0; j < n; j++) if (s[j] == '.') p = j;
    if (p > n) p = n;
    __builtin_memset(e, 0, sizeof *e); __builtin_memset(e->nombre, ' ', 11);
#define LETRA(c) ((uint8_t)((c) >= 'a' && (c) <= 'z' ? (c) - 32 : (c) <= ' ' || (c) == '.' ? '_' : (c)))
    for (k = 0; k < p && i < 8; k++) e->nombre[i++] = LETRA(s[k]);
    for (k = p + 1, i = 8; k < n && i < 11; k++) e->nombre[i++] = LETRA(s[k]);
#undef LETRA
    e->attr = (uint8_t)((r[25] & 2 ? 0x10 : 0x01) | (r[25] & 1 ? 2 : 0)); e->tam = r[25] & 2 ? 0 : l32(r + 10);
    e->fecha = (uint16_t)((r[18] < 80 ? 0 : (r[18] - 80) << 9) | (r[19] & 15) << 5 | (r[20] & 31)); e->hora = (uint16_t)((r[21] & 31) << 11 | (r[22] & 63) << 5 | (r[23] & 63) >> 1);
    return 1;
}
/* recorre la carpeta (lba, tam): f devuelve 1 para parar. -1: no se puede leer */
static int recorre(struct pc_cd *d, uint32_t lba, uint32_t tam, int (*f)(void *x, const struct pcr_ent *e, const uint8_t *r), void *x)
{
    if (tam > (4u << 20)) return -1;
    for (uint32_t s = 0; s < (tam + 2047) / 2048; s++) {
        uint8_t copia[2048]; const uint8_t *b = sector(d, lba + s); if (!b) return -1;
        __builtin_memcpy(copia, b, sizeof copia);
        for (uint32_t o = 0; o + 34 <= 2048 && copia[o] >= 34 && o + copia[o] <= 2048; o += copia[o]) { struct pcr_ent e; if (entrada(copia + o, &e) && f(x, &e, copia + o)) return 1; }
    }
    return 0;
}
struct busca { uint8_t n[11]; struct pcr_ent e; uint32_t lba, tam; };
static int es_el(void *x, const struct pcr_ent *e, const uint8_t *r) { struct busca *b = (struct busca *)x; if (__builtin_memcmp(b->n, e->nombre, 11)) return 0; b->e = *e; b->lba = l32(r + 2) + r[1]; b->tam = l32(r + 10); return 1; }
static int halla(struct pc_cd *d, const char *ruta)            /* deja en u_* lo que hay en esa ruta. 0, -2 no esta el archivo, -3 no esta la carpeta */
{
    uint32_t i = 0; while (ruta[i] && ruta[i] == d->u_ruta[i]) i++;
    if (!ruta[i] && !d->u_ruta[i]) return 0;
    const uint8_t *v = volumen(d); if (!v) return -21;
    uint32_t lba = l32(v + 158) + v[157], tam = l32(v + 166); struct busca b; __builtin_memset(&b, 0, sizeof b); b.e.attr = 0x10; b.lba = lba; b.tam = tam; const char *p = ruta;
    d->u_ruta[0] = 1; d->u_ruta[1] = 0;
    while (*p == '\\') p++;
    while (*p) {
        if (!(b.e.attr & 0x10)) return -3;
        int k = 0; __builtin_memset(b.n, ' ', 11); for (; *p && *p != '\\' && *p != '.'; p++) if (k < 8) b.n[k++] = (uint8_t)*p;
        if (*p == '.') for (p++, k = 8; *p && *p != '\\'; p++) if (k < 11) b.n[k++] = (uint8_t)*p;
        while (*p == '\\') p++;
        int r = recorre(d, b.lba, b.tam, es_el, &b); if (r < 0) return -31;
        if (!r) return *p ? -3 : -2;
    }
    d->u_lba = b.lba; d->u_tam = b.tam; d->u_e = b.e; for (i = 0; ruta[i] && i + 1 < PCR_RUTA; i++) d->u_ruta[i] = ruta[i];
    d->u_ruta[i] = 0; return 0;
}
struct lista { struct pcr_ent *e; uint32_t salta, n, cabe, mas; };
static int apunta(void *x, const struct pcr_ent *e, const uint8_t *r) { struct lista *l = (struct lista *)x; (void)r; if (l->salta) { l->salta--; return 0; } if (l->n == l->cabe) { l->mas = 1; return 1; } l->e[l->n++] = *e; return 0; }
int pcd_archivo(struct pc_cd *d, struct pcr_op *o, uint8_t *b)
{
    int e; o->res = -21; if (!d->hay) return 0;
    switch (o->op) {
    case PCR_ATTR: if (!(e = halla(d, o->ruta))) o->e = d->u_e; o->res = e; return 0;
    case PCR_LISTA: {
        if ((e = halla(d, o->ruta))) { o->res = e; return 0; }
        if (!(d->u_e.attr & 0x10)) { o->res = -3; return 0; }
        struct lista l = { (struct pcr_ent *)(void *)b, o->off, 0, PCR_ENTS, 0 }; if (recorre(d, d->u_lba, d->u_tam, apunta, &l) < 0) { o->res = -31; return 0; }
        o->res = (int32_t)l.n; o->mas = l.mas; return 0; }
    case PCR_LEE: {
        if ((e = halla(d, o->ruta))) { o->res = e; return 0; }
        if (d->u_e.attr & 0x10) { o->res = -5; return 0; }
        uint32_t n = o->n > PCR_MAX ? PCR_MAX : o->n, off = o->off, h = 0; if (off >= d->u_tam) { o->res = 0; return 0; }
        if (n > d->u_tam - off) n = d->u_tam - off;
        while (h < n) {
            uint32_t s = d->u_lba + (off + h) / 2048, q = (off + h) & 2047, k;
            if (!q && n - h >= 4096) {                         /* lo grande, de golpe */
                k = (n - h) / 2048; if (k > 31) k = 31;
                if (pide(d, PCR_CD_LEE, s, k, d->d) != (int)(k * 2048)) { o->res = -31; return 0; }
                __builtin_memcpy(b + h, d->d, k * 2048); h += k * 2048; continue;
            }
            const uint8_t *p = sector(d, s); if (!p) { o->res = -31; return 0; }
            k = 2048 - q; if (k > n - h) k = n - h;
            __builtin_memcpy(b + h, p + q, k); h += k;
        }
        o->res = (int32_t)n; return 0; }
    case PCR_SITIO: o->total = d->toc.fin * 2; o->mas = 0; o->res = 0; return 0;
    default: o->res = -19; return 0;                           /* un CD no se escribe */
    }
}

/* ---------------------------------------------------------------- la musica */
void pcd_mezcla(struct pc_cd *d, int32_t *i, int32_t *r)
{
    if (!d->suena || d->pausa) return;
    d->fase += 44100;
    if (d->fase >= PCS_HZ) {
        d->fase -= PCS_HZ;
        if (d->pos >= d->fin) { d->suena = 0; d->ult[0] = d->ult[1] = 0; return; }
        if (d->pos < d->a_lba || d->pos >= d->a_lba + d->a_n) {
            uint32_t k = d->fin - d->pos > PCD_CRUDOS ? PCD_CRUDOS : d->fin - d->pos; int e = pide(d, PCR_CD_CRUDO, d->pos, k, d->a); if (e < 2352) { d->suena = 0; return; }
            d->a_lba = d->pos; d->a_n = (uint32_t)e / 2352;
        }
        const uint8_t *p = d->a + (d->pos - d->a_lba) * 2352u + d->sub * 4; int16_t s[2] = { (int16_t)(p[0] | p[1] << 8), (int16_t)(p[2] | p[3] << 8) };
        for (int k = 0; k < 2; k++) d->ult[k] = (int16_t)(s[d->canal[k * 2] & 1] * d->canal[k * 2 + 1] / 255);
        if (++d->sub == 588) { d->sub = 0; d->pos++; }
    }
    *i += d->ult[0]; *r += d->ult[1];
}
uint32_t pcd_pista(const struct pc_cd *d, uint32_t lba) { uint32_t k = 0; for (uint32_t i = 0; i < d->toc.n; i++) if (d->toc.p[i].lba <= lba) k = i; return k; }

int pcd_toca(struct pc_cd *d, uint32_t ini, uint32_t fin)
{
    if (!d->hay || ini >= d->toc.fin || !d->toc.p[pcd_pista(d, ini)].audio) return 0;
    if (fin > d->toc.fin) fin = d->toc.fin;
    d->ini = d->pos = ini; d->fin = fin; d->sub = 0; d->fase = 0; d->suena = fin > ini; d->pausa = 0; return 1;
}
int pcd_sectores(struct pc_cd *d, uint32_t lba, uint32_t n, uint8_t *b, int crudo)
{
    uint32_t t = crudo ? 2352 : 2048; if (!d->hay || !n || n > 27 || pide(d, crudo ? PCR_CD_CRUDO : PCR_CD_LEE, lba, n, d->d) != (int)(n * t)) return -1;
    __builtin_memcpy(b, d->d, n * t); return 0;
}

/* ---------------------------------------------------------------- el controlador del lector y MSCDEX */
static uint32_t g16(struct pcc *c, uint32_t a) { return pcc_l16(c, a); }
static uint32_t g32(struct pcc *c, uint32_t a) { return g16(c, a) | g16(c, a + 2) << 16; }
static void p8(struct pcc *c, uint32_t a, uint32_t v) { pcc_e8(c, a, (uint8_t)v); }
static void p16(struct pcc *c, uint32_t a, uint32_t v) { pcc_e16(c, a, (uint16_t)v); }
static void p32(struct pcc *c, uint32_t a, uint32_t v) { p16(c, a, v); p16(c, a + 2, v >> 16); }
static uint32_t lineal(uint32_t fp) { return ((fp >> 16) << 4) + (fp & 0xFFFF); }
static uint32_t rojo(uint32_t lba) { lba += 150; return lba / 4500 << 16 | lba / 75 % 60 << 8 | lba % 75; }             /* minuto, segundo y cuadro */
static uint32_t de_modo(uint32_t v, int modo) { if (!modo) return v; v = (v >> 16 & 255) * 4500 + (v >> 8 & 255) * 75 + (v & 255); return v < 150 ? 0 : v - 150; }
#define E_LISTO 0x8002u
#define E_ORDEN 0x8003u
#define E_SECTOR 0x8008u
static uint32_t lee_a(struct pc_cd *d, struct pcc *c, uint32_t a, uint32_t lba, uint32_t n, int crudo)
{
    uint32_t t = crudo ? 2352 : 2048; if (!d->hay) return E_LISTO;
    while (n) {
        uint32_t k = n > 27 ? 27 : n; if (lba >= d->toc.fin) return E_SECTOR;
        if (pide(d, crudo ? PCR_CD_CRUDO : PCR_CD_LEE, lba, k, d->d) != (int)(k * t)) return E_SECTOR;
        for (uint32_t i = 0; i < k * t; i++) p8(c, a + i, d->d[i]);
        a += k * t; lba += k; n -= k;
    }
    return 0x100;
}
static uint32_t pregunta(struct pc_cd *d, struct pcc *c, uint32_t b)            /* IOCTL de entrada */
{
    uint32_t q = pcc_l8(c, b), pos = d->suena ? d->pos : 0; if (q >= 7 && q != 9 && q != 6 && !d->hay) return E_LISTO;
    switch (q) {
    case 0: p32(c, b + 1, d->cab); break;
    case 1: p32(c, b + 2, pcc_l8(c, b + 1) ? rojo(pos) : pos); break;
    case 4: for (uint32_t i = 0; i < 8; i++) p8(c, b + 1 + i, d->canal[i]); break;
    case 5: p8(c, b + 1, 0); break;
    case 6: p32(c, b + 1, 0x316u | (d->hay ? 0 : 0x800u)); break;
    case 7: p16(c, b + 2, pcc_l8(c, b + 1) ? 2352 : 2048); break;
    case 8: p32(c, b + 1, d->toc.fin); break;
    case 9: p8(c, b + 1, d->cambiado ? 0xFF : 1); d->cambiado = 0; break;
    case 10: p8(c, b + 1, d->toc.p[0].num); p8(c, b + 2, d->toc.p[d->toc.n - 1].num); p32(c, b + 3, rojo(d->toc.fin)); break;
    case 11: { uint32_t k = pcc_l8(c, b + 1); uint32_t i = 0; while (i < d->toc.n && d->toc.p[i].num != k) i++;
        if (i == d->toc.n) return E_SECTOR;
        p32(c, b + 2, rojo(d->toc.p[i].lba)); p8(c, b + 6, d->toc.p[i].audio ? 0x00 : 0x40); break; }
    case 12: { uint32_t i = pcd_pista(d, pos), n = d->toc.p[i].num, r = pos - d->toc.p[i].lba, a = rojo(pos); p8(c, b + 1, d->toc.p[i].audio ? 0x01 : 0x41); p8(c, b + 2, n / 10 << 4 | n % 10); p8(c, b + 3, 1);
        p8(c, b + 4, r / 4500); p8(c, b + 5, r / 75 % 60); p8(c, b + 6, r % 75); p8(c, b + 7, 0); p8(c, b + 8, a >> 16); p8(c, b + 9, a >> 8); p8(c, b + 10, a); break; }
    case 14: p8(c, b + 1, 0); for (uint32_t i = 2; i < 11; i++) p8(c, b + i, 0); break;
    case 15: p16(c, b + 1, d->suena && d->pausa); p32(c, b + 3, rojo(d->ini)); p32(c, b + 7, rojo(d->fin)); break;
    default: return E_ORDEN;
    }
    return 0x100;
}
static void peticion(struct pc_cd *d, struct pcc *c, uint32_t r)                 /* una peticion al controlador, en r */
{
    uint32_t e, m = pcc_l8(c, r + 13);
    switch (pcc_l8(c, r + 2)) {
    case 3: e = pregunta(d, c, lineal(g32(c, r + 14))); break;
    case 12: { uint32_t b = lineal(g32(c, r + 14)); e = 0x100; switch (pcc_l8(c, b)) { case 0: case 1: case 5: break; case 2: d->suena = 0; break; case 3: for (uint32_t i = 0; i < 8; i++) d->canal[i] = pcc_l8(c, b + 1 + i); break; default: e = E_ORDEN; break; } break; }
    case 7: case 11: case 13: case 14: case 130: case 131: e = 0x100; if (pcc_l8(c, r + 2) == 131) { d->suena = 0; } break;       /* seek y las que no cuentan */
    case 128: e = lee_a(d, c, lineal(g32(c, r + 14)), de_modo(g32(c, r + 20), (int)m), g16(c, r + 18), pcc_l8(c, r + 24) & 1); break;
    case 132: { uint32_t a = de_modo(g32(c, r + 14), (int)m), n = g32(c, r + 18); if (!d->hay) { e = E_LISTO; break; } if (a >= d->toc.fin || !d->toc.p[pcd_pista(d, a)].audio) { e = E_SECTOR; break; }
        (void)pcd_toca(d, a, n > d->toc.fin - a ? d->toc.fin : a + n); e = 0x100; break; }
    case 133: if (d->suena && !d->pausa) d->pausa = 1; else d->suena = d->pausa = 0; e = 0x100; break;      /* la primera vez, pausa; la segunda, se acabo */
    case 136: if (d->suena && d->pausa) { d->pausa = 0; e = 0x100; } else e = 0x800C; break;
    default: e = E_ORDEN; break;
    }
    p16(c, r + 3, e | (d->suena && !d->pausa ? 0x200u : 0));
}
int pcd_int2f(struct pc_cd *d, struct pc_maq *m)
{
    struct pcc *c = &m->c; uint32_t al = c->r[PC_AX].b[0], esbx = c->s[PC_ES].base + c->r[PC_BX].w; if (d->letra < 0) return -1;
    if (al >= 2 && al != 0x0B && al != 0x0C && al != 0x0D && c->r[PC_CX].w != (uint32_t)d->letra) return 15;      /* no es un CD-ROM */
    switch (al) {
    case 0x00: c->r[PC_BX].w = 1; c->r[PC_CX].w = (uint16_t)d->letra; return 0;
    case 0x01: p8(c, esbx, 0); p32(c, esbx + 1, d->cab); return 0;
    case 0x02: case 0x03: case 0x04: { const uint8_t *v = volumen(d); if (!v) return 21; for (uint32_t i = 0; i < 37; i++) { uint8_t ch = v[702 + (al - 2) * 37 + i]; p8(c, esbx + i, ch == ' ' ? 0 : ch); } p8(c, esbx + 37, 0); return 0; }
    case 0x05: { const uint8_t *v = c->r[PC_DX].w < 64 ? sector(d, 16u + c->r[PC_DX].w) : 0; if (!v) return 21; for (uint32_t i = 0; i < 2048; i++) p8(c, esbx + i, v[i]); c->r[PC_AX].w = v[0] == 1 ? 1 : v[0] == 0xFF ? 0xFF : 0; return 0; }
    case 0x08: { uint32_t e = lee_a(d, c, esbx, (uint32_t)c->r[PC_SI].w << 16 | c->r[PC_DI].w, c->r[PC_DX].w, 0); return e == 0x100 ? 0 : e == E_LISTO ? 21 : 27; }
    case 0x0B: c->r[PC_BX].w = 0xADAD; c->r[PC_AX].w = c->r[PC_CX].w == (uint32_t)d->letra ? 0x5AD8 : 0; return 0;
    case 0x0C: c->r[PC_BX].w = 0x0217; return 0;
    case 0x0D: p8(c, esbx, (uint32_t)d->letra); return 0;
    case 0x0E: if (!c->r[PC_BX].w) { c->r[PC_DX].w = 0x0100; } return 0;
    case 0x0F: { char r[PCR_RUTA]; uint32_t i = 0; for (; i + 1 < PCR_RUTA; i++) { uint8_t ch = pcc_l8(c, esbx + i); if (!ch) break; r[i] = (char)(ch >= 'a' && ch <= 'z' ? ch - 32 : ch); } r[i] = 0;
        const char *s = r; if (s[0] && s[1] == ':') s += 2;
        int e = halla(d, s); if (e) return -e;
        uint32_t t = ((uint32_t)c->r[PC_SI].w << 4) + c->r[PC_DI].w; for (i = 0; i < 40; i++) p8(c, t + i, 0);
        p8(c, t, 34); p32(c, t + 2, d->u_lba); p32(c, t + 10, d->u_tam); p8(c, t + 25, d->u_e.attr & 0x10 ? 2 : 0); c->r[PC_AX].w = 1; return 0; }
    case 0x10: peticion(d, c, esbx); return 0;
    default: return 1;
    }
}
