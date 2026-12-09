/* SOMA_373_MATEMATICO: entrada del motor: memoria por calculo, cerrojo, sesion (variables y funciones),
 * formato del resultado, puente con la hoja de calculo y la chuleta de sintaxis. */
#include "salto.h"
#include "mate_expr.h"
#include "mate.h"
#include "hoja_core.h"

#ifdef WEB_HOST_TEST
#define MT_LOCK() do { } while (0)
#define MT_TRYLOCK() 1
#define MT_UNLOCK() do { } while (0)
#else
#include "mutex.h"
static struct kmutex mt_cerrojo;
static volatile int mt_cerrojo_listo;
static void mt_lock(void)
{
    if (!mt_cerrojo_listo) { if (!__sync_lock_test_and_set(&mt_cerrojo_listo, 1)) kmutex_init(&mt_cerrojo, "mate"); }
    kmutex_lock(&mt_cerrojo);
}
static int mt_trylock(void)
{
    if (!mt_cerrojo_listo) { if (!__sync_lock_test_and_set(&mt_cerrojo_listo, 1)) kmutex_init(&mt_cerrojo, "mate"); }
    return kmutex_trylock(&mt_cerrojo);
}
#define MT_LOCK() mt_lock()
#define MT_TRYLOCK() mt_trylock()
#define MT_UNLOCK() kmutex_unlock(&mt_cerrojo)
#endif

/* la hoja es opcional (pruebas y servicios sin ella) */
#pragma weak hj_libro_nuevo
#pragma weak hj_libro_libera
#pragma weak hj_escribe
#pragma weak hj_pon_form
#pragma weak hj_pon_num
#pragma weak hj_recalcula
#pragma weak hj_valor_de
#pragma weak hj_func_en
#pragma weak hj_alloc
#pragma weak hj_free

int aprox_tiene_real(const mt_e *e);
/* ---------------------------------------------------------------- memoria */
struct bloque { struct bloque *sig; uint32_t usado, cap; uint64_t pad; };
static struct bloque *mt_bloques;
static uint32_t mt_total;
static uint8_t mt_reserva[65536] __attribute__((aligned(16)));
static soma_salto_t mt_salto;                 /* SOMA_650_CI_MAC: salto.h (clang en AArch64 no tiene __builtin_setjmp) */
static volatile int mt_salto_listo;
/* SOMA_374_PRUEBAS_RAPIDAS: limite de tiempo de un calculo (con coma flotante por software una expresion retorcida puede tardar) */
uint32_t mate_limite_ms = 20000;
static uint64_t mt_t0;
static const char *mt_motivo;
#ifdef WEB_HOST_TEST
#include <time.h>
static uint64_t ahora_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u; }
#else
#include "idt.h"
#include "thread.h"   /* SOMA_405_HILOS_JUSTOS */
static uint64_t ahora_ms(void) { return timer_get_uptime_ms(); }
#endif
void mt_vigila(void)
{
#ifndef WEB_HOST_TEST
    thread_preempt_point();          /* SOMA_405_HILOS_JUSTOS: un calculo largo (hasta 20 s) cede la CPU cada rodaja de 10 ms */
#endif
    if (!mt_salto_listo || !mate_limite_ms) return;
    if (ahora_ms() - mt_t0 > mate_limite_ms) {
        mt_motivo = "tiempo";
        mt_salto_listo = 0;
        SALTO_VE(mt_salto);
    }
}
int mt_sin_memoria;
#define MT_LIMITE (48u * 1024u * 1024u)
#define MT_BLOQUE (256u * 1024u)
static void *sis_alloc(uint32_t n) { return hj_alloc ? hj_alloc(n) : 0; }
static void sis_free(void *p) { if (hj_free && p) hj_free(p); }
void *mt_mem(uint32_t n)
{
    n = (n + 15u) & ~15u; if (!n) n = 16;
    struct bloque *b = mt_bloques;
    if (!b || b->usado + n > b->cap) {
        uint32_t cap = n + (uint32_t)sizeof(struct bloque) > MT_BLOQUE ? n + (uint32_t)sizeof(struct bloque) : MT_BLOQUE;
        void *m = mt_sin_memoria || mt_total + cap > MT_LIMITE ? 0 : sis_alloc(cap);
        if (!m) {
            mt_sin_memoria = 1;
            /* sin memoria: se abandona el calculo entero (nada fuera del monton queda a medias) */
            if (mt_salto_listo) { mt_salto_listo = 0; mt_motivo = "memoria"; SALTO_VE(mt_salto); }
            return n <= sizeof mt_reserva ? (void *)mt_reserva : 0;
        }
        mt_total += cap;
        b = (struct bloque *)m; b->cap = cap; b->usado = (uint32_t)sizeof(struct bloque); b->sig = mt_bloques; mt_bloques = b;
    }
    void *p = (uint8_t *)b + b->usado;
    b->usado += n;
    return p;
}
static void mt_suelta(void)
{
    while (mt_bloques) { struct bloque *s = mt_bloques->sig; sis_free(mt_bloques); mt_bloques = s; }
    mt_total = 0;
}

/* ---------------------------------------------------------------- utilidades de texto */
static int es_letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c >= 0x80; }
static int es_cifra(int c) { return c >= '0' && c <= '9'; }
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
void mate_coma_decimal(const char *in, char *out, uint32_t cap)
{
    uint32_t n = mt_slen(in), k = 0;
    int punto_y_coma = 0; for (uint32_t i = 0; i < n; i++) if (in[i] == ';') punto_y_coma = 1;
    int llamada[64]; int prof = 0;
    for (uint32_t i = 0; i < n && k + 1 < cap; i++) {
        char c = in[i];
        if (c == '(' || c == '[' || c == '{') {
            int es_llamada = c != '(' ? 1 : (i > 0 && (es_letra((unsigned char)in[i - 1]) || es_cifra(in[i - 1])) && !(i > 0 && es_cifra(in[i - 1]) && !(i > 1 && es_letra((unsigned char)in[i - 2]))));
            if (prof < 64) llamada[prof] = es_llamada;
            prof++;
        } else if (c == ')' || c == ']' || c == '}') { if (prof > 0) prof--; }
        else if (c == ',' && i > 0 && i + 1 < n && es_cifra(in[i - 1]) && es_cifra(in[i + 1])) {
            int dentro = prof > 0 && prof <= 64 && llamada[prof - 1];
            if (punto_y_coma || !dentro) {
                /* 1,234,567 de miles no: solo si tras la coma no hay exactamente 3 cifras y otra coma */
                out[k++] = '.';
                continue;
            }
        }
        out[k++] = c;
    }
    out[k] = 0;
}

/* ---------------------------------------------------------------- sesion */
static struct mate_sesion *mt_ses;
int mt_en_hoja;
const char *mt_var_usuario(const char *nombre)
{
    if (!mt_ses) return 0;
    if ((!scmp(nombre, "ans") || !scmp(nombre, "resp") || !scmp(nombre, "ultimo")) && mt_ses->ans[0]) return mt_ses->ans;
    for (int i = 0; i < mt_ses->nv; i++) if (!mt_ses->v[i].param[0] && !scmp(mt_ses->v[i].nom, nombre)) return mt_ses->v[i].val;
    return 0;
}
const char *mt_fun_usuario(const char *nombre, const char **param)
{
    if (!mt_ses) return 0;
    for (int i = 0; i < mt_ses->nv; i++) if (mt_ses->v[i].param[0] && !scmp(mt_ses->v[i].nom, nombre)) { *param = mt_ses->v[i].param; return mt_ses->v[i].val; }
    return 0;
}
void mate_sesion_limpia(struct mate_sesion *s) { if (!s) return; int g = s->grados; uint8_t *p = (uint8_t *)s; for (uint32_t i = 0; i < sizeof *s; i++) p[i] = 0; s->grados = g; }
uint32_t mate_sesion_lista(const struct mate_sesion *s, char *o, uint32_t cap)
{
    if (!cap) return 0;
    o[0] = 0;
    if (!s) return 0;
    for (int i = 0; i < s->nv; i++) {
        if (i) mt_cat(o, "; ", cap);
        mt_cat(o, s->v[i].nom, cap);
        if (s->v[i].param[0]) { mt_cat(o, "(", cap); mt_cat(o, s->v[i].param, cap); mt_cat(o, ")", cap); }
        mt_cat(o, " = ", cap); mt_cat(o, s->v[i].val, cap);
    }
    return mt_slen(o);
}
static int guarda(struct mate_sesion *s, const char *nom, const char *param, const char *val)
{
    int k;
    for (k = 0; k < s->nv; k++) if (!scmp(s->v[k].nom, nom)) break;
    if (k == s->nv) { if (s->nv >= MATE_VARS) return -1; s->nv++; }
    mt_cpy(s->v[k].nom, nom, sizeof s->v[k].nom);
    mt_cpy(s->v[k].param, param ? param : "", sizeof s->v[k].param);
    mt_cpy(s->v[k].val, val, sizeof s->v[k].val);
    return 0;
}

/* ---------------------------------------------------------------- puente con la hoja */
static int num_txt(f64 v, char *o, uint32_t cap)
{
    char b[F64_STR_MAX];
    f64_to_str(v, b, 10);
    mt_cpy(o, b, cap);
    return 0;
}
/* listas que se escriben en columnas de la hoja de trabajo (B, C, ...) para pasarlas como rangos */
static int nlistas; static mt_e *listas[8];
static int hoja_calcula(const char *ui, const char *canon, struct hj_valor *v, char *txt, uint32_t cap)
{
    if (!hj_libro_nuevo || !hj_escribe || !hj_recalcula || !hj_valor_de || !hj_alloc) return -2;
    struct hj_libro *l = (struct hj_libro *)hj_alloc(sizeof *l);
    if (!l) return -1;
    uint8_t *p = (uint8_t *)l; for (uint32_t i = 0; i < sizeof *l; i++) p[i] = 0;
    if (hj_libro_nuevo(l)) { hj_free(l); return -1; }
    int err = 0, ok = -1;
    for (int i = 0; i < nlistas; i++) {
        mt_e *L = listas[i]; uint32_t fila = 0;
        for (int j = 0; j < L->n; j++) {
            mt_e *g = L->a[j];
            int nc = g->t == E_LISTA ? g->n : 1;
            for (int k = 0; k < nc; k++) { f64 xv; mt_e *h = g->t == E_LISTA ? g->a[k] : g; if (num_valor(h, &xv) && hj_pon_num) hj_pon_num(l, 0, fila, 1u + (uint32_t)k + (uint32_t)i * 26u, xv); }
            fila++;
        }
    }
    if (ui) { char b[1200]; mt_cpy(b, "=", sizeof b); mt_cat(b, ui, sizeof b); ok = hj_escribe(l, 0, 0, 0, b, &err); }
    if (ok && canon && hj_pon_form) ok = hj_pon_form(l, 0, 0, 0, canon);
    int r = -1;
    if (!ok) {
        hj_recalcula(l);
        hj_valor_de(l, 0, 0, 0, v);
        r = 0;
        if (v->t == HJ_TXT && txt) mt_cpy(txt, v->s ? v->s : "", cap);
    }
    hj_libro_libera(l);
    hj_free(l);
    return r;
}
static const char *const HJ_ERRS[] = { "", "#NULO!", "#DIV/0!", "#VALOR!", "#REF!", "#NOMBRE?", "#NUM!", "#N/A", "referencia circular" };
int mt_excel_num(const char *nombre, const f64 *args, int n, f64 *r)
{
    if (mt_en_hoja) return -1;
    const char *en = hj_func_en ? hj_func_en(nombre) : 0;
    char canon[1200]; mt_cpy(canon, en ? en : nombre, sizeof canon);
    mt_cat(canon, "(", sizeof canon);
    for (int i = 0; i < n; i++) { char b[40]; if (i) mt_cat(canon, ",", sizeof canon); num_txt(args[i], b, sizeof b); mt_cat(canon, b, sizeof canon); }
    mt_cat(canon, ")", sizeof canon);
    struct hj_valor v;
    if (hoja_calcula(0, canon, &v, 0, 0)) return -1;
    if (v.t == HJ_NUM) { *r = v.n; return 0; }
    if (v.t == HJ_BOOL) { *r = v.n; return 0; }
    return -1;
}
/* "A1" de (fila, columna) desde 0 */
static void hj_dir_txt(uint32_t f, uint32_t c, char *o)
{
    char l[8]; int n = 0; c++;
    while (c && n < 6) { c--; l[n++] = (char)('A' + c % 26); c /= 26; }
    int k = 0; while (n) o[k++] = l[--n];
    char d[12]; int m = 0; f++; while (f) { d[m++] = (char)('0' + f % 10); f /= 10; }
    while (m) o[k++] = d[--m];
    o[k] = 0;
}
mt_e *mt_excel_expr(mt_e *e)
{
    if (mt_en_hoja) { mt_error("dentro de la hoja no se puede volver a llamar a la hoja"); return 0; }
    struct hj_valor v; char txt[600]; int r;
    nlistas = 0;
    if (!e->s && e->n == 1 && e->a[0]->t == E_TXT) {
        r = hoja_calcula(e->a[0]->s, e->a[0]->s, &v, txt, sizeof txt);
    } else {
        const char *en = hj_func_en ? hj_func_en(e->s) : 0;
        char canon[1500]; mt_cpy(canon, en ? en : e->s, sizeof canon); mt_cat(canon, "(", sizeof canon);
        for (int i = 0; i < e->n; i++) {
            char b[400];
            if (i) mt_cat(canon, ",", sizeof canon);
            if (e->a[i]->t == E_TXT) { mt_cat(canon, "\"", sizeof canon); mt_cat(canon, e->a[i]->s, sizeof canon); mt_cat(canon, "\"", sizeof canon); continue; }
            f64 x;
            if (e->a[i]->t == E_LISTA) {
                /* una lista o matriz va a unas celdas de la hoja de trabajo y se pasa como rango */
                mt_e *L = e->a[i];
                if (nlistas >= 8 || !L->n || L->n > 5000) return 0;
                int nc = L->a[0]->t == E_LISTA ? L->a[0]->n : 1;
                if (nc < 1 || nc > 26) return 0;
                int c0 = 1 + nlistas * 26;
                listas[nlistas++] = L;
                char r1[16], r2[16]; hj_dir_txt(0, (uint32_t)c0, r1); hj_dir_txt((uint32_t)L->n - 1, (uint32_t)(c0 + nc - 1), r2);
                mt_cat(canon, r1, sizeof canon); mt_cat(canon, ":", sizeof canon); mt_cat(canon, r2, sizeof canon);
                continue;
            }
            if (!num_valor(e->a[i], &x)) return 0;
            num_txt(x, b, sizeof b); mt_cat(canon, b, sizeof canon);
        }
        mt_cat(canon, ")", sizeof canon);
        r = hoja_calcula(0, canon, &v, txt, sizeof txt);
    }
    if (r == -2) { mt_error("la hoja de calculo no esta disponible aqui"); return 0; }
    if (r) { mt_error("la hoja no entiende esa formula"); return 0; }
    if (v.t == HJ_NUM) return e_real(v.n);
    if (v.t == HJ_BOOL) return e_txt(f64_eq(v.n, 0) ? "falso" : "verdadero");
    if (v.t == HJ_TXT) return e_txt(txt);
    if (v.t == HJ_ERR) { char m[80]; mt_cpy(m, "la hoja devuelve ", sizeof m); mt_cat(m, v.err < 9 ? HJ_ERRS[v.err] : "error", sizeof m); mt_error(m); return 0; }
    return e_txt("");
}

/* ---------------------------------------------------------------- resultado */
static void tipo_de(const mt_e *e, char *t)
{
    const char *s = "expresion";
    if (e->t == E_NUM || e->t == E_REAL) s = "numero";
    else if (e->t == E_TXT) s = (!scmp(e->s, "verdadero") || !scmp(e->s, "falso")) ? "logico" : "texto";
    else if (e->t == E_INF) s = "numero";
    else if (e->t == E_LISTA) { s = e_es_matriz(e, 0, 0) ? "matriz" : "lista"; if (e->n && e->a[0]->t == E_IGUAL) s = "soluciones"; if (e->n && e->a[0]->t == E_LISTA && e->a[0]->n && e->a[0]->a[0]->t == E_IGUAL) s = "soluciones"; }
    else if (e->t == E_IGUAL) s = "soluciones";
    else if (e_es_cte(e)) s = "numero";
    mt_cpy(t, s, 16);
}
static int merece_aprox(const mt_e *e)
{
    if (e->t == E_NUM) return !rac_es_ent(e->q);
    if (e->t == E_REAL || e->t == E_INF || e->t == E_TXT || e->t == E_VAR) return 0;
    if (e->t == E_LISTA || e->t == E_IGUAL) { for (int i = 0; i < e->n; i++) if (merece_aprox(e->a[i])) return 1; return 0; }
    f64 v;
    return num_valor(e, &v);
}
static uint32_t aprox_txt(const mt_e *e, char *o, uint32_t cap)
{
    if (e->t == E_LISTA || e->t == E_IGUAL) {
        uint32_t k = 0;
        if (e->t == E_LISTA && cap > 1) o[k++] = '[';
        for (int i = 0; i < e->n; i++) {
            if (i && k + 3 < cap) { if (e->t == E_IGUAL) { o[k++] = ' '; o[k++] = '='; o[k++] = ' '; } else { o[k++] = ','; o[k++] = ' '; } }
            if (e->t == E_IGUAL && i == 0) { k += mt_imprime(e->a[0], o + k, cap - k); continue; }
            k += aprox_txt(e->a[i], o + k, cap - k);
        }
        if (e->t == E_LISTA && k + 1 < cap) o[k++] = ']';
        o[k < cap ? k : cap - 1] = 0;
        return k;
    }
    f64 v;
    if (num_valor(e, &v)) return mt_f64_txt(v, o, cap);
    if (e->t == E_NUM) return mt_f64_txt(rac_a_f64(e->q), o, cap);
    /* expresion con letras: los numeros en decimal */
    mt_e *a = aprox(e);
    return mt_imprime(a, o, cap);
}
static void ini_calculo(struct mate_sesion *s)
{
    mt_suelta();
    mt_sin_memoria = 0; mt_err[0] = 0; mt_nota[0] = 0; mt_pasos = 0; mt_reinicia_lector(); mt_reinicia();
    mt_graf_fun[0] = 0;   /* SOMA_376_GRAFICAS */
    mt_ses = s;
    mt_grados = s ? s->grados : 0;
}
static int es_asignacion(const char *t, char *nom, char *param, const char **rhs)
{
    /* nombre := expr  o  f(x, y) := expr */
    int i = 0; while (t[i] == ' ') i++;
    int j = 0;
    if (!es_letra((unsigned char)t[i])) return 0;
    while ((es_letra((unsigned char)t[i]) || es_cifra(t[i])) && j < 23) nom[j++] = t[i++];
    nom[j] = 0;
    param[0] = 0;
    while (t[i] == ' ') i++;
    if (t[i] == '(') {
        i++; int k = 0;
        while (t[i] && t[i] != ')' && k < 39) { if (t[i] != ' ') param[k++] = t[i] == ';' ? ',' : t[i]; i++; }
        param[k] = 0;
        if (t[i] != ')') return 0;
        i++;
        while (t[i] == ' ') i++;
    }
    if (t[i] == ':' && t[i + 1] == '=') { *rhs = t + i + 2; return 1; }
    return 0;
}
static int tiene_orden(const mt_e *e) { if (e->t == E_FUN && e->f >= F_ORDENES) return 1; for (int i = 0; i < e->n; i++) if (tiene_orden(e->a[i])) return 1; return 0; }
static int dentro;
char *mt_pila_base;
static int evalua_r(struct mate_sesion *s, const char *orden, struct mate_res *r)
{
    char nom[24], param[40]; const char *rhs = 0;
    uint32_t largo_orden = mt_slen(orden);
    if (largo_orden > 200000) { mt_cpy(r->err, "la orden es demasiado larga", sizeof r->err); return -1; }
    char *t = (char *)mt_mem(largo_orden + 1);
    mt_cpy(t, orden, largo_orden + 1);
    /* quita espacios, un '=' inicial (estilo hoja) y un '?' final */
    char *p = t; while (*p == ' ' || *p == '\t') p++;
    if (*p == '=' && p[1] != '=') p++;
    uint32_t n = mt_slen(p); while (n && (p[n - 1] == ' ' || p[n - 1] == '?' || p[n - 1] == '\n' || p[n - 1] == '\r')) p[--n] = 0;
    if (!n) { mt_cpy(r->err, "no hay nada que calcular", sizeof r->err); return -1; }
    if (es_asignacion(p, nom, param, &rhs)) {
        if (!s) { mt_cpy(r->err, "las variables necesitan una sesion", sizeof r->err); return -1; }
        if (mt_func_id(nom, 1) || !scmp(nom, "pi") || !scmp(nom, "e") || !scmp(nom, "i")) { mt_cpy(r->err, "ese nombre esta reservado", sizeof r->err); return -1; }
        char err[300];
        if (param[0]) {
            /* funcion: se guarda el cuerpo tal cual (comprobando que se lee) */
            mt_e *b = mt_lee(rhs, err, sizeof err);
            if (!b) { mt_cpy(r->err, err, sizeof r->err); return -1; }
            char *txt = (char *)mt_mem(480); mt_imprime(b, txt, 480);
            if (guarda(s, nom, param, txt)) { mt_cpy(r->err, "no caben mas definiciones en la sesion", sizeof r->err); return -1; }
            mt_cpy(r->txt, nom, sizeof r->txt); mt_cat(r->txt, "(", sizeof r->txt); mt_cat(r->txt, param, sizeof r->txt); mt_cat(r->txt, ") = ", sizeof r->txt); mt_cat(r->txt, txt, sizeof r->txt);
            mt_cpy(r->tipo, "asignacion", sizeof r->tipo);
            r->ok = 1; r->exacto = 1;
            return 0;
        }
        mt_e *e = mt_lee(rhs, err, sizeof err);
        if (!e) { mt_cpy(r->err, err, sizeof r->err); return -1; }
        mt_e *v = simp(e);
        if (mt_err[0] || mt_sin_memoria) { mt_cpy(r->err, mt_sin_memoria ? "el calculo es demasiado grande" : mt_err, sizeof r->err); return -1; }
        char *txt = (char *)mt_mem(480);
        if (mt_imprime(v, txt, 480) >= 470 || mt_txt_largo) { mt_cpy(r->err, "el valor es demasiado largo para guardarlo", sizeof r->err); return -1; }
        if (guarda(s, nom, 0, txt)) { mt_cpy(r->err, "no caben mas variables en la sesion", sizeof r->err); return -1; }
        mt_cpy(r->txt, nom, sizeof r->txt); mt_cat(r->txt, " = ", sizeof r->txt); mt_cat(r->txt, txt, sizeof r->txt);
        if (merece_aprox(v)) aprox_txt(v, r->aprox, sizeof r->aprox);
        f64 x; if (num_valor(v, &x)) { r->es_num = 1; r->valor = x; }
        mt_cpy(r->tipo, "asignacion", sizeof r->tipo);
        r->ok = 1; r->exacto = !aprox_tiene_real(v);
        return 0;
    }
    char err[300];
    mt_e *e = mt_lee(p, err, sizeof err);
    if (!e) { mt_cpy(r->err, err, sizeof r->err); return -1; }
    int indefinida = e->t == E_FUN && e->f == F_INTEGRA && e->n <= 2;
    /* una igualdad suelta: con letras se resuelve; sin ellas se comprueba */
    if (e->t == E_IGUAL && !tiene_orden(e)) {
        const char *v[4]; int nv = 0; e_vars(e, v, &nv, 4);
        if (nv) { mt_e *o = e_fun(F_RESUELVE, 1, e, 0); e = o; }
        else {
            mt_e *d = simp(e_resta(e->a[0], e->a[1]));
            if (mt_err[0]) { mt_cpy(r->err, mt_err, sizeof r->err); return -1; }
            f64 dv; int igual;
            if (d->t == E_NUM) igual = rac_es_cero(d->q);
            else if (num_valor(d, &dv)) { f64 a = ev(e->a[0], 0, 0); igual = f64_lt((dv >> 63) ? f64_sub(0, dv) : dv, f64_mul(f64_parse("1e-12", 0), f64_add(F(1), (a >> 63) ? f64_sub(0, a) : a))); if (igual) mt_anota("igualdad comprobada numericamente"); }
            else igual = 0;
            mt_cpy(r->txt, igual ? "verdadero" : "falso", sizeof r->txt);
            mt_cpy(r->tipo, "logico", sizeof r->tipo);
            r->ok = 1; r->exacto = 1;
            return 0;
        }
    }
    mt_e *v = simp(e);
    if (mt_sin_memoria) { mt_cpy(r->err, "el calculo es demasiado grande", sizeof r->err); return -1; }
    if (mt_err[0]) { mt_cpy(r->err, mt_err, sizeof r->err); return -1; }
    if (v->t == E_REAL && f64_is_nan(v->r)) { mt_cpy(r->err, "el resultado no esta definido", sizeof r->err); return -1; }
    uint32_t k = mt_imprime(v, r->txt, sizeof r->txt);
    if (k >= sizeof r->txt - 2 || mt_txt_largo) {
        mt_cpy(r->err, "el resultado es demasiado largo para mostrarlo", sizeof r->err);
        if (v->t == E_NUM && rac_es_ent(v->q)) {
            /* un entero enorme: cuantas cifras tiene y como empieza */
            char c[20]; uint32_t n = ent_cabeza(v->q.n, c, 16);
            char b[64]; uint32_t j = 0;
            if (v->q.n.neg) b[j++] = '-';
            b[j++] = c[0]; b[j++] = '.';
            for (uint32_t i = 1; c[i]; i++) b[j++] = c[i];
            b[j++] = 'e'; b[j++] = '+'; b[j] = 0;
            char e10[16], ss[16]; uint32_t x = n - 1; int m = 0; char t[16]; do { t[m++] = (char)('0' + x % 10); x /= 10; } while (x); int q = 0; while (m) e10[q++] = t[--m]; e10[q] = 0;
            x = n; m = 0; do { t[m++] = (char)('0' + x % 10); x /= 10; } while (x); q = 0; while (m) ss[q++] = t[--m]; ss[q] = 0;
            mt_cpy(r->aprox, b, sizeof r->aprox); mt_cat(r->aprox, e10, sizeof r->aprox);
            mt_cpy(r->err, "el resultado es un entero de ", sizeof r->err); mt_cat(r->err, ss, sizeof r->err); mt_cat(r->err, " cifras: demasiado largo para mostrarlo entero", sizeof r->err);
            r->es_num = 1; r->valor = f64_div(F(1), F(0));
        } else if (merece_aprox(v)) aprox_txt(v, r->aprox, sizeof r->aprox);
        return -1;
    }
    if (indefinida && v->t != E_FUN) mt_cat(r->txt, " + C", sizeof r->txt);
    tipo_de(v, r->tipo);
    if (mt_graf_fun[0] && v->t == E_TXT) {    /* SOMA_376_GRAFICAS */
        mt_cpy(r->tipo, "grafica", sizeof r->tipo);
        mt_cpy(r->graf, mt_graf_fun, sizeof r->graf); mt_cpy(r->gvar, mt_graf_var, sizeof r->gvar);
        r->gx0 = mt_graf_x0; r->gx1 = mt_graf_x1;
        r->ok = 1; r->exacto = 1;
        return 0;
    }
    if (merece_aprox(v)) aprox_txt(v, r->aprox, sizeof r->aprox);
    if (v->t == E_NUM && !rac_es_ent(v->q)) {
        /* denominador 2^a 5^b: el decimal es exacto y finito */
        mt_ent d = v->q.d; int a2 = 0, a5 = 0;
        while (!ent_mod_u32(d, 2) && a2 < 200) { d = ent_div_u32(d, 2); a2++; }
        while (!ent_mod_u32(d, 5) && a5 < 200) { d = ent_div_u32(d, 5); a5++; }
        int dig = a2 > a5 ? a2 : a5;
        if (d.n == 1 && d.d[0] == 1 && dig <= 40) { int ex; rac_dec(v->q, dig, r->aprox, sizeof r->aprox, &ex); r->aprox_exacta = ex; }
    }
    f64 x;
    if (v->t == E_NUM) { r->es_num = 1; r->valor = rac_a_f64(v->q); }
    else if (num_valor(v, &x)) { r->es_num = 1; r->valor = x; }
    else if (v->t == E_INF) { r->es_num = 1; r->valor = f64_div(v->f == 2 ? F(-1) : F(1), F(0)); }
    r->exacto = !aprox_tiene_real(v);
    r->ok = 1;
    if (s && k < sizeof s->ans - 1 && (v->t != E_TXT)) mt_cpy(s->ans, r->txt, sizeof s->ans);
    if (s && indefinida) { /* ans sin "+ C" */ char *c = s->ans; uint32_t L = mt_slen(c); if (L > 4 && !scmp(c + L - 4, " + C")) c[L - 4] = 0; }
    return 0;
}
int aprox_tiene_real(const mt_e *e) { if (e->t == E_REAL) return 1; for (int i = 0; i < e->n; i++) if (aprox_tiene_real(e->a[i])) return 1; return 0; }
int mate_evalua(struct mate_sesion *s, const char *orden, struct mate_res *r)
{
    uint8_t *z = (uint8_t *)r; for (uint32_t i = 0; i < sizeof *r; i++) z[i] = 0;
    MT_LOCK();
    if (dentro) { MT_UNLOCK(); mt_cpy(r->err, "calculo anidado: el motor ya esta ocupado en este hilo", sizeof r->err); return -1; }
    dentro = 1;
    mt_pila_base = (char *)__builtin_frame_address(0);
    ini_calculo(s);
    int rc;
    mt_t0 = ahora_ms(); mt_motivo = 0;
    if (SALTO_PON(mt_salto) == 0) {
        mt_salto_listo = 1;
        rc = evalua_r(s, orden ? orden : "", r);
        mt_salto_listo = 0;
    } else {
        rc = -1;
        r->txt[0] = 0; r->aprox[0] = 0;
        if (mt_motivo && mt_motivo[0] == 't') {
            char b[80]; uint32_t s = mate_limite_ms >= 1000u ? mate_limite_ms / 1000u : 1u; char d[12]; int k = 0; char t[12]; do { t[k++] = (char)('0' + s % 10); s /= 10; } while (s && k < 10); int j = 0; while (k) d[j++] = t[--k]; d[j] = 0;
            mt_cpy(b, "el calculo tarda demasiado (mas de ", sizeof b); mt_cat(b, d, sizeof b); mt_cat(b, " s): prueba con algo mas sencillo o aprox(...)", sizeof b);
            mt_cpy(r->err, b, sizeof r->err);
        } else mt_cpy(r->err, "el calculo necesita demasiada memoria", sizeof r->err);
    }
    mt_cpy(r->nota, mt_nota, sizeof r->nota);
    if (rc) r->ok = 0;
    mt_suelta();
    mt_ses = 0;
    dentro = 0;
    MT_UNLOCK();
    return rc;
}
/* SOMA_376_GRAFICAS: ver mate.h */
int mate_muestrea(struct mate_sesion *s, const char *expr, const char *var, f64 x0, f64 x1, int n, f64 *ys, int espera, char *err, uint32_t ecap)
{
    if (err && ecap) err[0] = 0;
    if (espera) MT_LOCK(); else if (!MT_TRYLOCK()) return 1;
    if (dentro) { MT_UNLOCK(); if (err) mt_cpy(err, "el motor esta ocupado", ecap); return 1; }
    dentro = 1;
    mt_pila_base = (char *)__builtin_frame_address(0);
    ini_calculo(s);
    volatile int rc = -1;                                          /* SOMA_650_CI_MAC: con setjmp de verdad, lo que cambia tras el salto va volatile */
    mt_t0 = ahora_ms(); mt_motivo = 0;
    if (SALTO_PON(mt_salto) == 0) {
        mt_salto_listo = 1;
        char e2[300];
        mt_e *e = mt_lee(expr, e2, sizeof e2);
        if (!e) { if (err) mt_cpy(err, e2, ecap); }
        else {
            if (e->t == E_IGUAL && e->n == 2) e = e->a[1];          /* "y = x^2" */
            mt_e *v = simp(e);
            if (mt_err[0]) { if (err) mt_cpy(err, mt_err, ecap); }
            else rc = mt_graf_muestras(v, var && var[0] ? var : "x", x0, x1, n, ys);
        }
        mt_salto_listo = 0;
    } else if (err) mt_cpy(err, mt_motivo && mt_motivo[0] == 't' ? "tarda demasiado" : "sin memoria", ecap);
    mt_suelta();
    mt_ses = 0;
    dentro = 0;
    MT_UNLOCK();
    return rc;
}
uint32_t mate_formatea(const struct mate_res *r, char *o, uint32_t cap)
{
    if (!cap) return 0;
    o[0] = 0;
    if (!r->ok) { mt_cpy(o, "error: ", cap); mt_cat(o, r->err, cap); if (r->aprox[0]) { mt_cat(o, " (aproximadamente ", cap); mt_cat(o, r->aprox, cap); mt_cat(o, ")", cap); } return mt_slen(o); }
    mt_cpy(o, r->txt, cap);
    if (r->aprox[0] && scmp(r->aprox, r->txt)) { mt_cat(o, r->aprox_exacta ? " = " : " \xE2\x89\x88 ", cap); mt_cat(o, r->aprox, cap); }
    if (r->nota[0]) { mt_cat(o, "  (", cap); mt_cat(o, r->nota, cap); mt_cat(o, ")", cap); }
    return mt_slen(o);
}
int mate_calcula(const char *orden, char *out, uint32_t cap)
{
    static struct mate_res r;
    int rc = mate_evalua(0, orden, &r);
    mate_formatea(&r, out, cap);
    return rc;
}
int mate_para_hoja(const char *expr, const f64 *vals, int nvals, f64 *num, char *txt, uint32_t cap)
{
    static struct mate_sesion s; static struct mate_res r;
    MT_LOCK();
    if (dentro) { MT_UNLOCK(); mt_cpy(txt, "calculo anidado", cap); return -1; }
    mate_sesion_limpia(&s);
    static const char *const NOM[] = { "x", "y", "z", "t", "u", "v" };
    for (int i = 0; i < nvals && i < 6; i++) { char b[40]; num_txt(vals[i], b, sizeof b); guarda(&s, NOM[i], 0, b); }
    mt_en_hoja++;
    int rc = mate_evalua(&s, expr, &r);
    mt_en_hoja--;
    MT_UNLOCK();
    if (rc) { mt_cpy(txt, r.err, cap); return -1; }
    if (r.es_num && f64_is_finite(r.valor)) { *num = r.valor; return 0; }
    mt_cpy(txt, r.txt, cap);
    return 1;
}
/* la hoja llama a MATE por este puntero (asi la hoja se puede enlazar sin el motor) */
int (*hj_mate_fn)(const char *expr, const f64 *vals, int nvals, f64 *num, char *txt, uint32_t cap) = mate_para_hoja;
const char *mate_ayuda(void)
{
    return "Motor matematico de SOMA (exacto). Operaciones: + - * / ^ ! % mod, parentesis, implicita (2x). Numeros exactos: 1/3, 2^200, 50!.\n"
           "Constantes: pi e i inf. Funciones: sqrt raiz(x;n) cbrt exp ln log(x) log(x;b) sin cos tan asin acos atan sinh cosh tanh sec csc cot abs signo\n"
           "  suelo techo redondea(x;n) trunc factorial mcd mcm mod comb perm fib max min gamma erf hypot. Las de la hoja (PAGO, VNA, TIR...) tambien.\n"
           "Algebra: simplifica(e) expande(e) factoriza(e|n) resuelve(ec; x) resuelve([ec1; ec2]; [x; y]) raices(p) cociente(p; q; x) sustituye(e; x = 2)\n"
           "Calculo: deriva(f; x; n) integra(f; x) integra(f; x; a; b) limite(f; x; a; derecha|izquierda) sumatorio(f; k; a; b) productorio(f; k; a; b)\n"
           "  taylor(f; x; a; n) edo(y'' + y = 0; y(0) = 1; y'(0) = 0; x = 2)\n"
           "Graficas: grafica(f; x; a; b) grafica([f; g]) -> cortes con los ejes, maximos y minimos, asintotas; la Calculadora la dibuja\n"
           "Matrices: [[1;2];[3;4]] det inversa traspuesta rango autovalores identidad(n) prodesc prodvect norma; M^-1, M*N\n"
           "Numeros: esprimo factores divisores sigprimo modpot(a;b;m) fraccion(0.75) aprox(e; cifras) numerador denominador tabla(f; x; a; b; paso)\n"
           "Sesion: a := 3, f(x) := x^2 + 1, ans = ultimo resultado. Una igualdad con letras se resuelve (x^2 = 4); sin letras se comprueba.";
}
