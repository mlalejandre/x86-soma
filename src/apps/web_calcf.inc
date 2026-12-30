/* SOMA_992_REAL: las funciones de calc(): round(), mod(), rem(), abs(), sign(), sqrt(), pow(), hypot(), exp(), log(), sin(), cos(), tan(), asin(),
 * acos(), atan(), atan2() y las constantes pi, e e infinity. Va dentro de web_css.c. Los valores, en milesimas, como todo calc(). */
#include "web_f64.h"
static int calc_val(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth);
static int64_t cf_v(const struct lin *a) { return a->scalar ? a->sc : a->px + calc_pct(a->pct); }
static f64 cf_f(int64_t v) { return f64_div(f64_from_i64(v), f64_from_i64(1000)); }
static int64_t cf_i(f64 v)
{
    if (f64_is_nan(v)) return 0;
    v = f64_mul(v, f64_from_i64(1000)); f64 t = f64_from_i64(2000000000000LL);
    if (f64_lt(t, v)) v = t; else if (f64_lt(v, f64_neg(t))) v = f64_neg(t);
    return f64_to_i64(f64_floor(f64_add(v, 0x3FE0000000000000ULL)));
}
static f64 cf_rad(const struct lin *a) { return a->ang ? f64_div(f64_mul(cf_f(a->sc), F64_PI), f64_from_i64(180)) : cf_f(cf_v(a)); }
static int64_t cf_suelo(int64_t a, int64_t b) { int64_t q = a / b; if (a % b && (a < 0) != (b < 0)) q--; return q; }
static int calc_funcion(const char **pp, const char *end, const struct lctx *cx, struct lin *o, int depth)
{
    static const char *const NOM[] = { "round", "mod", "rem", "abs", "sign", "sqrt", "pow", "hypot", "exp", "log", "sin", "cos", "tan", "asin", "acos", "atan", "atan2", "pi", "e", "infinity" };
    const char *p = *pp, *s = p; while (p < end && (wu_isalpha(*p) || wu_isdigit(*p))) p++;
    uint32_t n = (uint32_t)(p - s); int f = -1; for (int i = 0; i < 20; i++) if (wu_strlen(NOM[i]) == n && wu_strnieq(s, NOM[i], n)) f = i;
    if (n == 3 && wu_strnieq(s, "env", 3) && p < end && *p == '(') {      /* SOMA_1009: env(safe-area-inset-top, 20px): los margenes de un movil con muesca, aqui cero; las que no hay, lo que traigan detras */
        p++; while (p < end && wu_isspace(*p)) p++;
        const char *a = p; while (p < end && *p != ',' && *p != ')') p++;
        int hay = (p - a > 9 && wu_strnieq(a, "safe-area", 9)) || (p - a > 14 && wu_strnieq(a, "keyboard-inset", 14)); struct lin r; memset(&r, 0, sizeof r); memset(o, 0, sizeof *o);
        if (p < end && *p == ',') { p++; if (hay) { int d = 0; while (p < end && (d || *p != ')')) { if (*p == '(') d++; else if (*p == ')') d--; p++; } } else if (!calc_val(&p, end, cx, &r, depth + 1)) return 0; }
        else if (!hay) return 0;
        while (p < end && wu_isspace(*p)) p++;
        if (p < end) { if (*p != ')') return 0; p++; }
        *o = r; *pp = p; return 1;
    }
    if (f < 0) return 0;
    memset(o, 0, sizeof *o); o->scalar = 1;
    if (f >= 17) { o->sc = f == 17 ? 3142 : f == 18 ? 2718 : 1000000000000LL; *pp = p; return 1; }
    if (p >= end || *p != '(') return 0;
    p++; int modo = 0;                                                   /* round: 0 al mas cercano, 1 arriba, 2 abajo, 3 hacia el cero */
    while (p < end && wu_isspace(*p)) p++;
    if (!f) { static const char *const M[] = { "nearest", "up", "down", "to-zero" };
        for (int i = 0; i < 4; i++) { uint32_t l = wu_strlen(M[i]); if ((uint32_t)(end - p) > l && wu_strnieq(p, M[i], l)) { modo = i; p += l; while (p < end && (wu_isspace(*p) || *p == ',')) p++; break; } } }
    struct lin a[4]; int k = 0;
    while (k < 4) {
        if (!calc_val(&p, end, cx, &a[k], depth + 1) || a[k].cuad) return 0;
        k++; while (p < end && wu_isspace(*p)) p++;
        if (p < end && *p == ',') { p++; continue; }
        break;
    }
    if (p < end && *p == ')') p++; else return 0;
    int64_t x = cf_v(&a[0]), y = k > 1 ? cf_v(&a[1]) : 0, r; if (k > 1 && a[0].scalar != a[1].scalar && f != 6) return 0;
    if (f == 1 || f == 2 || f == 6 || f == 16) { if (k != 2) return 0; }
    if (f <= 3 || f == 7) {                                              /* lo que sale es de la misma clase que lo que entra */
        if (!f) { if (k < 2) y = 1000; if (!y) return 0; if (y < 0) y = -y; int64_t ab = cf_suelo(x, y); r = (modo == 1 ? ab + (x != ab * y) : modo == 2 ? ab : modo == 3 ? x / y : cf_suelo(2 * x + y, 2 * y)) * y; }
        else if (f == 1) { if (!y) return 0; r = x - cf_suelo(x, y) * y; }
        else if (f == 2) { if (!y) return 0; r = x % y; }
        else if (f == 3) r = x < 0 ? -x : x;
        else { f64 t = F64_ZERO; for (int i = 0; i < k; i++) { f64 v = cf_f(cf_v(&a[i])); t = f64_add(t, f64_mul(v, v)); } r = cf_i(f64_sqrt(t)); }
        if (a[0].scalar) { o->sc = r; o->ang = a[0].ang; } else { o->scalar = 0; if (a[0].pct && !a[0].px && !g_calc_de) o->pct = r * 125; else o->px = r; }
        *pp = p; return 1;
    }
    f64 v = cf_f(x), t = F64_ZERO; int ang = 0;
    if (f == 4) t = f64_from_i64(x > 0 ? 1 : x < 0 ? -1 : 0);
    else if (f == 5) t = f64_sqrt(v);
    else if (f == 6) t = f64_pow(v, cf_f(y));
    else if (f == 8) t = f64_exp(v);
    else if (f == 9) { t = f64_log(v); if (k > 1) t = f64_div(t, f64_log(cf_f(y))); }
    else if (f == 10) t = f64_sin(cf_rad(&a[0]));
    else if (f == 11) t = f64_cos(cf_rad(&a[0]));
    else if (f == 12) t = f64_tan(cf_rad(&a[0]));
    else { ang = 1; t = f == 13 ? f64_asin(v) : f == 14 ? f64_acos(v) : f == 15 ? f64_atan(v) : f64_atan2(v, cf_f(y)); t = f64_div(f64_mul(t, f64_from_i64(180)), F64_PI); }
    o->sc = cf_i(t); o->ang = (int8_t)ang; *pp = p; return 1;
}
