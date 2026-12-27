/* SOMA_1220_PC_IDE: ver pc_ide.h. Escrito a partir de las normas ATA-2, ATAPI (SFF-8020i) y MMC, y de la hoja del 82077AA; comparado con QEMU. */
#include "pc_maq.h"
#include "pc_cd.h"
#include "pc_ide.h"

#define US(n) ((uint64_t)(n) * PC_HZ / 1000000u + 1)
#define PON(d, v, n) __builtin_memset(d, v, n)
enum { BSY = 0x80, DRDY = 0x40, DF = 0x20, DSC = 0x10, DRQ = 0x08, ERR = 0x01, ABRT = 0x04, IDNF = 0x10 };
enum { F_NADA, F_ORDEN, F_LEE, F_ESCRIBE, F_GRABA, F_PAQUETE, F_CD, F_CD_DA, F_CD_FIN };       /* ESCRIBE: esperando datos; GRABA: llevandolos fuera; CD_DA: dando; CD_FIN: datos que manda el programa */

/* ---------------------------------------------------------------- los dos canales IDE */
static struct pc_disco *disco(struct pc_maq *m, struct pc_ide_c *k) { if (k->cd || k != &m->ide.k[0]) return 0; struct pc_disco *d = &m->d[2 + (k->dev >> 4 & 1)]; return d->total ? d : 0; }
static int hay(struct pc_maq *m, struct pc_ide_c *k) { return k->cd ? !(k->dev & 0x10) : disco(m, k) != 0; }
static void avisa(struct pc_maq *m, struct pc_ide_c *k) { k->irq = 1; if (!(k->ctl & 2)) pcm_irq(m, 14 + (k == &m->ide.k[1])); }
static void calla(struct pc_maq *m, struct pc_ide_c *k) { if (k->irq) { k->irq = 0; pcm_irq_baja(m, 14 + (k == &m->ide.k[1])); } }
static void luego(struct pc_maq *m, struct pc_ide_c *k, int fase, uint32_t us) { k->fase = (uint8_t)fase; k->st = BSY | (k->st & DSC); k->t = pcm_ahora(m) + US(us); m->c.pide_salir = 1; }
static void firma(struct pc_ide_c *k) { k->cnt = k->sec = 1; k->cl = k->cd ? 0x14 : 0; k->ch = k->cd ? 0xEB : 0; k->dev &= 0x10; k->err = 1; }
static void acaba(struct pc_maq *m, struct pc_ide_c *k, uint8_t err) { k->fase = F_NADA; k->t = 0; k->err = err; k->st = (uint8_t)(DRDY | DSC | (err ? ERR : 0)); avisa(m, k); }
static void w16(uint8_t *b, uint32_t w, uint32_t v) { b[w * 2] = (uint8_t)v; b[w * 2 + 1] = (uint8_t)(v >> 8); }
static void letras(uint8_t *b, uint32_t w, uint32_t n, const char *s) { for (uint32_t i = 0; i < n; i++) b[(w * 2 + i) ^ 1] = (uint8_t)(*s ? *s++ : ' '); }
static uint32_t cilindros(const struct pc_disco *d, uint32_t h, uint32_t s) { uint32_t c = d->total / (h * s); return c > 16383 ? 16383 : c; }
static void identifica(struct pc_ide_c *k, const struct pc_disco *d)
{
    uint8_t *b = k->b; PON(b, 0, 512); letras(b, 10, 20, k->cd ? "SOMAPC-CD-1220" : "SOMAPC-HD-1220"); letras(b, 23, 8, "1.0"); letras(b, 27, 40, k->cd ? "SOMA PC CD-ROM" : "SOMA PC Disco duro");
    w16(b, 48, 1); w16(b, 49, 0x0200); w16(b, 53, 3); w16(b, 64, 3); w16(b, 67, 120); w16(b, 68, 120); w16(b, 80, 0x1E);
    if (k->cd) { w16(b, 0, 0x85C0); w16(b, 82, 0x10); w16(b, 85, 0x10); return; }
    uint32_t e = k->dev >> 4 & 1, c = cilindros(d, 16, 63), a = cilindros(d, k->cab[e], k->spt[e]), t = a * k->cab[e] * k->spt[e];
    w16(b, 0, 0x40); w16(b, 1, c); w16(b, 3, 16); w16(b, 6, 63); w16(b, 20, 3); w16(b, 21, 512); w16(b, 47, 0x8010); w16(b, 51, 0x200);
    w16(b, 54, a); w16(b, 55, k->cab[e]); w16(b, 56, k->spt[e]); w16(b, 57, t); w16(b, 58, t >> 16); w16(b, 59, k->multi ? 0x100u | k->multi : 0); w16(b, 60, d->total); w16(b, 61, d->total >> 16);
}
/* de los registros al sector, y al reves. -1: no existe */
static int donde(struct pc_ide_c *k, const struct pc_disco *d, uint32_t n)
{
    uint32_t e = k->dev >> 4 & 1, v;
    if (k->dev & 0x40) v = (uint32_t)(k->dev & 15) << 24 | (uint32_t)k->ch << 16 | (uint32_t)k->cl << 8 | k->sec;
    else { uint32_t h = k->dev & 15, c = (uint32_t)k->ch << 8 | k->cl; if (!k->sec || k->sec > k->spt[e] || h >= k->cab[e]) return -1; v = (c * k->cab[e] + h) * k->spt[e] + k->sec - 1; }
    if (v >= d->total || n > d->total - v) return -1;
    k->lba = v; return 0;
}
static void apunta(struct pc_ide_c *k, uint32_t v)
{
    uint32_t e = k->dev >> 4 & 1;
    if (k->dev & 0x40) { k->sec = (uint8_t)v; k->cl = (uint8_t)(v >> 8); k->ch = (uint8_t)(v >> 16); k->dev = (uint8_t)((k->dev & 0xF0) | (v >> 24 & 15)); return; }
    uint32_t c = v / (k->cab[e] * k->spt[e]); k->sec = (uint8_t)(v % k->spt[e] + 1); k->dev = (uint8_t)((k->dev & 0xF0) | (v / k->spt[e] % k->cab[e])); k->cl = (uint8_t)c; k->ch = (uint8_t)(c >> 8);
}
static void orden(struct pc_maq *m, struct pc_ide_c *k, uint8_t v)
{
    if (!hay(m, k)) return;
    if ((k->st & (BSY | DRQ)) && v != 0x08) return;
    calla(m, k); k->ord = v; k->err = 0;
    if (v == 0x08 && k->cd) { k->fase = F_NADA; k->t = 0; firma(k); k->st = 0; return; }
    if (v == 0xA0 && k->cd) { k->st = DRDY | DSC | DRQ; k->cnt = 1; k->i = 0; k->tope = 12; k->fase = F_PAQUETE; return; }
    const struct pc_disco *d = disco(m, k); uint32_t n = k->cnt ? k->cnt : 256;
    if (d && ((v >= 0x30 && v <= 0x33) || v == 0xC5 || v == 0x3C)) {
        if ((v == 0xC5 && !k->multi) || d->solo_lee) { luego(m, k, F_ORDEN, 20); k->ord = 0; return; }
        if (donde(k, d, 1)) { luego(m, k, F_ORDEN, 20); k->ord = 1; return; }
        k->quedan = n; k->bloque = (v == 0xC5 ? k->multi : 1u) * 512u; k->i = 0; k->n = (n > 128 ? 128 : n) * 512u; k->tope = k->bloque < k->n ? k->bloque : k->n; k->fase = F_ESCRIBE; k->st = DRDY | DSC | DRQ; return;
    }
    luego(m, k, F_ORDEN, v == 0x90 ? 2000 : 60);
}
/* la orden, cuando ya ha pasado su tiempo. 1: espera un sector de fuera */
static void da(struct pc_maq *m, struct pc_ide_c *k, uint32_t n) { k->i = 0; k->n = n; k->tope = n < k->bloque ? n : k->bloque; k->fase = F_LEE; k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k); }
static int hace(struct pc_maq *m, struct pc_ide_c *k)
{
    struct pc_disco *d = disco(m, k); uint8_t v = k->ord; uint32_t n = k->cnt ? k->cnt : 256, e = k->dev >> 4 & 1;
    if (v == 0x90) { firma(k); k->fase = F_NADA; k->t = 0; k->st = k->cd ? 0 : DRDY | DSC; avisa(m, k); return 0; }
    if (v == 0xEF) { acaba(m, k, k->feat == 3 && k->cnt >= 16 ? ABRT : 0); return 0; }                                   /* el modo de transferencia: solo PIO */
    if (v == 0xE0 || v == 0xE1 || v == 0xE2 || v == 0xE3 || v == 0xE6 || (v >= 0x94 && v <= 0x97) || v == 0x99) { acaba(m, k, 0); return 0; }
    if (v == 0xE5 || v == 0x98) { k->cnt = 0xFF; acaba(m, k, 0); return 0; }
    if (k->cd) {
        if (v == 0xA1) { identifica(k, 0); k->quedan = 0; k->bloque = 512; da(m, k, 512); return 0; }
        if (v == 0xEC || v == 0x20 || v == 0x21) firma(k);
        acaba(m, k, ABRT); return 0;
    }
    if (!d) { acaba(m, k, ABRT); return 0; }
    if (v >= 0x10 && v <= 0x1F) { k->cl = k->ch = 0; acaba(m, k, 0); return 0; }
    if (v >= 0x70 && v <= 0x7F) { acaba(m, k, donde(k, d, 1) ? IDNF : 0); return 0; }
    switch (v) {
    case 0x01: acaba(m, k, IDNF); return 0;
    case 0xEC: identifica(k, d); k->quedan = 0; k->bloque = 512; da(m, k, 512); return 0;
    case 0x91: k->cab[e] = (k->dev & 15u) + 1; k->spt[e] = k->cnt ? k->cnt : 1; acaba(m, k, 0); return 0;
    case 0xC6: if (k->cnt > 16 || (k->cnt & (k->cnt - 1))) { acaba(m, k, ABRT); return 0; } k->multi = k->cnt; acaba(m, k, 0); return 0;
    case 0xE7: acaba(m, k, 0); return 0;
    case 0x40: case 0x41: if (donde(k, d, n)) acaba(m, k, IDNF); else { apunta(k, k->lba + n - 1); k->cnt = 0; acaba(m, k, 0); } return 0;
    case 0xC4: if (!k->multi) { acaba(m, k, ABRT); return 0; } /* fall through */
    case 0x20: case 0x21: case 0x22: case 0x23: {
        if (k->fase == F_ORDEN) { if (donde(k, d, 1)) { acaba(m, k, IDNF); return 0; } k->quedan = n; k->bloque = (v == 0xC4 ? k->multi : 1u) * 512u; k->fase = F_LEE; }
        uint32_t q = k->quedan > 128 ? 128 : k->quedan; if (k->lba >= d->total) { acaba(m, k, IDNF); return 0; }
        if (q > d->total - k->lba) q = d->total - k->lba;
        int r = m->sectores ? m->sectores(m->ctx, 2 + (int)e, k->lba, q, k->b, 0) : -1;
        if (r == 1) return 1;
        if (r) { acaba(m, k, 0x40); return 0; }
        da(m, k, q * 512); return 0; }
    default: acaba(m, k, ABRT); return 0;
    }
}
static int graba(struct pc_maq *m, struct pc_ide_c *k)
{
    struct pc_disco *d = disco(m, k); uint32_t q = k->n / 512, e = k->dev >> 4 & 1; if (!d || k->lba >= d->total || q > d->total - k->lba) { acaba(m, k, IDNF); return 0; }
    int r = m->sectores ? m->sectores(m->ctx, 2 + (int)e, k->lba, q, k->b, 1) : -1; if (r == 1) return 1;
    if (r) { acaba(m, k, 0x40); return 0; }
    k->lba += q; k->quedan -= q; k->cnt = (uint8_t)k->quedan; apunta(k, k->lba - 1); if (!k->quedan) { acaba(m, k, 0); return 0; }
    k->i = 0; k->n = (k->quedan > 128 ? 128 : k->quedan) * 512u; k->tope = k->bloque < k->n ? k->bloque : k->n; k->fase = F_ESCRIBE; k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k); return 0;
}

/* ---------------------------------------------------------------- ATAPI: el lector de CD */
static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
static void be32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static void be16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; }
static void sitio(uint8_t *p, uint32_t lba, int msf) { if (msf) { lba += 150; p[0] = 0; p[1] = (uint8_t)(lba / 4500); p[2] = (uint8_t)(lba / 75 % 60); p[3] = (uint8_t)(lba % 75); } else be32(p, lba); }
static void cd_mal(struct pc_maq *m, struct pc_ide_c *k, int clave, int asc) { k->clave = (uint8_t)clave; k->asc = (uint8_t)asc; k->ascq = 0; k->cnt = 3; acaba(m, k, (uint8_t)(clave << 4 | ABRT)); }
static void cd_bien(struct pc_maq *m, struct pc_ide_c *k) { k->cnt = 3; acaba(m, k, 0); }
static void cd_trozo(struct pc_maq *m, struct pc_ide_c *k)       /* el siguiente trozo de lo que hay en b, de hasta lo que admite el programa */
{
    uint32_t q = k->n - k->i, l = (uint32_t)k->ch << 8 | k->cl; if (k->bloque) l = k->bloque; else { if (!l || l == 0xFFFF) l = 0xFFFE; k->bloque = l; }
    if (q > l) q = l & ~1u;
    k->tope = k->i + q; k->cl = (uint8_t)q; k->ch = (uint8_t)(q >> 8); k->cnt = 2; k->fase = F_CD_DA; k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k);
}
static void cd_da(struct pc_maq *m, struct pc_ide_c *k, uint32_t n, uint32_t pide) { if (n > pide) n = pide; k->clave = k->asc = 0; k->quedan = 0; if (!n) { cd_bien(m, k); return; } k->i = 0; k->n = n; k->bloque = 0; cd_trozo(m, k); }
static int cd_lee(struct pc_maq *m, struct pc_ide_c *k)          /* el siguiente punado de sectores */
{
    uint32_t q = 65536 / k->cr; if (q > 27) q = 27; if (q > k->quedan) q = k->quedan;
    if (pcd_sectores(m->cd, k->lba, q, k->b, k->cr != 2048)) { cd_mal(m, k, 5, 0x64); return 0; }
    k->lba += q; k->quedan -= q; k->i = 0; k->n = q * k->cr; cd_trozo(m, k); return 0;
}
static uint8_t estado(const struct pc_cd *d) { return d->suena ? d->pausa ? 0x12 : 0x11 : d->fin ? 0x13 : 0x15; }
static uint32_t pag_modo(struct pc_maq *m, uint8_t *b, uint32_t p, int cambia)
{
    uint32_t n = 0;
    if (p == 1 || p == 0x3F) { b[n] = 1; b[n + 1] = 6; b[n + 3] = cambia ? 0 : 5; n += 8; }
    if (p == 0x0D || p == 0x3F) { b[n] = 0x0D; b[n + 1] = 6; if (!cambia) { b[n + 3] = 0x0D; b[n + 5] = 60; b[n + 7] = 75; } n += 8; }
    if (p == 0x0E || p == 0x3F) { b[n] = 0x0E; b[n + 1] = 14; b[n + 2] = cambia ? 0 : 4; for (uint32_t i = 0; i < 2; i++) { b[n + 8 + i * 2] = cambia ? 15 : (uint8_t)(1u << (m->cd->canal[i * 2] & 1)); b[n + 9 + i * 2] = cambia ? 255 : m->cd->canal[i * 2 + 1]; } n += 16; }
    if (p == 0x2A || p == 0x3F) { b[n] = 0x2A; b[n + 1] = 18; if (!cambia) { b[n + 4] = 0x71; b[n + 5] = 0x03; b[n + 6] = 0x29; b[n + 7] = 3; be16(b + n + 8, 706); be16(b + n + 10, 256); be16(b + n + 12, 512); be16(b + n + 14, 706); } n += 20; }
    return n;
}
static void cd_datos(struct pc_maq *m, struct pc_ide_c *k)      /* MODE SELECT: el volumen de cada lado */
{
    uint32_t i = 8 + be(k->b + 6, 2); while (i + 2 <= k->n) { uint32_t p = k->b[i] & 63, l = k->b[i + 1]; if (p == 0x0E && i + 12 <= k->n) for (uint32_t j = 0; j < 2; j++) { uint8_t c = k->b[i + 8 + j * 2]; m->cd->canal[j * 2] = c & 1 ? 0 : c & 2 ? 1 : (uint8_t)j; m->cd->canal[j * 2 + 1] = c & 3 ? k->b[i + 9 + j * 2] : 0; } i += l + 2; }
    cd_bien(m, k);
}
static int paquete(struct pc_maq *m, struct pc_ide_c *k)
{
    struct pc_cd *d = m->cd; const uint8_t *p = k->pkt; uint8_t *b = k->b; uint32_t o = p[0]; PON(b, 0, 2048);
    if (k->veces != d->veces) { k->veces = d->veces; if (d->hay) k->clave = 6; }
    switch (o) {                                                /* las que valen siempre */
    case 0x03: b[0] = 0x70; b[2] = k->clave; b[7] = 10; b[12] = k->clave == 6 && !k->asc ? 0x28 : k->asc; b[13] = k->ascq; cd_da(m, k, 18, p[4]); k->clave = 0; return 0;
    case 0x12: b[0] = 5; b[1] = 0x80; b[3] = 0x21; b[4] = 31; __builtin_memcpy(b + 8, "SOMA    CD-ROM SOMA PC  1.0 ", 28); cd_da(m, k, 36, p[4]); return 0;
    case 0x1E: cd_bien(m, k); return 0;
    default: break;
    }
    if (k->clave == 6 && !k->asc) { cd_mal(m, k, 6, 0x28); return 0; }          /* han cambiado el disco: se dice una vez */
    switch (o) {
    case 0x5A: { uint32_t pg = p[2] & 63, pc = p[2] >> 6, n; if (pc == 3) { cd_mal(m, k, 5, 0x39); return 0; } n = pag_modo(m, b + 8, pg, pc == 1); if (!n) { cd_mal(m, k, 5, 0x24); return 0; } be16(b, n + 6); b[2] = d->hay ? 1 : 0x70; cd_da(m, k, n + 8, be(p + 7, 2)); return 0; }
    case 0x55: k->n = be(p + 7, 2); k->i = 0; if (!k->n) { cd_bien(m, k); return 0; } if (k->n > 2048) { cd_mal(m, k, 5, 0x24); return 0; } k->tope = k->n; k->cl = (uint8_t)k->n; k->ch = (uint8_t)(k->n >> 8); k->cnt = 0; k->fase = F_CD_FIN; k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k); return 0;
    case 0xBD: b[1] = 0; b[5] = 1; cd_da(m, k, 8, be(p + 8, 2)); return 0;
    case 0x4A: if (!(p[1] & 1)) { cd_mal(m, k, 5, 0x24); return 0; } be16(b, 6); b[2] = 4; b[3] = 0x10; b[5] = d->hay ? 2 : 0; if (!(p[4] & 0x10)) { be16(b, 2); b[2] = 0x80; cd_da(m, k, 4, be(p + 7, 2)); } else cd_da(m, k, 8, be(p + 7, 2)); return 0;
    case 0x1B: if (!(p[4] & 1)) d->suena = 0; cd_bien(m, k); return 0;
    case 0x4E: d->suena = d->pausa = 0; cd_bien(m, k); return 0;
    case 0xBB: cd_bien(m, k); return 0;
    default: break;
    }
    static const uint8_t CON[] = { 0x00, 0x25, 0x28, 0xA8, 0xBE, 0x43, 0x42, 0x44, 0x45, 0x47, 0xA5, 0x4B, 0x2B, 0x51 }; uint32_t j = 0; while (j < sizeof CON && CON[j] != o) j++;
    if (j == sizeof CON) { cd_mal(m, k, 5, 0x20); return 0; }
    if (!d->hay) { cd_mal(m, k, 2, 0x3A); return 0; }
    uint32_t fin = d->toc.fin, msf = p[1] & 2;
    switch (o) {
    case 0x00: cd_bien(m, k); return 0;
    case 0x25: be32(b, fin - 1); be32(b + 4, 2048); cd_da(m, k, 8, 8); return 0;
    case 0x28: case 0xA8: case 0xBE: {
        k->lba = be(p + 2, 4); k->quedan = o == 0x28 ? be(p + 7, 2) : o == 0xA8 ? be(p + 6, 4) : be(p + 6, 3); k->cr = 2048; k->bloque = 0;
        if (o == 0xBE) { uint8_t f = p[9] & 0xF8; if (!f) { cd_bien(m, k); return 0; } if (f == 0xF8) k->cr = 2352; else if (f != 0x10) { cd_mal(m, k, 5, 0x24); return 0; } }
        if (!k->quedan) { cd_bien(m, k); return 0; }
        if (k->lba >= fin || k->quedan > fin - k->lba) { cd_mal(m, k, 5, 0x21); return 0; }
        return cd_lee(m, k); }
    case 0x2B: d->suena = 0; if (be(p + 2, 4) >= fin) cd_mal(m, k, 5, 0x21); else cd_bien(m, k); return 0;
    case 0x44: b[0] = d->toc.p[pcd_pista(d, be(p + 2, 4))].audio ? 0 : 1; be32(b + 4, be(p + 2, 4)); cd_da(m, k, 8, be(p + 7, 2)); return 0;
    case 0x51: b[1] = 32; b[2] = 0x0E; b[3] = 1; b[4] = 1; b[5] = 1; b[6] = (uint8_t)d->toc.n; b[7] = 0x20; cd_da(m, k, 34, be(p + 7, 2)); return 0;
    case 0x43: {
        uint32_t f = p[2] & 15 ? p[2] & 15u : p[9] >> 6, a = p[6], n = 4, ul = d->toc.p[d->toc.n - 1].num;
        if (f == 1) { b[2] = b[3] = 1; b[5] = d->toc.p[0].audio ? 0x10 : 0x14; b[6] = d->toc.p[0].num; sitio(b + 8, d->toc.p[0].lba, (int)msf); n = 12; }
        else if (!f) {
            if (a > ul && a != 0xAA) { cd_mal(m, k, 5, 0x24); return 0; }
            b[2] = d->toc.p[0].num; b[3] = (uint8_t)ul;
            for (uint32_t i = 0; i <= d->toc.n; i++) { uint32_t u = i < d->toc.n ? d->toc.p[i].num : 0xAA; if (u < a) continue; b[n + 1] = i < d->toc.n && d->toc.p[i].audio ? 0x10 : 0x14; b[n + 2] = (uint8_t)u; sitio(b + n + 4, i < d->toc.n ? d->toc.p[i].lba : fin, (int)msf); n += 8; }
        } else if (f == 2) {                                    /* la tabla cruda: A0, A1, A2 y las pistas, en BCD no: MMC la da en binario */
            b[2] = b[3] = 1;
            for (uint32_t i = 0; i < d->toc.n + 3; i++) { uint8_t *q = b + n; uint8_t s[4]; const int e = i >= 3; q[0] = 1; q[1] = (e ? d->toc.p[i - 3].audio : d->toc.p[0].audio) ? 0x10 : 0x14; q[3] = e ? d->toc.p[i - 3].num : (uint8_t)(0xA0 + i); if (i == 0) q[8] = d->toc.p[0].num; else if (i == 1) q[8] = (uint8_t)ul; else { sitio(s, e ? d->toc.p[i - 3].lba : fin, 1); q[8] = s[1]; q[9] = s[2]; q[10] = s[3]; } n += 11; }
        } else { cd_mal(m, k, 5, 0x24); return 0; }
        be16(b, n - 2); cd_da(m, k, n, be(p + 7, 2)); return 0; }
    case 0x42: {
        b[1] = estado(d); uint32_t n = 4; if (b[1] == 0x13) d->fin = 0;
        if (p[2] & 0x40) { if (p[3] == 1) { uint32_t v = d->suena ? d->pos : d->ini, t = pcd_pista(d, v); b[4] = 1; b[5] = d->toc.p[t].audio ? 0x10 : 0x14; b[6] = d->toc.p[t].num; b[7] = 1; sitio(b + 8, v, (int)msf); if (msf) sitio(b + 12, v - d->toc.p[t].lba, 0), v -= d->toc.p[t].lba, b[12] = 0, b[13] = (uint8_t)(v / 4500), b[14] = (uint8_t)(v / 75 % 60), b[15] = (uint8_t)(v % 75); else be32(b + 12, v - d->toc.p[t].lba); n = 16; } else { b[4] = p[3]; n = 24; } }
        be16(b + 2, n - 4); cd_da(m, k, n, be(p + 7, 2)); return 0; }
    case 0x45: case 0xA5: case 0x47: {
        uint32_t a, z; if (o == 0x47) { a = p[3] * 4500u + p[4] * 75u + p[5]; z = p[6] * 4500u + p[7] * 75u + p[8]; if (p[3] == 255) a = d->pos + 150; if (a < 150 || z < a) { cd_mal(m, k, 5, 0x24); return 0; } a -= 150; z -= 150; }
        else { a = be(p + 2, 4); z = a + (o == 0x45 ? be(p + 7, 2) : be(p + 6, 4)); if (a == 0xFFFFFFFF) { z -= a; a = d->pos; z += a; } }
        if (z == a) { cd_bien(m, k); return 0; }
        if (a >= fin) { cd_mal(m, k, 5, 0x21); return 0; }
        if (!pcd_toca(d, a, z)) cd_mal(m, k, 5, 0x64); else cd_bien(m, k);
        return 0; }
    default:                                                    /* 4B: pausa y seguir */
        if (!d->suena) { cd_mal(m, k, 5, 0x2C); return 0; }
        d->pausa = !(p[8] & 1); cd_bien(m, k); return 0;
    }
}

/* ---------------------------------------------------------------- el dato: 16 bits por el 1F0h y el 170h */
static uint32_t dato_l(struct pc_maq *m, struct pc_ide_c *k, int n)
{
    if (!(k->st & DRQ) || (k->fase != F_LEE && k->fase != F_CD_DA)) return 0xFFFFFFFFu >> (32 - 8 * n);
    uint32_t v = 0; for (int i = 0; i < n && k->i < k->tope; i++) v |= (uint32_t)k->b[k->i++] << (8 * i);
    if (k->i < k->tope) return v;
    if (k->fase == F_CD_DA) { if (k->i < k->n || k->quedan) luego(m, k, F_CD, 30); else { k->st = BSY; luego(m, k, F_CD, 5); } return v; }
    uint32_t q = (k->i + 511) / 512; (void)q;
    if (k->i < k->n) { k->tope = k->i + k->bloque < k->n ? k->i + k->bloque : k->n; luego(m, k, F_LEE, 15); k->st |= DRDY; return v; }                     /* el bloque siguiente ya esta aqui */
    if (k->quedan) { uint32_t s = k->n / 512; k->lba += s; k->quedan -= s; k->cnt = (uint8_t)k->quedan; apunta(k, k->quedan ? k->lba : k->lba - 1); if (k->quedan) { k->n = 0; luego(m, k, F_LEE, 30); return v; } }
    k->fase = F_NADA; k->st = DRDY | DSC; k->t = 0; return v;
}
static void dato_e(struct pc_maq *m, struct pc_ide_c *k, uint32_t v, int n)
{
    if (!(k->st & DRQ)) return;
    if (k->fase == F_PAQUETE) { for (int i = 0; i < n && k->i < 12; i++) k->pkt[k->i++] = (uint8_t)(v >> (8 * i)); if (k->i == 12) { luego(m, k, F_CD, 60); k->n = k->i = 0; k->quedan = 0; k->ord = 0xA0; } return; }
    if (k->fase != F_ESCRIBE && k->fase != F_CD_FIN) return;
    for (int i = 0; i < n && k->i < k->tope; i++) k->b[k->i++] = (uint8_t)(v >> (8 * i));
    if (k->i < k->tope) return;
    if (k->fase == F_CD_FIN) { cd_datos(m, k); return; }
    if (k->i < k->n) { k->tope = k->i + k->bloque < k->n ? k->i + k->bloque : k->n; luego(m, k, F_ESCRIBE, 15); return; }
    luego(m, k, F_GRABA, 30);
}
static int ide_pasa(struct pc_maq *m, struct pc_ide_c *k)
{
    if (k->ctl & 4) { k->t = 0; return 0; }
    switch (k->fase) {
    case F_ORDEN: return hace(m, k);
    case F_LEE: if (k->i < k->n) { k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k); return 0; } return hace(m, k);
    case F_ESCRIBE: k->st = DRDY | DSC | DRQ; k->t = 0; avisa(m, k); return 0;
    case F_GRABA: return graba(m, k);
    case F_CD: if (!m->cd) { acaba(m, k, ABRT); return 0; } if (k->n) { if (k->i < k->n) cd_trozo(m, k); else if (k->quedan) return cd_lee(m, k); else cd_bien(m, k); return 0; } return paquete(m, k);
    default: k->t = 0; return 0;
    }
}
static uint8_t ide_in(struct pc_maq *m, struct pc_ide_c *k, uint32_t r)
{
    int h = hay(m, k); if (r && !h) return r == 6 ? k->dev | 0xA0 : r == 7 || r == 14 ? 0 : r == 1 ? 1 : 0;
    switch (r) {
    case 1: return k->err; case 2: return k->cnt; case 3: return k->sec; case 4: return k->cl; case 5: return k->ch; case 6: return k->dev | 0xA0;
    case 7: calla(m, k); return k->st;
    default: return k->st;                                      /* 3F6h: el mismo estado, sin quitar el aviso */
    }
}
static void ide_out(struct pc_maq *m, struct pc_ide_c *k, uint32_t r, uint8_t v)
{
    if (r == 14) {                                              /* 3F6h */
        uint8_t a = k->ctl; k->ctl = v;
        if (v & 4) { k->st = BSY; k->fase = F_NADA; k->t = 0; k->multi = 0; calla(m, k); }
        else if (a & 4) { k->dev = 0; firma(k); k->st = k->cd ? 0 : DRDY | DSC; k->clave = k->asc = 0; }
        else if ((a & 2) && !(v & 2) && k->irq) avisa(m, k);
        return;
    }
    if (r == 7) { orden(m, k, v); return; }
    if (k->st & (BSY | DRQ)) { if (r != 6 || (k->st & BSY)) return; }
    switch (r) { case 1: k->feat = v; break; case 2: k->cnt = v; break; case 3: k->sec = v; break; case 4: k->cl = v; break; case 5: k->ch = v; break; case 6: k->dev = v & 0x5F; break; default: break; }
}

/* ---------------------------------------------------------------- la controladora de disquetes */
#define FDC (&m->ide.f)
static void f_avisa(struct pc_maq *m) { FDC->irq = 1; if (FDC->dor & 8) pcm_irq(m, 6); }
static void f_calla(struct pc_maq *m) { if (FDC->irq) { FDC->irq = 0; pcm_irq_baja(m, 6); } }
static struct pc_disco *f_disco(struct pc_maq *m, int u) { return u < 2 && m->d[u].total ? &m->d[u] : 0; }
static void f_res(struct pc_fdc *f, uint32_t n) { f->rn = (uint8_t)n; f->ri = 0; f->ci = 0; f->fase = 2; }
static void f_acaba(struct pc_maq *m, uint32_t st0, uint32_t st1, uint32_t st2)
{
    struct pc_fdc *f = FDC; f->t = 0; f->res[0] = (uint8_t)(st0 | (uint32_t)f->h << 2 | (uint32_t)f->u); f->res[1] = (uint8_t)st1; f->res[2] = (uint8_t)st2; f->res[3] = f->c; f->res[4] = f->h; f->res[5] = f->r; f->res[6] = f->n; f_res(f, 7); f_avisa(m);
}
static void f_reinicia(struct pc_maq *m) { struct pc_fdc *f = FDC; f->ci = f->cn = f->rn = f->ri = 0; f->fase = 0; f->t = 0; f->cil[0] = f->cil[1] = f->cil[2] = f->cil[3] = 0; f->sensa = 0; f->conf = 0; f_calla(m); }
static int f_velocidad(const struct pc_fdc *f, const struct pc_disco *d) { uint32_t v = f->rate & 3; return d->sec >= 36 ? v == 3 : d->sec >= 15 ? v == 0 : v == 1 || v == 2; }
static uint32_t f_cuantos(uint8_t o)
{
    switch (o & 0x1F) { case 0x03: case 0x0F: return 3; case 0x04: case 0x07: case 0x0A: case 0x12: return 2; case 0x0D: return 6; case 0x02: case 0x05: case 0x06: case 0x09: case 0x0C: case 0x11: case 0x16: case 0x19: case 0x1D: return 9; case 0x13: return 4; default: return 1; }
}
static void f_luego(struct pc_maq *m, uint32_t us) { FDC->t = pcm_ahora(m) + US(us); m->c.pide_salir = 1; }
static void f_orden(struct pc_maq *m)
{
    struct pc_fdc *f = FDC; const uint8_t *c = f->cmd; uint8_t o = c[0]; f->ord = o & 0x1F; f->u = c[1] & 3; f->fase = 1;
    switch (o & 0x1F) {
    case 0x03: f->ci = 0; f->fase = 0; return;                                                               /* tiempos */
    case 0x04: { const struct pc_disco *d = f_disco(m, f->u); f->res[0] = (uint8_t)((c[1] & 7) | 0x28 | (f->cil[f->u] ? 0 : 0x10) | (d && d->solo_lee ? 0x40 : 0)); f_res(f, 1); return; }
    case 0x07: case 0x0F: { uint32_t a = f->cil[f->u], z = (o & 0x1F) == 7 ? 0 : (o & 0x80) ? (o & 0x40 ? a + c[2] : a > c[2] ? a - c[2] : 0u) : c[2]; if (z > 83) z = 83; f->cil_p = (uint8_t)z; f->ci = 0; f->fase = 3; f_luego(m, 1500 + (z > a ? z - a : a - z) * 200); return; }
    case 0x08: f_calla(m); if (!f->sensa) { f->res[0] = 0x80; f_res(f, 1); return; }
        if (f->sensa > 1) { f->res[0] = (uint8_t)(0xC0 | (5 - f->sensa)); f->res[1] = f->cil[5 - f->sensa]; if (--f->sensa == 1) f->sensa = 0; } else { f->res[0] = f->st0; f->res[1] = f->cil[f->st0 & 3]; f->sensa = 0; }
        f_res(f, 2); return;
    case 0x0E: for (int i = 0; i < 4; i++) f->res[i] = f->cil[i]; f->res[4] = 0xDF; f->res[5] = 2; f->res[6] = f->eot; f->res[7] = 0; f->res[8] = f->conf; f->res[9] = 0; f_res(f, 10); return;
    case 0x10: f->res[0] = 0x90; f_res(f, 1); return;
    case 0x12: f->ci = 0; f->fase = 0; return;
    case 0x13: f->conf = c[2]; f->ci = 0; f->fase = 0; return;
    case 0x14: f->res[0] = o & 0x80 ? 0x10 : 0; f_res(f, 1); return;
    case 0x18: f->res[0] = 0x41; f_res(f, 1); return;
    case 0x0A: f->h = c[1] >> 2 & 1; f_luego(m, 800); return;
    case 0x0D: f->h = c[1] >> 2 & 1; f->n = c[2]; f->eot = c[3]; f->d = c[5]; f->i = 0; f->hay = 0; f_luego(m, 800); return;
    case 0x05: case 0x06: case 0x09: case 0x0C: case 0x02: case 0x16: case 0x11: case 0x19: case 0x1D:
        f->c = c[2]; f->h = c[3] & 1; f->r = c[4]; f->n = c[5]; f->eot = c[6]; f->mt = o >> 7 & 1; f->hay = 0; f->param = 0; (void)pcs_dma_fin(m, 2); if ((f->conf & 0x40) && f->u < 2) f->cil[f->u] = f->c; f_luego(m, 800); return;
    default: f->res[0] = 0x80; f_res(f, 1); return;
    }
}
/* la orden que lee, graba o da formato. 1: espera un sector de fuera */
static int f_hace(struct pc_maq *m)
{
    struct pc_fdc *f = FDC; const struct pc_disco *d = f_disco(m, f->u); uint32_t o = f->ord, cil = f->u < 4 ? f->cil[f->u] : 0;
    if (f->fase == 3) { uint8_t u = (uint8_t)f->u; f->t = 0; f->fase = 0; f->cil[u] = f->cil_p; if (u < 2 && m->d[u].total) f->cambio[u] = 0; f->st0 = (uint8_t)(0x20 | u | (o == 7 && u > 1 ? 0x50 : 0)); f->sensa = 1; f_avisa(m); return 0; }
    if (!d) { f_acaba(m, 0x40 | 8, 0x01, 0); return 0; }                  /* sin disquete no hay marcas que leer */
    if (!f_velocidad(f, d) || cil >= d->cil || f->h >= d->cab) { f_acaba(m, 0x40, 0x01, 0); return 0; }
    uint32_t base = (cil * d->cab + f->h) * d->sec;
    if (o == 0x0A) { f->c = (uint8_t)cil; f->r = (uint8_t)(1 + pcm_ahora(m) / US(300) % d->sec); f->n = 2; f_acaba(m, 0, 0, 0); return 0; }
    if (o == 0x0D) {
        if (d->solo_lee) { f_acaba(m, 0x40, 0x02, 0); return 0; }
        if (!f->hay) { for (uint32_t i = 0; i < f->eot * 4u; i++) { int v = pcs_dma(m, 2, 0, 0); if (v < 0) break; if (i % 4 == 0) f->c = (uint8_t)v; } for (uint32_t i = 0; i < sizeof f->b; i++) f->b[i] = f->d; f->hay = 1; }
        uint32_t q = f->eot < d->sec ? f->eot : d->sec; int r = q && m->sectores ? m->sectores(m->ctx, f->u, base, q, f->b, 1) : -1; if (r == 1) return 1;
        if (r) f_acaba(m, 0x40, 0x20, 0); else f_acaba(m, 0, 0, 0);
        return 0;
    }
    int esc = o == 5 || o == 9;
    if (esc && d->solo_lee) { f_acaba(m, 0x40, 0x02, 0); return 0; }
    if (f->c != cil) { f_acaba(m, 0x40, 0x04, 0x10); return 0; }          /* otro cilindro */
    if (!f->r || f->r > d->sec || f->n != 2) { f_acaba(m, 0x40, 0x04, 0); return 0; }
    if (!esc && o != 0x16 && (!f->hay || f->base != base)) {              /* de donde esta al final de la pista, de una vez */
        uint32_t q = d->sec - f->r + 1u; int r = m->sectores ? m->sectores(m->ctx, f->u, base + f->r - 1, q, f->b, 0) : -1; if (r == 1) return 1;
        if (r) { f_acaba(m, 0x40, 0x20, 0x20); return 0; }
        f->hay = f->r; f->base = base;
    }
    if (esc) {
        if (f->hay != 1) { PON(f->b, 0, 512); for (uint32_t i = 0; i < 512; i++) { int v = pcs_dma(m, 2, 0, 0); if (v < 0) { if (!i) { f_luego(m, 500); if (++f->param > 200) { f->param = 0; f_acaba(m, 0x40, 0x10, 0); } return 0; } break; } f->b[i] = (uint8_t)v; } f->hay = 1; f->param = 0; }
        int r = m->sectores ? m->sectores(m->ctx, f->u, base + f->r - 1, 1, f->b, 1) : -1; if (r == 1) return 1;
        f->hay = 0; if (r) { f_acaba(m, 0x40, 0x20, 0x20); return 0; }
    } else if (o != 0x16) {
        const uint8_t *s = f->b + (f->r - f->hay) * 512u;
        for (uint32_t i = 0; i < 512; i++) if (pcs_dma(m, 2, 1, s[i]) < 0) { if (!i) { f_luego(m, 500); if (++f->param > 200) { f->param = 0; f_acaba(m, 0x40, 0x10, 0); } return 0; } break; }
        f->param = 0;
    }
    int fin = o == 0x16 ? f->r == f->eot : pcs_dma_fin(m, 2);             /* la DMA ha dicho que ya basta */
    int ultimo = f->r >= f->eot || f->r >= d->sec; if (!ultimo) f->r++; else { f->r = 1; if (f->mt && d->cab > 1) { f->h ^= 1; if (!f->h) f->c++; } else f->c++; }
    if (fin) { f_acaba(m, 0, 0, 0); return 0; }
    if (ultimo && (!f->mt || !f->h)) { f_acaba(m, 0x40, 0x80, 0); return 0; }     /* se acabo la pista sin que la DMA dijera basta */
    f_luego(m, 100); return 0;
}
static uint8_t f_in(struct pc_maq *m, uint32_t r)
{
    struct pc_fdc *f = FDC;
    switch (r) {
    case 2: return f->dor;
    case 4: return (uint8_t)(!(f->dor & 4) ? 0 : f->fase == 2 ? 0xD0 : f->fase == 1 ? 0x10 : f->ci ? 0x90 : 0x80);
    case 5: if (f->fase != 2) return 0; if (!f->ri) f_calla(m); { uint8_t v = f->res[f->ri++]; if (f->ri >= f->rn) f->fase = 0; return v; }
    case 7: { uint32_t u = f->dor & 3; return u < 2 && (f->dor >> (4 + u) & 1) && f->cambio[u] ? 0x80 : 0; }
    default: return 0xFF;
    }
}
static void f_out(struct pc_maq *m, uint32_t r, uint8_t v)
{
    struct pc_fdc *f = FDC;
    if (r == 2) { uint8_t a = f->dor; f->dor = v; if (!(v & 4)) { if (a & 4) f_reinicia(m); } else if (!(a & 4)) { f->fase = 4; f_luego(m, 100); } return; }
    if (r == 4) { f->rate = v & 3; if (v & 0x80) { f_reinicia(m); f->fase = 4; f_luego(m, 100); } return; }
    if (r == 7) { f->rate = v & 3; return; }
    if (r != 5 || !(f->dor & 4) || f->fase) return;
    if (!f->ci) f->cn = (uint8_t)f_cuantos(v);
    if (f->ci < sizeof f->cmd) f->cmd[f->ci++] = v;
    if (f->ci >= f->cn) f_orden(m);
}

/* ---------------------------------------------------------------- todo junto */
void pcid_reinicia(struct pc_maq *m)
{
    for (int i = 0; i < 2; i++) { struct pc_ide_c *k = &m->ide.k[i]; uint8_t v = k->veces; PON(k, 0, __builtin_offsetof(struct pc_ide_c, b)); k->veces = v; k->cd = i == 1; k->st = i ? 0 : DRDY | DSC; for (int e = 0; e < 2; e++) { k->cab[e] = 16; k->spt[e] = 63; } firma(k); }
    PON(FDC, 0, sizeof *FDC); FDC->dor = 0x0C; FDC->cambio[0] = FDC->cambio[1] = 1; FDC->rate = 2;
}
static struct pc_ide_c *canal(struct pc_maq *m, uint32_t p, uint32_t *r)
{
    uint32_t b = p & ~0x80u; if (m->perfil->nivel < PCN_286 || (b != 0x376 && (b < 0x170 || b > 0x177))) return 0;
    struct pc_ide_c *k = &m->ide.k[p & 0x80 ? 0 : 1]; *r = b == 0x376 ? 14 : b & 7; return k == &m->ide.k[1] && (!m->cd || !m->cd->pide) ? 0 : k;
}
int pcid_in(struct pc_maq *m, uint32_t p, int n)
{
    uint32_t r; if (p >= 0x3F0 && p <= 0x3F7 && p != 0x3F6) return m->perfil->nivel < PCN_286 && p > 0x3F5 ? -1 : n == 1 ? f_in(m, p & 7) : -1;
    struct pc_ide_c *k = canal(m, p, &r); if (!k || (n > 1 && r)) return -1;
    if (!r) { m->ide_dato = dato_l(m, k, n); return 0; }
    return ide_in(m, k, r);
}
int pcid_out(struct pc_maq *m, uint32_t p, uint32_t v, int n)
{
    uint32_t r; if (p >= 0x3F0 && p <= 0x3F7 && p != 0x3F6) { if (n > 1) return 0; f_out(m, p & 7, (uint8_t)v); return 1; }
    struct pc_ide_c *k = canal(m, p, &r); if (!k || (n > 1 && r)) return 0;
    if (!r) dato_e(m, k, v, n); else ide_out(m, k, r, (uint8_t)v);
    return 1;
}
int pcid_pasa(struct pc_maq *m)
{
    for (int i = 0; i < 2; i++) { struct pc_ide_c *k = &m->ide.k[i]; if (k->t && m->t >= k->t && ide_pasa(m, k)) return 1; }
    struct pc_fdc *f = FDC; if (!f->t || m->t < f->t) return 0;
    if (f->fase == 4) { f->t = 0; f->fase = 0; f->sensa = 5; f_avisa(m); return 0; }      /* acabado de reiniciar: cuatro avisos que preguntar */
    return f_hace(m);
}
uint64_t pcid_proximo(const struct pc_maq *m)
{
    uint64_t a = m->ide.k[0].t, b = m->ide.k[1].t, c = m->ide.f.t; if (!a || (b && b < a)) a = b;
    if (!a || (c && c < a)) a = c;
    return a;
}
