/* SOMA_1331_ESCRIBE: document.write en su sitio: justo detras del script que lo llama. Incluido en web_html.c.
 *
 * SOMA lee la pagina entera antes de ejecutar sus scripts. Cuando uno escribe, se aparta lo que el analizador aun no habria leido (lo que va detras del script, a cada altura), se sigue
 * leyendo desde ahi con lo que escriba, y al acabar el script lo apartado se pone donde el analizador lo habria dejado: detras de lo escrito o, si se ha quedado una etiqueta abierta, dentro. Un
 * "<div>" escrito por un script y su "</div>" escrito por otro encierran lo que hay entre los dos, como en un navegador. Mientras tanto el script no ve lo de detras, que tampoco lo veria.
 *
 * Un script en linea escrito corre en el acto. Uno con direccion corre en su turno (web_page.c), y lo que se haya escrito detras de el espera a que acabe (d->tras). */
struct wescribe {
    struct ps s; struct wb cola;                                  /* cola: lo que ha quedado a medias ("<scr") */
    struct { struct wnode *a, *resto; } niv[MAX_DEPTH + 4]; int n;        /* de fuera a dentro: un antepasado del script y lo suyo que aun no se ha leido */
    int cuerpo;                                                           /* desde la cabecera: el nivel que guarda lo del cuerpo; -1 = no */
};
static void esc_aparta(struct wescribe *e, struct wnode *a, struct wnode *desde)
{
    struct wnode *r = wd_new_elem(e->s.d, "#resto", 6); e->niv[e->n].a = a; e->niv[e->n].resto = r; e->n++; if (!r) return;
    for (struct wnode *k = desde, *q; k; k = q) { q = k->next; if (k == e->s.d->body && a == e->s.d->html) continue; wd_remove(k); wd_append(r, k); }
}
static struct wescribe *esc_abre(struct wdoc *d, struct wnode *s)
{
    struct wnode *c[MAX_DEPTH + 4]; int n = 0; for (struct wnode *a = s->parent; a; a = a->parent) { if (n >= MAX_DEPTH) return 0; c[n++] = a; }
    if (n < 2 || c[n - 1] != d->root || c[n - 2] != d->html) return 0;      /* un script que no esta en la pagina */
    struct wescribe *e = (struct wescribe *)kmalloc(sizeof *e); if (!e) return 0;
    memset(e, 0, sizeof *e); e->s.d = d; e->s.keep_comments = 1; e->s.escribe = 1; e->cuerpo = -1;
    int en = 0; for (int i = n - 1; i >= 0; i--) { e->s.stk[e->s.sp++] = c[i]; en |= c[i] == d->body; }
    e->s.body_started = en; if (!d->head) e->s.fin_cab = 1;
    for (int i = n - 2; i >= 0; i--) esc_aparta(e, c[i], (i ? c[i - 1] : s)->next);
    if (!en && d->body) { e->cuerpo = e->n; esc_aparta(e, d->body, d->body->first); }
    d->esc = e; return e;
}
int wd_escribe(struct wdoc *d, struct wnode *s, const char *html, uint32_t len, struct wnode **guion, struct wb *resto)
{
    if (d->tras && d->tras != s) { wb_addn(&d->tras_t, html, len); return 0; }             /* el analizador espera a un <script src> escrito antes: esto va detras */
    struct wescribe *e = d->esc ? d->esc : esc_abre(d, s); if (!e) return -1;
    if (e->cola.len) { wb_addn(&e->cola, html, len); html = e->cola.p; len = e->cola.len; }
    const char *suyo = html; html = wd_sin_cr(html, &len); struct wb q = {0, 0, 0, 0};
    e->s.trozo = 1; e->s.resto = 0; e->s.guion = 0; parse_core(&e->s, html, len);
    if (e->s.resto) wb_addn(e->s.guion ? resto : &q, e->s.resto, len - (uint32_t)(e->s.resto - html));
    if (html != suyo) kfree((void *)(uintptr_t)html);
    wb_free(&e->cola); e->cola = q; *guion = e->s.guion; if (!e->s.guion) return 0;
    if (!wd_attr(e->s.guion, "src")) return 1;
    if (d->tras) wb_addn(resto, d->tras_t.p ? d->tras_t.p : "", d->tras_t.len);      /* lo escribe uno que tambien venia escrito: lo que esperaba por el, detras */
    d->tras = e->s.guion; wb_free(&d->tras_t); d->tras_t = *resto; memset(resto, 0, sizeof *resto); return 0;
}
void wd_escribe_fin(struct wdoc *d)
{
    struct wescribe *e = d->esc; if (!e) return;
    d->esc = 0; if (e->cola.len && e->cola.p) { e->s.trozo = e->s.escribe = 0; parse_core(&e->s, e->cola.p, e->cola.len); }
    for (int z = 0; z < e->n; z++) {                                      /* de dentro a fuera; lo del cuerpo, si se ha escrito desde la cabecera, lo ultimo */
        const int i = e->cuerpo < 0 ? e->n - 1 - z : z == e->n - 1 ? e->cuerpo : e->n - 2 - z;
        struct wnode *a = e->niv[i].a, *r = e->niv[i].resto, *t = cur(&e->s); int esta = 0; if (!r) continue;
        for (int k = 1; k < e->s.sp; k++) esta |= e->s.stk[k] == a;
        const int dentro = i == (e->cuerpo >= 0 ? e->cuerpo - 1 : e->n - 1);      /* lo que iba justo detras del script: a lo ultimo que este abierto */
        if (i == e->cuerpo) { if (!e->s.body_started) t = a; }             /* no se ha llegado al cuerpo: lo suyo, en el */
        else if (esta && !dentro) t = a;
        if (t->type == WN_DOC) t = a;
        struct wnode *ref = t == d->html && d->body && d->body->parent == t && i != e->cuerpo && a != d->html ? d->body : 0;
        while (r->first) { struct wnode *k = r->first; wd_remove(k); wd_insert_before(t, k, ref); }
    }
    wb_free(&e->cola); wb_free(&e->s.txt); kfree(e);
}
