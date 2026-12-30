/* SOMA_1023_ELEMENTOS: lo que se puede pulsar o rellenar de lo que se ve en la pagina, para quien la maneja sin ojos (el modelo de
 * lenguaje de SOMA en los modos asistido y autonomo del navegador, SOMA_1023).
 *
 * Se saca del arbol y de la maquetacion del motor, no con JavaScript de la pagina: una web puede cambiar querySelectorAll o
 * getBoundingClientRect, pero no lo que el motor pinta ni donde cae un clic. Solo sale lo que de verdad recibiria el clic: a cada
 * candidato se le pregunta a wl_hit en su centro, como al raton.
 *
 * Formato (texto, una linea por cosa, campos separados por tabulador; sin tabuladores ni saltos dentro de un campo):
 *   P <sx> <sy> <vw> <vh> <alto del documento> <lx> <ly> <lpos> <lmax> <ancho del documento> <ax> <ay> <apos> <amax>
 *   <tipo> <marcas> <x> <y> <w> <h> <nombre> <valor> <destino> <opciones> <donde>
 * SOMA_1091_MENUS: a*: lo mismo de una caja que se desplaza a lo ancho. "#menu" en opciones: al pasar el raton por encima se abre algo.
 * SOMA_1090_NAVEGA: l*: la caja grande con desplazamiento propio (una lista de resultados, un dialogo): un punto suyo, por donde va y hasta
 * donde llega; ceros si no hay. donde: de que ficha, fila o mes es una cosa que se llama igual que otra ("Ver oferta" -> el producto).
 *   i: SOMA_1121_GUARDA: una foto, un video o un sonido, al final de la lista (web_guarda.inc): no se pulsa, se guarda; valor: lo que mide; destino: su direccion.
 *   x <texto>: lo que se lee dentro de un marco (<iframe>): un widget de reservas, un mapa. El texto de la pagina no lo trae.
 * opciones, en un campo que no es una lista: "#date", "#time"... o "#range min max paso": como se rellena.
 * x, y: en la vista (0,0 = esquina de lo que se ve), ya recortado a lo visible. Tipos: a enlace, b boton, e boton que envia un
 * formulario, t campo de texto, c contrasena, k casilla, r opcion de radio, s lista desplegable, m texto largo o zona editable,
 * f elegir archivo, o otra cosa que se pulsa. Marcas: EL_* (web_page.h). El valor de una contrasena no sale nunca. */
#define EL_MAX 200
#define EL_NOMBRE 96
struct el_form { const struct wnode *f; int fl; };
struct el_ctx { struct wb *o; uint32_t max; int n; struct el_form fo[15]; int nfo; const struct wnode *eti[96]; int neti; int ntm; struct wpage *p; int nab; };   /* eti: los <label for> de la pagina que se esta mirando */

static int el_tiene(const char *s, const char *const *lista) { if (!s || !*s) return 0; for (; *lista; lista++) if (wu_findi(s, *lista)) return 1; return 0; }
/* SOMA_1090_NAVEGA: "card" es tambien una ficha de la pagina ("origin-card-input", "giftcard-search"): solo es la tarjeta de pagar si va sola o con
 * algo que lo diga. Lo que no quede claro sigue contando como pago */
static int el_tarjeta(const char *s)
{
    static const char *const CON[] = { "num", "credit", "debit", "holder", "cvv", "cvc", "csc", "exp", "pan", "pay", "sec", "code", "name", "owner", "bank", "digit", "month", "year", "valid", "cc", "no.", "_no", "-no", "titular", 0 };
    if (!s || !wu_findi(s, "card")) return 0;
    return wu_strlen(s) <= 6 || el_tiene(s, CON);
}
/* lo delicado de un campo: EL_F_CLAVE, EL_F_PAGO, EL_F_DATOS */
static int el_campo_riesgo(const struct wnode *n)
{
    if (n->type != WN_ELEM || (n->tag != WT_INPUT && n->tag != WT_TEXTAREA && n->tag != WT_SELECT)) return 0;
    const char *t = wd_attr(n, "type"), *ac = wd_attr(n, "autocomplete"), *nm = wd_attr(n, "name"), *id = wd_attr(n, "id"), *ph = wd_attr(n, "placeholder");
    static const char *const PAGO[] = { "tarjeta", "cvv", "cvc", "ccnum", "iban", "expir", "caduc", 0 };
    static const char *const DATOS[] = { "email", "e-mail", "correo", "phone", "telef", "movil", "dni", "nif", "passport", "pasaporte", "address", "direcc", "apellid", "surname",
                                         "lastname", "last-name", "last_name", "family-name", "given-name", "firstname", "first-name", "first_name", "postal", "zip", "birth", "nacim", "bday", 0 };
    int r = 0;
    if (t && wu_strieq(t, "hidden")) return 0;
    if (el_tarjeta(nm) || el_tarjeta(id) || el_tarjeta(ph) || el_tarjeta(ac)) r |= EL_F_PAGO;
    if ((t && wu_strieq(t, "password")) || (ac && wu_findi(ac, "password"))) r |= EL_F_CLAVE;
    if ((ac && wu_startsi(ac, "cc-")) || el_tiene(ac, PAGO) || el_tiene(nm, PAGO) || el_tiene(id, PAGO) || el_tiene(ph, PAGO)) r |= EL_F_PAGO;
    if ((t && (wu_strieq(t, "email") || wu_strieq(t, "tel"))) || el_tiene(ac, DATOS) || el_tiene(nm, DATOS) || el_tiene(id, DATOS)) r |= EL_F_DATOS;
    return r;
}
static const struct wnode *el_form_de(const struct wnode *n) { for (n = n->parent; n; n = n->parent) if (n->type == WN_ELEM && n->tag == WT_FORM) return n; return 0; }
/* SOMA_1097_SEGURO: lo que pone en el rotulo, aunque por dentro se llame de otra forma. Aqui para que cuente en todo el formulario, tambien lo que no se ve */
static void el_nombre(const struct el_ctx *c, struct wb *o, const struct wnode *n, int tipo);
static int el_rotulo_riesgo(const struct el_ctx *c, const struct wnode *n)
{
    static const char *const PAGO[] = { "tarjeta", "card number", "credit card", "debit card", "cvv", "cvc", "caducidad", "expiry", "expiration", "iban", "cuenta bancaria", 0 }, *const NO[] = { "busc", "search", 0 };
    const char *t; if (n->type != WN_ELEM || n->tag != WT_INPUT || ((t = wd_attr(n, "type")) && !wu_strieq(t, "text") && !wu_strieq(t, "tel") && !wu_strieq(t, "number"))) return 0;
    struct wb b = { 0, 0, 0, 0 }; el_nombre(c, &b, n, 't'); int r = b.p && el_tiene(b.p, PAGO) && !el_tiene(b.p, NO) ? EL_F_PAGO : 0; wb_free(&b); return r;
}
static int el_form_riesgo(struct el_ctx *c, const struct wnode *n)
{
    const struct wnode *f = el_form_de(n); if (!f) return el_campo_riesgo(n) | el_rotulo_riesgo(c, n);
    for (int i = 0; i < c->nfo; i++) if (c->fo[i].f == f) return c->fo[i].fl;
    int fl = 0, g = 0;
    for (struct wnode *q = f->first; q && g < 4000; q = wd_walk_next(q, f), g++) fl |= el_campo_riesgo(q) | el_rotulo_riesgo(c, q);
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
        int si = 0, k = 0; uint32_t l = 0; const char *ro = wd_attr(p, "role"), *mo = wd_attr(p, "aria-modal");
        int dia = (ro && (wu_strieq(ro, "dialog") || wu_strieq(ro, "alertdialog"))) || (mo && wu_strieq(mo, "true")) || p->tag == WT_DIALOG || (p->st && p->st->position == P_FIXED);   /* SOMA_1099_REALES: un aviso legal largo sigue siendo el aviso */
        for (struct wnode *q = p->first; q && k < 800 && l < (dia ? 9000u : 1800u); q = wd_walk_next(q, p), k++) {
            if (q->type != WN_TEXT || !q->name) continue;
            const struct wnode *e = q->parent; if (e && (e->tag == WT_SCRIPT || e->tag == WT_STYLE)) continue;
            l += q->tlen; if (si || !wu_findi(q->name, "cookie")) continue;
            while (e && e != p && e->tag != WT_A && e->tag != WT_BUTTON) e = e->parent;
            if (e == p) si = 1;
        }
        if (k >= 800 || l >= (dia ? 9000u : 1800u)) largo = 1;                                 /* ya es media pagina: por el texto no se sabe; por el nombre, aun si */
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
    if (wu_strieq(r, "slider") || wu_strieq(r, "spinbutton")) return 'o';   /* SOMA_1096_CONTROLES */
    if (wu_strieq(r, "gridcell")) return 'g';                                /* SOMA_1090_NAVEGA: un dia del calendario (el_tipo mira si se pulsa) */
    if (wu_strieq(r, "textbox") || wu_strieq(r, "searchbox")) return 't';
    if (wu_strieq(r, "combobox") || wu_strieq(r, "listbox")) return wu_strieq(r, "combobox") ? 'b' : 0;   /* SOMA_1096_CONTROLES: ahi no se escribe (el <input role=combobox> es un campo por su etiqueta): se pulsa y sale la lista */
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
    { int r = el_rol(n); if (r == 'g') { int g = 0; const char *ah = wd_attr(n, "aria-hidden"); r = ah && wu_strieq(ah, "true") ? 0 : 'b';   /* SOMA_1099_REALES: escondido para quien no ve la pagina: un dia que ya paso */
        for (struct wnode *q = n->first; q && g < 60 && r; q = wd_walk_next(q, n), g++) if (el_tipo(q)) r = 0; } if (r) return r; }   /* con un boton dentro, se pulsa el boton */
    if (wd_attr(n, "onclick")) return 'o';
    return 0;
}
/* SOMA_1091_MENUS: dentro de n hay un menu escondido (con enlaces o botones) */
static int el_menu_dentro(const struct wnode *n)
{
    int g = 0;
    for (struct wnode *q = n->first; q && g < 160; q = wd_walk_next(q, n), g++) {
        if (q->type != WN_ELEM || !q->st || (q->st->display != D_NONE && !q->st->visibility)) continue;
        if (q->tag == WT_SCRIPT || q->tag == WT_STYLE) continue;
        int h = 0; for (struct wnode *r = q; r && h < 60; r = wd_walk_next(r, q), h++) if (r->type == WN_ELEM && r->tag != WT_INPUT && el_tipo(r)) return 1;      /* SOMA_1099_REALES: la casilla escondida de un filtro no es un menu */
    }
    return 0;
}
/* SOMA_1099_REALES: la miniatura que repite, escondida para quien no ve, el enlace del titulo de al lado (youtube.com: "true" en lugar del titulo) */
static int el_repetido(const struct wnode *n)
{
    const char *h = wd_attr(n, "aria-hidden"), *u = wd_attr(n, "href"); if (!h || !u || n->tag != WT_A || !wu_strieq(h, "true")) return 0;
    const struct wnode *p = n; for (int i = 0; i < 6 && p->parent && p->parent->type == WN_ELEM && p->parent->tag != WT_BODY; i++) p = p->parent;
    int g = 0; for (struct wnode *q = p->first; q && g < 600; q = wd_walk_next(q, p), g++) if (q != n && q->type == WN_ELEM && q->tag == WT_A && q->st && q->st->display != D_NONE && !wd_attr(q, "aria-hidden")) { const char *v = wd_attr(q, "href"); if (v && wu_streq(v, u)) return 1; }
    return 0;
}
/* SOMA_1099_REALES: los puntos de un carrusel: tres o mas iguales, seguidos y sin nombre. No dicen a donde llevan: no se cuentan (las flechas si) */
static int el_sin_nombre(const struct wnode *n)
{
    if (wd_attr(n, "aria-label") || wd_attr(n, "aria-labelledby") || wd_attr(n, "title") || wd_attr(n, "alt") || n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA || n->tag == WT_IMG || n->tag == WT_SVG) return 0;
    int g = 0; for (struct wnode *q = n->first; q && g < 40; q = wd_walk_next(q, n), g++) {
        if (q->type == WN_TEXT) { for (uint32_t i = 0; q->name && i < q->tlen; i++) if (!wu_isspace(q->name[i])) return 0; }
        else if (q->type == WN_ELEM && (q->tag == WT_IMG || q->tag == WT_SVG || wd_attr(q, "aria-label") || wd_attr(q, "title"))) return 0;
    }
    return 1;
}
static int el_puntitos(const struct wnode *n)
{
    if (!n->parent || !el_sin_nombre(n)) return 0;
    int k = 0, t = 0; for (const struct wnode *q = n->parent->first; q; q = q->next) if (q->type == WN_ELEM) { t++; k += q->tag == n->tag && el_sin_nombre(q); }
    return k >= 3 && k == t;
}
/* SOMA_1099_REALES: n solo envuelve cosas que ya salen por su cuenta: fuera de ellas no hay texto */
static int el_solo_envuelve(const struct wnode *n)
{
    int g = 0, hay = 0;
    for (struct wnode *q = n->first; q && g < 400; ) {
        g++; int salta = 0;
        if (q->type == WN_ELEM && (el_tipo(q) || (q->st && (q->st->display == D_NONE || q->st->visibility)))) { if (el_tipo(q) && q->st && q->st->display != D_NONE && !q->st->visibility) hay++; salta = 1; }
        if (q->type == WN_TEXT && q->name) for (uint32_t i = 0; i < q->tlen; i++) if (!wu_isspace(q->name[i])) return 0;
        if (!salta) { q = wd_walk_next(q, n); continue; }
        while (q && q != n && !q->next) q = q->parent;
        if (!q || q == n) break;
        q = q->next;
    }
    return hay;
}
static int el_campo_dentro(const struct wnode *n)              /* un campo que se ve: al pulsar en el ya se abre lo suyo */
{
    int g = 0; for (struct wnode *q = n->first; q && g < 200; q = wd_walk_next(q, n), g++) if (q->type == WN_ELEM && el_tipo(q) == 't' && q->st && q->st->display != D_NONE && !q->st->visibility) return 1;
    return 0;
}
static int el_en_label(const struct wnode *n) { int g = 0; for (n = n->parent; n && g < 12; n = n->parent, g++) if (n->type == WN_ELEM && n->tag == WT_LABEL) return 1; return 0; }
static int el_hijos(const struct wnode *n) { int k = 0; for (const struct wnode *q = n->first; q; q = q->next) k += q->type == WN_ELEM; return k; }
/* al pasar el raton por n se abre algo: lo dice su CSS (:hover) o su JavaScript */
static int el_abre(struct el_ctx *c, struct wnode *n)
{
    if (n->type != WN_ELEM || n->tag == WT_BODY || n->tag == WT_HTML || wd_is_shadow_root(n) || c->nab > 60 || !el_menu_dentro(n)) return 0;
    static const char *const E[] = { "mouseenter", "mouseover", "pointerenter", "pointerover", 0 };
    { struct wlcaja k; if (!wl_caja(c->p->lay, n, 0, 0, &k) || k.h > 160 || k.w / 8 * (k.h / 8) > c->p->vw / 8 * (c->p->vh / 8) / 6) return 0; }   /* SOMA_1099_REALES: la cabecera entera no es un menu */
    c->nab++; for (int i = 0; E[i] && c->p->js; i++) if (wjs_oye(c->p->js, n, E[i])) return 1;
    return c->p->css && wc_hover_affects(c->p->css, 0, n);
}
/* algo que solo escucha el clic desde JavaScript, sin decirlo con el cursor ni con un papel. Si envuelve a varias cosas que se pulsan, es que las cuenta */
static int el_oye_clic(struct el_ctx *c, struct wnode *n)
{
    if (n->type != WN_ELEM || n->tag == WT_BODY || n->tag == WT_HTML || n->tag == WT_LABEL || n->tag == WT_FORM || !c->p->js || !n->js || !wjs_oye(c->p->js, n, "click")) return 0;
    for (const struct wnode *p = n->parent; p; p = p->parent) if (p->type == WN_ELEM && el_tipo(p)) return 0;
    int g = 0, k = 0, t = 0; for (struct wnode *q = n->first; q && g < 400; q = wd_walk_next(q, n), g++) { if (q->type == WN_TEXT) { for (uint32_t i = 0; q->name && i < q->tlen && !t; i++) t = !wu_isspace(q->name[i]); } else if (el_tipo(q) && ++k > 2) return 0; }
    return t && g < 400;
}
/* algo que solo tiene "cursor: pointer": cuenta el de mas afuera, y solo si no esta dentro de otra cosa que ya se pulsa */
static int el_solo_puntero(const struct wnode *n)
{
    if (n->type != WN_ELEM || !n->st || !n->st->pointer || n->tag == WT_LABEL || n->tag == WT_HTML || n->tag == WT_BODY) return 0;
    { const char *ah = el_rol(n) == 'g' ? wd_attr(n, "aria-hidden") : 0; if (ah && wu_strieq(ah, "true")) return 0; }   /* SOMA_1099_REALES: un dia que ya paso */
    const struct wnode *p = wc_padre(n); while (p && p->type != WN_ELEM) p = wc_padre(p);      /* SOMA_1099_REALES: lo que va en la <slot> de un <a> es de ese <a> */
    if (p && p->type == WN_ELEM && p->st && p->st->pointer && p->tag != WT_HTML && p->tag != WT_BODY) return 0;
    for (; p; p = wc_padre(p)) if (p->type == WN_ELEM && el_tipo(p)) return 0;
    return 1;
}
static int el_letras(const char *s, uint32_t n);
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
        if ((ch == 0xE2 && k == 3 && (((unsigned char)s[i + 1] == 0x80 && ((unsigned char)s[i + 2] == 0x8B || (unsigned char)s[i + 2] == 0x8C || ((unsigned char)s[i + 2] & 0xFE) == 0x8E)) || ((unsigned char)s[i + 1] == 0x81 && (unsigned char)s[i + 2] == 0xA0))) || (ch == 0xC2 && (unsigned char)s[i + 1] == 0xAD) || (ch == 0xEF && k == 3 && (unsigned char)s[i + 1] == 0xBB && (unsigned char)s[i + 2] == 0xBF)) { i += k; continue; }   /* SOMA_1099_REALES: letras que no se ven */
        if (o->len - l0 + k > max) break;
        { uint32_t j = 1; while (j < k && ((unsigned char)s[i + j] & 0xC0) == 0x80) j++; if (j < k) { i += j; continue; } }                    /* UTF-8 roto: fuera */
        wb_addn(o, s + i, k); i += k;
    }
}
static void el_recorta(struct wb *o, uint32_t l0) { while (o->len > l0 && o->p[o->len - 1] == ' ') o->p[--o->len] = 0; }
/* el texto que se lee dentro de n (sin lo escondido), hasta max bytes */
static const struct wnode *el_salta(const struct wnode *q, const struct wnode *n) { while (q && q != n && !q->next) q = q->parent; return !q || q == n ? 0 : q->next; }
static const struct wcss *s_el_css;
static int s_el_sinbot;      /* SOMA_1099_REALES: 1 = sin los botones de dentro: la ficha entera se llamaba "Guardar en favoritos Nintendo..." */
/* SOMA_1330: entre un trozo de texto y el siguiente, un hueco; menos junto a un parentesis o ante un signo: "Cesta (<span>3</span>)" es "Cesta (3)" */
static void el_hueco(struct wb *o, uint32_t l0, const char *t, uint32_t n)
{
    if (o->len <= l0 || !n || o->p[o->len - 1] == ' ' || o->p[o->len - 1] == '(' || o->p[o->len - 1] == '[' || t[0] == ')' || t[0] == ']' || t[0] == '%' || ((t[0] == ',' || t[0] == '.' || t[0] == ':') && (n == 1 || t[1] == ' '))) return;
    wb_addc(o, ' ');
}
static void el_texto(struct wb *o, uint32_t l0, const struct wnode *n, uint32_t max);
/* SOMA_1099_REALES: <a><slot></slot></a>: lo que se lee es lo que la pagina ha puesto en esa ranura, aunque sea otra ranura (los enlaces de renfe.com salian "sin nombre") */
static void el_ranura(struct wb *o, uint32_t l0, const struct wnode *sl, uint32_t max, int prof)
{
    const struct wnode *r = sl; while (r && !wd_is_shadow_root(r)) r = r->parent;
    const char *nm = wd_attr(sl, "name"); if (!r || prof > 5) return;
    for (const struct wnode *q = r->parent->first; q && o->len - l0 < max; q = q->next) {
        const char *s = q->type == WN_ELEM ? wd_attr(q, "slot") : 0; if (q->type != WN_ELEM && q->type != WN_TEXT) continue;
        if (!wu_streq(nm ? nm : "", s ? s : "")) continue;
        if (o->len > l0 && o->p[o->len - 1] != ' ') wb_addc(o, ' ');
        if (q->type == WN_TEXT) { if (q->name) el_pon(o, l0, q->name, q->tlen, max); }
        else if (q->name && wu_strieq(q->name, "slot")) el_ranura(o, l0, q, max, prof + 1);
        else if (!q->st || (q->st->display != D_NONE && !q->st->visibility)) { uint32_t l1 = o->len; el_texto(o, l1, q, max - (l1 - l0)); }
    }
}
static void el_texto(struct wb *o, uint32_t l0, const struct wnode *n, uint32_t max)
{
    int g = 0;
    /* SOMA_1099_REALES: como lo leeria un lector de pantalla: lo que lleva aria-label se llama asi ("25/12/2026, 184 dolares") y lo aria-hidden no se lee. Si asi no sale nada, todo */
    for (const struct wnode *q = n->first; q && g < 600 && o->len - l0 < max; g++) {
        const char *v; if (q->type == WN_ELEM && ((q->st && q->st->display == D_NONE) || q->tag == WT_SCRIPT || q->tag == WT_STYLE || ((v = wd_attr(q, "aria-hidden")) && wu_strieq(v, "true")) || (s_el_sinbot && q->tag == WT_BUTTON))) { q = el_salta(q, n); continue; }
        if (q->type == WN_ELEM && q->name && wu_strieq(q->name, "slot")) { uint32_t l1 = o->len; el_ranura(o, l0, q, max, 0); if (o->len > l1) { q = el_salta(q, n); continue; } }
        if (q->type == WN_ELEM && q->st && !q->st->visibility && (v = wd_attr(q, "aria-label")) && *v) {
            if (o->len > l0 && o->p[o->len - 1] != ' ' && v[0] != ',') wb_addc(o, ' ');
            el_pon(o, l0, v, wu_strlen(v), max); q = el_salta(q, n); continue;
        }
        if (q->type == WN_TEXT && q->name && !(q->parent && q->parent->st && (q->parent->st->visibility || (s_el_css && wc_letra_dibujo(s_el_css, q->parent->st))))) { el_hueco(o, l0, q->name, q->tlen); el_pon(o, l0, q->name, q->tlen, max); }
        q = wd_walk_next((struct wnode *)(uintptr_t)q, n);
    }
    el_recorta(o, l0); if (o->len > l0) return;
    g = 0;
    for (struct wnode *q = n->first ? n->first : (n->shadow ? n->shadow->first : 0); q && g < 600 && o->len - l0 < max; q = wd_walk_next(q, n), g++) {
        if (q->type != WN_TEXT || !q->name) continue;
        const struct wnode *e = q->parent; if (e && e->type == WN_ELEM && (e->tag == WT_SCRIPT || e->tag == WT_STYLE || (e->st && (e->st->display == D_NONE || e->st->visibility)))) continue;
        { int no = 0; for (const struct wnode *a = e; a && a != n && !no; a = a->parent) no = a->type == WN_ELEM && ((a->st && a->st->display == D_NONE) || (s_el_sinbot && a->tag == WT_BUTTON)); if (no) continue; }   /* SOMA_1091_MENUS: tampoco lo de un submenu cerrado */
        el_hueco(o, l0, q->name, q->tlen);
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
/* SOMA_1090_NAVEGA: aria-labelledby: el texto de otros (varios id separados por blancos) */
static void el_nombrado(struct wb *o, uint32_t l0, const struct wnode *n)
{
    const char *v = wd_attr(n, "aria-labelledby"); struct wnode *r = (struct wnode *)n; if (!v || !*v) return;
    while (r->parent) r = r->parent;
    for (int k = 0; *v && k < 6; k++) {
        char id[80]; uint32_t l = 0; while (wu_isspace(*v)) v++;
        while (*v && !wu_isspace(*v)) { if (l + 1 < sizeof id) id[l++] = *v; v++; }
        id[l] = 0; struct wnode *q = l ? wd_by_id(r, id) : 0; if (!q) continue;
        if (o->len > l0) wb_addc(o, ' ');
        const char *al = wd_attr(q, "aria-label"); if (al && *al) el_pon(o, l0, al, wu_strlen(al), EL_NOMBRE); else el_texto(o, l0, q, EL_NOMBRE);
    }
    el_recorta(o, l0);
}
static int el_letras(const char *s, uint32_t n);
static int el_repetida(const struct wnode *n, const char *v)          /* cerca hay otra cosa con el mismo aria-label */
{
    const struct wnode *p = n; for (int k = 0; k < 5 && p->parent && p->parent->type == WN_ELEM; k++) p = p->parent;
    int g = 0; for (struct wnode *q = p->first; q && g < 500; q = wd_walk_next(q, p), g++) { const char *w = q != n && q->type == WN_ELEM ? wd_attr(q, "aria-label") : 0; if (w && wu_streq(w, v)) return 1; }
    return 0;
}
static int el_dice(const char *a, uint32_t n, const char *b, uint32_t m)   /* a ya dice b, sin mirar mayusculas (o su primera palabra) */
{
    uint32_t w = 0; while (w < m && b[w] != ' ') w++;
    for (uint32_t i = 0; w && i + w <= n; i++) { uint32_t k = 0; while (k < w && wu_lower((unsigned char)a[i + k]) == wu_lower((unsigned char)b[k])) k++; if (k == w) return 1; }
    return 0;
}
static void el_nombre(const struct el_ctx *c, struct wb *o, const struct wnode *n, int tipo)
{
    uint32_t l0 = o->len; const char *v;
    el_nombrado(o, l0, n);
    if (o->len == l0 && (v = wd_attr(n, "aria-label")) && *v) {
        el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
        /* SOMA_1330: una fila de enlaces que se llaman todos "Navigation subcategory" y ponen Laptops, Tablets...: tambien lo que pone, si es corto y no lo dice ya */
        if ((tipo == 'a' || tipo == 'b') && el_repetida(n, v)) { const uint32_t l1 = o->len; if (l1 - l0 < 60) { wb_add(o, ": "); el_texto(o, l1 + 2, n, 40); const uint32_t k = o->len > l1 + 2 ? o->len - l1 - 2 : 0; if (!k || k > 36 || !el_letras(o->p + l1 + 2, k) || el_dice(o->p + l0, l1 - l0, o->p + l1 + 2, k)) { o->len = l1; o->p[l1] = 0; } } }
    }
    if (o->len == l0 && n->tag == WT_INPUT && tipo == 'e' && (v = wd_attr(n, "alt")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
    if (o->len == l0 && n->tag == WT_INPUT) {
        if (tipo == 'e' || tipo == 'b') { v = n->value ? n->value : wd_attr(n, "value"); if (v && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE); else if (tipo == 'e') el_pon(o, l0, "Enviar", 6, EL_NOMBRE); }
    }
    if (o->len == l0 && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT)) {
        const struct wnode *l = el_etiqueta_de(c, n); if (l) el_texto(o, l0, l, EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "placeholder")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "title")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
        if (o->len == l0 && (v = wd_attr(n, "name")) && *v) { wb_addc(o, '('); el_pon(o, l0, v, wu_strlen(v), 60); wb_addc(o, ')'); }   /* SOMA_1099_REALES: es como lo llama la pagina por dentro: con parentesis sale ademas lo de al lado */
    } else if (o->len == l0) {
        if (n->tag != WT_BUTTON) { s_el_sinbot = 1; el_texto(o, l0, n, EL_NOMBRE); s_el_sinbot = 0; if (!el_letras(o->p + l0, o->len - l0)) { o->len = l0; o->p[l0] = 0; } }
        if (o->len == l0) el_texto(o, l0, n, EL_NOMBRE);
        if (o->len > l0 && tipo == 'a' && !el_letras(o->p + l0, o->len - l0)) {       /* SOMA_1099_REALES: "-19%" sobre la caratula: el nombre es el de la caratula (instant-gaming.com) */
            const struct wnode *im = 0; int g = 0; for (struct wnode *q = n->first; q && g < 60 && !im; q = wd_walk_next(q, n), g++) if (q->type == WN_ELEM && q->tag == WT_IMG && q->st && q->st->display != D_NONE && (v = wd_attr(q, "alt")) && el_letras(v, (uint32_t)wu_strlen(v))) im = q;
            if (im && o->len - l0 < 40) { char s0[48]; uint32_t k = o->len - l0; memcpy(s0, o->p + l0, k); o->len = l0; o->p[l0] = 0; v = wd_attr(im, "alt"); el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE - 48); el_recorta(o, l0); wb_addc(o, ' '); wb_addn(o, s0, k); }
        }
        if (o->len == l0) {                                                   /* <mi-boton>Aceptar</mi-boton>: el texto esta fuera de la sombra, en su <slot> */
            const struct wnode *r = n; while (r && !wd_is_shadow_root(r)) r = r->parent;
            int hay = 0, g = 0; for (struct wnode *q = n->first; r && q && g < 100 && !hay; q = wd_walk_next(q, n), g++) hay = q->type == WN_ELEM && q->name && wu_strieq(q->name, "slot");
            for (const struct wnode *q = hay ? r->parent->first : 0; q && o->len - l0 < EL_NOMBRE; q = q->next) { if (q->type == WN_TEXT && q->name) el_pon(o, l0, q->name, q->tlen, EL_NOMBRE); else if (q->type == WN_ELEM && !wd_attr(q, "slot")) el_texto(o, l0, q, EL_NOMBRE); }
            el_recorta(o, l0);
        }
        if (o->len == l0) { int g = 0; for (struct wnode *q = n->first; q && g < 200 && o->len == l0; q = wd_walk_next(q, n), g++) if (q->type == WN_ELEM && ((v = wd_attr(q, "alt")) || (v = wd_attr(q, "aria-label")) || (v = wd_attr(q, "title"))) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE); }
        if (o->len == l0 && (v = wd_attr(n, "title")) && *v) el_pon(o, l0, v, wu_strlen(v), EL_NOMBRE);
    }
    /* SOMA_1090_NAVEGA: un boton que es solo un dibujo: al menos, como lo llama la pagina por dentro, entre parentesis */
    if (o->len == l0 && tipo != 'a' && (((v = wd_attr(n, "data-testid")) && *v) || ((v = wd_attr(n, "id")) && *v) || ((v = wd_attr(n, "class")) && *v))) { wb_addc(o, '('); el_pon(o, l0, v, wu_strlen(v), 40); wb_addc(o, ')'); }
    el_recorta(o, l0);
}
/* ------------------------------------------------------------ SOMA_1090_NAVEGA: de quien es una cosa que se llama como otras */
static const char *el_clave(const struct wnode *n, uint32_t *l)       /* con que se comparan dos cosas: su aria-label o su primer texto */
{
    const char *v = wd_attr(n, "aria-label"); if (v && *v) { *l = wu_strlen(v); return v; }
    int g = 0; for (struct wnode *q = n->first; q && g < 40; q = wd_walk_next(q, n), g++) if (q->type == WN_ELEM && (v = wd_attr(q, "aria-label")) && *v) { *l = wu_strlen(v); return v; } else if (q->type == WN_TEXT && q->name) for (uint32_t i = 0; i < q->tlen; i++) if (!wu_isspace(q->name[i])) { uint32_t f = q->tlen; while (f > i && wu_isspace(q->name[f - 1])) f--; *l = f - i; return q->name + i; }
    *l = 0; return 0;
}
static int el_letras(const char *s, uint32_t n) { int r = 0; for (uint32_t i = 0; i < n; i++) { unsigned char c = (unsigned char)s[i]; if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c >= 0x80) { if (++r >= 3) return 1; } else r = 0; } return 0; }
/* el texto de p sin lo de n ni lo de otros botones */
static void el_ficha(struct wb *o, uint32_t l0, const struct wnode *p, const struct wnode *n, uint32_t max)
{
    int g = 0;
    for (struct wnode *q = p->first ? p->first : (p->shadow ? p->shadow->first : 0); q && g < 400 && o->len - l0 < max; q = wd_walk_next(q, p), g++) {
        if (q->type != WN_TEXT || !q->name) continue;
        int no = 0; for (const struct wnode *e = q->parent; e && e != p && !no; e = e->parent) no = e == n || (e->type == WN_ELEM && (e->tag == WT_SCRIPT || e->tag == WT_STYLE || e->tag == WT_BUTTON || e->tag == WT_OPTION || (e->st && (e->st->display == D_NONE || e->st->visibility))));
        const struct wnode *e = q->parent; if (no || (e && e->st && (e->st->text_decor & 2))) continue;   /* tachado: el precio de antes */
        int cts = e && e->type == WN_ELEM && e->name && wu_strieq(e->name, "sup") && o->len > l0 && wu_isdigit(o->p[o->len - 1]) && q->tlen && wu_isdigit(q->name[0]);   /* 20<sup>90</sup> */
        if (o->len > l0 && o->p[o->len - 1] != ' ') wb_addc(o, cts ? ',' : ' ');
        el_pon(o, l0, q->name, q->tlen, max);
    }
    el_recorta(o, l0);
}
/* el dia de un calendario: "febrero 2027 1 2 3..." -> "febrero 2027" */
static void el_sin_dias(struct wb *o, uint32_t l0)
{
    int letras = 0; for (uint32_t i = l0; i < o->len; ) {
        uint32_t f = i; int num = 1; while (f < o->len && o->p[f] != ' ') { if (!wu_isdigit(o->p[f])) num = 0; f++; }
        if (num && letras && f - i <= 2) { o->len = i; o->p[i] = 0; el_recorta(o, l0); break; }
        if (!num) letras = 1;
        i = f + 1;
    }
    /* SOMA_1099_REALES: "diciembre L M X J V S D" -> "diciembre" */
    int k = 0; uint32_t c[8] = { 0 }; for (uint32_t i = o->len; i > l0 && k < 7; k++) {
        uint32_t f = i, u = 0; while (i > l0 && o->p[i - 1] != ' ') { i--; u += ((unsigned char)o->p[i] & 0xC0) != 0x80; }
        if (u > 3 || f == i) break;
        c[k] = i; if (i > l0) i--;
    }
    if (k == 7 && c[6] > l0) { o->len = c[6]; o->p[c[6]] = 0; el_recorta(o, l0); }
}
static void el_donde(struct wb *o, const struct wnode *n)
{
    uint32_t l0 = o->len, kl = 0; const char *k = el_clave(n, &kl); const struct wnode *ult = 0; int otra = 0, nv = 0;
    if (kl > 40) return;                                                   /* un titular ya dice lo que es */
    if (k) for (const struct wnode *p = n->parent; p && nv < 12 && !otra; p = p->parent, nv++) {   /* la caja mas grande en la que no hay otra que se llame igual */
        if (p->type != WN_ELEM) continue;
        int g = 0; for (struct wnode *q = p->first; q && g < 1500 && !otra; q = wd_walk_next(q, p), g++) {
            if (q == n || q->type != WN_ELEM || q->tag != n->tag || el_dentro(n, q) || el_dentro(q, n)) continue;
            uint32_t l; const char *s = el_clave(q, &l); if (s && l == kl) { uint32_t i = 0; while (i < l && s[i] == k[i]) i++; otra = i == l; }
        }
        if (!otra) ult = p;
    }
    if (!k && (n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA)) { otra = 0; }
    uint32_t max = kl && kl <= 2 ? 30 : 90;
    if (otra && ult) { el_ficha(o, l0, ult, n, max); if (el_letras(o->p + l0, o->len - l0)) { if (kl <= 2 && wu_isdigit(k[0])) el_sin_dias(o, l0); return; } o->len = l0; o->p[l0] = 0; }
    if (!otra && kl > 2) return;                                           /* es unica: no hace falta */
    for (const struct wnode *p = n->parent; p && nv < 24; p = p->parent, nv++) {   /* "+", "3" o sin nombre: lo primero de alrededor que se lea */
        if (p->type != WN_ELEM || p->tag == WT_BODY) break;
        el_ficha(o, l0, p, n, max); if (el_letras(o->p + l0, o->len - l0)) { if (kl && wu_isdigit(k[0])) el_sin_dias(o, l0); return; }
        o->len = l0; if (o->p) o->p[l0] = 0;
    }
}
/* como se rellena un campo que no es de texto corriente */
static void el_formato(struct wb *o, const struct wnode *n)
{
    if (n->tag != WT_INPUT) {                                              /* SOMA_1096_CONTROLES: un deslizador o un contador hecho a mano: se mueve con las flechas y dice por donde va */
        const char *r = wd_attr(n, "role"), *q; if (!r || !(wu_strieq(r, "slider") || wu_strieq(r, "spinbutton")) || !(q = wd_attr(n, "aria-valuenow")) || !*q) return;
        static const char *const K[] = { "aria-valuemin", "aria-valuemax" }; wb_add(o, "#aria");
        for (int i = 0; i < 2; i++) { q = wd_attr(n, K[i]); wb_addc(o, ' '); uint32_t p0 = o->len; if (q && *q && wu_strlen(q) < 12) el_pon(o, p0, q, wu_strlen(q), 11); else wb_add(o, i ? "999999" : "0"); }
        return;
    }
    int f = wl_tipo_fecha(n); const char *t = wd_attr(n, "type"), *v;
    if (f) { wb_addc(o, '#'); wb_add(o, f == 1 ? "date" : f == 2 ? "time" : f == 3 ? "datetime-local" : f == 4 ? "month" : "week"); return; }
    if (!t || !wu_strieq(t, "range")) return;
    static const char *const A[] = { "min", "max", "step" }, *const D[] = { "0", "100", "1" }; wb_add(o, "#range");
    for (int i = 0; i < 3; i++) { v = wd_attr(n, A[i]); uint32_t l = v ? wu_strlen(v) : 0; if (!l || l > 11) v = D[i]; wb_addc(o, ' '); { uint32_t p0 = o->len; el_pon(o, p0, v, wu_strlen(v), 11); } }
}
static const char *el_opcion_texto(const struct wnode *o) { const char *l = wd_attr(o, "label"); if (l && *l) return l; for (const struct wnode *t = o->first; t; t = t->next) if (t->type == WN_TEXT && t->name) return t->name; return ""; }
static void el_opciones(struct wb *o, const struct wnode *sel)
{
    int k = 0, g = 0;
    for (struct wnode *q = sel->first; q && g < 3000 && k < 24; q = wd_walk_next(q, sel), g++) {
        if (q->type != WN_ELEM || q->tag != WT_OPTION) continue;
        if (k == 23) { struct wnode *r = q; int h = 0; while ((r = wd_walk_next(r, sel)) && h++ < 20) if (r->type == WN_ELEM && r->tag == WT_OPTION) break; if (r) { wb_add(o, "|\342\200\246"); return; } }   /* SOMA_1090_NAVEGA: hay mas */
        if (k++) wb_addc(o, '|');
        uint32_t l0 = o->len; const char *t = el_opcion_texto(q); el_pon(o, l0, t, wu_strlen(t), 40); el_recorta(o, l0);
        for (uint32_t i = l0; i < o->len; i++) if (o->p[i] == '|') o->p[i] = '/';
    }
}
/* SOMA_1092_FIRME: el marco de una comprobacion de que hay una persona. Lo de dentro no se ofrece: eso no lo contesta SOMA. El de reCAPTCHA que solo es un sello no cuenta */
static int el_marco_persona(const struct wnode *n)
{
    static const char *const P[] = { "recaptcha", "hcaptcha", "challenges.cloudflare", "captcha-delivery", "arkoselabs", "funcaptcha", "geetest", 0 }; const char *s = wd_attr(n, "src");
    return el_tiene(s, P) && !wu_findi(s, "size=invisible");
}
static int el_marco_galletas(const struct wnode *n) { const char *t = wd_attr(n, "title"), *s = wd_attr(n, "src"); static const char *const G[] = { "cookie", "consent", "privacy-mgmt", "sp_message", 0 }; return el_tiene(t, G) || el_tiene(s, G); }   /* el aviso va en un marco de otro sitio */
static void el_etiquetas(struct el_ctx *c, struct wpage *p) { int g = 0; c->neti = 0; for (struct wnode *n = p->doc->root; n && g < 60000 && c->neti < 96; n = wd_walk_next(n, 0), g++) if (n->type == WN_ELEM && n->tag == WT_LABEL && wd_attr(n, "for")) c->eti[c->neti++] = n; }
static void el_pagina(struct el_ctx *c, struct wpage *p, int ox, int oy, int c0x, int c0y, int c1x, int c1y, int prof, int gal)
{
    if (!p || !p->doc || !p->doc->root || !p->lay || p->lay_busy || p->dead) return;
    int g = 0; p->lay->scroll_x = p->sx; p->lay->scroll_y = p->sy;
    el_etiquetas(c, p); c->p = p; s_el_css = p->css;
    for (struct wnode *n = p->doc->root; n && g < 60000 && c->n < EL_MAX && c->o->len < c->max; n = wd_walk_next(n, 0), g++) {
        if (n->type != WN_ELEM || !n->st) continue;
        int tapada = 0;                                                      /* SOMA_1099_REALES: la casilla con display: none o visibility: hidden: se pulsa y se ve en su <label> */
        if (n->st->display == D_NONE || n->st->visibility) { const int t0 = n->tag == WT_INPUT ? el_tipo(n) : 0; const struct wnode *l = t0 == 'k' || t0 == 'r' ? el_etiqueta_de(c, n) : 0; tapada = l && l->st && l->st->display != D_NONE && !l->st->visibility; if (!tapada && n->st->display == D_NONE) continue; }
        int marco = n->tag == WT_IFRAME && prof < 2;
        int tipo = marco ? 0 : el_tipo(n); if (!tipo && !marco && el_solo_puntero(n)) tipo = 'o';
        int menu = 0, oye = 0;                                               /* SOMA_1091_MENUS */
        if (tipo == 'a' || tipo == 'b' || tipo == 'o') { menu = el_abre(c, n); if (!menu && n->parent && n->parent->type == WN_ELEM && !el_tipo(n->parent) && n->parent->tag != WT_NAV && el_hijos(n->parent) <= 3) { const struct wnode *z = n->prev; while (z && z->type != WN_ELEM) z = z->prev; if (!z) menu = el_abre(c, n->parent); } }
        if (!tipo && !marco && el_abre(c, n) && el_solo_envuelve(n) < 2) { int g2 = 0, hay = 0; for (struct wnode *q = n->first; q && g2 < 40 && !hay; q = q->next, g2++) hay = q->type == WN_ELEM && q->st && q->st->display != D_NONE && !q->st->visibility && el_tipo(q); for (struct wnode *q = n->first; q && !hay; q = q->next) hay = el_abre(c, q);   /* SOMA_1099_REALES: de varios que se envuelven, el de mas adentro */
            if (!hay) { tipo = 'o'; menu = 1; } }
        if (!tipo && !marco && el_oye_clic(c, n)) { tipo = 'o'; oye = 1; for (const struct wnode *q = n->parent; q && oye; q = q->parent) if (q->type == WN_ELEM && el_solo_puntero(q)) { tipo = 0; oye = 0; } }
        if (tipo == 'o' && !menu && n->tag != WT_INPUT && (!el_rol(n) || el_rol(n) == 'g') && !wd_attr(n, "onclick") && (el_solo_envuelve(n) || el_en_label(n))) tipo = 0;   /* SOMA_1099_REALES */
        if (tipo == 'o' && n->shadow && !el_rol(n)) {                          /* SOMA_1099_REALES: <mi-boton> que escucha el clic y lleva el boton de verdad en su sombra (ikea.com): cuenta el de dentro */
            int g4 = 0, hay = 0; for (struct wnode *q = n->shadow->first; q && g4 < 80 && !hay; g4++) { hay = el_tipo(q) && q->st && q->st->display != D_NONE && !q->st->visibility; if (q->first) q = q->first; else { while (q && q != n->shadow && !q->next) q = q->parent; q = !q || q == n->shadow ? 0 : q->next; } }
            if (hay) continue;
        }
        if (tipo == 'o' && menu && !el_rol(n) && el_campo_dentro(n)) continue;
        if ((tipo == 'o' || tipo == 'b') && el_puntitos(n)) continue;
        if (tipo == 'b' && n->tag != WT_BUTTON && n->tag != WT_INPUT && el_rol(n) && el_solo_envuelve(n) == 1) { const struct wnode *q = n->first; int g5 = 0; while (q && g5++ < 40 && !(q->type == WN_ELEM && q->tag == WT_A && el_tipo(q))) q = wd_walk_next((struct wnode *)(uintptr_t)q, n); if (q) continue; }      /* SOMA_1099_REALES: <li role="option"><a>...</a></li>: salian los dos, con el mismo nombre */
        if (tipo == 'a' && el_repetido(n)) continue;
        if (tipo == 'o' && !menu && !el_rol(n) && el_sin_nombre(n) && !wd_attr(n, "id") && !wd_attr(n, "data-testid")) continue;      /* ni nombre ni dibujo: solo su clase, que no dice nada */
        if ((tipo == 'k' || tipo == 'r') && n->tag != WT_INPUT) {              /* una opcion hecha a mano con la de verdad dentro: cuenta la de verdad */
            int g3 = 0, hay = 0; for (struct wnode *q = wd_walk_next(n, n); q && q != n && g3 < 60 && !hay; q = wd_walk_next(q, n), g3++) hay = q->type == WN_ELEM && q->tag == WT_INPUT && el_tipo(q) == tipo && q->st && q->st->display != D_NONE;
            if (hay) continue;
        }
        if (!tipo && !marco) continue;
        if ((n->st->visibility && !tapada) || wl_inerte(p->doc, n)) continue;
        struct wlcaja k; const struct wnode *zona = n; int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        for (int v = 0; v < 2; v++) {
            if (v) {                                                         /* la casilla de verdad escondida y su <label> dibujado */
                zona = (tipo == 'k' || tipo == 'r') ? el_etiqueta_de(c, n) : 0; if (!zona) break;
            }
            if ((tapada && !v) || !wl_caja(p->lay, (struct wnode *)zona, p->sx, p->sy, &k)) continue;
            x0 = k.x + ox; y0 = k.y + oy; x1 = x0 + k.w; y1 = y0 + k.h;
            if (x0 < c0x) x0 = c0x;
            if (y0 < c0y) y0 = c0y;
            if (x1 > c1x) x1 = c1x;
            if (y1 > c1y) y1 = c1y;
            if (x1 - x0 >= 2 && y1 - y0 >= 2) break;
        }
        if (!zona || x1 - x0 < 2 || y1 - y0 < 2) continue;
        if (oye && (x1 - x0) / 8 * ((y1 - y0) / 8) > p->vw / 8 * (p->vh / 8) / 3) continue;   /* media pagina que escucha no es un boton */
        if (marco) {
            struct wpage *h = marco_de(n); if (!el_marco_persona(n) && (!h || !h->lay || h->lay_busy)) continue;
            int fx = k.x + ox + k.bl + k.pl, fy = k.y + oy + k.bt + k.pt, fw = k.w - k.bl - k.br - k.pl - k.pr, fh = k.h - k.bt - k.bb - k.pt - k.pb;
            int a0 = fx > c0x ? fx : c0x, b0 = fy > c0y ? fy : c0y, a1 = fx + fw < c1x ? fx + fw : c1x, b1 = fy + fh < c1y ? fy + fh : c1y;
            if (el_marco_persona(n)) { if (a1 - a0 > 40 && b1 - b0 > 20 && c->ntm < 4) { c->ntm++; wb_add(c->o, "x\tcomprobacion de que eres una persona\n"); } continue; }
            if (a1 - a0 > 40 && b1 - b0 > 20 && c->ntm < 4) {              /* SOMA_1090_NAVEGA: lo que contesta un widget se lee en su marco */
                struct wb t = { 0, 0, 0, 0 }; (void)wl_texto_tramo(h->lay, &t, 1200, h->sy, h->sy + fh * 2);
                if (t.len) { c->ntm++; wb_add(c->o, "x\t"); { uint32_t p0 = c->o->len; el_pon(c->o, p0, t.p, t.len, 1200); } wb_addc(c->o, '\n'); }
                wb_free(&t);
            }
            if (a1 - a0 > 2 && b1 - b0 > 2) { el_pagina(c, h, fx, fy, a0, b0, a1, b1, prof + 1, gal || el_en_galletas(n) || el_marco_galletas(n)); el_etiquetas(c, p); c->p = p; }
            continue;
        }
        /* lo recibiria el clic? en el centro de lo que se ve y, si no, cerca de su esquina (un enlace de dos renglones) */
        int px[3] = { (x0 + x1) / 2, x0 + ((x1 - x0) > 16 ? 8 : (x1 - x0) / 2), (x0 + x1) / 2 }, py[3] = { (y0 + y1) / 2, (y0 + y1) / 2, y0 + ((y1 - y0) > 12 ? 6 : (y1 - y0) / 2) }, cual = -1;
        for (int i = 0; i < 3 && cual < 0; i++) {
            struct wnode *h = wl_hit(p->lay, px[i] - ox + p->sx, py[i] - oy + p->sy, 0, 0);
            while (h && wd_is_shadow_root(h)) h = h->parent;
            for (const struct wnode *q = h; q && cual < 0; q = wc_padre(q)) if (q == n || q == zona) cual = i;
            /* SOMA_1099_REALES: el campo debajo de su propia lupa (instant-gaming.com): un dibujo suelto, a su lado, que no tiene nombre ni es otra cosa */
            if (cual < 0 && h && (tipo == 't' || tipo == 'm') && n->parent && !el_tipo(h) && el_dentro(h, n->parent) && el_sin_nombre(h) && el_hijos(h) == 0) cual = i;
            if (cual < 0 && h && (tipo == 'k' || tipo == 'r')) { const struct wnode *l = el_etiqueta_de(c, n); if (l && el_dentro(h, l)) cual = i; }
        }
        if (cual < 0 && n->st->no_ptr && (wd_attr(n, "disabled") || (wd_attr(n, "aria-disabled") && wu_strieq(wd_attr(n, "aria-disabled"), "true"))) && el_dentro(wc_padre(n), wl_hit(p->lay, px[0] - ox + p->sx, py[0] - oy + p->sy, 0, 0))) cual = 0;      /* SOMA_1099_REALES: "Buscar billetes" apagado con pointer-events: none: que se sepa que esta y que aun no vale */
        if (cual < 0) continue;
        int fl = el_form_riesgo(c, n) | (prof ? EL_F_MARCO : 0);
        if (n->flags & WNF_CHECKED) fl |= EL_F_MARCADO;
        { const char *ad = wd_attr(n, "aria-disabled"), *ac = wd_attr(n, "aria-checked"); if ((n->flags & WNF_DISABLED) || wd_attr(n, "disabled") || (ad && wu_strieq(ad, "true"))) fl |= EL_F_QUIETO; if (ac && wu_strieq(ac, "true")) fl |= EL_F_MARCADO;
          static const char *const E[] = { "aria-selected", "aria-pressed", 0 }; for (int i = 0; E[i]; i++) { const char *q = wd_attr(n, E[i]); if (q && wu_strieq(q, "true")) fl |= EL_F_MARCADO; } }   /* SOMA_1090_NAVEGA: la pestana, el dia o el filtro elegido */
        if (tipo == 'a' && wd_attr(n, "download")) fl |= EL_F_BAJA;
        if (p->focus == n || (p->doc->focus == n)) fl |= EL_F_FOCO;
        { const char *tg = wd_attr(n, "target"); if (tg && wu_strieq(tg, "_blank")) fl |= EL_F_NUEVA; }
        if (wd_attr(n, "required")) fl |= EL_F_PIDE;
        fl |= el_form_num(c, n) << 12;
        if ((tipo == 'b' || tipo == 'e' || tipo == 'a' || tipo == 'o') && (gal || el_en_galletas(n))) fl |= EL_F_GALLETAS;
        const char *val = (tipo == 't' || tipo == 'm' || tipo == 's' || tipo == 'c') && (n->tag == WT_INPUT || n->tag == WT_TEXTAREA || n->tag == WT_SELECT) ? wl_ctl_text(n) : 0;
        if (tipo == 'o' && n->tag == WT_INPUT) val = n->value ? n->value : wd_attr(n, "value");   /* SOMA_1090_NAVEGA: un deslizador */
        if (tipo == 'o' && n->tag != WT_INPUT) val = wd_attr(n, "aria-valuenow");   /* SOMA_1096_CONTROLES */
        { const char *ex = wd_attr(n, "aria-expanded"); if (ex && wu_strieq(ex, "true")) fl |= EL_F_ABIERTO; else if (ex && wu_strieq(ex, "false")) fl |= EL_F_CERRADO; }
        if (tipo == 'c') { if (val && *val) fl |= EL_F_LLENO; val = 0; }                 /* una contrasena no sale de aqui */
        struct wb *o = c->o; uint32_t l0;
        wb_addc(o, (char)tipo); wb_addc(o, '\t'); wb_addint(o, fl); wb_addc(o, '\t'); wb_addint(o, px[cual]); wb_addc(o, '\t'); wb_addint(o, py[cual]); wb_addc(o, '\t');
        wb_addint(o, x1 - x0); wb_addc(o, '\t'); wb_addint(o, y1 - y0); wb_addc(o, '\t');
        const uint32_t n0 = o->len; el_nombre(c, o, n, tipo); const uint32_t n1 = o->len; wb_addc(o, '\t');
        l0 = o->len; if (val) el_pon(o, l0, val, wu_strlen(val), 80); else if (tipo == 'm' && n->tag != WT_TEXTAREA) el_texto(o, l0, n, 80); el_recorta(o, l0); wb_addc(o, '\t');
        l0 = o->len; if (tipo == 'a') { const char *h = wd_attr(n, "href"); if (h) el_pon(o, l0, h, wu_strlen(h), 200); } el_recorta(o, l0); wb_addc(o, '\t');
        if (n->tag == WT_SELECT) el_opciones(o, n); else if (menu) wb_add(o, "#menu"); else el_formato(o, n);
        wb_addc(o, '\t'); if (tipo != 'c') { const uint32_t d0 = o->len; el_donde(o, n); if (n1 > n0 && o->len - d0 == n1 - n0 && !memcmp(o->p + d0, o->p + n0, n1 - n0)) { o->len = d0; o->p[d0] = 0; } }                     /* SOMA_1090_NAVEGA */
        wb_addc(o, '\n'); c->n++;
    }
}
/* SOMA_1090_NAVEGA: la caja con desplazamiento propio que mas sitio ocupa de lo que se ve: ahi estan los resultados de media web de viajes */
static int el_caja_rueda(struct wpage *p, int eje, int o[4])
{
    int g = 0, mejor = 0; o[0] = o[1] = o[2] = o[3] = 0;
    for (struct wnode *n = p->doc->root; n && g < 60000; n = wd_walk_next(n, 0), g++) {
        if (n->type != WN_ELEM || !n->box || !n->st || n->st->visibility) continue;
        int pos = 0, m = wl_rueda_de(p->lay, n, eje, &pos); if (m < 8) continue;
        struct wlcaja k; if (!wl_caja(p->lay, n, p->sx, p->sy, &k)) continue;
        int x0 = k.x < 0 ? 0 : k.x, y0 = k.y < 0 ? 0 : k.y, x1 = k.x + k.w > p->vw ? p->vw : k.x + k.w, y1 = k.y + k.h > p->vh ? p->vh : k.y + k.h;
        if (x1 - x0 < 80 || y1 - y0 < (eje ? 16 : 80)) continue;
        int a = (x1 - x0) / 8 * ((y1 - y0) / 8); if (a <= mejor) continue;
        int cx = (x0 + x1) / 2, cy = (y0 + y1) / 2; struct wnode *h = wl_hit(p->lay, cx + p->sx, cy + p->sy, 0, 0); int si = 0;
        for (const struct wnode *q = h; q && !si; q = wc_padre(q)) si = q == n;
        if (si) { mejor = a; o[0] = cx; o[1] = cy; o[2] = pos; o[3] = m; }
    }
    return mejor;
}
#include "web_guarda.inc"   /* SOMA_1121_GUARDA */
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
    wb_addc(&b, 'P'); wb_addc(&b, '\t'); wb_addint(&b, p->sx); wb_addc(&b, '\t'); wb_addint(&b, p->sy); wb_addc(&b, '\t'); wb_addint(&b, p->vw); wb_addc(&b, '\t'); wb_addint(&b, p->vh); wb_addc(&b, '\t'); wb_addint(&b, p->lay->doc_h);
    { int q[4]; (void)el_caja_rueda(p, 0, q); for (int i = 0; i < 4; i++) { wb_addc(&b, '\t'); wb_addint(&b, q[i]); }
      wb_addc(&b, '\t'); wb_addint(&b, p->lay->doc_w); (void)el_caja_rueda(p, 1, q); for (int i = 0; i < 4; i++) { wb_addc(&b, '\t'); wb_addint(&b, q[i]); } }   /* SOMA_1090_NAVEGA */
    wb_addc(&b, '\t'); wb_addint(&b, p->phase != WP_IDLE || p->red_viva || p->dynq_n || p->script_phase || p->nav_pending || wjs_espera(p->js, 1500));      /* SOMA_1330: la pagina aun espera algo (la red, un script, un setTimeout): puede cambiar sola */
    wb_addc(&b, '\n');
    el_pagina(&c, p, 0, 0, 0, 0, p->vw, p->vh, 0, 0); s_el_css = p->css; gua_lista(&c, p);      /* SOMA_1121_GUARDA */
    uint32_t n = b.len; if (n > max - 1) { n = max - 1; while (n && b.p[n - 1] != '\n') n--; }   /* nunca media linea */
    if (n && b.p) memcpy(out, b.p, n);
    out[n] = 0; wb_free(&b);
    return (int)n;
}
