/* SOMA_1434_NEOGEO_DESMONTADO: un juego de Neo Geo desmontado por el Deconstructor (deco_ng.c), como proyecto del estudio. La carpeta es la suya
 * (mapa.txt, codigo/p_XX.asm, tiles/...) con un proyecto.txt que dice "desmontado: si". Se monta con el ensamblador del Deconstructor (deco.c), que
 * avisa de cada instruccion y de cada nombre (deco_mira), y de ahi salen los mismos archivos que con un proyecto normal:
 *   salida/juego.neo      el cartucho;  salida/chips, al exportar
 *   salida/lineas.txt     de que linea sale cada instruccion;  listado.txt, como esta escrita
 *   salida/simbolos.txt   las rutinas (a donde va algun bsr o jsr, y las que tienen un nombre puesto a mano) y las variables
 *   salida/variables.txt  las direcciones de la RAM que nombra el programa: "v ram_100234 u16", con el tamano con el que mas se usa
 *   salida/informe.txt    lo que ocupa cada ROM
 * salida/cambiado.txt (lo escribe el estudio, y vale una vez): los archivos que han cambiado desde el ultimo montaje. Los dibujos y las muestras que no
 * estan en la lista salen del cartucho anterior: en un juego de cien megas, eso es la diferencia entre un momento y un rato.
 * Puro, como neo_proy.c; en x86_64 corre en decosvc (ring 3). Prueba: tests/test_ng_1434.c */
#include "neo_des.h"
#include "ng.h"

#define RAM0   0x100000u
#define RAMF   0x10F300u                                                  /* desde aqui, de la BIOS */
#define VAR_N  (RAMF - RAM0)
#define NOM_N  8192u
struct nomb { uint32_t v; char n[44]; };
struct des {
    const struct deco_es *es; struct deco_es mio;
    struct tx lin, lis; uint32_t instr;
    uint8_t *llama;                                                       /* bits: a donde va algun bsr, jsr o jmp de la cabecera ($000000-$2FFFFF, de dos en dos) */
    uint16_t (*uso)[3];                                                   /* de cada byte de la RAM: cuantas veces se nombra con .b, .w y .l */
    struct nomb *nom; uint32_t nnom;                                      /* los nombres puestos a mano, de rutinas y de variables */
    uint8_t *camb; int camb_n, hay_antes; uint32_t copiados;
};
static uint32_t b32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int hexd(int c) { c |= 32; return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static void marca(struct des *d, uint32_t a) { if (a < 0x300000u && !(a & 1)) d->llama[a >> 4] |= (uint8_t)(1u << (a >> 1 & 7)); }

/* ---------------------------------------------------------------- lo que avisa el ensamblador */
static void m_instr(void *ctx, const char *arch, uint32_t lin, uint32_t pc, const char *txt, const uint8_t *o, int n)
{
    struct des *d = (struct des *)ctx; d->instr++;
    tx_pon(&d->lin, "p "); tx_hex(&d->lin, pc, 6); tx_c(&d->lin, ' '); tx_pon(&d->lin, arch); tx_c(&d->lin, ':'); tx_num(&d->lin, lin); tx_c(&d->lin, '\n');
    tx_hex(&d->lis, pc, 6); tx_c(&d->lis, ' ');
    uint32_t k = 0; while (txt[k] && k < 72) k++;
    while (k && (txt[k - 1] == ' ' || txt[k - 1] == '\t')) k--;
    for (uint32_t i = 0; i < k; i++) tx_c(&d->lis, txt[i]);
    tx_c(&d->lis, '\n');
    uint32_t w = (uint32_t)o[0] << 8 | o[1];
    if ((w == 0x4EB9 || (w == 0x4EF9 && pc < 0x200)) && n >= 6) marca(d, b32(o + 2) & 0xFFFFFFu);
    else if (w == 0x4EB8 && n >= 4) marca(d, (uint32_t)(int32_t)(int16_t)((uint32_t)o[2] << 8 | o[3]) & 0xFFFFFFu);
    else if (w == 0x4EBA && n >= 4) marca(d, (pc + 2 + (uint32_t)(int32_t)(int16_t)((uint32_t)o[2] << 8 | o[3])) & 0xFFFFFFu);
    else if ((w >> 8) == 0x61) marca(d, (pc + 2 + (uint32_t)((w & 0xFF) ? (int32_t)(int8_t)(w & 0xFF) : n >= 4 ? (int32_t)(int16_t)((uint32_t)o[2] << 8 | o[3]) : 0)) & 0xFFFFFFu);
    /* la RAM que nombra: "($00101866).l", con el tamano del mnemonico (lea, pea y movem no dicen lo que hay) */
    const char *p = txt; while (*p && *p != ' ' && *p != '\t') p++;
    int t = p - txt > 2 && p[-2] == '.' ? (p[-1] | 32) == 'b' ? 0 : (p[-1] | 32) == 'w' ? 1 : (p[-1] | 32) == 'l' ? 2 : -1 : txt[0] == 't' || txt[0] == 'n' || txt[0] == 's' || txt[0] == 'b' ? 0 : -1;
    if ((txt[0] == 'm' && txt[1] == 'o' && txt[4] == 'm') || (txt[0] == 'l' && txt[1] == 'e')) t = -1;
    for (; *p; p++) if (*p == '(' && p[1] == '$') {
        uint32_t v = 0; const char *q = p + 2; while (hexd(*q) >= 0) v = v << 4 | (uint32_t)hexd(*q++);
        if (*q == ')' && v >= RAM0 && v < RAMF) { uint16_t *u = d->uso[v - RAM0]; if (t >= 0) { if (u[t] < 65535) u[t]++; } else if (!u[0] && !u[1] && !u[2]) u[1] = 1; }
    }
}
/* un nombre: una etiqueta del 68000 o un "vidas equ $100234". Las del Deconstructor son L_ y su direccion: no dicen nada */
static void m_nombre(void *ctx, const char *n, uint32_t v)
{
    struct des *d = (struct des *)ctx; if (n[0] == 'L' && n[1] == '_') { uint32_t k = 2, h = 0; while (hexd(n[k]) >= 0) h = h << 4 | (uint32_t)hexd(n[k++]); if (k == 8 && !n[8] && h == v) return; }
    if (d->nnom < NOM_N && (v < 0x300000u)) { struct nomb *q = &d->nom[d->nnom++]; q->v = v; dcp(q->n, n, sizeof q->n); }
}
/* esos bytes son los del cartucho anterior? (ese archivo no ha cambiado) 1: ya estan en o */
static int m_ya(void *ctx, const char *ruta, uint32_t off, uint8_t *o, uint32_t n)
{
    struct des *d = (struct des *)ctx; if (!d->hay_antes) return 0;
    uint32_t L = dl(ruta); for (int i = 0; i + (int)L <= d->camb_n; i++) if (!i || d->camb[i - 1] == '\n') { uint32_t k = 0; while (k < L && d->camb[(uint32_t)i + k] == (uint8_t)ruta[k]) k++; if (k == L && ((uint32_t)i + L == (uint32_t)d->camb_n || d->camb[(uint32_t)i + L] == '\n')) return 0; }
    uint32_t tot = 0; if (d->es->trozo(d->es->ctx, NEO_PROY_NEO, off, o, n, &tot) != (int)n) { d->hay_antes = 0; return 0; }
    d->copiados += n; return 1;
}
static int e_escribe(void *ctx, const char *r, const uint8_t *b, uint32_t n) { struct des *d = (struct des *)ctx; if (dig(r, "reconstruida.neo")) r = NEO_PROY_NEO; return d->es->escribe(d->es->ctx, r, b, n); }
static int e_lee(void *ctx, const char *r, uint8_t **o) { struct des *d = (struct des *)ctx; if (dig(r, "original.bin") || (d->hay_antes && dig(r, "juego.txt"))) return -1; return d->es->lee(d->es->ctx, r, o); }   /* sin el parche IPS: eso, en el Deconstructor */
static void e_fase(void *ctx, int f, int p) { struct des *d = (struct des *)ctx; if (d->es->fase) d->es->fase(d->es->ctx, f, p * 9 / 10); }
static int e_cancela(void *ctx) { struct des *d = (struct des *)ctx; return d->es->cancela ? d->es->cancela(d->es->ctx) : 0; }

/* ---------------------------------------------------------------- lo que sale */
static int manda(struct des *d, struct deco_res *r, const char *ruta, struct tx *t, char *err, uint32_t cap)
{
    if (t->err) return DECO_E_MEMORIA;
    if (d->es->escribe(d->es->ctx, ruta, (const uint8_t *)(t->d ? t->d : ""), t->n)) { derr(err, cap, "No se pudo escribir ", ruta, ""); return DECO_E_ESCRIBE; }
    r->archivos++; return 0;
}
static const char *nombre_en(const struct des *d, uint32_t v) { uint32_t a = 0, b = d->nnom; while (a < b) { uint32_t m = (a + b) >> 1; if (d->nom[m].v < v) a = m + 1; else b = m; } return a < d->nnom && d->nom[a].v == v ? d->nom[a].n : 0; }
static void hace_simbolos(struct des *d, struct tx *s, struct tx *v)
{
    for (uint32_t h = d->nnom / 2; h; h = h == 2 ? 1 : h * 5 / 11) for (uint32_t i = h; i < d->nnom; i++) { struct nomb q = d->nom[i]; uint32_t j = i; while (j >= h && d->nom[j - h].v > q.v) { d->nom[j] = d->nom[j - h]; j -= h; } d->nom[j] = q; }
    for (uint32_t a = 0x100; a < 0x300000u; a += 2) {
        if (a == 0x100000u) a = 0x200000u;
        const char *n = 0; int ll = d->llama[a >> 4] >> (a >> 1 & 7) & 1; if (!ll && !(a & 15) && !d->nnom && !d->llama[a >> 4]) { a += 14; continue; }
        if (d->nnom) n = nombre_en(d, a);
        if (!ll && !n) continue;
        tx_hex(s, a, 8); tx_pon(s, " p  "); if (n) tx_pon(s, n); else { tx_pon(s, "L_"); tx_hex(s, a, 6); }
        tx_c(s, '\n');
    }
    static const char *const T[] = { "u8", "u16", "u32" };
    for (uint32_t i = 0; i < VAR_N; i++) {
        const uint16_t *u = d->uso[i]; const char *n = nombre_en(d, RAM0 + i); if (!u[0] && !u[1] && !u[2] && !n) continue;
        int t = u[1] >= u[0] ? 1 : 0; if (u[2] > u[t]) t = 2;
        if (!u[0] && !u[1] && !u[2]) t = 1;
        if (i & 1) t = 0;                                                /* en una direccion impar solo cabe un byte */
        tx_hex(s, RAM0 + i, 8); tx_pon(s, " ram "); tx_pon(v, "v "); struct tx *z[2] = { s, v }; for (int k = 0; k < 2; k++) if (n) tx_pon(z[k], n); else { tx_pon(z[k], "ram_"); tx_hex(z[k], RAM0 + i, 6); }
        tx_c(s, '\n'); tx_c(v, ' '); tx_pon(v, T[t]); tx_c(v, '\n');
    }
}
static void kbytes(struct tx *t, uint32_t n) { if (n < 1024) { tx_num(t, n); tx_pon(t, " bytes"); } else { tx_num(t, (n + 1023) / 1024); tx_pon(t, " KB"); } }
int neo_des_monta(const struct deco_es *es, int con_chips, struct deco_res *r, char *err, uint32_t cap)
{
    struct des D, *d = &D; dzero(d, sizeof D); d->es = es; int x = DECO_E_MEMORIA; struct tx s, v, t; dzero(&s, sizeof s); dzero(&v, sizeof v); dzero(&t, sizeof t); uint8_t *neo = 0;
    d->mio.ctx = d; d->mio.escribe = e_escribe; d->mio.lee = e_lee; d->mio.fase = e_fase; d->mio.cancela = e_cancela;
    d->llama = (uint8_t *)deco_alloc(0x300000u >> 4); d->uso = (uint16_t (*)[3])deco_alloc(VAR_N * 6u); d->nom = (struct nomb *)deco_alloc(NOM_N * (uint32_t)sizeof *d->nom);
    if (!d->llama || !d->uso || !d->nom) goto fin;
    dzero(d->llama, 0x300000u >> 4); dzero(d->uso, VAR_N * 6u);
    /* lo que ha cambiado: la primera linea dice "solo"; si no, todo. Se gasta al leerlo */
    d->camb_n = es->lee(es->ctx, "salida/cambiado.txt", &d->camb); if (d->camb_n < 0) { d->camb = 0; d->camb_n = 0; }
    d->hay_antes = !con_chips && es->trozo && d->camb_n >= 5 && d->camb[0] == 's' && d->camb[1] == 'o' && d->camb[2] == 'l' && d->camb[3] == 'o' && d->camb[4] == '\n';
    if (d->camb_n) (void)es->escribe(es->ctx, "salida/cambiado.txt", (const uint8_t *)"todo\n", 5);
    if (d->hay_antes) {                                                  /* el de antes tiene que medir lo mismo que dice mapa.txt */
        uint8_t *mp = 0, c[4]; char q[24]; int mn = es->lee(es->ctx, "mapa.txt", &mp); uint32_t tam = 0, tot = 0;
        if (mn > 0 && texto_valor(mp, (uint32_t)mn, "rom", q, sizeof q)) for (const char *p = q; *p >= '0' && *p <= '9'; p++) tam = tam * 10 + (uint32_t)(*p - '0');
        if (mp && mn >= 0) deco_free(mp);
        if (es->trozo(es->ctx, NEO_PROY_NEO, 0, c, 4, &tot) != 4 || tot != tam || c[0] != 'N') d->hay_antes = 0;
    }
    { const struct deco_mira M = { d, m_instr, m_nombre, m_ya }; deco_mira = &M; x = deco_rehace(&d->mio, r, err, cap); deco_mira = 0; }
    if (x) {                                                              /* "codigo/p_00.asm, linea 12: ..." tambien en salida/errores.txt */
        tx_pon(&t, err); tx_c(&t, '\n'); if (!t.err && err && err[0]) (void)es->escribe(es->ctx, "salida/errores.txt", (const uint8_t *)t.d, t.n);
        r->cambios = 1; goto fin;
    }
    r->instrucciones = d->instr; dcp(r->rom_nombre, NEO_PROY_NEO, sizeof r->rom_nombre); neo = r->rom_hecha; r->cambios = 0;
    hace_simbolos(d, &s, &v);
    struct ng_neo h; dzero(&h, sizeof h); if (!neo || ng_neo_cabecera(neo, r->rom_tam, &h)) { derr(err, cap, "La cabecera del .neo (codigo/cabecera.asm) no vale.", "", ""); x = DECO_E_FORMATO; goto fin; }
    static const char *const Q[] = { "Programa (P)", "Capa fija (S)", "Programa del sonido (M)", "Voces (V1)", "Voces (V2)", "Sprites (C)" }; const uint32_t T[] = { h.p, h.s, h.m, h.v1, h.v2, h.c };
    tx_pon(&t, "Un juego desmontado\n\nLo que ocupa\n"); for (int i = 0; i < 6; i++) if (T[i]) { uint32_t a = t.n; tx_pon(&t, "  "); tx_pon(&t, Q[i]); while (t.n - a < 30 && !t.err) tx_c(&t, ' '); kbytes(&t, T[i]); tx_c(&t, '\n'); }
    tx_c(&t, '\n'); tx_num(&t, d->instr); tx_pon(&t, " instrucciones del 68000 le\303\255das como tales; lo dem\303\241s del programa va como datos.\n");
    if (!d->copiados) tx_pon(&t, r->identica ? "Es igual, byte a byte, que el original.\n" : "No es igual que el original: lleva tus cambios.\n");
    if (d->copiados) { tx_pon(&t, "Del montaje anterior se han aprovechado "); kbytes(&t, d->copiados); tx_pon(&t, " de dibujos y voces que no hab\303\255an cambiado.\n"); }
    if ((x = manda(d, r, "salida/informe.txt", &t, err, cap)) || (x = manda(d, r, "salida/simbolos.txt", &s, err, cap)) || (x = manda(d, r, "salida/variables.txt", &v, err, cap)) || (x = manda(d, r, "salida/lineas.txt", &d->lin, err, cap)) || (x = manda(d, r, "salida/listado.txt", &d->lis, err, cap))) goto fin;
    if (con_chips) x = neo_proy_chips(es, neo, h.p, h.s, h.m, h.v1, h.v2, h.c, h.ngh, r, err, cap);
fin:
    if (x == DECO_E_MEMORIA && err && cap && !err[0]) derr(err, cap, "No hay memoria bastante para montarlo.", "", "");
    if (es->fase && !x) es->fase(es->ctx, DECO_F_MONTA, 100);
    tx_libera(&s); tx_libera(&v); tx_libera(&t); tx_libera(&d->lin); tx_libera(&d->lis); if (d->camb) deco_free(d->camb);
    if (d->llama) deco_free(d->llama);
    if (d->uso) deco_free(d->uso);
    if (d->nom) deco_free(d->nom);
    return x;
}
