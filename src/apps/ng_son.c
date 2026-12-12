/* SOMA_692_NEOGEO, SOMA_693_NEOGEO_SONIDO: ver ng_son.h */
#include "ng_son.h"

#define CICLOS_MUESTRA 72                 /* ciclos del Z80 (4 MHz) por muestra del chip (8 MHz / 144) */
#define FREC_CHIP 55556
#define SSG_CICLOS 36                     /* ciclos del reloj del SSG (2 MHz) por muestra del chip */

static void cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; for (uint32_t i = 0; i < n; i++) b[i] = 0; }
static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }

/* ================================================================ tablas */
/* SSG: 16 volumenes, unos 3 dB cada uno */
static const int SSG_VOL[16] = { 0, 81, 115, 162, 229, 324, 458, 647, 915, 1294, 1830, 2588, 3660, 5176, 7320, 10352 };
/* ADPCM-A */
static const int AA_PASOS[49] = { 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157,
                                  173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060,
                                  1166, 1282, 1411, 1552 };
static const int AA_INC[8] = { -1, -1, -1, -1, 2, 5, 7, 9 };
/* ADPCM-B (delta-T) */
static const int AB_MUL[8] = { 57, 57, 57, 57, 77, 102, 128, 153 };
/* atenuacion en pasos de 0,75 dB (Q16): AT[k] = 65536 * 10^(-0,75 k / 20) */
static int AT[128], g_at_hecho;
static void tablas(void)
{
    if (g_at_hecho) return;
    int v = 65536;
    for (int k = 0; k < 128; k++) { AT[k] = v; v = (int)(((int64_t)v * 60097) >> 16); }   /* 0,917 = 10^(-0,0375) */
    g_at_hecho = 1;
}

/* ================================================================ registros */
void ng_son_reinicia(struct ng_son *s)
{
    int frec = s->frec_salida;
    cero(s, sizeof *s);
    tablas();
    son_reinicia(&s->fm, 0);
    son_ym_reinicia(&s->fm, 0);
    s->resto = CICLOS_MUESTRA;
    s->ssg_lfsr = 1;
    s->b_paso = 127;
    ng_son_pon_salida(s, frec);
}
static int periodo_a(const struct ng_son *s) { return (1024 - s->ta) * CICLOS_MUESTRA; }
static int periodo_b(const struct ng_son *s) { return (256 - s->tb) * 16 * CICLOS_MUESTRA; }
static void adpcma_tecla(struct ng_son *s, uint8_t v)
{
    for (int c = 0; c < 6; c++) {
        if (!(v >> c & 1)) continue;
        struct ng_adpcma *a = &s->a[c];
        if (v & 0x80) { a->on = 0; continue; }                       /* parar */
        a->pos = (uint32_t)(s->reg[1][0x10 + c] | s->reg[1][0x18 + c] << 8) << 8;
        a->fin = ((uint32_t)(s->reg[1][0x20 + c] | s->reg[1][0x28 + c] << 8) << 8) | 0xFF;
        a->on = 1; a->nib = 0; a->acc = 0; a->paso = 0;
        s->fin_flags &= ~(1 << c);
    }
}
static void escribe(struct ng_son *s, int parte, int r, uint8_t v)
{
    s->reg[parte][r] = v;
    if (parte == 0) {
        switch (r) {
        case 0x24: s->ta = (s->ta & 3) | (v << 2); break;
        case 0x25: s->ta = (s->ta & 0x3FC) | (v & 3); break;
        case 0x26: s->tb = v; break;
        case 0x27:
            if ((v & 1) && !(s->tctrl & 1)) s->ta_cont = periodo_a(s);    /* arranca: carga el valor */
            if ((v & 2) && !(s->tctrl & 2)) s->tb_cont = periodo_b(s);
            if (v & 0x10) s->estado &= ~1;                               /* borra los indicadores */
            if (v & 0x20) s->estado &= ~2;
            s->tctrl = v;
            break;
        case 0x0D: s->ssg_ecnt = 0; s->ssg_epaso = 0; s->ssg_ehold = 0; s->ssg_ealt = 0; break;   /* forma de la envolvente: empieza */
        case 0x10:                                                       /* ADPCM-B: control */
            if (v & 1) { s->b_on = 0; break; }
            if (v & 0x80) {
                s->b_pos = (uint32_t)(s->reg[0][0x12] | s->reg[0][0x13] << 8) << 8;
                s->b_fin = ((uint32_t)(s->reg[0][0x14] | s->reg[0][0x15] << 8) << 8) | 0xFF;
                s->b_on = 1; s->b_nib = 0; s->b_acc = 0; s->b_paso = 127; s->b_frac = 0; s->fin_flags &= ~0x80;
            } else s->b_on = 0;
            s->b_bucle = (v & 0x10) != 0;
            break;
        case 0x1C: s->fin_flags &= ~v; break;                            /* borra los indicadores de fin */
        default: break;
        }
        if (r >= 0x20) son_ym_reg(&s->fm, 0, r, v);                       /* el FM (y sus registros comunes) */
        return;
    }
    if (r == 0x00) adpcma_tecla(s, v);
    else if (r == 0x01) s->a_tl = v & 0x3F;
    else if (r >= 0x08 && r <= 0x0D) { struct ng_adpcma *a = &s->a[r - 8]; a->nivel = v & 31; a->izq = v >> 7; a->dcha = (v >> 6) & 1; }
    if (r >= 0x30) son_ym_reg(&s->fm, 1, r, v);
}
void ng_son_esc(struct ng_son *s, int puerto, uint8_t v)
{
    int parte = (puerto >> 1) & 1;
    if (!(puerto & 1)) { s->dir[parte] = v; return; }
    escribe(s, parte, s->dir[parte], v);
}
uint8_t ng_son_lee(struct ng_son *s, int puerto)
{
    switch (puerto & 3) {
    case 0: return (uint8_t)(s->estado & 3);                            /* estado: temporizadores (sin ocupado) */
    case 1: return s->dir[0] < 0x10 ? s->reg[0][s->dir[0]] : 0;          /* los registros del SSG se pueden leer */
    case 2: return (uint8_t)s->fin_flags;                                /* los ADPCM que han terminado */
    default: return 0;
    }
}

/* ================================================================ una muestra */
static int ssg_muestra(struct ng_son *s)
{
    const uint8_t *r = s->reg[0];
    /* ruido: el LFSR de 17 bits avanza cada 16 x periodo ciclos */
    int np = r[6] & 31; if (!np) np = 1;
    s->ssg_rcont += SSG_CICLOS;
    while (s->ssg_rcont >= np * 16) { s->ssg_rcont -= np * 16; s->ssg_lfsr = (s->ssg_lfsr >> 1) | (((s->ssg_lfsr ^ (s->ssg_lfsr >> 3)) & 1) << 16); }
    /* envolvente: 16 pasos, uno cada 16 x periodo ciclos */
    int ep = r[11] | r[12] << 8; if (!ep) ep = 1;
    s->ssg_ecnt += SSG_CICLOS;
    int forma = r[13] & 15, ataque = (forma & 4) != 0;
    while (s->ssg_ecnt >= ep * 16) {
        s->ssg_ecnt -= ep * 16;
        if (s->ssg_ehold || ++s->ssg_epaso < 16) continue;
        if (!(forma & 8)) { s->ssg_ehold = 1; s->ssg_efijo = 0; }                 /* 0-7: una rampa y a cero */
        else if (forma & 1) {                                                     /* HOLD: se queda al final (o al reves con ALT) */
            int fin = (ataque ^ s->ssg_ealt) ? 15 : 0;
            s->ssg_ehold = 1; s->ssg_efijo = (forma & 2) ? 15 - fin : fin;
        } else { s->ssg_epaso = 0; if (forma & 2) s->ssg_ealt ^= 1; }           /* repetir (en diente de sierra o triangulo) */
    }
    int nivel_e = s->ssg_ehold ? s->ssg_efijo : (ataque ^ s->ssg_ealt) ? s->ssg_epaso : 15 - s->ssg_epaso;
    int v = 0;
    for (int c = 0; c < 3; c++) {
        int tp = (r[c * 2] | (r[c * 2 + 1] & 15) << 8); if (!tp) tp = 1;
        s->ssg_cont[c] += SSG_CICLOS;
        while (s->ssg_cont[c] >= tp * 8) { s->ssg_cont[c] -= tp * 8; s->ssg_sal[c] ^= 1; }
        int tono = (r[7] >> c & 1) || s->ssg_sal[c], ruido = (r[7] >> (c + 3) & 1) || (s->ssg_lfsr & 1);
        if (tono && ruido) { int vol = r[8 + c] & 0x10 ? nivel_e : r[8 + c] & 15; v += SSG_VOL[vol]; }
    }
    return v;
}
static void adpcma_paso(struct ng_son *s, const struct ng_rom_v *v, int *l, int *r)
{
    for (int c = 0; c < 6; c++) {
        struct ng_adpcma *a = &s->a[c];
        if (!a->on) continue;
        if (a->pos > a->fin || !v || !v->a || a->pos >= v->a_tam) { a->on = 0; s->fin_flags |= 1 << c; continue; }
        uint8_t b = v->a[a->pos];
        int nb = a->nib ? b & 15 : b >> 4;
        if (a->nib) a->pos++;
        a->nib ^= 1;
        int d = (2 * (nb & 7) + 1) * AA_PASOS[a->paso] / 8;
        a->acc = (a->acc + ((nb & 8) ? -d : d)) & 0xFFF;
        if (a->acc & 0x800) a->acc |= ~0xFFF;                             /* 12 bits con signo */
        a->paso = lim(a->paso + AA_INC[nb & 7], 0, 48);
        int x = (int)(((int64_t)a->acc * 8 * AT[(31 - a->nivel) + (63 - s->a_tl)]) >> 16);
        if (a->izq) *l += x;
        if (a->dcha) *r += x;
    }
}
static int adpcmb_muestra(struct ng_son *s, const struct ng_rom_v *v)
{
    if (!s->b_on) return 0;
    const uint8_t *rom = v && v->b ? v->b : v ? v->a : 0; uint32_t tam = v && v->b ? v->b_tam : v ? v->a_tam : 0;
    uint32_t dn = (uint32_t)(s->reg[0][0x19] | s->reg[0][0x1A] << 8);
    s->b_frac += dn;
    while (s->b_frac >= 65536) {
        s->b_frac -= 65536;
        if (s->b_pos > s->b_fin || !rom || s->b_pos >= tam) {
            if (s->b_bucle) { s->b_pos = (uint32_t)(s->reg[0][0x12] | s->reg[0][0x13] << 8) << 8; s->b_nib = 0; s->b_acc = 0; s->b_paso = 127; continue; }
            s->b_on = 0; s->fin_flags |= 0x80; return 0;
        }
        uint8_t b = rom[s->b_pos];
        int nb = s->b_nib ? b & 15 : b >> 4;
        if (s->b_nib) s->b_pos++;
        s->b_nib ^= 1;
        int d = (2 * (nb & 7) + 1) * s->b_paso / 8;
        s->b_acc = lim(s->b_acc + ((nb & 8) ? -d : d), -32768, 32767);
        s->b_paso = lim(s->b_paso * AB_MUL[nb & 7] / 64, 127, 24576);
    }
    return (int)(((int64_t)s->b_acc * s->reg[0][0x1B]) >> 9);
}
static void muestra(struct ng_son *s, const struct ng_rom_v *v)
{
    int fl = 0, fr = 0;
    son_ym_muestra(&s->fm, &fl, &fr);
    if (!s->frec_salida) return;
    int l = fl * 3 / 4, r = fr * 3 / 4;
    int ps = ssg_muestra(s) / 2; l += ps; r += ps;
    if (++s->a_tic >= 3) s->a_tic = 0;                                  /* el ADPCM-A va a un tercio: 18,5 kHz */
    if (!s->a_tic) { s->a_l = s->a_r = 0; adpcma_paso(s, v, &s->a_l, &s->a_r); }
    l += s->a_l; r += s->a_r;
    int b = adpcmb_muestra(s, v);
    uint8_t pan = s->reg[0][0x11];
    if (pan & 0x80) l += b;
    if (pan & 0x40) r += b;
    int32_t yl = l - s->hp_xl + s->hp_yl * 1019 / 1024, yr = r - s->hp_xr + s->hp_yr * 1019 / 1024;   /* hacia cero: no se queda en -1..-200 */
    s->hp_xl = l; s->hp_yl = lim(yl, -65536, 65535); s->hp_xr = r; s->hp_yr = lim(yr, -65536, 65535);
    s->prev_l = s->cur_l; s->prev_r = s->cur_r;
    s->cur_l = (int16_t)lim(yl, -32768, 32767); s->cur_r = (int16_t)lim(yr, -32768, 32767);
    while (s->pos_rs < 0x10000) {                                        /* remuestreo lineal a la frecuencia de salida */
        if (s->n + 2 <= (int)(sizeof s->buf / sizeof s->buf[0])) {
            int f = (int)s->pos_rs;
            s->buf[s->n++] = (int16_t)(s->prev_l + (((s->cur_l - s->prev_l) * f) >> 16));
            s->buf[s->n++] = (int16_t)(s->prev_r + (((s->cur_r - s->prev_r) * f) >> 16));
        }
        s->pos_rs += s->paso_rs;
    }
    s->pos_rs -= 0x10000;
}
void ng_son_avanza(struct ng_son *s, int c, const struct ng_rom_v *v)
{
    if (c <= 0) return;
    s->resto -= c;
    while (s->resto <= 0) { s->resto += CICLOS_MUESTRA; s->muestras++; muestra(s, v); }
    if (s->tctrl & 1) {
        s->ta_cont -= c;
        while (s->ta_cont <= 0) { s->ta_cont += periodo_a(s); if (s->tctrl & 4) s->estado |= 1; }
    }
    if (s->tctrl & 2) {
        s->tb_cont -= c;
        while (s->tb_cont <= 0) { s->tb_cont += periodo_b(s); if (s->tctrl & 8) s->estado |= 2; }
    }
}
int ng_son_irq(const struct ng_son *s) { return (s->estado & 3) != 0; }
void ng_son_pon_salida(struct ng_son *s, int frec)
{
    s->frec_salida = frec;
    s->paso_rs = frec ? (uint32_t)(((uint64_t)FREC_CHIP << 16) / (uint64_t)frec) : 0;
    s->n = 0; s->pos_rs = 0;
}
int ng_son_saca(struct ng_son *s, int16_t *out, int max)
{
    int n = s->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) out[i] = s->buf[i];
    int resto = s->n - n * 2;
    for (int i = 0; i < resto; i++) s->buf[i] = s->buf[n * 2 + i];
    s->n = resto;
    return n;
}
void ng_son_sanea(struct ng_son *s)
{
    tablas();
    s->ta &= 0x3FF; s->tb &= 0xFF; s->estado &= 3;
    if (s->ta_cont < 0 || s->ta_cont > periodo_a(s)) s->ta_cont = periodo_a(s);
    if (s->tb_cont < 0 || s->tb_cont > periodo_b(s)) s->tb_cont = periodo_b(s);
    if (s->resto <= 0 || s->resto > CICLOS_MUESTRA) s->resto = CICLOS_MUESTRA;
    son_sanea(&s->fm); s->fm.frec_salida = 0;
    for (int c = 0; c < 3; c++) { s->ssg_cont[c] = lim(s->ssg_cont[c], 0, 4096 * 8); s->ssg_sal[c] &= 1; }
    s->ssg_rcont = lim(s->ssg_rcont, 0, 32 * 16); s->ssg_ecnt = lim(s->ssg_ecnt, 0, 65536 * 16); s->ssg_epaso &= 15; s->ssg_efijo &= 15; s->ssg_ehold &= 1; s->ssg_ealt &= 1;
    s->ssg_lfsr &= 0x1FFFF; if (!s->ssg_lfsr) s->ssg_lfsr = 1;
    for (int c = 0; c < 6; c++) { struct ng_adpcma *a = &s->a[c]; a->paso = lim(a->paso, 0, 48); a->nivel &= 31; a->nib &= 1; a->acc = lim(a->acc, -2048, 2047); a->izq &= 1; a->dcha &= 1; }
    s->a_tl &= 0x3F; s->a_tic = lim(s->a_tic, 0, 2); s->a_l = s->a_r = 0;
    s->b_paso = lim(s->b_paso, 127, 24576); s->b_acc = lim(s->b_acc, -32768, 32767); s->b_nib &= 1; s->b_frac &= 0xFFFF;
    s->n = 0; s->pos_rs &= 0xFFFF; s->prev_l = s->prev_r = s->cur_l = s->cur_r = 0; s->hp_xl = s->hp_yl = s->hp_xr = s->hp_yr = 0;
}
