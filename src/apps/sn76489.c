/* SOMA_703_SG1000: ver sn76489.h */
#include "sn76489.h"

static const int16_t VOL[16] = { 6000, 4766, 3786, 3007, 2389, 1897, 1507, 1197, 951, 755, 600, 476, 378, 300, 239, 0 };

void sn_reinicia(struct sn76489 *p, uint32_t frec_reloj)
{
    int fs = p->frec_salida;
    uint8_t *z = (uint8_t *)p; for (uint32_t i = 0; i < sizeof *p; i++) z[i] = 0;
    for (int i = 0; i < 4; i++) p->vol[i] = 15;
    p->lfsr = 0x4000; p->frec_reloj = frec_reloj; p->frec_salida = fs;
}
void sn_escribe(struct sn76489 *p, uint8_t v)
{
    if (v & 0x80) {
        int c = (v >> 5) & 3; p->ult = c << 1 | ((v >> 4) & 1);
        if (v & 0x10) p->vol[c] = v & 15;
        else if (c == 3) { p->ruido = v & 7; p->lfsr = 0x4000; }
        else p->per[c] = (p->per[c] & 0x3F0) | (v & 15);
    } else {
        int c = p->ult >> 1;
        if (p->ult & 1) p->vol[c] = v & 15;
        else if (c == 3) { p->ruido = v & 7; p->lfsr = 0x4000; }
        else p->per[c] = (p->per[c] & 15) | ((v & 0x3F) << 4);
    }
}
static void paso(struct sn76489 *p)
{
    for (int i = 0; i < 3; i++)
        if (--p->cnt[i] <= 0) { int t = p->per[i]; p->cnt[i] = t ? t : 0x400; p->sal[i] = t <= 1 ? 1 : !p->sal[i]; }
    if (--p->cnt[3] <= 0) {
        int t = p->ruido & 3;
        p->cnt[3] = t == 3 ? (p->per[2] ? p->per[2] : 0x400) : (0x10 << t);
        p->sal[3] = !p->sal[3];
        if (p->sal[3]) {
            int fb = (p->ruido & 4) ? ((p->lfsr & 1) ^ ((p->lfsr >> 1) & 1)) : (p->lfsr & 1);   /* el de TI: 15 bits, tomas 0 y 1 */
            p->lfsr = (uint16_t)((p->lfsr >> 1) | (fb << 14));
        }
    }
    if (!p->frec_salida) return;
    int s = 0;
    for (int i = 0; i < 4; i++) {
        if (p->vol[i] >= 15) continue;
        int on = i < 3 ? p->sal[i] : (p->lfsr & 1);
        s += on ? VOL[p->vol[i]] : -VOL[p->vol[i]];
    }
    p->acc += s; p->acc_n++;
    p->pos += (uint32_t)p->frec_salida * 16u;
    if (p->pos >= p->frec_reloj) {
        p->pos -= p->frec_reloj;
        if (p->n + 2 <= (int)(sizeof p->buf / sizeof p->buf[0]) && p->acc_n) {
            int16_t m = (int16_t)(p->acc / p->acc_n);
            p->buf[p->n++] = m; p->buf[p->n++] = m;
        }
        p->acc = 0; p->acc_n = 0;
    }
}
void sn_avanza(struct sn76489 *p, int ciclos)
{
    p->resto += ciclos;
    while (p->resto >= 16) { p->resto -= 16; paso(p); }
}
void sn_salida(struct sn76489 *p, int frec) { p->frec_salida = frec; p->n = 0; p->pos = 0; p->acc = p->acc_n = 0; }
int sn_saca(struct sn76489 *p, int16_t *o, int max)
{
    int n = p->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) o[i] = p->buf[i];
    int resto = p->n - n * 2;
    for (int i = 0; i < resto; i++) p->buf[i] = p->buf[n * 2 + i];
    p->n = resto;
    return n;
}
void sn_sanea(struct sn76489 *p)
{
    for (int i = 0; i < 4; i++) { p->vol[i] &= 15; p->per[i] &= 0x3FF; if (p->cnt[i] < 0 || p->cnt[i] > 0x400) p->cnt[i] = 1; p->sal[i] &= 1; }
    p->ult &= 7; p->ruido &= 7; if (!p->lfsr) p->lfsr = 0x4000;
    if (p->resto < 0 || p->resto > 16) p->resto = 0;
    if (!p->frec_reloj) p->frec_reloj = 3579545;
    if (p->n < 0 || p->n > (int)(sizeof p->buf / sizeof p->buf[0])) p->n = 0;
}
