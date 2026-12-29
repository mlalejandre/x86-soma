/* SOMA_963_TRANSFORMA: pintar una caja (con todo lo de dentro) girada, escalada, sesgada o medio transparente. Incluido en web_layout.c.
 * El trozo se dibuja aparte y se coloca con su matriz. */
static void zona_mete(struct wzona *z, int x0, int y0, int x1, int y1) { if (x0 < z->x0) z->x0 = x0; if (y0 < z->y0) z->y0 = y0; if (x1 > z->x1) z->x1 = x1; if (y1 > z->y1) z->y1 = y1; }
static void zona_corta(struct wzona *z, int x0, int y0, int x1, int y1) { if (z->x0 < x0) z->x0 = x0; if (z->y0 < y0) z->y0 = y0; if (z->x1 > x1) z->x1 = x1; if (z->y1 > y1) z->y1 = y1; }
/* el rectangulo que contiene a z tras la matriz m, cuyo origen esta en x, y */
static struct wzona zona_mat(const struct wzona *z, const struct wmat *m, int x, int y, int mas)
{
    struct wzona q = { 1 << 29, 1 << 29, -(1 << 29), -(1 << 29) };
    for (int i = 0; i < 4; i++) {
        int64_t px = (i & 1 ? z->x1 : z->x0) - x, py = (i & 2 ? z->y1 : z->y0) - y, tx = (m->a * px + m->c * py + m->e) >> 16, ty = (m->b * px + m->d * py + m->f) >> 16;
        const int64_t T = 1 << 28; tx = tx > T ? T : tx < -T ? -T : tx; ty = ty > T ? T : ty < -T ? -T : ty;
        zona_mete(&q, x + (int)tx - mas, y + (int)ty - mas, x + (int)tx + 1 + mas, y + (int)ty + 1 + mas);
    }
    return q;
}
/* lo que ocupa a la vista b con lo de dentro (sombras y absolutos incluidos), con su borde en x, y */
static void caja_zona(struct wlay *L, struct wbox *b, int x, int y, struct wzona *z, int prof)
{
    const struct wstyle *s = b->st; int anon = (b->flags & BF_ANON) != 0;
    if (prof > 80 || web_stack_left() < 4000 || (s && !anon && s->display == D_NONE)) return;
    struct wzona yo = { x, y, x + b->w, y + b->h };
    if (s && !anon) {
        if (s->shadow_color >> 24) { int g = s->shadow_blur + s->shadow_spread; zona_mete(&yo, x + s->shadow_x - g, y + s->shadow_y - g, x + b->w + s->shadow_x + g, y + b->h + s->shadow_y + g); }
        for (int k = 0; k < 4; k++) if (s->xsh_c[k] >> 24) { int g = s->xsh_b[k] + s->xsh_s[k]; zona_mete(&yo, x + s->xsh_x[k] - g, y + s->xsh_y[k] - g, x + b->w + s->xsh_x[k] + g, y + b->h + s->xsh_y[k] + g); }
    }
    if (!(s && !anon && (s->overflow_x || s->overflow_y))) {
        for (int i = 0; i < b->nfrags; i++) { const struct wfrag *f = &b->frags[i]; zona_mete(&yo, x + f->x - 2, y + f->y - f->asc - 2, x + f->x + f->w + 4, y + f->y + f->dsc + 2); }
        for (struct wbox *c = b->first; c; c = c->next) if (!(c->flags & BF_ABS)) caja_zona(L, c, x + c->x + c->rdx, y + c->y + c->rdy, &yo, prof + 1);
        for (int i = 0; i < b->nitems; i++) { struct wbox *c = b->items[i].box; if (c && (b->items[i].type == II_ATOM || b->items[i].type == II_FLOAT)) caja_zona(L, c, x + c->x + c->rdx, y + c->y + c->rdy, &yo, prof + 1); }
        for (struct wbox *c = b->abs_chain; c; c = c->abs_next) if (!(c->flags & BF_FIXED)) caja_zona(L, c, x + c->x + c->rdx, y + c->y + c->rdy, &yo, prof + 1);
    }
    struct wmat m; if (prof && s && !anon && s->tf_cx && wc_tf_matriz(s, b->w, b->h, 1, &m)) yo = zona_mat(&yo, &m, x, y, 0);
    zona_mete(z, yo.x0, yo.y0, yo.x1, yo.y1);
}
/* SOMA_1107_GRUPOS: mix-blend-mode mezcla con lo que hay pintado DENTRO de su contexto de apilamiento, no con lo de detras (CSS Compositing, 2.1). Aqui se recuerda como estaba
 * el lienzo al empezar cada contexto: donde sigue igual, el elemento cae sobre nada y se pinta tal cual. Leaflet pone plus-lighter a los trozos del mapa: mezclados con el
 * blanco de la pagina salian blancos (openstreetmap.org y todos los mapas hechos con el). Los fondos opacos pintados dentro se apuntan, por si son del mismo color. */
struct wais { const uint32_t *px; int x0, y0, w, h, no; uint32_t col; struct wzona t[24]; int nt; };
static struct wais s_ais[16]; static int s_nais; static uint32_t *s_aisb[16]; static size_t s_aisn[16]; static struct wbox *s_sin_ais;
static struct wais *ais_mete(const uint32_t *px, int x0, int y0, int w, int h, uint32_t col) { if (s_nais >= 16) return 0; struct wais *a = &s_ais[s_nais++]; a->px = px; a->x0 = x0; a->y0 = y0; a->w = w; a->h = h; a->col = col & 0xFFFFFF; a->nt = 0; a->no = 0; return a; }
static void ais_tapa(const struct wpt *P, int x, int y, int w, int h)
{
    struct wais *a = &s_ais[s_nais - 1]; struct wzona z = { x, y, x + w, y + h }; zona_corta(&z, P->cx0, P->cy0, P->cx1, P->cy1); if (z.x0 >= z.x1 || z.y0 >= z.y1) return;
    if (a->nt < 24) a->t[a->nt++] = z; else a->no = 1;                    /* demasiados: se mezcla como antes */
}
static int ais_nada(int x, int y, uint32_t d)                            /* en ese punto el contexto no ha pintado nada */
{
    if (!s_nais) return 0;
    const struct wais *a = &s_ais[s_nais - 1]; if (a->no) return 0;
    if (a->px) { if (x < a->x0 || y < a->y0 || x >= a->x0 + a->w || y >= a->y0 + a->h || ((a->px[(size_t)(y - a->y0) * a->w + (x - a->x0)] ^ d) & 0xFFFFFF)) return 0; } else if ((a->col ^ d) & 0xFFFFFF) return 0;
    for (int i = 0; i < a->nt; i++) if (x >= a->t[i].x0 && x < a->t[i].x1 && y >= a->t[i].y0 && y < a->t[i].y1) return 0;
    return 1;
}
static void paint_ais(struct wpt *P, struct wbox *b, int ox, int oy, int alpha, int depth)
{
    int x0 = P->cx0 > 0 ? P->cx0 : 0, y0 = P->cy0 > 0 ? P->cy0 : 0, w = P->cx1 - x0, h = P->cy1 - y0, k = s_nais; struct wais *a = 0;
    if (w > 0 && h > 0 && k < 16 && (int64_t)w * h <= 9000000) {
        size_t n = (size_t)w * (size_t)h; if (s_aisn[k] < n) { if (s_aisb[k]) kfree(s_aisb[k]); s_aisb[k] = (uint32_t *)kmalloc((n + n / 4) * 4u); s_aisn[k] = s_aisb[k] ? n + n / 4 : 0; }
        if (s_aisb[k] && fb_read_rect(x0, y0, w, h, s_aisb[k])) a = ais_mete(s_aisb[k], x0, y0, w, h, 0);
    }
    s_sin_ais = b; paint_box(P, b, ox, oy, alpha, depth); if (a) s_nais = k;
}
static uint32_t *s_capa[14][2]; static size_t s_capa_n[14][2]; static int s_capa_prof;   /* los bufer se quedan para el cuadro siguiente */
static uint32_t *capa_buf(int k, size_t n)
{
    if (s_capa_prof >= 12) return 0;
    uint32_t **b = &s_capa[s_capa_prof][k]; size_t *t = &s_capa_n[s_capa_prof][k];
    if (*t < n) { if (*b) kfree(*b); *b = (uint32_t *)kmalloc((n + n / 4) * 4u); *t = *b ? n + n / 4 : 0; }
    return *b;
}
static struct wbox *s_sin_tf, *s_tf_raiz;                                          /* la que se esta pintando ya dentro de su capa */
static int capa_pinta(struct wpt *P, struct wbox *b, int ox, int oy, int depth, uint32_t *buf, const struct wzona *z, uint32_t fondo)
{
    int w = z->x1 - z->x0, h = z->y1 - z->y0;
    if (!fb_capa_mete(buf, (uint32_t)w, (uint32_t)h)) return 0;
    if (!fb_firma) for (size_t i = 0, n = (size_t)w * (size_t)h; i < n; i++) buf[i] = fondo;
    struct wpt Q = *P; Q.cx0 = 0; Q.cy0 = 0; Q.cx1 = w; Q.cy1 = h; Q.tx0 = Q.ty0 = 0; Q.tx1 = w; Q.ty1 = h; Q.st -= z->y0; Q.sb -= z->y0; Q.vx -= z->x0; Q.vy -= z->y0; Q.bg = fondo & 0xFFFFFF;
    struct wbox *a = s_sin_tf, *t = s_tf_raiz; s_sin_tf = s_tf_raiz = b; s_capa_prof++;      /* s_tf_raiz: SOMA_1125: la caja que se esta volcando */
    clip_apply(&Q); int na = s_nais; (void)ais_mete(0, 0, 0, 0, 0, fondo);
    paint_box(&Q, b, ox - z->x0, oy - z->y0, 255, depth); s_nais = na; s_capa_prof--; s_sin_tf = a; s_tf_raiz = t; fb_capa_saca(); return 1;
}
/* ---- SOMA_1308_GUARDADO: lo de dentro, ya pintado ----
 * Una caja que se mueve, gira, crece o aparece con transform y opacity lleva dentro siempre lo mismo, y se pintaba todo otra vez (dos veces: sobre negro y sobre blanco) en cada cuadro. La pasada
 * de firmas (SOMA_1132) ya da un numero de lo que se pinta dentro: si es el de la vez anterior, se guarda pintado y solo se coloca. Vale unicamente al pintar justo despues de esa pasada
 * (L->guarda): en otro momento lo de dentro puede haber cambiado sin que se haya mirado */
#define GU_N 24
#define GU_MAX 3000000                                                  /* puntos de una caja; y ocho de esas en total */
static struct wguard { uint64_t h; uint32_t *px; size_t n; int w, a, veces; uint32_t uso; } s_gu[GU_N]; static uint32_t s_gureloj;
static struct { const struct wbox *b; uint64_t h; } s_gm[64]; static int s_gmn;      /* de esta pasada: que caja, que numero */
/* la zona entera de la caja, para guardarla. 0 = demasiado grande, o dentro de otra que se vuelca aparte */
static int gu_zona(const struct wzona *l, struct wzona *z) { z->x0 = l->x0 - 1; z->y0 = l->y0 - 1; z->x1 = l->x1 + 1; z->y1 = l->y1 + 1; const int64_t w = z->x1 - z->x0, h = z->y1 - z->y0; return !s_capa_prof && w > 0 && h > 0 && w <= 8000 && h <= 8000 && w * h <= GU_MAX; }
static void gu_apunta(const struct wbox *b, uint64_t h, int w, int a)
{
    if (s_gmn < 64) { s_gm[s_gmn].b = b; s_gm[s_gmn++].h = h; }
    int k = 0; for (int i = 0; i < GU_N; i++) { if (s_gu[i].h == h && s_gu[i].w == w && s_gu[i].a == a) { s_gu[i].veces++; s_gu[i].uso = ++s_gureloj; return; } if (s_gu[i].uso < s_gu[k].uso) k = i; }
    if (s_gu[k].px) kfree(s_gu[k].px);
    memset(&s_gu[k], 0, sizeof s_gu[k]); s_gu[k].h = h; s_gu[k].w = w; s_gu[k].a = a; s_gu[k].veces = 1; s_gu[k].uso = ++s_gureloj;
}
/* de negro y blanco a color por su alfa */
static void nb_alfa(uint32_t *N, const uint32_t *B, size_t n) { for (size_t i = 0; i < n; i++) { if (N[i] == B[i]) { N[i] |= 0xFF000000u; continue; } int a = 255 - ((int)((B[i] >> 8) & 255) - (int)((N[i] >> 8) & 255)); if (a < 0) a = 0; if (a > 255) a = 255; N[i] = a ? (N[i] & 0xFFFFFF) | (uint32_t)a << 24 : 0; } }
/* lo de dentro de b en la zona z (la de gu_zona), guardado de antes o pintado ahora. 0 = que se pinte como siempre */
static const uint32_t *gu_trae(struct wpt *P, struct wbox *b, int ox, int oy, int depth, const struct wzona *z)
{
    if (!P->L->guarda) return 0;
    const int w = z->x1 - z->x0, a = z->y1 - z->y0; struct wguard *g = 0; for (int i = 0; i < s_gmn && !g; i++) if (s_gm[i].b == b) for (int k = 0; k < GU_N; k++) if (s_gu[k].h == s_gm[i].h && s_gu[k].w == w && s_gu[k].a == a) g = &s_gu[k];
    if (!g || g->veces < 2) return 0;
    if (g->px) return g->px;
    const size_t n = (size_t)w * (size_t)a; size_t t = n; for (int k = 0; k < GU_N; k++) t += s_gu[k].n;
    for (; t > 8 * (size_t)GU_MAX;) { struct wguard *v = 0; for (int k = 0; k < GU_N; k++) if (s_gu[k].px && (!v || s_gu[k].uso < v->uso)) v = &s_gu[k]; if (!v) break; t -= v->n; kfree(v->px); v->px = 0; v->n = 0; }
    uint32_t *N = (uint32_t *)kmalloc(n * 4), *B = N ? capa_buf(1, n) : 0; const int gu = P->L->guarda; P->L->guarda = 0;      /* lo de dentro de el, no */
    if (!B || !capa_pinta(P, b, ox, oy, depth, N, z, 0xFF000000u) || !capa_pinta(P, b, ox, oy, depth, B, z, 0xFFFFFFFFu)) { P->L->guarda = gu; if (N) kfree(N); return 0; }
    P->L->guarda = gu; nb_alfa(N, B, n); g->px = N; g->n = n; return N;
}
/* de n puntos premultiplicados, k/256 hacia el segundo */
static inline uint32_t gu_mez(uint32_t p, uint32_t q, uint32_t k) { if (p == q) return p; return ((((p & 0xFF00FF) * (256 - k) + (q & 0xFF00FF) * k) >> 8) & 0xFF00FF) | (((p >> 8 & 0xFF00FF) * (256 - k) + (q >> 8 & 0xFF00FF) * k) & 0xFF00FF00u); }
static void recta_pinta(const uint32_t *N, int w, int h, const struct wmat *v, const struct wzona *d, int x, int y, int zx, int zy, int alpha)
{
    static uint32_t R[PF_MAX + 2]; uint32_t fila[512]; int de = -9; uint32_t dt = 999;      /* R: la fila de N entre dos, con un punto vacio a cada lado */
    for (int py = d->y0; py < d->y1; py++) {
        const int64_t fy = v->d * (py - y) + v->f + v->d / 2 - 32768 + (int64_t)(y - zy) * 65536; const int sy = (int)(fy >> 16); const uint32_t t = (uint32_t)(fy >> 8) & 255; if (sy < -1 || sy >= h) continue;
        if (sy != de || t != dt) {
            const uint32_t *a = sy >= 0 ? N + (size_t)sy * (size_t)w : 0, *b = sy + 1 < h ? N + (size_t)(sy + 1) * (size_t)w : 0; R[0] = R[w + 1] = 0; de = sy; dt = t;
            if (!t && a) memcpy(R + 1, a, (size_t)w * 4); else for (int i = 0; i < w; i++) R[i + 1] = gu_mez(a ? a[i] : 0, b ? b[i] : 0, t);
        }
        int64_t fx = v->a * (d->x0 - x) + v->e + v->a / 2 - 32768 + (int64_t)(x - zx) * 65536;
        for (int px = d->x0; px < d->x1; px += 512) {
            int k = d->x1 - px; uint32_t hay = 0; if (k > 512) k = 512;
            for (int i = 0; i < k; i++, fx += v->a) { const int sx = (int)(fx >> 16); if (sx < -1 || sx >= w) { fila[i] = 0; continue; } hay |= fila[i] = gu_mez(R[sx + 1], R[sx + 2], (uint32_t)(fx >> 8) & 255); }
            if (hay) fb_mezcla_pre(px, py, fila, k, (uint32_t)alpha);
        }
    }
}
static void paint_tf(struct wpt *P, struct wbox *b, int ox, int oy, int x, int y, int alpha, int depth)
{
    struct wmat m, v; const struct wstyle *s = b->st;
    if (!wc_tf_matriz(s, b->w, b->h, 1, &m)) { struct wbox *a = s_sin_tf; s_sin_tf = b; paint_box(P, b, ox, oy, alpha, depth); s_sin_tf = a; return; }
    if ((s->no_dorso && m.dorso) || !wc_mat_inv(&m, &v)) return;
    struct wzona l = { x, y, x + b->w, y + b->h }; caja_zona(P->L, b, x, y, &l, 0); if (b->ln) zona_capas(P->L, b, x, y, P->vx, P->vy, &l);
    struct wzona d = zona_mat(&l, &m, x, y, 1); zona_corta(&d, P->cx0, P->cy0, P->cx1, P->cy1);
    if (d.x0 >= d.x1 || d.y0 >= d.y1) return;
    struct wzona z = zona_mat(&d, &v, x, y, 2); zona_corta(&z, l.x0 - 1, l.y0 - 1, l.x1 + 1, l.y1 + 1);      /* solo lo que acaba a la vista */
    struct wzona zg; const int entera = gu_zona(&l, &zg); const uint32_t *G = 0;      /* SOMA_1308_GUARDADO */
    if (entera && (fb_firma || (G = gu_trae(P, b, ox, oy, depth, &zg)))) z = zg;
    int w = z.x1 - z.x0, h = z.y1 - z.y0; if (w <= 0 || h <= 0 || w > 8000 || h > 8000 || (int64_t)w * h > 6000000) return;
    size_t n = (size_t)w * (size_t)h; uint32_t *N = G ? (uint32_t *)(uintptr_t)G : capa_buf(0, n), *B = G ? 0 : capa_buf(1, n);
    if (fb_firma) {                                                      /* SOMA_1132_FIRMA: lo de dentro, cuentas y donde cae */
        if (!N || !capa_pinta(P, b, ox, oy, depth, N, &z, 0xFF000000u)) return;
        const uint64_t dentro = fb_firma_grupo() ^ (uint64_t)(uint32_t)(z.x0 - x) << 32 ^ (uint32_t)(z.y0 - y); if (entera) gu_apunta(b, dentro, w, h);
        uint64_t f = fb_firma_de(fb_firma_grupo() + (uint32_t)alpha, &m.a, 6 * sizeof m.a); int q[2] = { z.x0 - x, z.y0 - y }; f = fb_firma_de(f, q, sizeof q); clip_apply(P); fb_firma_op(d.x0, d.y0, d.x1 - d.x0, d.y1 - d.y0, f); return;
    }
    /* dos veces: sobre negro y sobre blanco. Lo de negro ya es el color por su alfa, y la diferencia da el alfa (texto, sombras, fotos...) */
    if (!G) { if (!N || !B || !capa_pinta(P, b, ox, oy, depth, N, &z, 0xFF000000u) || !capa_pinta(P, b, ox, oy, depth, B, &z, 0xFFFFFFFFu)) return; nb_alfa(N, B, n); }
    clip_apply(P); uint32_t fila[512];
    if (!v.b && !v.c && w <= PF_MAX) { recta_pinta(N, w, h, &v, &d, x, y, z.x0, z.y0, alpha); return; }      /* solo crece o se mueve: por filas */
    for (int py = d.y0; py < d.y1; py++) {
        int64_t fx = v.a * (d.x0 - x) + v.c * (py - y) + v.e + (v.a + v.c) / 2 - 32768 + (int64_t)(x - z.x0) * 65536, fy = v.b * (d.x0 - x) + v.d * (py - y) + v.f + (v.b + v.d) / 2 - 32768 + (int64_t)(y - z.y0) * 65536;
        for (int px = d.x0; px < d.x1; px += 512) {
            int k = d.x1 - px, hay = 0; if (k > 512) k = 512;
            for (int i = 0; i < k; i++, fx += v.a, fy += v.b) {
                int sx = (int)(fx >> 16), sy = (int)(fy >> 16); uint32_t u = (uint32_t)(fx >> 8) & 255, t = (uint32_t)(fy >> 8) & 255;
                if (sx < -1 || sy < -1 || sx >= w || sy >= h) { fila[i] = 0; continue; }
                uint32_t p00 = sx >= 0 && sy >= 0 ? N[(size_t)sy * w + sx] : 0, p10 = sx + 1 < w && sy >= 0 ? N[(size_t)sy * w + sx + 1] : 0, p01 = sx >= 0 && sy + 1 < h ? N[(size_t)(sy + 1) * w + sx] : 0, p11 = sx + 1 < w && sy + 1 < h ? N[(size_t)(sy + 1) * w + sx + 1] : 0;
                if (p00 == p10 && p00 == p01 && p00 == p11) { fila[i] = p00; hay |= p00 != 0; continue; }
                uint32_t w11 = u * t >> 8, w10 = u - w11, w01 = t - w11, w00 = 256 - u - t + w11;
                uint32_t rb = (((p00 & 0xFF00FF) * w00 + (p10 & 0xFF00FF) * w10 + (p01 & 0xFF00FF) * w01 + (p11 & 0xFF00FF) * w11) >> 8) & 0xFF00FF;
                uint32_t ag = ((p00 >> 8 & 0xFF00FF) * w00 + (p10 >> 8 & 0xFF00FF) * w10 + (p01 >> 8 & 0xFF00FF) * w01 + (p11 >> 8 & 0xFF00FF) * w11) & 0xFF00FF00u;
                fila[i] = rb | ag; hay |= fila[i] != 0;
            }
            if (hay) fb_mezcla_pre(px, py, fila, k, (uint32_t)alpha);
        }
    }
}
/* opacidad de un grupo: lo de dentro se pinta entero y se funde de una vez con lo que habia (antes cada cosa iba medio transparente por su
 * cuenta y se veian unas a traves de otras). 0 = no se pudo */
static int paint_grupo(struct wpt *P, struct wbox *b, int ox, int oy, int x, int y, int alpha, int depth)
{
    struct wzona l = { x, y, x + b->w, y + b->h }; caja_zona(P->L, b, x, y, &l, 0); if (b->ln) zona_capas(P->L, b, x, y, P->vx, P->vy, &l);
    struct wzona zg; if (b->st->capa && gu_zona(&l, &zg)) {              /* SOMA_1308_GUARDADO: animandose (y solo entonces: el resultado de las dos cuentas puede variar en un punto) */
        struct wzona o = zg; zona_corta(&o, P->cx0, P->cy0, P->cx1, P->cy1); const int w = zg.x1 - zg.x0, h = zg.y1 - zg.y0; if (o.x0 >= o.x1 || o.y0 >= o.y1) return 1;
        if (fb_firma) {
            uint32_t *N = capa_buf(0, (size_t)w * (size_t)h); if (!N || !capa_pinta(P, b, ox, oy, depth, N, &zg, 0xFF000000u)) return 1;
            gu_apunta(b, fb_firma_grupo() ^ (uint64_t)(uint32_t)(zg.x0 - x) << 32 ^ (uint32_t)(zg.y0 - y), w, h); clip_apply(P); fb_firma_op(o.x0, o.y0, o.x1 - o.x0, o.y1 - o.y0, fb_firma_grupo() * 31 + (uint32_t)alpha + 0x130800000000ull); return 1;
        }
        const uint32_t *G = gu_trae(P, b, ox, oy, depth, &zg);
        if (!G) { zg = o; const size_t n = (size_t)(o.x1 - o.x0) * (size_t)(o.y1 - o.y0); uint32_t *N = capa_buf(0, n), *B = capa_buf(1, n); if (!N || !B || !capa_pinta(P, b, ox, oy, depth, N, &zg, 0xFF000000u) || !capa_pinta(P, b, ox, oy, depth, B, &zg, 0xFFFFFFFFu)) return 1; nb_alfa(N, B, n); G = N; }
        clip_apply(P); for (int py = o.y0; py < o.y1; py++) fb_mezcla_pre(o.x0, py, G + (size_t)(py - zg.y0) * (size_t)(zg.x1 - zg.x0) + (o.x0 - zg.x0), o.x1 - o.x0, (uint32_t)alpha);
        return 1;
    }
    zona_corta(&l, P->cx0 > 0 ? P->cx0 : 0, P->cy0 > 0 ? P->cy0 : 0, P->cx1, P->cy1);
    int w = l.x1 - l.x0, h = l.y1 - l.y0; if (w <= 0 || h <= 0) return 1;
    if ((int64_t)w * h > 9000000) return 0;
    uint32_t *A = capa_buf(0, (size_t)w * (size_t)h); if (!A || !fb_read_rect(l.x0, l.y0, w, h, A)) return 0;
    struct wbox *a = s_sin_tf; s_sin_tf = b; s_capa_prof++; int na = s_nais; (void)ais_mete(A, l.x0, l.y0, w, h, 0); paint_box(P, b, ox, oy, 255, depth); s_nais = na; s_capa_prof--; s_sin_tf = a;
    clip_apply(P); fb_funde(l.x0, l.y0, w, h, A, (uint32_t)alpha); return 1;
}
