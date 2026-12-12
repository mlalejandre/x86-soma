/* SOMA_372_MEGADRIVE: ver md_son.h. El YM2612 sigue la estructura del chip (y la del nucleo fm de MAME): fase de 20 bits, seno en
 * forma de log2 + 2^x, envolvente de 10 bits que avanza cada 3 muestras con sus tablas de incrementos. */
#include "md_son.h"
#include "md_son_tablas.h"

#define MCLK_YM  1008                 /* 144 ciclos del YM (7 del reloj maestro cada uno) */
#define MCLK_PSG 240                  /* 16 ciclos del Z80 (15 cada uno) */
#define FREC_YM  53267

enum { EG_OFF = 0, EG_REL, EG_SUS, EG_DEC, EG_ATT };

static const uint8_t EG_INC[19 * 8] = {
    0,1,0,1,0,1,0,1, 0,1,0,1,1,1,0,1, 0,1,1,1,0,1,1,1, 0,1,1,1,1,1,1,1,
    1,1,1,1,1,1,1,1, 1,1,1,2,1,1,1,2, 1,2,1,2,1,2,1,2, 1,2,2,2,1,2,2,2,
    2,2,2,2,2,2,2,2, 2,2,2,4,2,2,2,4, 2,4,2,4,2,4,2,4, 2,4,4,4,2,4,4,4,
    4,4,4,4,4,4,4,4, 4,4,4,8,4,4,4,8, 4,8,4,8,4,8,4,8, 4,8,8,8,4,8,8,8,
    8,8,8,8,8,8,8,8, 16,16,16,16,16,16,16,16, 0,0,0,0,0,0,0,0 };
static const uint8_t DT_TAB[4 * 32] = {
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,1,1,1,1,1,1,1,1,2,2,2,2, 2,3,3,3,4,4,4,5,5,6,6,7,8,8,8,8,
    1,1,1,1,2,2,2,2,2,3,3,3,4,4,4,5, 5,6,6,7,8,8,9,10,11,12,13,14,16,16,16,16,
    2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7, 8,8,9,10,11,12,13,14,16,17,19,20,22,22,22,22 };
static const uint8_t FKTABLE[16] = { 0,0,0,0,0,0,0,1,2,3,3,3,3,3,3,3 };
static const int LFO_PASOS[8] = { 108, 77, 71, 67, 62, 44, 8, 5 };
static const int AMS_SH[4] = { 8, 3, 1, 0 };

/* velocidad de la envolvente: devuelve desplazamiento y seleccion (indice en EG_INC) para "rate" 0..63 (0 = nunca) */
static void eg_vel(int rate, int *sh, int *sel)
{
    if (rate <= 0) { *sh = 0; *sel = 18 * 8; return; }
    if (rate > 63) rate = 63;
    if (rate < 48) { *sh = 11 - rate / 4; *sel = (rate & 3) * 8; return; }
    *sh = 0;
    if (rate < 60) *sel = (4 + (rate - 48)) * 8;
    else *sel = 16 * 8;
}
static int rate_de(int r, int ksr) { if (!r) return 0; int v = 2 * r + ksr; return v > 63 ? 63 : v; }

static void calc_inc(struct md_son *s, int c)
{
    struct ym_canal *ch = &s->ch[c];
    for (int k = 0; k < 4; k++) {
        struct ym_op *o = &ch->op[k];
        int fnum = ch->fnum, blk = ch->bloque, kc = ch->kc;
        if (c == 2 && s->c3modo && k < 3) {               /* canal 3 especial: M1, M2, C1 con su propia frecuencia */
            static const int MAPA[3] = { 1, 0, 2 };       /* M1 usa A9, M2 usa A8, C1 usa AA (C2, la del canal) */
            int i = MAPA[k];
            fnum = s->c3fnum[i]; blk = s->c3bloque[i]; kc = s->c3kc[i];
        }
        int inc = (fnum << blk) >> 1;
        int d = DT_TAB[(o->dt & 3) * 32 + kc];
        inc += (o->dt & 4) ? -d : d;
        inc &= 0x1FFFF;
        o->inc = (uint32_t)(o->mul ? inc * o->mul : inc >> 1);
        o->ksr = kc >> (3 - o->ks);
    }
}

void son_reinicia(struct md_son *s, int frec_salida)
{
    uint8_t *z = (uint8_t *)s; for (unsigned i = 0; i < sizeof *s; i++) z[i] = 0;
    for (int c = 0; c < 6; c++) { s->ch[c].izq = s->ch[c].dcha = 1; for (int k = 0; k < 4; k++) { s->ch[c].op[k].vol = 1023; s->ch[c].op[k].estado = EG_OFF; } }
    for (int i = 0; i < 4; i++) { s->psg_vol[i] = 15; s->psg_per[i] = 0; }
    s->psg_lfsr = 0x8000;
    s->frec_salida = frec_salida;
    s->paso_rs = frec_salida ? (uint32_t)(((uint64_t)FREC_YM << 16) / (uint64_t)frec_salida) : 0;
    s->volumen = 256;
}

/* ---------------------------------------------------------------- registros */
static void tecla(struct md_son *s, struct ym_op *o, int on)
{
    if (on && !o->tecla) {
        o->fase = 0;
        int r = rate_de(o->ar, o->ksr);
        if (r >= 62) { o->vol = 0; o->estado = o->sl ? EG_DEC : EG_SUS; }
        else o->estado = o->vol <= 0 ? (o->sl ? EG_DEC : EG_SUS) : EG_ATT;
    } else if (!on && o->tecla) {
        if (o->estado > EG_REL) o->estado = EG_REL;
    }
    o->tecla = on;
    (void)s;
}
static void escribe_reg(struct md_son *s, int parte, int r, uint8_t v)
{
    if (parte == 0 && r < 0x30) {
        switch (r) {
        case 0x22: s->lfo_on = (v & 8) != 0; s->lfo_frec = v & 7; if (!s->lfo_on) { s->lfo_cnt = 0; s->lfo_am = 0; s->lfo_pm = 0; } break;
        case 0x24: s->ta = (s->ta & 3) | (v << 2); break;
        case 0x25: s->ta = (s->ta & 0x3FC) | (v & 3); break;
        case 0x26: s->tb = v; break;
        case 0x27: {
            int ant = s->c3modo;
            if ((v & 1) && !(s->tctrl & 1)) s->ta_cnt = 1024 - s->ta;
            if ((v & 2) && !(s->tctrl & 2)) s->tb_cnt = (256 - s->tb) * 16;
            if (v & 0x10) s->estado &= ~1;
            if (v & 0x20) s->estado &= ~2;
            s->tctrl = v & 0x0F;
            s->c3modo = (v >> 6) & 3;
            if (ant != s->c3modo) calc_inc(s, 2);
            break; }
        case 0x28: {
            int c = v & 3; if (c == 3) break;
            if (v & 4) c += 3;
            struct ym_canal *ch = &s->ch[c];
            tecla(s, &ch->op[0], (v >> 4) & 1);      /* M1 */
            tecla(s, &ch->op[2], (v >> 5) & 1);      /* C1 (op2) */
            tecla(s, &ch->op[1], (v >> 6) & 1);      /* M2 (op3) */
            tecla(s, &ch->op[3], (v >> 7) & 1);      /* C2 (op4) */
            break; }
        case 0x2A: s->dac = v; break;
        case 0x2B: s->dac_on = (v & 0x80) != 0; break;
        default: break;
        }
        return;
    }
    int c = r & 3; if (c == 3) return;
    c += parte * 3;
    struct ym_canal *ch = &s->ch[c];
    if (r >= 0x30 && r < 0xA0) {
        int k = (r >> 2) & 3;                          /* +0 M1, +4 M2, +8 C1, +C C2 */
        static const int ORDEN[4] = { 0, 1, 2, 3 };
        struct ym_op *o = &ch->op[ORDEN[k]];
        switch (r & 0xF0) {
        case 0x30: o->dt = (v >> 4) & 7; o->mul = v & 15; calc_inc(s, c); break;
        case 0x40: o->tl = v & 0x7F; break;
        case 0x50: o->ks = v >> 6; o->ar = v & 31; calc_inc(s, c); break;
        case 0x60: o->am = v >> 7; o->d1r = v & 31; break;
        case 0x70: o->d2r = v & 31; break;
        case 0x80: o->sl = (v >> 4) == 15 ? 31 * 32 : (v >> 4) * 32; o->rr = v & 15; break;
        case 0x90: o->ssg = v & 15; break;
        }
        return;
    }
    switch (r & 0xFC) {
    case 0xA0: ch->fnum = (s->fnum_alto & 7) << 8 | v; ch->bloque = (s->fnum_alto >> 3) & 7; ch->kc = ch->bloque << 2 | FKTABLE[ch->fnum >> 7]; calc_inc(s, c); break;
    case 0xA4: s->fnum_alto = v & 0x3F; break;
    case 0xA8: if (parte == 0) { int i = r & 3; if (i < 3) { s->c3fnum[i] = (s->c3alto & 7) << 8 | v; s->c3bloque[i] = (s->c3alto >> 3) & 7; s->c3kc[i] = s->c3bloque[i] << 2 | FKTABLE[s->c3fnum[i] >> 7]; calc_inc(s, 2); } } break;
    case 0xAC: if (parte == 0) s->c3alto = v & 0x3F; break;
    case 0xB0: ch->alg = v & 7; ch->fb = (v >> 3) & 7; break;
    case 0xB4: ch->izq = (v >> 7) & 1; ch->dcha = (v >> 6) & 1; ch->ams = (v >> 4) & 3; ch->fms = v & 7; break;
    default: break;
    }
}

/* ---------------------------------------------------------------- una muestra del YM */
static int op_sal(uint32_t fase, int att, int mod)
{
    int f = (int)((fase >> 10) + (uint32_t)mod) & 0x3FF;
    int i = f & 0xFF; if (f & 0x100) i ^= 0xFF;
    int l = LOGSIN[i] + (att << 2);
    if (l >= 0x1A00) return 0;
    int v = ((EXPT[(l & 0xFF) ^ 0xFF] | 0x400) << 2) >> (l >> 8);
    return (f & 0x200) ? -v : v;
}
static void envolvente(struct ym_op *o, uint32_t cnt)
{
    int sh, sel, r;
    switch (o->estado) {
    case EG_ATT:
        r = rate_de(o->ar, o->ksr); eg_vel(r, &sh, &sel);
        if (!(cnt & ((1u << sh) - 1))) {
            o->vol += (~o->vol * EG_INC[sel + ((cnt >> sh) & 7)]) >> 4;
            if (o->vol <= 0) { o->vol = 0; o->estado = EG_DEC; }
        }
        break;
    case EG_DEC:
        r = rate_de(o->d1r, o->ksr); eg_vel(r, &sh, &sel);
        if (!(cnt & ((1u << sh) - 1))) { o->vol += EG_INC[sel + ((cnt >> sh) & 7)]; if (o->vol >= o->sl) o->estado = EG_SUS; }
        break;
    case EG_SUS:
        r = rate_de(o->d2r, o->ksr); eg_vel(r, &sh, &sel);
        if (!(cnt & ((1u << sh) - 1))) { o->vol += EG_INC[sel + ((cnt >> sh) & 7)]; if (o->vol >= 1023) o->vol = 1023; }
        break;
    case EG_REL:
        r = rate_de(o->rr * 2 + 1, o->ksr); eg_vel(r, &sh, &sel);
        if (!(cnt & ((1u << sh) - 1))) { o->vol += EG_INC[sel + ((cnt >> sh) & 7)]; if (o->vol >= 1023) { o->vol = 1023; o->estado = EG_OFF; } }
        break;
    default: break;
    }
}
static void muestra_ym(struct md_son *s, int *l, int *r)
{
    /* temporizadores */
    if (s->tctrl & 1) { if (--s->ta_cnt <= 0) { s->ta_cnt += 1024 - s->ta; if (s->tctrl & 4) s->estado |= 1;
        if (s->c3modo == 2) { for (int k = 0; k < 4; k++) { tecla(s, &s->ch[2].op[k], 1); tecla(s, &s->ch[2].op[k], 0); } } } }
    if (s->tctrl & 2) { if (--s->tb_cnt <= 0) { s->tb_cnt += (256 - s->tb) * 16; if (s->tctrl & 8) s->estado |= 2; } }
    /* LFO */
    if (s->lfo_on) {
        if (++s->lfo_tim >= LFO_PASOS[s->lfo_frec]) {
            s->lfo_tim = 0; s->lfo_cnt = (s->lfo_cnt + 1) & 127;
            s->lfo_am = s->lfo_cnt < 64 ? (s->lfo_cnt ^ 63) << 1 : (s->lfo_cnt & 63) << 1;
            s->lfo_pm = s->lfo_cnt >> 2;
        }
    }
    /* envolventes: cada 3 muestras */
    if (++s->eg_tim >= 3) {
        s->eg_tim = 0; s->eg_cnt++;
        for (int c = 0; c < 6; c++) for (int k = 0; k < 4; k++) envolvente(&s->ch[c].op[k], s->eg_cnt);
    }
    int sl = 0, sr = 0;
    for (int c = 0; c < 6; c++) {
        struct ym_canal *ch = &s->ch[c];
        int out;
        if (c == 5 && s->dac_on) out = (s->dac - 128) * 64;
        else {
            int am = s->lfo_on ? s->lfo_am >> AMS_SH[ch->ams] : 0;
            int att[4];
            for (int k = 0; k < 4; k++) { struct ym_op *o = &ch->op[k]; int a = o->vol + (o->tl << 3) + (o->am ? am : 0); att[k] = a > 1023 ? 1023 : a; }
            /* vibrato: se escala el incremento */
            uint32_t inc[4];
            for (int k = 0; k < 4; k++) inc[k] = ch->op[k].inc;
            if (s->lfo_on && ch->fms) {
                static const int TRI[32] = { 0,1,2,3,4,5,6,7,7,6,5,4,3,2,1,0, 0,-1,-2,-3,-4,-5,-6,-7,-7,-6,-5,-4,-3,-2,-1,0 };
                int t = TRI[s->lfo_pm];
                for (int k = 0; k < 4; k++) { int64_t d = (int64_t)inc[k] * (int64_t)FMS_PROF[ch->fms] * t / (7 * 65536); inc[k] = (uint32_t)((int64_t)inc[k] + d); }
            }
            /* M1 con realimentacion (su salida se usa con una muestra de retraso) */
            int m2 = 0, c1 = 0, c2 = 0, mem = 0, salida = 0;
            int *dest[4];
            switch (ch->alg) {
            case 0: dest[0] = &c1; dest[2] = &mem; dest[1] = &c2; break;
            case 1: dest[0] = &mem; dest[2] = &mem; dest[1] = &c2; break;
            case 2: dest[0] = &c2; dest[2] = &mem; dest[1] = &c2; break;
            case 3: dest[0] = &c1; dest[2] = &mem; dest[1] = &c2; break;
            case 4: dest[0] = &c1; dest[2] = &salida; dest[1] = &c2; break;
            case 5: dest[0] = 0; dest[2] = &salida; dest[1] = &salida; break;
            case 6: dest[0] = &c1; dest[2] = &salida; dest[1] = &salida; break;
            default: dest[0] = &salida; dest[2] = &salida; dest[1] = &salida; break;
            }
            int *memc = (ch->alg <= 2 || ch->alg == 5) ? &m2 : ch->alg == 3 ? &c2 : &mem;
            *memc += ch->mem;
            int fbin = ch->o1[0] + ch->o1[1];
            ch->o1[0] = ch->o1[1];
            if (!dest[0]) { mem = c1 = c2 = ch->o1[0]; } else *dest[0] += ch->o1[0];
            ch->o1[1] = op_sal(ch->op[0].fase, att[0], ch->fb ? fbin >> (10 - ch->fb) : 0);
            int x;
            x = op_sal(ch->op[1].fase, att[1], m2 >> 1); *dest[1] += x;            /* M2 */
            x = op_sal(ch->op[2].fase, att[2], c1 >> 1); *dest[2] += x;            /* C1 */
            x = op_sal(ch->op[3].fase, att[3], c2 >> 1); salida += x;              /* C2 */
            ch->mem = mem;
            out = salida;
            for (int k = 0; k < 4; k++) ch->op[k].fase = (ch->op[k].fase + inc[k]) & 0xFFFFF;
        }
        if (out > 8191) out = 8191;
        if (out < -8192) out = -8192;
        ch->sal = out;
        if (ch->izq) sl += out;
        if (ch->dcha) sr += out;
    }
    *l = sl; *r = sr;
}
static int muestra_psg(struct md_son *s)
{
    int suma = 0;
    for (int i = 0; i < 3; i++) if (s->psg_vol[i] < 15) suma += s->psg_sal[i] ? PSG_VOL[s->psg_vol[i]] : -PSG_VOL[s->psg_vol[i]];
    if (s->psg_vol[3] < 15) suma += (s->psg_lfsr & 1) ? PSG_VOL[s->psg_vol[3]] : -PSG_VOL[s->psg_vol[3]];
    return suma;
}
static void paso_psg(struct md_son *s)
{
    for (int i = 0; i < 3; i++) {
        if (--s->psg_cnt[i] <= 0) { int p = s->psg_per[i]; s->psg_cnt[i] = p ? p : 0x400; s->psg_sal[i] = p <= 1 ? 1 : !s->psg_sal[i]; }
    }
    if (--s->psg_cnt[3] <= 0) {
        int t = s->psg_ruido & 3;
        s->psg_cnt[3] = t == 3 ? (s->psg_per[2] ? s->psg_per[2] : 0x400) : (0x10 << t);
        s->psg_sal[3] = !s->psg_sal[3];
        if (s->psg_sal[3]) {
            int fb = (s->psg_ruido & 4) ? ((s->psg_lfsr & 1) ^ ((s->psg_lfsr >> 3) & 1)) : (s->psg_lfsr & 1);
            s->psg_lfsr = (uint16_t)((s->psg_lfsr >> 1) | (fb << 15));
        }
    }
}

void son_avanza(struct md_son *s, int64_t mclk)
{
    if (mclk - s->mclk > (int64_t)MCLK_YM * 8000) s->mclk = mclk - (int64_t)MCLK_YM * 8000;   /* nunca mas de ~0,15 s de golpe */
    while (s->mclk + MCLK_YM <= mclk) {
        s->mclk += MCLK_YM;
        int l = 0, r = 0;
        muestra_ym(s, &l, &r);
        /* el PSG: 4.2 pasos por muestra del YM */
        int ps = 0, np = 0;
        s->psg_resto += MCLK_YM;
        while (s->psg_resto >= MCLK_PSG) { s->psg_resto -= MCLK_PSG; paso_psg(s); ps += muestra_psg(s); np++; }
        if (np) ps /= np;
        if (!s->frec_salida) continue;
        int vl = (l * 3 >> 2) + ps, vr = (r * 3 >> 2) + ps;
        vl = vl * s->volumen >> 8; vr = vr * s->volumen >> 8;
        if (vl > 32767) vl = 32767;
        if (vl < -32768) vl = -32768;
        if (vr > 32767) vr = 32767;
        if (vr < -32768) vr = -32768;
        s->prev_l = s->cur_l; s->prev_r = s->cur_r; s->cur_l = (int16_t)vl; s->cur_r = (int16_t)vr;
        /* remuestreo lineal a la frecuencia de salida */
        while (s->pos_rs < 0x10000) {
            if (s->n + 2 <= (int)(sizeof s->buf / sizeof s->buf[0])) {
                int f = (int)s->pos_rs;
                s->buf[s->n++] = (int16_t)(s->prev_l + (((s->cur_l - s->prev_l) * f) >> 16));
                s->buf[s->n++] = (int16_t)(s->prev_r + (((s->cur_r - s->prev_r) * f) >> 16));
            }
            s->pos_rs += s->paso_rs;
        }
        s->pos_rs -= 0x10000;
    }
}
void son_ym_esc(struct md_son *s, int64_t mclk, int puerto, uint8_t v)
{
    son_avanza(s, mclk);
    int parte = (puerto >> 1) & 1;
    if (!(puerto & 1)) { s->dir[parte] = v; return; }
    escribe_reg(s, parte, s->dir[parte], v);
}
uint8_t son_ym_estado(struct md_son *s, int64_t mclk) { son_avanza(s, mclk); return (uint8_t)s->estado; }
void son_psg_esc(struct md_son *s, int64_t mclk, uint8_t v)
{
    son_avanza(s, mclk);
    if (v & 0x80) {
        int c = (v >> 5) & 3; s->psg_ult = c << 1 | ((v >> 4) & 1);
        if (v & 0x10) s->psg_vol[c] = v & 15;
        else if (c == 3) { s->psg_ruido = v & 7; s->psg_lfsr = 0x8000; }
        else s->psg_per[c] = (s->psg_per[c] & 0x3F0) | (v & 15);
    } else {
        int c = s->psg_ult >> 1;
        if (s->psg_ult & 1) s->psg_vol[c] = v & 15;
        else if (c == 3) { s->psg_ruido = v & 7; s->psg_lfsr = 0x8000; }
        else s->psg_per[c] = (s->psg_per[c] & 15) | ((v & 0x3F) << 4);
    }
}
int son_saca(struct md_son *s, int16_t *out, int max)
{
    int n = s->n / 2; if (n > max) n = max;
    for (int i = 0; i < n * 2; i++) out[i] = s->buf[i];
    int resto = s->n - n * 2;
    for (int i = 0; i < resto; i++) s->buf[i] = s->buf[n * 2 + i];
    s->n = resto;
    return n;
}

static int lim(int v, int a, int b) { return v < a ? a : v > b ? b : v; }
void son_sanea(struct md_son *s)
{
    for (int c = 0; c < 6; c++) {
        struct ym_canal *ch = &s->ch[c];
        ch->fnum &= 0x7FF; ch->bloque &= 7; ch->kc &= 31; ch->alg &= 7; ch->fb &= 7; ch->ams &= 3; ch->fms &= 7;
        ch->izq &= 1; ch->dcha &= 1;
        ch->o1[0] = lim(ch->o1[0], -8192, 8191); ch->o1[1] = lim(ch->o1[1], -8192, 8191); ch->mem = lim(ch->mem, -32768, 32767); ch->sal = lim(ch->sal, -8192, 8191);
        for (int k = 0; k < 4; k++) {
            struct ym_op *o = &ch->op[k];
            o->dt &= 7; o->mul &= 15; o->tl &= 0x7F; o->ks &= 3; o->ar &= 31; o->d1r &= 31; o->d2r &= 31; o->rr &= 15; o->am &= 1; o->ssg &= 15;
            o->sl = lim(o->sl, 0, 992); o->vol = lim(o->vol, 0, 1023); o->estado = lim(o->estado, EG_OFF, EG_ATT); o->ksr &= 31; o->fase &= 0xFFFFF; o->inc &= 0x1FFFFF;
        }
    }
    for (int i = 0; i < 3; i++) { s->c3fnum[i] &= 0x7FF; s->c3bloque[i] &= 7; s->c3kc[i] &= 31; }
    s->c3modo &= 3; s->lfo_frec &= 7; s->lfo_cnt &= 127; s->lfo_pm &= 31; s->lfo_am = lim(s->lfo_am, 0, 126); s->lfo_tim = lim(s->lfo_tim, 0, 200);
    s->ta &= 0x3FF; s->tb &= 0xFF; s->ta_cnt = lim(s->ta_cnt, 0, 1024); s->tb_cnt = lim(s->tb_cnt, 0, 4096); s->dac &= 0xFF; s->eg_tim = lim(s->eg_tim, 0, 2);
    for (int i = 0; i < 4; i++) { s->psg_vol[i] &= 15; s->psg_per[i] &= 0x3FF; s->psg_cnt[i] = lim(s->psg_cnt[i], 0, 0x400); s->psg_sal[i] &= 1; }
    s->psg_ruido &= 7; s->psg_ult &= 7; s->psg_resto = lim((int)s->psg_resto, 0, 1008);
    s->volumen = lim(s->volumen, 0, 256); s->n = 0; s->pos_rs &= 0x1FFFF;
    s->prev_l = s->prev_r = s->cur_l = s->cur_r = 0; s->eg_cnt &= 0xFFFFFF; s->psg_lfsr |= s->psg_lfsr ? 0 : 0x8000;
}

void son_ym_reinicia(struct md_son *s, int64_t mclk)
{
    son_avanza(s, mclk);
    for (int c = 0; c < 6; c++) {
        struct ym_canal *ch = &s->ch[c];
        uint8_t *z = (uint8_t *)ch; for (unsigned i = 0; i < sizeof *ch; i++) z[i] = 0;
        ch->izq = ch->dcha = 1;
        for (int k = 0; k < 4; k++) { ch->op[k].vol = 1023; ch->op[k].estado = EG_OFF; }
    }
    s->dir[0] = s->dir[1] = 0; s->c3modo = 0; s->dac_on = 0; s->dac = 0x80; s->lfo_on = 0; s->lfo_am = s->lfo_pm = 0;
    s->ta = s->tb = s->tctrl = s->ta_cnt = s->tb_cnt = s->estado = 0;
}

/* SOMA_693_NEOGEO_SONIDO: la Neo Geo (YM2610) usa el FM de este chip muestra a muestra y mezcla ella (su SSG y sus ADPCM) */
void son_ym_muestra(struct md_son *s, int *l, int *r) { muestra_ym(s, l, r); }
void son_ym_reg(struct md_son *s, int parte, int r, uint8_t v) { escribe_reg(s, parte, r, v); }

void son_pon_salida(struct md_son *s, int frec)
{
    s->frec_salida = frec;
    s->paso_rs = frec ? (uint32_t)(((uint64_t)FREC_YM << 16) / (uint64_t)frec) : 0;
    s->n = 0; s->pos_rs = 0;
}
