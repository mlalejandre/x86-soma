/* SOMA_744_COMMODORE64: el VIC-II (6569, PAL), linea a linea (ver c64.h).
 * Coordenadas: la x del VIC tiene la pantalla de 40 columnas en 24..343 (la de los sprites, igual); en la imagen de SOMA eso va
 * en 32..351 (x + 8). Las lineas 16..287 del raster son las filas 0..271 de la imagen. */
#include "c64.h"

/* la paleta de Pepto (la de VICE por omision) */
static const uint32_t PALETA[16] = {
    0x000000, 0xFFFFFF, 0x68372B, 0x70A4B2, 0x6F3D86, 0x588D43, 0x352879, 0xB8C76F,
    0x6F4F25, 0x433900, 0x9A6759, 0x444444, 0x6C6C6C, 0x9AD284, 0x6C5EB5, 0x959595 };
uint32_t c64_color(int c) { return PALETA[c & 15]; }

uint8_t c64_vic_lee_mem(const struct c64 *m, uint16_t a)
{
    a &= 0x3FFF;
    uint8_t pa = (uint8_t)(m->cia[1].pra | (uint8_t)~m->cia[1].ddra);
    int banco = (~pa) & 3;
    if ((banco == 0 || banco == 2) && (a & 0xF000) == 0x1000 && m->chargen) return m->chargen[a & 0x0FFF];
    return m->ram[(uint32_t)banco * 0x4000u + a];
}

static int linea_mala(const struct c64 *m)
{
    return m->raster >= 0x30 && m->raster <= 0xF7 && (m->raster & 7) == (m->vic[0x11] & 7) && m->linea_mala_ok;
}
int c64_vic_robo(const struct c64 *m)
{
    int r = linea_mala(m) ? 43 : 0;
    for (int n = 0; n < 8; n++) if (m->spr_act[n]) r += 2;
    return r > 60 ? 60 : r;
}
static void irq_vic(struct c64 *m, uint8_t bit)
{
    m->vic[0x19] |= bit;
    m->irq_vic = (m->vic[0x19] & m->vic[0x1A] & 0x0F) != 0;
}

uint8_t c64_vic_lee(struct c64 *m, uint8_t r)
{
    r &= 0x3F;
    switch (r) {
    case 0x11: return (uint8_t)((m->vic[0x11] & 0x7F) | ((m->raster & 0x100) >> 1));
    case 0x12: return (uint8_t)m->raster;
    case 0x16: return m->vic[0x16] | 0xC0;
    case 0x18: return m->vic[0x18] | 0x01;
    case 0x19: return (uint8_t)(m->vic[0x19] | 0x70 | (m->irq_vic ? 0x80 : 0));
    case 0x1A: return m->vic[0x1A] | 0xF0;
    case 0x1E: { uint8_t v = m->vic[0x1E]; m->vic[0x1E] = 0; return v; }   /* se borran al leerlos */
    case 0x1F: { uint8_t v = m->vic[0x1F]; m->vic[0x1F] = 0; return v; }
    default:
        if (r >= 0x20 && r <= 0x2E) return m->vic[r] | 0xF0;
        if (r >= 0x2F) return 0xFF;
        return m->vic[r];
    }
}
void c64_vic_esc(struct c64 *m, uint8_t r, uint8_t v)
{
    r &= 0x3F;
    if (r == 0x19) { m->vic[0x19] &= (uint8_t)~(v & 0x0F); m->irq_vic = (m->vic[0x19] & m->vic[0x1A] & 0x0F) != 0; return; }   /* acusar recibo */
    if (r == 0x1A) { m->vic[0x1A] = v & 0x0F; m->irq_vic = (m->vic[0x19] & m->vic[0x1A] & 0x0F) != 0; return; }
    if (r == 0x1E || r == 0x1F || r >= 0x2F) return;
    int antes = m->vic[0x12] | ((m->vic[0x11] & 0x80) << 1);
    m->vic[r] = v;
    if (r == 0x11 && m->raster == 0x30 && (v & 0x10)) m->linea_mala_ok = 1;
    if (r == 0x11 || r == 0x12) {                                         /* la linea de la IRQ: si es la de ahora, salta ya */
        int ahora = m->vic[0x12] | ((m->vic[0x11] & 0x80) << 1);
        if (ahora != antes && ahora == m->raster) irq_vic(m, 1);
    }
}

/* ---------------------------------------------------------------- una linea */
static uint8_t g_col[C64_ANCHO + 64];   /* el color de cada punto (indices de la paleta) */
static uint8_t g_frente[C64_ANCHO + 64]; /* 1 = primer plano (para la prioridad y los choques de sprites) */
static uint8_t g_spr[C64_ANCHO + 64];    /* que sprites tienen punto aqui */
static uint8_t g_scol[C64_ANCHO + 64];   /* el color del sprite que gana (bit 7: va detras del primer plano) */

static void pon(int x, uint8_t c, uint8_t f) { if (x >= 0 && x < C64_ANCHO) { g_col[x] = c; g_frente[x] = f; } }

static void graficos(struct c64 *m)
{
    uint8_t d011 = m->vic[0x11], d016 = m->vic[0x16], d018 = m->vic[0x18];
    int ecm = (d011 >> 6) & 1, bmm = (d011 >> 5) & 1, mcm = (d016 >> 4) & 1, xs = d016 & 7;
    uint16_t letras = (uint16_t)(((d018 >> 1) & 7) << 11), mapa = (uint16_t)(((d018 >> 3) & 1) << 13);
    uint8_t b0 = m->vic[0x21] & 15, b1 = m->vic[0x22] & 15, b2 = m->vic[0x23] & 15, b3 = m->vic[0x24] & 15;
    int x0 = 24 + 8;                                                     /* la columna 0 en la imagen */
    for (int x = x0; x < x0 + xs; x++) pon(x, b0, 0);                    /* lo que deja el scroll fino a la izquierda */
    if (!m->muestra) {                                                   /* reposo: el byte de $3FFF (o $39FF), en negro */
        uint8_t g = c64_vic_lee_mem(m, ecm ? 0x39FF : 0x3FFF);
        for (int i = 0; i < 40; i++) for (int k = 0; k < 8; k++) { int px = x0 + xs + i * 8 + k; int on = (g >> (7 - k)) & 1; pon(px, on ? 0 : b0, (uint8_t)on); }
        return;
    }
    int modo = ecm << 2 | bmm << 1 | mcm;
    for (int i = 0; i < 40; i++) {
        uint8_t c = m->mat[i], col = m->col[i] & 15, g;
        uint16_t vc = (uint16_t)((m->vc + i) & 0x3FF);
        int px = x0 + xs + i * 8;
        switch (modo) {
        case 0:                                                          /* texto */
            g = c64_vic_lee_mem(m, (uint16_t)(letras + c * 8 + m->rc));
            for (int k = 0; k < 8; k++) { int on = (g >> (7 - k)) & 1; pon(px + k, on ? col : b0, (uint8_t)on); }
            break;
        case 1:                                                          /* texto multicolor */
            g = c64_vic_lee_mem(m, (uint16_t)(letras + c * 8 + m->rc));
            if (col & 8) {
                for (int k = 0; k < 4; k++) {
                    int p = (g >> (6 - 2 * k)) & 3; uint8_t cc = p == 0 ? b0 : p == 1 ? b1 : p == 2 ? b2 : (uint8_t)(col & 7);
                    pon(px + 2 * k, cc, (uint8_t)(p >= 2)); pon(px + 2 * k + 1, cc, (uint8_t)(p >= 2));
                }
            } else for (int k = 0; k < 8; k++) { int on = (g >> (7 - k)) & 1; pon(px + k, on ? (uint8_t)(col & 7) : b0, (uint8_t)on); }
            break;
        case 2:                                                          /* mapa de bits */
            g = c64_vic_lee_mem(m, (uint16_t)(mapa + vc * 8 + m->rc));
            for (int k = 0; k < 8; k++) { int on = (g >> (7 - k)) & 1; pon(px + k, on ? (uint8_t)(c >> 4) : (uint8_t)(c & 15), (uint8_t)on); }
            break;
        case 3:                                                          /* mapa de bits multicolor */
            g = c64_vic_lee_mem(m, (uint16_t)(mapa + vc * 8 + m->rc));
            for (int k = 0; k < 4; k++) {
                int p = (g >> (6 - 2 * k)) & 3; uint8_t cc = p == 0 ? b0 : p == 1 ? (uint8_t)(c >> 4) : p == 2 ? (uint8_t)(c & 15) : col;
                pon(px + 2 * k, cc, (uint8_t)(p >= 2)); pon(px + 2 * k + 1, cc, (uint8_t)(p >= 2));
            }
            break;
        case 4: {                                                        /* color de fondo extendido */
            g = c64_vic_lee_mem(m, (uint16_t)(letras + (c & 63) * 8 + m->rc));
            uint8_t fondo = (c >> 6) == 0 ? b0 : (c >> 6) == 1 ? b1 : (c >> 6) == 2 ? b2 : b3;
            for (int k = 0; k < 8; k++) { int on = (g >> (7 - k)) & 1; pon(px + k, on ? col : fondo, (uint8_t)on); }
            break; }
        default:                                                         /* los modos no validos: negro (pero hay primer plano) */
            if (bmm) g = c64_vic_lee_mem(m, (uint16_t)((mapa + vc * 8 + m->rc) & 0x39FF));
            else g = c64_vic_lee_mem(m, (uint16_t)(letras + (c & 63) * 8 + m->rc));
            for (int k = 0; k < 8; k++) pon(px + k, 0, (uint8_t)((g >> (7 - k)) & 1));
            break;
        }
    }
}

static void sprites(struct c64 *m)
{
    uint16_t pantalla = (uint16_t)((m->vic[0x18] >> 4) << 10);
    uint8_t ss = 0, sb = 0;
    for (int x = 0; x < C64_ANCHO; x++) g_spr[x] = 0;
    for (int n = 7; n >= 0; n--) {
        if (!m->spr_act[n]) continue;
        uint16_t ptr = (uint16_t)(c64_vic_lee_mem(m, (uint16_t)(pantalla + 0x3F8 + n)) * 64 + m->spr_fila[n] * 3);
        uint32_t d = (uint32_t)c64_vic_lee_mem(m, ptr) << 16 | (uint32_t)c64_vic_lee_mem(m, (uint16_t)(ptr + 1)) << 8 | c64_vic_lee_mem(m, (uint16_t)(ptr + 2));
        if (!d) continue;
        int x = m->vic[n * 2] | ((m->vic[0x10] >> n) & 1) << 8;
        if (x >= 0x1F8) x -= 0x1F8;                                      /* a la izquierda del todo (PAL: 504 posiciones) */
        int px0 = x + 8, ancho = (m->vic[0x1D] >> n) & 1 ? 2 : 1, mc = (m->vic[0x1C] >> n) & 1, detras = (m->vic[0x1B] >> n) & 1;
        uint8_t propio = m->vic[0x27 + n] & 15, mc0 = m->vic[0x25] & 15, mc1 = m->vic[0x26] & 15;
        for (int k = 0; k < 24; k++) {
            int p; uint8_t cc;
            if (mc) { p = (int)(d >> (22 - (k & ~1))) & 3; cc = p == 1 ? mc0 : p == 2 ? propio : mc1; }
            else { p = (int)(d >> (23 - k)) & 1; cc = propio; }
            if (!p) continue;
            for (int e = 0; e < ancho; e++) {
                int px = px0 + k * ancho + e;
                if (px < 0 || px >= C64_ANCHO) continue;
                if (g_spr[px]) ss |= (uint8_t)(g_spr[px] | (1 << n));
                g_spr[px] |= (uint8_t)(1 << n);
                if (g_frente[px]) sb |= (uint8_t)(1 << n);
                g_scol[px] = (uint8_t)(cc | (detras ? 0x80 : 0));       /* se pintan de 7 a 0: gana el de numero menor */
            }
        }
    }
    for (int x = 0; x < C64_ANCHO; x++)                                  /* y luego, el que gano, delante o detras del fondo */
        if (g_spr[x] && !((g_scol[x] & 0x80) && g_frente[x])) g_col[x] = g_scol[x] & 15;
    if (ss) { if (!m->vic[0x1E]) irq_vic(m, 4); m->vic[0x1E] |= ss; }
    if (sb) { if (!m->vic[0x1F]) irq_vic(m, 2); m->vic[0x1F] |= sb; }
}

void c64_vic_linea(struct c64 *m)
{
    int y = m->raster;
    /* al empezar la linea: la IRQ de raster, el borde de arriba y abajo, la linea mala y los sprites que empiezan */
    if (y == 0) { m->vcbase = 0; m->linea_mala_ok = 0; }
    if (y == 0x30 && (m->vic[0x11] & 0x10)) m->linea_mala_ok = 1;
    int cmp = m->vic[0x12] | ((m->vic[0x11] & 0x80) << 1);
    if (y == cmp) irq_vic(m, 1);
    int rsel = (m->vic[0x11] >> 3) & 1, arriba = rsel ? 51 : 55, abajo = rsel ? 251 : 247;
    if (y == abajo) m->borde_v = 1;
    if (y == arriba && (m->vic[0x11] & 0x10)) m->borde_v = 0;
    m->vc = m->vcbase;
    if (linea_mala(m)) {
        uint16_t pantalla = (uint16_t)((m->vic[0x18] >> 4) << 10);
        for (int i = 0; i < 40; i++) { uint16_t v = (uint16_t)((m->vc + i) & 0x3FF); m->mat[i] = c64_vic_lee_mem(m, (uint16_t)(pantalla + v)); m->col[i] = m->color[v] & 15; }
        m->rc = 0; m->muestra = 1;
    }
    for (int n = 0; n < 8; n++)
        if (!m->spr_act[n] && ((m->vic[0x15] >> n) & 1) && m->vic[n * 2 + 1] == (uint8_t)y) { m->spr_act[n] = 1; m->spr_fila[n] = 0; m->spr_exp[n] = 0; }
    /* la imagen de la linea */
    uint8_t borde = m->vic[0x20] & 15;
    for (int x = 0; x < C64_ANCHO; x++) { g_col[x] = m->vic[0x21] & 15; g_frente[x] = 0; }
    int den = (m->vic[0x11] >> 4) & 1;
    if (!m->borde_v && den) graficos(m);
    sprites(m);
    int csel = (m->vic[0x16] >> 3) & 1, izq = (csel ? 24 : 31) + 8, dcha = (csel ? 344 : 335) + 8;
    for (int x = 0; x < C64_ANCHO; x++) if (m->borde_v || x < izq || x >= dcha) g_col[x] = borde;
    int fila = y - 16;
    if (m->destino && fila >= 0 && fila < C64_ALTO) {
        uint32_t *o = m->destino + fila * C64_ANCHO;
        for (int x = 0; x < C64_ANCHO; x++) o[x] = PALETA[g_col[x]];
    }
}

void c64_vic_fin_linea(struct c64 *m)
{
    if (m->muestra) {
        m->vc = (uint16_t)((m->vc + 40) & 0x3FF);
        if (m->rc == 7) { m->vcbase = m->vc; m->muestra = 0; }          /* (si la siguiente es mala vuelve a mostrar) */
        m->rc = (uint8_t)((m->rc + 1) & 7);
    }
    for (int n = 0; n < 8; n++) {
        if (!m->spr_act[n]) continue;
        if ((m->vic[0x17] >> n) & 1) { m->spr_exp[n] ^= 1; if (m->spr_exp[n]) continue; }
        if (++m->spr_fila[n] >= 21) m->spr_act[n] = 0;
    }
}
