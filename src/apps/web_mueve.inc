/* SOMA_964_ANIMACIONES, la parte de estilos (incluido en web_css.c): @keyframes, las listas de transition y animation, las curvas y la mezcla
 * entre dos estilos ya calculados. Quien lleva el tiempo es web_anim.inc (web_page.c). */
/* grupos de propiedades que se mezclan juntas. AG_MAQ: cambian la maquetacion; AG_HER: las heredan los hijos (hay que recalcular estilos) */
enum { AG_OPACITY, AG_TRANSFORM, AG_TRANSLATE, AG_ROTATE, AG_SCALE, AG_COLOR, AG_BG, AG_BCOLOR, AG_RADIUS, AG_SHADOW, AG_BGPOS, AG_ORIGIN, AG_VISIBLE, AG_FILL, AG_STROKE, AG_SW, AG_FILTRO, AG_DETRAS, AG_RECORTE, AG_TSOM, AG_DASH, AG_DASHO, AG_GEO, AG_TINTA,   /* SOMA_987: las de los dibujos */
       AG_WIDTH, AG_HEIGHT, AG_MINW, AG_MAXW, AG_MINH, AG_MAXH, AG_TOP, AG_RIGHT, AG_BOTTOM, AG_LEFT, AG_MT, AG_MR, AG_MB, AG_ML, AG_PT, AG_PR, AG_PB, AG_PL, AG_BW, AG_FONT, AG_LH, AG_LS,
       AG_GROW, AG_SHRINK, AG_BASIS, AG_GAP, AG_TRACKS, AG_ZI, AG_OTRA };
#define AB(x) (1ull << (x))
#define AG_MAQ (~(AB(AG_WIDTH) - 1) & (AB(AG_OTRA + 1) - 1))
#define AG_HER (AB(AG_COLOR) | AB(AG_VISIBLE) | AB(AG_FILL) | AB(AG_STROKE) | AB(AG_SW) | AB(AG_TSOM) | AB(AG_FONT) | AB(AG_LH) | AB(AG_LS) | AB(AG_OTRA))
#define AG_TODO (AB(AG_OTRA) - 1)
static uint32_t mz_color(uint32_t a, uint32_t b, int64_t k); static int64_t mz_n(int64_t a, int64_t b, int64_t k);
#include "web_trazo.inc"   /* SOMA_987_TRAZOS */
static uint64_t ag_de(int prop)
{
    switch (prop) {
    case PR_OPACITY: return AB(AG_OPACITY); case PR_TRANSFORM: return AB(AG_TRANSFORM); case PR_TRANSLATE: return AB(AG_TRANSLATE); case PR_ROTATE: return AB(AG_ROTATE); case PR_SCALE: return AB(AG_SCALE);
    case PR_COLOR: return AB(AG_COLOR); case PR_BACKGROUND: return AB(AG_BG) | AB(AG_BGPOS); case PR_BACKGROUND_COLOR: return AB(AG_BG); case PR_BACKGROUND_POSITION: case PR_BACKGROUND_POSITION_X: case PR_BACKGROUND_SIZE: return AB(AG_BGPOS);
    case PR_BORDER_COLOR: case PR_BORDER_TOP_COLOR: case PR_BORDER_RIGHT_COLOR: case PR_BORDER_BOTTOM_COLOR: case PR_BORDER_LEFT_COLOR: case PR_BORDER_BLOCK_COLOR: case PR_BORDER_INLINE_COLOR: return AB(AG_BCOLOR);
    case PR_BORDER: case PR_BORDER_TOP: case PR_BORDER_RIGHT: case PR_BORDER_BOTTOM: case PR_BORDER_LEFT: case PR_BORDER_BLOCK: case PR_BORDER_INLINE: return AB(AG_BCOLOR) | AB(AG_BW);
    case PR_BORDER_WIDTH: case PR_BORDER_TOP_WIDTH: case PR_BORDER_RIGHT_WIDTH: case PR_BORDER_BOTTOM_WIDTH: case PR_BORDER_LEFT_WIDTH: case PR_BORDER_BLOCK_WIDTH: case PR_BORDER_INLINE_WIDTH: return AB(AG_BW);
    case PR_BORDER_RADIUS: case PR_TOP_LEFT_RADIUS: case PR_TOP_RIGHT_RADIUS: case PR_BOTTOM_LEFT_RADIUS: case PR_BOTTOM_RIGHT_RADIUS: return AB(AG_RADIUS);
    case PR_FILTER: return AB(AG_FILTRO); case PR_BACKDROP_FILTER: return AB(AG_DETRAS); case PR_CLIP_PATH: return AB(AG_RECORTE); case PR_TEXT_SHADOW: return AB(AG_TSOM);   /* SOMA_981 */
    case PR_BOX_SHADOW: return AB(AG_SHADOW); case PR_TRANSFORM_ORIGIN: return AB(AG_ORIGIN); case PR_VISIBILITY: return AB(AG_VISIBLE); case PR_FILL: return AB(AG_FILL); case PR_STROKE: return AB(AG_STROKE); case PR_STROKE_WIDTH: return AB(AG_SW);
    case PR_WIDTH: return AB(AG_WIDTH); case PR_HEIGHT: return AB(AG_HEIGHT); case PR_MIN_WIDTH: return AB(AG_MINW); case PR_MAX_WIDTH: return AB(AG_MAXW); case PR_MIN_HEIGHT: return AB(AG_MINH); case PR_MAX_HEIGHT: return AB(AG_MAXH);
    case PR_TOP: return AB(AG_TOP); case PR_RIGHT: return AB(AG_RIGHT); case PR_BOTTOM: return AB(AG_BOTTOM); case PR_LEFT: return AB(AG_LEFT); case PR_INSET: return AB(AG_TOP) | AB(AG_RIGHT) | AB(AG_BOTTOM) | AB(AG_LEFT); case PR_INSET_INLINE: return AB(AG_RIGHT) | AB(AG_LEFT); case PR_INSET_BLOCK: return AB(AG_TOP) | AB(AG_BOTTOM);
    case PR_MARGIN: return AB(AG_MT) | AB(AG_MR) | AB(AG_MB) | AB(AG_ML); case PR_MARGIN_TOP: return AB(AG_MT); case PR_MARGIN_RIGHT: return AB(AG_MR); case PR_MARGIN_BOTTOM: return AB(AG_MB); case PR_MARGIN_LEFT: return AB(AG_ML); case PR_MARGIN_INLINE: return AB(AG_ML) | AB(AG_MR); case PR_MARGIN_BLOCK: return AB(AG_MT) | AB(AG_MB);
    case PR_PADDING: return AB(AG_PT) | AB(AG_PR) | AB(AG_PB) | AB(AG_PL); case PR_PADDING_TOP: return AB(AG_PT); case PR_PADDING_RIGHT: return AB(AG_PR); case PR_PADDING_BOTTOM: return AB(AG_PB); case PR_PADDING_LEFT: return AB(AG_PL); case PR_PADDING_INLINE: return AB(AG_PL) | AB(AG_PR); case PR_PADDING_BLOCK: return AB(AG_PT) | AB(AG_PB);
    case PR_FONT_SIZE: return AB(AG_FONT); case PR_LINE_HEIGHT: return AB(AG_LH); case PR_LETTER_SPACING: return AB(AG_LS); case PR_FLEX: return AB(AG_GROW) | AB(AG_SHRINK) | AB(AG_BASIS); case PR_FLEX_GROW: return AB(AG_GROW); case PR_FLEX_SHRINK: return AB(AG_SHRINK); case PR_FLEX_BASIS: return AB(AG_BASIS);
    case PR_GAP: case PR_GRID_GAP: case PR_ROW_GAP: case PR_COLUMN_GAP: return AB(AG_GAP); case PR_GRID_TEMPLATE_ROWS: case PR_GRID_TEMPLATE_COLUMNS: return AB(AG_TRACKS); case PR_Z_INDEX: return AB(AG_ZI);
    default: { int k = svp_de(prop); k = k >= 0 ? svp_grupo(k) : -1; return k >= 0 ? AB(k) : AB(AG_OTRA); }
    }
}
static uint32_t mz_color(uint32_t a, uint32_t b, int64_t k)            /* con el alfa multiplicado, como la norma */
{
    int64_t aa = a >> 24, ba = b >> 24, al = aa * (Q1 - k) + ba * k; if (al <= 0) return 0; if (al > 255ll * Q1) al = 255ll * Q1;
    uint32_t r = (uint32_t)((al + 32768) >> 16) << 24;
    for (int s = 16; s >= 0; s -= 8) { int64_t v = (((int64_t)((a >> s) & 255) * aa * (Q1 - k) + (int64_t)((b >> s) & 255) * ba * k) + al / 2) / al; r |= (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << s; }
    return r;
}
static int64_t mz_n(int64_t a, int64_t b, int64_t k) { int64_t d = (b - a) * k; return a + (d >= 0 ? (d + 32768) >> 16 : -((-d + 32768) >> 16)); }
#define MZI(f, lo, hi) do { int64_t v_ = mz_n(A->f, B->f, k); o->f = v_ < (lo) ? (lo) : v_ > (hi) ? (hi) : v_; } while (0)
static void mz_len(struct wlen *o, const struct wlen *a, const struct wlen *b, int64_t k, int nn)   /* nn: no puede ser negativo */
{
    if (a->kind != b->kind || (a->kind != LK_VAL && a->kind != LK_FR)) { *o = k < 32768 ? *a : *b; return; }
    *o = k < 32768 ? *a : *b; o->ex = 0; o->px = (int32_t)mz_n(a->px, b->px, k); o->pct = (int32_t)mz_n(a->pct, b->pct, k); if (nn && o->px < 0 && !o->pct) o->px = 0;
}
/* transformaciones: si las dos listas tienen las mismas funciones, una a una; si no, matriz a matriz (descompuesta: mueve, gira, escala) */
static const struct wtf *mz_tf(struct wcss *c, const struct wtf *a, const struct wtf *b, int64_t k)
{
    static const struct wtf vacia; if (a == b) return a;
    if (!a) a = &vacia;
    if (!b) b = &vacia;
    struct wtf r; memset(&r, 0, sizeof r); int n = a->n > b->n ? a->n : b->n, igual = 1; int m = a->n < b->n ? a->n : b->n;
    for (int i = 0; i < m; i++) if (a->op[i].op != b->op[i].op) igual = 0;
    if (igual) {
        for (int i = 0; i < n; i++) {
            struct wtfop id; memset(&id, 0, sizeof id); const struct wtfop *q = i < b->n ? &b->op[i] : &a->op[i]; id.op = q->op; tf_px(&id.x, 0); tf_px(&id.y, 0); if (id.op == TF_ESCALA) id.v[0] = id.v[1] = Q1; else if (id.op == TF_MATRIZ) id.v[0] = id.v[3] = Q1;
            const struct wtfop *x = i < a->n ? &a->op[i] : &id, *y = i < b->n ? &b->op[i] : &id; struct wtfop *o = &r.op[i]; o->op = q->op;
            if (o->op == TF_MUEVE) { mz_len(&o->x, &x->x, &y->x, k, 0); mz_len(&o->y, &x->y, &y->y, k, 0); } else for (int j = 0; j < 6; j++) o->v[j] = (int32_t)mz_n(x->v[j], y->v[j], k);
        }
        r.n = (uint8_t)n; return tf_guarda(c, &r);
    }
    int64_t d[2][5]; const struct wtf *L[2] = { a, b };                   /* mueve x, mueve y, giro, escala x, escala y (sin tamano: los % quedan fuera) */
    for (int q = 0; q < 2; q++) { struct m34 M; m34_id(&M); tf_aplica(&M, L[q], 0, 0); int64_t A = M.m[0][0], B = M.m[1][0], C = M.m[0][1], D = M.m[1][1], sx = q_raiz((uint64_t)(A * A + B * B)), sy = q_raiz((uint64_t)(C * C + D * D)); if (qmul(A, D) - qmul(B, C) < 0) sy = -sy; d[q][0] = M.m[0][3]; d[q][1] = M.m[1][3]; d[q][2] = q_atan2(B, A); d[q][3] = sx; d[q][4] = sy; }
    if (d[1][2] - d[0][2] > 180000) d[1][2] -= 360000; else if (d[0][2] - d[1][2] > 180000) d[1][2] += 360000;
    r.n = 3; r.op[0].op = TF_MUEVE; tf_px(&r.op[0].x, (int)(mz_n(d[0][0], d[1][0], k) >> 16)); tf_px(&r.op[0].y, (int)(mz_n(d[0][1], d[1][1], k) >> 16)); r.op[1].op = TF_GIRA; r.op[1].v[0] = (int32_t)mz_n(d[0][2], d[1][2], k); r.op[2].op = TF_ESCALA; r.op[2].v[0] = (int32_t)mz_n(d[0][3], d[1][3], k); r.op[2].v[1] = (int32_t)mz_n(d[0][4], d[1][4], k);
    return tf_guarda(c, &r);
}
/* SOMA_965: sombras una a una (la que falta, transparente) y fondos con las mismas capas (las posiciones, los tamanos y los colores) */
static const struct wsombras *mz_som(struct wcss *c, const struct wsombras *a, const struct wsombras *b, int64_t k)
{
    static const struct wsombras vacia; if (a == b || k <= 0) return a;
    if (k == Q1) return b;
    if (!a) a = &vacia;
    if (!b) b = &vacia;
    struct wsombras **s = &c->so_mz[c->mz_i++ & 63]; if (!*s) *s = (struct wsombras *)wa_alloc(&c->d->ar, sizeof **s);
    struct wsombras *o = *s; if (!o) return b;
    memset(o, 0, sizeof *o); o->n = a->n > b->n ? a->n : b->n;
    for (uint32_t i = 0; i < o->n; i++) {
        struct wsombra x, y; if (i < a->n) x = a->s[i]; else { memset(&x, 0, sizeof x); x.dentro = b->s[i].dentro; } if (i < b->n) y = b->s[i]; else { memset(&y, 0, sizeof y); y.dentro = x.dentro; }
        if (x.dentro != y.dentro) { o->s[i] = k < 32768 ? x : y; continue; }
        o->s[i].dentro = x.dentro; o->s[i].c = mz_color(x.c, y.c, k); o->s[i].x = (int16_t)mz_n(x.x, y.x, k); o->s[i].y = (int16_t)mz_n(x.y, y.y, k); o->s[i].b = (int16_t)mz_n(x.b, y.b, k); if (o->s[i].b < 0) o->s[i].b = 0; o->s[i].e = (int16_t)mz_n(x.e, y.e, k);
    }
    return o;
}
static int fon_igual(const struct wfondo *a, const struct wfondo *b, int col)   /* las mismas capas, salvo posicion y tamano (y colores si col) */
{
    if (!a || !b || a->n != b->n) return 0;
    for (uint32_t i = 0; i < a->n; i++) { const struct wfcapa *x = &a->c[i], *y = &b->c[i]; if (x->tipo != y->tipo || x->n != y->n || x->url != y->url || x->clip != y->clip || x->repite != y->repite || x->lado != y->lado) return 0; if (!col && (x->ang != y->ang || memcmp(x->col, y->col, sizeof x->col))) return 0; }
    return 1;
}
static const struct wfondo *mz_fon(struct wcss *c, const struct wfondo *a, const struct wfondo *b, int64_t k, int col)
{
    if (a == b || k <= 0) return a;
    if (k == Q1) return b;
    if (!fon_igual(a, b, 0)) { (void)col; return k < 32768 ? a : b; }          /* background-image no se mezcla: cambia de golpe */
    struct wfondo **s = &c->fo_mz[c->mz_i++ & 63]; if (!*s) *s = (struct wfondo *)wa_alloc(&c->d->ar, sizeof **s);
    struct wfondo *o = *s; if (!o) return b;
    { const struct wfondo *q = k < 32768 ? a : b; memcpy(o, q, sizeof *q - sizeof q->c + sizeof q->c[0] * q->n); }      /* SOMA_1004: solo tiene sitio para sus capas (web_pintura.inc) */
    for (uint32_t i = 0; i < o->n; i++) { mz_len(&o->c[i].px, &a->c[i].px, &b->c[i].px, k, 0); mz_len(&o->c[i].py, &a->c[i].py, &b->c[i].py, k, 0); mz_len(&o->c[i].sw, &a->c[i].sw, &b->c[i].sw, k, 1); mz_len(&o->c[i].sh, &a->c[i].sh, &b->c[i].sh, k, 1); }
    return o;
}
static const struct wpistas *mz_pis(struct wcss *c, const struct wpistas *a, const struct wpistas *b, int64_t k)   /* pistas de rejilla (0fr -> 1fr) */
{
    if (a == b || k <= 0) return a;
    if (k == Q1 || !a || !b || a->n != b->n || a->rep_n || b->rep_n) return k < 32768 ? a : b;
    struct wpistas **s = &c->pi_mz[c->mz_i++ & 63]; if (!*s) *s = (struct wpistas *)wa_alloc(&c->d->ar, sizeof **s);
    struct wpistas *o = *s; if (!o) return b;
    *o = *b; for (int i = 0; i < o->n; i++) { mz_len(&o->p[i].mn, &a->p[i].mn, &b->p[i].mn, k, 1); mz_len(&o->p[i].mx, &a->p[i].mx, &b->p[i].mx, k, 1); }
    return o;
}
static const struct wfilt *mz_fil(struct wcss *c, const struct wfilt *x, const struct wfilt *y, int64_t k); static const struct wclipf *mz_cl(struct wcss *c, const struct wclipf *x, const struct wclipf *y, int64_t k);
/* o = mezcla de A y B en k (Q16; puede salirse de 0..1 con las curvas que rebotan) para los grupos de g; lo demas de o no se toca */
void wc_mezcla(struct wcss *c, struct wstyle *o, const struct wstyle *A, const struct wstyle *B, int64_t k, uint64_t g)
{
    wc_est_gen++; wc_svg_gen += o->en_svg;                               /* SOMA_979: los dibujos se miran otra vez */
#define SI(x) if (g & AB(x))
    int med = k < 32768;
    SI(AG_OPACITY) MZI(opacity, 0, 255);
    SI(AG_TRANSFORM) o->tf = mz_tf(c, A->tf, B->tf, k);
    SI(AG_TRANSLATE) o->tfi[0] = mz_tf(c, A->tfi[0], B->tfi[0], k);
    SI(AG_ROTATE) o->tfi[1] = mz_tf(c, A->tfi[1], B->tfi[1], k);
    SI(AG_SCALE) o->tfi[2] = mz_tf(c, A->tfi[2], B->tfi[2], k);
    SI(AG_COLOR) o->color = mz_color(A->color, B->color, k);
    SI(AG_BG) { o->bg_color = mz_color(A->bg_color, B->bg_color, k); if (A->has_grad && B->has_grad) { o->grad_a = mz_color(A->grad_a, B->grad_a, k); o->grad_b = mz_color(A->grad_b, B->grad_b, k); } else { const struct wstyle *q = med ? A : B; o->has_grad = q->has_grad; o->grad_a = q->grad_a; o->grad_b = q->grad_b; o->grad_dir = q->grad_dir; o->bg_image = q->bg_image; } o->fon = mz_fon(c, A->fon, B->fon, k, 1); }
    SI(AG_BCOLOR) for (int i = 0; i < 4; i++) o->border_color[i] = mz_color(A->border_color[i], B->border_color[i], k);
    SI(AG_RADIUS) { MZI(radius, 0, 32000); for (int i = 0; i < 8; i++) mz_len(&o->rad[i >> 2][i & 3], &A->rad[i >> 2][i & 3], &B->rad[i >> 2][i & 3], k, 1); }
    SI(AG_SHADOW) {
        o->som = mz_som(c, A->som, B->som, k);
        uint32_t ca = A->shadow_color, cb = B->shadow_color; o->shadow_color = mz_color(ca, cb, k); int16_t *f[4] = { &o->shadow_x, &o->shadow_y, &o->shadow_blur, &o->shadow_spread }; const int16_t fa[4] = { A->shadow_x, A->shadow_y, A->shadow_blur, A->shadow_spread }, fb[4] = { B->shadow_x, B->shadow_y, B->shadow_blur, B->shadow_spread };
        for (int i = 0; i < 4; i++) *f[i] = (int16_t)mz_n(ca >> 24 ? fa[i] : 0, cb >> 24 ? fb[i] : 0, k);
        for (int i = 0; i < 4; i++) { const struct wstyle *q = med ? A : B; o->xsh_c[i] = A->xsh_c[i] && B->xsh_c[i] ? mz_color(A->xsh_c[i], B->xsh_c[i], k) : q->xsh_c[i]; o->xsh_x[i] = q->xsh_x[i]; o->xsh_y[i] = q->xsh_y[i]; o->xsh_b[i] = q->xsh_b[i]; o->xsh_s[i] = q->xsh_s[i]; }
        const struct wstyle *q = med ? A : B; if (B->shadow_color >> 24 && !(o->shadow_color >> 24)) o->shadow_color = 0x01000000u; o->ish_color = q->ish_color; o->ish_x = q->ish_x; o->ish_y = q->ish_y; o->ish_blur = q->ish_blur; o->ish_spread = q->ish_spread;
    }
    SI(AG_BGPOS) { o->fon = mz_fon(c, A->fon, B->fon, k, (g & AB(AG_BG)) != 0); MZI(bg_pos_x, -30000, 30000); MZI(bg_pos_y, -30000, 30000); MZI(bg_off_x, -30000, 30000); MZI(bg_off_y, -30000, 30000); mz_len(&o->bg_w, &A->bg_w, &B->bg_w, k, 1); mz_len(&o->bg_h, &A->bg_h, &B->bg_h, k, 1); }
    SI(AG_FILTRO) o->fil = mz_fil(c, A->fil, B->fil, k);
    SI(AG_DETRAS) o->bdf = mz_fil(c, A->bdf, B->bdf, k);
    SI(AG_RECORTE) o->rec = mz_cl(c, A->rec, B->rec, k);
    SI(AG_TSOM) o->tsom = mz_som(c, A->tsom, B->tsom, k);
    SI(AG_ORIGIN) { mz_len(&o->to_x, &A->to_x, &B->to_x, k, 0); mz_len(&o->to_y, &A->to_y, &B->to_y, k, 0); }
    SI(AG_VISIBLE) o->visibility = A->visibility == B->visibility ? A->visibility : k <= 0 ? A->visibility : k >= Q1 ? B->visibility : 0;   /* se ve mientras dura */
    SI(AG_FILL) o->svg_fill = (A->svg_fill >> 24) && (B->svg_fill >> 24) ? mz_color(A->svg_fill, B->svg_fill, k) : (med ? A : B)->svg_fill;
    SI(AG_STROKE) o->svg_stroke = (A->svg_stroke >> 24) && (B->svg_stroke >> 24) ? mz_color(A->svg_stroke, B->svg_stroke, k) : (med ? A : B)->svg_stroke;
    SI(AG_SW) MZI(svg_sw, 0, 32000);
    SI(AG_WIDTH) mz_len(&o->width, &A->width, &B->width, k, 1);
    SI(AG_HEIGHT) mz_len(&o->height, &A->height, &B->height, k, 1);
    SI(AG_MINW) mz_len(&o->min_w, &A->min_w, &B->min_w, k, 1);
    SI(AG_MAXW) mz_len(&o->max_w, &A->max_w, &B->max_w, k, 1);
    SI(AG_MINH) mz_len(&o->min_h, &A->min_h, &B->min_h, k, 1);
    SI(AG_MAXH) mz_len(&o->max_h, &A->max_h, &B->max_h, k, 1);
    SI(AG_TOP) mz_len(&o->top, &A->top, &B->top, k, 0);
    SI(AG_RIGHT) mz_len(&o->right, &A->right, &B->right, k, 0);
    SI(AG_BOTTOM) mz_len(&o->bottom, &A->bottom, &B->bottom, k, 0);
    SI(AG_LEFT) mz_len(&o->left, &A->left, &B->left, k, 0);
    for (int i = 0; i < 4; i++) { SI(AG_MT + i) mz_len(&o->margin[i], &A->margin[i], &B->margin[i], k, 0); SI(AG_PT + i) mz_len(&o->padding[i], &A->padding[i], &B->padding[i], k, 1);
    SI(AG_BW) { MZI(border_w[i], 0, 1000); o->border_style[i] = A->border_style[i] && B->border_style[i] ? (med ? A : B)->border_style[i] : A->border_style[i] | B->border_style[i]; } }
    SI(AG_FONT) { MZI(font_px, 1, 2000); o->fs_zero = (med ? A : B)->fs_zero; }
    SI(AG_LH) { if (A->lh_mode == B->lh_mode) MZI(lh_val, 0, 32000); else { o->lh_mode = (med ? A : B)->lh_mode; o->lh_val = (med ? A : B)->lh_val; } }
    SI(AG_LS) MZI(letter_sp, -1024000, 1024000);
    SI(AG_GROW) MZI(flex_grow, 0, 100000000);
    SI(AG_SHRINK) MZI(flex_shrink, 0, 100000000);
    SI(AG_BASIS) mz_len(&o->flex_basis, &A->flex_basis, &B->flex_basis, k, 1);
    SI(AG_GAP) { mz_len(&o->gap_r, &A->gap_r, &B->gap_r, k, 1); mz_len(&o->gap_c, &A->gap_c, &B->gap_c, k, 1); }
    SI(AG_ZI) MZI(z_index, -2147483647LL, 2147483647LL);
    SI(AG_TRACKS) for (int i = 0; i < 2; i++) o->gt[i] = mz_pis(c, A->gt[i], B->gt[i], k);
#undef SI
    svp_mezcla(c, o, A, B, k, g);
    tf_fija(o);
}
/* los grupos en que dos estilos se diferencian */
uint64_t wc_difiere(const struct wstyle *A, const struct wstyle *B)
{
    uint64_t g = 0;
#define D(x, f) if (A->f != B->f) g |= AB(x)
#define DL(x, f) if (A->f.kind != B->f.kind || A->f.px != B->f.px || A->f.pct != B->f.pct || A->f.ex != B->f.ex) g |= AB(x)
    D(AG_OPACITY, opacity); D(AG_TRANSFORM, tf); D(AG_TRANSLATE, tfi[0]); D(AG_ROTATE, tfi[1]); D(AG_SCALE, tfi[2]); D(AG_COLOR, color); D(AG_BG, bg_color); if (A->has_grad && B->has_grad) { D(AG_BG, grad_a); D(AG_BG, grad_b); }
    for (int i = 0; i < 4; i++) { if ((A->border_w[i] || B->border_w[i])) D(AG_BCOLOR, border_color[i]); D(AG_BW, border_w[i]); DL(AG_MT + i, margin[i]); DL(AG_PT + i, padding[i]); }
    if (A->fon != B->fon) g |= fon_igual(A->fon, B->fon, 0) ? AB(AG_BGPOS) : AB(AG_BG);
    if (A->som != B->som) g |= AB(AG_SHADOW);
    D(AG_FILTRO, fil); D(AG_DETRAS, bdf); D(AG_RECORTE, rec); D(AG_TSOM, tsom);
    for (int i = 0; i < 8; i++) DL(AG_RADIUS, rad[i >> 2][i & 3]);
    D(AG_RADIUS, radius); D(AG_SHADOW, shadow_color); if (A->shadow_color >> 24 || B->shadow_color >> 24) { D(AG_SHADOW, shadow_x); D(AG_SHADOW, shadow_y); D(AG_SHADOW, shadow_blur); D(AG_SHADOW, shadow_spread); }
    D(AG_BGPOS, bg_pos_x); D(AG_BGPOS, bg_pos_y); D(AG_BGPOS, bg_off_x); D(AG_BGPOS, bg_off_y); DL(AG_BGPOS, bg_w); DL(AG_BGPOS, bg_h); DL(AG_ORIGIN, to_x); DL(AG_ORIGIN, to_y); D(AG_VISIBLE, visibility); D(AG_FILL, svg_fill); D(AG_STROKE, svg_stroke); D(AG_SW, svg_sw);
    DL(AG_WIDTH, width); DL(AG_HEIGHT, height); DL(AG_MINW, min_w); DL(AG_MAXW, max_w); DL(AG_MINH, min_h); DL(AG_MAXH, max_h); DL(AG_TOP, top); DL(AG_RIGHT, right); DL(AG_BOTTOM, bottom); DL(AG_LEFT, left);
    D(AG_FONT, font_px); D(AG_LH, lh_val); D(AG_LS, letter_sp); D(AG_GROW, flex_grow); D(AG_SHRINK, flex_shrink); DL(AG_BASIS, flex_basis); DL(AG_GAP, gap_r); DL(AG_GAP, gap_c); D(AG_ZI, z_index);
    D(AG_TRACKS, gt[0]);
    D(AG_TRACKS, gt[1]);
#undef D
#undef DL
    return g | svp_difiere(A, B);
}
/* de longitud automatica a fija no hay mezcla posible: ese cambio es de golpe, y no empieza ninguna transicion */
uint64_t wc_mezclable(const struct wstyle *A, const struct wstyle *B, uint64_t g)
{
#define L(x, f) if ((g & AB(x)) && (A->f.kind != B->f.kind || (A->f.kind != LK_VAL && A->f.kind != LK_FR))) g &= ~AB(x)
    L(AG_WIDTH, width); L(AG_HEIGHT, height); L(AG_MINW, min_w); L(AG_MAXW, max_w); L(AG_MINH, min_h); L(AG_MAXH, max_h); L(AG_TOP, top); L(AG_RIGHT, right); L(AG_BOTTOM, bottom); L(AG_LEFT, left); L(AG_BASIS, flex_basis); for (int i = 0; i < 4; i++) L(AG_MT + i, margin[i]);
#undef L
    return g & ~AB(AG_OTRA);
}
static const struct { uint8_t g; const char *n; } AG_NOM[] = { { AG_OPACITY, "opacity" }, { AG_FILTRO, "filter" }, { AG_DETRAS, "backdrop-filter" }, { AG_RECORTE, "clip-path" }, { AG_TSOM, "text-shadow" }, { AG_DASH, "stroke-dasharray" }, { AG_DASHO, "stroke-dashoffset" }, { AG_GEO, "r" }, { AG_TINTA, "fill-opacity" }, { AG_TRANSFORM, "transform" }, { AG_TRANSLATE, "translate" }, { AG_ROTATE, "rotate" }, { AG_SCALE, "scale" }, { AG_COLOR, "color" }, { AG_BG, "background-color" }, { AG_BCOLOR, "border-color" }, { AG_RADIUS, "border-radius" }, { AG_SHADOW, "box-shadow" }, { AG_BGPOS, "background-position" }, { AG_ORIGIN, "transform-origin" }, { AG_VISIBLE, "visibility" }, { AG_FILL, "fill" }, { AG_STROKE, "stroke" }, { AG_SW, "stroke-width" },
    { AG_WIDTH, "width" }, { AG_HEIGHT, "height" }, { AG_MINW, "min-width" }, { AG_MAXW, "max-width" }, { AG_MINH, "min-height" }, { AG_MAXH, "max-height" }, { AG_TOP, "top" }, { AG_RIGHT, "right" }, { AG_BOTTOM, "bottom" }, { AG_LEFT, "left" }, { AG_MT, "margin-top" }, { AG_MR, "margin-right" }, { AG_MB, "margin-bottom" }, { AG_ML, "margin-left" }, { AG_PT, "padding-top" }, { AG_PR, "padding-right" }, { AG_PB, "padding-bottom" }, { AG_PL, "padding-left" },
    { AG_BW, "border-width" }, { AG_FONT, "font-size" }, { AG_LH, "line-height" }, { AG_LS, "letter-spacing" }, { AG_GROW, "flex-grow" }, { AG_SHRINK, "flex-shrink" }, { AG_BASIS, "flex-basis" }, { AG_GAP, "gap" }, { AG_TRACKS, "grid-template-rows" }, { AG_ZI, "z-index" } };
/* el nombre de la propiedad i del grupo g (los eventos van por propiedad suelta: border-color son cuatro); 0 = no hay mas */
const char *wc_ag_nombre(int g, int i)
{
    static const char *const L4[3][4] = { { "border-top-color", "border-right-color", "border-bottom-color", "border-left-color" }, { "border-top-width", "border-right-width", "border-bottom-width", "border-left-width" }, { "border-top-left-radius", "border-top-right-radius", "border-bottom-right-radius", "border-bottom-left-radius" } };
    int q = g == AG_BCOLOR ? 0 : g == AG_BW ? 1 : g == AG_RADIUS ? 2 : -1; if (q >= 0) return i < 4 ? L4[q][i] : 0;
    if (i) return 0;
    for (unsigned k = 0; k < sizeof AG_NOM / sizeof AG_NOM[0]; k++) if (AG_NOM[k].g == g) return AG_NOM[k].n;
    return "all";
}
uint64_t wc_ag_clase(int que) { return que == 0 ? AG_MAQ : que == 1 ? AG_HER : que == 2 ? AB(AG_OPACITY) | AB(AG_TRANSFORM) | AB(AG_TRANSLATE) | AB(AG_ROTATE) | AB(AG_SCALE) : que == 6 ? AB(AG_DASH) | AB(AG_DASHO) | AB(AG_GEO) | AB(AG_TINTA) | AB(AG_FILL) | AB(AG_STROKE) | AB(AG_SW) : que == 3 ? AB(AG_FONT) | AB(AG_LH) | AB(AG_LS) : que == 4 ? AB(AG_COLOR) | AB(AG_FILL) | AB(AG_STROKE) | AB(AG_SW) | AB(AG_VISIBLE) : AB(AG_OTRA); }

/* ------------------------------------------------------------ listas: el elemento i (vuelve a empezar si es mas corta) */
static const char *lista_i(const char *l, int i, uint32_t *n)
{
    *n = 0; if (!l) return 0; int tot = 1, d = 0; for (const char *p = l; *p; p++) { if (*p == '(') d++; else if (*p == ')') d--; else if (*p == ',' && !d) tot++; }
    i %= tot; const char *p = l; d = 0; for (; i; p++) { if (*p == '(') d++; else if (*p == ')') d--; else if (*p == ',' && !d) i--; }
    while (wu_isspace(*p)) p++;
    const char *e = p; d = 0; while (*e && !(*e == ',' && !d)) { if (*e == '(') d++; else if (*e == ')') d--; e++; }
    while (e > p && wu_isspace(e[-1])) e--;
    *n = (uint32_t)(e - p); return p;
}
static int lista_n(const char *l) { if (!l || !*l) return 0; int t = 1, d = 0; for (; *l; l++) { if (*l == '(') d++; else if (*l == ')') d--; else if (*l == ',' && !d) t++; } return t; }
static int32_t an_ms(const char *s, uint32_t n, int32_t def)
{
    if (!s || !n) return def;
    int64_t m; const char *e = s + n; if (n > 5 && wu_strnieq(s, "calc(", 5)) { s += 5; int64_t a; const char *p = q_num(s, e, &a); if (!p) return def; int seg = p < e && (*p == 's' || *p == 'S'); while (p < e && *p != '*' && *p != '/' && *p != ')') p++; int64_t f = 1000000; if (p < e && *p != ')') { char op = *p++; while (p < e && wu_isspace(*p)) p++; if (!q_num(p, e, &f) || !f) return def; if (op == '/') a = a * 1000000 / f; else a = a * f / 1000000; } return (int32_t)(seg ? a / 1000 : a / 1000000); }
    const char *p = q_num(s, e, &m); if (!p) return def;
    if (e - p == 2 && wu_strnieq(p, "ms", 2)) m /= 1000000; else if (e - p == 1 && (*p == 's' || *p == 'S')) m /= 1000; else return def;
    return (int32_t)(m > 100000000 ? 100000000 : m < -100000000 ? -100000000 : m);
}
/* curva de velocidad: x en Q16 (0..1) -> y en Q16 */
static int64_t bz(int64_t a, int64_t b, int64_t t) { int64_t u = Q1 - t; return qmul(3 * qmul(qmul(u, u), t), a) + qmul(3 * qmul(qmul(t, t), u), b) + qmul(qmul(t, t), t); }
int64_t wc_curva(const char *s, uint32_t n, int64_t x)
{
    static const struct { const char *n; int32_t v[4]; } K[] = { { "ease", { 16384, 6554, 16384, 65536 } }, { "ease-in", { 27525, 0, 65536, 65536 } }, { "ease-out", { 0, 0, 38011, 65536 } }, { "ease-in-out", { 27525, 0, 38011, 65536 } } };
    if (x < 0) x = 0;
    if (x > Q1) x = Q1;
    int64_t v[4]; int ok = 0; const char *e = s + n;
    if (!s || !n) { for (int i = 0; i < 4; i++) v[i] = K[0].v[i]; ok = 1; }
    for (unsigned k = 0; !ok && k < 4; k++) if (is_kw(s, n, K[k].n)) { for (int i = 0; i < 4; i++) v[i] = K[k].v[i]; ok = 1; }
    if (!ok && is_kw(s, n, "linear")) return x;
    if (!ok && (is_kw(s, n, "step-start") || is_kw(s, n, "step-end"))) return is_kw(s, n, "step-start") ? Q1 : x >= Q1 ? Q1 : 0;
    if (!ok && n > 6 && wu_strnieq(s, "steps(", 6)) {
        int64_t m; const char *p = q_num(s + 6, e, &m); int64_t c = p ? m / 1000000 : 1; if (c < 1) c = 1; int ini = findn(s, n, "start") != 0, none = findn(s, n, "jump-none") != 0, both = findn(s, n, "jump-both") != 0;
        int64_t q = x * c / Q1; if (ini || both) q++; int64_t d = none ? (c > 1 ? c - 1 : 1) : both ? c + 1 : c; if (x >= Q1 && !none) q = both ? c + 1 : c; if (q > d) q = d; return q * Q1 / d;
    }
    if (!ok && n > 13 && wu_strnieq(s, "cubic-bezier(", 13)) { const char *p = s + 13; ok = 1; for (int i = 0; i < 4; i++) { while (p < e && (wu_isspace(*p) || *p == ',')) p++; int64_t m; p = q_num(p, e, &m); if (!p) { ok = 0; break; } v[i] = q_de_mill(m); } }
    if (!ok && n > 7 && wu_strnieq(s, "linear(", 7)) {                    /* puntos: "0, 0.5 20%, 1.1 40% 60%, 1" (las que rebotan de motion y Tailwind) */
        static int64_t px[80], py[80]; int k = 0; const char *p = s + 7;
        while (p < e && *p != ')' && k < 78) { int64_t a = 0, q1 = -1, q2 = -1, m; while (p < e && (wu_isspace(*p) || *p == ',')) p++; if (p >= e || *p == ')') break; int hay = 0; while (p < e && *p != ',' && *p != ')') { while (p < e && wu_isspace(*p)) p++; if (*p == ',' || *p == ')') break; const char *q = q_num(p, e, &m); if (!q) return x; if (q < e && *q == '%') { if (q1 < 0) q1 = q_de_mill(m / 100); else q2 = q_de_mill(m / 100); q++; } else { a = q_de_mill(m); hay = 1; } p = q; while (p < e && wu_isspace(*p)) p++; } if (!hay) return x; py[k] = a; px[k++] = q1; if (q2 >= 0) { py[k] = a; px[k++] = q2; } }
        if (k < 2) return x;
        if (px[0] < 0) px[0] = 0;
        if (px[k - 1] < 0) px[k - 1] = Q1;
        for (int i = 1; i < k; i++) if (px[i] < 0) { int j = i; while (px[j] < 0) j++; for (int q = i; q < j; q++) px[q] = px[i - 1] + (px[j] - px[i - 1]) * (q - i + 1) / (j - i + 1); }
        int i = 1; while (i < k - 1 && x > px[i]) i++;
        return px[i] == px[i - 1] ? py[i] : py[i - 1] + (py[i] - py[i - 1]) * (x - px[i - 1]) / (px[i] - px[i - 1]);
    }
    if (!ok) return x;
    int64_t lo = 0, hi = Q1, t = x; for (int i = 0; i < 18; i++) { int64_t q = bz(v[0], v[2], t); if (q < x) lo = t; else hi = t; t = (lo + hi) / 2; }
    if (x >= Q1) return Q1;
    if (x <= 0) return 0;
    return bz(v[1], v[3], t);
}
/* las abreviadas: reparte cada elemento de la lista entre sus partes. Se guardan como textos (css_guarda) */
static void an_corta(struct actx *a, struct wstyle *st, const char *v, uint32_t vl, int an)
{
    char o[8][400]; uint32_t k[8] = { 0 }; int nl = an ? 8 : 4, item = 0; const char *txt = v, *e = v + vl;
    while (txt <= e && item < 24) {
        const char *q = txt; int d = 0; while (q < e && !(*q == ',' && !d)) { if (*q == '(') d++; else if (*q == ')') d--; q++; }
        static const char *const DEF_T[4] = { "all", "0s", "ease", "0s" }, *const DEF_A[8] = { "none", "0s", "ease", "0s", "1", "normal", "none", "running" };
        const char *p = txt; const char *tk[8]; uint32_t tn[8]; memset(tk, 0, sizeof tk); memset(tn, 0, sizeof tn); int nt = 0;
        while (p < q) {
            while (p < q && wu_isspace(*p)) p++;
            if (p >= q) break;
            const char *w = p; d = 0; while (p < q && !(wu_isspace(*p) && !d)) { if (*p == '(') d++; else if (*p == ')') d--; p++; } uint32_t n = (uint32_t)(p - w); int c = -1;
            if (an_ms(w, n, INT32_MIN) != INT32_MIN) { c = nt == 0 ? 1 : 3; nt++; }
            else if (is_kw(w, n, "ease") || is_kw(w, n, "linear") || is_kw(w, n, "ease-in") || is_kw(w, n, "ease-out") || is_kw(w, n, "ease-in-out") || is_kw(w, n, "step-start") || is_kw(w, n, "step-end") || (n > 6 && (wu_strnieq(w, "cubic-", 6) || wu_strnieq(w, "steps(", 6) || wu_strnieq(w, "linear", 6)))) c = 2;
            else if (!an && (is_kw(w, n, "allow-discrete") || is_kw(w, n, "normal"))) c = -2;
            else if (an && !tk[4] && (is_kw(w, n, "infinite") || wu_isdigit(*w) || *w == '.')) c = 4;
            else if (an && !tk[5] && (is_kw(w, n, "normal") || is_kw(w, n, "reverse") || is_kw(w, n, "alternate") || is_kw(w, n, "alternate-reverse"))) c = 5;
            else if (an && !tk[6] && (is_kw(w, n, "none") || is_kw(w, n, "forwards") || is_kw(w, n, "backwards") || is_kw(w, n, "both")) && !(is_kw(w, n, "none") && vl == 4)) c = 6;
            else if (an && !tk[7] && (is_kw(w, n, "running") || is_kw(w, n, "paused"))) c = 7;
            else c = 0;
            if (c >= 0) { tk[c] = w; tn[c] = n; }
        }
        for (int i = 0; i < nl; i++) { const char *w = tk[i] ? tk[i] : an ? DEF_A[i] : DEF_T[i]; uint32_t n = tk[i] ? tn[i] : wu_strlen(w); if (k[i] + n + 2 >= sizeof o[0]) continue; if (item) o[i][k[i]++] = ','; memcpy(o[i] + k[i], w, n); k[i] += n; }
        item++; txt = q + 1;
    }
    for (int i = 0; i < nl; i++) { const char *g = css_guarda(a->c, o[i], k[i]); if (an) st->an[i] = g; else st->tr[i] = g; }
    if (an && is_kw(o[0], k[0], "none")) st->an[0] = 0;
    if (!an && is_kw(v, vl, "none")) st->tr[0] = css_guarda(a->c, "none", 4);
}
/* transicion que le toca al grupo g segun las listas de st: 1 = hay (con ms + delay > 0) */
int wc_tr_de(const struct wstyle *st, int g, int32_t *ms, int32_t *delay, const char **cv, uint32_t *cn)
{
    if (!st->tr[1]) return 0;
    const char *l = st->tr[0] ? st->tr[0] : "all"; int n = lista_n(l), hall = -1; uint32_t k;
    for (int i = 0; i < n; i++) { const char *p = lista_i(l, i, &k); if (is_kw(p, k, "all")) hall = i; else if (!is_kw(p, k, "none")) { int id = prop_id(p, k); if (id && id != PR_CUSTOM && (ag_de(id) & AB(g))) hall = i; } }
    if (hall < 0) return 0;
    const char *p = lista_i(st->tr[1], hall, &k); *ms = an_ms(p, k, 0); if (*ms < 0) *ms = 0; p = lista_i(st->tr[3], hall, &k); *delay = an_ms(p, k, 0); *cv = lista_i(st->tr[2], hall, cn);
    return *ms + *delay > 0;
}
int wc_tr_hay(const struct wstyle *st) { int n = lista_n(st->tr[1]); uint32_t k; for (int i = 0; i < n; i++) { const char *p = lista_i(st->tr[1], i, &k); if (an_ms(p, k, 0) > 0) return 1; } return 0; }
int64_t wc_an_veces(const char *s, uint32_t n) { int64_t m; if (!s || !n) return Q1; if (is_kw(s, n, "infinite")) return -1; if (!q_num(s, s + n, &m) || m < 0) return Q1; return m > 30000000000ll ? -1 : q_de_mill(m); }
int wc_an_n(const struct wstyle *st) { return st->an[0] ? lista_n(st->an[0]) : 0; }
const char *wc_an_de(const struct wstyle *st, int parte, int i, uint32_t *n) { return lista_i(st->an[parte], i, n); }
int32_t wc_an_ms(const char *s, uint32_t n) { return an_ms(s, n, 0); }

/* ------------------------------------------------------------ @keyframes */
static void kf_pon(struct wkfs *K, int pct, struct wdecl *d, int nd)
{
    struct wkf *f = (struct wkf *)wa_alloc(K->ar, sizeof *f); if (!f) return; memset(f, 0, sizeof *f); f->pct = pct; f->d = d; f->nd = nd;
    for (int i = 0; i < nd; i++) { if (d[i].prop == PR_ANIMATION_TIMING) { f->cv = d[i].val; f->cn = d[i].vlen; } else if (d[i].prop != PR_CUSTOM) f->g |= ag_de(d[i].prop); }
    K->g |= f->g; struct wkf **k = &K->k; while (*k && (*k)->pct <= pct) k = &(*k)->sig; f->sig = *k; *k = f; K->n++;
}
static struct wkfs *kf_lee(struct wcss *c, struct wa_arena *ar, const char *nom, uint32_t nn, const char *s, const char *e)
{
    struct wkfs *K = (struct wkfs *)wa_alloc(ar, sizeof *K); if (!K) return 0; memset(K, 0, sizeof *K); K->ar = ar; K->nom = wa_strndup(ar, nom, nn);
    for (const char *p = s; p < e;) {
        const char *q = p; while (q < e && *q != '{') q++;
        if (q >= e) break;
        const char *b = q + 1, *be = skip_to_block_end(b, e); int max = 1; for (const char *t = b; t < be; t++) if (*t == ';') max++;
        struct wdecl *d = (struct wdecl *)wa_alloc(ar, (uint32_t)max * (uint32_t)sizeof *d); if (!d) break; int nd = parse_decls(c, b, be, d, max);
        for (const char *t = p; t < q;) { while (t < q && (wu_isspace(*t) || *t == ',')) t++; const char *w = t; while (t < q && *t != ',' && !wu_isspace(*t)) t++; uint32_t n = (uint32_t)(t - w); int64_t m; if (!n) break; if (is_kw(w, n, "from")) kf_pon(K, 0, d, nd); else if (is_kw(w, n, "to")) kf_pon(K, Q1, d, nd); else if (q_num(w, w + n, &m) && w[n - 1] == '%' && m >= 0 && m <= 100000000) kf_pon(K, (int)q_de_mill(m / 100), d, nd); }
        p = be < e ? be + 1 : e;
    }
    return K;
}
const struct wkfs *wc_keyframes(struct wcss *c, const char *nom, uint32_t n)
{
    if (n > 1 && (nom[0] == '"' || nom[0] == '\'')) { nom++; n -= 2; }
    for (const struct wkfs *k = c->kfs; k; k = k->sig) if (wu_strneq(k->nom, nom, n) && !k->nom[n]) return k;
    return 0;
}
/* los fotogramas que manda el JavaScript (element.animate): "0%{...}50%{...}". ar: donde se guardan (lo suelta quien llama) */
const struct wkfs *wc_kf_texto(struct wcss *c, struct wa_arena *ar, const char *t, uint32_t n) { char *s = wa_strndup(ar, t, n); return s ? kf_lee(c, ar, "", 0, s, s + n) : 0; }
/* o = lo que toca en el punto x (Q16) de la animacion, sobre el estilo base. par: el del padre */
void wc_kf_aplica(struct wcss *c, const struct wkfs *K, int64_t x, const struct wstyle *base, const struct wstyle *par, const char *cv, uint32_t cn, struct wstyle *o, int otra)
{
    uint64_t falta = K->g & (otra ? ~0ull : ~AB(AG_OTRA)); static struct wstyle A, B; static struct wsvgp SA, SB;
    struct actx a; a.par = par ? par : base; a.c = c; a.lc.root_px = c->root_px ? c->root_px : (int)WZ(16); a.lc.vw = c->vw; a.lc.vh = c->vh; a.lc.font_px = base->font_px;
    while (falta) {
        int g0 = 0; while (!(falta & AB(g0))) g0++;
        const struct wkf *p = 0, *q = 0; for (const struct wkf *f = K->k; f; f = f->sig) if (f->g & AB(g0)) { if (f->pct <= x) p = f; else if (!q) q = f; }
        int fuera = 0;                                          /* curvas que rebotan: mas alla del principio o del final */
        if (p && !q && x > Q1) { const struct wkf *r = 0; for (const struct wkf *f = K->k; f && f != p; f = f->sig) if ((f->g & AB(g0)) && f->pct < p->pct) r = f; q = p; p = r; fuera = 1; }
        else if (q && !p && x < 0) { p = q; q = 0; for (const struct wkf *f = p->sig; f; f = f->sig) if ((f->g & AB(g0)) && f->pct > p->pct) { q = f; break; } fuera = 1; }
        if (p && !q && p->pct >= Q1) q = p; else if (q && !p && q->pct <= 0) p = q;
        uint64_t g = falta & ((p ? p->g : ~0ull) & (q ? q->g : ~0ull)); if (!p || !q) { for (const struct wkf *f = K->k; f; f = f->sig) if ((!p && f != q && f->pct <= x) || (!q && f != p && f->pct > x)) g &= ~f->g; }
        for (const struct wkf *f = K->k; f; f = f->sig) if (f != p && f != q && (!p || f->pct > p->pct) && (!q || f->pct < q->pct)) g &= ~f->g;   /* otro fotograma en medio que si tiene ese grupo */
        g |= AB(g0); falta &= ~g;
        wc_est_copia(&A, &SA, base); wc_est_copia(&B, &SB, base);
        for (int r = 0; r < 2; r++) { const struct wkf *f = r ? q : p; if (!f) continue; struct wstyle *s = r ? &B : &A; for (int im = 0; im < 2; im++) for (int i = 0; i < f->nd; i++) if (f->d[i].prop != PR_ANIMATION_TIMING && (f->d[i].prop == PR_CUSTOM) == !im) apply_decl(c, s, &a, &f->d[i]); for (int i = 0; i < 4; i++) if (s->border_color[i] == 1) s->border_color[i] = s->color;
            fo_fija(&a, s); ef_fija(&a, s); }
        int x0 = p ? p->pct : 0, x1 = q ? q->pct : Q1; int64_t t = x1 > x0 ? (x - x0) * Q1 / (x1 - x0) : x >= x1 ? Q1 : 0;
        if (g & AB(AG_OTRA)) { /* lo que no se mezcla (display, background-image...): el estilo entero del fotograma mas cercano, y encima lo demas */
            struct wstyle s = *o, *w = t < 32768 ? &A : &B; *o = *w; o->pse[0] = s.pse[0]; o->pse[1] = s.pse[1]; o->pse[2] = s.pse[2]; o->svp = s.svp; if (o->svp && w->svp) *o->svp = *w->svp; else o->svp_hay = 0; wc_mezcla(c, o, &s, &s, 0, AG_TODO & ~g); }
        const char *cu = p && p->cv ? p->cv : cv; uint32_t cl = p && p->cv ? p->cn : cn;
        wc_mezcla(c, o, &A, &B, fuera ? t : wc_curva(cu, cl, t), g & ~AB(AG_OTRA));
    }
}
