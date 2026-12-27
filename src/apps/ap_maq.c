/* SOMA_1243_APPLE_1_Y_II: ver ap_maq.h. Las direcciones, del «Apple II Reference Manual» (1979) y del «Apple-1 Operation Manual» (1976); lo que hay escrito en un disquete, de
 * «Beneath Apple DOS» */
#include "ap_maq.h"
#define D (&m->d[m->unidad])
static void mapa(struct ap_maq *m);
/* las letras, dibujadas para SOMA: 5 x 7, por columnas, de la @ a la _ y del espacio al ? */
static const uint8_t L5[64][5] = {
    { 0x3E,0x41,0x5D,0x55,0x1E }, { 0x7E,0x09,0x09,0x09,0x7E }, { 0x7F,0x49,0x49,0x49,0x36 }, { 0x3E,0x41,0x41,0x41,0x22 }, { 0x7F,0x41,0x41,0x41,0x3E }, { 0x7F,0x49,0x49,0x49,0x41 }, { 0x7F,0x09,0x09,0x09,0x01 }, { 0x3E,0x41,0x41,0x51,0x72 },
    { 0x7F,0x08,0x08,0x08,0x7F }, { 0x00,0x41,0x7F,0x41,0x00 }, { 0x20,0x40,0x40,0x40,0x3F }, { 0x7F,0x08,0x14,0x22,0x41 }, { 0x7F,0x40,0x40,0x40,0x40 }, { 0x7F,0x02,0x0C,0x02,0x7F }, { 0x7F,0x04,0x08,0x10,0x7F }, { 0x3E,0x41,0x41,0x41,0x3E },
    { 0x7F,0x09,0x09,0x09,0x06 }, { 0x3E,0x41,0x51,0x21,0x5E }, { 0x7F,0x09,0x19,0x29,0x46 }, { 0x26,0x49,0x49,0x49,0x32 }, { 0x01,0x01,0x7F,0x01,0x01 }, { 0x3F,0x40,0x40,0x40,0x3F }, { 0x1F,0x20,0x40,0x20,0x1F }, { 0x7F,0x20,0x18,0x20,0x7F },
    { 0x63,0x14,0x08,0x14,0x63 }, { 0x03,0x04,0x78,0x04,0x03 }, { 0x61,0x51,0x49,0x45,0x43 }, { 0x00,0x7F,0x41,0x41,0x00 }, { 0x02,0x04,0x08,0x10,0x20 }, { 0x00,0x41,0x41,0x7F,0x00 }, { 0x04,0x02,0x01,0x02,0x04 }, { 0x40,0x40,0x40,0x40,0x40 },
    { 0,0,0,0,0 }, { 0x00,0x00,0x5F,0x00,0x00 }, { 0x00,0x07,0x00,0x07,0x00 }, { 0x14,0x7F,0x14,0x7F,0x14 }, { 0x24,0x2A,0x7F,0x2A,0x12 }, { 0x23,0x13,0x08,0x64,0x62 }, { 0x36,0x49,0x56,0x20,0x50 }, { 0x00,0x04,0x03,0x00,0x00 },
    { 0x00,0x1C,0x22,0x41,0x00 }, { 0x00,0x41,0x22,0x1C,0x00 }, { 0x2A,0x1C,0x7F,0x1C,0x2A }, { 0x08,0x08,0x3E,0x08,0x08 }, { 0x00,0x50,0x30,0x00,0x00 }, { 0x08,0x08,0x08,0x08,0x08 }, { 0x00,0x00,0x60,0x60,0x00 }, { 0x20,0x10,0x08,0x04,0x02 },
    { 0x3E,0x51,0x49,0x45,0x3E }, { 0x00,0x42,0x7F,0x40,0x00 }, { 0x62,0x51,0x49,0x49,0x46 }, { 0x21,0x41,0x49,0x4D,0x33 }, { 0x18,0x14,0x12,0x7F,0x10 }, { 0x27,0x45,0x45,0x45,0x39 }, { 0x3C,0x4A,0x49,0x49,0x31 }, { 0x41,0x21,0x11,0x09,0x07 },
    { 0x36,0x49,0x49,0x49,0x36 }, { 0x46,0x49,0x49,0x29,0x1E }, { 0x00,0x00,0x36,0x36,0x00 }, { 0x00,0x56,0x36,0x00,0x00 }, { 0x08,0x14,0x22,0x41,0x00 }, { 0x14,0x14,0x14,0x14,0x14 }, { 0x00,0x41,0x22,0x14,0x08 }, { 0x02,0x01,0x59,0x09,0x06 } };

/* ---------------------------------------------------------------- la disquetera: 35 pistas de grupos de ocho bits que nunca tienen dos ceros seguidos de mas */
static const uint8_t G62[64] = {
    0x96,0x97,0x9A,0x9B,0x9D,0x9E,0x9F,0xA6,0xA7,0xAB,0xAC,0xAD,0xAE,0xAF,0xB2,0xB3,0xB4,0xB5,0xB6,0xB7,0xB9,0xBA,0xBB,0xBC,0xBD,0xBE,0xBF,0xCB,0xCD,0xCE,0xCF,0xD3,
    0xD6,0xD7,0xD9,0xDA,0xDB,0xDC,0xDD,0xDE,0xDF,0xE5,0xE6,0xE7,0xE9,0xEA,0xEB,0xEC,0xED,0xEE,0xEF,0xF2,0xF3,0xF4,0xF5,0xF6,0xF7,0xF9,0xFA,0xFB,0xFC,0xFD,0xFE,0xFF };
static uint32_t hueco(const struct ap_disco *d, uint32_t s) { static const uint8_t DOS[16] = { 0, 7, 14, 6, 13, 5, 12, 4, 11, 3, 10, 2, 9, 1, 8, 15 }; return (d->po ? (s & 1) * 8 + s / 2 : DOS[s]) * 256u; }      /* donde va en la imagen el sector fisico s */
static void a_grupos(struct ap_disco *d)
{
    uint32_t n = 0; d->largo = 6400;
    for (uint32_t s = 0; s < 16; s++) {
        const uint8_t *b = d->s + hueco(d, s); uint8_t v[342]; uint32_t cab[4] = { 254, (uint32_t)d->pista, s, 0 }; cab[3] = cab[0] ^ cab[1] ^ cab[2];
        for (int i = 0; i < 30; i++) d->n[n++] = 0xFF;
        d->n[n++] = 0xD5; d->n[n++] = 0xAA; d->n[n++] = 0x96; for (int i = 0; i < 4; i++) { d->n[n++] = (uint8_t)(cab[i] >> 1 | 0xAA); d->n[n++] = (uint8_t)(cab[i] | 0xAA); }
        d->n[n++] = 0xDE; d->n[n++] = 0xAA; d->n[n++] = 0xEB; for (int i = 0; i < 7; i++) d->n[n++] = 0xFF;
        d->n[n++] = 0xD5; d->n[n++] = 0xAA; d->n[n++] = 0xAD;
        for (uint32_t i = 0; i < 86; i++) v[i] = 0;
        for (uint32_t i = 0; i < 256; i++) { uint8_t q = (uint8_t)((b[i] & 1) << 1 | (b[i] >> 1 & 1)); v[85 - i % 86] |= (uint8_t)(q << (i / 86 * 2)); v[86 + i] = b[i] >> 2; }
        uint8_t x = 0; for (uint32_t i = 0; i < 342; i++) { d->n[n++] = G62[v[i] ^ x]; x = v[i]; }
        d->n[n++] = G62[x]; d->n[n++] = 0xDE; d->n[n++] = 0xAA; d->n[n++] = 0xEB;
    }
    while (n < d->largo) d->n[n++] = 0xFF;
}
/* un sector de los grupos a 256 bytes. 0: bien */
static int de_grupos(const struct ap_disco *d, uint32_t en, uint32_t *sector, uint8_t *o)
{
#define N(k) d->n[(en + (k)) % d->largo]
    if (N(0) != 0xD5 || N(1) != 0xAA || N(2) != 0x96) return -1;
    *sector = ((uint32_t)N(7) << 1 | 1) & N(8) & 15; uint32_t k = 11; while (k < 60 && !(N(k) == 0xD5 && N(k + 1) == 0xAA && N(k + 2) == 0xAD)) k++;
    if (k == 60) return -1;
    uint8_t inv[256], v[342], x = 0; for (uint32_t i = 0; i < 256; i++) inv[i] = 0xFF;
    for (uint32_t i = 0; i < 64; i++) inv[G62[i]] = (uint8_t)i;
    for (uint32_t i = 0; i < 342; i++) { uint8_t g = inv[N(k + 3 + i)]; if (g == 0xFF) return -1; x ^= g; v[i] = x; }
    if (inv[N(k + 345)] != x) return -1;
    for (uint32_t i = 0; i < 256; i++) { uint8_t q = v[85 - i % 86] >> (i / 86 * 2) & 3; o[i] = (uint8_t)(v[86 + i] << 2 | q >> 1 | (q & 1) << 1); }
    return 0;
#undef N
}
/* las dos copias de una pista, a la imagen. 1: hay que esperar */
static int guarda(struct ap_maq *m, int u)
{
    struct ap_disco *d = &m->d[u]; if (!d->sucia) return 0;
    if (d->sucia == 1 && !d->nib) { uint8_t b[256]; uint32_t s; for (uint32_t i = 0; i < d->largo; i++) if (d->n[i] == 0xD5 && !de_grupos(d, i, &s, b)) __builtin_memcpy(d->s + hueco(d, s), b, 256); }
    d->sucia = 2; uint32_t n = d->nib ? 13 : 8; int r = !d->sect || d->solo ? -1 : m->sectores ? m->sectores(m->ctx, u, (uint32_t)d->pista * n, n, d->nib ? d->n : d->s, 1) : -1;
    if (r == 1) return 1;
    d->sucia = 0; return 0;
}
/* la pista en la que esta el cabezal. 1: hay que esperar */
static int carga(struct ap_maq *m)
{
    struct ap_disco *d = D; int p = d->media / 2; if (!d->sect || d->pista == p) return 0;
    if (guarda(m, m->unidad)) return 1;
    uint32_t n = d->nib ? 13 : 8; int r = m->sectores && p < 35 ? m->sectores(m->ctx, m->unidad, (uint32_t)p * n, n, d->nib ? d->n : d->s, 0) : -1; if (r == 1) return 1;
    if (r < 0) for (uint32_t i = 0; i < AP_PISTA; i++) d->n[i] = d->s[i] = 0;
    d->pista = p; if (d->nib) d->largo = AP_PISTA; else a_grupos(d);
    return 0;
}
static uint8_t disco_lee(struct ap_maq *m)               /* lo que pasa por debajo del cabezal: un grupo cada 32 ciclos, y cada uno se da una vez */
{
    struct ap_disco *d = D; if (!m->motor && m->t > m->motor_fin) return m->dato;
    int64_t k = ((int64_t)m->t - d->ref) >> 5; if (!d->sect) { if (k == d->leido) return 0x15; d->leido = k; return (uint8_t)(0x80 | (k * 37 >> 2)); }      /* sin disquete solo hay ruido */
    if (d->pista != d->media / 2) { m->pide = 1; return 0; }
    uint8_t v = d->n[(uint64_t)k % d->largo]; if (k == d->leido) return m->dato = v & 0x7F;
    d->leido = k; return m->dato = v;
}
static void disco_escribe(struct ap_maq *m)
{
    struct ap_disco *d = D; if (!d->sect || d->solo || (!m->motor && m->t > m->motor_fin)) return;
    if (d->pista != d->media / 2) { if (d->sucia) { m->pide = 1; return; } d->pista = d->media / 2; d->largo = d->nib ? AP_PISTA : 6400; for (uint32_t i = 0; i < AP_PISTA; i++) { d->n[i] = 0xFF; d->s[i] = 0; } }      /* dar formato: se escribe sin haber leido */
    int64_t k = m->escribiendo ? d->leido + 1 : ((int64_t)m->t - d->ref) >> 5; m->escribiendo = 1; d->leido = k; d->ref = (int64_t)m->t - k * 32;      /* uno detras de otro, aunque los de separar duren algo mas */
    d->n[(uint64_t)k % d->largo] = m->dato; d->sucia = 1; m->esc_t = m->t;
}
static uint8_t disco_io(struct ap_maq *m, uint32_t r, int esc, uint8_t v)
{
    struct ap_disco *d = D;
    if (r < 8) {
        uint8_t b = (uint8_t)(1u << (r >> 1)); if (r & 1) m->fases |= b; else m->fases &= (uint8_t)~b;
        if (r & 1) { int s = (m->fases >> ((d->media + 1) & 3) & 1) - (m->fases >> ((d->media + 3) & 3) & 1); d->media += s; if (d->media < 0) d->media = 0; if (d->media > 79) d->media = 79; }
    } else switch (r) {
        case 8: if (m->motor) { m->motor = 0; m->motor_fin = m->t + AP_HZ; } break; case 9: m->motor = 1; break;
        case 10: case 11: m->unidad = (uint8_t)(r & 1); break;
        case 12: m->q6 = 0; if (m->q7) disco_escribe(m); break; case 13: m->q6 = 1; break;
        case 14: m->q7 = 0; m->escribiendo = 0; break; default: m->q7 = 1; break;
    }
    if (esc && m->q7 && (r & 1)) m->dato = v;
    if (esc || (r & 1)) return m->dato;
    if (m->q7) return 0;
    return m->q6 ? D->solo || !D->sect ? 0xFF : 0 : r == 12 ? disco_lee(m) : m->dato;
}
int ap_guarda(struct ap_maq *m) { for (int u = 0; u < 2; u++) if (guarda(m, u)) return 1; return 0; }      /* SOMA_1253_DISQUETES */
void ap_disco(struct ap_maq *m, int u, uint32_t sect, int modo)
{
    if (u < 0 || u > 1) return;
    struct ap_disco *d = &m->d[u]; d->sect = sect == 280 || sect == 455 ? sect : 0; d->solo = modo & 1; d->po = modo >> 1 & 1; d->nib = sect == 455; d->pista = -1; d->sucia = 0; d->largo = 6400; if (d->sect && m->sin) { m->sin = 0; if (m->ram) mapa(m); }
}
/* la ROM de la disquetera, propia: solo lleva lo que se le mira para saber que lo es. El resto lo hace la maquina cuando se llega a C65C: el sector 3Dh de la pista 41h, a (26h) */
static void prom(struct ap_maq *m)
{
    static const uint8_t A[] = { 0xA2, 0x20, 0xA0, 0x00, 0xA2, 0x03, 0x86, 0x3C, 0x20, 0x58, 0xFF, 0xA2, 0x60, 0x86, 0x2B, 0x8D, 0xE9, 0xC0, 0x8D, 0xEA, 0xC0, 0x8D, 0xEE, 0xC0, 0x8D, 0xEC, 0xC0, 0xA9, 0x00, 0x85, 0x26, 0x85, 0x3D, 0x85, 0x41, 0xA9, 0x08, 0x85, 0x27, 0x4C, 0x5C, 0xC6 };
    for (uint32_t i = 0; i < 256; i++) m->prom[i] = i < sizeof A ? A[i] : 0;
    m->prom[0x5C] = 0x4C; m->prom[0x5D] = 0x5C; m->prom[0x5E] = 0xC6; m->prom_mia = 1;
}
static int prom_haz(struct ap_maq *m)                    /* 1: hay que esperar */
{
    struct ap_disco *d = D; uint8_t *z = m->ram, b[256]; uint32_t s, i; if (!d->sect) return 0;
    d->media = (z[0x41] < 35 ? z[0x41] : 0) * 2; if (carga(m)) return 1;
    for (i = 0; i < d->largo; i++) if (d->n[i] == 0xD5 && !de_grupos(d, i, &s, b) && s == (z[0x3D] & 15u)) break;
    m->t += 100; if (i == d->largo) { m->c.pc = 0xC65C; m->t += 200000; return 0; }      /* no esta: sigue dando vueltas, como la de verdad */
    uint32_t a = z[0x26] | (uint32_t)z[0x27] << 8; for (i = 0; i < 256; i++) m->c.esc(m, (uint16_t)(a + i), b[i]);
    z[0x27]++; z[0x3D]++; m->c.x = z[0x2B]; m->c.a = z[0x3D]; m->c.y = 0; m->t += 25000; m->c.pc = z[0x3D] < z[0x800] ? 0xC65C : 0x801; return 0;
}

/* ---------------------------------------------------------------- la memoria del Apple II */
static uint8_t g_nada[256];
static void mapa(struct ap_maq *m)
{
    for (uint32_t p = 0; p < 0xC0; p++) m->rd[p] = m->wr[p] = m->ram + p * 256;
    for (uint32_t p = 0xD0; p < 0x100; p++) { uint8_t *r = m->ram + (p < 0xE0 && (m->lc & 4) ? p - 0x10 : p) * 256; m->rd[p] = m->lc & 1 ? r : (uint8_t *)(uintptr_t)m->rom + (p - 0xD0) * 256; m->wr[p] = m->lc & 2 ? r : g_nada; }      /* el banco 1 de D000h se guarda en C000h, que aqui no se usa */
    m->rd[0xC6] = m->sin ? 0 : m->prom; m->wr[0xC6] = g_nada;
}
static uint8_t suelto(const struct ap_maq *m)            /* lo que hay en el bus cuando no contesta nadie: el byte que se esta pintando */
{
    uint32_t y = m->linea, x = (uint32_t)(m->t + 65 - (m->linea_t - 65)) % 65; if (y > 191) y = 0; x = x < 25 ? 0 : x - 25;
    uint32_t p = m->modos & 4 ? 1 : 0; if ((m->modos & 9) == 8 && !((m->modos & 2) && y > 159)) return m->ram[0x2000 + p * 0x2000 + (y & 7) * 0x400 + (y >> 3 & 7) * 0x80 + (y >> 6) * 40 + x];
    return m->ram[0x400 + p * 0x400 + (y >> 3 & 7) * 0x80 + (y >> 6) * 40 + x];
}
static void altavoz(struct ap_maq *m) { if (m->alt) m->son_alto += (uint32_t)(m->t - m->son_ult); m->son_ult = m->t; m->alt ^= 1; }
static uint8_t io(struct ap_maq *m, uint32_t r, int esc, uint8_t v)
{
    switch (r >> 4) {
    case 0: return m->tecla; case 1: m->tecla &= 0x7F; return m->tecla;
    case 3: altavoz(m); break;
    case 5: if (r < 0x58) { static const uint8_t B[4] = { 1, 2, 4, 8 }; uint8_t b = B[r >> 1 & 3]; if (r & 1) m->modos |= b; else m->modos &= (uint8_t)~b; } break;
    case 6: {
        uint32_t k = r & 7; if (k >= 1 && k <= 3) return (uint8_t)((m->bot >> (k - 1) & 1) << 7 | (suelto(m) & 0x7F));
        if (k >= 4) { uint32_t q = k == 4 ? m->mx : k == 5 ? m->my : 32768; return (uint8_t)((m->t - m->mando_t < (q >> 8) * 11 + 12 ? 0x80 : 0) | (suelto(m) & 0x7F)); }
        break; }
    case 7: m->mando_t = m->t; break;
    case 8: {
        uint8_t l = (uint8_t)((r & 3) == 0 || (r & 3) == 3 ? 1 : 0); if (r & 8) l |= 4;      /* C088h a C08Fh, el banco 1 */
        if (r & 1) { if (m->lc_pre || (m->lc & 2)) l |= 2; m->lc_pre = !esc; } else m->lc_pre = 0;
        if (l != m->lc) { m->lc = l; mapa(m); }
        break; }
    case 14: return disco_io(m, r & 15, esc, v);
    default: break;
    }
    return suelto(m);
}
static uint8_t lee2(void *x, uint16_t a) { struct ap_maq *m = (struct ap_maq *)x; const uint8_t *p = m->rd[a >> 8]; if (p) return p[a & 255]; return a < 0xC100 ? io(m, a & 255, 0, 0) : suelto(m); }
static void esc2(void *x, uint16_t a, uint8_t v) { struct ap_maq *m = (struct ap_maq *)x; uint8_t *p = m->wr[a >> 8]; if (p) p[a & 255] = v; else if (a >> 8 == 0xC0) (void)io(m, a & 255, 1, v); }

/* ---------------------------------------------------------------- el Apple 1: la memoria y su terminal */
static uint8_t lee1(void *x, uint16_t a)
{
    struct ap_maq *m = (struct ap_maq *)x; if (a < 0x8000 || a >> 12 == 0xE) return m->ram[a];
    if (a >= 0xFF00) return m->rom[a & 255];
    if (a >> 12 == 0xD) switch (a & 3) {
        case 0: if (m->cra & 4) { m->cra &= 0x7F; return m->tecla; } return 0;
        case 1: return m->cra; case 2: return (uint8_t)(m->crb & 4 ? (m->dsp & 0x7F) | (m->dsp_va ? 0x80 : 0) : m->ddrb); default: return m->crb;
    }
    return (uint8_t)(a >> 8);
}
static void esc1(void *x, uint16_t a, uint8_t v)
{
    struct ap_maq *m = (struct ap_maq *)x; if (a < 0x8000 || a >> 12 == 0xE) { m->ram[a] = v; return; }
    if (a >> 12 != 0xD) return;
    switch (a & 3) { case 0: return; case 1: m->cra = (uint8_t)((m->cra & 0x80) | (v & 0x3F)); return; case 2: if (m->crb & 4) { if (!m->dsp_va) { m->dsp = v & 0x7F; m->dsp_va = 1; } } else m->ddrb = v; return; default: m->crb = v & 0x3F; }
}
static void letra1(struct ap_maq *m)                     /* una por cuadro: el terminal del Apple 1 no daba mas */
{
    if (!m->dsp_va) return;
    uint8_t c = m->dsp; m->dsp_va = 0; m->pinta = 1; int baja = c == 13; if (c >= 0x60) c &= 0x5F;
    if (!baja) { if (c < 0x20) return; m->txt[m->cy][m->cx] = c; if (++m->cx >= 40) baja = 1; }
    if (baja) { m->cx = 0; if (++m->cy > 23) { m->cy = 23; for (int y = 0; y < 24; y++) for (int x = 0; x < 40; x++) m->txt[y][x] = y < 23 ? m->txt[y + 1][x] : ' '; } }
}

/* ---------------------------------------------------------------- encender y andar */
void ap_reinicia(struct ap_maq *m, int del_todo)
{
    if (del_todo) { for (uint32_t i = 0; i < 0xC000; i++) m->ram[i] = i & 2 ? 0xFF : 0; for (int y = 0; y < 24; y++) for (int x = 0; x < 40; x++) m->txt[y][x] = ' '; m->cx = m->cy = 0; }
    m->cra = m->crb = m->ddrb = m->dsp = m->dsp_va = 0; m->tecla = 0; m->modos = 1; m->lc = m->lc_pre = 0; m->motor = 0; m->motor_fin = 0; m->fases = m->q6 = m->q7 = m->unidad = m->pide = m->escribiendo = 0; m->pinta = 1;
    if (m->modelo == AP_DOS) { if (del_todo) m->sin = !m->d[0].sect;      /* sin disquete, la ranura vacia: arranca en el BASIC y no se queda esperando */
        m->lc = 2; mapa(m); }
    c6502_reinicia(&m->c);
}
int ap_enciende(struct ap_maq *m, int modelo, uint8_t *ram, const uint8_t *rom, uint32_t rom_n)
{
    if (rom_n < (modelo == AP_UNO ? 256u : 12288u)) return -1;
    m->modelo = modelo; m->ram = ram; m->rom = rom; m->rom_n = rom_n; if (!m->factor) m->factor = 1;
    for (uint32_t i = 0; i < AP_RAM; i++) ram[i] = 0;
    if (modelo == AP_UNO) { for (uint32_t i = 256; i < rom_n && i < 256 + 4096; i++) ram[0xE000 + i - 256] = rom[i]; }
    else if (rom_n >= 12288 + 256) { for (uint32_t i = 0; i < 256; i++) m->prom[i] = rom[12288 + i]; m->prom_mia = 0; } else prom(m);
    m->c.ctx = m; m->c.lee = modelo == AP_UNO ? lee1 : lee2; m->c.esc = modelo == AP_UNO ? esc1 : esc2; m->c.decimal = 1; m->linea_t = m->t + 65; m->son_ult = m->t; ap_reinicia(m, 1); return 0;
}
int ap_tecla(struct ap_maq *m, uint8_t c)
{
    if (c == 0x80) { ap_reinicia(m, 0); return 1; }
    if (c >= 'a' && c <= 'z') c -= 32;
    if (m->modelo == AP_UNO) { if (m->cra & 0x80) return 0; if (c == 8) c = 0x5F; m->tecla = c | 0x80; m->cra |= 0x80; return 1; }      /* no tenia retroceso: borraba con el subrayado */
    if (m->tecla & 0x80) return 0;
    m->tecla = c | 0x80; return 1;
}
static void muestra(struct ap_maq *m)
{
    uint32_t largo = (uint32_t)(m->t - m->son_ult); if (m->alt) m->son_alto += largo; m->son_ult = m->t;
    int32_t v = (int32_t)(m->son_alto * 200u / (46u * m->factor)); m->son_alto = 0; if (v > 255) v = 255; v *= 64; m->son_med += (v * 256 - m->son_med) / 512; int32_t s = v - m->son_med / 256;
    if (m->son_n < sizeof m->son / sizeof *m->son) m->son[m->son_n++] = (int16_t)s;
}
int ap_corre(struct ap_maq *m, uint32_t us, uint32_t *faltan)
{
    uint64_t hz = (uint64_t)AP_HZ * m->factor, q = us * hz + m->resto, fin = m->t + q / 1000000u; m->resto = (uint32_t)(q % 1000000u); *faltan = 0; uint32_t paso = (uint32_t)(hz * 256 / 22255u);
    while (m->t < fin) {
        int espera = 0;
        if (m->pide) { if (carga(m)) espera = 1; else m->pide = 0; }
        else for (int u = 0; u < 2; u++) if (m->d[u].sucia && ((m->t - m->esc_t > AP_HZ / 3) || m->d[u].sucia == 2) && guarda(m, u)) espera = 1;
        if (!espera && m->prom_mia && m->c.pc == 0xC65C && m->modelo == AP_DOS && m->d[m->unidad].sect) espera = prom_haz(m);
        if (espera) { *faltan = (uint32_t)((fin - m->t) * 1000000u / hz); m->resto = 0; return 1; }
        m->t += (uint32_t)c6502_paso(&m->c); if (m->c.atascada) m->t += 7;
        while (m->t * 256 >= m->son_fin) { muestra(m); m->son_fin += paso; if (m->son_fin + ((uint64_t)paso << 12) < m->t * 256) m->son_fin = m->t * 256; }
        while (m->t >= m->linea_t) {
            m->linea_t += 65; if (++m->linea >= 262) m->linea = 0;
            if (m->linea < 192) m->modo_l[m->linea] = m->modos;
            else if (m->linea == 192) { m->cuadros++; m->pinta = 1; if (m->cuadro) m->cuadro(m->ctx); if (m->modelo == AP_UNO) letra1(m); }
        }
    }
    return 0;
}

/* ---------------------------------------------------------------- la pantalla */
static const uint32_t BAJA[16] = { 0x000000, 0x9B2A4E, 0x3A34A8, 0xC046E0, 0x1E6B4A, 0x808080, 0x3A8CF0, 0xB4B0F8, 0x5C5010, 0xE8762C, 0xA0A0A0, 0xF4A4C0, 0x3CC42C, 0xD0D858, 0x84E8BC, 0xFFFFFF };
static void letra(uint32_t *l, uint32_t c, uint32_t y, int inv, uint32_t col) { const uint8_t *g = L5[c & 63]; for (uint32_t x = 0; x < 7; x++) { int on = x >= 1 && x < 6 && y < 7 ? g[x - 1] >> y & 1 : 0; l[x * 2] = l[x * 2 + 1] = on != inv ? col : 0; } }
static void alta(uint32_t *l, const uint8_t *b, uint32_t col)      /* 280 puntos: el color sale de donde cae cada uno, y dos seguidos son blancos */
{
    uint8_t p[282], h[282]; p[0] = p[281] = h[0] = h[281] = 0; for (uint32_t x = 0; x < 280; x++) { p[x + 1] = b[x / 7] >> (x % 7) & 1; h[x + 1] = b[x / 7] >> 7; }
    for (uint32_t x = 1; x <= 280; x++) {
        uint32_t v = 0; if (col) v = p[x] ? col : 0;
        else if (p[x]) v = p[x - 1] || p[x + 1] ? 0xFFFFFF : (x & 1) ? h[x] ? 0x3A8CF0 : 0xC046E0 : h[x] ? 0xE8762C : 0x3CC42C;
        else if (p[x - 1] && p[x + 1]) v = (x & 1) ? h[x - 1] ? 0xE8762C : 0x3CC42C : h[x - 1] ? 0x3A8CF0 : 0xC046E0;
        l[(x - 1) * 2] = l[(x - 1) * 2 + 1] = v;
    }
}
void ap_imagen(const struct ap_maq *m, uint32_t *px)
{
    static const uint32_t FOS[3] = { 0, 0x4CF07A, 0xFFB43C }; uint32_t col = FOS[m->pant % 3], tc = col ? col : 0xFFFFFF; int parp = m->cuadros >> 4 & 1;
    for (uint32_t y = 0; y < 192; y++) {
        uint32_t *l = px + y * 2 * AP_W, f = y >> 3, k = y & 7;
        if (m->modelo == AP_UNO) { for (uint32_t x = 0; x < 40; x++) letra(l + x * 14, x == m->cx && f == m->cy ? parp ? '@' : ' ' : m->txt[f][x], k, 0, tc); }
        else {
            uint8_t md = m->modo_l[y]; uint32_t pag = md & 4 ? 2 : 1; const uint8_t *t = m->ram + 0x400 * pag + (f & 7) * 0x80 + (f >> 3) * 40;
            if ((md & 1) || ((md & 2) && y > 159)) { for (uint32_t x = 0; x < 40; x++) letra(l + x * 14, t[x], k, t[x] < 0x40 || (t[x] < 0x80 && parp), tc); }
            else if (md & 8) alta(l, m->ram + 0x2000 * pag + k * 0x400 + (f & 7) * 0x80 + (f >> 3) * 40, col);
            else for (uint32_t x = 0; x < 40; x++) { uint32_t c = BAJA[k > 3 ? t[x] >> 4 : t[x] & 15]; if (col) { uint32_t g = ((c >> 16) + (c >> 8 & 255) + (c & 255)) / 3; c = ((col >> 16) * g / 255) << 16 | ((col >> 8 & 255) * g / 255) << 8 | (col & 255) * g / 255; } for (uint32_t i = 0; i < 14; i++) l[x * 14 + i] = c; }
        }
        for (uint32_t x = 0; x < AP_W; x++) l[AP_W + x] = l[x];
    }
}
uint64_t ap_firma(const struct ap_maq *m)                /* para no repintar lo mismo */
{
    uint64_t h = 1469598103934665603ull ^ (m->cuadros >> 4 & 1) ^ (uint64_t)m->pant << 8;
#define J(p, n) for (uint32_t i_ = 0; i_ < (n); i_ += 8) { uint64_t w_; __builtin_memcpy(&w_, (const uint8_t *)(p) + i_, 8); h = (h ^ w_) * 1099511628211ull; h ^= h >> 29; }
    if (m->modelo == AP_UNO) { J(m->txt, 960) return h ^ (uint64_t)(m->cx + m->cy * 64) << 16; }
    J(m->modo_l, 192) J(m->ram + 0x400, 0x800) if (m->modos & 8) J(m->ram + 0x2000, 0x4000)
#undef J
    return h;
}
static uint32_t sale(char *o, uint32_t cap, uint32_t n, const char *s) { while (*s && n + 1 < cap) o[n++] = *s++; o[n] = 0; return n; }
static uint32_t sx(char *o, uint32_t cap, uint32_t n, const char *s, uint32_t v, int d) { char t[12]; n = sale(o, cap, n, s); for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[v >> (4 * (d - 1 - i)) & 15]; t[d] = 0; return sale(o, cap, n, t); }
uint32_t ap_informe(const struct ap_maq *m, char *o, uint32_t cap)
{
    const struct c6502 *c = &m->c; uint32_t n = sale(o, cap, 0, m->modelo == AP_UNO ? "Apple 1" : "Apple II");
    n = sx(o, cap, n, "\nPC ", c->pc, 4); n = sx(o, cap, n, " A ", c->a, 2); n = sx(o, cap, n, " X ", c->x, 2); n = sx(o, cap, n, " Y ", c->y, 2); n = sx(o, cap, n, " S ", c->s, 2); n = sx(o, cap, n, " P ", c->p, 2); if (c->atascada) n = sale(o, cap, n, " PARADO");
    n = sx(o, cap, n, "\nCuadros ", m->cuadros, 8); if (m->modelo == AP_UNO) return sale(o, cap, n, "\n");
    n = sx(o, cap, n, " modos ", m->modos, 2); n = sx(o, cap, n, " tarjeta de lenguaje ", m->lc, 1); n = sale(o, cap, n, m->prom_mia ? "\nDisk II: ROM propia" : "\nDisk II: su ROM"); n = sx(o, cap, n, " unidad ", m->unidad + 1u, 1); n = sale(o, cap, n, m->motor ? " en marcha" : " parada");
    for (int u = 0; u < 2; u++) { n = sx(o, cap, n, u ? "  2: " : "  1: ", m->d[u].sect, 3); n = sx(o, cap, n, " cabezal ", (uint32_t)m->d[u].media, 2); }
    return sale(o, cap, n, "\n");
}
