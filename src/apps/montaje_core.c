/* SOMA_623_MONTAJE_PROYECTO: el proyecto del editor de video y la composicion de cada fotograma. Ver montaje_core.h. */
#include <stddef.h>
#include "montaje_core.h"

static uint32_t mn(uint32_t a, uint32_t b) { return a < b ? a : b; }
static void cpy(char *d, uint32_t cap, const char *s) { uint32_t i = 0; if (!cap) return; for (; s && s[i] && i + 1 < cap; ++i) d[i] = s[i]; d[i] = 0; }
static void zero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }

static const char *const TRANS[MJ_T_N] = { "corte", "fundido", "negro", "desliza" };
const char *mj_nombre_trans(int t) { return t >= 0 && t < MJ_T_N ? TRANS[t] : "corte"; }

void mj_nuevo(struct mj_proy *p, const char *nombre)
{
    zero(p, sizeof *p);
    cpy(p->nombre, sizeof p->nombre, nombre && *nombre ? nombre : "Mi montaje");
    p->w = 1280; p->h = 720; p->fps = 30;
}
uint32_t mj_vel(const struct mj_clip *c) { return c->tipo == MJ_VIDEO && c->vel ? c->vel : 100u; }   /* SOMA_627 */
uint32_t mj_dur_clip(const struct mj_clip *c)
{
    if (c->tipo == MJ_FOTO) return c->sal;
    uint32_t d = c->sal > c->ent ? c->sal - c->ent : 0, v = mj_vel(c);
    return v == 100u ? d : (uint32_t)((uint64_t)d * 100u / v);          /* SOMA_627: a otra velocidad dura otra cosa */
}
uint32_t mj_solape(const struct mj_proy *p, uint32_t i)
{
    if (i == 0 || i >= p->n) return 0;
    const struct mj_clip *c = &p->c[i];
    if (c->trans != MJ_T_FUNDIDO && c->trans != MJ_T_DESLIZA) return 0;
    return mn(c->trans_ms, mn(mj_dur_clip(&p->c[i - 1]) / 2, mj_dur_clip(c) / 2));
}
uint32_t mj_inicio(const struct mj_proy *p, uint32_t i)
{
    uint32_t t = 0;
    for (uint32_t k = 0; k < i && k < p->n; ++k) t += mj_dur_clip(&p->c[k]) - mj_solape(p, k + 1);
    return t;
}
uint32_t mj_total(const struct mj_proy *p) { return p->n ? mj_inicio(p, p->n - 1) + mj_dur_clip(&p->c[p->n - 1]) : 0; }
/* SOMA_950_MONTAJE_ARRASTRA: antes de un clip si se suelta en su primera mitad, detras si en la segunda */
uint32_t mj_hueco(const struct mj_proy *p, uint32_t t)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < p->n; ++i) if (mj_inicio(p, i) + mj_dur_clip(&p->c[i]) / 2u < t) k = i + 1;
    return k;
}
int mj_clip_en(const struct mj_proy *p, uint32_t t, uint32_t *rel)
{
    if (!p->n) { if (rel) *rel = 0; return -1; }
    uint32_t i = 0, s = 0;
    for (uint32_t k = 0; k < p->n; ++k) { uint32_t sk = mj_inicio(p, k); if (sk <= t) { i = k; s = sk; } else break; }
    uint32_t d = mj_dur_clip(&p->c[i]), r = t - s; if (r > d) r = d;
    if (rel) *rel = r;
    return (int)i;
}

/* ---- edicion */
static int valido(const struct mj_clip *c)
{
    if (!c->ruta[0]) return 0;
    if (c->tipo == MJ_FOTO) return c->sal >= 500u && c->sal <= MJ_FOTO_MAX;
    if (c->tipo != MJ_VIDEO) return 0;
    return c->sal > c->ent && mj_dur_clip(c) >= MJ_MIN_MS && (!c->fuente_ms || c->sal <= c->fuente_ms);   /* SOMA_627: en el montaje */
}
int mj_inserta(struct mj_proy *p, uint32_t pos, const struct mj_clip *c)
{
    if (p->n >= MJ_MAX || pos > p->n || !valido(c)) return -1;
    for (uint32_t k = p->n; k > pos; --k) p->c[k] = p->c[k - 1];
    p->c[pos] = *c; p->n++;
    p->c[0].trans = MJ_T_CORTE; p->c[0].trans_ms = 0;               /* el primero no entra con transicion */
    return 0;
}
int mj_anade(struct mj_proy *p, const char *ruta, int tipo, uint32_t fuente_ms)
{
    struct mj_clip c; zero(&c, sizeof c);
    cpy(c.ruta, sizeof c.ruta, ruta);
    if (tipo == MJ_FOTO) { c.tipo = MJ_FOTO; c.ent = 0; c.sal = MJ_FOTO_MS; c.kb = 1; }
    else { c.tipo = MJ_VIDEO; c.ent = 0; c.sal = fuente_ms; c.fuente_ms = fuente_ms; }
    return mj_inserta(p, p->n, &c);
}
int mj_borra(struct mj_proy *p, uint32_t i)
{
    if (i >= p->n) return -1;
    for (uint32_t k = i; k + 1 < p->n; ++k) p->c[k] = p->c[k + 1];
    p->n--;
    if (p->n) { p->c[0].trans = MJ_T_CORTE; p->c[0].trans_ms = 0; }
    return 0;
}
int mj_mueve(struct mj_proy *p, uint32_t de, uint32_t a)
{
    if (de >= p->n || a >= p->n) return -1;
    if (de == a) return 0;
    struct mj_clip c = p->c[de];
    if (de < a) for (uint32_t k = de; k < a; ++k) p->c[k] = p->c[k + 1];
    else for (uint32_t k = de; k > a; --k) p->c[k] = p->c[k - 1];
    p->c[a] = c;
    if (p->c[0].trans != MJ_T_CORTE) { p->c[0].trans = MJ_T_CORTE; p->c[0].trans_ms = 0; }
    return 0;
}
int mj_recorta(struct mj_proy *p, uint32_t i, uint32_t ent, uint32_t sal)
{
    if (i >= p->n) return -1;
    struct mj_clip c = p->c[i];
    if (c.tipo == MJ_FOTO) { c.ent = 0; c.sal = sal; } else { c.ent = ent; c.sal = sal; }
    if (!valido(&c)) return -1;
    p->c[i] = c;
    return 0;
}
int mj_corta(struct mj_proy *p, uint32_t i, uint32_t rel)
{
    if (i >= p->n || p->n >= MJ_MAX) return -1;
    struct mj_clip a = p->c[i], b = a;
    uint32_t d = mj_dur_clip(&a), min = a.tipo == MJ_FOTO ? 500u : MJ_MIN_MS;
    if (rel < min || d < rel + min) return -1;
    if (a.tipo == MJ_FOTO) { a.sal = rel; b.sal = d - rel; }
    else { a.sal = a.ent + (uint32_t)((uint64_t)rel * mj_vel(&a) / 100u); b.ent = a.sal; }   /* SOMA_627: rel es tiempo del montaje */
    if (!valido(&a) || !valido(&b)) return -1;
    b.trans = MJ_T_CORTE; b.trans_ms = 0; b.titulo[0] = 0;
    a.fout = 0; b.fin = 0;                                          /* SOMA_626: el fundido de entrada queda en el primero; el de salida, en el segundo */
    p->c[i] = a;
    for (uint32_t k = p->n; k > i + 1; --k) p->c[k] = p->c[k - 1];
    p->c[i + 1] = b; p->n++;
    return 0;
}
int mj_transicion(struct mj_proy *p, uint32_t i, int tipo, uint32_t ms)
{
    if (i == 0 || i >= p->n || tipo < 0 || tipo >= MJ_T_N) return -1;
    if (tipo == MJ_T_CORTE) ms = 0;
    else { if (!ms) ms = MJ_TRANS_MS; if (ms < 200u) ms = 200u; if (ms > MJ_TRANS_MAX) ms = MJ_TRANS_MAX; }
    p->c[i].trans = (uint8_t)tipo; p->c[i].trans_ms = ms;
    return 0;
}
int mj_titulo(struct mj_proy *p, uint32_t i, const char *texto, int pos)
{
    if (i >= p->n) return -1;
    char t[MJ_TITULO]; uint32_t k = 0;
    for (; texto && texto[k] && k + 1 < sizeof t; ++k) t[k] = (texto[k] == '\n' || texto[k] == '\r' || texto[k] == '\t') ? ' ' : texto[k];
    t[k] = 0;
    if (k) {                                                        /* no dejar una letra UTF-8 a medias al final */
        uint32_t a = k - 1; while (a && ((unsigned char)t[a] & 0xC0) == 0x80) a--;
        unsigned char c = (unsigned char)t[a]; uint32_t lon = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (a + lon > k) { k = a; t[k] = 0; }
    }
    cpy(p->c[i].titulo, sizeof p->c[i].titulo, t);
    p->c[i].tit_pos = (uint8_t)(pos > 0 && pos < MJ_TIT_N ? pos : MJ_TIT_ABAJO);   /* SOMA_630 */
    return 0;
}

/* ---- archivo de proyecto */
struct sal { char *o; uint32_t cap, n; int err; };
static void ps(struct sal *s, const char *t) { while (*t) { if (s->n + 1 >= s->cap) { s->err = 1; return; } s->o[s->n++] = *t++; } }
static void pd(struct sal *s, uint32_t v) { char b[12]; int i = 11; b[i] = 0; if (!v) b[--i] = '0'; while (v) { b[--i] = (char)('0' + v % 10u); v /= 10u; } ps(s, b + i); }
int mj_guarda(const struct mj_proy *p, char *out, uint32_t cap)
{
    struct sal s = { out, cap, 0, 0 };
    if (!cap) return -1;
    ps(&s, "SOMA-MONTAJE 1\nnombre "); ps(&s, p->nombre); ps(&s, "\nformato "); pd(&s, p->w); ps(&s, " "); pd(&s, p->h); ps(&s, " "); pd(&s, p->fps); ps(&s, "\n");
    for (uint32_t i = 0; i < p->n; ++i) {
        const struct mj_clip *c = &p->c[i];
        ps(&s, c->tipo == MJ_FOTO ? "clip f " : "clip v "); pd(&s, c->ent); ps(&s, " "); pd(&s, c->sal); ps(&s, " "); pd(&s, c->fuente_ms); ps(&s, " ");
        ps(&s, mj_nombre_trans(c->trans)); ps(&s, " "); pd(&s, c->trans_ms); ps(&s, " "); pd(&s, c->kb ? 1u : 0u); ps(&s, " "); ps(&s, c->ruta); ps(&s, "\n");
        if (c->titulo[0]) { ps(&s, "titulo "); ps(&s, mj_nombre_titulo(c->tit_pos)); ps(&s, " "); ps(&s, c->titulo); ps(&s, "\n"); }
        if (mj_tiene_color(c)) {                                      /* SOMA_627_MONTAJE_FILTROS (los negativos, +100) */
            ps(&s, "color "); ps(&s, mj_nombre_filtro(c->filtro)); ps(&s, " "); pd(&s, (uint32_t)(c->brillo + 100)); ps(&s, " "); pd(&s, (uint32_t)(c->contraste + 100));
            ps(&s, " "); pd(&s, (uint32_t)(c->satur + 100)); ps(&s, " "); pd(&s, (uint32_t)(c->temp + 100)); ps(&s, " "); pd(&s, c->vineta); ps(&s, "\n");
        }
        if (c->vel && c->vel != 100) { ps(&s, "velocidad "); pd(&s, c->vel); ps(&s, "\n"); }
        if (c->encaje) { ps(&s, "encaje "); ps(&s, c->encaje == MJ_E_LLENAR ? "llenar" : "ajustar"); ps(&s, "\n"); }   /* SOMA_628 */
        if (c->vol || c->mudo || c->fin || c->fout) {                 /* SOMA_626_MONTAJE_SONIDO */
            ps(&s, "sonido "); pd(&s, c->vol); ps(&s, " "); pd(&s, c->mudo); ps(&s, " "); pd(&s, c->fin); ps(&s, " "); pd(&s, c->fout); ps(&s, "\n");
        }
    }
    if (p->atenua) { ps(&s, "atenua "); pd(&s, p->atenua); ps(&s, "\n"); }
    if (p->calidad) ps(&s, "calidad alta\n");                        /* SOMA_628 */
    if (p->normaliza) ps(&s, "normaliza\n");                         /* SOMA_630 */
    for (uint32_t k = 0; k < p->nmarca; ++k) { ps(&s, "marca "); pd(&s, p->marca[k]); ps(&s, "\n"); }
    for (uint32_t k = 0; k < p->nm; ++k) {
        const struct mj_musica *m = &p->m[k];
        ps(&s, "musica "); pd(&s, m->ini); ps(&s, " "); pd(&s, m->ent); ps(&s, " "); pd(&s, m->dur); ps(&s, " "); pd(&s, m->fuente_ms); ps(&s, " ");
        pd(&s, m->vol); ps(&s, " "); pd(&s, m->fin); ps(&s, " "); pd(&s, m->fout); ps(&s, " "); pd(&s, m->bucle); ps(&s, " "); ps(&s, m->ruta); ps(&s, "\n");
        if (m->voz) ps(&s, "voz\n");                                     /* SOMA_630 */
    }
    if (s.err) { out[0] = 0; return -1; }
    out[s.n] = 0;
    return (int)s.n;
}
static int es(const char *a, uint32_t n, const char *b) { uint32_t i = 0; for (; i < n && b[i]; ++i) if (a[i] != b[i]) return 0; return i == n && !b[i]; }
static const char *num(const char *s, const char *f, uint32_t *v)
{
    while (s < f && *s == ' ') s++;
    if (s >= f || *s < '0' || *s > '9') return 0;
    uint64_t x = 0; while (s < f && *s >= '0' && *s <= '9') { x = x * 10u + (uint64_t)(*s++ - '0'); if (x > 0xFFFFFFFFu) return 0; }
    *v = (uint32_t)x; return s;
}
static const char *pal(const char *s, const char *f, const char **ini, uint32_t *n)
{
    while (s < f && *s == ' ') s++;
    *ini = s; while (s < f && *s != ' ') s++;
    *n = (uint32_t)(s - *ini); return s;
}
int mj_lee(struct mj_proy *p, const char *txt, uint32_t n)
{
    const char *s = txt, *fin = txt + n;
    struct mj_proy *qp = p; mj_nuevo(qp, "");              /* se lee directamente en p (si falla queda a medias: que sea uno temporal) */
#define q (*qp)
    int cab = 0;
    while (s < fin) {
        const char *e = s; while (e < fin && *e != '\n') e++;
        const char *l = e; if (l > s && l[-1] == '\r') l--;
        const char *w; uint32_t wn; const char *r = pal(s, l, &w, &wn);
        if (!cab) { if (!es(w, wn, "SOMA-MONTAJE")) return -1; cab = 1; }
        else if (es(w, wn, "nombre")) { while (r < l && *r == ' ') r++; uint32_t k = 0; for (; r + k < l && k + 1 < sizeof q.nombre; ++k) q.nombre[k] = r[k]; q.nombre[k] = 0; }
        else if (es(w, wn, "formato")) {
            uint32_t a, b, c; const char *t = num(r, l, &a); if (t) t = num(t, l, &b); if (t) t = num(t, l, &c);
            if (!t || a < 160 || a > 1920 || b < 90 || b > 1920 || (a & 1) || (b & 1) || (c != 24 && c != 25 && c != 30)) return -1;   /* SOMA_628: tambien vertical */
            q.w = a; q.h = b; q.fps = c;
        } else if (es(w, wn, "clip")) {
            if (q.n >= MJ_MAX) return -1;
            struct mj_clip c; zero(&c, sizeof c);
            const char *tp; uint32_t tn; const char *t = pal(r, l, &tp, &tn);
            if (es(tp, tn, "f")) c.tipo = MJ_FOTO; else if (es(tp, tn, "v")) c.tipo = MJ_VIDEO; else return -1;
            uint32_t kb = 0, trms = 0;
            t = num(t, l, &c.ent); if (t) t = num(t, l, &c.sal); if (t) t = num(t, l, &c.fuente_ms);
            if (!t) return -1;
            const char *tr; uint32_t trn; t = pal(t, l, &tr, &trn);
            int tt = -1; for (int k = 0; k < MJ_T_N; ++k) if (es(tr, trn, TRANS[k])) tt = k;
            if (tt < 0) return -1;
            t = num(t, l, &trms); if (t) t = num(t, l, &kb);
            if (!t || kb > 1) return -1;
            while (t < l && *t == ' ') t++;
            uint32_t k = 0; for (; t + k < l && k + 1 < sizeof c.ruta; ++k) { if ((unsigned char)t[k] < 0x20) return -1; c.ruta[k] = t[k]; }
            c.ruta[k] = 0; if (t + k < l) return -1;           /* ruta demasiado larga */
            c.kb = (uint8_t)kb;
            if (c.tipo == MJ_FOTO) c.ent = 0;
            if (c.tipo == MJ_VIDEO ? !(c.sal > c.ent && c.ruta[0] && (!c.fuente_ms || c.sal <= c.fuente_ms)) : !valido(&c)) return -1;   /* SOMA_627: la duracion, al final (puede venir una velocidad) */
            q.c[q.n] = c; q.n++;
            if (q.n > 1 && mj_transicion(&q, q.n - 1, tt, trms) < 0) return -1;
        } else if (es(w, wn, "titulo")) {
            if (!q.n) return -1;
            const char *ps_; uint32_t pn; const char *t = pal(r, l, &ps_, &pn);
            int pos = -1; for (int k = 0; k < MJ_TIT_N; ++k) if (es(ps_, pn, mj_nombre_titulo(k))) pos = k;   /* SOMA_630 */
            if (pos < 0) return -1;
            while (t < l && *t == ' ') t++;
            char tx[MJ_TITULO]; uint32_t k = 0; for (; t + k < l && k + 1 < sizeof tx; ++k) tx[k] = t[k];
            tx[k] = 0;
            mj_titulo(&q, q.n - 1, tx, pos);
        } else if (es(w, wn, "sonido")) {                           /* SOMA_626_MONTAJE_SONIDO */
            uint32_t v, mu, fi, fo; const char *t = num(r, l, &v); if (t) t = num(t, l, &mu); if (t) t = num(t, l, &fi); if (t) t = num(t, l, &fo);
            if (!q.n || !t || v > 200 || mu > 1 || fi > 60000 || fo > 60000) return -1;
            struct mj_clip *c = &q.c[q.n - 1]; c->vol = (uint16_t)v; c->mudo = (uint8_t)mu; c->fin = (uint16_t)fi; c->fout = (uint16_t)fo;
        } else if (es(w, wn, "color")) {                            /* SOMA_627_MONTAJE_FILTROS */
            const char *fp; uint32_t fn_; const char *t = pal(r, l, &fp, &fn_); int f = -1;
            for (int k = 0; k < MJ_F_N; ++k) if (es(fp, fn_, mj_nombre_filtro(k))) f = k;
            uint32_t b, c, sa, te, vi; t = num(t, l, &b); t = t ? num(t, l, &c) : 0; t = t ? num(t, l, &sa) : 0; t = t ? num(t, l, &te) : 0; t = t ? num(t, l, &vi) : 0;
            if (!q.n || f < 0 || !t || b > 200 || c > 200 || sa > 200 || te > 200 || vi > 100) return -1;
            struct mj_clip *k = &q.c[q.n - 1]; k->filtro = (uint8_t)f; k->brillo = (int8_t)((int)b - 100); k->contraste = (int8_t)((int)c - 100);
            k->satur = (int8_t)((int)sa - 100); k->temp = (int8_t)((int)te - 100); k->vineta = (uint8_t)vi;
        } else if (es(w, wn, "velocidad")) {
            uint32_t v; if (!q.n || !num(r, l, &v) || v < 25 || v > 400 || q.c[q.n - 1].tipo != MJ_VIDEO) return -1;
            q.c[q.n - 1].vel = (uint16_t)(v == 100 ? 0 : v);
        } else if (es(w, wn, "voz")) {                              /* SOMA_630_MONTAJE_ACABADO */
            if (!q.nm) return -1;
            q.m[q.nm - 1].voz = 1;
        } else if (es(w, wn, "normaliza")) { q.normaliza = 1;
        } else if (es(w, wn, "encaje")) {                           /* SOMA_628_MONTAJE_PRO */
            const char *e2; uint32_t en; (void)pal(r, l, &e2, &en);
            if (!q.n) return -1;
            if (es(e2, en, "llenar")) q.c[q.n - 1].encaje = MJ_E_LLENAR; else if (es(e2, en, "ajustar")) q.c[q.n - 1].encaje = MJ_E_AJUSTAR; else return -1;
        } else if (es(w, wn, "calidad")) {
            const char *e2; uint32_t en; (void)pal(r, l, &e2, &en);
            if (es(e2, en, "alta")) q.calidad = 1; else if (es(e2, en, "normal")) q.calidad = 0; else return -1;
        } else if (es(w, wn, "marca")) {
            uint32_t v; if (!num(r, l, &v) || q.nmarca >= MJ_MARCAS || v > 36000000u || (q.nmarca && v <= q.marca[q.nmarca - 1])) return -1;
            q.marca[q.nmarca++] = v;
        } else if (es(w, wn, "atenua")) {
            uint32_t v; if (!num(r, l, &v) || v > 100) return -1;
            q.atenua = (uint16_t)v;
        } else if (es(w, wn, "musica")) {
            if (q.nm >= MJ_MUS_MAX) return -1;
            struct mj_musica m; zero(&m, sizeof m); uint32_t v, fi, fo, bu;
            const char *t = num(r, l, &m.ini); if (t) t = num(t, l, &m.ent); if (t) t = num(t, l, &m.dur); if (t) t = num(t, l, &m.fuente_ms);
            t = t ? num(t, l, &v) : 0; t = t ? num(t, l, &fi) : 0; t = t ? num(t, l, &fo) : 0; t = t ? num(t, l, &bu) : 0;
            if (!t || v > 200 || fi > 60000 || fo > 60000 || bu > 1 || m.ini > 36000000u || m.ent > 36000000u || m.dur > 36000000u) return -1;
            while (t < l && *t == ' ') t++;
            uint32_t k = 0; for (; t + k < l && k + 1 < sizeof m.ruta; ++k) { if ((unsigned char)t[k] < 0x20) return -1; m.ruta[k] = t[k]; }
            m.ruta[k] = 0; if (t + k < l || !k) return -1;
            m.vol = (uint16_t)v; m.fin = (uint16_t)fi; m.fout = (uint16_t)fo; m.bucle = (uint8_t)bu;
            q.m[q.nm++] = m;
        }
        s = e < fin ? e + 1 : fin;
    }
    if (!cab) return -1;
    for (uint32_t i = 0; i < q.n; ++i) if (!valido(&q.c[i])) return -1;     /* SOMA_627: con su velocidad */
    return 0;
#undef q
}

/* ---- que hay en pantalla */
static uint32_t media_negro(const struct mj_proy *p, uint32_t i)     /* medio fundido a negro de entrada del clip i */
{
    if (i == 0 || i >= p->n || p->c[i].trans != MJ_T_NEGRO) return 0;
    return mn(p->c[i].trans_ms / 2, mn(mj_dur_clip(&p->c[i]) / 2, mj_dur_clip(&p->c[i - 1]) / 2));
}
static uint32_t en_archivo(const struct mj_clip *c, uint32_t r)
{
    if (c->tipo == MJ_FOTO) return r;
    uint32_t t = c->ent + (uint32_t)((uint64_t)r * mj_vel(c) / 100u); return t >= c->sal ? (c->sal > 0 ? c->sal - 1 : 0) : t;   /* SOMA_627 */
}
void mj_momento(const struct mj_proy *p, uint32_t t, struct mj_mom *m)
{
    zero(m, sizeof *m); m->a = m->b = m->tit = -1; m->luz = 1000;
    uint32_t rel; int i = mj_clip_en(p, t, &rel);
    if (i < 0) return;
    uint32_t s = mj_inicio(p, (uint32_t)i), ov = mj_solape(p, (uint32_t)i);
    if (i > 0 && ov && t < s + ov) {
        m->a = i - 1; m->b = i; m->tipo = p->c[i].trans;
        m->mezcla = (uint16_t)((uint64_t)(t - s) * 1000u / ov);
        m->ra = t - mj_inicio(p, (uint32_t)(i - 1)); m->rb = rel;
    } else { m->a = i; m->ra = rel; }
    const struct mj_clip *ca = &p->c[m->a];
    if (m->ra > mj_dur_clip(ca)) m->ra = mj_dur_clip(ca);
    m->ta = en_archivo(ca, m->ra);
    if (m->b >= 0) m->tb = en_archivo(&p->c[m->b], m->rb);
    /* fundido a negro: de entrada del clip a y de salida hacia el siguiente */
    uint32_t h = media_negro(p, (uint32_t)m->a);
    if (h && m->ra < h) m->luz = (uint16_t)((uint64_t)m->ra * 1000u / h);
    h = media_negro(p, (uint32_t)m->a + 1);
    if (h) { uint32_t d = mj_dur_clip(ca), rem = d > m->ra ? d - m->ra : 0; if (rem < h) { uint16_t l = (uint16_t)((uint64_t)rem * 1000u / h); if (l < m->luz) m->luz = l; } }
    /* titulo: el del clip que domina */
    int ti = (m->b >= 0 && m->mezcla >= 500) ? m->b : m->a;
    if (p->c[ti].titulo[0]) {
        uint32_t r = ti == m->a ? m->ra : m->rb, d = mj_dur_clip(&p->c[ti]);
        uint32_t f = mn(MJ_TIT_FUNDE, d / 4 ? d / 4 : 1), a = 1000;
        if (p->c[ti].tit_pos == MJ_TIT_CREDITOS) f = 0;                 /* SOMA_630: los creditos entran y salen subiendo */
        if (f && r < f) a = r * 1000u / f;
        if (f && d - mn(r, d) < f) { uint32_t b = (d - mn(r, d)) * 1000u / f; if (b < a) a = b; }
        m->tit = ti; m->tit_alfa = (uint16_t)a;
    }
}

/* ---- composicion */
/* pinta img (escalada al rectangulo rx,ry,rw,rh, desplazado dx) sobre dst con opacidad al (0..256). Bilineal; copia exacta si no hay escala */
/* ---- SOMA_627_MONTAJE_FILTROS: el color de un clip, preparado una vez por fotograma */
struct color {
    int activo;
    uint8_t lut[3][256];               /* brillo, contraste, temperatura, curvas del filtro */
    int32_t sat;                       /* Q8: 256 = igual */
    uint8_t modo;                      /* 0 color, 1 blanco y negro, 2 sepia */
    uint32_t vin;                      /* viñeta: 0..256 */
    uint32_t W, H;
};
static int32_t clampi(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
static void color_prepara(const struct mj_clip *c, struct color *k, uint32_t W, uint32_t H)
{
    k->activo = c && mj_tiene_color(c);
    if (!k->activo) return;
    int br = c->brillo, co = c->contraste, sa = c->satur, te = c->temp, vi = c->vineta, lift = 0, teal = 0;
    k->modo = 0;
    switch (c->filtro) {                                          /* cada filtro es un punto de partida; los ajustes se suman */
    case MJ_F_BN: k->modo = 1; co += 10; break;
    case MJ_F_SEPIA: k->modo = 2; co += 5; break;
    case MJ_F_VIVO: sa += 45; co += 15; break;
    case MJ_F_CALIDO: te += 55; sa += 10; break;
    case MJ_F_FRIO: te -= 55; break;
    case MJ_F_CINE: co += 25; sa -= 20; teal = 1; vi += 25; break;
    case MJ_F_ANTIGUO: sa -= 50; te += 25; co -= 20; lift = 28; vi += 45; break;
    case MJ_F_DRAMA: k->modo = 1; co += 55; vi += 60; br -= 5; break;
    default: break;
    }
    co = clampi(co, -100, 100); sa = clampi(sa, -100, 100); te = clampi(te, -100, 100); vi = clampi(vi, 0, 100); br = clampi(br, -100, 100);
    int32_t cq = co >= 0 ? 256 + co * 512 / 100 : 256 + co * 192 / 100;     /* contraste: x3 a x0,25 */
    for (int ch = 0; ch < 3; ++ch)
        for (int v = 0; v < 256; ++v) {
            int32_t x = v;
            x = ((x - 128) * cq >> 8) + 128 + br * 96 / 100;            /* contraste alrededor del gris medio; brillo hasta +-96 */
            if (ch == 0) x = x * (256 + te * 60 / 100) >> 8;             /* temperatura: rojo arriba, azul abajo (o al reves) */
            if (ch == 2) x = x * (256 - te * 60 / 100) >> 8;
            if (teal) {                                                /* cine: sombras hacia el azul verdoso, luces hacia el naranja */
                int32_t s = 128 - (x < 128 ? x : 128), h = (x > 128 ? x : 128) - 128;
                if (ch == 0) x += h * 18 / 128 - s * 10 / 128;
                if (ch == 1) x += s * 4 / 128;
                if (ch == 2) x += s * 22 / 128 - h * 16 / 128;
            }
            if (lift) x = lift + x * (255 - lift) / 255;                 /* antiguo: negros lavados */
            k->lut[ch][v] = (uint8_t)clampi(x, 0, 255);
        }
    k->sat = sa >= 0 ? 256 + sa * 256 / 100 : 256 + sa * 256 / 100;    /* x2 a x0 */
    k->vin = (uint32_t)vi * 256u / 100u;
    k->W = W; k->H = H;
}
static inline uint32_t color_px(const struct color *k, uint32_t v, int32_t x, int32_t y)
{
    int32_t r = k->lut[0][(v >> 16) & 255u], g = k->lut[1][(v >> 8) & 255u], b = k->lut[2][v & 255u];
    int32_t Y = (77 * r + 150 * g + 29 * b) >> 8;
    if (k->modo == 1) r = g = b = Y;
    else if (k->modo == 2) { r = Y * 112 / 100 + 18; g = Y * 98 / 100 + 6; b = Y * 76 / 100; }
    else if (k->sat != 256) { r = Y + ((r - Y) * k->sat >> 8); g = Y + ((g - Y) * k->sat >> 8); b = Y + ((b - Y) * k->sat >> 8); }
    if (k->vin) {                                                    /* vineta: oscurece hacia las esquinas (cuadratica en la distancia^2) */
        int64_t dx = (int64_t)x * 2 - (int64_t)k->W, dy = (int64_t)y * 2 - (int64_t)k->H;
        uint64_t d2 = (uint64_t)(dx * dx) * 65536u / ((uint64_t)k->W * k->W) / 2u + (uint64_t)(dy * dy) * 65536u / ((uint64_t)k->H * k->H) / 2u;   /* 0..65536 */
        uint32_t f = 65536u - (uint32_t)((d2 * d2 >> 16) * k->vin * 7u / 8u >> 8);
        r = (int32_t)((uint32_t)r * f >> 16); g = (int32_t)((uint32_t)g * f >> 16); b = (int32_t)((uint32_t)b * f >> 16);
    }
    return ((uint32_t)clampi(r, 0, 255) << 16) | ((uint32_t)clampi(g, 0, 255) << 8) | (uint32_t)clampi(b, 0, 255);
}
/* SOMA_870_MONTAJE_NUCLEOS: solo las filas [fa, fb) (cada franja la pinta un nucleo; cada pixel sale igual) */
static void pinta(uint32_t *dst, uint32_t W, uint32_t H, const struct mj_img *im, int32_t rx, int32_t ry, uint32_t rw, uint32_t rh, uint32_t al, const struct color *color_pinta,
                  uint32_t fa, uint32_t fb)
{
    if (!im->px || !im->w || !im->h || !rw || !rh || !al) return;
    int32_t x0 = rx < 0 ? 0 : rx, y0 = ry < 0 ? 0 : ry;
    int64_t x1 = (int64_t)rx + rw, y1 = (int64_t)ry + rh; if (x1 > (int64_t)W) x1 = W; if (y1 > (int64_t)H) y1 = H;
    if (y0 < (int32_t)fa) y0 = (int32_t)fa;
    if (y1 > (int64_t)fb) y1 = fb;
    if (x0 >= x1 || y0 >= y1) return;
    int exacta = rw == im->w && rh == im->h;
    for (int32_t y = y0; y < (int32_t)y1; ++y) {
        uint32_t *d = dst + (size_t)y * W;
        int64_t fy = exacta ? ((int64_t)(y - ry) << 16) : (((int64_t)(y - ry) * 2 + 1) * im->h * 65536 / (2 * (int64_t)rh) - 32768);
        if (fy < 0) fy = 0;
        if (fy > ((int64_t)(im->h - 1) << 16)) fy = (int64_t)(im->h - 1) << 16;
        uint32_t sy0 = (uint32_t)(fy >> 16), sy1 = sy0 + 1 < im->h ? sy0 + 1 : sy0, wy = (uint32_t)(fy >> 8) & 255u;
        const uint32_t *f0 = im->px + (size_t)sy0 * im->stride, *f1 = im->px + (size_t)sy1 * im->stride;
        for (int32_t x = x0; x < (int32_t)x1; ++x) {
            uint32_t v;
            if (exacta) v = f0[x - rx];
            else {
                int64_t fx = ((int64_t)(x - rx) * 2 + 1) * im->w * 65536 / (2 * (int64_t)rw) - 32768;
                if (fx < 0) fx = 0;
                if (fx > ((int64_t)(im->w - 1) << 16)) fx = (int64_t)(im->w - 1) << 16;
                uint32_t sx0 = (uint32_t)(fx >> 16), sx1 = sx0 + 1 < im->w ? sx0 + 1 : sx0, wx = (uint32_t)(fx >> 8) & 255u;
                uint32_t a = f0[sx0], b = f0[sx1], c = f1[sx0], e = f1[sx1], r = 0;
                for (int sh = 0; sh <= 16; sh += 8) {
                    uint32_t ca = (a >> sh) & 255u, cb = (b >> sh) & 255u, cc = (c >> sh) & 255u, ce = (e >> sh) & 255u;
                    uint32_t t = ca * (256u - wx) + cb * wx, u = cc * (256u - wx) + ce * wx;
                    r |= (((t * (256u - wy) + u * wy) + 32768u) >> 16) << sh;
                }
                v = r;
            }
            if (color_pinta) v = color_px(color_pinta, v, x, y);   /* SOMA_627 */
            if (al >= 256) d[x] = v & 0xFFFFFFu;
            else {
                uint32_t o = d[x], r = 0;
                for (int sh = 0; sh <= 16; sh += 8) r |= ((((v >> sh) & 255u) * al + ((o >> sh) & 255u) * (256u - al) + 128u) >> 8) << sh;
                d[x] = r;
            }
        }
    }
}
/* donde va una imagen: videos ajustados sin recortar; fotos llenando (con Ken Burns, acercandose hasta un 12 %) */
static void encaja(const struct mj_clip *c, uint32_t rel, const struct mj_img *im, uint32_t W, uint32_t H, int32_t *rx, int32_t *ry, uint32_t *rw, uint32_t *rh)
{
    uint64_t iw = im->w ? im->w : 1, ih = im->h ? im->h : 1, w, h;
    int ancha = iw * H >= ih * W;                                  /* mas ancha que la salida */
    int llena = c->encaje == MJ_E_LLENAR || (c->encaje == MJ_E_AUTO && c->tipo == MJ_FOTO);   /* SOMA_628 */
    if (ancha != llena) { w = W; h = ih * W / iw; } else { h = H; w = iw * H / ih; }
    if (iw == W && ih == H) { w = W; h = H; }
    if (c->tipo == MJ_FOTO && c->kb) {
        uint32_t d = mj_dur_clip(c); uint64_t z = 1000u + (d ? (uint64_t)mn(rel, d) * 120u / d : 0);
        w = w * z / 1000u; h = h * z / 1000u;
    }
    *rw = (uint32_t)w; *rh = (uint32_t)h; *rx = (int32_t)(((int64_t)W - (int64_t)w) / 2); *ry = (int32_t)(((int64_t)H - (int64_t)h) / 2);
}
/* SOMA_870_MONTAJE_NUCLEOS: el fotograma por franjas de filas, que se componen a la vez (al exportar, en todos los nucleos libres).
 * Todo lo que hace la composicion es fila a fila (borrar, cada imagen escalada, el deslizamiento, el oscurecido del fundido, la
 * luz), asi que cada franja es independiente y el resultado es identico pixel a pixel al de componer de una vez. */
static mj_reparte_fn g_reparte;
void mj_pon_reparte(mj_reparte_fn r) { g_reparte = r; }
struct mj_trabajo {
    const struct mj_mom *m; const struct mj_img *ia, *ib; uint32_t *dst; uint32_t W, H;
    struct color ka, kb;
    int32_t rxa, rya, rxb, ryb, off; uint32_t rwa, rha, rwb, rhb, al; int desliza, hay_b;
};
static void compone_filas(const struct mj_trabajo *T, uint32_t fa, uint32_t fb)
{
    const struct mj_mom *m = T->m; uint32_t *dst = T->dst, W = T->W, H = T->H;
    for (uint64_t i = (uint64_t)fa * W; i < (uint64_t)fb * W; ++i) dst[i] = 0;
    if (m->a < 0) return;
    if (T->ia) pinta(dst, W, H, T->ia, T->rxa + T->off, T->rya, T->rwa, T->rha, 256, T->ka.activo ? &T->ka : 0, fa, fb);
    if (T->hay_b) {
        int32_t rx = T->rxb, ry = T->ryb; uint32_t rw = T->rwb, rh = T->rhb;
        const struct color *kb = T->kb.activo ? &T->kb : 0;
        if (T->desliza) {
            /* lo que deja libre la imagen que entra se pinta de negro (no se ve la anterior por las bandas) */
            int32_t bx = (int32_t)W + T->off;
            for (uint32_t y = fa; y < fb; ++y) for (int32_t x = bx < 0 ? 0 : bx; x < (int32_t)W; ++x) dst[(size_t)y * W + x] = 0;
            pinta(dst, W, H, T->ib, rx + bx, ry, rw, rh, 256, kb, fa, fb);
        } else {
            uint32_t al = T->al;
            if (al) {
                /* fundido entre las dos imagenes completas (con sus bandas negras): se mezcla con un fotograma negro debajo */
                if (al >= 256) { for (uint64_t i = (uint64_t)fa * W; i < (uint64_t)fb * W; ++i) dst[i] = 0; pinta(dst, W, H, T->ib, rx, ry, rw, rh, 256, kb, fa, fb); }
                else {
                    for (uint32_t y = fa; y < fb; ++y) {                  /* oscurece lo que no cubrira b (sus bandas) */
                        int dentro_y = (int32_t)y >= ry && (int64_t)y < (int64_t)ry + rh;
                        for (uint32_t x = 0; x < W; ++x) {
                            int dentro = dentro_y && (int32_t)x >= rx && (int64_t)x < (int64_t)rx + rw;
                            if (!dentro) { uint32_t o = dst[(size_t)y * W + x], r = 0; for (int sh = 0; sh <= 16; sh += 8) r |= ((((o >> sh) & 255u) * (256u - al) + 128u) >> 8) << sh; dst[(size_t)y * W + x] = r; }
                        }
                    }
                    pinta(dst, W, H, T->ib, rx, ry, rw, rh, al, kb, fa, fb);
                }
            }
        }
    }
    if (m->luz < 1000) {
        uint32_t l = (uint32_t)m->luz * 256u / 1000u;
        for (uint64_t i = (uint64_t)fa * W; i < (uint64_t)fb * W; ++i) { uint32_t o = dst[i], r = 0; for (int sh = 0; sh <= 16; sh += 8) r |= ((((o >> sh) & 255u) * l + 128u) >> 8) << sh; dst[i] = r; }
    }
}
static void compone_parte(int idx, int n, void *arg)
{
    const struct mj_trabajo *T = (const struct mj_trabajo *)arg;
    if (n < 1) n = 1;
    compone_filas(T, (uint32_t)((uint64_t)T->H * (uint32_t)idx / (uint32_t)n), (uint32_t)((uint64_t)T->H * (uint32_t)(idx + 1) / (uint32_t)n));
}
void mj_compone(const struct mj_proy *p, const struct mj_mom *m, const struct mj_img *ia, const struct mj_img *ib, uint32_t *dst, uint32_t W, uint32_t H)
{
    struct mj_trabajo T;
    T.m = m; T.ia = ia; T.ib = ib; T.dst = dst; T.W = W; T.H = H; T.ka.activo = T.kb.activo = 0;
    T.rxa = T.rya = T.rxb = T.ryb = T.off = 0; T.rwa = T.rha = T.rwb = T.rhb = T.al = 0; T.desliza = T.hay_b = 0;
    if (m->a >= 0) {
        const struct mj_clip *ca = &p->c[m->a];
        T.desliza = m->b >= 0 && m->tipo == MJ_T_DESLIZA;
        T.off = T.desliza ? -(int32_t)((uint64_t)m->mezcla * W / 1000u) : 0;
        color_prepara(ca, &T.ka, W, H);                            /* SOMA_627: el color de cada clip (las tablas, una vez por fotograma) */
        if (ia) encaja(ca, m->ra, ia, W, H, &T.rxa, &T.rya, &T.rwa, &T.rha);
        if (m->b >= 0 && ib) {
            const struct mj_clip *cb = &p->c[m->b];
            color_prepara(cb, &T.kb, W, H);
            encaja(cb, m->rb, ib, W, H, &T.rxb, &T.ryb, &T.rwb, &T.rhb);
            T.hay_b = 1;
            T.al = (uint32_t)((uint64_t)m->mezcla * 256u / 1000u);
        }
    }
    if (g_reparte && H >= 64) g_reparte(compone_parte, &T);
    else compone_filas(&T, 0, H);
}
void mj_capa(uint32_t *dst, uint32_t W, uint32_t H, const uint32_t *capa, uint32_t aw, uint32_t ah, int32_t x, int32_t y, uint32_t alfa)
{
    if (!capa || !alfa) return;
    if (alfa > 1000) alfa = 1000;
    for (uint32_t j = 0; j < ah; ++j) {
        int32_t yy = y + (int32_t)j; if (yy < 0 || yy >= (int32_t)H) continue;
        for (uint32_t i = 0; i < aw; ++i) {
            int32_t xx = x + (int32_t)i; if (xx < 0 || xx >= (int32_t)W) continue;
            uint32_t s = capa[(size_t)j * aw + i], a = ((s >> 24) * alfa + 500u) / 1000u;
            if (!a) continue;
            uint32_t o = dst[(size_t)yy * W + (uint32_t)xx], r = 0;
            for (int sh = 0; sh <= 16; sh += 8) r |= ((((s >> sh) & 255u) * a + ((o >> sh) & 255u) * (255u - a) + 127u) / 255u) << sh;
            dst[(size_t)yy * W + (uint32_t)xx] = r;
        }
    }
}

/* ================================================================== SOMA_626_MONTAJE_SONIDO: el sonido */
int mj_volumen(struct mj_proy *p, uint32_t i, uint32_t pct)
{
    if (i >= p->n || pct > 200) return -1;
    if (!pct) { p->c[i].mudo = 1; return 0; }
    p->c[i].mudo = 0; p->c[i].vol = (uint16_t)(pct == 100 ? 0 : pct);
    return 0;
}
int mj_fundidos(struct mj_proy *p, uint32_t i, uint32_t fin, uint32_t fout)
{
    if (i >= p->n || fin > 60000 || fout > 60000) return -1;
    p->c[i].fin = (uint16_t)fin; p->c[i].fout = (uint16_t)fout;
    return 0;
}
uint32_t mj_vol_clip(const struct mj_clip *c) { return (c->tipo != MJ_VIDEO || c->mudo || c->nosnd) ? 0 : c->vol ? c->vol : 100u; }
uint32_t mj_vol_mus(const struct mj_musica *m) { return m->vol ? m->vol : 80u; }
int mj_musica_pon(struct mj_proy *p, const char *ruta, uint32_t ini, uint32_t fuente_ms)
{
    if (p->nm >= MJ_MUS_MAX || !ruta || !ruta[0]) return -1;
    uint32_t L = 0; while (ruta[L]) L++;
    if (L >= MJ_RUTA) return -1;                                  /* ruta demasiado larga */
    struct mj_musica *m = &p->m[p->nm]; zero(m, sizeof *m);
    cpy(m->ruta, sizeof m->ruta, ruta);
    m->ini = ini; m->fuente_ms = fuente_ms; m->fin = 1500; m->fout = 2500;
    return (int)p->nm++;
}
int mj_musica_quita(struct mj_proy *p, uint32_t k)
{
    if (k >= p->nm) return -1;
    for (uint32_t j = k; j + 1 < p->nm; ++j) p->m[j] = p->m[j + 1];
    p->nm--; return 0;
}
int mj_musica_ajusta(struct mj_proy *p, uint32_t k, uint32_t ini, uint32_t ent, uint32_t dur)
{
    if (k >= p->nm || ini > 36000000u) return -1;
    struct mj_musica *m = &p->m[k];
    if (m->fuente_ms && ent + 200u > m->fuente_ms) return -1;
    if (dur && dur < 200u) return -1;
    if (dur && m->fuente_ms && !m->bucle && ent + dur > m->fuente_ms) dur = m->fuente_ms - ent;
    m->ini = ini; m->ent = ent; m->dur = dur;
    return 0;
}
/* duracion propia de la musica k sin recortar por el montaje (0xFFFFFFFF = sin fin: en bucle y sin dur) */
static uint32_t mus_largo(const struct mj_musica *m)
{
    if (m->dur) return m->dur;
    if (m->bucle) return 0xFFFFFFFFu;
    return m->fuente_ms > m->ent ? m->fuente_ms - m->ent : 0;
}
uint32_t mj_musica_fin(const struct mj_proy *p, uint32_t k)
{
    if (k >= p->nm) return 0;
    const struct mj_musica *m = &p->m[k]; uint32_t tot = mj_total(p), l = mus_largo(m);
    uint64_t f = (uint64_t)m->ini + (l == 0xFFFFFFFFu ? tot : l);
    if (f > tot) f = tot;
    return (uint32_t)(f < m->ini ? m->ini : f);
}
#define DECLIC 384u                                                 /* 8 ms a 48 kHz: sin chasquidos en los cortes */
static uint32_t rampa(uint64_t r, uint64_t largo) { if (!largo || r >= largo) return 32768u; return (uint32_t)(r * 32768u / largo); }
static uint32_t q15(uint32_t a, uint32_t b) { return (uint32_t)(((uint64_t)a * b) >> 15); }
/* la envolvente de un clip, calculada una vez: luego cada muestra cuesta unas multiplicaciones */
struct env { uint64_t s, D, a, b, fi, fo; uint32_t g; };
static int env_clip(const struct mj_proy *p, uint32_t i, struct env *e)
{
    const struct mj_clip *c = &p->c[i];
    uint32_t v = mj_vol_clip(c); if (!v) return 0;
    e->s = (uint64_t)mj_inicio(p, i) * 48u; e->D = (uint64_t)mj_dur_clip(c) * 48u;
    /* entrada: lo que dura la transicion (o medio fundido a negro), o el antichasquido; lo mismo a la salida */
    e->a = DECLIC; e->b = DECLIC;
    if (i > 0) { uint32_t ov = mj_solape(p, i); if (ov) e->a = (uint64_t)ov * 48u; else if (c->trans == MJ_T_NEGRO) e->a = (uint64_t)media_negro(p, i) * 48u; }
    if (i + 1 < p->n) { uint32_t ov = mj_solape(p, i + 1); if (ov) e->b = (uint64_t)ov * 48u; else if (p->c[i + 1].trans == MJ_T_NEGRO) e->b = (uint64_t)media_negro(p, i + 1) * 48u; }
    if (e->a < DECLIC) e->a = DECLIC;
    if (e->b < DECLIC) e->b = DECLIC;
    e->fi = (uint64_t)c->fin * 48u; e->fo = (uint64_t)c->fout * 48u;
    e->g = (uint32_t)((uint64_t)v * 32768u / 100u);
    return 1;
}
static uint32_t env_en(const struct env *e, uint64_t f)
{
    if (f < e->s || f >= e->s + e->D) return 0;
    uint64_t r = f - e->s, q = e->D - r;
    uint32_t g = q15(e->g, rampa(r, e->a)); g = q15(g, rampa(q, e->b));
    if (e->fi) g = q15(g, rampa(r, e->fi));
    if (e->fo) g = q15(g, rampa(q, e->fo));
    return g;
}
uint32_t mj_gan_clip(const struct mj_proy *p, uint32_t i, uint64_t f)
{
    struct env e; if (i >= p->n || !env_clip(p, i, &e)) return 0;
    return env_en(&e, f);
}
/* cuanto baja la musica en la muestra f: 32768 si no suena ningun clip; si suena, hasta atenua %, con rampas de 300 ms */
#define DUCK_RAMPA (300u * 48u)
static uint32_t duck(const struct mj_proy *p, uint64_t f)
{
    uint32_t at = p->atenua ? p->atenua : MJ_ATENUA; if (at >= 100) return 32768u;
    uint64_t dist = ~0ull;                                       /* distancia (en muestras) al tramo con voz mas cercano; 0 = dentro */
    for (uint32_t i = 0; i < p->n; ++i) {
        if (!mj_vol_clip(&p->c[i])) continue;
        uint64_t s = (uint64_t)mj_inicio(p, i) * 48u, e = s + (uint64_t)mj_dur_clip(&p->c[i]) * 48u;
        uint64_t d = f < s ? s - f : f >= e ? f - e + 1 : 0;
        if (d < dist) dist = d;
        if (!d) break;
    }
    for (uint32_t k = 0; k < p->nm && dist; ++k) {                /* SOMA_630: una voz en off tambien */
        if (!p->m[k].voz) continue;
        uint64_t s = (uint64_t)p->m[k].ini * 48u, e = (uint64_t)mj_musica_fin(p, k) * 48u;
        uint64_t d = f < s ? s - f : f >= e ? f - e + 1 : 0;
        if (d < dist) dist = d;
    }
    uint32_t bajo = at * 32768u / 100u;
    if (dist >= DUCK_RAMPA) return 32768u;
    return bajo + (uint32_t)((uint64_t)(32768u - bajo) * dist / DUCK_RAMPA);
}
uint32_t mj_gan_mus(const struct mj_proy *p, uint32_t k, uint64_t f)
{
    if (k >= p->nm) return 0;
    const struct mj_musica *m = &p->m[k];
    uint64_t s = (uint64_t)m->ini * 48u, e = (uint64_t)mj_musica_fin(p, k) * 48u;
    if (f < s || f >= e) return 0;
    uint32_t g = (uint32_t)((uint64_t)mj_vol_mus(m) * 32768u / 100u);
    uint64_t a = (uint64_t)(m->fin ? m->fin : 0) * 48u, b = (uint64_t)(m->fout ? m->fout : 0) * 48u;
    if (a < DECLIC) a = DECLIC;
    if (b < DECLIC) b = DECLIC;
    if (a + b > e - s) { a = (e - s) / 2; b = (e - s) - a; }
    g = q15(g, rampa(f - s, a)); g = q15(g, rampa(e - f, b));
    return m->voz ? g : q15(g, duck(p, f));                         /* SOMA_630: la voz no se baja a si misma */
}
/* posicion en el archivo de la musica k para la muestra f del montaje */
static uint64_t mus_pos(const struct mj_musica *m, uint64_t f)
{
    uint64_t r = f - (uint64_t)m->ini * 48u, ent = (uint64_t)m->ent * 48u;
    if (m->bucle && m->fuente_ms > m->ent + 200u) { uint64_t L = (uint64_t)(m->fuente_ms - m->ent) * 48u; r %= L; }
    return ent + r;
}
#define TROZO 256u
/* anade al acumulador el tramo [a, b) de una fuente: g0/g1 = ganancias al principio y al final del tramo (se interpola) */
/* SOMA_627: a otra velocidad el sonido se remuestrea (sube o baja de tono, como una cinta). pos16 en 1/65536 de muestra */
struct lector { const int16_t *p; uint64_t ini; uint32_t n; };
static int muestra(struct lector *L, const char *ruta, uint64_t i, mj_pcm_fn fn, void *u, int32_t *l, int32_t *r)
{
    if (!(L->p && i >= L->ini && i < L->ini + L->n)) {
        uint32_t k = 0; const int16_t *pc = fn(u, ruta, i, &k);
        if (!k) return 0;
        L->p = pc; L->ini = i; L->n = k;
        if (!pc) { *l = *r = 0; return 1; }
    }
    if (!L->p) { *l = *r = 0; return 1; }
    *l = L->p[2u * (i - L->ini)]; *r = L->p[2u * (i - L->ini) + 1];
    return 1;
}
static void suma_vel(int32_t *acc, uint64_t f0, uint64_t a, uint64_t b, const char *ruta, uint64_t pos16, uint64_t paso, const struct env *ev, mj_pcm_fn fn, void *u)
{
    struct lector L = { 0, 0, 0 };
    for (uint64_t f = a; f < b; ++f) {
        uint64_t sp = pos16 + (f - a) * paso, i = sp >> 16; int32_t fr = (int32_t)(sp & 0xFFFF), l0, r0, l1, r1;
        if (!muestra(&L, ruta, i, fn, u, &l0, &r0) || !muestra(&L, ruta, i + 1, fn, u, &l1, &r1)) return;
        int64_t g = env_en(ev, f);
        int32_t *d = acc + 2u * (f - f0);
        d[0] += (int32_t)(((int64_t)(l0 + ((l1 - l0) * fr >> 16)) * g) >> 15); d[1] += (int32_t)(((int64_t)(r0 + ((r1 - r0) * fr >> 16)) * g) >> 15);
    }
}
static void suma(int32_t *acc, uint64_t f0, uint64_t a, uint64_t b, const char *ruta, uint64_t pos, uint32_t g0, uint32_t g1, const struct env *ev, mj_pcm_fn fn, void *u)
{
    uint64_t n = b - a, hecho = 0;
    while (hecho < n) {
        uint32_t k = 0; const int16_t *pc = fn(u, ruta, pos + hecho, &k);
        if (!k) return;
        if (k > n - hecho) k = (uint32_t)(n - hecho);
        if (pc) for (uint32_t j = 0; j < k; ++j) {
            uint64_t idx = hecho + j;
            int64_t g = ev ? (int64_t)env_en(ev, a + idx) : (int64_t)g0 + ((int64_t)g1 - (int64_t)g0) * (int64_t)idx / (int64_t)n;
            int32_t *d = acc + 2u * (a - f0 + idx);
            d[0] += (int32_t)(((int64_t)pc[2u * j] * g) >> 15); d[1] += (int32_t)(((int64_t)pc[2u * j + 1] * g) >> 15);
        }
        hecho += k;
    }
}
static int16_t limita(int32_t x)                                    /* limitador suave por encima de 24000 */
{
    int32_t a = x < 0 ? -x : x;
    if (a > 24000) { int64_t e = a - 24000; a = 24000 + (int32_t)(e * 8767 / (e + 8767)); }   /* tiende a 32767 sin pasarse */
    if (a > 32767) a = 32767;
    return (int16_t)(x < 0 ? -a : a);
}
void mj_mezcla(const struct mj_proy *p, uint64_t f0, uint32_t n, int16_t *out, mj_pcm_fn fn, void *u)
{
    /* por bloques de TROZO muestras alineados en el montaje: el resultado no depende de como se pida (vista previa o exportar) */
    int32_t acc[2 * TROZO];
    uint64_t fin = f0 + n;
    for (uint64_t a = f0 - f0 % TROZO; a < fin; a += TROZO) {
        uint64_t b = a + TROZO;
        for (uint32_t j = 0; j < 2 * TROZO; ++j) acc[j] = 0;
        for (uint32_t i = 0; i < p->n; ++i) {
            const struct mj_clip *c = &p->c[i];
            struct env ev; if (!env_clip(p, i, &ev)) continue;
            uint64_t s = ev.s, e = s + ev.D;
            uint64_t x0 = a > s ? a : s, x1 = b < e ? b : e;
            if (x0 >= x1) continue;
            uint32_t vel = mj_vel(c);
            if (vel == 100u) suma(acc, a, x0, x1, c->ruta, (uint64_t)c->ent * 48u + (x0 - s), 0, 0, &ev, fn, u);
            else suma_vel(acc, a, x0, x1, c->ruta, ((uint64_t)c->ent * 48u << 16) + (x0 - s) * ((uint64_t)vel * 65536u / 100u), (uint64_t)vel * 65536u / 100u, &ev, fn, u);   /* SOMA_627 */
        }
        for (uint32_t k = 0; k < p->nm; ++k) {
            const struct mj_musica *ms = &p->m[k];
            uint64_t s = (uint64_t)ms->ini * 48u, e = (uint64_t)mj_musica_fin(p, k) * 48u;
            uint64_t x0 = a > s ? a : s, x1 = b < e ? b : e;
            while (x0 < x1) {                                          /* en bucle, el archivo da la vuelta en medio del tramo */
                uint64_t pos = mus_pos(ms, x0), y1 = x1;
                if (ms->bucle && ms->fuente_ms > ms->ent + 200u) { uint64_t fa = (uint64_t)ms->fuente_ms * 48u; if (pos + (y1 - x0) > fa) y1 = x0 + (fa - pos); }
                suma(acc, a, x0, y1, ms->ruta, pos, mj_gan_mus(p, k, x0), mj_gan_mus(p, k, y1 - 1), 0, fn, u);
                x0 = y1;
            }
        }
        uint64_t w0 = a > f0 ? a : f0, w1 = b < fin ? b : fin;
        for (uint64_t f = w0; f < w1; ++f) { out[2u * (f - f0)] = limita(acc[2u * (f - a)]); out[2u * (f - f0) + 1] = limita(acc[2u * (f - a) + 1]); }
    }
}

/* ================================================================== SOMA_627_MONTAJE_FILTROS: color y velocidad */
static const char *const FIL[MJ_F_N] = { "ninguno", "bn", "sepia", "vivo", "calido", "frio", "cine", "antiguo", "drama" };
static const char *const FIL_T[MJ_F_N] = { "Ninguno", "B/N", "Sepia", "Vivo", "C\xc3\xa1lido", "Fr\xc3\xado", "Cine", "Antiguo", "Drama" };
const char *mj_nombre_filtro(int f) { return f >= 0 && f < MJ_F_N ? FIL[f] : FIL[0]; }
const char *mj_titulo_filtro(int f) { return f >= 0 && f < MJ_F_N ? FIL_T[f] : FIL_T[0]; }
int mj_tiene_color(const struct mj_clip *c) { return c->filtro || c->brillo || c->contraste || c->satur || c->temp || c->vineta; }
int mj_filtro(struct mj_proy *p, uint32_t i, int f)
{
    if (i >= p->n || f < 0 || f >= MJ_F_N) return -1;
    p->c[i].filtro = (uint8_t)f; return 0;
}
int mj_color(struct mj_proy *p, uint32_t i, int brillo, int contraste, int satur, int temp, int vineta)
{
    if (i >= p->n || brillo < -100 || brillo > 100 || contraste < -100 || contraste > 100 || satur < -100 || satur > 100 || temp < -100 || temp > 100 || vineta < 0 || vineta > 100) return -1;
    struct mj_clip *c = &p->c[i];
    c->brillo = (int8_t)brillo; c->contraste = (int8_t)contraste; c->satur = (int8_t)satur; c->temp = (int8_t)temp; c->vineta = (uint8_t)vineta;
    return 0;
}
int mj_velocidad(struct mj_proy *p, uint32_t i, uint32_t pct)
{
    if (i >= p->n || pct < 25 || pct > 400 || p->c[i].tipo != MJ_VIDEO) return -1;
    struct mj_clip c = p->c[i]; c.vel = (uint16_t)(pct == 100 ? 0 : pct);
    if (!valido(&c)) return -1;                                   /* a 4x un trozo muy corto se queda en nada */
    p->c[i] = c;
    return 0;
}
void mj_colorea(const struct mj_clip *c, uint32_t *px, uint32_t W, uint32_t H)
{
    struct color k; color_prepara(c, &k, W, H);
    if (!k.activo) return;
    for (uint32_t y = 0; y < H; ++y) for (uint32_t x = 0; x < W; ++x) px[(size_t)y * W + x] = color_px(&k, px[(size_t)y * W + x], (int32_t)x, (int32_t)y);
}

/* ================================================================== SOMA_628_MONTAJE_PRO */
int mj_formato(struct mj_proy *p, uint32_t w, uint32_t h, uint32_t fps)
{
    if (w < 160 || w > 1920 || h < 90 || h > 1920 || (w & 1) || (h & 1) || (fps != 24 && fps != 25 && fps != 30)) return -1;
    p->w = w; p->h = h; p->fps = fps; return 0;
}
int mj_encaje(struct mj_proy *p, uint32_t i, int e)
{
    if (i >= p->n || e < 0 || e > MJ_E_AJUSTAR) return -1;
    p->c[i].encaje = (uint8_t)e; return 0;
}
int mj_marca(struct mj_proy *p, uint32_t t)
{
    for (uint32_t k = 0; k < p->nmarca; ++k)
        if ((p->marca[k] > t ? p->marca[k] - t : t - p->marca[k]) < 150u) {
            for (uint32_t j = k; j + 1 < p->nmarca; ++j) p->marca[j] = p->marca[j + 1];
            p->nmarca--; return 0;
        }
    if (p->nmarca >= MJ_MARCAS) return -1;
    uint32_t k = p->nmarca; while (k && p->marca[k - 1] > t) { p->marca[k] = p->marca[k - 1]; k--; }
    p->marca[k] = t; p->nmarca++;
    return 1;
}
int mj_marca_sig(const struct mj_proy *p, uint32_t t, int dir, uint32_t *o)
{
    if (dir > 0) { for (uint32_t k = 0; k < p->nmarca; ++k) if (p->marca[k] > t + 20u) { *o = p->marca[k]; return 1; } return 0; }
    for (uint32_t k = p->nmarca; k-- > 0;) if (p->marca[k] + 20u < t) { *o = p->marca[k]; return 1; }
    return 0;
}
int mj_borde_sig(const struct mj_proy *p, uint32_t t, int dir, uint32_t *o)
{
    uint32_t best = 0; int hay = 0;
    for (uint32_t i = 0; i <= p->n; ++i) {
        uint32_t b = i < p->n ? mj_inicio(p, i) : mj_total(p);
        if (dir > 0 ? b > t + 20u && (!hay || b < best) : b + 20u < t && (!hay || b > best)) { best = b; hay = 1; }
        if (i < p->n) { uint32_t f = mj_inicio(p, i) + mj_dur_clip(&p->c[i]);   /* el final de un clip que se solapa con el siguiente */
            if (dir > 0 ? f > t + 20u && (!hay || f < best) : f + 20u < t && (!hay || f > best)) { best = f; hay = 1; } }
    }
    if (hay) *o = best;
    return hay;
}
uint32_t mj_iman(const struct mj_proy *p, uint32_t t, uint32_t radio, uint32_t extra, int *pegado)
{
    uint32_t best = t, dmin = radio + 1u;
#define PRUEBA(v) do { uint32_t v_ = (v), d_ = v_ > t ? v_ - t : t - v_; if (d_ < dmin) { dmin = d_; best = v_; } } while (0)
    for (uint32_t i = 0; i < p->n; ++i) { PRUEBA(mj_inicio(p, i)); PRUEBA(mj_inicio(p, i) + mj_dur_clip(&p->c[i])); }
    for (uint32_t k = 0; k < p->nmarca; ++k) PRUEBA(p->marca[k]);
    for (uint32_t k = 0; k < p->nm; ++k) { PRUEBA(p->m[k].ini); PRUEBA(mj_musica_fin(p, k)); }
    if (extra != 0xFFFFFFFFu) PRUEBA(extra);
#undef PRUEBA
    if (pegado) *pegado = dmin <= radio;
    return dmin <= radio ? best : t;
}

/* ================================================================== SOMA_630_MONTAJE_ACABADO */
const char *mj_nombre_titulo(int pos) { static const char *const N[MJ_TIT_N] = { "abajo", "centro", "banda", "creditos" }; return pos >= 0 && pos < MJ_TIT_N ? N[pos] : N[0]; }
uint32_t mj_normaliza(uint64_t rms2, uint32_t pico)
{
    if (!rms2 || !pico) return 32768u;
    /* objetivo: rms = 32768 * 10^(-16/20) = 5193; ganancia = 5193 / sqrt(rms2) */
    uint64_t r = 0, b = 1ull << 31; while (b) { if ((r + b) * (r + b) <= rms2) r += b; b >>= 1; }   /* raiz entera */
    if (!r) r = 1;
    uint64_t g = 5193ull * 32768u / r;
    uint64_t gmax = 29204ull * 32768u / pico;                        /* el pico, a -1 dBFS como mucho (antes del limitador) */
    if (g > gmax) g = gmax;
    if (g > 8u * 32768u) g = 8u * 32768u;                            /* +18 dB como mucho */
    if (g < 32768u / 8u) g = 32768u / 8u;
    return (uint32_t)g;
}
