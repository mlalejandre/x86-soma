/* SOMA_972_CONTROLES: validez de un campo (required, pattern, type=email...) y las pseudoclases de estado. Se incluye en web_css.c.
 * Bits de wf_validez: los de ValidityState. El mensaje y setCustomValidity los lleva web_js_formas.js (F2_MALO: hay mensaje propio). */
#include "web_regex.h"
static int es_tipo(const struct wnode *n, const char *t) { const char *v = wd_attr(n, "type"); return v && wu_strieq(v, t); }
int wf_deshabilitado(const struct wnode *n)
{
    if (n->tag != WT_INPUT && n->tag != WT_BUTTON && n->tag != WT_SELECT && n->tag != WT_TEXTAREA && n->tag != WT_OPTION && n->tag != WT_OPTGROUP && n->tag != WT_FIELDSET) return 0;
    if (wd_attr(n, "disabled")) return 1;
    if (n->tag == WT_OPTION) return n->parent && n->parent->tag == WT_OPTGROUP && wd_attr(n->parent, "disabled");
    for (const struct wnode *a = n->parent, *h = n; a; h = a, a = a->parent) if (a->type == WN_ELEM && a->tag == WT_FIELDSET && wd_attr(a, "disabled")) {
        if (h->tag == WT_LEGEND) { const struct wnode *q = a->first; while (q && !(q->type == WN_ELEM && q->tag == WT_LEGEND)) q = q->next; if (q == h) continue; }   /* lo de la primera leyenda se salva */
        return 1;
    }
    return 0;
}
static int solo_lectura_no(const struct wnode *n) { return es_tipo(n, "hidden") || es_tipo(n, "button") || es_tipo(n, "reset"); }
int wf_candidato(const struct wnode *n)                                 /* willValidate */
{
    if (n->tag != WT_INPUT && n->tag != WT_SELECT && n->tag != WT_TEXTAREA && n->tag != WT_BUTTON) return 0;
    if (wf_deshabilitado(n) || (n->tag == WT_INPUT && solo_lectura_no(n)) || (n->tag == WT_BUTTON && (es_tipo(n, "button") || es_tipo(n, "reset")))) return 0;
    if (wd_attr(n, "readonly") && n->tag != WT_SELECT && n->tag != WT_BUTTON) return 0;
    for (const struct wnode *a = n->parent; a; a = a->parent) if (a->type == WN_ELEM && a->tag == WT_DATALIST) return 0;
    return 1;
}
static const char *wf_valor(const struct wnode *n, char *tmp, uint32_t max)
{
    if (n->tag == WT_TEXTAREA) { if (n->value) return n->value; for (const struct wnode *t = n->first; t; t = t->next) if (t->type == WN_TEXT) return t->name; return ""; }
    if (n->tag == WT_SELECT) {
        int k = 0, q = wl_select_index((struct wnode *)(uintptr_t)n); const struct wnode *r = 0; for (const struct wnode *o = n->first; o; ) {
            if (o->type == WN_ELEM && o->tag == WT_OPTION) { if (k == q) r = o; k++; }
            if (o->type == WN_ELEM && o->tag == WT_OPTGROUP && o->first) { o = o->first; continue; }
            while (o && !o->next && o->parent != n) o = o->parent;
            o = o ? o->next : 0; }
        if (!r) return "";
        const char *v = wd_attr(r, "value"); if (v) return v;
        const struct wnode *t = r->first; if (!t || t->type != WN_TEXT) return ""; wu_copy(tmp, t->name, max); return tmp;
    }
    if (n->value) return n->value;
    const char *v = wd_attr(n, "value"); return v ? v : "";
}
static int correo_ok(const char *v)
{
    const char *a = v; while (*a && *a != '@') { if (!(wu_isalnum(*a) || wu_strchr(".!#$%&'*+/=?^_`{|}~-", *a))) return 0; a++; }
    if (a == v || *a != '@') return 0;
    a++; int l = 0; for (; *a; a++) { if (*a == '.') { if (!l || a[-1] == '-') return 0; l = 0; continue; } if (!(wu_isalnum(*a) || (*a == '-' && l)) || ++l > 63) return 0; }
    return l > 0 && a[-1] != '-';
}
static int url_ok(const char *v) { const char *p = v; if (!wu_isalpha(*p)) return 0; while (wu_isalnum(*p) || *p == '+' || *p == '-' || *p == '.') p++; return *p == ':' && p[1]; }
static int patron_ok(const char *pat, const char *v)
{
    struct wa_arena ar; memset(&ar, 0, sizeof ar); ar.limit = 512 * 1024; char err[80]; struct wb b = {0}; wb_add(&b, "^(?:"); wb_add(&b, pat); wb_add(&b, ")$");
    struct wre *re = wre_compile(&ar, b.p, b.len, WRE_U, err, sizeof err); int r = 1;
    if (re) { int32_t caps[2 * (WRE_MAXG + 1)]; r = wre_exec(re, v, wu_strlen(v), 0, caps) != 0; }
    wa_free_all(&ar); wb_free(&b); return r;
}
static int64_t dias_de(int a, int m, int d) { a -= m <= 2; int64_t e = (a >= 0 ? a : a - 399) / 400; uint32_t y = (uint32_t)(a - e * 400), q = (153u * (uint32_t)(m + (m > 2 ? -3 : 9)) + 2) / 5 + (uint32_t)d - 1; return e * 146097 + (int64_t)(y * 365 + y / 4 - y / 100 + q) - 719468; }
static int saca(const char **p, int *v) { if (!wu_isdigit(**p)) return 0; *v = 0; while (wu_isdigit(**p)) *v = *v * 10 + (*(*p)++ - '0'); return 1; }
/* un valor como numero comparable (milesimas, dias, minutos...); 0 = no lo es */
int wf_numero(const struct wnode *n, const char *v, int64_t *r)
{
    int a = 0, m = 0, d = 0, h = 0, mi = 0; const char *p = v; if (!v || !*v) return 0;
    if (es_tipo(n, "number") || es_tipo(n, "range")) {
        int neg = *p == '-'; int64_t e = 0; if (*p == '-' || *p == '+') p++;
        int k = 0, f = 0; if (!wu_isdigit(*p) && *p != '.') return 0;
        while (wu_isdigit(*p)) { if (e < 1000000000000LL) e = e * 10 + (*p - '0'); p++; k++; }
        e *= 1000; if (*p == '.') { p++; int q = 100; while (wu_isdigit(*p)) { e += (*p - '0') * q; q /= 10; p++; f++; } }
        if (*p == 'e' || *p == 'E') {
            p++; int s = *p == '-', x = 0;
            if (*p == '-' || *p == '+') p++;
            if (!saca(&p, &x)) return 0;
            while (x-- > 0 && e < 1000000000000000LL) e = s ? e / 10 : e * 10; }
        if (*p || !(k + f)) return 0;
        *r = neg ? -e : e; return 1;
    }
    if (es_tipo(n, "time")) { if (!saca(&p, &h) || *p++ != ':' || !saca(&p, &mi) || h > 23 || mi > 59) return 0; *r = h * 60 + mi; return 1; }
    if (!saca(&p, &a) || *p++ != '-') return 0;
    if (es_tipo(n, "week")) { if (*p++ != 'W' || !saca(&p, &m) || m < 1 || m > 53) return 0; *r = (int64_t)a * 53 + m; return 1; }
    if (!saca(&p, &m) || m < 1 || m > 12) return 0;
    if (es_tipo(n, "month")) { if (*p) return 0; *r = (int64_t)a * 12 + m; return 1; }
    if (*p++ != '-' || !saca(&p, &d) || d < 1 || d > 31) return 0;
    if (es_tipo(n, "date")) { if (*p) return 0; *r = dias_de(a, m, d); return 1; }
    if (es_tipo(n, "datetime-local")) { if ((*p != 'T' && *p != ' ') || (p++, !saca(&p, &h)) || *p++ != ':' || !saca(&p, &mi)) return 0; *r = dias_de(a, m, d) * 1440 + h * 60 + mi; return 1; }
    return 0;
}
static uint32_t largo16(const char *v) { uint32_t k = 0; for (; *v; v++) if (((uint8_t)*v & 0xC0) != 0x80) k += (uint8_t)*v >= 0xF0 ? 2 : 1; return k; }
int wf_validez(const struct wnode *n)
{
    int r = (n->f2 & F2_MALO) ? WFV_PROPIO : 0; char tmp[200]; const char *v = wf_valor(n, tmp, sizeof tmp), *a; int req = wd_attr(n, "required") != 0;
    if (n->tag == WT_BUTTON) return r;
    if (n->tag == WT_INPUT && es_tipo(n, "checkbox")) return r | (req && !(n->flags & WNF_CHECKED) ? WFV_FALTA : 0);
    if (n->tag == WT_INPUT && es_tipo(n, "radio")) {                    /* basta con que alguno del grupo lo pida y ninguno este elegido */
        const char *nm = wd_attr(n, "name"); const struct wnode *raiz = n, *f = 0; while (raiz->parent) { raiz = raiz->parent; if (!f && raiz->tag == WT_FORM) f = raiz; }
        int pide = req, hay = (n->flags & WNF_CHECKED) != 0; const struct wnode *top = f ? f : raiz;
        if (nm && *nm) for (struct wnode *q = (struct wnode *)top; q && !hay; q = wd_walk_next(q, top)) if (q->type == WN_ELEM && q->tag == WT_INPUT && q != n && es_tipo(q, "radio")) { const char *m = wd_attr(q, "name"); if (m && wu_streq(m, nm) && wd_formulario(q) == wd_formulario((struct wnode *)(uintptr_t)(const void *)n)) { if (wd_attr(q, "required")) pide = 1;      /* SOMA_1298: del mismo formulario: los de otro metido dentro no cuentan */ if (q->flags & WNF_CHECKED) hay = 1; } }
        return r | (pide && !hay ? WFV_FALTA : 0);
    }
    if (req && !*v) r |= WFV_FALTA;
    if (n->tag == WT_SELECT || !*v) return r;
    if ((a = wd_attr(n, "maxlength")) && wu_isdigit(*a) && (n->flags & WNF_EDITED) && (n->f2 & F2_TOCADO) && largo16(v) > (uint32_t)wu_atoi(a)) r |= WFV_LARGO;
    if ((a = wd_attr(n, "minlength")) && wu_isdigit(*a) && (n->flags & WNF_EDITED) && (n->f2 & F2_TOCADO) && largo16(v) < (uint32_t)wu_atoi(a)) r |= WFV_CORTO;
    if (n->tag != WT_INPUT) return r;
    if (es_tipo(n, "email")) { int ok = 1; if (wd_attr(n, "multiple")) { char t[256]; const char *p = v; while (*p && ok) { uint32_t k = 0; while (*p == ' ') p++; while (*p && *p != ',' && k < sizeof t - 1) t[k++] = *p++; while (k && t[k - 1] == ' ') k--; t[k] = 0; ok = correo_ok(t); if (*p == ',') p++; } } else ok = correo_ok(v); if (!ok) r |= WFV_TIPO; }
    if (es_tipo(n, "url") && !url_ok(v)) r |= WFV_TIPO;
    const char *t = wd_attr(n, "type");
    if ((a = wd_attr(n, "pattern")) && (!t || es_tipo(n, "text") || es_tipo(n, "search") || es_tipo(n, "tel") || es_tipo(n, "url") || es_tipo(n, "email") || es_tipo(n, "password")) && !patron_ok(a, v)) r |= WFV_PATRON;
    int64_t x, y;
    if (wf_numero(n, v, &x)) {
        int64_t base = 0; int hay = 0;
        if ((a = wd_attr(n, "min")) && wf_numero(n, a, &y)) { base = y; hay = 1; if (x < y) r |= WFV_POCO; }
        if ((a = wd_attr(n, "max")) && wf_numero(n, a, &y) && x > y) r |= WFV_MUCHO;
        if (es_tipo(n, "number") || es_tipo(n, "range")) { int64_t st = 1000; a = wd_attr(n, "step"); if (!(a && wu_strieq(a, "any"))) { if (a && wf_numero(n, a, &y) && y > 0) st = y; if (!hay) { const char *d = wd_attr(n, "value"); if (d && wf_numero(n, d, &y)) base = y; } if (st && (x - base) % st) r |= WFV_PASO; } }
    } else if (es_tipo(n, "number")) r |= WFV_ENTRADA;
    return r;
}
static int pide_texto(const struct wnode *n)                            /* campos donde se escribe */
{
    if (n->tag == WT_TEXTAREA) return 1;
    if (n->tag != WT_INPUT) return 0;
    static const char *const NO[] = { "checkbox", "radio", "submit", "button", "reset", "image", "file", "range", "color", "hidden", 0 };
    for (int i = 0; NO[i]; i++) if (es_tipo(n, NO[i])) return 0;
    return 1;
}
enum { PS_ACTIVE = 1, PS_TARGET = 2, PS_INVALID = 4, PS_VALID = 8, PS_VACIO = 16, PS_LEE = 32, PS_ESCRIBE = 64, PS_FUERA = 128, PS_DENTRO = 256, PS_MEDIAS = 512, PS_PIDE = 1024, PS_OPCIONAL = 2048, PS_FOCO_D = 4096, PS_FOCO_V = 8192, PS_UINV = 16384, PS_UVAL = 32768, PS_DEFECTO = 65536, PS_POP = 131072, PS_MODAL = 262144, PS_ABIERTO = 524288, PS_LLENA = 1048576 };
static int pseudo_estado(const char *nm)
{
    static const struct { const char *n; int b; } T[] = { { "active", PS_ACTIVE }, { "target", PS_TARGET }, { "invalid", PS_INVALID }, { "valid", PS_VALID }, { "placeholder-shown", PS_VACIO }, { "read-only", PS_LEE }, { "read-write", PS_ESCRIBE }, { "out-of-range", PS_FUERA },
        { "in-range", PS_DENTRO }, { "indeterminate", PS_MEDIAS }, { "required", PS_PIDE }, { "optional", PS_OPCIONAL }, { "focus-within", PS_FOCO_D }, { "focus-visible", PS_FOCO_V }, { "user-invalid", PS_UINV }, { "user-valid", PS_UVAL }, { "default", PS_DEFECTO }, { "popover-open", PS_POP }, { "modal", PS_MODAL }, { "fullscreen", PS_LLENA }, { "-webkit-full-screen", PS_LLENA }, { "open", PS_ABIERTO }, { 0, 0 } };
    for (int i = 0; T[i].n; i++) if (wu_streq(T[i].n, nm)) return T[i].b;
    return 0;
}
static int en_editable(const struct wnode *n, int justo)                 /* contenteditable: justo = el que lo es, no lo de dentro */
{
    for (const struct wnode *a = n; a; a = a->parent) { const char *v = a->type == WN_ELEM ? wd_attr(a, "contenteditable") : 0; if (v) return !wu_strieq(v, "false") && (!justo || a == n); }
    return 0;
}
static int ps_cumple(uint32_t e, struct wnode *n)
{
    int ctl = n->tag == WT_INPUT || n->tag == WT_SELECT || n->tag == WT_TEXTAREA;
    if ((e & PS_ACTIVE) && !(n->f2 & F2_ACTIVO)) return 0;
    if ((e & PS_TARGET) && !(n->f2 & F2_DESTINO)) return 0;
    if ((e & PS_FOCO_D) && !(n->f2 & F2_FOCO_D)) return 0;
    if ((e & PS_FOCO_V) && !((n->flags & WNF_FOCUS) && ((n->f2 & F2_FOCO_V) || pide_texto(n) || en_editable(n, 1)))) return 0;
    if ((e & PS_VACIO) && !(pide_texto(n) && wd_attr(n, "placeholder") && !*wf_valor(n, 0, 0))) return 0;
    if ((e & PS_PIDE) && !(ctl && wd_attr(n, "required"))) return 0;
    if ((e & PS_OPCIONAL) && !(ctl && !wd_attr(n, "required"))) return 0;
    if (e & (PS_LEE | PS_ESCRIBE)) { int w = (pide_texto(n) && !wd_attr(n, "readonly") && !wf_deshabilitado(n)) || en_editable(n, 0); if (((e & PS_ESCRIBE) && !w) || ((e & PS_LEE) && w)) return 0; }
    if ((e & PS_MEDIAS) && !((n->tag == WT_INPUT && (n->f2 & F2_MEDIAS)) || (n->tag == WT_PROGRESS && !wd_attr(n, "value")))) return 0;
    if ((e & PS_DEFECTO) && !(wd_attr(n, "checked") || (n->tag == WT_OPTION && wd_attr(n, "selected")) || es_tipo(n, "submit"))) return 0;
    if ((e & PS_POP) && !(n->f2 & F2_POP)) return 0;
    if ((e & PS_MODAL) && !(n->f2 & F2_MODAL)) return 0;
    if ((e & PS_LLENA) && !(n->f3 & F3_LLENA)) return 0;
    if ((e & PS_ABIERTO) && !((n->tag == WT_DETAILS || n->tag == WT_DIALOG) && wd_attr(n, "open"))) return 0;
    if (e & (PS_INVALID | PS_VALID | PS_UINV | PS_UVAL | PS_FUERA | PS_DENTRO)) {
        int v = 0, cand = wf_candidato(n);
        if (n->tag == WT_FORM || n->tag == WT_FIELDSET) { cand = 1; for (struct wnode *q = n; q && !v; q = wd_walk_next(q, n)) if (q != n && q->type == WN_ELEM && wf_candidato(q)) v = wf_validez(q); }
        else if (cand) v = wf_validez(n);
        if (!cand) return 0;
        if ((e & (PS_INVALID | PS_UINV)) && !v) return 0;
        if ((e & (PS_VALID | PS_UVAL)) && v) return 0;
        if ((e & (PS_UINV | PS_UVAL)) && !(n->f2 & F2_TOCADO)) return 0;
        if (e & (PS_FUERA | PS_DENTRO)) { if (!wd_attr(n, "min") && !wd_attr(n, "max")) return 0; int f = (v & (WFV_POCO | WFV_MUCHO)) != 0; if (((e & PS_FUERA) && !f) || ((e & PS_DENTRO) && f)) return 0; }
    }
    return 1;
}
/* lo que se le dice a la persona, en espanol */
void wf_mensaje(const struct wdoc *d, const struct wnode *n, int v, struct wb *b)
{
    char t[24]; const char *a; if (!v) return;
    if (v & WFV_PROPIO) { wb_add(b, d ? wd_aviso(d, n) : ""); return; }
    if (v & WFV_FALTA) { wb_add(b, n->tag == WT_SELECT ? "Selecciona un elemento de la lista." : es_tipo(n, "checkbox") ? "Marca esta casilla para continuar." : es_tipo(n, "radio") ? "Selecciona una de estas opciones." : es_tipo(n, "file") ? "Selecciona un archivo." : "Rellena este campo."); return; }
    if (v & WFV_TIPO) { wb_add(b, es_tipo(n, "email") ? "Introduce una direcci\303\263n de correo v\303\241lida, como nombre@ejemplo.com." : "Introduce una direcci\303\263n web completa, como https://ejemplo.com."); return; }
    if (v & WFV_PATRON) { wb_add(b, "El formato no es el que se pide."); if ((a = wd_attr(n, "title")) && *a) { wb_addc(b, ' '); wb_add(b, a); } return; }
    if (v & (WFV_LARGO | WFV_CORTO)) { char tmp[8]; a = wd_attr(n, v & WFV_LARGO ? "maxlength" : "minlength"); wb_add(b, v & WFV_LARGO ? "Como mucho, " : "Como m\303\255nimo, "); wb_add(b, a ? a : ""); wb_add(b, " caracteres (ahora hay "); int k = wu_itoa((int)largo16(wf_valor(n, tmp, sizeof tmp)), t); t[k] = 0; wb_add(b, t); wb_add(b, ")."); return; }
    if (v & (WFV_POCO | WFV_MUCHO)) {
        a = wd_attr(n, v & WFV_POCO ? "min" : "max"); if (!a) a = ""; int f = es_tipo(n, "date") && wu_strlen(a) == 10;
        wb_add(b, v & WFV_POCO ? "El valor debe ser igual o posterior a " : "El valor debe ser igual o anterior a "); if (es_tipo(n, "number") || es_tipo(n, "range")) { b->len = 0; wb_add(b, v & WFV_POCO ? "El valor debe ser " : "El valor debe ser "); wb_add(b, a); wb_add(b, v & WFV_POCO ? " o m\303\241s." : " o menos."); return; }
        if (f) { wb_addn(b, a + 8, 2); wb_addc(b, '/'); wb_addn(b, a + 5, 2); wb_addc(b, '/'); wb_addn(b, a, 4); } else wb_add(b, a);
        wb_addc(b, '.'); return;
    }
    if (v & WFV_PASO) { wb_add(b, "Ese valor no es uno de los permitidos."); return; }
    wb_add(b, "Introduce un n\303\272mero.");
}
