/* SOMA_1408_NEOGEO_PROYECTO: ver neo_proy.h */
#include "neo_proy.h"
#include "neo_ens.h"
#include "neo_ns.h"
#include "neo_dat.h"
#include "neo_des.h"
#include "neo_plantilla.h"
#include "arc_inflate.h"

#define KB 1024u
#define MB 0x100000u

static int escribe(const struct deco_es *es, struct deco_res *r, const char *ruta, const void *d, uint32_t n, char *err, uint32_t cap)
{
    if (es->escribe(es->ctx, ruta, (const uint8_t *)d, n)) { derr(err, cap, "No se pudo escribir ", ruta, ""); return DECO_E_ESCRIBE; }
    r->archivos++; return 0;
}
static int escribe_tx(const struct deco_es *es, struct deco_res *r, const char *ruta, struct tx *t, char *err, uint32_t cap) { return t->err ? DECO_E_MEMORIA : escribe(es, r, ruta, t->d ? t->d : "", t->n, err, cap); }

/* SOMA_1410_NEOGEO_MOTOR: el motor va en todos (menos en el de ensamblador) y, ademas, lo de la plantilla */
static const uint8_t *desempaqueta(void)                                  /* neo_plantilla.h, en memoria (de deco_alloc) */
{
    uint8_t *o = (uint8_t *)deco_alloc(NEO_PL_TAM); struct ainf *z = (struct ainf *)deco_alloc(sizeof *z); uint32_t u = 0, h = 0; int x = 0;
    if (o && z) { dzero(z, sizeof *z); ainf_ini(z); while (x == 0) { uint32_t a = 0, b = 0; x = ainf_paso(z, NEO_PLZ + u, (uint32_t)sizeof NEO_PLZ - u, 1, o + h, NEO_PL_TAM - h, &a, &b); u += a; h += b; if (!a && !b) break; } }
    if (z) deco_free(z);
    if (o && h != NEO_PL_TAM) { deco_free(o); o = 0; }
    return o;
}
int neo_proy_nuevo(const struct deco_es *es, const char *nombre, const char *plantilla, struct deco_res *r, char *err, uint32_t cap)
{
    dzero(r, sizeof *r); if (cap) err[0] = 0;
    uint8_t *hay = 0; int k = 0; if (!plantilla || !plantilla[0]) plantilla = neo_proy_plantilla(0);
    while (neo_proy_plantilla(k) && !dig(neo_proy_plantilla(k), plantilla)) k++;
    if (!neo_proy_plantilla(k)) { derr(err, cap, "No hay ninguna plantilla ", plantilla, ". Hay plataformas, naves, lucha, puzle, aventura, vacio y ensamblador."); return DECO_E_FORMATO; }
    if (es->lee(es->ctx, "proyecto.txt", &hay) >= 0) { deco_free(hay); derr(err, cap, "Ya hay un proyecto con ese nombre.", "", ""); return DECO_E_ESCRIBE; }
    const uint8_t *t = desempaqueta(); if (!t) { derr(err, cap, "No hay memoria bastante.", "", ""); return DECO_E_MEMORIA; }
    int x = 0, i = 0;
    for (uint32_t o = 0; o < NEO_PL_TAM && !x; i++) {
        static const char M[] = "%NOMBRE%"; const char *ru = (const char *)t + o, *q = ru; o += dl(ru) + 1; uint32_t n = (uint32_t)t[o] | (uint32_t)t[o + 1] << 8 | (uint32_t)t[o + 2] << 16 | (uint32_t)t[o + 3] << 24; const uint8_t *d = t + o + 4; o += 4 + n;
        uint32_t c = 0; while (ru[c] != '/') c++;
        int motor = c == 5 && ru[0] == 'm'; if (motor) { if (k == 3) continue; } else { uint32_t j = 0; while (j < c && plantilla[j] == ru[j]) j++; if (j < c || plantilla[c]) continue; q = ru + c + 1; }
        if (n && d[0] != 0x89 && d[0] != 'R') {                             /* texto: con el nombre puesto */
            struct tx y; dzero(&y, sizeof y);
            for (uint32_t z = 0; z < n; ) { uint32_t j = 0; while (j < 8 && z + j < n && d[z + j] == (uint8_t)M[j]) j++; if (j == 8) { tx_pon(&y, nombre && nombre[0] ? nombre : "Mi juego"); z += 8; } else tx_c(&y, (char)d[z++]); }
            x = escribe_tx(es, r, q, &y, err, cap); tx_libera(&y);
        } else x = escribe(es, r, q, d, n, err, cap);
        if (es->fase) es->fase(es->ctx, DECO_F_GUARDA, (i + 1) * 100 / NEO_PL_N);
    }
    deco_free((void *)(uintptr_t)t); return x;
}

/* ---------------------------------------------------------------- lo que sale */
static void pon32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void tam_(struct tx *t, uint32_t n)
{
    if (n < 10 * KB) { tx_num(t, n); tx_pon(t, n == 1 ? " byte" : " bytes"); }
    else if (n < 10 * MB) { tx_num(t, (n + KB - 1) / KB); tx_pon(t, " KB"); }
    else { tx_num(t, (n + MB - 1) / MB); tx_pon(t, " MB"); }
}
static void renglon(struct tx *t, const char *que, uint32_t usa, uint32_t cabe, uint32_t chip)
{
    uint32_t a = t->n; tx_pon(t, "  "); tx_pon(t, que); while (t->n - a < 30 && !t->err) tx_c(t, ' ');
    tam_(t, usa); tx_pon(t, " de "); tam_(t, cabe); tx_pon(t, " ("); tx_num(t, (int64_t)((uint64_t)usa * 100 / cabe)); tx_pon(t, " %)");
    if (chip) { tx_pon(t, "; en el cartucho, "); tam_(t, chip); }
    tx_c(t, '\n');
}
static void aviso(struct tx *t, int *n, const char *a, const char *b, const char *c) { tx_pon(t, "  - "); tx_pon(t, a); if (b) tx_pon(t, b); if (c) tx_pon(t, c); tx_c(t, '\n'); ++*n; }
static uint32_t be(const uint8_t *p, int n) { uint32_t v = 0; while (n--) v = v << 8 | *p++; return v; }
/* lo que una consola de verdad mira antes de arrancar (el programa, aun en su orden) */
static void revisa(const struct nens_res *n, uint32_t ngh, struct tx *t, int *na)
{
    const uint8_t *p = n->neo + 4096; static const char N[] = "NEO-GEO"; int mal = 0;
    for (int i = 0; i < 7; i++) if (p[0x100 + i] != (uint8_t)N[i]) mal = 1;
    if (mal) { aviso(t, na, "En $100 falta \"NEO-GEO\": la consola no lo reconocer\303\241 como un cartucho.", 0, 0); return; }
    if (be(p + 0x108, 2) != ngh) aviso(t, na, "El n\303\272mero de juego de la cabecera ($108) no es el de proyecto.txt.", 0, 0);
    if (be(p + 0x10A, 4) != n->p) aviso(t, na, "El tama\303\261o del programa de la cabecera ($10A) no es el que tiene: pon P_TAM.", 0, 0);
    if (be(p, 4) != 0x10F300) aviso(t, na, "La pila del primer vector no es la que usa la BIOS ($10F300).", 0, 0);
    static const struct { uint32_t o; const char *q; } E[] = { { 0x122, "USER ($122)" }, { 0x128, "PLAYER_START ($128)" }, { 0x12E, "DEMO_END ($12E)" }, { 0x134, "COIN_SOUND ($134)" } };
    for (int i = 0; i < 4; i++) { uint32_t d = be(p + E[i].o + 2, 4); if (be(p + E[i].o, 2) != 0x4EF9 || (d & 1) || d < 0x100 || d >= 0x300000 || (d >= MB && d < 0x200000)) aviso(t, na, "La entrada ", E[i].q, " no es un salto (jmp) al programa."); }
    uint32_t s = be(p + 0x182, 4);
    if ((s & 1) || s + 16 > n->u_p || s + 16 > MB || be(p + s, 4) != 0x76004A6Du) aviso(t, na, "Sin c\303\263digo de seguridad: en SOMA funciona, pero una consola con su BIOS original no lo arrancar\303\241. Va en datos/seguridad.bin.", 0, 0);
    if (n->u_ram > 0xF300 - 0x400) aviso(t, na, "La memoria est\303\241 casi llena y la pila crece desde el final ($10F300): deja al menos 1 KB.", 0, 0);
    if (!n->u_m) aviso(t, na, "No hay programa de sonido (seccion m): el juego ser\303\241 mudo, y la BIOS original espera respuesta del Z80.", 0, 0);
    if (!n->u_c) aviso(t, na, "No hay gr\303\241ficos en la seccion c.", 0, 0);
}
/* un chip: la ruta (salida/chips/8001-c1.c1) y sus bytes */
static int chip(const struct deco_es *es, struct deco_res *r, uint32_t ngh, const char *tipo, int num, const uint8_t *d, uint32_t n, char *err, uint32_t cap)
{
    struct tx t; dzero(&t, sizeof t); int sp = tipo[0] == 'p' && num > 1;
    tx_pon(&t, "salida/chips/"); tx_hex(&t, ngh, ngh > 0xFFF ? 4 : 3); tx_c(&t, '-'); tx_pon(&t, tipo); tx_num(&t, num); tx_c(&t, '.'); if (sp) tx_c(&t, 's'); tx_pon(&t, tipo); tx_num(&t, num);
    int x = t.err ? DECO_E_MEMORIA : escribe(es, r, t.d, d, n, err, cap); tx_libera(&t); return x;
}
static int chips(const struct deco_es *es, const struct nens_res *n, uint32_t ngh, struct deco_res *r, char *err, uint32_t cap)
{
    const uint8_t *d = n->neo + 4096; int x;
    uint32_t p1 = n->p > MB ? MB : n->p;
    if ((x = chip(es, r, ngh, "p", 1, d, p1, err, cap))) return x;
    if (n->p > p1 && (x = chip(es, r, ngh, "p", 2, d + p1, n->p - p1, err, cap))) return x;
    d += n->p; if ((x = chip(es, r, ngh, "s", 1, d, n->s, err, cap))) return x;
    d += n->s; if ((x = chip(es, r, ngh, "m", 1, d, n->m, err, cap))) return x;
    d += n->m;
    for (int v = 0; v < 2; v++) { uint32_t t = v ? n->v2 : n->v1; int k = v ? 21 : n->v2 ? 11 : 1; for (uint32_t o = 0; o < t; o += 4 * MB, k++) if ((x = chip(es, r, ngh, "v", k, d + o, t - o < 4 * MB ? t - o : 4 * MB, err, cap))) return x; d += t; }
    int k = 1;
    for (uint32_t o = 0; o < n->c; o += 16 * MB, k += 2) {
        uint32_t t = n->c - o < 16 * MB ? n->c - o : 16 * MB; uint8_t *b = (uint8_t *)deco_alloc(t / 2); if (!b) return DECO_E_MEMORIA;
        for (int m = 0; m < 2; m++) { for (uint32_t i = 0; i < t / 2; i++) b[i] = d[o + 2 * i + (uint32_t)m]; if ((x = chip(es, r, ngh, "c", k + m, b, t / 2, err, cap))) { deco_free(b); return x; } }
        deco_free(b);
        if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 70 + (int)((uint64_t)(o + t) * 30 / n->c));
    }
    return 0;
}
int neo_proy_chips(const struct deco_es *es, uint8_t *neo, uint32_t p, uint32_t s, uint32_t m, uint32_t v1, uint32_t v2, uint32_t c, uint32_t ngh, struct deco_res *r, char *err, uint32_t cap)   /* SOMA_1434_NEOGEO_DESMONTADO */
{
    struct nens_res n; dzero(&n, sizeof n); n.neo = neo; n.p = p; n.s = s; n.m = m; n.v1 = v1; n.v2 = v2; n.c = c; return chips(es, &n, ngh, r, err, cap);
}
static int genero(const char *g)
{
    static const char *const G[] = { "accion", "pelea", "deportes", "conduccion", "plataformas", "mahjong", "disparos", "preguntas", "lucha", "puzle" };
    for (int i = 0; i < 10; i++) if (dig(g, G[i])) return i + 1;
    return 0;
}
/* los errores de compilar o de montar: el primero, para ensenarlo, y todos en salida/errores.txt */
static void cuenta_err(const struct deco_es *es, struct deco_res *r, struct tx *q, int nerr, char *err, uint32_t cap)
{
    uint32_t k = 0; char l[300], mas[60], e2[100]; while (q->d[k] && q->d[k] != '\n' && k + 1 < sizeof l) { l[k] = q->d[k]; k++; }
    l[k] = 0; mas[0] = 0;
    if (nerr > 1) { struct tx t; dzero(&t, sizeof t); tx_pon(&t, " (y "); tx_num(&t, nerr - 1); tx_pon(&t, " m\303\241s, en salida/errores.txt)"); dcp(mas, t.d ? t.d : "", sizeof mas); tx_libera(&t); }
    derr(err, cap, l, mas, ""); (void)escribe_tx(es, r, "salida/errores.txt", q, e2, sizeof e2);
}
int neo_proy_monta(const struct deco_es *es, int con_chips, struct deco_res *r, char *err, uint32_t cap)
{
    dzero(r, sizeof *r); if (cap) err[0] = 0;
    uint8_t *pt = 0; int pn = es->lee(es->ctx, "proyecto.txt", &pt);
    if (pn < 0) { derr(err, cap, "En esa carpeta no hay ning\303\272n proyecto (falta proyecto.txt).", "", ""); return DECO_E_FORMATO; }
    char nom[64], aut[64], aut2[8], v[96], prin[96]; uint32_t anio = 0, ngh = 0; int gen = 0;
    if (texto_valor(pt, (uint32_t)pn, "desmontado", v, sizeof v) && (v[0] | 32) == 's') { deco_free(pt); return neo_des_monta(es, con_chips, r, err, cap); }   /* SOMA_1434_NEOGEO_DESMONTADO */
    if (!texto_valor(pt, (uint32_t)pn, "nombre", nom, sizeof nom) || !nom[0]) dcp(nom, "Sin nombre", sizeof nom);
    if (!texto_valor(pt, (uint32_t)pn, "autor", aut, sizeof aut)) aut[0] = 0;
    if (!texto_valor(pt, (uint32_t)pn, "codigo", prin, sizeof prin) || !prin[0]) dcp(prin, "codigo/principal.asm", sizeof prin);
    if (texto_valor(pt, (uint32_t)pn, "anio", v, sizeof v) || texto_valor(pt, (uint32_t)pn, "a\303\261o", v, sizeof v)) for (const char *p = v; *p >= '0' && *p <= '9' && anio < 100000; p++) anio = anio * 10 + (uint32_t)(*p - '0');
    if (texto_valor(pt, (uint32_t)pn, "genero", v, sizeof v)) gen = genero(v);
    int hay = texto_valor(pt, (uint32_t)pn, "numero", v, sizeof v), cif = 0; const char *p = v; if (hay && *p == '$') p++;
    for (; hay && *p; p++, cif++) { int c = *p | 32, h = *p >= '0' && *p <= '9' ? *p - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; if (h < 0) break; ngh = ngh << 4 | (uint32_t)h; }
    int depura = texto_valor(pt, (uint32_t)pn, "depura", aut2, sizeof aut2) && (aut2[0] | 32) == 's';
    if (!hay || !cif || cif > 4 || (*p && *p != ' ')) { deco_free(pt); derr(err, cap, "proyecto.txt: \"numero\" es el n\303\272mero de juego, de una a cuatro cifras (por ejemplo, 8001).", "", ""); return DECO_E_FORMATO; }
    for (const char *q = prin; *q; q++) if (*q == '"' || (*q == '.' && q[1] == '.')) { deco_free(pt); derr(err, cap, "proyecto.txt: \"codigo\" tiene que ser un archivo de la carpeta.", "", ""); return DECO_E_FORMATO; }

    struct nens_res n; const struct nens_def D[] = { { "PROYECTO_NUMERO", (int32_t)ngh }, { "PROYECTO_ANIO", (int32_t)anio } };
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 0);
    struct tx mas; dzero(&mas, sizeof mas); int nmas = 0;
    int x; { uint32_t k = dl(prin); int ns = k > 3 && dig(prin + k - 3, ".ns");
      if (ns) {                                                             /* SOMA_1410_NEOGEO_MOTOR: los personajes y los niveles, a datos */
        struct nson_res *so = (struct nson_res *)deco_alloc(sizeof *so); if (!so) { deco_free(pt); return DECO_E_MEMORIA; }
        x = nson_hace(es, pt, (uint32_t)pn, !con_chips, so); if (x == DECO_E_ENSAMBLA && so->err.d) cuenta_err(es, r, &so->err, so->nerr, err, cap); else if (x) derr(err, cap, x == DECO_E_MEMORIA ? "No hay memoria para preparar el sonido." : "No se pudo escribir el sonido.", "", "");
        if (x) { r->cambios = (uint32_t)so->nerr; nson_libera(so); deco_free(so); deco_free(pt); return x; }
        struct ndat_res q; x = ndat_hace(es, pt, (uint32_t)pn, so, !con_chips, &q); nson_libera(so); deco_free(so); if (x == DECO_E_ENSAMBLA && q.err.d) cuenta_err(es, r, &q.err, q.nerr, err, cap); else if (x) derr(err, cap, x == DECO_E_MEMORIA ? "No hay memoria para preparar los datos." : "No se pudieron escribir los datos.", "", "");
        r->cambios = (uint32_t)q.nerr; if (q.inf.d) tx_pon(&mas, q.inf.d); nmas = q.avisos; ndat_libera(&q); if (x) { deco_free(pt); tx_libera(&mas); return x; }
      }
      deco_free(pt);
      if (ns) {                                                             /* SOMA_1409_NEOSCRIPT: antes, a ensamblador */
        struct ns_res q; x = ns_compila(es, prin, depura, D, 2, &q); int e_ = 0;
        if (x == DECO_E_ENSAMBLA && q.err.d) cuenta_err(es, r, &q.err, q.nerr, err, cap); else if (x == DECO_E_MEMORIA) derr(err, cap, "No hay memoria para compilar.", "", "");
        else if (!x) { e_ = escribe_tx(es, r, "salida/generado.asm", &q.sal, err, cap); if (!e_) e_ = escribe_tx(es, r, "salida/indice.txt", &q.idx, err, cap); if (!e_) e_ = escribe_tx(es, r, "salida/variables.txt", &q.var, err, cap); }
        r->cambios = (uint32_t)q.nerr; ns_libera(&q); if (x || e_) { tx_libera(&mas); return x ? x : e_; }
        dcp(prin, "salida/generado.asm", sizeof prin); if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 5);
    } }
    x = nens_monta(es, prin, D, 2, &n);
    if (x) {
        if (x == DECO_E_ENSAMBLA && n.err.d) {
            cuenta_err(es, r, &n.err, n.nerr, err, cap);
        } else if (x == DECO_E_MEMORIA) derr(err, cap, "No hay memoria para montar un cartucho tan grande.", "", "");
        r->cambios = (uint32_t)n.nerr; nens_libera(&n); tx_libera(&mas); return x;
    }
    /* el informe */
    struct tx t, a; dzero(&t, sizeof t); dzero(&a, sizeof a); int na = 0;
    revisa(&n, ngh, &a, &na); if (mas.d) tx_pon(&a, mas.d); na += nmas; tx_libera(&mas);
    tx_pon(&t, nom); tx_pon(&t, "\n\nLo que ocupa\n");
    renglon(&t, "Programa, el mega fijo", n.u_p, MB, n.p);
    for (int i = 0; i < n.bancos; i++) { char q[] = "Programa, banco 0"; q[16] = (char)('0' + i); renglon(&t, q, n.u_banco[i], MB, 0); }
    renglon(&t, "Memoria de trabajo", n.u_ram, 0xF300, 0);
    renglon(&t, "Sprites (C)", n.u_c, 128 * MB, n.c); renglon(&t, "Capa fija (S)", n.u_s, 512 * KB, n.s);
    renglon(&t, "Programa del sonido (M)", n.u_m, 4 * MB, n.m); renglon(&t, "Memoria del Z80", n.u_ramz, 2 * KB, 0);
    if (n.v1) renglon(&t, "Voces (V1)", n.u_v1, 16 * MB, n.v1);
    if (n.v2) renglon(&t, "Voces (V2)", n.u_v2, 16 * MB, n.v2);
    tx_pon(&t, "\nEl cartucho mide "); tam_(&t, n.tam - 4096); tx_pon(&t, " ("); tx_num(&t, (int64_t)((uint64_t)(n.tam - 4096) * 8 / MB)); tx_pon(&t, " megas, como los contaba la consola).\n");
    tx_num(&t, n.instrucciones); tx_pon(&t, " instrucciones, "); tx_num(&t, n.lineas); tx_pon(&t, " l\303\255neas y "); tx_num(&t, n.simbolos); tx_pon(&t, " nombres.\n\nAvisos\n");
    if (na) tx_pon(&t, a.d ? a.d : ""); else tx_pon(&t, "  Ninguno.\n");
    /* la cabecera del .neo */
    uint8_t *h = n.neo; h[0] = 'N'; h[1] = 'E'; h[2] = 'O'; h[3] = 1;
    const uint32_t T[] = { n.p, n.s, n.m, n.v1, n.v2, n.c, anio, (uint32_t)gen, 0, ngh }; for (int i = 0; i < 10; i++) pon32(h + 4 + i * 4, T[i]);
    for (uint32_t i = 0, k = 0; nom[i] && k < 32; i++) { uint8_t c = (uint8_t)nom[i]; if (c < 0x80) h[44 + k++] = c; else if (c >= 0xC0) h[44 + k++] = '?'; }
    for (uint32_t i = 0, k = 0; aut[i] && k < 16; i++) { uint8_t c = (uint8_t)aut[i]; if (c < 0x80) h[77 + k++] = c; else if (c >= 0xC0) h[77 + k++] = '?'; }
    for (uint8_t *q = h + 4096, *f = q + n.p; q < f; q += 2) { uint8_t c = q[0]; q[0] = q[1]; q[1] = c; }     /* el orden de los .neo */
    r->instrucciones = n.instrucciones; r->rom_tam = n.tam; r->cambios = (uint32_t)na;
    r->bytes = n.u_p + n.u_c + n.u_s + n.u_m + n.u_v1 + n.u_v2; for (int i = 0; i < NENS_BANCOS; i++) r->bytes += n.u_banco[i];
    dcp(r->rom_nombre, NEO_PROY_NEO, sizeof r->rom_nombre);
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 60);
    x = escribe(es, r, NEO_PROY_NEO, n.neo, n.tam, err, cap);
    if (!x) x = escribe_tx(es, r, "salida/informe.txt", &t, err, cap);
    if (!x) x = escribe_tx(es, r, "salida/simbolos.txt", &n.sim, err, cap);
    if (!x) x = escribe_tx(es, r, "salida/lineas.txt", &n.lin, err, cap);
    if (!x) x = escribe_tx(es, r, "salida/listado.txt", &n.lis, err, cap);   /* SOMA_1426_NEOGEO_PASOS */
    if (!x && con_chips) x = chips(es, &n, ngh, r, err, cap);
    if (x == DECO_E_MEMORIA && !err[0]) derr(err, cap, "No hay memoria bastante.", "", "");
    if (es->fase) es->fase(es->ctx, DECO_F_MONTA, 100);
    tx_libera(&t); tx_libera(&a); nens_libera(&n);
    return x;
}
