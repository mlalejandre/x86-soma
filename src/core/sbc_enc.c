/* SOMA_608_BLUETOOTH_AUDIO: codificador SBC. Ver sbc_enc.h.
 * Analisis (A2DP, B.2.2): por bloque entran 8 muestras nuevas; Z = C x X (80 coeficientes del prototipo, tabla 12.24),
 * Y[i] = suma de Z[i + 16 j] (j = 0..4) y S[k] = suma de M[k][i] Y[i] con M[k][i] = cos((k + 0,5)(i - 4) pi / 8).
 * Despues: factores de escala, estereo conjunto (si sale mas barato), reparto de bits (B.2.4.3), cuantizacion y la trama con su
 * CRC-8. Las tablas van en punto fijo (C en Q30, M en Q28) y S en Q16 (unidades de muestra PCM * 65536). */
#include "sbc_enc.h"

#include "sbc_tablas.inc"

static const int8_t OFFSET8[4][8] = {
    { -2, 0, 0, 0, 0, 0, 0, 1 }, { -3, 0, 0, 0, 0, 0, 1, 2 }, { -4, 0, 0, 0, 0, 0, 1, 2 }, { -4, 0, 0, 0, 0, 0, 1, 2 } };

int sbc_enc_inicia(struct sbc_enc *e, int frec, int bloques, int modo, int reparto, int bitpool)
{
    if (frec < 0 || frec > 3 || (bloques != 4 && bloques != 8 && bloques != 12 && bloques != 16) || modo < 0 || modo > 3 ||
        reparto < 0 || reparto > 1 || bitpool < 2) return -1;
    int nch = modo == SBC_MONO ? 1 : 2;
    int maxbp = (modo == SBC_MONO || modo == SBC_DUAL) ? 16 * 8 : 32 * 8;   /* 16 x subbandas por canal; 32 x subbandas en estereo */
    if (bitpool > maxbp || bitpool > 250) return -1;
    (void)nch;
    uint8_t *p = (uint8_t *)e;
    for (unsigned i = 0; i < sizeof *e; i++) p[i] = 0;
    e->frec = (uint8_t)frec; e->bloques = (uint8_t)bloques; e->modo = (uint8_t)modo; e->reparto = (uint8_t)reparto; e->bitpool = (uint8_t)bitpool;
    return 0;
}
uint32_t sbc_enc_muestras(const struct sbc_enc *e) { return (uint32_t)e->bloques * 8u; }
uint32_t sbc_enc_tam(const struct sbc_enc *e)
{
    uint32_t nch = e->modo == SBC_MONO ? 1 : 2, b = e->bloques, bp = e->bitpool;
    if (e->modo == SBC_MONO || e->modo == SBC_DUAL) return 4 + (4 * 8 * nch) / 8 + (b * nch * bp + 7) / 8;
    return 4 + (4 * 8 * 2) / 8 + ((e->modo == SBC_CONJUNTO ? 8u : 0u) + b * bp + 7) / 8;
}

/* un bloque de un canal: 8 muestras nuevas (paso = 1 en mono, 2 en estereo) -> S[8] en Q16 */
static void analiza(int32_t *X, const int16_t *pcm, int paso, int64_t S[8])
{
    for (int i = 79; i >= 8; i--) X[i] = X[i - 8];
    for (int i = 7; i >= 0; i--) X[i] = pcm[(7 - i) * paso];        /* X[7] la mas antigua de las 8, X[0] la mas nueva */
    int64_t Y[16];
    for (int i = 0; i < 16; i++) {
        int64_t a = 0;
        for (int j = 0; j < 5; j++) a += (int64_t)SBC_C8[i + 16 * j] * X[i + 16 * j];   /* Q30 */
        Y[i] = a >> 14;                                                                  /* Q16 */
    }
    for (int k = 0; k < 8; k++) {
        int64_t a = 0;
        for (int i = 0; i < 16; i++) a += (int64_t)SBC_M8[k][i] * Y[i];                  /* Q44 */
        S[k] = a >> 28;                                                                  /* Q16 */
    }
}
static int factor(int64_t m)                                         /* el menor x con |S| < 2^(x+1) muestras (S en Q16) */
{
    int x = 0;
    while (x < 15 && m >= ((int64_t)1 << (x + 17))) x++;
    return x;
}

/* reparto de bits (A2DP B.2.4.3): un canal (mono, dual) o los dos juntos (estereo) */
static void reparte(const struct sbc_enc *e, const int sf[2][8], int c0, int nc, int bits[2][8])
{
    int need[2][8], maxn = -100;
    for (int c = c0; c < c0 + nc; c++) for (int sb = 0; sb < 8; sb++) {
        int n;
        if (e->reparto == SBC_SNR) n = sf[c][sb];
        else if (sf[c][sb] == 0) n = -5;
        else { int l = sf[c][sb] - OFFSET8[e->frec][sb]; n = l > 0 ? l / 2 : l; }
        need[c][sb] = n; if (n > maxn) maxn = n;
    }
    int bp = e->bitpool, cuenta = 0, rodaja = 0, corte = maxn + 1;
    do {
        corte--; cuenta += rodaja; rodaja = 0;
        for (int c = c0; c < c0 + nc; c++) for (int sb = 0; sb < 8; sb++) {
            if (need[c][sb] > corte + 1 && need[c][sb] < corte + 16) rodaja++;
            else if (need[c][sb] == corte + 1) rodaja += 2;
        }
    } while (cuenta + rodaja < bp);
    if (cuenta + rodaja == bp) { cuenta += rodaja; corte--; }
    for (int c = c0; c < c0 + nc; c++) for (int sb = 0; sb < 8; sb++) {
        if (need[c][sb] < corte + 2) bits[c][sb] = 0;
        else { int b = need[c][sb] - corte; bits[c][sb] = b > 16 ? 16 : b; }
    }
    for (int sb = 0; sb < 8 && cuenta < bp; sb++) for (int c = c0; c < c0 + nc && cuenta < bp; c++) {
        if (bits[c][sb] >= 2 && bits[c][sb] < 16) { bits[c][sb]++; cuenta++; }
        else if (need[c][sb] == corte + 1 && bp > cuenta + 1) { bits[c][sb] = 2; cuenta += 2; }
    }
    for (int sb = 0; sb < 8 && cuenta < bp; sb++) for (int c = c0; c < c0 + nc && cuenta < bp; c++)
        if (bits[c][sb] < 16) { bits[c][sb]++; cuenta++; }
}

struct bw { uint8_t *p; uint32_t cap, bit; int mal; };
static void pon(struct bw *w, uint32_t v, int n)
{
    for (int i = n - 1; i >= 0; i--) {
        uint32_t byte = w->bit >> 3;
        if (byte >= w->cap) { w->mal = 1; return; }
        if ((w->bit & 7) == 0) w->p[byte] = 0;
        if ((v >> i) & 1) w->p[byte] |= (uint8_t)(0x80u >> (w->bit & 7));
        w->bit++;
    }
}
static uint8_t crc_bits(uint8_t crc, const uint8_t *p, uint32_t nbits)   /* CRC-8 x^8 + x^4 + x^3 + x^2 + 1 */
{
    for (uint32_t i = 0; i < nbits; i++) {
        int b = (p[i >> 3] >> (7 - (i & 7))) & 1;
        int top = (crc >> 7) & 1;
        crc = (uint8_t)(crc << 1);
        if (top ^ b) crc ^= 0x1D;
    }
    return crc;
}

int sbc_enc_trama(struct sbc_enc *e, const int16_t *pcm, uint8_t *out, uint32_t cap)
{
    uint32_t tam = sbc_enc_tam(e);
    if (cap < tam) return -1;
    int nch = e->modo == SBC_MONO ? 1 : 2, nb = e->bloques;
    static int64_t S[16][2][8];                                       /* 2 KiB: mejor fuera de la pila */
    for (int b = 0; b < nb; b++) for (int c = 0; c < nch; c++) analiza(e->X[c], pcm + (b * 8) * nch + c, nch, S[b][c]);
    int sf[2][8], junta[8] = { 0 };
    for (int c = 0; c < nch; c++) for (int sb = 0; sb < 8; sb++) {
        int64_t m = 0; for (int b = 0; b < nb; b++) { int64_t v = S[b][c][sb] < 0 ? -S[b][c][sb] : S[b][c][sb]; if (v > m) m = v; }
        sf[c][sb] = factor(m);
    }
    if (e->modo == SBC_CONJUNTO) {
        for (int sb = 0; sb < 7; sb++) {                              /* la ultima subbanda nunca va junta */
            int64_t mm = 0, ms = 0;
            for (int b = 0; b < nb; b++) {
                int64_t m = (S[b][0][sb] + S[b][1][sb]) >> 1, s = (S[b][0][sb] - S[b][1][sb]) >> 1;
                if (m < 0) m = -m;
                if (s < 0) s = -s;
                if (m > mm) mm = m;
                if (s > ms) ms = s;
            }
            int fm = factor(mm), fs = factor(ms);
            if (fm + fs < sf[0][sb] + sf[1][sb]) {
                junta[sb] = 1; sf[0][sb] = fm; sf[1][sb] = fs;
                for (int b = 0; b < nb; b++) {
                    int64_t l = S[b][0][sb], r = S[b][1][sb];
                    S[b][0][sb] = (l + r) >> 1; S[b][1][sb] = (l - r) >> 1;
                }
            }
        }
    }
    int bits[2][8];
    if (e->modo == SBC_MONO) reparte(e, sf, 0, 1, bits);
    else if (e->modo == SBC_DUAL) { reparte(e, sf, 0, 1, bits); reparte(e, sf, 1, 1, bits); }
    else reparte(e, sf, 0, 2, bits);

    struct bw w = { out, cap, 0, 0 };
    pon(&w, 0x9C, 8);
    pon(&w, (uint32_t)e->frec, 2); pon(&w, (uint32_t)(nb / 4 - 1), 2); pon(&w, e->modo, 2); pon(&w, e->reparto, 1); pon(&w, 1, 1);
    pon(&w, e->bitpool, 8);
    pon(&w, 0, 8);                                                    /* CRC: se pone al final */
    uint32_t ini = w.bit;
    if (e->modo == SBC_CONJUNTO) for (int sb = 0; sb < 8; sb++) pon(&w, (uint32_t)junta[sb], 1);
    for (int c = 0; c < nch; c++) for (int sb = 0; sb < 8; sb++) pon(&w, (uint32_t)sf[c][sb], 4);
    uint32_t fin = w.bit;
    for (int b = 0; b < nb; b++) for (int c = 0; c < nch; c++) for (int sb = 0; sb < 8; sb++) {
        int n = bits[c][sb];
        if (!n) continue;
        int64_t lev = ((int64_t)1 << n) - 1;
        int64_t q = ((S[b][c][sb] + ((int64_t)1 << (sf[c][sb] + 17))) * lev) >> (sf[c][sb] + 18);
        if (q < 0) q = 0;
        if (q > lev - 1) q = lev - 1;
        pon(&w, (uint32_t)q, n);
    }
    while (w.bit & 7) pon(&w, 0, 1);
    if (w.mal || w.bit / 8 != tam) return -1;
    /* CRC sobre el byte 1, el bitpool y los bits de junta y factores de escala */
    uint8_t c8 = crc_bits(0x0F, out + 1, 16);
    uint8_t tmp[16]; uint32_t nb2 = fin - ini;
    for (uint32_t i = 0; i < (nb2 + 7) / 8 && i < sizeof tmp; i++) tmp[i] = out[ini / 8 + i];
    c8 = crc_bits(c8, tmp, nb2);
    out[3] = c8;
    return (int)tam;
}
