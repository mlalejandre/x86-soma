/* SOMA_690_ATARI2600: ver a26.h */
#include <stddef.h>
#include "a26.h"
#include "a26_paleta.h"

#define EST_MAGIA 0x36324131u           /* "1A26" */
#define LINEA     228                   /* relojes de color por linea */
#define HBLANK    68

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; for (uint32_t i = 0; i < n; i++) a[i] = b[i]; }

/* ================================================================ el cuadro: posicion vertical y norma */
static int vis_lineas(const struct a26 *a) { return a->norma == A26_NTSC ? 192 : 228; }
static void pon_norma(struct a26 *a, int norma)
{
    a->norma = norma;
    a->alto = norma == A26_NTSC ? 210 : 250;
    if (a->ystart > A26_LINEAS - a->alto) a->ystart = A26_LINEAS - a->alto;
}
static void nuevo_cuadro(struct a26 *a)
{
    struct a26_tia *t = &a->tia;
    a->lineas_cuadro = t->linea;
    if (a->destino && t->linea < A26_LINEAS)                       /* lo que no se dibujo en este cuadro, negro */
        for (uint32_t i = (uint32_t)t->linea * A26_ANCHO; i < A26_ANCHO * A26_LINEAS; i++) a->destino[i] = 0;
    if (!a->norma_fija) {                                          /* PAL: 312 lineas; NTSC: 262 */
        if (t->linea >= 290) { if (a->pal_votos < 8) a->pal_votos++; }
        else if (t->linea >= 240) { if (a->pal_votos > -8) a->pal_votos--; }
        if (a->pal_votos >= 4 && a->norma == A26_NTSC) pon_norma(a, A26_PAL);
        if (a->pal_votos <= -4 && a->norma != A26_NTSC) pon_norma(a, A26_NTSC);
    }
    if (a->primera >= 0) {                                         /* la imagen, centrada en lo que el juego no borra */
        /* un juego que no usa VBLANK (lo apaga al principio): donde suele empezar la imagen (3 de VSYNC y 37 o 45 de VBLANK) */
        int pr = a->primera >= 20 ? a->primera : a->norma == A26_NTSC ? 40 : 48;
        int c = pr - (a->alto - vis_lineas(a)) / 2;
        if (c < 0) c = 0;
        if (c > A26_LINEAS - a->alto) c = A26_LINEAS - a->alto;
        if (c == a->ystart) a->ystart_n = 0;
        else if (a->cuadros < 30) a->ystart = c;
        else if (c == a->ystart_cand) { if (++a->ystart_n >= 8) { a->ystart = c; a->ystart_n = 0; } }
        else { a->ystart_cand = c; a->ystart_n = 1; }
    }
    if (a->destino == a->pantalla) {                                 /* SOMA_735_ATARI_FOSFORO: la media con el cuadro anterior */
        if (!a->hay_previa || a->sin_fosforo) { cp(a->previa, a->pantalla, sizeof a->previa); cp(a->mezcla, a->pantalla, sizeof a->mezcla); a->hay_previa = 1; }
        else for (uint32_t i = 0; i < A26_ANCHO * A26_LINEAS; i++) {
            uint32_t c = a->pantalla[i], q = a->previa[i];
            a->mezcla[i] = c == q ? c : (((c & 0xFEFEFEu) >> 1) + ((q & 0xFEFEFEu) >> 1) + (c & q & 0x010101u)) | (c & 0xFF000000u);
            a->previa[i] = c;
        }
    }
    t->linea = 0; a->primera = -1;
    a->cuadro_listo = 1; a->cuadros++;
}

/* ================================================================ sonido de la TIA */
static int p4_paso(int x) { return ((x << 1) | (((x >> 3) ^ (x >> 2)) & 1)) & 0xF; }
static int p5_paso(int x) { return ((x << 1) | (((x >> 4) ^ (x >> 2)) & 1)) & 0x1F; }
static int p9_paso(int x) { return ((x << 1) | (((x >> 8) ^ (x >> 4)) & 1)) & 0x1FF; }
static int c31_paso(struct a26_canal *c) { c->c31 = c->c31 >= 30 ? 0 : c->c31 + 1; return c->c31 == 0 || c->c31 == 18; }
static int div3_paso(struct a26_canal *c) { if (++c->div3 >= 3) { c->div3 = 0; return 1; } return 0; }
void a26_canal_tick(struct a26_canal *c, uint8_t audc, uint8_t audf)   /* SOMA_708: tambien la usa el Atari 7800 */
{
    if (c->div > 0) { c->div--; return; }
    c->div = audf & 31;
    switch (audc & 15) {
    case 0: case 11: c->sal = 1; break;
    case 1: c->p4 = p4_paso(c->p4); c->sal = c->p4 & 1; break;
    case 2: if (c31_paso(c)) { c->p4 = p4_paso(c->p4); c->sal = c->p4 & 1; } break;
    case 3: c->p5 = p5_paso(c->p5); if (c->p5 & 1) { c->p4 = p4_paso(c->p4); c->sal = c->p4 & 1; } break;
    case 4: case 5: c->sal ^= 1; break;
    case 6: case 10: if (c31_paso(c)) c->sal ^= 1; break;
    case 7: c->p5 = p5_paso(c->p5); if (c->p5 & 1) c->sal ^= 1; break;
    case 8: c->p9 = p9_paso(c->p9); c->sal = c->p9 & 1; break;
    case 9: c->p5 = p5_paso(c->p5); c->sal = c->p5 & 1; break;
    case 12: case 13: if (div3_paso(c)) c->sal ^= 1; break;
    case 14: if (div3_paso(c) && c31_paso(c)) c->sal ^= 1; break;
    default: if (div3_paso(c)) { c->p5 = p5_paso(c->p5); if (c->p5 & 1) c->sal ^= 1; } break;
    }
}
static void sonido_tick(struct a26 *a)
{
    struct a26_tia *t = &a->tia;
    int v = 0;
    for (int i = 0; i < 2; i++) { a26_canal_tick(&a->son[i], t->audc[i], t->audf[i]); if (a->son[i].sal) v += t->audv[i] & 15; }
    if (!a->frec_salida) return;
    a->acc += v; a->acc_n++;
    uint32_t ticks = a->norma == A26_NTSC ? 31400u : 31113u;       /* dos por linea */
    a->pos_rs += (uint32_t)a->frec_salida;
    if (a->pos_rs < ticks) return;
    int32_t x = a->acc * 1000 / a->acc_n;
    a->acc = 0; a->acc_n = 0;
    while (a->pos_rs >= ticks) {                                   /* a 48 kHz salen una o dos muestras por cada una de la TIA */
        a->pos_rs -= ticks;
        int32_t y = x - a->hp_x + a->hp_y * 1015 / 1024;          /* sin la componente continua (hacia cero: no se atasca) */
        a->hp_x = x; a->hp_y = y;
        if (y > 32767) y = 32767;
        if (y < -32768) y = -32768;
        if (a->n + 2 <= (int)(sizeof a->buf / sizeof a->buf[0])) { a->buf[a->n++] = (int16_t)y; a->buf[a->n++] = (int16_t)y; }
    }
}

/* ================================================================ la TIA: dibujar */
static const uint8_t COPIAS[8] = { 1, 3, 5, 7, 9, 1, 13, 1 };      /* bits: copia en +0, +16, +32, +64 */
static int en_copia(int d, int nus, int ancho)
{
    static const uint8_t OFF[4] = { 0, 16, 32, 64 };
    uint8_t m = COPIAS[nus & 7];
    for (int k = 0; k < 4; k++) if (m >> k & 1) { int e = d - OFF[k]; if (e >= 0 && e < ancho) return e; }
    return -1;
}
static int pix_jugador(const struct a26_tia *t, int i, int x)
{
    uint8_t g = t->vdelp[i] ? t->grp_v[i] : t->grp[i];
    if (!g) return 0;
    int d = x - t->pos[i]; if (d < 0) d += A26_ANCHO;
    int nus = t->nusiz[i] & 7, esc = nus == 5 ? 2 : nus == 7 ? 4 : 1;
    int e = en_copia(d, nus, 8 * esc);
    if (e < 0) return 0;
    int b = e / esc; if (t->refp[i] & 8) b = 7 - b;
    return (g >> (7 - b)) & 1;
}
static int pix_misil(const struct a26_tia *t, int i, int x)
{
    if (!(t->enam[i] & 2) || (t->resmp[i] & 2)) return 0;
    int d = x - t->pos[2 + i]; if (d < 0) d += A26_ANCHO;
    return en_copia(d, t->nusiz[i] & 7, 1 << ((t->nusiz[i] >> 4) & 3)) >= 0;
}
static int pix_bola(const struct a26_tia *t, int x)
{
    if (!((t->vdelbl ? t->enabl_v : t->enabl) & 2)) return 0;
    int d = x - t->pos[4]; if (d < 0) d += A26_ANCHO;
    return d < (1 << ((t->ctrlpf >> 4) & 3));
}
static uint64_t campo(const struct a26_tia *t)                     /* los 40 bits del campo de juego, de izquierda a derecha */
{
    uint32_t izq = 0;
    for (int b = 0; b < 20; b++) {
        int v = b < 4 ? (t->pf[0] >> (4 + b)) & 1 : b < 12 ? (t->pf[1] >> (11 - b)) & 1 : (t->pf[2] >> (b - 12)) & 1;
        izq |= (uint32_t)v << b;
    }
    uint32_t der = 0;
    if (t->ctrlpf & 1) for (int b = 0; b < 20; b++) der |= ((izq >> (19 - b)) & 1u) << b;
    else der = izq;
    return (uint64_t)izq | (uint64_t)der << 20;
}
static const uint32_t *paleta(const struct a26 *a) { return a->norma == A26_PAL ? A26_PAL_PAL : a->norma == A26_SECAM ? A26_PAL_SECAM : A26_PAL_NTSC; }
static void dibuja(struct a26 *a, int x0, int x1)
{
    struct a26_tia *t = &a->tia;
    uint32_t *fila = a->destino && t->linea < A26_LINEAS ? a->destino + (uint32_t)t->linea * A26_ANCHO : 0;
    const uint32_t *pal = paleta(a);
    uint64_t pf = campo(t);
    int negro = (t->vblank & 2) != 0, prio = (t->ctrlpf & 4) != 0, marcador = (t->ctrlpf & 2) != 0;
    int hay_obj = t->grp[0] | t->grp[1] | t->grp_v[0] | t->grp_v[1] | (t->enam[0] & 2) | (t->enam[1] & 2) | (t->enabl & 2) | (t->enabl_v & 2);
    for (int x = x0; x < x1; x++) {
        if (t->hmove_negro && x < 8) { if (fila) fila[x] = 0; continue; }
        int f = (int)(pf >> (x >> 2) & 1), p0 = 0, p1 = 0, m0 = 0, m1 = 0, bl = 0;
        if (hay_obj) {
            p0 = pix_jugador(t, 0, x); p1 = pix_jugador(t, 1, x);
            m0 = pix_misil(t, 0, x); m1 = pix_misil(t, 1, x); bl = pix_bola(t, x);
            if (p0 + p1 + m0 + m1 + bl + f >= 2) {                     /* colisiones */
                uint8_t *c = t->cx;
                if (m0 && p1) c[0] |= 0x80;
                if (m0 && p0) c[0] |= 0x40;
                if (m1 && p0) c[1] |= 0x80;
                if (m1 && p1) c[1] |= 0x40;
                if (p0 && f) c[2] |= 0x80;
                if (p0 && bl) c[2] |= 0x40;
                if (p1 && f) c[3] |= 0x80;
                if (p1 && bl) c[3] |= 0x40;
                if (m0 && f) c[4] |= 0x80;
                if (m0 && bl) c[4] |= 0x40;
                if (m1 && f) c[5] |= 0x80;
                if (m1 && bl) c[5] |= 0x40;
                if (bl && f) c[6] |= 0x80;
                if (p0 && p1) c[7] |= 0x80;
                if (m0 && m1) c[7] |= 0x40;
            }
        }
        if (!fila) continue;
        if (negro) { fila[x] = 0; continue; }
        uint8_t col = t->colubk;
        uint8_t cpf = marcador && !prio ? (x < 80 ? t->colup[0] : t->colup[1]) : t->colupf;
        if (prio) {
            if (f || bl) col = cpf;
            else if (p0 || m0) col = t->colup[0];
            else if (p1 || m1) col = t->colup[1];
        } else {
            if (p0 || m0) col = t->colup[0];
            else if (p1 || m1) col = t->colup[1];
            else if (f || bl) col = f ? cpf : t->colupf;
        }
        fila[x] = pal[col >> 1];
    }
}
static void fin_linea(struct a26 *a)
{
    struct a26_tia *t = &a->tia;
    sonido_tick(a); sonido_tick(a);
    if (!(t->vblank & 2) && a->primera < 0) a->primera = t->linea;
    t->linea++; t->punto = 0; t->hmove_negro = 0;
    if (t->linea >= 320) nuevo_cuadro(a);                          /* un juego que no da VSYNC (o se ha colgado) */
}
/* la TIA hasta el reloj r (absoluto) */
static void al_dia(struct a26 *a, uint64_t r)
{
    struct a26_tia *t = &a->tia;
    while (a->reloj < r) {
        int p = t->punto, hasta = LINEA;
        if (r - a->reloj < (uint64_t)(LINEA - p)) hasta = p + (int)(r - a->reloj);
        if (hasta > HBLANK) dibuja(a, p < HBLANK ? 0 : p - HBLANK, hasta - HBLANK);
        a->reloj += (uint64_t)(hasta - p); t->punto = hasta;
        if (t->punto >= LINEA) fin_linea(a);
    }
}
/* el reloj de color del acceso en curso (el ultimo ciclo de la instruccion) */
static uint64_t ahora(const struct a26 *a) { return a->ini + (uint64_t)a->cpu.op_ciclos * 3u; }

/* ================================================================ la TIA: registros */
static int pos_resp(int punto, int off)                            /* RESPx/RESMx/RESBL: donde queda el objeto */
{
    if (punto < HBLANK) return off == 5 ? 3 : 2;
    int p = punto - HBLANK + off;
    return p >= A26_ANCHO ? p - A26_ANCHO : p;
}
static void bloquea_misil(struct a26_tia *t, int i)
{
    int nus = t->nusiz[i] & 7, c = nus == 5 ? 6 : nus == 7 ? 10 : 3;
    t->pos[2 + i] = (int16_t)((t->pos[i] + c) % A26_ANCHO);
}
static void tia_esc(struct a26 *a, uint8_t r, uint8_t v)
{
    struct a26_tia *t = &a->tia;
    switch (r) {
    case 0x00: if ((v & 2) && !(t->vsync & 2) && t->linea >= 10) nuevo_cuadro(a);
               t->vsync = v; break;
    case 0x01:
        if ((t->vblank & 0x80) && !(v & 0x80)) a->descarga = a->reloj;          /* los paddles empiezan a cargarse */
        if (!(v & 0x40)) t->enclave[0] = t->enclave[1] = 0;
        t->vblank = v; break;
    case 0x02: t->wsync = 1; break;
    case 0x04: case 0x05: t->nusiz[r - 4] = v; break;
    case 0x06: case 0x07: t->colup[r - 6] = v & 0xFE; break;
    case 0x08: t->colupf = v & 0xFE; break;
    case 0x09: t->colubk = v & 0xFE; break;
    case 0x0A: t->ctrlpf = v; break;
    case 0x0B: case 0x0C: t->refp[r - 0x0B] = v; break;
    case 0x0D: case 0x0E: case 0x0F: t->pf[r - 0x0D] = v; break;
    case 0x10: case 0x11: t->pos[r - 0x10] = (int16_t)pos_resp(t->punto, 5); break;
    case 0x12: case 0x13: case 0x14: t->pos[r - 0x10] = (int16_t)pos_resp(t->punto, 4); break;
    case 0x15: case 0x16: t->audc[r - 0x15] = v & 15; break;
    case 0x17: case 0x18: t->audf[r - 0x17] = v & 31; break;
    case 0x19: case 0x1A: t->audv[r - 0x19] = v & 15; break;
    case 0x1B: t->grp[0] = v; t->grp_v[1] = t->grp[1]; break;
    case 0x1C: t->grp[1] = v; t->grp_v[0] = t->grp[0]; t->enabl_v = t->enabl; break;
    case 0x1D: case 0x1E: t->enam[r - 0x1D] = v; break;
    case 0x1F: t->enabl = v; break;
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: t->hm[r - 0x20] = (int8_t)((int8_t)v >> 4); break;
    case 0x25: case 0x26: t->vdelp[r - 0x25] = v & 1; break;
    case 0x27: t->vdelbl = v & 1; break;
    case 0x28: case 0x29: {
        int i = r - 0x28;
        t->resmp[i] = v;
        if (v & 2) bloquea_misil(t, i);
        break; }
    case 0x2A:
        for (int i = 0; i < 5; i++) { int p = t->pos[i] - t->hm[i]; while (p < 0) p += A26_ANCHO; while (p >= A26_ANCHO) p -= A26_ANCHO; t->pos[i] = (int16_t)p; }
        for (int i = 0; i < 2; i++) if (t->resmp[i] & 2) bloquea_misil(t, i);
        if (t->punto < HBLANK) t->hmove_negro = 1;
        break;
    case 0x2B: for (int i = 0; i < 5; i++) t->hm[i] = 0; break;
    case 0x2C: for (int i = 0; i < 8; i++) t->cx[i] = 0; break;
    default: break;
    }
}
static uint8_t tia_lee(struct a26 *a, uint8_t r)
{
    struct a26_tia *t = &a->tia;
    uint8_t v = 0;
    if (r < 8) v = t->cx[r];
    else if (r < 12) {                                             /* paddles: el condensador se carga segun la posicion */
        int i = r - 8;
        if (!(t->vblank & 0x80) && a->hay_paddles) {
            uint64_t lineas = (a->reloj - a->descarga) / LINEA;
            if (lineas >= (uint64_t)(a->paddle[i] * 3u / 4u + 4u)) v = 0x80;
        }
    } else if (r < 14) {                                           /* botones: 0 = pulsado */
        int j = r - 12;
        int pul = (a->joy[j] & A26_FUEGO) != 0;
        if (t->vblank & 0x40) { if (pul) t->enclave[j] = 1; pul = t->enclave[j]; }
        v = pul ? 0x00 : 0x80;
    }
    return (uint8_t)(v | (a->bus & 0x3F));
}

/* ================================================================ la RIOT */
static uint64_t ciclo_cpu(const struct a26 *a) { return ahora(a) / 3u; }
static uint8_t riot_lee(struct a26 *a, uint16_t d)
{
    if (d & 4) {
        /* el valor escrito baja uno en el ciclo siguiente y luego uno por intervalo; pasa por cero en val * intervalo + 1 */
        uint64_t el = ciclo_cpu(a) - a->tim_ini, fin = ((uint64_t)a->tim_val << a->tim_sh) + 1u;
        if (d & 1) return el >= fin ? 0x80 : 0x00;                 /* TIMINT */
        if (!el) return (uint8_t)a->tim_val;
        if (el < fin) return (uint8_t)(a->tim_val - 1u - ((el - 1u) >> a->tim_sh));
        uint8_t v = (uint8_t)(0xFFu - ((el - fin) & 0xFFu));     /* tras pasar por cero cuenta en cada ciclo... */
        a->tim_val = v; a->tim_ini = ciclo_cpu(a);                 /* ...y al leerlo vuelve al intervalo que se escribio */
        return v;
    }
    switch (d & 3) {
    case 0: {                                                      /* SWCHA: los mandos (0 = pulsado) */
        uint8_t j = 0xFF;
        for (int k = 0; k < 2; k++) {
            uint8_t b = a->joy[k], sh = k ? 0 : 4;
            if (b & A26_DCHA) j &= (uint8_t)~(8u << sh);
            if (b & A26_IZQ) j &= (uint8_t)~(4u << sh);
            if (b & A26_ABAJO) j &= (uint8_t)~(2u << sh);
            if (b & A26_ARRIBA) j &= (uint8_t)~(1u << sh);
        }
        if (a->hay_paddles) {                                      /* los botones de los paddles van en SWCHA */
            j = 0xFF;
            if (a->joy[0] & A26_FUEGO) j &= 0x7F;
            if (a->joy[1] & A26_FUEGO) j &= 0xBF;
        }
        return (uint8_t)((a->swcha_out & a->swacnt) | (j & ~a->swacnt)); }
    case 1: return a->swacnt;
    case 2: {                                                      /* SWCHB: los interruptores de la consola */
        uint8_t s = 0x0B;
        if (a->consola & A26_RESET) s &= (uint8_t)~1u;
        if (a->consola & A26_SELECT) s &= (uint8_t)~2u;
        if (a->color_bn) s &= (uint8_t)~8u;
        if (a->dificultad[0]) s |= 0x40;
        if (a->dificultad[1]) s |= 0x80;
        return (uint8_t)((a->swchb_out & a->swbcnt) | (s & ~a->swbcnt)); }
    default: return a->swbcnt;
    }
}
static void riot_esc(struct a26 *a, uint16_t d, uint8_t v)
{
    if (d & 4) {
        if (d & 0x10) { static const uint8_t SH[4] = { 0, 3, 6, 10 }; a->tim_sh = SH[d & 3]; a->tim_val = v; a->tim_ini = ciclo_cpu(a); }
        return;
    }
    switch (d & 3) {
    case 0: a->swcha_out = v; break;
    case 1: a->swacnt = v; break;
    case 2: a->swchb_out = v; break;
    default: a->swbcnt = v; break;
    }
}

/* ================================================================ el cartucho */
static void bancos(struct a26 *a)
{
    uint32_t t = a->rom_tam;
    switch (a->tipo) {
    case A26_2K: for (int i = 0; i < 4; i++) a->map[i] = t > 1024u ? (uint32_t)(i & 1) * 1024u : 0; break;   /* 1K y 2K, repetidos */
    case A26_E0: a->map[3] = 7u * 1024u; break;                   /* los otros tres los ponen sus puntos calientes */
    case A26_3F: { uint32_t nb = t / 2048u; uint32_t b = nb ? (uint32_t)a->banco % nb : 0;
        a->map[0] = b * 2048u; a->map[1] = b * 2048u + 1024u; a->map[2] = t - 2048u; a->map[3] = t - 1024u; break; }
    case A26_E7: break;                                            /* se lee aparte */
    default: for (int i = 0; i < 4; i++) a->map[i] = (uint32_t)a->banco * 4096u + (uint32_t)i * 1024u; break;
    }
    for (int i = 0; i < 4; i++) if (t < 1024u || a->map[i] > t - 1024u) a->map[i] = 0;   /* SOMA_917_PARTIDAS_SEGURAS: sin desbordar (map de una partida: 0xFFFFFC00 + 1024 = 0) */
}
static void caliente(struct a26 *a, uint16_t off)                  /* los puntos calientes: tocar una direccion cambia el banco */
{
    int b = -1;
    switch (a->tipo) {
    case A26_F8: if (off == 0xFF8 || off == 0xFF9) b = off - 0xFF8; break;
    case A26_F6: if (off >= 0xFF6 && off <= 0xFF9) b = off - 0xFF6; break;
    case A26_F4: if (off >= 0xFF4 && off <= 0xFFB) b = off - 0xFF4; break;
    case A26_FA: if (off >= 0xFF8 && off <= 0xFFA) b = off - 0xFF8; break;
    case A26_E0: if (off >= 0xFE0 && off <= 0xFF7) { int s = (off - 0xFE0) >> 3; a->map[s] = (uint32_t)(off & 7) * 1024u; } return;
    case A26_E7: if (off >= 0xFE0 && off <= 0xFE7) a->e7_sl = off - 0xFE0; else if (off >= 0xFE8 && off <= 0xFEB) a->e7_ram = off - 0xFE8; return;
    default: return;
    }
    if (b >= 0 && b != a->banco) { a->banco = b; bancos(a); }
}
static uint8_t cart_lee(struct a26 *a, uint16_t off)
{
    caliente(a, off);
    if (a->tipo == A26_E7) {
        if (off < 0x800) {
            if (a->e7_sl == 7) return off >= 0x400 ? a->cram[off - 0x400] : a->bus;
            return a->rom[(uint32_t)a->e7_sl * 2048u + off];
        }
        if (off < 0x900) return a->bus;
        if (off < 0xA00) return a->cram[1024 + a->e7_ram * 256 + (off - 0x900)];
        return a->rom[0x3800u + off - 0x800u];
    }
    if (a->sc) {
        if (a->tipo == A26_FA) { if (off < 0x100) return a->bus; if (off < 0x200) return a->cram[off - 0x100]; }
        else { if (off < 0x80) return a->bus; if (off < 0x100) return a->cram[off - 0x80]; }
    }
    return a->rom[a->map[off >> 10] + (off & 0x3FFu)];
}
static void cart_esc(struct a26 *a, uint16_t off, uint8_t v)
{
    caliente(a, off);
    if (a->tipo == A26_E7) {
        if (off < 0x400 && a->e7_sl == 7) a->cram[off] = v;
        else if (off >= 0x800 && off < 0x900) a->cram[1024 + a->e7_ram * 256 + (off - 0x800)] = v;
        return;
    }
    if (a->sc) {
        if (a->tipo == A26_FA) { if (off < 0x100) a->cram[off] = v; }
        else if (off < 0x80) a->cram[off] = v;
    }
}

/* SOMA_782_DECO_A26: el sitio en la ROM de una direccion del cartucho; 0xFFFFFFFF si no lo es (la RAM de los cartuchos) */
uint32_t a26_rom_dir(const struct a26 *a, uint16_t d)
{
    d &= 0x1FFF;
    if (!(d & 0x1000)) return 0xFFFFFFFFu;
    uint32_t off = d & 0xFFFu, r;
    if (a->tipo == A26_E7) {
        if (off < 0x800) { if (a->e7_sl == 7) return 0xFFFFFFFFu; r = (uint32_t)a->e7_sl * 2048u + off; }
        else if (off < 0xA00) return 0xFFFFFFFFu;
        else r = 0x3800u + off - 0x800u;
    } else {
        if (a->sc && off < (a->tipo == A26_FA ? 0x200u : 0x100u)) return 0xFFFFFFFFu;
        r = a->map[off >> 10] + (off & 0x3FFu);
    }
    return r < a->rom_tam ? r : 0xFFFFFFFFu;
}

/* ================================================================ el bus del 6507 (13 lineas) */
uint8_t a26_lee(struct a26 *a, uint16_t d)
{
    d &= 0x1FFF;
    uint8_t v;
    if (d & 0x1000) { v = cart_lee(a, d & 0xFFF); if (a->deco_lee) a->deco_lee(a->deco_ctx, d, v); }   /* SOMA_782 */
    else if (!(d & 0x80)) { al_dia(a, ahora(a)); v = tia_lee(a, (uint8_t)(d & 0x0F)); }
    else if (!(d & 0x200)) v = a->ram[d & 0x7F];
    else v = riot_lee(a, d);
    a->bus = v;
    return v;
}
void a26_esc(struct a26 *a, uint16_t d, uint8_t v)
{
    d &= 0x1FFF;
    a->bus = v;
    if (d & 0x1000) { cart_esc(a, d & 0xFFF, v); return; }
    if (a->tipo == A26_3F && d < 0x40) { a->banco = v; bancos(a); }      /* Tigervision: el banco se elige escribiendo en $00-$3F */
    if (!(d & 0x80)) { al_dia(a, ahora(a)); tia_esc(a, (uint8_t)(d & 0x3F), v); if (a->deco_tia) a->deco_tia(a->deco_ctx, (uint8_t)(d & 0x3F), v); }   /* SOMA_782 */
    else if (!(d & 0x200)) a->ram[d & 0x7F] = v;
    else riot_esc(a, d, v);
}
static uint8_t c_lee(void *ctx, uint16_t d) { return a26_lee((struct a26 *)ctx, d); }
static void c_esc(void *ctx, uint16_t d, uint8_t v) { a26_esc((struct a26 *)ctx, d, v); }

int a26_paso(struct a26 *a)
{
    a->ini = a->reloj;
    if (a->deco_traza) a->deco_traza(a->deco_ctx, a->cpu.pc);           /* SOMA_782 */
    int c = c6502_paso(&a->cpu);
    al_dia(a, a->ini + (uint64_t)c * 3u);
    if (a->tia.wsync) {                                            /* WSYNC: la CPU espera al principio de la linea siguiente */
        a->tia.wsync = 0;
        if (a->tia.punto) al_dia(a, a->reloj + (uint64_t)(LINEA - a->tia.punto));
    }
    return c;
}
void a26_cuadro(struct a26 *a)
{
    a->cuadro_listo = 0;
    for (int guarda = 0; !a->cuadro_listo && guarda < 40000; guarda++) a26_paso(a);
    if (!a->cuadro_listo) nuevo_cuadro(a);                         /* la CPU atascada: que la imagen siga */
    a->consola_ant = a->consola;
}

/* ================================================================ carga */
static int cuenta(const uint8_t *r, uint32_t n, const uint8_t *f, uint32_t k)
{
    int c = 0;
    for (uint32_t i = 0; i + k <= n; i++) { uint32_t j = 0; while (j < k && r[i + j] == f[j]) j++; if (j == k) c++; }
    return c;
}
static int firma(const uint8_t *r, uint32_t n, const uint8_t (*f)[3], int nf)
{
    for (int i = 0; i < nf; i++) if (cuenta(r, n, f[i], 3)) return 1;
    return 0;
}
static int superchip(const uint8_t *r, uint32_t n)                 /* los 256 primeros bytes de cada banco, todos iguales */
{
    for (uint32_t b = 0; b + 4096 <= n; b += 4096) for (uint32_t i = 1; i < 256; i++) if (r[b + i] != r[b]) return 0;
    return 1;
}
int a26_detecta(const uint8_t *r, uint32_t n, int *sc)
{
    static const uint8_t E0[][3] = { { 0x8D, 0xE0, 0x1F }, { 0x8D, 0xE0, 0x5F }, { 0x8D, 0xE9, 0xFF }, { 0x0C, 0xE0, 0x1F },
                                     { 0xAD, 0xE0, 0x1F }, { 0xAD, 0xE9, 0xFF }, { 0xAD, 0xED, 0xFF }, { 0xAD, 0xF3, 0xBF } };
    static const uint8_t E7[][3] = { { 0xAD, 0xE2, 0xFF }, { 0xAD, 0xE5, 0xFF }, { 0xAD, 0xE5, 0x1F }, { 0xAD, 0xE7, 0x1F },
                                     { 0x0C, 0xE7, 0x1F }, { 0x8D, 0xE7, 0xFF }, { 0x8D, 0xE7, 0x1F } };
    static const uint8_t T3F[2] = { 0x85, 0x3F };
    int s = 0, t = -1;
    int tig = n >= 4096 && n % 2048 == 0 && cuenta(r, n, T3F, 2) >= 2;
    if (n == 1024 || n == 2048) t = A26_2K;
    else if (n == 4096) t = A26_4K;
    else if (n == 8192) t = firma(r, n, E0, 8) ? A26_E0 : tig ? A26_3F : A26_F8;
    else if (n == 12288) { t = A26_FA; s = 1; }
    else if (n == 16384) t = firma(r, n, E7, 7) ? A26_E7 : tig ? A26_3F : A26_F6;
    else if (n == 32768) t = tig ? A26_3F : A26_F4;
    else if (tig && n <= A26_ROM_MAX) t = A26_3F;
    if ((t == A26_F8 || t == A26_F6 || t == A26_F4) && superchip(r, n)) s = 1;
    if (t == A26_E7) s = 1;
    if (sc) *sc = s;
    return t;
}
const char *a26_tipo_nombre(int t)
{
    static const char *const N[A26_TIPOS] = { "2K", "4K", "F8", "F6", "F4", "FA (CBS RAM Plus)", "E0 (Parker Brothers)", "E7 (M-Network)", "3F (Tigervision)" };
    return t >= 0 && t < A26_TIPOS ? N[t] : "?";
}
void a26_reinicia(struct a26 *a)
{
    cero(&a->tia, sizeof a->tia); cero(a->son, sizeof a->son); cero(a->ram, sizeof a->ram);
    for (int i = 0; i < 2; i++) { a->son[i].p4 = 0xF; a->son[i].p5 = 0x1F; a->son[i].p9 = 0x1FF; }
    a->swcha_out = a->swacnt = a->swchb_out = a->swbcnt = 0;
    a->tim_val = 0; a->tim_sh = 10; a->tim_ini = 0;
    a->banco = a->tipo == A26_F8 ? 1 : a->tipo == A26_F6 ? 0 : a->tipo == A26_F4 ? 0 : a->tipo == A26_FA ? 2 : 0;
    a->e7_sl = 0; a->e7_ram = 0;
    if (a->tipo == A26_E0) { a->map[0] = 4u * 1024u; a->map[1] = 5u * 1024u; a->map[2] = 6u * 1024u; }
    bancos(a);
    a->reloj = 0; a->ini = 0; a->bus = 0; a->descarga = 0;
    a->primera = -1; a->cuadros = 0; a->ystart_n = 0; a->hay_previa = 0;
    a->cpu.ctx = a; a->cpu.lee = c_lee; a->cpu.esc = c_esc; a->cpu.decimal = 1;
    c6502_reinicia(&a->cpu);
    a->n = 0; a->acc = 0; a->acc_n = 0; a->pos_rs = 0;
}
static int contiene(const char *s, const char *f)
{
    if (!s) return 0;
    for (; *s; s++) { int i = 0; while (f[i] && s[i] == f[i]) i++; if (!f[i]) return 1; }
    return 0;
}
int a26_carga(struct a26 *a, const uint8_t *rom, uint32_t tam, int region, const char *ruta)
{
    int sc = 0, t = a26_detecta(rom, tam, &sc);
    if (t < 0 || tam > A26_ROM_MAX) return -1;
    int frec = a->frec_salida;
    cero(a, (uint32_t)offsetof(struct a26, pantalla));
    a->frec_salida = frec;
    a->rom = rom; a->rom_tam = tam; a->tipo = t; a->sc = sc;
    a->norma_fija = region >= 0;
    int norma = region == 3 ? A26_SECAM : region == 2 ? A26_PAL : region >= 0 ? A26_NTSC
              : contiene(ruta, "(PAL") || contiene(ruta, "(Europe") || contiene(ruta, "(E)") ? A26_PAL : A26_NTSC;
    a->ystart = norma == A26_NTSC ? 30 : 40;
    pon_norma(a, norma);
    a->pal_votos = norma == A26_NTSC ? -4 : 4;
    a->titulo[0] = 0;
    a26_reinicia(a);
    return 0;
}
const uint32_t *a26_imagen(struct a26 *a, int *w, int *h)
{
    *w = A26_ANCHO; *h = a->alto;
    return (a->hay_previa ? a->mezcla : a->pantalla) + (uint32_t)a->ystart * A26_ANCHO;   /* SOMA_735_ATARI_FOSFORO */
}
void a26_pon_salida(struct a26 *a, int frec) { a->frec_salida = frec; a->n = 0; a->pos_rs = 0; a->acc = 0; a->acc_n = 0; }
int a26_saca(struct a26 *a, int16_t *out, int max)
{
    int k = a->n / 2; if (k > max) k = max;
    for (int i = 0; i < k * 2; i++) out[i] = a->buf[i];
    int resto = a->n - k * 2;
    for (int i = 0; i < resto; i++) a->buf[i] = a->buf[k * 2 + i];
    a->n = resto;
    return k;
}

/* ================================================================ partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct a26, buf))
uint32_t a26_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t a26_estado_guarda(const struct a26 *a, uint8_t *b, uint32_t cap)
{
    uint32_t t = a26_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4); cp(b + 8, a, EST_HASTA);
    return t;
}
int a26_estado_carga(struct a26 *a, const uint8_t *b, uint32_t len)
{
    uint32_t m, t;
    if (len < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != a26_estado_tam() || len < t) return -1;
    int tipo; uint32_t tam;                                        /* que sea del mismo cartucho */
    cp(&tipo, b + 8 + offsetof(struct a26, tipo), sizeof tipo); cp(&tam, b + 8 + offsetof(struct a26, rom_tam), sizeof tam);
    if (tipo != a->tipo || tam != a->rom_tam) return -1;
    int frec = a->frec_salida; uint8_t joy[2] = { a->joy[0], a->joy[1] }, con = a->consola;
    cp(a, b + 8, EST_HASTA);
    a->cpu.ctx = a; a->cpu.lee = c_lee; a->cpu.esc = c_esc; a->cpu.decimal = 1;
    a->frec_salida = frec; a->n = 0; a->pos_rs = 0; a->acc = 0; a->acc_n = 0; a->hp_x = a->hp_y = 0;
    a->primera = -1; a->ystart_n = 0; a->cpu.irq = 0; a->cpu.nmi_pend = 0;
    a->joy[0] = joy[0]; a->joy[1] = joy[1]; a->consola = con;
    /* saneado: nada de lo leido puede llevar fuera de los arrays */
    struct a26_tia *ti = &a->tia;
    if (ti->linea < 0 || ti->linea >= 320) ti->linea = 0;
    if (ti->punto < 0 || ti->punto >= LINEA) ti->punto = 0;
    for (int i = 0; i < 5; i++) if (ti->pos[i] < 0 || ti->pos[i] >= A26_ANCHO) ti->pos[i] = 0;
    if (a->tim_sh != 0 && a->tim_sh != 3 && a->tim_sh != 6 && a->tim_sh != 10) a->tim_sh = 10;
    a->e7_sl &= 7; a->e7_ram &= 3;
    if (a->norma < 0 || a->norma > 2) a->norma = A26_NTSC;
    pon_norma(a, a->norma);
    if (a->ystart < 0 || a->ystart > A26_LINEAS - a->alto) a->ystart = 0;
    for (int i = 0; i < 2; i++) { struct a26_canal *c = &a->son[i]; c->p4 &= 0xF; c->p5 &= 0x1F; c->p9 &= 0x1FF; if (c->c31 < 0 || c->c31 > 30) c->c31 = 0; if (c->div3 < 0 || c->div3 > 2) c->div3 = 0; if (c->div < 0 || c->div > 31) c->div = 0; }
    if (a->tipo == A26_3F || a->tipo == A26_E0) { for (int i = 0; i < 4; i++) if (a->rom_tam < 1024u || a->map[i] > a->rom_tam - 1024u) a->map[i] = 0; }   /* SOMA_917 */
    if (a->banco < 0 || a->banco > 255) a->banco = 0;                    /* SOMA_917_PARTIDAS_SEGURAS */
    bancos(a);
    return 0;
}
