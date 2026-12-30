/* SOMA_833_WASM: WebAssembly en el motor JavaScript del navegador.
 *
 * Un interprete del formato binario de WebAssembly 1.0 (MVP) mas lo que los compiladores de hoy generan por defecto: varios valores
 * de vuelta (multi-value), extension de signo, conversion saturada (0xFC 0-7), memoria en bloque (memory.copy/fill/init, data.drop),
 * globales mutables importadas y tablas de funciones. No hay hilos ni SIMD relajado: un modulo que los use no compila
 * (CompileError) y la pagina puede caer a su version en JavaScript, como en un navegador sin ellos.
 * SOMA_839_WASM_SIMD: SIMD fijo (v128, las 236 ordenes 0xFD), en simd(); la mitad alta de cada valor va en x->hi.
 * SOMA_838_WASM_EXCEPCIONES: excepciones (seccion de etiquetas, try/catch/catch_all/delegate/rethrow/throw de la propuesta
 * antigua, la que emiten clang y Emscripten con -fwasm-exceptions, y try_table/throw_ref con exnref de la nueva). Una funcion con
 * try se ejecuta bajo un jtry propio (wcall); atrapa() busca de dentro afuera en las etiquetas de esa funcion. Las trampas no se
 * atrapan; las excepciones de JS si, con catch_all. En JS: WebAssembly.Tag y WebAssembly.Exception.
 *
 * Todo se comprueba al ejecutar: pila de valores, etiquetas, locales, globales, indices de funcion y de tabla, tipos de
 * call_indirect y cada acceso a memoria. Un modulo mal hecho acaba en una trampa (RuntimeError), nunca fuera de sus datos. Los
 * flotantes van por web_f64.c (el motor no usa la FPU). Cada salto hacia atras y cada llamada cuentan como un paso del script
 * (JS_STEP): un bucle sin fin se corta igual que en JavaScript.
 *
 * Lado JS: __wasm (nativo) y WebAssembly, definido en web_js_prelude.h encima de el. */
#include "web_js_i.h"

#define ARG(i) ((i) < argc ? args[i] : jundef())
#define WA_PAGE 65536u
#define WA_MAX_PAGES 1024u                 /* 64 MiB de memoria lineal como mucho (y lo que deje el tope del script) */
#define WA_STACK (256u << 10)              /* ranuras de 8 bytes de la pila de valores (2 MiB) */
#define WA_LABELS (64u << 10)
#define WA_DEPTH 400                       /* llamadas anidadas */
#define WA_MAX_FUNCS 200000u
#define WA_MAX_TYPES 100000u
#define WA_MAX_PARAMS 1000u
#define WA_MAX_LOCALS 50000u
#define WA_MAX_TABLE 10000000u

enum { T_I32 = 0x7F, T_I64 = 0x7E, T_F32 = 0x7D, T_F64 = 0x7C, T_V128 = 0x7B, T_FUNCREF = 0x70, T_EXTERNREF = 0x6F, T_EXNREF = 0x69 };   /* SOMA_838: exnref */
enum { K_FUNC = 0, K_TABLE, K_MEM, K_GLOBAL, K_TAG };   /* SOMA_838_WASM_EXCEPCIONES: K_TAG */
#define REF_NULL 0xFFFFFFFFu

struct wtype { uint32_t np, nr; uint8_t *p, *r; };
struct wctl { uint32_t pc, else_pc, end_pc; int32_t delegate; uint32_t cat0, ncat, catu; };   /* pc = byte de la orden block/loop/if/try;
                                                           * SOMA_838: un try tiene sus catch en f->cat[cat0..cat0+ncat) o delegate >= 0 */
/* SOMA_838_WASM_EXCEPCIONES: una clausula. try (el de siempre): k 0 catch tag, 1 catch_all; pc = donde empieza su cuerpo.
 * try_table (exnref): k 0 catch, 1 catch_ref, 2 catch_all, 3 catch_all_ref; pc = la etiqueta a la que salta. */
struct wcatch { uint8_t k; uint32_t tag, pc, sig; };   /* SOMA_838: sig = la siguiente clausula del mismo try (los catch de un try
                                                           * se intercalan con los de los try que hay dentro de sus catch) */
struct wfunc { uint32_t type; uint32_t code, end; uint32_t nloc; uint8_t *loct; struct wctl *ctl; uint32_t nctl; int ready; struct wcatch *cat; uint32_t ncat; int con_try; };
struct wimp { char *mod, *name; uint8_t kind; uint32_t type; uint32_t min, max; uint8_t has_max, gt, gmut, reft, shared; };
struct wexp { char *name; uint8_t kind; uint32_t idx; };
struct wglobd { uint8_t t, mut; uint8_t init_kind; uint64_t init, inith; };   /* init_kind 0 constante, 1 global.get init, 2 ref.func init */
struct welem { int mode; uint32_t table; uint8_t off_kind; uint64_t off; uint32_t n; uint32_t *f; };   /* mode 0 activo, 1 pasivo, 2 declarativo */
struct wdata { int active; uint32_t mem; uint8_t off_kind; uint64_t off; uint32_t pos, len; };
struct wmod {
    uint8_t *b; uint32_t len;
    struct wtype *types; uint32_t ntypes;
    struct wimp *imps; uint32_t nimps;
    struct wfunc *funcs; uint32_t nfuncs, nfimp;            /* las importadas primero */
    uint32_t nglobimp, ntabimp, nmemimp;
    struct wglobd *globs; uint32_t nglobs;                 /* solo las definidas */
    int has_table; uint32_t tmin, tmax; uint8_t thas_max;
    int has_mem; uint32_t mmin, mmax; uint8_t mhas_max, mshared;
    struct wexp *exps; uint32_t nexps;
    int has_start; uint32_t start;
    uint32_t *tagt; uint32_t ntags, ntagimp;                 /* SOMA_838: tipo de cada etiqueta de excepcion (importadas primero) */
    struct welem *elems; uint32_t nelems;
    struct wdata *datas; uint32_t ndatas; int has_datacount; uint32_t datacount;
};
struct wmem { jobj *buf; uint32_t pages, max; jv h; struct wshared *blk; };   /* SOMA_841: blk = memoria compartida (SharedArrayBuffer) */
struct winst;
struct wref { struct winst *in; uint32_t f; };            /* in == 0: nulo */
struct wtab { struct wref *e; uint32_t n, max; jv h; };
struct wglob { uint8_t t, mut; uint64_t v, vh; jv h; };   /* SOMA_839: vh = mitad alta de un v128 */
struct wtagobj { struct wtype t; jv h; };                 /* SOMA_838: una etiqueta (su identidad: la comparten quien la importa) */
struct wexc { struct wtagobj *tag; uint32_t n; uint64_t *v, *vh; };   /* SOMA_839: vh = mitades altas (v128) */   /* SOMA_838: una excepcion de wasm (y WebAssembly.Exception) */
struct winst {
    struct wmod *m; struct wmem *mem; struct wtab *tab; struct wglob **g; jv *impf; uint8_t *ddrop, *edrop;
    struct wref *fref;                                     /* por funcion: quien la ejecuta (las importadas de otro modulo wasm) */
    jv *fwrap;                                             /* la funcion de JS de cada funcion (la misma cada vez) */
    struct wex *ex; jv self;
    struct wtagobj **tags;                                 /* SOMA_838 */
};

/* ------------------------------------------------------------ errores */
/* CompileError, LinkError y RuntimeError son clases del prelude: las deja en __wasm (setErrors) */
static void wthrow(struct jrt *rt, int k, const char *msg) __attribute__((noreturn));
static void wthrow(struct jrt *rt, int k, const char *msg)
{
    static const char *const K[3] = { "__e0", "__e1", "__e2" };
    jv w = js_get_c(rt, jobjv(rt->global), "__wasm");
    jv c = w.t == JT_OBJ ? js_get_c(rt, w, K[k]) : jundef();
    if (js_is_callable(c)) { jv a = jstrv(js_str_cstr(rt, msg)); js_throw(rt, js_construct(rt, c, &a, 1, 0)); }
    js_throw_err(rt, k == 2 ? E_ERROR : E_TYPE, "%s", msg);
}
#define CERR(rt, m) wthrow(rt, 0, m)
#if defined(WEB_HOST_TEST)
uint32_t g_wa_fuel; static uint32_t s_wa_gasto;                          /* solo pruebas: corta antes los bucles largos */
#define FUEL(rt) do { if (g_wa_fuel && ++s_wa_gasto > g_wa_fuel) { s_wa_gasto = 0; wthrow(rt, 2, "WebAssembly: combustible de la prueba agotado"); } } while (0)
#else
#define FUEL(rt) ((void)0)
#endif
#define LERR(rt, m) wthrow(rt, 1, m)
#define TRAP(rt, m) wthrow(rt, 2, m)

/* ------------------------------------------------------------ lectura del binario */
struct rd { struct jrt *rt; const uint8_t *b; uint32_t p, end; };
static uint8_t rb(struct rd *r) { if (r->p >= r->end) CERR(r->rt, "WebAssembly: el modulo se acaba antes de tiempo"); return r->b[r->p++]; }
static uint32_t ru32(struct rd *r)
{
    uint32_t v = 0; int sh = 0;
    for (;;) { uint8_t c = rb(r); if (sh == 28 && (c & 0xF0)) CERR(r->rt, "WebAssembly: entero LEB128 demasiado largo"); v |= (uint32_t)(c & 0x7F) << sh; if (!(c & 0x80)) break; sh += 7; }
    return v;
}
static int64_t rs64(struct rd *r, int bits)
{
    int64_t v = 0; int sh = 0; uint8_t c;
    do { c = rb(r); if (sh >= 63 && sh > bits) CERR(r->rt, "WebAssembly: entero LEB128 demasiado largo"); if (sh < 64) v |= (int64_t)((uint64_t)(c & 0x7F) << sh); sh += 7; } while (c & 0x80);
    if (sh < 64 && (c & 0x40)) v |= (int64_t)(~0ull << sh);
    return v;
}
static char *rname(struct rd *r)
{
    uint32_t n = ru32(r); if (n > r->end - r->p) CERR(r->rt, "WebAssembly: nombre fuera del modulo");
    char *s = (char *)js_alloc_atomic(r->rt, n + 1); memcpy(s, r->b + r->p, n); s[n] = 0; r->p += n; return s;
}
static uint8_t rvalt(struct rd *r)
{
    uint8_t t = rb(r);
    if (t != T_V128 && t != T_I32 && t != T_I64 && t != T_F32 && t != T_F64 && t != T_FUNCREF && t != T_EXTERNREF && t != T_EXNREF) CERR(r->rt, "WebAssembly: tipo de valor desconocido");
    return t;
}
static void rlimits2(struct rd *r, uint32_t *mn, uint32_t *mx, uint8_t *hm, uint8_t *sh)
{
    uint8_t f = rb(r);
    if (f > 3 || (f & 2 && !sh)) CERR(r->rt, "WebAssembly: limites no validos");
    if (f == 2) CERR(r->rt, "WebAssembly: una memoria compartida necesita maximo");   /* SOMA_841_HILOS */
    if (sh) *sh = (uint8_t)(f >> 1);
    *mn = ru32(r); *hm = f & 1; *mx = *hm ? ru32(r) : 0;
    if (*hm && *mx < *mn) CERR(r->rt, "WebAssembly: maximo menor que el minimo");
}
static void rlimits(struct rd *r, uint32_t *mn, uint32_t *mx, uint8_t *hm) { rlimits2(r, mn, mx, hm, 0); }
/* expresion constante: i32/i64/f32/f64.const, global.get, ref.null, ref.func; acaba en end */
static void rconst2(struct rd *r, uint8_t *kind, uint64_t *v, uint64_t *vh)
{
    uint8_t op = rb(r); if (vh) *vh = 0;
    switch (op) {
    case 0x41: *kind = 0; *v = (uint64_t)(uint32_t)(int32_t)rs64(r, 32); break;
    case 0x42: *kind = 0; *v = (uint64_t)rs64(r, 64); break;
    case 0x43: { if (r->end - r->p < 4) CERR(r->rt, "WebAssembly: constante cortada"); uint32_t x; memcpy(&x, r->b + r->p, 4); r->p += 4; *kind = 0; *v = x; break; }
    case 0x44: { if (r->end - r->p < 8) CERR(r->rt, "WebAssembly: constante cortada"); uint64_t x; memcpy(&x, r->b + r->p, 8); r->p += 8; *kind = 0; *v = x; break; }
    case 0x23: *kind = 1; *v = ru32(r); break;
    case 0xD0: (void)rb(r); *kind = 0; *v = REF_NULL; break;
    case 0xD2: *kind = 2; *v = ru32(r); break;
    case 0xFD: {                                                    /* SOMA_839: v128.const */
        if (ru32(r) != 12 || !vh || r->end - r->p < 16) CERR(r->rt, "WebAssembly: expresion constante no admitida");
        memcpy(v, r->b + r->p, 8); memcpy(vh, r->b + r->p + 8, 8); r->p += 16; *kind = 0; break; }
    default: CERR(r->rt, "WebAssembly: expresion constante no admitida");
    }
    if (rb(r) != 0x0B) CERR(r->rt, "WebAssembly: expresion constante sin end");
}
static void rconst(struct rd *r, uint8_t *kind, uint64_t *v) { rconst2(r, kind, v, 0); }

/* ------------------------------------------------------------ recorrer el codigo: longitud de cada orden */
static void rmemarg(struct rd *r) { (void)ru32(r); (void)ru32(r); }
static void rblocktype(struct rd *r)
{
    uint8_t c = r->p < r->end ? r->b[r->p] : 0;
    if (c == 0x40 || c == T_I32 || c == T_I64 || c == T_F32 || c == T_F64 || c == T_FUNCREF || c == T_EXTERNREF || c == T_EXNREF || c == T_V128) { r->p++; return; }
    (void)rs64(r, 33);
}
/* SOMA_839_WASM_SIMD: los inmediatos de cada orden 0xFD. -1 = no existe (o es de SIMD relajado). SI_NL = numero de carriles */
enum { SI_NL = 0x1F, SI_MEM = 0x20, SI_LANE = 0x40, SI_16 = 0x80 };
static int simd_imm(uint32_t s)
{
    if (s <= 11) return SI_MEM;                                     /* v128.load*, load*_splat, v128.store */
    if (s == 12 || s == 13) return SI_16;                           /* v128.const, i8x16.shuffle */
    if (s >= 21 && s <= 34) { static const uint8_t NL[14] = { 16, 16, 16, 8, 8, 8, 4, 4, 2, 2, 4, 4, 2, 2 }; return SI_LANE | NL[s - 21]; }
    if (s >= 84 && s <= 91) { static const uint8_t NL[4] = { 16, 8, 4, 2 }; return SI_MEM | SI_LANE | NL[(s - 84) & 3]; }   /* load/store*_lane */
    if (s == 92 || s == 93) return SI_MEM;                          /* v128.load32_zero/load64_zero */
    if (s > 255) return -1;
    static const uint8_t HUECO[] = { 154, 162, 165, 166, 175, 176, 178, 179, 180, 187, 194, 197, 198, 207, 208, 210, 211, 212, 226, 238 };
    for (unsigned i = 0; i < sizeof HUECO; i++) if (s == HUECO[i]) return -1;
    return 0;
}
/* salta los inmediatos de la orden op (ya leida). 0 = orden desconocida */
static int skip_imm(struct rd *r, uint8_t op)
{
    switch (op) {
    case 0x02: case 0x03: case 0x04: case 0x06: rblocktype(r); return 1;   /* SOMA_838: 0x06 try */
    case 0x07: case 0x08: case 0x09: case 0x18: (void)ru32(r); return 1;   /* SOMA_838: catch, throw, rethrow, delegate */
    case 0x19: case 0x0A: return 1;                                        /* SOMA_838: catch_all, throw_ref */
    case 0x1F: {                                                           /* SOMA_838: try_table bt vec(clausula) */
        rblocktype(r); uint32_t n = ru32(r); if (n > r->end - r->p) CERR(r->rt, "WebAssembly: try_table demasiado larga");
        for (uint32_t i = 0; i < n; i++) { uint8_t k = rb(r); if (k > 3) CERR(r->rt, "WebAssembly: clausula de try_table no valida"); if (k < 2) (void)ru32(r); (void)ru32(r); }
        return 1; }
    case 0x0C: case 0x0D: case 0x10: case 0x20: case 0x21: case 0x22: case 0x23: case 0x24: case 0x25: case 0x26: case 0xD2: (void)ru32(r); return 1;
    case 0x0E: { uint32_t n = ru32(r); if (n > r->end - r->p) CERR(r->rt, "WebAssembly: br_table demasiado larga"); for (uint32_t i = 0; i <= n; i++) (void)ru32(r); return 1; }
    case 0x11: (void)ru32(r); (void)ru32(r); return 1;
    case 0x1C: { uint32_t n = ru32(r); for (uint32_t i = 0; i < n; i++) (void)rvalt(r); return 1; }
    case 0xD0: (void)rb(r); return 1;
    case 0x3F: case 0x40: (void)rb(r); return 1;
    case 0x41: (void)rs64(r, 32); return 1;
    case 0x42: (void)rs64(r, 64); return 1;
    case 0x43: if (r->end - r->p < 4) CERR(r->rt, "WebAssembly: constante cortada"); r->p += 4; return 1;
    case 0x44: if (r->end - r->p < 8) CERR(r->rt, "WebAssembly: constante cortada"); r->p += 8; return 1;
    case 0xFC: {
        uint32_t s = ru32(r);
        if (s <= 7) return 1;
        switch (s) {
        case 8: (void)ru32(r); (void)rb(r); return 1;           /* memory.init */
        case 9: (void)ru32(r); return 1;                        /* data.drop */
        case 10: (void)rb(r); (void)rb(r); return 1;            /* memory.copy */
        case 11: (void)rb(r); return 1;                         /* memory.fill */
        case 12: (void)ru32(r); (void)ru32(r); return 1;        /* table.init */
        case 13: (void)ru32(r); return 1;                       /* elem.drop */
        case 14: (void)ru32(r); (void)ru32(r); return 1;        /* table.copy */
        case 15: case 16: case 17: (void)ru32(r); return 1;     /* table.grow/size/fill */
        default: return 0;
        }
    }
    case 0xFD: {                                                /* SOMA_839_WASM_SIMD */
        uint32_t s = ru32(r); int n = simd_imm(s);
        if (n < 0) CERR(r->rt, s >= 0x100 ? "WebAssembly: SIMD relajado (relaxed-simd) no disponible en SOMA" : "WebAssembly: instruccion SIMD desconocida");
        if (n & SI_MEM) rmemarg(r);
        if (n & SI_LANE) { uint8_t l = rb(r); if (l >= (n & SI_NL)) CERR(r->rt, "WebAssembly: carril SIMD no valido"); }
        if (n & SI_16) {
            if (r->end - r->p < 16) CERR(r->rt, "WebAssembly: constante cortada");
            if (s == 13) for (int i = 0; i < 16; i++) if (r->b[r->p + i] >= 32) CERR(r->rt, "WebAssembly: i8x16.shuffle con un carril no valido");
            r->p += 16;
        }
        return 1; }
    case 0xFE: {                                                /* SOMA_841_HILOS: atomicas */
        uint32_t s = ru32(r);
        if (s == 3) { if (rb(r) != 0) CERR(r->rt, "WebAssembly: atomic.fence no valido"); return 1; }
        if (s <= 2 || (s >= 0x10 && s <= 0x4E)) { rmemarg(r); return 1; }
        return 0; }
    default:
        if (op >= 0x28 && op <= 0x3E) { rmemarg(r); return 1; }
        if (op == 0x00 || op == 0x01 || op == 0x05 || op == 0x0B || op == 0x0F || op == 0x1A || op == 0x1B || op == 0xD1) return 1;
        if (op >= 0x45 && op <= 0xC4) return 1;
        return 0;
    }
}
/* mapa de bloques de una funcion: donde acaba cada block/loop/if y donde esta su else */
static struct wcatch *k_pon(struct jrt *rt, struct wcatch *k, uint32_t *kn, uint32_t *kcap, uint8_t kk, uint32_t tg, uint32_t pc)   /* SOMA_838 */
{
    if (*kn >= 4000000u) CERR(rt, "WebAssembly: demasiados catch");
    if (*kn == *kcap) {
        uint32_t nc = *kcap ? *kcap * 2 : 8; struct wcatch *nk = (struct wcatch *)js_alloc_atomic(rt, nc * sizeof *k);
        if (*kn) memcpy(nk, k, *kn * sizeof *k);
        k = nk; *kcap = nc;
    }
    k[*kn].k = kk; k[*kn].tag = tg; k[*kn].pc = pc; k[*kn].sig = *kn + 1; (*kn)++;
    return k;
}
static void build_ctl(struct jrt *rt, struct wmod *m, struct wfunc *f)
{
    struct rd r = { rt, m->b, f->code, f->end };
    uint32_t cap = 16, n = 0, sp = 0, scap = 16;
    struct wctl *c = (struct wctl *)js_alloc(rt, cap * sizeof *c); uint32_t *st = (uint32_t *)js_alloc_atomic(rt, scap * 4);
    uint32_t kcap = 0, kn = 0; struct wcatch *k = 0;             /* SOMA_838: las clausulas de los try */
#define K_PON(kk, tg, pp) k = k_pon(rt, k, &kn, &kcap, (kk), (tg), (pp))
    int closed = 0;
    while (r.p < r.end) {
        uint32_t at = r.p; uint8_t op = rb(&r);
        if (op == 0x02 || op == 0x03 || op == 0x04 || op == 0x06 || op == 0x1F) {
            if (n == cap) { struct wctl *nc = (struct wctl *)js_alloc(rt, cap * 2 * sizeof *c); memcpy(nc, c, cap * sizeof *c); c = nc; cap *= 2; }
            if (sp == scap) { uint32_t *ns = (uint32_t *)js_alloc_atomic(rt, scap * 2 * 4); memcpy(ns, st, scap * 4); st = ns; scap *= 2; }
            if (n >= 4000000u) CERR(rt, "WebAssembly: funcion con demasiados bloques");
            c[n].pc = at; c[n].else_pc = 0; c[n].end_pc = 0; c[n].delegate = -1; c[n].cat0 = kn; c[n].ncat = 0; c[n].catu = 0; st[sp++] = n++;
            if (op == 0x06) f->con_try = 1;
            if (op == 0x1F) {                                     /* try_table: sus clausulas ya, con la etiqueta a la que saltan */
                f->con_try = 1; rblocktype(&r); uint32_t nk = ru32(&r); if (nk > r.end - r.p) CERR(rt, "WebAssembly: try_table demasiado larga");
                for (uint32_t i = 0; i < nk; i++) { uint8_t kk = rb(&r); if (kk > 3) CERR(rt, "WebAssembly: clausula de try_table no valida"); uint32_t tg = kk < 2 ? ru32(&r) : 0; uint32_t lb = ru32(&r); K_PON(kk, tg, lb); }
                c[n - 1].ncat = nk;
                continue;
            }
        } else if (op == 0x07 || op == 0x19) {                    /* SOMA_838: catch / catch_all de un try */
            if (!sp || m->b[c[st[sp - 1]].pc] != 0x06 || c[st[sp - 1]].delegate >= 0) CERR(rt, "WebAssembly: catch fuera de un try");
            uint32_t tg = op == 0x07 ? ru32(&r) : 0;
            struct wctl *cc = &c[st[sp - 1]];
            if (cc->ncat && k[cc->catu].k == 1) CERR(rt, "WebAssembly: catch despues de catch_all");
            if (cc->ncat) k[cc->catu].sig = kn; else cc->cat0 = kn;    /* encadena con la anterior de este try */
            cc->catu = kn; K_PON(op == 0x07 ? 0 : 1, tg, r.p); cc->ncat++;
            continue;
        } else if (op == 0x18) {                                  /* SOMA_838: delegate cierra el try */
            if (!sp || m->b[c[st[sp - 1]].pc] != 0x06 || c[st[sp - 1]].ncat) CERR(rt, "WebAssembly: delegate fuera de un try");
            uint32_t l = ru32(&r); if (l > 1000000u) CERR(rt, "WebAssembly: delegate no valido");
            c[st[sp - 1]].delegate = (int32_t)l; c[st[--sp]].end_pc = r.p;
            continue;
        } else if (op == 0x05) {
            if (!sp || m->b[c[st[sp - 1]].pc] != 0x04) CERR(rt, "WebAssembly: else fuera de un if");
            c[st[sp - 1]].else_pc = r.p;
        } else if (op == 0x0B) {
            if (sp) c[st[--sp]].end_pc = r.p;
            else { if (r.p != r.end) CERR(rt, "WebAssembly: codigo despues del end de la funcion"); closed = 1; break; }
            continue;
        }
        if (!skip_imm(&r, op)) CERR(rt, "WebAssembly: instruccion desconocida");
    }
    if (!closed || sp) CERR(rt, "WebAssembly: bloques sin cerrar");
#undef K_PON
    f->ctl = c; f->nctl = n; f->ready = 1; f->cat = k; f->ncat = kn;
}
static const struct wctl *ctl_of(const struct wfunc *f, uint32_t pc)
{
    uint32_t lo = 0, hi = f->nctl;
    while (lo < hi) { uint32_t mid = (lo + hi) / 2; if (f->ctl[mid].pc < pc) lo = mid + 1; else hi = mid; }
    return lo < f->nctl && f->ctl[lo].pc == pc ? &f->ctl[lo] : 0;
}

/* ------------------------------------------------------------ decodificar el modulo */
static struct wmod *decode(struct jrt *rt, const uint8_t *src, uint32_t len)
{
    if (len < 8 || memcmp(src, "\0asm", 4)) CERR(rt, "WebAssembly: no es un modulo (falta la cabecera \\0asm)");
    if (src[4] != 1 || src[5] || src[6] || src[7]) CERR(rt, "WebAssembly: version del formato no admitida");
    struct wmod *m = (struct wmod *)js_alloc(rt, sizeof *m); memset(m, 0, sizeof *m);
    m->b = (uint8_t *)js_alloc_atomic(rt, len); memcpy(m->b, src, len); m->len = len;
    struct rd r = { rt, m->b, 8, len };
    int last = 0; uint32_t nfdecl = 0; uint32_t *fdecl = 0;
    uint32_t ntagdef = 0, *tagdef = 0;                                   /* SOMA_838 */
    while (r.p < r.end) {
        uint8_t id = rb(&r); uint32_t sz = ru32(&r);
        if (sz > r.end - r.p) CERR(rt, "WebAssembly: seccion fuera del modulo");
        struct rd s = { rt, m->b, r.p, r.p + sz }; r.p += sz;
        if (id == 0) continue;                                              /* personalizada (nombres, depuracion) */
        static const uint8_t RANGO[14] = { 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22, 19, 11 };   /* datacount (12) entre element y code;
                                                                             * SOMA_838: tag (13) entre memory y global */
        if (id > 13) CERR(rt, "WebAssembly: seccion desconocida");
        int orden = RANGO[id];
        if (orden <= last) CERR(rt, "WebAssembly: secciones desordenadas o repetidas");
        last = orden;
        switch (id) {
        case 1: {
            uint32_t n = ru32(&s); if (n > WA_MAX_TYPES) CERR(rt, "WebAssembly: demasiados tipos");
            m->types = (struct wtype *)js_alloc(rt, (n ? n : 1) * sizeof *m->types); m->ntypes = n;
            for (uint32_t i = 0; i < n; i++) {
                if (rb(&s) != 0x60) CERR(rt, "WebAssembly: tipo de funcion no valido");
                struct wtype *t = &m->types[i];
                t->np = ru32(&s); if (t->np > WA_MAX_PARAMS) CERR(rt, "WebAssembly: demasiados parametros");
                t->p = (uint8_t *)js_alloc_atomic(rt, t->np + 1); for (uint32_t k = 0; k < t->np; k++) t->p[k] = rvalt(&s);
                t->nr = ru32(&s); if (t->nr > WA_MAX_PARAMS) CERR(rt, "WebAssembly: demasiados resultados");
                t->r = (uint8_t *)js_alloc_atomic(rt, t->nr + 1); for (uint32_t k = 0; k < t->nr; k++) t->r[k] = rvalt(&s);
            }
            break; }
        case 2: {
            uint32_t n = ru32(&s); if (n > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiadas importaciones");
            m->imps = (struct wimp *)js_alloc(rt, (n ? n : 1) * sizeof *m->imps); m->nimps = n;
            for (uint32_t i = 0; i < n; i++) {
                struct wimp *im = &m->imps[i]; im->mod = rname(&s); im->name = rname(&s); im->kind = rb(&s);
                switch (im->kind) {
                case K_FUNC: im->type = ru32(&s); if (im->type >= m->ntypes) CERR(rt, "WebAssembly: tipo importado no existe"); m->nfimp++; break;
                case K_TABLE: im->reft = rb(&s); rlimits(&s, &im->min, &im->max, &im->has_max); if (m->ntabimp++) CERR(rt, "WebAssembly: solo se admite una tabla"); break;
                case K_MEM: rlimits2(&s, &im->min, &im->max, &im->has_max, &im->shared); if (m->nmemimp++) CERR(rt, "WebAssembly: solo se admite una memoria"); break;
                case K_GLOBAL: im->gt = rvalt(&s); im->gmut = rb(&s); if (im->gmut > 1) CERR(rt, "WebAssembly: global no valida"); m->nglobimp++; break;
                case K_TAG: if (rb(&s) != 0) CERR(rt, "WebAssembly: etiqueta no valida"); im->type = ru32(&s); if (im->type >= m->ntypes || m->types[im->type].nr) CERR(rt, "WebAssembly: tipo de etiqueta no valido"); m->ntagimp++; break;   /* SOMA_838 */
                default: CERR(rt, "WebAssembly: tipo de importacion desconocido");
                }
            }
            break; }
        case 3: {
            nfdecl = ru32(&s); if (nfdecl > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiadas funciones");
            fdecl = (uint32_t *)js_alloc_atomic(rt, (nfdecl ? nfdecl : 1) * 4);
            for (uint32_t i = 0; i < nfdecl; i++) { fdecl[i] = ru32(&s); if (fdecl[i] >= m->ntypes) CERR(rt, "WebAssembly: tipo de funcion no existe"); }
            break; }
        case 4: {
            uint32_t n = ru32(&s); if (n + m->ntabimp > 1) CERR(rt, "WebAssembly: solo se admite una tabla");
            if (n) { (void)rb(&s); rlimits(&s, &m->tmin, &m->tmax, &m->thas_max); m->has_table = 1; }
            break; }
        case 5: {
            uint32_t n = ru32(&s); if (n + m->nmemimp > 1) CERR(rt, "WebAssembly: solo se admite una memoria");
            if (n) { rlimits2(&s, &m->mmin, &m->mmax, &m->mhas_max, &m->mshared); m->has_mem = 1; if (m->mmin > 65536u || m->mmax > 65536u) CERR(rt, "WebAssembly: memoria demasiado grande"); }
            break; }
        case 6: {
            uint32_t n = ru32(&s); if (n > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiadas globales");
            m->globs = (struct wglobd *)js_alloc(rt, (n ? n : 1) * sizeof *m->globs); m->nglobs = n;
            for (uint32_t i = 0; i < n; i++) { m->globs[i].t = rvalt(&s); m->globs[i].mut = rb(&s); rconst2(&s, &m->globs[i].init_kind, &m->globs[i].init, &m->globs[i].inith); }
            break; }
        case 7: {
            uint32_t n = ru32(&s); if (n > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiadas exportaciones");
            m->exps = (struct wexp *)js_alloc(rt, (n ? n : 1) * sizeof *m->exps); m->nexps = n;
            for (uint32_t i = 0; i < n; i++) { m->exps[i].name = rname(&s); m->exps[i].kind = rb(&s); m->exps[i].idx = ru32(&s); if (m->exps[i].kind > K_TAG) CERR(rt, "WebAssembly: exportacion desconocida"); }
            break; }
        case 8: m->has_start = 1; m->start = ru32(&s); break;
        case 13: {                                                       /* SOMA_838_WASM_EXCEPCIONES: etiquetas de excepcion */
            ntagdef = ru32(&s); if (ntagdef > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiadas etiquetas");
            tagdef = (uint32_t *)js_alloc_atomic(rt, (ntagdef ? ntagdef : 1) * 4);
            for (uint32_t i = 0; i < ntagdef; i++) { if (rb(&s) != 0) CERR(rt, "WebAssembly: etiqueta no valida"); tagdef[i] = ru32(&s); if (tagdef[i] >= m->ntypes || m->types[tagdef[i]].nr) CERR(rt, "WebAssembly: tipo de etiqueta no valido"); }
            break; }
        case 9: {
            uint32_t n = ru32(&s); if (n > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiados segmentos de tabla");
            m->elems = (struct welem *)js_alloc(rt, (n ? n : 1) * sizeof *m->elems); m->nelems = n;
            for (uint32_t i = 0; i < n; i++) {
                struct welem *e = &m->elems[i]; uint32_t fl = ru32(&s); if (fl > 7) CERR(rt, "WebAssembly: segmento de tabla no valido");
                e->mode = (fl & 1) ? ((fl & 2) ? 2 : 1) : 0;
                if (e->mode == 0) { e->table = (fl & 2) ? ru32(&s) : 0; rconst(&s, &e->off_kind, &e->off); }
                int exprs = (fl & 4) != 0;
                if (fl & 3) (void)rb(&s);                                   /* elemkind 0x00 o tipo de referencia */
                else if (fl == 2 || fl == 6) (void)rb(&s);
                e->n = ru32(&s); if (e->n > WA_MAX_TABLE || e->n > s.end - s.p) CERR(rt, "WebAssembly: segmento de tabla demasiado grande");
                e->f = (uint32_t *)js_alloc_atomic(rt, (e->n ? e->n : 1) * 4);
                for (uint32_t k = 0; k < e->n; k++) {
                    if (!exprs) { e->f[k] = ru32(&s); continue; }
                    uint8_t kd; uint64_t v; rconst(&s, &kd, &v);
                    if (kd == 1) CERR(rt, "WebAssembly: global.get en un segmento de tabla no admitido");
                    e->f[k] = kd == 2 ? (uint32_t)v : REF_NULL;
                }
            }
            break; }
        case 12: m->has_datacount = 1; m->datacount = ru32(&s); break;
        case 10: {
            uint32_t n = ru32(&s); if (n != nfdecl) CERR(rt, "WebAssembly: el numero de cuerpos no coincide con el de funciones");
            m->nfuncs = m->nfimp + n;
            m->funcs = (struct wfunc *)js_alloc(rt, (m->nfuncs ? m->nfuncs : 1) * sizeof *m->funcs);
            for (uint32_t i = 0, k = 0; i < m->nimps; i++) if (m->imps[i].kind == K_FUNC) m->funcs[k++].type = m->imps[i].type;
            for (uint32_t i = 0; i < n; i++) {
                struct wfunc *f = &m->funcs[m->nfimp + i]; f->type = fdecl[i];
                uint32_t bsz = ru32(&s); if (bsz > s.end - s.p) CERR(rt, "WebAssembly: cuerpo de funcion fuera de la seccion");
                struct rd c = { rt, m->b, s.p, s.p + bsz }; s.p += bsz;
                uint32_t ng = ru32(&c); uint64_t tot = 0; uint32_t gp = c.p;
                for (uint32_t g = 0; g < ng; g++) { tot += ru32(&c); (void)rvalt(&c); if (tot > WA_MAX_LOCALS) CERR(rt, "WebAssembly: demasiadas variables locales"); }
                f->nloc = (uint32_t)tot; f->loct = (uint8_t *)js_alloc_atomic(rt, f->nloc + 1);
                c.p = gp; uint32_t q = 0;
                for (uint32_t g = 0; g < ng; g++) { uint32_t cnt = ru32(&c); uint8_t t = rvalt(&c); for (uint32_t z = 0; z < cnt; z++) f->loct[q++] = t; }
                f->code = c.p; f->end = c.end;
            }
            break; }
        case 11: {
            uint32_t n = ru32(&s); if (n > WA_MAX_FUNCS) CERR(rt, "WebAssembly: demasiados segmentos de datos");
            if (m->has_datacount && n != m->datacount) CERR(rt, "WebAssembly: datacount no coincide");
            m->datas = (struct wdata *)js_alloc(rt, (n ? n : 1) * sizeof *m->datas); m->ndatas = n;
            for (uint32_t i = 0; i < n; i++) {
                struct wdata *d = &m->datas[i]; uint32_t fl = ru32(&s);
                if (fl == 0 || fl == 2) { d->active = 1; d->mem = fl == 2 ? ru32(&s) : 0; rconst(&s, &d->off_kind, &d->off); }
                else if (fl != 1) CERR(rt, "WebAssembly: segmento de datos no valido");
                d->len = ru32(&s); if (d->len > s.end - s.p) CERR(rt, "WebAssembly: datos fuera de la seccion");
                d->pos = s.p; s.p += d->len;
            }
            break; }
        default: CERR(rt, "WebAssembly: seccion desconocida");
        }
        if (s.p != s.end) CERR(rt, "WebAssembly: tamano de seccion incorrecto");
    }
    if (nfdecl && !m->funcs) CERR(rt, "WebAssembly: faltan los cuerpos de las funciones");
    if (!m->funcs) { m->nfuncs = m->nfimp; m->funcs = (struct wfunc *)js_alloc(rt, (m->nfuncs ? m->nfuncs : 1) * sizeof *m->funcs); for (uint32_t i = 0, k = 0; i < m->nimps; i++) if (m->imps[i].kind == K_FUNC) m->funcs[k++].type = m->imps[i].type; }
    m->ntags = m->ntagimp + ntagdef;                                     /* SOMA_838: los tipos de las etiquetas, importadas primero */
    m->tagt = (uint32_t *)js_alloc_atomic(rt, (m->ntags ? m->ntags : 1) * 4);
    for (uint32_t i = 0, k = 0; i < m->nimps; i++) if (m->imps[i].kind == K_TAG) m->tagt[k++] = m->imps[i].type;
    for (uint32_t i = 0; i < ntagdef; i++) m->tagt[m->ntagimp + i] = tagdef[i];
    for (uint32_t i = 0; i < m->nexps; i++) {
        struct wexp *e = &m->exps[i];
        uint32_t lim = e->kind == K_FUNC ? m->nfuncs : e->kind == K_GLOBAL ? m->nglobimp + m->nglobs : e->kind == K_TAG ? m->ntags : 1;
        if (e->idx >= lim || (e->kind == K_TABLE && !m->has_table && !m->ntabimp) || (e->kind == K_MEM && !m->has_mem && !m->nmemimp)) CERR(rt, "WebAssembly: exportacion de algo que no existe");
        for (uint32_t k = 0; k < i; k++) if (wu_streq(m->exps[k].name, e->name)) CERR(rt, "WebAssembly: exportacion repetida");
    }
    if (m->has_start && m->start >= m->nfuncs) CERR(rt, "WebAssembly: funcion de arranque no existe");
    for (uint32_t i = m->nfimp; i < m->nfuncs; i++) build_ctl(rt, m, &m->funcs[i]);   /* aqui se rechaza el codigo con instrucciones desconocidas */
    return m;
}

/* ------------------------------------------------------------ flotantes (bits IEEE; aritmetica de web_f64.c) */
static f64 f32_f64(uint32_t b)
{
    uint64_t s = (uint64_t)(b >> 31) << 63; uint32_t e = (b >> 23) & 0xFF, mm = b & 0x7FFFFF;
    if (e == 0xFF) return s | 0x7FF0000000000000ULL | (mm ? (0x8000000000000ULL | ((uint64_t)mm << 29)) : 0);
    if (e == 0) { if (!mm) return s; int sh = 0; while (!(mm & 0x800000)) { mm <<= 1; sh++; } mm &= 0x7FFFFF; return s | ((uint64_t)(uint32_t)(1 - sh - 127 + 1023) << 52) | ((uint64_t)mm << 29); }
    return s | ((uint64_t)(e - 127 + 1023) << 52) | ((uint64_t)mm << 29);
}
static uint32_t f32_bits(f64 a)                             /* a ya redondeado a float: empaqueta */
{
    uint32_t s = (uint32_t)(a >> 63) << 31; int e = (int)((a >> 52) & 0x7FF); uint64_t mm = a & 0xFFFFFFFFFFFFFULL;
    if (e == 0x7FF) return s | 0x7F800000u | (mm ? (0x400000u | (uint32_t)(mm >> 29)) : 0);
    if (e == 0) return s;
    int fe = e - 1023 + 127;
    if (fe >= 0xFF) return s | 0x7F800000u;
    if (fe <= 0) { int sh = 1 - fe; if (sh > 24) return s; uint64_t full = mm | (1ULL << 52); return s | (uint32_t)(full >> (29 + sh)); }
    return s | ((uint32_t)fe << 23) | (uint32_t)(mm >> 29);
}
static uint32_t to_f32(f64 a) { return f32_bits(js_f32_round(a)); }
#define F32(x) f32_f64((uint32_t)(x))
static int fnan(f64 a) { return f64_is_nan(a); }
static f64 fmin2(f64 a, f64 b) { if (fnan(a) || fnan(b)) return 0x7FF8000000000000ULL; if (f64_eq(a, b)) return (a | b); return f64_lt(a, b) ? a : b; }
static f64 fmax2(f64 a, f64 b) { if (fnan(a) || fnan(b)) return 0x7FF8000000000000ULL; if (f64_eq(a, b)) return (a & b); return f64_lt(a, b) ? b : a; }
static f64 fnearest(f64 a)
{
    if (!f64_is_finite(a) || ((a >> 52) & 0x7FF) >= 1023 + 52) return a;
    f64 t = f64_trunc(a), d = f64_abs(f64_sub(a, t)), half = 0x3FE0000000000000ULL, one = 0x3FF0000000000000ULL;
    int neg = (int)(a >> 63);
    if (f64_lt(half, d) || (f64_eq(d, half) && (f64_to_i64(t) & 1))) t = neg ? f64_sub(t, one) : f64_add(t, one);
    if (!(t & 0x7FFFFFFFFFFFFFFFULL)) t = (uint64_t)neg << 63;
    return t;
}
/* truncar a entero: 0 = fuera de rango o NaN */
static int trunc_ok(f64 a, f64 lo_excl, f64 hi_excl) { if (fnan(a)) return 0; f64 t = f64_trunc(a); return f64_lt(lo_excl, t) && f64_lt(t, hi_excl); }
static const f64 C_M2_31m1 = 0xC1E0000000200000ULL;      /* -2^31 - 1 */
static const f64 C_2_31 = 0x41E0000000000000ULL;          /*  2^31 */
static const f64 C_M1 = 0xBFF0000000000000ULL;            /* -1 */
static const f64 C_2_32 = 0x41F0000000000000ULL;          /*  2^32 */
static const f64 C_M2_63 = 0xC3E0000000000000ULL;         /* -2^63 */
static const f64 C_2_63 = 0x43E0000000000000ULL;          /*  2^63 */
static const f64 C_2_64 = 0x43F0000000000000ULL;          /*  2^64 */
static uint64_t f64_to_u64t(f64 t) { return f64_lt(t, C_2_63) ? (uint64_t)f64_to_i64(t) : (uint64_t)f64_to_i64(f64_sub(t, C_2_63)) + 0x8000000000000000ULL; }

/* ------------------------------------------------------------ enteros sin libgcc */
static uint32_t clz32(uint32_t x) { if (!x) return 32; uint32_t n = 0; while (!(x & 0x80000000u)) { x <<= 1; n++; } return n; }
static uint32_t ctz32(uint32_t x) { if (!x) return 32; uint32_t n = 0; while (!(x & 1)) { x >>= 1; n++; } return n; }
static uint32_t pop32(uint32_t x) { uint32_t n = 0; while (x) { x &= x - 1; n++; } return n; }
static uint64_t clz64(uint64_t x) { return (x >> 32) ? clz32((uint32_t)(x >> 32)) : 32 + clz32((uint32_t)x); }
static uint64_t ctz64(uint64_t x) { return (uint32_t)x ? ctz32((uint32_t)x) : 32 + ctz32((uint32_t)(x >> 32)); }
static uint64_t pop64(uint64_t x) { return pop32((uint32_t)x) + pop32((uint32_t)(x >> 32)); }

/* ------------------------------------------------------------ objetos de JS que envuelven lo de C */
enum { HW_MOD = 0x5701, HW_MEM, HW_TAB, HW_GLOB, HW_INST };
static jv hnew(struct jrt *rt, int kind, void *p) { jobj *o = js_obj_new(rt, rt->p_object); o->cls = JC_HOST; o->u.host.kind = kind; o->u.host.p = p; return jobjv(o); }
static void *hget(jv v, int kind) { return v.t == JT_OBJ && v.u.o->cls == JC_HOST && v.u.o->u.host.kind == kind ? v.u.o->u.host.p : 0; }

/* ------------------------------------------------------------ memoria lineal: un ArrayBuffer del motor */
jobj *js_bin_buffer_atomic(struct jrt *rt, uint32_t len);
static struct jbuf *mem_jb(const struct wmem *w) { return w && w->buf ? (struct jbuf *)w->buf->u.host.p : 0; }
static struct wmem *mem_new(struct jrt *rt, uint32_t pages, uint32_t max)
{
    if (pages > WA_MAX_PAGES) js_throw_err(rt, E_RANGE, "WebAssembly: SOMA admite como mucho %u paginas de memoria (64 MiB)", WA_MAX_PAGES);
    struct wmem *w = (struct wmem *)js_alloc(rt, sizeof *w);
    w->buf = js_bin_buffer_atomic(rt, pages * WA_PAGE); w->pages = pages; w->max = max;
    return w;
}
/* SOMA_841_HILOS: memoria compartida: se reserva entera hasta el maximo (como mucho 64 MiB) para crecer sin moverse */
static struct wmem *mem_new_comp(struct jrt *rt, uint32_t pages, uint32_t max)
{
    if (max > WA_MAX_PAGES) max = WA_MAX_PAGES;
    if (pages > max) js_throw_err(rt, E_RANGE, "WebAssembly: SOMA admite como mucho %u paginas de memoria (64 MiB)", WA_MAX_PAGES);
    struct wmem *w = (struct wmem *)js_alloc(rt, sizeof *w);
    w->blk = js_sab_nuevo(rt, max * WA_PAGE); w->blk->len = pages * WA_PAGE;
    w->buf = js_sab_objeto(rt, w->blk, w->blk->len); w->pages = pages; w->max = max;
    return w;
}
static struct wmem *mem_de_bloque(struct jrt *rt, struct wshared *b, uint32_t max)
{
    struct wmem *w = (struct wmem *)js_alloc(rt, sizeof *w);
    w->blk = b; w->buf = js_sab_objeto(rt, b, b->len); w->pages = b->len / WA_PAGE; w->max = max > b->cap / WA_PAGE ? b->cap / WA_PAGE : max;
    return w;
}
static void mem_al_dia(struct jrt *rt, struct wmem *w)            /* otro motor puede haberla hecho crecer */
{
    if (!w || !w->blk) return;
    uint32_t pg = w->blk->len / WA_PAGE;
    if (pg != w->pages || mem_jb(w)->len != w->blk->len) { w->pages = pg; w->buf = js_sab_objeto(rt, w->blk, w->blk->len); }
}
static int32_t mem_grow(struct jrt *rt, struct wmem *w, uint32_t d)
{
    if (w->blk) {                                                  /* SOMA_841: en su sitio; el SharedArrayBuffer viejo no se separa */
        mem_al_dia(rt, w);
        uint32_t old = w->pages; uint64_t np = (uint64_t)old + d;
        if (np > w->max || np * WA_PAGE > w->blk->cap) return -1;
        if (d) { w->blk->len = (uint32_t)np * WA_PAGE; mem_al_dia(rt, w); }
        return (int32_t)old;
    }
    uint32_t old = w->pages; uint64_t np = (uint64_t)old + d;
    if (np > w->max || np > WA_MAX_PAGES) return -1;
    if (!d) return (int32_t)old;
    jobj *nb = js_bin_buffer_atomic(rt, (uint32_t)np * WA_PAGE);
    struct jbuf *ob = mem_jb(w), *n = (struct jbuf *)nb->u.host.p;
    if (ob && ob->d) memcpy(n->d, ob->d, ob->len);
    if (ob) { ob->d = 0; ob->len = 0; ob->maxlen = 0; ob->detached = 1; }     /* como en el navegador: el buffer viejo queda separado */
    w->buf = nb; w->pages = (uint32_t)np;
    return (int32_t)old;
}

/* ------------------------------------------------------------ valores entre JS y wasm */
jv js_big_from_i64(struct jrt *rt, int64_t v);
static jv to_js(struct jrt *rt, struct winst *in, uint8_t t, uint64_t v);
static uint64_t from_js(struct jrt *rt, uint8_t t, jv v)
{
    switch (t) {
    case T_I32: return (uint32_t)f64_to_i32(js_tonum(rt, v));
    case T_I64: if (!js_is_big(v)) { if (v.t == JT_OBJ) v = js_toprim(rt, v, 0); if (!js_is_big(v)) js_throw_err(rt, E_TYPE, "WebAssembly: un valor i64 tiene que ser BigInt"); } return js_big_low64(v);
    case T_F32: return to_f32(js_tonum(rt, v));
    case T_F64: return js_tonum(rt, v);
    case T_V128: js_throw_err(rt, E_TYPE, "WebAssembly: un v128 no puede venir de JavaScript");   /* SOMA_839: como en los navegadores */
    default: if (v.t == JT_NULL) return REF_NULL; js_throw_err(rt, E_TYPE, "WebAssembly: referencias desde JavaScript no admitidas");
    }
}

/* ------------------------------------------------------------ el interprete */
struct wlab { uint32_t cont, height, arity, nres; uint32_t kind, ctl; jv exc; };   /* SOMA_838: kind LK_*, ctl = indice en f->ctl, exc = la
                                                           * excepcion que atiende un catch (para rethrow) */
enum { LK_BLOQUE = 0, LK_TRY, LK_CATCH, LK_TRYT };
struct wex { struct jrt *rt; uint64_t *st, *hi; uint32_t sp, cap; struct wlab *lab; uint32_t lp, lcap; int depth; jv *exn; uint32_t nexn, cexn; };   /* SOMA_838: exn = las exnref */
static struct wex *ex_new(struct jrt *rt)
{
    struct wex *x = (struct wex *)js_alloc(rt, sizeof *x); x->rt = rt;
    x->cap = 4096; x->st = (uint64_t *)js_alloc_atomic(rt, x->cap * 8); x->hi = (uint64_t *)js_alloc_atomic(rt, x->cap * 8);   /* SOMA_839: hi = la mitad alta de un v128 */
    x->lcap = 1024; x->lab = (struct wlab *)js_alloc(rt, x->lcap * sizeof *x->lab);   /* SOMA_838: guarda punteros (exc): no atomico */
    return x;
}
static void ex_room(struct wex *x, uint32_t n)
{
    if (x->sp + n <= x->cap) return;
    uint64_t want = (uint64_t)x->sp + n; uint32_t nc = x->cap; while (nc < want) nc *= 2;
    if (nc > WA_STACK) TRAP(x->rt, "WebAssembly: pila de valores agotada (demasiada recursion)");
    uint64_t *ns = (uint64_t *)js_alloc_atomic(x->rt, nc * 8); memcpy(ns, x->st, (size_t)x->sp * 8); x->st = ns;
    uint64_t *nh = (uint64_t *)js_alloc_atomic(x->rt, nc * 8); memcpy(nh, x->hi, (size_t)x->sp * 8); x->hi = nh; x->cap = nc;
}
static void lab_room(struct wex *x)
{
    if (x->lp < x->lcap) return;
    if (x->lcap >= WA_LABELS) TRAP(x->rt, "WebAssembly: demasiados bloques anidados");
    struct wlab *nl = (struct wlab *)js_alloc(x->rt, x->lcap * 2 * sizeof *nl); memcpy(nl, x->lab, x->lcap * sizeof *nl); x->lab = nl; x->lcap *= 2;
}
static int same_type(const struct wtype *a, const struct wtype *b)
{
    return a->np == b->np && a->nr == b->nr && !memcmp(a->p, b->p, a->np) && !memcmp(a->r, b->r, a->nr);
}
static void wcall(struct wex *x, struct winst *in, uint32_t fi);
static void call_js(struct wex *x, struct winst *in, uint32_t fi)
{
    struct jrt *rt = x->rt; struct wtype *t = &in->m->types[in->m->funcs[fi].type];
    if (x->sp < t->np) TRAP(rt, "WebAssembly: pila de valores vacia");
    jv *a = (jv *)js_alloc(rt, (t->np ? t->np : 1) * sizeof *a);
    uint32_t base = x->sp - t->np;
    for (uint32_t i = 0; i < t->np; i++) a[i] = to_js(rt, in, t->p[i], x->st[base + i]);
    x->sp = base;
    jv r = js_call(rt, in->impf[fi], jundef(), a, (int)t->np);
    ex_room(x, t->nr);
    if (t->nr == 1) { uint64_t q = from_js(rt, t->r[0], r); x->hi[x->sp] = 0; x->st[x->sp++] = q; }
    else if (t->nr > 1) {
        if (r.t != JT_OBJ) js_throw_err(rt, E_TYPE, "WebAssembly: la funcion importada tenia que devolver %u valores", (unsigned)t->nr);
        for (uint32_t i = 0; i < t->nr; i++) { jv e = js_getv(rt, r, jnum(f64_from_i64(i))); uint64_t q = from_js(rt, t->r[i], e); x->hi[x->sp] = 0; x->st[x->sp++] = q; }
    }
}
static uint64_t const_val(struct winst *in, uint8_t kind, uint64_t v)
{
    if (kind == 1) return v < in->m->nglobimp + in->m->nglobs && in->g[v] ? in->g[v]->v : 0;
    return v;
}
static void blocktype(struct wex *x, struct wmod *m, struct rd *r, uint32_t *np, uint32_t *nr)
{
    uint8_t c = r->p < r->end ? r->b[r->p] : 0;
    if (c == 0x40) { r->p++; *np = 0; *nr = 0; return; }
    if (c == T_I32 || c == T_I64 || c == T_F32 || c == T_F64 || c == T_FUNCREF || c == T_EXTERNREF || c == T_EXNREF || c == T_V128) { r->p++; *np = 0; *nr = 1; return; }
    int64_t ti = rs64(r, 33); if (ti < 0 || (uint64_t)ti >= m->ntypes) TRAP(x->rt, "WebAssembly: tipo de bloque no existe");
    *np = m->types[ti].np; *nr = m->types[ti].nr;
}

#define POPV() (x->sp > floor ? x->st[--x->sp] : (TRAP(rt, "WebAssembly: pila de valores vacia"), 0ull))
#define PUSHV(v) do { uint64_t v_ = (uint64_t)(v); if (x->sp >= x->cap) ex_room(x, 1); x->hi[x->sp] = 0; x->st[x->sp++] = v_; } while (0)
#define PUSH2(v, h) do { uint64_t v_ = (uint64_t)(v), h_ = (uint64_t)(h); if (x->sp >= x->cap) ex_room(x, 1); x->hi[x->sp] = h_; x->st[x->sp++] = v_; } while (0)   /* SOMA_839 */
#define MUEVE(dst, src, n) do { memmove(&x->st[dst], &x->st[src], (size_t)(n) * 8); memmove(&x->hi[dst], &x->hi[src], (size_t)(n) * 8); } while (0)
#define TOP() (x->sp > floor ? x->st[x->sp - 1] : (TRAP(rt, "WebAssembly: pila de valores vacia"), 0ull))
#define SETTOP(v) (x->st[x->sp - 1] = (uint64_t)(v))
#define BIN32(expr) do { uint32_t b = (uint32_t)POPV(); uint32_t a = (uint32_t)TOP(); (void)a; (void)b; SETTOP((uint32_t)(expr)); } while (0)
#define BIN64(expr) do { uint64_t b = POPV(); uint64_t a = TOP(); (void)a; (void)b; SETTOP((uint64_t)(expr)); } while (0)
#define CMP32(expr) BIN32((expr) ? 1u : 0u)
#define CMP64(expr) do { uint64_t b = POPV(); uint64_t a = TOP(); SETTOP((expr) ? 1u : 0u); } while (0)
#define UN32(expr) do { uint32_t a = (uint32_t)TOP(); SETTOP((uint32_t)(expr)); } while (0)
#define UN64(expr) do { uint64_t a = TOP(); SETTOP((uint64_t)(expr)); } while (0)
#define MEMREF(sz) uint32_t al_ = ru32(&r); (void)al_; uint32_t off_ = ru32(&r); uint64_t ea = (uint64_t)(uint32_t)POPV() + off_; if (ea + (sz) > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria"); uint8_t *mp = md + ea
#define MEMREFS(sz, val) uint32_t al_ = ru32(&r); (void)al_; uint32_t off_ = ru32(&r); uint64_t val = POPV(); uint64_t ea = (uint64_t)(uint32_t)POPV() + off_; if (ea + (sz) > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria"); uint8_t *mp = md + ea
#define MEMSYNC() do { if (in->mem && in->mem->blk) { md = in->mem->blk->d; ms = in->mem->blk->len; break; } struct jbuf *jb_ = mem_jb(in->mem); md = jb_ ? jb_->d : 0; ms = jb_ && jb_->d ? jb_->len : 0; } while (0)

/* SOMA_838_WASM_EXCEPCIONES: una excepcion de wasm es un objeto de JS (WebAssembly.Exception: su prototipo lo deja el prelude en
 * __wasm.__xp) con la etiqueta y los valores; asi puede cruzar a JS y volver. Las trampas (RuntimeError) llevan __trampa y no se
 * atrapan con catch_all: en wasm no son excepciones. */
enum { HW_EXC = 0x5710, HW_TAG };
static jv exc_nueva(struct jrt *rt, struct wtagobj *tg, const uint64_t *v, const uint64_t *vh)
{
    struct wexc *e = (struct wexc *)js_alloc(rt, sizeof *e); e->tag = tg; e->n = tg->t.np;
    e->v = (uint64_t *)js_alloc_atomic(rt, (e->n ? e->n : 1) * 8); if (e->n) memcpy(e->v, v, (size_t)e->n * 8);
    e->vh = (uint64_t *)js_alloc_atomic(rt, (e->n ? e->n : 1) * 8); memset(e->vh, 0, (e->n ? e->n : 1) * 8); if (e->n && vh) memcpy(e->vh, vh, (size_t)e->n * 8);
    jv w = js_get_c(rt, jobjv(rt->global), "__wasm"); jv pr = w.t == JT_OBJ ? js_get_c(rt, w, "__xp") : jundef();
    jobj *o = js_obj_new(rt, pr.t == JT_OBJ ? pr.u.o : rt->p_object); o->cls = JC_HOST; o->u.host.kind = HW_EXC; o->u.host.p = e;
    return jobjv(o);
}
static int es_trampa(struct jrt *rt, jv e)                     /* un WebAssembly.RuntimeError (__e2): las trampas no se atrapan */
{
    if (e.t != JT_OBJ) return 0;
    jv w = js_get_c(rt, jobjv(rt->global), "__wasm"); jv c = w.t == JT_OBJ ? js_get_c(rt, w, "__e2") : jundef();
    jv pr = c.t == JT_OBJ ? js_get_c(rt, c, "prototype") : jundef(); if (pr.t != JT_OBJ) return 0;
    for (jobj *o = e.u.o->proto; o; o = o->proto) if (o == pr.u.o) return 1;
    return 0;
}
static uint32_t exn_guarda(struct wex *x, jv e)
{
    if (x->nexn == x->cexn) {
        if (x->cexn >= 1000000u) TRAP(x->rt, "WebAssembly: demasiadas exnref");
        uint32_t nc = x->cexn ? x->cexn * 2 : 16; jv *n = (jv *)js_alloc(x->rt, nc * sizeof *n);
        if (x->nexn) memcpy(n, x->exn, x->nexn * sizeof *n);
        x->exn = n; x->cexn = nc;
    }
    x->exn[x->nexn++] = e; return x->nexn;
}
/* busca, de dentro afuera, un try de esta funcion que atrape exc. 1 = atrapada (sigue en *npc), 2 = un try_table salto al bloque de
 * la funcion (return), 0 = no es para esta funcion */
static int atrapa(struct wex *x, struct winst *in, struct wfunc *f, uint32_t lbase, jv exc, uint32_t *npc)
{
    struct jrt *rt = x->rt;
    if (rt->halted || es_trampa(rt, exc)) return 0;
    struct wexc *we = (struct wexc *)hget(exc, HW_EXC);
    uint32_t li = x->lp;
    while (li > lbase + 1) {
        li--;
        struct wlab *L = &x->lab[li];
        if (L->kind != LK_TRY && L->kind != LK_TRYT) continue;
        const struct wctl *c = &f->ctl[L->ctl];
        if (L->kind == LK_TRY && c->delegate >= 0) {                       /* delegate l: como si saltara en el bloque l de fuera */
            if ((uint32_t)c->delegate + 1 >= li - lbase) return 0;          /* el de la funcion o mas alla: a quien la llamo */
            li -= (uint32_t)c->delegate; continue;
        }
        for (uint32_t k = 0, ci = c->cat0; k < c->ncat; k++, ci = f->cat[ci].sig) {
            const struct wcatch *w = &f->cat[ci];
            int todo = L->kind == LK_TRY ? w->k == 1 : w->k >= 2, ref = L->kind == LK_TRYT && (w->k & 1);
            if (!todo && (!we || w->tag >= in->m->ntags || we->tag != in->tags[w->tag])) continue;
            uint32_t nv = todo ? 0 : we->n;
            if (L->kind == LK_TRY) {
                x->lp = li + 1; L->kind = LK_CATCH; L->exc = exc;
                x->sp = L->height; ex_room(x, nv + 1);
                for (uint32_t i = 0; i < nv; i++) { x->hi[x->sp] = we->vh[i]; x->st[x->sp++] = we->v[i]; }
                *npc = w->pc; return 1;
            }
            if (w->pc + 1 > li - lbase) TRAP(rt, "WebAssembly: try_table salta a un bloque que no existe");
            uint32_t tg = li - 1 - w->pc; struct wlab T = x->lab[tg];
            x->sp = T.height; ex_room(x, nv + 2);
            for (uint32_t i = 0; i < nv; i++) { x->hi[x->sp] = we->vh[i]; x->st[x->sp++] = we->v[i]; }
            if (ref) { uint32_t q = exn_guarda(x, exc); x->hi[x->sp] = 0; x->st[x->sp++] = q; }
            if (tg == lbase) { x->lp = lbase; return 2; }
            if (T.cont <= c->pc) { x->lp = tg + 1; *npc = T.cont; } else { x->lp = tg; *npc = T.cont; }
            return 1;
        }
    }
    return 0;
}
/* ------------------------------------------------------------ SOMA_839_WASM_SIMD: v128
 * Un v128 ocupa una posicion de la pila: la mitad baja en st, la alta en hi. Los carriles se ven con la union (el anfitrion es
 * little-endian, como wasm: x86_64 y aarch64). Los flotantes van por web_f64.c como los escalares: f32 se calcula en f64 y se
 * redondea (exacto para + - * / y raiz). Los NaN que salen de una operacion son el canonico; wasm deja libre la carga util. */
typedef union { uint8_t b[16]; int8_t sb[16]; uint16_t h[8]; int16_t sh[8]; uint32_t w[4]; int32_t sw[4]; uint64_t d[2]; int64_t sd[2]; } v128;
static int32_t sat_s(int64_t v, int bits) { int64_t lo = -(1LL << (bits - 1)), hi = (1LL << (bits - 1)) - 1; return (int32_t)(v < lo ? lo : v > hi ? hi : v); }
static uint32_t sat_u(int64_t v, int bits) { int64_t hi = (1LL << bits) - 1; return (uint32_t)(v < 0 ? 0 : v > hi ? hi : v); }
static uint32_t f32_op(int op, uint32_t a, uint32_t b)
{
    f64 x = F32(a), y = F32(b);
    switch (op) {
    case 0: return to_f32(f64_add(x, y)); case 1: return to_f32(f64_sub(x, y)); case 2: return to_f32(f64_mul(x, y));
    case 3: return to_f32(f64_div(x, y)); case 4: return to_f32(fmin2(x, y)); case 5: return to_f32(fmax2(x, y));
    case 6: return f64_lt(y, x) ? b : a;                            /* pmin */
    default: return f64_lt(x, y) ? b : a;                           /* pmax */
    }
}
static f64 f64_op(int op, f64 x, f64 y)
{
    switch (op) {
    case 0: return f64_add(x, y); case 1: return f64_sub(x, y); case 2: return f64_mul(x, y); case 3: return f64_div(x, y);
    case 4: return fmin2(x, y); case 5: return fmax2(x, y); case 6: return f64_lt(y, x) ? y : x;
    default: return f64_lt(x, y) ? y : x;
    }
}
static int fcmp(int op, f64 x, f64 y)                              /* eq ne lt gt le ge */
{
    switch (op) { case 0: return f64_eq(x, y); case 1: return !f64_eq(x, y); case 2: return f64_lt(x, y); case 3: return f64_lt(y, x); case 4: return f64_le(x, y); default: return f64_le(y, x); }
}
static f64 fredondea(int op, f64 x)                                /* ceil floor trunc nearest */
{
    switch (op) { case 0: return f64_ceil(x); case 1: return f64_floor(x); case 2: return f64_trunc(x); default: return fnearest(x); }
}
static uint32_t trunc_sat32(f64 v, int u)                          /* como 0xFC 0-3 */
{
    if (fnan(v)) return 0;
    f64 tr = f64_trunc(v);
    if (u) return f64_le(tr, C_M1) ? 0u : f64_lt(tr, C_2_32) ? (uint32_t)f64_to_i64(tr) : 0xFFFFFFFFu;
    return f64_le(tr, C_M2_31m1) ? 0x80000000u : f64_lt(tr, C_2_31) ? (uint32_t)(int32_t)f64_to_i64(tr) : 0x7FFFFFFFu;
}
/* comparacion entera de carriles: k = 0 eq, 1 ne, 2 lt_s, 3 lt_u, 4 gt_s, 5 gt_u, 6 le_s, 7 le_u, 8 ge_s, 9 ge_u */
static int icmp(int k, int64_t sa, int64_t sb, uint64_t ua, uint64_t ub)
{
    switch (k) {
    case 0: return ua == ub; case 1: return ua != ub; case 2: return sa < sb; case 3: return ua < ub; case 4: return sa > sb;
    case 5: return ua > ub; case 6: return sa <= sb; case 7: return ua <= ub; case 8: return sa >= sb; default: return ua >= ub;
    }
}
static int64_t lane_s(const v128 *v, int w, int i) { return w == 1 ? v->sb[i] : w == 2 ? v->sh[i] : w == 4 ? v->sw[i] : v->sd[i]; }
static uint64_t lane_u(const v128 *v, int w, int i) { return w == 1 ? v->b[i] : w == 2 ? v->h[i] : w == 4 ? v->w[i] : v->d[i]; }
static void lane_put(v128 *v, int w, int i, uint64_t x) { if (w == 1) v->b[i] = (uint8_t)x; else if (w == 2) v->h[i] = (uint16_t)x; else if (w == 4) v->w[i] = (uint32_t)x; else v->d[i] = x; }
/* las operaciones enteras que se repiten igual en i8x16, i16x8, i32x4 e i64x2 */
enum { E_ADD, E_SUB, E_MUL, E_ADDS, E_ADDU, E_SUBS, E_SUBU, E_MINS, E_MINU, E_MAXS, E_MAXU, E_AVGR, E_SHL, E_SHRS, E_SHRU, E_ABS, E_NEG, E_POP };
static v128 entero(int e, int w, const v128 *a, const v128 *b, uint32_t sh)
{
    v128 r; int n = 16 / w, bits = w * 8; uint64_t mask = bits == 64 ? ~0ull : (1ull << bits) - 1;
    for (int i = 0; i < n; i++) {
        int64_t sa = lane_s(a, w, i), sb = b ? lane_s(b, w, i) : 0; uint64_t ua = lane_u(a, w, i), ub = b ? lane_u(b, w, i) : 0; uint64_t x = 0;
        switch (e) {
        case E_ADD: x = ua + ub; break; case E_SUB: x = ua - ub; break; case E_MUL: x = ua * ub; break;
        case E_ADDS: x = (uint64_t)(int64_t)sat_s(sa + sb, bits); break; case E_ADDU: x = sat_u((int64_t)(ua + ub), bits); break;
        case E_SUBS: x = (uint64_t)(int64_t)sat_s(sa - sb, bits); break; case E_SUBU: x = sat_u((int64_t)ua - (int64_t)ub, bits); break;
        case E_MINS: x = (uint64_t)(sa < sb ? sa : sb); break; case E_MINU: x = ua < ub ? ua : ub; break;
        case E_MAXS: x = (uint64_t)(sa > sb ? sa : sb); break; case E_MAXU: x = ua > ub ? ua : ub; break;
        case E_AVGR: x = (ua + ub + 1) >> 1; break;
        case E_SHL: x = ua << (sh & (bits - 1)); break;
        case E_SHRS: x = (uint64_t)(sa >> (sh & (bits - 1))); break;
        case E_SHRU: x = ua >> (sh & (bits - 1)); break;
        case E_ABS: x = sa < 0 ? (uint64_t)0 - ua : ua; break;
        case E_NEG: x = (uint64_t)0 - ua; break;
        default: { uint64_t q = ua; x = 0; while (q) { q &= q - 1; x++; } break; }   /* sin __builtin_popcount: websvc no enlaza libgcc */
        }
        lane_put(&r, w, i, x & mask);
    }
    return r;
}
/* SIMD: una orden 0xFD (sub ya leido). Las de memoria usan md/ms de wrun */
#define VPOP(v) do { if (x->sp <= floor) TRAP(rt, "WebAssembly: pila de valores vacia"); x->sp--; (v).d[0] = x->st[x->sp]; (v).d[1] = x->hi[x->sp]; } while (0)
#define VPUSH(v) PUSH2((v).d[0], (v).d[1])
static void simd(struct wex *x, struct rd *rp, uint32_t sub, uint32_t floor, uint8_t *md, uint64_t ms)
{
    struct jrt *rt = x->rt; struct rd r = *rp; v128 a, b, c, o; memset(&o, 0, sizeof o);
    if (sub <= 11 || sub == 92 || sub == 93) {                       /* memoria */
        if (sub == 11) { VPOP(a); MEMREF(16); memcpy(mp, a.b, 16); *rp = r; return; }
        static const uint8_t SZ[12] = { 16, 8, 8, 8, 8, 8, 8, 1, 2, 4, 8, 0 };
        uint32_t sz = sub == 92 ? 4 : sub == 93 ? 8 : SZ[sub];
        MEMREF(sz); uint8_t t[16]; memcpy(t, mp, sz);
        switch (sub) {
        case 0: memcpy(o.b, t, 16); break;
        case 1: for (int i = 0; i < 8; i++) o.sh[i] = (int8_t)t[i]; break;
        case 2: for (int i = 0; i < 8; i++) o.h[i] = t[i]; break;
        case 3: for (int i = 0; i < 4; i++) { int16_t q; memcpy(&q, t + 2 * i, 2); o.sw[i] = q; } break;
        case 4: for (int i = 0; i < 4; i++) { uint16_t q; memcpy(&q, t + 2 * i, 2); o.w[i] = q; } break;
        case 5: for (int i = 0; i < 2; i++) { int32_t q; memcpy(&q, t + 4 * i, 4); o.sd[i] = q; } break;
        case 6: for (int i = 0; i < 2; i++) { uint32_t q; memcpy(&q, t + 4 * i, 4); o.d[i] = q; } break;
        case 7: case 8: case 9: case 10: for (uint32_t i = 0; i < 16; i += sz) memcpy(o.b + i, t, sz); break;
        default: memcpy(o.b, t, sz); break;                          /* load32_zero / load64_zero */
        }
        VPUSH(o); *rp = r; return;
    }
    if (sub >= 84 && sub <= 91) {                                    /* load*_lane / store*_lane */
        uint32_t w = 1u << ((sub - 84) & 3); VPOP(a);
        uint32_t al_ = ru32(&r); (void)al_; uint32_t off_ = ru32(&r); uint8_t l = rb(&r);
        uint64_t ea = (uint64_t)(uint32_t)POPV() + off_; if (ea + w > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria");
        if (l >= 16 / w) TRAP(rt, "WebAssembly: carril SIMD no valido");
        if (sub < 88) { memcpy(a.b + l * w, md + ea, w); VPUSH(a); } else memcpy(md + ea, a.b + l * w, w);
        *rp = r; return;
    }
    switch (sub) {
    case 12: memcpy(o.b, r.b + r.p, 16); r.p += 16; VPUSH(o); break;
    case 13: { VPOP(b); VPOP(a); uint8_t ab[32]; memcpy(ab, a.b, 16); memcpy(ab + 16, b.b, 16);
        for (int i = 0; i < 16; i++) { uint8_t l = r.b[r.p + i]; o.b[i] = l < 32 ? ab[l] : 0; } r.p += 16; VPUSH(o); break; }
    case 14: VPOP(b); VPOP(a); for (int i = 0; i < 16; i++) o.b[i] = b.b[i] < 16 ? a.b[b.b[i]] : 0; VPUSH(o); break;
    case 15: { uint64_t v = POPV(); for (int i = 0; i < 16; i++) o.b[i] = (uint8_t)v; VPUSH(o); break; }
    case 16: { uint64_t v = POPV(); for (int i = 0; i < 8; i++) o.h[i] = (uint16_t)v; VPUSH(o); break; }
    case 17: case 19: { uint64_t v = POPV(); for (int i = 0; i < 4; i++) o.w[i] = (uint32_t)v; VPUSH(o); break; }
    case 18: case 20: { uint64_t v = POPV(); o.d[0] = o.d[1] = v; VPUSH(o); break; }
    case 21: case 22: case 24: case 25: case 27: case 29: case 31: case 33: {   /* extract_lane */
        uint8_t l = rb(&r); VPOP(a); uint64_t v;
        switch (sub) {
        case 21: if (l >= 16) goto mal; v = (uint32_t)(int32_t)a.sb[l]; break; case 22: if (l >= 16) goto mal; v = a.b[l]; break;
        case 24: if (l >= 8) goto mal; v = (uint32_t)(int32_t)a.sh[l]; break; case 25: if (l >= 8) goto mal; v = a.h[l]; break;
        case 27: case 31: if (l >= 4) goto mal; v = a.w[l]; break;
        default: if (l >= 2) goto mal; v = a.d[l]; break;
        }
        PUSHV(v); break; }
    case 23: case 26: case 28: case 30: case 32: case 34: {          /* replace_lane */
        uint8_t l = rb(&r); uint64_t v = POPV(); VPOP(a);
        int w = sub == 23 ? 1 : sub == 26 ? 2 : (sub == 28 || sub == 32) ? 4 : 8; if (l >= 16 / w) goto mal;
        lane_put(&a, w, l, v); VPUSH(a); break; }
    case 77: VPOP(a); a.d[0] = ~a.d[0]; a.d[1] = ~a.d[1]; VPUSH(a); break;
    case 78: case 79: case 80: case 81: VPOP(b); VPOP(a);
        for (int i = 0; i < 2; i++) o.d[i] = sub == 78 ? a.d[i] & b.d[i] : sub == 79 ? a.d[i] & ~b.d[i] : sub == 80 ? a.d[i] | b.d[i] : a.d[i] ^ b.d[i];
        VPUSH(o); break;
    case 82: VPOP(c); VPOP(b); VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = (a.d[i] & c.d[i]) | (b.d[i] & ~c.d[i]); VPUSH(o); break;
    case 83: VPOP(a); PUSHV((a.d[0] | a.d[1]) ? 1u : 0u); break;
    case 94: VPOP(a); o.w[0] = to_f32(a.d[0]); o.w[1] = to_f32(a.d[1]); VPUSH(o); break;
    case 95: VPOP(a); o.d[0] = f32_f64(a.w[0]); o.d[1] = f32_f64(a.w[1]); VPUSH(o); break;
    case 99: case 131: case 163: case 195: {                         /* all_true */
        int w = sub == 99 ? 1 : sub == 131 ? 2 : sub == 163 ? 4 : 8; VPOP(a); uint32_t t = 1;
        for (int i = 0; i < 16 / w; i++) if (!lane_u(&a, w, i)) t = 0;
        PUSHV(t); break; }
    case 100: case 132: case 164: case 196: {                        /* bitmask */
        int w = sub == 100 ? 1 : sub == 132 ? 2 : sub == 164 ? 4 : 8; VPOP(a); uint32_t t = 0;
        for (int i = 0; i < 16 / w; i++) if (lane_s(&a, w, i) < 0) t |= 1u << i;
        PUSHV(t); break; }
    case 101: case 102: case 133: case 134: {                        /* narrow */
        int w = sub <= 102 ? 2 : 4, u = sub == 102 || sub == 134, n = 16 / w; VPOP(b); VPOP(a);
        for (int i = 0; i < 2 * n; i++) { int64_t v = i < n ? lane_s(&a, w, i) : lane_s(&b, w, i - n); lane_put(&o, w / 2, i, u ? sat_u(v, w * 4) : (uint32_t)sat_s(v, w * 4)); }
        VPUSH(o); break; }
    case 103: case 104: case 105: case 106: VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = to_f32(fredondea(sub - 103, F32(a.w[i]))); VPUSH(o); break;
    case 116: case 117: case 122: case 148: VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = fredondea(sub == 116 ? 0 : sub == 117 ? 1 : sub == 122 ? 2 : 3, a.d[i]); VPUSH(o); break;
    case 124: case 125: case 126: case 127: {                        /* extadd_pairwise */
        int w = sub <= 125 ? 1 : 2, u = sub & 1; VPOP(a);
        for (int i = 0; i < 8 / w; i++) { int64_t v = u ? (int64_t)(lane_u(&a, w, 2 * i) + lane_u(&a, w, 2 * i + 1)) : lane_s(&a, w, 2 * i) + lane_s(&a, w, 2 * i + 1); lane_put(&o, w * 2, i, (uint64_t)v); }
        VPUSH(o); break; }
    case 130: VPOP(b); VPOP(a); for (int i = 0; i < 8; i++) o.sh[i] = (int16_t)sat_s(((int64_t)a.sh[i] * b.sh[i] + 0x4000) >> 15, 16); VPUSH(o); break;
    case 135: case 136: case 137: case 138: case 167: case 168: case 169: case 170: case 199: case 200: case 201: case 202: {   /* extend */
        int w = sub <= 138 ? 1 : sub <= 170 ? 2 : 4, k = sub <= 138 ? sub - 135 : sub <= 170 ? sub - 167 : sub - 199, alto = k & 1, u = k >= 2, n = 8 / w;
        VPOP(a); for (int i = 0; i < n; i++) { int j = i + (alto ? n : 0); lane_put(&o, w * 2, i, u ? lane_u(&a, w, j) : (uint64_t)lane_s(&a, w, j)); }
        VPUSH(o); break; }
    case 156: case 157: case 158: case 159: case 188: case 189: case 190: case 191: case 220: case 221: case 222: case 223: {   /* extmul */
        int w = sub <= 159 ? 1 : sub <= 191 ? 2 : 4, k = sub <= 159 ? sub - 156 : sub <= 191 ? sub - 188 : sub - 220, alto = k & 1, u = k >= 2, n = 8 / w;
        VPOP(b); VPOP(a);
        for (int i = 0; i < n; i++) { int j = i + (alto ? n : 0); lane_put(&o, w * 2, i, u ? lane_u(&a, w, j) * lane_u(&b, w, j) : (uint64_t)(lane_s(&a, w, j) * lane_s(&b, w, j))); }
        VPUSH(o); break; }
    case 186: VPOP(b); VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = (uint32_t)((int64_t)a.sh[2 * i] * b.sh[2 * i] + (int64_t)a.sh[2 * i + 1] * b.sh[2 * i + 1]); VPUSH(o); break;
    case 224: case 225: case 236: case 237: VPOP(a);                 /* abs / neg flotantes: solo el signo */
        if (sub == 224 || sub == 236) for (int i = 0; i < 2; i++) o.d[i] = a.d[i] & ~(sub == 224 ? 0x8000000080000000ull : 0x8000000000000000ull);
        else for (int i = 0; i < 2; i++) o.d[i] = a.d[i] ^ (sub == 225 ? 0x8000000080000000ull : 0x8000000000000000ull);
        VPUSH(o); break;
    case 227: VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = to_f32(f64_sqrt(F32(a.w[i]))); VPUSH(o); break;
    case 239: VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = f64_sqrt(a.d[i]); VPUSH(o); break;
    case 248: case 249: VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = trunc_sat32(F32(a.w[i]), sub == 249); VPUSH(o); break;
    case 250: VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = to_f32(f64_from_i64(a.sw[i])); VPUSH(o); break;
    case 251: VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = to_f32(f64_from_i64((int64_t)a.w[i])); VPUSH(o); break;
    case 252: case 253: VPOP(a); for (int i = 0; i < 2; i++) o.w[i] = trunc_sat32(a.d[i], sub == 253); VPUSH(o); break;
    case 254: VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = f64_from_i64(a.sw[i]); VPUSH(o); break;
    case 255: VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = f64_from_i64((int64_t)a.w[i]); VPUSH(o); break;
    default:
        if (sub >= 35 && sub <= 64) {                                /* comparaciones enteras i8x16, i16x8, i32x4 */
            int w = sub <= 44 ? 1 : sub <= 54 ? 2 : 4, k = (sub - 35) % 10; VPOP(b); VPOP(a);
            for (int i = 0; i < 16 / w; i++) lane_put(&o, w, i, icmp(k, lane_s(&a, w, i), lane_s(&b, w, i), lane_u(&a, w, i), lane_u(&b, w, i)) ? ~0ull : 0);
            VPUSH(o); break;
        }
        if (sub >= 214 && sub <= 219) {                              /* i64x2 eq ne lt_s gt_s le_s ge_s */
            static const uint8_t K[6] = { 0, 1, 2, 4, 6, 8 }; VPOP(b); VPOP(a);
            for (int i = 0; i < 2; i++) o.d[i] = icmp(K[sub - 214], a.sd[i], b.sd[i], a.d[i], b.d[i]) ? ~0ull : 0;
            VPUSH(o); break;
        }
        if (sub >= 65 && sub <= 76) {                                /* comparaciones flotantes */
            VPOP(b); VPOP(a);
            if (sub <= 70) for (int i = 0; i < 4; i++) o.w[i] = fcmp(sub - 65, F32(a.w[i]), F32(b.w[i])) ? ~0u : 0;
            else for (int i = 0; i < 2; i++) o.d[i] = fcmp(sub - 71, a.d[i], b.d[i]) ? ~0ull : 0;
            VPUSH(o); break;
        }
        if (sub >= 228 && sub <= 235) { VPOP(b); VPOP(a); for (int i = 0; i < 4; i++) o.w[i] = f32_op(sub - 228, a.w[i], b.w[i]); VPUSH(o); break; }
        if (sub >= 240 && sub <= 247) { VPOP(b); VPOP(a); for (int i = 0; i < 2; i++) o.d[i] = f64_op(sub - 240, a.d[i], b.d[i]); VPUSH(o); break; }
        {   /* las enteras repetidas: (w, e) segun el numero */
            int w = 0, e = -1;
            static const struct { uint8_t s, w, e; } T[] = {
                { 96, 1, E_ABS }, { 97, 1, E_NEG }, { 98, 1, E_POP }, { 107, 1, E_SHL }, { 108, 1, E_SHRS }, { 109, 1, E_SHRU }, { 110, 1, E_ADD },
                { 111, 1, E_ADDS }, { 112, 1, E_ADDU }, { 113, 1, E_SUB }, { 114, 1, E_SUBS }, { 115, 1, E_SUBU }, { 118, 1, E_MINS }, { 119, 1, E_MINU },
                { 120, 1, E_MAXS }, { 121, 1, E_MAXU }, { 123, 1, E_AVGR },
                { 128, 2, E_ABS }, { 129, 2, E_NEG }, { 139, 2, E_SHL }, { 140, 2, E_SHRS }, { 141, 2, E_SHRU }, { 142, 2, E_ADD }, { 143, 2, E_ADDS },
                { 144, 2, E_ADDU }, { 145, 2, E_SUB }, { 146, 2, E_SUBS }, { 147, 2, E_SUBU }, { 149, 2, E_MUL }, { 150, 2, E_MINS }, { 151, 2, E_MINU },
                { 152, 2, E_MAXS }, { 153, 2, E_MAXU }, { 155, 2, E_AVGR },
                { 160, 4, E_ABS }, { 161, 4, E_NEG }, { 171, 4, E_SHL }, { 172, 4, E_SHRS }, { 173, 4, E_SHRU }, { 174, 4, E_ADD }, { 177, 4, E_SUB },
                { 181, 4, E_MUL }, { 182, 4, E_MINS }, { 183, 4, E_MINU }, { 184, 4, E_MAXS }, { 185, 4, E_MAXU },
                { 192, 8, E_ABS }, { 193, 8, E_NEG }, { 203, 8, E_SHL }, { 204, 8, E_SHRS }, { 205, 8, E_SHRU }, { 206, 8, E_ADD }, { 209, 8, E_SUB },
                { 213, 8, E_MUL } };
            for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) if (T[i].s == sub) { w = T[i].w; e = T[i].e; break; }
            if (e < 0) TRAP(rt, "WebAssembly: instruccion SIMD no admitida");
            if (e == E_SHL || e == E_SHRS || e == E_SHRU) { uint32_t sh = (uint32_t)POPV(); VPOP(a); o = entero(e, w, &a, 0, sh); }
            else if (e == E_ABS || e == E_NEG || e == E_POP) { VPOP(a); o = entero(e, w, &a, 0, 0); }
            else { VPOP(b); VPOP(a); o = entero(e, w, &a, &b, 0); }
            VPUSH(o);
        }
    }
    *rp = r; return;
mal:
    TRAP(rt, "WebAssembly: carril SIMD no valido");
}
#undef VPOP
#undef VPUSH

/* ------------------------------------------------------------ SOMA_841_HILOS: atomicas (0xFE) */
static void atomica(struct wex *x, struct winst *in, struct rd *rp, uint32_t sub, uint32_t floor, uint8_t *md, uint64_t ms)
{
    struct jrt *rt = x->rt; struct rd r = *rp;
    uint32_t al_ = ru32(&r); (void)al_;
    if (sub == 3) { *rp = r; return; }                              /* atomic.fence: ru32 ya leyo el 0 */
    uint32_t off_ = ru32(&r);
    struct wshared *blk = in->mem ? in->mem->blk : 0;
    if (sub <= 2) {                                                 /* notify / wait32 / wait64 */
        uint64_t tmo = 0, esp = 0; uint32_t cnt = 0;
        if (sub == 0) cnt = (uint32_t)POPV(); else { tmo = POPV(); esp = POPV(); }
        uint64_t ea = (uint64_t)(uint32_t)POPV() + off_; uint32_t sz = sub == 2 ? 8 : 4;
        if (ea + sz > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria");
        if (ea & (sz - 1)) TRAP(rt, "WebAssembly: acceso atomico desalineado");
        if (sub == 0) { PUSHV(blk ? (uint32_t)js_atomics_avisa(blk, (uint32_t)ea, cnt) : 0u); *rp = r; return; }
        if (!blk) TRAP(rt, "WebAssembly: wait sobre una memoria que no es compartida");
        if (!rt->wk_yo) TRAP(rt, "WebAssembly: wait no se puede usar en el hilo principal de la pagina");
        uint64_t cur = 0; memcpy(&cur, md + ea, sz); if (sz == 4) { cur &= 0xFFFFFFFFu; esp &= 0xFFFFFFFFu; }
        if (cur != esp) { PUSHV(1u); *rp = r; return; }
        int64_t ns = (int64_t)tmo; uint64_t mss = ns < 0 ? ~0ull : (uint64_t)ns / 1000000u + ((uint64_t)ns % 1000000u ? 1 : 0);
        if (mss == 0) { PUSHV(2u); *rp = r; return; }
        PUSHV(js_atomics_espera(rt, blk, (uint32_t)ea, mss) ? 0u : 2u); *rp = r; return;
    }
    if (sub < 0x10 || sub > 0x4E) TRAP(rt, "WebAssembly: instruccion atomica desconocida");
    static const uint8_t SZ[7] = { 4, 8, 1, 2, 1, 2, 4 };
    uint32_t k = sub - 0x10, grupo = k / 7, sz = SZ[k % 7];         /* grupo: 0 load, 1 store, 2 add, 3 sub, 4 and, 5 or, 6 xor, 7 xchg, 8 cmpxchg */
    uint64_t mask = sz == 8 ? ~0ull : (1ull << (sz * 8)) - 1, v = 0, e = 0;
    if (grupo == 8) { v = POPV(); e = POPV(); } else if (grupo >= 1) v = POPV();
    uint64_t ea = (uint64_t)(uint32_t)POPV() + off_;
    if (ea + sz > ms) TRAP(rt, "WebAssembly: acceso fuera de la memoria");
    if (ea & (sz - 1)) TRAP(rt, "WebAssembly: acceso atomico desalineado");
    uint8_t *p = md + ea; uint64_t o = 0; memcpy(&o, p, sz); o &= mask; v &= mask; e &= mask;
    uint64_t n = o;
    switch (grupo) {
    case 0: PUSHV(o); if (blk && !rt->wk_yo) js_wk_asiste(rt); *rp = r; return;
    case 1: memcpy(p, &v, sz); *rp = r; return;
    case 2: n = o + v; break; case 3: n = o - v; break; case 4: n = o & v; break; case 5: n = o | v; break; case 6: n = o ^ v; break;
    case 7: n = v; break;
    default: n = o == e ? v : o; if (blk && !rt->wk_yo) js_wk_asiste(rt); break;
    }
    n &= mask; memcpy(p, &n, sz); PUSHV(o);
    *rp = r;
}

/* SOMA_838_WASM_EXCEPCIONES: el bucle del interprete, aparte de wcall: tras atrapar una excepcion se vuelve a entrar en el desde el
 * catch (pc). Vuelve al acabar la funcion (end o return), con los resultados encima de la pila. */
static void wrun(struct wex *x, struct winst *in, struct wfunc *f, struct wtype *t, uint32_t base, uint32_t floor, uint32_t lbase, uint32_t pc)
{
    struct jrt *rt = x->rt; struct wmod *m = in->m;
    struct rd r = { rt, m->b, pc, f->end };
    uint8_t *md; uint64_t ms; MEMSYNC();
    uint32_t nl = t->np + f->nloc;
    for (;;) {
        if (r.p >= r.end) TRAP(rt, "WebAssembly: el codigo se sale de la funcion");
        uint32_t at = r.p; uint8_t op = m->b[r.p++];
        switch (op) {
        case 0x00: TRAP(rt, "WebAssembly: unreachable");
        case 0x01: break;
        case 0x02: case 0x03: {
            const struct wctl *c = ctl_of(f, at); if (!c) TRAP(rt, "WebAssembly: bloque sin mapa");
            uint32_t np, nr; blocktype(x, m, &r, &np, &nr);
            if (x->sp < floor + np) TRAP(rt, "WebAssembly: pila de valores vacia");
            lab_room(x); x->lab[x->lp++] = (struct wlab){ op == 0x03 ? r.p : c->end_pc, x->sp - np, op == 0x03 ? np : nr, nr, LK_BLOQUE, 0, { 0 } };
            if (op == 0x03) { JS_STEP(rt); FUEL(rt); }
            break; }
        case 0x04: {
            const struct wctl *c = ctl_of(f, at); if (!c) TRAP(rt, "WebAssembly: bloque sin mapa");
            uint32_t np, nr; blocktype(x, m, &r, &np, &nr);
            uint32_t cond = (uint32_t)POPV();
            if (x->sp < floor + np) TRAP(rt, "WebAssembly: pila de valores vacia");
            if (cond) { lab_room(x); x->lab[x->lp++] = (struct wlab){ c->end_pc, x->sp - np, nr, nr, LK_BLOQUE, 0, { 0 } }; }
            else if (c->else_pc) { lab_room(x); x->lab[x->lp++] = (struct wlab){ c->end_pc, x->sp - np, nr, nr, LK_BLOQUE, 0, { 0 } }; r.p = c->else_pc; }
            else r.p = c->end_pc;
            break; }
        case 0x06: case 0x1F: {                                 /* SOMA_838: try / try_table: un bloque que atrapa */
            const struct wctl *c = ctl_of(f, at); if (!c) TRAP(rt, "WebAssembly: bloque sin mapa");
            uint32_t np, nr; blocktype(x, m, &r, &np, &nr);
            if (op == 0x1F) { uint32_t nk = ru32(&r); for (uint32_t i = 0; i < nk; i++) { uint8_t kk = rb(&r); if (kk < 2) (void)ru32(&r); (void)ru32(&r); } }
            if (x->sp < floor + np) TRAP(rt, "WebAssembly: pila de valores vacia");
            lab_room(x); x->lab[x->lp++] = (struct wlab){ c->end_pc, x->sp - np, nr, nr, op == 0x06 ? LK_TRY : LK_TRYT, (uint32_t)(c - f->ctl), jundef() };
            break; }
        case 0x18: {                                            /* SOMA_838: delegate al acabar el try sin excepcion: como end */
            (void)ru32(&r);
            struct wlab L = x->lab[x->lp - 1];
            if (x->sp < L.height + L.nres) TRAP(rt, "WebAssembly: faltan resultados del bloque");
            if (x->sp != L.height + L.nres) { MUEVE(L.height, x->sp - L.nres, L.nres); x->sp = L.height + L.nres; }
            x->lp--; break; }
        case 0x08: {                                            /* SOMA_838: throw */
            uint32_t ti = ru32(&r); if (ti >= m->ntags || !in->tags[ti]) TRAP(rt, "WebAssembly: etiqueta no existe");
            struct wtagobj *tg = in->tags[ti]; if (x->sp < floor + tg->t.np) TRAP(rt, "WebAssembly: faltan valores para throw");
            jv e = exc_nueva(rt, tg, &x->st[x->sp - tg->t.np], &x->hi[x->sp - tg->t.np]); x->sp -= tg->t.np;
            js_throw(rt, e); }
        case 0x09: {                                            /* SOMA_838: rethrow */
            uint32_t d = ru32(&r); if (d >= x->lp - lbase) TRAP(rt, "WebAssembly: rethrow a un bloque que no existe");
            struct wlab L = x->lab[x->lp - 1 - d]; if (L.kind != LK_CATCH) TRAP(rt, "WebAssembly: rethrow fuera de un catch");
            js_throw(rt, L.exc); }
        case 0x0A: {                                            /* SOMA_838: throw_ref */
            uint64_t v = POPV(); if (!v || v > x->nexn) TRAP(rt, "WebAssembly: throw_ref de una referencia nula");
            js_throw(rt, x->exn[v - 1]); }
        case 0x05: case 0x0B: case 0x07: case 0x19: {          /* fin de la rama "then" o del cuerpo de un try / catch (salta al end) o end */
            struct wlab L = x->lab[x->lp - 1];
            if (x->sp < L.height + L.nres) TRAP(rt, "WebAssembly: faltan resultados del bloque");
            if (x->sp != L.height + L.nres) { MUEVE(L.height, x->sp - L.nres, L.nres); x->sp = L.height + L.nres; }
            x->lp--;
            if (x->lp == lbase) return;
            if (op != 0x0B) r.p = L.cont;
            break; }
        case 0x0C: case 0x0D: case 0x0E: {
            uint32_t d;
            if (op == 0x0C) d = ru32(&r);
            else if (op == 0x0D) { d = ru32(&r); if (!(uint32_t)POPV()) break; }
            else {
                uint32_t n = ru32(&r); uint32_t i = (uint32_t)POPV(); uint32_t pick = 0, k = 0;
                for (; k <= n; k++) { uint32_t v = ru32(&r); if (k == i || k == n) { pick = v; if (k == i) break; } }
                d = pick;
            }
            if (d >= x->lp - lbase) TRAP(rt, "WebAssembly: salto a un bloque que no existe");
            uint32_t li = x->lp - 1 - d; struct wlab L = x->lab[li];
            if (x->sp < L.height + L.arity) TRAP(rt, "WebAssembly: faltan valores para el salto");
            MUEVE(L.height, x->sp - L.arity, L.arity); x->sp = L.height + L.arity;
            if (li == lbase) { x->lp = lbase; return; }        /* al bloque de la funcion: return */
            if (L.cont <= at) { x->lp = li + 1; r.p = L.cont; JS_STEP(rt); FUEL(rt); }   /* loop: hacia atras, el bloque sigue */
            else { x->lp = li; r.p = L.cont; }
            break; }
        case 0x0F: {
            uint32_t n = t->nr; if (x->sp < floor + n) TRAP(rt, "WebAssembly: faltan resultados");
            MUEVE(floor, x->sp - n, n); x->sp = floor + n; x->lp = lbase; return; }
        case 0x10: {
            uint32_t callee = ru32(&r); if (callee >= m->nfuncs) TRAP(rt, "WebAssembly: funcion no existe");
            uint32_t np = m->types[m->funcs[callee].type].np; if (x->sp < floor + np) TRAP(rt, "WebAssembly: faltan argumentos");
            wcall(x, in, callee); MEMSYNC(); break; }
        case 0x11: {
            uint32_t ti = ru32(&r); uint32_t tab = ru32(&r); (void)tab;
            if (ti >= m->ntypes) TRAP(rt, "WebAssembly: tipo no existe");
            uint32_t i = (uint32_t)POPV();
            if (!in->tab || i >= in->tab->n) TRAP(rt, "WebAssembly: indice fuera de la tabla");
            struct wref e = in->tab->e[i]; if (!e.in) TRAP(rt, "WebAssembly: elemento nulo de la tabla");
            if (!same_type(&m->types[ti], &e.in->m->types[e.in->m->funcs[e.f].type])) TRAP(rt, "WebAssembly: firma distinta en call_indirect");
            if (x->sp < floor + m->types[ti].np) TRAP(rt, "WebAssembly: faltan argumentos");
            wcall(x, e.in, e.f); MEMSYNC(); break; }
        case 0x1A: (void)POPV(); break;
        case 0x1B: case 0x1C: {
            if (op == 0x1C) { uint32_t n = ru32(&r); for (uint32_t k = 0; k < n; k++) (void)rvalt(&r); }
            uint32_t c = (uint32_t)POPV(); uint64_t b = POPV(), bh = x->hi[x->sp]; uint64_t a = TOP(); if (!c) { SETTOP(b); x->hi[x->sp - 1] = bh; } (void)a; break; }
        case 0x20: { uint32_t i = ru32(&r); if (i >= nl) TRAP(rt, "WebAssembly: local no existe"); PUSH2(x->st[base + i], x->hi[base + i]); break; }
        case 0x21: { uint32_t i = ru32(&r); if (i >= nl) TRAP(rt, "WebAssembly: local no existe"); x->st[base + i] = POPV(); x->hi[base + i] = x->hi[x->sp]; break; }
        case 0x22: { uint32_t i = ru32(&r); if (i >= nl) TRAP(rt, "WebAssembly: local no existe"); x->st[base + i] = TOP(); x->hi[base + i] = x->hi[x->sp - 1]; break; }
        case 0x23: { uint32_t i = ru32(&r); if (i >= m->nglobimp + m->nglobs) TRAP(rt, "WebAssembly: global no existe"); PUSH2(in->g[i]->v, in->g[i]->vh); break; }
        case 0x24: { uint32_t i = ru32(&r); if (i >= m->nglobimp + m->nglobs || !in->g[i]->mut) TRAP(rt, "WebAssembly: global no existe o no se puede cambiar"); in->g[i]->v = POPV(); in->g[i]->vh = x->hi[x->sp]; break; }
        case 0x25: {
            (void)ru32(&r); uint32_t i = (uint32_t)TOP();
            if (!in->tab || i >= in->tab->n) TRAP(rt, "WebAssembly: indice fuera de la tabla");
            struct wref e = in->tab->e[i];
            if (e.in && e.in != in) TRAP(rt, "WebAssembly: referencia a una funcion de otro modulo no admitida");
            SETTOP(e.in ? e.f : REF_NULL);
            break; }
        case 0x26: {
            (void)ru32(&r); uint64_t v = POPV(); uint32_t i = (uint32_t)POPV();
            if (!in->tab || i >= in->tab->n) TRAP(rt, "WebAssembly: indice fuera de la tabla");
            if (v == REF_NULL) in->tab->e[i].in = 0; else if (v < m->nfuncs) { in->tab->e[i].in = in; in->tab->e[i].f = (uint32_t)v; } else TRAP(rt, "WebAssembly: referencia no admitida"); break; }
        /* memoria */
        case 0x28: { MEMREF(4); uint32_t v; memcpy(&v, mp, 4); PUSHV(v); break; }
        case 0x29: { MEMREF(8); uint64_t v; memcpy(&v, mp, 8); PUSHV(v); break; }
        case 0x2A: { MEMREF(4); uint32_t v; memcpy(&v, mp, 4); PUSHV(v); break; }
        case 0x2B: { MEMREF(8); uint64_t v; memcpy(&v, mp, 8); PUSHV(v); break; }
        case 0x2C: { MEMREF(1); PUSHV((uint32_t)(int32_t)(int8_t)mp[0]); break; }
        case 0x2D: { MEMREF(1); PUSHV((uint32_t)mp[0]); break; }
        case 0x2E: { MEMREF(2); int16_t v; memcpy(&v, mp, 2); PUSHV((uint32_t)(int32_t)v); break; }
        case 0x2F: { MEMREF(2); uint16_t v; memcpy(&v, mp, 2); PUSHV((uint32_t)v); break; }
        case 0x30: { MEMREF(1); PUSHV((uint64_t)(int64_t)(int8_t)mp[0]); break; }
        case 0x31: { MEMREF(1); PUSHV((uint64_t)mp[0]); break; }
        case 0x32: { MEMREF(2); int16_t v; memcpy(&v, mp, 2); PUSHV((uint64_t)(int64_t)v); break; }
        case 0x33: { MEMREF(2); uint16_t v; memcpy(&v, mp, 2); PUSHV((uint64_t)v); break; }
        case 0x34: { MEMREF(4); int32_t v; memcpy(&v, mp, 4); PUSHV((uint64_t)(int64_t)v); break; }
        case 0x35: { MEMREF(4); uint32_t v; memcpy(&v, mp, 4); PUSHV((uint64_t)v); break; }
        case 0x36: case 0x38: { MEMREFS(4, v); uint32_t w = (uint32_t)v; memcpy(mp, &w, 4); break; }
        case 0x37: case 0x39: { MEMREFS(8, v); memcpy(mp, &v, 8); break; }
        case 0x3A: case 0x3C: { MEMREFS(1, v); mp[0] = (uint8_t)v; break; }
        case 0x3B: case 0x3D: { MEMREFS(2, v); uint16_t w = (uint16_t)v; memcpy(mp, &w, 2); break; }
        case 0x3E: { MEMREFS(4, v); uint32_t w = (uint32_t)v; memcpy(mp, &w, 4); break; }
        case 0x3F: (void)r.b[r.p++]; mem_al_dia(rt, in->mem); PUSHV(in->mem ? in->mem->pages : 0); break;
        case 0x40: { (void)r.b[r.p++]; uint32_t d = (uint32_t)POPV(); int32_t o = in->mem ? mem_grow(rt, in->mem, d) : -1; MEMSYNC(); PUSHV((uint32_t)o); break; }
        case 0x41: PUSHV((uint32_t)(int32_t)rs64(&r, 32)); break;
        case 0x42: PUSHV((uint64_t)rs64(&r, 64)); break;
        case 0x43: { if (r.end - r.p < 4) TRAP(rt, "WebAssembly: constante cortada"); uint32_t v; memcpy(&v, r.b + r.p, 4); r.p += 4; PUSHV(v); break; }
        case 0x44: { if (r.end - r.p < 8) TRAP(rt, "WebAssembly: constante cortada"); uint64_t v; memcpy(&v, r.b + r.p, 8); r.p += 8; PUSHV(v); break; }
        /* i32 */
        case 0x45: UN32(a == 0); break;
        case 0x46: CMP32(a == b); break;  case 0x47: CMP32(a != b); break;
        case 0x48: CMP32((int32_t)a < (int32_t)b); break;  case 0x49: CMP32(a < b); break;
        case 0x4A: CMP32((int32_t)a > (int32_t)b); break;  case 0x4B: CMP32(a > b); break;
        case 0x4C: CMP32((int32_t)a <= (int32_t)b); break; case 0x4D: CMP32(a <= b); break;
        case 0x4E: CMP32((int32_t)a >= (int32_t)b); break; case 0x4F: CMP32(a >= b); break;
        /* i64 */
        case 0x50: UN64(a == 0); break;
        case 0x51: CMP64(a == b); break;  case 0x52: CMP64(a != b); break;
        case 0x53: CMP64((int64_t)a < (int64_t)b); break;  case 0x54: CMP64(a < b); break;
        case 0x55: CMP64((int64_t)a > (int64_t)b); break;  case 0x56: CMP64(a > b); break;
        case 0x57: CMP64((int64_t)a <= (int64_t)b); break; case 0x58: CMP64(a <= b); break;
        case 0x59: CMP64((int64_t)a >= (int64_t)b); break; case 0x5A: CMP64(a >= b); break;
        /* f32 / f64: comparaciones */
        case 0x5B: CMP64(f64_eq(F32(a), F32(b))); break;  case 0x5C: CMP64(!f64_eq(F32(a), F32(b))); break;
        case 0x5D: CMP64(f64_lt(F32(a), F32(b))); break;  case 0x5E: CMP64(f64_lt(F32(b), F32(a))); break;
        case 0x5F: CMP64(f64_le(F32(a), F32(b))); break;  case 0x60: CMP64(f64_le(F32(b), F32(a))); break;
        case 0x61: CMP64(f64_eq(a, b)); break;  case 0x62: CMP64(!f64_eq(a, b)); break;
        case 0x63: CMP64(f64_lt(a, b)); break;  case 0x64: CMP64(f64_lt(b, a)); break;
        case 0x65: CMP64(f64_le(a, b)); break;  case 0x66: CMP64(f64_le(b, a)); break;
        /* i32 aritmetica */
        case 0x67: UN32(clz32(a)); break; case 0x68: UN32(ctz32(a)); break; case 0x69: UN32(pop32(a)); break;
        case 0x6A: BIN32(a + b); break; case 0x6B: BIN32(a - b); break; case 0x6C: BIN32(a * b); break;
        case 0x6D: { uint32_t b = (uint32_t)POPV(), a = (uint32_t)TOP(); if (!b) TRAP(rt, "WebAssembly: division entera por cero"); if (a == 0x80000000u && b == 0xFFFFFFFFu) TRAP(rt, "WebAssembly: desbordamiento en la division"); SETTOP((uint32_t)((int32_t)a / (int32_t)b)); break; }
        case 0x6E: { uint32_t b = (uint32_t)POPV(), a = (uint32_t)TOP(); if (!b) TRAP(rt, "WebAssembly: division entera por cero"); SETTOP(a / b); break; }
        case 0x6F: { uint32_t b = (uint32_t)POPV(), a = (uint32_t)TOP(); if (!b) TRAP(rt, "WebAssembly: resto de una division por cero"); SETTOP(b == 0xFFFFFFFFu ? 0u : (uint32_t)((int32_t)a % (int32_t)b)); break; }
        case 0x70: { uint32_t b = (uint32_t)POPV(), a = (uint32_t)TOP(); if (!b) TRAP(rt, "WebAssembly: resto de una division por cero"); SETTOP(a % b); break; }
        case 0x71: BIN32(a & b); break; case 0x72: BIN32(a | b); break; case 0x73: BIN32(a ^ b); break;
        case 0x74: BIN32(a << (b & 31)); break; case 0x75: BIN32((uint32_t)((int32_t)a >> (b & 31))); break; case 0x76: BIN32(a >> (b & 31)); break;
        case 0x77: BIN32((a << (b & 31)) | (a >> ((32 - (b & 31)) & 31))); break;
        case 0x78: BIN32((a >> (b & 31)) | (a << ((32 - (b & 31)) & 31))); break;
        /* i64 aritmetica */
        case 0x79: UN64(clz64(a)); break; case 0x7A: UN64(ctz64(a)); break; case 0x7B: UN64(pop64(a)); break;
        case 0x7C: BIN64(a + b); break; case 0x7D: BIN64(a - b); break; case 0x7E: BIN64(a * b); break;
        case 0x7F: { uint64_t b = POPV(), a = TOP(); if (!b) TRAP(rt, "WebAssembly: division entera por cero"); if (a == 0x8000000000000000ull && b == ~0ull) TRAP(rt, "WebAssembly: desbordamiento en la division"); SETTOP((uint64_t)((int64_t)a / (int64_t)b)); break; }
        case 0x80: { uint64_t b = POPV(), a = TOP(); if (!b) TRAP(rt, "WebAssembly: division entera por cero"); SETTOP(a / b); break; }
        case 0x81: { uint64_t b = POPV(), a = TOP(); if (!b) TRAP(rt, "WebAssembly: resto de una division por cero"); SETTOP(b == ~0ull ? 0ull : (uint64_t)((int64_t)a % (int64_t)b)); break; }
        case 0x82: { uint64_t b = POPV(), a = TOP(); if (!b) TRAP(rt, "WebAssembly: resto de una division por cero"); SETTOP(a % b); break; }
        case 0x83: BIN64(a & b); break; case 0x84: BIN64(a | b); break; case 0x85: BIN64(a ^ b); break;
        case 0x86: BIN64(a << (b & 63)); break; case 0x87: BIN64((uint64_t)((int64_t)a >> (b & 63))); break; case 0x88: BIN64(a >> (b & 63)); break;
        case 0x89: BIN64((a << (b & 63)) | (a >> ((64 - (b & 63)) & 63))); break;
        case 0x8A: BIN64((a >> (b & 63)) | (a << ((64 - (b & 63)) & 63))); break;
        /* f32 */
        case 0x8B: UN64(a & 0x7FFFFFFFu); break; case 0x8C: UN64((a ^ 0x80000000u) & 0xFFFFFFFFu); break;
        case 0x8D: UN64(to_f32(f64_ceil(F32(a)))); break; case 0x8E: UN64(to_f32(f64_floor(F32(a)))); break;
        case 0x8F: UN64(to_f32(f64_trunc(F32(a)))); break; case 0x90: UN64(to_f32(fnearest(F32(a)))); break;
        case 0x91: UN64(to_f32(f64_sqrt(F32(a)))); break;
        case 0x92: BIN64(to_f32(f64_add(F32(a), F32(b)))); break; case 0x93: BIN64(to_f32(f64_sub(F32(a), F32(b)))); break;
        case 0x94: BIN64(to_f32(f64_mul(F32(a), F32(b)))); break; case 0x95: BIN64(to_f32(f64_div(F32(a), F32(b)))); break;
        case 0x96: BIN64(to_f32(fmin2(F32(a), F32(b)))); break; case 0x97: BIN64(to_f32(fmax2(F32(a), F32(b)))); break;
        case 0x98: BIN64((a & 0x7FFFFFFFu) | (b & 0x80000000u)); break;
        /* f64 */
        case 0x99: UN64(a & 0x7FFFFFFFFFFFFFFFull); break; case 0x9A: UN64(a ^ 0x8000000000000000ull); break;
        case 0x9B: UN64(f64_ceil(a)); break; case 0x9C: UN64(f64_floor(a)); break; case 0x9D: UN64(f64_trunc(a)); break; case 0x9E: UN64(fnearest(a)); break;
        case 0x9F: UN64(f64_sqrt(a)); break;
        case 0xA0: BIN64(f64_add(a, b)); break; case 0xA1: BIN64(f64_sub(a, b)); break; case 0xA2: BIN64(f64_mul(a, b)); break; case 0xA3: BIN64(f64_div(a, b)); break;
        case 0xA4: BIN64(fmin2(a, b)); break; case 0xA5: BIN64(fmax2(a, b)); break;
        case 0xA6: BIN64((a & 0x7FFFFFFFFFFFFFFFull) | (b & 0x8000000000000000ull)); break;
        /* conversiones */
        case 0xA7: UN64((uint32_t)a); break;
        case 0xA8: case 0xA9: case 0xAA: case 0xAB: {             /* i32.trunc_f32_s/u, i32.trunc_f64_s/u */
            uint64_t a = TOP(); f64 v = (op == 0xA8 || op == 0xA9) ? F32(a) : a; int u = op == 0xA9 || op == 0xAB;
            if (fnan(v)) TRAP(rt, "WebAssembly: conversion de NaN a entero");
            if (!trunc_ok(v, u ? C_M1 : C_M2_31m1, u ? C_2_32 : C_2_31)) TRAP(rt, "WebAssembly: desbordamiento al convertir a entero");
            SETTOP(u ? (uint32_t)f64_to_i64(f64_trunc(v)) : (uint32_t)(int32_t)f64_to_i64(f64_trunc(v))); break; }
        case 0xAC: UN64((uint64_t)(int64_t)(int32_t)(uint32_t)a); break;
        case 0xAD: UN64((uint64_t)(uint32_t)a); break;
        case 0xAE: case 0xAF: case 0xB0: case 0xB1: {             /* i64.trunc_f32_s/u, i64.trunc_f64_s/u */
            uint64_t a = TOP(); f64 v = (op == 0xAE || op == 0xAF) ? F32(a) : a; int u = op == 0xAF || op == 0xB1;
            if (fnan(v)) TRAP(rt, "WebAssembly: conversion de NaN a entero");
            f64 tr = f64_trunc(v);
            if (u ? !(f64_lt(C_M1, tr) && f64_lt(tr, C_2_64)) : !(f64_le(C_M2_63, tr) && f64_lt(tr, C_2_63))) TRAP(rt, "WebAssembly: desbordamiento al convertir a entero");
            SETTOP(u ? f64_to_u64t(tr) : (uint64_t)f64_to_i64(tr)); break; }
        case 0xB2: UN64(to_f32(f64_from_i64((int32_t)(uint32_t)a))); break;
        case 0xB3: UN64(to_f32(f64_from_i64((uint32_t)a))); break;
        case 0xB4: UN64(to_f32(f64_from_i64((int64_t)a))); break;
        case 0xB5: UN64(to_f32(f64_from_u64(a))); break;
        case 0xB6: UN64(to_f32(a)); break;
        case 0xB7: UN64(f64_from_i64((int32_t)(uint32_t)a)); break;
        case 0xB8: UN64(f64_from_i64((uint32_t)a)); break;
        case 0xB9: UN64(f64_from_i64((int64_t)a)); break;
        case 0xBA: UN64(f64_from_u64(a)); break;
        case 0xBB: UN64(F32(a)); break;
        case 0xBC: UN64((uint32_t)a); break; case 0xBD: break; case 0xBE: UN64((uint32_t)a); break; case 0xBF: break;
        case 0xC0: UN32((uint32_t)(int32_t)(int8_t)a); break; case 0xC1: UN32((uint32_t)(int32_t)(int16_t)a); break;
        case 0xC2: UN64((uint64_t)(int64_t)(int8_t)a); break; case 0xC3: UN64((uint64_t)(int64_t)(int16_t)a); break; case 0xC4: UN64((uint64_t)(int64_t)(int32_t)a); break;
        case 0xD0: (void)r.b[r.p++]; PUSHV(REF_NULL); break;
        case 0xD1: UN64(a == REF_NULL); break;
        case 0xD2: { uint32_t i = ru32(&r); if (i >= m->nfuncs) TRAP(rt, "WebAssembly: funcion no existe"); PUSHV(i); break; }
        case 0xFC: {
            uint32_t sub = ru32(&r);
            if (sub <= 7) {                                       /* conversion saturada */
                uint64_t a = TOP(); int is32 = sub < 4, src32 = (sub & 2) == 0, u = sub & 1; f64 v = src32 ? F32(a) : a;
                if (fnan(v)) { SETTOP(0); break; }
                f64 tr = f64_trunc(v);
                if (is32) {
                    if (u) SETTOP(f64_le(tr, C_M1) ? 0u : f64_lt(tr, C_2_32) ? (uint32_t)f64_to_i64(tr) : 0xFFFFFFFFu);
                    else SETTOP(f64_le(tr, C_M2_31m1) ? 0x80000000u : f64_lt(tr, C_2_31) ? (uint32_t)(int32_t)f64_to_i64(tr) : 0x7FFFFFFFu);
                } else {
                    if (u) SETTOP(f64_le(tr, C_M1) ? 0ull : f64_lt(tr, C_2_64) ? f64_to_u64t(tr) : ~0ull);
                    else SETTOP(f64_lt(tr, C_M2_63) ? 0x8000000000000000ull : f64_lt(tr, C_2_63) ? (uint64_t)f64_to_i64(tr) : 0x7FFFFFFFFFFFFFFFull);
                }
                break;
            }
            switch (sub) {
            case 8: {                                             /* memory.init */
                uint32_t di = ru32(&r); (void)r.b[r.p++];
                uint32_t n = (uint32_t)POPV(), s = (uint32_t)POPV(), d = (uint32_t)POPV();
                if (di >= m->ndatas) TRAP(rt, "WebAssembly: segmento de datos no existe");
                uint32_t dl = in->ddrop[di] ? 0 : m->datas[di].len;
                if ((uint64_t)s + n > dl || (uint64_t)d + n > ms) TRAP(rt, "WebAssembly: memory.init fuera de limites");
                if (n) memcpy(md + d, m->b + m->datas[di].pos + s, n);
                break; }
            case 9: { uint32_t di = ru32(&r); if (di >= m->ndatas) TRAP(rt, "WebAssembly: segmento de datos no existe"); in->ddrop[di] = 1; break; }
            case 10: {
                r.p += 2; uint32_t n = (uint32_t)POPV(), s = (uint32_t)POPV(), d = (uint32_t)POPV();
                if ((uint64_t)s + n > ms || (uint64_t)d + n > ms) TRAP(rt, "WebAssembly: memory.copy fuera de limites");
                if (n) memmove(md + d, md + s, n);
                break; }
            case 11: {
                r.p += 1; uint32_t n = (uint32_t)POPV(), v = (uint32_t)POPV(), d = (uint32_t)POPV();
                if ((uint64_t)d + n > ms) TRAP(rt, "WebAssembly: memory.fill fuera de limites");
                if (n) memset(md + d, (int)(v & 0xFF), n);
                break; }
            case 12: {                                            /* table.init */
                uint32_t ei = ru32(&r); (void)ru32(&r);
                uint32_t n = (uint32_t)POPV(), s = (uint32_t)POPV(), d = (uint32_t)POPV();
                if (ei >= m->nelems || !in->tab) TRAP(rt, "WebAssembly: segmento de tabla no existe");
                uint32_t el = in->edrop[ei] ? 0 : m->elems[ei].n;
                if ((uint64_t)s + n > el || (uint64_t)d + n > in->tab->n) TRAP(rt, "WebAssembly: table.init fuera de limites");
                for (uint32_t k = 0; k < n; k++) { uint32_t fx = m->elems[ei].f[s + k]; if (fx == REF_NULL || fx >= m->nfuncs) in->tab->e[d + k].in = 0; else { in->tab->e[d + k].in = in; in->tab->e[d + k].f = fx; } }
                break; }
            case 13: { uint32_t ei = ru32(&r); if (ei >= m->nelems) TRAP(rt, "WebAssembly: segmento de tabla no existe"); in->edrop[ei] = 1; break; }
            case 14: {
                (void)ru32(&r); (void)ru32(&r); uint32_t n = (uint32_t)POPV(), s = (uint32_t)POPV(), d = (uint32_t)POPV();
                if (!in->tab || (uint64_t)s + n > in->tab->n || (uint64_t)d + n > in->tab->n) TRAP(rt, "WebAssembly: table.copy fuera de limites");
                if (n) memmove(&in->tab->e[d], &in->tab->e[s], (size_t)n * sizeof *in->tab->e);
                break; }
            case 15: { (void)ru32(&r); uint32_t n = (uint32_t)POPV(); (void)POPV(); (void)n; PUSHV(0xFFFFFFFFu); break; }   /* table.grow: no se agranda */
            case 16: { (void)ru32(&r); PUSHV(in->tab ? in->tab->n : 0); break; }
            case 17: { (void)ru32(&r); uint32_t n = (uint32_t)POPV(); uint64_t v = POPV(); uint32_t d = (uint32_t)POPV();
                if (!in->tab || (uint64_t)d + n > in->tab->n) TRAP(rt, "WebAssembly: table.fill fuera de limites");
                for (uint32_t k = 0; k < n; k++) { if (v == REF_NULL || v >= m->nfuncs) in->tab->e[d + k].in = 0; else { in->tab->e[d + k].in = in; in->tab->e[d + k].f = (uint32_t)v; } }
                break; }
            default: TRAP(rt, "WebAssembly: instruccion 0xFC desconocida");
            }
            break; }
        case 0xFD: { uint32_t sub = ru32(&r); simd(x, &r, sub, floor, md, ms); break; }   /* SOMA_839_WASM_SIMD */
        case 0xFE: { uint32_t sub = ru32(&r); atomica(x, in, &r, sub, floor, md, ms); MEMSYNC(); break; }   /* SOMA_841_HILOS */
        default: TRAP(rt, "WebAssembly: instruccion no admitida");
        }
    }
}

static void wcall(struct wex *x, struct winst *in, uint32_t fi)
{
    struct jrt *rt = x->rt; struct wmod *m = in->m;
    if (fi >= m->nfuncs) TRAP(rt, "WebAssembly: funcion no existe");
    if (fi < m->nfimp) {
        struct wref *fr = &in->fref[fi];
        if (fr->in) { wcall(x, fr->in, fr->f); return; }
        call_js(x, in, fi); return;
    }
    if (++x->depth > WA_DEPTH) { x->depth--; TRAP(rt, "WebAssembly: demasiadas llamadas anidadas (recursion)"); }
    js_check_stack(rt);                                           /* la pila de C del interprete (la grande de JS, con margen) */
    JS_STEP(rt); FUEL(rt);
    struct wfunc *f = &m->funcs[fi]; struct wtype *t = &m->types[f->type];
    if (x->sp < t->np) TRAP(rt, "WebAssembly: faltan argumentos");
    uint32_t base = x->sp - t->np;
    ex_room(x, f->nloc + 8);
    for (uint32_t i = 0; i < f->nloc; i++) { x->hi[x->sp] = 0; x->st[x->sp++] = 0; }
    uint32_t floor = x->sp, lbase = x->lp;
    lab_room(x); x->lab[x->lp++] = (struct wlab){ f->end, floor, t->nr, t->nr, LK_BLOQUE, 0, { 0 } };
    volatile uint32_t pc = f->code; const int d_mio = x->depth;
    if (!f->con_try) wrun(x, in, f, t, base, floor, lbase, pc);
    else for (;;) {                                                     /* SOMA_838: la funcion tiene try: se atrapan aqui */
        struct jtry tb; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); tb.scope = 0; rt->try_top = &tb;
        if (__builtin_setjmp(tb.jb)) {
            rt->depth = tb.depth; rt->stop = tb.sstop; rt->try_top = tb.up;
            x->depth = d_mio;                                           /* las llamadas de dentro que no acabaron */
            uint32_t npc = 0; int r = atrapa(x, in, f, lbase, tb.exc, &npc);
            if (!r) { x->lp = lbase; js_throw(rt, tb.exc); }            /* no es para esta funcion: sigue hacia fuera */
            if (r == 2) break;                                          /* un try_table salto al bloque de la funcion: return */
            pc = npc; continue;
        }
        wrun(x, in, f, t, base, floor, lbase, pc);
        rt->try_top = tb.up;
        break;
    }
    {
        uint32_t n = t->nr;
        if (x->sp < floor + n) TRAP(rt, "WebAssembly: faltan resultados de la funcion");
        memmove(&x->st[base], &x->st[x->sp - n], (size_t)n * 8); memmove(&x->hi[base], &x->hi[x->sp - n], (size_t)n * 8); x->sp = base + n;
    }
    x->depth--;
}

/* ------------------------------------------------------------ funciones de wasm vistas desde JS */
static jv wasm_fn_native(struct jrt *rt, jv thisv, jv *args, int argc, int magic);
static jv func_wrap(struct jrt *rt, struct winst *in, uint32_t fi)
{
    if (fi >= in->m->nfuncs) return jnull();
    if (fi < in->m->nfimp) { if (in->fref[fi].in) return func_wrap(rt, in->fref[fi].in, in->fref[fi].f); return in->impf[fi]; }
    if (in->fwrap[fi].t == JT_OBJ) return in->fwrap[fi];
    char nm[16]; wu_itoa((int)fi, nm);
    jobj *o = js_native(rt, nm, wasm_fn_native, (int)in->m->types[in->m->funcs[fi].type].np, 0);
    js_arr_push(rt, o, in->self); js_arr_push(rt, o, jnum(f64_from_i64(fi)));
    in->fwrap[fi] = jobjv(o);
    return in->fwrap[fi];
}
static int is_wasm_fn(jv v, struct winst **in, uint32_t *fi)
{
    if (v.t != JT_OBJ || v.u.o->cls != JC_NATIVE || v.u.o->u.nat.f != wasm_fn_native || v.u.o->alen < 2) return 0;
    *in = (struct winst *)hget(v.u.o->el[0], HW_INST); *fi = (uint32_t)f64_to_i64(v.u.o->el[1].u.n);
    return *in != 0;
}
static jv to_js(struct jrt *rt, struct winst *in, uint8_t t, uint64_t v)
{
    switch (t) {
    case T_I32: return jnum(f64_from_i64((int32_t)(uint32_t)v));
    case T_I64: return js_big_from_i64(rt, (int64_t)v);
    case T_F32: return jnum(F32(v));
    case T_F64: { jv r; r.t = JT_NUM; r.u.n = v; return r; }
    case T_FUNCREF: return v == REF_NULL || !in ? jnull() : func_wrap(rt, in, (uint32_t)v);
    case T_V128: js_throw_err(rt, E_TYPE, "WebAssembly: un v128 no puede pasar a JavaScript");   /* SOMA_839 */
    default: return jnull();
    }
}
/* ejecuta in.fi con args de JS; deja la pila como estaba aunque salte una excepcion */
static jv run_export(struct jrt *rt, struct winst *in, uint32_t fi, jv *args, int argc)
{
    struct wex *x = in->ex; struct wtype *t = &in->m->types[in->m->funcs[fi].type];
    if (x->depth == 0) { x->sp = x->lp = 0; x->nexn = 0; }       /* SOMA_838: nada en marcha: lo que quedo de un script parado se tira */
    volatile uint32_t sp0 = x->sp, lp0 = x->lp; volatile int d0 = x->depth;
    struct jtry tb; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); tb.scope = 0; rt->try_top = &tb;
    if (__builtin_setjmp(tb.jb)) { rt->depth = tb.depth; rt->stop = tb.sstop; x->sp = sp0; x->lp = lp0; x->depth = d0; js_throw(rt, tb.exc); }
    ex_room(x, t->np + 1);
    for (uint32_t i = 0; i < t->np; i++) { uint64_t q = from_js(rt, t->p[i], (int)i < argc ? args[i] : jundef()); x->hi[x->sp] = 0; x->st[x->sp++] = q; }
    wcall(x, in, fi);
    jv res = jundef();
    if (t->nr == 1) res = to_js(rt, in, t->r[0], x->st[x->sp - 1]);
    else if (t->nr > 1) { jobj *a = js_arr_new(rt, t->nr); for (uint32_t i = 0; i < t->nr; i++) js_arr_push(rt, a, to_js(rt, in, t->r[i], x->st[x->sp - t->nr + i])); res = jobjv(a); }
    x->sp = sp0; x->lp = lp0; x->depth = d0;
    rt->try_top = tb.up;
    return res;
}
static jv wasm_fn_native(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv; (void)magic;
    struct winst *in; uint32_t fi;
    if (!is_wasm_fn(jobjv(rt->cur_native), &in, &fi)) js_throw_err(rt, E_TYPE, "WebAssembly: funcion no valida");
    return run_export(rt, in, fi, args, argc);
}

/* ------------------------------------------------------------ instanciar */
static jv hobj_of(struct jrt *rt, jv v)              /* WebAssembly.Memory/Table/Global de JS -> su objeto de C */
{
    if (v.t != JT_OBJ) return jundef();
    if (v.u.o->cls == JC_HOST) return v;
    return js_get_c(rt, v, "__h");
}
static struct wtab *tab_new(struct jrt *rt, uint32_t n, uint32_t max)
{
    if (n > WA_MAX_TABLE) js_throw_err(rt, E_RANGE, "WebAssembly: tabla demasiado grande");
    struct wtab *t = (struct wtab *)js_alloc(rt, sizeof *t); t->n = n; t->max = max;
    t->e = (struct wref *)js_alloc(rt, (n ? n : 1) * sizeof *t->e);
    return t;
}
static const char *kind_name(uint8_t k) { return k == K_FUNC ? "function" : k == K_TABLE ? "table" : k == K_MEM ? "memory" : k == K_TAG ? "tag" : "global"; }
static jv instantiate(struct jrt *rt, struct wmod *m, jv imp)
{
    struct winst *in = (struct winst *)js_alloc(rt, sizeof *in); memset(in, 0, sizeof *in);
    in->m = m; in->ex = ex_new(rt); in->self = hnew(rt, HW_INST, in);
    uint32_t nf = m->nfuncs ? m->nfuncs : 1, ng = m->nglobimp + m->nglobs;
    in->impf = (jv *)js_alloc(rt, nf * sizeof *in->impf); in->fref = (struct wref *)js_alloc(rt, nf * sizeof *in->fref); in->fwrap = (jv *)js_alloc(rt, nf * sizeof *in->fwrap);
    in->g = (struct wglob **)js_alloc(rt, (ng ? ng : 1) * sizeof *in->g);
    in->ddrop = (uint8_t *)js_alloc_atomic(rt, m->ndatas + 1); memset(in->ddrop, 0, m->ndatas + 1);
    in->edrop = (uint8_t *)js_alloc_atomic(rt, m->nelems + 1); memset(in->edrop, 0, m->nelems + 1);
    if (m->nimps && imp.t != JT_OBJ) js_throw_err(rt, E_TYPE, "WebAssembly: el modulo necesita un objeto de importaciones");
    in->tags = (struct wtagobj **)js_alloc(rt, (m->ntags ? m->ntags : 1) * sizeof *in->tags);   /* SOMA_838 */
    uint32_t fi = 0, gi = 0, ti = 0;
    for (uint32_t i = 0; i < m->nimps; i++) {
        struct wimp *im = &m->imps[i]; char msg[200];
        jv mo = js_get_c(rt, imp, im->mod);
        if (mo.t != JT_OBJ) { wu_copy(msg, "WebAssembly: falta el modulo de importacion ", sizeof msg); uint32_t l = wu_strlen(msg); wu_copy(msg + l, im->mod, sizeof msg - l); js_throw_err(rt, E_TYPE, "%s", msg); }
        jv v = js_get_c(rt, mo, im->name);
        wu_copy(msg, "WebAssembly: importacion no valida: ", sizeof msg); { uint32_t l = wu_strlen(msg); wu_copy(msg + l, im->mod, sizeof msg - l); l = wu_strlen(msg); wu_copy(msg + l, ".", sizeof msg - l); l = wu_strlen(msg); wu_copy(msg + l, im->name, sizeof msg - l); }
        switch (im->kind) {
        case K_FUNC: {
            if (!js_is_callable(v)) LERR(rt, msg);
            struct winst *oi; uint32_t of;
            if (is_wasm_fn(v, &oi, &of)) {
                if (!same_type(&m->types[im->type], &oi->m->types[oi->m->funcs[of].type])) LERR(rt, msg);
                in->fref[fi].in = oi; in->fref[fi].f = of;
            }
            in->impf[fi++] = v; break; }
        case K_MEM: {
            struct wmem *w = (struct wmem *)hget(hobj_of(rt, v), HW_MEM);
            if (w) mem_al_dia(rt, w);
            if (!w || w->pages < im->min || (im->has_max && (w->max > im->max)) || (!!w->blk != !!im->shared)) LERR(rt, msg);
            in->mem = w; break; }
        case K_TABLE: {
            struct wtab *t = (struct wtab *)hget(hobj_of(rt, v), HW_TAB);
            if (!t || t->n < im->min || (im->has_max && t->max > im->max)) LERR(rt, msg);
            in->tab = t; break; }
        case K_GLOBAL: {
            struct wglob *gc = (struct wglob *)hget(hobj_of(rt, v), HW_GLOB);
            if (gc) { if (gc->t != im->gt || gc->mut != im->gmut) LERR(rt, msg); in->g[gi++] = gc; break; }
            if (im->gmut || (v.t != JT_NUM && !js_is_big(v))) LERR(rt, msg);
            gc = (struct wglob *)js_alloc(rt, sizeof *gc); gc->t = im->gt; gc->v = from_js(rt, im->gt, v); in->g[gi++] = gc; break; }
        case K_TAG: {                                                    /* SOMA_838: la etiqueta tiene que ser la misma (identidad) */
            struct wtagobj *tg = (struct wtagobj *)hget(hobj_of(rt, v), HW_TAG);
            if (!tg || !same_type(&tg->t, &m->types[im->type])) LERR(rt, msg);
            in->tags[ti++] = tg; break; }
        }
    }
    for (; ti < m->ntags; ti++) { struct wtagobj *tg = (struct wtagobj *)js_alloc(rt, sizeof *tg); tg->t = m->types[m->tagt[ti]]; tg->h = jundef(); in->tags[ti] = tg; }
    if (m->has_mem) { uint32_t mx = m->mhas_max ? m->mmax : WA_MAX_PAGES; if (mx > WA_MAX_PAGES) mx = WA_MAX_PAGES; if (m->mmin > mx) js_throw_err(rt, E_RANGE, "WebAssembly: la memoria pedida pasa del limite de SOMA (64 MiB)"); in->mem = m->mshared ? mem_new_comp(rt, m->mmin, mx) : mem_new(rt, m->mmin, mx); }
    if (m->has_table) in->tab = tab_new(rt, m->tmin, m->thas_max ? m->tmax : WA_MAX_TABLE);
    for (uint32_t i = 0; i < m->nglobs; i++) {
        struct wglob *gc = (struct wglob *)js_alloc(rt, sizeof *gc); gc->t = m->globs[i].t; gc->mut = m->globs[i].mut;
        if (m->globs[i].init_kind == 1 && m->globs[i].init >= gi) CERR(rt, "WebAssembly: global.get de una global que no existe");
        gc->v = const_val(in, m->globs[i].init_kind, m->globs[i].init);
        gc->vh = m->globs[i].init_kind == 1 ? (m->globs[i].init < gi && in->g[m->globs[i].init] ? in->g[m->globs[i].init]->vh : 0) : m->globs[i].inith;
        in->g[gi++] = gc;
    }
    /* segmentos: primero se comprueban todos (una instancia a medias no debe tocar una tabla o memoria compartida) */
    for (uint32_t i = 0; i < m->nelems; i++) {
        struct welem *e = &m->elems[i]; if (e->mode != 0) { if (e->mode == 2) in->edrop[i] = 1; continue; }
        uint32_t off = (uint32_t)const_val(in, e->off_kind, e->off);
        if (!in->tab || (uint64_t)off + e->n > in->tab->n) TRAP(rt, "WebAssembly: segmento de tabla fuera de la tabla");
    }
    struct jbuf *jb = mem_jb(in->mem);
    for (uint32_t i = 0; i < m->ndatas; i++) {
        struct wdata *d = &m->datas[i]; if (!d->active) continue;
        uint32_t off = (uint32_t)const_val(in, d->off_kind, d->off);
        if (!jb || (uint64_t)off + d->len > jb->len) TRAP(rt, "WebAssembly: segmento de datos fuera de la memoria");
    }
    for (uint32_t i = 0; i < m->nelems; i++) {
        struct welem *e = &m->elems[i]; if (e->mode != 0) continue;
        uint32_t off = (uint32_t)const_val(in, e->off_kind, e->off);
        for (uint32_t k = 0; k < e->n; k++) { uint32_t f = e->f[k]; if (f == REF_NULL || f >= m->nfuncs) in->tab->e[off + k].in = 0; else { in->tab->e[off + k].in = in; in->tab->e[off + k].f = f; } }
        in->edrop[i] = 1;
    }
    for (uint32_t i = 0; i < m->ndatas; i++) {
        struct wdata *d = &m->datas[i]; if (!d->active) continue;
        uint32_t off = (uint32_t)const_val(in, d->off_kind, d->off);
        if (d->len) memcpy(jb->d + off, m->b + d->pos, d->len);
        in->ddrop[i] = 1;
    }
    if (m->has_start) (void)run_export(rt, in, m->start, 0, 0);
    jobj *out = js_arr_new(rt, m->nexps);
    for (uint32_t i = 0; i < m->nexps; i++) {
        struct wexp *e = &m->exps[i]; jv val = jundef();
        if (e->kind == K_FUNC) val = func_wrap(rt, in, e->idx);
        else if (e->kind == K_MEM) { if (in->mem->h.t != JT_OBJ) in->mem->h = hnew(rt, HW_MEM, in->mem); val = in->mem->h; }
        else if (e->kind == K_TABLE) { if (in->tab->h.t != JT_OBJ) in->tab->h = hnew(rt, HW_TAB, in->tab); val = in->tab->h; }
        else if (e->kind == K_TAG) { struct wtagobj *tg = in->tags[e->idx]; if (tg->h.t != JT_OBJ) tg->h = hnew(rt, HW_TAG, tg); val = tg->h; }
        else { struct wglob *gc = in->g[e->idx]; if (gc->h.t != JT_OBJ) gc->h = hnew(rt, HW_GLOB, gc); val = gc->h; }
        jobj *t = js_arr_new(rt, 3); js_arr_push(rt, t, jstrv(js_str_cstr(rt, e->name))); js_arr_push(rt, t, jstrv(js_str_cstr(rt, kind_name(e->kind)))); js_arr_push(rt, t, val);
        js_arr_push(rt, out, jobjv(t));
    }
    return jobjv(out);
}

/* ------------------------------------------------------------ __wasm */
enum { W_VALIDATE = 0, W_COMPILE, W_IMPORTS, W_EXPORTS, W_INST, W_MEMNEW, W_MEMBUF, W_MEMGROW, W_TABNEW, W_TABLEN, W_TABGET, W_TABSET, W_TABGROW,
       W_GLOBNEW, W_GLOBGET, W_GLOBSET, W_ERRORS, W_TAGNEW, W_EXCNEW, W_EXCARG, W_EXCIS, W_TAGTIPO, W_BYTES, W_MEMINFO, W_MEMDESAB };   /* SOMA_838: Tag y Exception */
static uint8_t type_of_name(struct jrt *rt, jv v)
{
    jstr *s = js_tostr(rt, v); const char *d = s->d; uint32_t n = s->len;
    if (n == 3 && !memcmp(d, "i32", 3)) return T_I32;
    if (n == 3 && !memcmp(d, "i64", 3)) return T_I64;
    if (n == 3 && !memcmp(d, "f32", 3)) return T_F32;
    if (n == 3 && !memcmp(d, "f64", 3)) return T_F64;
    js_throw_err(rt, E_TYPE, "WebAssembly.Global: tipo no admitido");
}
static jv wasm_op(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv;
    switch (magic) {
    case W_VALIDATE: case W_COMPILE: {
        const uint8_t *p; uint32_t n;
        if (!js_bin_bytes(ARG(0), &p, &n)) js_throw_err(rt, E_TYPE, "WebAssembly: se esperaba un ArrayBuffer o un array tipado");
        if (magic == W_COMPILE) return hnew(rt, HW_MOD, decode(rt, p, n));
        struct jtry tb; tb.up = rt->try_top; tb.depth = rt->depth; tb.sstop = rt->stop; JTRY_BC(rt, tb); tb.scope = 0; rt->try_top = &tb;
        if (__builtin_setjmp(tb.jb)) { rt->depth = tb.depth; rt->stop = tb.sstop; return jbool(0); }
        (void)decode(rt, p, n); rt->try_top = tb.up; return jbool(1);
    }
    case W_IMPORTS: case W_EXPORTS: {
        struct wmod *m = (struct wmod *)hget(ARG(0), HW_MOD); if (!m) js_throw_err(rt, E_TYPE, "WebAssembly.Module: se esperaba un modulo");
        uint32_t n = magic == W_IMPORTS ? m->nimps : m->nexps; jobj *out = js_arr_new(rt, n);
        for (uint32_t i = 0; i < n; i++) {
            jobj *t = js_arr_new(rt, 3);
            if (magic == W_IMPORTS) { js_arr_push(rt, t, jstrv(js_str_cstr(rt, m->imps[i].mod))); js_arr_push(rt, t, jstrv(js_str_cstr(rt, m->imps[i].name))); js_arr_push(rt, t, jstrv(js_str_cstr(rt, kind_name(m->imps[i].kind)))); }
            else { js_arr_push(rt, t, jstrv(js_str_cstr(rt, m->exps[i].name))); js_arr_push(rt, t, jstrv(js_str_cstr(rt, kind_name(m->exps[i].kind)))); }
            js_arr_push(rt, out, jobjv(t));
        }
        return jobjv(out);
    }
    case W_INST: {
        struct wmod *m = (struct wmod *)hget(ARG(0), HW_MOD); if (!m) js_throw_err(rt, E_TYPE, "WebAssembly.Instance: se esperaba un modulo");
        return instantiate(rt, m, ARG(1));
    }
    case W_MEMNEW: {
        uint32_t ini = f64_to_u32(js_tonum(rt, ARG(0))); f64 mxv = js_tonum(rt, ARG(1)); uint32_t mx = f64_lt(mxv, 0) ? WA_MAX_PAGES : f64_to_u32(mxv);
        if (mx < ini) js_throw_err(rt, E_RANGE, "WebAssembly.Memory: maximo menor que el inicial");
        if (js_truthy(ARG(2))) {                                        /* SOMA_841_HILOS */
            if (f64_lt(mxv, 0)) js_throw_err(rt, E_TYPE, "WebAssembly.Memory: una memoria compartida necesita maximum");
            struct wmem *w = mem_new_comp(rt, ini, mx); w->h = hnew(rt, HW_MEM, w); return w->h;
        }
        struct wmem *w = mem_new(rt, ini, mx > WA_MAX_PAGES ? WA_MAX_PAGES : mx); w->h = hnew(rt, HW_MEM, w); return w->h;
    }
    case W_MEMBUF: { struct wmem *w = (struct wmem *)hget(ARG(0), HW_MEM); if (!w) js_throw_err(rt, E_TYPE, "WebAssembly.Memory no valida"); mem_al_dia(rt, w); return jobjv(w->buf); }
    case W_MEMINFO: { struct wmem *w = (struct wmem *)hget(ARG(0), HW_MEM); if (!w) js_throw_err(rt, E_TYPE, "WebAssembly.Memory no valida"); return jnum(f64_from_i64(w->max)); }
    case W_MEMDESAB: {                                                   /* memDeSab(sab, max): la memoria compartida que llego en un mensaje */
        jv v = ARG(0); struct jbuf *jb = v.t == JT_OBJ && v.u.o->cls == JC_ABUF ? (struct jbuf *)v.u.o->u.host.p : 0;
        if (!jb || !jb->blk || jb->blk->cap % WA_PAGE) js_throw_err(rt, E_TYPE, "WebAssembly.Memory: SharedArrayBuffer no valido");
        struct wmem *w = mem_de_bloque(rt, jb->blk, f64_to_u32(js_tonum(rt, ARG(1)))); w->h = hnew(rt, HW_MEM, w); return w->h;
    }
    case W_MEMGROW: {
        struct wmem *w = (struct wmem *)hget(ARG(0), HW_MEM); if (!w) js_throw_err(rt, E_TYPE, "WebAssembly.Memory no valida");
        int32_t o = mem_grow(rt, w, f64_to_u32(js_tonum(rt, ARG(1)))); if (o < 0) js_throw_err(rt, E_RANGE, "WebAssembly.Memory.grow: pasa del maximo");
        return jnum(f64_from_i64(o));
    }
    case W_TABNEW: {
        uint32_t ini = f64_to_u32(js_tonum(rt, ARG(0))); f64 mxv = js_tonum(rt, ARG(1)); uint32_t mx = f64_lt(mxv, 0) ? WA_MAX_TABLE : f64_to_u32(mxv);
        if (mx < ini) js_throw_err(rt, E_RANGE, "WebAssembly.Table: maximo menor que el inicial");
        struct wtab *t = tab_new(rt, ini, mx); t->h = hnew(rt, HW_TAB, t); return t->h;
    }
    case W_TABLEN: case W_TABGET: case W_TABSET: case W_TABGROW: {
        struct wtab *t = (struct wtab *)hget(ARG(0), HW_TAB); if (!t) js_throw_err(rt, E_TYPE, "WebAssembly.Table no valida");
        if (magic == W_TABLEN) return jnum(f64_from_i64(t->n));
        uint32_t i = f64_to_u32(js_tonum(rt, ARG(1)));
        if (magic == W_TABGROW) {
            uint64_t nn = (uint64_t)t->n + i; if (nn > t->max || nn > WA_MAX_TABLE) js_throw_err(rt, E_RANGE, "WebAssembly.Table.grow: pasa del maximo");
            struct wref *ne = (struct wref *)js_alloc(rt, (uint32_t)(nn ? nn : 1) * sizeof *ne); memcpy(ne, t->e, (size_t)t->n * sizeof *ne);
            uint32_t old = t->n; t->e = ne; t->n = (uint32_t)nn; return jnum(f64_from_i64(old));
        }
        if (i >= t->n) js_throw_err(rt, E_RANGE, "WebAssembly.Table: indice fuera de la tabla");
        if (magic == W_TABGET) return t->e[i].in ? func_wrap(rt, t->e[i].in, t->e[i].f) : jnull();
        jv f = ARG(2); struct winst *oi; uint32_t of;
        if (f.t == JT_NULL || f.t == JT_UNDEF) { t->e[i].in = 0; return jundef(); }
        if (!is_wasm_fn(f, &oi, &of)) js_throw_err(rt, E_TYPE, "WebAssembly.Table.set: solo funciones de WebAssembly");
        t->e[i].in = oi; t->e[i].f = of; return jundef();
    }
    case W_GLOBNEW: {
        uint8_t ty = type_of_name(rt, ARG(0));
        struct wglob *gc = (struct wglob *)js_alloc(rt, sizeof *gc); gc->t = ty; gc->mut = js_truthy(ARG(1)) ? 1 : 0;
        gc->v = ARG(2).t == JT_UNDEF ? 0 : from_js(rt, ty, ARG(2)); gc->h = hnew(rt, HW_GLOB, gc); return gc->h;
    }
    case W_GLOBGET: case W_GLOBSET: {
        struct wglob *gc = (struct wglob *)hget(ARG(0), HW_GLOB); if (!gc) js_throw_err(rt, E_TYPE, "WebAssembly.Global no valida");
        if (magic == W_GLOBGET) return to_js(rt, 0, gc->t, gc->v);
        if (!gc->mut) js_throw_err(rt, E_TYPE, "WebAssembly.Global: no se puede cambiar (no es mutable)");
        gc->v = from_js(rt, gc->t, ARG(1)); return jundef();
    }
    case W_TAGNEW: {                                                     /* SOMA_838: tagNew(['i32', ...]) */
        jv ps = ARG(0); if (ps.t != JT_OBJ) js_throw_err(rt, E_TYPE, "WebAssembly.Tag: faltan los parametros");
        uint32_t n = (uint32_t)f64_to_i32(js_tonum(rt, js_get(rt, ps, rt->s_length))); if (n > 1000) js_throw_err(rt, E_RANGE, "WebAssembly.Tag: demasiados parametros");
        struct wtagobj *tg = (struct wtagobj *)js_alloc(rt, sizeof *tg); tg->t.np = n; tg->t.nr = 0;
        tg->t.p = (uint8_t *)js_alloc_atomic(rt, n + 1); tg->t.r = tg->t.p + n;
        for (uint32_t i = 0; i < n; i++) { tg->t.p[i] = type_of_name(rt, js_getv(rt, ps, jnum(i))); }
        tg->h = hnew(rt, HW_TAG, tg); return tg->h;
    }
    case W_EXCNEW: {                                                     /* excNew(tag, [valores]) */
        struct wtagobj *tg = (struct wtagobj *)hget(ARG(0), HW_TAG); if (!tg) js_throw_err(rt, E_TYPE, "WebAssembly.Exception: se esperaba un WebAssembly.Tag");
        jv vs = ARG(1); uint32_t n = vs.t == JT_OBJ ? (uint32_t)f64_to_i32(js_tonum(rt, js_get(rt, vs, rt->s_length))) : 0;
        if (n != tg->t.np) js_throw_err(rt, E_TYPE, "WebAssembly.Exception: el numero de valores no es el de la etiqueta");
        uint64_t *v = (uint64_t *)js_alloc_atomic(rt, (n ? n : 1) * 8);
        for (uint32_t i = 0; i < n; i++) v[i] = from_js(rt, tg->t.p[i], js_getv(rt, vs, jnum(i)));
        return exc_nueva(rt, tg, v, 0);
    }
    case W_EXCARG: case W_EXCIS: {                                       /* excArg(exc, tag, i) / excIs(exc, tag) */
        struct wexc *e = (struct wexc *)hget(ARG(0), HW_EXC); struct wtagobj *tg = (struct wtagobj *)hget(ARG(1), HW_TAG);
        if (!e || !tg) js_throw_err(rt, E_TYPE, "WebAssembly.Exception: se esperaba una excepcion y su etiqueta");
        if (magic == W_EXCIS) return jbool(e->tag == tg);
        if (e->tag != tg) js_throw_err(rt, E_TYPE, "WebAssembly.Exception.getArg: la etiqueta no es la de la excepcion");
        uint32_t i = (uint32_t)f64_to_i32(js_tonum(rt, ARG(2)));                 /* el prelude ya lo pasa por >>> 0 */
        if (i >= e->n) js_throw_err(rt, E_RANGE, "WebAssembly.Exception.getArg: indice fuera de rango");
        return to_js(rt, 0, tg->t.p[i], e->v[i]);
    }
    case W_TAGTIPO: {                                                    /* tagType(tag) -> ['i32', ...] */
        struct wtagobj *tg = (struct wtagobj *)hget(ARG(0), HW_TAG); if (!tg) js_throw_err(rt, E_TYPE, "WebAssembly.Tag no valida");
        jobj *a = js_arr_new(rt, tg->t.np);
        for (uint32_t i = 0; i < tg->t.np; i++) { uint8_t t = tg->t.p[i]; js_arr_push(rt, a, jstrv(js_str_cstr(rt, t == T_I32 ? "i32" : t == T_I64 ? "i64" : t == T_F32 ? "f32" : t == T_F64 ? "f64" : t == T_FUNCREF ? "anyfunc" : "externref"))); }
        return jobjv(a);
    }
    case W_BYTES: {                                                      /* SOMA_840: los bytes de un modulo (para mandarlo a un worker) */
        struct wmod *m = (struct wmod *)hget(ARG(0), HW_MOD); if (!m) js_throw_err(rt, E_TYPE, "WebAssembly.Module: se esperaba un modulo");
        return jobjv(js_bin_u8_new(rt, m->b, m->len));
    }
    case W_ERRORS:
        if (thisv.t == JT_OBJ) { static const char *const K[3] = { "__e0", "__e1", "__e2" }; for (int i = 0; i < 3; i++) js_def(rt, thisv.u.o, js_intern_c(rt, K[i]), ARG(i), 0); }
        return jundef();
    }
    return jundef();
}
#if defined(WEB_HOST_TEST)
int g_jwasm_off;
#endif
int js_wasm_on(void)
{
#if defined(WEB_HOST_TEST)
    return !g_jwasm_off;
#elif defined(__x86_64__)
    extern int bootinfo_disabled(const char *name);
    static int v = -1; if (v < 0) v = bootinfo_disabled("wasm") ? 0 : 1;
    return v;
#else
    return 1;
#endif
}
void js_wasm_init(struct jrt *rt)
{
    if (!js_wasm_on() || !js_bin_on()) return;
    static const char *const N[] = { "validate", "compile", "imports", "exports", "instantiate", "memNew", "memBuf", "memGrow", "tabNew", "tabLen", "tabGet", "tabSet",
                                     "tabGrow", "globNew", "globGet", "globSet", "setErrors", "tagNew", "excNew", "excArg", "excIs", "tagType", "bytes", "memInfo", "memDeSab" };
    jobj *o = js_obj_new(rt, rt->p_object);
    for (int i = 0; i <= W_MEMDESAB; i++) js_method(rt, o, N[i], wasm_op, 3, i);
    js_def(rt, rt->global, js_intern_c(rt, "__wasm"), jobjv(o), 0);
}
