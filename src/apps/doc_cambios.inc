/* SOMA_1060_CAMBIOS: el control de cambios del Procesador de textos (parte de doc_core.c: nucleo puro).
 *
 * Con d->marcar puesto, lo que se escribe queda marcado como insertado y lo que se borra no se quita: queda marcado como borrado, con
 * quien y cuando (d->rev). La marca va en el atributo de cada caracter (ins, del: numero de revision + 1), como los vinculos y los
 * comentarios, asi que sigue al texto en todo lo que se edite, se copia al deshacer y se guarda. Un caracter puede llevar las dos (lo que
 * inserto uno y borro otro). La marca de fin de parrafo (partir uno en dos, unir dos) va en el parrafo: mins, mdel.
 *
 * d->rastreo es la revision con la que se marca ahora (+ 1); 0 = se edita sin marcar (y lo que se escribe junto a algo marcado no
 * hereda la marca); DC_REV_CRUDO = los lectores de archivos: cada cosa entra con las marcas que trae. */

int dc_rev_nueva(struct dc_doc *d, const char *autor, const char *fecha)
{
    struct dc_rev x; dz(&x, sizeof x); com_cad(x.autor, sizeof x.autor, autor); com_cad(x.fecha, sizeof x.fecha, fecha);
    for (uint32_t k = d->nrev; k-- > 0; ) if (url_igual(d->rev[k].autor, x.autor, (uint32_t)ds(x.autor)) && url_igual(d->rev[k].fecha, x.fecha, (uint32_t)ds(x.fecha))) return (int)k;
    if (d->nrev >= DC_REV_MAX) {                                      /* llena: la ultima de ese autor (la fecha, menos exacta) */
        for (uint32_t k = d->nrev; k-- > 0; ) if (url_igual(d->rev[k].autor, x.autor, (uint32_t)ds(x.autor))) return (int)k;
        return -1;
    }
    if (d->nrev == d->caprev) {
        uint32_t nc = d->caprev ? d->caprev * 2 : 8; if (nc > DC_REV_MAX) nc = DC_REV_MAX;
        struct dc_rev *r = (struct dc_rev *)hj_alloc(nc * (uint32_t)sizeof *r); if (!r) return -1;
        if (d->rev) { dm(r, d->rev, d->nrev * (uint32_t)sizeof *r); hj_free(d->rev); }
        d->rev = r; d->caprev = nc;
    }
    d->rev[d->nrev] = x;
    return (int)d->nrev++;
}
static int rev_mia(const struct dc_doc *d, uint16_t r) { return r && r <= d->nrev && !d->rev[r - 1].autor[0]; }
/* el atributo con el que entra un texto: marcado como insertado ahora, o sin marcas */
static uint16_t rev_entra(struct dc_doc *d, uint16_t f)
{
    if (d->rastreo == DC_REV_CRUDO) return f;
    uint16_t r = d->rastreo <= d->nrev ? d->rastreo : 0;
    if (!r && f < DC_ATR_FIJOS) return f;
    struct dc_atr a = *dc_atr_de(d, f); if (a.ins == r && !a.del) return f;
    a.ins = r; a.del = 0; return dc_atr_id(d, &a);
}
/* borrar marcando: de atras a delante, para que las posiciones de delante sigan valiendo */
static void rev_borra(struct dc_doc *d, struct dc_pos a, struct dc_pos b)
{
    uint16_t r = d->rastreo;
    for (uint32_t i = b.p + 1; i-- > a.p; ) {
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : d->p[i].n;
        while (o1 > o0) {
            const struct dc_par *p = &d->p[i]; uint16_t f = p->f[o1 - 1]; uint32_t o = o1 - 1;
            while (o > o0 && p->f[o - 1] == f) o--;
            const struct dc_atr *x = dc_atr_de(d, f); struct dc_pos u = { i, o }, v = { i, o1 };
            if (rev_mia(d, x->ins)) (void)borra_tramo(d, u, v);         /* lo que yo mismo acababa de insertar se borra de verdad */
            else if (!x->del) (void)dc_pon(d, u, v, DCC_DEL, r);
            o1 = o;
        }
        if (i < b.p && i + 1 < d->np && mismo_sitio(&d->p[i], &d->p[i + 1])) {     /* su fin de parrafo */
            struct dc_par *p = &d->p[i];
            if (rev_mia(d, p->mins)) { struct dc_pos x = { i, p->n }, y = { i + 1, 0 }; une_par(d, x, y); }
            else if (!p->mdel) p->mdel = r;
        }
    }
}
int dc_borrado(const struct dc_doc *d, const struct dc_par *p, uint32_t o) { return o < p->n && p->f[o] >= DC_ATR_FIJOS && dc_atr_de(d, p->f[o])->del != 0; }
static int rev_toca(const struct dc_doc *d, const struct dc_par *p, uint32_t a, uint32_t b) { for (; a < b; a++) if (dc_borrado(d, p, a)) return 1; return 0; }

int dc_cam_resuelve(struct dc_doc *d, struct dc_pos a, struct dc_pos b, int acepta)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b);
    if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    int hecho = 0; uint16_t ras = d->rastreo; d->rastreo = 0;
    int todo = !a.p && !a.o && b.p + 1 == d->np && b.o == d->p[b.p].n;
    for (uint32_t i = b.p + 1; i-- > a.p; ) {
        uint32_t o0 = i == a.p ? a.o : 0, o1 = i == b.p ? b.o : d->p[i].n;
        while (o1 > o0) {
            const struct dc_par *p = &d->p[i]; uint16_t f = p->f[o1 - 1]; uint32_t o = o1 - 1;
            while (o > o0 && p->f[o - 1] == f) o--;
            const struct dc_atr *x = dc_atr_de(d, f); struct dc_pos u = { i, o }, v = { i, o1 };
            if (x->ins || x->del) {
                hecho = 1;
                if (acepta ? x->del != 0 : x->ins != 0) (void)borra_tramo(d, u, v);
                else { (void)dc_pon(d, u, v, DCC_INS, 0); (void)dc_pon(d, u, v, DCC_DEL, 0); }
            }
            o1 = o;
        }
        struct dc_par *p = &d->p[i];
        if ((i < b.p || todo) && (p->mins || p->mdel)) {
            int quita = acepta ? p->mdel != 0 : p->mins != 0;
            p->mins = p->mdel = 0; hecho = 1;
            if (quita && i + 1 < d->np && mismo_sitio(p, &d->p[i + 1])) { struct dc_pos x = { i, p->n }, y = { i + 1, 0 }; une_par(d, x, y); }
        }
    }
    d->rastreo = ras; return hecho;
}
int dc_cam_hay(const struct dc_doc *d)
{
    if (!d->nrev) return 0;
    for (uint32_t i = 0; i < d->np; i++) {
        const struct dc_par *p = &d->p[i]; if (p->mins || p->mdel) return 1;
        for (uint32_t o = 0; o < p->n; o++) if (p->f[o] >= DC_ATR_FIJOS && (!o || p->f[o] != p->f[o - 1])) { const struct dc_atr *x = dc_atr_de(d, p->f[o]); if (x->ins || x->del) return 1; }
    }
    return 0;
}
/* un cambio es un tramo seguido con la misma clase (insertado, borrado) y el mismo autor. La marca en (i, o): la del caracter o, en o == n, la del fin del parrafo */
static void rev_en(const struct dc_doc *d, uint32_t i, uint32_t o, uint16_t *ins, uint16_t *del)
{
    const struct dc_par *p = &d->p[i];
    if (o < p->n) { const struct dc_atr *x = dc_atr_de(d, p->f[o]); *ins = x->ins; *del = x->del; } else { *ins = p->mins; *del = p->mdel; }
    if (*ins > d->nrev) *ins = 0;
    if (*del > d->nrev) *del = 0;
}
static int rev_clase(const struct dc_doc *d, uint16_t i1, uint16_t d1, uint16_t i2, uint16_t d2)
{
    if (!i1 != !i2 || !d1 != !d2) return 0;
    uint16_t x = d1 ? d1 : i1, y = d2 ? d2 : i2; if (!x || x == y) return 1;
    const char *u = d->rev[x - 1].autor, *v = d->rev[y - 1].autor; return url_igual(u, v, (uint32_t)ds(v));
}
static int rev_sig(const struct dc_doc *d, uint32_t *i, uint32_t *o) { if (*o < d->p[*i].n) { *o = dc_sig(&d->p[*i], *o); return 1; } if (*i + 1 >= d->np) return 0; ++*i; *o = 0; return 1; }
static int rev_ant(const struct dc_doc *d, uint32_t *i, uint32_t *o) { if (*o) { *o = dc_ant(&d->p[*i], *o); return 1; } if (!*i) return 0; --*i; *o = d->p[*i].n; return 1; }
static int rev_tramo(const struct dc_doc *d, uint32_t i, uint32_t o, struct dc_cam *c)
{
    uint16_t in, de; rev_en(d, i, o, &in, &de); if (!in && !de) return 0;
    c->ins = in; c->del = de;
    uint32_t i0 = i, o0 = o, i1 = i, o1 = o; uint16_t x, y;
    for (uint32_t k = i, q = o; rev_ant(d, &k, &q); i0 = k, o0 = q) { rev_en(d, k, q, &x, &y); if (!rev_clase(d, in, de, x, y)) break; }
    for (;;) { if (!rev_sig(d, &i1, &o1)) { i1 = d->np - 1; o1 = d->p[i1].n; break; } rev_en(d, i1, o1, &x, &y); if (!rev_clase(d, in, de, x, y)) break; }
    c->a.p = i0; c->a.o = o0; c->b.p = i1; c->b.o = o1; return 1;
}
int dc_cam_en(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c)
{
    if (!d->nrev) return 0;
    x = dc_ajusta(d, x); if (rev_tramo(d, x.p, x.o, c)) return 1;
    uint32_t i = x.p, o = x.o; return x.o && rev_ant(d, &i, &o) && rev_tramo(d, i, o, c);
}
int dc_cam_sig(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c)
{
    if (!d->nrev) return 0;
    x = dc_ajusta(d, x); uint32_t i = x.p, o = x.o;
    do { uint16_t in, de; rev_en(d, i, o, &in, &de); if ((in || de) && rev_tramo(d, i, o, c)) return 1; } while (rev_sig(d, &i, &o));
    return 0;
}
int dc_cam_ant(const struct dc_doc *d, struct dc_pos x, struct dc_cam *c)
{
    if (!d->nrev) return 0;
    x = dc_ajusta(d, x); uint32_t i = x.p, o = x.o;
    while (rev_ant(d, &i, &o)) { uint16_t in, de; rev_en(d, i, o, &in, &de); if ((in || de) && rev_tramo(d, i, o, c)) return 1; }
    return 0;
}
uint32_t dc_cam_cuantos(const struct dc_doc *d)
{
    uint32_t n = 0; struct dc_pos x = { 0, 0 }; struct dc_cam c;
    while (dc_cam_sig(d, x, &c)) { n++; if (dc_pos_cmp(c.b, x) <= 0) break; x = c.b; if (x.p + 1 == d->np && x.o == d->p[x.p].n) break; }
    return n;
}
int dc_final(struct dc_doc *o, const struct dc_doc *d)
{
    if (dc_copia(o, d)) return -1;
    struct dc_pos a = { 0, 0 }; (void)dc_cam_resuelve(o, a, dc_fin(o), 1);
    if (o->rev) hj_free(o->rev);
    o->rev = 0; o->nrev = o->caprev = 0; o->marcar = 0; o->rastreo = 0; return 0;
}
/* el parrafo i sin lo borrado, para ensenarlo suelto (textos ver, la oficina de SOMA). 1 si o lleva uno propio, que se suelta con dc_par_suelta; 0: vale el del documento */
int dc_par_final(struct dc_par *o, const struct dc_doc *d, uint32_t i)
{
    const struct dc_par *p = &d->p[i]; if (!d->nrev || !rev_toca(d, p, 0, p->n)) return 0;
    *o = *p; o->t = 0; o->f = 0; o->n = o->cap = 0; if (!par_hueco(o, p->n)) return 0;
    for (uint32_t q = 0; q < p->n; q++) if (!dc_borrado(d, p, q)) { o->t[o->n] = p->t[q]; o->f[o->n++] = p->f[q]; }
    o->t[o->n] = 0; return 1;
}
void dc_par_suelta(struct dc_par *o) { par_libera(o); }
