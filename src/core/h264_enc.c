/* SOMA_616_GRABACION_HD: codificador H.264 (ver h264_enc.h). Las referencias entre corchetes son apartados de la norma
 * ITU-T H.264. La reconstruccion sigue al pie de la letra lo que hace el decodificador (8.5), asi que lo que guarda el
 * codificador como referencia es exactamente lo que vera quien lo reproduzca (la prueba lo compara con ffmpeg). */
#include "h264_enc.h"
#include "h264_tablas.inc"

#define QMIN 16
#define QMAX 40

struct h264e {
    uint32_t w, h, mbw, mbh, yw, yh, cw, ch;   /* pixeles; macrobloques; planos (alineados a 16 / 8) */
    int qp, qpc;                               /* luma y croma */
    uint32_t clave, n, frame_num, idr_id;
    uint8_t *Y, *U, *V;                        /* reconstruccion (la referencia de la trama siguiente) */
    uint32_t *prev;                            /* la trama anterior tal y como llego (RGB) */
    uint8_t *tc;                               /* por macrobloque: 16 luma (raster 4x4) + 4 Cb + 4 Cr = TotalCoeff de cada bloque */
    uint8_t *rbsp; uint32_t rbsp_cap;          /* la trama sin escapar */
    uint32_t cod, salt;
    int primero;
    /* SOMA_869_GRABAR_NUCLEOS: la trama en varios cortes (slices) por franjas de filas de macrobloques, que se codifican a la vez */
    uint32_t ncortes, corte_cap;               /* cortes (1..H264E_CORTES_MAX) y bytes de rbsp de cada uno */
    h264e_reparte reparte; void *reparte_ctx;  /* quien los reparte entre nucleos (0 = uno detras de otro) */
};

/* ---------------------------------------------------------------- bits [7.2] */
struct bw { uint8_t *p; uint32_t cap, n; uint64_t acc; int nb; int lleno; };
static void bw_put(struct bw *b, uint32_t v, int n)
{
    if (n <= 0) return;
    b->acc = (b->acc << n) | (v & (n >= 32 ? 0xFFFFFFFFu : ((1u << n) - 1u))); b->nb += n;
    while (b->nb >= 8) { b->nb -= 8; if (b->n < b->cap) b->p[b->n++] = (uint8_t)(b->acc >> b->nb); else b->lleno = 1; }
}
static void bw_ue(struct bw *b, uint32_t v)
{
    uint32_t x = v + 1; int l = 0; while ((x >> l) > 1) l++;
    bw_put(b, 0, l); bw_put(b, x, l + 1);
}
static void bw_se(struct bw *b, int32_t v) { bw_ue(b, v > 0 ? (uint32_t)(2 * v - 1) : (uint32_t)(-2 * v)); }
static void bw_fin(struct bw *b) { bw_put(b, 1, 1); if (b->nb) bw_put(b, 0, 8 - b->nb); }   /* rbsp_trailing_bits */

/* NAL: cabecera + RBSP con los bytes de escape (emulation_prevention_three_byte) [7.4.1] */
static int32_t nal(uint8_t *o, uint32_t cap, int anexo_b, int ref, int tipo, const uint8_t *r, uint32_t n)
{
    uint32_t p = 4;
    if (cap < 5) return -1;
    o[p++] = (uint8_t)((ref << 5) | tipo);
    uint32_t ceros = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (ceros >= 2 && r[i] <= 3) { if (p >= cap) return -1; o[p++] = 3; ceros = 0; }
        if (p >= cap) return -1;
        o[p++] = r[i]; ceros = r[i] ? 0 : ceros + 1;
    }
    uint32_t l = p - 4;
    if (anexo_b) { o[0] = 0; o[1] = 0; o[2] = 0; o[3] = 1; }
    else { o[0] = (uint8_t)(l >> 24); o[1] = (uint8_t)(l >> 16); o[2] = (uint8_t)(l >> 8); o[3] = (uint8_t)l; }
    return (int32_t)p;
}

/* ---------------------------------------------------------------- SPS y PPS [7.3.2.1, 7.3.2.2, E.1] */
static uint32_t sps_rbsp(const struct h264e *e, uint8_t *o, uint32_t cap)
{
    struct bw b = { o, cap, 0, 0, 0, 0 };
    uint32_t fs = e->mbw * e->mbh;
    int nivel = fs <= 1620 ? 31 : fs <= 8192 ? 40 : fs <= 22080 ? 50 : 51;
    bw_put(&b, 66, 8);                 /* profile_idc: Baseline */
    bw_put(&b, 0xC0, 8);               /* constraint_set0 y set1: Baseline restringido */
    bw_put(&b, (uint32_t)nivel, 8);
    bw_ue(&b, 0);                      /* seq_parameter_set_id */
    bw_ue(&b, 12);                     /* log2_max_frame_num_minus4: frame_num de 16 bits */
    bw_ue(&b, 2);                      /* pic_order_cnt_type 2: el orden es el de decodificacion */
    bw_ue(&b, 1);                      /* max_num_ref_frames */
    bw_put(&b, 0, 1);                  /* gaps_in_frame_num_value_allowed_flag */
    bw_ue(&b, e->mbw - 1); bw_ue(&b, e->mbh - 1);
    bw_put(&b, 1, 1);                  /* frame_mbs_only_flag */
    bw_put(&b, 1, 1);                  /* direct_8x8_inference_flag */
    uint32_t cr = (e->yw - e->w) / 2, cb = (e->yh - e->h) / 2;
    bw_put(&b, (cr || cb) ? 1 : 0, 1); /* frame_cropping_flag (1080 = 1088 - 8) */
    if (cr || cb) { bw_ue(&b, 0); bw_ue(&b, cr); bw_ue(&b, 0); bw_ue(&b, cb); }
    bw_put(&b, 1, 1);                  /* vui_parameters_present_flag */
    bw_put(&b, 0, 1);                  /* aspect_ratio_info_present_flag */
    bw_put(&b, 0, 1);                  /* overscan_info_present_flag */
    bw_put(&b, 1, 1);                  /* video_signal_type_present_flag */
    bw_put(&b, 5, 3);                  /* video_format: sin especificar */
    bw_put(&b, 0, 1);                  /* video_full_range_flag: rango limitado */
    bw_put(&b, 1, 1);                  /* colour_description_present_flag */
    bw_put(&b, 1, 8); bw_put(&b, 1, 8); bw_put(&b, 1, 8);   /* BT.709: primarios, transferencia y matriz */
    bw_put(&b, 0, 1);                  /* chroma_loc_info_present_flag */
    bw_put(&b, 0, 1);                  /* timing_info_present_flag (los tiempos van en el MP4) */
    bw_put(&b, 0, 1); bw_put(&b, 0, 1);/* nal_hrd, vcl_hrd */
    bw_put(&b, 0, 1);                  /* pic_struct_present_flag */
    bw_put(&b, 1, 1);                  /* bitstream_restriction_flag: sin tramas B ni reordenacion */
    bw_put(&b, 1, 1);                  /* motion_vectors_over_pic_boundaries_flag */
    bw_ue(&b, 0); bw_ue(&b, 0);        /* max_bytes_per_pic_denom, max_bits_per_mb_denom */
    bw_ue(&b, 16); bw_ue(&b, 16);      /* log2_max_mv_length_horizontal/vertical */
    bw_ue(&b, 0);                      /* max_num_reorder_frames */
    bw_ue(&b, 1);                      /* max_dec_frame_buffering */
    bw_fin(&b);
    return b.n;
}
static uint32_t pps_rbsp(const struct h264e *e, uint8_t *o, uint32_t cap)
{
    struct bw b = { o, cap, 0, 0, 0, 0 };
    bw_ue(&b, 0); bw_ue(&b, 0);        /* pic_parameter_set_id, seq_parameter_set_id */
    bw_put(&b, 0, 1);                  /* entropy_coding_mode_flag: CAVLC */
    bw_put(&b, 0, 1);                  /* bottom_field_pic_order_in_frame_present_flag */
    bw_ue(&b, 0);                      /* num_slice_groups_minus1 */
    bw_ue(&b, 0); bw_ue(&b, 0);        /* num_ref_idx_l0/l1_default_active_minus1 */
    bw_put(&b, 0, 1); bw_put(&b, 0, 2);/* weighted_pred_flag, weighted_bipred_idc */
    bw_se(&b, e->qp - 26);             /* pic_init_qp_minus26 */
    bw_se(&b, 0);                      /* pic_init_qs_minus26 */
    bw_se(&b, 0);                      /* chroma_qp_index_offset */
    bw_put(&b, 1, 1);                  /* deblocking_filter_control_present_flag (se apaga en cada corte) */
    bw_put(&b, 0, 1);                  /* constrained_intra_pred_flag */
    bw_put(&b, 0, 1);                  /* redundant_pic_cnt_present_flag */
    bw_fin(&b);
    return b.n;
}
uint32_t h264e_sps(struct h264e *e, uint8_t *o, uint32_t cap)
{
    uint8_t r[64], t[96]; uint32_t n = sps_rbsp(e, r, sizeof r);
    int32_t m = nal(t, sizeof t, 0, 3, 7, r, n); if (m < 4 || (uint32_t)m - 4 > cap) return 0;
    for (int32_t i = 4; i < m; i++) o[i - 4] = t[i];
    return (uint32_t)m - 4;
}
uint32_t h264e_pps(struct h264e *e, uint8_t *o, uint32_t cap)
{
    uint8_t r[32], t[48]; uint32_t n = pps_rbsp(e, r, sizeof r);
    int32_t m = nal(t, sizeof t, 0, 3, 8, r, n); if (m < 4 || (uint32_t)m - 4 > cap) return 0;
    for (int32_t i = 4; i < m; i++) o[i - 4] = t[i];
    return (uint32_t)m - 4;
}

/* ---------------------------------------------------------------- memoria */
static uint64_t al16(uint64_t x) { return (x + 15u) & ~15ull; }
uint32_t h264e_max_trama(uint32_t w, uint32_t h)
{
    uint64_t mbs = (uint64_t)((w + 15) / 16) * ((h + 15) / 16);
    uint64_t t = mbs * 800u + 4096u;            /* con qp >= 16 un macrobloque no pasa de unos 600 bytes */
    return t > 0x7FFFFFFFu ? 0x7FFFFFFFu : (uint32_t)t;
}
uint64_t h264e_tam(uint32_t w, uint32_t h)
{
    uint64_t yw = (w + 15u) & ~15u, yh = (h + 15u) & ~15u, mbs = (yw / 16) * (yh / 16);
    return al16(sizeof(struct h264e)) + al16(yw * yh) + 2 * al16(yw * yh / 4) + al16((uint64_t)w * h * 4u) + al16(mbs * 24u)
         + al16(h264e_max_trama(w, h) + (uint64_t)H264E_CORTES_MAX * ((yw / 16) * 800u + 4096u));   /* SOMA_869: hasta H264E_CORTES_MAX cortes */
}
static int croma_qp(int q)
{
    static const uint8_t t[22] = { 29, 30, 31, 32, 32, 33, 34, 34, 35, 35, 36, 36, 37, 37, 37, 38, 38, 38, 39, 39, 39, 39 };
    return q < 30 ? q : t[q - 30];               /* tabla 8-15 */
}
struct h264e *h264e_init(void *mem, uint32_t w, uint32_t h, int qp, uint32_t clave)
{
    if (!mem || w < 16 || h < 16 || w > 8192 || h > 8192) return 0;
    uint8_t *m = (uint8_t *)mem;
    struct h264e *e = (struct h264e *)m; m += al16(sizeof *e);
    uint32_t yw = (w + 15u) & ~15u, yh = (h + 15u) & ~15u;
    e->w = w; e->h = h; e->yw = yw; e->yh = yh; e->cw = yw / 2; e->ch = yh / 2; e->mbw = yw / 16; e->mbh = yh / 16;
    e->qp = qp < QMIN ? QMIN : qp > QMAX ? QMAX : qp; e->qpc = croma_qp(e->qp);
    e->clave = clave ? clave : 1; e->n = 0; e->frame_num = 0; e->idr_id = 0; e->primero = 1;
    e->Y = m; m += al16((uint64_t)yw * yh);
    e->U = m; m += al16((uint64_t)yw * yh / 4);
    e->V = m; m += al16((uint64_t)yw * yh / 4);
    e->prev = (uint32_t *)m; m += al16((uint64_t)w * h * 4u);
    e->tc = m; m += al16((uint64_t)e->mbw * e->mbh * 24u);
    e->rbsp = m; e->rbsp_cap = h264e_max_trama(w, h) + H264E_CORTES_MAX * (e->mbw * 800u + 4096u);
    e->cod = e->salt = 0;
    e->ncortes = 1; e->corte_cap = e->rbsp_cap; e->reparte = 0; e->reparte_ctx = 0;
    return e;
}
/* SOMA_869_GRABAR_NUCLEOS */
void h264e_cortes(struct h264e *e, uint32_t n, h264e_reparte reparte, void *ctx)
{
    if (n < 1) n = 1;
    if (n > H264E_CORTES_MAX) n = H264E_CORTES_MAX;
    if (n > e->mbh) n = e->mbh;
    e->ncortes = n; e->reparte = reparte; e->reparte_ctx = ctx;
    uint32_t filas = (e->mbh + n - 1) / n;                 /* las filas del corte mas grande */
    e->corte_cap = filas * e->mbw * 800u + 4096u;          /* cabe: n * corte_cap <= rbsp_cap (ver h264e_tam) */
    if ((uint64_t)e->corte_cap * n > e->rbsp_cap) e->corte_cap = e->rbsp_cap / n;
}
void h264e_recon(struct h264e *e, const uint8_t **y, const uint8_t **u, const uint8_t **v, uint32_t *aw, uint32_t *ah)
{ *y = e->Y; *u = e->U; *v = e->V; *aw = e->yw; *ah = e->yh; }
void h264e_estad(struct h264e *e, uint32_t *c, uint32_t *s) { *c = e->cod; *s = e->salt; }

/* ---------------------------------------------------------------- transformada y cuantificacion [8.5.6, 8.5.12] */
static const uint8_t zz[16] = { 0, 1, 4, 8, 5, 2, 3, 6, 9, 12, 13, 10, 7, 11, 14, 15 };   /* zigzag de trama (raster fila*4+col) */
static const int32_t MF[6][3] = { { 13107, 5243, 8066 }, { 11916, 4660, 7490 }, { 10082, 4194, 6554 },
                                  { 9362, 3647, 5825 }, { 8192, 3355, 5243 }, { 7282, 2893, 4559 } };
static const int32_t VS[6][3] = { { 10, 16, 13 }, { 11, 18, 14 }, { 13, 20, 16 }, { 14, 23, 18 }, { 16, 25, 20 }, { 18, 29, 23 } };
static int clase(int i) { int f = i >> 2, c = i & 3; return (!(f & 1) && !(c & 1)) ? 0 : ((f & 1) && (c & 1)) ? 1 : 2; }

static void fwd4(const int32_t *x, int32_t *y)       /* x, y: 4x4 raster */
{
    int32_t t[16];
    for (int i = 0; i < 4; i++) {
        const int32_t *r = x + 4 * i;
        int32_t s03 = r[0] + r[3], d03 = r[0] - r[3], s12 = r[1] + r[2], d12 = r[1] - r[2];
        t[4 * i + 0] = s03 + s12; t[4 * i + 1] = 2 * d03 + d12; t[4 * i + 2] = s03 - s12; t[4 * i + 3] = d03 - 2 * d12;
    }
    for (int j = 0; j < 4; j++) {
        int32_t s03 = t[j] + t[12 + j], d03 = t[j] - t[12 + j], s12 = t[4 + j] + t[8 + j], d12 = t[4 + j] - t[8 + j];
        y[j] = s03 + s12; y[4 + j] = 2 * d03 + d12; y[8 + j] = s03 - s12; y[12 + j] = d03 - 2 * d12;
    }
}
static void inv4(const int32_t *d, int32_t *r)       /* 8.5.12.2: filas, columnas y (x + 32) >> 6 */
{
    int32_t f[16];
    for (int i = 0; i < 4; i++) {
        const int32_t *a = d + 4 * i;
        int32_t e0 = a[0] + a[2], e1 = a[0] - a[2], e2 = (a[1] >> 1) - a[3], e3 = a[1] + (a[3] >> 1);
        f[4 * i + 0] = e0 + e3; f[4 * i + 1] = e1 + e2; f[4 * i + 2] = e1 - e2; f[4 * i + 3] = e0 - e3;
    }
    for (int j = 0; j < 4; j++) {
        int32_t e0 = f[j] + f[8 + j], e1 = f[j] - f[8 + j], e2 = (f[4 + j] >> 1) - f[12 + j], e3 = f[4 + j] + (f[12 + j] >> 1);
        r[j] = (e0 + e3 + 32) >> 6; r[4 + j] = (e1 + e2 + 32) >> 6; r[8 + j] = (e1 - e2 + 32) >> 6; r[12 + j] = (e0 - e3 + 32) >> 6;
    }
}
static int32_t cuant(int32_t w, int32_t mf, int qb, int32_t f)
{
    int32_t a = w < 0 ? -w : w; int32_t l = (int32_t)(((int64_t)a * mf + f) >> qb);
    if (l > 2047) l = 2047;                       /* sin el escape largo de level_prefix (no hace falta con qp >= 16) */
    return w < 0 ? -l : l;
}
/* cuantifica los 16 coeficientes de un bloque (desde `desde`: 1 si el DC va aparte) y deja los niveles en lv (raster) */
static int cuant4(const int32_t *c, int32_t *lv, int qp, int intra, int desde)
{
    int qb = 15 + qp / 6; int32_t f = (1 << qb) / (intra ? 3 : 6); int nz = 0;
    for (int i = 0; i < 16; i++) {
        if (i < desde) { lv[i] = 0; continue; }
        lv[i] = cuant(c[i], MF[qp % 6][clase(i)], qb, f); nz |= lv[i] != 0;
    }
    return nz;
}
static void decuant4(const int32_t *lv, int32_t *d, int qp)   /* 8.5.12.1 con matrices planas: c * v << (qp / 6) */
{
    for (int i = 0; i < 16; i++) d[i] = (lv[i] * VS[qp % 6][clase(i)]) << (qp / 6);
}
static void hada4(const int32_t *x, int32_t *y)    /* 4x4 Hadamard (sin escala) */
{
    int32_t t[16];
    for (int i = 0; i < 4; i++) {
        const int32_t *r = x + 4 * i;
        int32_t a = r[0] + r[1], b = r[2] + r[3], c = r[0] - r[1], d = r[2] - r[3];   /* filas de la matriz: 1111, 11-1-1, 1-1-11, 1-11-1 */
        t[4 * i + 0] = a + b; t[4 * i + 1] = a - b; t[4 * i + 2] = c - d; t[4 * i + 3] = c + d;
    }
    for (int j = 0; j < 4; j++) {
        int32_t a = t[j] + t[4 + j], b = t[8 + j] + t[12 + j], c = t[j] - t[4 + j], d = t[8 + j] - t[12 + j];
        y[j] = a + b; y[4 + j] = a - b; y[8 + j] = c - d; y[12 + j] = c + d;
    }
}

/* ---------------------------------------------------------------- CAVLC [9.2] */
static void residuo(struct bw *b, const int32_t *coef, int n, int nC)   /* coef: n coeficientes ya en orden de exploracion */
{
    int32_t lv[16]; int run[16]; int tot = 0, ult = -1;
    for (int i = 0; i < n; i++) if (coef[i]) ult = i;
    /* de la frecuencia mas alta a la mas baja; run[k] = ceros entre el coeficiente k y el siguiente (de frecuencia mas baja) */
    {   int r = 0;
        for (int i = ult; i >= 0; i--) {
            if (coef[i]) { if (tot) run[tot - 1] = r; lv[tot++] = coef[i]; r = 0; } else r++;
        }
        if (tot) run[tot - 1] = r;                 /* los de debajo del ultimo: no se escriben */
    }
    int t1 = 0;
    for (int i = 0; i < tot && i < 3; i++) { if (lv[i] == 1 || lv[i] == -1) t1++; else break; }
    /* coeff_token */
    if (nC < 0) bw_put(b, h264_cdc_ct_bits[4 * tot + t1], h264_cdc_ct_len[4 * tot + t1]);
    else { int t = nC < 2 ? 0 : nC < 4 ? 1 : nC < 8 ? 2 : 3; bw_put(b, h264_ct_bits[t][4 * tot + t1], h264_ct_len[t][4 * tot + t1]); }
    if (!tot) return;
    for (int i = 0; i < t1; i++) bw_put(b, lv[i] < 0 ? 1u : 0u, 1);
    int sl = (tot > 10 && t1 < 3) ? 1 : 0;
    for (int i = t1; i < tot; i++) {
        int32_t l = lv[i];
        int32_t code = l > 0 ? 2 * l - 2 : -2 * l - 1;
        if (i == t1 && t1 < 3) code -= 2;
        if (sl == 0) {
            if (code < 14) { bw_put(b, 0, code); bw_put(b, 1, 1); }
            else if (code < 30) { bw_put(b, 0, 14); bw_put(b, 1, 1); bw_put(b, (uint32_t)(code - 14), 4); }
            else { bw_put(b, 0, 15); bw_put(b, 1, 1); bw_put(b, (uint32_t)(code - 30), 12); }
        } else {
            if (code < (15 << sl)) { int p = code >> sl; bw_put(b, 0, p); bw_put(b, 1, 1); bw_put(b, (uint32_t)(code & ((1 << sl) - 1)), sl); }
            else { bw_put(b, 0, 15); bw_put(b, 1, 1); bw_put(b, (uint32_t)(code - (15 << sl)), 12); }
        }
        if (sl == 0) sl = 1;
        int32_t a = l < 0 ? -l : l;
        if (a > (3 << (sl - 1)) && sl < 6) sl++;
    }
    int tz = ult + 1 - tot;                        /* ceros por debajo del ultimo */
    if (tot < n) {
        if (nC < 0) bw_put(b, h264_cdc_tz_bits[tot - 1][tz], h264_cdc_tz_len[tot - 1][tz]);
        else bw_put(b, h264_tz_bits[tot - 1][tz], h264_tz_len[tot - 1][tz]);
    }
    int zl = tz;
    for (int i = 0; i < tot - 1 && zl > 0; i++) {
        int r = run[i]; int t = zl > 7 ? 6 : zl - 1;
        bw_put(b, h264_run_bits[t][r], h264_run_len[t][r]);
        zl -= r;
    }
}

/* ---------------------------------------------------------------- un macrobloque */
static uint8_t clip8(int32_t v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

/* RGB -> YUV del macrobloque (bordes repetidos) */
static void mb_yuv(const struct h264e *e, const uint32_t *rgb, uint32_t st, uint32_t mx, uint32_t my, uint8_t *y, uint8_t *u, uint8_t *v)
{
    int32_t R[16][16], G[16][16], B[16][16];
    for (int j = 0; j < 16; j++) {
        uint32_t py = my * 16 + (uint32_t)j; if (py >= e->h) py = e->h - 1;
        const uint32_t *f = rgb + (uint64_t)py * st;
        for (int i = 0; i < 16; i++) {
            uint32_t px = mx * 16 + (uint32_t)i; if (px >= e->w) px = e->w - 1;
            uint32_t c = f[px]; int32_t r = (int32_t)((c >> 16) & 255), g = (int32_t)((c >> 8) & 255), b = (int32_t)(c & 255);
            R[j][i] = r; G[j][i] = g; B[j][i] = b;
            y[j * 16 + i] = (uint8_t)(16 + ((47 * r + 157 * g + 16 * b + 128) >> 8));
        }
    }
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) {
        int32_t r = R[2 * j][2 * i] + R[2 * j][2 * i + 1] + R[2 * j + 1][2 * i] + R[2 * j + 1][2 * i + 1];
        int32_t g = G[2 * j][2 * i] + G[2 * j][2 * i + 1] + G[2 * j + 1][2 * i] + G[2 * j + 1][2 * i + 1];
        int32_t b = B[2 * j][2 * i] + B[2 * j][2 * i + 1] + B[2 * j + 1][2 * i] + B[2 * j + 1][2 * i + 1];
        u[j * 8 + i] = clip8(128 + ((-26 * r - 87 * g + 112 * b + 512) >> 10));
        v[j * 8 + i] = clip8(128 + ((112 * r - 102 * g - 10 * b + 512) >> 10));
    }
}

/* nC de un bloque [9.2.1]: a = izquierdo, b = de arriba (-1 = no existe) */
static int ncomb(int a, int b) { return (a >= 0 && b >= 0) ? (a + b + 1) >> 1 : a >= 0 ? a : b >= 0 ? b : 0; }
/* SOMA_869_GRABAR_NUCLEOS: f0 = la primera fila del corte; el macrobloque de arriba solo existe dentro del mismo corte */
static int nc_luma(const struct h264e *e, uint32_t f0, uint32_t mx, uint32_t my, int bx, int by)
{
    const uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u;
    int a = bx > 0 ? t[by * 4 + bx - 1] : mx > 0 ? (t - 24)[by * 4 + 3] : -1;
    int b = by > 0 ? t[(by - 1) * 4 + bx] : my > f0 ? (t - (uint64_t)e->mbw * 24u)[12 + bx] : -1;
    return ncomb(a, b);
}
static int nc_croma(const struct h264e *e, uint32_t f0, uint32_t mx, uint32_t my, int comp, int bx, int by)
{
    const uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u + 16 + comp * 4;
    int a = bx > 0 ? t[by * 2] : mx > 0 ? (t - 24)[by * 2 + 1] : -1;
    int b = by > 0 ? t[bx] : my > f0 ? (t - (uint64_t)e->mbw * 24u)[2 + bx] : -1;
    return ncomb(a, b);
}
static int cuenta(const int32_t *c, int n) { int k = 0; for (int i = 0; i < n; i++) k += c[i] != 0; return k; }

/* croma de un macrobloque (los dos planos): prediccion pr (8x8), fuente s (8x8). Calcula niveles y reconstruye en rec. */
struct croma_mb { int32_t dc[2][4], ac[2][4][16]; int cbp; };
static void croma_cod(int qpc, int intra, const uint8_t *s0, const uint8_t *s1, const uint8_t *p0, const uint8_t *p1, struct croma_mb *C)
{
    const uint8_t *S[2] = { s0, s1 }, *P[2] = { p0, p1 };
    int dc_nz = 0, ac_nz = 0;
    int qb = 15 + qpc / 6; int32_t f = (1 << qb) / (intra ? 3 : 6);
    for (int c = 0; c < 2; c++) {
        int32_t W[4][16], dcw[4];
        for (int k = 0; k < 4; k++) {
            int bx = k & 1, by = k >> 1; int32_t x[16];
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int o = (by * 4 + j) * 8 + bx * 4 + i; x[j * 4 + i] = (int32_t)S[c][o] - (int32_t)P[c][o]; }
            fwd4(x, W[k]); dcw[k] = W[k][0];
            int32_t lv[16]; ac_nz |= cuant4(W[k], lv, qpc, intra, 1);
            for (int i = 0; i < 16; i++) C->ac[c][k][i] = lv[zz[i]];   /* en orden de exploracion; [0] (DC) sin usar */
        }
        int32_t y0 = dcw[0] + dcw[1] + dcw[2] + dcw[3], y1 = dcw[0] - dcw[1] + dcw[2] - dcw[3];
        int32_t y2 = dcw[0] + dcw[1] - dcw[2] - dcw[3], y3 = dcw[0] - dcw[1] - dcw[2] + dcw[3];
        int32_t yy[4] = { y0, y1, y2, y3 };
        for (int k = 0; k < 4; k++) { C->dc[c][k] = cuant(yy[k], MF[qpc % 6][0], qb + 1, 2 * f); dc_nz |= C->dc[c][k] != 0; }
    }
    C->cbp = ac_nz ? 2 : dc_nz ? 1 : 0;
    if (C->cbp < 2) for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) for (int i = 0; i < 16; i++) C->ac[c][k][i] = 0;
    if (C->cbp < 1) for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) C->dc[c][k] = 0;
}
static void croma_rec(int qpc, const struct croma_mb *C, const uint8_t *p0, const uint8_t *p1, uint8_t *r0, uint32_t rs, uint8_t *r1)
{
    const uint8_t *P[2] = { p0, p1 }; uint8_t *R[2] = { r0, r1 };
    for (int c = 0; c < 2; c++) {
        const int32_t *k = C->dc[c];
        int32_t f[4] = { k[0] + k[1] + k[2] + k[3], k[0] - k[1] + k[2] - k[3], k[0] + k[1] - k[2] - k[3], k[0] - k[1] - k[2] + k[3] };
        int32_t ls = 16 * VS[qpc % 6][0];
        for (int b = 0; b < 4; b++) {
            int32_t lv[16], d[16], r[16];
            for (int i = 0; i < 16; i++) lv[zz[i]] = i ? C->ac[c][b][i] : 0;
            decuant4(lv, d, qpc);
            d[0] = ((f[b] * ls) << (qpc / 6)) >> 5;          /* 8.5.11.2 */
            inv4(d, r);
            int bx = b & 1, by = b >> 1;
            for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
                int o = (by * 4 + j) * 8 + bx * 4 + i;
                R[c][(uint32_t)(by * 4 + j) * rs + (uint32_t)(bx * 4 + i)] = clip8((int32_t)P[c][o] + r[j * 4 + i]);
            }
        }
    }
}
static void croma_escribe(struct h264e *e, struct bw *b, uint32_t f0, uint32_t mx, uint32_t my, const struct croma_mb *C)
{
    uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u + 16;
    for (int i = 0; i < 8; i++) t[i] = 0;
    if (C->cbp >= 1) for (int c = 0; c < 2; c++) residuo(b, C->dc[c], 4, -1);
    if (C->cbp == 2)
        for (int c = 0; c < 2; c++) for (int k = 0; k < 4; k++) {
            int nC = nc_croma(e, f0, mx, my, c, k & 1, k >> 1);
            residuo(b, C->ac[c][k] + 1, 15, nC);
            t[c * 4 + k] = (uint8_t)cuenta(C->ac[c][k] + 1, 15);
        }
}

/* prediccion de croma DC [8.3.4.1-3] sobre la reconstruccion; pr: 8x8 */
static void pred_croma_dc(const uint8_t *P, uint32_t st, int arriba, int izq, uint8_t *pr)
{
    for (int b = 0; b < 4; b++) {
        int xo = (b & 1) * 4, yo = (b >> 1) * 4; int32_t sa = 0, si = 0;
        if (arriba) for (int i = 0; i < 4; i++) sa += P[-(int64_t)st + xo + i];
        if (izq) for (int j = 0; j < 4; j++) si += P[(int64_t)(yo + j) * (int64_t)st - 1];   /* la columna -1 del macrobloque */
        int32_t v;
        if ((xo == 0 && yo == 0) || (xo > 0 && yo > 0)) v = (arriba && izq) ? (sa + si + 4) >> 3 : izq ? (si + 2) >> 2 : arriba ? (sa + 2) >> 2 : 128;
        else if (xo > 0) v = arriba ? (sa + 2) >> 2 : izq ? (si + 2) >> 2 : 128;
        else v = izq ? (si + 2) >> 2 : arriba ? (sa + 2) >> 2 : 128;
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) pr[(yo + j) * 8 + xo + i] = (uint8_t)v;
    }
}

/* macrobloque intra 16x16 (en cortes I y P) */
static void mb_intra(struct h264e *e, struct bw *b, int en_p, uint32_t f0, uint32_t mx, uint32_t my, const uint8_t *sy, const uint8_t *su, const uint8_t *sv)
{
    uint8_t *Y = e->Y + (uint64_t)my * 16 * e->yw + mx * 16;
    uint8_t *U = e->U + (uint64_t)my * 8 * e->cw + mx * 8, *V = e->V + (uint64_t)my * 8 * e->cw + mx * 8;
    int arriba = my > f0, izq = mx > 0;                 /* SOMA_869: lo de arriba, solo si es del mismo corte */
    /* prediccion de luma: vertical (0), horizontal (1) o DC (2), la que menos se aparte */
    uint8_t pr[3][256]; int ok[3] = { arriba, izq, 1 }; uint32_t mejor = 0xFFFFFFFFu; int modo = 2;
    if (arriba) for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) pr[0][j * 16 + i] = Y[-(int64_t)e->yw + i];
    if (izq) for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) pr[1][j * 16 + i] = Y[(int64_t)j * (int64_t)e->yw - 1];
    {
        int32_t sa = 0, si = 0, v;
        if (arriba) for (int i = 0; i < 16; i++) sa += Y[-(int64_t)e->yw + i];
        if (izq) for (int j = 0; j < 16; j++) si += Y[(int64_t)j * (int64_t)e->yw - 1];
        v = (arriba && izq) ? (sa + si + 16) >> 5 : izq ? (si + 8) >> 4 : arriba ? (sa + 8) >> 4 : 128;
        for (int i = 0; i < 256; i++) pr[2][i] = (uint8_t)v;
    }
    for (int m = 0; m < 3; m++) {
        if (!ok[m]) continue;
        uint32_t s = 0; for (int i = 0; i < 256; i++) { int32_t d = (int32_t)sy[i] - pr[m][i]; s += (uint32_t)(d < 0 ? -d : d); }
        if (s < mejor) { mejor = s; modo = m; }
    }
    const uint8_t *p = pr[modo];
    int qp = e->qp;
    int32_t W[16][16], dcw[16], ac[16][16]; int ac_nz = 0;
    for (int k = 0; k < 16; k++) {                 /* k: raster de bloques 4x4 (by*4+bx) */
        int bx = k & 3, by = k >> 2; int32_t x[16];
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int o = (by * 4 + j) * 16 + bx * 4 + i; x[j * 4 + i] = (int32_t)sy[o] - (int32_t)p[o]; }
        fwd4(x, W[k]); dcw[k] = W[k][0];
        int32_t lv[16]; ac_nz |= cuant4(W[k], lv, qp, 1, 1);
        for (int i = 0; i < 16; i++) ac[k][i] = lv[zz[i]];
    }
    int32_t hd[16], dcl[16], dcz[16];
    hada4(dcw, hd);
    { int qb = 15 + qp / 6; int32_t f = (1 << qb) / 3; for (int i = 0; i < 16; i++) dcl[i] = cuant(hd[i] >> 1, MF[qp % 6][0], qb + 1, 2 * f); }
    for (int i = 0; i < 16; i++) dcz[i] = dcl[zz[i]];
    int cbpl = ac_nz ? 15 : 0;
    if (!cbpl) for (int k = 0; k < 16; k++) for (int i = 0; i < 16; i++) ac[k][i] = 0;
    /* croma */
    uint8_t pc0[64], pc1[64]; struct croma_mb C;
    pred_croma_dc(U, e->cw, arriba, izq, pc0); pred_croma_dc(V, e->cw, arriba, izq, pc1);
    croma_cod(e->qpc, 1, su, sv, pc0, pc1, &C);
    /* sintaxis [7.3.5] */
    bw_ue(b, (uint32_t)((en_p ? 5 : 0) + 1 + modo + 4 * C.cbp + (cbpl ? 12 : 0)));
    bw_ue(b, 0);                                   /* intra_chroma_pred_mode: DC */
    bw_se(b, 0);                                   /* mb_qp_delta */
    uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u;
    residuo(b, dcz, 16, nc_luma(e, f0, mx, my, 0, 0));
    for (int i = 0; i < 16; i++) t[i] = 0;
    if (cbpl)
        for (int i8 = 0; i8 < 4; i8++) for (int i4 = 0; i4 < 4; i4++) {
            int bx = (i8 & 1) * 2 + (i4 & 1), by = (i8 >> 1) * 2 + (i4 >> 1);
            int nC = nc_luma(e, f0, mx, my, bx, by);
            residuo(b, ac[by * 4 + bx] + 1, 15, nC);
            t[by * 4 + bx] = (uint8_t)cuenta(ac[by * 4 + bx] + 1, 15);
        }
    croma_escribe(e, b, f0, mx, my, &C);
    /* reconstruccion [8.5.2] */
    int32_t c4[16], f4[16], dcy[16];
    for (int i = 0; i < 16; i++) c4[i] = dcl[i];   /* raster */
    hada4(c4, f4);
    int32_t ls = 16 * VS[qp % 6][0];
    for (int i = 0; i < 16; i++) dcy[i] = qp >= 36 ? (f4[i] * ls) << (qp / 6 - 6) : (f4[i] * ls + (1 << (5 - qp / 6))) >> (6 - qp / 6);
    for (int k = 0; k < 16; k++) {
        int bx = k & 3, by = k >> 2; int32_t lv[16], d[16], r[16];
        for (int i = 0; i < 16; i++) lv[zz[i]] = i ? ac[k][i] : 0;
        decuant4(lv, d, qp); d[0] = dcy[k]; inv4(d, r);
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            int o = (by * 4 + j) * 16 + bx * 4 + i;
            Y[(uint64_t)(by * 4 + j) * e->yw + (uint64_t)(bx * 4 + i)] = clip8((int32_t)p[o] + r[j * 4 + i]);
        }
    }
    croma_rec(e->qpc, &C, pc0, pc1, U, e->cw, V);
}

/* macrobloque P 16x16 con movimiento cero; 0 si todo queda en cero (entonces se salta: la referencia ya es la imagen) */
static int mb_inter(struct h264e *e, struct bw *b, uint32_t *salto, uint32_t f0, uint32_t mx, uint32_t my, const uint8_t *sy, const uint8_t *su, const uint8_t *sv)
{
    uint8_t *Y = e->Y + (uint64_t)my * 16 * e->yw + mx * 16;
    uint8_t *U = e->U + (uint64_t)my * 8 * e->cw + mx * 8, *V = e->V + (uint64_t)my * 8 * e->cw + mx * 8;
    uint8_t py[256], pu[64], pv[64];
    for (int j = 0; j < 16; j++) for (int i = 0; i < 16; i++) py[j * 16 + i] = Y[(uint64_t)j * e->yw + i];
    for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) { pu[j * 8 + i] = U[(uint64_t)j * e->cw + i]; pv[j * 8 + i] = V[(uint64_t)j * e->cw + i]; }
    int qp = e->qp; int32_t lvz[16][16]; int cbpl = 0;
    for (int k = 0; k < 16; k++) {
        int bx = k & 3, by = k >> 2; int32_t x[16], W[16], lv[16];
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) { int o = (by * 4 + j) * 16 + bx * 4 + i; x[j * 4 + i] = (int32_t)sy[o] - (int32_t)py[o]; }
        fwd4(x, W);
        if (cuant4(W, lv, qp, 0, 0)) cbpl |= 1 << ((by >> 1) * 2 + (bx >> 1));
        for (int i = 0; i < 16; i++) lvz[k][i] = lv[zz[i]];
    }
    struct croma_mb C; croma_cod(e->qpc, 0, su, sv, pu, pv, &C);
    uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u;
    if (!cbpl && !C.cbp) { for (int i = 0; i < 24; i++) t[i] = 0; (*salto)++; return 0; }
    /* sintaxis */
    bw_ue(b, *salto); *salto = 0;                  /* mb_skip_run */
    bw_ue(b, 0);                                   /* mb_type P_L0_16x16 */
    bw_se(b, 0); bw_se(b, 0);                      /* mvd_l0 (el predictor tambien es cero: todo el movimiento es cero) */
    int cbp = cbpl | (C.cbp << 4), code = 0;
    for (int i = 0; i < 48; i++) if (h264_golomb_cbp_inter[i] == cbp) { code = i; break; }
    bw_ue(b, (uint32_t)code);
    bw_se(b, 0);                                   /* mb_qp_delta (cbp > 0 aqui siempre) */
    for (int i = 0; i < 16; i++) t[i] = 0;
    for (int i8 = 0; i8 < 4; i8++) {
        if (!(cbpl & (1 << i8))) continue;
        for (int i4 = 0; i4 < 4; i4++) {
            int bx = (i8 & 1) * 2 + (i4 & 1), by = (i8 >> 1) * 2 + (i4 >> 1);
            int nC = nc_luma(e, f0, mx, my, bx, by);
            residuo(b, lvz[by * 4 + bx], 16, nC);
            t[by * 4 + bx] = (uint8_t)cuenta(lvz[by * 4 + bx], 16);
        }
    }
    croma_escribe(e, b, f0, mx, my, &C);
    /* reconstruccion */
    for (int k = 0; k < 16; k++) {
        int bx = k & 3, by = k >> 2;
        if (!(cbpl & (1 << ((by >> 1) * 2 + (bx >> 1))))) continue;
        int32_t lv[16], d[16], r[16];
        for (int i = 0; i < 16; i++) lv[zz[i]] = lvz[k][i];
        decuant4(lv, d, qp); inv4(d, r);
        for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
            int o = (by * 4 + j) * 16 + bx * 4 + i;
            Y[(uint64_t)(by * 4 + j) * e->yw + (uint64_t)(bx * 4 + i)] = clip8((int32_t)py[o] + r[j * 4 + i]);
        }
    }
    croma_rec(e->qpc, &C, pu, pv, U, e->cw, V);
    return 1;
}

/* el macrobloque no ha cambiado desde la trama anterior (RGB tal cual) */
static int mb_igual(const struct h264e *e, const uint32_t *rgb, uint32_t st, uint32_t mx, uint32_t my)
{
    uint32_t x0 = mx * 16, y0 = my * 16, w = e->w - x0 < 16 ? e->w - x0 : 16, h = e->h - y0 < 16 ? e->h - y0 : 16;
    for (uint32_t j = 0; j < h; j++) {
        const uint32_t *a = rgb + (uint64_t)(y0 + j) * st + x0, *p = e->prev + (uint64_t)(y0 + j) * e->w + x0;
        for (uint32_t i = 0; i < w; i++) if (a[i] != p[i]) return 0;
    }
    return 1;
}
static void mb_guarda(struct h264e *e, const uint32_t *rgb, uint32_t st, uint32_t mx, uint32_t my)
{
    uint32_t x0 = mx * 16, y0 = my * 16, w = e->w - x0 < 16 ? e->w - x0 : 16, h = e->h - y0 < 16 ? e->h - y0 : 16;
    for (uint32_t j = 0; j < h; j++) {
        const uint32_t *a = rgb + (uint64_t)(y0 + j) * st + x0; uint32_t *p = e->prev + (uint64_t)(y0 + j) * e->w + x0;
        for (uint32_t i = 0; i < w; i++) p[i] = a[i];
    }
}

/* SOMA_869_GRABAR_NUCLEOS: un corte = las filas de macrobloques [f0, f1), con su cabecera [7.3.3] y su propio mb_skip_run. Lo de
 * otro corte no esta "disponible" [6.4.x]: ni para la prediccion intra ni para nC. Cada macrobloque solo toca lo suyo (su sitio en
 * Y/U/V, prev y tc; el movimiento es cero), asi que los cortes se pueden codificar a la vez en nucleos distintos. */
struct h264e_trabajo {
    struct h264e *e; const uint32_t *rgb; uint32_t st; int idr;
    uint32_t n[H264E_CORTES_MAX], cod[H264E_CORTES_MAX], salt[H264E_CORTES_MAX]; int lleno[H264E_CORTES_MAX];
};
static void corte(struct h264e_trabajo *T, uint32_t k)
{
    struct h264e *e = T->e; int idr = T->idr;
    uint32_t f0 = e->mbh * k / e->ncortes, f1 = e->mbh * (k + 1) / e->ncortes;
    struct bw b = { e->rbsp + (uint64_t)k * e->corte_cap, e->corte_cap, 0, 0, 0, 0 };
    bw_ue(&b, f0 * e->mbw);                        /* first_mb_in_slice */
    bw_ue(&b, idr ? 7 : 5);                        /* slice_type: I o P (todos los cortes de la imagen iguales) */
    bw_ue(&b, 0);                                  /* pic_parameter_set_id */
    bw_put(&b, e->frame_num & 0xFFFF, 16);         /* frame_num */
    if (idr) bw_ue(&b, e->idr_id & 1);             /* idr_pic_id: distinto en dos IDR seguidas */
    if (!idr) { bw_put(&b, 0, 1); bw_put(&b, 0, 1); }   /* num_ref_idx_active_override_flag, ref_pic_list_modification_flag_l0 */
    if (idr) { bw_put(&b, 0, 1); bw_put(&b, 0, 1); }    /* no_output_of_prior_pics_flag, long_term_reference_flag */
    else bw_put(&b, 0, 1);                         /* adaptive_ref_pic_marking_mode_flag */
    bw_se(&b, 0);                                  /* slice_qp_delta */
    bw_ue(&b, 1);                                  /* disable_deblocking_filter_idc: sin filtro */
    uint8_t sy[256], su[64], sv[64]; uint32_t salto = 0, cod = 0, salt = 0;
    for (uint32_t my = f0; my < f1; my++) for (uint32_t mx = 0; mx < e->mbw; mx++) {
        if (!idr && mb_igual(e, T->rgb, T->st, mx, my)) {
            uint8_t *t = e->tc + ((uint64_t)my * e->mbw + mx) * 24u; for (int i = 0; i < 24; i++) t[i] = 0;
            salto++; salt++; continue;
        }
        mb_guarda(e, T->rgb, T->st, mx, my);       /* primero la copia: lo que se codifica es justo lo que se recuerda (la pantalla */
        mb_yuv(e, e->prev, e->w, mx, my, sy, su, sv);   /* puede cambiar mientras tanto) */
        if (idr) { mb_intra(e, &b, 0, f0, mx, my, sy, su, sv); cod++; }
        else if (mb_inter(e, &b, &salto, f0, mx, my, sy, su, sv)) cod++; else salt++;
    }
    if (!idr && salto) bw_ue(&b, salto);
    bw_fin(&b);
    T->n[k] = b.n; T->lleno[k] = b.lleno; T->cod[k] = cod; T->salt[k] = salt;
}
/* el trozo idx de n: los cortes idx, idx + n, ... (sirve con cualquier n, tambien 1) */
static void h264e_cortes_parte(int idx, int n, void *arg)
{
    struct h264e_trabajo *T = (struct h264e_trabajo *)arg;
    for (uint32_t k = (uint32_t)idx; k < T->e->ncortes; k += (uint32_t)(n > 0 ? n : 1)) corte(T, k);
}

/* ---------------------------------------------------------------- una trama */
int32_t h264e_trama(struct h264e *e, const uint32_t *rgb, uint32_t st, int forzar, int anexo_b, uint8_t *out, uint32_t cap, int *es_clave)
{
    int idr = forzar || e->primero || (e->n % e->clave) == 0;
    if (idr) { e->n = 0; e->frame_num = 0; }
    uint32_t p = 0; int32_t r;
    if (idr) {                                     /* SPS y PPS delante de cada trama clave: se puede empezar por cualquiera */
        uint8_t t[64]; uint32_t k = sps_rbsp(e, t, sizeof t);
        r = nal(out + p, cap - p, anexo_b, 3, 7, t, k); if (r < 0) return -1; p += (uint32_t)r;
        k = pps_rbsp(e, t, sizeof t);
        r = nal(out + p, cap - p, anexo_b, 3, 8, t, k); if (r < 0) return -1; p += (uint32_t)r;
    }
    /* SOMA_869_GRABAR_NUCLEOS: cada corte en su trozo de rbsp; se codifican a la vez (e->reparte) y se escriben en orden */
    struct h264e_trabajo T; T.e = e; T.rgb = rgb; T.st = st; T.idr = idr;   /* n, cod, salt y lleno los rellena cada corte */
    if (e->ncortes > 1 && e->reparte) e->reparte(h264e_cortes_parte, &T, e->reparte_ctx);
    else h264e_cortes_parte(0, 1, &T);
    e->cod = e->salt = 0;
    for (uint32_t k = 0; k < e->ncortes; k++) {
        if (T.lleno[k]) return -1;
        e->cod += T.cod[k]; e->salt += T.salt[k];
        r = nal(out + p, cap - p, anexo_b, 3, idr ? 5 : 1, e->rbsp + (uint64_t)k * e->corte_cap, T.n[k]); if (r < 0) return -1; p += (uint32_t)r;
    }
    if (idr) e->idr_id++;
    e->frame_num = (e->frame_num + 1) & 0xFFFF; e->n++; e->primero = 0;
    if (es_clave) *es_clave = idr;
    return (int32_t)p;
}
