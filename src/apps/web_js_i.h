#ifndef SOMA_WEB_JS_I_H
#define SOMA_WEB_JS_I_H
#include "web_js.h"
#include "web_f64.h"
#include "web_util.h"

typedef struct jstr { uint32_t len, hash; uint32_t u16; /* SOMA_185: unidades UTF-16 + 1 (0 = sin calcular) */ uint8_t interned;
    uint8_t solo, comp, part; uint32_t cap;   /* part: SOMA_971, copia con los pares partidos (solo en web_js_regex.c) */    /* SOMA_524_CADENAS: solo = la tiene una sola variable y nadie mas la ha visto; cap = bytes de d (0 = justos) */
    char *d;   /* SOMA_968_CADENAS: el texto va justo detras (casi siempre) o en un bufer compartido (struct jcomp) */
    } jstr;
/* SOMA_968_CADENAS: bufer que comparten las cadenas largas que crecen por el final: s, s + x, s + x + y... son cabeceras de 48 bytes
 * que miran a los mismos bytes. El texto de una cadena nunca cambia: solo se escribe detras de lo usado. */
struct jcbuf { uint32_t usado, cap; char d[1]; };
struct jcomp { jstr s; struct jcbuf *b; };
typedef struct jobj jobj;
typedef struct jv { uint8_t t; union { f64 n; int b; jstr *s; jobj *o; } u; } jv;
enum { JT_UNDEF = 0, JT_NULL, JT_BOOL, JT_NUM, JT_STR, JT_OBJ };

enum { JC_OBJECT = 0, JC_ARRAY, JC_FUNC, JC_NATIVE, JC_ERROR, JC_DATE, JC_REGEXP, JC_PROMISE, JC_MAP, JC_SET, JC_HOST, JC_BOOL, JC_NUMBER, JC_STRING, JC_ARGS, JC_BOUND, JC_GEN, JC_ABUF, JC_TYPED, JC_DVIEW, JC_PROXY, JC_BIGINT };
enum { JP_ENUM = 1, JP_ACC = 2, JP_RO = 4, JP_NOCONF = 8 };
/* SOMA_1004_FORMAS: un objeto guarda solo sus valores; los nombres y atributos de sus propiedades estan en una «forma» que comparten todos los que se
 * han llenado igual (como en los demas motores). tabla: los nombres de una rama, compartidos por sus formas (cada una usa los n primeros).
 * propia: de un solo objeto (se borraron o cambiaron propiedades, o tiene muchas). Un accesor guarda en su valor un struct jacc. */
struct jtabla { jstr **k; uint8_t *fl; uint32_t *ix; uint32_t usado, cap, icap; };
struct jclaves { uint32_t n; jv k[]; };      /* SOMA_1313_CLAVES: las claves que se ven al recorrer un objeto con esta forma, ya en orden */
struct jforma { struct jtabla *t; uint32_t n; uint8_t propia, sf, pide; jstr *sk; uintptr_t sig; struct jforma *de; struct jforma **mas; uint32_t nmas, cmas; struct jclaves *cl; };      /* SOMA_1125: sig (con los bits del reves) y mas (de las que no se miran) no sujetan a nadie: js_formas_poda */
#define FO_SIG(f) ((struct jforma *)~(f)->sig)      /* sk, sf -> sig: la siguiente mas corriente; mas: las demas; de: de cual sale (SOMA_1038) */
struct jacc { jv get, set; };
#define ES_SIM(s) ((s)->d[0] == '\377' && (s)->len > 2 && (s)->d[1] == '\376')   /* los simbolos son textos con esta marca */
struct jprop { jstr *key; jv val; jv set; uint8_t flags; };               /* copia de una propiedad, para mirarla */

struct jrt;
typedef jv (*jnative)(struct jrt *rt, jv thisv, jv *args, int argc, int magic);

struct jdyn {
    jv (*get)(struct jrt *rt, jobj *o, jstr *key, int *found);
    void (*put)(struct jrt *rt, jobj *o, jstr *key, jv val);
    int (*del)(struct jrt *rt, jobj *o, jstr *key);
    int (*has)(struct jrt *rt, jobj *o, jstr *key);
    jobj *(*keys)(struct jrt *rt, jobj *o);
    void (*fresca)(struct jrt *rt, jobj *o);                       /* SOMA_971: pone al dia una lista viva (children, getElementsBy...) antes de mirarla */
    jv (*named)(struct jrt *rt, jobj *o, jstr *key, int *found);   /* SOMA_187A: document.<nombre> (formularios, imagenes...) cuando la propiedad no existe */
    jv (*global)(struct jrt *rt, jstr *key, int *found);           /* SOMA_959: window.<id> y el id suelto, cuando no hay otra cosa con ese nombre */
};
struct scope;
/* SOMA_971_LISTAS: NodeList y HTMLCollection: guardan sus nodos como arguments (el[]) pero no son Array; flag 4 = lista del DOM */
#define LISTA_AL_DIA(rt, o) do { if ((o)->cls == JC_ARGS && ((o)->flag & 4) && (rt)->dyn) (rt)->dyn->fresca((rt), (o)); } while (0)
struct jn;
/* SOMA_968_MAPAS: borrar en un Map o un Set deja un hueco (clave JT_HUECO) y, cuando hay demasiados, se juntan las entradas. Quien iba por la
 * mitad (for-of, forEach, un iterador guardado) sabe donde queda su sitio por esta cadena de cambios: cada uno apunta al cambio que aun no
 * ha pasado; al pasar se rellena y sigue el siguiente. Los viejos se van con el ultimo iterador que los mira. */
struct jhueco { struct jhueco *sig; uint32_t *q; uint32_t n; };   /* q: que entradas (en orden) se quitaron; n = ~0: todas (clear) */
#define JT_HUECO 0x7F
struct jobj {
    uint8_t cls, frozen, extensible, flag; int16_t magic; uint16_t lee;   /* lee (JC_NATIVE): SOMA_1009: 1 lee una propiedad, 2 la escribe: la misma funcion, segun traiga argumento */
    jobj *proto; struct jforma *fo; jv *pv; uint32_t np, cap;            /* SOMA_1004: pv: los np valores, en el orden de fo */
    jv *el; uint32_t alen, acap;                         /* array / map entries / args */
    union {
        struct { struct jn *node; struct scope *env; struct jfx *x; } fn;       /* x: casi nunca: FN_CASA y FN_CLASE */
        struct { jnative f; } nat;
        struct { int kind; uint32_t gen; void *p; } host;   /* gen: SOMA_971, listas vivas del documento */
        struct { struct jhueco *c; } it;                    /* un iterador de Map o Set (SOMA_968) */
        struct { f64 t; } date;
        struct { uint32_t *h; struct jhueco *cam; uint32_t hcap, hcount, huecos; } map;   /* SOMA 189: indice de claves de Map/Set (hcount = entradas indexadas; ~0 = rehacer) */
        struct { uint32_t n; int neg; uint32_t *d; } big;   /* SOMA_968: BigInt sin limite (web_js_big.c) */
        struct { void *prog; jstr *src; jstr *flags; } re;
        struct { int state, handled; jv value; } prom;
    } u;
};
/* SOMA_1344_MENOS_MEMORIA: un objeto ocupa segun lo que es (js_obj_cls): 64 octetos los corrientes, las listas y las funciones del navegador; 80 las funciones; 96 los mapas; eran 112 todos. En los de 64 solo
 * existen los ocho primeros octetos de u, a cero: por eso en cada uno va delante lo que se mira sin saber todavia que es (kind, node, state) */
struct jfx { jobj *home; struct jn *cls; };
#define FN_CASA(o) ((o)->u.fn.x ? (o)->u.fn.x->home : 0)
#define FN_CLASE(o) ((o)->u.fn.x ? (o)->u.fn.x->cls : 0)
void js_fn_x(struct jrt *rt, jobj *f, jobj *home, struct jn *cls);

/* ---------- AST ---------- */
enum {
    N_NUM = 1, N_STR, N_TPL, N_REGEX, N_IDENT, N_THIS, N_NULL, N_TRUE, N_FALSE, N_UNDEF, N_ARRAY, N_OBJECT, N_PROP, N_FUNC, N_CLASS,
    N_UNARY, N_UPDATE, N_BINARY, N_LOGICAL, N_ASSIGN, N_COND, N_CALL, N_NEW, N_MEMBER, N_SEQ, N_SPREAD, N_AWAIT, N_SUPER, N_ARGS, N_HOLE, N_TAGGED, N_NEWTARGET,
    N_VAR, N_EXPR, N_BLOCK, N_IF, N_FOR, N_FORIN, N_FOROF, N_WHILE, N_DO, N_RETURN, N_BREAK, N_CONTINUE, N_THROW, N_TRY, N_SWITCH, N_CASE,
    N_LABEL, N_EMPTY, N_FUNCDECL, N_CLASSDECL, N_PROGRAM, N_DECL, N_YIELD, N_WITH, N_CUANTOS
};
enum { NF_ARROW = 1, NF_ASYNC = 2, NF_EXPRBODY = 4, NF_METHOD = 8, NF_GETTER = 16, NF_SETTER = 32, NF_STATIC = 64, NF_CTOR = 128, NF_DERIVED = 256,
       NF_COMPUTED = 512, NF_SHORT = 1024, NF_OPT = 2048, NF_PAREN = 4096, NF_FIELD = 8192, NF_CADENA = 16384, NF_GEN = 32768 };
/* SOMA_1038: NF_CADENA (N_MEMBER y N_CALL): mas adentro de la cadena hay un "?.". ES_CADENA: si e se corta, se corta tambien lo que cuelga de el; (a?.b).c no */
#define ES_CADENA(e) (((e)->t == N_MEMBER || (e)->t == N_CALL) && ((e)->fl & (NF_OPT | NF_CADENA)) && !((e)->fl & NF_PAREN))
struct jvar { jstr *name; jv v; uint8_t kind, solo; };       /* kind: 0 var, 1 let, 2 const. solo: SOMA_1038: v es una cadena que solo tiene esta variable (jstr.solo): al leerla deja de serlo */
/* SOMA_974_AMBITOS: lo que declara un bloque o el cuerpo de una funcion con let, const, class o function, ya puesto como tiene que estar al entrar
 * (sin valor todavia: leerlo antes de su linea es un error). Asi cada variable esta siempre en el mismo sitio y no hay que buscarla */
struct jlx { int cuenta, nv, cap, fn; struct jvar *v; };
struct jprv { struct jprv *up; int n, tope; jstr **nom, **real; };   /* SOMA_1010: los de una clase: como se escriben y como se guardan (#x de dos clases son dos cosas distintas) */
struct bcfn; struct bcf;      /* SOMA_1314_INSTRUCCIONES: web_js_bc_comp.inc y web_js_bc_maq.inc */
struct jic { void *p; uint64_t num; };      /* donde estaba una propiedad la ultima vez (son los dos ultimos campos de struct jn) */
#define JIC(n) ((struct jic *)(void *)&(n)->p)
struct jfi { struct jn *solo; struct bcfn *bc, *bcc;      /* bc: 0 sin decidir, 1 por el arbol; bcc: el cuerpo de un generador o una async, que no se puede llamar sin mas */
    struct jlx *lx; uint8_t dinamico, casa, facil;   /* dinamico: tiene un eval directo: pueden aparecer variables en cualquier momento */
    jstr **vn; int nvn; int ncap; int vcap; jstr **vh; uint32_t vhcap;   /* SOMA_850: capacidad de vn e indice de nombres (add_var) */
    uint8_t uso, fijo; int nvn0, ncap0; const char *pz0;    /* SOMA_1123: cuando se llamo por ultima vez (rt->epoca); 1 = su analisis no se puede soltar; como estaba antes de analizarla (web_js_perezoso.inc) */
    struct jprv *prv;                                      /* SOMA_1010: los nombres #privados que valen en su cuerpo, si aun no se ha analizado */
    const char *pz, *pz_fin; int pz_lin; uint16_t pz_fl; uint8_t pz_strict;   /* SOMA_973_PEREZOSO: el cuerpo, si aun no se ha analizado (web_js_perezoso.inc) */
    int has_closure; int uses_args; jstr *name; const char *src; uint32_t srclen; int nparams; int has_await; int nvp, prm_set;   /* SOMA_971: parametros en vn; alguno se cambia dentro (arguments los sigue) */ int strict; /* SOMA 188B: codigo estricto ('use strict', clases) */ };
struct jn {
    uint8_t t, op; uint16_t fl; int line;
#ifdef WJS_DEBUG_COL
    int col;                       /* solo en pruebas del anfitrion: columna para depurar codigo minificado */
#endif
    int ival; struct jn *a, *b, *next;
    jstr *str;
    union { struct jn *c; void *p; };       /* SOMA_1004: 64 octetos y no 80 (una web grande tiene un millon). c: if, for, try, ?: y campos de clase; p: los demas */
    union { struct jn *d; f64 num; };       /* d: for y try; num: numeros e identificadores (donde se encontro) */
};

#define NB_PILA 1                       /* SOMA_974: (fl de un bloque, bucle o try) nadie de dentro crea funciones: su ambito puede ir en la pila */
#define VAR_VACIA 0x5A5A                /* let, const o class antes de su linea */
/* SOMA_997_ENLACES: lo que un modulo importa es la variable del otro, no una copia: en su sitio hay un enlace (JT_ENLACE; nunca sale de ahi) */
#define JT_ENLACE 0x7E
struct jenl { jobj *ns; jstr *key; struct scope *s; uint32_t i; };       /* de que modulo y con que nombre; donde esta la variable, cuando se sabe */
enum { B_ADD = 1, B_SUB, B_MUL, B_DIV, B_MOD, B_EXP, B_EQ, B_NE, B_SEQ, B_SNE, B_LT, B_GT, B_LE, B_GE, B_SHL, B_SHR, B_USHR, B_AND, B_OR, B_XOR, B_INSTANCEOF, B_IN, B_LAND, B_LOR, B_NULLISH };

/* ---------- ambito ---------- */
/* SOMA_1028_AMBITOS: capt = alguna funcion creada dentro lo tiene (o tiene a uno de dentro): vive lo que ella. Sin capt, al acabar la llamada o el bloque no lo tiene nadie */
struct scope {
    struct scope *parent; struct jvar *vars; uint32_t *hidx;      /* hidx, hcap: SOMA 189: indice por nombre para ambitos grandes (la busqueda lineal era el 23 % del tiempo en Google) */
    uint32_t n, cap, hcap;                                        /* SOMA 189: 32 bits (el modulo principal de YouTube declara mas de 65535 nombres en una funcion) */
    uint8_t is_fn, arrow, heap, capt, has_with, con_args, corto;  /* con_args (SOMA_1131): 2 = usa arguments y todavia no se ha creado. has_with: SOMA_188: sentencia with (el bit se hereda: sin with en la cadena no cuesta nada) */
    uint32_t tam;                                                 /* SOMA_1344: lo que se pidio para el, con sus variables detras. corto: es de un bloque o de una flecha y lo que sigue no existe */
    jv this_v; jobj *callee; jv *argv; int argc; jobj *newtarget; jobj *home; jobj *with_obj;
};
#define SCOPE_CORTO ((uint32_t)offsetof(struct scope, this_v))

struct jtimer { struct jtimer *next; int id; uint64_t due; uint32_t interval; int repeat; jv fn; jv *args; int nargs; };
struct jmicro { struct jmicro *next; jv fn; jv a, b; int kind; jobj *prom; };

/* interrupcion estructurada */
struct jtry { struct jtry *up; void *jb[5]; jv exc; int depth; char *sstop; struct scope *scope; struct bcf *fr; uint32_t ses; };      /* fr, ses (SOMA_1314): que llamadas traducidas habia al ponerlo, y en que reanudacion de corrutina */
#define JTRY_BC(rt, tb) ((tb).fr = (rt)->fr, (tb).ses = (rt)->ses)

/* SOMA_968_CORRUTINAS: cuantas pilas (CO_REPARTE; hasta CO_HUECOS si estan todas en marcha a la vez) de corrutina hay de verdad. Se reparten: la que no cabe espera con su parte usada guardada aparte */
#if defined(__has_feature)
#if __has_feature(address_sanitizer) && !defined(__SANITIZE_ADDRESS__)
#define __SANITIZE_ADDRESS__ 1                /* clang no lo define */
#endif
#endif
#if defined(__SANITIZE_ADDRESS__)
#define CO_REPARTE 256
#else
#define CO_REPARTE 32
#endif
#define CO_HUECOS 400
#define JS_TRAZA 400                  /* SOMA_1008: funciones activas que salen en Error.stack (eran 40: con React salian las de fuera) */
#define JS_FUENTES 256u              /* y scripts de los que se sabe el nombre */
struct jrt {
    struct wjs *js;
    struct wa_arena ar; uint32_t heap_cap;
    char *sstack, *stop, *send;
    jv *rp, *rp_fin; struct jfi *bc_en; struct bcf *frs, *fr, *fr_lanza, *ses_fr; uint32_t ses, ses_n; int ses_cu;      /* SOMA_1314: registros y marcos de las funciones traducidas; ses: la reanudacion de corrutina en marcha (0: ninguna); ses_fr: hasta que marco llega lo de fuera de ella (ses_cu: ese ya es el del cuerpo de la corrutina) */
    struct jtry *try_top; int depth; uint32_t steps; uint32_t step_limit; int halted; char errbuf[256]; char sint[72]; jobj *sint_e;
    struct wkr *wk_list, *wk_yo; uint32_t wk_next;            /* SOMA_840_WEB_WORKERS: los workers que creo este motor; wk_yo si es uno */
    struct wshared **sab; uint32_t nsab, csab;                  /* SOMA_841_HILOS: bloques compartidos que este motor tiene retenidos */
    uint32_t wa_next; int wk_bombeo; uint64_t wk_asiste;        /* SOMA_841: ids de waitAsync, profundidad del bombeo, ultima ayuda */
    jobj *global; struct scope *gscope;
    jobj *p_object, *p_function, *p_array, *p_string, *p_number, *p_boolean, *p_error, *p_date, *p_regexp, *p_promise, *p_map, *p_set, *p_iter, *p_symbol, *p_bigint;
    jobj *p_errs[8];
    jobj *limpio;                                             /* SOMA_1009: las funciones del navegador tal como eran antes de los scripts de la pagina: las que usa su propio JavaScript */
    uint32_t nprv;                                            /* SOMA_1010: clases con nombres privados que se llevan leidas */
    uint8_t ingles;                                           /* SOMA_1324: es una pagina web: los errores, con las palabras de Chrome */
    uint8_t de_casa;                                          /* SOMA_1008: lo que se analiza ahora es del navegador (web_js_*.js): sus funciones se presentan como [native code] */
    jobj *re_nat[6]; jv re_gen; struct jforma *re_fo; int re_ix[6];   /* SOMA_1006: exec y Symbol.replace, match... de fabrica, y donde estan */
    jstr **itab; uint32_t itab_cap, itab_n;
    jstr *s_length, *s_prototype, *s_constructor, *s_proto, *s_name, *s_message, *s_empty, *s_undefined, *s_null, *s_true, *s_false, *s_object, *s_function,
         *s_number, *s_string, *s_boolean, *s_nan, *s_stack, *s_then, *s_value, *s_done, *s_next, *s_index, *s_input, *s_get, *s_set, *s_iter, *s_arguments, *s_callee;
    jstr *s_chars[128];
    struct jtimer *timers, *timers_tail; int next_timer; uint64_t now;
    struct jmicro *mhead, *mtail;
    const struct wjs_host *host; struct wdoc *doc;
    uint32_t rng[4];
    uint8_t epoca; uint64_t epoca_t; struct jn **desp; uint32_t ndesp, cdesp;      /* SOMA_1123: las funciones ya analizadas, por si se dejan de usar (fuera del monton: no las sujeta) */
    int in_event; jobj *cur_event; int async_depth;
    jv last_exc; int exc_pending;
    const char *guion; int guion_prof;           /* SOMA_1109: el texto del <script> que se esta ejecutando y cuantas funciones habia debajo al empezar */
    int cur_line; const char *cur_src;
    jstr *fstk[JS_TRAZA]; int fline[JS_TRAZA];
    /* SOMA_858_CHATGPT: el texto de cada funcion activa y un registro de que texto es de que script: la traza dice el archivo de
     * cada llamada (los modulos se evaluan con eval y todos salian con el nombre del primer script) */
    const char *fsrc[JS_TRAZA]; struct { const char *a, *b; char nom[256]; } fte[JS_FUENTES]; uint32_t nfte;   /* SOMA_188: nombres de las funciones activas y linea de la llamada (Error.stack) */
    jobj *eval_fn; jstr *s_eval188;   /* SOMA_188: eval nativo (para reconocer el eval directo) */
    jobj *proxy_de, *f_hasinst; jstr *s_hasinst; char srcname188[256];             /* SOMA_188: copia del nombre del script en curso (cur_src apuntaba a la pila de quien llamaba) */
#ifdef WJS_DEBUG_COL
    int cur_col;
#endif
    jv retval; jstr *brk_label; int sc_flag; jobj *new_target; char *stack_lo; uint64_t task_start; int nido;   /* SOMA_1316_VIVO: se ha entrado con otra tarea a medias: las microtareas esperan a que acabe la de fuera */ uint32_t big_stack_size; char *big_stack; int in_task; int en_errhook; jstr *re_ult; int32_t re_ucaps[20]; int re_ung;   /* SOMA_859_WEBS: ultima coincidencia (RegExp.$1..$9) */   /* SOMA_859_WEBS: dentro de __errHook (sin recursion) */
    struct jforma **formas; uint32_t cformas;   /* SOMA_1125: todas las compartidas */
    struct jforma *fo0, *fo_args[2]; jv args_iter; uint32_t nformas;   /* SOMA_1004: la forma vacia; cuantas hay */
    jobj *g_console; struct jv *tmp_roots; jobj *cur_native; jobj *unhandled; int timer_depth;
    void *dom;                    /* estado del DOM (web_js_dom.c) */
    void *recache; uint32_t recache_pos;   /* cache de regex compiladas */
    const struct jdyn *dyn;       /* ganchos de propiedades dinamicas para objetos host (style, dataset, storage) */
    uint32_t task_ms;             /* SOMA_274_JS: limite de una tarea en ms (0 = 12000, el del navegador); jsrun lo sube: un bucle de juego dura minutos */
    uint32_t ntarea, ncuadro;     /* SOMA_1136: cuantas tareas y cuantos cuadros van */
    int cortada;                  /* SOMA_1327: la ultima parada la pidio la persona */
    int timed_out;                /* halted por tiempo (se puede reanudar con la siguiente tarea) */
    int heap_over;                /* SOMA 188B: ya se supero una vez el tope de memoria (queda la reserva para los manejadores) */
    /* SOMA 189: recolector de basura (web_js_gc.c) */
    int fija; /* SOMA_973 */ struct wnode *envia; /* SOMA_972: el boton que envia el formulario */ struct { struct wnode *rel; int bot, det, mvx, mvy, dx, dy, hay; } rat;   /* SOMA_970_RATON */
    int (*al_marcar)(struct jrt *rt, int vuelta);   /* SOMA_980: durante el marcado; 1 = ha marcado algo mas */
    void (*al_podar)(struct jrt *rt);   /* SOMA_969: tras marcar y antes de barrer: quien guarda punteros flojos */
    void *gc; const char *gc_root_lo, *gc_root_hi; char *gc_main_hi, *gc_outer_sp; uint32_t gc_sstack_size;
    struct jtry *base_try;        /* marco de excepcion mas externo (para abortar scripts detenidos) */
    /* SOMA_183: corrutinas (generadores, async/await real) */
    struct jco *cur_co; uintptr_t co_lista;   /* SOMA_968: la lista de las que tienen pila, con los punteros del reves: el recolector no las da por vivas solo por estar en ella */
    struct { char *pila; uintptr_t due; } co_hueco[CO_HUECOS]; int co_nh, co_turno; char *co_aux[8]; int co_naux; const char *co_principal;
    int gen_unwind;               /* return() de un generador desenrollando try/finally (los catch no lo atrapan) */
    int co_sync;                  /* >0: funcion async ejecutada en sincrono (sin pila de corrutina disponible) */
    struct { jstr *s; uint32_t *tab; } u16t[4]; uint32_t u16t_next;   /* SOMA 189: tablas de puntos de control indice UTF-16 -> byte de las ultimas cadenas largas */
    jstr *u16c_s; uint32_t u16c_idx, u16c_off;   /* SOMA_185: cursor de la ultima conversion indice UTF-16 <-> byte (recorridos secuenciales en O(1)) */
    int co_body;                  /* la siguiente call_closure es el cuerpo de una corrutina: ejecutar como funcion normal */
    jobj *p_generator, *p_asyncgen;
    jobj *p_genfn, *p_agenfn;          /* SOMA_968: GeneratorFunction.prototype y AsyncGeneratorFunction.prototype */
    jobj *p_asyncfn;                   /* SOMA_531: AsyncFunction.prototype (las funciones async heredan de aqui y luego de Function.prototype) */
    jobj *p_abuf, *p_sabuf, *p_typed, *p_dview, *p_ta[9];   /* SOMA_186: ArrayBuffer, SharedArrayBuffer, %TypedArray%, DataView y los 9 arrays tipados */
};

/* SOMA_186: datos binarios reales (web_js_bin.c). Un ArrayBuffer (JC_ABUF, u.host.p -> jbuf) es un bloque de bytes del arena; un array tipado
 * (JC_TYPED) o un DataView (JC_DVIEW) es una vista (jta) con desplazamiento y longitud sobre el. Con soma.jsbin=off no se crean (prelude antiguo). */
enum { TA_I8 = 0, TA_U8, TA_U8C, TA_I16, TA_U16, TA_I32, TA_U32, TA_F32, TA_F64, TA_N };
/* SOMA_841_HILOS: la memoria de un SharedArrayBuffer es un bloque fuera de los arenas (kmalloc) con cuenta de referencias: lo
 * comparten los motores (pagina y workers) a los que ha llegado. esperas = los Atomics.wait/waitAsync que duermen en el. */
struct wwait;
struct wshared { uint32_t refs, len, cap; uint8_t *d; struct wwait *esperas; };
struct jbuf { uint8_t *d; uint32_t len, maxlen; uint8_t shared, detached, resizable; struct wshared *blk; };
struct jta { jobj *bufobj; struct jbuf *buf; uint32_t off, len; uint8_t kind, track; };

/* ---------- utilidades de valores ---------- */
#define JUNDEF ((jv){ JT_UNDEF, { 0 } })
static inline jv jnull(void) { jv v; v.t = JT_NULL; v.u.n = 0; return v; }
static inline jv jundef(void) { jv v; v.t = JT_UNDEF; v.u.n = 0; return v; }
/* SOMA 188B: hueco de array (Array(3), [,,], delete a[i]): un undefined marcado. Se lee como undefined; forEach/map/filter/reduce/in/keys lo saltan */
#define JS_HOLE_TAG 0x484F4C45
static inline jv jhole(void) { jv v; v.t = JT_UNDEF; v.u.n = 0; v.u.b = JS_HOLE_TAG; return v; }
#define IS_HOLE(v) ((v).t == JT_UNDEF && (v).u.b == JS_HOLE_TAG)
void js_arr_push_raw(struct jrt *rt, jobj *a, jv v);
static inline jv jbool(int b) { jv v; v.t = JT_BOOL; v.u.n = 0; v.u.b = b != 0; return v; }
static inline jv jnum(f64 n) { jv v; v.t = JT_NUM; v.u.n = n; return v; }
static inline jv jint(int64_t n) { jv v; v.t = JT_NUM; v.u.n = f64_from_i64(n); return v; }
static inline jv jstrv(jstr *s) { jv v; v.t = JT_STR; v.u.n = 0; v.u.s = s; return v; }
static inline jv jobjv(jobj *o) { jv v; v.t = JT_OBJ; v.u.n = 0; v.u.o = o; return v; }
#define IS_OBJ(v) ((v).t == JT_OBJ)
#define IS_STR(v) ((v).t == JT_STR)
#define IS_NUM(v) ((v).t == JT_NUM)
#define IS_UNDEF(v) ((v).t == JT_UNDEF)
#define IS_NULLISH(v) ((v).t <= JT_NULL)

/* memoria */
void *js_alloc(struct jrt *rt, uint32_t n); void *js_alloc_nodo(struct jrt *rt, uint32_t n);
/* cadenas */
jstr *js_str_new(struct jrt *rt, const char *s, uint32_t n);
/* SOMA_186 */
/* SOMA_188: Proxy (web_js_proxy.c) y modulos ES (web_js_module.c) */
void     js_module_init(struct jrt *rt);
int      js_module_transform(const char *src, uint32_t len, struct wb *out, int async_wrap);
void     js_ordena_indices(jobj *ks, uint32_t desde);
char    *js_blob_texto(struct jrt *rt, const char *u, uint32_t *n);
jobj    *js_own_keys(struct jrt *rt, jv v, int all); int js_claves_mete(struct jrt *rt, const jobj *o, jobj *out);      /* SOMA_1313 */
int      js_user_sym(const jstr *k);
void     js_fn_proto_ensure(struct jrt *rt, jv v);   /* SOMA_345_NAVEGADOR_REAL: crea el "prototype" de una funcion si aun no se habia leido */   /* SOMA_345_NAVEGADOR_REAL: clave "@@..." que es un simbolo de verdad (no una ranura interna) */
int      js_proxy_on(void);
void     js_proxy_init(struct jrt *rt);
/* SOMA 188B: BigInt (web_js_big.c) */
void     js_big_init(struct jrt *rt);
/* SOMA 189: recolector de basura */
void    *js_gc_alloc(struct jrt *rt, uint32_t n, int atomic);
void     js_gc_free(struct jrt *rt, void *p, uint32_t n);   /* SOMA_1028_AMBITOS: un bloque pequeno que nadie mas tiene, de vuelta ya */
void     js_gc_collect(struct jrt *rt); void js_gc_paso(struct jrt *rt);      /* SOMA_1343 */
void     js_gc_free_all(struct jrt *rt);
void     js_gc_scan_stack(struct jrt *rt, const char *lo, const char *hi);
void     js_bc_suelta(struct jrt *rt); void js_bc_raices(struct jrt *rt, void (*f)(struct jrt *, const char *, const char *)); void js_bc_lineas(struct jrt *rt); void *js_bc_saca(struct jrt *rt); void js_bc_vuelve(struct jrt *rt, void *m);      /* SOMA_1314 */
uint32_t js_heap_total(struct jrt *rt);
uint32_t js_heap_uso(struct jrt *rt);
void js_formas_poda(struct jrt *rt); void js_codigo_suelta(struct jrt *rt); void js_codigo_poda(struct jrt *rt);      /* SOMA_1123: web_js_perezoso.inc */
uint32_t js_gc_count(struct jrt *rt);
int js_modo(int m); extern uint32_t js_med[8]; extern volatile int js_corta; uint32_t js_gc_live(struct jrt *rt);
void     js_gc_pausas(struct jrt *rt, uint32_t o[6]);   /* SOMA_1311 */
void    *js_alloc_atomic(struct jrt *rt, uint32_t n);
int      js_is_big(jv v);
jv       js_big_binop(struct jrt *rt, int op, jv a, jv b);
int      js_big_lt(struct jrt *rt, jv a, jv b, int *undef);
int      js_big_eq(struct jrt *rt, jv a, jv b);
int      js_big_same(jv a, jv b);
int      js_big_is_zero(jv v);
jv       js_big_neg(struct jrt *rt, jv v);
jv       js_big_not(struct jrt *rt, jv v);
jv       js_big_inc(struct jrt *rt, jv v, int d);
jv       js_big_literal(struct jrt *rt, jstr *digits);
jstr    *js_big_tostr(struct jrt *rt, jv v, int radix);
f64      js_big_tonum(jv v);
uint64_t js_big_low64(jv v);
jv       js_proxy_get(struct jrt *rt, jobj *p, jstr *key, jv receiver);
jobj    *js_proxy_sin_set(struct jrt *rt, jobj *p);
int      js_proxy_set(struct jrt *rt, jobj *p, jstr *key, jv val, jv receiver);
int      js_proxy_has(struct jrt *rt, jobj *p, jstr *key);
int      js_proxy_delete(struct jrt *rt, jobj *p, jstr *key);
jobj    *js_proxy_own_keys(struct jrt *rt, jobj *p, int all);
jv       js_proxy_call(struct jrt *rt, jobj *p, jv thisv, jv *args, int argc);
jv       js_proxy_construct(struct jrt *rt, jobj *p, jv *args, int argc, jobj *newtarget);
jobj    *js_proxy_proto(struct jrt *rt, jobj *p);
int      js_proxy_is_array(jobj *p);
int      js_proxy_callable(jobj *p);
int      js_bin_on(void);
void     js_bin_init(struct jrt *rt);
uint32_t js_ta_length(jobj *o);
jv       js_ta_get(jobj *o, uint32_t i);
void     js_ta_set(struct jrt *rt, jobj *o, uint32_t i, jv v);
jobj    *js_bin_buffer_new(struct jrt *rt, uint32_t len);
jobj    *js_bin_u8_new(struct jrt *rt, const void *src, uint32_t n);
int      js_bin_bytes(jv v, const uint8_t **p, uint32_t *n);
void     wcv_js_register(struct jrt *rt);   /* SOMA_526_CANVAS: __cv */
jv       js_bin_clone(struct jrt *rt, jv v);
f64      js_f32_round(f64 a);
/* SOMA_185: semantica UTF-16 sobre cadenas UTF-8 (WTF-8: las mitades sueltas de un par sustituto se guardan como 3 bytes ED Ax/Bx xx).
 * length, indices y posiciones visibles desde JS cuentan unidades de 16 bits; el almacenamiento sigue siendo UTF-8. Con soma.jsutf16=off
 * todo cuenta bytes como antes del parche. */
int      js_u16_on(void);
uint32_t js_u16len_n(const char *d, uint32_t n);                           /* idem para un bloque de bytes (sin cache) */
uint32_t js_u16len(jstr *s);                                                  /* longitud en unidades UTF-16 */
uint32_t js_u16_to_byte(struct jrt *rt, jstr *s, uint32_t idx, int *mid);     /* byte de la unidad idx; *mid=1 si cae entre las dos mitades de un par */
uint32_t js_byte_to_u16(struct jrt *rt, jstr *s, uint32_t off);               /* unidad que corresponde a un byte */
int32_t  js_u16_unit(struct jrt *rt, jstr *s, uint32_t idx);                  /* valor de la unidad idx, -1 fuera de rango */
jstr    *js_u16_slice(struct jrt *rt, jstr *s, uint32_t a, uint32_t b);       /* unidades [a, b) */
jstr    *js_u16_char(struct jrt *rt, jstr *s, uint32_t idx);                  /* cadena de una unidad, 0 fuera de rango */
void     js_wb_unit(struct wb *b, uint32_t unit);                             /* anade una unidad UTF-16 (une pares sustitutos) */
jstr *js_str_cstr(struct jrt *rt, const char *s);
jstr *js_intern(struct jrt *rt, jstr *s);
jstr *js_intern_c(struct jrt *rt, const char *s);
jstr *js_intern_n(struct jrt *rt, const char *s, uint32_t n);
jstr *js_str_cola(struct jrt *rt, jstr *s, uint32_t o); jstr *js_str_hueco(struct jrt *rt, uint32_t n);
jstr *js_str_concat(struct jrt *rt, jstr *a, jstr *b);
uint32_t js_str_hash(jstr *s);   /* SOMA_344_JS: huella de la cadena (se calcula la primera vez y se guarda) */
int   js_str_eq(const jstr *a, const jstr *b);
/* objetos */
jobj *js_obj_new(struct jrt *rt, jobj *proto); jobj *js_obj_cls(struct jrt *rt, jobj *proto, int cls); void js_justo(struct jrt *rt, jobj *o);
jobj *js_arr_new(struct jrt *rt, uint32_t cap);
void  js_arr_push(struct jrt *rt, jobj *a, jv v);
int js_pos(const jobj *o, jstr *key);                                     /* SOMA_1004: el sitio de una propiedad suya, o -1 (key, internada) */
static inline int js_fl(const jobj *o, int i) { return o->fo->t->fl[i]; }
static inline struct jacc *js_acc(const jobj *o, int i) { return (struct jacc *)(void *)o->pv[i].u.o; }
struct jprop *js_ver(const jobj *o, int i, struct jprop *p);              /* la copia en p; 0 si i < 0 */
static inline struct jprop *js_ve(const jobj *o, jstr *key, struct jprop *p) { return js_ver(o, js_pos(o, key), p); }
void js_flags(struct jrt *rt, jobj *o, int i, int fl);
jv    js_get(struct jrt *rt, jv obj, jstr *key);
jv    js_getv(struct jrt *rt, jv obj, jv key);
jv    js_get_c(struct jrt *rt, jv obj, const char *key);
int   js_error_event(struct jrt *rt, jv exc, int promesa, jv prom);   /* SOMA_859_WEBS */
void  js_put(struct jrt *rt, jv obj, jstr *key, jv val);
void  js_putv(struct jrt *rt, jv obj, jv key, jv val);
void  js_set_c(struct jrt *rt, jobj *o, const char *key, jv val);
void  js_def(struct jrt *rt, jobj *o, jstr *key, jv val, int flags);
jstr *js_sig_clave(struct jrt *rt, const jobj *o, const char *s, uint32_t n); void js_def_sig(struct jrt *rt, jobj *o, jstr *k, jv v);      /* SOMA_1312 */
void  js_def_acc(struct jrt *rt, jobj *o, jstr *key, jv getter, jv setter, int flags);
int   js_has(struct jrt *rt, jobj *o, jstr *key);
int   js_delete(struct jrt *rt, jobj *o, jstr *key);
jobj *js_native(struct jrt *rt, const char *name, jnative f, int nargs, int magic);
void  js_method(struct jrt *rt, jobj *o, const char *name, jnative f, int nargs, int magic);
void  js_getter(struct jrt *rt, jobj *o, const char *name, jnative get, jnative set, int magic);
/* conversion */
jstr *js_tostr(struct jrt *rt, jv v); jstr *js_tokey(struct jrt *rt, jv v);
/* SOMA_1318: name y length de una funcion: salen de ella sin guardarse; no se escriben, pero se pueden borrar: se apunta en extensible (2: length, 4: name) */
#define FN_CLS(o) ((o)->cls == JC_FUNC || (o)->cls == JC_NATIVE || (o)->cls == JC_BOUND)
#define FN_SUYA(rt, o, k) (((k) == (rt)->s_length && !((o)->extensible & 2)) || ((k) == (rt)->s_name && !((o)->extensible & 4)))
f64   js_tonum(struct jrt *rt, jv v);
int   js_truthy(jv v);
jv    js_toprim(struct jrt *rt, jv v, int hint_str);
jobj *js_toobj(struct jrt *rt, jv v);
const char *js_typeof(struct jrt *rt, jv v);
int   js_strict_eq(jv a, jv b);
int   js_loose_eq(struct jrt *rt, jv a, jv b);
int   js_same_zero(jv a, jv b);
int   js_to_index(struct jrt *rt, jv v, int64_t *out);       /* 1 si es indice entero >= 0 */
/* llamadas y errores */
jv    js_call(struct jrt *rt, jv fn, jv thisv, jv *args, int argc);
jv    js_construct(struct jrt *rt, jv fn, jv *args, int argc, jobj *newtarget); int js_es_ctor(struct jrt *rt, jv v);
int   js_is_callable(jv v);
void  js_throw(struct jrt *rt, jv exc) __attribute__((noreturn));
void  js_throw_err(struct jrt *rt, int kind, const char *fmt, ...) __attribute__((noreturn));
enum { E_ERROR = 0, E_TYPE, E_REFERENCE, E_RANGE, E_SYNTAX, E_EVAL, E_URI };
void js_stack_trace(struct jrt *rt, const char *head, struct wb *b);   /* SOMA_188 */
int js_instancia(struct jrt *rt, jv v, jv ctor);
jobj *js_make_error(struct jrt *rt, int kind, const char *msg);
jobj *js_err_sintaxis(struct jrt *rt, const char *msg, const char *name, int line);
const char *js_corto(struct jrt *rt, jv v, char *o, uint32_t m); void js_no_iterable(struct jrt *rt, jv v); void js_no_desestr(struct jrt *rt, jv v);
const char *js_texto(struct jrt *rt, const struct jn *n, char *o, uint32_t m); const char *js_texto_de(struct jrt *rt, const char *p, uint32_t n, char *o, uint32_t m);
const char *js_ingles(const struct jrt *rt, const char *s);   /* SOMA_1324 (web_js_ingles.inc) */
int   js_instanceof(struct jrt *rt, jv v, jv ctor);
/* iteracion */
uint32_t js_map_sitio(struct jrt *rt, jobj *m, struct jhueco **c, uint32_t i);   /* SOMA_968: la entrada viva desde i (o el final), al dia de los cambios */
struct jhueco *js_map_mira(struct jrt *rt, jobj *m);
#define JS_MAP_N(m) (((m)->alen / ((m)->cls == JC_MAP ? 2u : 1u)) - (m)->u.map.huecos)
int   js_co_gc_vivas(struct jrt *rt, int fin);
int   js_gc_suya(struct jrt *rt, const void *p);   /* 0 no es de este monton, 1 no marcado, 2 marcado */
int   js_gc_marcado(struct jrt *rt, const void *p);
void  js_cierra_iter(struct jrt *rt, jv iter);
int   js_iterate(struct jrt *rt, jv iterable, int (*cb)(struct jrt *rt, jv item, void *ud), void *ud);
jv    js_make_iter_result(struct jrt *rt, jv value, int done);
jv    js_sym_description(struct jrt *rt, jstr *s);                               /* SOMA_187 */
jstr *js_sym_tostring(struct jrt *rt, jstr *s);
jv    js_make_iterator(struct jrt *rt, jv src, int kind);                       /* SOMA_186: 0 valores, 1 claves, 2 pares */
jobj *js_array_from(struct jrt *rt, jv *items, uint32_t n);
/* microtareas y promesas */
void  js_micro_enqueue(struct jrt *rt, jv fn, jv a, jv b, int kind, jobj *prom);
void  js_run_micro(struct jrt *rt);
jobj *js_promise_new(struct jrt *rt);
void  js_promise_resolve(struct jrt *rt, jobj *p, jv v);
void  js_promise_reject(struct jrt *rt, jobj *p, jv v);
jv    js_promise_then(struct jrt *rt, jobj *p, jv onf, jv onr);
jv    js_await(struct jrt *rt, jv v);
/* corrutinas (web_js_co.c) */
struct jco;
jv    js_call_body(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc);
jv    js_gen_create(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc);
int   js_async_try(struct jrt *rt, jobj *fo, jv thisv, jv *args, int argc, jv *out);
int   js_co_await(struct jrt *rt, jobj *p, jv *out);
jv    js_co_yield(struct jrt *rt, jv v);
jv    js_co_yield_star(struct jrt *rt, jv iterable);
void  js_co_init(struct jrt *rt);
void  js_co_free_all(struct jrt *rt);
void  js_co_reset(struct jrt *rt);
int   js_co_available(void);
/* analisis */
void js_analiza(struct jrt *rt, struct jn *f);                          /* SOMA_973 */
const char *js_fuente(struct jrt *rt, const char *src, uint32_t len);  /* SOMA_973: el texto de un script, en memoria que dura lo que sus funciones */
struct jn *js_parse(struct jrt *rt, const char *src, uint32_t len, int *err_line, char *errmsg, uint32_t errmax);
void js_fuente_apunta(struct jrt *rt, const char *a, uint32_t len, const char *nom); const char *js_fuente_nombre(struct jrt *rt, const char *p); const char *js_quien_llama(struct jrt *rt);   /* SOMA_858 */
jv    js_run_program(struct jrt *rt, struct jn *prog);
jv    js_eval_string(struct jrt *rt, const char *src, uint32_t len, int *ok);
/* biblioteca */
void  js_lib_init(struct jrt *rt);
void  js_dom_init(struct jrt *rt); void js_gc_pesa(struct jrt *rt, uint32_t n); void js_gc_marca(struct jrt *rt, void *p); void js_dom_protege(struct jrt *rt); void js_dom_env_fuera(struct jrt *rt);   /* SOMA_980 */
void  js_regex_init(struct jrt *rt);
jv    js_json_parse(struct jrt *rt, const char *s, uint32_t n);
jstr *js_json_stringify(struct jrt *rt, jv v, jv replacer, jv indent);
jstr *js_num_to_str(struct jrt *rt, f64 n); uint32_t js_blanco(const char *p, uint32_t n);
jstr *js_inspect(struct jrt *rt, jv v, int depth);
void  js_log(struct jrt *rt, int level, const char *msg);
/* scope helpers (run) */
struct jvar *js_scope_lookup(struct scope *s, jstr *name);
void  js_step(struct jrt *rt);
void  js_check_stack(struct jrt *rt);
void  js_run_big(struct jrt *rt, void (*fn)(void *), void *arg);
/* puente DOM (web_js_dom.c) */
int   js_dom_dispatch(struct jrt *rt, struct wnode *target, const char *type, int x, int y, int key, const char *keystr, int mods);
void  js_dom_fire_load(struct jrt *rt, int que);
void  js_gc_ocio(struct jrt *rt);
int   js_dom_hoja(struct jrt *rt, struct wnode *n, struct wb *o);
int   js_dom_oye(struct jrt *rt, const struct wnode *n, const char *tipo);   /* SOMA_1091_MENUS */
int   js_dom_escucha(struct jrt *rt, const char *tipo);   /* SOMA_970: alguien ha pedido ese evento alguna vez */
void  js_dom_rangos_fuera(struct jrt *rt);
int   js_dom_edita(struct jrt *rt, int que, struct wnode *n, int key, const char *txt, int mods, char **out);   /* SOMA_969_EDITAR */
void  js_dom_cuadro(struct jrt *rt, int que);                     /* SOMA_962_VISTA */
void  js_dom_medio_ev(struct jrt *rt, struct wnode *n, int que, const int64_t *v, const char *txt);   /* SOMA_1032_VIDEO */
int   js_dom_red_ev(struct jrt *rt, int id, int clase, int num, const char *a, uint32_t an, const char *b);   /* SOMA_960_FETCH */
void  js_dom_set_ready(struct jrt *rt, const char *st);   /* SOMA_347_NAVEGADOR_DEFER */
void  js_dom_set_script(struct jrt *rt, struct wnode *n);
void  js_dom_set_url(struct jrt *rt, const char *url);
int   js_pump_timers(struct jrt *rt, int *ran);
/* SOMA_840_WEB_WORKERS (web_js_worker.c) */
void  js_worker_init(struct jrt *rt);
int   js_worker_pump(struct jrt *rt, uint64_t now, int next, int *ran);
int   js_worker_hay(struct jrt *rt);
void  js_worker_free_all(struct jrt *rt);
struct jrt *wjs_rt(struct wjs *js); void js_escribe_tras(struct jrt *rt, void *nodo);      /* SOMA_1331 */
int   wjs_call_in(struct wjs *js, void (*fn)(struct jrt *, void *), void *ud);
/* SOMA_841_HILOS (web_js_bin.c, web_js_atomics.c) */
struct wshared *js_sab_nuevo(struct jrt *rt, uint32_t cap);
void  js_sab_retiene(struct jrt *rt, struct wshared *s);
void  js_sab_suelta(struct wshared *s);
void  js_sab_suelta_todo(struct jrt *rt);
jobj *js_sab_objeto(struct jrt *rt, struct wshared *s, uint32_t len);
void  js_atomics_init(struct jrt *rt);
void  js_atomics_pump(struct jrt *rt);                   /* resuelve los waitAsync despiertos o vencidos de rt */
int   js_atomics_hay(struct jrt *rt);                    /* rt tiene waitAsync pendientes */
void  js_atomics_olvida(struct jrt *rt);                 /* quita las esperas de rt (al liberarlo) */
int   js_atomics_espera(struct jrt *rt, struct wshared *s, uint32_t off, uint64_t ms_max);   /* espera sincrona: 1 ok, 0 vencida */
int   js_atomics_avisa(struct wshared *s, uint32_t off, uint32_t cuantos);
void  js_wk_sched(struct jrt *rt);                       /* mueve los demas motores del arbol (los que no estan en una tarea) */
void  js_wk_asiste(struct jrt *rt);                      /* desde la pagina, con limite de ritmo: deja avanzar a sus workers */
jobj *js_regex_new(struct jrt *rt, jstr *src, jstr *flags);
uint64_t web_epoch_ms(void);
/* SOMA_961: web_js_zona.c */
void wjs_zona_pon(int i, int manual);
int64_t js_zona_ms(int64_t utc, const char *id, int *bien);
int64_t js_zona_a_utc(int64_t local);
const char *js_zona_id(void);
/* codigos de operacion de String (lib2 y regex) */
enum { S_CHARAT, S_CHARCODEAT, S_CODEPOINTAT, S_AT, S_INDEXOF, S_LASTINDEXOF, S_INCLUDES, S_STARTSWITH, S_ENDSWITH, S_SLICE, S_SUBSTRING, S_SUBSTR, S_UPPER, S_LOWER, S_TRIM, S_TRIMSTART, S_TRIMEND,
       S_SPLIT, S_REPLACE, S_REPLACEALL, S_MATCH, S_MATCHALL, S_SEARCH, S_PADSTART, S_PADEND, S_REPEAT, S_CONCAT, S_LOCALECMP, S_NORMALIZE, S_TOSTRING, S_ITER, S_ANCHOR };
#define JS_STEP(rt) do { if (++(rt)->steps > (rt)->step_limit) js_step(rt); } while (0)
extern uint64_t web_now_ms(void);
#endif
