/* SOMA_972_CONTROLES: los controles de formulario, como en los navegadores. Se incluye en web_layout.c.
 *
 * - Area de texto: el texto se parte en lineas al ancho del campo (antes seguia recto y no se veia), se desplaza y el cursor sube y baja por
 *   lineas de las que se ven.
 * - Listas (<select multiple> o size), barras de progreso, medidores, deslizadores, casillas con accent-color, fechas y horas escritas en espanol.
 * - Lo que sale por encima (calendario, colores, sugerencias, avisos) se pinta aqui y lo lleva web_selector.inc (web_page.c). */
struct cmp_lin { const struct wnode *n; const char *v; uint32_t len; int cw, px, fl, ls, nw; int *ini; int c, cap; };
static struct cmp_lin s_cl;                                             /* las lineas del ultimo campo medido */
static int campo_nowrap(const struct wnode *n) { const char *w = wd_attr(n, "wrap"); return (n->st && (n->st->white_space == WS_PRE || n->st->white_space == WS_NOWRAP)) || (w && wu_strieq(w, "off")); }
static void cl_pon(int k, int i) { if (k >= s_cl.cap) { int nc = s_cl.cap ? s_cl.cap * 2 : 64; int *q = (int *)kmalloc((uint32_t)nc * sizeof(int)); if (!q) return; if (s_cl.ini) { memcpy(q, s_cl.ini, (uint32_t)s_cl.c * sizeof(int)); kfree(s_cl.ini); } s_cl.ini = q; s_cl.cap = nc; } s_cl.ini[k] = i; s_cl.c = k + 1; }
static const struct cmp_lin *campo_lineas(const struct wnode *n, const char *t, int cw)
{
    const struct wstyle *s = n->st; uint32_t len = wu_strlen(t); int fl = fontfl(s), nw = campo_nowrap(n);
    if (s_cl.n == n && s_cl.v == t && s_cl.len == len && s_cl.cw == cw && s_cl.px == s->font_px && s_cl.fl == fl && s_cl.ls == s->letter_sp && s_cl.nw == nw && s_cl.c) return &s_cl;
    s_cl.n = n; s_cl.v = t; s_cl.len = len; s_cl.cw = cw; s_cl.px = s->font_px; s_cl.fl = fl; s_cl.ls = s->letter_sp; s_cl.nw = nw; s_cl.c = 0;
    int k = 0, acc = 0, lim = cw * 64, corte = -1, ini = 0; cl_pon(k++, 0);
    for (uint32_t i = 0; i < len; ) {
        uint32_t adv; uint32_t cp = wu_utf8_next(t + i, &adv); if (!adv) adv = 1;
        int an = wf_sig(t + i, len - i, s->font_px, fl | WF_WEB, &adv);
        if (cp == '\n') { i += adv; cl_pon(k++, (int)i); acc = 0; corte = -1; ini = (int)i; continue; }
        int a = cp == '\t' ? 8 * wf_cp_adv64(' ', s->font_px, fl) - acc % (8 * wmax(1, wf_cp_adv64(' ', s->font_px, fl))) : an + (s->letter_sp >> 4);
        if (!nw && acc + a > lim && cp != ' ' && (int)i > ini) {
            int b = corte > ini ? corte : (int)i; cl_pon(k++, b); ini = b; acc = 0; corte = -1; i = (uint32_t)b; continue;   /* la palabra entera pasa abajo */
        }
        acc += a; i += adv; if (cp == ' ' || cp == '-' || cp == '\t' || cp >= 0x2E80) corte = (int)i;
    }
    return &s_cl;
}
static int campo_filas(const struct wnode *n, const char *t, int cw) { return campo_lineas(n, t, cw)->c; }
static int campo_linea_de(const struct cmp_lin *l, int off) { int a = 0, b = l->c - 1; while (a < b) { int m = (a + b + 1) / 2; if (l->ini[m] <= off) a = m; else b = m - 1; } return a; }
static int campo_fin(const struct cmp_lin *l, const char *t, int k) { int f = k + 1 < l->c ? l->ini[k + 1] : (int)l->len; if (k + 1 < l->c && f > l->ini[k] && t[f - 1] == '\n') f--; return f; }
static int campo_ancho(const struct wbox *b) { return wmax(8, b->w - b->bl - b->br - b->pl - b->pr); }
/* alto del texto de un area (para el desplazamiento y scrollHeight) */
static int campo_alto(const struct wbox *b)
{
    const char *t = wl_ctl_text(b->node); if (!*t) { const char *ph = wd_attr(b->node, "placeholder"); if (ph) t = ph; }
    return campo_lineas(b->node, t, campo_ancho(b))->c * wc_line_px(b->st);
}
static int campo_desp(const struct wbox *b) { int m = campo_alto(b) - b->cont_h, v = b->node->scy; return m <= 0 || v < 0 ? 0 : v > m ? m : v; }
/* el sitio (en bytes) del texto de un campo que cae bajo un punto del documento */
int wl_campo_en(struct wlay *L, struct wnode *n, int px, int py)
{
    const char *t = wl_ctl_text(n); int x, y, w, h, len = (int)wu_strlen(t); const struct wbox *b = n->box;
    if (!L || !b || !n->st || !(n->flags & WNF_INDOC) || !wl_node_rect(L, n, &x, &y, &w, &h)) return len;
    { struct wlcaja c; if (wl_caja(L, n, 0, 0, &c) && c.propia) { x = c.x; y = c.y; } }                     /* con el desplazamiento de las cajas que lo contienen */
    const struct wstyle *s = n->st; int fl = fontfl(s), i = 0, fin = len, rel = px - x - b->bl - b->pl;
    int clave = b->ctl == CTL_PASSWORD;
    if (n->tag == WT_TEXTAREA) {
        const struct cmp_lin *l = campo_lineas(n, t, campo_ancho(b)); int lh = wmax(1, wc_line_px(s)), k = (py - y - b->bt - b->pt + campo_desp(b)); k = k < 0 ? 0 : k / lh; if (k >= l->c) k = l->c - 1;
        i = l->ini[k]; fin = campo_fin(l, t, k); if (fin > i && k + 1 < l->c && l->ini[k + 1] == fin && t[fin - 1] == ' ') fin--;       /* el blanco del corte no se ve */
    } else rel += n->scy;                                              /* en una linea, scy es lo desplazado hacia la izquierda */
    int acc = 0; rel *= 64;
    while (i < fin) { uint32_t adv; int a; if (clave) { (void)wu_utf8_next(t + i, &adv); a = wf_cp_adv64(0x2022, s->font_px, fl); } else a = wf_sig(t + i, (uint32_t)(fin - i), s->font_px, fl | WF_WEB, &adv); a += clave || !wf_nulo(t + i) ? s->letter_sp >> 4 : 0; if (acc + a / 2 > rel) break; acc += a; i += adv ? (int)adv : 1; }
    return i;
}
/* subir (-1) o bajar (1) una linea de las que se ven, sin perder la columna; *col: la de partida (px) o -1 */
int wl_campo_sube(struct wnode *n, int off, int dir, int *col)
{
    const struct wbox *b = n->box; const char *t = wl_ctl_text(n); if (!b || !n->st) return off;
    const struct cmp_lin *l = campo_lineas(n, t, campo_ancho(b)); int k = campo_linea_de(l, off), fl = fontfl(n->st);
    if (*col < 0) *col = textw(n->st, t + l->ini[k], (uint32_t)(off - l->ini[k]));
    if (dir == 0) return k;
    if (dir == -2) return l->ini[k];
    if (dir == 2) { int f = campo_fin(l, t, k); return k + 1 < l->c && l->ini[k + 1] == f && f > l->ini[k] ? f - 1 : f; }
    k += dir; if (k < 0) return 0;
    if (k >= l->c) return (int)l->len;
    int i = l->ini[k], fin = campo_fin(l, t, k), acc = 0, rel = *col * 64;
    while (i < fin) { uint32_t adv; int a = wf_sig(t + i, (uint32_t)(fin - i), n->st->font_px, fl | WF_WEB, &adv); if (acc + a / 2 > rel) break; acc += a; i += adv ? (int)adv : 1; }
    return i;
}
/* que el cursor se vea dentro del campo */
void wl_campo_ve(struct wnode *n)
{
    const struct wbox *b = n && (n->flags & WNF_INDOC) ? n->box : 0; if (!b || !n->st || b->kind != BK_REPL) return;
    const char *t = wl_ctl_text(n); int len = (int)wu_strlen(t), c = n->sel < 0 ? 0 : n->sel > len ? len : n->sel;
    if (b->ctl == CTL_TEXTAREA) {
        int lh = wc_line_px(n->st), y = campo_linea_de(campo_lineas(n, t, campo_ancho(b)), c) * lh, v = campo_desp(b);
        if (y < v) v = y;
        if (y + lh > v + b->cont_h) v = y + lh - b->cont_h;
        n->scy = wmax(0, v);
    } else if (b->ctl == CTL_TEXT || b->ctl == CTL_PASSWORD) {
        int cw = campo_ancho(b), x, tw;
        if (b->ctl == CTL_PASSWORD) { int k = 0, tot = 0; for (int i = 0; i < len; ) { uint32_t adv; wu_utf8_next(t + i, &adv); if (i < c) k++; tot++; i += adv ? (int)adv : 1; } int a = wf_cp_adv64(0x2022, n->st->font_px, fontfl(n->st)); x = k * a / 64; tw = tot * a / 64; }
        else { x = textw(n->st, t, (uint32_t)c); tw = textw(n->st, t, (uint32_t)len); }
        int v = n->scy; if (x < v) v = x;
        if (x + 2 > v + cw) v = x + 2 - cw;
        if (tw + 2 - v < cw) v = tw + 2 - cw;
        n->scy = wmax(0, v);
    }
}
/* ------------------------------------------------------------ listas (<select multiple> o size > 1) */
int wl_es_lista(const struct wnode *n) { const char *z = wd_attr(n, "size"); return n->tag == WT_SELECT && (wd_attr(n, "multiple") || (z && wu_atoi(z) > 1)); }
static int lista_filas(const struct wnode *n) { const char *z = wd_attr(n, "size"); int k = z ? wu_atoi(z) : 0; return k > 0 ? wmin(k, 100) : wd_attr(n, "multiple") ? 4 : 1; }
int wl_opt_elegida(const struct wnode *sel, const struct wnode *o)        /* en una multiple, cada opcion lleva lo suyo (WNF_EDITED: ya se ha tocado) */
{
    if (wd_attr(sel, "multiple")) return (o->flags & WNF_EDITED) ? (o->flags & WNF_CHECKED) != 0 : wd_attr(o, "selected") != 0;
    int k = 0, i = 0; struct wnode *q[1024]; opt_collect((struct wnode *)sel, q, &k, 1024);
    if (wl_es_lista(sel) && !(sel->flags & WNF_EDITED)) return wd_attr(o, "selected") != 0;   /* sin elegir nada, ninguna */
    i = wl_select_index((struct wnode *)sel); return i >= 0 && i < k && q[i] == o;
}
static int lista_fh(const struct wstyle *s) { return wc_line_px(s) + 2; }
/* recorre filas: opciones y titulos de grupo; devuelve cuantas; con fila >= 0, *o = lo que hay en esa fila */
static int lista_recorre(struct wnode *n, int fila, struct wnode **o)
{
    int k = 0;
    for (struct wnode *c = n->first; c; c = c->next) {
        if (c->type != WN_ELEM || (c->tag != WT_OPTION && c->tag != WT_OPTGROUP)) continue;
        if (k == fila) *o = c;
        k++;
        if (c->tag == WT_OPTGROUP) for (struct wnode *q = c->first; q; q = q->next) if (q->type == WN_ELEM && q->tag == WT_OPTION) { if (k == fila) *o = q; k++; }
    }
    return k;
}
struct wnode *wl_lista_en(struct wlay *L, struct wnode *n, int py)
{
    struct wnode *o = 0; struct wlcaja c; if (!n->box || !n->st || !wl_caja(L, n, 0, 0, &c)) return 0;
    int k = (py - c.y - n->box->bt - n->box->pt + n->scy) / wmax(1, lista_fh(n->st)); (void)lista_recorre(n, k, &o); return o && o->tag == WT_OPTION ? o : 0;
}
static int lista_alto(const struct wbox *b) { return lista_recorre(b->node, -1, 0) * lista_fh(b->st); }
static void lista_mide(struct wnode *n, const struct wstyle *s, int *w, int *h)
{
    int mx = 0, tot = lista_recorre(n, -1, 0);
    for (int i = 0; i < tot && i < 2000; i++) { struct wnode *o = 0; (void)lista_recorre(n, i, &o); if (!o) break; const char *l = o->tag == WT_OPTGROUP ? wd_attr(o, "label") : opt_label(o); int w1 = l ? textw(s, l, wu_strlen(l)) : 0; if (o->parent && o->parent->tag == WT_OPTGROUP) w1 += 20; if (w1 > mx) mx = w1; }
    *w = mx + 4 + (tot > lista_filas(n) ? 15 : 0); *h = lista_filas(n) * lista_fh(s);
}
static uint32_t acento(const struct wstyle *s) { return s->acento ? s->acento : 0xFF0075FFu; }
static void barra_desp(struct wpt *P, int x, int y, int h, int tot, int v, int alpha)   /* barra fina de un control que no cabe */
{
    if (tot <= h || h < 16) return;
    int th = wmax(16, h * h / tot), ty = y + (h - th) * v / wmax(1, tot - h); rrect(P, x - 8, ty + 1, 6, th - 2, 3, mul_alpha(0x80808080u, alpha));
}
static void pinta_lista(struct wpt *P, struct wbox *b, int cx, int cy, int cw, int ch, int alpha)
{
    struct wnode *n = b->node; const struct wstyle *s = b->st; int fh = lista_fh(s), tot = lista_recorre(n, -1, 0), asc, dsc; txt_metrics(s, &asc, &dsc);
    int m = wmax(0, tot * fh - ch), v = wclamp(n->scy, 0, m), foco = P->L->focus == n; struct wpt Q = *P; clip_isect(&Q, cx, cy, cw, ch);
    for (int i = v / fh; i < tot && i * fh - v < ch; i++) {
        struct wnode *o = 0; (void)lista_recorre(n, i, &o); if (!o) break;
        int gr = o->tag == WT_OPTGROUP, y = cy + i * fh - v, el = !gr && wl_opt_elegida(n, o), dis = wd_attr(o, "disabled") != 0; const char *l = gr ? wd_attr(o, "label") : opt_label(o); if (!l) l = "";
        if (el) fillr(&Q, cx, y, cw, fh, mul_alpha(foco ? 0xFF1E90FFu : 0xFFCECECEu, alpha));
        wf_draw(cx + 2 + (o->parent->tag == WT_OPTGROUP ? 20 : 0), y + asc, l, wu_strlen(l), s->font_px, el && foco ? 0xFFFFFF : dis ? 0x808080 : s->color & 0xFFFFFF, fontfl(s) | (gr ? WF_BOLD : 0), alpha);
    }
    barra_desp(&Q, cx + cw, cy, ch, tot * fh, v, alpha); clip_apply(P);
}
int wl_texto_ancho(const struct wstyle *s, const char *t, uint32_t n) { return textw(s, t, n); }
/* ------------------------------------------------------------ fechas y horas */
int wl_tipo_fecha(const struct wnode *n)                                 /* 1 date, 2 time, 3 datetime-local, 4 month, 5 week */
{
    const char *t = n && n->tag == WT_INPUT ? wd_attr(n, "type") : 0; if (!t) return 0;
    static const char *const T[] = { "date", "time", "datetime-local", "month", "week" }; for (int i = 0; i < 5; i++) if (wu_strieq(t, T[i])) return i + 1;
    return 0;
}
static const char *const MESES[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
static int fecha_num(const char **p) { int v = -1; while (wu_isdigit(**p)) { v = (v < 0 ? 0 : v) * 10 + (*(*p)++ - '0'); } return v; }
void wl_fecha_lee(const char *v, int tipo, int f[5])                     /* ano, mes, dia, hora, minuto; -1 = sin poner */
{
    for (int i = 0; i < 5; i++) f[i] = -1;
    const char *p = v ? v : ""; if (!*p) return;
    if (tipo != 2) { f[0] = fecha_num(&p); if (*p == '-') p++; if (*p == 'W') p++; f[1] = fecha_num(&p); if (*p == '-') { p++; f[2] = fecha_num(&p); } if (*p == 'T' || *p == ' ') p++; }
    if (tipo == 2 || tipo == 3) { f[3] = fecha_num(&p); if (*p == ':') p++; f[4] = fecha_num(&p); }
}
static void dos(struct wb *b, int v, int n, const char *vacio) { if (v < 0) { wb_add(b, vacio); return; } char t[16]; int k = wu_itoa(v, t); t[k] = 0; while (k++ < n) wb_addc(b, '0'); wb_add(b, t); }
/* lo que se ve en un campo de fecha u hora; ini/fin: donde cae la parte que se esta escribiendo */
void wl_fecha_texto(int tipo, const int f[5], struct wb *b, int parte, int *ini, int *fin)
{
    int k = 0;
#define PARTE(v, n, vac) do { if (k == parte && ini) *ini = (int)b->len; dos(b, (v), (n), (vac)); if (k == parte && fin) *fin = (int)b->len; k++; } while (0)
    if (tipo == 1 || tipo == 3) { PARTE(f[2], 2, "dd"); wb_addc(b, '/'); PARTE(f[1], 2, "mm"); wb_addc(b, '/'); PARTE(f[0], 4, "aaaa"); }
    if (tipo == 3) wb_add(b, ", ");
    if (tipo == 2 || tipo == 3) { PARTE(f[3], 2, "--"); wb_addc(b, ':'); PARTE(f[4], 2, "--"); }
    if (tipo == 4) { if (k == parte && ini) *ini = (int)b->len; wb_add(b, f[1] >= 1 && f[1] <= 12 ? MESES[f[1] - 1] : "---------"); if (k == parte && fin) *fin = (int)b->len; k++; wb_add(b, " de "); PARTE(f[0], 4, "----"); }
    if (tipo == 5) { wb_add(b, "Semana "); PARTE(f[1], 2, "--"); wb_add(b, ", "); PARTE(f[0], 4, "----"); }
#undef PARTE
}
static int fecha_ancho(int tipo, const struct wstyle *s) { static const char *const M[] = { "", "00/00/0000", "00:00", "00/00/0000, 00:00", "septiembre de 0000", "Semana 00, 0000" }; const char *t = M[tipo]; return textw(s, t, wu_strlen(t)) + 24; }
static void icono_fecha(struct wpt *P, int x, int y, int reloj, uint32_t c)
{
    if (reloj) { rrect(P, x, y, 13, 13, 6, c); rrect(P, x + 1, y + 1, 11, 11, 5, 0xFF000000u | P->bg); fillr(P, x + 6, y + 3, 1, 4, c); fillr(P, x + 6, y + 6, 4, 1, c); return; }
    fillr(P, x, y + 2, 12, 11, c); fillr(P, x + 1, y + 5, 10, 7, 0xFFFFFFFFu); fillr(P, x + 2, y, 2, 2, c); fillr(P, x + 8, y, 2, 2, c); fillr(P, x + 7, y + 8, 3, 3, c);
}
static void pinta_fecha(struct wpt *P, struct wbox *b, int cx, int cy, int cw, int ch, int tipo, uint32_t col, int alpha)
{
    struct wnode *n = b->node; const struct wstyle *s = b->st; struct wb t = {0}; int f[5], a = 0, z = 0, foco = P->L->focus == n, asc, dsc; txt_metrics(s, &asc, &dsc);
    wl_fecha_lee(wl_ctl_text(n), tipo, f); if (foco && P->L->fecha_n == n) for (int i = 0; i < 5; i++) if (P->L->fecha[i] >= 0) f[i] = P->L->fecha[i];
    wl_fecha_texto(tipo, f, &t, foco ? P->L->fecha_parte : -1, &a, &z);
    int ty = cy + (ch - (asc + dsc)) / 2 + asc; struct wpt Q = *P; clip_isect(&Q, cx, cy, cw, ch);
    if (z > a) fillr(&Q, cx + textw(s, t.p, (uint32_t)a), ty - asc, textw(s, t.p + a, (uint32_t)(z - a)), asc + dsc, mul_alpha(0xFF1E90FFu, alpha));
    wf_draw(cx, ty, t.p, t.len, s->font_px, col & 0xFFFFFF, fontfl(s), alpha);
    if (z > a) wf_draw(cx + textw(s, t.p, (uint32_t)a), ty, t.p + a, (uint32_t)(z - a), s->font_px, 0xFFFFFF, fontfl(s), alpha);
    if (!s->sin_ap) icono_fecha(&Q, cx + cw - 15, cy + (ch - 13) / 2, tipo == 2, mul_alpha(col, alpha));
    clip_apply(P); wb_free(&t);
}
/* ------------------------------------------------------------ progreso y medidor */
static int milesimas(const char *v, int def) { int32_t q; const char *p = v; if (!v || !wc_numero(&p, &q)) return def; return q; }
static void pinta_barra(struct wpt *P, const struct wbox *b, int x, int y, int alpha)
{
    const struct wnode *n = b->node; int w = b->w, h = b->h, prog = n->tag == WT_PROGRESS, mx = milesimas(wd_attr(n, "max"), 1000), mn = prog ? 0 : milesimas(wd_attr(n, "min"), 0), v = milesimas(wd_attr(n, "value"), prog ? -1 : 0);
    if (mx <= mn) mx = mn + 1;
    { const struct wstyle *pb = wc_parte(P->L->css, b->st, PT_PROG), *pv = wc_parte(P->L->css, b->st, PT_PROG_V);   /* SOMA_990 */
      if (b->st->sin_ap && (pb || pv)) { int ix = x + b->bl + b->pl, iy = y + b->bt + b->pt, iw = w - b->bl - b->br - b->pl - b->pr, ih = h - b->bt - b->bb - b->pt - b->pb; if (pb) parte_pinta(P, pb, ix, iy, iw, ih, alpha);
          int q = (int)((int64_t)iw * wmax(0, wclamp(v, mn, mx) - mn) / (mx - mn)); if (pv) parte_pinta(P, pv, ix, iy, q, ih, alpha); else fillr(P, ix, iy, q, ih, mul_alpha(b->st->acento ? b->st->acento : 0xFF008000u, alpha)); return; } }
    if (b->st->sin_ap) { int q = wmax(0, wclamp(v, mn, mx) - mn); fillr(P, x + b->bl + b->pl, y + b->bt + b->pt, (int)((int64_t)(w - b->bl - b->br - b->pl - b->pr) * q / (mx - mn)), h - b->bt - b->bb - b->pt - b->pb, mul_alpha(b->st->acento ? b->st->acento : b->st->color, alpha)); return; }
    int bh = prog ? wmax(4, h * 45 / 100) : wmax(4, h * 45 / 100), by = y + (h - bh) / 2; uint32_t c = acento(b->st);
    rrect(P, x, by, w, bh, bh / 2, mul_alpha(0xFFB9B9B9u, alpha)); rrect(P, x + 1, by + 1, w - 2, bh - 2, (bh - 2) / 2, mul_alpha(0xFFEFEFEFu, alpha));
    if (prog && v < 0) { int t = (int)((web_now_ms() / 8) % (uint32_t)wmax(1, w * 2)), a = t < w ? t : 2 * w - t; int bw = w / 5; a = a * (w - bw) / wmax(1, w); rrect(P, x + a, by, bw, bh, bh / 2, mul_alpha(c, alpha)); return; }
    if (!prog) {
        int lo = milesimas(wd_attr(n, "low"), mn), hi = milesimas(wd_attr(n, "high"), mx), op = milesimas(wd_attr(n, "optimum"), (mn + mx) / 2), zo = v < lo ? 0 : v > hi ? 2 : 1, zn = op < lo ? 0 : op > hi ? 2 : 1, d = zo > zn ? zo - zn : zn - zo;
        c = d == 0 ? 0xFF107C10u : d == 1 ? 0xFFFFB900u : 0xFFD83B01u;
    }
    int fw = (int)((int64_t)w * (wclamp(v, mn, mx) - mn) / (mx - mn)); if (fw <= 0) return;
    struct wpt Q = *P; clip_isect(&Q, x, by, fw, bh); clip_apply(&Q); rrect(&Q, x, by, w, bh, bh / 2, mul_alpha(c, alpha)); clip_apply(P);
}
/* SOMA_990: una parte con su fondo, su borde y su sombra */
static void parte_pinta(struct wpt *P, const struct wstyle *s, int x, int y, int w, int h, int alpha)
{
    if (w <= 0 || h <= 0 || s->display == D_NONE || s->visibility) return;
    static struct wbox B; memset(&B, 0, sizeof B); B.st = s; B.w = w; B.h = h; B.bt = s->border_w[0]; B.br = s->border_w[1]; B.bb = s->border_w[2]; B.bl = s->border_w[3]; if (s->opacity < 255) alpha = alpha * s->opacity / 255;
    const int g[4] = { B.bt, B.br, B.bb, B.bl }; if (s->som) pinta_sombras(P, s, x, y, w, h, g, 0, alpha);
    pinta_fondo(P, &B, x, y, w, h, alpha); if (s->som) pinta_sombras(P, s, x, y, w, h, g, 1, alpha);
    draw_border(P, x, y, w, h, &B, alpha);
}
static int parte_lado(const struct wstyle *s, const struct wlen *l, int def, int rel, int alto) { int v = l->kind == LK_VAL ? lenv(l, rel, def) : def; if (l->kind == LK_VAL && !s->box_sizing) v += alto ? s->border_w[0] + s->border_w[2] : s->border_w[1] + s->border_w[3]; return v; }
/* lo que mide de ancho el boton de un deslizador */
int wl_rango_boton(const struct wlay *L, const struct wnode *n) { const struct wstyle *t = wc_parte(L->css, n->st, PT_BOTON); return t && (t->sin_ap || n->st->sin_ap) ? parte_lado(t, &t->width, n->st->sin_ap && !t->sin_ap ? 16 : 0, 0, 0) : 16; }
static void pinta_rango(struct wpt *P, const struct wbox *b, int cx, int cy, int cw, int ch, int dis, int alpha)
{
    const struct wnode *n = b->node; int lo = milesimas(wd_attr(n, "min"), 0), hi = milesimas(wd_attr(n, "max"), 100000), v = milesimas(n->value ? n->value : wd_attr(n, "value"), (int)(((int64_t)lo + hi) / 2)); if (hi <= lo) hi = lo + 1;
    const struct wstyle *t = wc_parte(P->L->css, b->st, PT_BOTON), *k = wc_parte(P->L->css, b->st, PT_CARRIL); int suyo = b->st->sin_ap, tw = wl_rango_boton(P->L, n);
    uint32_t c = dis ? 0xFFCBCBCBu : acento(b->st); int kx = cx + tw / 2 + (int)((int64_t)(cw - tw) * (wclamp(v, lo, hi) - lo) / (hi - lo)), my = cy + ch / 2;
    if (!suyo) {
        rrect(P, cx, my - 4, cw, 8, 4, mul_alpha(0xFFB2B2B2u, alpha)); rrect(P, cx + 1, my - 3, cw - 2, 6, 3, mul_alpha(0xFFEFEFEFu, alpha));
        rrect(P, cx, my - 4, kx - cx + 4, 8, 4, mul_alpha(c, alpha));
        if (!t || !t->sin_ap) { rrect(P, kx - 8, my - 8, 16, 16, 8, mul_alpha(c, alpha)); return; }
    }
    int th = t && (t->sin_ap || suyo) ? parte_lado(t, &t->height, t->sin_ap ? 0 : 16, 0, 1) : 16, kh = suyo && k && k->height.kind == LK_VAL ? parte_lado(k, &k->height, 0, ch, 1) : 0, ty = my - th / 2;
    if (kh) { int ky = my - kh / 2; parte_pinta(P, k, cx, ky, cw, kh, alpha); ty = ky + k->border_w[0] + (t && t->margin[0].kind == LK_VAL ? t->margin[0].px : 0); }
    else if (suyo && k) parte_pinta(P, k, cx, my - th / 2, cw, th, alpha);
    if (t && (t->sin_ap || suyo)) parte_pinta(P, t, kx - tw / 2, ty, tw, th, alpha); else rrect(P, kx - 8, my - 8, 16, 16, 8, mul_alpha(c, alpha));
}
static void pinta_casilla(struct wpt *P, const struct wbox *b, int x, int y, int w, int h, int rad, int dis, int alpha)
{
    const struct wnode *n = b->node; int on = (n->flags & WNF_CHECKED) != 0, ind = !rad && (n->f2 & F2_MEDIAS), t = wmin(w, h); x += (w - t) / 2; y += (h - t) / 2;
    uint32_t c = dis ? 0xFFCDCDCDu : (on || ind) ? acento(b->st) : 0xFF767676u, f = dis && !(on || ind) ? 0xFFF8F8F8u : 0xFFFFFFFFu;
    if (rad) { rrect(P, x, y, t, t, t / 2, mul_alpha(c, alpha)); rrect(P, x + 1, y + 1, t - 2, t - 2, (t - 2) / 2, mul_alpha(f, alpha)); if (on) { int q = wmax(3, t * 7 / 13) | (t & 1); rrect(P, x + (t - q) / 2, y + (t - q) / 2, q, q, q / 2, mul_alpha(c, alpha)); } return; }
    rrect(P, x, y, t, t, wmax(2, t / 6), mul_alpha(c, alpha));
    if (ind) { fillr(P, x + t * 3 / 13, y + t / 2 - t / 13, t - 2 * (t * 3 / 13), wmax(2, t * 2 / 13), mul_alpha(0xFFFFFFFFu, alpha)); return; }
    if (!on) { rrect(P, x + 1, y + 1, t - 2, t - 2, wmax(1, t / 6 - 1), mul_alpha(f, alpha)); return; }
    int e = wmax(1, t / 13), g = e + 1; uint32_t w1 = mul_alpha(0xFFFFFFFFu, alpha);
    for (int i = 0; i <= 2 * e; i++) fillr(P, x + 3 * e + i, y + 6 * e + i, g, g, w1);
    for (int i = 0; i <= 4 * e; i++) fillr(P, x + 5 * e + i, y + 8 * e - i, g, g, w1);
}
static void pinta_area(struct wpt *P, struct wbox *b, int cx, int cy, int cw, int ch, const char *t, uint32_t tl, int sa, int sb, int ph, uint32_t tc, int fl, int tal, uint32_t col)
{
    struct wnode *n = b->node; const struct wstyle *s = b->st; const struct cmp_lin *l = campo_lineas(n, t, campo_ancho(b)); int lh = wmax(1, wc_line_px(s)), asc, dsc, v = campo_desp(b); txt_metrics(s, &asc, &dsc); (void)tl;
    struct wpt Q = *P; clip_isect(&Q, cx, cy - b->pt, cw, ch + b->pt + b->pb);
    for (int k = v / lh; k < l->c && k * lh - v < ch + b->pb; k++) {
        int a = l->ini[k], z = campo_fin(l, t, k), y = cy + k * lh - v, i2 = wmax(a, sa), f2 = wmin(z, sb), salto = sb > z && k + 1 < l->c;
        if (sb > sa && sa <= z && sb >= a && (f2 > i2 || salto)) { int xa = textw(s, t + a, (uint32_t)(i2 - a)), xb = f2 > i2 ? textw(s, t + a, (uint32_t)(f2 - a)) : xa; if (salto && t[z] == '\n') xb += wmax(4, s->font_px / 3); fillr(&Q, cx + xa, y, xb - xa, lh, SEL_FONDO_CAMPO); }
        if (z > a) wf_draw(cx, y + asc, t + a, (uint32_t)(z - a), s->font_px, tc & 0xFFFFFF, fl, tal);
    }
    if (P->L->focus == n && P->L->caret_on) { int c = ph ? 0 : wclamp(n->sel, 0, (int)l->len), k = campo_linea_de(l, c); fillr(&Q, cx + textw(s, t + l->ini[k], (uint32_t)(c - l->ini[k])), cy + k * lh - v + 1, 1, lh - 2, b->st->caret_hay ? b->st->caret_c : col); }
    barra_desp(&Q, cx + cw + b->pr, cy, ch, l->c * lh, v, tal);
    clip_apply(P);
    if (!s->sin_ap && b->w > 24 && b->h > 24 && s->resize != 1) for (int i = 0; i < 3; i++) for (int j = 0; j <= i * 2 + 2; j++) if (i != 1 || 1) { int q = 3 + i * 3; if (j < q) fillr(P, cx + cw + b->pr - 2 - j, cy + ch + b->pb - 2 - (q - j), 1, 1, 0xFF9A9A9Au); }
}
