/* SOMA_466_UNIDADES: ver magnitudes.h */
#include <stdint.h>
#include "magnitudes.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cpy(char *d, const char *s, uint32_t cap) { uint32_t i = 0; if (!cap) return; while (s && s[i] && i + 1 < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void cat(char *d, const char *s, uint32_t cap) { uint32_t k = sl(d); while (s && *s && k + 1 < cap) d[k++] = *s++; if (cap) d[k < cap ? k : cap - 1] = 0; }
static void catn(char *d, int v, uint32_t cap) { char t[12], r[12]; int k = 0, j = 0; if (v < 0) { cat(d, "-", cap); v = -v; } do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v && k < 11); while (k) r[j++] = t[--k]; r[j] = 0; cat(d, r, cap); }
static int cifra(int c) { return c >= '0' && c <= '9'; }
static int letra(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
/* lo que es parte del nombre de una unidad: letras, Ω, µ, º, °, € (no ·, ², ³, ¹ ni los superindices) */
static int sup_utf(const char *p, int *v)                                  /* un superindice: su valor (-1 = el signo menos); 0 si no lo es */
{
    const unsigned char *q = (const unsigned char *)p;
    if (q[0] == 0xC2 && (q[1] == 0xB2 || q[1] == 0xB3 || q[1] == 0xB9)) { *v = q[1] == 0xB2 ? 2 : q[1] == 0xB3 ? 3 : 1; return 2; }
    if (q[0] == 0xE2 && q[1] == 0x81 && (q[2] == 0xB0 || (q[2] >= 0xB4 && q[2] <= 0xB9))) { *v = q[2] == 0xB0 ? 0 : q[2] - 0xB0; return 3; }
    if (q[0] == 0xE2 && q[1] == 0x81 && q[2] == 0xBB) { *v = -1; return 3; }
    return 0;
}
static int letra_u_en(const char *p)
{
    unsigned char c = (unsigned char)*p; int v;
    if (letra(c)) return 1;
    if (c < 0x80) return 0;
    if (c == 0xC2 && (unsigned char)p[1] == 0xB7) return 0;              /* · */
    return !sup_utf(p, &v);
}
static int igual_n(const char *a, uint32_t n, const char *b) { uint32_t i = 0; for (; i < n; i++) if (a[i] != b[i]) return 0; return b[n] == 0; }
static f64 F(const char *s) { return f64_parse(s, 0); }
static f64 fabs_(f64 x) { return x & ~(1ULL << 63); }

/* ---------------------------------------------------------------- la tabla */
/*                 L   M   T   I   Θ   N   J   $  (por dos) */
struct uu { const char *n; int8_t e[UD_N]; const char *k; uint8_t pref; };
static const struct uu U[] = {
    { "m",      { 2, 0, 0, 0, 0, 0, 0, 0 }, "1", 1 }, { "g",   { 0, 2, 0, 0, 0, 0, 0, 0 }, "0.001", 1 }, { "s", { 0, 0, 2, 0, 0, 0, 0, 0 }, "1", 1 },
    { "A",      { 0, 0, 0, 2, 0, 0, 0, 0 }, "1", 1 }, { "K",   { 0, 0, 0, 0, 2, 0, 0, 0 }, "1", 1 }, { "mol", { 0, 0, 0, 0, 0, 2, 0, 0 }, "1", 1 },
    { "cd",     { 0, 0, 0, 0, 0, 0, 2, 0 }, "1", 0 },
    { "N",      { 2, 2, -4, 0, 0, 0, 0, 0 }, "1", 1 }, { "J", { 4, 2, -4, 0, 0, 0, 0, 0 }, "1", 1 }, { "W", { 4, 2, -6, 0, 0, 0, 0, 0 }, "1", 1 },
    { "Pa",     { -2, 2, -4, 0, 0, 0, 0, 0 }, "1", 1 }, { "Hz", { 0, 0, -2, 0, 0, 0, 0, 0 }, "1", 1 }, { "C", { 0, 0, 2, 2, 0, 0, 0, 0 }, "1", 1 },
    { "V",      { 4, 2, -6, -2, 0, 0, 0, 0 }, "1", 1 }, { "ohm", { 4, 2, -6, -4, 0, 0, 0, 0 }, "1", 1 }, { "\316\251", { 4, 2, -6, -4, 0, 0, 0, 0 }, "1", 1 },
    { "F",      { -4, -2, 8, 4, 0, 0, 0, 0 }, "1", 1 }, { "T", { 0, 2, -4, -2, 0, 0, 0, 0 }, "1", 1 }, { "Wb", { 4, 2, -4, -2, 0, 0, 0, 0 }, "1", 1 },
    { "H",      { 4, 2, -4, -4, 0, 0, 0, 0 }, "1", 1 }, { "L", { 6, 0, 0, 0, 0, 0, 0, 0 }, "0.001", 1 }, { "l", { 6, 0, 0, 0, 0, 0, 0, 0 }, "0.001", 1 },
    { "eV",     { 4, 2, -4, 0, 0, 0, 0, 0 }, "1.602176634e-19", 1 }, { "Wh", { 4, 2, -4, 0, 0, 0, 0, 0 }, "3600", 1 },
    { "min",    { 0, 0, 2, 0, 0, 0, 0, 0 }, "60", 0 }, { "h", { 0, 0, 2, 0, 0, 0, 0, 0 }, "3600", 0 }, { "d", { 0, 0, 2, 0, 0, 0, 0, 0 }, "86400", 0 },
    { "t",      { 0, 2, 0, 0, 0, 0, 0, 0 }, "1000", 0 }, { "cal", { 4, 2, -4, 0, 0, 0, 0, 0 }, "4.184", 1 }, { "CV", { 4, 2, -6, 0, 0, 0, 0, 0 }, "735.49875", 0 },
    { "bar",    { -2, 2, -4, 0, 0, 0, 0, 0 }, "100000", 1 }, { "atm", { -2, 2, -4, 0, 0, 0, 0, 0 }, "101325", 0 }, { "mmHg", { -2, 2, -4, 0, 0, 0, 0, 0 }, "133.322387415", 0 },
    { "rad",    { 0, 0, 0, 0, 0, 0, 0, 0 }, "1", 0 }, { "rpm", { 0, 0, -2, 0, 0, 0, 0, 0 }, "0.10471975511966", 0 },
    { "%",      { 0, 0, 0, 0, 0, 0, 0, 0 }, "0.01", 0 }, { "\302\272", { 0, 0, 0, 0, 0, 0, 0, 0 }, "0.0174532925199433", 0 },
    { "\302\260", { 0, 0, 0, 0, 0, 0, 0, 0 }, "0.0174532925199433", 0 }, { "deg", { 0, 0, 0, 0, 0, 0, 0, 0 }, "0.0174532925199433", 0 },
    { "\302\272C", { 0, 0, 0, 0, 2, 0, 0, 0 }, "1", 0 }, { "\302\260C", { 0, 0, 0, 0, 2, 0, 0, 0 }, "1", 0 },
    { "\342\202\254", { 0, 0, 0, 0, 0, 0, 0, 2 }, "1", 0 }, { "$", { 0, 0, 0, 0, 0, 0, 0, 2 }, "1", 0 },
    /* en palabras */
    { "metro", { 2, 0, 0, 0, 0, 0, 0, 0 }, "1", 0 }, { "metros", { 2, 0, 0, 0, 0, 0, 0, 0 }, "1", 0 }, { "km", { 2, 0, 0, 0, 0, 0, 0, 0 }, "1000", 0 },
    { "kilometros", { 2, 0, 0, 0, 0, 0, 0, 0 }, "1000", 0 }, { "kil\303\263metros", { 2, 0, 0, 0, 0, 0, 0, 0 }, "1000", 0 },
    { "segundo", { 0, 0, 2, 0, 0, 0, 0, 0 }, "1", 0 }, { "segundos", { 0, 0, 2, 0, 0, 0, 0, 0 }, "1", 0 }, { "minuto", { 0, 0, 2, 0, 0, 0, 0, 0 }, "60", 0 },
    { "minutos", { 0, 0, 2, 0, 0, 0, 0, 0 }, "60", 0 }, { "hora", { 0, 0, 2, 0, 0, 0, 0, 0 }, "3600", 0 }, { "horas", { 0, 0, 2, 0, 0, 0, 0, 0 }, "3600", 0 },
    { "dia", { 0, 0, 2, 0, 0, 0, 0, 0 }, "86400", 0 }, { "dias", { 0, 0, 2, 0, 0, 0, 0, 0 }, "86400", 0 }, { "d\303\255a", { 0, 0, 2, 0, 0, 0, 0, 0 }, "86400", 0 },
    { "d\303\255as", { 0, 0, 2, 0, 0, 0, 0, 0 }, "86400", 0 }, { "semana", { 0, 0, 2, 0, 0, 0, 0, 0 }, "604800", 0 }, { "semanas", { 0, 0, 2, 0, 0, 0, 0, 0 }, "604800", 0 },
    { "a\303\261o", { 0, 0, 2, 0, 0, 0, 0, 0 }, "31536000", 0 }, { "a\303\261os", { 0, 0, 2, 0, 0, 0, 0, 0 }, "31536000", 0 },
    { "kilogramo", { 0, 2, 0, 0, 0, 0, 0, 0 }, "1", 0 }, { "kilogramos", { 0, 2, 0, 0, 0, 0, 0, 0 }, "1", 0 }, { "gramos", { 0, 2, 0, 0, 0, 0, 0, 0 }, "0.001", 0 },
    { "litro", { 6, 0, 0, 0, 0, 0, 0, 0 }, "0.001", 0 }, { "litros", { 6, 0, 0, 0, 0, 0, 0, 0 }, "0.001", 0 },
    { "newton", { 2, 2, -4, 0, 0, 0, 0, 0 }, "1", 0 }, { "newtons", { 2, 2, -4, 0, 0, 0, 0, 0 }, "1", 0 }, { "julio", { 4, 2, -4, 0, 0, 0, 0, 0 }, "1", 0 },
    { "julios", { 4, 2, -4, 0, 0, 0, 0, 0 }, "1", 0 }, { "vatio", { 4, 2, -6, 0, 0, 0, 0, 0 }, "1", 0 }, { "vatios", { 4, 2, -6, 0, 0, 0, 0, 0 }, "1", 0 },
    { "voltio", { 4, 2, -6, -2, 0, 0, 0, 0 }, "1", 0 }, { "voltios", { 4, 2, -6, -2, 0, 0, 0, 0 }, "1", 0 }, { "amperio", { 0, 0, 0, 2, 0, 0, 0, 0 }, "1", 0 },
    { "amperios", { 0, 0, 0, 2, 0, 0, 0, 0 }, "1", 0 }, { "ohmio", { 4, 2, -6, -4, 0, 0, 0, 0 }, "1", 0 }, { "ohmios", { 4, 2, -6, -4, 0, 0, 0, 0 }, "1", 0 },
    { "kelvin", { 0, 0, 0, 0, 2, 0, 0, 0 }, "1", 0 }, { "grados", { 0, 0, 0, 0, 0, 0, 0, 0 }, "0.0174532925199433", 0 }, { "radianes", { 0, 0, 0, 0, 0, 0, 0, 0 }, "1", 0 },
    { "euro", { 0, 0, 0, 0, 0, 0, 0, 2 }, "1", 0 }, { "euros", { 0, 0, 0, 0, 0, 0, 0, 2 }, "1", 0 }, { "EUR", { 0, 0, 0, 0, 0, 0, 0, 2 }, "1", 0 },
    { "rev", { 0, 0, 0, 0, 0, 0, 0, 0 }, "6.28318530717959", 0 }, { "vueltas", { 0, 0, 0, 0, 0, 0, 0, 0 }, "6.28318530717959", 0 },
    { 0, { 0 }, 0, 0 } };
static const struct { const char *p; const char *k; } PREF[] = { { "G", "1e9" }, { "M", "1e6" }, { "k", "1000" }, { "h", "100" }, { "d", "0.1" }, { "c", "0.01" },
    { "m", "0.001" }, { "u", "1e-6" }, { "\302\265", "1e-6" }, { "\316\274", "1e-6" }, { "n", "1e-9" }, { "p", "1e-12" }, { 0, 0 } };
static void uno(struct ud *r) { for (int i = 0; i < UD_N; i++) r->e[i] = 0; r->k = F64_ONE; }
static int busca(const char *s, uint32_t n, struct ud *r)
{
    for (int i = 0; U[i].n; i++) if (igual_n(s, n, U[i].n)) { for (int j = 0; j < UD_N; j++) r->e[j] = U[i].e[j]; r->k = F(U[i].k); return 0; }
    for (int p = 0; PREF[p].p; p++) {
        uint32_t lp = sl(PREF[p].p);
        if (n <= lp) continue;
        uint32_t q = 0; while (q < lp && s[q] == PREF[p].p[q]) q++;
        if (q < lp) continue;
        for (int i = 0; U[i].n; i++) if (U[i].pref && igual_n(s + lp, n - lp, U[i].n)) { for (int j = 0; j < UD_N; j++) r->e[j] = U[i].e[j]; r->k = f64_mul(F(U[i].k), F(PREF[p].k)); return 0; }
    }
    return -1;
}
static void pot(struct ud *r, int num, int den)                      /* r^(num/den), con los exponentes por dos */
{
    for (int i = 0; i < UD_N; i++) r->e[i] = (int16_t)(r->e[i] * num / den);
    r->k = f64_pow(r->k, f64_div(f64_from_i64(num), f64_from_i64(den)));
}
static int pot_ok(const struct ud *r, int num, int den) { for (int i = 0; i < UD_N; i++) if ((r->e[i] * num) % den) return 0; return 1; }
static void mul(struct ud *a, const struct ud *b, int sg) { for (int i = 0; i < UD_N; i++) a->e[i] = (int16_t)(a->e[i] + sg * b->e[i]); a->k = sg > 0 ? f64_mul(a->k, b->k) : f64_div(a->k, b->k); }

/* ---------------------------------------------------------------- leer una unidad */
struct lu { const char *p; int mal; };
static int u_factor(struct lu *L, struct ud *r);
static int u_termino(struct lu *L, struct ud *r)
{
    if (u_factor(L, r)) return -1;
    /* exponente: ^2, ^-1, ^(1/2), cifras pegadas (m2, s-2) o superindices (m², s⁻¹) */
    const char *q = L->p;
    { int v, n = sup_utf(q, &v);
      if (n) {
          int neg = 0, e = 0, hay = 0;
          while ((n = sup_utf(q, &v))) { if (v < 0) neg = 1; else { e = e * 10 + v; hay = 1; } q += n; }
          if (!hay) return -1;
          if (neg) e = -e;
          pot(r, e, 1); L->p = q; return 0;
      } }
    int con = 0; if (*q == '^') { q++; con = 1; } else if (*q == '*' && q[1] == '*') { q += 2; con = 1; }
    int neg = 0; if (*q == '-' && cifra(q[1])) { neg = 1; q++; }
    if (cifra(*q)) {                                                      /* m^2, m2 */
        int v = 0; while (cifra(*q)) v = v * 10 + (*q++ - '0');
        int den = 1; if (*q == '/' && cifra(q[1]) && con) { q++; den = 0; while (cifra(*q)) den = den * 10 + (*q++ - '0'); if (!den) return -1; }
        if (!pot_ok(r, neg ? -v : v, den)) return -1;
        pot(r, neg ? -v : v, den); L->p = q;
    } else if (con) return -1;
    return 0;
}
static int u_producto(struct lu *L, struct ud *r)
{
    if (u_termino(L, r)) return -1;
    for (;;) {
        const char *q = L->p; while (*q == ' ') q++;
        int sg = 0;
        if (*q == '*' || *q == '.') { sg = 1; q++; }
        else if (q[0] == '\302' && q[1] == '\267') { sg = 1; q += 2; }
        else if (*q == '/') { sg = -1; q++; }
        else if (q > L->p && (letra_u_en(q) || *q == '(')) sg = 1;                         /* N m */
        if (!sg) return 0;
        while (*q == ' ') q++;
        L->p = q;
        struct ud b; if (u_termino(L, &b)) return -1;
        mul(r, &b, sg);
    }
}
static int u_factor(struct lu *L, struct ud *r)
{
    while (*L->p == ' ') L->p++;
    if (*L->p == '(') { L->p++; if (u_producto(L, r)) return -1; while (*L->p == ' ') L->p++; if (*L->p != ')') return -1; L->p++; return 0; }
    if (*L->p == '1' && (L->p[1] == '/' || L->p[1] == ' ')) { L->p++; uno(r); return 0; }    /* 1/s */
    const char *a = L->p;
    if (*a == '%' || *a == '$') { L->p++; return busca(a, 1, r); }
    while (*L->p && letra_u_en(L->p)) L->p++;
    if (L->p == a) return -1;
    return busca(a, (uint32_t)(L->p - a), r);
}
int ud_lee(const char *u, struct ud *r)
{
    uno(r);
    if (!u) return -1;
    while (*u == ' ') u++;
    if (!*u) return -1;
    /* sin unidad dicha con palabras */
    const char *z = u; int letras = 0; for (; *z; z++) if (letra_u_en(z) || *z == '%' || *z == '$') letras = 1;
    if (!letras) return -1;
    struct lu L = { u, 0 };
    if (u_producto(&L, r)) { uno(r); return -1; }
    while (*L.p == ' ' || *L.p == '.') L.p++;
    if (*L.p) { uno(r); return -1; }
    return 0;
}
int ud_igual_dim(const struct ud *a, const struct ud *b) { for (int i = 0; i < UD_N; i++) if (a->e[i] != b->e[i]) return 0; return 1; }
int ud_adimensional(const struct ud *a) { for (int i = 0; i < UD_N; i++) if (a->e[i]) return 0; return 1; }
void ud_txt(const struct ud *u, char *o, uint32_t cap)
{
    if (cap) o[0] = 0;
    static const struct { const char *n; int8_t e[UD_N]; } D[] = {
        { "N", { 2, 2, -4, 0, 0, 0, 0, 0 } }, { "J", { 4, 2, -4, 0, 0, 0, 0, 0 } }, { "W", { 4, 2, -6, 0, 0, 0, 0, 0 } }, { "Pa", { -2, 2, -4, 0, 0, 0, 0, 0 } },
        { "C", { 0, 0, 2, 2, 0, 0, 0, 0 } }, { "V", { 4, 2, -6, -2, 0, 0, 0, 0 } }, { "\316\251", { 4, 2, -6, -4, 0, 0, 0, 0 } }, { 0, { 0 } } };
    for (int i = 0; D[i].n; i++) { int ig = 1; for (int j = 0; j < UD_N; j++) if (D[i].e[j] != u->e[j]) ig = 0; if (ig) { cpy(o, D[i].n, cap); return; } }
    static const char *const B[UD_N] = { "m", "kg", "s", "A", "K", "mol", "cd", "\342\202\254" };
    static const int ORD[UD_N] = { 1, 0, 2, 3, 4, 5, 6, 7 };               /* kg*m^2/s^2 */
    int hay = 0;
    for (int signo = 1; signo >= -1; signo -= 2) {
        int primero = 1, nden = 0;
        if (signo < 0) for (int j = 0; j < UD_N; j++) if (u->e[j] < 0) nden++;
        for (int jj = 0; jj < UD_N; jj++) {
            int j = ORD[jj], e = u->e[j] * signo;
            if (e <= 0) continue;
            if (signo < 0 && primero) { cat(o, hay ? "/" : "1/", cap); if (nden > 1) cat(o, "(", cap); }
            else if (!primero || (signo > 0 && hay)) cat(o, "*", cap);
            cat(o, B[j], cap);
            if (e != 2) { cat(o, "^", cap); if (e % 2) { cat(o, "(", cap); catn(o, e, cap); cat(o, "/2)", cap); } else catn(o, e / 2, cap); }
            primero = 0; hay = 1;
        }
        if (signo < 0 && nden > 1) cat(o, ")", cap);
    }
    if (!hay) cpy(o, "sin unidades", cap);
}
int ud_factor_de_cambio(f64 f)
{
    static const char *const C[] = { "3.6", "1000", "100", "10", "60", "3600", "24", "86400", "1000000", "1000000000", "0.001", "0.01", "1440", "365", "31536000", 0 };
    if (!f64_is_finite(f) || f64_eq(f, 0)) return 0;
    f64 a = fabs_(f), tol = F("1e-9");
    for (int i = 0; C[i]; i++) {
        f64 c = F(C[i]);
        if (f64_lt(fabs_(f64_sub(f64_div(a, c), F64_ONE)), tol) || f64_lt(fabs_(f64_sub(f64_mul(a, c), F64_ONE)), tol)) return 1;
    }
    return 0;
}

/* ---------------------------------------------------------------- la unidad de una expresion */
struct ue { int st; struct ud u; int mono; f64 fac; int esn; f64 v; };    /* st: 1 se sabe, 0 no, -1 error */
struct le { const char *p; ud_sim_fn sim; void *ctx; char *err; uint32_t ecap; int prof; };
static void spp(struct le *L) { while (*L->p == ' ' || *L->p == '\t') L->p++; }
static void ue_num(struct ue *r, f64 v) { r->st = 1; uno(&r->u); r->mono = 1; r->fac = v; r->esn = 1; r->v = v; }
static void ue_no(struct ue *r) { r->st = 0; uno(&r->u); r->mono = 0; r->fac = F64_ONE; r->esn = 0; r->v = 0; }
static void ue_err(struct le *L, struct ue *r, const char *a, const struct ud *x, const char *b, const struct ud *y)
{
    if (L->err && !L->err[0]) {                                         /* el primer fallo es el que se dice */
        cpy(L->err, a, L->ecap);
        if (x) { char t[80]; ud_txt(x, t, sizeof t); cat(L->err, t, L->ecap); }
        if (b) cat(L->err, b, L->ecap);
        if (y) { char t[80]; ud_txt(y, t, sizeof t); cat(L->err, t, L->ecap); }
    }
    r->st = -1;
}
static void e_suma(struct le *L, struct ue *r);
static void args(struct le *L, struct ue *a, int max, int *n)
{
    *n = 0; spp(L);
    if (*L->p == ')') { L->p++; return; }
    for (;;) {
        struct ue x; e_suma(L, &x);
        if (*n < max) a[(*n)++] = x;
        spp(L);
        if (*L->p == ',' || *L->p == ';') { L->p++; continue; }
        if (*L->p == ')') { L->p++; return; }
        /* = dentro de resuelve(...), [ ] ...: se salta hasta el cierre */
        int prof = 0; while (*L->p && !(*L->p == ')' && !prof)) { if (*L->p == '(' || *L->p == '[') prof++; else if (*L->p == ')' || *L->p == ']') prof--; L->p++; }
        if (*L->p) L->p++;
        a[0].st = a[0].st < 0 ? -1 : 0;
        return;
    }
}
static int es(const char *a, uint32_t n, const char *b) { return igual_n(a, n, b); }
static void e_prim(struct le *L, struct ue *r)
{
    spp(L);
    if (L->prof > 60) { ue_no(r); return; }
    const char *p = L->p;
    if (cifra(*p) || (*p == '.' && cifra(p[1]))) {
        const char *fin = 0; f64 v = f64_parse(p, &fin);
        if (!fin || fin == p) { ue_no(r); L->p++; return; }
        /* 2e o 2e*x: el 2 por e */
        L->p = fin;
        ue_num(r, v); return;
    }
    if (*p == '(') {
        L->p++; L->prof++; e_suma(L, r); L->prof--; spp(L);
        if (*L->p == ')') L->p++;
        else if (r->st >= 0) ue_no(r);
        return;
    }
    if (*p == '[') {                                                   /* listas y matrices: no */
        int prof = 0; while (*L->p) { if (*L->p == '[') prof++; else if (*L->p == ']') { prof--; if (!prof) { L->p++; break; } } L->p++; }
        ue_no(r); return;
    }
    if (letra((unsigned char)*p)) {
        const char *a = p; while (letra((unsigned char)*L->p) || cifra(*L->p)) L->p++;
        uint32_t n = (uint32_t)(L->p - a);
        spp(L);
        if (*L->p == '(') {
            L->p++; L->prof++;
            struct ue A[6]; int na = 0; args(L, A, 6, &na);
            L->prof--;
            if (na < 1) { ue_no(r); return; }
            for (int i = 0; i < na; i++) if (A[i].st < 0) { r->st = -1; return; }
            static const char *const TRANS[] = { "sin", "sen", "cos", "tan", "tg", "sec", "csc", "cot", "sinh", "cosh", "tanh", "exp", "ln", "log", "log10", "log2",
                "asin", "acos", "atan", "arcsin", "arccos", "arctan", "asinh", "acosh", "atanh", "erf", "gamma", 0 };
            for (int i = 0; TRANS[i]; i++) if (es(a, n, TRANS[i])) {
                if (A[0].st == 1 && !ud_adimensional(&A[0].u)) {
                    char m[80]; cpy(m, "aplica ", sizeof m); { char nn[16]; uint32_t q = n < 15 ? n : 15; for (uint32_t z = 0; z < q; z++) nn[z] = a[z]; nn[q] = 0; cat(m, nn, sizeof m); }
                    cat(m, " a una cantidad con unidades (", sizeof m); ue_err(L, r, m, &A[0].u, ")", 0); return;
                }
                if (A[0].st == 1 && A[0].mono && f64_lt(F("1e-9"), fabs_(f64_sub(A[0].u.k, F64_ONE))) && (es(a, n, "sin") || es(a, n, "cos") || es(a, n, "tan") || es(a, n, "sen") || es(a, n, "tg"))) {
                    /* un angulo en grados: sin(alpha*pi/180) esta bien (fac/k es un racional pequeno); sin(alpha), no */
                    f64 c = f64_div(A[0].fac, A[0].u.k); int bonito = 0;
                    for (int q = 1; q <= 12 && !bonito; q++) { f64 t = f64_mul(c, f64_from_i64(q)), rt = f64_round(t); if (f64_lt(fabs_(f64_sub(t, rt)), F("1e-6")) && f64_lt(fabs_(rt), f64_from_i64(1000))) bonito = 1; }
                    if (!bonito) { ue_err(L, r, "el angulo esta en grados y sin, cos y tan trabajan en radianes: multiplicalo por pi/180", 0, 0, 0); return; }
                }
                if (A[0].st == 0) { ue_no(r); r->st = 0; uno(&r->u); return; }
                uno(&r->u); r->st = 1; r->mono = 0; r->fac = F64_ONE; r->esn = 0; return;
            }
            if (es(a, n, "sqrt") || es(a, n, "raiz") || es(a, n, "cbrt")) {
                int den = es(a, n, "cbrt") ? 3 : 2;
                if (es(a, n, "raiz") && na >= 2) { if (!A[1].esn || !f64_is_int(A[1].v)) { ue_no(r); return; } den = (int)f64_to_i64(A[1].v); if (den < 1 || den > 12) { ue_no(r); return; } }
                *r = A[0];
                if (r->st != 1) return;
                if (!pot_ok(&r->u, 1, den)) { ue_err(L, r, "la raiz no da una unidad (", &A[0].u, ")", 0); return; }
                pot(&r->u, 1, den); r->fac = f64_pow(r->fac, f64_div(F64_ONE, f64_from_i64(den))); r->esn = 0;
                return;
            }
            if (es(a, n, "abs") || es(a, n, "redondea") || es(a, n, "suelo") || es(a, n, "techo") || es(a, n, "trunc")) { *r = A[0]; r->mono = 0; r->esn = 0; return; }
            if (es(a, n, "max") || es(a, n, "min") || es(a, n, "hypot")) {
                *r = A[0];
                for (int i = 1; i < na; i++) {
                    if (A[i].st != 1 || r->st != 1) { ue_no(r); return; }
                    if (!ud_igual_dim(&A[i].u, &r->u)) { ue_err(L, r, "compara ", &r->u, " con ", &A[i].u); return; }
                }
                r->mono = 0; r->esn = 0; return;
            }
            ue_no(r); return;                                          /* las ordenes del motor y las funciones del usuario */
        }
        if (es(a, n, "pi")) { ue_num(r, F("3.14159265358979")); return; }
        if (es(a, n, "e")) { ue_num(r, F("2.71828182845905")); return; }
        if (es(a, n, "i") || es(a, n, "inf")) { ue_no(r); return; }
        char nom[40]; uint32_t q = n < 39 ? n : 39; for (uint32_t z = 0; z < q; z++) nom[z] = a[z]; nom[q] = 0;
        struct ud u;
        if (L->sim && !L->sim(nom, &u, L->ctx)) { r->st = 1; r->u = u; r->mono = 1; r->fac = F64_ONE; r->esn = 0; r->v = 0; return; }
        ue_no(r); return;
    }
    ue_no(r); if (*L->p) L->p++;
}
static void e_post(struct le *L, struct ue *r)
{
    e_prim(L, r);
    for (;;) {
        spp(L);
        if (*L->p == '!' && L->p[1] != '=') { L->p++; if (r->st == 1 && !ud_adimensional(&r->u)) { ue_err(L, r, "factorial de algo con unidades (", &r->u, ")", 0); return; } if (r->st == 1) { r->mono = 0; r->esn = 0; } continue; }
        if (*L->p == '%') { L->p++; if (r->st == 1) { r->fac = f64_div(r->fac, f64_from_i64(100)); r->v = f64_div(r->v, f64_from_i64(100)); } continue; }
        if (*L->p == '\'') { L->p++; ue_no(r); continue; }
        return;
    }
}
static void e_unario(struct le *L, struct ue *r);
static void e_pot(struct le *L, struct ue *r)
{
    e_post(L, r);
    spp(L);
    int dos = L->p[0] == '*' && L->p[1] == '*';
    if (L->p[0] != '^' && !dos) return;
    L->p += dos ? 2 : 1;
    struct ue x; L->prof++; e_unario(L, &x); L->prof--;
    if (r->st < 0 || x.st < 0) { r->st = -1; return; }
    if (x.st == 1 && !ud_adimensional(&x.u)) { ue_err(L, r, "el exponente tiene unidades (", &x.u, ")", 0); return; }
    if (r->st != 1) return;
    if (!x.esn) {                                                      /* exponente con simbolos: solo sin unidades */
        if (!ud_adimensional(&r->u)) { if (x.st == 1) ue_err(L, r, "se eleva ", &r->u, " a un exponente que no es un numero", 0); else ue_no(r); return; }
        r->mono = 0; r->esn = 0; return;
    }
    /* exponente numero: racional p/q pequeno */
    int num = 0, den = 0;
    for (int q = 1; q <= 12 && !den; q++) { f64 t = f64_mul(x.v, f64_from_i64(q)); f64 rt = f64_round(t); if (f64_lt(fabs_(f64_sub(t, rt)), F("1e-9"))) { num = (int)f64_to_i64(rt); den = q; } }
    if (!den || num > 60 || num < -60) { if (ud_adimensional(&r->u)) { r->mono = 0; r->esn = 0; return; } ue_err(L, r, "exponente raro para una cantidad con unidades (", &r->u, ")", 0); return; }
    if (!pot_ok(&r->u, num, den)) { ue_err(L, r, "la potencia no da una unidad (", &r->u, ")", 0); return; }
    pot(&r->u, num, den);
    r->fac = f64_pow(r->fac, x.v);
    if (r->esn) r->v = f64_pow(r->v, x.v);
}
static void e_unario(struct le *L, struct ue *r)
{
    spp(L);
    if (*L->p == '-') { L->p++; e_unario(L, r); if (r->st == 1) { r->fac = f64_sub(0, r->fac); r->v = f64_sub(0, r->v); } return; }
    if (*L->p == '+') { L->p++; e_unario(L, r); return; }
    e_pot(L, r);
}
static int es_mod_(struct le *L) { const char *q = L->p; return q[0] == 'm' && q[1] == 'o' && q[2] == 'd' && q[3] == ' '; }
static void e_prod(struct le *L, struct ue *r)
{
    e_unario(L, r);
    for (;;) {
        spp(L);
        int sg = 0;
        if (*L->p == '*' && L->p[1] != '*') { sg = 1; L->p++; }
        else if (*L->p == '/') { sg = -1; L->p++; }
        else if (es_mod_(L)) { L->p += 3; struct ue x; e_unario(L, &x); if (x.st < 0) r->st = -1; else if (r->st == 1 && x.st == 1 && !ud_igual_dim(&r->u, &x.u)) ue_err(L, r, "mod entre ", &r->u, " y ", &x.u); if (r->st == 1) { r->mono = 0; r->esn = 0; } continue; }
        else if (*L->p && (letra((unsigned char)*L->p) || cifra(*L->p) || *L->p == '(')) sg = 1;     /* 2x */
        if (!sg) return;
        struct ue x; e_unario(L, &x);
        if (r->st < 0 || x.st < 0) { r->st = -1; continue; }
        if (r->st == 0 || x.st == 0) { r->st = 0; continue; }
        mul(&r->u, &x.u, sg);
        r->mono = r->mono && x.mono;
        r->fac = sg > 0 ? f64_mul(r->fac, x.fac) : f64_div(r->fac, x.fac);
        if (r->esn && x.esn) r->v = sg > 0 ? f64_mul(r->v, x.v) : f64_div(r->v, x.v); else r->esn = 0;
    }
}
static void e_suma(struct le *L, struct ue *r)
{
    e_prod(L, r);
    for (;;) {
        spp(L);
        int sg = 0;
        if (*L->p == '+') sg = 1; else if (*L->p == '-') sg = -1;
        if (!sg) return;
        L->p++;
        struct ue x; e_prod(L, &x);
        if (r->st < 0 || x.st < 0) { r->st = -1; continue; }
        if (r->st == 1 && x.st == 1) {
            if (!ud_igual_dim(&r->u, &x.u) && (r->esn || x.esn)) { ue_no(r); continue; }   /* t + 1: no se sabe que es el 1 */
            if (!ud_igual_dim(&r->u, &x.u)) { ue_err(L, r, sg > 0 ? "suma " : "resta ", &r->u, " y ", &x.u); continue; }
            /* la escala de cada sumando: la de sus unidades entre sus numeros (dkm*1000 ya esta en metros) */
            f64 ka = r->mono && !f64_eq(r->fac, 0) ? f64_div(r->u.k, r->fac) : r->u.k, kb = x.mono && !f64_eq(x.fac, 0) ? f64_div(x.u.k, x.fac) : x.u.k;
            f64 q = f64_div(ka, kb);
            if (ud_factor_de_cambio(q) && !(r->esn || x.esn)) {
                ue_err(L, r, sg > 0 ? "suma cantidades de la misma magnitud en unidades distintas: hay que pasarlas a la misma" : "resta cantidades de la misma magnitud en unidades distintas: hay que pasarlas a la misma", 0, 0, 0);
                continue;
            }
            /* la unidad de la suma: la de la escala comun */
            r->u.k = ka; r->mono = 0;
            if (r->esn && x.esn) r->v = sg > 0 ? f64_add(r->v, x.v) : f64_sub(r->v, x.v); else r->esn = 0;
            continue;
        }
        if (r->st == 1 && x.st == 0) { r->st = 0; continue; }
        if (r->st == 0) continue;
    }
}
int ud_expr(const char *expr, ud_sim_fn sim, void *ctx, struct ud *r, int *monomio, f64 *fac, char *err, uint32_t ecap)
{
    if (ecap) err[0] = 0;
    struct le L = { expr, sim, ctx, err, ecap, 0 };
    struct ue x;
    if (!expr || !*expr) return 0;
    e_suma(&L, &x);
    spp(&L);
    if (x.st < 0) return -1;
    if (*L.p == '=') return 0;                                          /* una igualdad: aqui no */
    if (*L.p) return 0;
    if (x.st == 0) return 0;
    *r = x.u; if (monomio) *monomio = x.mono; if (fac) *fac = x.fac;
    return 1;
}
