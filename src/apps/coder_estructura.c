/* SOMA_516_PROGRAMADOR: reparacion de la ESTRUCTURA del codigo que escriben los modelos pequenos (llaves, parentesis y comillas), para
 * los lenguajes de llaves (SOMA-LANG, C y JavaScript). Ver coder_estructura.h. Sin libc ni dependencias del nucleo: se compila igual
 * en el kernel y en el anfitrion (tests/test_coder_estructura_516.c).
 *
 * Lo que arregla (solo si el recuento dice que falta o sobra algo; un programa equilibrado no se toca):
 *   - un bloque { sin cerrar: se cierra donde la sangria dice que acabo (la primera linea con la misma sangria o menos que la del
 *     bloque), delante de un else si lo hay ("} else"), o al final del archivo;
 *   - una } de mas (sin bloque abierto): se quita;
 *   - "if (x > 0 {" y "f(a, b;": el ( abierto en la misma linea se cierra delante del { o del ;
 *   - una cadena sin cerrar al final de la linea: se cierra delante de los ) ; finales.
 * El que llama decide si se queda con el resultado (compila mejor) o no. */
#include "coder_estructura.h"

struct ce_pila { char ch; int linea, sangria, dentro, col; };
#define CE_PROF 256

static uint32_t ce_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static int ce_empieza(const char *s, const char *p) { while (*p) { if (*s != *p) return 0; s++; p++; } return 1; }
static int ce_id(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

/* recuento global (fuera de cadenas y comentarios): llaves y parentesis */
static void ce_cuenta(const char *s, uint32_t n, int js, int *llaves, int *paren)
{
    int b = 0, p = 0, blk = 0; char q = 0;
    for (uint32_t i = 0; i < n; i++) {
        char c = s[i];
        if (blk) { if (c == '*' && i + 1 < n && s[i + 1] == '/') { blk = 0; i++; } continue; }
        if (q) { if (c == '\\') { i++; continue; } if (c == q || (c == '\n' && q != '`')) q = 0; continue; }
        if (c == '/' && i + 1 < n && s[i + 1] == '/') { while (i < n && s[i] != '\n') i++; continue; }
        if (c == '/' && i + 1 < n && s[i + 1] == '*') { blk = 1; i++; continue; }
        if (c == '"' || c == '\'' || (js && c == '`')) { q = c; continue; }
        if (c == '{') b++; else if (c == '}') b--;
        else if (c == '(') p++; else if (c == ')') p--;
    }
    *llaves = b; *paren = p;
}

struct ce_out { char *o; uint32_t n, cap; int lleno; };
static void ce_put(struct ce_out *w, const char *s, uint32_t k) { while (k--) { if (w->n + 1 >= w->cap) { w->lleno = 1; return; } w->o[w->n++] = *s++; } }
static void ce_puts(struct ce_out *w, const char *s) { ce_put(w, s, ce_len(s)); }
static void ce_sangria(struct ce_out *w, int n) { while (n-- > 0) ce_put(w, " ", 1); }
/* "<sangria>}\n" delante de las lineas en blanco que acaban de salir (el bloque termina en su ultima linea con codigo) */
static void ce_cierre(struct ce_out *w, int sangria)
{
    uint32_t p = w->n;
    while (p > 0 && w->o[p - 1] == '\n') {
        uint32_t q = p - 1, ls = q; while (ls > 0 && w->o[ls - 1] != '\n') ls--;
        uint32_t z = ls; while (z < q && (w->o[z] == ' ' || w->o[z] == '\t')) z++;
        if (z < q || ls == 0) break;
        p = ls;
    }
    uint32_t k = (uint32_t)(sangria > 0 ? sangria : 0) + 2;
    if (w->n + k + 1 >= w->cap) { w->lleno = 1; return; }
    for (uint32_t i = w->n; i > p; i--) w->o[i - 1 + k] = w->o[i - 1];
    for (uint32_t i = 0; i + 2 < k; i++) w->o[p + i] = ' ';
    w->o[p + k - 2] = '}'; w->o[p + k - 1] = '\n'; w->n += k;
}

/* pase 1: una cadena "..." o '...' que llega al final de la linea sin cerrarse. Se cierra delante del primer ) que va seguido de
 * ; ) } , o del final de la linea (print("Fizz); -> print("Fizz");); si no hay ninguno, delante de los ) ; finales. */
static int ce_comillas(char *src, uint32_t *len, uint32_t cap, int js, char *out, uint32_t outcap)
{
    uint32_t n = *len; struct ce_out w = { out, 0, outcap, 0 }; int arreglos = 0, blk = 0;
    uint32_t i = 0;
    while (i < n) {
        uint32_t ls = i, le = i; while (le < n && src[le] != '\n') le++;
        char q = 0; uint32_t qi = 0;
        for (uint32_t x = ls; x < le; x++) {
            char c = src[x];
            if (blk) { if (c == '*' && x + 1 < le && src[x + 1] == '/') { blk = 0; x++; } continue; }
            if (q) { if (c == '\\') { x++; continue; } if (c == q) q = 0; continue; }
            if (c == '/' && x + 1 < le && src[x + 1] == '/') break;
            if (c == '/' && x + 1 < le && src[x + 1] == '*') { blk = 1; x++; continue; }
            if (c == '"' || c == '\'' || (js && c == '`')) { q = c; qi = x; }
        }
        if (q == '`') { /* las plantillas de JS pueden ocupar varias lineas: no se tocan */ ce_put(&w, src + ls, le - ls); }
        else if (q) {
            uint32_t corte = 0;
            for (uint32_t x = qi + 1; x < le && !corte; x++) if (src[x] == ')') {
                uint32_t y = x + 1; while (y < le && src[y] == ' ') y++;
                if (y >= le || src[y] == ';' || src[y] == ')' || src[y] == '}' || src[y] == ',') corte = x;
            }
            if (!corte) { corte = le; while (corte > qi + 1 && (src[corte - 1] == ')' || src[corte - 1] == ';' || src[corte - 1] == ' ')) corte--; }
            ce_put(&w, src + ls, corte - ls); ce_put(&w, &q, 1); ce_put(&w, src + corte, le - corte); arreglos++;
        } else ce_put(&w, src + ls, le - ls);
        if (le < n) ce_put(&w, "\n", 1);
        i = le < n ? le + 1 : le;
    }
    if (w.lleno || !arreglos || w.n + 1 > cap) return 0;
    for (uint32_t z = 0; z < w.n; z++) src[z] = w.o[z];
    src[w.n] = 0; *len = w.n;
    return arreglos;
}

int cc_estructura_repara(char *src, uint32_t *len, uint32_t cap, int lang, int flags, char *out, uint32_t outcap)
{
    int js = lang == CE_JS;
    int previos = ce_comillas(src, len, cap, js, out, outcap);
    uint32_t n = *len;
    int llaves, paren; ce_cuenta(src, n, js, &llaves, &paren);
    int falta = llaves > 0 ? llaves : 0, sobra = llaves < 0 ? -llaves : 0, falta_p = paren > 0 ? paren : 0;
    struct ce_out w = { out, 0, outcap, 0 };
    struct ce_pila pila[CE_PROF]; int np = 0, arreglos = 0, blk = 0;
    char q = 0;                                                      /* cadena abierta (solo ` puede seguir en la linea siguiente) */
    uint32_t i = 0; int linea = 0;
    while (i < n) {
        uint32_t ls = i, le = i; while (le < n && src[le] != '\n') le++;
        linea++;
        /* sangria y primer caracter */
        int sang = 0; uint32_t k = ls; while (k < le && (src[k] == ' ' || src[k] == '\t')) { sang += src[k] == '\t' ? 4 : 1; k++; }
        int vacia = k >= le || (k + 1 < le && src[k] == '/' && src[k + 1] == '/');
        if (!vacia && !blk && q != '`') {
            /* un bloque { sin cerrar: esta linea ya esta fuera de el por la sangria */
            while (falta > 0 && np > 0 && pila[np - 1].ch == '{' && pila[np - 1].dentro && sang <= pila[np - 1].sangria &&
                   (src[k] != '}' || sang < pila[np - 1].sangria) && src[k] != ')' && src[k] != ']' &&
                   !ce_empieza(src + k, "case ") && !ce_empieza(src + k, "default")) {
                if (ce_empieza(src + k, "else") && !ce_id(src[k + 4])) { ce_put(&w, src + ls, k - ls); ce_puts(&w, "} "); ls = k; np--; falta--; arreglos++; break; }
                ce_cierre(&w, pila[np - 1].sangria); np--; falta--; arreglos++;
            }
            for (int j = 0; j < np; j++) if (sang > pila[j].sangria) pila[j].dentro = 1;
        }
        /* la linea, caracter a caracter */
        for (uint32_t x = ls; x < le; x++) {
            char c = src[x];
            if (blk) { ce_put(&w, &c, 1); if (c == '*' && x + 1 < le && src[x + 1] == '/') { ce_put(&w, "/", 1); x++; blk = 0; } continue; }
            if (q) {
                if (c == '\\' && x + 1 < le) { ce_put(&w, src + x, 2); x++; continue; }
                ce_put(&w, &c, 1);
                if (c == q) q = 0;
                continue;
            }
            if (c == '/' && x + 1 < le && src[x + 1] == '/') { ce_put(&w, src + x, le - x); x = le; break; }
            if (c == '/' && x + 1 < le && src[x + 1] == '*') { ce_put(&w, "/*", 2); x++; blk = 1; continue; }
            if (c == '"' || c == '\'' || (js && c == '`')) { q = c; ce_put(&w, &c, 1); continue; }
            if (c == '{' || c == '(' || c == '[') {
                if (c == '{' && falta_p > 0 && np > 0 && pila[np - 1].ch == '(' && pila[np - 1].linea == linea) {   /* if (x > 0 { */
                    while (w.n > 0 && w.o[w.n - 1] == ' ') w.n--;
                    ce_puts(&w, ") "); np--; falta_p--; arreglos++;
                }
                if (np < CE_PROF) { pila[np].ch = c; pila[np].linea = linea; pila[np].sangria = sang; pila[np].dentro = 0; pila[np].col = (int)(x - ls); np++; }
                ce_put(&w, &c, 1); continue;
            }
            if (c == ';' && falta_p > 0 && np > 0 && pila[np - 1].ch == '(' && pila[np - 1].linea == linea) {   /* f(a, b; */
                int dentro_for = 0; for (int j = np - 1; j >= 0 && pila[j].linea == linea; j--) if (pila[j].col >= 3 && (int)(x - ls) > pila[j].col) {
                    uint32_t p0 = ls + (uint32_t)pila[j].col; while (p0 > ls && src[p0 - 1] == ' ') p0--;
                    if (p0 >= ls + 3 && ce_empieza(src + p0 - 3, "for")) dentro_for = 1;
                }
                if (!dentro_for) { ce_puts(&w, ")"); np--; falta_p--; arreglos++; }
            }
            if (c == '}') {
                if (sobra > 0 && np > 0 && pila[np - 1].ch == '{' && pila[np - 1].linea != linea) {
                    /* sobra una: la que cierra un bloque de otra linea sin estar al principio de la suya o con otra sangria */
                    int al_ppio = 1; for (uint32_t z = ls; z < x; z++) if (src[z] != ' ' && src[z] != '\t') { al_ppio = 0; break; }
                    if (!al_ppio || sang != pila[np - 1].sangria) { sobra--; arreglos++; while (w.n > 0 && w.o[w.n - 1] == ' ') w.n--; continue; }
                }
                if (np > 0 && pila[np - 1].ch == '{') { np--; ce_put(&w, &c, 1); continue; }
                if (np == 0 && sobra > 0) { sobra--; arreglos++; continue; }               /* una } de mas: fuera */
                ce_put(&w, &c, 1); continue;
            }
            if (c == ')' || c == ']') { char a = c == ')' ? '(' : '['; if (np > 0 && pila[np - 1].ch == a) np--; ce_put(&w, &c, 1); continue; }
            ce_put(&w, &c, 1);
        }
        if (q && q != '`') q = 0;                                        /* (ce_comillas ya cerro las que se podian cerrar) */
        /* falta la { de una cabecera: "while (i < 3)" / "} else" y la linea siguiente va mas adentro */
        if (sobra > 0 && !blk && !q && k < le) {
            uint32_t fin = le; while (fin > k && (src[fin - 1] == ' ' || src[fin - 1] == '\t' || src[fin - 1] == '\r')) fin--;
            uint32_t h = k; if (src[h] == '}') { h++; while (h < fin && src[h] == ' ') h++; }
            int cab = ce_empieza(src + h, "if") || ce_empieza(src + h, "while") || ce_empieza(src + h, "for") || ce_empieza(src + h, "else") ||
                      ce_empieza(src + h, "fn ") || ce_empieza(src + h, "function") || ce_empieza(src + h, "switch") ||
                      (lang == CE_C && sang == 0 && ce_id(src[h]) && src[h] != '#');      /* C: "static int suma(const int *v, int n)" */
            int kw = 0; while (h + kw < fin && ce_id(src[h + kw])) kw++;
            int cierra = fin > k && (src[fin - 1] == ')' || (fin - h == 4 && ce_empieza(src + h, "else")));
            if (cab && kw && cierra) {
                uint32_t y = le; int sig = -1;
                while (y < n) {
                    uint32_t a2 = y + 1, b2 = a2; int sg = 0;
                    while (b2 < n && (src[b2] == ' ' || src[b2] == '\t')) { sg += src[b2] == '\t' ? 4 : 1; b2++; }
                    if (b2 < n && src[b2] != '\n') { sig = sg; break; }
                    y = b2; if (y >= n) break;
                }
                if (sig > sang && !w.lleno && w.n >= le - fin) {
                    w.n -= le - fin;                                         /* fuera los espacios del final */
                    ce_puts(&w, " {"); if (np < CE_PROF) { pila[np].ch = '{'; pila[np].linea = linea; pila[np].sangria = sang; pila[np].dentro = 0; pila[np].col = (int)(fin - ls); np++; }
                    sobra--; arreglos++;
                }
            }
        }
        if (le < n) ce_put(&w, "\n", 1);
        i = le < n ? le + 1 : le;
    }
    /* al final: lo que quede abierto */
    if (falta > 0 && (flags & CE_CIERRA_FINAL)) {
        if (w.n && w.o[w.n - 1] != '\n') ce_put(&w, "\n", 1);
        while (falta > 0 && np > 0) { if (pila[np - 1].ch == '{') { ce_sangria(&w, pila[np - 1].sangria); ce_puts(&w, "}\n"); falta--; arreglos++; } np--; }
    }
    if (w.lleno || !arreglos || w.n + 1 > cap) return previos;
    for (uint32_t z = 0; z < w.n; z++) src[z] = w.o[z];
    src[w.n] = 0; *len = w.n;
    return arreglos + previos;
}

/* el primer problema de estructura, en palabras (para el encargo de reparacion) */
int cc_estructura_diag(const char *src, uint32_t n, int lang, char *msg, uint32_t cap, uint32_t *linea_out)
{
    int js = lang == CE_JS;
    struct ce_pila pila[CE_PROF]; int np = 0, blk = 0, linea = 1; char q = 0; uint32_t ini_linea = 0;
    msg[0] = 0; *linea_out = 0;
    struct ce_out w = { msg, 0, cap, 0 };
    for (uint32_t i = 0; i < n; i++) {
        char c = src[i];
        if (c == '\n') { linea++; ini_linea = i + 1; if (q && q != '`') { ce_puts(&w, "La linea "); char d[12]; int k = 0, v = linea - 1; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) ce_put(&w, &d[--k], 1); ce_puts(&w, " deja una cadena sin cerrar (falta la comilla de cierre)."); *linea_out = (uint32_t)(linea - 1); msg[w.n] = 0; return 1; } continue; }
        if (blk) { if (c == '*' && i + 1 < n && src[i + 1] == '/') { blk = 0; i++; } continue; }
        if (q) { if (c == '\\') { i++; continue; } if (c == q) q = 0; continue; }
        if (c == '/' && i + 1 < n && src[i + 1] == '/') { while (i + 1 < n && src[i + 1] != '\n') i++; continue; }
        if (c == '/' && i + 1 < n && src[i + 1] == '*') { blk = 1; i++; continue; }
        if (c == '"' || c == '\'' || (js && c == '`')) { q = c; continue; }
        if (c == '{' || c == '(' || c == '[') { if (np < CE_PROF) { pila[np].ch = c; pila[np].linea = linea; pila[np].col = (int)(i - ini_linea); pila[np].sangria = (int)ini_linea; np++; } continue; }
        if (c == '}' || c == ')' || c == ']') {
            char a = c == '}' ? '{' : c == ')' ? '(' : '[';
            if (np > 0 && pila[np - 1].ch == a) { np--; continue; }
            char d[12]; int k = 0, v = linea; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v);
            if (np == 0) { ce_puts(&w, "Sobra un '"); ce_put(&w, &c, 1); ce_puts(&w, "' en la linea "); while (k) ce_put(&w, &d[--k], 1); ce_puts(&w, ": no cierra nada."); }
            else {
                ce_puts(&w, "En la linea "); while (k) ce_put(&w, &d[--k], 1); ce_puts(&w, " hay un '"); ce_put(&w, &c, 1); ce_puts(&w, "' pero lo abierto es un '");
                ce_put(&w, &pila[np - 1].ch, 1); ce_puts(&w, "' de la linea "); k = 0; v = pila[np - 1].linea; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) ce_put(&w, &d[--k], 1);
                ce_puts(&w, " (cierralo antes).");
            }
            *linea_out = (uint32_t)linea; msg[w.n < cap ? w.n : cap - 1] = 0; return 1;
        }
    }
    if (np > 0) {
        /* el mas antiguo sin cerrar es el que suele faltar */
        int j = 0; for (int t = 0; t < np; t++) if (pila[t].ch == '{') { j = t; break; }
        char d[12]; int k = 0, v = pila[j].linea; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v);
        ce_puts(&w, "El '"); ce_put(&w, &pila[j].ch, 1); ce_puts(&w, "' abierto en la linea "); while (k) ce_put(&w, &d[--k], 1);
        ce_puts(&w, " no se cierra nunca: falta");
        if (np > 1) { ce_puts(&w, "n "); k = 0; v = np; do { d[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) ce_put(&w, &d[--k], 1); ce_puts(&w, " cierres"); }
        else { ce_puts(&w, " su '"); char cc = pila[j].ch == '{' ? '}' : pila[j].ch == '(' ? ')' : ']'; ce_put(&w, &cc, 1); ce_puts(&w, "'"); }
        ce_puts(&w, ". Revisa que cada bloque termine donde acaba su sangria.");
        *linea_out = (uint32_t)pila[j].linea; msg[w.n < cap ? w.n : cap - 1] = 0; return 1;
    }
    if (q && q != '`') { ce_puts(&w, "El programa acaba dentro de una cadena sin cerrar."); *linea_out = (uint32_t)linea; msg[w.n < cap ? w.n : cap - 1] = 0; return 1; }
    return 0;
}
