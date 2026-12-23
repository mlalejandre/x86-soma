/* SOMA_1023_ELEMENTOS: lo que se puede pulsar o rellenar de lo que se ve en la pagina, para quien la maneja sin ojos (el modelo de
 * lenguaje de SOMA en los modos asistido y autonomo del navegador, SOMA_1023).
 *
 * Se saca del arbol y de la maquetacion del motor, no con JavaScript de la pagina: una web puede cambiar querySelectorAll o
 * getBoundingClientRect, pero no lo que el motor pinta ni donde cae un clic. Solo sale lo que de verdad recibiria el clic: a cada
 * candidato se le pregunta a wl_hit en su centro, como al raton.
 *
 * Formato (texto, una linea por cosa, campos separados por tabulador; sin tabuladores ni saltos dentro de un campo):
 *   P <sx> <sy> <vw> <vh> <alto del documento>
 *   <tipo> <marcas> <x> <y> <w> <h> <nombre> <valor> <destino> <opciones>
 * x, y: en la vista (0,0 = esquina de lo que se ve), ya recortado a lo visible. Tipos: a enlace, b boton, e boton que envia un
 * formulario, t campo de texto, c contrasena, k casilla, r opcion de radio, s lista desplegable, m texto largo o zona editable,
 * f elegir archivo, o otra cosa que se pulsa. Marcas: EL_* (web_page.h). El valor de una contrasena no sale nunca. */
#define EL_MAX 200
#define EL_NOMBRE 96
struct el_form { const struct wnode *f; int fl; };
struct el_ctx { struct wb *o; uint32_t max; int n; struct el_form fo[15]; int nfo; const struct wnode *eti[96]; int neti; };   /* eti: los <label for> de la pagina que se esta mirando */

static int el_tiene(const char *s, const char *const *lista) { if (!s || !*s) return 0; for (; *lista; lista++) if (wu_findi(s, *lista)) return 1; return 0; }
/* lo delicado de un campo: EL_F_CLAVE, EL_F_PAGO, EL_F_DATOS */
static int el_campo_riesgo(const struct wnode *n)
{
    if (n->type != WN_ELEM || (n->tag != WT_INPUT && n->tag != WT_TEXTAREA && n->tag != WT_SELECT)) return 0;
    const char *t = wd_attr(n, "type"), *ac = wd_attr(n, "autocomplete"), *nm = wd_attr(n, "name"), *id = wd_attr(n, "id"), *ph = wd_attr(n, "placeholder");
    static const char *const PAGO[] = { "card", "tarjeta", "cvv", "cvc", "ccnum", "iban", "expir", "caduc", 0 };
    static const char *const DATOS[] = { "email", "e-mail", "correo", "phone", "telef", "movil", "dni", "nif", "passport", "pasaporte", "address", "direcc", "apellid", "surname",
                                         "lastname", "last-name", "last_name", "family-name", "given-name", "firstname", "first-name", "first_name", "postal", "zip", "birth", "nacim", "bday", 0 };
    int r = 0;
    if (t && wu_strieq(t, "hidden")) return 0;
    if ((t && wu_strieq(t, "password")) || (ac && wu_findi(ac, "password"))) r |= EL_F_CLAVE;
    if ((ac && wu_startsi(ac, "cc-")) || el_tiene(ac, PAGO) || el_tiene(nm, PAGO) || el_tiene(id, PAGO) || el_tiene(ph, PAGO)) r |= EL_F_PAGO;
    if ((t && (wu_strieq(t, "email") || wu_strieq(t, "tel"))) || el_tiene(ac, DATOS) || el_tiene(nm, DATOS) || el_tiene(id, DATOS)) r |= EL_F_DATOS;
    return r;
}
static const struct wnode *el_form_de(const struct wnode *n) { for (n = n->parent; n; n = n->parent) if (n->type == WN_ELEM && n->tag == WT_FORM) return n; return 0; }
static int el_form_riesgo(struct el_ctx *c, const struct wnode *n)
{
    const struct wnode *f = el_form_de(n); if (!f) return el_campo_riesgo(n);
    for (int i = 0; i < c->nfo; i++) if (c->fo[i].f == f) return c->fo[i].fl;
    int fl = 0, g = 0;
    for (struct wnode *q = f->first; q && g < 4000; q = wd_walk_next(q, f), g++) fl |= el_campo_riesgo(q);
    if (c->nfo < 15) { c->fo[c->nfo].f = f; c->fo[c->nfo].fl = fl; c->nfo++; }
    return fl;
}
static int el_form_num(const struct el_ctx *c, const struct wnode *n) { const struct wnode *f = el_form_de(n); for (int i = 0; f && i < c->nfo; i++) if (c->fo[i].f == f) return i + 1; return 0; }
/* n esta en un aviso de cookies: lo dice el id o la clase de lo que lo envuelve o, si no, su texto cuando es corto (un aviso, no la pagina) */
static int el_en_galletas(const struct wnode *n)
{
    static const char *const G[] = { "cookie", "consent", "gdpr", "didomi", "onetrust", "cybotcookie", "qc-cmp", "sp_message", 0 };
    int g = 0, largo = 0;
    for (const struct wnode *p = n; p && g < 14; p = p->parent, g++) {
        if (p->type != WN_ELEM || p->tag == WT_BODY || p->tag == WT_HTML) { if (wd_is_shadow_root(p)) continue; break; }
        if (el_tiene(wd_attr(p, "id"), G) || el_tiene(wd_attr(p, "class"), G) || el_tiene(wd_attr(p, "aria-label"), G)) return 1;
        if (g < 1 || largo) continue;
        /* "Usamos cookies..." escrito, no un enlace a la politica de cookies: ese esta al pie de cualquier pagina */
        int si = 0, k = 0; uint32_t l = 0;
        for (struct wnode *q = p->first; q && k < 800 && l < 1800; q = wd_walk_next(q, p), k++) {
            if (q->type != WN_TEXT || !q->name) continue;
            const struct wnode *e = q->parent; if (e && (e->tag == WT_SCRIPT || e->tag == WT_STYLE)) continue;
            l += q->tlen; if (si || !wu_findi(q->name, "cookie")) continue;
            while (e && e != p && e->tag != WT_A && e->tag != WT_BUTTON) e = e->parent;
            if (e == p) si = 1;
        }
        if (k >= 800 || l >= 1800) largo = 1;                                 /* ya es media pagina: por el texto no se sabe; por el nombre, aun si */
        else if (si) return 1;
    }
    return 0;
}
static int el_rol(const struct wnode *n)
{
    const char *r = wd_attr(n, "role"); if (!r || !*r) return 0;
    if (wu_strieq(r, "button") || wu_strieq(r, "tab") || wu_strieq(r, "menuitem") || wu_strieq(r, "option") || wu_strieq(r, "treeitem")) return 'b';
    if (wu_strieq(r, "link")) return 'a';
    if (wu_strieq(r, "checkbox") || wu_strieq(r, "switch") || wu_strieq(r, "menuitemcheckbox")) return 'k';
    if (wu_strieq(r, "radio") || wu_strieq(r, "menuitemradio")) return 'r';
    if (wu_strieq(r, "textbox") || wu_strieq(r, "searchbox") || wu_strieq(r, "combobox")) return 't';
    return 0;
}
/* que es este nodo para quien maneja la pagina; 0 = nada que se pulse por si mismo */
static int el_tipo(const struct wnode *n)
{
    if (n->type != WN_ELEM) return 0;
    switch (n->tag) {
    case WT_A: if (wd_attr(n, "href")) return 'a'; break;
    case WT_BUTTON: { const char *t = wd_attr(n, "type"); if (t && (wu_strieq(t, "button") || wu_strieq(t, "reset"))) return 'b'; return el_form_de(n) ? 'e' : 'b'; }
    case WT_INPUT: {
        const char *t = wd_attr(n, "type"); if (!t || !*t) return 't';
        if (wu_strieq(t, "hidden")) return 0;
        if (wu_strieq(t, "submit") || wu_strieq(t, "image")) return 'e';
        if (wu_strieq(t, "button") || wu_strieq(t, "reset")) return 'b';
        if (wu_strieq(t, "checkbox")) return 'k';
        if (wu_strieq(t, "radio")) return 'r';
        if (wu_strieq(t, "password")) return 'c';
        if (wu_strieq(t, "file")) return 'f';
        if (wu_strieq(t, "range") || wu_strieq(t, "color")) return 'o';
        return 't';
    }
    case WT_SELECT: return 's';
    case WT_TEXTAREA: return 'm';
    case WT_SUMMARY: return 'b';
    default: break;
    }
    { const char *ce = wd_attr(n, "contenteditable"); if (ce && !wu_strieq(ce, "false")) { const char *pe = n->parent && n->parent->type == WN_ELEM ? wd_attr(n->parent, "contenteditable") : 0; if (!pe || wu_strieq(pe, "false")) return 'm'; } }
    { int r = el_rol(n); if (r) return r; }
    if (wd_attr(n, "onclick")) return 'o';
    return 0;
}
/* algo que solo tiene "cursor: pointer": cuenta el de mas afuera, y solo si no esta dentro de otra cosa que ya se pulsa */
static int el_solo_puntero(const struct wnode *n)
{
    if (n->type != WN_ELEM || !n->st || !n->st->pointer || n->tag == WT_LABEL || n->tag == WT_HTML || n->tag == WT_BODY) return 0;
    const struct wnode *p = n->parent; if (wd_is_shadow_root(p)) p = p->parent;
    if (p && p->type == WN_ELEM && p->st && p->st->pointer && p->tag != WT_HTML && p->tag != WT_BODY) return 0;
    for (; p; p = p->parent) if (el_tipo(p)) return 0;
    return 1;
}
static int el_dentro(const struct wnode *h, const struct wnode *n)
{
    for (int g = 0; h && g < 400; h = h->parent, g++) if (h == n) return 1;
    return 0;
}
/* anade texto a un campo: sin controles, espacios seguidos en uno, como mucho max bytes sin partir una letra */
static void el_pon(struct wb *o, uint32_t l0, const char *s, uint32_t n, uint32_t max)
{
    for (uint32_t i = 0; s && i < n && s[i]; ) {
        unsigned char ch = (unsigned char)s[i]; uint32_t k = ch < 0x80 ? 1 : ch >= 0xF0 ? 4 : ch >= 0xE0 ? 3 : ch >= 0xC0 ? 2 : 1;
        if (i + k > n) break;
        if (ch < 0x21 || ch == 0x7F || (ch >= 0x80 && ch < 0xC0)) { if (o->len > l0 && o->p[o->len - 1] != ' ') wb_addc(o, ' '); i++; continue; }
        if (ch == 0xC2 && (unsigned char)s[i + 1] == 0xA0) { if (o->len > l0 && o->p[o->len - 1] != ' ') wb_addc(o, ' '); i += 2; continue; }   /* espacio duro */
        if (o->len - l0 + k > max) break;
        { uint32_t j = 1; while (j < k && ((unsigned char)s[i + j] & 0xC0) == 0x80) j++; if (j < k) { i += j; continue; } }                    /* UTF-8 roto: fuera */
        wb_addn(o, s + i, k); i += k;
    }
}
static void el_recorta(struct wb *o, uint32_t l0) { while (o->len > l0 && o->p[o->len - 1] == ' ') o->p[--o->len] = 0; }
/* el texto que se lee dentro de n (sin lo escondido), hasta max bytes */
static void el_texto(struct wb *o, uint32_t l0, const struct wnode *n, uint32_t max)
{
    int g = 0;
    for (struct wnode *q = n->first ? n->first : (n->shadow ? n->shadow->first : 0); q && g < 600 && o->len - l0 < max; q = wd_walk_next(q, n), g++) {
        if (q->type != WN_TEXT || !q->name) continue;
        const struct wnode *e = q->parent; if (e && e->type == WN_ELEM && (e->tag == WT_SCRIPT || e->tag == WT_STYLE || (e->st && (e->st->display == D_NONE || e->st->visibility)))) continue;
        if (o->len > l0 && o->p[o->len - 1] != ' ') wb_addc(o, ' ');
        el_pon(o, l0, q->name, q->tlen, max);
    }
    el_recorta(o, l0);
}
static const struct wnode *el_etiqueta(const struct wnode *n) { for (const struct wnode *p = n->parent; p; p = p->parent) if (p->type == WN_ELEM && p->tag == WT_LABEL) return p; return 0; }
static const struct wnode *el_etiqueta_de(const struct el_ctx *c, const struct wnode *n)   /* la que lo envuelve o la que lo nombra con for */
{
    const struct wnode *l = el_etiqueta(n); const char *id = l ? 0 : wd_attr(n, "id");
    for (int i = 0; id && *id && !l && i < c->neti; i++) { const char *f = wd_attr(c->eti[i], "for"); if (f && wu_streq(f, id)) l = c->eti[i]; }
    return l;
}
static void el_nombre(const struct el_ctx *c, struct wb *o, const struct wnode *n, int tipo)
{
    uint32_t l0 = o->len; const char *v;
    if ((v = wd_attr(n, "aria-label")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
    if (o->len == l0 && n->tag == WT_INPUT) {
        if (tipo == 'e' || tipo == 'b') { v = n->value ? n->value : wd_attr(n, "value"); if (v && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE); else if (tipo == 'e') el_pon(o, l0, "Enviar", 6, EL_NOMBRE); }
    }
    if (o->len == l0 && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT)) {
        const struct wnode *l = el_etiqueta_de(c, n); if (l) el_texto(o, l0, l, EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "placeholder")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "title")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "name")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
    } else if (o->len == l0) {
        el_texto(o, l0, n, EL_NOMBRE);
        if (o->len == l0) {                                                   /* <mi-boton>Aceptar</mi-boton>: el texto esta fuera de la sombra, en su <slot> */
            const struct wnode *r = n; while (r && !wd_is_shadow_root(r)) r = r->parent;
            int hay = 0, g = 0; for (struct wnode *q = n->first; r && q && g < 100 && !hay; q = wd_walk_next(q, n), g++) hay = q->type == WN_ELEM && q->name && wu_strieq(q->name, "slot");
            for (const struct wnode *q = hay ? r->parent->first : 0; q && o->len - l0 < EL_NOMBRE; q = q->next) { if (q->type == WN_TEXT && q->name) el_pon(o, l0, q->name, q->tlen, EL_NOMBRE); else if (q->type == WN_ELEM && !wd_attr(q, "slot")) el_texto(o, l0, q, EL_NOMBRE); }
            el_recorta(o, l0);
        }
        if (o->len == l0) { int g = 0; for (struct wnode *q = n->first; q && g < 200 && o->len == l0; q = wd_walk_next(q, n), g++) if (q->type == WN_ELEM && ((v = wd_attr(q, "alt")) || (v = wd_attr(q, "aria-label")) || (v = wd_attr(q, "title"))) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE); }
        if (o->len == l0 && (v = wd_attr(n, "title")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
    }
    el_recorta(o, l0);
}
static const char *el_opcion_texto(const struct wnode *o) { const char *l = wd_attr(o, "label"); if (l && *l) return l; for (const struct wnode *t = o->first; t; t = t->next) if (t->type == WN_TEXT && t->name) return t->name; return ""; }
static void el_opciones(struct wb *o, const struct wnode *sel)
{
    int k = 0, g = 0;
    for (struct wnode *q = sel->first; q && g < 3000 && k < 24; q = wd_walk_next(q, sel), g++) {
        if (q->type != WN_ELEM || q->tag != WT_OPTION) continue;
        if (k++) wb_addc(o, '|');
        uint32_t l0 = o->len; const char *t = el_opcion_texto(q); el_pon(o, l0, t, wu_strlen(t), 40); el_recorta(o, l0);
        for (uint32_t i = l0; i < o->len; i++) if (o->p[i] == '|') o->p[i] = '/';
    }
}
static int el_marco_galletas(const struct wnode *n) { const char *t = wd_attr(n, "title"), *s = wd_attr(n, "src"); static const char *const G[] = { "cookie", "consent", "privacy-mgmt", "sp_message", 0 }; return el_tiene(t, G) || el_tiene(s, G); }   /* el aviso va en un marco de otro sitio */
static void el_etiquetas(struct el_ctx *c, struct wpage *p) { int g = 0; c->neti = 0; for (struct wnode *n = p->doc->root; n && g < 60000 && c->neti < 96; n = wd_walk_next(n, 0), g++) if (n->type == WN_ELEM && n->tag == WT_LABEL && wd_attr(n, "for")) c->eti[c->neti++] = n; }
static void el_pagina(struct el_ctx *c, struct wpage *p, int ox, int oy, int c0x, int c0y, int c1x, int c1y, int prof, int gal)
{
    if (!p || !p->doc || !p->doc->root || !p->lay || p->lay_busy || p->dead) return;
    int g = 0; p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy;
    el_etiquetas(c, p);
    for (struct wnode *n = p->doc->root; n && g < 60000 && c->n < EL_MAX && c->o->len < c->max; n = wd_walk_next(n, 0), g++) {
        if (n->type != WN_ELEM || !n->st || n->st->display == D_NONE) continue;
        int marco = n->tag == WT_IFRAME && prof < 2;
        int tipo = marco ? 0 : el_tipo(n); if (!tipo && !marco && el_solo_puntero(n)) tipo = 'o';
        if (!tipo && !marco) continue;
        if (n->st->visibility || wl_inerte(p->doc, n)) continue;
        struct wlcaja k; const struct wnode *zona = n; int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        for (int v = 0; v < 2; v++) {
            if (v) {                                                         /* la casilla de verdad escondida y su <label> dibujado */
                zona = (tipo == 'k' || tipo == 'r') ? el_etiqueta_de(c, n) : 0; if (!zona) break;
            }
            if (!wl_caja(p->lay, (struct wnode *)zona, p->sx, p->sy, &k)) continue;
            x0 = k.x + ox; y0 = k.y + oy; x1 = x0 + k.w; y1 = y0 + k.h;
            if (x0 < c0x) x0 = c0x;
            if (y0 < c0y) y0 = c0y;
            if (x1 > c1x) x1 = c1x;
            if (y1 > c1y) y1 = c1y;
            if (x1 - x0 >= 2 && y1 - y0 >= 2) break;
        }
        if (!zona || x1 - x0 < 2 || y1 - y0 < 2) continue;
        if (marco) {
            struct wpage *h = marco_de(n); if (!h || !h->lay || h->lay_busy) continue;
            int fx = k.x + ox + k.bl + k.pl, fy = k.y + oy + k.bt + k.pt, fw = k.w - k.bl - k.br - k.pl - k.pr, fh = k.h - k.bt - k.bb - k.pt - k.pb;
            int a0 = fx > c0x ? fx : c0x, b0 = fy > c0y ? fy : c0y, a1 = fx + fw < c1x ? fx + fw : c1x, b1 = fy + fh < c1y ? fy + fh : c1y;
            if (a1 - a0 > 2 && b1 - b0 > 2) { el_pagina(c, h, fx, fy, a0, b0, a1, b1, prof + 1, gal || el_en_galletas(n) || el_marco_galletas(n)); el_etiquetas(c, p); }
            continue;
        }
        /* lo recibiria el clic? en el centro de lo que se ve y, si no, cerca de su esquina (un enlace de dos renglones) */
        int px[3] = { (x0 + x1) / 2, x0 + ((x1 - x0) > 16 ? 8 : (x1 - x0) / 2), (x0 + x1) / 2 }, py[3] = { (y0 + y1) / 2, (y0 + y1) / 2, y0 + ((y1 - y0) > 12 ? 6 : (y1 - y0) / 2) }, cual = -1;
        for (int i = 0; i < 3 && cual < 0; i++) {
            struct wnode *h = wl_hit(p->lay, px[i] - ox + p->sx, py[i] - oy + p->sy, 0, 0);
            while (h && wd_is_shadow_root(h)) h = h->parent;
            for (const struct wnode *q = h; q && cual < 0; q = wc_padre(q)) if (q == n || q == zona) cual = i;
            if (cual < 0 && h && (tipo == 'k' || tipo == 'r')) { const struct wnode *l = el_etiqueta_de(c, n); if (l && el_dentro(h, l)) cual = i; }
        }
        if (cual < 0) continue;
        int fl = el_form_riesgo(c, n) | (prof ? EL_F_MARCO : 0);
        if (n->flags & WNF_CHECKED) fl |= EL_F_MARCADO;
        { const char *ad = wd_attr(n, "aria-disabled"), *ac = wd_attr(n, "aria-checked"); if ((n->flags & WNF_DISABLED) || wd_attr(n, "disabled") || (ad && wu_strieq(ad, "true"))) fl |= EL_F_QUIETO; if (ac && wu_strieq(ac, "true")) fl |= EL_F_MARCADO; }
        if (tipo == 'a' && wd_attr(n, "download")) fl |= EL_F_BAJA;
        if (p->focus == n || (p->doc->focus == n)) fl |= EL_F_FOCO;
        { const char *tg = wd_attr(n, "target"); if (tg && wu_strieq(tg, "_blank")) fl |= EL_F_NUEVA; }
        if (wd_attr(n, "required")) fl |= EL_F_PIDE;
        fl |= el_form_num(c, n) << 12;
        if ((tipo == 'b' || tipo == 'e' || tipo == 'a' || tipo == 'o') && (gal || el_en_galletas(n))) fl |= EL_F_GALLETAS;
        const char *val = (tipo == 't' || tipo == 'm' || tipo == 's' || tipo == 'c') && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT) ? wl_ctl_text(n) : 0;
        if (tipo == 'c') { if (val && *val) fl |= EL_F_LLENO; val = 0; }                 /* una contrasena no sale de aqui */
        struct wb *o = c->o; uint32_t l0;
        wb_addc(o, (char)tipo); wb_addc(o, '\t'); wb_addint(o, fl); wb_addc(o, '\t'); wb_addint(o, px[cual]); wb_addc(o, '\t'); wb_addint(o, py[cual]); wb_addc(o, '\t');
        wb_addint(o, x1 - x0); wb_addc(o, '\t'); wb_addint(o, y1 - y0); wb_addc(o, '\t');
        el_nombre(c, o, n, tipo); wb_addc(o, '\t');
        l0 = o->len; if (val) el_pon(o, l0, val, wu_strlen(val), 80); el_recorta(o, l0); wb_addc(o, '\t');
        l0 = o->len; if (tipo == 'a') { const char *h = wd_attr(n, "href"); if (h) el_pon(o, l0, h, wu_strlen(h), 200); } el_recorta(o, l0); wb_addc(o, '\t');
        if (n->tag == WT_SELECT) el_opciones(o, n);
        wb_addc(o, '\n'); c->n++;
    }
}
/* lo que se puede pulsar de lo que se ve; devuelve los bytes escritos (texto, acabado en 0) */
int wp_elementos(struct wpage *p, char *out, uint32_t max)
{
    if (!out || max < 64) return 0;
    out[0] = 0;
    if (!p || !p->lay || p->lay_busy || !p->doc) return 0;
    ensure_layout(p);
    if (!p->lay || p->lay_busy) return 0;
    p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy;               /* lo fijo se busca donde esta ahora, no donde se pinto la ultima vez */
    struct wb b = { 0, 0, 0, 0 }; struct el_ctx c; memset(&c, 0, sizeof c); c.o = &b; c.max = max - 400;
    wb_addc(&b, 'P'); wb_addc(&b, '\t'); wb_addint(&b, p->sx); wb_addc(&b, '\t'); wb_addint(&b, p->sy); wb_addc(&b, '\t'); wb_addint(&b, p->vw); wb_addc(&b, '\t'); wb_addint(&b, p->vh); wb_addc(&b, '\t'); wb_addint(&b, p->lay->doc_h); wb_addc(&b, '\n');
    el_pagina(&c, p, 0, 0, 0, 0, p->vw, p->vh, 0, 0);
    uint32_t n = b.len; if (n > max - 1) { n = max - 1; while (n && b.p[n - 1] != '\n') n--; }   /* nunca media linea */
    if (n && b.p) memcpy(out, b.p, n);
    out[n] = 0; wb_free(&b);
    return (int)n;
}
