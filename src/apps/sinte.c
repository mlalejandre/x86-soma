/* SOMA_451_PARTITURAS: sintetizador MIDI (ver sinte.h). Todo con enteros: fases de 32 bits, envolventes en Q24, filtros y
 * ganancias en Q15. */
#include "sinte.h"

/* ------------------------------------------------------------------------------------------------ formas de onda */
static int32_t seno_q15(uint32_t i, uint32_t n)                         /* sin(2 pi i / n) en Q15, por un polinomio (sin coma flotante) */
{
    i %= n;
    int neg = 0; uint32_t q = n / 4;
    if (i >= 2 * q) { neg = 1; i -= 2 * q; }
    if (i > q) i = 2 * q - i;
    int64_t x = (int64_t)i * 1686629713LL / (int64_t)q;                  /* x en radianes Q30 (pi/2 = 1686629713) */
    int64_t x2 = (x * x) >> 30, x3 = (x2 * x) >> 30, x5 = ((x3 >> 10) * x2) >> 20, x7 = ((x5 >> 10) * x2) >> 20;   /* sin desbordar 64 bits cerca de pi/2 */
    int64_t r = x - x3 / 6 + x5 / 120 - x7 / 5040;                       /* Q30 */
    int32_t v = (int32_t)(r >> 15);
    if (v > 32767) v = 32767;
    return neg ? -v : v;
}
static void suma_armonicos(int16_t *t, const int16_t *seno, const uint16_t *amp, int na)   /* amp en milesimas */
{
    static int32_t acc[SN_TAB]; int32_t mx = 1;
    for (int i = 0; i < SN_TAB; i++) {
        int64_t a = 0;
        for (int k = 0; k < na; k++) if (amp[k]) a += (int64_t)seno[((uint32_t)i * (uint32_t)(k + 1)) % SN_TAB] * amp[k];
        acc[i] = (int32_t)(a / 1000);
        int32_t m = acc[i] < 0 ? -acc[i] : acc[i]; if (m > mx) mx = m;
    }
    for (int i = 0; i < SN_TAB; i++) t[i] = (int16_t)((int64_t)acc[i] * 30000 / mx);
}
int sn_modelo(int p)
{
    if (p < 8) return SN_PIANO;
    if (p < 16) return SN_CAMPANA;
    if (p < 24) return SN_ORGANO;
    if (p < 40) return SN_PULSADA;                                       /* guitarras y bajos */
    if (p == 45 || p == 46 || p == 47) return SN_PULSADA;                /* pizzicato, arpa, timbales (casi) */
    if (p < 52) return SN_CUERDAS;
    if (p < 56) return SN_COROS;
    if (p < 64) return SN_METAL;
    if (p < 72) return SN_LENGUETA;
    if (p < 80) return SN_FLAUTA;
    if (p < 104) return SN_SINTE;
    if (p < 112) return SN_PULSADA;                                      /* sitar, banjo... */
    if (p < 120) return SN_CAMPANA;
    return SN_SINTE;
}
void sn_init(struct sinte *s, uint32_t frec)
{
    for (unsigned k = 0; k < sizeof s->v; k++) ((uint8_t *)s->v)[k] = 0;
    s->frec = frec ? frec : 48000; s->reloj = 0; s->volumen = 256;
    for (int c = 0; c < 16; c++) { s->c[c].programa = 0; s->c[c].volumen = 100; s->c[c].pan = 64; s->c[c].expresion = 127; }
    int16_t *seno = s->tab[SN_FLAUTA];                                   /* la del seno primero (la flauta la reescribe al final) */
    for (int i = 0; i < SN_TAB; i++) seno[i] = (int16_t)(seno_q15((uint32_t)i, SN_TAB) * 30000 / 32767);
    static int16_t sn[SN_TAB]; for (int i = 0; i < SN_TAB; i++) sn[i] = seno[i];
    static const uint16_t PIANO[10] = { 1000, 560, 330, 230, 140, 90, 70, 45, 30, 20 };
    static const uint16_t ORG[8] = { 1000, 800, 520, 400, 0, 300, 0, 250 };
    static uint16_t SIERRA[24], CUAD[24];
    for (int k = 0; k < 24; k++) { SIERRA[k] = (uint16_t)(1000 / (k + 1)); CUAD[k] = (k % 2 == 0) ? (uint16_t)(1000 / (k + 1)) : 0; }
    static const uint16_t CORO[12] = { 1000, 520, 880, 620, 300, 220, 160, 90, 60, 40, 30, 20 };
    static const uint16_t FLAUTA[3] = { 1000, 140, 40 };
    static const uint16_t CAMP[6] = { 1000, 0, 0, 350, 0, 120 };
    suma_armonicos(s->tab[SN_PIANO], sn, PIANO, 10);
    suma_armonicos(s->tab[SN_ORGANO], sn, ORG, 8);
    suma_armonicos(s->tab[SN_CUERDAS], sn, SIERRA, 24);
    suma_armonicos(s->tab[SN_COROS], sn, CORO, 12);
    suma_armonicos(s->tab[SN_METAL], sn, SIERRA, 18);
    suma_armonicos(s->tab[SN_LENGUETA], sn, CUAD, 21);
    suma_armonicos(s->tab[SN_SINTE], sn, SIERRA, 24);
    suma_armonicos(s->tab[SN_CAMPANA], sn, CAMP, 6);
    suma_armonicos(s->tab[SN_FLAUTA], sn, FLAUTA, 3);
    for (int i = 0; i < SN_TAB; i++) { s->tab[SN_PULSADA][i] = sn[i]; s->tab[SN_BATERIA][i] = sn[i]; }
}

/* ------------------------------------------------------------------------------------------------ notas */
static uint32_t inc_de(const struct sinte *s, int nota)                  /* paso de fase de una nota MIDI (la4 = 440 Hz) */
{
    static const uint32_t SEMI[12] = { 65536, 69433, 73562, 77936, 82570, 87480, 92682, 98193, 104032, 110218, 116772, 123715 };
    int d = nota - 69, oct = d >= 0 ? d / 12 : -((-d + 11) / 12), k = d - oct * 12;
    uint64_t inc = (uint64_t)440 * ((uint64_t)1 << 32) / s->frec;       /* la4 */
    inc = inc * SEMI[k] >> 16;
    if (oct >= 0) inc <<= oct; else inc >>= -oct;
    return (uint32_t)inc;
}
static int32_t mult_tiempo(const struct sinte *s, uint32_t ms)          /* multiplicador por muestra que baja 60 dB en ms (Q24) */
{
    uint64_t n = (uint64_t)s->frec * ms / 1000u; if (n < 8) n = 8;
    return (int32_t)((1 << 24) - (int32_t)(115762380u / n));            /* 2^24 * ln(1000) / n */
}
static int32_t coef(const struct sinte *s, uint32_t hz)                 /* filtro de un polo: 2 pi fc / frec (Q15) */
{
    uint64_t a = (uint64_t)hz * 205887u / s->frec;                       /* 2 pi * 32768 = 205887 */
    return (int32_t)(a > 32767 ? 32767 : a);
}
static uint32_t ruido(uint32_t *r) { uint32_t x = *r ? *r : 0x1234567u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; *r = x; return x; }
static int busca_voz(struct sinte *s, int canal, int nota)
{
    for (int i = 0; i < SN_VOCES; i++) if (s->v[i].on && s->v[i].canal == canal && s->v[i].nota == nota && s->v[i].modelo != SN_BATERIA) return i;
    for (int i = 0; i < SN_VOCES; i++) if (!s->v[i].on) return i;
    int mejor = 0; uint32_t edad = 0;                                    /* la que ya se esta soltando y mas tiempo lleva; si no, la mas vieja */
    for (int i = 0; i < SN_VOCES; i++) if (s->v[i].suelta && s->v[i].edad >= edad) { edad = s->v[i].edad; mejor = i; }
    if (edad) return mejor;
    for (int i = 0; i < SN_VOCES; i++) if (s->v[i].edad >= edad) { edad = s->v[i].edad; mejor = i; }
    return mejor;
}
static void bateria(struct sinte *s, struct sn_voz *v, int nota)
{
    v->modelo = SN_BATERIA; v->env = 1 << 24; v->env_pico = 1 << 24; v->env_a = 0; v->env_s = 0; v->barrido = 0; v->ph2 = 0;
    v->inc = 0; v->brillo = 32767; v->brillo_d = 0; v->ks_len = 0;    /* ks_len = tipo de golpe */
    uint32_t ms = 150;
    if (nota == 35 || nota == 36) { v->inc = inc_de(s, 31); v->barrido = 25; v->ks_len = 1; ms = 700; }                /* bombo */
    else if (nota == 38 || nota == 40) { v->inc = inc_de(s, 54); v->ks_len = 2; ms = 450; }                            /* caja */
    else if (nota == 37) { v->ks_len = 3; ms = 100; }                                                                /* golpe de aro */
    else if (nota == 39) { v->ks_len = 3; ms = 300; }                                                                /* palmas */
    else if (nota == 41 || nota == 43 || nota == 45 || nota == 47 || nota == 48 || nota == 50) { v->inc = inc_de(s, 38 + (nota - 41) * 3 / 2); v->barrido = 8; v->ks_len = 1; ms = 900; }   /* timbales */
    else if (nota == 42 || nota == 44) { v->ks_len = 4; ms = 150; }                                                  /* charles cerrado */
    else if (nota == 46) { v->ks_len = 4; ms = 1000; }                                                               /* charles abierto */
    else if (nota == 49 || nota == 52 || nota == 55 || nota == 57) { v->ks_len = 4; ms = 3000; }                    /* platos */
    else if (nota == 51 || nota == 53 || nota == 59) { v->ks_len = 5; v->inc = inc_de(s, 100); ms = 2500; }        /* ride */
    else { v->ks_len = 3; ms = 350; }
    v->env_d = mult_tiempo(s, ms); v->env_r = v->env_d;
}
void sn_evento(struct sinte *s, int tipo, int canal, int nota, int vel)
{
    if (canal < 0 || canal > 15) return;
    if (tipo == 2) { s->c[canal].programa = (uint8_t)(nota & 127); return; }
    if (tipo == 3) { s->c[canal].volumen = (uint8_t)(nota & 127); return; }
    if (tipo == 4) { s->c[canal].pan = (uint8_t)(nota & 127); return; }
    if (tipo == 5) { for (int i = 0; i < SN_VOCES; i++) if (s->v[i].canal == canal || canal < 0) s->v[i].on = 0; return; }
    if (nota < 0 || nota > 127) return;
    if (tipo == 0 || vel == 0) {
        for (int i = 0; i < SN_VOCES; i++) { struct sn_voz *v = &s->v[i]; if (v->on && !v->suelta && v->canal == canal && v->nota == nota && v->modelo != SN_BATERIA) v->suelta = 1; }
        return;
    }
    int i = busca_voz(s, canal, nota); struct sn_voz *v = &s->v[i];
    uint32_t r = v->ruido + (uint32_t)i * 7919u + s->reloj;
    for (unsigned k = 0; k < sizeof *v; k++) ((uint8_t *)v)[k] = 0;
    v->ruido = r | 1; v->on = 1; v->canal = (uint8_t)canal; v->nota = (uint8_t)nota; v->vel = (uint8_t)vel;
    int32_t amp = (int32_t)vel * vel * 2;                                /* hasta 32258 (curva cuadratica) */
    amp = amp * s->c[canal].volumen / 127 * s->c[canal].expresion / 127;
    int pan = s->c[canal].pan;
    v->gl = amp * (127 - pan) / 127; v->gr = amp * pan / 127;
    if (pan == 64) { v->gl = amp * 45 / 64; v->gr = amp * 45 / 64; }    /* en el centro, -3 dB a cada lado */
    if (canal == 9) { bateria(s, v, nota); return; }
    int m = sn_modelo(s->c[canal].programa); v->modelo = (uint8_t)m;
    v->inc = inc_de(s, nota); v->env = 0; v->env_pico = 1 << 24;
    uint32_t brillo_hz = 2000u + (uint32_t)vel * 50u;
    switch (m) {
    case SN_PIANO: {
        uint32_t ms = 7000; if (nota < 60) ms += (uint32_t)(60 - nota) * 200u; else ms = ms > (uint32_t)(nota - 60) * 90u + 900u ? ms - (uint32_t)(nota - 60) * 90u : 900u;
        v->env_a = (1 << 24) / (int32_t)(s->frec / 500); v->env_d = mult_tiempo(s, ms); v->env_s = 0; v->env_r = mult_tiempo(s, 350);
        v->inc2 = v->inc + (v->inc >> 11); v->brillo = coef(s, brillo_hz * 2); v->brillo_d = coef(s, 700); break; }
    case SN_CAMPANA:
        v->env_a = (1 << 24) / (int32_t)(s->frec / 1000); v->env_d = mult_tiempo(s, 4000); v->env_s = 0; v->env_r = mult_tiempo(s, 700);
        v->inc2 = (uint32_t)((uint64_t)v->inc * 2756 / 1000); v->brillo = 32767; v->brillo_d = 32767; break;
    case SN_ORGANO:
        v->env_a = (1 << 24) / (int32_t)(s->frec / 200); v->env_d = mult_tiempo(s, 20); v->env_s = (1 << 24) * 9 / 10; v->env_r = mult_tiempo(s, 150);
        v->brillo = 32767; v->brillo_d = 32767; break;
    case SN_PULSADA: {
        uint32_t L = v->inc ? (uint32_t)((((uint64_t)1 << 33) / v->inc + 2) / 2) : 100;   /* el periodo + 1/2 (redondeado): el promedio con la muestra siguiente adelanta media muestra */
        if (L < 4) L = 4;
        if (L > SN_KS - 1) L = SN_KS - 1;
        v->ks_len = (uint16_t)L; v->ks_pos = 0;
        int32_t a = coef(s, 1500u + (uint32_t)vel * 70u), y = 0;         /* el golpe: ruido filtrado (mas brillante cuanto mas fuerte) */
        for (uint32_t k = 0; k < L; k++) { int32_t x = (int32_t)(ruido(&v->ruido) >> 17) - 16384; y += (x - y) * a >> 15; s->ks[i][k] = (int16_t)(y * 2 > 32767 ? 32767 : y * 2 < -32767 ? -32767 : y * 2); }
        v->env = 1 << 24; v->env_a = 0; v->env_d = mult_tiempo(s, 100000); v->env_s = 1 << 24; v->env_r = mult_tiempo(s, 200);
        v->ks_frac = s->c[canal].programa >= 32 && s->c[canal].programa < 40 ? 32700 : 32640;   /* el bajo se apaga mas despacio */
        v->brillo = 32767; v->brillo_d = 32767; break; }
    case SN_CUERDAS: case SN_COROS:
        v->env_a = (1 << 24) / (int32_t)(s->frec * (m == SN_COROS ? 220u : 120u) / 1000u); v->env_d = mult_tiempo(s, 1200); v->env_s = (1 << 24) * 85 / 100; v->env_r = mult_tiempo(s, m == SN_COROS ? 900 : 700);
        v->inc2 = v->inc + (v->inc >> 9); v->brillo = coef(s, m == SN_COROS ? 2200 : 3200); v->brillo_d = v->brillo; break;
    case SN_METAL:
        v->env_a = (1 << 24) / (int32_t)(s->frec * 35u / 1000u); v->env_d = mult_tiempo(s, 600); v->env_s = (1 << 24) * 80 / 100; v->env_r = mult_tiempo(s, 350);
        v->brillo = coef(s, 500); v->brillo_d = coef(s, 1200u + (uint32_t)vel * 30u); break;
    case SN_LENGUETA:
        v->env_a = (1 << 24) / (int32_t)(s->frec * 25u / 1000u); v->env_d = mult_tiempo(s, 900); v->env_s = (1 << 24) * 85 / 100; v->env_r = mult_tiempo(s, 250);
        v->brillo = coef(s, 2600); v->brillo_d = v->brillo; break;
    case SN_FLAUTA:
        v->env_a = (1 << 24) / (int32_t)(s->frec * 60u / 1000u); v->env_d = mult_tiempo(s, 900); v->env_s = (1 << 24) * 85 / 100; v->env_r = mult_tiempo(s, 300);
        v->brillo = coef(s, 6000); v->brillo_d = v->brillo; break;
    default:
        v->env_a = (1 << 24) / (int32_t)(s->frec * 10u / 1000u); v->env_d = mult_tiempo(s, 900); v->env_s = (1 << 24) * 75 / 100; v->env_r = mult_tiempo(s, 600);
        v->inc2 = v->inc + (v->inc >> 8); v->brillo = coef(s, 2400); v->brillo_d = v->brillo; break;
    }
}
int sn_activas(const struct sinte *s) { int n = 0; for (int i = 0; i < SN_VOCES; i++) n += s->v[i].on; return n; }

/* ------------------------------------------------------------------------------------------------ mezcla */
static inline int32_t lee(const int16_t *t, uint32_t ph)
{
    uint32_t i = ph >> 21, f = (ph >> 5) & 0xFFFF;
    int32_t a = t[i], b = t[(i + 1) & (SN_TAB - 1)];
    return a + (int32_t)(((int64_t)(b - a) * f) >> 16);
}
static int32_t una(struct sinte *s, int iv)                             /* una muestra de la voz (sin ganancia), en Q15 aprox. */
{
    struct sn_voz *v = &s->v[iv];
    const int16_t *t = s->tab[v->modelo];
    int32_t x = 0;
    /* envolvente */
    if (v->suelta) { v->env = (int32_t)(((int64_t)v->env * v->env_r) >> 24); }
    else if (v->env_a && v->env < v->env_pico && v->edad < s->frec * 2) { v->env += v->env_a; if (v->env >= v->env_pico) { v->env = v->env_pico; v->env_a = 0; } }
    else { v->env = v->env_s + (int32_t)(((int64_t)(v->env - v->env_s) * v->env_d) >> 24); }
    if (v->env < (1 << 9) && (v->suelta || !v->env_s) && !v->env_a) { v->on = 0; return 0; }
    switch (v->modelo) {
    case SN_PULSADA: {
        uint16_t p = v->ks_pos, q = (uint16_t)(p + 1 >= v->ks_len ? 0 : p + 1);
        int32_t a = s->ks[iv][p], b = s->ks[iv][q];
        x = a;
        int32_t d = v->suelta ? 31000 : v->ks_frac;
        s->ks[iv][p] = (int16_t)(((a + b) * d) >> 16);
        v->ks_pos = q;
        break; }
    case SN_BATERIA: {
        int tipo = v->ks_len; int32_t n = (int32_t)(ruido(&v->ruido) >> 17) - 16384;
        if (tipo == 1) {                                                 /* bombo y timbales: seno que baja */
            uint32_t inc = v->inc + (uint32_t)((((uint64_t)v->inc * (uint32_t)v->barrido * (uint32_t)(v->env >> 12)) >> 12) / 10u);
            v->ph += inc; x = lee(t, v->ph) * 11 / 10;
        } else if (tipo == 2) { v->ph += v->inc; v->lp1 += (n - v->lp1) * 20000 >> 15; x = (v->lp1 * 7 + lee(t, v->ph) * 4) / 10; }
        else if (tipo == 3) { v->lp1 += (n - v->lp1) * 26000 >> 15; x = v->lp1 * 9 / 10; }
        else { v->lp1 += (n - v->lp1) * 9000 >> 15; x = (n - v->lp1); if (tipo == 5) { v->ph += v->inc; x = x / 2 + lee(t, v->ph) / 8; } }
        break; }
    case SN_PIANO: case SN_SINTE: case SN_CUERDAS: case SN_COROS: case SN_CAMPANA: {
        uint32_t inc = v->inc;
        if (v->modelo == SN_CUERDAS || v->modelo == SN_COROS) {      /* vibrato de 5,5 Hz que entra poco a poco */
            uint32_t lfo = (uint32_t)((uint64_t)v->edad * 5500u * 2048u / ((uint64_t)s->frec * 1000u)) & (SN_TAB - 1);
            int32_t prof = v->edad > s->frec / 3 ? 12 : (int32_t)(v->edad * 12u / (s->frec / 3 + 1));
            inc = (uint32_t)((int64_t)inc + ((int64_t)inc * s->tab[SN_BATERIA][lfo] * prof >> 25));
        }
        v->ph += inc; v->ph2 += v->inc2;
        x = lee(t, v->ph);
        if (v->modelo == SN_CAMPANA) x = (x * 3 + lee(s->tab[SN_BATERIA], v->ph2) * (v->env >> 20) / 16) / 4;
        else if (v->inc2) x = (x + lee(t, v->ph2)) / 2;
        break; }
    case SN_FLAUTA: {
        uint32_t lfo = (uint32_t)((uint64_t)v->edad * 5000u * 2048u / ((uint64_t)s->frec * 1000u)) & (SN_TAB - 1);
        uint32_t inc = (uint32_t)((int64_t)v->inc + ((int64_t)v->inc * s->tab[SN_BATERIA][lfo] >> 22));
        v->ph += inc; x = lee(t, v->ph);
        int32_t n = (int32_t)(ruido(&v->ruido) >> 17) - 16384; int32_t soplo = v->edad < s->frec / 8 ? 3000 : 900;
        x += n * soplo >> 15;
        break; }
    default: v->ph += v->inc; x = lee(t, v->ph); break;
    }
    /* brillo: dos filtros de un polo; en el piano y los metales el corte se mueve */
    if (v->brillo < 32767) {
        if (v->modelo == SN_PIANO) { if (v->brillo > v->brillo_d) v->brillo -= 1 + (v->brillo - v->brillo_d) / 4096; }
        else if (v->modelo == SN_METAL) { if (v->brillo < v->brillo_d && v->edad < s->frec / 20) v->brillo += 1 + (v->brillo_d - v->brillo) / 512; else if (v->brillo > v->brillo_d) v->brillo -= 1; }
        v->lp1 += (int32_t)(((int64_t)(x - v->lp1) * v->brillo) >> 15);
        v->lp2 += (int32_t)(((int64_t)(v->lp1 - v->lp2) * v->brillo) >> 15);
        x = v->lp2;
    }
    v->edad++;
    return (int32_t)(((int64_t)x * (v->env >> 9)) >> 15);              /* por la envolvente (Q15) */
}
void sn_mezcla(struct sinte *s, int16_t *o, int n)
{
    for (int k = 0; k < n; k++) {
        int64_t l = 0, r = 0;
        for (int i = 0; i < SN_VOCES; i++) {
            if (!s->v[i].on) continue;
            int32_t x = una(s, i);
            l += (int64_t)x * s->v[i].gl; r += (int64_t)x * s->v[i].gr;
        }
        int32_t L = (int32_t)((l >> 17) * s->volumen >> 8), R = (int32_t)((r >> 17) * s->volumen >> 8);
        /* sin saturar de golpe: por encima de 20000 se comprime */
        if (L > 20000) L = 20000 + (L - 20000) / 4; else if (L < -20000) L = -20000 + (L + 20000) / 4;
        if (R > 20000) R = 20000 + (R - 20000) / 4; else if (R < -20000) R = -20000 + (R + 20000) / 4;
        o[2 * k] = (int16_t)(L > 32767 ? 32767 : L < -32767 ? -32767 : L);
        o[2 * k + 1] = (int16_t)(R > 32767 ? 32767 : R < -32767 ? -32767 : R);
        s->reloj++;
    }
}
