/* SOMA_1417_NEOGEO_PRUEBAS: ver neo_prue.h */
#include "neo_prue.h"
#include "neo_proy.h"
#include "ng.h"

#define MAX_NIV 64
#define NEST 72                           /* los sitios a los que se puede volver (cada uno, un estado entero) */
#define NNOD 24000                        /* lo que se ha pulsado, en arbol: cada nudo sabe de cual viene */
#define NCEL 8192
struct nudo { int32_t de; uint8_t n, b; };
struct sitio { uint8_t *e; int32_t nudo; int64_t vale; uint32_t cua, usos, clave; int x, y; };
struct sim_ { uint32_t dice, pide, res, rx, ry, act, graba, gn, perd, puntos, llaves, jefe, tipo, lx, ly, abre, tam; };   /* SOMA_1420_NEOGEO_AVENTURA: lx y ly, donde esta la llave; abre, las puertas abiertas */
struct pru {
    const struct deco_es *es; struct ng *n; uint8_t *neo, *bios; uint32_t neo_n, et; char *sim; uint8_t *ini, *arr;
    struct sitio s[NEST]; int ns; struct nudo *no; int nno; uint32_t *cel; struct sim_ d; uint32_t azar; uint32_t cuadros, tope; int nmue; struct { int16_t x, y; uint16_t n; } mue[24];
    uint8_t zona[128 * 1024 / 8 / 4]; int nx, ny, nave, alta; struct tx o; int bien, tot;
};
static uint32_t az(struct pru *p, uint32_t n) { uint32_t a = p->azar; a ^= a << 13; a ^= a >> 17; a ^= a << 5; p->azar = a; return (uint32_t)(((uint64_t)a * n) >> 32); }
static uint32_t l8(struct pru *p, uint32_t a) { return p->n->ram[a & 0xFFFF]; }
static uint32_t l16(struct pru *p, uint32_t a) { return l8(p, a) << 8 | l8(p, a + 1); }
static uint32_t l32(struct pru *p, uint32_t a) { return l16(p, a) << 16 | l16(p, a + 2); }
static uint32_t sim_de(const char *t, const char *n)
{
    uint32_t L = dl(n); for (const char *p = t; *p; ) { const char *e = p; while (*e && *e != '\n') e++; if ((uint32_t)(e - p) > L && e[-(int)L - 1] == ' ') { uint32_t i = 0; while (i < L && e[(int)i - (int)L] == n[i]) i++; if (i == L) { uint32_t v = 0; for (int k = 0; k < 8 && p[k] != ' '; k++) v = v << 4 | (uint32_t)(p[k] <= '9' ? p[k] - '0' : (p[k] | 32) - 'a' + 10); return v; } } p = *e ? e + 1 : e; }
    return 0;
}
static void cuadro(struct pru *p, uint32_t b) { p->n->mandos[0] = (uint16_t)b; p->n->mandos[1] = 0; ng_cuadro(p->n); int16_t s[2]; while (ng_son_saca(&p->n->son, s, 1) > 0) ; p->cuadros++; if ((p->cuadros & 255) == 0 && p->es->cancela && p->es->cancela(p->es->ctx)) p->tope = 0; }
/* hasta que el robot diga eso */
static int hasta(struct pru *p, uint32_t que, int max) { while (max-- > 0) { if (l8(p, p->d.dice) == que) return 1; cuadro(p, 0); if (!p->tope) return 0; } return 0; }
static int empieza(struct pru *p, int niv)                                /* deja la partida en el primer cuadro del nivel */
{
    if (ng_estado_carga(p->n, p->arr, p->et)) return 0;
    p->n->ram[p->d.pide & 0xFFFF] = (uint8_t)(niv + 1); if (!hasta(p, 2, 60)) return 0;
    for (int i = 0; i < 90 && !l8(p, p->d.graba); i++) cuadro(p, 0);
    return l8(p, p->d.graba) != 0;
}
/* lo que se va viendo: -1 ha muerto; 1 ha pasado el nivel; 0 sigue */
static int como_va(struct pru *p) { if (l8(p, p->d.dice) == 3) return l8(p, p->d.res) == 1 ? 1 : -1; if (l8(p, p->d.act) == 0 || l8(p, p->d.act + 3) == 6) return -1; return 0; }
static void visto(struct pru *p, int x, int y) { x >>= 5; y >>= 5; if (x < 0 || y < 0 || x >= 512 || y >= 128) return; uint32_t i = (uint32_t)(y * 512 + x); p->zona[i >> 3] |= (uint8_t)(1u << (i & 7)); if (x >= p->nx) p->nx = x + 1; if (y >= p->ny) p->ny = y + 1; }
static int nudo(struct pru *p, int32_t de, uint32_t b, int n) { if (p->nno >= NNOD) return -1; struct nudo *q = &p->no[p->nno]; q->de = de; q->b = (uint8_t)b; q->n = (uint8_t)n; return p->nno++; }
/* SOMA_1420_NEOGEO_AVENTURA: a donde hay que ir: a por la llave si aun no se ha tenido ninguna, y si no a la meta */
static int destino(struct pru *p, int *y) { int lx = p->d.lx ? (int16_t)l16(p, p->d.lx) : -1; if (lx >= 0 && !l8(p, p->d.llaves) && !l8(p, p->d.abre)) { *y = (int16_t)l16(p, p->d.ly); return lx; } *y = (int16_t)l16(p, p->d.ry); return (int16_t)l16(p, p->d.rx); }
static uint32_t clave(struct pru *p) { int x = (int16_t)l16(p, p->d.act + 8), y = (int16_t)l16(p, p->d.act + 12), j = 0; uint32_t bj = l32(p, p->d.jefe); if (bj >= 0x100000 && bj < 0x110000) j = (int8_t)l8(p, bj + 24); return ((uint32_t)(x >> 4) & 2047) | ((uint32_t)(y >> 4) & 511) << 11 | (l8(p, p->d.llaves) & 7) << 20 | ((uint32_t)(j > 0 ? j : 0) & 127) << 23 | 1u << 31; }
/* cuanto vale un sitio: cerca de la meta, con vida y sin haber tardado. Si hay jefe, lo que se le ha quitado */
static int64_t vale(struct pru *p, uint32_t cua)
{
    int x = (int16_t)l16(p, p->d.act + 8), y = (int16_t)l16(p, p->d.act + 12), my, mx = destino(p, &my); int64_t v; int dx = mx - x, dy = my - y; if (dx < 0) dx = -dx; if (dy < 0) dy = -dy;
    uint32_t bj = l32(p, p->d.jefe); int je = bj >= 0x100000 && bj < 0x110000; v = je ? 0 : mx >= 0 ? -(int64_t)(p->alta ? dx * 3 + dy * 10 : dx * 10 + dy * 3) : (int64_t)x * 10; if (p->d.lx && (int16_t)l16(p, p->d.lx) >= 0 && (l8(p, p->d.llaves) || l8(p, p->d.abre))) v += 40000; v += (int64_t)(int8_t)l8(p, p->d.act + 24) * 160 + (int64_t)l8(p, p->d.llaves) * 900; v -= cua / 3;
    if (je) v += 100000 - (int64_t)(int8_t)l8(p, bj + 24) * 400;             /* con el jefe delante, lo que se le ha quitado */
    return v;
}
static void guarda_sitio(struct pru *p, int32_t nu, uint32_t cua)
{
    uint32_t k = clave(p), h = (k * 2654435761u) >> 19; int64_t v = vale(p, cua); uint32_t *c = &p->cel[(h & (NCEL - 1))]; for (int i = 0; i < 8; i++) { c = &p->cel[(h + (uint32_t)i) & (NCEL - 1)]; if (!*c || *c == k) break; }
    int donde = -1; for (int i = 0; i < p->ns; i++) if (p->s[i].clave == k) { if (p->s[i].vale >= v) return; donde = i; }
    if (donde < 0 && *c == k) return;                                     /* ya se habia pasado por aqui, y se dejo ir */
    *c = k; if (donde < 0) { if (p->ns < NEST) donde = p->ns++; else { int64_t m = 1ll << 60; for (int i = 0; i < p->ns; i++) { int64_t q = p->s[i].vale - (int64_t)p->s[i].usos * 90; if (q < m) { m = q; donde = i; } } } }
    struct sitio *s = &p->s[donde]; s->clave = k; s->vale = v; s->nudo = nu; s->cua = cua; s->usos = 0; s->x = (int16_t)l16(p, p->d.act + 8); s->y = (int16_t)l16(p, p->d.act + 12); (void)ng_estado_guarda(p->n, s->e, p->et);
}
static void muere(struct pru *p, int x, int y) { for (int i = 0; i < p->nmue; i++) { int dx = p->mue[i].x - x, dy = p->mue[i].y - y; if (dx > -40 && dx < 40 && dy > -48 && dy < 48) { p->mue[i].n++; return; } } if (p->nmue < 24) { p->mue[p->nmue].x = (int16_t)x; p->mue[p->nmue].y = (int16_t)y; p->mue[p->nmue++].n = 1; } }
/* el enemigo mas cercano: a cuantos puntos esta (con signo), o 9999. En dy, lo que esta por debajo */
static int enemigo(struct pru *p, int *dy)
{
    int x = (int16_t)l16(p, p->d.act + 8), y = (int16_t)l16(p, p->d.act + 12), m = 9999; *dy = 0; uint32_t bj = l32(p, p->d.jefe);
    if (bj >= 0x100000 && bj < 0x110000 && l8(p, bj)) { *dy = (int16_t)l16(p, bj + 12) - y; return (int16_t)l16(p, bj + 8) + 24 - x; }
    uint32_t ta = p->d.tam ? l16(p, p->d.tam) : 38; if (ta < 38 || ta > 128) ta = 38;   /* SOMA_1425_NEOGEO_CAJAS: lo que ocupa un actor lo dice el motor */
    for (uint32_t i = 2; i < 40; i++) { uint32_t a = p->d.act + i * ta; if (!l8(p, a) || l8(p, a + 27) != 1) continue; int d = (int16_t)l16(p, a + 8) - x, e = (int16_t)l16(p, a + 12) - y; if ((d < 0 ? -d : d) + (e < 0 ? -e : e) < (m < 0 ? -m : m)) { m = d; *dy = e; } }
    return m;
}
/* lo que hace un jugador: correr, saltar mas o menos, disparar, apartarse, esperar... */
static int jugada(struct pru *p, uint8_t (*o)[2])
{
    int my, n = 0, mx = destino(p, &my), x = (int16_t)l16(p, p->d.act + 8), dy, e = enemigo(p, &dy), ea = e < 0 ? -e : e; uint32_t hacia = p->alta ? (az(p, 2) ? NG_DCHA : NG_IZQ) : mx < 0 || mx > x ? NG_DCHA : NG_IZQ, d = az(p, 100) < 72 ? hacia : hacia ^ (NG_DCHA | NG_IZQ);
#define P_(b, k) do { o[n][0] = (uint8_t)(b); o[n++][1] = (uint8_t)(k); } while (0)
    if (p->nave) {                                                         /* a los ocho lados, casi siempre disparando y a la altura del que venga */
        static const uint8_t D[9] = { 0, NG_ARRIBA, NG_ABAJO, NG_IZQ, NG_DCHA, NG_ARRIBA | NG_DCHA, NG_ABAJO | NG_DCHA, NG_ARRIBA | NG_IZQ, NG_ABAJO | NG_IZQ }; uint32_t b = az(p, 10) ? NG_A : 0; int k = dy < 0 ? -dy : dy;
        if (e != 9999 && az(p, 3) == 0 && k > 8) { P_((dy < 0 ? NG_ARRIBA : NG_ABAJO) | b, k / 2 < 60 ? k / 2 : 60); P_(b, 20 + az(p, 40)); } else for (int i = 0; i < 2; i++) P_(D[az(p, 9)] | b, 5 + az(p, 30));
        return n;
    }
    if (ea < 260 && az(p, 100) < (l32(p, p->d.jefe) ? 60u : 30u)) {       /* hay alguien cerca */
        uint32_t f = e < 0 ? NG_IZQ : NG_DCHA, c = f ^ (NG_DCHA | NG_IZQ);
        switch (az(p, 5)) {
        case 0: P_(f, 1); for (int i = 0; i < 3; i++) { P_(NG_B, 2); P_(0, 12 + az(p, 10)); } break;                  /* de cara, y dispara */
        case 1: P_(f, 1); P_(NG_A, 5 + az(p, 16)); P_(NG_B, 2); P_(0, 10 + az(p, 20)); break;                        /* saltando en el sitio */
        case 2: P_(c, 10 + az(p, 40)); P_(f, 1); P_(NG_B, 2); break;                                                     /* se aparta */
        case 3: P_(f | NG_A, 12 + az(p, 16)); P_(f, 12 + az(p, 24)); break;                                              /* por encima */
        default: P_(c | NG_A, 10 + az(p, 16)); P_(c, 6 + az(p, 16)); P_(f, 1); P_(NG_B, 2); break;                      /* se aparta de un salto */
        }
        return n;
    }
    switch (az(p, 12)) {
    case 0: case 1: P_(d, 4 + az(p, 40)); break;
    case 2: case 3: case 4: case 5: { uint32_t q = 3 + az(p, 27); P_(d | NG_A, q); P_(d, 4 + az(p, 40)); P_(0, 4); break; }                /* un salto, mas o menos largo */
    case 6: P_(NG_A, 8 + az(p, 20)); P_(d, 6 + az(p, 24)); break;
    case 7: case 8: for (int i = 0; i < 2; i++) { P_(d | NG_B, 2); P_(d, 6 + az(p, 16)); } break;
    case 9: P_(az(p, 2) ? NG_ARRIBA : NG_ABAJO, 4 + az(p, 24)); P_(d | (az(p, 2) ? NG_ARRIBA : NG_ABAJO) | NG_B, 8 + az(p, 16)); break;
    case 10: P_(hacia | NG_A, 26); P_(hacia, 20 + az(p, 20)); break;
    default: P_(0, 6 + az(p, 40)); break;
    }
#undef P_
    return n;
}
/* la partida, del principio a ese nudo, en trozos boton*cuadros */
static int camino(struct pru *p, int32_t nu, uint8_t (**o)[2]) { int n = 0; for (int32_t k = nu; k >= 0; k = p->no[k].de) n++; uint8_t (*c)[2] = (uint8_t (*)[2])deco_alloc((uint32_t)(n + 1) * 2); if (!c) return -1; int i = n; for (int32_t k = nu; k >= 0; k = p->no[k].de) { i--; c[i][0] = p->no[k].b; c[i][1] = p->no[k].n; } *o = c; return n; }
/* la vuelve a jugar entera y apunta lo que ha leido el juego. Devuelve lo que pasa: 1 pasa el nivel. o: "12*8 30*24", o 0 */
static int repite(struct pru *p, int niv, const uint8_t (*c)[2], int n, struct tx *o, uint32_t *cua, uint32_t *lento, uint32_t *punt)
{
    if (!empieza(p, niv)) return -2;
    uint32_t c0 = 0, pe = l16(p, p->d.perd); int r = 0; for (int i = 0; i < n + 1 && !r; i++) for (int k = 0; k < (i < n ? c[i][1] : 240) && !r; k++) { cuadro(p, i < n ? c[i][0] : 0); c0++; r = como_va(p); if (!r && l8(p, p->d.graba) == 0) r = l8(p, p->d.res) == 1 || hasta(p, 3, 400) ? (l8(p, p->d.res) == 1 ? 1 : -1) : 0; }
    if (cua) *cua = c0;
    if (lento) *lento = (l16(p, p->d.perd) - pe) & 0xFFFF;
    if (punt) *punt = l32(p, p->d.puntos);
    if (o) { uint32_t q = l16(p, p->d.gn), a = p->d.graba - 2; (void)a; uint32_t b = sim_de(p->sim, "_graba"); for (uint32_t i = 0; i + 1 < q; i += 2) { if (i) tx_c(o, ' '); tx_num(o, l8(p, b + i)); tx_c(o, '*'); tx_num(o, l8(p, b + i + 1)); } }
    return r;
}
static void linea(struct tx *t, const char *a, int64_t n) { tx_pon(t, a); tx_num(t, n); }
static void decimas(struct tx *t, uint32_t c) { tx_num(t, c / 60); tx_c(t, '.'); tx_num(t, c % 60 / 6); }
static int explora(struct pru *p, int niv, const char *nom, uint32_t cuadros_max)
{
    for (int i = 0; i < NCEL; i++) p->cel[i] = 0;
    dzero(p->zona, sizeof p->zona); p->ns = p->nno = p->nmue = 0; p->nx = p->ny = 0; p->azar = 0x1234567u + (uint32_t)niv * 7919u; p->cuadros = 0; p->tot++;
    struct tx *o = &p->o; tx_pon(o, "nivel "); tx_pon(o, nom); tx_c(o, '\n');
    if (!empieza(p, niv)) { tx_pon(o, "  no empieza\n"); return 0; }
    p->nave = l8(p, p->d.tipo) != 0; { int dx = (int16_t)l16(p, p->d.rx) - (int16_t)l16(p, p->d.act + 8), dy = (int16_t)l16(p, p->d.ry) - (int16_t)l16(p, p->d.act + 12); p->alta = (dy < 0 ? -dy : dy) > (dx < 0 ? -dx : dx) * 2; } guarda_sitio(p, -1, 0); int32_t fin = -1; uint32_t muertes = 0, mejor = 0; int lejos = -32768; if (!p->ns) return 0;
    while (p->cuadros < cuadros_max && p->tope && fin < 0) {
        int k = 0; uint32_t como = az(p, 100); if (como < 45) { int64_t m = -(1ll << 60); for (int i = 0; i < p->ns; i++) { int64_t v = p->s[i].vale - (int64_t)p->s[i].usos * 90; if (v > m) { m = v; k = i; } } } else if (como < 85) { uint32_t m = 0xFFFFFFFFu; k = 0; int d = (int)az(p, (uint32_t)p->ns); for (int j = 0; j < p->ns; j++) { int i = (j + d) % p->ns; if (p->s[i].usos < m) { m = p->s[i].usos; k = i; } } } else k = (int)az(p, (uint32_t)p->ns);   /* el que mas vale, el que menos se ha probado, o cualquiera */
        struct sitio *s = &p->s[k]; s->usos++; int32_t nu = s->nudo; uint32_t cu = s->cua; if (ng_estado_carga(p->n, s->e, p->et)) break;
        for (int j = 0; j < 5 && fin < 0; j++) {
            uint8_t q[9][2]; int n = jugada(p, q), r = 0; int x = 0, y = 0; uint32_t cae = az(p, 3) ? q[n - 1][0] & (NG_DCHA | NG_IZQ) : 0;
            q[n][0] = (uint8_t)cae; q[n][1] = 70;                         /* y, si se queda en el aire, hasta que pise */
            for (int i = 0; i <= n && !r; i++) {
                if (i == n && (p->nave || l8(p, p->d.act + 7))) break;
                int nn = nudo(p, nu, q[i][0], q[i][1]); if (nn < 0) { p->nno = NNOD; j = 9; break; }
                nu = nn; int c = 0; for (; c < q[i][1] && !r; c++) { if (i == n && l8(p, p->d.act + 7)) break; x = (int16_t)l16(p, p->d.act + 8); y = (int16_t)l16(p, p->d.act + 12); cuadro(p, q[i][0]); r = como_va(p); if (!r && !l8(p, p->d.graba)) { r = hasta(p, 3, 400) && l8(p, p->d.res) == 1 ? 1 : -1; } }
                p->no[nu].n = (uint8_t)(c ? c : 1); if (!c) { cuadro(p, q[i][0]); c = 1; } cu += (uint32_t)c; visto(p, x + 16, y + 16); if (x > lejos) lejos = x;
            }
            if (r > 0) { fin = nu; mejor = cu; }
            else if (r < 0) { muertes++; muere(p, x, y); break; }
            else if (j < 9) guarda_sitio(p, nu, cu);
        }
        if (p->nno >= NNOD - 64) {                                       /* no cabe mas: solo lo que lleva a los sitios que quedan */
            uint8_t *u = (uint8_t *)deco_alloc(NNOD); int32_t *a = (int32_t *)deco_alloc(NNOD * 4); if (!u || !a) { if (u) deco_free(u); if (a) deco_free(a); break; }
            dzero(u, NNOD); for (int i = 0; i < p->ns; i++) for (int32_t q = p->s[i].nudo; q >= 0 && !u[q]; q = p->no[q].de) u[q] = 1;
            if (fin >= 0) for (int32_t q = fin; q >= 0 && !u[q]; q = p->no[q].de) u[q] = 1;
            int w = 0; for (int i = 0; i < p->nno && i < NNOD; i++) { a[i] = -1; if (u[i]) { a[i] = w; struct nudo z = p->no[i]; if (z.de >= 0) z.de = a[z.de]; p->no[w++] = z; } }
            for (int i = 0; i < p->ns; i++) if (p->s[i].nudo >= 0) p->s[i].nudo = a[p->s[i].nudo];
            if (fin >= 0) fin = a[fin];
            p->nno = w; deco_free(u); deco_free(a); if (w > NNOD - 1000) break;
        }
        if ((p->cuadros & 0x3FF) < 40 && p->es->fase) p->es->fase(p->es->ctx, DECO_F_MONTA, 10 + (int)((int64_t)p->cuadros * 85 / cuadros_max));
    }
    if (fin >= 0) {
        uint8_t (*c)[2] = 0; int n = camino(p, fin, &c); struct tx g; dzero(&g, sizeof g); tx_pon(&g, "# La ha encontrado el explorador\nnivel: "); tx_pon(&g, nom); tx_pon(&g, "\nmando: "); uint32_t cu = 0, le = 0, pu = 0; int r = n >= 0 ? repite(p, niv, (const uint8_t (*)[2])c, n, &g, &cu, &le, &pu) : -2; if (c) deco_free(c);
        if (r == 1) {
            char f[80]; dcp(f, "pruebas/", sizeof f); dcp(f + 8, nom, sizeof f - 8); uint32_t L = dl(f); dcp(f + L, ".txt", (uint32_t)sizeof f - L); tx_c(&g, '\n'); if (!g.err) (void)p->es->escribe(p->es->ctx, f, (const uint8_t *)g.d, g.n);
            tx_pon(o, "  pasa "); decimas(o, cu); linea(o, "\n  puntos ", pu); linea(o, "\n  lento ", le); tx_c(o, '\n'); p->bien++;
        } else { tx_pon(o, "  pasa "); decimas(o, mejor); tx_pon(o, "\n  distinta\n"); p->bien++; }
        tx_libera(&g);
    } else linea(o, "  no se pasa\n  llega ", lejos), tx_c(o, '\n');
    linea(o, "  muertes ", muertes); linea(o, "\n  probado ", p->cuadros / 60); tx_c(o, '\n');
    for (int i = 0; i < p->nmue; i++) { int m = i; for (int j = i; j < p->nmue; j++) if (p->mue[j].n > p->mue[m].n) m = j; int16_t a = p->mue[i].x, b = p->mue[i].y; uint16_t c = p->mue[i].n; p->mue[i] = p->mue[m]; p->mue[m].x = a; p->mue[m].y = b; p->mue[m].n = c; if (i < 12) { linea(o, "  muere ", p->mue[i].x); linea(o, " ", p->mue[i].y); linea(o, " ", p->mue[i].n); tx_c(o, '\n'); } }
    for (int y = 0; y < p->ny; y++) { tx_pon(o, "  zona "); for (int x = 0; x < p->nx; x++) { uint32_t i = (uint32_t)(y * 512 + x); tx_c(o, p->zona[i >> 3] >> (i & 7) & 1 ? '#' : '.'); } tx_c(o, '\n'); }
    return 1;
}
/* una partida de pruebas/: en que nivel (k: cual de niv, -1 si ya no esta) y lo que se pulsa, en trozos boton*cuadros (de deco_alloc). -1 no esta; si no, cuantos */
static int lee_partida(struct pru *p, const char *nom, char (*niv)[32], int nn, int *k, uint8_t (**o)[2], char *enq)
{
    char f[96]; dcp(f, "pruebas/", sizeof f); dcp(f + 8, nom, sizeof f - 8); uint32_t L = dl(f); dcp(f + L, ".txt", (uint32_t)sizeof f - L); uint8_t *b = 0; int n = p->es->lee(p->es->ctx, f, &b); *o = 0; *k = -1; if (n < 0) return -1;
    char *t = (char *)deco_alloc((uint32_t)n + 1), v[40]; if (!t) { deco_free(b); return -1; } dmov(t, b, (uint32_t)n); t[n] = 0; deco_free(b); v[0] = 0; if (texto_valor((const uint8_t *)t, (uint32_t)n, "nivel", v, sizeof v)) for (int i = 0; i < nn; i++) if (dig(niv[i], v)) *k = i;
    if (enq) dcp(enq, v, 32);
    const char *q = t; for (; *q; ) { if (q[0] == 'm' && q[1] == 'a' && q[2] == 'n' && q[3] == 'd' && q[4] == 'o' && q[5] == ':') { q += 6; break; } while (*q && *q != '\n') q++; if (*q) q++; }
    int m = 0; uint8_t (*c)[2] = (uint8_t (*)[2])deco_alloc(40000); if (c) while (m < 20000) { while (*q == ' ') q++; int a = 0, z = 0; if (*q < '0' || *q > '9') break; while (*q >= '0' && *q <= '9') { if (a < 10000) a = a * 10 + *q - '0'; q++; } if (*q++ != '*') break; while (*q >= '0' && *q <= '9') { if (z < 10000) z = z * 10 + *q - '0'; q++; } while (a > 0 && m < 20000) { c[m][0] = (uint8_t)z; c[m++][1] = (uint8_t)(a > 255 ? 255 : a); a -= 255; } }
    deco_free(t); *o = c; return c ? m : -1;
}
/* las partidas que ya habia: si siguen acabando igual */
static void repasa(struct pru *p, const char *nom, char (*niv)[32], int nn)
{
    int k; uint8_t (*c)[2]; int m = lee_partida(p, nom, niv, nn, &k, &c, 0); struct tx *o = &p->o; tx_pon(o, "partida "); tx_pon(o, nom); tx_c(o, '\n'); if (m < 0) { tx_pon(o, "  no esta\n"); return; }
    if (k < 0) tx_pon(o, "  su nivel ya no esta\n");
    else { uint32_t cu = 0, le = 0, pu = 0; int r = repite(p, k, (const uint8_t (*)[2])c, m, 0, &cu, &le, &pu); tx_pon(o, r == 1 ? "  pasa " : r == -1 ? "  muere " : "  no acaba "); decimas(o, cu); linea(o, "\n  puntos ", pu); linea(o, "\n  lento ", le); tx_c(o, '\n'); }
    deco_free(c);
}
static int nombres(const uint8_t *t, uint32_t n, const char *cl, char (*o)[32], int max) { char *v = (char *)deco_alloc(4096); int k = 0; if (!v) return 0; if (texto_valor(t, n, cl, v, 4096)) for (const char *p = v; *p && k < max; ) { while (*p == ' ' || *p == ',') p++; uint32_t j = 0; while (*p && *p != ' ' && *p != ',') { if (j < 31) o[k][j++] = *p; p++; } o[k][j] = 0; if (j) k++; } deco_free(v); return k; }
/* pone en marcha un cartucho montado con el robot, hasta que espera a que se le diga que nivel. nest: cuantos sitios se van a guardar */
static int arranca(struct pru *p, const char *neo, const char *sim, int nest, char *err, uint32_t cap)
{
    uint8_t *si = 0; int k, sn = p->es->lee(p->es->ctx, sim, &si); k = p->es->lee(p->es->ctx, neo, &p->neo); if (sn < 0 || k < 0) { if (sn >= 0) deco_free(si); derr(err, cap, "No encuentro el juego montado.", "", ""); return DECO_E_FORMATO; }
    p->neo_n = (uint32_t)k; p->sim = (char *)deco_alloc((uint32_t)sn + 1); if (p->sim) { dmov(p->sim, si, (uint32_t)sn); p->sim[sn] = 0; } deco_free(si);
    p->n = (struct ng *)deco_alloc(sizeof *p->n); p->bios = (uint8_t *)deco_alloc(NG_BIOS_TAM + NG_SFIX_TAM); p->et = ng_estado_tam(); p->arr = (uint8_t *)deco_alloc(p->et); p->no = (struct nudo *)deco_alloc(NNOD * (uint32_t)sizeof *p->no); p->cel = (uint32_t *)deco_alloc(NCEL * 4); if (!p->sim || !p->n || !p->bios || !p->arr || !p->no || !p->cel) return DECO_E_MEMORIA;
    for (int i = 0; i < nest; i++) if (!(p->s[i].e = (uint8_t *)deco_alloc(p->et))) return DECO_E_MEMORIA;
    static const struct { const char *n; uint32_t o; } S[] = { { "_robot_dice", offsetof(struct sim_, dice) }, { "_robot_pide", offsetof(struct sim_, pide) }, { "_robot_res", offsetof(struct sim_, res) }, { "_robot_x", offsetof(struct sim_, rx) }, { "_robot_y", offsetof(struct sim_, ry) }, { "_robot_lx", offsetof(struct sim_, lx) }, { "_robot_ly", offsetof(struct sim_, ly) }, { "_robot_abre", offsetof(struct sim_, abre) }, { "actores", offsetof(struct sim_, act) }, { "_graba_si", offsetof(struct sim_, graba) }, { "_graba_n", offsetof(struct sim_, gn) }, { "perdidos", offsetof(struct sim_, perd) }, { "puntos", offsetof(struct sim_, puntos) }, { "llaves", offsetof(struct sim_, llaves) }, { "_jefe", offsetof(struct sim_, jefe) }, { "_robot_nave", offsetof(struct sim_, tipo) }, { "_robot_tam", offsetof(struct sim_, tam) } };
    for (unsigned i = 0; i < sizeof S / sizeof S[0]; i++) { uint32_t v = sim_de(p->sim, S[i].n); if (!v && (S[i].o == offsetof(struct sim_, tam) || S[i].o == offsetof(struct sim_, lx) || S[i].o == offsetof(struct sim_, ly) || S[i].o == offsetof(struct sim_, abre))) continue; if (!v) { derr(err, cap, "Este juego no usa juego_completo(): el explorador no sabe jugarlo.", "", ""); return DECO_E_FORMATO; } *(uint32_t *)(void *)((uint8_t *)&p->d + S[i].o) = v; }
    dzero(p->n, sizeof *p->n); ng_bios_soma(p->bios, p->bios + NG_BIOS_TAM); const uint8_t *pz[NGP_N] = { p->bios, p->bios + NG_BIOS_TAM, 0, 0 }; const uint32_t ptam[NGP_N] = { NG_BIOS_TAM, NG_SFIX_TAM, 0, 0 };
    if (ng_carga(p->n, p->neo, p->neo_n, pz, ptam, 0)) { derr(err, cap, "El cartucho montado no se puede jugar.", "", ""); return DECO_E_FORMATO; } ng_son_pon_salida(&p->n->son, 8000); p->n->destino = 0;
    if (!hasta(p, 1, 900)) { derr(err, cap, "El juego no llega a empezar.", "", ""); return DECO_E_FORMATO; } (void)ng_estado_guarda(p->n, p->arr, p->et);
    return 0;
}
static void suelta(struct pru *p)
{
    for (int i = 0; i < NEST; i++) if (p->s[i].e) deco_free(p->s[i].e);
    if (p->n) deco_free(p->n);
    if (p->bios) deco_free(p->bios);
    if (p->arr) deco_free(p->arr);
    if (p->no) deco_free(p->no);
    if (p->cel) deco_free(p->cel);
    if (p->neo) deco_free(p->neo);
    if (p->sim) deco_free(p->sim);
    tx_libera(&p->o); dzero(p, sizeof *p);
}
/* ---------------------------------------------------------------- SOMA_1430_NEOGEO_COMPARA: dos versiones del juego con las mismas partidas
 * "fija" en salida/prueba_que.txt: lo que hay ahora se monta y se guarda (salida/referencia.neo y referencia.txt: sus niveles y sus simbolos). "compara": lo
 * de ahora se monta, y cada partida de pruebas: se juega en los dos cartuchos a la vez, cuadro a cuadro. Lo que sale, en salida/compara.txt, y las dos
 * pantallas de donde se separan en salida/compara_N_antes.png y compara_N_ahora.png */
#define REF_NEO "salida/referencia.neo"
#define REF_TXT "salida/referencia.txt"
static int fija(const struct deco_es *es, const uint8_t *pt, uint32_t pn, char *err, uint32_t cap)
{
    uint8_t *b = 0; int n = es->lee(es->ctx, NEO_PROY_NEO, &b), x; if (n < 0) { derr(err, cap, "No encuentro el juego montado.", "", ""); return DECO_E_FORMATO; }
    x = es->escribe(es->ctx, REF_NEO, b, (uint32_t)n); deco_free(b); if (x) { derr(err, cap, "No se puede guardar esta versi\303\263n. \302\277Queda sitio en el disco?", "", ""); return DECO_E_ESCRIBE; }
    struct tx t; dzero(&t, sizeof t); char *v = (char *)deco_alloc(4096); if (!v) return DECO_E_MEMORIA; tx_pon(&t, "niveles: "); if (texto_valor(pt, pn, "niveles", v, 4096)) tx_pon(&t, v); tx_c(&t, '\n'); deco_free(v);
    n = es->lee(es->ctx, "salida/simbolos.txt", &b); if (n < 0) { tx_libera(&t); return DECO_E_FORMATO; }
    char *z = (char *)deco_alloc((uint32_t)n + 1); if (z) { dmov(z, b, (uint32_t)n); z[n] = 0; tx_pon(&t, z); deco_free(z); } deco_free(b);
    x = !z || t.err ? DECO_E_MEMORIA : es->escribe(es->ctx, REF_TXT, (const uint8_t *)t.d, t.n) ? DECO_E_ESCRIBE : 0; tx_libera(&t); return x;
}
struct lado { struct pru *p; int r, fin; uint32_t cua, max; uint64_t suma; uint32_t pe; };
static void lado_cuadro(struct lado *l, uint32_t b)
{
    struct pru *p = l->p; if (l->fin) return;
    cuadro(p, b); l->cua++; uint32_t u = p->n->med.cpu_ult; l->suma += u; if (u > l->max) l->max = u;
    int r = como_va(p); if (!r && l8(p, p->d.graba) == 0) r = l8(p, p->d.res) == 1 || hasta(p, 3, 400) ? (l8(p, p->d.res) == 1 ? 1 : -1) : 0;
    if (r) { l->r = r; l->fin = 1; }
}
static void lado_dice(struct tx *o, const char *q, const struct lado *l)
{
    tx_pon(o, q); tx_num(o, l->r); tx_c(o, ' '); tx_num(o, l->cua); uint64_t c = l->cua ? l->cua : 1; linea(o, " ", (int64_t)(l->suma * 1000 / (c * NGM_CUADRO))); linea(o, " ", (int64_t)((uint64_t)l->max * 1000 / NGM_CUADRO));
    linea(o, " ", (l16(l->p, l->p->d.perd) - l->pe) & 0xFFFF); linea(o, " ", l32(l->p, l->p->d.puntos)); tx_c(o, '\n');
}
static void compara_foto(struct pru *p, int i, const char *que, struct tx *o)
{
    char f[80]; struct tx t; dzero(&t, sizeof t); tx_pon(&t, "salida/compara_"); tx_num(&t, i); tx_pon(&t, que); tx_pon(&t, ".png"); dcp(f, t.d ? t.d : "", sizeof f); tx_libera(&t);
    uint32_t *px = (uint32_t *)deco_alloc(NG_ANCHO * NG_ALTO * 4), n = 0; if (!px) return;
    for (uint32_t k = 0; k < NG_ANCHO * NG_ALTO; k++) { uint32_t c = p->n->pantalla[k] | 0xFF000000u; if ((c & 0xFFFFFF) < 0x010101u) c = 0xFF010101u; px[k] = c; }
    uint8_t *b = deco_png_hace(px, NG_ANCHO, NG_ALTO, &n); deco_free(px); if (b) { (void)p->es->escribe(p->es->ctx, f, b, n); deco_free(b); } (void)o;
}
static void compara_una(struct pru *a, struct pru *b, const char *nom, int i, char (*na)[32], int nna, char (*nb)[32], int nnb, struct tx *o)
{
    int ka, kb, m; uint8_t (*c)[2], (*c2)[2]; char v[32]; v[0] = 0; tx_pon(o, "partida "); tx_pon(o, nom); tx_c(o, '\n');
    m = lee_partida(b, nom, nb, nnb, &kb, &c, v); (void)lee_partida(a, nom, na, nna, &ka, &c2, 0); if (c2) deco_free(c2);
    if (m < 0 || ka < 0 || kb < 0) { tx_pon(o, m < 0 ? "  falta partida\n" : ka < 0 ? "  falta antes " : "  falta ahora "); if (m >= 0) { tx_pon(o, v); tx_c(o, '\n'); } if (c) deco_free(c); return; }
    struct lado l[2]; dzero(l, sizeof l); l[0].p = a; l[1].p = b; int vis = -1, cam = -1; uint32_t dif = 0, tot = 0; int xy[4] = { 0, 0, 0, 0 };
    if (!empieza(a, ka) || !empieza(b, kb)) { tx_pon(o, "  no empieza\n"); deco_free(c); return; }
    for (int j = 0; j < 2; j++) { l[j].pe = l16(l[j].p, l[j].p->d.perd); ng_mide(l[j].p->n, 1); l[j].p->n->destino = l[j].p->n->pantalla; }
    uint32_t t = 0; for (int q = 0; q <= m && !(l[0].fin && l[1].fin) && b->tope && a->tope; q++) for (int k = 0; k < (q < m ? c[q][1] : 240) && !(l[0].fin && l[1].fin); k++, t++) {
        uint32_t bo = q < m ? c[q][0] : 0; int ambos = !l[0].fin && !l[1].fin; lado_cuadro(&l[0], bo); lado_cuadro(&l[1], bo); if (!ambos) continue;
        int es = 0; for (uint32_t z = 0; z < NG_ANCHO * NG_ALTO && !es; z++) es = a->n->pantalla[z] != b->n->pantalla[z];
        int x0 = (int16_t)l16(a, a->d.act + 8), y0 = (int16_t)l16(a, a->d.act + 12), x1 = (int16_t)l16(b, b->d.act + 8), y1 = (int16_t)l16(b, b->d.act + 12); tot++; dif += (uint32_t)es;
        if (es && vis < 0) { vis = (int)t; if (cam < 0) { compara_foto(a, i, "_antes", o); compara_foto(b, i, "_ahora", o); } }
        if (cam < 0 && (x0 != x1 || y0 != y1 || l[0].fin != l[1].fin)) { cam = (int)t; xy[0] = x0; xy[1] = y0; xy[2] = x1; xy[3] = y1; compara_foto(a, i, "_antes", o); compara_foto(b, i, "_ahora", o); }
    }
    for (int j = 0; j < 2; j++) l[j].p->n->destino = 0;
    lado_dice(o, "  antes ", &l[0]); lado_dice(o, "  ahora ", &l[1]); linea(o, "  imagen ", vis); linea(o, " ", tot ? dif * 100 / tot : 0); tx_c(o, '\n');
    if (cam >= 0) { linea(o, "  camino ", cam); for (int j = 0; j < 4; j++) linea(o, " ", xy[j]); tx_c(o, '\n'); }
    if (vis >= 0 || cam >= 0) linea(o, "  foto ", i), tx_c(o, '\n');
    b->bien += vis < 0 && cam < 0; b->tot++; deco_free(c);
}
static int compara(struct pru *b, const char *solo, char (*nb)[32], int nnb, char (*pru)[32], int np, struct deco_res *r, char *err, uint32_t cap)
{
    const struct deco_es *es = b->es; struct pru *a = (struct pru *)deco_alloc(sizeof *a); char (*na)[32] = (char (*)[32])deco_alloc(MAX_NIV * 32); uint8_t *t = 0; int x = DECO_E_MEMORIA, n; if (!a || !na) goto fin;
    dzero(a, sizeof *a); a->es = es; a->tope = 1; n = es->lee(es->ctx, REF_TXT, &t); if (n < 0) { derr(err, cap, "No hay ninguna versi\303\263n fijada con la que comparar.", "", ""); x = DECO_E_FORMATO; goto fin; }
    int nna = nombres(t, (uint32_t)n, "niveles", na, MAX_NIV); if ((x = arranca(a, REF_NEO, REF_TXT, 0, err, cap)) || (x = arranca(b, NEO_PROY_NEO, "salida/simbolos.txt", 0, err, cap))) goto fin;
    int k = 0; for (int i = 0; i < np && a->tope && b->tope; i++) if (!solo[0] || dig(solo, pru[i])) { compara_una(a, b, pru[i], i, na, nna, nb, nnb, &b->o); k++; if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 10 + 85 * (i + 1) / np); }
    if (!a->tope || !b->tope) tx_pon(&b->o, "cancelado\n");
    x = b->o.err ? DECO_E_MEMORIA : es->escribe(es->ctx, "salida/compara.txt", (const uint8_t *)(b->o.d ? b->o.d : ""), b->o.n) ? DECO_E_ESCRIBE : 0; r->cambios = (uint32_t)b->bien; r->datos = (uint32_t)b->tot; (void)k;
fin:
    if (t) deco_free(t);
    if (na) deco_free(na);
    if (a) { suelta(a); deco_free(a); }
    return x;
}
int neo_prueba(const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap)
{
    static const char Q[] = "vivo\nrobot\n"; if (es->escribe(es->ctx, "salida/prueba.txt", (const uint8_t *)Q, sizeof Q - 1)) { derr(err, cap, "No se puede escribir en la carpeta.", "", ""); return DECO_E_ESCRIBE; }
    int x = neo_proy_monta(es, 0, r, err, cap); if (x) return x;
    struct pru *p = (struct pru *)deco_alloc(sizeof *p); char (*niv)[32] = (char (*)[32])deco_alloc(3 * MAX_NIV * 32), (*pru)[32] = niv + MAX_NIV, (*pid)[32] = pru + MAX_NIV; uint8_t *pt = 0, *q = 0; int pn = 0, nn, np, nq = 0, hace = 0; char solo[32]; solo[0] = 0; uint32_t seg = 600; x = DECO_E_MEMORIA; if (!p || !niv) goto fin2; dzero(p, sizeof *p); p->es = es; p->tope = 1;
    pn = es->lee(es->ctx, "proyecto.txt", &pt); if (pn < 0) { x = DECO_E_FORMATO; goto fin; } nn = nombres(pt, (uint32_t)pn, "niveles", niv, MAX_NIV); np = nombres(pt, (uint32_t)pn, "pruebas", pru, MAX_NIV);
    int k = es->lee(es->ctx, "salida/prueba_que.txt", &q); if (k > 0) { char *t = (char *)deco_alloc((uint32_t)k + 1); if (t) { dmov(t, q, (uint32_t)k); t[k] = 0; for (const char *s = t; *s; ) { char a[16], b[32]; uint32_t i = 0; while (*s && *s != ' ' && *s != '\n') { if (i < 15) a[i++] = *s; s++; } a[i] = 0; while (*s == ' ') s++; i = 0; while (*s && *s != '\n') { if (i < 31) b[i++] = *s; s++; } b[i] = 0; if (*s) s++; if (dig(a, "nivel") && nq < MAX_NIV) dcp(pid[nq++], b, 32); else if (dig(a, "fija")) hace = 1; else if (dig(a, "compara")) { hace = 2; dcp(solo, b, 32); } else if (dig(a, "segundos")) { seg = 0; for (i = 0; b[i] >= '0' && b[i] <= '9'; i++) seg = seg * 10 + (uint32_t)(b[i] - '0'); if (seg < 5) seg = 5; if (seg > 36000) seg = 36000; } } deco_free(t); } }
    if (k >= 0 && q) deco_free(q);
    if (hace) { x = hace == 1 ? fija(es, pt, (uint32_t)pn, err, cap) : compara(p, solo, niv, nn, pru, np, r, err, cap); goto fin; }   /* SOMA_1430_NEOGEO_COMPARA */
    if ((x = arranca(p, NEO_PROY_NEO, "salida/simbolos.txt", NEST, err, cap))) goto fin;
    for (int i = 0; i < np && p->tope; i++) repasa(p, pru[i], niv, nn);
    for (int i = 0; i < nn && p->tope; i++) { int si_ = !nq; for (int j = 0; j < nq; j++) si_ |= dig(pid[j], niv[i]); if (si_) (void)explora(p, i, niv[i], seg * 60); }
    if (!p->tope) tx_pon(&p->o, "cancelado\n");
    x = p->o.err ? DECO_E_MEMORIA : es->escribe(es->ctx, "salida/pruebas.txt", (const uint8_t *)(p->o.d ? p->o.d : ""), p->o.n) ? DECO_E_ESCRIBE : 0; r->cambios = (uint32_t)p->bien; r->datos = (uint32_t)p->tot;
fin:
    if (x == DECO_E_MEMORIA && err && !err[0]) derr(err, cap, "No hay memoria bastante para probar el juego.", "", "");
    if (pt) deco_free(pt);
    suelta(p);
fin2:
    if (p) deco_free(p);
    if (niv) deco_free(niv);
    return x;
}
int neo_proy_hace(int op, const struct deco_es *es, struct deco_res *r, char *err, uint32_t cap) { return op == 6 ? neo_prueba(es, r, err, cap) : neo_proy_monta(es, op == 5, r, err, cap); }
