/* SOMA_709_WONDERSWAN: la WonderSwan y la Color (ver ws.h) */
#include "ws.h"
#include <stddef.h>

#define RELOJ 3072000u
#define CICLOS_LINEA 256
#define LINEAS 159
#define EST_MAGIA 0x39305753u           /* "SW09" */
enum { I_LINEA = 0x10, I_TVBL = 0x20, I_VBL = 0x40, I_THBL = 0x80, I_TECLA = 0x02 };

static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }

/* ---------------------------------------------------------------- las interrupciones */
static void irq_mira(struct ws *w)
{
    uint8_t p = w->io[0xB4] & w->io[0xB2];
    w->cpu.irq = p != 0;
    if (p) { int b = 7; while (!(p >> b & 1)) b--; w->cpu.irq_vec = (uint8_t)((w->io[0xB0] & 0xF8) + b); }
}
static void irq_pon(struct ws *w, uint8_t bit) { if (w->io[0xB2] & bit) { w->io[0xB4] |= bit; irq_mira(w); } }
void ws_tecla(struct ws *w) { irq_pon(w, I_TECLA); }

/* ---------------------------------------------------------------- la memoria */
uint8_t ws_lee(struct ws *w, uint32_t a)
{
    a &= 0xFFFFF;
    if (a < 0x10000) return (w->color || a < 0x4000) ? w->ram[a] : 0x90;
    if (a < 0x20000) { if (!w->sram_tam) return 0xFF; return w->sram[((uint32_t)w->io[0xC1] << 16 | (a & 0xFFFF)) % (uint32_t)w->sram_tam]; }
    uint32_t banco = a < 0x30000 ? w->io[0xC2] : a < 0x40000 ? w->io[0xC3] : ((uint32_t)(w->io[0xC0] & 0x3F) << 4 | a >> 16);
    uint32_t d = (banco & (w->bancos - 1)) * 0x10000u + (a & 0xFFFF);
    if (d >= w->rom_tam) d %= w->rom_tam;
    return w->rom[d];
}
uint32_t ws_rom_dir(const struct ws *w, uint32_t a)                     /* SOMA_788: como ws_lee, sin leer */
{
    a &= 0xFFFFF;
    if (a < 0x20000) return 0xFFFFFFFFu;
    uint32_t banco = a < 0x30000 ? w->io[0xC2] : a < 0x40000 ? w->io[0xC3] : ((uint32_t)(w->io[0xC0] & 0x3F) << 4 | a >> 16);
    uint32_t d = (banco & (w->bancos - 1)) * 0x10000u + (a & 0xFFFF);
    return d < w->rom_tam ? d : d % w->rom_tam;
}
void ws_esc(struct ws *w, uint32_t a, uint8_t v)
{
    a &= 0xFFFFF;
    if (a < 0x10000) { if (w->color || a < 0x4000) w->ram[a] = v; return; }
    if (a < 0x20000 && w->sram_tam) { w->sram[((uint32_t)w->io[0xC1] << 16 | (a & 0xFFFF)) % (uint32_t)w->sram_tam] = v; w->sram_sucia = 1; }
}

/* ---------------------------------------------------------------- las EEPROM (la interna y la del cartucho) */
static void eeprom_orden(struct ws *w, int interna, uint8_t ctrl)
{
    uint8_t base = interna ? 0xBA : 0xC4;
    uint16_t *m = interna ? w->eeprom_int : w->eeprom;
    int palabras = interna ? (w->color ? 1024 : 64) : w->eeprom_palabras;
    if (!palabras) return;
    uint16_t orden = (uint16_t)(w->io[base + 2] | w->io[base + 3] << 8), dir = (uint16_t)(orden & (palabras - 1));
    if (ctrl & 0x10) { w->io[base] = (uint8_t)m[dir]; w->io[base + 1] = (uint8_t)(m[dir] >> 8); }
    else if (ctrl & 0x20) { m[dir] = (uint16_t)(w->io[base] | w->io[base + 1] << 8); if (!interna) w->sram_sucia = 1; }
    else if (ctrl & 0x40) { m[dir] = 0xFFFF; if (!interna) w->sram_sucia = 1; }
    w->io[base + 4] = 0x03;                                              /* hecho: listo para leer y escribir */
}

/* ---------------------------------------------------------------- los puertos */
uint8_t ws_ent(struct ws *w, uint8_t p)
{
    switch (p) {
    case 0x02: return (uint8_t)w->linea;
    case 0xA0: return w->color ? 0x87 : 0x85;
    case 0xA8: return (uint8_t)w->t_hbl;
    case 0xA9: return (uint8_t)(w->t_hbl >> 8);
    case 0xAA: return (uint8_t)w->t_vbl;
    case 0xAB: return (uint8_t)(w->t_vbl >> 8);
    case 0xB3: return 0x84;
    case 0xB5: {
        uint8_t s = w->io[0xB5] & 0x70, v = 0; uint16_t b = w->botones;
        if (s & 0x10) v |= (uint8_t)((b >> 4) & 15);                    /* la cruz Y */
        if (s & 0x20) v |= (uint8_t)(b & 15);                           /* la cruz X */
        if (s & 0x40) v |= (uint8_t)(((b & WS_START) ? 2 : 0) | ((b & WS_A) ? 4 : 0) | ((b & WS_B) ? 8 : 0));
        return (uint8_t)(s | v);
    }
    case 0x91: return (uint8_t)(w->io[0x91] | 0x80);                     /* con auriculares: estereo */
    default: return w->io[p];
    }
}
void ws_sal(struct ws *w, uint8_t p, uint8_t v)
{
    switch (p) {
    case 0x02: return;
    case 0x48:                                                           /* la DMA de la Color */
        if (w->color && (v & 0x80)) {
            uint32_t org = (uint32_t)(w->io[0x40] | w->io[0x41] << 8 | (w->io[0x42] & 0x0F) << 16);
            uint16_t dst = (uint16_t)(w->io[0x44] | w->io[0x45] << 8), n = (uint16_t)(w->io[0x46] | w->io[0x47] << 8);
            for (uint16_t i = 0; i < n; i++) ws_esc(w, (uint16_t)(dst + i), ws_lee(w, org + i));
            org += n; dst = (uint16_t)(dst + n);
            w->io[0x40] = (uint8_t)org; w->io[0x41] = (uint8_t)(org >> 8); w->io[0x42] = (uint8_t)((org >> 16) & 0x0F);
            w->io[0x44] = (uint8_t)dst; w->io[0x45] = (uint8_t)(dst >> 8); w->io[0x46] = w->io[0x47] = 0;
            v &= 0x7F;
        }
        break;
    case 0xA4: case 0xA5: w->io[p] = v; w->t_hbl = (uint16_t)(w->io[0xA4] | w->io[0xA5] << 8); return;
    case 0xA6: case 0xA7: w->io[p] = v; w->t_vbl = (uint16_t)(w->io[0xA6] | w->io[0xA7] << 8); return;
    case 0xB2: w->io[0xB2] = v; w->io[0xB4] &= v; irq_mira(w); return;
    case 0xB4: return;
    case 0xB6: w->io[0xB4] &= (uint8_t)~v; irq_mira(w); return;
    case 0xBE: w->io[p] = v; eeprom_orden(w, 1, v); return;
    case 0xC8: w->io[p] = v; eeprom_orden(w, 0, v); return;
    case 0x8E: if (v & 8) w->lfsr = 0; v &= 0xF7; break;
    default: break;
    }
    w->io[p] = v;
}
static uint8_t lee_cb(void *c, uint32_t a) { return ws_lee((struct ws *)c, a); }
static void esc_cb(void *c, uint32_t a, uint8_t v) { ws_esc((struct ws *)c, a, v); }
static uint8_t ent_cb(void *c, uint16_t p) { return ws_ent((struct ws *)c, (uint8_t)p); }
static void sal_cb(void *c, uint16_t p, uint8_t v) { ws_sal((struct ws *)c, (uint8_t)p, v); }

/* ---------------------------------------------------------------- la imagen */
static int modo_color(const struct ws *w) { return w->color && (w->io[0x60] & 0x80); }
static int cuatro_bits(const struct ws *w) { return modo_color(w) && (w->io[0x60] & 0x40); }
/* el color (0-3 o 0-15) de un pixel de una casilla */
static int pixel(const struct ws *w, int casilla, int banco, int fx, int fy)
{
    if (cuatro_bits(w)) {
        uint32_t base = 0x4000u + (uint32_t)(casilla + (banco ? 512 : 0)) * 32u + (uint32_t)fy * 4u;
        if (w->io[0x60] & 0x20) { uint8_t b = w->ram[(base + (uint32_t)(fx >> 1)) & 0xFFFF]; return (fx & 1) ? b & 15 : b >> 4; }
        int bit = 7 - fx, v = 0;
        for (int k = 0; k < 4; k++) v |= ((w->ram[(base + (uint32_t)k) & 0xFFFF] >> bit) & 1) << k;
        return v;
    }
    uint32_t base = 0x2000u + (uint32_t)(casilla + (banco && modo_color(w) ? 512 : 0)) * 16u + (uint32_t)fy * 2u;
    int bit = 7 - fx;
    return ((w->ram[base & 0xFFFF] >> bit) & 1) | (((w->ram[(base + 1) & 0xFFFF] >> bit) & 1) << 1);
}
static int transparente(const struct ws *w, int pal, int c) { return c == 0 && (cuatro_bits(w) || (pal & 4)); }
static uint32_t rgb(const struct ws *w, int pal, int c)
{
    if (modo_color(w)) {
        uint32_t d = 0xFE00u + (uint32_t)pal * 32u + (uint32_t)c * 2u;
        uint16_t v = (uint16_t)(w->ram[d] | w->ram[d + 1] << 8);
        uint32_t r = (v >> 8) & 15, g = (v >> 4) & 15, b = v & 15;
        return (r * 17) << 16 | (g * 17) << 8 | b * 17;
    }
    uint8_t e = w->io[0x20 + pal * 2 + (c >> 1)];
    int idx = (c & 1) ? (e >> 4) & 7 : e & 7;
    int tono = (w->io[0x1C + (idx >> 1)] >> ((idx & 1) * 4)) & 15;
    uint32_t g = (uint32_t)(15 - tono) * 17;
    return g << 16 | g << 8 | g;
}
static uint32_t fondo(const struct ws *w)
{
    if (modo_color(w)) return rgb(w, w->io[1] >> 4, w->io[1] & 15);
    int idx = w->io[1] & 7, tono = (w->io[0x1C + (idx >> 1)] >> ((idx & 1) * 4)) & 15;
    uint32_t g = (uint32_t)(15 - tono) * 17;
    return g << 16 | g << 8 | g;
}
static void plano(const struct ws *w, int n, int y, uint32_t *o, uint8_t *hay)
{
    uint8_t m = w->io[7];
    uint32_t mapa = (uint32_t)(n ? (m >> 4) : (m & 15)) & (w->color ? 15u : 7u); mapa <<= 11;
    int sx = w->io[n ? 0x12 : 0x10], sy = w->io[n ? 0x13 : 0x11];
    int ven = n && (w->io[0] & 0x20), fuera = (w->io[0] & 0x10) != 0;
    int x0 = w->io[8], y0 = w->io[9], x1 = w->io[10], y1 = w->io[11];
    int py = (y + sy) & 255;
    for (int x = 0; x < WS_ANCHO; x++) {
        if (ven) { int dentro = x >= x0 && x <= x1 && y >= y0 && y <= y1; if (dentro == fuera) continue; }
        int px = (x + sx) & 255;
        uint32_t e = mapa + (uint32_t)((py >> 3) * 32 + (px >> 3)) * 2u;
        uint16_t v = (uint16_t)(w->ram[e & 0xFFFF] | w->ram[(e + 1) & 0xFFFF] << 8);
        int fx = px & 7, fy = py & 7; if (v & 0x4000) fx = 7 - fx; if (v & 0x8000) fy = 7 - fy;
        int pal = (v >> 9) & 15, c = pixel(w, v & 0x1FF, (v >> 13) & 1, fx, fy);
        if (transparente(w, pal, c)) continue;
        o[x] = rgb(w, pal, c); hay[x] = 1;
    }
}
void ws_linea(struct ws *w, int y, uint32_t *o)
{
    uint8_t ctrl = w->io[0];
    uint32_t f = fondo(w);
    uint8_t hay[WS_ANCHO];
    for (int x = 0; x < WS_ANCHO; x++) { o[x] = f; hay[x] = 0; }
    if (!(w->io[0x14] & 1)) return;                                    /* la pantalla apagada: el fondo */
    if (ctrl & 1) plano(w, 0, y, o, hay);
    /* los sprites: primero se miran los de la linea (hasta 32) */
    int lista[32], n = 0;
    if (ctrl & 4) {
        uint32_t tabla = (uint32_t)(w->io[4] & (w->color ? 0x3F : 0x1F)) << 9;
        int primero = w->io[5] & 127, cuantos = w->io[6] > 128 ? 128 : w->io[6];
        for (int k = 0; k < cuantos && n < 32; k++) {
            uint32_t d = tabla + (uint32_t)((primero + k) & 127) * 4u;
            int sy = w->ram[(d + 2) & 0xFFFF];
            int dy = (y - sy) & 255;
            if (dy < 8) lista[n++] = (int)d;
        }
    }
    uint32_t alta[WS_ANCHO]; uint8_t hay_alta[WS_ANCHO];
    for (int x = 0; x < WS_ANCHO; x++) hay_alta[x] = 0;
    /* los de prioridad baja, debajo del plano 2; el de numero mas bajo encima */
    for (int pase = 0; pase < 2; pase++) {
        if (pase == 1 && (ctrl & 2)) plano(w, 1, y, o, hay);
        for (int k = n - 1; k >= 0; k--) {
            uint32_t d = (uint32_t)lista[k];
            uint16_t v = (uint16_t)(w->ram[d & 0xFFFF] | w->ram[(d + 1) & 0xFFFF] << 8);
            int prio = (v >> 13) & 1;
            if (prio != pase) continue;
            int sy = w->ram[(d + 2) & 0xFFFF], sx = w->ram[(d + 3) & 0xFFFF];
            int fy = (y - sy) & 7; if (v & 0x8000) fy = 7 - fy;
            int pal = 8 + ((v >> 9) & 7);
            int ven = (ctrl & 8) != 0, fuera_v = (v >> 12) & 1;
            for (int i = 0; i < 8; i++) {
                int x = (sx + i) & 255; if (x >= WS_ANCHO) continue;
                if (ven) { int dentro = x >= w->io[0x0C] && x <= w->io[0x0E] && y >= w->io[0x0D] && y <= w->io[0x0F]; if (dentro == fuera_v) continue; }
                int fx = (v & 0x4000) ? 7 - i : i;
                int c = pixel(w, v & 0x1FF, 0, fx, fy);
                if (transparente(w, pal, c)) continue;
                if (pase) { alta[x] = rgb(w, pal, c); hay_alta[x] = 1; }
                else o[x] = rgb(w, pal, c);
            }
        }
    }
    for (int x = 0; x < WS_ANCHO; x++) if (hay_alta[x]) o[x] = alta[x];
}

/* ---------------------------------------------------------------- el sonido */
static int muestra_onda(const struct ws *w, int i)
{
    uint32_t d = ((uint32_t)w->io[0x8F] << 6) + (uint32_t)i * 16u + (uint32_t)(w->ch[i].pos >> 1);
    uint8_t b = w->ram[d & 0xFFFF];
    return (w->ch[i].pos & 1) ? b >> 4 : b & 15;
}
static void sonido_avanza(struct ws *w, int c)
{
    uint8_t ctrl = w->io[0x90];
    for (int i = 0; i < 4; i++) {
        if (!(ctrl >> i & 1)) continue;
        uint16_t f = (uint16_t)((w->io[0x80 + i * 2] | w->io[0x81 + i * 2] << 8) & 0x7FF);
        uint32_t per = 2048u - f;
        w->ch[i].cnt += (uint32_t)c;
        while (w->ch[i].cnt >= per) {
            w->ch[i].cnt -= per;
            if (i == 3 && (ctrl & 0x80)) {
                static const uint8_t T[8] = { 14, 10, 13, 4, 8, 6, 9, 11 };
                uint16_t l = w->lfsr, x = (uint16_t)(((l >> 7) ^ (l >> T[w->io[0x8E] & 7])) & 1);
                if (w->io[0x8E] & 0x10) w->lfsr = (uint16_t)(((l << 1) | (x ^ 1)) & 0x7FFF);
            } else w->ch[i].pos = (uint8_t)((w->ch[i].pos + 1) & 31);
        }
    }
    if (ctrl & 0x40) {                                                   /* el barrido del canal 3 */
        w->barrido -= c;
        if (w->barrido <= 0) {
            w->barrido += 8192 * ((w->io[0x8D] & 31) + 1);
            uint16_t f = (uint16_t)(((w->io[0x84] | w->io[0x85] << 8) + (int8_t)w->io[0x8C]) & 0x7FF);
            w->io[0x84] = (uint8_t)f; w->io[0x85] = (uint8_t)(f >> 8);
        }
    }
    if (w->frec_salida <= 0) return;
    w->frac += (uint32_t)w->frec_salida * (uint32_t)c;
    while (w->frac >= RELOJ) {
        w->frac -= RELOJ;
        int l = 0, r = 0;
        for (int i = 0; i < 4; i++) {
            if (!(ctrl >> i & 1)) continue;
            uint8_t vol = w->io[0x88 + i];
            int s;
            if (i == 1 && (ctrl & 0x20)) { s = w->io[0x89]; l += (s - 128) * 2; r += (s - 128) * 2; continue; }   /* la voz: 8 bits */
            if (i == 3 && (ctrl & 0x80)) s = (w->lfsr & 1) ? 15 : 0;
            else s = muestra_onda(w, i);
            l += s * (vol >> 4); r += s * (vol & 15);
        }
        l *= 32; r *= 32;
        w->hp_l = l - w->pa_l + (w->hp_l * 1018 >> 10); w->pa_l = l;
        w->hp_r = r - w->pa_r + (w->hp_r * 1018 >> 10); w->pa_r = r;
        if (w->n + 2 > 4096) continue;
        int32_t ol = w->hp_l > 32767 ? 32767 : w->hp_l < -32768 ? -32768 : w->hp_l;
        int32_t or_ = w->hp_r > 32767 ? 32767 : w->hp_r < -32768 ? -32768 : w->hp_r;
        w->buf[w->n++] = (int16_t)ol; w->buf[w->n++] = (int16_t)or_;
    }
}

/* ---------------------------------------------------------------- el tiempo */
static void fin_linea(struct ws *w)
{
    int y = w->linea;
    if (y < WS_ALTO && w->dibuja) ws_linea(w, y, w->trasera + y * WS_ANCHO);
    /* el temporizador de linea */
    if ((w->io[0xA2] & 1) && w->t_hbl) {
        if (!--w->t_hbl) { irq_pon(w, I_THBL); if (w->io[0xA2] & 2) w->t_hbl = (uint16_t)(w->io[0xA4] | w->io[0xA5] << 8); }
    }
    w->linea = (w->linea + 1) % LINEAS;
    if (w->linea == WS_ALTO) {                                           /* el retrazado */
        irq_pon(w, I_VBL);
        if ((w->io[0xA2] & 4) && w->t_vbl) {
            if (!--w->t_vbl) { irq_pon(w, I_TVBL); if (w->io[0xA2] & 8) w->t_vbl = (uint16_t)(w->io[0xA6] | w->io[0xA7] << 8); }
        }
        if (w->dibuja) cp(w->pantalla, w->trasera, sizeof w->pantalla);
        w->cuadros++;
    }
    if (w->linea == w->io[0x03]) irq_pon(w, I_LINEA);
}
void ws_cuadro(struct ws *w)
{
    int32_t tope = (int32_t)(RELOJ / 60u);
    int32_t hechos = 0;
    w->dibuja = 1;
    while (hechos < tope) {
        if (w->deco_traza) w->deco_traza(w->deco_ctx, w->cpu.s[V_CS], w->cpu.ip);   /* SOMA_788 */
        int c = v30_paso(&w->cpu);
        hechos += c; w->ciclo += c;
        sonido_avanza(w, c);
        while (w->ciclo >= CICLOS_LINEA) { w->ciclo -= CICLOS_LINEA; fin_linea(w); }
    }
}
void ws_pon_salida(struct ws *w, int frec) { w->frec_salida = frec; w->frac = 0; w->n = 0; }
int ws_saca(struct ws *w, int16_t *o, int max)
{
    int n = w->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = w->buf[i];
    int resto = w->n - n * 2;
    for (int i = 0; i < resto; i++) w->buf[i] = w->buf[n * 2 + i];
    w->n = resto;
    return n;
}
const uint32_t *ws_imagen(struct ws *w, int *an, int *al)
{
    if (!w->vertical) { *an = WS_ANCHO; *al = WS_ALTO; return w->pantalla; }
    /* en vertical: la consola se gira a la izquierda; la imagen, igual */
    for (int y = 0; y < WS_ALTO; y++) for (int x = 0; x < WS_ANCHO; x++) w->girada[(WS_ANCHO - 1 - x) * WS_ALTO + y] = w->pantalla[y * WS_ANCHO + x];
    *an = WS_ALTO; *al = WS_ANCHO; return w->girada;
}

/* ---------------------------------------------------------------- el cartucho */
int ws_cabecera(const uint8_t *r, uint32_t tam)
{
    if (tam < 0x10000 || (tam & 0xFFFF)) return 0;
    const uint8_t *h = r + tam - 16;
    return h[0] == 0xEA;                                                 /* el salto lejano del arranque en FFFF0 */
}
void ws_reinicia(struct ws *w)
{
    uint16_t bot = w->botones;
    uint32_t hasta = (uint32_t)offsetof(struct ws, sram);
    cero(w, hasta);
    uint32_t desde = (uint32_t)offsetof(struct ws, linea);
    cero((uint8_t *)w + desde, (uint32_t)offsetof(struct ws, rom) - desde);
    w->botones = bot;
    w->cpu.ctx = w; w->cpu.lee = lee_cb; w->cpu.esc = esc_cb; w->cpu.ent = ent_cb; w->cpu.sal = sal_cb;
    v30_reinicia(&w->cpu);
    w->cpu.r[V_SP] = 0x2000;
    w->io[0xC0] = w->io[0xC2] = w->io[0xC3] = 0xFF;
    w->io[0x14] = 1; w->io[0x91] = 0x80;
    w->lfsr = 0;
    /* la EEPROM interna: sin nombre de dueno (como recien comprada) */
    ws_pon_salida(w, w->frec_salida);
}
int ws_carga(struct ws *w, const uint8_t *rom, uint32_t tam, int modo, const char *ruta)
{
    if (!ws_cabecera(rom, tam) || tam > WS_ROM_MAX) return -1;
    int fs = w->frec_salida;
    w->rom = rom; w->rom_tam = tam;
    w->deco_traza = 0; w->deco_ctx = 0;                                  /* SOMA_788: sin el Deconstructor */
    uint32_t b = 1; while (b * 0x10000u < tam) b <<= 1;
    w->bancos = b;
    const uint8_t *h = rom + tam - 16;
    w->color = modo >= 0 ? modo == 1 : (h[7] & 1);
    w->vertical = h[12] & 1;
    static const int SRAM[6] = { 0, 8192, 32768, 131072, 262144, 262144 };
    uint8_t g = h[11];
    w->sram_tam = g >= 1 && g <= 5 ? SRAM[g] : 0;
    w->eeprom_palabras = g == 0x10 ? 64 : g == 0x20 ? 1024 : g == 0x50 ? 512 : 0;
    w->frec_salida = fs;
    for (uint32_t i = 0; i < WS_SRAM_MAX; i++) w->sram[i] = 0xFF;
    for (int i = 0; i < 1024; i++) w->eeprom[i] = 0xFFFF;
    const char *n = ruta ? ruta : ""; for (const char *s = n; *s; s++) if (*s == '/') n = s + 1;
    int k = 0; while (n[k] && n[k] != '.' && k < 38) { w->titulo[k] = n[k]; k++; }
    w->titulo[k] = 0;
    w->sram_sucia = 0;
    ws_reinicia(w);
    return 0;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct ws, rom))
uint32_t ws_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t ws_estado_guarda(const struct ws *w, uint8_t *b, uint32_t cap)
{
    uint32_t t = ws_estado_tam();
    if (cap < t) return 0;
    uint32_t m = EST_MAGIA; cp(b, &m, 4); cp(b + 4, &t, 4);
    cp(b + 8, w, EST_HASTA);
    return t;
}
int ws_estado_carga(struct ws *w, const uint8_t *b, uint32_t n)
{
    uint32_t m, t;
    if (n < 8) return -1;
    cp(&m, b, 4); cp(&t, b + 4, 4);
    if (m != EST_MAGIA || t != ws_estado_tam() || n < t) return -1;
    uint16_t bot = w->botones;
    cp(w, b + 8, EST_HASTA);
    w->botones = bot;
    w->cpu.ctx = w; w->cpu.lee = lee_cb; w->cpu.esc = esc_cb; w->cpu.ent = ent_cb; w->cpu.sal = sal_cb;
    if (w->linea < 0 || w->linea >= LINEAS) w->linea = 0;
    if (w->ciclo < 0 || w->ciclo >= CICLOS_LINEA) w->ciclo = 0;
    for (int i = 0; i < 4; i++) w->ch[i].pos &= 31;
    w->lfsr &= 0x7FFF; if (w->barrido < 0 || w->barrido > 8192 * 32) w->barrido = 0;
    irq_mira(w);
    w->frac = 0; w->n = 0; w->sram_sucia = 1;
    return 0;
}
