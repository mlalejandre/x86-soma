/* SOMA_451_PARTITURAS: el modelo de la partitura (ver partitura.h). Logica pura: memoria con kmalloc, nada de pantalla ni sonido. */
#include "partitura.h"
#include "mem.h"

/* ------------------------------------------------------------------------------------------------ utilidades */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static const uint8_t BASE[7] = { 0, 2, 4, 5, 7, 9, 11 };
uint32_t pt_dur(int fig, int puntos, int tres)
{
    if (fig < 0 || fig > PT_FIG_SEMIFUSA) return 0;
    uint32_t b = (uint32_t)PT_REDONDA >> fig, d = b;
    if (puntos >= 1) d += b / 2;
    if (puntos >= 2) d += b / 4;
    if (tres) d = d * 2 / 3;
    return d;
}
uint32_t pt_compas_ticks(const struct pt_compas *c) { return c->den ? (uint32_t)c->num * (PT_REDONDA / c->den) : PT_REDONDA; }
int pt_midi(const struct pt_nota *n) { int v = 12 * (n->oct + 1) + BASE[n->paso % 7] + n->alt; return v < 0 ? 0 : v > 127 ? 127 : v; }

/* nombres de los instrumentos General MIDI que mas se usan (los demas, por familia) */
static const struct { uint8_t p; const char *n; } INSTR[] = {
    { 0, "Piano" }, { 4, "Piano el\303\251ctrico" }, { 6, "Clave" }, { 11, "Vibr\303\241fono" }, { 19, "\303\223rgano" }, { 21, "Acorde\303\263n" },
    { 24, "Guitarra" }, { 25, "Guitarra ac\303\272stica" }, { 26, "Guitarra el\303\251ctrica" }, { 32, "Bajo" }, { 33, "Bajo el\303\251ctrico" },
    { 40, "Viol\303\255n" }, { 41, "Viola" }, { 42, "Violonchelo" }, { 43, "Contrabajo" }, { 46, "Arpa" }, { 48, "Cuerdas" },
    { 52, "Coro" }, { 56, "Trompeta" }, { 57, "Tromb\303\263n" }, { 58, "Tuba" }, { 60, "Trompa" }, { 64, "Saxo soprano" },
    { 65, "Saxo alto" }, { 66, "Saxo tenor" }, { 68, "Oboe" }, { 70, "Fagot" }, { 71, "Clarinete" }, { 73, "Flauta" },
    { 74, "Flauta dulce" }, { 80, "Sintetizador" }, { 128, "Bater\303\255a" } };
/* percusion: cada sonido en su sitio del pentagrama, como en MuseScore (nota escrita -> sonido General MIDI). Lo que no esta en la
 * tabla suena tal cual se escribe. */
static const uint8_t BAT[][2] = { { 65, 36 }, { 72, 38 }, { 79, 42 }, { 81, 49 }, { 83, 46 }, { 77, 51 }, { 76, 48 }, { 74, 47 },
    { 67, 43 }, { 69, 41 }, { 62, 44 }, { 71, 37 }, { 64, 35 }, { 84, 57 }, { 78, 53 } };
int pt_bat_sonido(int escrita) { for (unsigned i = 0; i < sizeof BAT / sizeof BAT[0]; i++) if (BAT[i][0] == escrita) return BAT[i][1]; return escrita; }
int pt_bat_escrita(int sonido) { for (unsigned i = 0; i < sizeof BAT / sizeof BAT[0]; i++) if (BAT[i][1] == sonido) return BAT[i][0]; return sonido; }
const char *pt_instrumento(int programa)
{
    for (unsigned i = 0; i < sizeof INSTR / sizeof INSTR[0]; i++) if (INSTR[i].p == programa) return INSTR[i].n;
    static const char *const FAM[16] = { "Piano", "Percusi\303\263n afinada", "\303\223rgano", "Guitarra", "Bajo", "Cuerda", "Conjunto", "Metal",
        "Leng\303\274eta", "Viento madera", "Sintetizador", "Sintetizador", "Efectos", "\303\211tnico", "Percusi\303\263n", "Efectos" };
    return programa >= 0 && programa < 128 ? FAM[programa / 8] : "Instrumento";
}
int pt_programa_clave(int p)
{
    if (p == 128) return PT_PERC;
    if (p >= 24 && p <= 31) return PT_SOL8;                              /* guitarras: suenan una octava abajo de lo escrito */
    if ((p >= 32 && p <= 39) || p == 42 || p == 43 || p == 57 || p == 58 || p == 70) return PT_FA;
    if (p == 41) return PT_DO3;
    return PT_SOL;
}
static void penta_por_defecto(struct pt_penta *p, int programa)
{
    for (unsigned k = 0; k < sizeof *p; k++) ((uint8_t *)p)[k] = 0;
    p->programa = (uint8_t)(programa == 128 ? 0 : programa & 127); p->perc = programa == 128;
    p->clave = (uint8_t)pt_programa_clave(programa);
    p->volumen = 100; p->pan = 64;
    if (p->clave == PT_SOL8) p->transp = -12;
    if (programa == 71) p->transp = -2;                                  /* clarinete en si bemol */
    if (programa == 56) p->transp = -2;                                  /* trompeta en si bemol */
    if (programa == 66) p->transp = -14;                                 /* saxo tenor */
    if (programa == 65) p->transp = -9;                                  /* saxo alto en mi bemol */
    if (programa == 43 || programa == 33 || programa == 32) p->transp = -12;   /* contrabajo y bajos: una octava abajo */
    cpy(p->nombre, pt_instrumento(programa), sizeof p->nombre);
}

/* ------------------------------------------------------------------------------------------------ figuras de una duracion */
struct trozo { uint8_t fig, puntos, tres; uint16_t dur; };
/* parte una duracion que empieza en el tick 'ini' del compas en figuras escribibles, alineadas: cada trozo empieza en un multiplo
 * de su figura (asi los silencios quedan por partes, como se escriben). Las notas pueden llevar puntillo si el trozo acaba
 * alineado con la figura siguiente (una negra con puntillo en el primer tiempo, no negra ligada a corchea). */
static int trozos_x(uint32_t ini, uint32_t dur, struct trozo *o, int max, int nota)
{
    int n = 0;
    while (dur && n < max) {
        int ok = 0;
        for (int f = 0; f <= PT_FIG_SEMIFUSA && !ok; f++) {
            uint32_t b = (uint32_t)PT_REDONDA >> f;
            if (ini % b) continue;
            for (int p = nota ? 1 : 0; p >= 0 && !ok; p--) {
                uint32_t d = pt_dur(f, p, 0);
                if (d > dur) continue;
                if (p && (ini + d) % (b / 2)) continue;
                o[n].fig = (uint8_t)f; o[n].puntos = (uint8_t)p; o[n].tres = 0; o[n].dur = (uint16_t)d; n++; ini += d; dur -= d; ok = 1;
            }
        }
        for (int f = 0; f <= PT_FIG_SEMIFUSA && !ok; f++) {              /* tresillos */
            uint32_t d = pt_dur(f, 0, 1);
            if (d > dur || ini % d) continue;
            o[n].fig = (uint8_t)f; o[n].puntos = 0; o[n].tres = 1; o[n].dur = (uint16_t)d; n++; ini += d; dur -= d; ok = 1;
        }
        if (!ok) {                                                       /* lo que quede (no deberia): un trozo de lo que falte */
            uint32_t d = dur < 20 ? dur : 20;
            o[n].fig = PT_FIG_SEMIFUSA; o[n].puntos = 0; o[n].tres = 1; o[n].dur = (uint16_t)d; n++; ini += d; dur -= d;
        }
    }
    return n;
}
/* ------------------------------------------------------------------------------------------------ memoria de los compases */
static int reserva_f(struct pt_compas *c, int s, uint32_t n)
{
    if (n <= c->cap[s]) return 0;
    uint32_t nc = c->cap[s] ? c->cap[s] * 2u : 8u; while (nc < n) nc *= 2u;
    if (nc > 4096) return -1;
    struct pt_fig *f = (struct pt_fig *)kmalloc(nc * sizeof *f);
    if (!f) return -1;
    for (uint32_t i = 0; i < c->ne[s]; i++) f[i] = c->f[s][i];
    if (c->f[s]) kfree(c->f[s]);
    c->f[s] = f; c->cap[s] = (uint16_t)nc;
    return 0;
}
static void silencio_de(struct pt_fig *f, uint32_t dur)
{
    for (unsigned k = 0; k < sizeof *f; k++) ((uint8_t *)f)[k] = 0;
    f->dur = (uint16_t)dur;
}
static int llena_silencio(struct pt_compas *c, int s)                    /* el compas entero en silencio */
{
    if (reserva_f(c, s, 1)) return -1;
    silencio_de(&c->f[s][0], pt_compas_ticks(c)); c->f[s][0].compas_entero = 1; c->f[s][0].fig = PT_FIG_REDONDA;
    c->ne[s] = 1;
    return 0;
}
static int reserva_c(struct pt_part *P, uint32_t n)
{
    if (n > PT_MAXC) return -1;
    if (n <= P->capc) return 0;
    uint32_t nc = P->capc ? P->capc * 2u : 32u; while (nc < n) nc *= 2u;
    if (nc > PT_MAXC) nc = PT_MAXC;
    struct pt_compas *c = (struct pt_compas *)kmalloc(nc * sizeof *c);
    if (!c) return -1;
    for (uint32_t i = 0; i < P->nc; i++) c[i] = P->c[i];
    if (P->c) kfree(P->c);
    P->c = c; P->capc = nc;
    return 0;
}
static void compas_vacio(struct pt_compas *c, const struct pt_compas *como)
{
    for (unsigned k = 0; k < sizeof *c; k++) ((uint8_t *)c)[k] = 0;
    c->num = como ? como->num : 4; c->den = como ? como->den : 4; c->arm = como ? como->arm : 0; c->tempo = como ? como->tempo : 100;
}
static void libera_compas(struct pt_compas *c) { for (int s = 0; s < PT_MAXP; s++) { if (c->f[s]) kfree(c->f[s]); c->f[s] = 0; c->ne[s] = c->cap[s] = 0; } }
void pt_libera(struct pt_part *P)
{
    if (P->c) { for (uint32_t i = 0; i < P->nc; i++) libera_compas(&P->c[i]); kfree(P->c); }
    for (unsigned k = 0; k < sizeof *P; k++) ((uint8_t *)P)[k] = 0;
}
static int anade_compases(struct pt_part *P, uint32_t n)                /* al final, como el ultimo */
{
    if (reserva_c(P, P->nc + n)) return -1;
    for (uint32_t k = 0; k < n; k++) {
        struct pt_compas *c = &P->c[P->nc];
        compas_vacio(c, P->nc ? &P->c[P->nc - 1] : 0);
        for (int s = 0; s < P->np; s++) if (llena_silencio(c, s)) return -1;
        P->nc++;
    }
    return 0;
}
int pt_nueva(struct pt_part *P, const char *titulo, int np, const uint8_t *programas, int num, int den, int arm, int tempo, int compases)
{
    for (unsigned k = 0; k < sizeof *P; k++) ((uint8_t *)P)[k] = 0;
    if (np < 1 || np > PT_MAXP || num < 1 || num > 32 || (den != 1 && den != 2 && den != 4 && den != 8 && den != 16 && den != 32)) return -1;
    if (arm < -7 || arm > 7 || tempo < 20 || tempo > 400 || compases < 1 || compases > PT_MAXC) return -1;
    cpy(P->titulo, titulo ? titulo : "", sizeof P->titulo);
    P->np = (uint8_t)np;
    for (int s = 0; s < np; s++) penta_por_defecto(&P->p[s], programas ? programas[s] : 0);
    struct pt_compas m; compas_vacio(&m, 0); m.num = (uint8_t)num; m.den = (uint8_t)den; m.arm = (int8_t)arm; m.tempo = (uint16_t)tempo; m.marca = 7;
    if (reserva_c(P, 1)) return -1;
    P->c[0] = m; for (int s = 0; s < np; s++) if (llena_silencio(&P->c[0], s)) return -1;
    P->nc = 1;
    if (compases > 1 && anade_compases(P, (uint32_t)compases - 1)) { pt_libera(P); return -1; }
    P->c[0].marca = 7;
    for (uint32_t i = 1; i < P->nc; i++) P->c[i].marca = 0;
    P->ver++;
    return 0;
}
int pt_copia(struct pt_part *d, const struct pt_part *s)
{
    *d = *s; d->c = 0; d->nc = d->capc = 0;
    if (reserva_c(d, s->nc ? s->nc : 1)) return -1;
    for (uint32_t i = 0; i < s->nc; i++) {
        d->c[i] = s->c[i];
        for (int k = 0; k < PT_MAXP; k++) { d->c[i].f[k] = 0; d->c[i].cap[k] = 0; d->c[i].ne[k] = 0; }
        d->nc = i + 1;
        for (int k = 0; k < s->np; k++) {
            if (reserva_f(&d->c[i], k, s->c[i].ne[k] ? s->c[i].ne[k] : 1)) { pt_libera(d); return -1; }
            for (uint32_t j = 0; j < s->c[i].ne[k]; j++) d->c[i].f[k][j] = s->c[i].f[k][j];
            d->c[i].ne[k] = s->c[i].ne[k];
        }
    }
    return 0;
}
int pt_extrae(struct pt_part *d, const struct pt_part *s, int st)
{
    if (st < 0 || st >= s->np) return -1;
    if (pt_copia(d, s)) return -1;
    for (uint32_t i = 0; i < d->nc; i++) {
        struct pt_compas *c = &d->c[i];
        struct pt_fig *keep = c->f[st]; uint16_t ne = c->ne[st], cap = c->cap[st];
        for (int k = 0; k < PT_MAXP; k++) if (k != st && c->f[k]) { kfree(c->f[k]); c->f[k] = 0; c->ne[k] = c->cap[k] = 0; }
        c->f[st] = 0; c->ne[st] = c->cap[st] = 0;
        c->f[0] = keep; c->ne[0] = ne; c->cap[0] = cap;
    }
    d->p[0] = s->p[st]; d->np = 1;
    char t[64]; cpy(t, s->titulo, sizeof t);
    uint32_t n = sl(t); const char *sep = " \342\200\224 ";
    for (uint32_t k = 0; sep[k] && n + 1 < sizeof t; k++) t[n++] = sep[k];
    t[n] = 0;
    for (uint32_t k = 0; s->p[st].nombre[k] && n + 1 < sizeof t; k++) t[n++] = s->p[st].nombre[k];
    t[n] = 0;
    cpy(d->titulo, t, sizeof d->titulo);
    d->ver++;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ escribir */
uint32_t pt_inicio(const struct pt_part *P, int m, int s, int i)
{
    uint32_t t = 0;
    for (int k = 0; k < i && k < P->c[m].ne[s]; k++) t += P->c[m].f[s][k].dur;
    return t;
}
int pt_busca(const struct pt_part *P, int m, int s, uint32_t t)
{
    if (m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np) return -1;
    uint32_t a = 0;
    for (int k = 0; k < P->c[m].ne[s]; k++) { uint32_t b = a + P->c[m].f[s][k].dur; if (t >= a && t < b) return k; a = b; }
    return -1;
}
/* un compas con todo silencios se queda en un silencio de compas entero */
static void normaliza(struct pt_compas *c, int s)
{
    int solo = 1;
    for (int k = 0; k < c->ne[s]; k++) if (c->f[s][k].nn || c->f[s][k].din || c->f[s][k].letra[0] || c->f[s][k].cifra[0]) solo = 0;
    if (solo && (c->ne[s] != 1 || !c->f[s][0].compas_entero)) llena_silencio(c, s);
    else if (!solo) for (int k = 0; k < c->ne[s]; k++) if (c->f[s][k].compas_entero) c->f[s][k].compas_entero = 0;
}
/* rehace el compas: [0, t) lo de antes (recortado), [t, t+d) la figura nueva (o sus trozos ligados), [t+d, L) lo de antes o
 * silencios donde quedaba un trozo */
static void trocea(struct pt_fig *out, int *m, int max, const struct pt_fig *e, uint32_t ini, uint32_t d, int es_nueva, int liga_fin)
{
    struct trozo tr[16]; int nt;
    if (es_nueva && pt_dur(e->fig, e->puntos, e->tres) == d) { tr[0].fig = e->fig; tr[0].puntos = e->puntos; tr[0].tres = e->tres; tr[0].dur = (uint16_t)d; nt = 1; }
    else nt = trozos_x(ini, d, tr, 16, e->nn != 0);
    for (int q = 0; q < nt && *m < max; q++) {
        struct pt_fig x = *e; x.dur = tr[q].dur; x.fig = tr[q].fig; x.puntos = tr[q].puntos; x.tres = tr[q].tres; x.compas_entero = 0;
        for (int j = 0; j < x.nn; j++) x.n[j].liga = (uint8_t)((q + 1 < nt) ? 1 : (es_nueva ? (liga_fin ? 1 : e->n[j].liga) : 0));
        if (q) { x.din = 0; x.art = 0; x.letra[0] = 0; x.cifra[0] = 0; }
        out[(*m)++] = x;
    }
}
static int pon_en_compas(struct pt_compas *c, int s, uint32_t t, uint32_t d, const struct pt_fig *f, int liga_fin)
{
    uint32_t L = pt_compas_ticks(c);
    if (t + d > L) return -1;
    if (c->ne[s] == 1 && c->f[s][0].compas_entero) { struct pt_fig r; silencio_de(&r, L); c->f[s][0] = r; }
    int max = c->ne[s] + 48;
    struct pt_fig *out = (struct pt_fig *)kmalloc((uint32_t)max * sizeof *out);
    if (!out) return -1;
    int m = 0; uint32_t a = 0;
    for (int k = 0; k < c->ne[s]; k++) {                                 /* lo de antes de t */
        const struct pt_fig *e = &c->f[s][k]; uint32_t b = a + e->dur;
        if (b <= t) { if (m < max) out[m++] = *e; }
        else if (a < t) {
            if (e->nn) trocea(out, &m, max, e, a, t - a, 0, 0);
            else { struct pt_fig r; silencio_de(&r, t - a); trocea(out, &m, max, &r, a, t - a, 0, 0); }
        }
        a = b;
    }
    trocea(out, &m, max, f, t, d, 1, liga_fin);                          /* lo nuevo */
    a = 0;
    for (int k = 0; k < c->ne[s]; k++) {                                 /* lo de despues de t + d */
        const struct pt_fig *e = &c->f[s][k]; uint32_t b = a + e->dur;
        if (a >= t + d) { if (m < max) out[m++] = *e; }
        else if (b > t + d) { struct pt_fig r; silencio_de(&r, b - (t + d)); trocea(out, &m, max, &r, t + d, b - (t + d), 0, 0); }
        a = b;
    }
    uint32_t tot = 0; for (int k = 0; k < m; k++) tot += out[k].dur;
    int r = -1;
    if (tot == L && m < max && !reserva_f(c, s, (uint32_t)m)) {
        for (int k = 0; k < m; k++) c->f[s][k] = out[k];
        c->ne[s] = (uint16_t)m;
        normaliza(c, s);
        r = 0;
    }
    kfree(out);
    return r;
}
int pt_pon(struct pt_part *P, int m, int s, uint32_t t, const struct pt_fig *f, int *m_fin, uint32_t *t_fin)
{
    if (!P || m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np || !f || !f->dur || f->nn > PT_MAXN) return -1;
    uint32_t d = f->dur; int primero = 1;
    while (d) {
        if ((uint32_t)m >= P->nc && anade_compases(P, 1)) return -1;
        uint32_t L = pt_compas_ticks(&P->c[m]);
        if (t >= L) { m++; t = 0; continue; }
        uint32_t d1 = d < L - t ? d : L - t;
        if (d1 < d && f->tres) return -1;                                /* un tresillo no se parte entre compases */
        struct pt_fig h = *f; h.dur = (uint16_t)d1; h.compas_entero = 0;
        if (!primero) { h.din = 0; h.art = 0; h.letra[0] = 0; h.cifra[0] = 0; }
        if (pon_en_compas(&P->c[m], s, t, d1, &h, d1 < d && h.nn)) return -1;
        d -= d1; t += d1; primero = 0;
        if (d) { m++; t = 0; }
    }
    if (t >= pt_compas_ticks(&P->c[m])) { m++; t = 0; if ((uint32_t)m >= P->nc && anade_compases(P, 1)) return -1; }
    if (m_fin) *m_fin = m;
    if (t_fin) *t_fin = t;
    P->ver++;
    return 0;
}
int pt_silencio(struct pt_part *P, int m, int s, int i)
{
    if (m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np || i < 0 || i >= P->c[m].ne[s]) return -1;
    struct pt_fig *f = &P->c[m].f[s][i];
    f->nn = 0; f->din = 0; f->art = 0;
    normaliza(&P->c[m], s);
    P->ver++;
    return 0;
}
static void ordena_acorde(struct pt_fig *f)
{
    for (int a = 1; a < f->nn; a++) for (int b = a; b > 0 && pt_midi(&f->n[b]) < pt_midi(&f->n[b - 1]); b--) { struct pt_nota x = f->n[b]; f->n[b] = f->n[b - 1]; f->n[b - 1] = x; }
}
int pt_acorde_anade(struct pt_part *P, int m, int s, int i, struct pt_nota n)
{
    if (m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np || i < 0 || i >= P->c[m].ne[s]) return -1;
    struct pt_fig *f = &P->c[m].f[s][i];
    for (int k = 0; k < f->nn; k++) if (pt_midi(&f->n[k]) == pt_midi(&n)) return 0;
    if (f->nn >= PT_MAXN) return -1;
    if (f->compas_entero) return -1;
    n.liga = 0; f->n[f->nn++] = n; ordena_acorde(f);
    P->ver++;
    return 0;
}
static int alt_armadura(int arm, int paso)                               /* la alteracion que pone la armadura a esa nota */
{
    static const uint8_t SOST[7] = { 3, 0, 4, 1, 5, 2, 6 };               /* fa do sol re la mi si */
    static const uint8_t BEM[7] = { 6, 2, 5, 1, 4, 0, 3 };                /* si mi la re sol do fa */
    for (int k = 0; k < arm && k < 7; k++) if (SOST[k] == paso) return 1;
    for (int k = 0; k < -arm && k < 7; k++) if (BEM[k] == paso) return -1;
    return 0;
}
int pt_respell(struct pt_nota *n, int midi, int arm)
{
    if (midi < 0 || midi > 127) return -1;
    int pc = midi % 12, best = -1, bp = 0, ba = 0;
    for (int p = 0; p < 7; p++) for (int a = -1; a <= 1; a++) {
        if (((BASE[p] + a) % 12 + 12) % 12 != pc) continue;
        int sc = 0;
        if (a == alt_armadura(arm, p)) sc += 10;                         /* la de la tonalidad */
        if (a == 0) sc += 4;
        if (a == 1 && arm >= 0) sc += 2;
        if (a == -1 && arm < 0) sc += 2;
        if (sc > best) { best = sc; bp = p; ba = a; }
    }
    n->paso = (uint8_t)bp; n->alt = (int8_t)ba;
    n->oct = (int8_t)((midi - BASE[bp] - ba) / 12 - 1);
    return 0;
}
int pt_altura(struct pt_part *P, int m, int s, int i, int semi)
{
    if (m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np || i < 0 || i >= P->c[m].ne[s]) return -1;
    struct pt_fig *f = &P->c[m].f[s][i];
    for (int k = 0; k < f->nn; k++) {
        int v = pt_midi(&f->n[k]) + semi; if (v < 0 || v > 127) return -1;
    }
    for (int k = 0; k < f->nn; k++) { uint8_t lg = f->n[k].liga; pt_respell(&f->n[k], pt_midi(&f->n[k]) + semi, P->c[m].arm); f->n[k].liga = lg; }
    ordena_acorde(f);
    P->ver++;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ compases */
int pt_inserta_compases(struct pt_part *P, int m, int n)
{
    if (m < 0 || (uint32_t)m > P->nc || n < 1 || P->nc + (uint32_t)n > PT_MAXC || reserva_c(P, P->nc + (uint32_t)n)) return -1;
    for (int k = (int)P->nc - 1; k >= m; k--) P->c[k + n] = P->c[k];
    for (int k = 0; k < n; k++) {
        struct pt_compas *c = &P->c[m + k]; const struct pt_compas *como = (uint32_t)(m + n) < P->nc + (uint32_t)n && m + n < (int)P->nc + n ? &P->c[m + n] : (m ? &P->c[m - 1] : 0);
        struct pt_compas modelo = como ? *como : P->c[0];
        compas_vacio(c, &modelo);
        for (int s = 0; s < P->np; s++) { c->f[s] = 0; c->cap[s] = 0; c->ne[s] = 0; }
    }
    P->nc += (uint32_t)n;
    for (int k = 0; k < n; k++) for (int s = 0; s < P->np; s++) if (llena_silencio(&P->c[m + k], s)) return -1;
    if (m == 0) { P->c[0].marca = 7; if (P->nc > (uint32_t)n) P->c[n].marca = 0; }
    P->ver++;
    return 0;
}
int pt_borra_compases(struct pt_part *P, int m, int n)
{
    if (m < 0 || n < 1 || (uint32_t)(m + n) > P->nc || P->nc - (uint32_t)n < 1) return -1;
    uint8_t marca0 = P->c[m].marca; struct pt_compas primero = P->c[m];
    for (int k = m; k < m + n; k++) libera_compas(&P->c[k]);
    for (uint32_t k = (uint32_t)(m + n); k < P->nc; k++) P->c[k - (uint32_t)n] = P->c[k];
    P->nc -= (uint32_t)n;
    if ((uint32_t)m < P->nc && marca0) {                                 /* lo que cambiaba en el primer compas borrado pasa al siguiente */
        struct pt_compas *c = &P->c[m];
        if (!(c->marca & 1) && (c->num != primero.num || c->den != primero.den)) c->marca |= 1;
        c->marca |= (uint8_t)(marca0 & 6);
    }
    P->c[0].marca = 7;
    P->ver++;
    return 0;
}
/* todo lo que hay desde el compas m, en el pentagrama s, como una tira (para volver a repartirlo en compases) */
struct tira { struct pt_fig *f; int n, cap; };
static int tira_saca(struct pt_part *P, int m, int s, struct tira *T)
{
    T->n = 0; T->cap = 0; T->f = 0;
    int total = 0; for (uint32_t i = (uint32_t)m; i < P->nc; i++) total += P->c[i].ne[s];
    T->cap = total ? total : 1;
    T->f = (struct pt_fig *)kmalloc((uint32_t)T->cap * sizeof *T->f); if (!T->f) return -1;
    for (uint32_t i = (uint32_t)m; i < P->nc; i++) for (int k = 0; k < P->c[i].ne[s]; k++) T->f[T->n++] = P->c[i].f[s][k];
    while (T->n && !T->f[T->n - 1].nn && !T->f[T->n - 1].din) T->n--;   /* los silencios del final no hacen falta */
    return 0;
}
static uint32_t tira_ticks(const struct tira *T) { uint32_t t = 0; for (int k = 0; k < T->n; k++) t += T->f[k].dur; return t; }
static int tira_pon(struct pt_part *P, int m, int s, const struct tira *T)
{
    int mm = m; uint32_t t = 0;
    for (int k = 0; k < T->n; k++) {
        const struct pt_fig *f = &T->f[k];
        if (f->nn || f->din || f->letra[0] || f->cifra[0]) {
            struct pt_fig g = *f; g.compas_entero = 0;
            if (g.tres) {                                                /* un tresillo que cruza la barra: sin tresillo */
                uint32_t L = pt_compas_ticks(&P->c[mm]);
                if (t + g.dur > L) g.tres = 0;
            }
            if (pt_pon(P, mm, s, t, &g, &mm, &t)) return -1;
        } else {
            uint32_t d = f->dur;                                         /* silencio: avanzar */
            while (d) { if ((uint32_t)mm >= P->nc && anade_compases(P, 1)) return -1; uint32_t L = pt_compas_ticks(&P->c[mm]); uint32_t q = L - t < d ? L - t : d; t += q; d -= q; if (t >= L) { mm++; t = 0; } }
        }
    }
    return 0;
}
int pt_pon_compas(struct pt_part *P, int m, int num, int den)
{
    if (m < 0 || (uint32_t)m >= P->nc || num < 1 || num > 32 || (den != 1 && den != 2 && den != 4 && den != 8 && den != 16 && den != 32)) return -1;
    struct tira T[PT_MAXP]; uint32_t total = 0;
    for (int s = 0; s < P->np; s++) { if (tira_saca(P, m, s, &T[s])) { for (int q = 0; q < s; q++) kfree(T[q].f); return -1; } uint32_t tt = tira_ticks(&T[s]); if (tt > total) total = tt; }
    uint32_t hasta = P->nc;                                              /* se rehacen los compases desde m hasta el siguiente cambio de compas */
    for (uint32_t i = (uint32_t)m + 1; i < P->nc; i++) if (P->c[i].marca & 1) { hasta = i; break; }
    (void)hasta;
    uint32_t viejos = P->nc - (uint32_t)m;
    struct pt_compas modelo = P->c[m];
    for (uint32_t i = (uint32_t)m; i < P->nc; i++) libera_compas(&P->c[i]);
    P->nc = (uint32_t)m;
    modelo.num = (uint8_t)num; modelo.den = (uint8_t)den;
    uint32_t L = (uint32_t)num * (PT_REDONDA / (uint32_t)den), nuevos = (total + L - 1) / L;
    if (nuevos < viejos) nuevos = viejos;                                /* no se pierden compases vacios del final */
    if (reserva_c(P, (uint32_t)m + nuevos)) return -1;
    for (uint32_t k = 0; k < nuevos; k++) {
        struct pt_compas *c = &P->c[m + (int)k]; compas_vacio(c, &modelo);
        c->arm = modelo.arm; c->tempo = modelo.tempo; c->marca = k ? 0 : (uint8_t)(modelo.marca | 1);
        for (int s = 0; s < P->np; s++) { c->f[s] = 0; c->cap[s] = 0; c->ne[s] = 0; llena_silencio(c, s); }
        P->nc++;
    }
    int r = 0;
    for (int s = 0; s < P->np; s++) { if (!r && tira_pon(P, m, s, &T[s])) r = -1; kfree(T[s].f); }
    P->ver++;
    return r;
}
int pt_pon_armadura(struct pt_part *P, int m, int arm)
{
    if (m < 0 || (uint32_t)m >= P->nc || arm < -7 || arm > 7) return -1;
    int viejo = P->c[m].arm;
    for (uint32_t i = (uint32_t)m; i < P->nc; i++) { if (i > (uint32_t)m && (P->c[i].marca & 2) && P->c[i].arm != viejo) break; P->c[i].arm = (int8_t)arm; }
    P->c[m].marca |= 2;
    P->ver++;
    return 0;
}
int pt_pon_tempo(struct pt_part *P, int m, int tempo)
{
    if (m < 0 || (uint32_t)m >= P->nc || tempo < 20 || tempo > 400) return -1;
    int viejo = P->c[m].tempo;
    for (uint32_t i = (uint32_t)m; i < P->nc; i++) { if (i > (uint32_t)m && (P->c[i].marca & 4) && P->c[i].tempo != viejo) break; P->c[i].tempo = (uint16_t)tempo; }
    P->c[m].marca |= 4;
    P->ver++;
    return 0;
}
static int arm_transportada(int arm, int semi)                          /* la armadura de la tonalidad subida semi semitonos */
{
    int tonica = ((arm * 7) % 12 + 12) % 12;                             /* do mayor = 0; cada sostenido, una quinta */
    int nueva = ((tonica + semi) % 12 + 12) % 12, best = 0, bd = 99;
    for (int a = -7; a <= 7; a++) if (((a * 7) % 12 + 12) % 12 == nueva) { int d = a < 0 ? -a : a; if (d < bd || (d == bd && (semi < 0 ? a < 0 : a > 0))) { bd = d; best = a; } }
    return best;
}
static void cifra_transporta(char *c, int semi, int arm, uint32_t cap)   /* el cifrado tambien: C7/E +2 = D7/F# */
{
    static const int8_t BASE[7] = { 9, 11, 0, 2, 4, 5, 7 };
    static const char *const SOS[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, *const BEM[12] = { "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B" };
    char o[32]; uint32_t n = 0;
    for (uint32_t i = 0; c[i] && n + 3 < sizeof o;) {
        if ((i == 0 || c[i - 1] == '/') && c[i] >= 'A' && c[i] <= 'G') {
            int v = BASE[c[i] - 'A']; i++;
            if (c[i] == '#') { v++; i++; } else if (c[i] == 'b') { v--; i++; }
            v = ((v + semi) % 12 + 12) % 12;
            for (const char *r = (arm < 0 ? BEM : SOS)[v]; *r; r++) o[n++] = *r;
        } else o[n++] = c[i++];
    }
    o[n] = 0; cpy(c, o, cap);
}
int pt_transporta(struct pt_part *P, int semi)
{
    if (semi < -24 || semi > 24) return -1;
    for (uint32_t i = 0; i < P->nc; i++) for (int s = 0; s < P->np; s++) for (int k = 0; k < P->c[i].ne[s]; k++) {
        struct pt_fig *f = &P->c[i].f[s][k];
        if (P->p[s].perc) continue;
        for (int j = 0; j < f->nn; j++) { int v = pt_midi(&f->n[j]) + semi; if (v < 0 || v > 127) return -1; }
    }
    for (uint32_t i = 0; i < P->nc; i++) P->c[i].arm = (int8_t)arm_transportada(P->c[i].arm, semi);
    for (uint32_t i = 0; i < P->nc; i++) for (int s = 0; s < P->np; s++) if (!P->p[s].perc) for (int k = 0; k < P->c[i].ne[s]; k++) {
        struct pt_fig *f = &P->c[i].f[s][k];
        for (int j = 0; j < f->nn; j++) { uint8_t lg = f->n[j].liga; pt_respell(&f->n[j], pt_midi(&f->n[j]) + semi, P->c[i].arm); f->n[j].liga = lg; }
    }
    for (uint32_t i = 0; i < P->nc; i++) for (int s = 0; s < P->np; s++) for (int k = 0; k < P->c[i].ne[s]; k++) if (P->c[i].f[s][k].cifra[0]) cifra_transporta(P->c[i].f[s][k].cifra, semi, P->c[i].arm, sizeof P->c[i].f[s][k].cifra);
    P->ver++;
    return 0;
}
int pt_anade_penta(struct pt_part *P, int programa)
{
    if (P->np >= PT_MAXP) return -1;
    int s = P->np;
    penta_por_defecto(&P->p[s], programa);
    for (uint32_t i = 0; i < P->nc; i++) if (llena_silencio(&P->c[i], s)) return -1;
    P->np++;
    P->ver++;
    return s;
}
int pt_quita_penta(struct pt_part *P, int s)
{
    if (s < 0 || s >= P->np || P->np < 2) return -1;
    for (uint32_t i = 0; i < P->nc; i++) {
        struct pt_compas *c = &P->c[i];
        if (c->f[s]) kfree(c->f[s]);
        for (int k = s; k + 1 < P->np; k++) { c->f[k] = c->f[k + 1]; c->ne[k] = c->ne[k + 1]; c->cap[k] = c->cap[k + 1]; }
        c->f[P->np - 1] = 0; c->ne[P->np - 1] = c->cap[P->np - 1] = 0;
    }
    for (int k = s; k + 1 < P->np; k++) P->p[k] = P->p[k + 1];
    P->np--;
    P->ver++;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ dibujar */
int pt_pos(int clave, const struct pt_nota *n)
{
    int dn = n->oct * 7 + n->paso;
    switch (clave) {
    case PT_FA:  return dn - (2 * 7 + 4);                                /* sol2 en la linea de abajo */
    case PT_DO3: return dn - (3 * 7 + 3);                                /* fa3 */
    default:     return dn - (4 * 7 + 2);                                /* mi4 (sol, sol octava baja, percusion) */
    }
}
int pt_alt_visible(const struct pt_part *P, int m, int s, int i, int k)
{
    if (m < 0 || (uint32_t)m >= P->nc || s < 0 || s >= P->np || i < 0 || i >= P->c[m].ne[s]) return 99;
    const struct pt_compas *c = &P->c[m]; const struct pt_fig *f = &c->f[s][i];
    if (k < 0 || k >= f->nn || P->p[s].perc) return 99;
    const struct pt_nota *n = &f->n[k];
    if (i == 0 && m > 0) {                                               /* viene ligada del compas anterior: no se repite */
        const struct pt_compas *a = &P->c[m - 1];
        if (a->ne[s]) { const struct pt_fig *u = &a->f[s][a->ne[s] - 1]; for (int j = 0; j < u->nn; j++) if (u->n[j].liga && pt_midi(&u->n[j]) == pt_midi(n) && u->n[j].paso == n->paso) return 99; }
    }
    int estado = alt_armadura(c->arm, n->paso);
    for (int q = 0; q < i; q++) {
        const struct pt_fig *g = &c->f[s][q];
        for (int j = 0; j < g->nn; j++) if (g->n[j].paso == n->paso && g->n[j].oct == n->oct) estado = g->n[j].alt;
    }
    for (int j = 0; j < k; j++) if (f->n[j].paso == n->paso && f->n[j].oct == n->oct) estado = f->n[j].alt;
    if (i > 0) {                                                         /* ligada desde la figura anterior del compas: tampoco */
        const struct pt_fig *u = &c->f[s][i - 1];
        for (int j = 0; j < u->nn; j++) if (u->n[j].liga && pt_midi(&u->n[j]) == pt_midi(n) && u->n[j].paso == n->paso) return 99;
    }
    return n->alt == estado ? 99 : n->alt;
}
int pt_tab(const struct pt_nota *n, int *cuerda, int *traste)
{
    static const uint8_t AL[6] = { 64, 59, 55, 50, 45, 40 };             /* mi4 si3 sol3 re3 la2 mi2 (lo que suena) */
    int v = pt_midi(n) - 12, mejor = -1, bt = 99;                        /* la guitarra suena una octava abajo de lo escrito */
    for (int c = 0; c < 6; c++) { int t = v - AL[c]; if (t >= 0 && t <= 19 && t < bt) { bt = t; mejor = c; } }
    if (mejor < 0) return -1;
    *cuerda = mejor + 1; *traste = bt;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ sonar */
/* el orden en que se tocan los compases, con las repeticiones (|: :|, hasta 9 veces) */
static int recorrido(const struct pt_part *P, int m0, uint16_t *o, int cap)
{
    int n = 0, ini = m0, vueltas[PT_MAXC / 8 + 1];
    for (unsigned k = 0; k < sizeof vueltas / sizeof vueltas[0]; k++) vueltas[k] = 0;
    for (int m = m0; m < (int)P->nc && n < cap; m++) {
        if (P->c[m].rep_ini) ini = m;
        o[n++] = (uint16_t)m;
        int veces = P->c[m].rep_fin; if (veces > 9) veces = 9;
        if (veces >= 2) {
            int *v = &vueltas[(m / 8) % (int)(sizeof vueltas / sizeof vueltas[0])];
            if (*v + 1 < veces) { (*v)++; m = ini - 1; continue; }
            *v = 0; ini = m + 1;
        }
    }
    return n;
}
int pt_recorrido(const struct pt_part *P, int m0, uint16_t *orden, int cap) { return m0 < 0 || (uint32_t)m0 >= P->nc ? 0 : recorrido(P, m0, orden, cap); }
uint32_t pt_ms_compas(const struct pt_part *P, int m)
{
    uint64_t us = 0;
    for (int i = 0; i < m && (uint32_t)i < P->nc; i++) us += (uint64_t)pt_compas_ticks(&P->c[i]) * 60000000u / ((uint64_t)(P->c[i].tempo ? P->c[i].tempo : 100) * PT_TPQ);
    return (uint32_t)(us / 1000u);
}
static void ordena_ev(struct pt_evento *e, uint16_t *cm, int n, struct pt_evento *tmp, uint16_t *tcm)
{
    for (int w = 1; w < n; w *= 2)                                       /* mezcla por pasadas (estable: el orden de llegada se respeta) */
        for (int i = 0; i < n; i += 2 * w) {
            int a = i, am = i + w < n ? i + w : n, b = am, bm = i + 2 * w < n ? i + 2 * w : n, k = i;
            while (a < am || b < bm) {
                static const uint8_t ORD[3] = { 1, 2, 0 };                     /* a la vez: el programa, lo que acaba, lo que empieza */
                int cogea = b >= bm || (a < am && (e[a].t_ms < e[b].t_ms || (e[a].t_ms == e[b].t_ms && ORD[e[a].tipo % 3] <= ORD[e[b].tipo % 3])));
                if (cogea) { tmp[k] = e[a]; if (cm) tcm[k] = cm[a]; a++; } else { tmp[k] = e[b]; if (cm) tcm[k] = cm[b]; b++; }
                k++;
            }
            for (int q = i; q < bm; q++) { e[q] = tmp[q]; if (cm) cm[q] = tcm[q]; }
        }
}
int pt_eventos(const struct pt_part *P, int m0, struct pt_evento *ev, int cap, uint16_t *comp)
{
    if (m0 < 0 || (uint32_t)m0 >= P->nc) return 0;
    uint16_t *orden = (uint16_t *)kmalloc(4096 * sizeof(uint16_t)); if (!orden) return -1;
    int no = recorrido(P, m0, orden, 4096), n = 0;
    static const uint8_t VEL[PT_DIN_N] = { 80, 24, 36, 50, 64, 80, 96, 112, 124 };
    for (int s = 0; s < P->np && n < cap; s++) {
        int canal = P->p[s].perc ? 9 : (s >= 9 ? s + 1 : s), vel = 80;
        ev[n].t_ms = 0; ev[n].tipo = 2; ev[n].canal = (uint8_t)canal; ev[n].nota = P->p[s].programa; ev[n].vel = P->p[s].volumen; if (comp) comp[n] = (uint16_t)m0; n++;
        uint8_t sonando[128]; for (int k = 0; k < 128; k++) sonando[k] = 0;     /* 1 = sigue por una ligadura */
        uint64_t us = 0;
        for (int q = 0; q < no && n < cap; q++) {
            const struct pt_compas *c = &P->c[orden[q]];
            uint64_t div = (uint64_t)(c->tempo ? c->tempo : 100) * PT_TPQ;   /* us = ticks * 60000000 / (tempo * 480), sin redondear por el camino */
            uint32_t t = 0;
            for (int k = 0; k < c->ne[s] && n + 2 * PT_MAXN + 2 < cap; k++) {
                const struct pt_fig *f = &c->f[s][k];
                uint64_t ini = us + (uint64_t)t * 60000000u / div;
                uint64_t fin = us + (uint64_t)(t + f->dur) * 60000000u / div;
                if (f->art & PT_ART_STACCATO) fin = ini + (fin - ini) / 2;
                if (f->din) vel = VEL[f->din < PT_DIN_N ? f->din : 0];
                uint8_t aqui[128]; for (int j = 0; j < 128; j++) aqui[j] = 0;
                for (int j = 0; j < f->nn; j++) {
                    int v = P->p[s].perc ? pt_bat_sonido(pt_midi(&f->n[j])) : pt_midi(&f->n[j]) + P->p[s].transp; if (v < 0 || v > 127) continue;
                    aqui[v] = 1;
                    if (!sonando[v]) { ev[n].t_ms = (uint32_t)(ini / 1000u); ev[n].tipo = 1; ev[n].canal = (uint8_t)canal; ev[n].nota = (uint8_t)v; ev[n].vel = (uint8_t)(vel + ((f->art & PT_ART_ACENTO) ? 20 : 0) > 127 ? 127 : vel + ((f->art & PT_ART_ACENTO) ? 20 : 0)); if (comp) comp[n] = orden[q]; n++; }
                    if (f->n[j].liga && !(f->art & PT_ART_STACCATO)) sonando[v] = 1;
                    else { sonando[v] = 0; ev[n].t_ms = (uint32_t)(fin / 1000u); ev[n].tipo = 0; ev[n].canal = (uint8_t)canal; ev[n].nota = (uint8_t)v; ev[n].vel = 0; if (comp) comp[n] = orden[q]; n++; }
                }
                for (int v = 0; v < 128 && n < cap; v++) if (sonando[v] && !aqui[v]) {   /* la ligadura no siguio: se acaba */
                    sonando[v] = 0; ev[n].t_ms = (uint32_t)(ini / 1000u); ev[n].tipo = 0; ev[n].canal = (uint8_t)canal; ev[n].nota = (uint8_t)v; ev[n].vel = 0; if (comp) comp[n] = orden[q]; n++;
                }
                t += f->dur;
            }
            us += (uint64_t)pt_compas_ticks(c) * 60000000u / div;
        }
        for (int v = 0; v < 128 && n < cap; v++) if (sonando[v]) { ev[n].t_ms = (uint32_t)(us / 1000u); ev[n].tipo = 0; ev[n].canal = (uint8_t)canal; ev[n].nota = (uint8_t)v; ev[n].vel = 0; if (comp) comp[n] = orden[no ? no - 1 : 0]; n++; }
    }
    kfree(orden);
    if (n >= cap) return -1;
    struct pt_evento *tmp = (struct pt_evento *)kmalloc((uint32_t)(n ? n : 1) * sizeof *tmp);
    uint16_t *tcm = comp ? (uint16_t *)kmalloc((uint32_t)(n ? n : 1) * sizeof(uint16_t)) : 0;
    if (!tmp || (comp && !tcm)) { if (tmp) kfree(tmp); if (tcm) kfree(tcm); return -1; }
    ordena_ev(ev, comp, n, tmp, tcm);
    kfree(tmp); if (tcm) kfree(tcm);
    return n;
}

/* ------------------------------------------------------------------------------------------------ texto "SOMA-PARTITURA 1" */
struct sal { char *b; uint32_t cap, n; int mal; };
static void sp(struct sal *o, const char *s) { while (*s) { if (o->n + 1 >= o->cap) { o->mal = 1; return; } o->b[o->n++] = *s++; } o->b[o->n] = 0; }
static void sd(struct sal *o, int64_t v) { char t[24]; int k = 0; if (v < 0) { sp(o, "-"); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 23); char r[24]; int j = 0; while (k) r[j++] = t[--k]; r[j] = 0; sp(o, r); }
static void st(struct sal *o, const char *s) { char t[2] = { 0, 0 }; for (; s && *s; s++) { t[0] = (*s == '\n' || *s == '\r' || *s == '|') ? ' ' : *s; sp(o, t); } }
int pt_guarda(const struct pt_part *P, char *b, uint32_t cap)
{
    struct sal o = { b, cap, 0, 0 }; if (cap) b[0] = 0;
    sp(&o, "SOMA-PARTITURA 1\ntitulo "); st(&o, P->titulo); sp(&o, "\nautor "); st(&o, P->autor); sp(&o, "\ncps "); sd(&o, P->cps); sp(&o, "\n");
    for (int s = 0; s < P->np; s++) {
        const struct pt_penta *p = &P->p[s];
        sp(&o, "penta "); sd(&o, p->programa); sp(&o, " "); sd(&o, p->clave); sp(&o, " "); sd(&o, p->volumen); sp(&o, " "); sd(&o, p->pan); sp(&o, " ");
        sd(&o, p->transp); sp(&o, " "); sd(&o, p->tab); sp(&o, " "); sd(&o, p->perc); sp(&o, " "); st(&o, p->nombre); sp(&o, "\n");
    }
    for (uint32_t i = 0; i < P->nc; i++) {
        const struct pt_compas *c = &P->c[i];
        sp(&o, "compas "); sd(&o, c->num); sp(&o, " "); sd(&o, c->den); sp(&o, " "); sd(&o, c->arm); sp(&o, " "); sd(&o, c->tempo); sp(&o, " ");
        sd(&o, c->marca); sp(&o, " "); sd(&o, c->rep_ini); sp(&o, " "); sd(&o, c->rep_fin); sp(&o, " "); sd(&o, c->doble); sp(&o, "\n");
        for (int s = 0; s < P->np; s++) for (int k = 0; k < c->ne[s]; k++) {
            const struct pt_fig *f = &c->f[s][k];
            sp(&o, "f "); sd(&o, s); sp(&o, " "); sd(&o, f->dur); sp(&o, " "); sd(&o, f->fig); sp(&o, " "); sd(&o, f->puntos); sp(&o, " "); sd(&o, f->tres); sp(&o, " ");
            sd(&o, f->din); sp(&o, " "); sd(&o, f->art); sp(&o, " "); sd(&o, f->compas_entero); sp(&o, " "); sd(&o, f->nn);
            for (int j = 0; j < f->nn; j++) { sp(&o, " "); sd(&o, f->n[j].paso); sp(&o, " "); sd(&o, f->n[j].alt); sp(&o, " "); sd(&o, f->n[j].oct); sp(&o, " "); sd(&o, f->n[j].liga); }
            sp(&o, " |"); st(&o, f->letra); sp(&o, "|"); st(&o, f->cifra); sp(&o, "\n");
        }
    }
    return o.mal ? -1 : (int)o.n;
}
struct ent { const char *p, *e; };
static int lee_int(struct ent *x, int *v)
{
    while (x->p < x->e && *x->p == ' ') x->p++;
    int neg = 0, k = 0; long r = 0;
    if (x->p < x->e && *x->p == '-') { neg = 1; x->p++; }
    while (x->p < x->e && *x->p >= '0' && *x->p <= '9' && k < 9) { r = r * 10 + (*x->p - '0'); x->p++; k++; }
    if (!k) return -1;
    *v = (int)(neg ? -r : r);
    return 0;
}
static void lee_txt(struct ent *x, char *o, uint32_t cap, char hasta)
{
    uint32_t k = 0;
    while (x->p < x->e && *x->p != '\n' && *x->p != hasta) { if (k + 1 < cap) o[k++] = *x->p; x->p++; }
    if (cap) o[k] = 0;
}
int pt_carga(struct pt_part *P, const char *b, uint32_t n)
{
    struct pt_part Q; for (unsigned k = 0; k < sizeof Q; k++) ((uint8_t *)&Q)[k] = 0;
    const char *e = b + n, *l = b;
    if (n < 16 || b[0] != 'S' || b[1] != 'O' || b[2] != 'M' || b[3] != 'A' || b[4] != '-' || b[5] != 'P') return -1;
    int mal = 0;
    while (l < e && !mal) {
        const char *fin = l; while (fin < e && *fin != '\n') fin++;
        struct ent x = { l, fin };
        int len = (int)(fin - l);
        if (len > 7 && l[0] == 't' && l[1] == 'i' && l[2] == 't') { x.p = l + 7; lee_txt(&x, Q.titulo, sizeof Q.titulo, 0); }
        else if (len > 6 && l[0] == 'a' && l[1] == 'u' && l[2] == 't') { x.p = l + 6; lee_txt(&x, Q.autor, sizeof Q.autor, 0); }
        else if (len > 4 && l[0] == 'c' && l[1] == 'p' && l[2] == 's') { int v; x.p = l + 3; if (!lee_int(&x, &v) && v >= 0 && v <= 16) Q.cps = (uint8_t)v; }
        else if (len > 6 && l[0] == 'p' && l[1] == 'e' && l[2] == 'n') {
            int v[7]; x.p = l + 5;
            for (int k = 0; k < 7; k++) if (lee_int(&x, &v[k])) mal = 1;
            if (mal || Q.np >= PT_MAXP || v[0] < 0 || v[0] > 127 || v[1] < 0 || v[1] > PT_SOL8 || v[4] < -36 || v[4] > 36) { mal = 1; break; }
            struct pt_penta *p = &Q.p[Q.np++];
            p->programa = (uint8_t)v[0]; p->clave = (uint8_t)v[1]; p->volumen = (uint8_t)(v[2] & 127); p->pan = (uint8_t)(v[3] & 127);
            p->transp = (int8_t)v[4]; p->tab = (uint8_t)(v[5] != 0); p->perc = (uint8_t)(v[6] != 0);
            if (x.p < x.e && *x.p == ' ') x.p++;
            lee_txt(&x, p->nombre, sizeof p->nombre, 0);
        } else if (len > 7 && l[0] == 'c' && l[1] == 'o' && l[2] == 'm') {
            int v[8]; x.p = l + 6;
            for (int k = 0; k < 8; k++) if (lee_int(&x, &v[k])) mal = 1;
            if (mal || !Q.np || v[0] < 1 || v[0] > 32 || (v[1] != 1 && v[1] != 2 && v[1] != 4 && v[1] != 8 && v[1] != 16 && v[1] != 32) || v[2] < -7 || v[2] > 7 || v[3] < 20 || v[3] > 400) { mal = 1; break; }
            if (reserva_c(&Q, Q.nc + 1)) { mal = 1; break; }
            struct pt_compas *c = &Q.c[Q.nc++]; compas_vacio(c, 0);
            c->num = (uint8_t)v[0]; c->den = (uint8_t)v[1]; c->arm = (int8_t)v[2]; c->tempo = (uint16_t)v[3]; c->marca = (uint8_t)(v[4] & 7);
            c->rep_ini = (uint8_t)(v[5] != 0); c->rep_fin = (uint8_t)(v[6] < 0 ? 0 : v[6] > 9 ? 9 : v[6]); c->doble = (uint8_t)(v[7] != 0);
        } else if (len > 2 && l[0] == 'f' && l[1] == ' ') {
            int v[9]; x.p = l + 2;
            for (int k = 0; k < 9; k++) if (lee_int(&x, &v[k])) mal = 1;
            if (mal || !Q.nc || v[0] < 0 || v[0] >= Q.np || v[1] < 1 || v[1] > 8 * PT_REDONDA || v[2] < 0 || v[2] > PT_FIG_SEMIFUSA || v[3] < 0 || v[3] > 2 || v[8] < 0 || v[8] > PT_MAXN || v[5] < 0 || v[5] >= PT_DIN_N) { mal = 1; break; }
            struct pt_compas *c = &Q.c[Q.nc - 1]; int s = v[0];
            if (reserva_f(c, s, (uint32_t)c->ne[s] + 1u)) { mal = 1; break; }
            struct pt_fig *f = &c->f[s][c->ne[s]]; silencio_de(f, (uint32_t)v[1]);
            f->fig = (uint8_t)v[2]; f->puntos = (uint8_t)v[3]; f->tres = (uint8_t)(v[4] != 0); f->din = (uint8_t)v[5]; f->art = (uint8_t)(v[6] & 15); f->compas_entero = (uint8_t)(v[7] != 0); f->nn = (uint8_t)v[8];
            for (int j = 0; j < f->nn; j++) {
                int q[4]; for (int k = 0; k < 4; k++) if (lee_int(&x, &q[k])) mal = 1;
                if (mal || q[0] < 0 || q[0] > 6 || q[1] < -2 || q[1] > 2 || q[2] < -1 || q[2] > 9) { mal = 1; break; }
                f->n[j].paso = (uint8_t)q[0]; f->n[j].alt = (int8_t)q[1]; f->n[j].oct = (int8_t)q[2]; f->n[j].liga = (uint8_t)(q[3] != 0);
            }
            if (mal) break;
            while (x.p < x.e && *x.p == ' ') x.p++;
            if (x.p < x.e && *x.p == '|') { x.p++; lee_txt(&x, f->letra, sizeof f->letra, '|'); if (x.p < x.e && *x.p == '|') { x.p++; lee_txt(&x, f->cifra, sizeof f->cifra, '|'); } }
            c->ne[s]++;
        }
        l = fin + 1;
    }
    if (!mal && (!Q.np || !Q.nc)) mal = 1;
    for (uint32_t i = 0; i < Q.nc && !mal; i++) for (int s = 0; s < Q.np; s++) {   /* cada compas, lleno y exacto */
        uint32_t t = 0; for (int k = 0; k < Q.c[i].ne[s]; k++) t += Q.c[i].f[s][k].dur;
        if (!Q.c[i].ne[s]) { if (llena_silencio(&Q.c[i], s)) mal = 1; }
        else if (t != pt_compas_ticks(&Q.c[i])) mal = 1;
    }
    if (mal) { pt_libera(&Q); return -1; }
    Q.c[0].marca = 7;
    pt_libera(P); *P = Q; P->ver++;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ MIDI */
struct mb { uint8_t *b; uint32_t cap, n; int mal; };
static void mb1(struct mb *o, uint32_t v) { if (o->n >= o->cap) { o->mal = 1; return; } o->b[o->n++] = (uint8_t)v; }
static void mb4(struct mb *o, uint32_t v) { mb1(o, v >> 24); mb1(o, v >> 16); mb1(o, v >> 8); mb1(o, v); }
static void mbv(struct mb *o, uint32_t v) { uint8_t t[5]; int k = 0; t[k++] = v & 0x7F; while ((v >>= 7) && k < 5) t[k++] = (uint8_t)((v & 0x7F) | 0x80); while (k) mb1(o, t[--k]); }
int pt_a_midi(const struct pt_part *P, uint8_t *b, uint32_t cap)
{
    struct mb o = { b, cap, 0, 0 };
    mb4(&o, 0x4D546864); mb4(&o, 6); mb1(&o, 0); mb1(&o, 1); mb1(&o, 0); mb1(&o, (uint32_t)P->np + 1); mb1(&o, PT_TPQ >> 8); mb1(&o, PT_TPQ & 0xFF);
    uint16_t *orden = (uint16_t *)kmalloc(4096 * sizeof(uint16_t)); if (!orden) return -1;
    int no = recorrido(P, 0, orden, 4096);
    /* pista 0: tempo, compas y armadura */
    { mb4(&o, 0x4D54726B); uint32_t lp = o.n; mb4(&o, 0);
      uint32_t t = 0, ult = 0; int tempo = -1, num = -1, den = -1, arm = 99;
      mbv(&o, 0); mb1(&o, 0xFF); mb1(&o, 0x03); mbv(&o, sl(P->titulo)); for (uint32_t k = 0; P->titulo[k]; k++) mb1(&o, (uint8_t)P->titulo[k]);
      for (int q = 0; q < no; q++) {
          const struct pt_compas *c = &P->c[orden[q]];
          if (c->tempo != tempo) { tempo = c->tempo; uint32_t us = 60000000u / (uint32_t)tempo; mbv(&o, t - ult); ult = t; mb1(&o, 0xFF); mb1(&o, 0x51); mb1(&o, 3); mb1(&o, us >> 16); mb1(&o, us >> 8); mb1(&o, us); }
          if (c->num != num || c->den != den) { num = c->num; den = c->den; int dl = 0; while ((1 << dl) < den) dl++; mbv(&o, t - ult); ult = t; mb1(&o, 0xFF); mb1(&o, 0x58); mb1(&o, 4); mb1(&o, (uint32_t)num); mb1(&o, (uint32_t)dl); mb1(&o, 24); mb1(&o, 8); }
          if (c->arm != arm) { arm = c->arm; mbv(&o, t - ult); ult = t; mb1(&o, 0xFF); mb1(&o, 0x59); mb1(&o, 2); mb1(&o, (uint8_t)(int8_t)arm); mb1(&o, 0); }
          t += pt_compas_ticks(c);
      }
      mbv(&o, t - ult); mb1(&o, 0xFF); mb1(&o, 0x2F); mb1(&o, 0);
      uint32_t len = o.n - lp - 4; if (!o.mal) { b[lp] = (uint8_t)(len >> 24); b[lp + 1] = (uint8_t)(len >> 16); b[lp + 2] = (uint8_t)(len >> 8); b[lp + 3] = (uint8_t)len; } }
    for (int s = 0; s < P->np; s++) {
        mb4(&o, 0x4D54726B); uint32_t lp = o.n; mb4(&o, 0);
        int canal = P->p[s].perc ? 9 : (s >= 9 ? s + 1 : s);
        mbv(&o, 0); mb1(&o, 0xFF); mb1(&o, 0x03); mbv(&o, sl(P->p[s].nombre)); for (uint32_t k = 0; P->p[s].nombre[k]; k++) mb1(&o, (uint8_t)P->p[s].nombre[k]);
        mbv(&o, 0); mb1(&o, 0xC0u | (uint32_t)canal); mb1(&o, P->p[s].programa);
        mbv(&o, 0); mb1(&o, 0xB0u | (uint32_t)canal); mb1(&o, 7); mb1(&o, P->p[s].volumen);
        mbv(&o, 0); mb1(&o, 0xB0u | (uint32_t)canal); mb1(&o, 10); mb1(&o, P->p[s].pan);
        uint32_t t = 0, ult = 0; uint8_t sonando[128]; for (int k = 0; k < 128; k++) sonando[k] = 0; int vel = 80;
        static const uint8_t VEL[PT_DIN_N] = { 80, 24, 36, 50, 64, 80, 96, 112, 124 };
        for (int q = 0; q < no && !o.mal; q++) {
            const struct pt_compas *c = &P->c[orden[q]];
            for (int k = 0; k < c->ne[s]; k++) {
                const struct pt_fig *f = &c->f[s][k];
                if (f->din) vel = VEL[f->din];
                uint8_t aqui[128]; for (int j = 0; j < 128; j++) aqui[j] = 0;
                for (int v = 0; v < 128; v++) if (sonando[v]) { int sigue = 0; for (int j = 0; j < f->nn; j++) if ((P->p[s].perc ? pt_bat_sonido(pt_midi(&f->n[j])) : pt_midi(&f->n[j]) + P->p[s].transp) == v) sigue = 1; if (!sigue) { mbv(&o, t - ult); ult = t; mb1(&o, 0x80u | (uint32_t)canal); mb1(&o, (uint32_t)v); mb1(&o, 0); sonando[v] = 0; } }
                for (int j = 0; j < f->nn; j++) {
                    int v = P->p[s].perc ? pt_bat_sonido(pt_midi(&f->n[j])) : pt_midi(&f->n[j]) + P->p[s].transp; if (v < 0 || v > 127) continue;
                    aqui[v] = 1;
                    if (!sonando[v]) { mbv(&o, t - ult); ult = t; mb1(&o, 0x90u | (uint32_t)canal); mb1(&o, (uint32_t)v); mb1(&o, (uint32_t)vel); }
                    sonando[v] = 2;
                }
                uint32_t fin = t + f->dur;
                for (int j = 0; j < f->nn; j++) {
                    int v = P->p[s].perc ? pt_bat_sonido(pt_midi(&f->n[j])) : pt_midi(&f->n[j]) + P->p[s].transp; if (v < 0 || v > 127 || !aqui[v]) continue;
                    if (f->n[j].liga) sonando[v] = 1;
                    else { uint32_t ft = (f->art & PT_ART_STACCATO) ? t + f->dur / 2 : fin; mbv(&o, ft - ult); ult = ft; mb1(&o, 0x80u | (uint32_t)canal); mb1(&o, (uint32_t)v); mb1(&o, 0); sonando[v] = 0; aqui[v] = 0; }
                }
                t = fin;
            }
        }
        for (int v = 0; v < 128; v++) if (sonando[v]) { mbv(&o, t - ult); ult = t; mb1(&o, 0x80u | (uint32_t)canal); mb1(&o, (uint32_t)v); mb1(&o, 0); }
        mbv(&o, 0); mb1(&o, 0xFF); mb1(&o, 0x2F); mb1(&o, 0);
        uint32_t len = o.n - lp - 4; if (!o.mal) { b[lp] = (uint8_t)(len >> 24); b[lp + 1] = (uint8_t)(len >> 16); b[lp + 2] = (uint8_t)(len >> 8); b[lp + 3] = (uint8_t)len; }
    }
    kfree(orden);
    return o.mal ? -1 : (int)o.n;
}

/* ------------------------------------------------------------------------------------------------ de notas tocadas a figuras */
struct nt { uint32_t on, off; uint8_t nota; };
/* coloca las notas (en ticks desde el principio del compas m) en el pentagrama s */
static int coloca(struct pt_part *P, int s, int m, struct nt *v, int n, int q)
{
    uint32_t g = (uint32_t)PT_REDONDA >> (q < PT_FIG_NEGRA ? PT_FIG_NEGRA : q > PT_FIG_SEMIFUSA ? PT_FIG_SEMIFUSA : q);
    for (int i = 0; i < n; i++) {                                        /* a la rejilla */
        v[i].on = (v[i].on + g / 2) / g * g; v[i].off = (v[i].off + g / 2) / g * g;
        if (v[i].off <= v[i].on) v[i].off = v[i].on + g;
    }
    for (int a = 1; a < n; a++) for (int b = a; b > 0 && (v[b].on < v[b - 1].on || (v[b].on == v[b - 1].on && v[b].nota < v[b - 1].nota)); b--) { struct nt x = v[b]; v[b] = v[b - 1]; v[b - 1] = x; }
    int i = 0;
    while (i < n) {
        int j = i; uint32_t fin = v[i].off;
        while (j + 1 < n && v[j + 1].on == v[i].on) { j++; if (v[j].off > fin) fin = v[j].off; }
        if (j + 1 < n && v[j + 1].on < fin) fin = v[j + 1].on;          /* una sola voz: hasta la siguiente */
        struct pt_fig f; silencio_de(&f, fin - v[i].on);
        f.fig = PT_FIG_NEGRA; struct trozo tr[2]; if (trozos_x(0, f.dur, tr, 1, 1) == 1 && tr[0].dur == f.dur) { f.fig = tr[0].fig; f.puntos = tr[0].puntos; f.tres = tr[0].tres; } else { f.fig = 0; f.puntos = 0; }
        for (int k = i; k <= j && f.nn < PT_MAXN; k++) { int dup = 0; for (int z = 0; z < f.nn; z++) if (pt_midi(&f.n[z]) == v[k].nota) dup = 1; if (!dup) { pt_respell(&f.n[f.nn], v[k].nota, P->c[m].arm); f.nn++; } }
        ordena_acorde(&f);
        /* del tick absoluto al compas */
        int mm = m; uint32_t t = v[i].on;
        while (1) { if ((uint32_t)mm >= P->nc && anade_compases(P, 1)) return -1; uint32_t L = pt_compas_ticks(&P->c[mm]); if (t < L) break; t -= L; mm++; }
        if (pt_pon(P, mm, s, t, &f, 0, 0)) return -1;
        i = j + 1;
    }
    P->ver++;
    return 0;
}
int pt_graba(struct pt_part *P, int s, int m, const struct pt_toque *t, int n, int q)
{
    if (s < 0 || s >= P->np || m < 0 || (uint32_t)m >= P->nc || n < 0) return -1;
    if (!n) return 0;
    struct nt *v = (struct nt *)kmalloc((uint32_t)n * sizeof *v); if (!v) return -1;
    for (int i = 0; i < n; i++) {                                        /* de ms a ticks con el tempo de cada compas */
        uint32_t x[2] = { t[i].on_ms, t[i].off_ms }, r[2];
        for (int k = 0; k < 2; k++) {
            uint32_t ms = x[k], tk = 0; int mm = m;
            while ((uint32_t)mm < P->nc) {
                uint32_t L = pt_compas_ticks(&P->c[mm]); uint32_t tempo = P->c[mm].tempo ? P->c[mm].tempo : 100;
                uint32_t dms = (uint32_t)((uint64_t)L * 60000u / (tempo * PT_TPQ));
                if (ms < dms) { tk += (uint32_t)((uint64_t)ms * tempo * PT_TPQ / 60000u); ms = 0; break; }
                ms -= dms; tk += L; mm++;
            }
            if (ms) tk += (uint32_t)((uint64_t)ms * (P->c[P->nc - 1].tempo ? P->c[P->nc - 1].tempo : 100) * PT_TPQ / 60000u);
            r[k] = tk;
        }
        v[i].on = r[0]; v[i].off = r[1]; v[i].nota = t[i].nota;
    }
    int ok = coloca(P, s, m, v, n, q);
    kfree(v);
    return ok;
}
static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int rdv(const uint8_t *b, uint32_t e, uint32_t *i, uint32_t *v) { uint32_t r = 0; for (int k = 0; k < 4; k++) { if (*i >= e) return -1; uint8_t c = b[(*i)++]; r = (r << 7) | (c & 0x7F); if (!(c & 0x80)) { *v = r; return 0; } } return -1; }
int pt_de_midi(struct pt_part *P, const uint8_t *b, uint32_t n, int q)
{
    if (n < 14 || rd32(b) != 0x4D546864 || rd32(b + 4) < 6) return -1;
    uint32_t ntr = (uint32_t)(b[10] << 8 | b[11]), div = (uint32_t)(b[12] << 8 | b[13]);
    if (!ntr || ntr > 64 || !div || (div & 0x8000)) return -1;
    struct nt *notas = (struct nt *)kmalloc(20000 * sizeof *notas); uint8_t *canal = (uint8_t *)kmalloc(20000); if (!notas || !canal) { if (notas) kfree(notas); if (canal) kfree(canal); return -1; }
    int nn = 0, tempo = 0, num = 4, den = 4, arm = 0, prog[16]; for (int k = 0; k < 16; k++) prog[k] = -1;
    uint32_t tt_tick[64]; uint16_t tt_bpm[64]; int ntt = 0;                 /* los cambios de tempo */
    uint32_t (*abiertas)[128] = (uint32_t (*)[128])kmalloc(16 * 128 * sizeof(uint32_t)); uint8_t (*ab)[128] = (uint8_t (*)[128])kmalloc(16 * 128);
    if (!abiertas || !ab) { if (abiertas) kfree(abiertas); if (ab) kfree(ab); kfree(notas); kfree(canal); return -1; }
    for (int c = 0; c < 16; c++) for (int k = 0; k < 128; k++) ab[c][k] = 0;
    uint32_t i = 8 + rd32(b + 4);
    for (uint32_t tr = 0; tr < ntr && i + 8 <= n; tr++) {
        if (rd32(b + i) != 0x4D54726B) break;
        uint32_t len = rd32(b + i + 4), p = i + 8, e = p + len; if (e > n) e = n;
        uint32_t t = 0; uint8_t st = 0;
        while (p < e) {
            uint32_t d; if (rdv(b, e, &p, &d)) break; t += d;
            if (p >= e) break;
            uint8_t c = b[p];
            if (c == 0xFF) {
                if (p + 2 > e) break;
                uint8_t ty = b[p + 1]; p += 2; uint32_t l;
                if (rdv(b, e, &p, &l) || p + l > e) break;
                if (ty == 0x51 && l == 3) {
                    uint32_t us = (uint32_t)b[p] << 16 | (uint32_t)b[p + 1] << 8 | b[p + 2];
                    int bpm = us ? (int)((60000000u + us / 2) / us) : 120;
                    if (!tempo && t == 0) tempo = bpm;
                    else if (ntt < 64) { tt_tick[ntt] = t * PT_TPQ / div; tt_bpm[ntt] = (uint16_t)bpm; ntt++; }
                }
                if (ty == 0x58 && l >= 2 && t == 0) { num = b[p]; den = 1 << (b[p + 1] > 5 ? 5 : b[p + 1]); }
                if (ty == 0x59 && l >= 1 && t == 0) arm = (int8_t)b[p];
                p += l; continue;
            }
            if (c == 0xF0 || c == 0xF7) { p++; uint32_t l; if (rdv(b, e, &p, &l) || p + l > e) break; p += l; continue; }
            if (c & 0x80) { st = c; p++; }
            if (!st) break;
            uint8_t ty = st & 0xF0, ch = st & 0x0F; uint8_t d1 = p < e ? b[p] : 0, d2 = p + 1 < e ? b[p + 1] : 0;
            int nd = (ty == 0xC0 || ty == 0xD0) ? 1 : 2; p += (uint32_t)nd;
            if (ty == 0xC0 && prog[ch] < 0) prog[ch] = d1;
            if ((ty == 0x90 && d2) && d1 < 128) { if (!ab[ch][d1]) { ab[ch][d1] = 1; abiertas[ch][d1] = t; } }
            else if ((ty == 0x80 || (ty == 0x90 && !d2)) && d1 < 128 && ab[ch][d1]) {
                ab[ch][d1] = 0;
                if (nn < 20000) { notas[nn].on = abiertas[ch][d1] * PT_TPQ / div; notas[nn].off = t * PT_TPQ / div; notas[nn].nota = ch == 9 ? (uint8_t)pt_bat_escrita(d1) : d1; canal[nn] = ch; nn++; }
            }
        }
        i = e;
    }
    kfree(abiertas); kfree(ab);
    int canales[PT_MAXP], nc = 0;                                        /* cada canal con notas, un pentagrama */
    for (int ch = 0; ch < 16 && nc < PT_MAXP; ch++) { int hay = 0; for (int k = 0; k < nn && !hay; k++) if (canal[k] == ch) hay = 1; if (hay) canales[nc++] = ch; }
    if (!nc) { kfree(notas); kfree(canal); return -1; }
    uint32_t fin = 0; for (int k = 0; k < nn; k++) if (notas[k].off > fin) fin = notas[k].off;
    uint8_t progs[PT_MAXP]; for (int k = 0; k < nc; k++) progs[k] = canales[k] == 9 ? 128 : (uint8_t)(prog[canales[k]] < 0 ? 0 : prog[canales[k]]);
    if (den != 1 && den != 2 && den != 4 && den != 8 && den != 16 && den != 32) den = 4;
    if (num < 1 || num > 32) num = 4;
    if (arm < -7 || arm > 7) arm = 0;
    uint32_t L = (uint32_t)num * (PT_REDONDA / (uint32_t)den), compases = fin / L + 1; if (compases > PT_MAXC) compases = PT_MAXC;
    struct pt_part Q;
    if (pt_nueva(&Q, "MIDI", nc, progs, num, den, arm, tempo >= 20 && tempo <= 400 ? tempo : 120, (int)compases)) { kfree(notas); kfree(canal); return -1; }
    for (int k = 0; k < ntt; k++) {                                      /* el tempo de cada compas */
        uint32_t mm = tt_tick[k] / L; if (mm < Q.nc && tt_bpm[k] >= 20 && tt_bpm[k] <= 400) pt_pon_tempo(&Q, (int)mm, tt_bpm[k]);
    }
    for (int k = 0; k < nc; k++) {
        struct nt *v = (struct nt *)kmalloc((uint32_t)(nn ? nn : 1) * sizeof *v); int m = 0;
        if (!v) { pt_libera(&Q); kfree(notas); kfree(canal); return -1; }
        for (int z = 0; z < nn; z++) if (canal[z] == canales[k]) v[m++] = notas[z];
        if (Q.p[k].transp) for (int z = 0; z < m; z++) { int w = v[z].nota - Q.p[k].transp; v[z].nota = (uint8_t)(w < 0 ? 0 : w > 127 ? 127 : w); }
        int r = coloca(&Q, k, 0, v, m, q);
        kfree(v);
        if (r) { pt_libera(&Q); kfree(notas); kfree(canal); return -1; }
    }
    kfree(notas); kfree(canal);
    pt_libera(P); *P = Q;
    return 0;
}

/* ------------------------------------------------------------------------------------------------ MusicXML */
static const char *const TIPO[7] = { "whole", "half", "quarter", "eighth", "16th", "32nd", "64th" };
static void xe(struct sal *o, const char *s)                            /* texto con & < > escapados */
{
    for (; s && *s; s++) { if (*s == '&') sp(o, "&amp;"); else if (*s == '<') sp(o, "&lt;"); else if (*s == '>') sp(o, "&gt;"); else { char t[2] = { *s, 0 }; sp(o, t); } }
}
int pt_a_musicxml(const struct pt_part *P, char *b, uint32_t cap)
{
    struct sal o = { b, cap, 0, 0 }; if (cap) b[0] = 0;
    static const char *const CL[5][2] = { { "G", "2" }, { "F", "4" }, { "C", "3" }, { "percussion", "2" }, { "G", "2" } };
    static const char *const DIN[PT_DIN_N] = { "", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" };
    sp(&o, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE score-partwise PUBLIC \"-//Recordare//DTD MusicXML 3.1 Partwise//EN\" \"http://www.musicxml.org/dtds/partwise.dtd\">\n");
    sp(&o, "<score-partwise version=\"3.1\">\n  <work><work-title>"); xe(&o, P->titulo); sp(&o, "</work-title></work>\n");
    sp(&o, "  <identification><creator type=\"composer\">"); xe(&o, P->autor); sp(&o, "</creator><encoding><software>SOMA Partituras</software></encoding></identification>\n  <part-list>\n");
    for (int s = 0; s < P->np; s++) {
        sp(&o, "    <score-part id=\"P"); sd(&o, s + 1); sp(&o, "\"><part-name>"); xe(&o, P->p[s].nombre); sp(&o, "</part-name><midi-instrument id=\"P"); sd(&o, s + 1);
        sp(&o, "-I1\"><midi-channel>"); sd(&o, P->p[s].perc ? 10 : s + 1 + (s >= 9)); sp(&o, "</midi-channel><midi-program>"); sd(&o, P->p[s].programa + 1); sp(&o, "</midi-program></midi-instrument></score-part>\n");
    }
    sp(&o, "  </part-list>\n");
    for (int s = 0; s < P->np; s++) {
        sp(&o, "  <part id=\"P"); sd(&o, s + 1); sp(&o, "\">\n");
        for (uint32_t i = 0; i < P->nc; i++) {
            const struct pt_compas *c = &P->c[i];
            sp(&o, "    <measure number=\""); sd(&o, i + 1); sp(&o, "\">\n");
            if (c->rep_ini) sp(&o, "      <barline location=\"left\"><bar-style>heavy-light</bar-style><repeat direction=\"forward\"/></barline>\n");
            if (i == 0 || c->marca) {
                sp(&o, "      <attributes>");
                if (i == 0) sp(&o, "<divisions>480</divisions>");
                if (i == 0 || (c->marca & 2)) { sp(&o, "<key><fifths>"); sd(&o, c->arm); sp(&o, "</fifths></key>"); }
                if (i == 0 || (c->marca & 1)) { sp(&o, "<time><beats>"); sd(&o, c->num); sp(&o, "</beats><beat-type>"); sd(&o, c->den); sp(&o, "</beat-type></time>"); }
                if (i == 0) {
                    int cl = P->p[s].clave > 4 ? 0 : P->p[s].clave;
                    if (P->p[s].transp && !P->p[s].perc) { int dt = P->p[s].transp % 12, oc = (P->p[s].transp - dt) / 12; sp(&o, "<transpose><diatonic>0</diatonic><chromatic>"); sd(&o, dt); sp(&o, "</chromatic><octave-change>"); sd(&o, oc); sp(&o, "</octave-change></transpose>"); }
                    sp(&o, "<clef><sign>"); sp(&o, CL[cl][0]); sp(&o, "</sign>"); if (cl != PT_PERC) { sp(&o, "<line>"); sp(&o, CL[cl][1]); sp(&o, "</line>"); }
                    if (P->p[s].clave == PT_SOL8) sp(&o, "<clef-octave-change>-1</clef-octave-change>");
                    sp(&o, "</clef>");
                }
                sp(&o, "</attributes>\n");
            }
            if ((i == 0 || (c->marca & 4)) && s == 0) { sp(&o, "      <direction placement=\"above\"><direction-type><metronome><beat-unit>quarter</beat-unit><per-minute>"); sd(&o, c->tempo); sp(&o, "</per-minute></metronome></direction-type><sound tempo=\""); sd(&o, c->tempo); sp(&o, "\"/></direction>\n"); }
            for (int k = 0; k < c->ne[s]; k++) {
                const struct pt_fig *f = &c->f[s][k];
                if (f->din) { sp(&o, "      <direction placement=\"below\"><direction-type><dynamics><"); sp(&o, DIN[f->din]); sp(&o, "/></dynamics></direction-type></direction>\n"); }
                if (f->cifra[0]) {
                    const char *q = f->cifra; char raiz = (*q >= 'A' && *q <= 'G') ? *q : 0; int alt = 0;
                    if (raiz) { q++; if (*q == '#') { alt = 1; q++; } else if (*q == 'b') { alt = -1; q++; } }
                    if (raiz) { sp(&o, "      <harmony><root><root-step>"); char t[2] = { raiz, 0 }; sp(&o, t); sp(&o, "</root-step>"); if (alt) { sp(&o, "<root-alter>"); sd(&o, alt); sp(&o, "</root-alter>"); } sp(&o, "</root><kind text=\""); xe(&o, q); sp(&o, (q[0] == 'm' && q[1] != 'a') ? "\">minor</kind></harmony>\n" : (q[0] == '7') ? "\">dominant</kind></harmony>\n" : "\">major</kind></harmony>\n"); }
                }
                int nn = f->nn ? f->nn : 1;
                for (int j = 0; j < nn; j++) {
                    sp(&o, "      <note>");
                    if (j) sp(&o, "<chord/>");
                    if (!f->nn) sp(&o, f->compas_entero ? "<rest measure=\"yes\"/>" : "<rest/>");
                    else { static const char STEP[7] = { 'C', 'D', 'E', 'F', 'G', 'A', 'B' }; char t[2] = { STEP[f->n[j].paso % 7], 0 }; sp(&o, "<pitch><step>"); sp(&o, t); sp(&o, "</step>"); if (f->n[j].alt) { sp(&o, "<alter>"); sd(&o, f->n[j].alt); sp(&o, "</alter>"); } sp(&o, "<octave>"); sd(&o, f->n[j].oct); sp(&o, "</octave></pitch>"); }
                    sp(&o, "<duration>"); sd(&o, f->dur); sp(&o, "</duration>");
                    int prev_liga = 0;
                    if (f->nn) {
                        if (k > 0) { const struct pt_fig *u = &c->f[s][k - 1]; for (int z = 0; z < u->nn; z++) if (u->n[z].liga && pt_midi(&u->n[z]) == pt_midi(&f->n[j])) prev_liga = 1; }
                        else if (i > 0 && P->c[i - 1].ne[s]) { const struct pt_fig *u = &P->c[i - 1].f[s][P->c[i - 1].ne[s] - 1]; for (int z = 0; z < u->nn; z++) if (u->n[z].liga && pt_midi(&u->n[z]) == pt_midi(&f->n[j])) prev_liga = 1; }
                        if (prev_liga) sp(&o, "<tie type=\"stop\"/>");
                        if (f->n[j].liga) sp(&o, "<tie type=\"start\"/>");
                    }
                    sp(&o, "<voice>1</voice>");
                    if (!f->compas_entero) { sp(&o, "<type>"); sp(&o, TIPO[f->fig % 7]); sp(&o, "</type>"); for (int z = 0; z < f->puntos; z++) sp(&o, "<dot/>"); }
                    if (f->tres) sp(&o, "<time-modification><actual-notes>3</actual-notes><normal-notes>2</normal-notes></time-modification>");
                    if (f->nn && (prev_liga || f->n[j].liga || (j == 0 && f->art))) {
                        sp(&o, "<notations>");
                        if (prev_liga) sp(&o, "<tied type=\"stop\"/>");
                        if (f->n[j].liga) sp(&o, "<tied type=\"start\"/>");
                        if (j == 0 && (f->art & (PT_ART_STACCATO | PT_ART_ACENTO | PT_ART_TENUTO))) { sp(&o, "<articulations>"); if (f->art & PT_ART_STACCATO) sp(&o, "<staccato/>"); if (f->art & PT_ART_ACENTO) sp(&o, "<accent/>"); if (f->art & PT_ART_TENUTO) sp(&o, "<tenuto/>"); sp(&o, "</articulations>"); }
                        if (j == 0 && (f->art & PT_ART_CALDERON)) sp(&o, "<fermata/>");
                        sp(&o, "</notations>");
                    }
                    if (j == 0 && f->letra[0]) { sp(&o, "<lyric number=\"1\"><syllabic>single</syllabic><text>"); xe(&o, f->letra); sp(&o, "</text></lyric>"); }
                    sp(&o, "</note>\n");
                }
            }
            if (c->rep_fin >= 2) { sp(&o, "      <barline location=\"right\"><bar-style>light-heavy</bar-style><repeat direction=\"backward\""); if (c->rep_fin > 2) { sp(&o, " times=\""); sd(&o, c->rep_fin); sp(&o, "\""); } sp(&o, "/></barline>\n"); }
            else if (c->doble || i + 1 == P->nc) sp(&o, i + 1 == P->nc ? "      <barline location=\"right\"><bar-style>light-heavy</bar-style></barline>\n" : "      <barline location=\"right\"><bar-style>light-light</bar-style></barline>\n");
            sp(&o, "    </measure>\n");
        }
        sp(&o, "  </part>\n");
    }
    sp(&o, "</score-partwise>\n");
    return o.mal ? -1 : (int)o.n;
}
/* lectura: un recorrido sencillo de etiquetas, lo justo para lo que escriben MuseScore, Finale, Sibelius y el propio SOMA */
struct xl { const char *p, *e; };
static int xtag(struct xl *x, char *nom, int cap, int *cierre, int *vacia, const char **attr, const char **attr_e)
{
    while (x->p < x->e && *x->p != '<') x->p++;
    if (x->p >= x->e) return 0;
    x->p++;
    if (x->p < x->e && (*x->p == '?' || *x->p == '!')) {                 /* declaraciones y comentarios */
        if (x->p + 2 < x->e && x->p[0] == '!' && x->p[1] == '-' && x->p[2] == '-') { while (x->p + 2 < x->e && !(x->p[0] == '-' && x->p[1] == '-' && x->p[2] == '>')) x->p++; }
        while (x->p < x->e && *x->p != '>') x->p++;
        if (x->p < x->e) x->p++;
        nom[0] = 0; *cierre = 0; *vacia = 1; return 1;
    }
    *cierre = 0; if (x->p < x->e && *x->p == '/') { *cierre = 1; x->p++; }
    int k = 0; while (x->p < x->e && *x->p != '>' && *x->p != ' ' && *x->p != '/' && *x->p != '\n' && *x->p != '\t' && *x->p != '\r') { if (k + 1 < cap) nom[k++] = *x->p; x->p++; }
    nom[k] = 0;
    *attr = x->p;
    while (x->p < x->e && *x->p != '>') x->p++;
    *attr_e = x->p;
    *vacia = x->p > *attr && x->p[-1] == '/';
    if (x->p < x->e) x->p++;
    return 1;
}
static int xtexto_int(struct xl *x, int *v) { struct ent e = { x->p, x->e }; while (e.p < e.e && (*e.p == ' ' || *e.p == '\n' || *e.p == '\t' || *e.p == '\r')) e.p++; return lee_int(&e, v); }
static void xtexto(struct xl *x, char *o, uint32_t cap) { uint32_t k = 0; const char *q = x->p; while (q < x->e && *q != '<') { if (k + 1 < cap) o[k++] = *q; q++; } if (cap) o[k] = 0; }
static int igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int attr_val(const char *a, const char *e, const char *nom, char *o, int cap)
{
    int ln = (int)sl(nom);
    for (const char *q = a; q + ln + 2 < e; q++) {
        int ok = 1; for (int k = 0; k < ln; k++) if (q[k] != nom[k]) ok = 0;
        if (!ok || q[ln] != '=' || (q[ln + 1] != '"' && q[ln + 1] != '\'')) continue;
        char qq = q[ln + 1]; const char *v = q + ln + 2; int k = 0;
        while (v < e && *v != qq) { if (k + 1 < cap) o[k++] = *v; v++; }
        o[k] = 0; return 1;
    }
    return 0;
}
int pt_de_musicxml(struct pt_part *P, const char *b, uint32_t n)
{
    struct xl x = { b, b + n };
    char nom[32], tmp[64]; int cierre, vacia; const char *a, *ae;
    char titulo[64]; titulo[0] = 0; char autor[48]; autor[0] = 0;
    int partes = 0; uint8_t progs[PT_MAXP]; char nombres[PT_MAXP][24];
    /* primera pasada: la lista de partes */
    while (xtag(&x, nom, sizeof nom, &cierre, &vacia, &a, &ae)) {
        if (cierre) continue;
        if (igual(nom, "work-title") || igual(nom, "movement-title")) { if (!titulo[0]) xtexto(&x, titulo, sizeof titulo); }
        else if (igual(nom, "creator")) xtexto(&x, autor, sizeof autor);
        else if (igual(nom, "score-part") && partes < PT_MAXP) { progs[partes] = 0; nombres[partes][0] = 0; partes++; }
        else if (igual(nom, "part-name") && partes) xtexto(&x, nombres[partes - 1], sizeof nombres[0]);
        else if (igual(nom, "midi-program") && partes) { int v; if (!xtexto_int(&x, &v) && v >= 1 && v <= 128 && progs[partes - 1] != 128) progs[partes - 1] = (uint8_t)(v - 1); }
        else if (igual(nom, "midi-channel") && partes) { int v; if (!xtexto_int(&x, &v) && v == 10) progs[partes - 1] = 128; }
        else if (igual(nom, "part")) break;
    }
    if (!partes) return -1;
    struct pt_part Q;
    if (pt_nueva(&Q, titulo[0] ? titulo : "MusicXML", partes, progs, 4, 4, 0, 100, 1)) return -1;
    cpy(Q.autor, autor, sizeof Q.autor);
    for (int s = 0; s < partes; s++) if (nombres[s][0]) cpy(Q.p[s].nombre, nombres[s], sizeof Q.p[s].nombre);
    /* segunda pasada: los compases de cada parte */
    x.p = b; int s = -1, mal = 0; int div = 1; int m = -1; uint32_t t = 0;
    struct pt_fig f; int en_nota = 0, es_acorde = 0, es_silencio = 0, dur = 0, voz = 1, tipo = -1, puntos = 0, tres = 0, alter = 0, oct = 4, paso = 0, liga_ini = 0, rep_ini = 0;
    uint32_t t_acorde = 0; int ultima_i = -1; char letra[16]; letra[0] = 0;
    int num = 4, den = 4, arm = 0, cambia = 0, tempo = 0, clave = -1, clef_oct = 0;
    char clef_sign[16]; clef_sign[0] = 0;
    int din_p = 0, en_din = 0, art = 0; char cifra_p[12]; cifra_p[0] = 0; char h_raiz = 0; int h_alt = 0; char h_tipo[12]; h_tipo[0] = 0;   /* dinamica, cifrado y articulaciones */
    while (!mal && xtag(&x, nom, sizeof nom, &cierre, &vacia, &a, &ae)) {
        if (!nom[0]) continue;
        if (!cierre && igual(nom, "part")) { s++; m = -1; if (s >= partes) break; }
        else if (s < 0) continue;
        else if (!cierre && igual(nom, "measure")) {
            m++; t = 0; ultima_i = -1;
            if ((uint32_t)m >= Q.nc && anade_compases(&Q, 1)) { mal = 1; break; }
            cambia = 0;
        }
        else if (cierre && igual(nom, "attributes")) {
            if (cambia & 1) { if (s == 0 && m >= 0) { if ((num != Q.c[m].num || den != Q.c[m].den) && pt_pon_compas(&Q, m, num, den)) mal = 1; } }
            if (cambia & 2) { if (s == 0 && m >= 0) pt_pon_armadura(&Q, m, arm); }
            if (clave >= 0) { Q.p[s].clave = (uint8_t)clave; if (clave == PT_SOL8) Q.p[s].transp = -12; clave = -1; }
            cambia = 0;
        }
        else if (!cierre && igual(nom, "divisions")) { int v; if (!xtexto_int(&x, &v) && v > 0 && v < 100000) div = v; }
        else if (!cierre && igual(nom, "fifths")) { int v; if (!xtexto_int(&x, &v) && v >= -7 && v <= 7) { arm = v; cambia |= 2; } }
        else if (!cierre && igual(nom, "beats")) { int v; if (!xtexto_int(&x, &v) && v >= 1 && v <= 32) { num = v; cambia |= 1; } }
        else if (!cierre && igual(nom, "beat-type")) { int v; if (!xtexto_int(&x, &v) && (v == 1 || v == 2 || v == 4 || v == 8 || v == 16 || v == 32)) { den = v; cambia |= 1; } }
        else if (!cierre && igual(nom, "sign")) { xtexto(&x, clef_sign, sizeof clef_sign); clave = clef_sign[0] == 'F' ? PT_FA : clef_sign[0] == 'C' ? PT_DO3 : clef_sign[0] == 'p' ? PT_PERC : PT_SOL; if (clef_oct) clave = PT_SOL8; }
        else if (!cierre && igual(nom, "clef-octave-change")) { int v; if (!xtexto_int(&x, &v) && v == -1 && clave == PT_SOL) clave = PT_SOL8; clef_oct = 0; }
        else if (!cierre && igual(nom, "sound") && attr_val(a, ae, "tempo", tmp, sizeof tmp)) { struct ent e = { tmp, tmp + sl(tmp) }; int v; if (!lee_int(&e, &v) && v >= 20 && v <= 400 && m >= 0 && s == 0 && v != tempo) { tempo = v; pt_pon_tempo(&Q, m, v); } }
        else if (!cierre && igual(nom, "repeat") && attr_val(a, ae, "direction", tmp, sizeof tmp) && m >= 0 && s == 0) {
            if (tmp[0] == 'f') Q.c[m].rep_ini = 1;
            else { int veces = 2; char tv[8]; if (attr_val(a, ae, "times", tv, sizeof tv)) { struct ent e = { tv, tv + sl(tv) }; int v; if (!lee_int(&e, &v) && v >= 2 && v <= 9) veces = v; } Q.c[m].rep_fin = (uint8_t)veces; }
            (void)rep_ini;
        }
        else if (!cierre && igual(nom, "note")) { letra[0] = 0; art = 0; en_nota = 1; es_acorde = 0; es_silencio = 0; dur = 0; voz = 1; tipo = -1; puntos = 0; tres = 0; alter = 0; oct = 4; paso = 0; liga_ini = 0; if (vacia) en_nota = 0; }
        else if (en_nota && !cierre && igual(nom, "chord")) es_acorde = 1;
        else if (en_nota && !cierre && igual(nom, "rest")) es_silencio = 1;
        else if (en_nota && !cierre && igual(nom, "step")) { xtexto(&x, tmp, sizeof tmp); static const char ST[7] = { 'C', 'D', 'E', 'F', 'G', 'A', 'B' }; for (int k = 0; k < 7; k++) if (tmp[0] == ST[k]) paso = k; }
        else if (en_nota && !cierre && igual(nom, "alter")) { int v; if (!xtexto_int(&x, &v) && v >= -2 && v <= 2) alter = v; }
        else if (en_nota && !cierre && igual(nom, "octave")) { int v; if (!xtexto_int(&x, &v) && v >= 0 && v <= 9) oct = v; }
        else if (en_nota && !cierre && igual(nom, "duration")) { int v; if (!xtexto_int(&x, &v) && v >= 0) dur = v; }
        else if (en_nota && !cierre && igual(nom, "voice")) { int v; if (!xtexto_int(&x, &v)) voz = v; }
        else if (en_nota && !cierre && igual(nom, "type")) { xtexto(&x, tmp, sizeof tmp); for (int k = 0; k < 7; k++) if (igual(tmp, TIPO[k])) tipo = k; }
        else if (en_nota && !cierre && igual(nom, "dot")) puntos++;
        else if (en_nota && !cierre && igual(nom, "actual-notes")) { int v; if (!xtexto_int(&x, &v) && v == 3) tres = 1; }
        else if (en_nota && !cierre && igual(nom, "tie") && attr_val(a, ae, "type", tmp, sizeof tmp) && tmp[0] == 's' && tmp[1] == 't' && tmp[2] == 'a') liga_ini = 1;
        else if (en_nota && cierre && igual(nom, "note")) {
            en_nota = 0;
            if (voz != 1 || m < 0) { if (!es_acorde && voz == 1) t += (uint32_t)dur * PT_TPQ / (uint32_t)div; continue; }
            uint32_t d = (uint32_t)dur * PT_TPQ / (uint32_t)div;
            if (es_acorde) {
                if (ultima_i >= 0 && !es_silencio) { struct pt_nota nt; nt.paso = (uint8_t)paso; nt.alt = (int8_t)alter; nt.oct = (int8_t)oct; nt.liga = 0;
                    int i2 = pt_busca(&Q, m, s, t_acorde); if (i2 >= 0) { pt_acorde_anade(&Q, m, s, i2, nt); if (liga_ini) { struct pt_fig *g = &Q.c[m].f[s][i2]; for (int z = 0; z < g->nn; z++) if (pt_midi(&g->n[z]) == pt_midi(&nt)) g->n[z].liga = 1; } } }
                continue;
            }
            if (!d) continue;
            silencio_de(&f, d);
            if (tipo >= 0 && pt_dur(tipo, puntos, tres) == d) { f.fig = (uint8_t)tipo; f.puntos = (uint8_t)puntos; f.tres = (uint8_t)tres; }
            else { struct trozo tr[2]; if (trozos_x(0, d, tr, 1, 1) == 1 && tr[0].dur == d) { f.fig = tr[0].fig; f.puntos = tr[0].puntos; f.tres = tr[0].tres; } }
            if (!es_silencio) { f.nn = 1; f.n[0].paso = (uint8_t)paso; f.n[0].alt = (int8_t)alter; f.n[0].oct = (int8_t)oct; f.n[0].liga = (uint8_t)liga_ini; }
            if (!es_silencio) { cpy(f.letra, letra, sizeof f.letra); cpy(f.cifra, cifra_p, sizeof f.cifra); f.din = (uint8_t)din_p; f.art = (uint8_t)art; din_p = 0; cifra_p[0] = 0; int mm; uint32_t tt; if (pt_pon(&Q, m, s, t, &f, &mm, &tt)) { mal = 1; break; } }
            art = 0;
            t_acorde = t; ultima_i = es_silencio ? -1 : 1;
            t += d;
        }
        else if (!cierre && (igual(nom, "backup") || igual(nom, "forward"))) {
            int esb = igual(nom, "backup");
            const char *save = x.p; char n2[32]; int c2, v2; const char *a2, *e2;
            while (xtag(&x, n2, sizeof n2, &c2, &v2, &a2, &e2)) { if (!c2 && igual(n2, "duration")) { int v; if (!xtexto_int(&x, &v) && v >= 0) { uint32_t d = (uint32_t)v * PT_TPQ / (uint32_t)div; if (esb) t = d > t ? 0 : t - d; else t += d; } } if (c2 && (igual(n2, "backup") || igual(n2, "forward"))) break; }
            (void)save;
        }
        else if (en_nota && !cierre && igual(nom, "text")) xtexto(&x, letra, sizeof letra);
        else if (!cierre && igual(nom, "dynamics")) en_din = !vacia;
        else if (cierre && igual(nom, "dynamics")) en_din = 0;
        else if (en_din && !cierre) { static const char *const DN[PT_DIN_N] = { "", "ppp", "pp", "p", "mp", "mf", "f", "ff", "fff" }; for (int k = 1; k < PT_DIN_N; k++) if (igual(nom, DN[k])) din_p = k; }
        else if (!cierre && igual(nom, "harmony")) { h_raiz = 0; h_alt = 0; h_tipo[0] = 0; }
        else if (!cierre && igual(nom, "root-step")) { xtexto(&x, tmp, sizeof tmp); h_raiz = tmp[0]; }
        else if (!cierre && igual(nom, "root-alter")) { int v; if (!xtexto_int(&x, &v)) h_alt = v; }
        else if (!cierre && igual(nom, "kind")) { if (!attr_val(a, ae, "text", h_tipo, sizeof h_tipo)) h_tipo[0] = 0; }
        else if (cierre && igual(nom, "harmony") && h_raiz) { cifra_p[0] = h_raiz; int k = 1; if (h_alt > 0) cifra_p[k++] = '#'; else if (h_alt < 0) cifra_p[k++] = 'b'; cifra_p[k] = 0; cpy(cifra_p + k, h_tipo, sizeof cifra_p - (uint32_t)k); }
        else if (en_nota && !cierre && igual(nom, "staccato")) art |= PT_ART_STACCATO;
        else if (en_nota && !cierre && igual(nom, "accent")) art |= PT_ART_ACENTO;
        else if (en_nota && !cierre && igual(nom, "tenuto")) art |= PT_ART_TENUTO;
        else if (en_nota && !cierre && igual(nom, "fermata")) art |= PT_ART_CALDERON;
    }
    if (mal) { pt_libera(&Q); return -1; }
    pt_libera(P); *P = Q; P->ver++;
    return 0;
}
