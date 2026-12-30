/* SOMA_846_LEXER_RAPIDO: el analizador lexico mas rapido tiene que dar exactamente el mismo arbol que antes.
 * Se analizan miles de programas (casos escritos a mano con todo lo que tiene el lexico: cadenas con y sin escapes, numeros en
 * todas sus formas, regex, plantillas anidadas, operadores, palabras reservadas, nombres con escapes y no ASCII, comentarios, y
 * errores) y otros generados al azar con una semilla fija (sopas de tokens, numeros y cadenas), y se resume cada arbol en una
 * huella: tipos, operadores, banderas, lineas, cadenas, numeros, variables de cada funcion y su texto. Los mensajes de error
 * tambien cuentan. HUELLA es la que daba el analizador de antes del 846 (con el arreglo de plantillas del 846 aplicado).
 * Durante el desarrollo se compararon tambien los arboles de 296 bibliotecas reales (21 MB): todos iguales. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "web_js_i.h"
#include "web_css.h"
#include "web_ua.h"
void *kmalloc(size_t n) { return calloc(1, n ? n : 1); }
void kfree(void *p) { free(p); }
uint64_t web_now_ms(void) { return 0; }
void web_yield(void) {}
uint32_t web_stack_left(void) { return 1024u * 1024u; }
int g_jsco_off;
static void jlog(void *ud, int level, const char *msg) { (void)ud; (void)level; (void)msg; }
static void dirty(void *ud, int v) { (void)ud; (void)v; }
#define HUELLA 0x54582463c28409c3ULL   /* SOMA_1318: las palabras reservadas dan error como nombre, y yield vale fuera del modo estricto: de los 10036, tres pasan a analizarse, unos cuantos cambian de mensaje y ninguno cambia de arbol (antes, 4210987d998e7504). SOMA_1131: arguments en modo estricto tambien es N_ARGS, y quien lo cambia va marcado (sin eso, 669c9bd64408967c). SOMA_1038: dos marcas nuevas en N_MEMBER y N_CALL (o["x"] es o.x, y hay un ?. mas adentro); sin ellas sigue dando 60277786fff58f7c. SOMA_974: los bloques sin funciones van marcados (NB_PILA). SOMA_968: 010 vale 8, funciones dentro de bloques, length hasta el primer valor por defecto (858: una barra en posicion de operando es una regex) */
static const char *base; static size_t blen; static uint64_t H;
static void hb(const void *p, size_t n) { const uint8_t *b = (const uint8_t *)p; for (size_t i = 0; i < n; i++) { H ^= b[i]; H *= 1099511628211ull; } }
static void hu(uint64_t v) { hb(&v, 8); }
/* SOMA_1010: un nombre privado lleva detras el numero de su clase (#x~7): aqui, sin el */
static void hs(jstr *s) { if (!s) { hu(0xABCD); return; } uint32_t n = s->len; if (n && s->d[0] == '#') for (uint32_t i = 1; i < n; i++) if (s->d[i] == '~') n = i; hu(n); hb(s->d, n); }
/* SOMA_1004: en struct jn, c y p comparten sitio, y d y num tambien: c, en if, for, try, ?: y campos de clase; d, en for y try */
#define USA_C(n) ((n)->t == N_IF || (n)->t == N_FOR || (n)->t == N_FORIN || (n)->t == N_FOROF || (n)->t == N_TRY || (n)->t == N_COND)
#define USA_D(n) ((n)->t == N_FOR || (n)->t == N_TRY)
#define ES_LLAMA(n) ((n)->t == N_CALL || (n)->t == N_NEW)      /* SOMA_1326: p y d, donde esta escrito lo que se llama: no es del arbol */
static void nodo(struct jn *n, int prof)
{
    if (prof > 2000) { hu(0xDEAD); return; }
    for (; n; n = n->next) {
        hu(n->t); hu(n->op); hu(n->fl); hu((uint64_t)n->line); hs(n->str); hu(USA_D(n) || ES_LLAMA(n) ? 0 : n->num); hu((uint64_t)n->ival);
        if (n->t == N_REGEX) hs((jstr *)n->p);
        else if (n->p && (n->t == N_FUNC || n->t == N_PROGRAM || n->t == N_CLASS || n->t == N_FUNCDECL || n->t == N_CLASSDECL)) {
            struct jfi *f = (struct jfi *)n->p; hu((uint64_t)f->nvn); for (int i = 0; i < f->nvn; i++) hs(f->vn[i]);
            hu((uint64_t)f->ncap); hu((uint64_t)f->has_closure); hu((uint64_t)f->uses_args); hs(f->name);
            hu(f->srclen); if (f->src && f->src >= base && f->src + f->srclen <= base + blen) hb(f->src, f->srclen); else hu(0x5555);
            hu((uint64_t)f->nparams); hu((uint64_t)f->has_await); hu((uint64_t)f->strict);
        }
        hu(1); nodo(n->a, prof + 1); hu(2); nodo(n->b, prof + 1); hu(3); if (USA_C(n)) nodo(n->c, prof + 1); else if (n->t == N_PROP && (n->fl & NF_FIELD) && n->c) { struct jfi *f = (struct jfi *)n->c; hu((uint64_t)f->nvn); for (int i = 0; i < f->nvn; i++) hs(f->vn[i]); hu((uint64_t)f->ncap); }   /* campo de clase: c es su jfi */ hu(4); nodo(USA_D(n) ? n->d : 0, prof + 1); hu(5);
    }
}
static struct jrt *rt; static uint64_t total = 1469598103934665603ull; static int nprog, nerr;
static void analiza(const char *s, size_t n)
{
    base = s; blen = n; H = 1469598103934665603ull; int line = 0; char msg[200] = "";
    struct jn *p = js_parse(rt, s, (uint32_t)n, &line, msg, sizeof msg);
    if (p) nodo(p, 0); else { hu((uint64_t)line); hb(msg, strlen(msg)); nerr++; }
    total ^= H; total *= 1099511628211ull; nprog++;
}
static uint64_t sem = 846;
static uint32_t az(uint32_t m) { sem ^= sem << 13; sem ^= sem >> 7; sem ^= sem << 17; return (uint32_t)(sem % m); }
static const char *const FIJOS[] = {
    "var a = \"hola\", b = 'adios', c = \"con \\\"escape\\\" y \\n salto\", d = '\\x41\\u00e9\\u{1F600}\\0';",
    "var s = \"sin cerrar", "var s = 'sin\ncerrar'", "x = 'a\\\nb'", "x = \"\\r\\t\\b\\f\\v\\\\\\'\\\"\";", "x = '\\u{41}\\101\\7\\08';",
    "x = 0x1F + 0o17 + 0b101 + 1_000_000 + 1.5e3 + .5 + 5. + 1e-7 + 123456789012345 + 1234567890123456 + 1234567890123456789 + 0.1 + 007 + 08 + 10n + 0x10n;",
    "y = 9007199254740993 + 18446744073709551616 + 1e400 + 4.9e-324 + 2.2250738585072014e-308 + 999999999999999 + 000000000000001;",
    "x = 1.toString; x = 1..toString(); x = 1 .x; x = 5e; x = 5E+3; x = 0x; x = 1_; x = 12abc;",
    "z = a / b / c; r = /ab+c/gi.test(s); q = x ? /[/]/ : /\\//g; w = a++ / 2; v = (a) / 2 / 3; u = [] / 2; t = {} / 2;",
    "t = `plantilla ${a + `anidada ${b}`} y ${ c.replace(/\"/g, \"&quot;\") } fin`;",
    "x = `[${[...e].map(k => `'${k}'`).join(\", \")}]`; y = `${(function f(a){ return a })(1)}` + `${() => 2}`;",
    "a >>>= 1; a **= 2; a ??= b; a ||= c; a &&= d; f = (x) => x?.y?.[z] ?? w; g = a?.5:1; h = a?.b?.(c);",
    "if (a) { b++ } else --c; for (let i = 0; i < 10; i++) {} while (false); do {} while (0)",
    "class A extends B { #p = 1; static s = 2; get x() { return this.#p } set x(v) {} async *gen() { yield* other() } }",
    "\\u0061bc = 1; var \\u{62}cd = 2; var caf\xc3\xa9 = 3; var $_ = 4; var _$ = 5; x = a \\u0069n b; y = a instanceof B; for (var k in o) ;",
    "/* comentario\nmultilinea */ a = 1 // fin\n<!-- html comentario\na = b\n/re/g",
    "label: for (;;) { break label; continue label }", "x = function () { \"use strict\"; return arguments.length }",
    "a=b>=c<=d==e!=f===g!==h<<i>>j>>>k&&l||m??n|o^p&q%r*s**t", "@ # ~", "x = this, null, true, false, super", "return /x/",
    "x = typeof /r/; y = void /r/; z = new /r/.constructor; if (a) /r/.test(b)", "x = a\n++b", "x = y\n/r/g.exec(z)", "\"use strict\"; with (a) {}",
    "async function f() { await x; for await (const y of z) {} }", "function* g() { yield; yield /r/; }", "var { a, b: [c, ...d] = [], ...e } = f;",
    "import x from 'y'", "export default 1", "x = a ? b : c ? d : e", "#!/usr/bin/env node\nx = 1", "x = '\xe2\x80\xa8'", "x = \xc2\xa0 1",
    0 };
static const char *const VOC[] = { "var","let","const","x","y","_a","$b","=","==","===","!=","+","-","*","/","%","**","(",")","[","]","{","}",";",",",".","?.","?","??",":","=>","...","++","--","&&","||","!","~","<",">","<=",">=","<<",">>",">>>","&","|","^",
    "1","0","42","3.5",".5","1e3","0x1f","0b1","0o7","1_0","12345678901234567890","\"s\"","'t'","\"a\\\"b\"","'\\n'","\"\\u0041\"","`t`","`a${x}b`","/r/g","/[/]/","function","return","if","else","for","while","new","typeof","in","of","this","null","true","false","class","extends","async","await","yield","\n","\t"," ","//c\n","/*c*/","\"x","'y","in","instanceof", 0 };
int main(void)
{
    static struct wjs_host h; h.log = jlog; h.dirty = dirty; h.url = "https://example.org/";
    const char *html = "<!doctype html><html><head></head><body></body></html>";
    struct wdoc *d = wd_new(); wd_parse(d, html, (uint32_t)strlen(html));
    struct wcss *c = wc_new(d); wc_add_sheet(c, web_ua_css, (uint32_t)(sizeof web_ua_css - 1), 0); d->sheets = c;
    struct wjs *j = wjs_new(d, &h); rt = wjs_rt(j);
    for (int i = 0; FIJOS[i]; i++) analiza(FIJOS[i], strlen(FIJOS[i]));
    int nvoc = 0; while (VOC[nvoc]) nvoc++;
    static char b[4096];
    for (int i = 0; i < 4000; i++) {             /* sopas de tokens */
        size_t k = 0; int n = 1 + (int)az(25);
        for (int t = 0; t < n; t++) { const char *v = VOC[az((uint32_t)nvoc)]; size_t l = strlen(v); memcpy(b + k, v, l); k += l; b[k++] = ' '; }
        analiza(b, k);
    }
    for (int i = 0; i < 3000; i++) {             /* numeros */
        size_t k = (size_t)snprintf(b, sizeof b, "x = "); int n = 1 + (int)az(20), punto = az(10) < 3 ? (int)az((uint32_t)n + 1) : -1;
        for (int t = 0; t < n; t++) { if (t == punto) b[k++] = '.'; b[k++] = (char)('0' + az(10)); }
        if (az(10) < 2) k += (size_t)snprintf(b + k, sizeof b - k, "e%s%u", az(3) == 0 ? "-" : az(2) ? "+" : "", az(331));
        if (az(20) == 0) b[k++] = 'n';
        b[k++] = ';'; analiza(b, k);
    }
    static const char *const CS[] = { "a","b"," ","\\n","\\\\","\\'","\\\"","\xc3\xa9","\xc3\xb1","\\x41","\\u00e9","\\t","\\0","\\u{1F600}","z","\\\n","\\r" };
    for (int i = 0; i < 3000; i++) {             /* cadenas */
        char q = az(2) ? '"' : '\''; size_t k = (size_t)snprintf(b, sizeof b, "s = %c", q); int n = (int)az(30);
        for (int t = 0; t < n; t++) { const char *v = az(40) == 0 ? (q == '"' ? "\"" : "'") : az(60) == 0 ? "\n" : CS[az(17)]; size_t l = strlen(v); memcpy(b + k, v, l); k += l; }
        b[k++] = q; b[k++] = ';'; analiza(b, k);
    }
    printf("test_lexer_846: %d programas (%d con error), huella %016llx\n", nprog, nerr, (unsigned long long)total);
    if (total != HUELLA) { printf("FAIL: la huella de los arboles cambio (antes %016llx)\n", (unsigned long long)HUELLA); return 1; }
    return 0;
}
