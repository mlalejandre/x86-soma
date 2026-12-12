/* SOMA_705_MSX: ver ay8910.h */
#include "ay8910.h"

/* el volumen del AY: pasos de unos 3 dB (los niveles medidos que usa MAME, escalados) */
static const int16_t VOL[16] = { 0, 40, 59, 84, 122, 178, 244, 395, 487, 763, 1016, 1297, 1644, 1981, 2445, 2883 };

void ay_reinicia(struct ay8910 *a, uint32_t reloj)
{
    int fs = a->frec_salida;
    uint8_t *z = (uint8_t *)a; for (uint32_t i = 0; i < sizeof *a; i++) z[i] = 0;
    a->reloj = reloj; a->frec_salida = fs; a->lfsr = 1; a->reg[7] = 0xFF;
}
void ay_dir(struct ay8910 *a, uint8_t r) { a->dir = r & 15; }
static const uint8_t MASCARA[16] = { 0xFF, 0x0F, 0xFF, 0x0F, 0xFF, 0x0F, 0x1F, 0xFF, 0x1F, 0x1F, 0x1F, 0xFF, 0xFF, 0x0F, 0xFF, 0xFF };
void ay_escribe(struct ay8910 *a, uint8_t v)
{
    int r = a->dir;
    a->reg[r] = v & MASCARA[r];
    if (r == 13) {                                                      /* una forma nueva empieza de cero */
        a->paso_env = 0; a->cnt_env = 0; a->para = 0;
        a->sube = (v & 4) != 0;
        a->envol = a->sube ? 0 : 15;
    }
}
uint8_t ay_lee_reg(const struct ay8910 *a) { return a->reg[a->dir]; }

static void paso_env(struct ay8910 *a)
{
    if (a->para) return;
    uint8_t f = a->reg[13];
    if (++a->paso_env < 16) { a->envol = a->sube ? a->paso_env : 15 - a->paso_env; return; }
    /* fin de un ciclo de 16 */
    if (!(f & 8)) { a->envol = 0; a->para = 1; return; }               /* sin continuar: se queda en 0 */
    if (f & 1) {                                                        /* mantener: en el ultimo nivel (o el contrario si alterna) */
        a->envol = (f & 2) ? (a->sube ? 0 : 15) : (a->sube ? 15 : 0);
        a->para = 1; return;
    }
    if (f & 2) a->sube = !a->sube;                                      /* alternar */
    a->paso_env = 0; a->envol = a->sube ? 0 : 15;
}
/* un paso cada 8 ciclos del chip (el tono cambia cada 8, es decir, el periodo completo son 16 x periodo) */
static void paso(struct ay8910 *a)
{
    for (int c = 0; c < 3; c++) {
        int p = a->reg[c * 2] | (a->reg[c * 2 + 1] & 15) << 8; if (!p) p = 1;
        if (++a->cnt[c] >= p) { a->cnt[c] = 0; a->sal[c] ^= 1; }
    }
    { int p = a->reg[6] & 31; if (!p) p = 1;
      if (++a->cnt_ruido >= p * 2) { a->cnt_ruido = 0; a->lfsr = (a->lfsr >> 1) | (((a->lfsr ^ (a->lfsr >> 3)) & 1) << 16); a->ruido_sal = a->lfsr & 1; } }
    { int p = a->reg[11] | a->reg[12] << 8; if (!p) p = 1;
      if (++a->cnt_env >= p * 2) { a->cnt_env = 0; paso_env(a); } }
    if (!a->frec_salida) return;
    int32_t s = 0; uint8_t m = a->reg[7];
    for (int c = 0; c < 3; c++) {
        int on = (a->sal[c] | ((m >> c) & 1)) & (a->ruido_sal | ((m >> (c + 3)) & 1));
        int v = (a->reg[8 + c] & 16) ? a->envol : (a->reg[8 + c] & 15);
        if (on) s += VOL[v];
    }
    a->acc += s; a->acc_n++;
    a->pos += (uint32_t)a->frec_salida * 8u;
    if (a->pos >= a->reloj) {
        a->pos -= a->reloj;
        if (a->acc_n) {
            int32_t m2 = a->acc / a->acc_n + a->extra;
            a->cc += (m2 - a->cc) / 256;                                /* la continua, lenta */
            int32_t o = (m2 - a->cc) * 2;
            if (o > 32767) o = 32767;
            if (o < -32768) o = -32768;
            if (a->n + 2 <= (int)(sizeof a->buf / sizeof a->buf[0])) { a->buf[a->n++] = (int16_t)o; a->buf[a->n++] = (int16_t)o; }
        }
        a->acc = a->acc_n = 0;
    }
}
void ay_avanza(struct ay8910 *a, int ciclos)
{
    a->resto += ciclos;
    while (a->resto >= 8) { a->resto -= 8; paso(a); }
}
void ay_salida(struct ay8910 *a, int frec) { a->frec_salida = frec; a->n = 0; a->pos = 0; a->acc = a->acc_n = 0; }
int ay_saca(struct ay8910 *a, int16_t *o, int max)
{
    int n = a->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = a->buf[i];
    int resto = a->n - n * 2;
    for (int i = 0; i < resto; i++) a->buf[i] = a->buf[n * 2 + i];
    a->n = resto;
    return n;
}
void ay_sanea(struct ay8910 *a)
{
    a->dir &= 15;
    for (int r = 0; r < 16; r++) a->reg[r] &= MASCARA[r];
    for (int c = 0; c < 3; c++) { if (a->cnt[c] < 0 || a->cnt[c] > 4096) a->cnt[c] = 0; a->sal[c] &= 1; }
    if (a->cnt_ruido < 0 || a->cnt_ruido > 64) a->cnt_ruido = 0;
    if (a->cnt_env < 0 || a->cnt_env > 131072) a->cnt_env = 0;
    if (a->paso_env < 0 || a->paso_env > 15) a->paso_env = 0;
    if (a->envol < 0 || a->envol > 15) a->envol = 0;
    a->lfsr &= 0x1FFFF; if (!a->lfsr) a->lfsr = 1;
    if (a->resto < 0 || a->resto > 8) a->resto = 0;
    if (!a->reloj) a->reloj = 1789772;
    if (a->n < 0 || a->n > (int)(sizeof a->buf / sizeof a->buf[0])) a->n = 0;
}
