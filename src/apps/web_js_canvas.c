/* SOMA_526_CANVAS: <canvas> 2D de verdad.
 *
 * Antes getContext('2d') devolvia un objeto con todos los metodos vacios: las graficas (Chart.js...), los juegos y los editores
 * de imagen no dibujaban nada. Ahora cada canvas tiene su mapa de pixeles (ARGB con alfa sin premultiplicar) y aqui esta lo que
 * pinta en el:
 *   - trazados (moveTo, lineTo, curvas de Bezier, arc, arcTo, ellipse, rect, roundRect) aplanados en coordenadas del canvas con la
 *     transformacion actual (translate, scale, rotate, transform, setTransform);
 *   - relleno con regla nonzero o evenodd y antialias (4 subfilas por pixel y cobertura horizontal exacta);
 *   - trazo con grosor, extremos (butt, round, square), uniones (miter, round, bevel), miterLimit y discontinuas (setLineDash);
 *   - colores CSS, degradados lineales, radiales y conicos, dibujos repetidos (createPattern), globalAlpha y todos los globalCompositeOperation;
 *   - sombras y filter (SOMA_1011): el dibujo se hace en un lienzo aparte y web_lienzo.inc lo junta con lo que hay;
 *   - clip() con cualquier trazado (mascara de cobertura), save() y restore();
 *   - fillText y measureText con las fuentes del navegador (tambien girado o escalado), drawImage desde <img> u otro canvas,
 *     getImageData, putImageData y createImageData.
 * Todo con enteros (coordenadas en 1/256 de pixel) salvo la transformacion, que va en f64 de software como el resto del motor.
 * El texto y las imagenes de la pagina llegan por wd_canvas (web_html.c): este archivo esta tambien en programas sin maquetador. */
#include "web_px.h"
#include "web_js_i.h"
#include "web_css.h"
#include "web_font.h"

/* SOMA_1011: toDataURL('image/jpeg'): el codificador de las capturas, con otro nombre: asi el proceso del navegador lo lleva dentro */
#define jpeg_encode_rgb cv_jpeg
size_t cv_jpeg(const uint32_t *argb, int w, int h, int stride, int quality, uint8_t *out, size_t cap);
#define uvc_std_dht_build dht_norma
#include "../core/jpeg_dht.inc"
#include "../core/jpeg_enc.c"
#undef uvc_std_dht_build
#undef jpeg_encode_rgb

#define CV_MAXDIM   8192
#define CV_MAXPIX   (4096u * 4096u)
/* bytes de pixeles entre todos los canvas. SOMA_1136: un tercio de la memoria del navegador (antes, 64 MB fijos: una escena en 3D saca cada textura de
 * un ImageBitmap, y con dieciseis de 1024x1024 ya no cabian) */
extern size_t kheap_max_bytes(void);
static uint32_t cv_total(void) { const size_t m = kheap_max_bytes() / 3; return m < (64u << 20) ? 64u << 20 : m > (1024u << 20) ? 1024u << 20 : (uint32_t)m; }
#define CV_MAXPTS   (1u << 20)
#define CV_NSTOP    16
#define CV_NDASH    16
#define CV_STACK    32
#define ARG(i) ((i) < argc ? args[i] : jundef())

struct cvgrad { int kind; f64 x0, y0, r0, x1, y1, r1; int n; uint16_t off[CV_NSTOP]; uint32_t col[CV_NSTOP]; };
struct cvpat { int ref, w, h, rep; uint32_t *px; };                     /* SOMA_1011: rep: bit 0 a lo ancho, bit 1 a lo alto */
struct cvpaint { uint32_t col; int grad; struct cvgrad g; struct cvpat *pat; f64 pm[6]; };
struct cvmask { int ref; uint8_t *m; };
struct cvst {
    f64 m[6]; struct cvpaint fill, stroke; f64 lw, miter; int alpha, cap, join, comp, smooth;
    char fam[96]; int fpeso;                        /* SOMA_995: la familia, por si es de la pagina */
    int fpx, ffl, align, base; int ndash; f64 dash[CV_NDASH]; f64 dashoff; struct cvmask *mask;
    uint32_t scol; f64 sdx, sdy; int sig; const void *fil;   /* SOMA_1011: sombra (sig: desviacion en 1/16 de pixel) y filtro */
};
struct cvs {
    struct cvs *next; struct wdoc *d; struct wnode *n; int w, h; uint32_t *px;
    struct cvst st; struct cvst *stk; int sp;
    int32_t *pp; uint8_t *pf; uint32_t np, cap;     /* trazado: puntos en 1/256 px del canvas; pf bit 0 = empieza subtrazado, bit 1 = cerrado */
    uint32_t sub0; f64 ux, uy, sx0, sy0; int has;   /* inicio del subtrazado, ultimo punto (espacio del usuario), inicio del subtrazado */
    int32_t *pp2; uint8_t *pf2; uint32_t np2, cap2, sub02; f64 ux2, uy2, sx02, sy02; uint32_t *capa; int suc[4], crudo;   /* SOMA_1011: el lienzo aparte y lo que tiene sucio; crudo: sin el (clearRect) */
    void *gl; int glw, glh;             /* SOMA_1136: su contexto de WebGL (src/user/gl) */
    int has2, aparte;   /* trazado guardado mientras se usa un Path2D */
    uint32_t gen;                       /* SOMA_1300: el numero de su ultimo dibujo */
    uint64_t *th; uint8_t *ts; int tx, ty;   /* SOMA_1301_LIENZO: por cuadros de 64 x 64: lo que habia la ultima vez que se miro, y si se ha dibujado encima desde entonces */
};
static struct cvs *g_cv; static uint32_t g_cv_bytes;
void (*wcv_gl_libera)(void *g); void (*wcv_gl_pinta)(void *g, uint32_t *px, int w, int h, int pantalla);   /* SOMA_1136_WEBGL: los pone gljs.c */

/* ------------------------------------------------------------ f64 */
static f64 N(int64_t v) { return f64_from_i64(v); }
static f64 fadd(f64 a, f64 b) { return f64_add(a, b); }
static f64 fsub(f64 a, f64 b) { return f64_sub(a, b); }
static f64 fmul(f64 a, f64 b) { return f64_mul(a, b); }
static f64 num(struct jrt *rt, jv v) { f64 x = js_tonum(rt, v); return f64_is_finite(x) ? x : F64_NAN; }
static int ok3(f64 a, f64 b, f64 c) { return !f64_is_nan(a) && !f64_is_nan(b) && !f64_is_nan(c); }
static int32_t fx(f64 a)                                    /* a 1/256, saturado */
{
    f64 v = fmul(a, N(256)); if (f64_is_nan(v)) return 0;
    int64_t r = f64_to_i64(f64_floor(fadd(v, 0x3FE0000000000000ULL)));
    return r > 0x3FFFFFFF ? 0x3FFFFFFF : r < -0x3FFFFFFF ? -0x3FFFFFFF : (int32_t)r;
}
static void xf(const f64 *m, f64 x, f64 y, f64 *ox, f64 *oy) { *ox = fadd(fadd(fmul(m[0], x), fmul(m[2], y)), m[4]); *oy = fadd(fadd(fmul(m[1], x), fmul(m[3], y)), m[5]); }
static void mmul(f64 *m, const f64 *t)                      /* m = m * t */
{
    f64 r[6];
    r[0] = fadd(fmul(m[0], t[0]), fmul(m[2], t[1])); r[1] = fadd(fmul(m[1], t[0]), fmul(m[3], t[1]));
    r[2] = fadd(fmul(m[0], t[2]), fmul(m[2], t[3])); r[3] = fadd(fmul(m[1], t[2]), fmul(m[3], t[3]));
    r[4] = fadd(fadd(fmul(m[0], t[4]), fmul(m[2], t[5])), m[4]); r[5] = fadd(fadd(fmul(m[1], t[4]), fmul(m[3], t[5])), m[5]);
    for (int i = 0; i < 6; i++) m[i] = r[i];
}
static f64 mscale(const f64 *m)                             /* escala media: raiz de |det| */
{
    f64 d = f64_abs(fsub(fmul(m[0], m[3]), fmul(m[1], m[2]))); return f64_sqrt(d);
}
static uint32_t isqrt64(uint64_t v) { uint64_t r = 0, b = 1ull << 62; while (b > v) b >>= 2; while (b) { if (v >= r + b) { v -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return (uint32_t)r; }

/* ------------------------------------------------------------ canvas */
static void st_init(struct cvst *s)
{
    memset(s, 0, sizeof *s);
    s->m[0] = s->m[3] = F64_ONE; s->fill.col = s->stroke.col = 0xFF000000u; s->lw = F64_ONE; s->miter = N(10); s->alpha = 256;
    s->fpx = 10; s->smooth = 1;
}
static void mask_drop(struct cvmask *k) { if (k && --k->ref <= 0) { if (k->m) kfree(k->m); kfree(k); } }
static int attr_dim(struct wnode *n, const char *a, int dflt)
{
    const char *v = wd_attr(n, a); if (!v) return dflt;
    while (*v == ' ') v++;
    if (*v < '0' || *v > '9') return dflt;
    int x = 0; while (*v >= '0' && *v <= '9' && x < 100000) x = x * 10 + (*v++ - '0');
    return x > CV_MAXDIM ? CV_MAXDIM : x;
}
static void pat_drop(struct cvpat *k) { if (k && --k->ref <= 0) { if (k->px) { kfree(k->px); g_cv_bytes -= (uint32_t)k->w * (uint32_t)k->h * 4u; } kfree(k); } }
static void st_drop(struct cvst *s) { mask_drop(s->mask); pat_drop(s->fill.pat); pat_drop(s->stroke.pat); s->mask = 0; s->fill.pat = s->stroke.pat = 0; }
/* SOMA_1301_LIENZO: se acaba de dibujar en [x0, x1) x [y0, y1). Al pintar la pagina se mira que cuadros han cambiado de verdad (muchos dibujos borran y repiten lo mismo) y solo se
 * vuelve a poner esa parte: antes, por un punto se escalaba y mezclaba el lienzo entero */
static void toca(struct cvs *c, int64_t x0, int64_t y0, int64_t x1, int64_t y1)
{
    if (!c->ts) return;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->w) x1 = c->w;
    if (y1 > c->h) y1 = c->h;
    if (x0 >= x1 || y0 >= y1) return;
    for (int64_t j = y0 >> 6; j <= (y1 - 1) >> 6; j++) memset(c->ts + j * c->tx + (x0 >> 6), 1, (size_t)(((x1 - 1) >> 6) - (x0 >> 6) + 1));
}
static void toca_todo(struct cvs *c) { if (c->ts) memset(c->ts, 1, (size_t)c->tx * (size_t)c->ty); }
static void teselas_fuera(struct cvs *c) { if (c->ts) kfree(c->ts); if (c->th) kfree(c->th); c->ts = 0; c->th = 0; }
static const uint64_t *cv_teselas(const struct wnode *n, int *tx, int *ty)
{
    struct cvs *c = g_cv; while (c && !(c->n == n && c->px)) c = c->next;
    if (!c) return 0;
    if (!c->ts) {
        c->tx = (c->w + 63) >> 6; c->ty = (c->h + 63) >> 6; const size_t k = (size_t)c->tx * (size_t)c->ty;
        c->ts = (uint8_t *)kmalloc(k); c->th = (uint64_t *)kmalloc(k * 8u); if (!c->ts || !c->th) { teselas_fuera(c); return 0; }
        memset(c->ts, 1, k);
    }
    if (c->gl) toca_todo(c);
    for (int j = 0; j < c->ty; j++) for (int i = 0; i < c->tx; i++) {
        uint8_t *s = &c->ts[j * c->tx + i]; if (!*s) continue;
        const int w = c->w - i * 64 < 64 ? c->w - i * 64 : 64, h = c->h - j * 64 < 64 ? c->h - j * 64 : 64; uint64_t a = 0x9E3779B97F4A7C15ull, b = 0xC2B2AE3D27D4EB4Full;
        for (int y = 0; y < h; y++) {
            const uint32_t *p = c->px + (size_t)(j * 64 + y) * (size_t)c->w + (size_t)i * 64; int x = 0;
            for (; x + 4 <= w; x += 4) { a = (a ^ ((uint64_t)p[x] | (uint64_t)p[x + 1] << 32)) * 0xFF51AFD7ED558CCDull; b = (b ^ ((uint64_t)p[x + 2] | (uint64_t)p[x + 3] << 32)) * 0xC4CEB9FE1A85EC53ull; }
            for (; x < w; x++) a = (a ^ p[x]) * 0xFF51AFD7ED558CCDull;
            a ^= a >> 29; b ^= b >> 31;
        }
        c->th[j * c->tx + i] = a ^ (b << 1 | b >> 63); *s = 0;
    }
    *tx = c->tx; *ty = c->ty; return c->th;
}
static void cv_reset(struct cvs *c)
{
    while (c->sp > 0) st_drop(&c->stk[--c->sp]);
    st_drop(&c->st); st_init(&c->st); c->np = 0; c->has = 0;
}
static void cv_free(struct cvs *c)
{
    cv_reset(c); if (c->gl && wcv_gl_libera) wcv_gl_libera(c->gl);
    if (c->px) { kfree(c->px); g_cv_bytes -= (uint32_t)c->w * (uint32_t)c->h * 4u; }
    teselas_fuera(c); if (c->capa) kfree(c->capa);
    if (c->stk) kfree(c->stk);
    if (c->pp) kfree(c->pp);
    if (c->pf) kfree(c->pf);
    if (c->pp2) kfree(c->pp2);
    if (c->pf2) kfree(c->pf2);
    kfree(c);
}
static void cv_doc_free(struct wdoc *d)
{
    struct cvs **pp = &g_cv;
    while (*pp) { struct cvs *c = *pp; if (c->d == d) { *pp = c->next; cv_free(c); } else pp = &c->next; }
}
/* tamano segun los atributos; si cambian, el canvas se borra y vuelve al estado inicial (como en el estandar) */
static int cv_size(struct cvs *c)
{
    int w = attr_dim(c->n, "width", 300), h = attr_dim(c->n, "height", 150);
    if (c->px && w == c->w && h == c->h) return 1;
    if (c->px) { kfree(c->px); g_cv_bytes -= (uint32_t)c->w * (uint32_t)c->h * 4u; c->px = 0; }
    if (c->capa) { kfree(c->capa); c->capa = 0; }
    teselas_fuera(c); cv_reset(c); c->w = w; c->h = h;
    if (w <= 0 || h <= 0 || (uint64_t)w * (uint64_t)h > CV_MAXPIX) return 0;
    uint32_t b = (uint32_t)w * (uint32_t)h * 4u;
    if (g_cv_bytes + b > cv_total()) return 0;
    c->px = (uint32_t *)kmalloc(b); if (!c->px) return 0;
    memset(c->px, 0, b); g_cv_bytes += b; c->gen = ++wd_canvas.serial;
    return 1;
}
static int cv_img(const struct wnode *n, int *w, int *h, const uint32_t **px)   /* para la maquetacion: el canvas como imagen */
{
    for (struct cvs *c = g_cv; c; c = c->next) if (c->n == n && c->px) { if (c->gl) wcv_gl_pinta(c->gl, c->px, c->w, c->h, 1); *w = c->w; *h = c->h; *px = c->px; wd_canvas.suyo = c->gl ? 0 : c->gen; return 1; }
    return 0;
}
static struct cvs *cv_get(struct jrt *rt, jv v)
{
    if (v.t != JT_OBJ || v.u.o->cls != JC_HOST || v.u.o->u.host.kind != 1) return 0;
    struct wnode *n = (struct wnode *)v.u.o->u.host.p;
    if (!n || n->type != WN_ELEM || n->tag != WT_CANVAS) return 0;
    struct cvs *c; for (c = g_cv; c; c = c->next) if (c->n == n && c->d == rt->doc) break;
    if (!c) {
        c = (struct cvs *)kmalloc(sizeof *c); if (!c) return 0;
        memset(c, 0, sizeof *c); c->n = n; c->d = rt->doc; st_init(&c->st);
        c->next = g_cv; g_cv = c;
        wd_canvas.img = cv_img; wd_canvas.teselas = cv_teselas; wd_canvas.doc_free = cv_doc_free;
    }
    cv_size(c); if (c->gl && c->px) wcv_gl_pinta(c->gl, c->px, c->w, c->h, 0);
    return c;
}

/* ------------------------------------------------------------ trazado */
static int pt_add(struct cvs *c, f64 dx, f64 dy, int start)
{
    if (c->np >= c->cap) {
        if (c->cap >= CV_MAXPTS) return 0;
        uint32_t nc = c->cap ? c->cap * 2 : 256;
        int32_t *np = (int32_t *)kmalloc((size_t)nc * 8u); uint8_t *nf = (uint8_t *)kmalloc(nc);
        if (!np || !nf) { if (np) kfree(np); if (nf) kfree(nf); return 0; }
        if (c->np) { memcpy(np, c->pp, (size_t)c->np * 8u); memcpy(nf, c->pf, c->np); }
        if (c->pp) kfree(c->pp);
        if (c->pf) kfree(c->pf);
        c->pp = np; c->pf = nf; c->cap = nc;
    }
    if (start) c->sub0 = c->np;
    c->pp[c->np * 2] = fx(dx); c->pp[c->np * 2 + 1] = fx(dy); c->pf[c->np] = start ? 1 : 0; c->np++;
    return 1;
}
static void p_move(struct cvs *c, f64 x, f64 y)
{
    f64 dx, dy; xf(c->st.m, x, y, &dx, &dy); pt_add(c, dx, dy, 1); c->ux = c->sx0 = x; c->uy = c->sy0 = y; c->has = 1;
}
static void p_line(struct cvs *c, f64 x, f64 y)
{
    if (!c->has) { p_move(c, x, y); return; }
    f64 dx, dy; xf(c->st.m, x, y, &dx, &dy); pt_add(c, dx, dy, 0); c->ux = x; c->uy = y;
}
static void p_close(struct cvs *c)
{
    if (!c->has || c->np == 0) return;
    c->pf[c->sub0] |= 2; p_move(c, c->sx0, c->sy0);
    c->pf[c->np - 1] |= 4;                                  /* punto de arranque tras cerrar: no se dibuja si no sigue nada */
}
static int seg_count(struct cvs *c, f64 x0, f64 y0, f64 x1, f64 y1, f64 x2, f64 y2, f64 x3, f64 y3)
{
    f64 a, b, d, e; int64_t L = 0;
    xf(c->st.m, x0, y0, &a, &b); xf(c->st.m, x1, y1, &d, &e); L += (int64_t)isqrt64((uint64_t)((int64_t)(fx(d) - fx(a)) * (fx(d) - fx(a)) + (int64_t)(fx(e) - fx(b)) * (fx(e) - fx(b))));
    xf(c->st.m, x2, y2, &a, &b); L += (int64_t)isqrt64((uint64_t)((int64_t)(fx(d) - fx(a)) * (fx(d) - fx(a)) + (int64_t)(fx(e) - fx(b)) * (fx(e) - fx(b))));
    xf(c->st.m, x3, y3, &d, &e); L += (int64_t)isqrt64((uint64_t)((int64_t)(fx(d) - fx(a)) * (fx(d) - fx(a)) + (int64_t)(fx(e) - fx(b)) * (fx(e) - fx(b))));
    int n = (int)(L / (256 * 3)); return n < 4 ? 4 : n > 96 ? 96 : n;
}
static void p_bez(struct cvs *c, f64 x1, f64 y1, f64 x2, f64 y2, f64 x3, f64 y3)
{
    if (!c->has) p_move(c, x1, y1);
    f64 x0 = c->ux, y0 = c->uy; int n = seg_count(c, x0, y0, x1, y1, x2, y2, x3, y3);
    for (int i = 1; i <= n; i++) {
        f64 t = f64_div(N(i), N(n)), u = fsub(F64_ONE, t);
        f64 a = fmul(fmul(u, u), u), b = fmul(N(3), fmul(fmul(u, u), t)), d = fmul(N(3), fmul(fmul(u, t), t)), e = fmul(fmul(t, t), t);
        f64 x = fadd(fadd(fmul(a, x0), fmul(b, x1)), fadd(fmul(d, x2), fmul(e, x3)));
        f64 y = fadd(fadd(fmul(a, y0), fmul(b, y1)), fadd(fmul(d, y2), fmul(e, y3)));
        if (i == n) { x = x3; y = y3; }
        p_line(c, x, y);
    }
}
static void p_quad(struct cvs *c, f64 x1, f64 y1, f64 x2, f64 y2)
{
    if (!c->has) p_move(c, x1, y1);
    f64 x0 = c->ux, y0 = c->uy, k = 0x3FE5555555555555ULL;    /* 2/3 */
    p_bez(c, fadd(x0, fmul(k, fsub(x1, x0))), fadd(y0, fmul(k, fsub(y1, y0))), fadd(x2, fmul(k, fsub(x1, x2))), fadd(y2, fmul(k, fsub(y1, y2))), x2, y2);
}
/* elipse (o arco) con centro, radios, giro y angulos; une con lineTo desde el punto actual */
static void p_ellipse(struct cvs *c, f64 cx, f64 cy, f64 rx, f64 ry, f64 rot, f64 a0, f64 a1, int ccw)
{
    f64 two = fmul(N(2), F64_PI), sweep = fsub(a1, a0);
    if (!ccw) { if (!f64_lt(sweep, two)) sweep = two; else { while (f64_lt(sweep, F64_ZERO)) sweep = fadd(sweep, two); } }
    else { if (!f64_lt(f64_neg(sweep), two)) sweep = f64_neg(two); else { while (f64_lt(F64_ZERO, sweep)) sweep = fsub(sweep, two); } }
    f64 sc = mscale(c->st.m), rmax = f64_lt(rx, ry) ? ry : rx;
    int64_t rd = f64_to_i64(fmul(rmax, sc)), spr = rd / 3;           /* tramos por radian */
    if (spr < 2) spr = 2;
    if (spr > 64) spr = 64;
    int64_t n = f64_to_i64(fmul(f64_abs(sweep), N(spr))) + 1;
    if (n < 2) n = 2;
    if (n > 512) n = 512;
    f64 d = f64_div(sweep, N(n)), cd = f64_cos(d), sd = f64_sin(d), ca = f64_cos(a0), sa = f64_sin(a0), cr = f64_cos(rot), sr = f64_sin(rot);
    for (int64_t i = 0; i <= n; i++) {
        f64 ex = fmul(rx, ca), ey = fmul(ry, sa);
        f64 x = fadd(cx, fsub(fmul(ex, cr), fmul(ey, sr))), y = fadd(cy, fadd(fmul(ex, sr), fmul(ey, cr)));
        if (i == 0 && !c->has) p_move(c, x, y); else p_line(c, x, y);
        f64 nca = fsub(fmul(ca, cd), fmul(sa, sd)); sa = fadd(fmul(sa, cd), fmul(ca, sd)); ca = nca;
    }
}
static void p_arcto(struct cvs *c, f64 x1, f64 y1, f64 x2, f64 y2, f64 r)
{
    if (!c->has) { p_move(c, x1, y1); return; }
    f64 x0 = c->ux, y0 = c->uy;
    f64 ax = fsub(x0, x1), ay = fsub(y0, y1), bx = fsub(x2, x1), by = fsub(y2, y1);
    f64 la = f64_sqrt(fadd(fmul(ax, ax), fmul(ay, ay))), lb = f64_sqrt(fadd(fmul(bx, bx), fmul(by, by)));
    f64 cross = fsub(fmul(ax, by), fmul(ay, bx));
    if (f64_eq(r, F64_ZERO) || f64_eq(la, F64_ZERO) || f64_eq(lb, F64_ZERO) || f64_eq(cross, F64_ZERO)) { p_line(c, x1, y1); return; }
    ax = f64_div(ax, la); ay = f64_div(ay, la); bx = f64_div(bx, lb); by = f64_div(by, lb);
    f64 cosv = fadd(fmul(ax, bx), fmul(ay, by)); f64 ang = f64_acos(cosv);          /* angulo entre las dos rectas */
    f64 t = f64_div(r, f64_tan(fmul(ang, 0x3FE0000000000000ULL)));                    /* distancia del vertice a las tangencias */
    f64 tx0 = fadd(x1, fmul(ax, t)), ty0 = fadd(y1, fmul(ay, t)), tx1 = fadd(x1, fmul(bx, t)), ty1 = fadd(y1, fmul(by, t));
    f64 hx = fadd(ax, bx), hy = fadd(ay, by), hl = f64_sqrt(fadd(fmul(hx, hx), fmul(hy, hy)));
    f64 dist = f64_div(r, f64_sin(fmul(ang, 0x3FE0000000000000ULL)));
    f64 cx = fadd(x1, fmul(f64_div(hx, hl), dist)), cy = fadd(y1, fmul(f64_div(hy, hl), dist));
    f64 s0 = f64_atan2(fsub(ty0, cy), fsub(tx0, cx)), s1 = f64_atan2(fsub(ty1, cy), fsub(tx1, cx));
    p_line(c, tx0, ty0);
    p_ellipse(c, cx, cy, r, r, F64_ZERO, s0, s1, f64_lt(F64_ZERO, cross) ? 1 : 0);
}

/* ------------------------------------------------------------ rasterizado */
struct cedge { int32_t x0, y0, x1, y1; int dir; };
struct crast { struct cedge *e; uint32_t ne, cap; int32_t ymin, ymax, xmin, xmax; };
static int ce_add(struct crast *R, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    if (y0 == y1) return 1;
    if (R->ne >= R->cap) {
        uint32_t nc = R->cap ? R->cap * 2 : 256; if (nc > 4u * CV_MAXPTS) return 0;
        struct cedge *ne = (struct cedge *)kmalloc((size_t)nc * sizeof *ne); if (!ne) return 0;
        if (R->ne) memcpy(ne, R->e, (size_t)R->ne * sizeof *ne);
        if (R->e) kfree(R->e);
        R->e = ne; R->cap = nc;
    }
    struct cedge *E = &R->e[R->ne++];
    if (y0 < y1) { E->x0 = x0; E->y0 = y0; E->x1 = x1; E->y1 = y1; E->dir = 1; } else { E->x0 = x1; E->y0 = y1; E->x1 = x0; E->y1 = y0; E->dir = -1; }
    if (E->y0 < R->ymin) R->ymin = E->y0;
    if (E->y1 > R->ymax) R->ymax = E->y1;
    int32_t a = x0 < x1 ? x0 : x1, b = x0 < x1 ? x1 : x0;
    if (a < R->xmin) R->xmin = a;
    if (b > R->xmax) R->xmax = b;
    return 1;
}
static void cr_init(struct crast *R) { memset(R, 0, sizeof *R); R->ymin = R->xmin = 0x7FFFFFFF; R->ymax = R->xmax = -0x7FFFFFFF; }
static void cr_free(struct crast *R) { if (R->e) kfree(R->e); R->e = 0; R->ne = R->cap = 0; }
static void cr_poly(struct crast *R, const int32_t *p, int n)    /* poligono cerrado */
{
    for (int i = 0; i < n; i++) { int j = i + 1 == n ? 0 : i + 1; ce_add(R, p[i * 2], p[i * 2 + 1], p[j * 2], p[j * 2 + 1]); }
}
static void cr_path(struct crast *R, const struct cvs *c)        /* subtrazados del trazado actual, cerrados para rellenar */
{
    uint32_t i = 0;
    while (i < c->np) {
        uint32_t s = i++; while (i < c->np && !(c->pf[i] & 1)) i++;
        if (i - s >= 2) {
            for (uint32_t k = s; k + 1 < i; k++) ce_add(R, c->pp[k * 2], c->pp[k * 2 + 1], c->pp[(k + 1) * 2], c->pp[(k + 1) * 2 + 1]);
            ce_add(R, c->pp[(i - 1) * 2], c->pp[(i - 1) * 2 + 1], c->pp[s * 2], c->pp[s * 2 + 1]);
        }
    }
}
static void sort_edges(struct cedge *e, uint32_t n)             /* por y0 (Shell) */
{
    static const uint32_t gaps[] = { 1750, 701, 301, 132, 57, 23, 10, 4, 1 };
    for (int g = 0; g < 9; g++) { uint32_t h = gaps[g]; for (uint32_t i = h; i < n; i++) { struct cedge t = e[i]; uint32_t j = i; while (j >= h && e[j - h].y0 > t.y0) { e[j] = e[j - h]; j -= h; } e[j] = t; } }
}

/* fuente de color de un pixel (straight ARGB) */
struct csrc { const struct cvpaint *p; uint32_t lut[1024]; int64_t gx0, gy0, gdx, gdy, glen2; int64_t gr0, gr1; int kind; int64_t iv[6]; int liso, suave, sh; int64_t rx, ry, rA, rr, rd; };
static uint32_t lerp_col(uint32_t a, uint32_t b, int t)          /* t 0..256 */
{
    uint32_t r = 0; for (int s = 0; s < 32; s += 8) { int x = (int)((a >> s) & 255), y = (int)((b >> s) & 255); r |= (uint32_t)((x * 256 + (y - x) * t + 128) >> 8 & 255) << s; } return r;
}
static int inversa(const f64 *m, int64_t *o)                    /* SOMA_1011: la inversa de m, en 1/65536; 0 = no tiene */
{
    f64 det = fsub(fmul(m[0], m[3]), fmul(m[1], m[2])), k = N(65536); if (f64_eq(det, F64_ZERO) || f64_is_nan(det)) return 0;
    k = f64_div(k, det); o[0] = f64_to_i64(fmul(m[3], k)); o[1] = f64_to_i64(fmul(f64_neg(m[2]), k)); o[2] = f64_to_i64(fmul(f64_neg(m[1]), k)); o[3] = f64_to_i64(fmul(m[0], k));
    o[4] = f64_to_i64(fmul(fsub(fmul(m[2], m[5]), fmul(m[3], m[4])), k)); o[5] = f64_to_i64(fmul(fsub(fmul(m[1], m[4]), fmul(m[0], m[5])), k)); return 1;
}
static void src_init(struct csrc *S, const struct cvpaint *p, const struct cvst *st)
{
    S->p = p; S->kind = p->pat ? 5 : p->grad ? p->g.kind : 0; S->suave = st->smooth;
    if (!S->kind) return;
    if (S->kind == 5) { f64 m[6]; for (int i = 0; i < 6; i++) m[i] = st->m[i]; mmul(m, p->pm); if (!inversa(m, S->iv)) S->kind = 6; S->liso = !S->suave || (S->iv[0] == 65536 && S->iv[3] == 65536 && !S->iv[1] && !S->iv[2] && !((S->iv[4] | S->iv[5]) & 0xFFFF)); return; }
    const struct cvgrad *g = &p->g;
    for (int i = 0; i < 1024; i++) {
        int t = i * 1024 / 1023; uint32_t col = g->col[0];
        if (g->n > 0 && t >= g->off[g->n - 1]) col = g->col[g->n - 1];
        else for (int k = 0; k + 1 < g->n; k++) if (t >= g->off[k] && t <= g->off[k + 1]) { int span = g->off[k + 1] - g->off[k]; col = span ? lerp_col(g->col[k], g->col[k + 1], ((t - g->off[k]) * 256 + span / 2) / span) : g->col[k + 1]; break; }
        if (g->n == 0) col = 0;
        S->lut[i] = col;
    }
    if (S->kind == 1) {
        f64 ax, ay, bx, by; xf(st->m, g->x0, g->y0, &ax, &ay); xf(st->m, g->x1, g->y1, &bx, &by);        /* SOMA_1011: con la transformacion de cuando se pinta, no la de cuando se eligio */
        S->gx0 = fx(ax); S->gy0 = fx(ay); S->gdx = (int64_t)fx(bx) - S->gx0; S->gdy = (int64_t)fx(by) - S->gy0;
        if (st->m[1] != F64_ZERO || st->m[2] != F64_ZERO || st->m[0] != st->m[3]) {                       /* girado o estirado: la franja va con la figura */
            int64_t v[6]; if (!inversa(st->m, v)) { S->kind = 6; return; }
            f64 dx = fsub(g->x1, g->x0), dy = fsub(g->y1, g->y0), k = N(65536); int64_t X = fx(dx), Y = fx(dy); (void)k;
            S->gdx = (X * v[0] + Y * v[2]) / 65536; S->gdy = (X * v[1] + Y * v[3]) / 65536; S->glen2 = X * X + Y * Y;
        } else S->glen2 = S->gdx * S->gdx + S->gdy * S->gdy;
        if (!S->glen2) S->kind = 6;
        return;
    }
    if (!inversa(st->m, S->iv)) { S->kind = 6; return; }
    if (S->kind == 4) { S->gx0 = fx(g->x0); S->gy0 = fx(g->y0); f64 t = f64_mod(g->r0, fmul(F64_PI, N(2))); if (f64_lt(t, F64_ZERO)) t = fadd(t, fmul(F64_PI, N(2))); S->rA = f64_to_i64(f64_div(fmul(t, N(180000)), F64_PI)); return; }
    /* radial, entre dos circulos cualesquiera; con menos decimales cuanto mayor, para que los cuadrados quepan en 64 bits */
    S->gx0 = fx(g->x0); S->gy0 = fx(g->y0); S->gdx = (int64_t)fx(g->x1) - S->gx0; S->gdy = (int64_t)fx(g->y1) - S->gy0; S->gr0 = fx(g->r0); S->gr1 = fx(g->r1);
    S->rA = 0;
}
static int64_t s_raiz(__int128 v) { int sh = 0; if (v <= 0) return 0; while (v >> 62) { v >>= 2; sh++; } return (int64_t)isqrt64((uint64_t)v) << sh; }
static uint32_t pat_px(const struct cvpat *q, int64_t x, int64_t y)
{
    if (q->rep & 1) { x %= q->w; if (x < 0) x += q->w; } else if (x < 0 || x >= q->w) return 0;
    if (q->rep & 2) { y %= q->h; if (y < 0) y += q->h; } else if (y < 0 || y >= q->h) return 0;
    return q->px[(size_t)y * (size_t)q->w + (size_t)x];
}
static inline uint32_t entre(uint32_t a, uint32_t b, uint32_t c, uint32_t d, int fx8, int fy8)    /* SOMA_1011: cuatro pixeles (alfa sin premultiplicar), entre los cuatro */
{
    if (a == b && a == c && a == d) return a;
    if (!((a | b | c | d) >> 24)) return 0;
    uint32_t w[4] = { (uint32_t)((256 - fx8) * (256 - fy8)), (uint32_t)(fx8 * (256 - fy8)), (uint32_t)((256 - fx8) * fy8), (uint32_t)(fx8 * fy8) }, p[4] = { a, b, c, d }; if ((a & b & c & d) >> 24 == 255) return px_entre_opacos(a, b, c, d, w);      /* SOMA_1300 */
    uint64_t A = 0, q[3] = { 0, 0, 0 };
    for (int i = 0; i < 4; i++) { uint64_t k = (uint64_t)w[i] * (p[i] >> 24); A += k; for (int j = 0; j < 3; j++) q[j] += k * ((p[i] >> (8 * j)) & 255); }
    if (!A) return 0;
    uint32_t o = (uint32_t)((A + 32768) >> 16) << 24; for (int j = 0; j < 3; j++) o |= (uint32_t)((q[j] + A / 2) / A) << (8 * j); return o;
}
static uint32_t src_at(const struct csrc *S, int x, int y)
{
    if (!S->kind) return S->p->col;
    if (S->kind == 6) return 0;
    int64_t px = (int64_t)x * 256 + 128, py = (int64_t)y * 256 + 128, t;
    if (S->kind == 1) t = ((px - S->gx0) * S->gdx + (py - S->gy0) * S->gdy) * 1023 / S->glen2;
    else {
        int64_t u = ((S->iv[0] * px + S->iv[1] * py) >> 8) + S->iv[4], v = ((S->iv[2] * px + S->iv[3] * py) >> 8) + S->iv[5];      /* en 1/65536, en el espacio de la figura */
        if (S->kind == 5) {
            const struct cvpat *q = S->p->pat; if (S->liso) return pat_px(q, u >> 16, v >> 16);
            u -= 32768; v -= 32768; int64_t a = u >> 16, b = v >> 16; return entre(pat_px(q, a, b), pat_px(q, a + 1, b), pat_px(q, a, b + 1), pat_px(q, a + 1, b + 1), (int)((u >> 8) & 255), (int)((v >> 8) & 255));
        }
        int64_t dx = (u >> 8) - S->gx0, dy = (v >> 8) - S->gy0;
        if (S->kind == 4) { int64_t g = (int64_t)wc_atan2(dy, dx) - S->rA; g %= 360000; if (g < 0) g += 360000; t = g * 1023 / 360000; }
        else {
            /* |p - t d| = r0 + t dr: la mayor t con radio no negativo */
            __int128 A = (__int128)S->gdx * S->gdx + (__int128)S->gdy * S->gdy, B, C; int64_t dr = S->gr1 - S->gr0; A -= (__int128)dr * dr; B = (__int128)dx * S->gdx + (__int128)dy * S->gdy + (__int128)S->gr0 * dr; C = (__int128)dx * dx + (__int128)dy * dy - (__int128)S->gr0 * S->gr0;
            if (!S->gdx && !S->gdy) { int64_t d = isqrt64((uint64_t)(dx * dx + dy * dy)); if (!dr) return 0; t = (d - S->gr0) * 1023 / dr; }
            else {
                int n = 0; int64_t T[2], a = (int64_t)(A >> 8), b = (int64_t)(B >> 8);
                if (!a) { if (!b) return 0; T[n++] = (int64_t)(C >> 8) * 1023 / (2 * b); }
                else { __int128 D = B * B - A * C; if (D < 0) return 0; int64_t q = s_raiz(D) >> 8, z0 = (b + q) * 1023 / a, z1 = (b - q) * 1023 / a; T[n++] = z0 > z1 ? z0 : z1; T[n++] = z0 > z1 ? z1 : z0; }
                int ok = 0; t = 0; for (int i = 0; i < n && !ok; i++) if (S->gr0 * 1023 + T[i] * dr >= 0) { t = T[i]; ok = 1; }
                if (!ok) return 0;
            }
        }
    }
    if (t < 0) t = 0;
    if (t > 1023) t = 1023;
    return S->lut[t];
}
static inline uint32_t blend(uint32_t d, uint32_t s, int a, int op)     /* a: alfa efectivo del origen 0..255 */
{
    int da = (int)(d >> 24);
    if (op == 3) { int na = da * (255 - a) / 255; return (d & 0xFFFFFFu) | ((uint32_t)na << 24); }   /* destination-out */
    if (op == 2) return (s & 0xFFFFFFu) | ((uint32_t)a << 24);                                          /* copy */
    if (op == 1) { uint32_t t = d; d = (s & 0xFFFFFFu) | ((uint32_t)a << 24); s = t; a = da; da = (int)(d >> 24); }   /* destination-over: el destino encima */
    if (op == 4) {                                                                                       /* lighter */
        int na = da + a; if (na > 255) na = 255; if (!na) return 0;
        uint32_t r = 0; for (int sh = 0; sh < 24; sh += 8) { int v = (int)(((d >> sh) & 255) * (uint32_t)da + ((s >> sh) & 255) * (uint32_t)a) / na; r |= (uint32_t)(v > 255 ? 255 : v) << sh; }
        return r | ((uint32_t)na << 24);
    }
    if (a >= 255) return (s & 0xFFFFFFu) | 0xFF000000u;
    if (a <= 0) return d;
    int oa = a + da * (255 - a) / 255; if (oa <= 0) return 0;
    uint32_t r = 0;
    for (int sh = 0; sh < 24; sh += 8) {
        int sc = (int)((s >> sh) & 255), dc = (int)((d >> sh) & 255);
        int v = (sc * a + dc * da * (255 - a) / 255) / oa; r |= (uint32_t)(v > 255 ? 255 : v) << sh;
    }
    return r | ((uint32_t)oa << 24);
}
static void ensucia(struct cvs *c, int x0, int y0, int x1, int y1) { int *z = c->suc; if (x0 < z[0]) z[0] = x0; if (y0 < z[1]) z[1] = y0; if (x1 > z[2]) z[2] = x1; if (y1 > z[3]) z[3] = y1; }
/* SOMA_1011: hay dibujos que no van directos: con sombra, con filtro o con una operacion que mira todo el lienzo. Se hacen aparte y se juntan.
 * for (cv_fase F = aparta(c); sigue(c, &F); ) dibuja; */
struct cvfase { int n, comp; uint32_t *px; struct cvmask *mk; f64 tx, ty; int fase; };
static struct cvfase aparta(struct cvs *c)
{
    struct cvst *s = &c->st; struct cvfase F; memset(&F, 0, sizeof F); int so = (s->scol >> 24) && (s->sig || !f64_eq(s->sdx, F64_ZERO) || !f64_eq(s->sdy, F64_ZERO)); F.fase = -1;
    if (c->crudo || !c->px || !wd_canvas.junta || !(so || s->fil || s->comp == 2 || s->comp > 4)) return F;
    if (!c->capa) { c->capa = (uint32_t *)kmalloc((size_t)c->w * (size_t)c->h * 4u); if (!c->capa) return F; memset(c->capa, 0, (size_t)c->w * (size_t)c->h * 4u); }
    F.fase = so ? 1 : 2; F.comp = s->comp; F.px = c->px; F.mk = s->mask; F.tx = s->m[4]; F.ty = s->m[5]; return F;
}
static int sigue(struct cvs *c, struct cvfase *F)               /* 1 = a dibujar (otra vez) */
{
    struct cvst *s = &c->st; if (F->fase < 0) return !F->n++;
    if (F->n++) {
        c->px = F->px; s->comp = F->comp; s->mask = F->mk; s->m[4] = F->tx; s->m[5] = F->ty;
        if (s->fil || s->comp == 2 || s->comp > 4) toca_todo(c); else { const int g = F->fase == 1 ? s->sig * 3 / 16 + 4 : 0; toca(c, (int64_t)c->suc[0] - g, (int64_t)c->suc[1] - g, (int64_t)c->suc[2] + g, (int64_t)c->suc[3] + g); }
        (void)wd_canvas.junta(c->px, c->capa, c->w, c->h, c->suc, s->mask ? s->mask->m : 0, s->comp, s->fil, F->fase == 1 ? s->scol : 0, F->fase == 1 ? s->sig : 0);
        for (int y = c->suc[1]; y < c->suc[3]; y++) if (c->suc[2] > c->suc[0]) memset(c->capa + (size_t)y * (size_t)c->w + c->suc[0], 0, (size_t)(c->suc[2] - c->suc[0]) * 4u);
        if (F->fase++ == 2) return 0;
    }
    c->suc[0] = c->w; c->suc[1] = c->h; c->suc[2] = c->suc[3] = 0; c->px = c->capa; s->comp = 0; s->mask = 0;
    if (F->fase == 1) { s->m[4] = fadd(F->tx, s->sdx); s->m[5] = fadd(F->ty, s->sdy); }
    return 1;
}
/* compone una fila: cov[i] 0..256 para x = x0 + i */
static void comp_row(struct cvs *c, const struct csrc *S, int y, int x0, int x1, const uint16_t *cov)
{
    const struct cvst *st = &c->st; const uint8_t *mk = st->mask ? st->mask->m + (size_t)y * (size_t)c->w : 0;
    uint32_t *row = c->px + (size_t)y * (size_t)c->w; if (c->px == c->capa) ensucia(c, x0, y, x1, y + 1);
    if (!S->kind && !mk && (st->comp == 0 || st->comp == 3)) {              /* SOMA_1300_PIXELES: un color liso, lo de casi todos los dibujos: por tramos enteros y sin divisiones */
        const uint32_t s = S->p->col, lleno = (s & 0xFFFFFFu) | 0xFF000000u; const int A = (int)(s >> 24) * st->alpha / 256;
        for (int x = x0; x < x1;) {
            const int cv = cov[x - x0], a = cv == 256 ? A : (int)((s >> 24) * (uint32_t)cv / 256u) * st->alpha / 256; int z = x + 1; while (z < x1 && cov[z - x0] == cv) z++;
            if (a <= 0) { x = z; continue; }
            if (st->comp == 3) { if (a >= 255) for (; x < z; x++) row[x] &= 0xFFFFFFu; else for (; x < z; x++) row[x] = blend(row[x], s, a, 3); }
            else if (a >= 255) for (; x < z; x++) row[x] = lleno;
            else for (; x < z; x++) { const uint32_t d = row[x]; row[x] = d >> 24 == 255 ? px_sobre_opaco(d, s, (uint32_t)a) : !(d >> 24) ? (s & 0xFFFFFFu) | (uint32_t)a << 24 : blend(d, s, a, 0); }
        }
        return;
    }
    if (S->kind == 1 && S->glen2 > 0 && !st->comp) {                         /* SOMA_1300: un degradado recto: el sitio en la tabla avanza sumando (cociente y resto), sin dividir en cada punto */
        const int64_t N = (((int64_t)x0 * 256 + 128 - S->gx0) * S->gdx + ((int64_t)y * 256 + 128 - S->gy0) * S->gdy) * 1023, dN = 256 * S->gdx * 1023, G = S->glen2;
        int64_t q = N / G, rs = N % G, dq = dN / G, dr = dN % G; if (rs < 0) { rs += G; q--; }
        if (dr < 0) { dr += G; dq--; }
        for (int x = x0; x < x1; x++, q += dq, rs += dr) {
            if (rs >= G) { rs -= G; q++; }
            int cv = cov[x - x0]; if (mk) cv = cv * mk[x] / 255;
            if (!cv) continue;
            const uint32_t s = S->lut[q < 0 ? 0 : q > 1023 ? 1023 : q]; const int a = (int)((s >> 24) * (uint32_t)cv / 256u) * st->alpha / 256; if (a <= 0) continue;
            row[x] = a >= 255 ? (s & 0xFFFFFFu) | 0xFF000000u : row[x] >> 24 == 255 ? px_sobre_opaco(row[x], s, (uint32_t)a) : blend(row[x], s, a, 0);
        }
        return;
    }
    for (int x = x0; x < x1; x++) {
        int cv = cov[x - x0]; if (!cv) continue;
        if (mk) { cv = cv * mk[x] / 255; if (!cv) continue; }
        uint32_t s = src_at(S, x, y); int a = (int)((s >> 24) * (uint32_t)cv / 256u) * st->alpha / 256;
        if (a <= 0 && c->st.comp != 2) continue;
        row[x] = c->st.comp == 0 && row[x] >> 24 == 255 && a < 255 ? px_sobre_opaco(row[x], s, (uint32_t)a) : blend(row[x], s, a, c->st.comp);
    }
}
/* mode 0: pinta con S; mode 1: nueva mascara de recorte (out, w*h) */
static void raster(struct cvs *c, struct crast *R, int evenodd, const struct csrc *S, uint8_t *mout)
{
    if (!R->ne || !c->px) return;
    int W = c->w, H = c->h;
    int ya = R->ymin >> 8, yb = (R->ymax + 255) >> 8, xa = R->xmin >> 8, xb = ((R->xmax + 255) >> 8) + 1;
    if (ya < 0) ya = 0;
    if (yb > H) yb = H;
    if (xa < 0) xa = 0;
    if (xb > W) xb = W;
    if (ya >= yb || xa >= xb) return;
    sort_edges(R->e, R->ne);
    if (!mout && c->px != c->capa) toca(c, xa, ya, xb, yb);
    int span = xb - xa;
    int32_t *acc = (int32_t *)kmalloc((size_t)(span + 2) * 8u); uint16_t *cov = (uint16_t *)kmalloc((size_t)(span + 2) * 2u);
    struct { int32_t x; int dir; } *xs = 0; uint32_t xcap = 64; xs = kmalloc(xcap * sizeof *xs);
    uint32_t *act = (uint32_t *)kmalloc((size_t)R->ne * 4u);
    if (!acc || !cov || !xs || !act) goto out;
    int32_t *part = acc + span + 2;
    uint32_t nact = 0, next = 0; int glo = 0, ghi = 0, recta = 0;
    for (int y = ya; y < yb; y++) {
        /* SOMA_1300: si la fila de antes solo tenia lados verticales y ninguno empieza ni acaba en esta, es la misma: un rectangulo se calcula una vez */
        if (recta && !mout && (next >= R->ne || R->e[next].y0 >= y * 256 + 256)) {
            uint32_t i = 0; while (i < nact && R->e[act[i]].y1 >= y * 256 + 256) i++;
            if (i == nact) { if (ghi > glo) comp_row(c, S, y, xa + glo, xa + ghi, cov); continue; }
        }
        recta = 0;
        memset(acc, 0, (size_t)(span + 2) * 8u);
        int lo = span, hi = 0;
        for (int sub = 0; sub < 4; sub++) {
            int32_t ys = y * 256 + 32 + sub * 64;
            while (next < R->ne && R->e[next].y0 <= ys) act[nact++] = next++;
            uint32_t k = 0, nx = 0;
            for (uint32_t i = 0; i < nact; i++) {
                const struct cedge *E = &R->e[act[i]];
                if (E->y1 <= ys) continue;
                act[k++] = act[i];
                if (E->y0 > ys) continue;
                if (nx >= xcap) { uint32_t nc = xcap * 2; void *nb = kmalloc(nc * sizeof *xs); if (!nb) break; memcpy(nb, xs, xcap * sizeof *xs); kfree(xs); xs = nb; xcap = nc; }
                xs[nx].x = E->x0 + (int32_t)((int64_t)(ys - E->y0) * (E->x1 - E->x0) / (E->y1 - E->y0)); xs[nx].dir = E->dir; nx++;
            }
            nact = k;
            for (uint32_t i = 1; i < nx; i++) { int32_t tx = xs[i].x; int td = xs[i].dir; uint32_t j = i; while (j > 0 && xs[j - 1].x > tx) { xs[j] = xs[j - 1]; j--; } xs[j].x = tx; xs[j].dir = td; }
            int wind = 0; int32_t start = 0;
            for (uint32_t i = 0; i < nx; i++) {
                int was = evenodd ? (wind & 1) : wind != 0;
                wind += evenodd ? 1 : xs[i].dir;
                int now = evenodd ? (wind & 1) : wind != 0;
                if (!was && now) start = xs[i].x;
                else if (was && !now) {
                    int32_t a = start - xa * 256, b = xs[i].x - xa * 256;
                    if (a < 0) a = 0;
                    if (b > span * 256) b = span * 256;
                    if (b > a) {
                        int ia = a >> 8, ib = b >> 8;
                        if (ia == ib) part[ia] += b - a;
                        else { part[ia] += 256 - (a & 255); acc[ia + 1] += 256; acc[ib] -= 256; if (ib < span) part[ib] += b & 255; }
                        if (ia < lo) lo = ia;
                        if (ib + 1 > hi) hi = ib + 1;
                    }
                }
            }
        }
        if (hi > span) hi = span;
        if (!mout) { recta = 1; for (uint32_t i = 0; i < nact && recta; i++) { const struct cedge *E = &R->e[act[i]]; recta = E->x0 == E->x1 && E->y0 <= y * 256 && E->y1 >= y * 256 + 256; } glo = lo; ghi = hi; }
        if (lo >= hi) { if (mout) memset(mout + (size_t)y * W, 0, (size_t)W); continue; }
        int32_t run = 0;
        for (int i = 0; i < lo; i++) run += acc[i];
        for (int i = lo; i < hi; i++) { run += acc[i]; int v = (run + part[i]) / 4; cov[i - lo] = (uint16_t)(v < 0 ? 0 : v > 256 ? 256 : v); }
        if (mout) {
            uint8_t *mr = mout + (size_t)y * W; const uint8_t *old = c->st.mask ? c->st.mask->m + (size_t)y * W : 0;
            memset(mr, 0, (size_t)W);
            for (int i = lo; i < hi; i++) { int v = cov[i - lo] * 255 / 256; if (old) v = v * old[xa + i] / 255; mr[xa + i] = (uint8_t)v; }
        } else comp_row(c, S, y, xa + lo, xa + hi, cov);
    }
    if (mout) { for (int y = 0; y < ya; y++) memset(mout + (size_t)y * W, 0, (size_t)W); for (int y = yb; y < H; y++) memset(mout + (size_t)y * W, 0, (size_t)W); }
out:
    if (acc) kfree(acc);
    if (cov) kfree(cov);
    if (xs) kfree(xs);
    if (act) kfree(act);
}

/* ------------------------------------------------------------ trazo */
static void poly_ccw(int32_t *p, int n)            /* todos con la misma orientacion: nonzero los une sin agujeros */
{
    int64_t a = 0; for (int i = 0; i < n; i++) { int j = i + 1 == n ? 0 : i + 1; a += (int64_t)p[i * 2] * p[j * 2 + 1] - (int64_t)p[j * 2] * p[i * 2 + 1]; }
    if (a < 0) for (int i = 0; i < n / 2; i++) { int32_t tx = p[i * 2], ty = p[i * 2 + 1]; p[i * 2] = p[(n - 1 - i) * 2]; p[i * 2 + 1] = p[(n - 1 - i) * 2 + 1]; p[(n - 1 - i) * 2] = tx; p[(n - 1 - i) * 2 + 1] = ty; }
}
static void add_circle(struct crast *R, int32_t cx, int32_t cy, int32_t r)
{
    int n = r < 512 ? 12 : r < 2048 ? 20 : 32; int32_t p[64];
    static const int16_t cs[32][2] = { {16384,0},{16069,3196},{15137,6270},{13623,9102},{11585,11585},{9102,13623},{6270,15137},{3196,16069},{0,16384},{-3196,16069},{-6270,15137},{-9102,13623},{-11585,11585},{-13623,9102},{-15137,6270},{-16069,3196},{-16384,0},{-16069,-3196},{-15137,-6270},{-13623,-9102},{-11585,-11585},{-9102,-13623},{-6270,-15137},{-3196,-16069},{0,-16384},{3196,-16069},{6270,-15137},{9102,-13623},{11585,-11585},{13623,-9102},{15137,-6270},{16069,-3196} };
    for (int i = 0; i < n; i++) { int k = i * 32 / n; p[i * 2] = cx + (int32_t)((int64_t)r * cs[k][0] / 16384); p[i * 2 + 1] = cy + (int32_t)((int64_t)r * cs[k][1] / 16384); }
    poly_ccw(p, n); cr_poly(R, p, n);
}
struct stk { struct crast *R; int32_t hw; int cap, join; int64_t mlim; /* miterLimit * 256 */ };
/* polilinea abierta o cerrada (puntos en 1/256) */
static void stroke_poly(const struct stk *K, const int32_t *p, int n, int closed)
{
    /* quita puntos repetidos */
    int m = 0; int32_t *q = (int32_t *)kmalloc((size_t)(n + 1) * 8u); if (!q) return;
    for (int i = 0; i < n; i++) { if (m && q[(m - 1) * 2] == p[i * 2] && q[(m - 1) * 2 + 1] == p[i * 2 + 1]) continue; q[m * 2] = p[i * 2]; q[m * 2 + 1] = p[i * 2 + 1]; m++; }
    if (closed && m > 1 && q[0] == q[(m - 1) * 2] && q[1] == q[(m - 1) * 2 + 1]) m--;
    int32_t hw = K->hw;
    if (m == 1) { if (K->cap == 1) add_circle(K->R, q[0], q[1], hw); else if (K->cap == 2) { int32_t r[8] = { q[0] - hw, q[1] - hw, q[0] + hw, q[1] - hw, q[0] + hw, q[1] + hw, q[0] - hw, q[1] + hw }; poly_ccw(r, 4); cr_poly(K->R, r, 4); } kfree(q); return; }
    if (m < 2) { kfree(q); return; }
    int nseg = closed ? m : m - 1;
    for (int s = 0; s < nseg; s++) {
        int a = s, b = (s + 1) % m;
        int64_t x0 = q[a * 2], y0 = q[a * 2 + 1], x1 = q[b * 2], y1 = q[b * 2 + 1], dx = x1 - x0, dy = y1 - y0;
        int64_t L = isqrt64((uint64_t)(dx * dx + dy * dy)); if (!L) continue;
        int64_t nx = -dy * hw / L, ny = dx * hw / L;
        if (!closed && K->cap == 2) {   /* square: alarga los extremos */
            int64_t ex = dx * hw / L, ey = dy * hw / L;
            if (s == 0) { x0 -= ex; y0 -= ey; }
            if (s == nseg - 1) { x1 += ex; y1 += ey; }
        }
        int32_t r[8] = { (int32_t)(x0 + nx), (int32_t)(y0 + ny), (int32_t)(x1 + nx), (int32_t)(y1 + ny), (int32_t)(x1 - nx), (int32_t)(y1 - ny), (int32_t)(x0 - nx), (int32_t)(y0 - ny) };
        poly_ccw(r, 4); cr_poly(K->R, r, 4);
    }
    /* uniones */
    int j0 = closed ? 0 : 1, j1 = closed ? m : m - 1;
    for (int v = j0; v < j1; v++) {
        int a = (v - 1 + m) % m, b = (v + 1) % m;
        int64_t vx = q[v * 2], vy = q[v * 2 + 1];
        int64_t d0x = vx - q[a * 2], d0y = vy - q[a * 2 + 1], d1x = q[b * 2] - vx, d1y = q[b * 2 + 1] - vy;
        int64_t l0 = isqrt64((uint64_t)(d0x * d0x + d0y * d0y)), l1 = isqrt64((uint64_t)(d1x * d1x + d1y * d1y)); if (!l0 || !l1) continue;
        if (K->join == 1) { add_circle(K->R, (int32_t)vx, (int32_t)vy, hw); continue; }
        int64_t cr = d0x * d1y - d0y * d1x; if (!cr) continue;
        int sg = cr > 0 ? -1 : 1;                           /* lado de fuera */
        int64_t n0x = -d0y * hw / l0 * sg, n0y = d0x * hw / l0 * sg, n1x = -d1y * hw / l1 * sg, n1y = d1x * hw / l1 * sg;
        int32_t t[8]; int np = 3;
        t[0] = (int32_t)vx; t[1] = (int32_t)vy; t[2] = (int32_t)(vx + n0x); t[3] = (int32_t)(vy + n0y); t[4] = (int32_t)(vx + n1x); t[5] = (int32_t)(vy + n1y);
        if (K->join == 0) {                                  /* miter si no pasa del limite */
            int64_t bx = n0x + n1x, by = n0y + n1y, b2 = bx * bx + by * by;   /* |b|^2, en (1/256)^2 */
            /* factor 2*hw^2/|b|^2; limite: (2*hw/|b|) <= miterLimit  ->  4*hw^2*256^2 <= mlim^2 * b2 */
            int64_t bl = b2 > 0 ? isqrt64((uint64_t)b2) : 0;
            if (bl > 0) {
                if ((int64_t)2 * hw * 256 / bl <= K->mlim) {                 /* 1/cos(angulo/2) = 2*hw/|b| <= miterLimit */
                    int64_t f = (int64_t)2 * hw * hw * 1024 / b2;          /* en 1/1024 */
                    t[6] = t[4]; t[7] = t[5]; t[4] = (int32_t)(vx + bx * f / 1024); t[5] = (int32_t)(vy + by * f / 1024); np = 4;
                }
            }
        }
        poly_ccw(t, np); cr_poly(K->R, t, np);
    }
    if (!closed && K->cap == 1) { add_circle(K->R, q[0], q[1], hw); add_circle(K->R, q[(m - 1) * 2], q[(m - 1) * 2 + 1], hw); }
    kfree(q);
}
static int pb_push(int32_t **b, int *cap, int *n, int32_t x, int32_t y)
{
    if (*n >= *cap) {
        int nc = *cap * 2; int32_t *nb = (int32_t *)kmalloc((size_t)nc * 8u); if (!nb) return 0;
        memcpy(nb, *b, (size_t)*n * 8u); kfree(*b); *b = nb; *cap = nc;
    }
    (*b)[*n * 2] = x; (*b)[*n * 2 + 1] = y; (*n)++; return 1;
}
/* parte la polilinea en tramos con trazo segun setLineDash (longitudes ya en 1/256 del canvas) */
static void stroke_dashed(const struct stk *K, const int32_t *p, int n, int closed, const int64_t *dash, int nd, int64_t off)
{
    int64_t total = 0; for (int i = 0; i < nd; i++) total += dash[i];
    if (total <= 0) { stroke_poly(K, p, n, closed); return; }
    int cap = 64, bn = 0; int32_t *buf = (int32_t *)kmalloc((size_t)cap * 8u); if (!buf) return;
    int di = 0; off %= total; if (off < 0) off += total;
    while (off >= dash[di]) { off -= dash[di]; di = (di + 1) % nd; }
    int64_t left = dash[di] - off; int on = !(di & 1);
    if (on) pb_push(&buf, &cap, &bn, p[0], p[1]);
    int nseg = closed ? n : n - 1, guard = 0;
    for (int s = 0; s < nseg; s++) {
        int a = s, b = (s + 1) % n;
        int64_t x0 = p[a * 2], y0 = p[a * 2 + 1], dx = p[b * 2] - x0, dy = p[b * 2 + 1] - y0;
        int64_t L = isqrt64((uint64_t)(dx * dx + dy * dy)), pos = 0;
        while (L - pos > left && guard < 200000) {
            guard++; pos += left;
            int32_t px = (int32_t)(x0 + (L ? dx * pos / L : 0)), py = (int32_t)(y0 + (L ? dy * pos / L : 0));
            if (on) { pb_push(&buf, &cap, &bn, px, py); stroke_poly(K, buf, bn, 0); bn = 0; }
            else { bn = 0; pb_push(&buf, &cap, &bn, px, py); }
            on = !on; di = (di + 1) % nd; left = dash[di];
        }
        left -= L - pos;
        if (on) pb_push(&buf, &cap, &bn, p[b * 2], p[b * 2 + 1]);
    }
    if (on && bn >= 2) stroke_poly(K, buf, bn, 0);
    kfree(buf);
}
static void do_stroke(struct cvs *c, struct crast *R)
{
    const struct cvst *st = &c->st; f64 sc = mscale(st->m);
    int32_t hw = fx(fmul(fmul(st->lw, sc), 0x3FE0000000000000ULL)); if (hw < 32) hw = 32;   /* como poco 1/4 px de ancho */
    struct stk K = { R, hw, st->cap, st->join, fx(st->miter) };
    int64_t dash[CV_NDASH]; int nd = 0; int64_t off = 0;
    if (st->ndash) { for (int i = 0; i < st->ndash; i++) dash[nd++] = fx(fmul(st->dash[i], sc)); off = fx(fmul(st->dashoff, sc)); }
    uint32_t i = 0;
    while (i < c->np) {
        uint32_t s = i++; while (i < c->np && !(c->pf[i] & 1)) i++;
        int n = (int)(i - s), closed = (c->pf[s] & 2) != 0;
        if (n == 1 && (c->pf[s] & 4)) continue;
        if (nd) stroke_dashed(&K, c->pp + s * 2, n, closed, dash, nd, off); else stroke_poly(&K, c->pp + s * 2, n, closed);
    }
}

/* ------------------------------------------------------------ texto */
static void parse_font(struct cvst *st, const char *f)
{
    int px = 0, fl = 0, peso = 400; const char *p = f, *fz = "";
    while (*p) {
        while (*p == ' ' || *p == ',') p++;
        const char *t = p; while (*p && *p != ' ' && *p != ',') p++;
        uint32_t n = (uint32_t)(p - t); if (!n) break;
        if (n == 6 && !memcmp(t, "italic", 6)) fl |= WF_ITALIC;
        else if (n == 7 && !memcmp(t, "oblique", 7)) fl |= WF_ITALIC;
        else if ((n == 4 && !memcmp(t, "bold", 4)) || (n == 6 && !memcmp(t, "bolder", 6)) || (n == 3 && t[0] >= '6' && t[0] <= '9' && t[1] >= '0' && t[1] <= '9' && t[2] >= '0' && t[2] <= '9')) { fl |= WF_BOLD; peso = n == 3 ? wu_atoi(t) : 700; }
        else if (n == 3 && !px && t[0] >= '1' && t[0] <= '5' && t[1] >= '0' && t[1] <= '9' && t[2] >= '0' && t[2] <= '9') peso = wu_atoi(t);
        else if (!px && t[0] >= '0' && t[0] <= '9') {
            int v = 0, frac = 0, fd = 0; const char *q = t; while (q < p && *q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0');
            if (q < p && *q == '.') { q++; while (q < p && *q >= '0' && *q <= '9') { if (fd < 2) { frac = frac * 10 + (*q - '0'); fd++; } q++; } }
            while (fd < 2) { frac *= 10; fd++; }
            int h = v * 100 + frac;                          /* centesimas */
            if (q + 2 <= p && q[0] == 'p' && q[1] == 't') h = h * 4 / 3;
            else if (q + 2 <= p && q[0] == 'e' && q[1] == 'm') h = h * 16;
            else if (q + 3 <= p && q[0] == 'r' && q[1] == 'e' && q[2] == 'm') h = h * 16;
            if (q < p && (*q == 'p' || *q == 'e' || *q == 'r')) px = (h + 50) / 100;
            /* familia: el resto */
            const char *fam = p; fz = p; int serif = 0, mono = 0;
            for (const char *z = fam; *z; z++) {
                if ((z[0] == 's' || z[0] == 'S') && wu_strneq(z + 1, "erif", 4) && !(z >= fam + 5 && !memcmp(z - 5, "sans-", 5))) serif = 1;
                if (wu_strneq(z, "Times", 5) || wu_strneq(z, "Georgia", 7)) serif = 1;
                if (wu_strneq(z, "mono", 4) || wu_strneq(z, "Courier", 7) || wu_strneq(z, "Consolas", 8)) mono = 1;
            }
            if (mono) fl |= WF_MONO; else if (serif) fl |= WF_SERIF;
            break;
        }
    }
    if (px <= 0) return;                                     /* fuente no valida: se ignora (como el estandar) */
    if (px > 400) px = 400;
    st->fpx = px; st->ffl = fl; st->fpeso = peso; wu_copy(st->fam, fz, sizeof st->fam);
}
static int cv_letra(struct cvs *c, const struct cvst *st, int px)          /* SOMA_995: con la fuente de la pagina, si es suya */
{
    int cara = wd_canvas.cara && st->fam[0] ? wd_canvas.cara(c->d, st->fam, st->fpeso, (st->ffl & WF_ITALIC) != 0, px) : 0;
    return cara ? (st->ffl & ~WF_BOLD) | WF_FACE(cara) | (cara & 0x100 ? WF_BOLD : 0) : st->ffl;
}
static void do_text(struct cvs *c, const char *s, uint32_t n, f64 x, f64 y, f64 maxw, int stroke)
{
    if (!wd_canvas.text || !wd_canvas.text_w || !n) return;
    struct cvst *st = &c->st; f64 sc = mscale(st->m);
    int dpx = (int)f64_to_i64(f64_round(fmul(N(st->fpx), sc))); if (dpx < 1) return;
    if (dpx > 400) dpx = 400;
    int asc = 0, dsc = 0, ffl = cv_letra(c, st, dpx), tw = (wd_canvas.text_w(s, n, dpx, ffl, &asc, &dsc) + 63) >> 6;
    if (tw <= 0) return;
    /* tamano y origen en espacio del usuario */
    f64 k = f64_div(F64_ONE, sc), uw = fmul(N(tw), k), xs = F64_ONE;
    if (!f64_is_nan(maxw) && f64_lt(maxw, uw) && f64_lt(F64_ZERO, maxw)) { xs = f64_div(maxw, uw); uw = maxw; }
    f64 ox = x, oy = y;
    if (st->align == 1) ox = fsub(x, fmul(uw, 0x3FE0000000000000ULL));   /* center */
    else if (st->align == 2) ox = fsub(x, uw);                         /* right / end */
    f64 ua = fmul(N(asc), k), ud = fmul(N(dsc), k);
    if (st->base == 1) oy = fadd(y, ua);                                 /* top / hanging */
    else if (st->base == 2) oy = fadd(y, fmul(fsub(ua, ud), 0x3FE0000000000000ULL));   /* middle */
    else if (st->base == 3) oy = fsub(y, ud);                            /* bottom / ideographic */
    int mg = 2 + dpx / 4, mw = tw + 2 * mg, mh = asc + dsc + 2 * mg;       /* SOMA_995: lo que asoma de su hueco (cursivas, colas) no se corta */
    if ((uint64_t)mw * (uint64_t)mh > 4u * 1024u * 1024u) return;
    uint8_t *mk = (uint8_t *)kmalloc((size_t)mw * (size_t)mh); if (!mk) return;
    memset(mk, 0, (size_t)mw * (size_t)mh);
    wd_canvas.text(mk, mw, mh, mg, mg + asc, s, n, dpx, ffl);
    if (stroke) {                                            /* trazo de texto: el contorno de la mascara */
        uint8_t *o = (uint8_t *)kmalloc((size_t)mw * (size_t)mh);
        if (o) {
            for (int yy = 0; yy < mh; yy++) for (int xx = 0; xx < mw; xx++) {
                int v = mk[yy * mw + xx], mx = 0;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) { int a = xx + dx, b = yy + dy; if (a >= 0 && b >= 0 && a < mw && b < mh && mk[b * mw + a] > mx) mx = mk[b * mw + a]; }
                o[yy * mw + xx] = (uint8_t)(mx - v);
            }
            kfree(mk); mk = o;
        }
    }
    /* mascara (en pixeles del canvas a escala sc) -> canvas, por la transformacion inversa:
     * punto de la mascara (u,v) <-> usuario (ox + (u-2)/sc*xs, oy - asc/sc + (v-2)/sc) */
    f64 m[6]; for (int i = 0; i < 6; i++) m[i] = st->m[i];
    f64 t[6] = { fmul(k, xs), F64_ZERO, F64_ZERO, k, fsub(ox, fmul(N(mg), fmul(k, xs))), fsub(fsub(oy, ua), fmul(N(mg), k)) };
    mmul(m, t);                                              /* mascara -> canvas */
    f64 det = fsub(fmul(m[0], m[3]), fmul(m[1], m[2])); if (f64_eq(det, F64_ZERO)) { kfree(mk); return; }
    /* inversa en 16.16 */
    f64 one16 = N(65536);
    int64_t ia = f64_to_i64(fmul(f64_div(m[3], det), one16)), ib = f64_to_i64(fmul(f64_div(f64_neg(m[2]), det), one16));
    int64_t ic = f64_to_i64(fmul(f64_div(f64_neg(m[1]), det), one16)), id = f64_to_i64(fmul(f64_div(m[0], det), one16));
    f64 ex = fsub(fmul(m[2], m[5]), fmul(m[3], m[4])), ey = fsub(fmul(m[1], m[4]), fmul(m[0], m[5]));
    int64_t ie = f64_to_i64(fmul(f64_div(ex, det), one16)), iff = f64_to_i64(fmul(f64_div(ey, det), one16));
    /* caja en el canvas */
    int64_t bx0 = 0x7FFFFFFF, by0 = 0x7FFFFFFF, bx1 = -0x7FFFFFFF, by1 = -0x7FFFFFFF;
    for (int q = 0; q < 4; q++) { f64 px, py; xf(m, N(q & 1 ? mw : 0), N(q & 2 ? mh : 0), &px, &py); int64_t a = f64_to_i64(f64_floor(px)), b = f64_to_i64(f64_floor(py)); if (a < bx0) bx0 = a; if (a + 1 > bx1) bx1 = a + 1; if (b < by0) by0 = b; if (b + 1 > by1) by1 = b + 1; }
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > c->w) bx1 = c->w;
    if (by1 > c->h) by1 = c->h;
    struct csrc *S = (struct csrc *)kmalloc(sizeof *S); uint16_t *cov = (uint16_t *)kmalloc((size_t)(bx1 > bx0 ? bx1 - bx0 : 1) * 2u);
    if (S && cov && bx1 > bx0 && by1 > by0) {
        if (c->px != c->capa) toca(c, bx0, by0, bx1, by1);
        src_init(S, stroke ? &st->stroke : &st->fill, st);
        for (int64_t yy = by0; yy < by1; yy++) {
            int any = 0;
            for (int64_t xx = bx0; xx < bx1; xx++) {
                int64_t cx = xx * 65536 + 32768, cy = yy * 65536 + 32768;
                int64_t u = (ia * cx + ib * cy) / 65536 + ie, v = (ic * cx + id * cy) / 65536 + iff;   /* 16.16 en la mascara */
                u -= 32768; v -= 32768;
                int iu = (int)(u >> 16), iv = (int)(v >> 16), fu = (int)((u >> 8) & 255), fv = (int)((v >> 8) & 255), val = 0;
                if (iu >= -1 && iv >= -1 && iu < mw && iv < mh) {
                    int p00 = (iu >= 0 && iv >= 0) ? mk[iv * mw + iu] : 0, p10 = (iu + 1 < mw && iv >= 0) ? mk[iv * mw + iu + 1] : 0;
                    int p01 = (iu >= 0 && iv + 1 < mh) ? mk[(iv + 1) * mw + iu] : 0, p11 = (iu + 1 < mw && iv + 1 < mh) ? mk[(iv + 1) * mw + iu + 1] : 0;
                    int top = p00 * (256 - fu) + p10 * fu, bot = p01 * (256 - fu) + p11 * fu;
                    val = (top * (256 - fv) + bot * fv) >> 16;
                }
                cov[xx - bx0] = (uint16_t)(val * 256 / 255); if (val) any = 1;
            }
            if (any) comp_row(c, S, (int)yy, (int)bx0, (int)bx1, cov);
        }
    }
    if (S) kfree(S);
    if (cov) kfree(cov);
    kfree(mk);
}

/* ------------------------------------------------------------ drawImage */
/* de [x0, x1), los x para los que lo <= paso * x < hi (en 1/65536), con holgura */
static void img_tramo(int64_t paso, int64_t lo, int64_t hi, int64_t *x0, int64_t *x1)
{
    if (!paso) { if (hi < 0 || lo > 65536) *x1 = *x0; return; }
    if (paso < 0) { const int64_t t = -lo; lo = -hi; hi = t; paso = -paso; }
    const int64_t a = lo / paso - 2, b = hi / paso + 3; if (a > *x0) *x0 = a; if (b < *x1) *x1 = b;
    if (*x1 < *x0) *x1 = *x0;
}
static void pon_imagen(struct cvs *c, const uint32_t *spx, int sw0, int sh0, int salpha, f64 sx, f64 sy, f64 sw, f64 sh, f64 dx, f64 dy, f64 dw, f64 dh)
{
    if (!spx || sw0 <= 0 || sh0 <= 0 || f64_eq(sw, F64_ZERO) || f64_eq(sh, F64_ZERO) || f64_eq(dw, F64_ZERO) || f64_eq(dh, F64_ZERO)) return;
    struct cvst *st = &c->st;
    /* origen (u,v) en pixeles de la imagen -> canvas: m * T(dx,dy) * S(dw/sw, dh/sh) * T(-sx,-sy) */
    f64 m[6]; for (int i = 0; i < 6; i++) m[i] = st->m[i];
    f64 kx = f64_div(dw, sw), ky = f64_div(dh, sh);
    f64 t[6] = { kx, F64_ZERO, F64_ZERO, ky, fsub(dx, fmul(sx, kx)), fsub(dy, fmul(sy, ky)) }; mmul(m, t);
    f64 det = fsub(fmul(m[0], m[3]), fmul(m[1], m[2])); if (f64_eq(det, F64_ZERO)) return;
    f64 one16 = N(65536);
    int64_t ia = f64_to_i64(fmul(f64_div(m[3], det), one16)), ib = f64_to_i64(fmul(f64_div(f64_neg(m[2]), det), one16));
    int64_t ic = f64_to_i64(fmul(f64_div(f64_neg(m[1]), det), one16)), id = f64_to_i64(fmul(f64_div(m[0], det), one16));
    int64_t ie = f64_to_i64(fmul(f64_div(fsub(fmul(m[2], m[5]), fmul(m[3], m[4])), det), one16)), iff = f64_to_i64(fmul(f64_div(fsub(fmul(m[1], m[4]), fmul(m[0], m[5])), det), one16));
    /* rectangulo fuente recortado a la imagen (16.16) */
    int64_t ux0 = f64_to_i64(fmul(sx, one16)), vy0 = f64_to_i64(fmul(sy, one16)), ux1 = f64_to_i64(fmul(fadd(sx, sw), one16)), vy1 = f64_to_i64(fmul(fadd(sy, sh), one16));
    if (ux0 > ux1) { int64_t q = ux0; ux0 = ux1; ux1 = q; }
    if (vy0 > vy1) { int64_t q = vy0; vy0 = vy1; vy1 = q; }
    if (ux0 < 0) ux0 = 0;
    if (vy0 < 0) vy0 = 0;
    if (ux1 > (int64_t)sw0 << 16) ux1 = (int64_t)sw0 << 16;
    if (vy1 > (int64_t)sh0 << 16) vy1 = (int64_t)sh0 << 16;
    if (ux0 >= ux1 || vy0 >= vy1) return;
    int64_t bx0 = 0x7FFFFFFF, by0 = 0x7FFFFFFF, bx1 = -0x7FFFFFFF, by1 = -0x7FFFFFFF;
    for (int q = 0; q < 4; q++) {
        f64 px, py; xf(m, f64_div(N(q & 1 ? ux1 : ux0), one16), f64_div(N(q & 2 ? vy1 : vy0), one16), &px, &py);
        int64_t a = f64_to_i64(f64_floor(px)), b = f64_to_i64(f64_floor(py));
        if (a < bx0) bx0 = a;
        if (a + 1 > bx1) bx1 = a + 1;
        if (b < by0) by0 = b;
        if (b + 1 > by1) by1 = b + 1;
    }
    if (bx0 < 0) bx0 = 0;
    if (by0 < 0) by0 = 0;
    if (bx1 > c->w) bx1 = c->w;
    if (by1 > c->h) by1 = c->h;
    /* reduccion fuerte: se promedia un bloque para no perder detalle */
    int64_t stepx = ia < 0 ? -ia : ia, stepy = id < 0 ? -id : id;
    int box = (stepx > 2 * 65536 || stepy > 2 * 65536) && st->smooth, justo = !st->smooth || (ia == 65536 && id == 65536 && !ib && !ic && !((ie | iff) & 0xFFFF)), ux = (int)((ux1 + 65535) >> 16), vy = (int)((vy1 + 65535) >> 16);
    if (c->px == c->capa && bx0 < bx1 && by0 < by1) ensucia(c, (int)bx0, (int)by0, (int)bx1, (int)by1); else toca(c, bx0, by0, bx1, by1);
    for (int64_t yy = by0; yy < by1; yy++) {
        uint32_t *row = c->px + (size_t)yy * (size_t)c->w; const uint8_t *mk = st->mask ? st->mask->m + (size_t)yy * (size_t)c->w : 0;
        int64_t x0 = bx0, x1 = bx1, nu = ib * (yy * 65536 + 32768) + ia * 32768, nv = id * (yy * 65536 + 32768) + ic * 32768; const int64_t du = ia * 65536, dv = ic * 65536;
        /* SOMA_1300_PIXELES: el tramo de la fila que cae dentro de la imagen (con dos puntos de mas por lado; lo exacto lo mira cada punto). Con un dibujo girado, la mitad caia fuera */
        img_tramo(ia, ux0 - ie - nu / 65536, ux1 - ie - nu / 65536, &x0, &x1); img_tramo(ic, vy0 - iff - nv / 65536, vy1 - iff - nv / 65536, &x0, &x1);
        nu += du * x0; nv += dv * x0;
        for (int64_t xx = x0; xx < x1; xx++, nu += du, nv += dv) {
            const int64_t u = nu / 65536 + ie, v = nv / 65536 + iff;
            if (u < ux0 || v < vy0 || u >= ux1 || v >= vy1) continue;
            uint32_t s;
            if (box) {
                int x0 = (int)(u >> 16), y0 = (int)(v >> 16), bw = (int)(stepx >> 16), bh = (int)(stepy >> 16), n = 0; uint32_t acc[4] = { 0, 0, 0, 0 };
                if (bw > 8) bw = 8;
                if (bh > 8) bh = 8;
                for (int a = 0; a < bh; a++) for (int b = 0; b < bw; b++) { int px = x0 + b, py = y0 + a; if (px >= sw0 || py >= sh0) continue; uint32_t p = spx[(size_t)py * (size_t)sw0 + px]; if (!salpha) p |= 0xFF000000u; uint32_t al = p >> 24; for (int k = 0; k < 3; k++) acc[k] += ((p >> (k * 8)) & 255) * al; acc[3] += al; n++; }
                if (!n) continue;
                s = (acc[3] / (uint32_t)n) << 24; if (acc[3]) for (int k = 0; k < 3; k++) s |= (acc[k] / acc[3]) << (k * 8);
            } else if (!justo) {                                         /* SOMA_1011: entre los cuatro de alrededor, sin salirse del trozo pedido */
                int64_t p = u - 32768, q = v - 32768; int a0 = (int)(p >> 16), b0 = (int)(q >> 16), a1 = a0 + 1, b1 = b0 + 1, lx = (int)(ux0 >> 16), ly = (int)(vy0 >> 16); if (a0 < lx) a0 = lx;
                if (b0 < ly) b0 = ly;
                if (a1 >= ux) a1 = ux - 1;
                if (b1 >= vy) b1 = vy - 1;
                const uint32_t *f0 = spx + (size_t)b0 * (size_t)sw0, *f1 = spx + (size_t)b1 * (size_t)sw0; uint32_t o = salpha ? 0 : 0xFF000000u; s = entre(f0[a0] | o, f0[a1] | o, f1[a0] | o, f1[a1] | o, (int)((p >> 8) & 255), (int)((q >> 8) & 255));
            } else {
                int iu = (int)(u >> 16), iv = (int)(v >> 16); s = spx[(size_t)iv * (size_t)sw0 + iu]; if (!salpha) s |= 0xFF000000u;
            }
            int a = (int)(s >> 24) * st->alpha / 256; if (mk && mk[xx] != 255) a = a * mk[xx] / 255;
            if (!st->comp) { const uint32_t d = row[xx]; if (a >= 255) { row[xx] = (s & 0xFFFFFFu) | 0xFF000000u; continue; } if (a <= 0) continue; if (d >> 24 == 255) { row[xx] = px_sobre_opaco(d, s, (uint32_t)a); continue; } }
            row[xx] = blend(row[xx], s, a, st->comp);
        }
    }
}

static void do_image(struct cvs *c, const uint32_t *spx, int sw0, int sh0, int salpha, f64 sx, f64 sy, f64 sw, f64 sh, f64 dx, f64 dy, f64 dw, f64 dh)
{
    if (!c->px) return;                                                     /* SOMA_1136: sin memoria para sus puntos, el navegador se caia aqui */
    for (struct cvfase F = aparta(c); sigue(c, &F);) pon_imagen(c, spx, sw0, sh0, salpha, sx, sy, sw, sh, dx, dy, dw, dh);
}
/* ------------------------------------------------------------ JS */
enum {
    O_SAVE = 1, O_RESTORE, O_SETTF, O_TF, O_TRANSLATE, O_SCALE, O_ROTATE, O_RESETTF, O_GETTF, O_FILLC, O_STROKEC, O_FILLG, O_STROKEG, O_LW, O_ALPHA,
    O_CAP, O_JOIN, O_MITER, O_FONT, O_ALIGN, O_BASE, O_DASH, O_COMP, O_SMOOTH, O_SOMBRA, O_FILTRO, O_FILLP, O_STROKEP,
    O_BEGIN = 30, O_CLOSE, O_MOVE, O_LINE, O_QUAD, O_BEZ, O_ARC, O_ARCTO, O_ELLIPSE, O_RECT, O_RRECT,
    O_FILL = 41, O_STROKE, O_CLIP, O_INPATH, O_FILLRECT, O_STROKERECT, O_CLEARRECT, O_FILLTEXT, O_STROKETEXT, O_MEASURE, O_IMAGE, O_GETDATA, O_PUTDATA,
    O_PPUSH = 54, O_PPOP, O_INSTROKE, O_SIZE = 60, O_JPEG
};
static jv color_str(struct jrt *rt, uint32_t c)
{
    char b[48]; static const char hx[] = "0123456789abcdef"; uint32_t a = c >> 24;
    if (a == 255) { b[0] = '#'; for (int i = 0; i < 6; i++) b[1 + i] = hx[(c >> (20 - i * 4)) & 15]; b[7] = 0; return jstrv(js_str_cstr(rt, b)); }
    /* rgba(r, g, b, a) con a en milesimas sin ceros de mas */
    int n = 0; const char *p = "rgba("; while (*p) b[n++] = *p++;
    for (int k = 0; k < 3; k++) { uint32_t v = (c >> (16 - k * 8)) & 255; if (v >= 100) b[n++] = (char)('0' + v / 100); if (v >= 10) b[n++] = (char)('0' + v / 10 % 10); b[n++] = (char)('0' + v % 10); b[n++] = ','; b[n++] = ' '; }
    /* como Chrome: dos decimales si bastan para volver al mismo byte; si no, tres */
    uint32_t m = (a * 100 + 127) / 255 * 10;
    if ((m / 10 * 255 + 50) / 100 != a) m = (a * 1000 + 127) / 255;
    if (m >= 1000) b[n++] = '1'; else { b[n++] = '0'; if (m) { b[n++] = '.'; b[n++] = (char)('0' + m / 100); if (m % 100) { b[n++] = (char)('0' + m / 10 % 10); if (m % 10) b[n++] = (char)('0' + m % 10); } } }
    b[n++] = ')'; b[n] = 0;
    return jstrv(js_str_cstr(rt, b));
}
static void set_grad(struct jrt *rt, struct cvs *c, struct cvpaint *pt, jv *args, int argc)
{
    pat_drop(pt->pat); pt->pat = 0; struct cvgrad *g = &pt->g; memset(g, 0, sizeof *g);
    g->kind = (int)f64_to_i64(js_tonum(rt, ARG(2)));
    g->x0 = num(rt, ARG(3)); g->y0 = num(rt, ARG(4)); g->r0 = num(rt, ARG(5)); g->x1 = num(rt, ARG(6)); g->y1 = num(rt, ARG(7)); g->r1 = num(rt, ARG(8));
    (void)c;
    jstr *s = js_tostr(rt, ARG(9));                          /* "off color;off color;..." (off en 0..1) */
    const char *p = s->d, *e = s->d + s->len;
    while (p < e && g->n < CV_NSTOP) {
        const char *q = p; while (q < e && *q != ' ') q++;
        char nb[32]; uint32_t l = (uint32_t)(q - p); if (l > 31) l = 31; memcpy(nb, p, l); nb[l] = 0;
        const char *end = 0; f64 off = f64_parse(nb, &end);
        if (q >= e) break;
        const char *r = q + 1; const char *z = r; while (z < e && *z != ';') z++;
        char cb[96]; l = (uint32_t)(z - r); if (l > 95) l = 95; memcpy(cb, r, l); cb[l] = 0;
        int ok = 0; uint32_t col = wc_parse_color(cb, &ok); if (col == 0x00000001u) col = 0;
        int o = (int)f64_to_i64(fmul(off, N(1024))); if (o < 0) o = 0;
        if (o > 1024) o = 1024;
        if (ok) { int k = g->n++; while (k > 0 && g->off[k - 1] > o) { g->off[k] = g->off[k - 1]; g->col[k] = g->col[k - 1]; k--; } g->off[k] = (uint16_t)o; g->col[k] = col; }
        p = z < e ? z + 1 : e;
    }
    pt->grad = g->kind == 1 || g->kind == 2 || g->kind == 4;
    if (!pt->grad) pt->col = 0;
}
static jv m6(struct jrt *rt, const f64 *m)
{
    jobj *a = js_arr_new(rt, 6); for (int i = 0; i < 6; i++) { jv v; v.t = JT_NUM; v.u.n = m[i]; js_arr_push(rt, a, v); } return jobjv(a);
}
static void cr_mueve(struct crast *R, int32_t dx, int32_t dy)
{
    if (!dx && !dy) return;
    for (uint32_t i = 0; i < R->ne; i++) { R->e[i].x0 += dx; R->e[i].x1 += dx; R->e[i].y0 += dy; R->e[i].y1 += dy; }
    R->xmin += dx; R->xmax += dx; R->ymin += dy; R->ymax += dy;
}
static void pinta_r(struct cvs *c, struct crast *R, int evenodd, int trazo)          /* el trazado ya esta en pixeles: con sombra, se corre */
{
    struct csrc *S = (struct csrc *)kmalloc(sizeof *S); if (!S) return;
    for (struct cvfase F = aparta(c); sigue(c, &F);) {
        int32_t dx = F.fase == 1 ? fx(c->st.sdx) : 0, dy = F.fase == 1 ? fx(c->st.sdy) : 0;
        src_init(S, trazo ? &c->st.stroke : &c->st.fill, &c->st); cr_mueve(R, dx, dy); if (R->ne) raster(c, R, evenodd, S, 0); cr_mueve(R, -dx, -dy);
    }
    kfree(S); c->gen = ++wd_canvas.serial;
}
static void fill_path(struct cvs *c, int evenodd, int clip)
{
    struct crast R; cr_init(&R); cr_path(&R, c);
    if (clip) {
        uint8_t *m = (uint8_t *)kmalloc((size_t)c->w * (size_t)c->h);
        struct cvmask *k = (struct cvmask *)kmalloc(sizeof *k);
        if (m && k) {
            if (R.ne) raster(c, &R, evenodd, 0, m); else memset(m, 0, (size_t)c->w * (size_t)c->h);
            k->ref = 1; k->m = m; mask_drop(c->st.mask); c->st.mask = k;
        } else { if (m) kfree(m); if (k) kfree(k); }
    } else pinta_r(c, &R, evenodd, 0);
    cr_free(&R);
}
static void stroke_path(struct cvs *c)
{
    struct crast R; cr_init(&R); do_stroke(c, &R);
    pinta_r(c, &R, 0, 1);
    cr_free(&R);
}
static void rect_path(struct cvs *c, f64 x, f64 y, f64 w, f64 h)
{
    p_move(c, x, y); p_line(c, fadd(x, w), y); p_line(c, fadd(x, w), fadd(y, h)); p_line(c, x, fadd(y, h)); p_close(c);
}
static void rrect_path(struct cvs *c, f64 x, f64 y, f64 w, f64 h, f64 r)
{
    f64 hw = f64_abs(fmul(w, 0x3FE0000000000000ULL)), hh = f64_abs(fmul(h, 0x3FE0000000000000ULL));
    if (f64_lt(r, F64_ZERO) || f64_is_nan(r)) r = F64_ZERO;
    if (f64_lt(hw, r)) r = hw;
    if (f64_lt(hh, r)) r = hh;
    if (f64_eq(r, F64_ZERO)) { rect_path(c, x, y, w, h); return; }
    f64 hp = fmul(F64_PI, 0x3FE0000000000000ULL), x1 = fadd(x, w), y1 = fadd(y, h);
    c->has = 0;
    p_ellipse(c, fsub(x1, r), fadd(y, r), r, r, F64_ZERO, f64_neg(hp), F64_ZERO, 0);
    p_ellipse(c, fsub(x1, r), fsub(y1, r), r, r, F64_ZERO, F64_ZERO, hp, 0);
    p_ellipse(c, fadd(x, r), fsub(y1, r), r, r, F64_ZERO, hp, F64_PI, 0);
    p_ellipse(c, fadd(x, r), fadd(y, r), r, r, F64_ZERO, F64_PI, fadd(F64_PI, hp), 0);
    p_close(c);
}
static int in_path(struct cvs *c, f64 x, f64 y, int evenodd)
{
    f64 dx, dy; xf(c->st.m, x, y, &dx, &dy); int64_t px = fx(dx), py = fx(dy); int w = 0;
    uint32_t i = 0;
    while (i < c->np) {
        uint32_t s = i++; while (i < c->np && !(c->pf[i] & 1)) i++;
        for (uint32_t k = s; k < i; k++) {
            uint32_t j = k + 1 < i ? k + 1 : s;
            int64_t x0 = c->pp[k * 2], y0 = c->pp[k * 2 + 1], x1 = c->pp[j * 2], y1 = c->pp[j * 2 + 1];
            if ((y0 <= py) != (y1 <= py)) { int64_t xi = x0 + (py - y0) * (x1 - x0) / (y1 - y0); if (xi > px) w += y1 > y0 ? 1 : -1; }
        }
    }
    return evenodd ? (w & 1) : w != 0;
}
static int in_stroke(struct cvs *c, f64 x, f64 y)              /* SOMA_1011: isPointInStroke */
{
    f64 dx, dy; xf(c->st.m, x, y, &dx, &dy); int64_t px = fx(dx), py = fx(dy); int w = 0; struct crast R; cr_init(&R); do_stroke(c, &R);
    for (uint32_t i = 0; i < R.ne; i++) { const struct cedge *e = &R.e[i]; if (py < e->y0 || py >= e->y1) continue; if (e->x0 + (py - e->y0) * ((int64_t)e->x1 - e->x0) / ((int64_t)e->y1 - e->y0) > px) w += e->dir; }
    cr_free(&R); return w != 0;
}
/* __cv(canvas, op, ...) */
static jv g_cv_op(struct jrt *rt, jv t, jv *args, int argc, int magic)
{
    (void)t; (void)magic;
    struct cvs *c = cv_get(rt, ARG(0)); if (!c) return jundef();
    int op = (int)f64_to_i64(js_tonum(rt, ARG(1)));
    struct cvst *st = &c->st;
    int numeric = (op >= O_SETTF && op <= O_MITER) || op == O_ALIGN || op == O_BASE || op == O_COMP || op == O_SMOOTH || op == O_INSTROKE || (op >= O_MOVE && op <= O_RRECT) || op == O_INPATH || (op >= O_FILLRECT && op <= O_CLEARRECT) || op == O_GETDATA;
    f64 a[9]; for (int i = 0; i < 9; i++) a[i] = numeric && op != O_GETTF && op != O_RESETTF ? num(rt, ARG(2 + i)) : F64_ZERO;
    switch (op) {
    case O_SIZE:
        if (js_truthy(ARG(2)) && c->px) { memset(c->px, 0, (size_t)c->w * (size_t)c->h * 4u); cv_reset(c); toca_todo(c); c->gen = ++wd_canvas.serial; }
        return jint(c->px ? 1 : 0);
    case O_PPUSH:                                            /* fill/stroke/clip(path2d): el trazado del contexto se aparta */
        if (c->aparte) return jundef();
        c->pp2 = c->pp; c->pf2 = c->pf; c->np2 = c->np; c->cap2 = c->cap; c->sub02 = c->sub0; c->ux2 = c->ux; c->uy2 = c->uy; c->sx02 = c->sx0; c->sy02 = c->sy0; c->has2 = c->has;
        c->pp = 0; c->pf = 0; c->np = c->cap = 0; c->has = 0; c->aparte = 1; return jundef();
    case O_INSTROKE: return jbool(ok3(a[0], a[1], F64_ZERO) && in_stroke(c, a[0], a[1]));
    case O_JPEG: {                                           /* SOMA_1011: calidad 1..100 -> los bytes, o null */
        if (!c->px || c->w > 4096 || c->h > 4096) return jnull();
        size_t n = (size_t)c->w * (size_t)c->h, cap = n * 2 + 4096; uint32_t *t = (uint32_t *)kmalloc(n * 4u); uint8_t *o = (uint8_t *)kmalloc(cap); jv v = jnull();
        if (t && o) {
            for (size_t i = 0; i < n; i++) { uint32_t p = c->px[i], al = p >> 24; t[i] = al == 255 ? p & 0xFFFFFF : ((p >> 16 & 255) * al / 255) << 16 | ((p >> 8 & 255) * al / 255) << 8 | (p & 255) * al / 255; }   /* lo transparente, en negro, como todos */
            size_t k = cv_jpeg(t, c->w, c->h, c->w, f64_to_i32(js_tonum(rt, ARG(2))), o, cap); if (k) v = jobjv(js_bin_u8_new(rt, o, (uint32_t)k));
        }
        if (t) kfree(t);
        if (o) kfree(o);
        return v; }
    case O_PPOP:
        if (!c->aparte) return jundef();
        if (c->pp) kfree(c->pp);
        if (c->pf) kfree(c->pf);
        c->pp = c->pp2; c->pf = c->pf2; c->np = c->np2; c->cap = c->cap2; c->sub0 = c->sub02; c->ux = c->ux2; c->uy = c->uy2; c->sx0 = c->sx02; c->sy0 = c->sy02; c->has = c->has2;
        c->pp2 = 0; c->pf2 = 0; c->aparte = 0; return jundef();
    case O_SAVE:
        if (!c->stk) { c->stk = (struct cvst *)kmalloc(sizeof(struct cvst) * CV_STACK); if (!c->stk) return jundef(); }
        if (c->sp < CV_STACK) { c->stk[c->sp++] = *st; if (st->mask) st->mask->ref++; if (st->fill.pat) st->fill.pat->ref++; if (st->stroke.pat) st->stroke.pat->ref++; }
        return jundef();
    case O_RESTORE: if (c->sp > 0) { st_drop(st); *st = c->stk[--c->sp]; } return jundef();
    case O_SETTF: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], a[5])) for (int i = 0; i < 6; i++) st->m[i] = a[i]; return jundef();
    case O_TF: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], a[5])) mmul(st->m, a); return jundef();
    case O_TRANSLATE: if (ok3(a[0], a[1], F64_ZERO)) { f64 m[6] = { F64_ONE, F64_ZERO, F64_ZERO, F64_ONE, a[0], a[1] }; mmul(st->m, m); } return jundef();
    case O_SCALE: if (ok3(a[0], a[1], F64_ZERO)) { f64 m[6] = { a[0], F64_ZERO, F64_ZERO, a[1], F64_ZERO, F64_ZERO }; mmul(st->m, m); } return jundef();
    case O_ROTATE: if (ok3(a[0], F64_ZERO, F64_ZERO)) { f64 cs = f64_cos(a[0]), sn = f64_sin(a[0]); f64 m[6] = { cs, sn, f64_neg(sn), cs, F64_ZERO, F64_ZERO }; mmul(st->m, m); } return jundef();
    case O_RESETTF: st->m[0] = st->m[3] = F64_ONE; st->m[1] = st->m[2] = st->m[4] = st->m[5] = F64_ZERO; return jundef();
    case O_GETTF: return m6(rt, st->m);
    case O_FILLC: case O_STROKEC: {
        jstr *s = js_tostr(rt, ARG(2)); int ok = 0; uint32_t col = wc_parse_color(s->d, &ok); if (!ok) return jnull();
        if (col == 0x00000001u) col = 0;
        struct cvpaint *p = op == O_FILLC ? &st->fill : &st->stroke; pat_drop(p->pat); p->pat = 0; p->grad = 0; p->col = col; return color_str(rt, col); }
    case O_SOMBRA: {                                         /* SOMA_1011: color, dx, dy, desenfoque; devuelve el color como se lee */
        jstr *s = js_tostr(rt, ARG(2)); int ok = 0; uint32_t col = wc_parse_color(s->d, &ok); f64 dx = num(rt, ARG(3)), dy = num(rt, ARG(4)), b = num(rt, ARG(5)); if (!ok || !ok3(dx, dy, b)) return jnull();
        if (col == 0x00000001u) col = 0;
        st->scol = col; st->sdx = dx; st->sdy = dy; int64_t g = f64_to_i64(f64_round(fmul(b, N(8)))); st->sig = g < 0 ? 0 : g > 16 * 400 ? 16 * 400 : (int)g; return color_str(rt, col); }
    case O_FILTRO: { jstr *s = js_tostr(rt, ARG(2)); st->fil = wd_canvas.filtro ? wd_canvas.filtro(c->d, s->d) : 0; return jundef(); }
    case O_FILLP: case O_STROKEP: {                          /* el canvas con el dibujo, como se repite y su transformacion */
        struct cvs *o = cv_get(rt, ARG(2)); struct cvpaint *p = op == O_FILLP ? &st->fill : &st->stroke; pat_drop(p->pat); p->pat = 0; p->grad = 0; p->col = 0; if (!o || !o->px || g_cv_bytes + (uint32_t)o->w * (uint32_t)o->h * 4u > cv_total()) return jundef();
        struct cvpat *q = (struct cvpat *)kmalloc(sizeof *q); if (!q) return jundef();
        q->ref = 1; q->w = o->w; q->h = o->h; q->rep = f64_to_i32(js_tonum(rt, ARG(3))) & 3; q->px = (uint32_t *)kmalloc((size_t)q->w * (size_t)q->h * 4u); if (!q->px) { kfree(q); return jundef(); }
        memcpy(q->px, o->px, (size_t)q->w * (size_t)q->h * 4u); g_cv_bytes += (uint32_t)q->w * (uint32_t)q->h * 4u; for (int i = 0; i < 6; i++) p->pm[i] = num(rt, ARG(4 + i));
        p->pat = q; return jundef(); }
    case O_FILLG: case O_STROKEG: set_grad(rt, c, op == O_FILLG ? &st->fill : &st->stroke, args, argc); return jundef();
    case O_LW: if (!f64_is_nan(a[0]) && f64_lt(F64_ZERO, a[0])) st->lw = a[0]; return jundef();
    case O_ALPHA: if (!f64_is_nan(a[0]) && f64_le(F64_ZERO, a[0]) && f64_le(a[0], F64_ONE)) st->alpha = (int)f64_to_i64(f64_round(fmul(a[0], N(256)))); return jundef();
    case O_CAP: st->cap = (int)f64_to_i64(a[0]) & 3; return jundef();
    case O_JOIN: st->join = (int)f64_to_i64(a[0]) & 3; return jundef();
    case O_MITER: if (!f64_is_nan(a[0]) && f64_lt(F64_ZERO, a[0])) st->miter = a[0]; return jundef();
    case O_ALIGN: st->align = (int)f64_to_i64(a[0]) & 3; return jundef();
    case O_BASE: st->base = (int)f64_to_i64(a[0]) & 3; return jundef();
    case O_COMP: st->comp = (int)f64_to_i64(a[0]) & 31; return jundef();
    case O_SMOOTH: st->smooth = !f64_eq(a[0], F64_ZERO); return jundef();
    case O_FONT: { jstr *s = js_tostr(rt, ARG(2)); parse_font(st, s->d); return jundef(); }
    case O_DASH: {                                           /* __cv(c, O_DASH, desfase, n, v0, v1...) */
        st->ndash = 0; st->dashoff = num(rt, ARG(2)); if (f64_is_nan(st->dashoff)) st->dashoff = F64_ZERO;
        int64_t n = f64_to_i64(js_tonum(rt, ARG(3))); if (n <= 0) return jundef();
        if (n > CV_NDASH) n = CV_NDASH;
        int pos = 0;
        for (int64_t i = 0; i < n; i++) { f64 v = num(rt, ARG(4 + (int)i)); if (f64_is_nan(v) || f64_lt(v, F64_ZERO)) return jundef(); st->dash[i] = v; if (!f64_eq(v, F64_ZERO)) pos = 1; }
        st->ndash = pos ? (int)n : 0;
        if ((st->ndash & 1) && st->ndash * 2 <= CV_NDASH) { for (int i = 0; i < st->ndash; i++) st->dash[st->ndash + i] = st->dash[i]; st->ndash *= 2; }
        return jundef(); }
    case O_BEGIN: c->np = 0; c->has = 0; return jundef();
    case O_CLOSE: p_close(c); return jundef();
    case O_MOVE: if (ok3(a[0], a[1], F64_ZERO)) p_move(c, a[0], a[1]); return jundef();
    case O_LINE: if (ok3(a[0], a[1], F64_ZERO)) p_line(c, a[0], a[1]); return jundef();
    case O_QUAD: if (ok3(a[0], a[1], a[2]) && !f64_is_nan(a[3])) p_quad(c, a[0], a[1], a[2], a[3]); return jundef();
    case O_BEZ: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], a[5])) p_bez(c, a[0], a[1], a[2], a[3], a[4], a[5]); return jundef();
    case O_ARC: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], F64_ZERO)) { if (f64_lt(a[2], F64_ZERO)) js_throw_err(rt, E_RANGE, "El radio es negativo"); p_ellipse(c, a[0], a[1], a[2], a[2], F64_ZERO, a[3], a[4], js_truthy(ARG(7))); } return jundef();
    case O_ARCTO: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], F64_ZERO)) { if (f64_lt(a[4], F64_ZERO)) js_throw_err(rt, E_RANGE, "El radio es negativo"); p_arcto(c, a[0], a[1], a[2], a[3], a[4]); } return jundef();
    case O_ELLIPSE: if (ok3(a[0], a[1], a[2]) && ok3(a[3], a[4], a[5]) && !f64_is_nan(a[6])) { if (f64_lt(a[2], F64_ZERO) || f64_lt(a[3], F64_ZERO)) js_throw_err(rt, E_RANGE, "El radio es negativo"); p_ellipse(c, a[0], a[1], a[2], a[3], a[4], a[5], a[6], js_truthy(ARG(9))); } return jundef();
    case O_RECT: if (ok3(a[0], a[1], a[2]) && !f64_is_nan(a[3])) rect_path(c, a[0], a[1], a[2], a[3]); return jundef();
    case O_RRECT: if (ok3(a[0], a[1], a[2]) && !f64_is_nan(a[3])) rrect_path(c, a[0], a[1], a[2], a[3], f64_is_nan(a[4]) ? F64_ZERO : a[4]); return jundef();
    case O_FILL: fill_path(c, js_truthy(ARG(2)), 0); return jundef();
    case O_CLIP: fill_path(c, js_truthy(ARG(2)), 1); return jundef();
    case O_STROKE: stroke_path(c); return jundef();
    case O_INPATH: return jbool(ok3(a[0], a[1], F64_ZERO) && in_path(c, a[0], a[1], js_truthy(ARG(4))));
    case O_FILLRECT: case O_STROKERECT: case O_CLEARRECT: {
        if (!ok3(a[0], a[1], a[2]) || f64_is_nan(a[3])) return jundef();
        uint32_t snp = c->np; int shas = c->has; f64 sux = c->ux, suy = c->uy, ssx = c->sx0, ssy = c->sy0; uint32_t ssub = c->sub0;
        rect_path(c, a[0], a[1], a[2], a[3]);
        /* el rectangulo va aparte del trazado actual */
        uint32_t save_np = c->np;
        int32_t *opp = c->pp; uint8_t *opf = c->pf; uint32_t onp = c->np;
        c->pp = opp + snp * 2; c->pf = opf + snp; c->np = save_np - snp;
        if (op == O_FILLRECT) fill_path(c, 0, 0);
        else if (op == O_STROKERECT) stroke_path(c);
        else { int oc = st->comp, oa = st->alpha; struct cvpaint of = st->fill; st->fill.pat = 0; st->comp = 3; st->alpha = 256; st->fill.grad = 0; st->fill.col = 0xFF000000u; c->crudo = 1; fill_path(c, 0, 0); c->crudo = 0; st->comp = oc; st->alpha = oa; st->fill = of; }
        c->pp = opp; c->pf = opf; c->np = onp;
        c->np = snp; c->has = shas; c->ux = sux; c->uy = suy; c->sx0 = ssx; c->sy0 = ssy; c->sub0 = ssub;
        return jundef(); }
    case O_FILLTEXT: case O_STROKETEXT: {
        jstr *s = js_tostr(rt, ARG(2)); f64 x = num(rt, ARG(3)), y = num(rt, ARG(4)), mw = argc > 5 && ARG(5).t != JT_UNDEF ? num(rt, ARG(5)) : F64_NAN;
        if (!ok3(x, y, F64_ZERO) || !c->px) return jundef();
        for (struct cvfase F = aparta(c); sigue(c, &F);) do_text(c, s->d, s->len, x, y, mw, op == O_STROKETEXT);
        c->gen = ++wd_canvas.serial; return jundef(); }
    case O_MEASURE: {
        jstr *s = js_tostr(rt, ARG(2)); int asc = 0, dsc = 0, w = 0;
        if (wd_canvas.text_w) w = wd_canvas.text_w(s->d, s->len, st->fpx, cv_letra(c, st, st->fpx), &asc, &dsc); else { w = (int)s->len * st->fpx * 32; asc = st->fpx * 8 / 10; dsc = st->fpx / 5; }
        jv wv; wv.t = JT_NUM; wv.u.n = f64_div(N(w), N(64));
        jobj *a2 = js_arr_new(rt, 3); js_arr_push(rt, a2, wv); js_arr_push(rt, a2, jint(asc)); js_arr_push(rt, a2, jint(dsc)); return jobjv(a2); }
    case O_IMAGE: {
        jv src = ARG(2); f64 v[8]; for (int i = 0; i < 8; i++) v[i] = num(rt, ARG(3 + i));
        for (int i = 0; i < 8; i++) if (f64_is_nan(v[i])) return jundef();
        if (src.t != JT_OBJ || src.u.o->cls != JC_HOST || src.u.o->u.host.kind != 1) return jundef();
        struct wnode *sn = (struct wnode *)src.u.o->u.host.p;
        if (sn && sn->tag == WT_CANVAS) {
            struct cvs *o = cv_get(rt, src); if (!o || !o->px) return jundef();
            if (o == c) {                                    /* sobre si mismo: copia primero */
                uint32_t *cp = (uint32_t *)kmalloc((size_t)o->w * (size_t)o->h * 4u); if (!cp) return jundef();
                memcpy(cp, o->px, (size_t)o->w * (size_t)o->h * 4u);
                do_image(c, cp, o->w, o->h, 1, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]); kfree(cp);
            } else do_image(c, o->px, o->w, o->h, 1, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
        } else if (sn && wd_canvas.page_img) {
            const uint32_t *px = 0; int w = 0, h = 0, al = 1, nw = 0, nh = 0;
            if (!wd_canvas.page_img(rt->doc, sn, &px, &w, &h, &al, &nw, &nh)) return jundef();
            if (nw > 0 && nw != w) { f64 k = f64_div(N(w), N(nw)); v[0] = fmul(v[0], k); v[2] = fmul(v[2], k); }
            if (nh > 0 && nh != h) { f64 k = f64_div(N(h), N(nh)); v[1] = fmul(v[1], k); v[3] = fmul(v[3], k); }
            do_image(c, px, w, h, al, v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]);
        }
        c->gen = ++wd_canvas.serial; return jundef(); }
    case O_GETDATA: {
        int64_t x = f64_to_i64(f64_floor(a[0])), y = f64_to_i64(f64_floor(a[1])), w = f64_to_i64(f64_trunc(a[2])), h = f64_to_i64(f64_trunc(a[3]));
        if (w <= 0 || h <= 0 || (uint64_t)w * (uint64_t)h > 16u * 1024u * 1024u / 4u) return jnull();
        uint8_t *buf = (uint8_t *)kmalloc((size_t)w * (size_t)h * 4u); if (!buf) return jnull();
        memset(buf, 0, (size_t)w * (size_t)h * 4u);
        for (int64_t yy = 0; yy < h; yy++) {
            int64_t sy = y + yy; if (sy < 0 || sy >= c->h || !c->px) continue;
            for (int64_t xx = 0; xx < w; xx++) {
                int64_t sx = x + xx; if (sx < 0 || sx >= c->w) continue;
                uint32_t p = c->px[(size_t)sy * (size_t)c->w + (size_t)sx]; uint8_t *o = buf + ((size_t)yy * (size_t)w + (size_t)xx) * 4u;
                o[0] = (uint8_t)(p >> 16); o[1] = (uint8_t)(p >> 8); o[2] = (uint8_t)p; o[3] = (uint8_t)(p >> 24);
                if (!o[3]) o[0] = o[1] = o[2] = 0;
            }
        }
        jobj *u8 = js_bin_u8_new(rt, buf, (uint32_t)(w * h * 4)); kfree(buf);
        return jobjv(u8); }
    case O_PUTDATA: {
        const uint8_t *d = 0; uint32_t n = 0; if (!js_bin_bytes(ARG(2), &d, &n)) return jundef();
        f64 v[8]; for (int i = 0; i < 8; i++) v[i] = num(rt, ARG(3 + i));
        for (int i = 0; i < 8; i++) if (f64_is_nan(v[i])) return jundef();
        int64_t iw = f64_to_i64(v[0]), ih = f64_to_i64(v[1]), dx = f64_to_i64(f64_floor(v[2])), dy = f64_to_i64(f64_floor(v[3]));
        int64_t rx = f64_to_i64(f64_floor(v[4])), ry = f64_to_i64(f64_floor(v[5])), rw = f64_to_i64(f64_floor(v[6])), rh = f64_to_i64(f64_floor(v[7]));
        if (iw <= 0 || ih <= 0 || (uint64_t)iw * (uint64_t)ih * 4u > n || !c->px) return jundef();
        if (rw < 0) { rx += rw; rw = -rw; }
        if (rh < 0) { ry += rh; rh = -rh; }
        if (rx < 0) { rw += rx; rx = 0; }
        if (ry < 0) { rh += ry; ry = 0; }
        if (rx + rw > iw) rw = iw - rx;
        if (ry + rh > ih) rh = ih - ry;
        toca(c, dx + rx, dy + ry, dx + rx + rw, dy + ry + rh);
        for (int64_t yy = ry; yy < ry + rh; yy++) {
            int64_t ty = dy + yy; if (ty < 0 || ty >= c->h) continue;
            for (int64_t xx = rx; xx < rx + rw; xx++) {
                int64_t tx = dx + xx; if (tx < 0 || tx >= c->w) continue;
                const uint8_t *s = d + ((size_t)yy * (size_t)iw + (size_t)xx) * 4u;
                c->px[(size_t)ty * (size_t)c->w + (size_t)tx] = ((uint32_t)s[3] << 24) | ((uint32_t)s[0] << 16) | ((uint32_t)s[1] << 8) | s[2];
            }
        }
        c->gen = ++wd_canvas.serial; return jundef(); }
    default: break;
    }
    return jundef();
}
/* SOMA_1136_WEBGL: lo que gljs.c necesita de los canvas y de las imagenes de la pagina */
struct cvgl { int w, h; uint32_t *px; void **gl; };
#ifdef SOMA_GL                    /* solo en el proceso del navegador: el dibujo en 3D (src/user/gl) */
int wcv_gl(struct jrt *rt, jv canvas, struct cvgl *o) { struct cvs *c = cv_get(rt, canvas); if (!c || c->gl) return 0; o->w = c->w; o->h = c->h; o->px = c->px; o->gl = &c->gl; return 1; }
void wcv_gl_cambia(void) { wd_canvas.serial++; }
int wcv_en_pagina(jv v) { return v.t == JT_OBJ && v.u.o->cls == JC_HOST && v.u.o->u.host.kind == 1 && v.u.o->u.host.p && (((struct wnode *)v.u.o->u.host.p)->flags & WNF_INDOC); }
void wcv_gl_refresca(struct jrt *rt, jv canvas) { (void)cv_get(rt, canvas); }
int wcv_medidas(struct jrt *rt, jv v, int *w, int *h) { (void)rt; if (v.t != JT_OBJ || v.u.o->cls != JC_HOST || v.u.o->u.host.kind != 1) return 0;
    struct wnode *n = (struct wnode *)v.u.o->u.host.p;
    if (!n || n->type != WN_ELEM || n->tag != WT_CANVAS) return 0; *w = attr_dim(n, "width", 300); *h = attr_dim(n, "height", 150); return 1; }
const uint32_t *wcv_pixeles(struct jrt *rt, jv v, int *w, int *h, int *alfa)      /* un canvas, o una imagen guardada a su tamano */
{
    if (v.t != JT_OBJ || v.u.o->cls != JC_HOST || v.u.o->u.host.kind != 1) return 0;
    struct wnode *n = (struct wnode *)v.u.o->u.host.p;
    if (!n || n->type != WN_ELEM) return 0;
    if (n->tag == WT_CANVAS) { struct cvs *c = cv_get(rt, v); if (!c || !c->px) return 0; *w = c->w; *h = c->h; *alfa = 1; return c->px; }
    const uint32_t *px = 0; int nw = 0, nh = 0; if (n->tag != WT_IMG || !wd_canvas.page_img || !wd_canvas.page_img(rt->doc, n, &px, w, h, alfa, &nw, &nh) || nw != *w || nh != *h) return 0; return px;
}
#endif
void wcv_js_register(struct jrt *rt)
{
    js_def(rt, rt->global, js_intern_c(rt, "__cv"), jobjv(js_native(rt, "__cv", g_cv_op, 2, 0)), 0);
}
