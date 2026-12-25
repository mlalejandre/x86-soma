/* SOMA_1032_VIDEO (incluido en web_page.c): <video> y <audio> de verdad. Lo que ve la pagina (play, pause, currentTime, los avisos, MediaSource) es
 * src/apps/web_js_medios.js; aqui esta lo que hay debajo: que elemento suena, de donde salen sus datos y donde se ve.
 *
 * Decodificar y sonar lo hace el reproductor de SOMA (vplay, otro proceso). La ventana (browser.c) mira wp_medio() y hace que el reproductor este como
 * dice: no son ordenes sueltas, es "como tiene que estar", asi que nada se pierde si llegan dos cambios juntos. A la vuelta, wp_medio_estado() cuenta
 * por donde va. Hay un reproductor para todo el sistema: suena un elemento cada vez y, si se pone otro en marcha, el de antes se pausa. */
#include "web_mse.inc"
#define MED_DELANTE 12000000           /* us de flujo que se mandan por delante de lo que suena */
static struct { struct wpage *p; struct wnode *n; uint32_t uid, gen, salto; int tipo, pausa, vol, gesto, salto_ms, est, fl, vis, dur_ms; int64_t pos, ini; uint64_t t_est; char *url; struct mse_sal S; uint32_t elem, env; int finmandado; char sub[400]; int sub_arr; } s_ma;   /* pos: us, la ultima sabida; env: lo mandado de S.o */
int (*wp_medio_manda)(uint32_t gen, const void *d, uint32_t n);         /* al reproductor: cuantos octetos caben; n = 0: se acabo */

static void medio_para(void) { if (!s_ma.tipo) return; s_ma.tipo = 0; s_ma.gen++; s_ma.n = 0; s_ma.p = 0; s_ma.sub[0] = 0; if (s_ma.url) { kfree(s_ma.url); s_ma.url = 0; } wb_free(&s_ma.S.o); s_ma.S.id = 0; }
static int medio_es(const struct wpage *p, const struct wnode *n) { return s_ma.tipo && s_ma.p == p && s_ma.n == n && n->uid == s_ma.uid; }
/* pone en marcha el elemento n. 0 = no puede ser (otro esta sonando y nadie ha tocado nada) */
static uint32_t medio_pon(struct wpage *p, struct wnode *n, int tipo, const char *url, int mse, int64_t ms, int pausa, int vol, int gesto)
{
    if (s_ma.tipo && !medio_es(p, n)) {
        if (!gesto && !s_ma.pausa && s_ma.est != 3 && s_ma.est != 4) return 0;      /* un anuncio mudo no le quita el sitio a lo que se esta viendo */
        struct wpage *q = s_ma.p; struct wnode *m = s_ma.n; medio_para(); if (q && q->js && m) wjs_medio_ev(q->js, m, 2, 0, 0, 0, 0, 0, 0);
    }
    struct mse *M = tipo == 2 ? mse_de(mse) : 0; if (tipo == 2 && !M) return 0;
    if (tipo == 1 && (!url || (!wu_startsi(url, "http://") && !wu_startsi(url, "https://")))) return 0;
    uint32_t g = s_ma.gen + 1; if (!g) g = 1;
    if (s_ma.n != n || s_ma.uid != n->uid) s_ma.elem++;                   /* SOMA_1118 */
    if (s_ma.n != n) s_ma.vis = 0;                                       /* el mismo desde otro sitio: el hueco sigue */
    medio_para(); s_ma.gen = g; s_ma.p = p; s_ma.n = n; s_ma.uid = n->uid; s_ma.tipo = tipo; s_ma.pausa = pausa; s_ma.vol = vol; s_ma.gesto = gesto; s_ma.est = 1; s_ma.fl = 0; s_ma.pos = s_ma.ini = ms * 1000; s_ma.salto = 0; s_ma.salto_ms = (int)ms; s_ma.env = 0; s_ma.finmandado = 0; s_ma.t_est = now_ms();
    if (tipo == 1) { s_ma.url = sdup(url); if (ms > 0) s_ma.salto = 1; }
    else if (!sal_empieza(&s_ma.S, M, ms * 1000)) { medio_para(); return 0; }
    p->gen++; return g;
}
/* el flujo: lo que falta por mandar. Devuelve en cuantos ms conviene volver (-1: nada) */
static int medio_bombea(struct wpage *p)
{
    if (s_ma.tipo != 2 || s_ma.p != p) return -1;
    struct mse *M = mse_de(s_ma.S.id); struct mse_sal *S = &s_ma.S; if (!M || !wp_medio_manda) { medio_para(); return -1; }
    for (int v = 0; v < 64; v++) {
        if (S->o.len > s_ma.env) { int k = wp_medio_manda(s_ma.gen, S->o.p + s_ma.env, S->o.len - s_ma.env); if (k <= 0) return s_ma.env || s_ma.est != 1 ? 40 : 6;      /* SOMA_1118: recien pedido, el reproductor lo tiene enseguida */ s_ma.env += (uint32_t)k; if (s_ma.env < S->o.len) return 20; }
        wb_free(&S->o); s_ma.env = 0;
        if (S->fin) { if (!s_ma.finmandado) { s_ma.finmandado = 1; (void)wp_medio_manda(s_ma.gen, 0, 0); } return 200; }
        if (S->corta) {                                                  /* otra calidad: cuando se haya visto lo de antes, un flujo nuevo desde ahi */
            if (s_ma.pos < S->env - 250000 && !(s_ma.fl & 2)) return 30;
            int64_t t = S->env; int pa = s_ma.pausa, vo = s_ma.vol; struct wnode *n = s_ma.n; uint32_t g = medio_pon(p, n, 2, 0, S->id, t / 1000, pa, vo, 1); if (g) wjs_medio_ev(p->js, n, 5, (int64_t)g, 0, 0, 0, 0, 0); return g ? 1 : 40;
        }
        if (!sal_sigue(S, s_ma.pos + MED_DELANTE, M->fin)) return S->fin ? 1 : 60;
    }
    return 1;
}
static void medio_olvida(struct wpage *p) { if (s_ma.p == p) medio_para(); for (int i = 0; i < 16; i++) if (s_mse[i] && s_mse[i]->p == p) mse_libera(i); }

/* ---- lo que mide un archivo suelto antes de sonar: el principio (y el indice, si va al final) */
struct sonda { struct wpage *p; uint64_t t0; struct wnode *n; uint32_t uid; int id, hecho, mal; int64_t dur; uint32_t w, h; char *url, *ref; int ms, b; uint64_t de; uint32_t len; };      /* ms: SOMA_1039: no mide: trae el trozo que empieza en `de` y lo mete en el SourceBuffer b */
#define SONDAS 40
static struct sonda *s_son[SONDAS]; static int s_son_id;
static int sonda_pide(struct sonda *s, uint64_t de, uint32_t n, struct wn_resp *rs)
{
    char c[80]; uint32_t k = wu_copy(c, "Range: bytes=", sizeof c); char b[24]; int j = 0; uint64_t v = de; do b[j++] = (char)('0' + v % 10); while (v /= 10); while (j) c[k++] = b[--j]; c[k++] = '-'; v = de + n - 1; do b[j++] = (char)('0' + v % 10); while (v /= 10); while (j) c[k++] = b[--j]; c[k++] = '\r'; c[k++] = '\n'; c[k] = 0;
    struct wn_req rq; memset(&rq, 0, sizeof rq); memset(rs, 0, sizeof *rs); rq.url = s->url; rq.referer = s->ref; rq.timeout_ms = 15000; rq.max_body = n + 1024; rq.want_binary = 1; rq.accept = "*/*"; rq.sec_dest = "video"; rq.cab_pagina = c;
    int r = wb_network_fetch(&rq, rs); return r == 0 && rs->body && (rs->status == 206 || rs->status == 200) && !wu_startsi(rs->ctype, "text/html") ? 0 : -1;
}
static int sonda_moov(struct sonda *s, const uint8_t *d, uint32_t n)      /* n puede ser solo el principio del moov: la duracion y el tamano van delante */
{
    uint32_t p = 0; int hay = 0;
    while (n - p >= 8) {
        uint64_t z = mp4_be32(d + p); uint32_t h = 8; if (z == 1 && n - p >= 16) { z = mp4_be64(d + p + 8); h = 16; } if (z < h) break;
        uint32_t cn = z > n - p ? n - p - h : (uint32_t)z - h; const uint8_t *c = d + p + h, *t = d + p + 4;
        if (mp4_is(t, "mvhd") && cn >= 32) { uint32_t e = c[0] ? mp4_be32(c + 20) : mp4_be32(c + 12); uint64_t u = c[0] ? mp4_be64(c + 24) : mp4_be32(c + 16); if (e && u < ((uint64_t)1 << 60)) s->dur = us_de(u, e); hay = 1; }
        else if (mp4_is(t, "mvex")) s->mal = 2;                           /* SOMA_1039: va en trozos: el reproductor no lo sabe leer de un archivo; se le da como flujo */
        else if (mp4_is(t, "trak") && !s->w && cn > 92 && mp4_is(c + 4, "tkhd")) { uint32_t o = 8 + (c[8] ? 88 : 76); if (o + 8 <= cn) { uint32_t w = mp4_be32(c + o) >> 16, h2 = mp4_be32(c + o + 4) >> 16; if (w && h2 && w < 20000 && h2 < 20000) { s->w = w; s->h = h2; } } }
        if (z > n - p) break;
        p += (uint32_t)z;
    }
    return hay;
}
static void sonda_job(void *a)
{
    struct sonda *s = (struct sonda *)a; struct wn_resp r; int ok = sonda_pide(s, s->de, s->ms ? s->len : 65536, &r) == 0;
    if (s->ms) {
        struct mse *M = mse_de(s->ms); struct mse_vent V = { 0, 0, (int64_t)1 << 60 }; uint32_t pedido = s->len; s->len = ok ? (uint32_t)r.len : 0;
        if (!ok || r.status != 206 || !M || !M->b[s->b] || (r.len && msb_mete(M->b[s->b], (const uint8_t *)r.body, (uint32_t)r.len, &V) < 0)) s->mal = 1;
        else if (s->len < pedido) s->mal = 3;                             /* era el ultimo */
        wn_free(&r); s->hecho = 1; return;
    }
    if (ok && r.len > 12 && mp4_is((const uint8_t *)r.body + 4, "ftyp")) {
        uint64_t off = 0, sz = 0; int f = mp4_find_moov((const uint8_t *)r.body, r.len, 0, (uint64_t)1 << 50, &off, &sz);
        if (f == 1 && off + 8 < r.len && (off + sz <= r.len || r.len - off > 8192)) (void)sonda_moov(s, (const uint8_t *)r.body + off + 8, r.len - (uint32_t)off - 8 < (uint32_t)sz - 8 ? r.len - (uint32_t)off - 8 : (uint32_t)sz - 8);
        else if (f >= 0 && r.status == 206) for (int v = 0; v < 6; v++) {  /* el indice va detras de los datos */
            struct wn_resp q; if (sonda_pide(s, off, 65536, &q) != 0 || q.status != 206 || q.len < 16) { wn_free(&q); break; }
            int m = mp4_is((const uint8_t *)q.body + 4, "moov"); if (m) (void)sonda_moov(s, (const uint8_t *)q.body + 8, q.len - 8); else { uint64_t z = mp4_be32((const uint8_t *)q.body); if (z == 1) z = mp4_be64((const uint8_t *)q.body + 8); if (z < 8) m = 1; else off += z; }
            wn_free(&q); if (m) break;
        }
    } else if (!ok) s->mal = 1;
    wn_free(&r); s->hecho = 1;
}
static int medio_sonda(struct wpage *p, struct wnode *n, const char *url, int ms, int b, uint64_t de, uint32_t len)
{
    int i = 0; while (i < SONDAS && s_son[i]) i++; struct sonda *s = i < SONDAS ? (struct sonda *)kmalloc(sizeof *s) : 0; if (!s) return 0;
    memset(s, 0, sizeof *s); s->p = p; s->t0 = p->load_t0; s->n = n; s->uid = n->uid; s->id = ++s_son_id; s->dur = -1; s->ms = ms; s->b = b; s->de = de; s->len = len; s->url = sdup(url); s->ref = sdup(p->url); s_son[i] = s; int r = s->id;
#if defined(SOMA_DL)
    if (!s->url || !s->ref || wdl_start(sonda_job, s) != 0) { kfree(s->url); kfree(s->ref); kfree(s); s_son[i] = 0; r = 0; }
#else
    sonda_job(s);
#endif
    return r;
}
/* los <video> y <audio> que han aparecido en el documento (los trae el HTML o un innerHTML): que se enteren de su src. Solo se mira si ha cambiado algo */
static void medio_nuevos(struct wpage *p)
{
    if (!p->doc || !p->js || p->med_gen == wd_gen || !p->doc->hay_medio) return;
    p->med_gen = wd_gen; int k = 0;
    for (struct wnode *n = p->doc->root; n && k < 64; n = wd_walk_next(n, 0)) if (n->type == WN_ELEM && (n->tag == WT_VIDEO || n->tag == WT_AUDIO)) { k++; if (n->f2 & F2_MEDIO) continue; n->f2 |= F2_MEDIO; wjs_medio_ev(p->js, n, 6, 0, 0, 0, 0, 0, 0); if (p->dead || !p->doc) return; }
}
static int medio_sondas(struct wpage *p)                                 /* las acabadas, a la pagina. Devuelve en cuantos ms volver (-1: ninguna) */
{
    int hay = -1, k = 0; for (int i = 0; i < SONDAS; i++) k += s_son[i] != 0;
    if (!k) return -1;
    wdl_pump();
    for (int i = 0; i < SONDAS; i++) {
        struct sonda *s = s_son[i]; if (!s) continue;
        int mia = s->p == p && s->t0 == p->load_t0; if (!s->hecho) { if (mia) hay = 4; continue; }
        if (s->p != p && pag_viva(s->p)) continue;
        s_son[i] = 0; if (mia && p->js && s->n->uid == s->uid) wjs_medio_ev(p->js, s->n, s->ms ? 7 : 3, s->id, s->mal, s->ms ? (int64_t)s->len : s->dur, s->w, s->h, 0);
        kfree(s->url); kfree(s->ref); kfree(s); if (p->dead) return 1;
        hay = 1;
    }
    return hay;
}

/* ---- lo que pide el JavaScript (web_js_medios.js, __medio). a: enteros; o: lo que devuelve, si es una lista */
static int host_medio(void *ud, int op, struct wnode *n, const int64_t *a, const char *txt, const uint8_t *d, uint32_t dn, int64_t *o, int max)
{
    struct wpage *p = (struct wpage *)ud; struct mse *M; struct mse_buf *B;
    if (op == 30) return llena_pide(p, n, (int)a[0]);                      /* SOMA_1037 */
    if ((op < 9 || op > 19) && op != 22 && (!n || n->type != WN_ELEM || (n->tag != WT_VIDEO && n->tag != WT_AUDIO))) return 0;
    switch (op) {
    case 1: { char u[WN_URL_MAX]; abs_url(p, txt, u, sizeof u); return url_blocked(u) ? 0 : (int)medio_pon(p, n, 1, u, 0, a[0], a[1] != 0, (int)a[2], a[3] != 0); }
    case 2: return (int)medio_pon(p, n, 2, 0, (int)a[0], a[1], a[2] != 0, (int)a[3], a[4] != 0);
    case 3: if (!medio_es(p, n)) return 0; s_ma.pausa = a[0] != 0; return 1;
    case 4: if (!medio_es(p, n)) return 0; s_ma.vol = (int)a[0]; return 1;
    case 5: if (!medio_es(p, n) || s_ma.tipo != 1) return 0; s_ma.salto++; s_ma.salto_ms = (int)a[0]; s_ma.pos = a[0] * 1000; return (int)s_ma.salto;
    case 6: if (!medio_es(p, n)) return 0; medio_para(); p->gen++; return 1;
    case 7: { char u[WN_URL_MAX]; abs_url(p, txt, u, sizeof u); if (url_blocked(u) || (!wu_startsi(u, "http://") && !wu_startsi(u, "https://"))) return 0; return medio_sonda(p, n, u, 0, 0, 0, 0); }
    case 24: { char u[WN_URL_MAX]; struct mse *q = mse_de((int)a[0]); abs_url(p, txt, u, sizeof u); if (!q || q->p != p || a[1] < 0 || a[1] >= MSE_BUF || a[2] < 0 || a[3] < 1 || a[3] > (4 << 20) || url_blocked(u)) return 0; return medio_sonda(p, n, u, q->id, (int)a[1], (uint64_t)a[2], (uint32_t)a[3]); }      /* SOMA_1039 */
    case 8: if (!medio_es(p, n)) return 0; s_ma.dur_ms = a[0] > 0 && a[0] < 0x7FFFFFFF ? (int)a[0] : 0; return 1;      /* lo que dura, para los mandos de la ventana */
    case 21: {                                                           /* lo que mide, y si ya se ha visto algo de el: cambia su sitio en la pagina */
        int32_t v = a[0] > 0 && a[1] > 0 && a[0] < 32768 && a[1] < 65536 ? (int32_t)(a[0] << 16 | a[1]) : 0; uint16_t f = (uint16_t)(a[2] ? n->f2 | F2_V_YA : n->f2 & ~F2_V_YA); if (n->tag != WT_VIDEO || (n->idens == v && n->f2 == f)) return 0;
        n->idens = v; n->f2 = f; n->flags |= WNF_DIRTY; wd_gen++; p->recoloca = 1; wl_marca(n, 0); if (!p->need_style) p->need_style = 2; return 1; }
    case 20: if (!medio_es(p, n)) return 0; s_ma.pausa = 1; return 1;      /* ha acabado o va a otro sitio: quieto, con la ultima imagen a la vista */
    case 23: { if (!medio_es(p, n)) return 0; wu_copy(s_ma.sub, txt ? txt : "", sizeof s_ma.sub); s_ma.sub_arr = a[0] != 0; struct wpage *q = p; q->gen++; while (q->marco_de && (q = pag_de(q->marco_de))) q->gen++; return 1; }      /* SOMA_1039: subtitulos */
    case 9: return p->t_gesto && now_ms() - p->t_gesto < 5000 ? 2 : p->user_acted != 0;
    case 10: return mse_nuevo(p);
    }
    if (!(M = mse_de((int)a[0])) || M->p != p) return -1;
    if (op == 11) { for (int i = 0; i < MSE_BUF; i++) if (!M->b[i]) { M->b[i] = (struct mse_buf *)kmalloc(sizeof(struct mse_buf)); if (!M->b[i]) return -1; memset(M->b[i], 0, sizeof *M->b[i]); return i; } return -1; }
    if (op == 16) { M->fin = a[1] != 0; return 1; }
    if (op == 17) { if (s_ma.tipo == 2 && s_ma.S.id == M->id) medio_para(); for (int i = 0; i < 16; i++) if (s_mse[i] == M) mse_libera(i); return 1; }
    if (a[1] < 0 || a[1] >= MSE_BUF || !(B = M->b[a[1]])) return -1;
    switch (op) {
    case 12: { if (!msb_sitio(B, s_ma.tipo == 2 && s_ma.S.id == M->id ? s_ma.pos : a[5])) return -2; if (!d) return 1; struct mse_vent V = { a[2], a[3], a[4] }; return msb_mete(B, d, dn, &V); }
    case 22: return d ? msb_entero(B, d, dn) : -1;                        /* SOMA_1039 */
    case 13: mp_borra(&B->v, a[2], a[3]); mp_borra(&B->a, a[2], a[3]); return 1;
    case 14: {                                                           /* si lleva imagen y sonido, lo que haya de los dos */
        int64_t x[128], y[128]; int k = 0; if (B->v.hay && !B->a.hay) return mp_ratos(&B->v, o, max); if (!B->v.hay) return mp_ratos(&B->a, o, max);
        int nx = mp_ratos(&B->v, x, 128), ny = mp_ratos(&B->a, y, 128); for (int i = 0, j = 0; i < nx && j < ny && k + 2 <= max;) { int64_t s = x[i] > y[j] ? x[i] : y[j], e = x[i + 1] < y[j + 1] ? x[i + 1] : y[j + 1]; if (s < e) { o[k++] = s; o[k++] = e; } if (x[i + 1] < y[j + 1]) i += 2; else j += 2; }
        return k; }
    case 15: wb_free(&B->pend); B->roto = 0; return 1;
    case 18: { struct mse_ini *q = B->v.hay ? &B->v.in[B->v.ini] : 0; o[0] = B->v.hay; o[1] = B->a.hay; o[2] = q ? q->w : 0; o[3] = q ? q->h : 0; o[4] = B->dur_us; o[5] = B->cifrado; return 6; }
    case 19: if (s_ma.tipo == 2 && s_ma.S.id == M->id && (s_ma.S.v == &B->v || s_ma.S.a == &B->a)) medio_para(); M->b[a[1]] = 0; msb_libera(B); return 1;
    }
    return -1;
}

/* ---- la ventana. wp_medio: como tiene que estar el reproductor; v: la pagina que se ve */
int wp_medio(struct wpage *v, struct wp_medio_st *o)
{
    memset(o, 0, sizeof *o); o->gen = s_ma.gen; if (!s_ma.tipo) return 0;
    struct wnode *n = s_ma.n; if (n->uid != s_ma.uid || !pag_viva(s_ma.p)) { medio_para(); o->gen = s_ma.gen; return 0; }
    o->elem = s_ma.elem; o->tipo = s_ma.tipo; o->pausa = s_ma.pausa; o->vol = s_ma.vol; o->salto = s_ma.salto; o->salto_ms = s_ma.salto_ms; o->dur_ms = s_ma.dur_ms; o->gesto = s_ma.gesto; o->mandos = wd_attr(n, "controls") != 0; o->url = s_ma.url;
    o->ajuste = !n->st ? 1 : n->st->obj_fit == 2 ? 2 : n->st->obj_fit == 0 ? 0 : 1;
    int x, y, w, h, dx = 0, dy = 0; struct wpage *c = s_ma.p; if (n->tag != WT_VIDEO || !c->lay || c->lay_busy) return 1;
    if (!wl_node_rect(c->lay, n, &x, &y, &w, &h) || w < 16 || h < 16) return 1;
    for (int g = 0; g < 5 && c != v; g++) {                              /* dentro de un marco: donde cae en la pagina de fuera */
        struct wpage *q = c->marco_de ? pag_de(c->marco_de) : 0; struct wlcaja k; if (!q || !q->lay || q->lay_busy || !wl_caja(q->lay, c->marco_n, q->sx, q->sy, &k)) return 1;
        dx += q->sx + k.x + k.bl + k.pl - c->sx; dy += q->sy + k.y + k.bt + k.pt - c->sy; c = q;
    }
    if (c != v) return 1;                                                /* en una pestana que no se ve: suena, y ya esta */
    o->x = x + dx; o->y = y + dy; o->w = w; o->h = h; return 1;
}
int wl_medio_hueco(const struct wnode *n) { return s_ma.tipo && s_ma.n == n && n->uid == s_ma.uid && s_ma.vis; }
const char *wl_medio_sub(const struct wnode *n, int *arriba) { if (!wl_medio_hueco(n) || !s_ma.sub[0]) return 0; *arriba = s_ma.sub_arr; return s_ma.sub; }      /* SOMA_1039 */
/* por donde va el reproductor. est: VPS_* (1 cargando, 2 en marcha, 3 acabado, 4 error); fl: 1 en pausa, 2 esperando datos, 4 con sonido */
void wp_medio_estado(uint32_t gen, int est, int pos_ms, int dur_ms, int fl, int w, int h, const char *err)
{
    if (gen != s_ma.gen || !s_ma.tipo) return;
    struct wpage *p = s_ma.p; int antes = s_ma.est; s_ma.est = est; s_ma.fl = fl; s_ma.t_est = now_ms(); if (est == 2 || est == 3) s_ma.pos = (int64_t)pos_ms * 1000;
    (void)antes; int vis = est == 2 || est == 3 ? w > 0 && h > 0 ? 1 : s_ma.vis : est == 1 ? s_ma.vis : 0; if (vis != s_ma.vis) { s_ma.vis = vis; p->gen++; struct wpage *q = p; while (q->marco_de && (q = pag_de(q->marco_de))) q->gen++; }      /* empieza a verse, o deja: hay que pintar el hueco (o la portada) */
    if (!pag_viva(p) || !p->js || s_ma.n->uid != s_ma.uid) { medio_para(); return; }
    struct wnode *n = s_ma.n; if (est == 0) { medio_para(); p->gen++; wjs_medio_ev(p->js, n, 2, 0, 0, 0, 0, 0, 0); return; }      /* se lo han quitado: otra aplicacion */
    wjs_medio_ev(p->js, n, 1, est, pos_ms, dur_ms, fl, ((int64_t)w << 32) | (uint32_t)h, err);
}
/* los mandos que pinta la ventana. que: 1 seguir o parar, 2 saltar a ms */
void wp_medio_orden(uint32_t gen, int que, int ms) { if (que == 10) { if (gen == s_ma.gen && s_ma.tipo) { struct wpage *p = s_ma.p; if (p->doc->llena) wp_completa_fuera(p); else llena_pon(p, s_ma.n); } return; }      /* SOMA_1037: el boton de los mandos */
    if (gen == s_ma.gen && s_ma.tipo && s_ma.p->js) { s_ma.p->user_acted = 1; s_ma.p->t_gesto = now_ms(); wjs_medio_ev(s_ma.p->js, s_ma.n, 4, que, ms, 0, 0, 0, 0); } }
