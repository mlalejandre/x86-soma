/* SOMA_451_PARTITURAS: el grabado de la partitura y la ventana (lo incluye partitura_gui.c).
 * Maqueta: cada compas mide lo que piden sus figuras (mas espacio a las largas, raiz cuadrada de la duracion, como los grabadores),
 * los compases se reparten en sistemas (los que quepan o los que diga "compases por sistema") y se estiran hasta el margen.
 * Dibujo: pentagramas, claves, armaduras, compases, cabezas con lineas adicionales, alteraciones, puntillos, plicas, corchetes y
 * barras agrupadas por pulsos, ligaduras, tresillos, silencios, articulaciones, dinamicas, cifrado, letra y tablatura. */

#define MENU_H 30
#define PAL_H  42
#define PIE_H  26
#define BAR_H  44
#define SCR_W  10

/* ------------------------------------------------------------------------------------------------ zonas pulsables */
enum { H_MENU = 1, H_PAL, H_ITEM, H_OK, H_NO, H_SUG, H_TF, H_SCROLL };
struct zona { int32_t x, y, w, h; int tipo, v; };
static struct zona g_z[200]; static int g_nz;
static void zona(int32_t x, int32_t y, int32_t w, int32_t h, int tipo, int v) { if (g_nz < 200) { struct zona *z = &g_z[g_nz++]; z->x = x; z->y = y; z->w = w; z->h = h; z->tipo = tipo; z->v = v; } }
static int dentro(int32_t mx, int32_t my, int32_t x, int32_t y, int32_t w, int32_t h) { return mx >= x && my >= y && mx < x + w && my < y + h; }

/* ------------------------------------------------------------------------------------------------ maqueta */
struct sis { uint16_t m0, m1; int32_t y, x0, hdr; };
static struct sis g_sis[PT_MAXC]; static int g_ns;
static int32_t g_mx[PT_MAXC], g_mw[PT_MAXC], g_mpad[PT_MAXC], g_nat[PT_MAXC]; static uint16_t g_msis[PT_MAXC];
static int32_t g_off[PT_MAXP], g_tabo[PT_MAXP], g_alto_sis, g_alto, g_cab, g_sang;
static uint8_t g_hay_letra[PT_MAXP], g_hay_cifra[PT_MAXP], g_hay_din[PT_MAXP];
static int32_t *g_sx; static uint16_t *g_st; static int32_t g_m0s[PT_MAXC + 1]; static int g_ncap, g_nsl;
static uint32_t g_lay_mod; static int32_t g_lay_w = -1; static int g_lay_sp = -1, g_lay_solo = -2;
static int g_nvs; static uint8_t g_vs[PT_MAXP];
static int32_t g_ox, g_oy, g_vy, g_vh;                                    /* origen de la partitura en pantalla y la vista */

static int32_t HW(int sp) { return (sp * 64 + 50) / 100; }               /* media cabeza */
static int32_t Yp(int32_t yt, int pos, int sp) { int32_t v = pos * sp; return yt + 4 * sp - (v >= 0 ? (v + 1) / 2 : -((-v + 1) / 2)); }
static int32_t ancho_slot(uint32_t dt, int sp) { int32_t r = isq((int64_t)dt * 1000000 / PT_TPQ); return sp * (1000 + 1500 * r / 1000) / 1000; }
static int32_t ancho_arm(int n, int sp) { return n ? n * sp * 11 / 10 + sp / 2 : 0; }
static int32_t ancho_cifra(int sp) { return sp * 3; }
static int32_t ancho_clave(int sp) { return sp * 7 / 2; }
static int32_t cabecera(int m, int sp)
{
    const struct pt_compas *c = &g_P.c[m];
    return sp / 2 + ancho_clave(sp) + ancho_arm(c->arm < 0 ? -c->arm : c->arm, sp) + ((m == 0 || (c->marca & 1)) ? ancho_cifra(sp) : 0);
}
static int32_t cab_dentro(int m, int sp)                                  /* cambio de armadura o compas a mitad de sistema */
{
    if (m == 0) return 0;
    const struct pt_compas *c = &g_P.c[m], *a = &g_P.c[m - 1]; int32_t w = 0;
    if (c->arm != a->arm) { int n = c->arm ? (c->arm < 0 ? -c->arm : c->arm) : (a->arm < 0 ? -a->arm : a->arm); w += ancho_arm(n, sp); }
    if (c->marca & 1) w += ancho_cifra(sp);
    return w;
}
static int32_t mide(int m, int sp, uint16_t *tk, int32_t *xs, int *nsl)
{
    const struct pt_compas *c = &g_P.c[m]; uint32_t T = pt_compas_ticks(c);
    int n = 0;
    for (int v = 0; v < g_nvs; v++) {
        int s = g_vs[v]; uint32_t t = 0;
        for (int i = 0; i < c->ne[s]; i++) {
            int k = 0; while (k < n && tk[k] < t) k++;
            if (!(k < n && tk[k] == t) && n < 255) { for (int j = n; j > k; j--) tk[j] = tk[j - 1]; tk[k] = (uint16_t)t; n++; }
            t += c->f[s][i].dur;
        }
    }
    if (!n) { tk[0] = 0; n = 1; }
    static uint8_t acc[256], pun[256];
    for (int k = 0; k < n; k++) acc[k] = pun[k] = 0;
    for (int v = 0; v < g_nvs; v++) {
        int s = g_vs[v]; uint32_t t = 0; int k = 0;
        for (int i = 0; i < c->ne[s]; i++) {
            const struct pt_fig *f = &c->f[s][i];
            while (k < n - 1 && tk[k] < t) k++;
            if (tk[k] == t) {
                if (f->puntos) pun[k] = (uint8_t)f->puntos;
                for (int q = 0; q < f->nn; q++) { int a = pt_alt_visible(&g_P, m, s, i, q); if (a != 99) acc[k] = (uint8_t)(a == 2 || a == -2 ? 2 : acc[k] ? 2 : 1); }
            }
            t += f->dur;
        }
    }
    int32_t x = sp + (c->rep_ini ? sp * 3 / 2 : 0), hw = HW(sp);
    for (int k = 0; k < n; k++) {
        uint32_t dt = (k + 1 < n ? tk[k + 1] : T) - tk[k];
        if (acc[k]) x += sp * (acc[k] == 2 ? 20 : 12) / 10;
        xs[k] = x + hw;
        x += 2 * hw + ancho_slot(dt, sp) - sp + (pun[k] ? sp * 6 / 10 * pun[k] : 0);
    }
    *nsl = n;
    return x + sp / 2 + (c->rep_fin >= 2 ? sp : 0);
}
static void maqueta(int32_t W)
{
    int sp = g_sp;
    if (g_lay_mod == g_mod && g_lay_w == W && g_lay_sp == sp && g_lay_solo == g_solo) return;
    g_lay_mod = g_mod; g_lay_w = W; g_lay_sp = sp; g_lay_solo = g_solo;
    g_nvs = 0; for (int s = 0; s < g_P.np; s++) if (g_solo < 0 || g_solo == s) g_vs[g_nvs++] = (uint8_t)s;
    for (int s = 0; s < PT_MAXP; s++) g_hay_letra[s] = g_hay_cifra[s] = g_hay_din[s] = 0;
    for (uint32_t m = 0; m < g_P.nc; m++) for (int s = 0; s < g_P.np; s++) for (int i = 0; i < g_P.c[m].ne[s]; i++) {
        const struct pt_fig *f = &g_P.c[m].f[s][i];
        if (f->letra[0]) g_hay_letra[s] = 1;
        if (f->cifra[0]) g_hay_cifra[s] = 1;
        if (f->din) g_hay_din[s] = 1;
    }
    int32_t y = 0;
    for (int v = 0; v < g_nvs; v++) {
        int s = g_vs[v];
        g_off[s] = y + (v == 0 ? 6 * sp : 5 * sp) + (g_hay_cifra[s] ? 2 * sp : 0);
        y = g_off[s] + 4 * sp + 4 * sp;
        if (g_hay_letra[s]) y += 3 * sp;
        if (g_P.p[s].tab) { g_tabo[s] = y; y = g_tabo[s] + 5 * (sp * 3 / 2) + 3 * sp; }
    }
    g_alto_sis = y + sp;
    g_cab = (g_P.titulo[0] || g_P.autor[0]) ? 7 * sp + (g_P.autor[0] ? 2 * sp : 0) : sp;
    g_sang = 0;
    for (int v = 0; v < g_nvs; v++) { int s = g_vs[v]; const char *nm = g_P.p[s].nombre[0] ? g_P.p[s].nombre : pt_instrumento(g_P.p[s].perc ? 128 : g_P.p[s].programa); int w = tpw(nm, sp * 13 / 10, 0) + sp * 2; if (w > g_sang) g_sang = w; }
    if (g_sang > W / 4) g_sang = W / 4;
    /* los huecos de cada compas */
    g_nsl = 0;
    for (uint32_t m = 0; m < g_P.nc; m++) {
        if (g_nsl + 256 > g_ncap) {
            int nc = g_ncap ? g_ncap * 2 : 8192;
            int32_t *nx = (int32_t *)kmalloc((uint32_t)nc * sizeof(int32_t)); uint16_t *nt = (uint16_t *)kmalloc((uint32_t)nc * sizeof(uint16_t));
            if (!nx || !nt) { if (nx) kfree(nx); if (nt) kfree(nt); g_P.nc = m; break; }
            for (int i = 0; i < g_nsl; i++) { nx[i] = g_sx[i]; nt[i] = g_st[i]; }
            if (g_sx) kfree(g_sx);
            if (g_st) kfree(g_st);
            g_sx = nx; g_st = nt; g_ncap = nc;
        }
        int n = 0; g_m0s[m] = g_nsl;
        g_nat[m] = mide((int)m, sp, &g_st[g_nsl], &g_sx[g_nsl], &n);
        g_nsl += n;
    }
    g_m0s[g_P.nc] = g_nsl;
    /* los sistemas */
    g_ns = 0; uint32_t m = 0; int32_t yt = g_cab;
    while (m < g_P.nc && g_ns < PT_MAXC) {
        struct sis *S = &g_sis[g_ns];
        int32_t x0 = g_ns == 0 ? g_sang : 0, avail = W - x0, hdr = cabecera((int)m, sp), tot = hdr, nat = 0;
        uint32_t k = m;
        while (k < g_P.nc) {
            int32_t ex = k == m ? 0 : cab_dentro((int)k, sp);
            if (k > m && (g_P.cps ? k - m >= g_P.cps : tot + g_nat[k] + ex > avail)) break;
            g_mpad[k] = ex; tot += g_nat[k] + ex; nat += g_nat[k]; k++;
        }
        int32_t libre = avail - tot;
        if (k >= g_P.nc && !g_P.cps && tot < avail * 6 / 10) libre = 0;
        if (libre < -nat / 2) libre = -nat / 2;
        int32_t x = x0 + hdr, usado = 0;
        for (uint32_t j = m; j < k; j++) {
            int32_t ex = j + 1 == k ? libre - usado : (int32_t)((int64_t)libre * g_nat[j] / (nat ? nat : 1));
            usado += ex;
            int32_t w = g_nat[j] + ex; if (w < 4 * sp) w = 4 * sp;
            for (int q = g_m0s[j]; q < g_m0s[j + 1]; q++) g_sx[q] = g_mpad[j] + (int32_t)((int64_t)g_sx[q] * w / (g_nat[j] ? g_nat[j] : 1));
            g_mx[j] = x; g_mw[j] = g_mpad[j] + w; g_msis[j] = (uint16_t)g_ns; x += g_mw[j];
        }
        S->m0 = (uint16_t)m; S->m1 = (uint16_t)k; S->y = yt; S->x0 = x0; S->hdr = hdr;
        yt += g_alto_sis; g_ns++; m = k;
    }
    g_alto = yt + 2 * sp;
}
/* x (relativa) de un tick del compas m */
static int32_t x_tick(int m, uint32_t t)
{
    int a = g_m0s[m], b = g_m0s[m + 1];
    if (a >= b) return g_mx[m] + g_mpad[m] + g_sp;
    int k = a; while (k + 1 < b && g_st[k + 1] <= t) k++;
    if (g_st[k] == t || k + 1 >= b) {
        if (g_st[k] == t) return g_mx[m] + g_sx[k];
        uint32_t T = pt_compas_ticks(&g_P.c[m]); int32_t xe = g_mw[m] - g_sp;
        return g_mx[m] + g_sx[k] + (int32_t)((int64_t)(xe - g_sx[k]) * (t - g_st[k]) / (T > g_st[k] ? T - g_st[k] : 1));
    }
    return g_mx[m] + g_sx[k] + (int32_t)((int64_t)(g_sx[k + 1] - g_sx[k]) * (t - g_st[k]) / (g_st[k + 1] - g_st[k]));
}

/* ------------------------------------------------------------------------------------------------ signos sueltos */
static void rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t col) { if (w > 0 && h > 0) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)w, (uint32_t)h, col); }
static int grosor_linea(int sp) { return sp >= 16 ? 2 : 1; }
static void pinta_clave(int cl, int32_t x, int32_t yt, int sp, uint32_t col)
{
    switch (cl) {
    case PT_FA: pg_glifo(PG_FA, x + sp / 4, yt + sp, sp, col); break;
    case PT_DO3: pg_glifo(PG_DO, x + sp / 4, yt + 2 * sp, sp, col); break;
    case PT_PERC: rect(x + sp, yt + sp, sp * 4 / 10, 2 * sp, col); rect(x + sp * 2, yt + sp, sp * 4 / 10, 2 * sp, col); break;
    default:
        pg_glifo(PG_SOL, x + sp / 4, yt + 3 * sp, sp, col);
        if (cl == PT_SOL8) tp(x + sp, yt + 4 * sp + sp * 3, "8", sp * 12 / 10, col, WF_BOLD);
        break;
    }
}
static int32_t pinta_armadura(int arm, int cl, int becuadros, int32_t x, int32_t yt, int sp, uint32_t col)
{
    if (cl == PT_PERC) return 0;
    static const int8_t SOS[7] = { 8, 5, 9, 6, 3, 7, 4 }, BEM[7] = { 4, 7, 3, 6, 2, 5, 1 };
    int off = cl == PT_FA ? -2 : cl == PT_DO3 ? -1 : 0, n = arm < 0 ? -arm : arm;
    if (!n && becuadros) {                                                /* vuelve a do mayor: becuadros de lo que habia */
        n = becuadros < 0 ? -becuadros : becuadros;
        for (int k = 0; k < n && k < 7; k++) pg_glifo(PG_BECUADRO, x + k * sp * 11 / 10, Yp(yt, (becuadros > 0 ? SOS[k] : BEM[k]) + off, sp), sp, col);
        return ancho_arm(n, sp);
    }
    for (int k = 0; k < n && k < 7; k++) pg_glifo(arm > 0 ? PG_SOST : PG_BEMOL, x + k * sp * 11 / 10, Yp(yt, (arm > 0 ? SOS[k] : BEM[k]) + off, sp), sp, col);
    return ancho_arm(n, sp);
}
static void pinta_cifra_compas(int num, int den, int32_t x, int32_t yt, int sp, uint32_t col)
{
    char a[8] = "", b[8] = ""; s_num(a, num, 8); s_num(b, den, 8);
    int px = sp * 29 / 10, wa = tpw(a, px, WF_BOLD), wb = tpw(b, px, WF_BOLD), w = wa > wb ? wa : wb;
    tp(x + (w - wa) / 2, yt + 2 * sp, a, px, col, WF_BOLD);
    tp(x + (w - wb) / 2, yt + 4 * sp, b, px, col, WF_BOLD);
}
static void ligadura(int32_t xa, int32_t xb, int32_t y, int arriba, int sp, uint32_t col)
{
    if (xb - xa < sp / 2) xb = xa + sp / 2;
    int32_t b = (xb - xa) > 8 * sp ? sp * 9 / 10 : sp * 6 / 10; if (arriba) b = -b;
    int32_t P3[9] = { xa * 16, y * 16, sp / 2 + 2, (xa + xb) * 8, (y + b) * 16, sp * 16 / 10 + 4, xb * 16, y * 16, sp / 2 + 2 };
    pg_trazo(P3, 3, col);
}
static void viga(int32_t xa, int32_t ya16, int32_t xb, int32_t yb16, int32_t grueso16, uint32_t col)   /* barra de corcheas (y en 1/16) */
{
    int32_t P[8] = { xa * 16, ya16, xb * 16, yb16, xb * 16, yb16 + grueso16, xa * 16, ya16 + grueso16 };
    pg_poligono(P, 4, col);
}

/* ------------------------------------------------------------------------------------------------ un compas de un pentagrama */
static int g_pm = -1; static uint32_t g_pt;                               /* lo que suena ahora */
static int es_platillo(int midi) { int v = pt_bat_sonido(midi); return v == 42 || v == 44 || v == 46 || v == 49 || v == 51 || v == 52 || v == 53 || v == 55 || v == 57 || v == 59; }
static void pinta_penta_compas(int m, int s, int32_t X0, int32_t Y0)
{
    const struct pt_compas *c = &g_P.c[m]; int ne = c->ne[s], cl = g_P.p[s].clave, perc = g_P.p[s].perc, sp = g_sp;
    if (ne > 256) ne = 256;
    int32_t yt = Y0 + g_off[s], hw = HW(sp), sw16 = sp * 16 / 9 > 16 ? sp * 16 / 9 : 16;
    static int32_t fx[256], tip[256], stx[256]; static int16_t pmin[256], pmax[256], grp[256]; static int8_t dir[256]; static uint32_t ini[256];
    uint32_t T = pt_compas_ticks(c), t = 0; int a = g_m0s[m], b = g_m0s[m + 1], k = a;
    for (int i = 0; i < ne; i++) {
        while (k + 1 < b && g_st[k] < t) k++;
        fx[i] = X0 + g_mx[m] + (k < b ? g_sx[k] : 0); ini[i] = t; t += c->f[s][i].dur;
        const struct pt_fig *f = &c->f[s][i];
        pmin[i] = 4; pmax[i] = 4; grp[i] = -1;
        if (f->nn) { pmin[i] = 999; pmax[i] = -999; for (int q = 0; q < f->nn; q++) { int p = pt_pos(cl, &f->n[q]); if (p < pmin[i]) pmin[i] = (int16_t)p; if (p > pmax[i]) pmax[i] = (int16_t)p; } }
    }
    /* grupos de barras: corcheas y menores dentro del mismo pulso */
    uint32_t bl = c->den == 8 && c->num % 3 == 0 ? 720u : 480u; int ng = 0;
    for (int i = 0; i < ne;) {
        const struct pt_fig *f = &c->f[s][i];
        int ok = f->nn && f->fig >= PT_FIG_CORCHEA && !f->compas_entero && (ini[i] + f->dur - 1) / bl == ini[i] / bl;
        if (!ok) { i++; continue; }
        int j = i;
        while (j + 1 < ne) { const struct pt_fig *g = &c->f[s][j + 1]; if (!(g->nn && g->fig >= PT_FIG_CORCHEA && ini[j + 1] / bl == ini[i] / bl && (ini[j + 1] + g->dur - 1) / bl == ini[i] / bl)) break; j++; }
        if (j > i) { for (int q = i; q <= j; q++) grp[q] = (int16_t)ng; ng++; }
        i = j + 1;
    }
    /* plicas */
    for (int i = 0; i < ne; i++) {
        const struct pt_fig *f = &c->f[s][i]; if (!f->nn) continue;
        int d;
        if (perc) d = 1;
        else if (grp[i] >= 0) { int sum = 0, cnt = 0; for (int q = 0; q < ne; q++) if (grp[q] == grp[i]) { sum += pmin[q] + pmax[q]; cnt++; } d = sum < 8 * cnt ? 1 : -1; }
        else d = pmin[i] + pmax[i] < 8 ? 1 : -1;
        dir[i] = (int8_t)d;
        int nb = f->fig >= PT_FIG_CORCHEA ? f->fig - PT_FIG_CORCHEA + 1 : 0, largo = sp * 7 / 2 + (nb > 2 ? (nb - 2) * sp * 3 / 4 : 0);
        if (d > 0) { stx[i] = fx[i] + hw - 1; tip[i] = Yp(yt, pmax[i], sp) - largo; if (tip[i] > Yp(yt, 4, sp)) tip[i] = Yp(yt, 4, sp); }
        else { stx[i] = fx[i] - hw + 1; tip[i] = Yp(yt, pmin[i], sp) + largo; if (tip[i] < Yp(yt, 4, sp)) tip[i] = Yp(yt, 4, sp); }
    }
    /* barras: una recta por grupo, inclinada como mucho un espacio, y plicas hasta ella */
    int32_t bt16 = sp * 8, paso16 = sp * 12;
    for (int g = 0; g < ng; g++) {
        int g0 = -1, g1 = -1; for (int q = 0; q < ne; q++) if (grp[q] == g) { if (g0 < 0) g0 = q; g1 = q; }
        if (g0 < 0) continue;
        int d = dir[g0]; int32_t x0 = stx[g0], x1 = stx[g1];
        int32_t dy = (d > 0 ? Yp(yt, pmax[g1], sp) - Yp(yt, pmax[g0], sp) : Yp(yt, pmin[g1], sp) - Yp(yt, pmin[g0], sp));
        if (dy > sp) dy = sp;
        if (dy < -sp) dy = -sp;
        if (g1 - g0 >= 2) { int mono = 1; for (int q = g0 + 1; q < g1; q++) { int32_t yq = d > 0 ? Yp(yt, pmax[q], sp) : Yp(yt, pmin[q], sp); int32_t yf = d > 0 ? Yp(yt, pmax[g0], sp) : Yp(yt, pmin[g0], sp); if ((dy > 0 && yq > yf + dy) || (dy < 0 && yq < yf + dy)) mono = 0; } if (!mono) dy = 0; }
        int32_t base = tip[g0], aj = 0;
        for (int q = g0; q <= g1; q++) { int32_t L = base + (x1 > x0 ? dy * (stx[q] - x0) / (x1 - x0) : 0); int32_t z = d > 0 ? L - tip[q] : tip[q] - L; if (z > aj) aj = z; }
        base += d > 0 ? -aj : aj;
        for (int q = g0; q <= g1; q++) tip[q] = base + (x1 > x0 ? dy * (stx[q] - x0) / (x1 - x0) : 0);
    }
    /* figuras */
    for (int i = 0; i < ne; i++) {
        const struct pt_fig *f = &c->f[s][i];
        uint32_t col = (m == g_sm && s == g_ss && i == g_si) ? C_SEL : (g_modo && m == g_pm && g_pt >= ini[i] && g_pt < ini[i] + f->dur) ? C_SUENA : C_TINTA;
        int32_t x = fx[i];
        if (!f->nn) {                                                     /* silencios */
            if (f->compas_entero || (f->fig == PT_FIG_REDONDA && f->dur >= T)) {
                int32_t cx = X0 + g_mx[m] + g_mpad[m] + (g_mw[m] - g_mpad[m]) / 2; rect(cx - sp * 6 / 10, Yp(yt, 6, sp), sp * 12 / 10, sp / 2 + 1, col);
            } else if (f->fig == PT_FIG_REDONDA) rect(x - sp * 6 / 10, Yp(yt, 6, sp), sp * 12 / 10, sp / 2 + 1, col);
            else if (f->fig == PT_FIG_BLANCA) rect(x - sp * 6 / 10, Yp(yt, 4, sp) - sp / 2, sp * 12 / 10, sp / 2 + 1, col);
            else { int g = PG_SIL_NEGRA + (f->fig - PT_FIG_NEGRA); int w = pg_ancho(g, sp); pg_glifo(g, x - w / 2, Yp(yt, 4, sp), sp, col); }
            for (int p = 0; p < f->puntos; p++) pg_glifo(PG_PUNTO, x + hw + sp / 2 + p * sp * 6 / 10, Yp(yt, 5, sp), sp, col);
            continue;
        }
        /* cabezas, lineas adicionales, alteraciones y puntillos */
        int d = dir[i]; int desp[PT_MAXN]; int pos[PT_MAXN];
        for (int q = 0; q < f->nn; q++) { pos[q] = pt_pos(cl, &f->n[q]); desp[q] = 0; }
        if (d > 0) { for (int q = 1; q < f->nn; q++) if (pos[q] - pos[q - 1] == 1 && !desp[q - 1]) desp[q] = 1; }
        else { for (int q = f->nn - 2; q >= 0; q--) if (pos[q + 1] - pos[q] == 1 && !desp[q + 1]) desp[q] = -1; }
        int head = f->fig == PT_FIG_REDONDA ? PG_REDONDA : f->fig == PT_FIG_BLANCA ? PG_BLANCA : PG_NEGRA;
        int32_t hwr = f->fig == PT_FIG_REDONDA ? sp * 82 / 100 : hw, lw = grosor_linea(sp);
        for (int q = 0; q < f->nn; q++) {
            int32_t xq = x + desp[q] * (2 * hw - 2);
            if (pos[q] <= -2) for (int p = -2; p >= pos[q]; p -= 2) rect(xq - hwr - sp * 4 / 10, Yp(yt, p, sp), 2 * hwr + sp * 8 / 10, lw, col);
            if (pos[q] >= 10) for (int p = 10; p <= pos[q]; p += 2) rect(xq - hwr - sp * 4 / 10, Yp(yt, p, sp), 2 * hwr + sp * 8 / 10, lw, col);
            pg_glifo(perc && es_platillo(pt_midi(&f->n[q])) ? PG_CRUZ : head, xq, Yp(yt, pos[q], sp), sp, col);
            for (int p = 0; p < f->puntos; p++) pg_glifo(PG_PUNTO, x + hwr + (d > 0 && desp[q] ? 2 * hw : 0) + sp / 2 + p * sp * 6 / 10, Yp(yt, (pos[q] & 1) ? pos[q] : pos[q] + 1, sp), sp, col);
        }
        int colu = 0, ult = 999;
        for (int q = f->nn - 1; q >= 0; q--) {
            int av = pt_alt_visible(&g_P, m, s, i, q); if (av == 99) continue;
            int g = av == 1 ? PG_SOST : av == -1 ? PG_BEMOL : av == 2 ? PG_DOBLE_SOST : av == -2 ? PG_DOBLE_BEMOL : PG_BECUADRO;
            colu = ult - pos[q] < 6 ? colu + 1 : 0; ult = pos[q];
            int32_t aw = pg_ancho(g, sp), xi = x - hwr - (d < 0 ? 0 : 0) - sp / 4 - aw - colu * (aw + sp / 5);
            for (int z = 0; z < f->nn; z++) if (desp[z] < 0) { xi -= 2 * hw - 2; break; }
            pg_glifo(g, xi, Yp(yt, pos[q], sp), sp, col);
        }
        /* plica, corchetes */
        if (f->fig >= PT_FIG_BLANCA) {
            int32_t y0 = d > 0 ? Yp(yt, pmin[i], sp) - sp / 5 : Yp(yt, pmax[i], sp) + sp / 5;
            linea16(stx[i] * 16, y0 * 16, stx[i] * 16, tip[i] * 16, sw16, col);
            int nb = f->fig >= PT_FIG_CORCHEA ? f->fig - PT_FIG_CORCHEA + 1 : 0;
            if (nb && grp[i] < 0) for (int z = 0; z < nb; z++) pg_glifo(d > 0 ? PG_CORCHETE_ARRIBA : PG_CORCHETE_ABAJO, stx[i] - 1, tip[i] + (d > 0 ? z : -z) * sp * 3 / 4, sp, col);
        }
        /* articulaciones */
        int32_t yart = d > 0 ? Yp(yt, pmin[i], sp) + sp : Yp(yt, pmax[i], sp) - sp;
        if (f->art & PT_ART_STACCATO) { pg_glifo(PG_PUNTO, x, yart, sp, col); yart += d > 0 ? sp * 3 / 4 : -sp * 3 / 4; }
        if (f->art & PT_ART_TENUTO) { rect(x - hw, yart, 2 * hw, sp / 6 + 1, col); yart += d > 0 ? sp * 3 / 4 : -sp * 3 / 4; }
        if (f->art & PT_ART_ACENTO) { pg_glifo(PG_ACENTO, x, yart + (d > 0 ? sp / 3 : -sp / 3), sp, col); }
        if (f->art & PT_ART_CALDERON) { int32_t yc = Yp(yt, pmax[i] > 8 ? pmax[i] : 8, sp) - sp * 3 / 2; if (d > 0 && tip[i] - sp / 2 < yc) yc = tip[i] - sp / 2; pg_glifo(PG_CALDERON, x, yc, sp, col); }
    }
    /* barras de los grupos */
    for (int g = 0; g < ng; g++) {
        int g0 = -1, g1 = -1; for (int q = 0; q < ne; q++) if (grp[q] == g) { if (g0 < 0) g0 = q; g1 = q; }
        if (g0 < 0) continue;
        int d = dir[g0]; uint32_t col = (m == g_sm && s == g_ss && g_si >= g0 && g_si <= g1) ? C_SEL : C_TINTA;
        for (int L = 0; L < 5; L++) {
            int32_t o16 = L * paso16 * (d > 0 ? 1 : -1), off16 = d > 0 ? 0 : -bt16;
            for (int q = g0; q <= g1; q++) {
                int nbq = c->f[s][q].fig - PT_FIG_CORCHEA + 1; if (nbq <= L) continue;
                int sig = q < g1 && c->f[s][q + 1].fig - PT_FIG_CORCHEA + 1 > L;
                int ant = q > g0 && c->f[s][q - 1].fig - PT_FIG_CORCHEA + 1 > L;
                if (sig) viga(stx[q], tip[q] * 16 + o16 + off16, stx[q + 1] + 1, tip[q + 1] * 16 + o16 + off16, bt16, col);
                else if (!ant) {                                          /* trozo suelto */
                    int32_t xb = q == g0 ? stx[q] + sp : stx[q] - sp, yb16 = tip[q] * 16 + (int32_t)((int64_t)(tip[g1] - tip[g0]) * 16 * (xb - stx[q]) / (stx[g1] > stx[g0] ? stx[g1] - stx[g0] : 1));
                    if (xb > stx[q]) viga(stx[q], tip[q] * 16 + o16 + off16, xb, yb16 + o16 + off16, bt16, col); else viga(xb, yb16 + o16 + off16, stx[q] + 1, tip[q] * 16 + o16 + off16, bt16, col);
                }
            }
        }
    }
    /* tresillos */
    for (int i = 0; i < ne;) {
        const struct pt_fig *f = &c->f[s][i]; if (!f->tres) { i++; continue; }
        uint32_t meta = pt_dur(f->fig, 0, 0) * 2, acu = 0; int j = i;
        while (j < ne && c->f[s][j].tres && acu < meta) { acu += c->f[s][j].dur; j++; }
        int32_t xa = fx[i], xb = fx[j - 1], ytop = yt - sp; int arriba = 1;
        for (int q = i; q < j; q++) { if (c->f[s][q].nn && dir[q] < 0) arriba = 0; }
        int32_t yy = arriba ? yt - sp : yt + 5 * sp;
        for (int q = i; q < j; q++) { if (!c->f[s][q].nn) continue; int32_t e = arriba ? (c->f[s][q].fig >= PT_FIG_BLANCA ? tip[q] : Yp(yt, pmax[q], sp)) - sp : (c->f[s][q].fig >= PT_FIG_BLANCA ? tip[q] : Yp(yt, pmin[q], sp)) + sp * 2; if (arriba ? e < yy : e > yy) yy = e; }
        (void)ytop;
        int px = sp * 13 / 10; int w3 = tpw("3", px, WF_BOLD | WF_ITALIC);
        tp((xa + xb) / 2 - w3 / 2, yy, "3", px, C_TINTA, WF_BOLD | WF_ITALIC);
        i = j;
    }
    /* ligaduras */
    for (int i = 0; i < ne; i++) {
        const struct pt_fig *f = &c->f[s][i];
        for (int q = 0; q < f->nn; q++) {
            if (!f->n[q].liga) continue;
            int32_t x2;
            if (i + 1 < ne) x2 = fx[i + 1] - hw;
            else if ((uint32_t)m + 1 < g_P.nc && g_msis[m + 1] == g_msis[m]) x2 = X0 + g_mx[m + 1] + g_sx[g_m0s[m + 1]] - hw;
            else x2 = X0 + g_mx[m] + g_mw[m] + sp / 2;
            int p = pt_pos(cl, &f->n[q]), arriba = f->nn > 1 ? (q == f->nn - 1 ? 1 : q == 0 ? 0 : p >= 4) : dir[i] < 0;
            int32_t y = Yp(yt, p, sp) + (arriba ? -sp * 6 / 10 : sp * 6 / 10);
            ligadura(fx[i] + hw / 2 + 1, x2 - 1, y, arriba, sp, C_TINTA);
        }
    }
    if (m > 0 && g_msis[m - 1] != g_msis[m] && g_P.c[m - 1].ne[s] && ne) {   /* ligadura que viene del sistema anterior */
        const struct pt_fig *u = &g_P.c[m - 1].f[s][g_P.c[m - 1].ne[s] - 1];
        for (int q = 0; q < u->nn; q++) if (u->n[q].liga) { int p = pt_pos(cl, &u->n[q]), arriba = u->nn > 1 ? q == u->nn - 1 : p >= 4; ligadura(X0 + g_mx[m] - sp, fx[0] - hw, Yp(yt, p, sp) + (arriba ? -sp * 6 / 10 : sp * 6 / 10), arriba, sp, C_TINTA); }
    }
    /* dinamica, cifrado, letra, tablatura */
    for (int i = 0; i < ne; i++) {
        const struct pt_fig *f = &c->f[s][i]; uint32_t col = (m == g_sm && s == g_ss && i == g_si) ? C_SEL : C_TINTA;
        if (f->din && f->din < PT_DIN_N) tp(fx[i] - hw, yt + 4 * sp + sp * 3, DIN_N[f->din], sp * 17 / 10, col, WF_BOLD | WF_ITALIC);
        if (f->cifra[0]) tp(fx[i] - hw, yt - sp * 2 + (g_hay_cifra[s] ? 0 : 0) - sp / 2, f->cifra, sp * 15 / 10, col, WF_BOLD);
        if (f->letra[0]) { int px = sp * 14 / 10, w = tpw(f->letra, px, 0); tp(fx[i] - w / 2, yt + 4 * sp + 4 * sp + sp * 2, f->letra, px, col, 0); }
        if (g_P.p[s].tab && f->nn) {
            int32_t tsp = sp * 3 / 2, ty = Y0 + g_tabo[s];
            for (int q = 0; q < f->nn; q++) {
                int cu, tr; if (pt_tab(&f->n[q], &cu, &tr) < 0) continue;
                char d2[4] = ""; s_num(d2, tr, 4); int px = sp * 13 / 10, w = tpw(d2, px, WF_BOLD);
                int32_t yy = ty + (cu - 1) * tsp;
                rect(fx[i] - w / 2 - 2, yy - px / 2, w + 4, px, C_PAPEL);
                tp(fx[i] - w / 2, yy + px * 36 / 100, d2, px, col, WF_BOLD);
            }
        }
    }
}

/* ------------------------------------------------------------------------------------------------ un sistema */
static void pinta_sistema(int k, int32_t X0, int32_t Y0)
{
    const struct sis *S = &g_sis[k]; int sp = g_sp, lw = grosor_linea(sp);
    int32_t xs = X0 + S->x0, xe = X0 + g_mx[S->m1 - 1] + g_mw[S->m1 - 1];
    int s0 = g_vs[0], s1 = g_vs[g_nvs - 1];
    int32_t ytop = Y0 + g_off[s0], ybot = Y0 + g_off[s1] + 4 * sp;
    int conecta = 1; for (int v = 0; v < g_nvs; v++) if (g_hay_letra[g_vs[v]]) conecta = 0;
    /* resaltado del compas que suena */
    if (g_modo && g_pm >= S->m0 && g_pm < S->m1) fb_fill_rect_alpha(X0 + g_mx[g_pm], ytop - sp, g_mw[g_pm], ybot - ytop + 2 * sp, 0x30F59E0Bu);
    for (int v = 0; v < g_nvs; v++) {
        int s = g_vs[v]; int32_t yt = Y0 + g_off[s];
        for (int l = 0; l < 5; l++) rect(xs, yt + l * sp, xe - xs, lw, C_TINTA);
        const struct pt_compas *c = &g_P.c[S->m0];
        int32_t x = xs + sp / 2;
        pinta_clave(g_P.p[s].clave, x, yt, sp, C_TINTA); x += ancho_clave(sp);
        x += pinta_armadura(c->arm, g_P.p[s].clave, 0, x, yt, sp, C_TINTA);
        if (S->m0 == 0 || (c->marca & 1)) pinta_cifra_compas(c->num, c->den, x, yt, sp, C_TINTA);
        if (g_P.p[s].tab) {
            int32_t tsp = sp * 3 / 2, ty = Y0 + g_tabo[s];
            for (int l = 0; l < 6; l++) rect(xs, ty + l * tsp, xe - xs, lw, C_TINTA);
            int px = sp * 13 / 10; static const char *const TAB[3] = { "T", "A", "B" };
            for (int q = 0; q < 3; q++) tp(xs + sp, ty + tsp + q * (px + 1) + px / 2, TAB[q], px, C_TINTA, WF_BOLD);
            rect(xs, ty, lw, 5 * tsp + 1, C_TINTA);
        }
        if (k == 0 && g_sang > 0) {
            const char *nm = g_P.p[s].nombre[0] ? g_P.p[s].nombre : pt_instrumento(g_P.p[s].perc ? 128 : g_P.p[s].programa);
            int px = sp * 13 / 10, w = tpw(nm, px, 0);
            tp(xs - sp - w, yt + 2 * sp + px * 36 / 100, nm, px, s == g_s ? C_SEL : C_TINTA, 0);
        }
        if (!conecta) rect(xs, yt, lw, 4 * sp + 1, C_TINTA);
    }
    if (conecta) rect(xs, ytop, lw, ybot - ytop + 1, C_TINTA);
    if (g_nvs > 1 && conecta) { rect(xs - sp * 9 / 10, ytop - sp / 2, sp / 2, ybot - ytop + sp, C_TINTA); }
    if (k > 0) { char n[8] = ""; s_num(n, S->m0 + 1, 8); tp(xs, ytop - sp * 3 / 2, n, sp * 11 / 10, C_TINTA, WF_ITALIC); }
    /* compases */
    for (int m = S->m0; m < S->m1; m++) {
        const struct pt_compas *c = &g_P.c[m];
        int32_t mx = X0 + g_mx[m], xb = mx + g_mw[m];
        if (g_mpad[m]) for (int v = 0; v < g_nvs; v++) {                 /* cambio de armadura o de compas */
            int s = g_vs[v]; int32_t yt = Y0 + g_off[s], x = mx + sp / 3;
            if (m > 0 && c->arm != g_P.c[m - 1].arm) x += pinta_armadura(c->arm, g_P.p[s].clave, g_P.c[m - 1].arm, x, yt, sp, C_TINTA);
            if (c->marca & 1) pinta_cifra_compas(c->num, c->den, x, yt, sp, C_TINTA);
        }
        if (m == 0 || (c->marca & 4)) {                                   /* tempo */
            char t[16] = " = "; s_num(t, c->tempo, 16);
            int32_t yy = ytop - sp * 3 - (g_hay_cifra[s0] ? 2 * sp : 0), xx = mx + g_mpad[m] + sp;
            if (m == S->m0) xx = X0 + S->x0 + sp;
            int sq = sp * 3 / 4; pg_glifo(PG_NEGRA, xx, yy, sq, C_TINTA); linea16((xx + HW(sq) - 1) * 16, yy * 16, (xx + HW(sq) - 1) * 16, (yy - sq * 3) * 16, 16, C_TINTA);
            tp(xx + HW(sq) + 2, yy + sp / 3, t, sp * 13 / 10, C_TINTA, WF_BOLD);
        }
        for (int v = 0; v < g_nvs; v++) pinta_penta_compas(m, g_vs[v], X0, Y0);
        /* barras de compas */
        int fin = (uint32_t)m + 1 == g_P.nc, rep = c->rep_fin >= 2;
        for (int v = 0; v < (conecta ? 1 : g_nvs); v++) {
            int32_t ya = conecta ? ytop : Y0 + g_off[g_vs[v]], yb = conecta ? ybot : Y0 + g_off[g_vs[v]] + 4 * sp;
            if (fin || rep) { rect(xb - sp / 2, ya, sp / 2, yb - ya + 1, C_TINTA); rect(xb - sp * 11 / 10, ya, lw, yb - ya + 1, C_TINTA); }
            else if (c->doble) { rect(xb - 1 - sp / 2, ya, lw, yb - ya + 1, C_TINTA); rect(xb - 1, ya, lw, yb - ya + 1, C_TINTA); }
            else rect(xb - 1, ya, lw, yb - ya + 1, C_TINTA);
            if (c->rep_ini) { int32_t xr = mx + g_mpad[m] + (m == S->m0 ? 0 : 0); rect(xr, ya, sp / 2, yb - ya + 1, C_TINTA); rect(xr + sp * 8 / 10, ya, lw, yb - ya + 1, C_TINTA); }
        }
        for (int v = 0; v < g_nvs; v++) {
            int32_t yt = Y0 + g_off[g_vs[v]];
            if (rep) { pg_glifo(PG_PUNTO, xb - sp * 17 / 10, Yp(yt, 3, sp), sp, C_TINTA); pg_glifo(PG_PUNTO, xb - sp * 17 / 10, Yp(yt, 5, sp), sp, C_TINTA); }
            if (c->rep_ini) { int32_t xr = mx + g_mpad[m] + sp * 3 / 2; pg_glifo(PG_PUNTO, xr, Yp(yt, 3, sp), sp, C_TINTA); pg_glifo(PG_PUNTO, xr, Yp(yt, 5, sp), sp, C_TINTA); }
        }
    }
}

/* ------------------------------------------------------------------------------------------------ donde cae el raton */
struct sitio { int m, s, i, pos; uint32_t t; int32_t x; };
static int localiza(int32_t mx, int32_t my, struct sitio *o)
{
    if (!g_hay || !g_ns || !g_nvs) return 0;
    int32_t ry = my - g_oy;
    int k = 0; while (k + 1 < g_ns && g_sis[k + 1].y <= ry + g_sp) k++;
    int32_t Y0 = g_oy + g_sis[k].y;
    int best = g_vs[0]; int32_t bd = 1 << 30;
    for (int v = 0; v < g_nvs; v++) { int s = g_vs[v]; int32_t d = my - (Y0 + g_off[s] + 2 * g_sp); if (d < 0) d = -d; if (d < bd) { bd = d; best = s; } }
    if (bd > g_alto_sis) return 0;
    int32_t rx = mx - g_ox;
    int m = g_sis[k].m0; while (m + 1 < g_sis[k].m1 && g_mx[m + 1] <= rx) m++;
    int a = g_m0s[m], b = g_m0s[m + 1], q = a; int32_t qd = 1 << 30;
    for (int j = a; j < b; j++) { int32_t d = rx - (g_mx[m] + g_sx[j]); if (d < 0) d = -d; if (d < qd) { qd = d; q = j; } }
    o->m = m; o->s = best; o->t = q < b ? g_st[q] : 0; o->x = g_ox + g_mx[m] + (q < b ? g_sx[q] : 0);
    o->i = pt_busca(&g_P, m, best, o->t);
    int32_t yb = Y0 + g_off[best] + 4 * g_sp, dy = yb - my;
    o->pos = dy >= 0 ? (dy * 2 + g_sp / 2) / g_sp : -((-dy * 2 + g_sp / 2) / g_sp);
    if (o->pos < -12) o->pos = -12;
    if (o->pos > 20) o->pos = 20;
    return 1;
}
static void sitio_a_nota(const struct sitio *w, int *paso, int *oct, int *alt)
{
    int dn = w->pos + base_clave(g_P.p[w->s].clave);
    if (dn < 0) dn = 0;
    *paso = dn % 7; *oct = dn / 7; *alt = alt_armadura(*paso, g_P.c[w->m].arm);
}
static void a_la_vista(int m)                                             /* desplaza para que se vea el sistema del compas m */
{
    if (!g_hay || (uint32_t)m >= g_P.nc || !g_ns || g_vh <= 0) return;
    int k = g_msis[m]; if (k >= g_ns) return;
    int32_t ya = g_sis[k].y + 12, yb = ya + g_alto_sis;
    if (ya - g_scroll < 0 || (yb - g_scroll > g_vh && yb - ya + 16 > g_vh)) g_scroll = ya - 8;
    else if (yb - g_scroll > g_vh) g_scroll = yb - g_vh + 8;
    if (g_scroll < 0) g_scroll = 0;
}
static void asegura_visible(void) { a_la_vista(g_sm >= 0 ? g_sm : g_m); }
static void sigue_reproduccion(void) { int m; uint32_t t; if (posicion_sonando(&m, &t)) a_la_vista(m); }

/* ------------------------------------------------------------------------------------------------ la ventana */
static void icono_nota(int fig, int32_t cx, int32_t cy, uint32_t col)
{
    int sp = 5; int32_t hx = cx - 2, hy = cy + 6;
    int head = fig == PT_FIG_REDONDA ? PG_REDONDA : fig == PT_FIG_BLANCA ? PG_BLANCA : PG_NEGRA;
    if (fig == PT_FIG_REDONDA) { pg_glifo(head, cx, cy + 2, sp + 1, col); return; }
    pg_glifo(head, hx, hy, sp, col);
    int32_t x = hx + HW(sp) - 1; linea16(x * 16, hy * 16, x * 16, (hy - 17) * 16, 20, col);
    for (int z = 0; z < fig - PT_FIG_NEGRA; z++) pg_glifo(PG_CORCHETE_ARRIBA, x, hy - 17 + z * 4, sp, col);
}
enum { IC_ESCR = 100, IC_PUNTO, IC_TRES, IC_SIL, IC_SOST, IC_BEMOL, IC_BEC, IC_LIGA, IC_STACC, IC_ACENTO, IC_TENUTO, IC_CALD, IC_DIN, IC_TOCAR, IC_GRABAR, IC_METRO, IC_MENOS, IC_MAS, IC_DESH, IC_REH };
static const int16_t PAL[][2] = {
    { A_DESHACER, IC_DESH }, { A_REHACER, IC_REH }, { -1, 0 }, { A_ESCRITURA, IC_ESCR }, { -1, 0 },
    { A_FIG0, 0 }, { A_FIG0 + 1, 1 }, { A_FIG0 + 2, 2 }, { A_FIG0 + 3, 3 }, { A_FIG0 + 4, 4 }, { A_FIG0 + 5, 5 }, { A_FIG0 + 6, 6 },
    { A_PUNTO, IC_PUNTO }, { A_TRES, IC_TRES }, { A_SILENCIO, IC_SIL }, { -1, 0 },
    { A_SOST, IC_SOST }, { A_BEMOL, IC_BEMOL }, { A_BECUADRO, IC_BEC }, { A_LIGA, IC_LIGA }, { -1, 0 },
    { A_STACC, IC_STACC }, { A_ACENTO, IC_ACENTO }, { A_TENUTO, IC_TENUTO }, { A_CALDERON, IC_CALD }, { A_DIN0, IC_DIN }, { -1, 0 },
    { A_TOCAR, IC_TOCAR }, { A_GRABAR, IC_GRABAR }, { A_METRO, IC_METRO }, { -1, 0 }, { A_ZOOM_MENOS, IC_MENOS }, { A_ZOOM_MAS, IC_MAS } };
static int pal_activo(int a)
{
    struct pt_fig *f = sel();
    if (a >= A_FIG0 && a < A_FIG0 + 7) return g_fig == a - A_FIG0;
    switch (a) {
    case A_ESCRITURA: return g_escr;
    case A_PUNTO: return g_pun;
    case A_TRES: return g_tres;
    case A_TOCAR: return g_modo == 1;
    case A_GRABAR: return g_modo == 2;
    case A_METRO: return g_metro_rep;
    case A_STACC: return f && (f->art & PT_ART_STACCATO);
    case A_ACENTO: return f && (f->art & PT_ART_ACENTO);
    case A_TENUTO: return f && (f->art & PT_ART_TENUTO);
    case A_CALDERON: return f && (f->art & PT_ART_CALDERON);
    default: return 0;
    }
}
static void pinta_icono(int ic, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t col)
{
    int32_t cx = x + w / 2, cy = y + h / 2;
    if (ic < 7) { icono_nota(ic, cx, cy, col); return; }
    switch (ic) {
    case IC_ESCR: linea16((cx - 7) * 16, (cy + 7) * 16, (cx + 6) * 16, (cy - 6) * 16, 48, col); linea16((cx - 8) * 16, (cy + 8) * 16, (cx - 6) * 16, (cy + 6) * 16, 40, col); break;
    case IC_PUNTO: pg_glifo(PG_PUNTO, cx, cy, 10, col); break;
    case IC_TRES: txc(x, w, y, h, "3", 15, col, 1); break;
    case IC_SIL: pg_glifo(PG_SIL_NEGRA, cx - 4, cy, 8, col); break;
    case IC_SOST: pg_glifo(PG_SOST, cx - 4, cy, 8, col); break;
    case IC_BEMOL: pg_glifo(PG_BEMOL, cx - 3, cy + 3, 8, col); break;
    case IC_BEC: pg_glifo(PG_BECUADRO, cx - 3, cy, 8, col); break;
    case IC_LIGA: ligadura(cx - 9, cx + 9, cy + 2, 0, 9, col); break;
    case IC_STACC: pg_glifo(PG_NEGRA, cx, cy - 3, 6, col); pg_glifo(PG_PUNTO, cx, cy + 6, 8, col); break;
    case IC_ACENTO: pg_glifo(PG_ACENTO, cx, cy, 10, col); break;
    case IC_TENUTO: rect(cx - 7, cy - 1, 14, 3, col); break;
    case IC_CALD: pg_glifo(PG_CALDERON, cx, cy + 5, 10, col); break;
    case IC_DIN: { int px = 15; int ww = tw("mf", px, 1); if (has_wf()) wf_draw(cx - ww / 2, cy + 5, "mf", 2, px, col, WF_BOLD | WF_ITALIC, 255); else tx(cx - 8, y, h, "mf", px, col, 1); break; }
    case IC_TOCAR:
        if (g_modo == 1) { rect(cx - 6, cy - 6, 4, 12, col); rect(cx + 2, cy - 6, 4, 12, col); }
        else { int32_t P[6] = { (cx - 5) * 16, (cy - 7) * 16, (cx + 7) * 16, cy * 16, (cx - 5) * 16, (cy + 7) * 16 }; pg_poligono(P, 3, col); }
        break;
    case IC_GRABAR: fb_fill_rrect_aa(cx - 6, cy - 6, 12, 12, 6, 0xFF000000u | (g_modo == 2 ? 0xFFFFFF : C_ROJO)); break;
    case IC_METRO: { int32_t P[8] = { (cx - 6) * 16, (cy + 8) * 16, (cx - 2) * 16, (cy - 8) * 16, (cx + 2) * 16, (cy - 8) * 16, (cx + 6) * 16, (cy + 8) * 16 }; pg_poligono(P, 4, col); linea16(cx * 16, (cy + 4) * 16, (cx + 7) * 16, (cy - 7) * 16, 24, C_BAR); break; }
    case IC_MENOS: rect(cx - 6, cy - 1, 12, 2, col); break;
    case IC_MAS: rect(cx - 6, cy - 1, 12, 2, col); rect(cx - 1, cy - 6, 2, 12, col); break;
    case IC_DESH: case IC_REH: {
        int d = ic == IC_DESH ? 1 : -1;
        int32_t A[15] = { (cx + 6 * d) * 16, (cy + 6) * 16, 18, (cx + 7 * d) * 16, (cy - 2) * 16, 20, (cx - 4 * d) * 16, (cy - 3) * 16, 18 };
        pg_trazo(A, 3, col);
        int32_t P[6] = { (cx - 3 * d) * 16, (cy - 8) * 16, (cx - 9 * d) * 16, (cy - 3) * 16, (cx - 3 * d) * 16, (cy + 2) * 16 }; pg_poligono(P, 3, col);
        break; }
    default: break;
    }
}
static void pinta_menus(int32_t x, int32_t y, int32_t w)
{
    rect(x, y, w, MENU_H, C_BAR);
    int32_t xx = x + 8;
    for (int k = 0; k < NMENUS; k++) {
        int ww = tw(MENUS[k], 13, 0) + 20;
        int abierto = g_menu == k, sobre = dentro(g_hx, g_hy, xx, y, ww, MENU_H);
        if (abierto || sobre) fb_fill_rrect_aa(xx, y + 4, ww, MENU_H - 8, 6, abierto ? 0xFF1E3A5Fu : 0xFF1A2335u);
        tx(xx + 10, y, MENU_H, MENUS[k], 13, abierto ? 0x00FFFFFF : C_TXT, 0);
        zona(xx, y, ww, MENU_H, H_MENU, k);
        if (abierto) g_menu_x = xx;
        xx += ww;
    }
    /* estado, a la derecha */
    if (g_hay) {
        char t[200] = ""; int mm = g_sm >= 0 ? g_sm : g_m; const struct pt_compas *c = &g_P.c[mm < (int)g_P.nc ? mm : 0];
        s_cat(t, "Comp\303\241s ", sizeof t); s_num(t, mm + 1, sizeof t); s_cat(t, "/", sizeof t); s_num(t, (int)g_P.nc, sizeof t);
        s_cat(t, "  \302\267  ", sizeof t); s_num(t, c->num, sizeof t); s_cat(t, "/", sizeof t); s_num(t, c->den, sizeof t);
        s_cat(t, "  \302\267  tempo ", sizeof t); s_num(t, c->tempo, sizeof t);
        s_cat(t, "  \302\267  ", sizeof t); s_cat(t, g_P.p[g_s].nombre[0] ? g_P.p[g_s].nombre : pt_instrumento(g_P.p[g_s].perc ? 128 : g_P.p[g_s].programa), sizeof t);
        int ww = tw(t, 12, 0);
        if (x + w - 12 - ww > xx + 20) tx(x + w - 12 - ww, y, MENU_H, t, 12, C_DIM, 0);
    }
    rect(x, y + MENU_H - 1, w, 1, C_LINE);
}
static void pinta_paleta(int32_t x, int32_t y, int32_t w)
{
    rect(x, y, w, PAL_H, C_CARD);
    int32_t xx = x + 8, bw = 30, bh = 30, by = y + (PAL_H - bh) / 2;
    for (unsigned k = 0; k < sizeof PAL / sizeof PAL[0]; k++) {
        if (PAL[k][0] < 0) { rect(xx + 3, by + 4, 1, bh - 8, C_LINE); xx += 8; continue; }
        if (xx + bw > x + w - 4) break;
        int a = PAL[k][0], act = pal_activo(a), sobre = dentro(g_hx, g_hy, xx, by, bw, bh);
        if (act) fb_fill_rrect_aa(xx, by, bw, bh, 7, a == A_GRABAR ? 0xFFB91C1Cu : 0xFF0E7490u);
        else if (sobre) fb_fill_rrect_aa(xx, by, bw, bh, 7, 0xFF1E293Bu);
        pinta_icono(PAL[k][1], xx, by, bw, bh, act ? 0x00FFFFFF : C_TXT);
        zona(xx, by, bw, bh, H_PAL, a);
        xx += bw + 3;
    }
    rect(x, y + PAL_H - 1, w, 1, C_LINE);
}
static void pinta_desplegable(int32_t wy, int32_t wh)
{
    if (g_menu < 0) return;
    llena_menu(g_menu);
    int32_t ih = 24, sh = 9, mw = 0;
    for (int i = 0; i < g_nmi; i++) { int ww = tw(g_mi[i].t, 13, 0); if (ww > mw) mw = ww; }
    mw += 46;
    int32_t y0 = wy + MENU_H, maxh = wy + wh - y0 - 8, cols = 1, alto = 0;
    for (int i = 0; i < g_nmi; i++) alto += g_mi[i].t[0] == '-' ? sh : ih;
    while (alto / cols + ih > maxh && cols < 4) cols++;
    int32_t colh = cols == 1 ? alto : alto / cols + ih, x0 = g_menu_x;
    if (x0 + mw * cols > g_wx + g_ww - 8) x0 = g_wx + g_ww - 8 - mw * cols;
    if (x0 < g_wx + 4) x0 = g_wx + 4;
    fb_draw_box_shadow(x0, y0, mw * cols, colh + 8, 8, 0, 6, 0, 14, 0x70000000u);
    fb_fill_rrect_aa(x0, y0, mw * cols, colh + 8, 8, 0xFF131B2Bu); fb_stroke_rrect_aa(x0, y0, mw * cols, colh + 8, 8, 0xFF2B3A55u);
    int32_t cx = x0, cy = y0 + 4;
    for (int i = 0; i < g_nmi; i++) {
        int sep = g_mi[i].t[0] == '-'; int32_t hh = sep ? sh : ih;
        if (cy + hh > y0 + 4 + colh) { cx += mw; cy = y0 + 4; if (sep) continue; }
        if (sep) { rect(cx + 10, cy + sh / 2, mw - 20, 1, C_LINE); cy += hh; continue; }
        int sobre = dentro(g_hx, g_hy, cx + 4, cy, mw - 8, hh) || g_menu_hover == i;
        if (sobre) fb_fill_rrect_aa(cx + 4, cy, mw - 8, hh, 5, 0xFF1E3A5Fu);
        if (g_mi[i].marca) tx(cx + 12, cy, hh, "\342\234\223", 13, C_ACC, 1);
        tx(cx + 30, cy, hh, g_mi[i].t, 13, C_TXT, 0);
        zona(cx + 4, cy, mw - 8, hh, H_ITEM, g_mi[i].a);
        cy += hh;
    }
}
static void pinta_barra(int32_t x, int32_t y, int32_t w)
{
    rect(x, y, w, BAR_H, C_CARD); rect(x, y, w, 1, C_LINE);
    const char *lab = g_barra == BA_ABRIR ? "Abrir:" : g_barra == BA_GUARDAR ? "Guardar en:" : g_barra == BA_TITULO ? "T\303\255tulo:" : g_barra == BA_AUTOR ? "Autor:" :
        g_barra == BA_TEMPO ? "Tempo (negras por minuto):" : g_barra == BA_CIFRA ? "Cifrado (C, Am7, F#m\342\200\246) \342\200\224 Intro sigue:" : g_barra == BA_LETRA ? "Letra (s\303\255laba) \342\200\224 Intro sigue:" :
        g_barra == BA_COMPASES ? "Compases a a\303\261adir:" : g_barra == BA_NOMBRE ? "Nombre del pentagrama:" : g_barra == BA_IA ? "P\303\255dele a la IA:" : "Comp\303\241s (por ejemplo 7/8):";
    int lw = tw(lab, 13, 1);
    tx(x + 12, y, BAR_H, lab, 13, C_TXT, 1);
    int32_t fx = x + 22 + lw, bw = 84, fw = w - (fx - x) - 2 * bw - 30;
    if (fw < 120) fw = 120;
    tf_render(&g_tb, fx, y + 8, fw, BAR_H - 16, 1, "", C_TXT);
    zona(fx, y + 8, fw, BAR_H - 16, H_TF, 0);
    int32_t bx = fx + fw + 10;
    fb_fill_rrect_aa(bx, y + 8, bw, BAR_H - 16, 8, 0xFF0E7490u); txc(bx, bw, y + 8, BAR_H - 16, g_barra == BA_ABRIR ? "Abrir" : g_barra == BA_GUARDAR ? "Guardar" : g_barra == BA_IA ? "Componer" : "Aceptar", 13, 0x00FFFFFF, 1); zona(bx, y + 8, bw, BAR_H - 16, H_OK, 0);
    bx += bw + 8;
    fb_fill_rrect_aa(bx, y + 8, bw, BAR_H - 16, 8, 0xFF1E293Bu); txc(bx, bw, y + 8, BAR_H - 16, "Cancelar", 13, C_TXT, 0); zona(bx, y + 8, bw, BAR_H - 16, H_NO, 0);
    if (g_barra == BA_ABRIR && g_nsug) {
        int32_t sh = 24, top = y - g_nsug * sh - 8;
        fb_fill_rrect_aa(fx, top, fw, g_nsug * sh + 8, 8, 0xF0131B2Bu);
        for (int i = 0; i < g_nsug; i++) { int32_t yy = top + 4 + i * sh; if (dentro(g_hx, g_hy, fx, yy, fw, sh)) fb_fill_rrect_aa(fx + 4, yy, fw - 8, sh, 5, 0xFF1E3A5Fu); tx(fx + 12, yy, sh, g_sug[i], 12, C_TXT, 0); zona(fx, yy, fw, sh, H_SUG, i); }
    }
}
void partitura_gui_render(uint32_t ux, uint32_t uy, uint32_t uw, uint32_t uh, int focused)
{
    (void)focused;
    partitura_gui_init();
    int32_t x = (int32_t)ux, y = (int32_t)uy, w = (int32_t)uw, h = (int32_t)uh;
    g_wx = x; g_wy = y; g_ww = w; g_wh = h; g_nz = 0;
    int32_t cx0, cy0, cx1, cy1; fb_get_clip(&cx0, &cy0, &cx1, &cy1);
    rect(x, y, w, h, C_WIN);
    if (g_modo) { int m; uint32_t t; if (posicion_sonando(&m, &t)) { g_pm = m; g_pt = t; } else g_pm = -1; } else g_pm = -1;
    int32_t ay = y + MENU_H + PAL_H, pie = PIE_H + (g_barra ? BAR_H : 0), ah = h - MENU_H - PAL_H - pie;
    /* la partitura */
    if (g_hay && ah > 40) {
        int sp = g_sp;
        int32_t px = x + 12, pw = w - 24 - SCR_W, margen = sp * 3 > 20 ? sp * 3 : 20;
        maqueta(pw - 2 * margen);
        g_vy = ay; g_vh = ah;
        int32_t total = g_alto + 24, maxs = total - ah > 0 ? total - ah : 0;
        if (g_scroll > maxs) g_scroll = maxs;
        if (g_scroll < 0) g_scroll = 0;
        fb_set_clip(x, ay, w, ah);
        rect(x, ay, w, ah, C_FONDO);
        int tema_ = fb_tema_puesto(); fb_tema_pon(0);          /* SOMA_509_TEMA_APPS: el papel y lo escrito, igual con cualquier tema */
        int32_t py = ay + 12 - g_scroll;
        fb_draw_box_shadow(px, py, pw, g_alto, 2, 0, 3, 0, 10, 0x60000000u);
        rect(px, py, pw, g_alto, C_PAPEL);
        g_ox = px + margen; g_oy = py;
        if (g_P.titulo[0]) { int tp_ = sp * 26 / 10, ww = tpw(g_P.titulo, tp_, WF_BOLD); tp(px + (pw - ww) / 2, py + sp * 4, g_P.titulo, tp_, C_TINTA, WF_BOLD); }
        if (g_P.autor[0]) { int ap = sp * 14 / 10, ww = tpw(g_P.autor, ap, 0); tp(px + pw - margen - ww, py + sp * 7 + sp / 2, g_P.autor, ap, C_TINTA, 0); }
        for (int k = 0; k < g_ns; k++) {
            int32_t Y0 = py + g_sis[k].y;
            if (Y0 + g_alto_sis < ay || Y0 > ay + ah) continue;
            pinta_sistema(k, g_ox, Y0);
        }
        /* cursor de escritura y nota fantasma */
        if (g_escr && !g_modo && (uint32_t)g_m < g_P.nc && (g_solo < 0 || g_solo == g_s)) {
            int k = g_msis[g_m]; int32_t Y0 = py + g_sis[k].y, yt = Y0 + g_off[g_s], xc = g_ox + x_tick(g_m, g_t);
            fb_fill_rrect_aa(xc - HW(sp) - 3, yt - sp, 2 * HW(sp) + 6, 6 * sp, 4, 0x3038BDF8u);
            fb_stroke_rrect_aa(xc - HW(sp) - 3, yt - sp, 2 * HW(sp) + 6, 6 * sp, 4, 0xA038BDF8u);
            struct sitio w2;
            if (g_menu < 0 && !g_barra && dentro(g_hx, g_hy, x, ay, w - SCR_W, ah) && localiza(g_hx, g_hy, &w2)) {
                int k2 = g_msis[w2.m]; int32_t yt2 = py + g_sis[k2].y + g_off[w2.s], yy = Yp(yt2, w2.pos, sp);
                if (w2.pos <= -2) for (int p = -2; p >= w2.pos; p -= 2) fb_fill_rect_alpha(w2.x - HW(sp) - sp * 4 / 10, Yp(yt2, p, sp), 2 * HW(sp) + sp * 8 / 10, 1, 0x80226CE0u);
                if (w2.pos >= 10) for (int p = 10; p <= w2.pos; p += 2) fb_fill_rect_alpha(w2.x - HW(sp) - sp * 4 / 10, Yp(yt2, p, sp), 2 * HW(sp) + sp * 8 / 10, 1, 0x80226CE0u);
                pg_glifo_a(g_fig == PT_FIG_REDONDA ? PG_REDONDA : g_fig == PT_FIG_BLANCA ? PG_BLANCA : PG_NEGRA, w2.x, yy, sp, 0x226CE0, 140);
            }
        }
        /* lo que suena */
        if (g_modo && g_pm >= 0 && (uint32_t)g_pm < g_P.nc) {
            int k = g_msis[g_pm]; int32_t Y0 = py + g_sis[k].y, xx = g_ox + x_tick(g_pm, g_pt);
            int32_t ya = Y0 + g_off[g_vs[0]] - sp, yb = Y0 + g_off[g_vs[g_nvs - 1]] + 5 * sp;
            fb_fill_rect_alpha(xx - 1, ya, 3, yb - ya, 0xB0D9480Fu);
        }
        fb_tema_pon(tema_);
        /* barra de desplazamiento */
        if (maxs > 0) {
            int32_t th = ah * ah / total; if (th < 30) th = 30;
            int32_t ty = ay + (int32_t)((int64_t)(ah - th) * g_scroll / maxs);
            fb_fill_rrect_aa(x + w - SCR_W - 2, ty, SCR_W - 2, th, 4, 0x80A0AEC0u);
            zona(x + w - SCR_W - 2, ay, SCR_W, ah, H_SCROLL, 0);
        }
        fb_set_clip(cx0, cy0, cx1 - cx0, cy1 - cy0);
    }
    pinta_menus(x, y, w);
    pinta_paleta(x, y + MENU_H, w);
    /* pie */
    int32_t fy = y + h - PIE_H;
    rect(x, fy, w, PIE_H, C_BAR);
    int32_t pc0, pc1, pc2, pc3; fb_get_clip(&pc0, &pc1, &pc2, &pc3);       /* SOMA_463: el aviso no pisa la ruta de la derecha */
    { int rw = (g_cambiada || g_ruta[0]) ? tw(g_ruta[0] ? g_ruta : "sin guardar", 11, 0) + 40 : 0;
      int32_t ax = pc0 > x ? pc0 : x, ay = pc1 > fy ? pc1 : fy, bx = x + w - rw < pc2 ? x + w - rw : pc2, by = fy + PIE_H < pc3 ? fy + PIE_H : pc3;
      if (bx > ax && by > ay) fb_set_clip(ax, ay, bx - ax, by - ay); }
    if (partitura_ia_estado() == PT_IA_PENSANDO) {                      /* SOMA_463_PARTITURA_IA: tres notas que saltan mientras compone */
        uint32_t ms = (uint32_t)timer_get_uptime_ms();
        for (int k = 0; k < 3; k++) {
            int fase = (int)((ms / 120u + (uint32_t)k * 3u) % 8u), dy = fase < 4 ? fase : 8 - fase;
            int32_t nx = x + 14 + k * 14, ny = fy + PIE_H / 2 + 2 - dy * 2;
            fb_fill_rrect_aa(nx, ny, 8, 6, 3, 0xFF38BDF8u);
            fb_fill_rect_alpha(nx + 7, ny - 10, 1, 12, 0xFF38BDF8u);
        }
        if (g_msg[0]) tx(x + 62, fy, PIE_H, g_msg, 12, 0x00E0F2FE, 0);
    } else if (g_msg[0]) tx(x + 12, fy, PIE_H, g_msg, 12, g_msg_col, 0);
    else {
        char t[160] = ""; s_cat(t, g_escr ? "Escritura: " : "Selecci\303\263n  \302\267  ", sizeof t);
        if (g_escr) { s_cat(t, FIG_N[g_fig], sizeof t); if (g_pun) s_cat(t, " con puntillo", sizeof t); if (g_tres) s_cat(t, " de tresillo", sizeof t); s_cat(t, "  \302\267  A-G notas, clic en el pentagrama, H ayuda", sizeof t); }
        else s_cat(t, "clic en una nota para elegirla; N para escribir", sizeof t);
        tx(x + 12, fy, PIE_H, t, 12, C_DIM, 0);
    }
    fb_set_clip(pc0, pc1, pc2 - pc0, pc3 - pc1);
    if (g_cambiada || g_ruta[0]) { const char *r = g_ruta[0] ? g_ruta : "sin guardar"; char t[200] = ""; s_cat(t, r, sizeof t); if (g_cambiada && g_ruta[0]) s_cat(t, " \342\200\242", sizeof t); int ww = tw(t, 11, 0); tx(x + w - 12 - ww, fy, PIE_H, t, 11, C_FAINT, 0); }
    if (g_barra) pinta_barra(x, y + h - PIE_H - BAR_H, w);
    pinta_desplegable(y, h);
    if (selector_activo(&g_sel)) selector_dibuja(&g_sel, x, y, w, h, g_hx, g_hy);   /* SOMA_926_SELECTOR */
}

/* ------------------------------------------------------------------------------------------------ raton */
static int32_t g_arrastra_scroll = -1;
int partitura_gui_mouse(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh, int wheel, int held, int rclick)
{
    (void)wx; (void)ww; (void)wh;
    int r = 0;
    if (mx != g_hx || my != g_hy) { g_hx = mx; g_hy = my; r = 1; }
    if (selector_activo(&g_sel)) { (void)rclick; if (selector_arrastra(&g_sel, mx, my, held)) r = 1; /* SOMA_930 */ if (wheel) { selector_rueda(&g_sel, -wheel); r = 1; } if (r) g_ver++; return r; }   /* SOMA_926_SELECTOR */
    if (wheel && g_menu < 0) { g_scroll -= rueda_px(wheel, g_sp * 4); if (g_scroll < 0) g_scroll = 0; r = 1; }
    if (held && g_arrastra_scroll >= 0 && g_vh > 0) {
        int32_t total = g_alto + 24, maxs = total - g_vh; if (maxs < 0) maxs = 0;
        g_scroll = (int32_t)((int64_t)(my - g_vy) * maxs / (g_vh > 1 ? g_vh : 1)); if (g_scroll < 0) g_scroll = 0;
        r = 1;
    } else if (!held) g_arrastra_scroll = -1;
    if (g_barra && held && tf_drag(&g_tb, mx, my, held)) r = 1;
    if (rclick && g_hay && g_menu < 0) {                                   /* clic derecho: elige la nota (sin escribir) */
        struct sitio w; if ((int32_t)wy + MENU_H + PAL_H < my && localiza(mx, my, &w) && w.i >= 0) { elige(w.m, w.s, w.i); r = 1; }
    }
    if (r) g_ver++;
    return r;
}
int partitura_gui_click(int32_t mx, int32_t my, uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh)
{
    (void)wx; (void)ww; (void)wh;
    partitura_gui_init(); g_ver++;
    g_hx = mx; g_hy = my;
    if (selector_activo(&g_sel)) { (void)sel_fin_pt(selector_clic(&g_sel, mx, my)); return 1; }   /* SOMA_926_SELECTOR */
    for (int i = g_nz - 1; i >= 0; i--) {
        struct zona *z = &g_z[i];
        if (!dentro(mx, my, z->x, z->y, z->w, z->h)) continue;
        if (g_menu >= 0 && z->tipo != H_ITEM && z->tipo != H_MENU) continue;
        switch (z->tipo) {
        case H_MENU: g_menu = g_menu == z->v ? -1 : z->v; g_menu_hover = -1; return 1;
        case H_ITEM: g_menu = -1; if (z->v) accion(z->v); return 1;
        case H_PAL:
            if (z->v == A_DIN0) { struct pt_fig *f = sel(); static const uint8_t SIG[9] = { 3, 2, 3, 4, 5, 6, 7, 8, 0 }; if (f) { int d = SIG[f->din < 9 ? f->din : 0]; if (d) dinamica(d); else dinamica(f->din); } else error("Elige antes una nota."); return 1; }
            if (z->v == A_TOCAR && g_modo == 1) { para(); return 1; }
            accion(z->v); return 1;
        case H_OK: barra_ok(); return 1;
        case H_NO: cierra_barra(); return 1;
        case H_SUG: if (z->v < g_nsug) { tf_set(&g_tb, g_sug[z->v]); barra_ok(); } return 1;
        case H_TF: tf_press(&g_tb, mx, my, keyboard_shift_held()); return 1;
        case H_SCROLL: g_arrastra_scroll = 1; partitura_gui_mouse(mx, my, wx, wy, ww, wh, 0, 1, 0); return 1;
        default: break;
        }
    }
    if (g_menu >= 0) { g_menu = -1; return 1; }
    if (!g_hay || g_modo == 2) return 1;
    if (my < (int32_t)wy + MENU_H + PAL_H || my >= g_vy + g_vh) return 1;
    struct sitio w;
    if (!localiza(mx, my, &w)) { g_sm = -1; return 1; }
    if (g_escr && !g_P.p[w.s].perc && keyboard_shift_held() && w.i >= 0 && F(w.m, w.s, w.i) && F(w.m, w.s, w.i)->nn) {   /* Mayus+clic: al acorde */
        int paso, oct, alt; sitio_a_nota(&w, &paso, &oct, &alt);
        elige(w.m, w.s, w.i);
        struct pt_nota n; n.paso = (uint8_t)paso; n.oct = (int8_t)oct; n.alt = (int8_t)alt; n.liga = 0;
        apunta(); if (pt_acorde_anade(&g_P, w.m, w.s, w.i, n) == 0) { cambio(); suena_nota(w.s, pt_midi(&n)); }
        return 1;
    }
    if (g_escr) {
        int paso, oct, alt; sitio_a_nota(&w, &paso, &oct, &alt);
        g_m = w.m; g_s = w.s; g_t = w.t;
        nota_en(paso, oct, alt);
        return 1;
    }
    if (w.i >= 0) elige(w.m, w.s, w.i); else g_sm = -1;
    return 1;
}
