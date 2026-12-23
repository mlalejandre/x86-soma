/* SOMA_1061_COMPARA: llevar un documento (o un trozo) a ser como otro cambiando solo lo que cambia (parte de doc_core.c: nucleo puro).
 *
 * Con el control de cambios (1060) da lo que hay de uno a otro como cambios marcados: comparar dos versiones, o la correccion de la IA palabra por
 * palabra en vez de un parrafo tachado y otro nuevo. Sin el, reemplaza sin tocar el formato, los vinculos ni los comentarios de lo que sigue igual.
 *
 * Dos pasos, los dos con la subsecuencia comun de mas peso: primero se emparejan los parrafos (iguales, o parecidos por las palabras que
 * comparten) y despues, dentro de cada pareja, las palabras. Los cambios se hacen de atras a delante: las posiciones de delante no se mueven. */
#define CP_CELDAS (4u << 20)                                          /* tope de la tabla de cada paso (4 MiB): por encima, por tramos */
struct cp_par { uint32_t p, o0, o1, h, sig[8]; uint8_t celda; };
static int cp_letra(uint8_t c) { return c >= 0x80 || (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_'; }
static int cp_propio(const char *t, uint32_t n, uint32_t o) { return o + 3 <= n && (uint8_t)t[o] >= 0xEE && (uint8_t)t[o] <= 0xEF && (img_cp(t + o) >= 0 || nota_cp(t + o) >= 0 || ((uint8_t)t[o] == 0xEE && (uint8_t)t[o + 1] == 0x80)); }
/* la ficha que empieza en o: una palabra, un campo, imagen o nota, o un caracter suelto; devuelve donde acaba */
static uint32_t cp_ficha(const char *t, uint32_t n, uint32_t o)
{
    if (cp_propio(t, n, o)) return o + 3;
    if (!cp_letra((uint8_t)t[o])) return o + 1;
    while (o < n && ((cp_letra((uint8_t)t[o]) && !cp_propio(t, n, o)) || ((t[o] == ',' || t[o] == '.') && o + 1 < n && t[o - 1] >= '0' && t[o - 1] <= '9' && t[o + 1] >= '0' && t[o + 1] <= '9'))) o++;   /* 1.250,75 es una */
    return o;
}
static uint32_t cp_hash(const char *t, uint32_t n)
{
    if (n == 3 && img_cp(t) >= 0) return 7;                           /* una imagen por otra, una nota por otra: la misma ficha (se queda la que hay) */
    if (n == 3 && nota_cp(t) >= 0) return 11;
    uint32_t h = 2166136261u; for (uint32_t i = 0; i < n; i++) h = (h ^ (uint8_t)t[i]) * 16777619u; h ^= h >> 15; return h ? h : 1; }
static void cp_par_pon(struct cp_par *c, const struct dc_doc *d, uint32_t p, uint32_t o0, uint32_t o1)
{
    dz(c, sizeof *c); c->p = p; c->o0 = o0; c->o1 = o1; c->celda = d->p[p].tabla != 0; const char *t = d->p[p].t; c->h = cp_hash(t + o0, o1 - o0);
    for (uint32_t o = o0, e; o < o1; o = e) { e = cp_ficha(t, o1, o); if (e - o < 2 && !cp_letra((uint8_t)t[o])) continue; uint32_t h = cp_hash(t + o, e - o); c->sig[h >> 29] |= 1u << (h & 31); }
}
static uint32_t cp_bits(uint32_t v) { v -= v >> 1 & 0x55555555u; v = (v & 0x33333333u) + (v >> 2 & 0x33333333u); return ((v + (v >> 4)) & 0x0F0F0F0Fu) * 0x01010101u >> 24; }
static int cp_mismo(const struct dc_doc *d, const struct cp_par *a, const struct dc_doc *x, const struct cp_par *b)
{
    if (a->h != b->h || a->o1 - a->o0 != b->o1 - b->o0) return 0;
    for (uint32_t i = 0; i < a->o1 - a->o0; i++) if (d->p[a->p].t[a->o0 + i] != x->p[b->p].t[b->o0 + i]) return 0;
    return 1;
}
/* cuanto vale emparejarlos: 0 = no */
static uint32_t cp_vale(const struct dc_doc *d, const struct cp_par *a, const struct dc_doc *x, const struct cp_par *b)
{
    if (a->celda != b->celda) return 0;
    if (cp_mismo(d, a, x, b)) return a->o1 > a->o0 ? 1000 : 300;
    uint32_t c = 0, na = 0, nb = 0; for (int k = 0; k < 8; k++) { c += cp_bits(a->sig[k] & b->sig[k]); na += cp_bits(a->sig[k]); nb += cp_bits(b->sig[k]); }
    if (!na || !nb) return a->celda ? 200 : 0;
    uint32_t s = 2000 * c / (na + nb); return s >= 400 ? s - s / 10 : a->celda ? 200 : 0;
}
/* la subsecuencia comun de mas peso entre [0, n) y [0, m): pone en r[i] la pareja de i + 1 (0 = ninguna). vale(i, j) = peso o 0. 0 = bien */
struct cp_ctx { const struct dc_doc *d, *x; const struct cp_par *a, *b; const uint32_t *fa, *fb; const uint8_t *la, *lb; };
static uint32_t cp_peso(const struct cp_ctx *c, uint32_t i, uint32_t j) { return c->a ? cp_vale(c->d, &c->a[i], c->x, &c->b[j]) : c->fa[i] == c->fb[j] ? (c->la[i] ? 10 : 1) : 0; }
static int cp_seguro(const struct cp_ctx *c, uint32_t i, uint32_t j) { return c->a ? cp_mismo(c->d, &c->a[i], c->x, &c->b[j]) && c->a[i].celda == c->b[j].celda : c->fa[i] == c->fb[j]; }
static int cp_comun(const struct cp_ctx *c, uint32_t n, uint32_t m, uint32_t *r)
{
    for (uint32_t i = 0; i < n; i++) r[i] = 0;
    uint32_t i0 = 0, j0 = 0;
    for (;;) {
        while (i0 < n && j0 < m && cp_seguro(c, i0, j0)) { r[i0] = j0 + 1; i0++; j0++; }
        while (n > i0 && m > j0 && cp_seguro(c, n - 1, m - 1)) { r[n - 1] = m; n--; m--; }
        uint32_t N = n - i0, M = m - j0; if (!N || !M) return 0;
        uint32_t A = N, B = M;                                         /* muy grande: un tramo cada vez (lo de mas alla se mira despues) */
        if ((uint64_t)(N + 1) * (M + 1) > CP_CELDAS) { A = N < 1500 ? N : 1500; B = M < 1500 ? M : 1500; }
        uint32_t *v = (uint32_t *)hj_alloc((B + 1) * 8u); uint8_t *t = (uint8_t *)hj_alloc((A + 1) * (B + 1));
        if (!v || !t) { if (v) hj_free(v); if (t) hj_free(t); return -1; }
        uint32_t *ant = v, *act = v + B + 1; for (uint32_t j = 0; j <= B; j++) { ant[j] = 0; t[j] = 2; }
        for (uint32_t i = 1; i <= A; i++) {
            act[0] = 0; t[i * (B + 1)] = 1;
            for (uint32_t j = 1; j <= B; j++) {
                uint32_t w = cp_peso(c, i0 + i - 1, j0 + j - 1), x = ant[j], y = act[j - 1], z = w ? ant[j - 1] + w : 0;
                if (w && z >= x && z >= y) { act[j] = z; t[i * (B + 1) + j] = 3; } else if (x >= y) { act[j] = x; t[i * (B + 1) + j] = 1; } else { act[j] = y; t[i * (B + 1) + j] = 2; }
            }
            uint32_t *q = ant; ant = act; act = q;
        }
        uint32_t i = A, j = B, ui = 0, uj = 0, parte = A < N || B < M;
        while (i && j) { uint8_t k = t[i * (B + 1) + j]; if (k == 3) { r[i0 + i - 1] = j0 + j; if (!ui) { ui = i; uj = j; } i--; j--; } else if (k == 1) i--; else j--; }
        hj_free(v); hj_free(t);
        if (!parte) return 0;
        if (!ui) { ui = A; uj = B; }                                   /* nada en comun en el tramo: se pasa entero */
        i0 += ui; j0 += uj;
    }
}
/* el trozo [o0, o1) del parrafo j de x, en at. hereda: con la letra de donde entra (lo que contesta la IA); si no, con la suya */
static void cp_mete(struct dc_doc *d, struct dc_pos at, const struct dc_doc *x, uint32_t j, uint32_t o0, uint32_t o1, int hereda)
{
    if (o1 <= o0) return;
    const struct dc_par *s = &x->p[j];
    if (hereda) {
        struct dc_atr a = *dc_atr_de(d, dc_formato_en(d, at)); a.com = 0;
        if (a.enl) { const struct dc_par *p = &d->p[at.p]; if (at.o >= p->n || dc_atr_de(d, p->f[at.o])->enl != a.enl) a.enl = 0; }   /* detras de un vinculo no lo alarga */
        (void)dc_inserta(d, at, s->t + o0, o1 - o0, dc_atr_id(d, &a)); return;
    }
    struct dc_par q = *s; q.t = s->t + o0; q.f = s->f + o0; q.n = o1 - o0; (void)pega_par(d, at, x, &q);
}
/* un parrafo emparejado con otro parecido: palabra por palabra */
static int cp_palabras(struct dc_doc *d, const struct cp_par *a, const struct dc_doc *x, const struct cp_par *b, int hereda)
{
    const char *ta = d->p[a->p].t, *tb = x->p[b->p].t; uint32_t na = 0, nb = 0, cap = (a->o1 - a->o0) + (b->o1 - b->o0) + 4;
    uint32_t *m = (uint32_t *)hj_alloc(cap * 20u + 64); uint8_t *le = (uint8_t *)hj_alloc(cap + 8); if (!m || !le) { if (m) hj_free(m); if (le) hj_free(le); return -1; }
    uint32_t *ha = m, *pa = ha + cap, *hb = pa + cap, *pb = hb + cap, *r = pb + cap; uint8_t *la = le, *lb;
    for (uint32_t o = a->o0, e; o < a->o1; o = e) { e = cp_ficha(ta, a->o1, o); if (e > a->o1) e = a->o1; ha[na] = cp_hash(ta + o, e - o); la[na] = (uint8_t)cp_letra((uint8_t)ta[o]); pa[na++] = o; }
    lb = le + na; for (uint32_t o = b->o0, e; o < b->o1; o = e) { e = cp_ficha(tb, b->o1, o); if (e > b->o1) e = b->o1; hb[nb] = cp_hash(tb + o, e - o); lb[nb] = (uint8_t)cp_letra((uint8_t)tb[o]); pb[nb++] = o; }
    pa[na] = a->o1; pb[nb] = b->o1;
    struct cp_ctx c; dz(&c, sizeof c); c.fa = ha; c.fb = hb; c.la = la; c.lb = lb; int mal = cp_comun(&c, na, nb, r);
    if (!mal) {
        /* un hueco igual sin letras (un espacio, una coma) entre dos cambios no se deja suelto: se ve mejor un cambio que tres */
        for (uint32_t i = 0; i < na; ) {
            if (!r[i]) { i++; continue; }
            uint32_t e = i, letras = 0; while (e < na && r[e] && (e == i || r[e] == r[e - 1] + 1)) letras |= la[e++];
            int antes = i > 0 && (!r[i - 1] || r[i] > r[i - 1] + 1), desp = e < na ? !r[e] || r[e] > r[e - 1] + 1 : r[e - 1] < nb;
            if (!letras && antes && desp) for (uint32_t k = i; k < e; k++) r[k] = 0;
            i = e;
        }
        uint32_t fin = na, finb = nb;
        for (uint32_t i = na + 1; i-- > 0; ) {                         /* de atras a delante: entre dos parejas seguidas, lo que sobra y lo que falta */
            uint32_t q = i ? r[i - 1] : 0; if (i && !q) continue;
            struct dc_pos u = { a->p, pa[i] }, v = { a->p, pa[fin] };
            if (fin > i || finb > q) {
                cp_mete(d, v, x, b->p, pb[q], pb[finb], hereda);
                if (hereda) for (uint32_t k = fin; k-- > i; ) { if (cp_propio(d->p[a->p].t, d->p[a->p].n, pa[k])) continue; struct dc_pos u1 = { a->p, pa[k] }, v1 = { a->p, pa[k + 1] }; (void)dc_borra(d, u1, v1); }   /* la IA no ve las imagenes ni los campos: no los quita */
                else if (fin > i) (void)dc_borra(d, u, v);
            }
            if (i) { fin = i - 1; finb = q - 1; }
        }
    }
    hj_free(m); hj_free(le); return mal;
}
int dc_compara(struct dc_doc *d, struct dc_pos a, struct dc_pos b, const struct dc_doc *x, int hereda)
{
    a = dc_ajusta(d, a); b = dc_ajusta(d, b); if (dc_pos_cmp(a, b) > 0) { struct dc_pos t = a; a = b; b = t; }
    uint32_t n = b.p - a.p + 1, m = x->np; if (!m) return 0;
    struct cp_par *A = (struct cp_par *)hj_alloc((n + m) * (uint32_t)sizeof *A); uint32_t *r = (uint32_t *)hj_alloc(n * 4u); if (!A || !r) { if (A) hj_free(A); if (r) hj_free(r); return -1; }
    struct cp_par *B = A + n;
    for (uint32_t i = 0; i < n; i++) cp_par_pon(&A[i], d, a.p + i, i ? 0 : a.o, i + 1 == n ? b.o : d->p[a.p + i].n);
    for (uint32_t j = 0; j < m; j++) cp_par_pon(&B[j], x, j, 0, x->p[j].n);
    struct cp_ctx c; dz(&c, sizeof c); c.d = d; c.x = x; c.a = A; c.b = B;
    int mal = cp_comun(&c, n, m, r), forzado = 0, cola = 1;            /* cola: de lo de detras no ha quedado nada */
    { uint32_t k = 0; while (k < n && !r[k]) k++; if (k == n && A[0].celda == B[0].celda) { r[0] = 1; forzado = 1; } }   /* nada en comun: el primero por el primero, entero */
    uint32_t sig = m;                                                  /* de atras a delante; sig: el primero de x ya hecho */
    for (uint32_t i = n + 1; i-- > 0 && !mal; ) {
        uint32_t q = i ? r[i - 1] : 0;
        if (i && !q) {                                                 /* este sobra */
            const struct cp_par *s = &A[i - 1]; if (hereda && s->o1 == s->o0) { cola = 0; continue; }   /* los parrafos vacios no llegan a la IA */
            struct dc_pos u = { s->p, s->o0 }, v = { s->p, s->o1 };
            if (!s->celda) { if (!cola && !d->p[s->p + 1].tabla) { v.p = s->p + 1; v.o = 0; } else if (i > 1 && !d->p[s->p - 1].tabla) { u.p = s->p - 1; u.o = d->p[u.p].n; } }
            (void)dc_borra(d, u, v); continue;
        }
        for (uint32_t j = sig; j-- > q; ) {                            /* los nuevos que van detras de este (o delante de todos) */
            if (i) {
                struct dc_pos f = { A[i - 1].p, A[i - 1].o1 }; if (d->p[f.p].tabla) { while (f.p + 1 < d->np && d->p[f.p + 1].tabla) f.p++; if (f.p + 1 >= d->np) break; f.p++; f.o = 0; goto delante; }
                struct dc_pos g = parte(d, f, x->p[j].estilo); if (g.p == f.p) { mal = -1; break; }
                d->p[g.p].estilo = x->p[j].estilo; d->p[g.p].alin = x->p[j].alin; d->p[g.p].pf = x->p[j].pf; d->p[g.p].fm = 0; cp_mete(d, g, x, j, 0, x->p[j].n, 0); continue;
            delante: ;
                { uint8_t e = d->p[f.p].estilo, al = d->p[f.p].alin; struct dc_pfmt pf = d->p[f.p].pf; struct dc_pos h = parte(d, f, e); if (h.p == f.p) { mal = -1; break; } d->p[h.p].alin = al; d->p[h.p].pf = pf; }
                d->p[f.p].estilo = x->p[j].estilo; d->p[f.p].alin = x->p[j].alin; d->p[f.p].pf = x->p[j].pf; cp_mete(d, f, x, j, 0, x->p[j].n, 0); continue;
            }
            struct dc_pos f = { A[0].p, A[0].o0 }; if (d->p[f.p].tabla) break;
            uint8_t e = d->p[f.p].estilo, al = d->p[f.p].alin; struct dc_pfmt pf = d->p[f.p].pf; struct dc_pos h = parte(d, f, e); if (h.p == f.p) { mal = -1; break; }
            d->p[h.p].alin = al; d->p[h.p].pf = pf; if (!f.o) { d->p[f.p].estilo = x->p[j].estilo; d->p[f.p].alin = x->p[j].alin; d->p[f.p].pf = x->p[j].pf; }
            cp_mete(d, f, x, j, 0, x->p[j].n, 0);
        }
        if (i && forzado) { struct dc_pos u = { A[0].p, A[0].o0 }, v = { A[0].p, A[0].o1 }; cp_mete(d, v, x, 0, 0, x->p[0].n, hereda); (void)dc_borra(d, u, v); if (!hereda) { d->p[u.p].estilo = x->p[0].estilo; } sig = 0; cola = 0; continue; }
        cola = 0;
        if (i) { if (!cp_mismo(d, &A[i - 1], x, &B[q - 1]) && cp_palabras(d, &A[i - 1], x, &B[q - 1], hereda)) mal = -1; sig = q - 1; }
    }
    hj_free(A); hj_free(r); return mal;
}
