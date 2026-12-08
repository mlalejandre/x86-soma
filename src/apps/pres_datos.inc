/* SOMA_639_PRES_PRO: tablas, graficos, el patron (logo, pie y numero) y alinear en la diapositiva. Se incluye en pres_core.c
 * (usa su rasterizador). Puro como el resto del nucleo: sin memoria dinamica ni estado global. */

const char *pr_nombre_grafico(int g) { return GRAF_N[g >= 0 && g < PR_G_N ? g : 0]; }
const char *pr_titulo_grafico(int g) { return GRAF_T[g >= 0 && g < PR_G_N ? g : 0]; }

/* ------------------------------------------------------------------ celdas */
/* donde empieza y cuanto mide cada celda: ini/len por [fila][col]; devuelve filas (cols en *nc, el maximo de las filas) */
struct rejilla { int nf, nc; uint16_t ini[PR_TAB_FIL][PR_TAB_COL], len[PR_TAB_FIL][PR_TAB_COL]; uint8_t ncf[PR_TAB_FIL]; };
static void rejilla_de(const char *t, struct rejilla *g)
{
    zero(g, sizeof *g);
    uint32_t i = 0, n = slen(t);
    if (!n) return;
    while (g->nf < PR_TAB_FIL) {
        int f = g->nf++, c = 0; uint32_t a = i;
        for (;;) {
            if (i >= n || t[i] == '\n' || t[i] == '\t') {
                if (c < PR_TAB_COL) { g->ini[f][c] = (uint16_t)a; g->len[f][c] = (uint16_t)(i - a); c++; }
                if (i >= n || t[i] == '\n') break;
                a = ++i; continue;
            }
            i++;
        }
        g->ncf[f] = (uint8_t)c; if (c > g->nc) g->nc = c;
        if (i >= n) break;
        i++;                                                            /* el '\n' (al final: una fila vacia, la ultima) */
    }
}
int pr_celdas(const char *t, int *filas, int *cols) { struct rejilla g; rejilla_de(t, &g); if (filas) *filas = g.nf; if (cols) *cols = g.nc; return g.nf; }
int pr_celda(const char *t, int f, int c, char *out, uint32_t cap)
{
    struct rejilla g; rejilla_de(t, &g); if (cap) out[0] = 0;
    if (f < 0 || c < 0 || f >= g.nf || c >= g.ncf[f]) return 0;
    uint32_t k = 0; for (; k < g.len[f][c] && k + 1 < cap; k++) out[k] = t[g.ini[f][c] + k];
    if (cap) { out[k] = 0; scpy(out, cap, out); }
    return 0;
}
/* rehace el texto a partir de una rejilla de trozos (cada celda: puntero y largo) */
struct trozos { int nf, nc; const char *p[PR_TAB_FIL][PR_TAB_COL]; uint16_t n[PR_TAB_FIL][PR_TAB_COL]; };
static int rehaz(const struct trozos *z, char *o, uint32_t cap)
{
    uint32_t k = 0;
    for (int f = 0; f < z->nf; f++) {
        for (int c = 0; c < z->nc; c++) {
            if (c) { if (k + 1 >= cap) return -1; o[k++] = '\t'; }
            for (uint32_t i = 0; i < z->n[f][c]; i++) { char ch = z->p[f][c][i]; if (ch == '\t' || ch == '\n') ch = ' '; if (k + 1 >= cap) return -1; o[k++] = ch; }
        }
        if (f + 1 < z->nf) { if (k + 1 >= cap) return -1; o[k++] = '\n'; }
    }
    o[k] = 0; return 0;
}
static void trozos_de(const char *t, const struct rejilla *g, struct trozos *z)
{
    zero(z, sizeof *z); z->nf = g->nf; z->nc = g->nc;
    for (int f = 0; f < g->nf; f++) for (int c = 0; c < g->nc; c++) { z->p[f][c] = c < g->ncf[f] ? t + g->ini[f][c] : ""; z->n[f][c] = c < g->ncf[f] ? g->len[f][c] : 0; }
}
int pr_pon_celda(char *t, uint32_t cap, int f, int c, const char *v)
{
    if (f < 0 || c < 0 || f >= PR_TAB_FIL || c >= PR_TAB_COL || cap > 1024) return -1;
    char tmp[1024]; uint32_t n = slen(t); if (n >= sizeof tmp) return -1;
    for (uint32_t i = 0; i <= n; i++) tmp[i] = t[i];
    struct rejilla g; rejilla_de(tmp, &g); struct trozos z; trozos_de(tmp, &g, &z);
    if (f >= z.nf) { for (int q = z.nf; q <= f; q++) for (int k = 0; k < PR_TAB_COL; k++) { z.p[q][k] = ""; z.n[q][k] = 0; } z.nf = f + 1; }
    if (c >= z.nc) z.nc = c + 1;
    if (!z.nc) z.nc = 1;
    z.p[f][c] = v; z.n[f][c] = (uint16_t)slen(v);
    char o[1024]; if (rehaz(&z, o, cap < sizeof o ? cap : sizeof o) != 0) return -1;
    scpy(t, cap, o); return 0;
}
int pr_tabla_cambia(char *t, uint32_t cap, int op, int donde)
{
    if (cap > 1024) return -1;
    char tmp[1024]; uint32_t n = slen(t); if (n >= sizeof tmp) return -1;
    for (uint32_t i = 0; i <= n; i++) tmp[i] = t[i];
    struct rejilla g; rejilla_de(tmp, &g); struct trozos z; trozos_de(tmp, &g, &z);
    if (!z.nf) { z.nf = 1; z.nc = 1; z.p[0][0] = ""; z.n[0][0] = 0; }
    if (donde < -1) donde = -1;
    if (op == PR_TC_FILA_MAS) {
        if (z.nf >= PR_TAB_FIL) return -1;
        int a = donde + 1 > z.nf ? z.nf : donde + 1;
        for (int f = z.nf; f > a; f--) for (int c = 0; c < z.nc; c++) { z.p[f][c] = z.p[f - 1][c]; z.n[f][c] = z.n[f - 1][c]; }
        for (int c = 0; c < z.nc; c++) { z.p[a][c] = ""; z.n[a][c] = 0; }
        z.nf++;
    } else if (op == PR_TC_FILA_MENOS) {
        if (z.nf <= 1 || donde < 0 || donde >= z.nf) return -1;
        for (int f = donde; f + 1 < z.nf; f++) for (int c = 0; c < z.nc; c++) { z.p[f][c] = z.p[f + 1][c]; z.n[f][c] = z.n[f + 1][c]; }
        z.nf--;
    } else if (op == PR_TC_COL_MAS) {
        if (z.nc >= PR_TAB_COL) return -1;
        int a = donde + 1 > z.nc ? z.nc : donde + 1;
        for (int f = 0; f < z.nf; f++) { for (int c = z.nc; c > a; c--) { z.p[f][c] = z.p[f][c - 1]; z.n[f][c] = z.n[f][c - 1]; } z.p[f][a] = ""; z.n[f][a] = 0; }
        z.nc++;
    } else if (op == PR_TC_COL_MENOS) {
        if (z.nc <= 1 || donde < 0 || donde >= z.nc) return -1;
        for (int f = 0; f < z.nf; f++) for (int c = donde; c + 1 < z.nc; c++) { z.p[f][c] = z.p[f][c + 1]; z.n[f][c] = z.n[f][c + 1]; }
        z.nc--;
    } else return -1;
    char o[1024]; if (rehaz(&z, o, cap < sizeof o ? cap : sizeof o) != 0) return -1;
    scpy(t, cap, o); return 0;
}

/* ------------------------------------------------------------------ numeros (en centesimas) */
int pr_num(const char *s, int64_t *v)
{
    while (*s == ' ') s++;
    int neg = 0; if (*s == '-' || *s == '+') { neg = *s == '-'; s++; }
    const char *a = s; int dig = 0, coma = 0, punto = 0, puntos = 0; const char *ult_punto = 0;
    for (const char *q = a; *q; q++) {
        if (*q >= '0' && *q <= '9') dig++;
        else if (*q == ',') coma++;
        else if (*q == '.') { puntos++; punto = 1; ult_punto = q; }
        else if (*q == '%' || *q == ' ' || (unsigned char)*q >= 0x80 || *q == '$') { }
        else return 0;
    }
    if (!dig || coma > 1) return 0;
    char dec = 0;                                                       /* el separador decimal */
    if (coma) dec = ',';
    else if (punto) { int tras = 0; for (const char *q = ult_punto + 1; *q >= '0' && *q <= '9'; q++) tras++; dec = (puntos == 1 && tras != 3) ? '.' : 0; }
    int64_t ent = 0, fr = 0; int nfr = 0, en_dec = 0;
    for (const char *q = a; *q; q++) {
        if (*q >= '0' && *q <= '9') {
            if (!en_dec) { if (ent > 100000000000000ll) return 0; ent = ent * 10 + (*q - '0'); }
            else if (nfr < 2) { fr = fr * 10 + (*q - '0'); nfr++; }
        } else if (*q == dec) en_dec = 1;
    }
    if (nfr == 1) fr *= 10;
    *v = (ent * 100 + fr) * (neg ? -1 : 1);
    return 1;
}
void pr_num_txt(int64_t v, char *o, uint32_t cap)
{
    char b[40]; int k = 0; int neg = v < 0; if (neg) v = -v;
    int64_t ent = v / 100, fr = v % 100;
    if (fr) { if (fr % 10) { b[k++] = (char)('0' + fr % 10); } b[k++] = (char)('0' + fr / 10); b[k++] = ','; }
    int d = 0, grupos = ent >= 10000;
    do { if (grupos && d && d % 3 == 0) b[k++] = '.'; b[k++] = (char)('0' + ent % 10); ent /= 10; d++; } while (ent && k < 36);
    if (neg) b[k++] = '-';
    uint32_t i = 0; while (k && i + 1 < cap) o[i++] = b[--k];
    if (cap) o[i] = 0;
}

/* ------------------------------------------------------------------ alinear */
int pr_elem_alinea(struct pr_pres *p, int d, int e, int como)
{
    if (d < 0 || d >= (int)p->n || e < 0 || e >= p->d[d].nelem) return -1;
    struct pr_elem *x = &p->d[d].e[e]; int W = pr_ancho(p), m = W >= 1900 ? 120 : 96;
    int w = x->w, h = x->h < 0 ? -x->h : x->h;
    switch (como) {
    case PR_AL_IZQ: x->x = (int16_t)m; break;
    case PR_AL_CENTRO: x->x = (int16_t)((W - w) / 2); break;
    case PR_AL_DER: x->x = (int16_t)(W - m - w); break;
    case PR_AL_ARRIBA: x->y = (int16_t)70; break;
    case PR_AL_MEDIO: x->y = (int16_t)((PR_ALTO - h) / 2); break;
    case PR_AL_ABAJO: x->y = (int16_t)(PR_ALTO - 70 - h); break;
    default: return -1;
    }
    return 0;
}

/* ------------------------------------------------------------------ dibujo comun */
static int lum(uint32_t c) { return (int)((((c >> 16) & 255) * 299 + ((c >> 8) & 255) * 587 + (c & 255) * 114) / 1000); }
static uint32_t sobre(uint32_t c) { return lum(c) > 150 ? 0x111827 : 0xFFFFFF; }       /* texto legible sobre c */
static void caja(uint32_t *buf, int W, int H, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t argb) { pr_rellena_forma(buf, W, H, PR_F_RECT, x, y, w, h, argb); }
/* un texto en una caja (px del bufer), alineado; si no cabe, mas pequeno (hasta el 70 %) y luego cortado con "..." */
static void rotulo(const struct pr_lienzo *L, uint32_t *buf, int W, int H, int x, int y, int w, int h, const char *s, uint32_t n, int px, int fl, uint32_t col, int alin, int alfa)
{
    if (!n || w <= 4 || h <= 2) return;
    int tw = L->ancho(L->u, s, n, px, fl), min = px * 7 / 10;
    while (tw > w && px > min) { px = px * 92 / 100; tw = L->ancho(L->u, s, n, px, fl); }
    char cor[200]; const char *t = s; uint32_t tn = n;
    if (tw > w) {                                                       /* cortado con puntos suspensivos */
        uint32_t k = n < sizeof cor - 4 ? n : sizeof cor - 4;
        while (k > 0) {
            while (k > 0 && ((unsigned char)s[k] & 0xC0) == 0x80) k--;
            for (uint32_t i = 0; i < k; i++) cor[i] = s[i];
            cor[k] = (char)0xE2; cor[k + 1] = (char)0x80; cor[k + 2] = (char)0xA6;
            tw = L->ancho(L->u, cor, k + 3, px, fl);
            if (tw <= w) break;
            k--;
        }
        if (!k) return;
        t = cor; tn = k + 3;
    }
    int asc = L->asc ? L->asc(L->u, px) : px * 8 / 10;
    int tx = alin == PR_A_CENTRO ? x + (w - tw) / 2 : alin == PR_A_DER ? x + w - tw : x;
    int base = y + (h - px * 12 / 10) / 2 + (px * 12 / 10 - px) / 2 + asc;
    L->texto(L->u, buf, W, H, tx, base, t, tn, px, col, fl, alfa);
}

/* ------------------------------------------------------------------ tabla */
static void tabla(const struct pr_pres *p, const struct pr_elem *e, uint32_t *buf, int W, int H, const struct pr_lienzo *L, int64_t s16, int32_t ex, int32_t ey, int32_t ew, int32_t eh, int alfa)
{
    struct rejilla g; rejilla_de(e->texto, &g);
    if (!g.nf || !g.nc || ew < 32 || eh < 32) return;
    const struct pr_tema *tm = pr_tema(p->tema);
    uint32_t txt = pr_color(p, e->color), cab = e->relleno != PR_NADA ? pr_color(p, e->relleno) : tm->c[PR_CT_ACENTO];
    uint32_t lin = e->borde != PR_NADA ? pr_color(p, e->borde) : PR_NADA;
    int st = e->forma, fam_ = e->familia != PR_FAM_TEMA ? e->familia : tm->fam_texto;
    int32_t fh = eh / g.nf, cw = ew / g.nc, gl = (int32_t)mx(16, (int)(2 * s16));
    int px = (int)((int64_t)e->tam * s16 / 16); int lim = fh / 16 * 55 / 100; if (px > lim) px = lim; if (px < 2) px = 2;
    for (int f = 0; f < g.nf; f++) {
        int32_t fy = ey + f * fh;
        int es_cab = f == 0 && (st & PR_TB_CABECERA);
        if (es_cab) caja(buf, W, H, ex, fy, ew, fh, argb_de(cab, alfa));
        else if ((st & PR_TB_BANDAS) && ((f - ((st & PR_TB_CABECERA) ? 1 : 0)) & 1)) caja(buf, W, H, ex, fy, ew, fh, argb_de(txt, alfa * 16 / 255));
        for (int c = 0; c < g.nc; c++) {
            if (c >= g.ncf[f] || !g.len[f][c]) continue;
            const char *s = e->texto + g.ini[f][c]; uint32_t n = g.len[f][c];
            char tmp[64]; uint32_t q = 0; for (; q < n && q < sizeof tmp - 1; q++) tmp[q] = s[q];
            tmp[q] = 0;
            int64_t v; int numero = !es_cab && pr_num(tmp, &v);
            int fl = ((es_cab || (c == 0 && (st & PR_TB_COL1))) ? PR_NEGRITA : 0) | fam_ << 8;
            int pad = px * 6 / 10;
            rotulo(L, buf, W, H, (ex + c * cw) / 16 + pad, fy / 16, cw / 16 - 2 * pad, fh / 16, s, n, px, fl, es_cab ? sobre(cab) : txt,
                   es_cab ? PR_A_CENTRO : numero ? PR_A_DER : PR_A_IZQ, alfa);
        }
    }
    /* las lineas: entre filas siempre (suaves); el borde, si lo tiene, tambien entre columnas y alrededor */
    uint32_t sl = lin != PR_NADA ? argb_de(lin, alfa) : argb_de(txt, alfa * 40 / 255);
    for (int f = 1; f < g.nf; f++) caja(buf, W, H, ex, ey + f * fh - gl / 2, ew, gl, (f == 1 && (st & PR_TB_CABECERA)) ? argb_de(cab, alfa) : sl);
    if (lin != PR_NADA) {
        for (int c = 1; c < g.nc; c++) caja(buf, W, H, ex + c * cw - gl / 2, ey, gl, fh * g.nf, sl);
        caja(buf, W, H, ex, ey, ew, gl, sl); caja(buf, W, H, ex, ey + fh * g.nf - gl, ew, gl, sl);
        caja(buf, W, H, ex, ey, gl, fh * g.nf, sl); caja(buf, W, H, ex + ew - gl, ey, gl, fh * g.nf, sl);
    } else caja(buf, W, H, ex, ey + fh * g.nf - gl, ew, gl, argb_de(cab, alfa));      /* la raya de abajo, del color de la cabecera */
}

/* ------------------------------------------------------------------ graficos */
static const int16_t SENO[91] = { 0, 286, 572, 857, 1143, 1428, 1713, 1997, 2280, 2563, 2845, 3126, 3406, 3686, 3964, 4240, 4516, 4790, 5063, 5334, 5604, 5872, 6138,
    6402, 6664, 6924, 7182, 7438, 7692, 7943, 8192, 8438, 8682, 8923, 9162, 9397, 9630, 9860, 10087, 10311, 10531, 10749, 10963, 11174, 11381, 11585, 11786, 11982,
    12176, 12365, 12551, 12733, 12911, 13085, 13255, 13421, 13583, 13741, 13894, 14044, 14189, 14330, 14466, 14598, 14726, 14849, 14968, 15082, 15191, 15296, 15396,
    15491, 15582, 15668, 15749, 15826, 15897, 15964, 16026, 16083, 16135, 16182, 16225, 16262, 16294, 16322, 16344, 16362, 16374, 16382, 16384 };
static int32_t seno10(int32_t a)                                        /* a en decimas de grado; resultado * 16384 */
{
    a %= 3600; if (a < 0) a += 3600;
    int s = 1; if (a >= 1800) { a -= 1800; s = -1; }
    if (a > 900) a = 1800 - a;
    int g = a / 10, r = a % 10; int32_t v = SENO[g] + (g < 90 ? (SENO[g + 1] - SENO[g]) * r / 10 : 0);
    return s * v;
}
static int32_t coseno10(int32_t a) { return seno10(a + 900); }
static uint32_t color_serie(const struct pr_pres *p, int k)
{
    const struct pr_tema *t = pr_tema(p->tema);
    static const uint32_t MAS[4] = { 0x8B5CF6, 0x14B8A6, 0xEF4444, 0x84CC16 };
    uint32_t c = k == 0 ? t->c[PR_CT_ACENTO] : k == 1 ? t->c[PR_CT_ACENTO2] : k == 2 ? t->c[PR_CT_ACENTO3] : MAS[(k - 3) & 3];
    if (k < 3 && (lum(c) > 235 || (k && c == t->c[PR_CT_ACENTO]))) c = MAS[k];     /* que se vea y no repita */
    return c;
}
/* un sector de corona (a0..a1 decimas de grado, desde las 12 en el sentido del reloj; ri = 0: de tarta); como mucho 180 grados */
static void sector(uint32_t *buf, int W, int H, int32_t cx, int32_t cy, int32_t ro, int32_t ri, int32_t a0, int32_t a1, uint32_t argb)
{
    struct poli q; q.n = 0;
    int pasos = (a1 - a0) / 60 + 1; if (pasos > 30) pasos = 30;
    for (int k = 0; k <= pasos; k++) { int32_t a = a0 + (a1 - a0) * k / pasos; q.x[q.n] = cx + (int32_t)((int64_t)ro * seno10(a) / 16384); q.y[q.n] = cy - (int32_t)((int64_t)ro * coseno10(a) / 16384); q.n++; }
    if (ri <= 0) { q.x[q.n] = cx; q.y[q.n] = cy; q.n++; }
    else for (int k = pasos; k >= 0; k--) { int32_t a = a0 + (a1 - a0) * k / pasos; q.x[q.n] = cx + (int32_t)((int64_t)ri * seno10(a) / 16384); q.y[q.n] = cy - (int32_t)((int64_t)ri * coseno10(a) / 16384); q.n++; }
    poligono(buf, W, H, &q, argb);
}
static int64_t paso_bonito(int64_t r)                                   /* 1, 2, 5 por potencias de 10 (en centesimas) */
{
    if (r <= 0) return 100;
    int64_t b = 1; while (b * 10 <= r) b *= 10;
    return r <= b ? b : r <= 2 * b ? 2 * b : r <= 5 * b ? 5 * b : 10 * b;
}
static void grafico(const struct pr_pres *p, const struct pr_diapo *dp, const struct pr_elem *e, uint32_t *buf, int W, int H, const struct pr_lienzo *L, int64_t s16, int32_t ex, int32_t ey, int32_t ew, int32_t eh, int alfa)
{
    struct rejilla g; rejilla_de(e->texto, &g);
    int ns = g.nc - 1, nk = g.nf - 1;
    if (ns < 1 || nk < 1 || ew < 64 || eh < 64) return;
    const struct pr_tema *tm = pr_tema(p->tema);
    uint32_t txt = pr_color(p, e->color), suave = tm->c[PR_CT_SUAVE];
    int tipo = e->forma < PR_G_N ? e->forma : 0, fam_ = (e->familia != PR_FAM_TEMA ? e->familia : tm->fam_texto) << 8;
    int px = (int)((int64_t)e->tam * s16 / 16); if (px < 2) px = 2;     /* en las miniaturas, la letra tambien pequena */
    int x = ex / 16, y = ey / 16, w = ew / 16, h = eh / 16;
    static const int64_t NADA = INT64_MIN;
    int64_t val[PR_TAB_FIL][PR_TAB_COL]; int64_t vmin = 0, vmax = 0;
    for (int k = 0; k < nk; k++) for (int s = 0; s < ns; s++) {
        char tmp[64]; uint32_t n = s + 1 < g.ncf[k + 1] ? g.len[k + 1][s + 1] : 0, q = 0;
        for (; q < n && q < sizeof tmp - 1; q++) tmp[q] = e->texto[g.ini[k + 1][s + 1] + q];
        tmp[q] = 0;
        int64_t v; if (n && pr_num(tmp, &v)) { val[k][s] = v; if (v < vmin) vmin = v; if (v > vmax) vmax = v; } else val[k][s] = NADA;
    }
    int tarta = tipo == PR_G_TARTA || tipo == PR_G_ANILLO, con_valores = (e->flags & PR_NUMERADA) != 0 && px >= 6;   /* en miniatura, sin numeros encima */
    /* la leyenda, abajo: las series (o las categorias en la tarta) */
    int nl = tarta ? nk : ns, ley_h = (nl > 1 || tarta) ? px * 18 / 10 : 0;
    if (ley_h) {
        int tot = 0, cua = px * 7 / 10, sep = px;
        for (int i = 0; i < nl; i++) {
            int f = tarta ? i + 1 : 0, c = tarta ? 0 : i + 1; tot += cua + px / 3 + L->ancho(L->u, e->texto + g.ini[f][c], c < g.ncf[f] ? g.len[f][c] : 0, px, fam_) + (i + 1 < nl ? sep : 0); }
        int lx = x + (w - tot) / 2; if (lx < x) lx = x;
        for (int i = 0; i < nl; i++) {
            int f = tarta ? i + 1 : 0, c = tarta ? 0 : i + 1; uint32_t n = c < g.ncf[f] ? g.len[f][c] : 0;
            int tw = L->ancho(L->u, e->texto + g.ini[f][c], n, px, fam_);
            pr_rellena_forma(buf, W, H, PR_F_REDONDO, lx * 16, (y + h - ley_h + (ley_h - cua) / 2) * 16, cua * 16, cua * 16, argb_de(color_serie(p, i), alfa));
            rotulo(L, buf, W, H, lx + cua + px / 3, y + h - ley_h, tw + 2, ley_h, e->texto + g.ini[f][c], n, px, fam_, txt, PR_A_IZQ, alfa);
            lx += cua + px / 3 + tw + sep;
        }
        h -= ley_h;
    }
    if (tarta) {
        int64_t tot = 0; for (int k = 0; k < nk; k++) if (val[k][0] != NADA && val[k][0] > 0) tot += val[k][0];
        if (tot <= 0) return;
        int32_t r = mn(w, h) * 16 / 2 - 8 * 16, cx = (x + w / 2) * 16, cy = (y + h / 2) * 16, ri = tipo == PR_G_ANILLO ? r * 55 / 100 : 0;
        int64_t acum = 0;
        for (int k = 0; k < nk; k++) {
            if (val[k][0] == NADA || val[k][0] <= 0) continue;
            int32_t a0 = (int32_t)(acum * 3600 / tot); acum += val[k][0]; int32_t a1 = (int32_t)(acum * 3600 / tot);
            uint32_t c = argb_de(color_serie(p, k), alfa);
            for (int32_t a = a0; a < a1; a += 1800) sector(buf, W, H, cx, cy, r, ri, a, mn(a1, a + 1800), c);
            /* el borde entre sectores, del color del fondo (se ven separados) */
            uint32_t fc = dp->fondo != PR_NADA ? pr_color(p, dp->fondo) : tm->c[PR_CT_FONDO];
            pr_raya(buf, W, H, cx + (int32_t)((int64_t)ri * seno10(a0) / 16384), cy - (int32_t)((int64_t)ri * coseno10(a0) / 16384),
                    cx + (int32_t)((int64_t)r * seno10(a0) / 16384), cy - (int32_t)((int64_t)r * coseno10(a0) / 16384), (int32_t)mx(24, (int)(3 * s16)), argb_de(fc, alfa));
            int pct = (int)((val[k][0] * 1000 / tot + 5) / 10);
            if (a1 - a0 >= 150 && px >= 6) {                                         /* el porcentaje (o el valor) dentro del sector */
                int32_t am = (a0 + a1) / 2, rr = ri ? (r + ri) / 2 : r * 62 / 100;
                char t[32]; if (con_valores) pr_num_txt(val[k][0], t, sizeof t); else { uint32_t q = 0; int v = pct; char d[8]; int nd = 0; do { d[nd++] = (char)('0' + v % 10); v /= 10; } while (v); while (nd) t[q++] = d[--nd]; t[q++] = ' '; t[q++] = '%'; t[q] = 0; }
                int lx = (cx + (int32_t)((int64_t)rr * seno10(am) / 16384)) / 16, ly = (cy - (int32_t)((int64_t)rr * coseno10(am) / 16384)) / 16;
                rotulo(L, buf, W, H, lx - px * 3, ly - px, px * 6, px * 2, t, slen(t), px, PR_NEGRITA | fam_, sobre(color_serie(p, k)), PR_A_CENTRO, alfa);
            }
        }
        return;
    }
    /* ejes: la escala con pasos bonitos que incluye el cero */
    int64_t paso = paso_bonito((vmax - vmin) / 4 > 0 ? (vmax - vmin) / 4 : 100);
    int64_t lo = vmin < 0 ? -((-vmin + paso - 1) / paso) * paso : 0, hi = vmax > 0 ? ((vmax + paso - 1) / paso) * paso : 0;
    if (hi == lo) hi = lo + paso;
    int barras = tipo == PR_G_BARRAS;
    /* lo que ocupan las etiquetas */
    int ew_val = 0; for (int64_t v = lo; v <= hi; v += paso) { char t[32]; pr_num_txt(v, t, sizeof t); int tw = L->ancho(L->u, t, slen(t), px * 85 / 100, fam_); if (tw > ew_val) ew_val = tw; }
    int ew_cat = 0; for (int k = 0; k < nk; k++) { int tw = L->ancho(L->u, e->texto + g.ini[k + 1][0], g.len[k + 1][0], px, fam_); if (tw > ew_cat) ew_cat = tw; }
    int izq = barras ? mn(ew_cat + px, w / 3) : ew_val + px * 7 / 10, abajo = px * 18 / 10, arriba = con_valores ? px * 14 / 10 : px / 2, dcha = barras ? px * 2 : px / 2;
    int ax = x + izq, ay = y + arriba, aw = w - izq - dcha, ah = h - arriba - abajo;
    if (aw < 20 || ah < 20) return;
    /* las lineas de la escala y sus numeros */
    for (int64_t v = lo; v <= hi; v += paso) {
        char t[32]; pr_num_txt(v, t, sizeof t);
        if (!barras) {
            int ly = ay + ah - (int)((v - lo) * ah / (hi - lo));
            caja(buf, W, H, ax * 16, ly * 16 - 8, aw * 16, 16, argb_de(suave, alfa * (v == 0 ? 150 : 55) / 255));
            rotulo(L, buf, W, H, x, ly - px, izq - px * 4 / 10, px * 2, t, slen(t), px * 85 / 100, fam_, suave, PR_A_DER, alfa);
        } else {
            int lx = ax + (int)((v - lo) * aw / (hi - lo));
            caja(buf, W, H, lx * 16 - 8, ay * 16, 16, ah * 16, argb_de(suave, alfa * (v == 0 ? 150 : 55) / 255));
            rotulo(L, buf, W, H, lx - px * 3, ay + ah, px * 6, abajo, t, slen(t), px * 85 / 100, fam_, suave, PR_A_CENTRO, alfa);
        }
    }
    int64_t cero = 0 < lo ? lo : 0 > hi ? hi : 0;
    for (int k = 0; k < nk; k++) {
        const char *cn = e->texto + g.ini[k + 1][0]; uint32_t cl = g.len[k + 1][0];
        if (!barras) {
            int gx = ax + aw * k / nk, gw = aw / nk;
            rotulo(L, buf, W, H, gx + 2, ay + ah + px / 4, gw - 4, abajo - px / 4, cn, cl, px, fam_, txt, PR_A_CENTRO, alfa);
            if (tipo == PR_G_COLUMNAS) {
                int ocu = gw * 72 / 100, bw = ocu / ns, bx0 = gx + (gw - ocu) / 2;
                for (int s = 0; s < ns; s++) {
                    if (val[k][s] == NADA) continue;
                    int y0 = ay + ah - (int)((cero - lo) * ah / (hi - lo)), y1 = ay + ah - (int)((val[k][s] - lo) * ah / (hi - lo));
                    int top = y0 < y1 ? y0 : y1, alto = y0 < y1 ? y1 - y0 : y0 - y1;
                    int sep = ns > 1 && bw > 6 ? 1 : 0, bx = bx0 + s * bw + sep, bww = bw - 2 * sep; if (bww < 1) bww = 1;
                    pr_rellena_forma(buf, W, H, PR_F_RECT, bx * 16, top * 16, bww * 16, mx(alto, 1) * 16, argb_de(color_serie(p, s), alfa));
                    if (con_valores) { char t[32]; pr_num_txt(val[k][s], t, sizeof t); int vy = val[k][s] >= 0 ? top - px * 13 / 10 : top + alto + px / 10;
                        rotulo(L, buf, W, H, bx - px, vy, bww + 2 * px, px * 12 / 10, t, slen(t), px * 85 / 100, PR_NEGRITA | fam_, txt, PR_A_CENTRO, alfa); }
                }
            }
        } else {
            int gy = ay + ah * k / nk, gh = ah / nk;
            rotulo(L, buf, W, H, x, gy, izq - px / 2, gh, cn, cl, px, fam_, txt, PR_A_DER, alfa);
            int ocu = gh * 72 / 100, bh = ocu / ns, by0 = gy + (gh - ocu) / 2;
            for (int s = 0; s < ns; s++) {
                if (val[k][s] == NADA) continue;
                int x0 = ax + (int)((cero - lo) * aw / (hi - lo)), x1 = ax + (int)((val[k][s] - lo) * aw / (hi - lo));
                int iz = x0 < x1 ? x0 : x1, an = x0 < x1 ? x1 - x0 : x0 - x1, by = by0 + s * bh + (ns > 1 && bh > 6 ? 1 : 0), bhh = bh - (ns > 1 && bh > 6 ? 2 : 0); if (bhh < 1) bhh = 1;
                pr_rellena_forma(buf, W, H, PR_F_RECT, iz * 16, by * 16, mx(an, 1) * 16, bhh * 16, argb_de(color_serie(p, s), alfa));
                if (con_valores) { char t[32]; pr_num_txt(val[k][s], t, sizeof t); int tw = L->ancho(L->u, t, slen(t), px * 85 / 100, PR_NEGRITA | fam_);
                    rotulo(L, buf, W, H, val[k][s] >= 0 ? iz + an + px / 3 : iz - tw - px / 3, by, tw + 4, bhh, t, slen(t), px * 85 / 100, PR_NEGRITA | fam_, txt, PR_A_IZQ, alfa); }
            }
        }
    }
    if (tipo == PR_G_LINEAS) {
        int32_t gr = (int32_t)mx(40, (int)(5 * s16)), pr = (int32_t)mx(80, (int)(13 * s16));
        for (int s = 0; s < ns; s++) {
            uint32_t c = argb_de(color_serie(p, s), alfa); int32_t px0 = 0, py0 = 0; int hay = 0;
            for (int k = 0; k < nk; k++) {
                if (val[k][s] == NADA) { hay = 0; continue; }
                int32_t qx = (int32_t)(ax * 16 + (int64_t)aw * 16 * (2 * k + 1) / (2 * nk)), qy = (int32_t)(ay * 16 + ah * 16 - (val[k][s] - lo) * ah * 16 / (hi - lo));
                if (hay) pr_raya(buf, W, H, px0, py0, qx, qy, gr, c);
                px0 = qx; py0 = qy; hay = 1;
            }
            for (int k = 0; k < nk; k++) {
                if (val[k][s] == NADA) continue;
                int32_t qx = (int32_t)(ax * 16 + (int64_t)aw * 16 * (2 * k + 1) / (2 * nk)), qy = (int32_t)(ay * 16 + ah * 16 - (val[k][s] - lo) * ah * 16 / (hi - lo));
                pr_rellena_forma(buf, W, H, PR_F_ELIPSE, qx - pr / 2, qy - pr / 2, pr, pr, c);
                if (con_valores) { char t[32]; pr_num_txt(val[k][s], t, sizeof t); rotulo(L, buf, W, H, qx / 16 - px * 3, qy / 16 - px * 21 / 10, px * 6, px * 12 / 10, t, slen(t), px * 85 / 100, PR_NEGRITA | fam_, txt, PR_A_CENTRO, alfa); }
            }
        }
    }
}

/* ------------------------------------------------------------------ el patron: logo, pie y numero */
static void patron(const struct pr_pres *p, int d, uint32_t *buf, int W, int H, const struct pr_lienzo *L, int64_t s16)
{
    const struct pr_diapo *dp = &p->d[d];
    if (dp->diseno == PR_D_PORTADA || (!p->pie_num && !p->pie[0] && !p->logo[0])) return;
    const struct pr_tema *tm = pr_tema(p->tema);
    int CW = pr_ancho(p), m = CW >= 1900 ? 120 : 96, px = (int)(22 * s16 / 16), alto = (int)(40 * s16 / 16), y = (int)((PR_ALTO - 62) * s16 / 16), x = (int)(m * s16 / 16);
    if (px < 5) px = 5;
    uint32_t c = tm->c[PR_CT_SUAVE]; int fl = tm->fam_texto << 8;
    if (p->logo[0] && L->imagen) {
        uint32_t iw = 0, ih = 0; const uint32_t *px_ = L->imagen(L->u, p->logo, &iw, &ih);
        if (px_ && iw && ih) { int lw = (int)((int64_t)alto * iw / ih); if (lw > alto * 4) lw = alto * 4; imagen(buf, W, H, x, y, lw, alto, px_, iw, ih, 1, 255); x += lw + px; }
    }
    if (p->pie[0]) rotulo(L, buf, W, H, x, y, (int)((CW - m) * s16 / 16) - x - px * 4, alto, p->pie, slen(p->pie), px, fl, c, PR_A_IZQ, 255);
    if (p->pie_num) {
        char t[8]; uint32_t q = 0; int v = d + 1; char dg[6]; int nd = 0; do { dg[nd++] = (char)('0' + v % 10); v /= 10; } while (v); while (nd) t[q++] = dg[--nd]; t[q] = 0;
        int r = (int)((CW - m) * s16 / 16);
        rotulo(L, buf, W, H, r - px * 4, y, px * 4, alto, t, q, px, fl | PR_NEGRITA, c, PR_A_DER, 255);
    }
}
