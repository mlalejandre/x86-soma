/* SOMA_1032_VIDEO (incluido en web_medios.inc): Media Source Extensions. La pagina entrega trozos de MP4 fragmentado (YouTube, hls.js, dash.js, Twitch,
 * la BBC...) con la imagen y el sonido por separado. Aqui se desmontan en muestras, se guardan ordenadas por tiempo y, segun hacen falta, salen
 * juntas como un Matroska que no se acaba: eso ya lo sabe leer el reproductor de SOMA (vplay, en su propio proceso), que no se entera de nada mas.
 * Logica pura: memoria con kmalloc y nada de red ni de pagina. Lo que llega es de la web: todo se comprueba antes de leerlo. */
#include "../user/vplay/mp4.h"
#define MSE_BUF 4                      /* SourceBuffer por MediaSource */
#define MSE_INI 24                     /* cabeceras distintas (calidades) por pista */
#define MSE_TOPE_V (160u << 20)        /* lo que se guarda de imagen y de sonido: mas alla, QuotaExceededError */
#define MSE_TOPE_A (24u << 20)
#define MSE_HUECO 250000               /* us: por debajo de esto dos trozos se dan por seguidos */
enum { MC_AVC = 1, MC_HEVC, MC_AAC, MC_OPUS };
struct mse_bl { int refs; };                                             /* un bloque de datos; los octetos van detras */
struct mse_mu { int64_t dts, pts; struct mse_bl *b; const uint8_t *d; uint32_t n, dur; uint8_t clave, ini; };
struct mse_ini { int codec; uint8_t *cfg; uint32_t cfgn; uint32_t w, h, rate, ch; };
struct mse_pista { uint32_t id, escala, ddur, dtam, dfl; int hay, ini, nin; struct mse_ini in[MSE_INI]; struct mse_mu *m; uint32_t n, cap; uint64_t oct; int64_t fin; };
struct mse_buf { struct wb pend; struct mse_pista v, a; int64_t dur_us; int cifrado, roto; };   /* pend: lo que ha llegado y aun no esta entero */
struct mse { int id; const void *p; struct mse_buf *b[MSE_BUF]; int fin; };
static struct mse *s_mse[16]; static int s_mse_id;

static void mb_suelta(struct mse_bl *b) { if (b && --b->refs <= 0) kfree(b); }
static void mp_quita(struct mse_pista *t, uint32_t a, uint32_t b) { if (a >= b) return; for (uint32_t i = a; i < b; i++) { t->oct -= t->m[i].n; mb_suelta(t->m[i].b); } memmove(t->m + a, t->m + b, (size_t)(t->n - b) * sizeof *t->m); t->n -= b - a; }
static void mp_libera(struct mse_pista *t) { mp_quita(t, 0, t->n); if (t->m) kfree(t->m); for (int i = 0; i < t->nin; i++) if (t->in[i].cfg) kfree(t->in[i].cfg); memset(t, 0, sizeof *t); }
static void msb_libera(struct mse_buf *b) { if (!b) return; mp_libera(&b->v); mp_libera(&b->a); wb_free(&b->pend); kfree(b); }
static struct mse *mse_de(int id) { for (int i = 0; i < 16; i++) if (s_mse[i] && s_mse[i]->id == id) return s_mse[i]; return 0; }
static int mse_nuevo(const void *p) { for (int i = 0; i < 16; i++) if (!s_mse[i]) { struct mse *m = (struct mse *)kmalloc(sizeof *m); if (!m) return 0; memset(m, 0, sizeof *m); m->id = ++s_mse_id; m->p = p; s_mse[i] = m; return m->id; } return 0; }
static void mse_libera(int i) { struct mse *m = s_mse[i]; s_mse[i] = 0; for (int k = 0; k < MSE_BUF; k++) msb_libera(m->b[k]); kfree(m); }
/* la primera muestra con dts >= t */
static uint32_t mp_busca(const struct mse_pista *t, int64_t dts) { uint32_t a = 0, b = t->n; while (a < b) { uint32_t m = (a + b) >> 1; if (t->m[m].dts < dts) a = m + 1; else b = m; } return a; }
/* quita lo que se ve entre t0 y t1, y lo que dependia de ello (hasta la siguiente imagen clave) */
static void mp_borra(struct mse_pista *t, int64_t t0, int64_t t1)
{
    uint32_t w = 0; int suelto = 0;
    for (uint32_t i = 0; i < t->n; i++) {
        struct mse_mu *m = &t->m[i]; if (m->clave) suelto = 0;
        if (suelto || (m->pts >= t0 && m->pts < t1)) { suelto = 1; t->oct -= m->n; mb_suelta(m->b); continue; }
        if (w != i) t->m[w] = *m;
        w++;
    }
    t->n = w;
}
static int64_t us_de(uint64_t t, uint32_t e) { return (int64_t)(t / e * 1000000u + t % e * 1000000u / e); }
static int64_t us_de_s(int64_t t, uint32_t e) { return t < 0 ? -us_de((uint64_t)-t, e) : us_de((uint64_t)t, e); }

/* recorre las cajas de un contenedor: 1 = otra caja (tipo, cuerpo y su tamano); 0 = no hay mas; -1 = mal */
static int cj_sig(const uint8_t *d, uint32_t n, uint32_t *p, const uint8_t **ty, const uint8_t **c, uint32_t *cn)
{
    if (*p >= n || n - *p < 8) return 0;
    uint64_t s; uint32_t h; if (mp4_box(d + *p, n - *p, n - *p, &s, &h) <= 0) return -1;
    *ty = d + *p + 4; *c = d + *p + h; *cn = (uint32_t)s - h; *p += (uint32_t)s; return 1;
}
static const uint8_t *cj_busca(const uint8_t *d, uint32_t n, const char *t, uint32_t *cn) { uint32_t p = 0; const uint8_t *ty, *c; while (cj_sig(d, n, &p, &ty, &c, cn) > 0) if (mp4_is(ty, t)) return c; return 0; }
static int ini_pon(struct mse_pista *t, struct mse_ini *q, const uint8_t *cfg, uint32_t n)
{
    for (int i = 0; i < t->nin; i++) if (t->in[i].codec == q->codec && t->in[i].cfgn == n && !memcmp(t->in[i].cfg, cfg, n)) { t->ini = i; return 1; }      /* la misma de antes */
    if (t->nin == MSE_INI || !(q->cfg = (uint8_t *)kmalloc(n))) return 0;
    memcpy(q->cfg, cfg, n); q->cfgn = n; t->in[t->nin] = *q; t->ini = t->nin++; return 1;
}
static int trak_lee(struct mse_buf *B, const uint8_t *d, uint32_t n)      /* 0 = no es de imagen ni de sonido, o no se sabe leer */
{
    uint32_t k, mn, sn; const uint8_t *tk = cj_busca(d, n, "tkhd", &k), *md = cj_busca(d, n, "mdia", &mn); if (!tk || k < 24 || !md) return 0;
    uint32_t id = tk[0] ? mp4_be32(tk + 20) : mp4_be32(tk + 12); uint32_t hn; const uint8_t *hd = cj_busca(md, mn, "mdhd", &hn); if (!hd || hn < 24) return 0;
    uint32_t esc = hd[0] ? mp4_be32(hd + 20) : mp4_be32(hd + 12); if (!esc) return 0;
    const uint8_t *hl = cj_busca(md, mn, "hdlr", &hn); if (!hl || hn < 12) return 0;
    int video = mp4_is(hl + 8, "vide"); if (!video && !mp4_is(hl + 8, "soun")) return 0;
    const uint8_t *s = cj_busca(md, mn, "minf", &sn); if (!s || !(s = cj_busca(s, sn, "stbl", &sn)) || !(s = cj_busca(s, sn, "stsd", &sn)) || sn < 16) return 0;
    uint32_t en = mp4_be32(s + 8); const uint8_t *e = s + 8, *t = e + 4; if (en > sn - 8 || en < 36) return 0;
    if (mp4_is(t, "encv") || mp4_is(t, "enca")) { B->cifrado = 1; return 0; }
    struct mse_ini q; memset(&q, 0, sizeof q); struct mse_pista *P = video ? &B->v : &B->a; const uint8_t *c; uint32_t cn; int ok = 0;
    if (video) {
        if (en < 86) return 0;
        q.w = (uint32_t)e[32] << 8 | e[33]; q.h = (uint32_t)e[34] << 8 | e[35];
        if ((mp4_is(t, "avc1") || mp4_is(t, "avc3")) && (c = cj_busca(e + 86, en - 86, "avcC", &cn)) && cn >= 7) { q.codec = MC_AVC; ok = ini_pon(P, &q, c, cn); }
        else if ((mp4_is(t, "hvc1") || mp4_is(t, "hev1")) && (c = cj_busca(e + 86, en - 86, "hvcC", &cn)) && cn >= 23) { q.codec = MC_HEVC; ok = ini_pon(P, &q, c, cn); }
    } else {
        q.ch = (uint32_t)e[24] << 8 | e[25]; q.rate = (uint32_t)e[32] << 8 | e[33]; uint32_t o = 36; if (e[17] == 1) o += 16; if (o > en) return 0;
        if (mp4_is(t, "mp4a") && (c = cj_busca(e + o, en - o, "esds", &cn)) && cn > 4) { const uint8_t *asc = 0; uint32_t an = mp4_esds_asc(c + 4, cn - 4, &asc); if (an) { q.codec = MC_AAC; ok = ini_pon(P, &q, asc, an); } }
        else if (mp4_is(t, "Opus") && (c = cj_busca(e + o, en - o, "dOps", &cn)) && cn >= 11 && !c[10]) {      /* dOps va en big endian; OpusHead, en little */
            uint8_t h[19] = { 'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, c[1], c[3], c[2], c[7], c[6], c[5], c[4], c[9], c[8], 0 }; q.codec = MC_OPUS; ok = ini_pon(P, &q, h, 19);
        }
    }
    if (!ok) return 0;
    P->id = id; P->escala = esc; P->hay = 1; P->ddur = P->dtam = P->dfl = 0; return 1;
}
static int moov_lee(struct mse_buf *B, const uint8_t *d, uint32_t n)
{
    uint32_t p = 0, cn; const uint8_t *ty, *c; int r, hay = 0, vis = 0; uint32_t esc = 0; uint64_t dur = 0;
    while ((r = cj_sig(d, n, &p, &ty, &c, &cn)) > 0) {
        if (mp4_is(ty, "mvhd") && cn >= 32) { esc = c[0] ? mp4_be32(c + 20) : mp4_be32(c + 12); dur = c[0] ? mp4_be64(c + 24) : mp4_be32(c + 16); if (!c[0] && dur == 0xFFFFFFFFu) dur = 0; }
        else if (mp4_is(ty, "trak")) { uint32_t q; const uint8_t *m = cj_busca(c, cn, "mdia", &q), *w = m ? cj_busca(m, q, "hdlr", &q) : 0; if (w && q >= 12 && ((mp4_is(w + 8, "vide") && (vis & 1)) || (mp4_is(w + 8, "soun") && (vis & 2)))) continue;      /* SOMA_1039: de cada clase, la primera que se sepa leer (varios idiomas) */
            if (trak_lee(B, c, cn)) { hay++; vis |= mp4_is(w + 8, "vide") ? 1 : 2; } }
    }
    const uint8_t *x = cj_busca(d, n, "mvex", &cn);
    if (x) {
        uint32_t q = 0, xn = cn; while (cj_sig(x, xn, &q, &ty, &c, &cn) > 0) {
            if (mp4_is(ty, "mehd") && cn >= 8) dur = c[0] && cn >= 12 ? mp4_be64(c + 4) : mp4_be32(c + 4);
            else if (mp4_is(ty, "trex") && cn >= 24) { uint32_t id = mp4_be32(c + 4); struct mse_pista *P = B->v.hay && B->v.id == id ? &B->v : B->a.hay && B->a.id == id ? &B->a : 0; if (P) { P->ddur = mp4_be32(c + 12); P->dtam = mp4_be32(c + 16); P->dfl = mp4_be32(c + 20); } }
        }
    }
    if (esc && dur && dur < ((uint64_t)1 << 60)) B->dur_us = us_de(dur, esc);
    return hay ? 1 : -1;
}
static int mp_mete(struct mse_pista *t, struct mse_mu *N, uint32_t k)     /* k muestras nuevas, por dts */
{
    if (t->n + k > t->cap) { uint32_t c = (t->n + k) * 3 / 2 + 256; struct mse_mu *m = (struct mse_mu *)kmalloc((size_t)c * sizeof *m); if (!m) return -2; if (t->n) memcpy(m, t->m, (size_t)t->n * sizeof *m); if (t->m) kfree(t->m); t->m = m; t->cap = c; }
    int64_t a = N[0].pts, b = a; for (uint32_t i = 0; i < k; i++) { if (N[i].pts < a) a = N[i].pts; if (N[i].pts + N[i].dur > b) b = N[i].pts + N[i].dur; }
    mp_borra(t, a - 500, b - 500);                                       /* lo nuevo manda sobre lo que hubiera en ese tiempo */
    uint32_t p = mp_busca(t, N[0].dts); memmove(t->m + p + k, t->m + p, (size_t)(t->n - p) * sizeof *t->m); memcpy(t->m + p, N, (size_t)k * sizeof *N); t->n += k;
    for (uint32_t i = 0; i < k; i++) t->oct += N[i].n;
    return 1;
}
struct mse_vent { int64_t mas, ini, fin; };                              /* timestampOffset y appendWindow, en us */
static int traf_lee(struct mse_buf *B, const uint8_t *todo, uint32_t tn, uint32_t moof, const uint8_t *d, uint32_t n, const struct mse_vent *V, uint64_t *corr)
{
    uint32_t cn; const uint8_t *h = cj_busca(d, n, "tfhd", &cn); if (!h || cn < 8) return -1;
    uint32_t fl = mp4_be32(h) & 0xFFFFFF, id = mp4_be32(h + 4), o = 8; struct mse_pista *P = B->v.hay && B->v.id == id ? &B->v : B->a.hay && B->a.id == id ? &B->a : 0; if (!P) return 0;
    uint64_t base = moof; uint32_t ddur = P->ddur, dtam = P->dtam, dfl = P->dfl; int video = P == &B->v;
    if (fl & 1) { if (o + 8 > cn) return -1; o += 8; }                   /* base_data_offset: en un trozo suelto no vale; se toma el moof */
    if (fl & 2) o += 4;
    if (fl & 8) { if (o + 4 > cn) return -1; ddur = mp4_be32(h + o); o += 4; }
    if (fl & 16) { if (o + 4 > cn) return -1; dtam = mp4_be32(h + o); o += 4; }
    if (fl & 32) { if (o + 4 > cn) return -1; dfl = mp4_be32(h + o); o += 4; }
    const uint8_t *td = cj_busca(d, n, "tfdt", &cn); uint64_t dts = td && cn >= 8 ? (td[0] && cn >= 12 ? mp4_be64(td + 4) : mp4_be32(td + 4)) : (uint64_t)P->fin; if (dts > ((uint64_t)1 << 60)) return -1;
    uint32_t p = 0; const uint8_t *ty, *c;
    while (cj_sig(d, n, &p, &ty, &c, &cn) > 0) {
        if (!mp4_is(ty, "trun")) continue;
        if (cn < 8) return -1;
        uint32_t f = mp4_be32(c) & 0xFFFFFF, k = mp4_be32(c + 4), q = 8, pf = 0; uint8_t ver = c[0]; uint32_t paso = 4u * (((f >> 8) & 1) + ((f >> 9) & 1) + ((f >> 10) & 1) + ((f >> 11) & 1));
        if (f & 1) { if (q + 4 > cn) return -1; *corr = base + (uint64_t)(int64_t)(int32_t)mp4_be32(c + q); q += 4; }
        if (f & 4) { if (q + 4 > cn) return -1; pf = mp4_be32(c + q); q += 4; }
        if (k > 200000 || (uint64_t)k * paso > cn - q) return -1;
        if (!k) continue;
        uint64_t tam = 0; for (uint32_t i = 0; i < k; i++) tam += f & 0x200 ? mp4_be32(c + q + i * paso + (f & 0x100 ? 4 : 0)) : dtam;
        if (*corr > tn || tam > tn - *corr) return -1;
        struct mse_bl *bl = (struct mse_bl *)kmalloc(sizeof *bl + (size_t)tam + 1); struct mse_mu *N = (struct mse_mu *)kmalloc((size_t)k * sizeof *N); if (!bl || !N) { if (bl) kfree(bl); if (N) kfree(N); return -2; }
        memcpy(bl + 1, todo + *corr, (size_t)tam); bl->refs = 1; const uint8_t *z = (const uint8_t *)(bl + 1); uint32_t m = 0; int busca = 0;
        for (uint32_t i = 0; i < k; i++) {
            const uint8_t *e = c + q + i * paso; uint32_t du = ddur, ta = dtam, sf = i == 0 && (f & 4) ? pf : dfl; int64_t ct = 0;
            if (f & 0x100) { du = mp4_be32(e); e += 4; } if (f & 0x200) { ta = mp4_be32(e); e += 4; } if (f & 0x400) { sf = mp4_be32(e); e += 4; } if (f & 0x800) ct = ver ? (int64_t)(int32_t)mp4_be32(e) : (int64_t)mp4_be32(e);
            struct mse_mu x; memset(&x, 0, sizeof x); x.dts = us_de(dts, P->escala) + V->mas; x.pts = us_de_s((int64_t)dts + ct, P->escala) + V->mas; x.dur = (uint32_t)us_de(du, P->escala); x.n = ta; x.d = z; x.b = bl; x.clave = !video || !(sf & 0x10000); x.ini = (uint8_t)P->ini;
            z += ta; dts += du; int fuera = x.pts < V->ini || x.pts + x.dur > V->fin + 1000;
            if (fuera) busca = video;
            if (busca && x.clave && !fuera) busca = 0;
            if (fuera || busca || !ta) continue;
            N[m++] = x; bl->refs++;
        }
        *corr += tam; int r = 1; if (m) { r = mp_mete(P, N, m); if (r < 0) for (uint32_t i = 0; i < m; i++) mb_suelta(bl); }
        mb_suelta(bl); kfree(N); if (r < 0) return r;
    }
    P->fin = (int64_t)dts; return 1;
}
/* llega un trozo. 1 bien; 2 bien y habia cabecera nueva; -1 no vale; -2 sin memoria */
static int msb_mete(struct mse_buf *B, const uint8_t *d, uint32_t n, const struct mse_vent *V)
{
    if (B->roto) return -1;
    if (B->pend.len + (uint64_t)n > (64u << 20)) return -1;
    wb_addn(&B->pend, (const char *)d, n); if (B->pend.err) return -2;
    const uint8_t *t = (const uint8_t *)B->pend.p; uint32_t tn = B->pend.len, p = 0; int r = 1;
    while (tn - p >= 8) {
        uint64_t s = mp4_be32(t + p); uint32_t h = 8; const uint8_t *ty = t + p + 4;
        for (int i = 0; i < 4; i++) if (ty[i] < 32 || ty[i] > 126) { B->roto = 1; return -1; }
        if (s == 1) { if (tn - p < 16) break; s = mp4_be64(t + p + 8); h = 16; }
        if (s < h || s > (64u << 20)) { B->roto = 1; return -1; }
        if (s > tn - p) break;                                           /* aun no esta entera */
        if (mp4_is(ty, "moov")) { if (moov_lee(B, t + p + h, (uint32_t)s - h) < 0) { B->roto = 1; return -1; } r = 2; }
        else if (mp4_is(ty, "moof")) {
            uint32_t q = p + (uint32_t)s; int entero = 0;                 /* sus datos van en el mdat que le sigue */
            while (tn - q >= 8) { uint64_t s2 = mp4_be32(t + q); if (s2 == 1 && tn - q >= 16) s2 = mp4_be64(t + q + 8); if (s2 < 8 || s2 > tn - q) break; int dat = mp4_is(t + q + 4, "mdat"); q += (uint32_t)s2; if (dat) { entero = 1; break; } }
            if (!entero) break;
            uint32_t k = 0, cn; const uint8_t *cty, *c, *mo = t + p + h; uint64_t corr = 0; int e = 1;
            while (cj_sig(mo, (uint32_t)s - h, &k, &cty, &c, &cn) > 0) if (mp4_is(cty, "traf")) { e = traf_lee(B, t, q, p, c, cn, V, &corr); if (e < 0) break; }
            if (e < 0) { if (e == -1) B->roto = 1; return e; }
            p = q; continue;
        }
        p += (uint32_t)s;
    }
    if (p) { memmove(B->pend.p, B->pend.p + p, tn - p); B->pend.len = tn - p; if (!B->pend.len) wb_free(&B->pend); }
    return r;
}
/* SOMA_1039: un archivo entero que esta en memoria (<video src="data:...">, blob: de un File o de lo que ha bajado la pagina): con sus tablas de
 * muestras si no va en trozos. 1 bien; -1 no vale; -2 sin memoria */
static int ent_pista(struct mse_pista *P, const struct mp4_track *t, struct mse_bl *bl, uint32_t n, int video)
{
    uint32_t k = t->nsamples; if (!P->hay || !t->present || !k || k > 400000) return 0;
    struct mp4_sample *s = (struct mp4_sample *)kmalloc((size_t)k * sizeof *s); struct mse_mu *N = (struct mse_mu *)kmalloc((size_t)k * sizeof *N); int r = -2; uint32_t m = 0;
    if (s && N) {
        k = mp4_build(t, s, k); const uint8_t *z = (const uint8_t *)(bl + 1); uint32_t e = 0, ne = t->stts.n >= 4 ? mp4_be32(t->stts.p) : 0, le = 0, de = 0; uint64_t dts = 0; int64_t adel = 0;
        if ((uint64_t)ne * 8 > t->stts.n - 4) ne = (t->stts.n - 4) / 8;
        for (uint32_t i = 0; i < k; i++) {
            while (!le && e < ne) { le = mp4_be32(t->stts.p + 4 + (size_t)e * 8); de = mp4_be32(t->stts.p + 8 + (size_t)e * 8); e++; }
            if (s[i].size && s[i].off <= n && s[i].size <= n - s[i].off && s[i].pts_us < ((uint64_t)1 << 50)) {
                struct mse_mu x; memset(&x, 0, sizeof x); x.dts = us_de(dts, t->timescale); x.pts = (int64_t)s[i].pts_us; x.dur = (uint32_t)us_de(de, t->timescale); x.n = s[i].size; x.d = z + s[i].off; x.b = bl; x.clave = !video || s[i].key; x.ini = (uint8_t)P->ini;
                if (x.dts - x.pts > adel) adel = x.dts - x.pts;
                N[m++] = x; bl->refs++;
            }
            dts += de; if (le) le--;
        }
        for (uint32_t i = 0; i < m; i++) N[i].dts -= adel;                  /* el primer fotograma sale en 0: los dts, por delante */
        r = m ? mp_mete(P, N, m) : 0; if (r < 0) for (uint32_t i = 0; i < m; i++) mb_suelta(bl);
    }
    if (s) kfree(s);
    if (N) kfree(N);
    return r;
}
static int msb_entero(struct mse_buf *B, const uint8_t *d, uint32_t n)
{
    uint32_t p = 0, cn, mo = 0, mn = 0; const uint8_t *ty, *c; int r = 0, trozos = 0;
    if (n < 16 || n > (64u << 20)) return -1;
    while (cj_sig(d, n, &p, &ty, &c, &cn) > 0) { if (mp4_is(ty, "moov") && !mn) { mo = (uint32_t)(ty - 4 - d); mn = p - mo; } else if (mp4_is(ty, "moof")) trozos = 1; }
    if (!mn) return -1;
    if (trozos) { struct mse_vent V = { 0, 0, (int64_t)1 << 60 }; return msb_mete(B, d, n, &V) < 0 ? -1 : 1; }
    struct mp4_info *I = (struct mp4_info *)kmalloc(sizeof *I); struct mse_bl *bl = (struct mse_bl *)kmalloc(sizeof *bl + (size_t)n + 1); if (!I || !bl) { if (I) kfree(I); if (bl) kfree(bl); return -2; }
    memcpy(bl + 1, d, n); bl->refs = 1;
    if (moov_lee(B, d + mo + 8, mn - 8) > 0 && mp4_parse_moov(d + mo, mn, I)) {
        int a = ent_pista(&B->v, &I->v, bl, n, 1), b = ent_pista(&B->a, &I->a, bl, n, 0); r = a == -2 || b == -2 ? -2 : a > 0 || b > 0 ? 1 : -1;
        if (a <= 0) B->v.hay = 0;
        if (b <= 0) B->a.hay = 0;
        if (!B->dur_us && I->duration_ms < 0x7FFFFFFF) B->dur_us = (int64_t)I->duration_ms * 1000;
    } else r = -1;
    mb_suelta(bl); kfree(I); return r;
}
/* deja sitio: fuera lo de antes de `pos` (menos unos segundos). 0 = no cabe mas */
static int msb_sitio(struct mse_buf *B, int64_t pos)
{
    for (int v = 0; v < 2; v++) { struct mse_pista *t = v ? &B->v : &B->a; uint64_t tope = v ? MSE_TOPE_V : MSE_TOPE_A; if (t->oct < tope) continue;
        uint32_t k = 0; for (uint32_t i = 0; i < t->n && t->m[i].pts < pos - 10000000; i++) if (t->m[i].clave) k = i; mp_quita(t, 0, k); if (t->oct >= tope) return 0; }
    return 1;
}
/* los ratos guardados de una pista, en us: pares inicio-fin. Devuelve cuantos numeros */
static int mp_ratos(const struct mse_pista *t, int64_t *o, int max)
{
    int k = 0; int64_t a = 0, b = 0, d = 0; int hay = 0;
    for (uint32_t i = 0; i < t->n; i++) {
        const struct mse_mu *m = &t->m[i];
        if (hay && m->dts <= d + MSE_HUECO) { if (m->pts < a) a = m->pts; if (m->pts + m->dur > b) b = m->pts + m->dur; }
        else { if (hay && k + 2 <= max) { o[k++] = a; o[k++] = b; } a = m->pts; b = m->pts + m->dur; hay = 1; }
        d = m->dts + m->dur;
    }
    if (hay && k + 2 <= max) { o[k++] = a; o[k++] = b; }
    return k;
}

/* ------------------------------------------------------------ la salida: Matroska sin final */
struct mse_sal { int id, iv, ia, abierto, corta, cabecera, fin; struct mse_pista *v, *a; int64_t uv, ua, clt, env; struct wb o; };   /* uv, ua: dts de la ultima enviada; env: hasta donde (pts) */
static void eb_id(struct wb *o, uint32_t id) { for (int s = 24; s >= 0; s -= 8) if (id >> s) wb_addc(o, (char)(id >> s)); }
static void eb_tam(struct wb *o, uint32_t n) { wb_addc(o, (char)(0x10 | (n >> 24 & 15))); wb_addc(o, (char)(n >> 16)); wb_addc(o, (char)(n >> 8)); wb_addc(o, (char)n); }
static void eb_pon(struct wb *o, uint32_t id, const void *d, uint32_t n) { eb_id(o, id); eb_tam(o, n); wb_addn(o, (const char *)d, n); }
static void eb_num(struct wb *o, uint32_t id, uint64_t v) { uint8_t b[8]; for (int i = 0; i < 8; i++) b[i] = (uint8_t)(v >> (56 - 8 * i)); eb_pon(o, id, b, 8); }
static void eb_txt(struct wb *o, uint32_t id, const char *s) { eb_pon(o, id, s, wu_strlen(s)); }
static void eb_flo(struct wb *o, uint32_t id, uint32_t v) { union { float f; uint32_t u; } x; uint32_t e = 0; while (e < 31 && (v >> (e + 1))) e++; x.u = v ? ((e + 127) << 23) | ((e <= 23 ? v << (23 - e) : v >> (e - 23)) & 0x7FFFFF) : 0; uint8_t b[4] = { (uint8_t)(x.u >> 24), (uint8_t)(x.u >> 16), (uint8_t)(x.u >> 8), (uint8_t)x.u }; eb_pon(o, id, b, 4); }
static void sal_cabecera(struct mse_sal *S)
{
    struct wb *o = &S->o, e = {0}, t = {0};
    eb_txt(&e, 0x4282, "matroska"); eb_num(&e, 0x4287, 4); eb_num(&e, 0x4285, 2); eb_pon(o, 0x1A45DFA3, e.p, e.len); wb_free(&e);
    eb_id(o, 0x18538067); wb_addn(o, "\x01\xff\xff\xff\xff\xff\xff\xff", 8);
    eb_num(&e, 0x2AD7B1, 1000000); eb_txt(&e, 0x4D80, "SOMA"); eb_txt(&e, 0x5741, "SOMA"); eb_pon(o, 0x1549A966, e.p, e.len); wb_free(&e);
    for (int k = 0; k < 2; k++) {
        struct mse_pista *P = k ? S->a : S->v; if (!P) continue;
        struct mse_ini *q = &P->in[k ? S->ia : S->iv]; struct wb x = {0}, y = {0}; eb_num(&x, 0xD7, (uint64_t)k + 1); eb_num(&x, 0x73C5, (uint64_t)k + 1); eb_num(&x, 0x83, k ? 2 : 1);
        eb_txt(&x, 0x86, q->codec == MC_AVC ? "V_MPEG4/ISO/AVC" : q->codec == MC_HEVC ? "V_MPEGH/ISO/HEVC" : q->codec == MC_AAC ? "A_AAC" : "A_OPUS"); eb_pon(&x, 0x63A2, q->cfg, q->cfgn);
        if (k) { eb_flo(&y, 0xB5, q->rate ? q->rate : 48000); eb_num(&y, 0x9F, q->ch ? q->ch : 2); eb_pon(&x, 0xE1, y.p, y.len); } else { eb_num(&y, 0xB0, q->w); eb_num(&y, 0xBA, q->h); eb_pon(&x, 0xE0, y.p, y.len); }
        eb_pon(&t, 0xAE, x.p, x.len); wb_free(&x); wb_free(&y);
    }
    eb_pon(o, 0x1654AE6B, t.p, t.len); wb_free(&t);
}
/* empieza en el instante t (us). 0 = aun no hay con que */
static int sal_empieza(struct mse_sal *S, struct mse *M, int64_t t)
{
    wb_free(&S->o); memset(S, 0, sizeof *S); S->id = M->id;
    for (int i = 0; i < MSE_BUF; i++) if (M->b[i]) { if (M->b[i]->v.hay && !S->v) S->v = &M->b[i]->v; if (M->b[i]->a.hay && !S->a) S->a = &M->b[i]->a; }
    if (!S->v && !S->a) return 0;
    if (S->v) {                                                          /* desde la imagen clave de antes: el reproductor decodifica desde ahi */
        uint32_t k = ~0u; for (uint32_t i = 0; i < S->v->n && S->v->m[i].dts <= t + MSE_HUECO; i++) if (S->v->m[i].clave && (S->v->m[i].pts <= t + MSE_HUECO)) k = i;
        if (k == ~0u) return 0;
        S->uv = S->v->m[k].dts - 1; S->iv = S->v->m[k].ini; S->clt = S->v->m[k].dts;
    }
    if (S->a) {
        uint32_t k = 0; while (k < S->a->n && S->a->m[k].pts + S->a->m[k].dur <= t) k++;
        if (k == S->a->n || S->a->m[k].pts > t + 2 * MSE_HUECO) return 0;
        S->ua = S->a->m[k].dts - 1; S->ia = S->a->m[k].ini; if (!S->v) S->clt = S->a->m[k].dts;
    }
    S->env = t; sal_cabecera(S); S->cabecera = 1; return 1;
}
/* pone en S->o lo que toque hasta `hasta` (us). 1 = ha puesto algo */
static int sal_sigue(struct mse_sal *S, int64_t hasta, int fin)
{
    int hubo = 0;
    while (!S->corta && !S->fin && S->o.len < (1u << 20)) {
        struct mse_mu *x[2] = { 0, 0 };
        for (int k = 0; k < 2; k++) { struct mse_pista *P = k ? S->a : S->v; if (!P) continue; int64_t u = k ? S->ua : S->uv; uint32_t i = mp_busca(P, u + 1); if (i == P->n) continue; if (!fin && i && P->m[i].dts > P->m[i - 1].dts + P->m[i - 1].dur + 2 * MSE_HUECO && P->m[i - 1].dts == u) continue;      /* hay un hueco: se espera a que llegue */ x[k] = &P->m[i]; }
        int k = !x[0] ? 1 : !x[1] ? 0 : x[1]->dts <= x[0]->dts; struct mse_mu *m = x[k]; if (!m) { if (fin) S->fin = 1; break; }
        if (m->dts > hasta) break;
        if (S->v && S->a && !x[!k] && !fin && m->dts > (k ? S->uv : S->ua) + 1500000) break;      /* de la otra aun no hay: no adelantarse mucho */
        if (m->ini != (k ? S->ia : S->iv)) { S->corta = 1; break; }       /* otra calidad: hay que volver a empezar el flujo */
        int64_t ms = m->pts / 1000, c = S->clt / 1000;
        if (!S->abierto || ms - c > 30000 || ms - c < -30000 || (k == 0 && m->clave) || (!S->v && ms - c > 1000)) { S->clt = m->pts < m->dts ? m->pts : m->dts; if (S->clt < 0) S->clt = 0; c = S->clt / 1000; eb_id(&S->o, 0x1F43B675); wb_addn(&S->o, "\x01\xff\xff\xff\xff\xff\xff\xff", 8); eb_num(&S->o, 0xE7, (uint64_t)c); S->abierto = 1; }
        int64_t rel = ms - c; if (rel < -32768) rel = -32768;
        eb_id(&S->o, 0xA3); eb_tam(&S->o, m->n + 4); wb_addc(&S->o, (char)(0x80 | (k + 1))); wb_addc(&S->o, (char)(rel >> 8)); wb_addc(&S->o, (char)rel); wb_addc(&S->o, (char)(m->clave ? 0x80 : 0)); wb_addn(&S->o, (const char *)m->d, m->n);
        if (k) S->ua = m->dts; else S->uv = m->dts;
        if (m->pts + m->dur > S->env && (k || !S->a)) S->env = m->pts + m->dur;
        hubo = 1; if (S->o.err) { S->fin = 1; break; }
    }
    return hubo;
}
