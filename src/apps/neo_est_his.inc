/* SOMA_1416_NEOGEO_HISTORIA: las escenas, los textos en cada idioma y los creditos (incluido en neo_est.c). Se guardan en escenas/, textos.txt y
 * creditos.txt, como dice motor/LEEME.txt */
/* g_idi: los idiomas del juego, por orden (neo_est.c) */
static void idi_lee(void) { char v[60]; g_nidi = 0; if (dt("proyecto.txt", "idiomas", v, sizeof v)) for (const char *p = v; *p; ) { char q[8]; uint32_t k = 0; p = salta(p); while (*p && *p != ' ' && *p != ',') { if (k < 7) q[k++] = *p; p++; } if (*p == ',') p++; q[k] = 0; int c = cual(IDI, q), ya = 0; for (int i = 0; i < g_nidi; i++) ya |= g_idi[i] == c; if (c >= 0 && !ya) g_idi[g_nidi++] = c; } if (!g_nidi) g_idi[g_nidi++] = 0; }
static void idi_cambia(int c)                                             /* pone o quita un idioma; uno queda siempre */
{
    idi_lee(); int n = 0, ya = 0; char v[60]; v[0] = 0; for (int i = 0; i < g_nidi; i++) if (g_idi[i] == c) ya = 1; if (ya && g_nidi == 1) { avisa_("Tiene que quedar un idioma.", "", 1); return; }
    for (int i = 0; i < g_nidi; i++) if (g_idi[i] != c) { if (n++) cat(v, " ", sizeof v); cat(v, IDI[g_idi[i]], sizeof v); }
    if (!ya) { cat(v, " ", sizeof v); cat(v, IDI[c], sizeof v); }
    dt_pon("proyecto.txt", "idiomas", v); idi_lee();
}

/* ---------------------------------------------------------------- textos.txt */
/* lo que dice una clave en un idioma; 0 si no esta en el archivo */
static int txt_de(const char *cl, int idi, char *o, uint32_t cap)
{
    struct fich *f = fi("textos.txt"); o[0] = 0; if (!f) return 0;
    int mia = 0; for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; const char *s = salta(p); if (s < e && *s != '#') { const char *z = s + 2; z = salta(z); int es_i = e - s > 2 && *z == ':' && s[0] == IDI[idi][0] && s[1] == IDI[idi][1]; if (es_i && mia) { z = salta(z + 1); uint32_t k = 0; while (z < e && *z != '\r' && k + 1 < cap) o[k++] = *z++; o[k] = 0; return 1; } int dos = 0; for (const char *q = s; q < e; q++) dos |= *q == ':'; if (!dos) { uint32_t L = sl(cl); mia = empieza(s, cl) && (s + L == e || s[L] == ' ' || s[L] == '\r'); } } p = *e ? e + 1 : e; }
    return 0;
}
/* cambia, anade o (v vacio) quita. idi -1: quita la clave entera */
static void txt_pon(const char *cl, int idi, const char *v)
{
    struct fich *f = fi("textos.txt"); const char *t = f ? (const char *)f->d : ""; uint32_t n = f ? f->n : 0, cap = n + sl(v) + sl(cl) + 40; uint8_t *d = (uint8_t *)kmalloc(cap); if (!d) return; d[0] = 0; char *o = (char *)d;
    int mia = 0, hecho = 0; uint32_t k = 0;
#define PON_L() do { if (idi >= 0 && v[0]) { cat(o, "  ", cap); cat(o, IDI[idi], cap); cat(o, ": ", cap); cat(o, v, cap); cat(o, "\n", cap); } hecho = 1; } while (0)
    for (const char *p = t; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++; const char *sig = *e ? e + 1 : e, *s = salta(p); int quita = 0;
        if (s < e && *s != '#') { int dos = 0; for (const char *q = s; q < e; q++) dos |= *q == ':'; if (!dos) { if (mia && !hecho) PON_L(); uint32_t L = sl(cl); mia = empieza(s, cl) && (s + L == e || s[L] == ' ' || s[L] == '\r'); if (mia && idi < 0) quita = 1; } else if (mia) { if (idi < 0) quita = 1; else if (s[0] == IDI[idi][0] && s[1] == IDI[idi][1] && *salta(s + 2) == ':') { quita = 1; if (!hecho) PON_L(); } } }
        if (!quita) { k = sl(o); if (k + (uint32_t)(sig - p) + 2 < cap) { memcpy(o + k, p, (size_t)(sig - p)); k += (uint32_t)(sig - p); if (!*e && sig != p) o[k++] = '\n'; o[k] = 0; } }
        p = sig;
    }
    if (mia && !hecho) PON_L();
    if (!hecho && idi >= 0) { if (sl(o) && o[sl(o) - 1] != '\n') cat(o, "\n", cap); cat(o, cl, cap); cat(o, "\n", cap); PON_L(); }
#undef PON_L
    fi_pon("textos.txt", d, sl(o), 0);
}
static char g_tcl[160][32]; static int g_ntcl;                            /* las claves que no son del motor */
static void txt_claves(void) { g_ntcl = 0; struct fich *f = fi("textos.txt"); if (!f) return; for (const char *p = (const char *)f->d; *p; ) { const char *e = p; while (*e && *e != '\n') e++; const char *s = salta(p); int dos = 0; uint32_t k = 0; for (const char *q = s; q < e; q++) dos |= *q == ':'; if (s < e && *s != '#' && !dos && g_ntcl < 160) { char *o = g_tcl[g_ntcl]; while (s < e && *s != ' ' && *s != '\r' && k < 31) o[k++] = *s++; o[k] = 0; int m = 0; for (int i = 0; i < N_DEF; i++) m |= igual(TEX_DEF[i][0], o); if (k && !m) g_ntcl++; } p = *e ? e + 1 : e; } }
static const char *txt_clave(int i) { return i < N_DEF ? TEX_DEF[i][0] : i - N_DEF < g_ntcl ? g_tcl[i - N_DEF] : ""; }

/* ---------------------------------------------------------------- una escena */
struct hpag { char img[80], quien[32], t[MAX_IDI][400]; };
#define MAX_HPAG 60
static struct { char n[32], musica[32]; uint32_t ver; int np; } g_he; static struct hpag *g_pag;
static int esc_lee(const char *n)
{
    char r[96]; ruta_de(r, sizeof r, "escenas", n); struct fich *f = fi(r); if (!f) return 0;
    if (g_pag && g_he.ver == f->ver && igual(g_he.n, n)) return 1;
    if (!g_pag && !(g_pag = (struct hpag *)kmalloc(MAX_HPAG * sizeof *g_pag))) return 0;
    memset(g_pag, 0, MAX_HPAG * sizeof *g_pag); g_he.np = 0; g_he.ver = f->ver; cpy(g_he.n, n, sizeof g_he.n); (void)dt(r, "musica", g_he.musica, sizeof g_he.musica); struct hpag *q = 0;
    for (const char *p = (const char *)f->d; *p; ) {
        const char *e = p; while (*e && *e != '\n') e++; const char *s = salta(p), *c = s; while (c < e && *c != ':') c++;
        if (c < e && *s != '#') { const char *v = salta(c + 1); uint32_t L = (uint32_t)(c - s), k = (uint32_t)(e - v); while (L && s[L - 1] == ' ') L--; while (k && (v[k - 1] == ' ' || v[k - 1] == '\r')) k--; if (v > e) k = 0;
            if (L == 6 && empieza(s, "pagina")) { if (g_he.np >= MAX_HPAG) break; q = &g_pag[g_he.np++]; if (k > 79) k = 79; memcpy(q->img, v, k); q->img[k] = 0; if (igual(q->img, "igual")) q->img[0] = 0; }
            else if (q && L == 5 && empieza(s, "habla")) { if (k > 31) k = 31; memcpy(q->quien, v, k); q->quien[k] = 0; }
            else if (q && L == 2) for (int i = 0; i < MAX_IDI; i++) if (s[0] == IDI[i][0] && s[1] == IDI[i][1]) { if (k > 399) k = 399; memcpy(q->t[i], v, k); q->t[i][k] = 0; } }
        p = *e ? e + 1 : e;
    }
    if (g_hsel >= g_he.np) g_hsel = g_he.np ? g_he.np - 1 : 0;
    return 1;
}
static void esc_escribe(void)
{
    uint32_t cap = 200; for (int i = 0; i < g_he.np; i++) { cap += 160; for (int k = 0; k < MAX_IDI; k++) cap += sl(g_pag[i].t[k]) + 12; }
    char r[96], *o = (char *)kmalloc(cap); if (!o) return; o[0] = 0; ruta_de(r, sizeof r, "escenas", g_he.n); if (g_he.musica[0] && !igual(g_he.musica, "no")) { cat(o, "musica: ", cap); cat(o, g_he.musica, cap); cat(o, "\n", cap); }
    for (int i = 0; i < g_he.np; i++) { struct hpag *p = &g_pag[i]; cat(o, "pagina: ", cap); cat(o, p->img[0] ? p->img : i ? "igual" : "no", cap); cat(o, "\n", cap); if (p->quien[0]) { cat(o, "  habla: ", cap); cat(o, p->quien, cap); cat(o, "\n", cap); } for (int k = 0; k < MAX_IDI; k++) if (p->t[k][0]) { cat(o, "  ", cap); cat(o, IDI[k], cap); cat(o, ": ", cap); cat(o, p->t[k], cap); cat(o, "\n", cap); } }
    fi_pon(r, (uint8_t *)o, sl(o), 0); struct fich *f = fi(r); if (f) g_he.ver = f->ver;
}
static const char *esc_imagen(int i) { while (i > 0 && !g_pag[i].img[0]) i--; const char *m = i >= 0 && i < g_he.np ? g_pag[i].img : ""; return igual(m, "no") ? "" : m; }

/* ---------------------------------------------------------------- la pantalla de la consola, para verla sin jugar */
static void letras_en(int x, int y, int w, int col, int fila, const uint8_t *b, int n)
{
    struct img *m = im("motor/letras.png"); if (!m) return; int k = 8 * w / 320; if (k < 1) k = 1;
    for (int i = 0; i < n; i++) if (b[i] != ' ' && b[i] != 0) { int X = x + (col + i) * 8 * w / 320; pinta_im(m, (b[i] & 15) * 8, (b[i] >> 4) * 8, 8, 8, X, y + fila * 8 * w / 320, (col + i + 1) * 8 * w / 320 - (col + i) * 8 * w / 320, k, 0); }
}
static int pinta_pagina(int x, int y, int w, int i, int idi)              /* w x w*7/10. Devuelve cuantos renglones no caben en una caja */
{
    int h = w * 224 / 320, sobra = 0; rect(x, y, w, h, 0x00000000u); if (i < 0 || i >= g_he.np) return 0;
    struct hpag *p = &g_pag[i]; const char *ri = esc_imagen(i); struct img *m = ri[0] ? im(ri) : 0; if (m) pinta_im(m, 0, 0, 320, 224, x, y, w, h, 0);
    int caja = m != 0 || p->quien[0]; if (caja) { struct img *c = im("motor/caja.png"); if (c) pinta_im(c, 0, 0, 304, 64, x + 8 * w / 320, y + 152 * w / 320, 304 * w / 320, 64 * w / 320, 0); }
    if (p->quien[0]) { struct persj *q = pers_lee(p->quien); struct img *z = q ? im(q->img) : 0; if (z && q->fw <= 48 && q->fh <= 48) { int sx, sy; cuadro_xy(q, z, q->np[0] ? q->p[0][0].d : 0, &sx, &sy); pinta_im(z, sx, sy, q->fw, q->fh, x + (40 - q->fw / 2) * w / 320, y + (184 - q->fh / 2) * w / 320, q->fw * w / 320, q->fh * w / 320, 0); } }
    const char *t = p->t[idi]; for (int k = 0; !*t && k < g_nidi; k++) t = p->t[g_idi[k]];
    static uint8_t b[600]; int n = parte437(t, ANCHO_ESCENA(p->quien[0] != 0), b, (int)sizeof b), a = 0, f = 0, max = caja ? 3 : 8; while (a <= n) { int e = a; while (e < n && b[e] != 10) e++; if (f < max) letras_en(x, y, w, p->quien[0] ? 8 : 3, (caja ? 21 : 9) + f * 2, b + a, e - a); else sobra++; f++; a = e + 1; }
    return sobra;
}
static void escena_prueba(void) { cpy(g_prueba_e, g_sel.n, sizeof g_prueba_e); g_prueba_n[0] = g_prueba_g[0] = g_prueba_l[0] = 0; g_prueba_x = -1; empieza_a_jugar(M_NIVEL); }
static void pinta_escena_ed(int x, int y, int w, int h)
{
    idi_lee(); if (!esc_lee(g_sel.n)) return; if (g_hsel < 0) g_hsel = 0;
    int cw = 148, mh = 98; rr(x, y, cw, h, 8, K_PANEL); corta(x, y, cw, h - 44); int tot = g_he.np * (mh + 26); if (g_hdesp > tot - h + 50) g_hdesp = tot - h + 50;
    if (g_hdesp < 0) g_hdesp = 0;
    for (int i = 0; i < g_he.np; i++) { int py = y + 8 + i * (mh + 26) - g_hdesp; if (py > y + h || py < y - mh - 26) continue; int on = i == g_hsel; if (on || bajo(A_HPAG, i)) rr(x + 4, py - 4, cw - 8, mh + 24, 6, on ? K_CAJA2 : K_CAJA); (void)pinta_pagina(x + 8, py, cw - 16 - 8 + 8, i, g_idi[0]); if (on) borde(x + 7, py - 1, cw - 14, (cw - 16) * 7 / 10 + 2, 2, K_ACC); char t[12]; t[0] = 0; num(t, sizeof t, i + 1); txcen(x + 8, py + mh - 6, cw - 16, 22, t, 11, on ? K_ACC : K_DIM, 0); zona(x, py - 4, cw, mh + 26, A_HPAG, i); if (bajo(A_HPAG, i)) g_ayuda = "Esta p\303\241gina"; }
    corta_no(); (void)boton(x + 8, y + h - 38, cw - 16, 30, I_MAS, "P\303\241gina", 0, A_HOP, 0, "Otra p\303\241gina, detr\303\241s de la elegida");
    int rx = x + cw + 14, rw = w - cw - 14, yy = y; if (!g_he.np) { (void)parrafo(rx, yy + 10, rw, 20, "Una escena son p\303\241ginas: una imagen, qui\303\251n habla y lo que dice.", 14, K_DIM, 3); return; }
    struct hpag *p = &g_pag[g_hsel]; int xx = rx; xx += boton(xx, yy, 0, 32, I_PLAY, "Verla en el juego", 2, A_HOP, 5, "Con su m\303\272sica y el texto escribi\303\251ndose. Lo que cambies se ve al repetirse") + 8;
    xx += boton(xx, yy, 32, 32, I_ARRIBA, 0, g_hsel ? 0 : -1, A_HOP, 1, "Que vaya antes") + 4; xx += boton(xx, yy, 32, 32, I_ABAJO, 0, g_hsel + 1 < g_he.np ? 0 : -1, A_HOP, 2, "Que vaya despu\303\251s") + 4; xx += boton(xx, yy, 32, 32, I_COPIA, 0, 0, A_HOP, 3, "Otra igual, detr\303\241s") + 4; (void)boton(xx, yy, 32, 32, I_BORRA, 0, g_he.np > 1 ? 0 : -1, A_HOP, 4, "Quitar esta p\303\241gina"); yy += 42;
    int nl = g_nidi, abajo = 50 + nl * 48, pw = rw, ph; if (pw > 640) pw = 640; ph = pw * 7 / 10; if (ph > h - (yy - y) - abajo) { ph = h - (yy - y) - abajo; pw = ph * 10 / 7; } if (pw < 100) pw = 100;
    int so = pinta_pagina(rx, yy, pw, g_hsel, g_idi[g_hidi < g_nidi ? g_hidi : 0]); borde(rx - 1, yy - 1, pw + 2, pw * 7 / 10 + 2, 2, K_LINE); if (so && rw - pw > 130) (void)parrafo(rx + pw + 12, yy, rw - pw - 14, 18, "Es largo: al pulsar el bot\303\263n sigue en otra caja.", 12, K_DIM, 5);
    yy += pw * 7 / 10 + 10; int bw = (rw - 8) / 2; char t[120]; const char *q = p->img;
    for (int i = 0; i < 2; i++) { int bx = rx + i * (bw + 8), b = bajo(A_HIMG, i); rr(bx, yy, bw, 34, 7, b ? K_CAJA2 : K_CAJA); tx(bx + 10, yy, 34, i ? "Habla" : "Imagen", 12, K_DIM, 0); cpy(t, i ? (p->quien[0] ? p->quien : "nadie") : !q[0] ? "la misma" : igual(q, "no") ? "ninguna" : empieza(q, "graficos/") ? q + 9 : q, sizeof t); txc(bx + 64, yy, bw - 96, 34, t, 13, K_TXT, WF_BOLD); ico(bx + bw - 26, yy + 9, 16, I_ABAJO, K_DIM); zona(bx, yy, bw, 34, A_HIMG, i); if (b) g_ayuda = i ? "El personaje que habla: sale su dibujo, si no pasa de 48x48" : "Lo de detr\303\241s, de 320x224 puntos por lo menos"; }
    yy += 42; for (int i = 0; i < nl && yy + 40 <= y + h; i++, yy += 46) { int b = bajo(A_HTXT, i), k = g_idi[i]; rr(rx, yy, rw, 42, 7, b ? K_CAJA2 : K_CAJA); txc(rx + 10, yy, 70, 42, IDI_N[k], 12, i == g_hidi ? K_ACC : K_DIM, 0); if (p->t[k][0]) (void)parrafo(rx + 84, yy + 4, rw - 116, 17, p->t[k], 13, K_TXT, 2); else tx(rx + 84, yy, 42, i ? "Falta: saldr\303\241 en el primer idioma" : "Escribe aqu\303\255 lo que se dice", 13, 0x00606E88u, 0); ico(rx + rw - 26, yy + 13, 16, I_LAPIZ, K_DIM); zona(rx, yy, rw, 42, A_HTXT, i); if (b) g_ayuda = "Escribirlo. | empieza otro rengl\303\263n"; }
}

/* ---------------------------------------------------------------- los textos, en tabla */
static void pinta_textos(int x, int y, int w, int h)
{
    idi_lee(); txt_claves(); tx(x, y, 32, "Idiomas", 12, K_DIM, 0); int xx = x + 62; for (int i = 0; i < MAX_IDI; i++) { int on = 0; for (int k = 0; k < g_nidi; k++) on |= g_idi[k] == i; xx += boton(xx, y, 0, 30, 0, IDI_N[i], on, A_IDI, i, on ? "Quitarlo del juego" : "A\303\261adirlo: los textos del motor ya vienen traducidos") + 5; if (xx > x + w - 90) break; }
    int yy = y + 42, cl = 130, cw = (w - cl - 30) / g_nidi, fh = 30; tx(x + 6, yy, 24, "Texto", 11, K_DIM, WF_BOLD); for (int k = 0; k < g_nidi; k++) txc(x + cl + k * cw, yy, cw - 8, 24, IDI_N[g_idi[k]], 11, K_DIM, WF_BOLD); yy += 26; int al = y + h - yy - 40, n = N_DEF + g_ntcl; corta(x, yy, w, al);
    if (g_txt_desp > n * fh - al) g_txt_desp = n * fh - al;
    if (g_txt_desp < 0) g_txt_desp = 0;
    for (int i = 0; i < n; i++) { int f = yy + i * fh - g_txt_desp; if (f > yy + al || f < yy - fh) continue; const char *c = txt_clave(i); if (!(i & 1)) rect(x, f, w, fh, 0x000F1522u); txc(x + 6, f, cl - 12, fh, c, 12, i < N_DEF ? K_DIM : K_ACC, 0);
        for (int k = 0; k < g_nidi; k++) { char v[400]; int mio = txt_de(c, g_idi[k], v, sizeof v); if (!mio && i < N_DEF) cpy(v, TEX_DEF[i][1 + g_idi[k]], sizeof v); int id = i * 8 + k, b = bajo(A_HCEL, id), falta = !v[0]; if (b) rr(x + cl + k * cw - 6, f + 2, cw - 4, fh - 4, 5, K_CAJA2); txc(x + cl + k * cw, f, cw - 14, fh, falta ? "falta" : v, 13, falta ? K_AVI : mio ? K_TXT : 0x0094A0B5u, 0); zona(x + cl + k * cw - 6, f, cw - 2, fh, A_HCEL, id); if (b) g_ayuda = mio ? "Cambiarlo. Vac\303\255o, vuelve a como estaba" : "Cambiarlo"; }
        if (i >= N_DEF) { int b = bajo(A_HQUITA, i - N_DEF); ico(x + w - 22, f + 7, 15, I_BORRA, b ? K_ERR : K_DIM); zona(x + w - 28, f, 28, fh, A_HQUITA, i - N_DEF); if (b) g_ayuda = "Quitar este texto"; } }
    corta_no(); int bw = boton(x, y + h - 34, 0, 32, I_MAS, "Un texto tuyo", 0, A_HOP, 6, "Para usarlo en el c\303\263digo: texto(TX_...)"); txc(x + bw + 12, y + h - 34, w - bw - 14, 32, "Los del motor salen en gris hasta que los cambias.", 12, K_DIM, 0);
}

/* ---------------------------------------------------------------- los creditos, como saldran */
static void pinta_creditos(int x, int y, int w, int h)
{
    struct fich *f = fi("creditos.txt"); if (!f) { (void)parrafo(x, y + 8, w, 20, "Los nombres de quienes hacen el juego. Salen al acabarlo y en el men\303\272.", 14, K_DIM, 2); (void)boton(x, y + 46, 0, 36, I_MAS, "Hacer los cr\303\251ditos", 2, A_HOP, 7, "Con unos de muestra, para cambiarlos"); return; }
    (void)boton(x, y, 0, 32, I_LAPIZ, "Escribirlos", 0, A_HOP, 8, "Una l\303\255nea vac\303\255a separa cada pantalla"); int nc = w / 300, k = 0, yy = y + 44; if (nc < 1) nc = 1; int pw = (w - (nc - 1) * 12) / nc, ph = pw * 7 / 10; corta(x, yy, w, y + h - yy); const char *p = (const char *)f->d;
    while (*p) {
        const char *g = p; int n = 0; while (*p) { const char *e = p; while (*e && *e != '\n') e++; const char *s = salta(p); int va = s >= e || *s == '\r', com = *s == '#'; p = *e ? e + 1 : e; if (va) { if (n) break; g = p; } else if (!com) n++; } if (!n) break;
        int X = x + k % nc * (pw + 12), Y = yy + k / nc * (ph + 12) - g_txt_desp, m = n > 13 ? 13 : n, fi_ = 14 - m; k++; rect(X, Y, pw, ph, 0x00000000u); borde(X - 1, Y - 1, pw + 2, ph + 2, 2, K_LINE);
        for (int i = 0; i < m; ) { const char *e = g; while (*e && *e != '\n') e++; const char *s = salta(g); if (*s != '#') { char l[200]; uint32_t q = 0; while (s < e && *s != '\r' && q < 199) l[q++] = *s++; l[q] = 0; uint8_t b[210]; int c = parte437(l, 0, b, (int)sizeof b); if (c > 40) c = 40; letras_en(X, Y, pw, (40 - c) / 2, fi_ + i * 2, b, c); i++; } g = *e ? e + 1 : e; }
    }
    corta_no(); int tot = (k + nc - 1) / nc * (ph + 12), al = y + h - yy; if (g_txt_desp > tot - al) g_txt_desp = tot - al;
    if (g_txt_desp < 0) g_txt_desp = 0;
}

/* ---------------------------------------------------------------- lo que se hace */
static char g_hcl[32]; static int g_hci;                                  /* el texto que se escribe: la clave y el idioma */
static void his_pide(const char *tit, const char *ay, const char *v) { dlg_abre(D_HTXT, tit, ay, "Aceptar", v, 0); }
static int his_accion(int a, int v)
{
    switch (a) {
    case A_IDI: if (v >= 0 && v < MAX_IDI) idi_cambia(v); return 1;
    case A_HPAG: g_hsel = v; return 1;
    case A_HTXT: if (v < g_nidi && g_hsel < g_he.np) { g_hidi = v; g_hcl[0] = 0; g_hci = g_idi[v]; char t[80] = "En "; cat(t, IDI_N[g_hci], sizeof t); his_pide(t, "| empieza otro rengl\303\263n. Lo que no quepa sigue en otra caja.", g_pag[g_hsel].t[g_hci]); } return 1;
    case A_HCEL: { int i = v >> 3, k = v & 7; if (k >= g_nidi || !txt_clave(i)[0]) return 1; cpy(g_hcl, txt_clave(i), sizeof g_hcl); g_hci = g_idi[k]; char q[400]; if (!txt_de(g_hcl, g_hci, q, sizeof q) && i < N_DEF) cpy(q, TEX_DEF[i][1 + g_hci], sizeof q); char t[80]; cpy(t, IDI_N[g_hci], sizeof t); his_pide(t, i < N_DEF ? "Vac\303\255o, vuelve a como estaba." : "", q); return 1; }
    case A_HQUITA: if (v < g_ntcl) { char c[32]; cpy(c, g_tcl[v], sizeof c); txt_pon(c, -1, ""); } return 1;
    case A_HIMG: {
        int z = z_de(A_HIMG, v); if (z < 0) return 1; pop_abre(g_z[z].x, g_z[z].y + g_z[z].h + 2, g_z[z].w < 260 ? 260 : g_z[z].w, A_HIMG, 0, 0); g_pop.quiere = v;
        if (v) { pop_mas("nadie"); for (int i = 0; i < g_lpe.k; i++) { struct persj *p = pers_lee(g_lpe.n[i]); if (p && p->fw <= 48 && p->fh <= 48) pop_mas(g_lpe.n[i]); } }
        else { if (g_hsel) pop_mas("la misma"); pop_mas("ninguna"); for (int i = 0; i < g_ndib; i++) { char r[96] = "graficos/"; cat(r, g_dib[i], sizeof r); struct img *m = im(r); if (m && m->w >= 320 && m->h >= 224) pop_mas(g_dib[i]); } }
        return 1; }
    case A_HOP: {
        if (v == 6) { dlg_abre(D_HCLAVE, "Un texto tuyo", "Su nombre en el c\303\263digo, sin espacios. Luego, texto(TX_NOMBRE).", "A\303\261adir", "mio", 0); return 1; }
        if (v == 7) { static const char T_[] = "Mi juego\nHecho con SOMA\n\nIdea, dibujos y m\303\272sica\nT\303\272\n\nGracias por jugar\n"; texto_pon("creditos.txt", T_, sizeof T_ - 1, 0); return 1; }
        if (v == 8) { elige_pest(PE_TEXTO, 1); return 1; }
        if (v == 5) { escena_prueba(); return 1; }
        if (!g_pag || !esc_lee(g_sel.n)) return 1;
        int i = g_hsel; if (v == 0 || v == 3) { if (g_he.np >= MAX_HPAG) { avisa_("Caben 60 p\303\241ginas.", "", 1); return 1; } int d = g_he.np ? i + 1 : 0; memmove(g_pag + d + 1, g_pag + d, (size_t)(g_he.np - d) * sizeof *g_pag); if (v == 3) g_pag[d] = g_pag[i]; else memset(&g_pag[d], 0, sizeof *g_pag); g_he.np++; g_hsel = d; g_hdesp = d * 124 - 200; }
        else if (v == 4) { if (g_he.np < 2) return 1; if (!i && !g_pag[1].img[0]) cpy(g_pag[1].img, g_pag[0].img, sizeof g_pag[1].img); memmove(g_pag + i, g_pag + i + 1, (size_t)(g_he.np - i - 1) * sizeof *g_pag); g_he.np--; if (g_hsel >= g_he.np) g_hsel = g_he.np - 1; }
        else { int j = v == 1 ? i - 1 : i + 1; if (j < 0 || j >= g_he.np) return 1; uint8_t *p = (uint8_t *)&g_pag[i], *q = (uint8_t *)&g_pag[j]; for (size_t k = 0; k < sizeof *g_pag; k++) { uint8_t t = p[k]; p[k] = q[k]; q[k] = t; } g_hsel = j; }
        esc_escribe(); return 1; }
    default: return 0;
    }
}
static int his_pop(const char *t)
{
    if (g_pop.a != A_HIMG) return 0;
    if (!esc_lee(g_sel.n) || g_hsel >= g_he.np) return 1;
    struct hpag *p = &g_pag[g_hsel]; if (g_pop.quiere) cpy(p->quien, igual(t, "nadie") ? "" : t, sizeof p->quien); else if (igual(t, "la misma")) p->img[0] = 0; else if (igual(t, "ninguna")) cpy(p->img, "no", sizeof p->img); else { cpy(p->img, "graficos/", sizeof p->img); cat(p->img, t, sizeof p->img); }
    esc_escribe(); return 1;
}
static void his_acepta(int a, const char *t_)                             /* lo escrito en el cuadro */
{
    char t[420]; cpy(t, t_, sizeof t); for (char *p = t; *p; p++) if (*p == '\n' || *p == '\r') *p = ' ';
    if (a == D_HCLAVE) { char c[40]; if (!limpio(t, c, sizeof c)) { avisa_("Ese nombre no vale: pon letras y cifras.", "", 1); return; } txt_claves(); for (int i = 0; i < N_DEF + g_ntcl; i++) if (igual(txt_clave(i), c)) { avisa_("Ya hay algo que se llama as\303\255: ", c, 1); return; } idi_lee(); txt_pon(c, g_idi[0], "Texto"); g_txt_desp = 100000; return; }
    if (g_hcl[0]) { int def = -1; for (int i = 0; i < N_DEF; i++) if (igual(TEX_DEF[i][0], g_hcl)) def = i; if (def >= 0 && igual(t, TEX_DEF[def][1 + g_hci])) t[0] = 0; txt_pon(g_hcl, g_hci, t); return; }
    if (g_sel.tipo == N_ESCENA && esc_lee(g_sel.n) && g_hsel < g_he.np) { cpy(g_pag[g_hsel].t[g_hci], t, sizeof g_pag[0].t[0]); esc_escribe(); }
}
static int his_rueda(int q, int mx) { if (g_sel.tipo == N_ESCENA) { if (mx < g_rcen.x + 170) g_hdesp -= rueda_px(q, 60); return 1; } return 0; }
