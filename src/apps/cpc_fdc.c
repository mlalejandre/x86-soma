/* SOMA_736_AMSTRAD_CPC: la disquetera del CPC: el controlador NEC uPD765 (sin DMA: los datos pasan byte a byte por su registro, y
 * aqui estan siempre listos) y los .dsk (el formato de CPCEMU y el extendido, que guarda cada sector con su largo y sus errores, que
 * usan las protecciones). Las ordenes de AMSDOS y de los cargadores: SPECIFY, SENSE DRIVE STATUS, RECALIBRATE, SEEK, SENSE
 * INTERRUPT STATUS, READ ID, READ DATA (y DELETED y TRACK), WRITE DATA (se escribe en el .dsk en memoria) y FORMAT TRACK (se acepta).
 * Solo hay unidad A; la B dice "no lista". Ver cpc.h. */
#include "cpc.h"

static int igual(const uint8_t *a, const char *b) { while (*b) if (*a++ != (uint8_t)*b++) return 0; return 1; }
int cpc_es_dsk(const uint8_t *d, uint32_t n) { return n >= 0x100 && (igual(d, "MV - CPC") || igual(d, "EXTENDED CPC DSK")); }

int cpc_dsk_prepara(struct cpc *c)
{
    for (int i = 0; i < CPC_PISTAS * 2; i++) c->pista_off[i] = 0;
    c->pistas = c->caras = 0;
    if (!c->dsk || !cpc_es_dsk(c->dsk, c->dsk_tam)) return -1;
    const uint8_t *d = c->dsk;
    c->dsk_ext = d[0] == 'E';
    int pistas = d[0x30], caras = d[0x31];
    if (caras < 1 || caras > 2 || pistas < 1) return -1;
    if (pistas > CPC_PISTAS) pistas = CPC_PISTAS;
    uint32_t off = 0x100, fijo = (uint32_t)(d[0x32] | d[0x33] << 8);
    for (int t = 0; t < pistas; t++) for (int s = 0; s < caras; s++) {
        uint32_t tam = c->dsk_ext ? (uint32_t)d[0x34 + t * caras + s] * 256u : fijo;
        if (tam && off + 0x100 <= c->dsk_tam && igual(d + off, "Track-Info")) c->pista_off[t * 2 + s] = off;
        off += tam;
    }
    c->pistas = pistas; c->caras = caras;
    return 0;
}
/* el sector k de una pista: su informacion (8 bytes) y donde estan sus datos */
static const uint8_t *info(const struct cpc *c, uint32_t po, int k, uint32_t *off, uint32_t *largo)
{
    const uint8_t *t = c->dsk + po;
    int ns = t[0x15]; if (ns > 29) ns = 29;
    if (k < 0 || k >= ns) return 0;
    uint32_t o = po + 0x100;
    for (int i = 0; i <= k; i++) {
        const uint8_t *s = t + 0x18 + i * 8;
        uint32_t l = c->dsk_ext ? (uint32_t)(s[6] | s[7] << 8) : 128u << (t[0x14] & 7);
        if (c->dsk_ext && !l) l = 128u << (s[3] & 7);
        if (i == k) {
            uint32_t real = 128u << (s[3] & 7); if (s[3] > 7) real = 0x8000;
            if (l > real) l = real;                                   /* las copias de un sector "debil": la primera */
            if (o + l > c->dsk_tam) l = o < c->dsk_tam ? c->dsk_tam - o : 0;
            *off = o; *largo = l; return s;
        }
        o += l;
    }
    return 0;
}
static int sectores(const struct cpc *c, uint32_t po) { int n = c->dsk[po + 0x15]; return n > 29 ? 29 : n; }
static uint32_t pista_de(const struct cpc *c, int p, int cara)
{
    if (p < 0 || p >= c->pistas || cara < 0 || cara >= c->caras) return 0;
    return c->pista_off[p * 2 + cara];
}
uint8_t *cpc_sector(struct cpc *c, int pista, int cara, uint8_t r, uint32_t *largo)
{
    uint32_t po = pista_de(c, pista, cara); if (!po) return 0;
    for (int k = 0; k < sectores(c, po); k++) { uint32_t o, l; const uint8_t *s = info(c, po, k, &o, &l); if (s && s[2] == r) { *largo = l; return c->dsk + o; } }
    return 0;
}
uint8_t cpc_primer_sector(struct cpc *c, int pista, int cara)
{
    uint32_t po = pista_de(c, pista, cara);
    if (!po || !sectores(c, po)) return 0;
    uint32_t o, l; const uint8_t *s = info(c, po, 0, &o, &l);
    return s ? s[2] : 0;
}

/* ---------------------------------------------------------------- el controlador */
static int largo_orden(uint8_t v)
{
    switch (v & 0x1F) {
    case 0x02: case 0x05: case 0x06: case 0x09: case 0x0C: case 0x11: case 0x19: case 0x1D: return 9;
    case 0x03: return 3;
    case 0x04: case 0x07: case 0x0A: return 2;
    case 0x08: return 1;
    case 0x0D: return 6;
    case 0x0F: return 3;
    default: return 1;
    }
}
static int lista(const struct cpc *c, int u) { return u == 0 && c->dsk && c->pistas > 0; }
static void resultado(struct cpc_fdc *f, int n, const uint8_t *v) { for (int i = 0; i < n; i++) f->res[i] = v[i]; f->largo_res = n; f->nres = 0; f->fase = 3; }
static void fin_datos(struct cpc *c, uint8_t st0, uint8_t st1, uint8_t st2)
{
    struct cpc_fdc *f = &c->fdc;
    uint8_t v[7] = { (uint8_t)(st0 | (f->cara << 2) | f->unidad), st1, st2, f->c, f->h, f->r, f->n };
    resultado(f, 7, v);
}
/* busca el sector R de la pista en curso y prepara su transferencia; 0 si no esta */
static int prepara_sector(struct cpc *c)
{
    struct cpc_fdc *f = &c->fdc;
    uint32_t po = pista_de(c, f->pista[0], f->cara);
    if (!po) return 0;
    for (int k = 0; k < sectores(c, po); k++) {
        uint32_t o, l; const uint8_t *s = info(c, po, k, &o, &l);
        if (!s || s[2] != f->r || s[0] != f->c) continue;
        f->off_sec = o; f->largo_sec = l; f->pos = 0; f->st1_sec = s[4]; f->st2_sec = s[5];
        f->ultimo = k;
        return 1;
    }
    return 0;
}
/* READ/WRITE: el siguiente sector, o el final (en el CPC siempre acaba por "fin de cilindro": nadie da el TC) */
static void siguiente(struct cpc *c)
{
    struct cpc_fdc *f = &c->fdc;
    uint8_t e1 = (uint8_t)(f->st1_sec & 0x25), e2 = (uint8_t)(f->st2_sec & 0x61);
    if (e1 & 0x20) { fin_datos(c, 0x40, e1, e2); return; }                     /* error de datos (protecciones): se dice */
    if (f->r == f->eot) { fin_datos(c, 0x40, (uint8_t)(0x80 | e1), e2); return; }
    f->r++;
    if (!prepara_sector(c)) { fin_datos(c, 0x40, 0x04, 0x00); return; }
}
static void ejecuta(struct cpc *c)
{
    struct cpc_fdc *f = &c->fdc;
    uint8_t o = f->cmd[0], cod = o & 0x1F;
    f->orden = cod;
    f->unidad = f->cmd[1] & 1; f->cara = (f->cmd[1] >> 2) & 1;
    switch (cod) {
    case 0x03: f->fase = 0; return;                                         /* SPECIFY */
    case 0x04: {                                                            /* SENSE DRIVE STATUS */
        uint8_t st3 = (uint8_t)(f->cmd[1] & 7);
        if (lista(c, f->unidad)) st3 |= (uint8_t)(0x20 | (f->pista[0] == 0 ? 0x10 : 0) | (c->caras > 1 ? 0x08 : 0));
        resultado(f, 1, &st3); return; }
    case 0x07: case 0x0F: {                                                 /* RECALIBRATE, SEEK */
        if (lista(c, f->unidad)) { f->pista[f->unidad] = cod == 0x07 ? 0 : f->cmd[2]; f->st0_int = (uint8_t)(0x20 | f->unidad); }
        else f->st0_int = (uint8_t)(0x68 | f->unidad);
        f->hay_int = 1; f->fase = 0; return; }
    case 0x08: {                                                            /* SENSE INTERRUPT STATUS */
        if (f->hay_int) { uint8_t v[2] = { f->st0_int, f->pista[f->st0_int & 1] }; f->hay_int = 0; resultado(f, 2, v); }
        else { uint8_t v = 0x80; resultado(f, 1, &v); }
        return; }
    case 0x0A: {                                                            /* READ ID */
        uint32_t po = lista(c, f->unidad) ? pista_de(c, f->pista[0], f->cara) : 0;
        if (!po || !sectores(c, po)) { uint8_t v[7] = { (uint8_t)(0x40 | (lista(c, f->unidad) ? 0 : 0x08) | f->cara << 2 | f->unidad), 0x01, 0, 0, 0, 0, 0 }; resultado(f, 7, v); return; }
        f->ultimo = (f->ultimo + 1) % sectores(c, po);
        uint32_t of, l; const uint8_t *s = info(c, po, f->ultimo, &of, &l);
        uint8_t v[7] = { (uint8_t)(f->cara << 2 | f->unidad), 0, 0, s[0], s[1], s[2], s[3] };
        resultado(f, 7, v); return; }
    case 0x02: case 0x06: case 0x0C: case 0x05: case 0x09: {               /* READ TRACK, READ DATA, READ DELETED, WRITE DATA, WRITE DELETED */
        f->c = f->cmd[2]; f->h = f->cmd[3]; f->r = f->cmd[4]; f->n = f->cmd[5]; f->eot = f->cmd[6];
        if (!lista(c, f->unidad)) { fin_datos(c, 0x48, 0, 0); return; }
        if (cod == 0x02) {                                                  /* READ TRACK: desde el primero */
            uint32_t po = pista_de(c, f->pista[0], f->cara); uint32_t of, l; const uint8_t *s = po && sectores(c, po) ? info(c, po, 0, &of, &l) : 0;
            if (!s) { fin_datos(c, 0x40, 0x01, 0); return; }
            f->r = s[2]; f->c = s[0];
        }
        if (!prepara_sector(c)) { fin_datos(c, 0x40, 0x04, 0x00); return; }
        f->fase = cod == 0x05 || cod == 0x09 ? 2 : 1;
        if (!f->largo_sec) siguiente(c);
        return; }
    case 0x0D:                                                              /* FORMAT TRACK: se reciben los C H R N y se acepta */
        f->n = f->cmd[2];
        if (!lista(c, f->unidad)) { fin_datos(c, 0x48, 0, 0); return; }
        f->formatea = f->cmd[3] * 4; f->fase = 2;
        if (!f->formatea) fin_datos(c, 0, 0, 0);
        return;
    default: { uint8_t v = 0x80; resultado(f, 1, &v); return; }            /* orden que no existe */
    }
}
uint8_t cpc_fdc_estado(struct cpc *c)
{
    struct cpc_fdc *f = &c->fdc;
    switch (f->fase) {
    case 1: return 0xF0;
    case 2: return 0xB0;
    case 3: return 0xD0;
    default: return (uint8_t)(0x80 | (f->ncmd ? 0x10 : 0));
    }
}
uint8_t cpc_fdc_lee(struct cpc *c)
{
    struct cpc_fdc *f = &c->fdc;
    if (f->fase == 1) {
        uint8_t v = f->pos < f->largo_sec && f->off_sec + f->pos < c->dsk_tam ? c->dsk[f->off_sec + f->pos] : 0;
        if (++f->pos >= f->largo_sec) siguiente(c);
        return v;
    }
    if (f->fase == 3) {
        uint8_t v = f->res[f->nres++];
        if (f->nres >= f->largo_res) f->fase = 0;
        return v;
    }
    return 0xFF;
}
void cpc_fdc_escribe(struct cpc *c, uint8_t v)
{
    struct cpc_fdc *f = &c->fdc;
    if (f->fase == 2) {
        if (f->orden == 0x0D) { if (--f->formatea <= 0) fin_datos(c, 0, 0, 0); return; }
        if (f->pos < f->largo_sec && f->off_sec + f->pos < c->dsk_tam) c->dsk[f->off_sec + f->pos] = v;
        if (++f->pos >= f->largo_sec) siguiente(c);
        return;
    }
    if (f->fase != 0) return;
    if (!f->ncmd) f->largo = largo_orden(v);
    f->cmd[f->ncmd++] = v;
    if (f->ncmd >= f->largo) { f->ncmd = 0; ejecuta(c); }
}
