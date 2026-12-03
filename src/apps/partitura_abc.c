/* SOMA_463_PARTITURA_IA: ver partitura_abc.h */
#include "partitura_abc.h"
#include "mem.h"

static int ln(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static void cp(char *d, const char *s, int cap) { int i = 0; if (cap <= 0) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static int mi(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
static int es_dig(int c) { return c >= '0' && c <= '9'; }
static int es_letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int pref_ci(const char *s, const char *p) { while (*p) { if (mi((unsigned char)*s) != mi((unsigned char)*p)) return 0; s++; p++; } return 1; }
static const char *sp(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }
static int num(const char **s) { int v = 0, d = 0; while (es_dig(**s) && d < 9) { v = v * 10 + (**s - '0'); (*s)++; d++; } return d ? v : -1; }

/* ================================================================ tonalidades y tempo */
int pt_abc_armadura(const char *k)
{
    k = sp(k);
    if (!*k || pref_ci(k, "none") || pref_ci(k, "hp")) return 0;
    static const int8_t BASE[7] = { 3, 5, 0, 2, 4, -1, 1 };        /* A B C D E F G (armadura de su modo mayor) */
    int c = mi((unsigned char)*k);
    if (c < 'a' || c > 'g') return 99;
    int a = BASE[c - 'a'];
    k++;
    if (*k == '#') { a += 7; k++; } else if (*k == 'b') { a -= 7; k++; }
    k = sp(k);
    int off = 0;
    if (pref_ci(k, "maj") || pref_ci(k, "ion")) off = 0;
    else if (pref_ci(k, "mix")) off = -1;
    else if (pref_ci(k, "dor")) off = -2;
    else if (pref_ci(k, "phr")) off = -4;
    else if (pref_ci(k, "lyd")) off = 1;
    else if (pref_ci(k, "loc")) off = -5;
    else if (pref_ci(k, "aeo") || pref_ci(k, "min") || (mi((unsigned char)*k) == 'm' && !es_letra((unsigned char)k[1]))) off = -3;
    a += off;
    return a < -7 || a > 7 ? 99 : a;
}
static int tempo_palabra(const char *s)
{
    static const struct { const char *p; int t; } T[] = {
        { "prestissimo", 200 }, { "presto", 168 }, { "vivacissimo", 172 }, { "vivace", 150 }, { "vivo", 150 }, { "allegrissimo", 160 }, { "allegretto", 116 },
        { "allegro", 132 }, { "moderato", 108 }, { "andantino", 92 }, { "andante", 84 }, { "adagietto", 74 }, { "adagio", 66 }, { "larghetto", 60 },
        { "lento", 56 }, { "largo", 50 }, { "grave", 40 }, { 0, 0 } };
    for (const char *p = s; *p; p++) for (int i = 0; T[i].p; i++) if (pref_ci(p, T[i].p)) return T[i].t;
    return 0;
}
static int lee_tempo(const char *v)                               /* "1/4=120", "120", "\"Allegro\" 3/8=60", "Allegro" -> negras por minuto */
{
    const char *e = v; while (*e && *e != '=') e++;
    if (*e == '=') {
        const char *q = e + 1; q = sp(q); int bpm = num(&q);
        int bn = 0, bd = 0;                                       /* la figura del pulso (la ultima fraccion antes del =) */
        for (const char *p = v; p < e; p++) if (es_dig(*p) && (p == v || !es_dig(p[-1]))) {
            const char *z = p; int a = num(&z);
            if (*z == '/') { z++; int b = num(&z); if (a > 0 && b > 0) { bn += a * (16 / (b <= 16 ? b : 16)); bd = 16; } }
        }
        if (bpm <= 0) return tempo_palabra(v);
        if (!bd) return bpm;
        return bpm * bn * 4 / bd;
    }
    const char *q = sp(v);
    if (*q == '"') { int t = tempo_palabra(q); if (t) return t; }
    if (es_dig(*q)) return num(&q);
    return tempo_palabra(v);
}

/* ================================================================ lo leido, voz a voz */
enum { EV_FIG = 1, EV_BARRA, EV_M, EV_K, EV_Q, EV_MULTI };
#define B_REPINI 1
#define B_REPFIN 2
#define B_DOBLE  4
struct ev { uint8_t k, fl; int16_t a, b; uint32_t dur; struct pt_fig f; };
#define NV PT_MAXP
struct voz {
    char id[16], nombre[24];
    int clave, prog, perc, usada;
    struct ev *e; int n, cap;
    int8_t acc[7][10];
    int linea0;                                                   /* primer evento de la ultima linea de musica (para w:) */
};
struct est {
    struct voz v[NV]; int nv, cur;
    int ln_num, ln_den;                                           /* L: */
    int arm, mnum, mden, tempo, hay_cab, hay_k;
    char titulo[64], autor[48];
    /* lo pendiente para la siguiente nota */
    char cifra[12]; uint8_t din, art;
    int tup_n, tup_q, tup_p;                                     /* tresillos: notas que faltan, factor q/p */
    int roto;                                                    /* > o <: 0, o el factor de la siguiente (en cuartos) */
    int err;
};
static int voz_de(struct est *S, const char *id)
{
    for (int i = 0; i < S->nv; i++) if (!S->v[i].id[0] ? !id[0] : (id[0] && pref_ci(S->v[i].id, id) && ln(S->v[i].id) == ln(id))) return i;
    if (S->nv >= NV) return NV - 1;
    struct voz *v = &S->v[S->nv]; cp(v->id, id, sizeof v->id); v->clave = -1; v->prog = -1;
    for (int a = 0; a < 7; a++) for (int b = 0; b < 10; b++) v->acc[a][b] = 99;
    return S->nv++;
}
static struct ev *pon(struct est *S, int k)
{
    struct voz *v = &S->v[S->cur];
    if (v->n == v->cap) {
        int nc = v->cap ? v->cap * 2 : 256;
        if (nc > 200000) { S->err = 1; return 0; }
        struct ev *ne = (struct ev *)kmalloc((uint32_t)nc * sizeof *ne);
        if (!ne) { S->err = 1; return 0; }
        for (int i = 0; i < v->n; i++) ne[i] = v->e[i];
        if (v->e) kfree(v->e);
        v->e = ne; v->cap = nc;
    }
    struct ev *e = &v->e[v->n++];
    uint8_t *z = (uint8_t *)e; for (uint32_t i = 0; i < sizeof *e; i++) z[i] = 0;
    e->k = (uint8_t)k;
    return e;
}
static struct ev *ultima_fig(struct est *S)
{
    struct voz *v = &S->v[S->cur];
    for (int i = v->n - 1; i >= 0; i--) { if (v->e[i].k == EV_FIG) return &v->e[i]; if (v->e[i].k == EV_BARRA) return 0; }
    return 0;
}
static void limpia_acc(struct voz *v) { for (int a = 0; a < 7; a++) for (int b = 0; b < 10; b++) v->acc[a][b] = 99; }
static int alt_arm(int arm, int paso)
{
    static const uint8_t SOST[7] = { 3, 0, 4, 1, 5, 2, 6 }, BEM[7] = { 6, 2, 5, 1, 4, 0, 3 };
    for (int k = 0; k < arm && k < 7; k++) if (SOST[k] == paso) return 1;
    for (int k = 0; k < -arm && k < 7; k++) if (BEM[k] == paso) return -1;
    return 0;
}
static int clave_de(const char *s)                                /* clef=..., o la palabra suelta */
{
    for (const char *p = s; *p; p++) {
        if (p != s && es_letra((unsigned char)p[-1])) continue;
        if (pref_ci(p, "clef=")) { const char *q = p + 5; if (*q == '"') q++; return clave_de(q) >= 0 ? clave_de(q) : -1; }
        if (pref_ci(p, "treble-8") || pref_ci(p, "treble8") || pref_ci(p, "tenor8")) return PT_SOL8;
        if (pref_ci(p, "treble") || pref_ci(p, "g2")) return PT_SOL;
        if (pref_ci(p, "bass") || pref_ci(p, "f4")) return PT_FA;
        if (pref_ci(p, "alto") || pref_ci(p, "tenor") || pref_ci(p, "c3") || pref_ci(p, "c4")) return PT_DO3;
        if (pref_ci(p, "perc") || pref_ci(p, "drum")) return PT_PERC;
    }
    return -1;
}
static void lee_propiedad(const char *s, const char *clave, char *out, int cap)   /* name="Melodia" */
{
    out[0] = 0;
    for (const char *p = s; *p; p++) {
        if (p != s && es_letra((unsigned char)p[-1])) continue;
        if (!pref_ci(p, clave)) continue;
        const char *q = p + ln(clave); q = sp(q);
        if (*q != '=') continue;
        q = sp(q + 1);
        int i = 0;
        if (*q == '"') { q++; while (*q && *q != '"' && i + 1 < cap) out[i++] = *q++; }
        else while (*q && *q != ' ' && i + 1 < cap) out[i++] = *q++;
        out[i] = 0;
        return;
    }
}
static void campo(struct est *S, int c, const char *v, int en_linea);
static void lee_v(struct est *S, const char *v)
{
    v = sp(v);
    char id[16]; int i = 0;
    while (*v && *v != ' ' && *v != ']' && i < 15) id[i++] = *v++;
    id[i] = 0;
    S->cur = voz_de(S, id);
    struct voz *x = &S->v[S->cur];
    int cl = clave_de(v); if (cl >= 0) { x->clave = cl; if (cl == PT_PERC) x->perc = 1; }
    char nm[24]; lee_propiedad(v, "name", nm, sizeof nm); if (!nm[0]) lee_propiedad(v, "nm", nm, sizeof nm);
    if (nm[0]) cp(x->nombre, nm, sizeof x->nombre);
}
static void campo(struct est *S, int c, const char *v, int en_linea)
{
    (void)en_linea;
    v = sp(v);
    switch (c) {
    case 'X': break;
    case 'T': if (!S->titulo[0]) { cp(S->titulo, v, sizeof S->titulo); int k = ln(S->titulo); while (k && (S->titulo[k - 1] == ' ' || S->titulo[k - 1] == '\r')) S->titulo[--k] = 0; } break;
    case 'C': if (!S->autor[0]) { cp(S->autor, v, sizeof S->autor); int k = ln(S->autor); while (k && (S->autor[k - 1] == ' ' || S->autor[k - 1] == '\r')) S->autor[--k] = 0; } break;
    case 'L': { const char *q = v; int a = num(&q); if (a > 0 && *q == '/') { q++; int b = num(&q); if (b > 0 && b <= 64 && a <= 8) { S->ln_num = a; S->ln_den = b; } } break; }
    case 'M': {
        int a = 0, b = 0;
        if (pref_ci(v, "C|")) { a = 2; b = 2; } else if (pref_ci(v, "C")) { a = 4; b = 4; } else if (pref_ci(v, "none")) { a = 4; b = 4; }
        else { const char *q = v; a = num(&q); if (*q == '/') { q++; b = num(&q); } }
        if (a < 1 || a > 32 || (b != 1 && b != 2 && b != 4 && b != 8 && b != 16 && b != 32)) break;
        if (!S->hay_k) { S->mnum = a; S->mden = b; if (!S->ln_num) { if (a * 4 < 3 * b) { S->ln_num = 1; S->ln_den = 16; } } }
        else { struct ev *e = pon(S, EV_M); if (e) { e->a = (int16_t)a; e->b = (int16_t)b; } }
        break; }
    case 'Q': { int t = lee_tempo(v); if (t < 20 || t > 400) break; if (!S->hay_k) S->tempo = t; else { struct ev *e = pon(S, EV_Q); if (e) e->a = (int16_t)t; } break; }
    case 'K': {
        int a = pt_abc_armadura(v); int cl = clave_de(v);
        if (a == 99) a = 0;
        if (!S->hay_k) { S->arm = a; S->hay_k = 1; }
        else if (a != S->arm) { S->arm = a; struct ev *e = pon(S, EV_K); if (e) e->a = (int16_t)a; }
        if (cl >= 0) { struct voz *x = &S->v[S->cur]; x->clave = cl; if (cl == PT_PERC) x->perc = 1; }
        break; }
    case 'V': lee_v(S, v); break;
    default: break;
    }
}

/* ---------------------------------------------------------------- las notas */
static void deco(struct est *S, const char *d, int n)
{
    char t[24]; int i = 0; while (i < n && i < 23) { t[i] = d[i]; i++; } t[i] = 0;
    static const char *const DIN[9] = { "", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" };
    for (int k = 8; k >= 1; k--) if (ln(t) == ln(DIN[k]) && pref_ci(t, DIN[k])) { S->din = (uint8_t)k; return; }
    if (pref_ci(t, "staccato")) S->art |= PT_ART_STACCATO;
    else if (pref_ci(t, "accent") || pref_ci(t, ">") || pref_ci(t, "emphasis")) S->art |= PT_ART_ACENTO;
    else if (pref_ci(t, "tenuto")) S->art |= PT_ART_TENUTO;
    else if (pref_ci(t, "fermata")) S->art |= PT_ART_CALDERON;
}
/* una nota (sin la duracion): alteracion, letra, octava. 0 bien */
static int lee_altura(struct est *S, const char **pp, struct pt_nota *n)
{
    const char *p = *pp; int alt = 99;
    if (*p == '^') { alt = 1; p++; if (*p == '^') { alt = 2; p++; } }
    else if (*p == '_') { alt = -1; p++; if (*p == '_') { alt = -2; p++; } }
    else if (*p == '=') { alt = 0; p++; }
    int c = *p, oct;
    if (c >= 'A' && c <= 'G') oct = 4; else if (c >= 'a' && c <= 'g') oct = 5; else return -1;
    static const uint8_t PASO[7] = { 5, 6, 0, 1, 2, 3, 4 };       /* a b c d e f g -> la si do re mi fa sol */
    int paso = PASO[mi(c) - 'a'];
    p++;
    while (*p == '\'' || *p == ',') { oct += *p == '\'' ? 1 : -1; p++; }
    if (oct < 0) oct = 0;
    if (oct > 9) oct = 9;
    struct voz *v = &S->v[S->cur];
    if (alt != 99) v->acc[paso][oct] = (int8_t)alt;
    else alt = v->acc[paso][oct] != 99 ? v->acc[paso][oct] : alt_arm(S->arm, paso);
    n->paso = (uint8_t)paso; n->alt = (int8_t)alt; n->oct = (int8_t)oct; n->liga = 0;
    *pp = p;
    return 0;
}
static void lee_largo(const char **pp, int *a, int *b)            /* A2, A/2, A/, A//, A3/2 */
{
    const char *p = *pp; int x = 1, y = 1;
    if (es_dig(*p)) x = num(&p);
    while (*p == '/') { p++; if (es_dig(*p)) { int d = num(&p); y *= d > 0 ? d : 1; } else y *= 2; if (y > 4096) break; }
    if (x <= 0) x = 1;
    *a = x; *b = y; *pp = p;
}
static uint32_t ticks(struct est *S, int a, int b)
{
    uint64_t t = (uint64_t)PT_REDONDA * (uint32_t)S->ln_num * (uint32_t)a / ((uint64_t)S->ln_den * (uint32_t)b);
    return t > 60000 ? 60000 : (uint32_t)t;
}
static void nota_hecha(struct est *S, struct ev *e)
{
    struct pt_fig *f = &e->f;
    if (S->cifra[0]) { cp(f->cifra, S->cifra, sizeof f->cifra); S->cifra[0] = 0; }
    f->din = S->din; f->art = S->art; S->din = 0; S->art = 0;
    if (S->roto) { e->dur = e->dur * (uint32_t)S->roto / 4; S->roto = 0; }
    if (S->tup_n > 0) {
        e->dur = e->dur * (uint32_t)S->tup_q / (uint32_t)S->tup_p;
        if (S->tup_p == 3 && S->tup_q == 2) f->tres = 1;
        S->tup_n--;
    }
}
static void barra(struct est *S, const char *b, int n)
{
    struct ev *e = pon(S, EV_BARRA); if (!e) return;
    int fl = 0;
    if (b[0] == ':') fl |= B_REPFIN;
    if (b[n - 1] == ':') fl |= B_REPINI;
    for (int i = 0; i + 1 < n; i++) if ((b[i] == '|' && (b[i + 1] == '|' || b[i + 1] == ']')) || (b[i] == '[' && b[i + 1] == '|')) fl |= B_DOBLE;
    e->fl = (uint8_t)fl;
    limpia_acc(&S->v[S->cur]);
}
/* una linea de musica */
static void linea(struct est *S, const char *l, const char *fin)
{
    S->v[S->cur].linea0 = S->v[S->cur].n;
    S->v[S->cur].usada = 1;
    const char *p = l;
    while (p < fin && !S->err) {
        int c = (unsigned char)*p;
        if (c == '%') break;
        if (c == ' ' || c == '\t' || c == '`' || c == ')' || c == '\\' || c == '\r' || c == ',' || c == '\'' || c == '~' || c == 'y') { p++; continue; }
        if (c == '"') {
            const char *q = p + 1; while (q < fin && *q != '"') q++;
            if (q > p + 1 && !(p[1] == '^' || p[1] == '_' || p[1] == '<' || p[1] == '>' || p[1] == '@')) {
                int k = 0; for (const char *z = p + 1; z < q && k < 11; z++) S->cifra[k++] = *z;
                S->cifra[k] = 0;
            }
            p = q < fin ? q + 1 : q; continue;
        }
        if (c == '!' || (c == '+' && p + 1 < fin && es_letra((unsigned char)p[1]))) {
            const char *q = p + 1; while (q < fin && *q != c && q - p < 30) q++;
            if (q < fin && *q == c) { deco(S, p + 1, (int)(q - p - 1)); p = q + 1; } else p++;
            continue;
        }
        if (c == '.') { S->art |= PT_ART_STACCATO; p++; continue; }
        if (c == 'H') { S->art |= PT_ART_CALDERON; p++; continue; }
        if (c == 'L') { S->art |= PT_ART_ACENTO; p++; continue; }
        if (c == 'M' || c == 'O' || c == 'P' || c == 'S' || c == 'T' || c == 'u' || c == 'v') { p++; continue; }
        if (c == '{') { while (p < fin && *p != '}') p++; if (p < fin) p++; continue; }
        if (c == '(') {
            if (p + 1 < fin && es_dig(p[1])) {
                const char *q = p + 1; int pp_ = num(&q), qq = 0, rr = 0;
                if (*q == ':') { q++; if (es_dig(*q)) qq = num(&q); if (*q == ':') { q++; if (es_dig(*q)) rr = num(&q); } }
                if (pp_ < 2 || pp_ > 9) { p = q; continue; }
                if (qq <= 0) { int compuesto = S->mden == 8 && S->mnum % 3 == 0 && S->mnum > 3; qq = pp_ == 3 ? 2 : pp_ == 2 ? 3 : pp_ == 4 ? 3 : pp_ == 6 ? 2 : pp_ == 8 ? 3 : compuesto ? 3 : 2; }
                if (rr <= 0) rr = pp_;
                S->tup_p = pp_; S->tup_q = qq; S->tup_n = rr;
                p = q; continue;
            }
            p++; continue;
        }
        if (c == '[' && p + 2 < fin && es_letra((unsigned char)p[1]) && p[2] == ':') {   /* [K:G] */
            const char *q = p + 3; while (q < fin && *q != ']') q++;
            char t[80]; int k = 0; for (const char *z = p + 3; z < q && k < 79; z++) t[k++] = *z; t[k] = 0;
            campo(S, p[1], t, 1);
            p = q < fin ? q + 1 : q; continue;
        }
        if (c == '|' || c == ':' || (c == '[' && p + 1 < fin && (p[1] == '|' || es_dig(p[1])))) {
            const char *q = p;
            if (*q == '[' && es_dig(q[1])) { q++; while (q < fin && (es_dig(*q) || *q == ',' || *q == '-')) q++; p = q; continue; }   /* [1 [2: casillas */
            while (q < fin && (*q == '|' || *q == ':' || *q == ']' || (*q == '[' && q + 1 < fin && q[1] == '|'))) q++;
            if (q - p == 1 && *p == ':') { p++; continue; }
            barra(S, p, (int)(q - p));
            while (q < fin && es_dig(*q)) q++;                    /* |1 |2 */
            p = q; continue;
        }
        if (c == '-') { struct ev *e = ultima_fig(S); if (e) for (int k = 0; k < e->f.nn; k++) e->f.n[k].liga = 1; p++; continue; }
        if (c == '>' || c == '<') {
            int n = 0; char ch = (char)c; while (p < fin && *p == ch) { n++; p++; }
            struct ev *e = ultima_fig(S);
            if (e && n <= 3) {
                int largo = n == 1 ? 6 : n == 2 ? 7 : 15, corto = n == 1 ? 2 : n == 2 ? 1 : 1;     /* en cuartos (u octavos para >>>) */
                int div = n == 3 ? 8 : 4;
                if (c == '>') { e->dur = e->dur * (uint32_t)largo / (uint32_t)div; S->roto = corto * 4 / div ? corto * 4 / div : 1; }
                else { e->dur = e->dur * (uint32_t)corto / (uint32_t)div; S->roto = largo * 4 / div; }
            }
            continue;
        }
        if (c == 'z' || c == 'x') {
            p++; int a, b; lee_largo(&p, &a, &b);
            struct ev *e = pon(S, EV_FIG); if (!e) break;
            e->dur = ticks(S, a, b); nota_hecha(S, e); e->f.din = 0; e->f.art = 0;
            continue;
        }
        if (c == 'Z' || c == 'X') {
            p++; int n = 1; if (es_dig(*p)) n = num(&p);
            struct ev *e = pon(S, EV_MULTI); if (!e) break;
            e->a = (int16_t)(n < 1 ? 1 : n > 999 ? 999 : n);
            continue;
        }
        if (c == '[') {                                           /* acorde */
            const char *q = p + 1;
            struct pt_fig f; uint8_t *z = (uint8_t *)&f; for (uint32_t i = 0; i < sizeof f; i++) z[i] = 0;
            uint32_t d0 = 0; int liga_todas = 1, alguna = 0;
            while (q < fin && *q != ']') {
                if (*q == '^' || *q == '_' || *q == '=' || (mi((unsigned char)*q) >= 'a' && mi((unsigned char)*q) <= 'g')) {
                    struct pt_nota n;
                    if (lee_altura(S, &q, &n)) { q++; continue; }
                    int a, b; lee_largo(&q, &a, &b);
                    if (!d0) d0 = ticks(S, a, b);
                    if (*q == '-') { n.liga = 1; q++; } else liga_todas = 0;
                    alguna = 1;
                    int rep = 0; for (int k = 0; k < f.nn; k++) if (pt_midi(&f.n[k]) == pt_midi(&n)) rep = 1;
                    if (!rep && f.nn < PT_MAXN) f.n[f.nn++] = n;
                } else q++;
            }
            if (q < fin) q++;
            int a, b; lee_largo(&q, &a, &b);
            if (alguna && f.nn) {
                for (int x = 1; x < f.nn; x++) for (int y = x; y > 0 && pt_midi(&f.n[y]) < pt_midi(&f.n[y - 1]); y--) { struct pt_nota t = f.n[y]; f.n[y] = f.n[y - 1]; f.n[y - 1] = t; }
                (void)liga_todas;
                struct ev *e = pon(S, EV_FIG); if (!e) break;
                e->f = f; e->dur = (uint32_t)((uint64_t)d0 * (uint32_t)a / (uint32_t)b);
                nota_hecha(S, e);
            }
            p = q; continue;
        }
        if (c == '^' || c == '_' || c == '=' || (mi(c) >= 'a' && mi(c) <= 'g')) {
            struct pt_nota n;
            if (lee_altura(S, &p, &n)) { p++; continue; }
            int a, b; lee_largo(&p, &a, &b);
            struct ev *e = pon(S, EV_FIG); if (!e) break;
            e->f.nn = 1; e->f.n[0] = n;
            e->dur = ticks(S, a, b);
            nota_hecha(S, e);
            continue;
        }
        p++;
    }
}
/* letra (w:) para la ultima linea de musica de la voz: una silaba por nota (no a las que siguen a una ligadura) */
static void letra(struct est *S, const char *l, const char *fin)
{
    struct voz *v = &S->v[S->cur];
    int i = v->linea0, prev_liga = 0;
    const char *p = l;
    while (p < fin) {
        while (p < fin && (*p == ' ' || *p == '\t' || *p == '\r')) p++;
        if (p >= fin) break;
        char s[16]; int k = 0, salta = 0;
        if (*p == '_' || *p == '*') { salta = 1; p++; }
        else if (*p == '|') { p++; continue; }
        else {
            while (p < fin && *p != ' ' && *p != '\t' && *p != '-' && *p != '_' && *p != '*' && *p != '|' && *p != '\r') {
                if (*p == '\\' && p + 1 < fin && p[1] == '-') { if (k < 14) s[k++] = '-'; p += 2; continue; }
                if (k < 14) s[k++] = *p == '~' ? ' ' : *p;
                p++;
            }
            if (p < fin && *p == '-') { if (k < 14) s[k++] = '-'; p++; }
        }
        s[k] = 0;
        for (; i < v->n; i++) {
            struct ev *e = &v->e[i];
            if (e->k != EV_FIG) continue;
            if (!e->f.nn) { prev_liga = 0; continue; }
            if (prev_liga) { prev_liga = e->f.n[0].liga; continue; }
            break;
        }
        if (i >= v->n) break;
        if (!salta && s[0]) cp(v->e[i].f.letra, s, sizeof v->e[i].f.letra);
        prev_liga = v->e[i].f.n[0].liga;
        i++;
    }
}

/* ---------------------------------------------------------------- el principio del tema */
static int es_campo(const char *l) { return ((l[0] >= 'A' && l[0] <= 'Z') || (l[0] >= 'a' && l[0] <= 'z')) && l[1] == ':'; }
const char *pt_abc_busca(const char *b)
{
    const char *primero = 0;
    for (const char *l = b; l && *l; ) {
        const char *q = sp(l);
        if (q[0] == 'X' && q[1] == ':') return q;
        if (!primero && es_campo(q) && (q[0] == 'T' || q[0] == 'M' || q[0] == 'L' || q[0] == 'K' || q[0] == 'Q')) primero = q;
        while (*l && *l != '\n') l++;
        if (*l) l++;
    }
    return primero;
}
/* una linea de texto (prosa) que se ha colado entre la musica */
static int es_prosa(const char *l, const char *fin)
{
    int raras = 0, dentro = 0;
    for (const char *p = l; p < fin; p++) {
        int c = (unsigned char)*p;
        if (c == '"' || c == '!') { dentro = dentro == c ? 0 : (dentro ? dentro : c); continue; }
        if (dentro) continue;
        if (c == '%') break;
        if (c >= 0x80) { raras++; continue; }
        if (!es_letra(c)) continue;
        if ((mi(c) >= 'a' && mi(c) <= 'g') || c == 'z' || c == 'x' || c == 'Z' || c == 'X' || c == 'y') continue;
        if (c == 'H' || c == 'L' || c == 'M' || c == 'O' || c == 'P' || c == 'S' || c == 'T' || c == 'u' || c == 'v') continue;
        if (p > l && p[-1] == '[' && p + 1 < fin && p[1] == ':') continue;
        raras++;
    }
    return raras >= 3;
}

/* ================================================================ armar la partitura */
struct pieza { uint8_t fig, pun, tres; uint32_t d; };
static int piezas(uint32_t dur, int tres, struct pieza *o, int max)
{
    int n = 0;
    if (tres) for (int f = 0; f <= PT_FIG_SEMIFUSA; f++) for (int pu = 0; pu <= 1; pu++) if (pt_dur(f, pu, 1) == dur) { o[0].fig = (uint8_t)f; o[0].pun = (uint8_t)pu; o[0].tres = 1; o[0].d = dur; return 1; }
    for (int f = 0; f <= PT_FIG_SEMIFUSA; f++) for (int pu = 0; pu <= 2; pu++) if (pt_dur(f, pu, 0) == dur) { o[0].fig = (uint8_t)f; o[0].pun = (uint8_t)pu; o[0].tres = 0; o[0].d = dur; return 1; }
    while (dur >= pt_dur(PT_FIG_SEMIFUSA, 0, 0) && n < max) {
        int bf = -1, bp = 0; uint32_t bd = 0;
        for (int f = 0; f <= PT_FIG_SEMIFUSA; f++) for (int pu = 0; pu <= 1; pu++) { uint32_t d = pt_dur(f, pu, 0); if (d <= dur && d > bd) { bd = d; bf = f; bp = pu; } }
        if (bf < 0) break;
        o[n].fig = (uint8_t)bf; o[n].pun = (uint8_t)bp; o[n].tres = 0; o[n].d = bd; n++;
        dur -= bd;
    }
    return n;
}
static void libera_est(struct est *S) { for (int i = 0; i < S->nv; i++) if (S->v[i].e) kfree(S->v[i].e); }
static void anota_malo(struct pt_abc_info *inf, int m, int v, uint32_t tiene, uint32_t debe)
{
    if (!inf) return;
    if (inf->malos < PT_ABC_MALOS) { inf->malo_m[inf->malos] = m; inf->malo_v[inf->malos] = v; inf->malo_tiene[inf->malos] = tiene; inf->malo_debe[inf->malos] = debe; }
    inf->malos++;
}
int pt_de_abc(struct pt_part *P, const char *b, uint32_t n, struct pt_abc_info *inf)
{
    if (inf) { uint8_t *z = (uint8_t *)inf; for (uint32_t i = 0; i < sizeof *inf; i++) z[i] = 0; }
    struct est *S = (struct est *)kmalloc(sizeof *S);
    if (!S) return -1;
    { uint8_t *z = (uint8_t *)S; for (uint32_t i = 0; i < sizeof *S; i++) z[i] = 0; }
    S->mnum = 4; S->mden = 4; S->tempo = 0; S->cur = voz_de(S, "");
    /* el texto, con un 0 al final y sin lo de antes del tema */
    char *t = (char *)kmalloc(n + 1);
    if (!t) { kfree(S); return -1; }
    for (uint32_t i = 0; i < n; i++) t[i] = b[i] ? b[i] : ' ';
    t[n] = 0;
    const char *ini = pt_abc_busca(t);
    if (!ini) { if (inf) cp(inf->error, "no hay m\303\272sica en notaci\303\263n ABC", sizeof inf->error); kfree(t); kfree(S); return -1; }
    int x_vistos = 0, en_cuerpo = 0;
    for (const char *l = ini; *l && !S->err; ) {
        const char *fin = l; while (*fin && *fin != '\n') fin++;
        const char *q = sp(l);
        if (q[0] == '`' && q[1] == '`' && q[2] == '`') { if (en_cuerpo) break; }
        else if (q[0] == '%' && q[1] == '%') {
            if (pref_ci(q + 2, "MIDI program")) {
                const char *z = q + 14; int a = -1, b2 = -1; z = sp(z); a = num(&z); z = sp(z); if (es_dig(*z)) b2 = num(&z);
                int pr = b2 >= 0 ? b2 : a; if (pr >= 0 && pr <= 127) S->v[S->cur].prog = pr;
            } else if (pref_ci(q + 2, "MIDI channel 10")) { S->v[S->cur].perc = 1; S->v[S->cur].clave = PT_PERC; }
        } else if (es_campo(q)) {
            if (q[0] == 'X') { if (x_vistos++) break; }
            else if (q[0] == 'w') { if (en_cuerpo) letra(S, q + 2, fin); }
            else if (q[0] != 'W') {
                char v[200]; int k = 0; for (const char *z = q + 2; z < fin && k < 199; z++) v[k++] = *z; v[k] = 0;
                int estaba = S->hay_k;
                campo(S, q[0], v, 0);
                if (q[0] == 'K' && !estaba) { en_cuerpo = 1; if (!S->ln_num) { S->ln_num = 1; S->ln_den = 8; } }
            }
        } else if (fin > q) {
            if (!en_cuerpo && S->ln_num == 0) { S->ln_num = 1; S->ln_den = 8; }
            if (!en_cuerpo) { S->hay_k = 1; en_cuerpo = 1; }
            if (!es_prosa(q, fin)) linea(S, q, fin);
        } else if (en_cuerpo && fin == q && S->v[0].n > 0) {
            /* una linea en blanco tras la musica: se acaba el tema (salvo que siga otra voz) */
            const char *z = *fin ? fin + 1 : fin; z = sp(z);
            if (!(es_campo(z) || (*z == '[' && z[1] == 'V'))) {
                int hay_mas = 0; for (const char *w = z; *w && *w != '\n'; w++) if (*w == '|') hay_mas = 1;
                if (!hay_mas) break;
            }
        }
        l = *fin ? fin + 1 : fin;
    }
    kfree(t);
    if (S->err) { libera_est(S); kfree(S); if (inf) cp(inf->error, "sin memoria", sizeof inf->error); return -1; }
    /* las voces con musica */
    int idx[NV], nv = 0, notas = 0;
    for (int i = 0; i < S->nv; i++) {
        int hay = 0; for (int k = 0; k < S->v[i].n; k++) if (S->v[i].e[k].k == EV_FIG || S->v[i].e[k].k == EV_MULTI) { hay = 1; if (S->v[i].e[k].k == EV_FIG && S->v[i].e[k].f.nn) notas++; }
        if (hay) idx[nv++] = i;
    }
    if (!nv || !notas) { libera_est(S); kfree(S); if (inf) cp(inf->error, "no hay notas", sizeof inf->error); return -1; }
    /* cuantos compases (el mas largo) y los cambios de compas, armadura y tempo (los de la primera voz) */
    int ncomp = 1;
    for (int j = 0; j < nv; j++) {
        struct voz *v = &S->v[idx[j]]; int nb = 0, lleno = 0;
        for (int k = 0; k < v->n; k++) {
            if (v->e[k].k == EV_FIG) lleno = 1;
            else if (v->e[k].k == EV_MULTI) { lleno = 1; nb += v->e[k].a - 1; }
            else if (v->e[k].k == EV_BARRA && lleno) { nb++; lleno = 0; }
        }
        if (lleno) nb++;
        if (nb > ncomp) ncomp = nb;
    }
    if (ncomp > PT_MAXC) ncomp = PT_MAXC;
    uint8_t prog[PT_MAXP];
    for (int j = 0; j < nv; j++) { struct voz *v = &S->v[idx[j]]; prog[j] = (uint8_t)(v->prog >= 0 ? v->prog : 0); }
    int tempo = S->tempo ? S->tempo : 100;
    if (pt_nueva(P, S->titulo[0] ? S->titulo : "Partitura", nv, prog, S->mnum, S->mden, S->arm, tempo, ncomp)) { libera_est(S); kfree(S); return -1; }
    if (S->autor[0]) cp(P->autor, S->autor, sizeof P->autor);
    for (int j = 0; j < nv; j++) {
        struct voz *v = &S->v[idx[j]]; struct pt_penta *pp = &P->p[j];
        if (v->perc) { pp->perc = 1; pp->clave = PT_PERC; pp->programa = 0; }
        else if (v->clave >= 0) pp->clave = (uint8_t)v->clave;
        else if (v->prog >= 0) pp->clave = (uint8_t)pt_programa_clave(v->prog);
        if (v->nombre[0]) cp(pp->nombre, v->nombre, sizeof pp->nombre);
    }
    {   /* cambios de la primera voz */
        struct voz *v = &S->v[idx[0]]; int nb = 0, lleno = 0;
        for (int k = 0; k < v->n; k++) {
            struct ev *e = &v->e[k];
            if (e->k == EV_FIG) lleno = 1;
            else if (e->k == EV_MULTI) { lleno = 1; nb += e->a - 1; }
            else if (e->k == EV_BARRA) { if (lleno) { nb++; lleno = 0; } }
            else if (nb < (int)P->nc) {
                int m = lleno && nb + 1 < (int)P->nc ? nb + 1 : nb;
                if (e->k == EV_M) pt_pon_compas(P, m, e->a, e->b);
                else if (e->k == EV_K) pt_pon_armadura(P, m, e->a);
                else if (e->k == EV_Q) pt_pon_tempo(P, m, e->a);
            }
        }
    }
    /* las notas, compas a compas */
    for (int j = 0; j < nv; j++) {
        struct voz *v = &S->v[idx[j]];
        uint32_t len0 = 0; int nb_tot = 0;
        { int lleno = 0, primero = 1; for (int k = 0; k < v->n; k++) { struct ev *e = &v->e[k];
            if (e->k == EV_FIG) { lleno = 1; if (primero) len0 += e->dur; }
            else if (e->k == EV_MULTI) { lleno = 1; if (primero) len0 = 0xFFFFFFu; }
            else if (e->k == EV_BARRA && lleno) { primero = 0; lleno = 0; nb_tot++; } }
          if (lleno) nb_tot++; }
        uint32_t L0 = pt_compas_ticks(&P->c[0]);
        uint32_t t = (len0 < L0 && nb_tot > 1) ? L0 - len0 : 0;
        if (t && j == 0 && inf) inf->anacrusa = 1;
        int m = 0, lleno = 0, extra = 0, nb = 0; uint32_t suma = 0;
        for (int k = 0; k < v->n && m < (int)P->nc; k++) {
            struct ev *e = &v->e[k];
            if (e->k == EV_FIG) {
                lleno = 1; suma += e->dur;
                struct pieza pz[16];
                int np = piezas(e->dur, e->f.tres, pz, 16);
                for (int q = 0; q < np && m < (int)P->nc; q++) {
                    struct pt_fig f = e->f;
                    f.dur = (uint16_t)pz[q].d; f.fig = pz[q].fig; f.puntos = pz[q].pun; f.tres = pz[q].tres;
                    if (q > 0) { f.din = 0; f.art = 0; f.cifra[0] = 0; f.letra[0] = 0; }
                    for (int z = 0; z < f.nn; z++) f.n[z].liga = q + 1 < np ? 1 : e->f.n[z].liga;
                    if (P->p[j].perc) for (int z = 0; z < f.nn; z++) f.n[z].alt = 0;
                    int mf; uint32_t tf;
                    if (pt_pon(P, m, j, t, &f, &mf, &tf)) { if (!f.tres) break; f.tres = 0; if (pt_pon(P, m, j, t, &f, &mf, &tf)) break; }
                    m = mf; t = tf;
                }
            } else if (e->k == EV_MULTI) { lleno = 1; extra += e->a - 1; suma = 0xFFFFFFu; }
            else if (e->k == EV_BARRA) {
                if (!lleno) { if ((e->fl & B_REPINI) && nb < (int)P->nc) P->c[nb].rep_ini = 1; continue; }
                int este = nb;                                    /* el compas que cierra esta barra */
                if (este < (int)P->nc) {
                    uint32_t debe = pt_compas_ticks(&P->c[este]);
                    int es_ana = este == 0 && len0 < debe && nb_tot > 1;
                    int cierra_ana = este == nb_tot - 1 && este > 0 && len0 < debe && suma + len0 == debe;   /* el ultimo completa la anacrusa */
                    if (suma != 0xFFFFFFu && suma != debe && !es_ana && !cierra_ana) anota_malo(inf, este, j, suma, debe);
                    if (e->fl & B_REPFIN) P->c[este].rep_fin = 2;
                    if (e->fl & B_DOBLE) P->c[este].doble = 1;
                }
                nb += 1 + extra; extra = 0; m = nb; t = 0; lleno = 0; suma = 0;
                if (m >= (int)P->nc) break;
                if (e->fl & B_REPINI) P->c[m].rep_ini = 1;
            }
        }
        if (lleno && suma != 0xFFFFFFu && nb < (int)P->nc) {     /* el ultimo compas, sin barra */
            uint32_t debe = pt_compas_ticks(&P->c[nb]);
            int cierra_ana = inf && inf->anacrusa && nb > 0 && suma + len0 == debe;
            if (suma != debe && !cierra_ana && !(nb == 0 && nb_tot == 1)) anota_malo(inf, nb, j, suma, debe);
        }
    }
    if ((int)P->nc > ncomp) pt_borra_compases(P, ncomp, (int)P->nc - ncomp);   /* (pt_pon deja uno de mas al acabar justo en la barra) */
    if (inf) { inf->voces = nv; inf->compases = (int)P->nc; inf->notas = notas; }
    libera_est(S); kfree(S);
    return 0;
}

/* ================================================================ escribir ABC */
struct sal { char *b; uint32_t cap, n; int lleno; };
static void put(struct sal *o, const char *s) { while (*s) { if (o->n + 1 < o->cap) o->b[o->n++] = *s; else o->lleno = 1; s++; } }
static void putn(struct sal *o, int v) { char t[16]; int k = 0; if (v < 0) { put(o, "-"); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 15); char r[16]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0; put(o, r); }
static void putc_(struct sal *o, char c) { char t[2] = { c, 0 }; put(o, t); }
static const char *tono(int arm)
{
    static const char *const T[15] = { "Cb", "Gb", "Db", "Ab", "Eb", "Bb", "F", "C", "G", "D", "A", "E", "B", "F#", "C#" };
    return arm >= -7 && arm <= 7 ? T[arm + 7] : "C";
}
static uint32_t mcd(uint32_t a, uint32_t b) { while (b) { uint32_t t = a % b; a = b; b = t; } return a; }
static void largo(struct sal *o, uint32_t d)                      /* en unidades de L:1/16 (120 ticks) */
{
    uint32_t a = d, b = 120, g = mcd(a, b); a /= g; b /= g;
    if (a != 1) putn(o, (int)a);
    if (b != 1) { put(o, "/"); if (b != 2) putn(o, (int)b); }
}
static void nota_abc(struct sal *o, const struct pt_part *P, int m, int s, int i, int k)
{
    const struct pt_nota *n = &P->c[m].f[s][i].n[k];
    int av = P->p[s].perc ? 99 : pt_alt_visible(P, m, s, i, k);
    if (av != 99) { if (av == 2) put(o, "^^"); else if (av == 1) put(o, "^"); else if (av == 0) put(o, "="); else if (av == -1) put(o, "_"); else if (av == -2) put(o, "__"); }
    static const char L[7] = { 'C', 'D', 'E', 'F', 'G', 'A', 'B' };
    int oc = n->oct;
    if (oc >= 5) { putc_(o, (char)(L[n->paso % 7] + 32)); for (int q = 5; q < oc; q++) put(o, "'"); }
    else { putc_(o, L[n->paso % 7]); for (int q = oc; q < 4; q++) put(o, ","); }
}
int pt_a_abc(const struct pt_part *P, char *b, uint32_t cap)
{
    struct sal o = { b, cap, 0, 0 };
    if (!cap) return -1;
    const struct pt_compas *c0 = &P->c[0];
    put(&o, "X:1\nT:"); put(&o, P->titulo[0] ? P->titulo : "Partitura"); put(&o, "\n");
    if (P->autor[0]) { put(&o, "C:"); put(&o, P->autor); put(&o, "\n"); }
    put(&o, "M:"); putn(&o, c0->num); put(&o, "/"); putn(&o, c0->den); put(&o, "\nL:1/16\nQ:1/4="); putn(&o, c0->tempo ? c0->tempo : 100); put(&o, "\n");
    for (int s = 0; s < P->np; s++) {
        const struct pt_penta *pp = &P->p[s];
        put(&o, "V:"); putn(&o, s + 1);
        put(&o, pp->perc ? " clef=perc" : pp->clave == PT_FA ? " clef=bass" : pp->clave == PT_DO3 ? " clef=alto" : pp->clave == PT_SOL8 ? " clef=treble-8" : " clef=treble");
        const char *nm = pp->nombre[0] ? pp->nombre : pt_instrumento(pp->perc ? 128 : pp->programa);
        put(&o, " name=\""); put(&o, nm); put(&o, "\"\n");
        if (pp->perc) put(&o, "%%MIDI channel 10\n");
        else { put(&o, "%%MIDI program "); putn(&o, pp->programa); put(&o, "\n"); }
    }
    put(&o, "K:"); put(&o, tono(c0->arm)); put(&o, "\n");
    for (int s = 0; s < P->np; s++) {
        put(&o, "V:"); putn(&o, s + 1); put(&o, "\n");
        int en_linea = 0, tres = 0; uint32_t ini_linea = 0;
        for (uint32_t m = 0; m < P->nc; m++) {
            const struct pt_compas *c = &P->c[m];
            if (m > 0 && (c->marca & 1)) { put(&o, "[M:"); putn(&o, c->num); put(&o, "/"); putn(&o, c->den); put(&o, "]"); }
            if (m > 0 && (c->marca & 2)) { put(&o, "[K:"); put(&o, tono(c->arm)); put(&o, "]"); }
            if (m > 0 && (c->marca & 4) && s == 0) { put(&o, "[Q:1/4="); putn(&o, c->tempo); put(&o, "]"); }
            if (c->rep_ini) put(&o, "|:");
            for (int i = 0; i < c->ne[s]; i++) {
                const struct pt_fig *f = &c->f[s][i];
                if (f->tres) { if (tres == 0) { put(&o, "(3"); tres = 3; } } else tres = 0;
                if (f->cifra[0] && f->nn) { put(&o, "\""); put(&o, f->cifra); put(&o, "\""); }
                if (f->din > 0 && f->din < PT_DIN_N) { static const char *const D[9] = { "", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" }; put(&o, "!"); put(&o, D[f->din]); put(&o, "!"); }
                if (f->art & PT_ART_STACCATO) put(&o, ".");
                if (f->art & PT_ART_ACENTO) put(&o, "!accent!");
                if (f->art & PT_ART_TENUTO) put(&o, "!tenuto!");
                if (f->art & PT_ART_CALDERON) put(&o, "!fermata!");
                uint32_t d = f->tres ? (uint32_t)f->dur * 3 / 2 : f->dur;
                if (!f->nn) { put(&o, "z"); largo(&o, d); }
                else if (f->nn == 1) { nota_abc(&o, P, (int)m, s, i, 0); largo(&o, d); if (f->n[0].liga) put(&o, "-"); }
                else {
                    put(&o, "[");
                    for (int k = 0; k < f->nn; k++) { nota_abc(&o, P, (int)m, s, i, k); if (f->n[k].liga) put(&o, "-"); }
                    put(&o, "]"); largo(&o, d);
                }
                if (tres) { tres--; }
                put(&o, " ");
            }
            if (c->rep_fin) put(&o, ":|");
            else if (m + 1 == P->nc) put(&o, "|]");
            else if (c->doble) put(&o, "||");
            else put(&o, "|");
            en_linea++;
            if (en_linea == 4 || m + 1 == P->nc) {
                put(&o, "\n");
                /* la letra de esta linea */
                int hay = 0;
                for (uint32_t q = ini_linea; q <= m; q++) for (int i = 0; i < P->c[q].ne[s]; i++) if (P->c[q].f[s][i].letra[0]) hay = 1;
                if (hay) {
                    put(&o, "w:");
                    int prev = 0;
                    for (uint32_t q = ini_linea; q <= m; q++) for (int i = 0; i < P->c[q].ne[s]; i++) {
                        const struct pt_fig *f = &P->c[q].f[s][i];
                        if (!f->nn) continue;
                        if (prev) { prev = f->n[0].liga; continue; }
                        put(&o, " ");
                        if (f->letra[0]) { for (const char *z = f->letra; *z; z++) { if (*z == ' ') put(&o, "~"); else if (*z == '-' && z[1]) put(&o, "\\-"); else putc_(&o, *z); } }
                        else put(&o, "*");
                        prev = f->n[0].liga;
                    }
                    put(&o, "\n");
                }
                en_linea = 0; ini_linea = m + 1;
            }
        }
    }
    if (o.lleno) return -1;
    o.b[o.n] = 0;
    return (int)o.n;
}
