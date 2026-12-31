/* SOMA_PARCHE_NAVEGADOR: Number, Math, JSON, Date, Intl minimo. */
#include "web_js_i.h"
#include "rng.h"
#define ARG(i) ((i) < argc ? args[i] : jundef())
jobj *js_own_keys(struct jrt *rt, jv v, int all);
static jobj *mkctor3(struct jrt *rt, const char *name, jnative f, int nargs, int magic, jobj *proto)
{
    jobj *c = js_native(rt, name, f, nargs, magic);
    js_def(rt, c, rt->s_prototype, jobjv(proto), JP_NOCONF | JP_RO); js_def(rt, proto, rt->s_constructor, jobjv(c), 0);
    js_def(rt, rt->global, js_intern_c(rt, name), jobjv(c), 0); return c;
}
static f64 cnum(const char *s) { return f64_parse(s, 0); }

/* ------------------------------ Number ------------------------------ */
enum { N_TOSTRING, N_TOFIXED, N_TOPRECISION, N_TOEXP, N_VALUEOF, N_TOLOCALE };
static f64 this_num(struct jrt *rt, jv t)
{
    if (t.t == JT_NUM) return t.u.n;
    if (t.t == JT_OBJ && t.u.o->cls == JC_NUMBER) return t.u.o->el[0].u.n;
    js_throw_err(rt, E_TYPE, "Number.prototype llamado sobre un valor que no es numero"); return 0;
}
static jstr *group_num(struct jrt *rt, f64 n, int minfd, int maxfd, char thou, char dec, int grouping)
{
    char buf[F64_STR_MAX];                                   /* SOMA_200: antes 400, con maxfd elegido por la pagina */
    if (minfd < 0) minfd = 0;
    if (minfd > F64_DIGITS_MAX) minfd = F64_DIGITS_MAX;
    if (maxfd > F64_DIGITS_MAX) maxfd = F64_DIGITS_MAX;
    if (maxfd < minfd) maxfd = minfd;
    if (f64_is_nan(n)) return js_intern_c(rt, "NaN");
    if (f64_is_inf(n)) return js_intern_c(rt, (n >> 63) ? "-∞" : "∞");
    f64_to_fixed(n, maxfd, buf);
    char *p = buf; int neg = 0; if (*p == '-') { neg = 1; p++; }
    char *dot = p; while (*dot && *dot != '.') dot++;
    int fl = 0; if (*dot == '.') fl = (int)wu_strlen(dot + 1);
    int trim = 0; while (fl > minfd && dot[fl] == '0') { fl--; trim++; }
    struct wb b = {0}; if (neg) wb_addc(&b, '-');
    int il = (int)(dot - p);
    for (int i = 0; i < il; i++) { wb_addc(&b, p[i]); int rem = il - 1 - i; if (grouping && rem > 0 && rem % 3 == 0) wb_addc(&b, thou); }
    if (fl > 0) { wb_addc(&b, dec); wb_addn(&b, dot + 1, (uint32_t)fl); }
    (void)trim; jstr *r = js_str_new(rt, b.p, b.len); wb_free(&b); return r;
}
static jstr *locale_number(struct jrt *rt, f64 n, jv locale, jv opts)
{
    char thou = ',', dec = '.'; int grouping = 1;
    if (locale.t == JT_STR) { const char *l = locale.u.s->d; if (wu_starts(l, "es") || wu_starts(l, "de") || wu_starts(l, "it") || wu_starts(l, "pt") || wu_starts(l, "nl") || wu_starts(l, "id") || wu_starts(l, "tr")) { thou = '.'; dec = ','; } else if (wu_starts(l, "fr") || wu_starts(l, "ru") || wu_starts(l, "pl") || wu_starts(l, "cs")) { thou = ' '; dec = ','; } }
    int minfd = 0, maxfd = 3; jv style = jundef(), cur = jundef();
    if (opts.t == JT_OBJ) {
        jv a = js_get_c(rt, opts, "minimumFractionDigits"), b = js_get_c(rt, opts, "maximumFractionDigits"); style = js_get_c(rt, opts, "style"); cur = js_get_c(rt, opts, "currency");
        if (!IS_UNDEF(a)) { minfd = (int)f64_to_i64(js_tonum(rt, a)); if (maxfd < minfd) maxfd = minfd; } if (!IS_UNDEF(b)) { maxfd = (int)f64_to_i64(js_tonum(rt, b)); if (minfd > maxfd) minfd = maxfd; }
        if (style.t == JT_STR && wu_streq(style.u.s->d, "currency") && IS_UNDEF(a) && IS_UNDEF(b)) { minfd = 2; maxfd = 2; }
        if (style.t == JT_STR && wu_streq(style.u.s->d, "percent")) { n = f64_mul(n, f64_from_i32(100)); if (IS_UNDEF(b)) maxfd = minfd > 0 ? minfd : 0; }
        jv ug = js_get_c(rt, opts, "useGrouping"); if (ug.t == JT_BOOL && !ug.u.b) grouping = 0;
    }
    if (thou == '.' && locale.t == JT_STR && wu_starts(locale.u.s->d, "es") && f64_lt(f64_abs(n), cnum("10000")) && !(opts.t == JT_OBJ && js_truthy(js_get_c(rt, opts, "useGrouping")))) grouping = 0;
    jstr *num = group_num(rt, n, minfd, maxfd, thou, dec, grouping);
    if (style.t == JT_STR && wu_streq(style.u.s->d, "percent")) return js_str_concat(rt, num, js_intern_c(rt, "%"));
    if (style.t == JT_STR && wu_streq(style.u.s->d, "currency") && cur.t == JT_STR) {
        const char *c = cur.u.s->d, *sym = wu_streq(c, "USD") ? "$" : wu_streq(c, "EUR") ? "€" : wu_streq(c, "GBP") ? "£" : wu_streq(c, "JPY") ? "¥" : c;
        if (dec == ',') { jstr *r = js_str_concat(rt, num, js_intern_c(rt, "\xC2\xA0")); return js_str_concat(rt, r, js_intern_c(rt, sym)); }
        if (num->d[0] == '-') return js_str_concat(rt, js_str_concat(rt, js_intern_c(rt, "-"), js_intern_c(rt, sym)), js_str_new(rt, num->d + 1, num->len - 1));
        return js_str_concat(rt, js_intern_c(rt, sym), num);
    }
    return num;
}
static jv number_proto(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    f64 n = this_num(rt, thisv); char buf[F64_STR_MAX];      /* SOMA_200: antes 400: (1e308).toString(2) escribe 1025 bytes */
    switch (magic) {
    case N_VALUEOF: return jnum(n);
    case N_TOSTRING: { int radix = IS_UNDEF(ARG(0)) ? 10 : (int)f64_to_i64(js_tonum(rt, args[0])); if (radix < 2 || radix > 36) js_throw_err(rt, E_RANGE, "radix debe estar entre 2 y 36"); if (radix == 10) return jstrv(js_num_to_str(rt, n)); int l = f64_to_str(n, buf, radix); return jstrv(js_str_new(rt, buf, (uint32_t)l)); }
    case N_TOFIXED: { int d = (int)f64_to_i64(js_tonum(rt, ARG(0))); if (d < 0 || d > 100) js_throw_err(rt, E_RANGE, "toFixed() digits debe estar entre 0 y 100"); int l = f64_to_fixed(n, d, buf); return jstrv(js_str_new(rt, buf, (uint32_t)l)); }
    case N_TOPRECISION: { if (IS_UNDEF(ARG(0))) return jstrv(js_num_to_str(rt, n)); int p = (int)f64_to_i64(js_tonum(rt, args[0])); if (p < 1 || p > 100) js_throw_err(rt, E_RANGE, "toPrecision() argumento debe estar entre 1 y 100"); int l = f64_to_precision(n, p, buf); return jstrv(js_str_new(rt, buf, (uint32_t)l)); }
    case N_TOEXP: { f64 fd = IS_UNDEF(ARG(0)) ? 0 : js_tonum(rt, args[0]); if (!f64_is_finite(n)) return jstrv(js_num_to_str(rt, n)); int d = IS_UNDEF(ARG(0)) ? -1 : f64_lt(fd, 0) || f64_lt(cnum("1000"), fd) ? 1000 : (int)f64_to_i64(fd); if (!IS_UNDEF(ARG(0)) && (d < 0 || d > F64_DIGITS_MAX)) js_throw_err(rt, E_RANGE, "toExponential() digits debe estar entre 0 y 100"); int l = f64_to_exponential(n, d, buf); return jstrv(js_str_new(rt, buf, (uint32_t)l)); }
    case N_TOLOCALE: return jstrv(locale_number(rt, n, ARG(0), ARG(1)));
    }
    return jundef();
}
enum { NS_ISINT, NS_ISSAFE, NS_ISFINITE, NS_ISNAN };
static jv number_static(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jv v = ARG(0); if (v.t != JT_NUM) return jbool(0);
    switch (magic) {
    case NS_ISINT: return jbool(f64_is_int(v.u.n)); case NS_ISFINITE: return jbool(f64_is_finite(v.u.n)); case NS_ISNAN: return jbool(f64_is_nan(v.u.n));
    case NS_ISSAFE: return jbool(f64_is_int(v.u.n) && f64_le(f64_abs(v.u.n), cnum("9007199254740991")));
    }
    return jbool(0);
}
static jv number_ctor(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jv v = jnum(argc ? js_tonum(rt, args[0]) : F64_ZERO);
    if (rt->new_target) { rt->new_target = 0; return jobjv(js_toobj(rt, v)); } return v;
}

/* ------------------------------ Math ------------------------------ */
enum { M_ABS, M_CEIL, M_FLOOR, M_ROUND, M_TRUNC, M_SIGN, M_SQRT, M_CBRT, M_POW, M_EXP, M_EXPM1, M_LOG, M_LOG2, M_LOG10, M_LOG1P, M_SIN, M_COS, M_TAN, M_ASIN, M_ACOS, M_ATAN, M_ATAN2, M_SINH, M_COSH, M_TANH,
       M_MIN, M_MAX, M_RANDOM, M_HYPOT, M_FROUND, M_CLZ32, M_IMUL, M_ASINH, M_ACOSH, M_ATANH };
static uint32_t xr(struct jrt *rt) { uint32_t *s = rt->rng; uint32_t t = s[0] ^ (s[0] << 11); s[0] = s[1]; s[1] = s[2]; s[2] = s[3]; s[3] = s[3] ^ (s[3] >> 19) ^ t ^ (t >> 8); return s[3]; }
static f64 log2_(f64 x)
{
    int e = (int)((x >> 52) & 0x7FF); if ((x >> 63) || !e || e == 0x7FF) return f64_div(f64_log(x), f64_log(cnum("2")));
    f64 m = (x & 0xFFFFFFFFFFFFFULL) | (1023ULL << 52); if (m == F64_ONE) return f64_from_i32(e - 1023);
    return f64_add(f64_from_i32(e - 1023), f64_div(f64_log(m), f64_log(cnum("2"))));
}
static jv math_fn(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    f64 x = argc ? js_tonum(rt, args[0]) : F64_NAN, y = argc > 1 ? js_tonum(rt, args[1]) : F64_NAN; f64 one = F64_ONE;
    switch (magic) {
    case M_ABS: return jnum(f64_abs(x)); case M_CEIL: return jnum(f64_ceil(x)); case M_FLOOR: return jnum(f64_floor(x)); case M_ROUND: return jnum(f64_round(x)); case M_TRUNC: return jnum(f64_trunc(x));
    case M_SIGN: return jnum(f64_is_nan(x) ? x : f64_eq(x, 0) ? x : (x >> 63) ? f64_neg(one) : one);
    case M_SQRT: return jnum(f64_sqrt(x));
    case M_CBRT: { if (f64_eq(x, 0) || !f64_is_finite(x)) return jnum(x); f64 r = f64_pow(f64_abs(x), cnum("0.3333333333333333")); r = f64_sub(r, f64_div(f64_sub(f64_mul(f64_mul(r, r), r), f64_abs(x)), f64_mul(cnum("3"), f64_mul(r, r)))); return jnum((x >> 63) ? f64_neg(r) : r); }
    case M_POW: return jnum(f64_pow(x, y)); case M_EXP: return jnum(f64_exp(x)); case M_EXPM1: return jnum(f64_expm1(x));
    case M_LOG: return jnum(f64_log(x)); case M_LOG2: return jnum(log2_(x)); case M_LOG10: return jnum(f64_log10(x)); case M_LOG1P: return jnum(f64_log1p(x));
    case M_SIN: return jnum(f64_sin(x)); case M_COS: return jnum(f64_cos(x)); case M_TAN: return jnum(f64_tan(x)); case M_ASIN: return jnum(f64_asin(x)); case M_ACOS: return jnum(f64_acos(x)); case M_ATAN: return jnum(f64_atan(x)); case M_ATAN2: return jnum(f64_atan2(x, y));
    case M_SINH: if (f64_eq(x, 0) || !f64_is_finite(x)) return jnum(x); if (f64_lt(f64_abs(x), one)) return jnum(f64_div(f64_sub(f64_expm1(x), f64_expm1(f64_neg(x))), cnum("2"))); return jnum(f64_mul(f64_sub(f64_exp(f64_sub(x, one)), f64_exp(f64_sub(f64_neg(x), one))), f64_div(cnum("2.718281828459045"), cnum("2"))));
    case M_COSH: { f64 E = cnum("2.718281828459045"), t = f64_exp(f64_sub(f64_abs(x), one)); if (f64_is_inf(x)) return jnum(F64_INF); return jnum(f64_mul(f64_add(t, f64_div(one, f64_mul(t, f64_mul(E, E)))), f64_div(E, cnum("2")))); }   /* sin pasarse antes de tiempo */
    case M_TANH: { f64 a = f64_abs(x), dos = cnum("2"), r; if (f64_is_nan(x) || f64_eq(x, 0)) return jnum(x); if (f64_lt(cnum("22"), a)) r = one; else if (f64_le(one, a)) r = f64_sub(one, f64_div(dos, f64_add(f64_expm1(f64_mul(dos, a)), dos))); else { f64 t = f64_expm1(f64_neg(f64_mul(dos, a))); r = f64_neg(f64_div(t, f64_add(t, dos))); } return jnum((x >> 63) ? f64_neg(r) : r); }
    case M_ASINH: { if (f64_eq(x, 0) || !f64_is_finite(x)) return jnum(x); f64 a = f64_abs(x), r = f64_lt(cnum("1e9"), a) ? f64_add(f64_log(a), f64_log(cnum("2"))) : f64_log1p(f64_add(a, f64_div(f64_mul(a, a), f64_add(one, f64_sqrt(f64_add(f64_mul(a, a), one)))))); return jnum((x >> 63) ? f64_neg(r) : r); }
    case M_ACOSH: if (f64_lt(cnum("94906265.62425156"), x)) return jnum(f64_add(f64_log(x), f64_log(cnum("2")))); if (f64_lt(x, one)) return jnum(F64_NAN); return jnum(f64_log1p(f64_add(f64_sub(x, one), f64_mul(f64_sqrt(f64_sub(x, one)), f64_sqrt(f64_add(x, one))))));
    case M_ATANH: if (f64_eq(x, 0)) return jnum(x); return jnum(f64_mul(cnum("0.5"), f64_log1p(f64_div(f64_mul(cnum("2"), x), f64_sub(one, x)))));
    case M_MIN: case M_MAX: {
        f64 r = magic == M_MIN ? F64_INF : F64_NINF;
        for (int i = 0; i < argc; i++) { f64 v = js_tonum(rt, args[i]); if (f64_is_nan(v)) return jnum(F64_NAN); if (magic == M_MIN ? (f64_lt(v, r) || (f64_eq(v, r) && (v >> 63))) : (f64_lt(r, v) || (f64_eq(v, r) && !(v >> 63)))) r = v; }
        return jnum(r);
    }
    case M_RANDOM: { uint64_t hi = xr(rt) >> 5, lo = xr(rt) >> 6; return jnum(f64_div(f64_from_u64(hi * 67108864ULL + lo), cnum("9007199254740992"))); }
    case M_HYPOT: {
        f64 m = 0, s = 0; int inf = 0, nan = 0; for (int i = 0; i < argc; i++) { f64 v = f64_abs(js_tonum(rt, args[i])); if (f64_is_inf(v)) inf = 1; else if (f64_is_nan(v)) nan = 1; else { args[i] = jnum(v); if (f64_lt(m, v)) m = v; } }
        if (inf || nan || f64_eq(m, 0)) return jnum(inf ? F64_INF : nan ? F64_NAN : 0);
        int g = f64_lt(cnum("1e150"), m) || f64_lt(m, cnum("1e-150")); for (int i = 0; i < argc; i++) { f64 v = args[i].u.n; if (g) v = f64_div(v, m); s = f64_add(s, f64_mul(v, v)); } s = f64_sqrt(s); return jnum(g ? f64_mul(s, m) : s); }
    case M_FROUND: return jnum(js_f32_round(x));   /* SOMA_186: redondeo real a 32 bits */
    case M_CLZ32: { uint32_t v = f64_to_u32(x); return jint(v ? __builtin_clz(v) : 32); }
    case M_IMUL: return jint((int32_t)((uint32_t)f64_to_i32(x) * (uint32_t)f64_to_i32(y)));
    }
    return jundef();
}

/* ------------------------------ JSON ------------------------------ */
/* SOMA_1006: JSON.rawJSON (un objeto con esta marca) y el texto de cada valor, que JSON.parse da a su funcion: con txt, en vez del valor sale un
 * objeto con el valor y su texto */
#define JSON_CRUDO 0x4A53
#define JSON_TXT 0x4A54
struct jp { struct jrt *rt; const char *s, *e; int depth, txt; const char *ini; };
static void jskip(struct jp *p) { while (p->s < p->e && (*p->s == ' ' || *p->s == '\t' || *p->s == '\n' || *p->s == '\r')) p->s++; }
/* SOMA_998: un numero de JSON: -? (0 | 1-9 cifras) (. cifras)? (e +-? cifras)?; ni 01 ni 1. (hay bibliotecas que lo comprueban y, si no, ponen su propio JSON) */
static int jnum_vale(const char *s, const char *e)
{
    if (s < e && *s == '-') s++;
    if (s >= e || !wu_isdigit(*s)) return 0;
    if (*s == '0') s++; else while (s < e && wu_isdigit(*s)) s++;
    if (s < e && *s == '.') { s++; if (s >= e || !wu_isdigit(*s)) return 0; while (s < e && wu_isdigit(*s)) s++; }
    if (s < e && (*s == 'e' || *s == 'E')) { s++; if (s < e && (*s == '+' || *s == '-')) s++; if (s >= e || !wu_isdigit(*s)) return 0; while (s < e && wu_isdigit(*s)) s++; }
    return s >= e || !(wu_isdigit(*s) || *s == '.' || *s == '-' || *s == '+');
}
static uint32_t cp_n(const char *s, const char *e) { const uint8_t c = (uint8_t)*s; const uint32_t n = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2; return n > (uint32_t)(e - s) ? (uint32_t)(e - s) : n; }
static void jerr(struct jp *p)
{
    if (!p->rt->ingles) js_throw_err(p->rt, E_SYNTAX, "JSON no valido en la posicion %d", (int)(p->s - p->ini));
    if (p->s >= p->e) js_throw_err(p->rt, E_SYNTAX, "Unexpected end of JSON input");          /* SOMA_1324: como lo dice Chrome */
    const char *a = p->s, *z = p->e; const uint32_t n = (uint32_t)(p->e - p->ini); char t[8], c[64]; uint32_t k = cp_n(p->s, p->e); memcpy(t, p->s, k); t[k] = 0;
    if ((n == 9 && !memcmp(p->ini, "undefined", 9)) || (n == 15 && !memcmp(p->ini, "[object Object]", 15))) js_throw_err(p->rt, E_SYNTAX, "\"%s\" is not valid JSON", n == 9 ? "undefined" : "[object Object]");
    for (int i = 0; i < 10 && a > p->ini; i++) { a--; while (a > p->ini && ((uint8_t)*a & 0xC0) == 0x80) a--; }
    { const char *q = p->s; for (int i = 0; i < 10 && q < p->e; i++) q += cp_n(q, p->e); z = q; }
    if (n <= 20) { a = p->ini; z = p->e; }
    k = (uint32_t)(z - a) < sizeof c - 1 ? (uint32_t)(z - a) : (uint32_t)sizeof c - 1; memcpy(c, a, k); c[k] = 0;
    js_throw_err(p->rt, E_SYNTAX, "Unexpected token '%s', %s\"%s\"%s is not valid JSON", t, a > p->ini ? "..." : "", c, z < p->e ? "..." : "");
}
static jv jval1(struct jp *p);
/* SOMA_1312: lo que no se puede copiar tal cual dentro de unas comillas: lo que va escapado y 0xED, que puede ser media pareja suelta */
static const uint8_t JSON_RARO[256] = { [0 ... 0x1F] = 1, ['"'] = 1, ['\\'] = 1, [0xED] = 2 };
static jv jval(struct jp *p)
{
    if (!p->txt) return jval1(p);
    jskip(p); const char *a = p->s; jv v = jval1(p); if (v.t == JT_OBJ) return v;
    jv t[2] = { v, jstrv(js_str_new(p->rt, a, (uint32_t)(p->s - a))) }; jobj *o = js_array_from(p->rt, t, 2); o->cls = JC_OBJECT; o->magic = JSON_TXT; return jobjv(o);
}
/* SOMA_1312_JSON: casi todos los textos van sin nada escapado: se busca el final y se copia de una vez (un nombre que ya se conoce, ni eso) */
static jstr *jstring(struct jp *p, int nombre)
{
    struct wb b = {0}; p->s++;
    { const char *a = p->s, *q = a; while (q < p->e && !JSON_RARO[(uint8_t)*q]) q++;
      if (q < p->e && *q == '"') { p->s = q + 1; return nombre ? js_intern_n(p->rt, a, (uint32_t)(q - a)) : js_str_new(p->rt, a, (uint32_t)(q - a)); }
      if (q > a) { wb_addn(&b, a, (uint32_t)(q - a)); p->s = q; } }
    while (p->s < p->e && *p->s != '"') {
        if (*p->s == '\\') {
            p->s++; char c = p->s < p->e ? *p->s++ : 0;
            switch (c) { case 'n': wb_addc(&b, '\n'); break; case 't': wb_addc(&b, '\t'); break; case 'r': wb_addc(&b, '\r'); break; case 'b': wb_addc(&b, '\b'); break; case 'f': wb_addc(&b, '\f'); break; case '/': case '\\': case '"': wb_addc(&b, c); break;
            case 'u': { uint32_t cp = 0; for (int i = 0; i < 4; i++) { if (p->s >= p->e || !wu_ishex(*p->s)) jerr(p); cp = cp * 16 + (uint32_t)wu_hexval(*p->s++); }
                if (cp >= 0xD800 && cp < 0xDC00 && p->s + 6 <= p->e && p->s[0] == '\\' && p->s[1] == 'u') { uint32_t lo = 0; for (int i = 0; i < 4; i++) lo = lo * 16 + (uint32_t)wu_hexval(p->s[2 + i]); if (lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p->s += 6; } }
                char t[4]; int n = wu_utf8_put(cp, t); wb_addn(&b, t, (uint32_t)n); break; }
            default: jerr(p); }
        } else if ((unsigned char)*p->s < 0x20) jerr(p); else wb_addc(&b, *p->s++);
    }
    if (p->s >= p->e) jerr(p);
    p->s++;
    jstr *r = js_str_new(p->rt, b.p ? b.p : "", b.len); wb_free(&b); return r;
}
static jv jval1(struct jp *p)
{
    js_check_stack(p->rt); jskip(p); if (p->s >= p->e) jerr(p);
    char c = *p->s;
    if (c == '{') {
        p->s++; jobj *o = js_obj_new(p->rt, p->rt->p_object); jskip(p);
        if (p->s < p->e && *p->s == '}') { p->s++; return jobjv(o); }
        for (;;) {
            jskip(p); if (p->s >= p->e || *p->s != '"') jerr(p); jstr *k = 0;
            { const char *q = p->s + 1; while (q < p->e && !JSON_RARO[(uint8_t)*q]) q++; if (q < p->e && *q == '"' && (k = js_sig_clave(p->rt, o, p->s + 1, (uint32_t)(q - p->s - 1)))) p->s = q + 1; }      /* SOMA_1312 */
            if (!k) k = jstring(p, 1);
            jskip(p); if (p->s >= p->e || *p->s != ':') jerr(p); p->s++;
            jv v = jval(p); js_def_sig(p->rt, o, js_intern(p->rt, k), v);
            jskip(p); if (p->s < p->e && *p->s == ',') { p->s++; continue; } if (p->s < p->e && *p->s == '}') { p->s++; break; } jerr(p);
        }
        js_justo(p->rt, o); return jobjv(o);
    }
    if (c == '[') {
        p->s++; jobj *a = js_arr_new(p->rt, 0); jskip(p); if (p->s < p->e && *p->s == ']') { p->s++; return jobjv(a); }
        for (;;) { js_arr_push(p->rt, a, jval(p)); jskip(p); if (p->s < p->e && *p->s == ',') { p->s++; continue; } if (p->s < p->e && *p->s == ']') { p->s++; break; } jerr(p); }
        js_justo(p->rt, a); return jobjv(a);
    }
    if (c == '"') return jstrv(jstring(p, 0));
    if (p->e - p->s >= 4 && !memcmp(p->s, "true", 4)) { p->s += 4; return jbool(1); }
    if (p->e - p->s >= 5 && !memcmp(p->s, "false", 5)) { p->s += 5; return jbool(0); }
    if (p->e - p->s >= 4 && !memcmp(p->s, "null", 4)) { p->s += 4; return jnull(); }
    if (c >= '1' && c <= '9') {                                           /* SOMA_1312: un entero corriente, sin pasar por el analizador de numeros */
        const char *q = p->s; int64_t x = 0; while (q < p->e && wu_isdigit(*q) && q - p->s < 15) x = x * 10 + (*q++ - '0');
        if (q >= p->e || (*q != '.' && *q != 'e' && *q != 'E' && !wu_isdigit(*q) && *q != '-' && *q != '+')) { p->s = q; return jint(x); }
    }
    if ((c == '-' || wu_isdigit(c)) && jnum_vale(p->s, p->e)) { const char *end; char tmp[64]; uint32_t n = 0; while (p->s + n < p->e && n < 63 && (wu_isdigit(p->s[n]) || p->s[n] == '-' || p->s[n] == '+' || p->s[n] == '.' || p->s[n] == 'e' || p->s[n] == 'E')) { tmp[n] = p->s[n]; n++; } tmp[n] = 0; f64 v = f64_parse(tmp, &end); if (!end || end == tmp) jerr(p); p->s += end - tmp; return jnum(v); }
    jerr(p); return jundef();
}
jv js_json_parse(struct jrt *rt, const char *s, uint32_t n)
{
    struct jp p = { rt, s, s + n, 0, 0, s }; jv v = jval(&p); jskip(&p); if (p.s < p.e) jerr(&p); return v;
}
static void jquote(struct wb *b, jstr *s)
{
    if (!wb_reserve(b, s->len + 2)) return;
    b->p[b->len++] = '"';
    for (uint32_t i = 0; i < s->len; i++) {
        { uint32_t q = i; while (q < s->len && !JSON_RARO[(uint8_t)s->d[q]]) q++; if (q > i) { wb_addn(b, s->d + i, q - i); i = q; if (i >= s->len) break; } }      /* SOMA_1312: de una vez hasta lo primero que haya que escapar */
        unsigned char c = (unsigned char)s->d[i];
        switch (c) { case '"': wb_add(b, "\\\""); break; case '\\': wb_add(b, "\\\\"); break; case '\n': wb_add(b, "\\n"); break; case '\r': wb_add(b, "\\r"); break; case '\t': wb_add(b, "\\t"); break; case '\b': wb_add(b, "\\b"); break; case '\f': wb_add(b, "\\f"); break;
        default: if (c == 0xED && i + 2 < s->len && ((uint8_t)s->d[i + 1] & 0xE0) == 0xA0) { static const char hx[] = "0123456789abcdef"; uint32_t cu = 0xD000u | ((uint32_t)((uint8_t)s->d[i + 1] & 0x3F) << 6) | ((uint8_t)s->d[i + 2] & 0x3Fu); char t[6] = { '\\', 'u', 'd', hx[(cu >> 8) & 15], hx[(cu >> 4) & 15], hx[cu & 15] }; wb_addn(b, t, 6); i += 2; }   /* SOMA_968: media pareja suelta */
        else if (c < 0x20) { char t[8]; static const char hx[] = "0123456789abcdef"; t[0] = '\\'; t[1] = 'u'; t[2] = '0'; t[3] = '0'; t[4] = hx[c >> 4]; t[5] = hx[c & 15]; wb_addn(b, t, 6); } else wb_addc(b, (char)c); }
    }
    wb_addc(b, '"');
}
struct js_ctx { struct jrt *rt; struct wb b; jv replacer; jstr *gap; jobj **stack; int depth, cab, fun, limpio; jobj *allow; jstr *s_tojson; };      /* limpio: ni Object.prototype ni Array.prototype tienen toJSON y nadie ha podido ponerselo desde que se miro */
/* SOMA_1312: el nombre de un hueco de una lista solo hace falta si hay alguien a quien decirselo (toJSON o la funcion): key = 0 e ix = cual */
static jv jser_clave(struct jrt *rt, jstr *key, uint32_t ix) { if (key) return jstrv(key); char t[16]; int l = wu_itoa(ix, t); return jstrv(js_str_new(rt, t, (uint32_t)l)); }
static void jser_renglon(struct js_ctx *c, jstr *indent) { wb_addc(&c->b, '\n'); wb_addn(&c->b, indent->d, indent->len); }
static int jser(struct js_ctx *c, jv holder, jstr *key, uint32_t ix, jv v, jstr *indent)
{
    struct jrt *rt = c->rt;
    if (v.t == JT_OBJ && !(c->limpio && (v.u.o->cls == JC_OBJECT || v.u.o->cls == JC_ARRAY) && (v.u.o->proto == rt->p_object || v.u.o->proto == rt->p_array) && js_pos(v.u.o, c->s_tojson) < 0)) {
        js_check_stack(rt); c->limpio = 0; jv tj = js_get(rt, v, c->s_tojson); if (js_is_callable(tj)) { jv a1[1] = { jser_clave(rt, key, ix) }; v = js_call(rt, tj, v, a1, 1); } }
    if (c->fun) { jv a2[2] = { jser_clave(rt, key, ix), v }; v = js_call(rt, c->replacer, holder, a2, 2); }
    if (v.t == JT_OBJ && v.u.o->cls == JC_STRING && ES_SIM(v.u.o->el[0].u.s)) { wb_add(&c->b, "{}"); return 1; }
    if (v.t == JT_OBJ && v.u.o->cls == JC_OBJECT && v.u.o->magic == JSON_CRUDO) { jstr *s = js_tostr(rt, js_get_c(rt, v, "rawJSON")); wb_addn(&c->b, s->d, s->len); return 1; }   /* SOMA_1006 */
    if (v.t == JT_OBJ && (v.u.o->cls == JC_NUMBER || v.u.o->cls == JC_STRING || v.u.o->cls == JC_BOOL)) v = v.u.o->el[0];
    switch (v.t) {
    case JT_NULL: wb_addn(&c->b, "null", 4); return 1;
    case JT_BOOL: if (v.u.b) wb_addn(&c->b, "true", 4); else wb_addn(&c->b, "false", 5); return 1;
    case JT_NUM: {
        if (!f64_is_finite(v.u.n)) { wb_addn(&c->b, "null", 4); return 1; }
        if (f64_is_int(v.u.n) && f64_lt(f64_abs(v.u.n), 0x4330000000000000ULL /* 2^52 */)) { if (wb_reserve(&c->b, 24)) c->b.len += (uint32_t)wu_itoa(f64_to_i64(v.u.n), c->b.p + c->b.len); return 1; }      /* SOMA_1312 */
        jstr *s = js_num_to_str(rt, v.u.n); wb_addn(&c->b, s->d, s->len); return 1;
    }
    case JT_STR: if (ES_SIM(v.u.s) || (v.u.s->len > 1 && v.u.s->d[0] == '\377' && v.u.s->d[1] == '\376')) return 0; jquote(&c->b, v.u.s); return 1;
    case JT_OBJ: break;
    default: return 0;
    }
    if (js_is_callable(v)) return 0;
    jobj *o = v.u.o; const int gap = c->gap->len != 0;
    for (int i = 0; i < c->depth; i++) if (c->stack[i] == o) js_throw_err(rt, E_TYPE, "Conversion de estructura circular a JSON");
    js_check_stack(rt);                                                /* SOMA_968: sin mas limite que la pila (antes, 60 niveles) */
    if (c->depth == c->cab) { int nc = c->cab ? c->cab * 2 : 32; jobj **ns = (jobj **)js_alloc(rt, (uint32_t)nc * (uint32_t)sizeof(jobj *)); if (c->depth) memcpy(ns, c->stack, (size_t)c->depth * sizeof(jobj *)); c->stack = ns; c->cab = nc; }
    c->stack[c->depth++] = o;
    jstr *ni = gap ? js_str_concat(rt, indent, c->gap) : indent;
    if (o->cls == JC_ARRAY) {
        wb_addc(&c->b, '[');
        for (uint32_t i = 0; i < o->alen; i++) {
            if (i) wb_addc(&c->b, ',');
            if (gap) jser_renglon(c, ni);
            if (!jser(c, v, 0, i, o->el[i], ni)) wb_addn(&c->b, "null", 4);
        }
        if (o->alen && gap) jser_renglon(c, indent);
        wb_addc(&c->b, ']');
    } else {
        wb_addc(&c->b, '{'); int first = 1; uint32_t n = 0; const struct jforma *f = o->fo;
        /* SOMA_1312: un objeto corriente se escribe segun su forma, sin montar antes la lista de sus claves. Una forma compartida no cambia: si a media lista alguien
         * (un toJSON, un get) cambia el objeto, se sigue con las claves de entonces, preguntando por cada una */
        int directo = !c->allow && o->cls == JC_OBJECT && f && !f->propia && f->n == o->np;
        if (directo) { n = o->np; for (uint32_t i = 0; i < n; i++) if (wu_isdigit(f->t->k[i]->d[0])) directo = 0; }
        jobj *ks = directo ? 0 : c->allow ? c->allow : js_own_keys(rt, v, 0); if (ks) n = ks->alen;
        for (uint32_t i = 0; i < (ks ? ks->alen : n); i++) {
            jstr *k; jv pv;
            if (directo) {
                k = f->t->k[i]; if (!(f->t->fl[i] & JP_ENUM) || (k->d[0] == '\377' && k->d[1] == '\376') || k->d[0] == '#') { if (k->d[0] != '#' || !(f->t->fl[i] & JP_ENUM) || (k->len > 3 && wu_strchr(k->d, '~'))) continue; }
                if (o->fo == f && !(f->t->fl[i] & JP_ACC)) pv = o->pv[i]; else { c->limpio = 0; pv = js_get(rt, v, k); }
            } else { c->limpio = 0; k = js_tostr(rt, ks->el[i]); pv = js_get(rt, v, js_intern(rt, k)); }
            uint32_t mark = c->b.len;
            if (!gap && k->len < 64 && wb_reserve(&c->b, k->len + 4)) {      /* ,"nombre": de una vez, si no hay nada que escapar */
                char *d = c->b.p + mark; if (!first) *d++ = ','; *d++ = '"'; uint32_t q = 0; for (; q < k->len && !JSON_RARO[(uint8_t)k->d[q]]; q++) *d++ = k->d[q];
                if (q == k->len) { *d++ = '"'; *d++ = ':'; *d = 0; c->b.len = (uint32_t)(d - c->b.p); goto valor; }
            }
            if (!first) wb_addc(&c->b, ',');
            if (gap) jser_renglon(c, ni);
            jquote(&c->b, k); wb_addc(&c->b, ':'); if (gap) wb_addc(&c->b, ' ');
        valor:
            if (!jser(c, v, k, 0, pv, ni)) { c->b.len = mark; if (c->b.p) c->b.p[mark] = 0; } else first = 0;
        }
        if (!first && gap) jser_renglon(c, indent);
        wb_addc(&c->b, '}');
    }
    c->depth--; return 1;
}
jstr *js_json_stringify(struct jrt *rt, jv v, jv replacer, jv indent)
{
    struct js_ctx c; memset(&c, 0, sizeof c); c.rt = rt; c.replacer = replacer; c.gap = rt->s_empty;
    if (indent.t == JT_NUM) { int n = (int)f64_to_i64(indent.u.n); if (n > 10) n = 10; if (n > 0) { char sp[12]; memset(sp, ' ', (size_t)n); c.gap = js_str_new(rt, sp, (uint32_t)n); } }
    else if (indent.t == JT_STR) c.gap = js_str_new(rt, indent.u.s->d, indent.u.s->len > 10 ? 10 : indent.u.s->len);
    if (replacer.t == JT_OBJ && replacer.u.o->cls == JC_ARRAY) c.allow = replacer.u.o;
    c.fun = js_is_callable(replacer); c.limpio = !c.fun; c.s_tojson = js_intern_n(rt, "toJSON", 6); if (js_pos(rt->p_object, c.s_tojson) >= 0 || js_pos(rt->p_array, c.s_tojson) >= 0 || rt->p_object->proto || rt->p_array->proto != rt->p_object) c.limpio = 0;
    jobj *h = js_obj_new(rt, rt->p_object); js_def(rt, h, rt->s_empty, v, JP_ENUM);
    int ok = jser(&c, jobjv(h), rt->s_empty, 0, v, rt->s_empty);
    jstr *r = ok ? js_str_new(rt, c.b.p ? c.b.p : "", c.b.len) : 0; wb_free(&c.b); return r;
}
static jv revive(struct jrt *rt, jv reviver, jv holder, jstr *key, jv tx)
{
    jv val = js_get(rt, holder, key); jobj *cx = js_obj_new(rt, rt->p_object); js_check_stack(rt);
    if (val.t == JT_OBJ) {
        jobj *ks = js_own_keys(rt, val, 0); int igual = tx.t == JT_OBJ && tx.u.o->magic != JSON_TXT && (tx.u.o->cls == JC_ARRAY) == (val.u.o->cls == JC_ARRAY);
        for (uint32_t i = 0; i < ks->alen; i++) { jstr *k = ks->el[i].u.s; jv nv = revive(rt, reviver, val, k, igual ? js_get(rt, tx, k) : jundef()); if (IS_UNDEF(nv)) js_delete(rt, val.u.o, k); else js_put(rt, val, k, nv); }
    } else if (tx.t == JT_OBJ && tx.u.o->magic == JSON_TXT && js_same_zero(tx.u.o->el[0], val)) js_set_c(rt, cx, "source", tx.u.o->el[1]);
    jv a[3] = { jstrv(key), val, jobjv(cx) }; return js_call(rt, reviver, holder, a, 3);
}
static jv json_parse_fn(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    if (magic == 2) return jbool(ARG(0).t == JT_OBJ && args[0].u.o->cls == JC_OBJECT && args[0].u.o->magic == JSON_CRUDO);
    jstr *s = js_tostr(rt, ARG(0));
    if (magic == 1) {
        if (!s->len || wu_strchr(" \t\n\r", s->d[0]) || wu_strchr(" \t\n\r", s->d[s->len - 1]) || s->d[0] == '{' || s->d[0] == '[') js_throw_err(rt, E_SYNTAX, "JSON.rawJSON: solo valores simples");
        js_json_parse(rt, s->d, s->len); jobj *o = js_obj_new(rt, 0); js_set_c(rt, o, "rawJSON", jstrv(s)); o->magic = JSON_CRUDO; o->frozen = 1; o->extensible = 0; return jobjv(o);
    }
    jv v = js_json_parse(rt, s->d, s->len);
    if (js_is_callable(ARG(1))) {
        struct jp p = { rt, s->d, s->d + s->len, 0, 1, s->d }; jv tx = jval(&p); jobj *h = js_obj_new(rt, rt->p_object); js_def(rt, h, rt->s_empty, v, JP_ENUM); return revive(rt, args[1], jobjv(h), rt->s_empty, tx); }
    return v;
}
static jv json_str_fn(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jstr *r = js_json_stringify(rt, ARG(0), ARG(1), ARG(2)); return r ? jstrv(r) : jundef();
}

/* ------------------------------ Date ------------------------------ */
static int64_t days_from_civil(int64_t y, int m, int d) { y -= m <= 2; int64_t era = (y >= 0 ? y : y - 399) / 400; int64_t yoe = y - era * 400; int64_t doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1; int64_t doe = yoe * 365 + yoe / 4 - yoe / 100 + doy; return era * 146097 + doe - 719468; }
static void civil_from_days(int64_t z, int64_t *y, int *m, int *d)
{
    z += 719468; int64_t era = (z >= 0 ? z : z - 146096) / 146097; int64_t doe = z - era * 146097; int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365; int64_t yy = yoe + era * 400;
    int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100); int64_t mp = (5 * doy + 2) / 153; *d = (int)(doy - (153 * mp + 2) / 5 + 1); *m = (int)(mp < 10 ? mp + 3 : mp - 9); *y = yy + (*m <= 2);
}
struct dt { int64_t y; int mo, d, h, mi, s, ms, wd; };
static void dt_from_ms(int64_t t, struct dt *o)
{
    int64_t days = t / 86400000; int64_t rem = t % 86400000; if (rem < 0) { rem += 86400000; days--; }
    civil_from_days(days, &o->y, &o->mo, &o->d); o->h = (int)(rem / 3600000); o->mi = (int)(rem / 60000 % 60); o->s = (int)(rem / 1000 % 60); o->ms = (int)(rem % 1000);
    int64_t wd = (days + 4) % 7; if (wd < 0) wd += 7; o->wd = (int)wd;
}
/* SOMA_972: hoy, en la zona de la persona (para los campos de fecha) */
void wjs_hoy(int *a, int *m, int *d, int *h, int *mi) { struct dt o; int b = 0; int64_t t = (int64_t)web_epoch_ms(); dt_from_ms(t + js_zona_ms(t, 0, &b), &o); *a = (int)o.y; *m = o.mo; *d = o.d; *h = o.h; *mi = o.mi; }
static int64_t ms_from_parts(int64_t y, int64_t mo, int64_t d, int64_t h, int64_t mi, int64_t s, int64_t ms)
{
    y += mo / 12; mo %= 12; if (mo < 0) { mo += 12; y--; }
    return (days_from_civil(y, (int)mo + 1, 1) + (d - 1)) * 86400000 + h * 3600000 + mi * 60000 + s * 1000 + ms;
}
static const char *MON[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static const char *DAY[] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
static const char *MONF[] = { "January", "February", "March", "April", "May", "June", "July", "August", "September", "October", "November", "December" };
static const char *MONES[] = { "enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto", "septiembre", "octubre", "noviembre", "diciembre" };
static const char *DAYES[] = { "domingo", "lunes", "martes", "miércoles", "jueves", "viernes", "sábado" };
static const char *DAYF[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
/* SOMA_1122: las fechas se leen como en Chrome (dateparser de V8). Primero la forma de ISO 8601 entera, y si no la es, la forma libre: numeros, meses, a. m. y zonas en cualquier
 * orden, sin mas palabras despues del primer numero. "2026-12-26T18:29:26-0600" era enero, "26/12/2026" era 2028, y "6:29 PM EST" no miraba la zona */
struct fch { const char *p; int64_t d[3]; int nd, mes; int64_t h[4]; int nh, pm; int zs, zh, zm; };      /* pm: -1 no dicho, 0 a. m., 12 p. m.; zs: 0 sin zona */
static int f2(const char *p, int *v) { if (!wu_isdigit(p[0]) || !wu_isdigit(p[1]) || wu_isdigit(p[2])) return 0; *v = (p[0] - '0') * 10 + p[1] - '0'; return 1; }
static int64_t f_num(const char **p, int *l) { int64_t v = 0; int n = 0; while (wu_isdigit(**p)) { if (v < 100000000) v = v * 10 + (**p - '0'); (*p)++; n++; } if (l) *l = n; return v; }
static int f_ms(const char **p) { int v = 0, n = 0; while (wu_isdigit(**p)) { if (n < 3) { v = v * 10 + (**p - '0'); n++; } (*p)++; } while (n++ < 3) v *= 10; return v; }
static int fecha_iso(const char *p, int64_t *out)      /* 1 si, 0 no lo es, -1 lo es y esta mal */
{
    int64_t y; int mo = 1, d = 1, h = 0, mi = 0, sec = 0, ms = 0, n = 0, con_h = 0, zona = 0, tz = 0;
    if ((*p == '+' || *p == '-') && wu_isdigit(p[1])) { int neg = *p == '-'; p++; y = f_num(&p, &n); if (n != 6 || (neg && !y)) return 0; if (neg) y = -y; }      /* SOMA_998: +275760-09-13 */
    else { y = f_num(&p, &n); if (n != 4) return 0; }
    if (*p == '-') { if (!f2(p + 1, &mo) || mo < 1 || mo > 12) return 0; p += 3; if (*p == '-') { if (!f2(p + 1, &d) || d < 1 || d > 31) return 0; p += 3; } }
    if (*p == 'T' || *p == 't') {
        con_h = 1; p++; if (!f2(p, &h) || h > 24 || p[2] != ':') return -1;
        p += 3; if (!f2(p, &mi) || mi > 59 || (h == 24 && mi)) return -1;
        p += 2; if (*p == ':') { if (!f2(p + 1, &sec) || sec > 59 || (h == 24 && sec)) return -1; p += 3; if (*p == '.') { p++; if (!wu_isdigit(*p)) return -1; ms = f_ms(&p); if (h == 24 && ms) return -1; } }
        if (*p == 'Z' || *p == 'z') { p++; zona = 1; }
        else if (*p == '+' || *p == '-') { int neg = *p == '-', a, b; p++; const char *q = p; int64_t v = f_num(&q, &n); zona = 1;
            if (n == 4) { a = (int)(v / 100); b = (int)(v % 100); p = q; } else { if (n != 2 || *q != ':' || !f2(q + 1, &b)) return -1; a = (int)v; p = q + 3; }
            if (a > 23 || b > 59) return -1;
            tz = (a * 60 + b) * (neg ? -1 : 1); }
        if (*p) return -1;
    } else if (*p) return 0;
    int64_t t = ms_from_parts(y, mo - 1, d, h, mi, sec, ms); *out = zona || !con_h ? t - (int64_t)tz * 60000 : js_zona_a_utc(t); return 1;      /* SOMA_961: con hora y sin zona, hora local; solo la fecha, UTC */
}
static int f_espera(const struct fch *f, int64_t n) { return (f->nh == 1 && n < 60) || (f->nh == 2 && n < 60) || (f->nh == 3 && n < 1000); }
static int parse_date(const char *s, int64_t *out)
{
    int r = fecha_iso(s, out); if (r) return r > 0;
    static const struct { char n[4]; int8_t z; } ZON[] = { { "ut", 0 }, { "utc", 0 }, { "z", 0 }, { "gmt", 0 }, { "cdt", -5 }, { "cst", -6 }, { "edt", -4 }, { "est", -5 }, { "mdt", -6 }, { "mst", -7 }, { "pdt", -7 }, { "pst", -8 } };
    struct fch f; memset(&f, 0, sizeof f); f.pm = -1; f.zh = f.zm = -1; const char *p = s; int leido = 0;
    while (*p) {
        if (*p == '(') { int n = 0; do { if (*p == '(') n++; else if (*p == ')') n--; p++; } while (*p && n > 0); continue; }
        if (wu_isdigit(*p)) {
            int64_t n = f_num(&p, 0); leido = 1;
            if (*p == ':') { p++; if (*p == ':') { if (f.nh) return 0; p++; f.h[0] = n; f.h[1] = 0; f.nh = 2; } else { if (f.nh >= 4) return 0; f.h[f.nh++] = n; if (*p == '.') p++; } }
            else if (*p == '.' && f_espera(&f, n)) { p++; f.h[f.nh++] = n; if (!wu_isdigit(*p)) return 0; int ms = f_ms(&p); while (f.nh < 3) f.h[f.nh++] = 0; f.h[3] = ms; f.nh = 4; }
            else if (f.zh >= 0 && f.zm < 0 && n < 60) { if (*p == '.') p++; f.zm = (int)n; }
            else if (f_espera(&f, n)) { if (*p == '.') p++; f.h[f.nh++] = n; while (f.nh < 4) f.h[f.nh++] = 0; if (*p && !wu_isspace(*p) && *p != '+' && *p != '-' && !((*p == 'Z' || *p == 'z') && !wu_isalpha(p[1]))) return 0; }
            else { if (*p == '.') p++; if (f.nd >= 3) return 0; f.d[f.nd++] = n; if (*p == '-') p++; }
            continue;
        }
        if (wu_isalpha(*p)) {
            const char *w = p; while (wu_isalpha(*p)) p++;
            int l = (int)(p - w), k = -1, z = -1; for (int i = 0; l >= 3 && i < 12; i++) if (wu_strnieq(w, MON[i], 3)) k = i;
            if (l <= 3) for (uint32_t i = 0; i < sizeof ZON / sizeof *ZON; i++) if ((int)wu_strlen(ZON[i].n) == l && wu_strnieq(w, ZON[i].n, (uint32_t)l)) z = (int)i;
            if (k >= 0) { f.mes = k + 1; if (*p == '-') p++; }
            else if (l == 2 && f.nh && (wu_strnieq(w, "am", 2) || wu_strnieq(w, "pm", 2))) f.pm = w[0] == 'p' || w[0] == 'P' ? 12 : 0;
            else if (z >= 0 && leido) { f.zs = ZON[z].z < 0 ? -1 : 1; f.zh = ZON[z].z < 0 ? -ZON[z].z : ZON[z].z; f.zm = 0; }
            else if (leido || wu_isdigit(*p)) return 0;
            continue;
        }
        if ((*p == '+' || *p == '-') && ((f.zs && !f.zh && !f.zm) || f.nh)) {
            f.zs = *p == '-' ? -1 : 1; p++; int l = 0; int64_t n = f_num(&p, &l); leido = 1;
            if (*p == ':') { f.zh = (int)(n > 9999 ? 9999 : n); f.zm = -1; } else if (l == 1 || l == 2) { f.zh = (int)n; f.zm = 0; } else if (l == 3 || l == 4) { f.zh = (int)(n / 100); f.zm = (int)(n % 100); } else return 0;
            continue;
        }
        if ((*p == '+' || *p == '-' || *p == ')') && leido) return 0;
        p++;
    }
    if (f.nd < 1) return 0;
    while (f.nd < 3) f.d[f.nd++] = 1;
    #define F_DIA(v) ((v) >= 1 && (v) <= 31)
    int64_t y, mo, d;
    if (!f.mes) { if (!F_DIA(f.d[0])) { y = f.d[0]; mo = f.d[1]; d = f.d[2]; } else { mo = f.d[0]; d = f.d[1]; y = f.d[2]; } }
    else { mo = f.mes; if (!F_DIA(f.d[0])) { y = f.d[0]; d = f.d[1]; } else { d = f.d[0]; y = f.d[1]; } }
    if (y < 50) y += 2000; else if (y < 100) y += 1900;
    if (mo < 1 || mo > 12 || !F_DIA(d) || y > 1000000) return 0;
    #undef F_DIA
    if (f.pm >= 0) { if (f.h[0] > 12) return 0; f.h[0] = f.h[0] % 12 + f.pm; }
    if ((f.h[0] > 23 || f.h[1] > 59 || f.h[2] > 59) && !(f.h[0] == 24 && !f.h[1] && !f.h[2] && !f.h[3])) return 0;
    int64_t t = ms_from_parts(y, mo - 1, d, f.h[0], f.h[1], f.h[2], f.h[3]);
    *out = f.zs ? t - (int64_t)f.zs * ((int64_t)(f.zh > 0 ? f.zh : 0) * 60 + (f.zm > 0 ? f.zm : 0)) * 60000 : js_zona_a_utc(t); return 1;
}
enum { D_NOW, D_PARSE, D_UTC };
static f64 tv(jv t) { return t.u.o->u.date.t; }
static jv date_new(struct jrt *rt, f64 t, jobj *proto)
{
    jobj *o = js_obj_new(rt, proto ? proto : rt->p_date); o->cls = JC_DATE; o->u.date.t = t; return jobjv(o);
}
static f64 time_clip(f64 t) { if (!f64_is_finite(t) || f64_lt(cnum("8.64e15"), f64_abs(t))) return F64_NAN; return f64_trunc(t); }
static jv date_ctor(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jobj *proto = rt->p_date; int is_new = rt->new_target != 0;
    if (rt->new_target) { jv p = js_get(rt, jobjv(rt->new_target), rt->s_prototype); if (p.t == JT_OBJ) proto = p.u.o; rt->new_target = 0; }
    int64_t now = (int64_t)web_epoch_ms();
    if (!is_new) { jv d = date_new(rt, f64_from_i64(now), 0); return js_call(rt, js_get_c(rt, d, "toString"), d, 0, 0); }
    if (argc == 0) return date_new(rt, f64_from_i64(now), proto);
    if (argc == 1) {
        jv a = args[0]; if (a.t == JT_OBJ && a.u.o->cls == JC_DATE) return date_new(rt, tv(a), proto);
        a = js_toprim(rt, a, 0);
        if (a.t == JT_STR && !ES_SIM(a.u.s)) { int64_t t; if (parse_date(a.u.s->d, &t)) return date_new(rt, f64_from_i64(t), proto); return date_new(rt, F64_NAN, proto); }
        return date_new(rt, time_clip(js_tonum(rt, a)), proto);
    }
    f64 v[7] = { 0, 0, F64_ONE, 0, 0, 0, 0 }; for (int i = 0; i < 7 && i < argc; i++) v[i] = js_tonum(rt, args[i]);
    for (int i = 0; i < 7; i++) if (!f64_is_finite(v[i])) return date_new(rt, F64_NAN, proto);
    int64_t y = f64_to_i64(v[0]); if (y >= 0 && y <= 99) y += 1900;
    return date_new(rt, time_clip(f64_from_i64(js_zona_a_utc(ms_from_parts(y, f64_to_i64(v[1]), f64_to_i64(v[2]), f64_to_i64(v[3]), f64_to_i64(v[4]), f64_to_i64(v[5]), f64_to_i64(v[6]))))), proto);
}
static jv date_static(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    if (magic == D_NOW) return jint((int64_t)web_epoch_ms());
    if (magic == D_PARSE) { int64_t t; jstr *s = js_tostr(rt, ARG(0)); if (parse_date(s->d, &t)) return jint(t); return jnum(F64_NAN); }
    f64 v[7] = { 0, 0, F64_ONE, 0, 0, 0, 0 }; for (int i = 0; i < 7 && i < argc; i++) v[i] = js_tonum(rt, args[i]);
    int64_t y = f64_to_i64(v[0]); if (y >= 0 && y <= 99) y += 1900;
    return jint(ms_from_parts(y, f64_to_i64(v[1]), f64_to_i64(v[2]), f64_to_i64(v[3]), f64_to_i64(v[4]), f64_to_i64(v[5]), f64_to_i64(v[6])));
}
#define DUTC 64
enum { DG_TIME, DG_YEAR, DG_MONTH, DG_DATE, DG_DAY, DG_HOURS, DG_MIN, DG_SEC, DG_MS, DS_TIME, DS_YEAR, DS_MONTH, DS_DATE, DS_HOURS, DS_MIN, DS_SEC, DS_MS, DT_ISO, DT_TOSTRING, DT_DATESTR, DT_TIMESTR, DT_LOCALE, DT_LOCALEDATE, DT_LOCALETIME, DT_TZO, DT_UTCSTR, DT_JSON };
static void ano(struct wb *b, int y, int n) { char t[16]; int v = y < 0 ? -y : y, l = wu_itoa(v, t); if (y < 0) wb_addc(b, '-'); else if (n == 6) wb_addc(b, '+'); for (; l < n; n--) wb_addc(b, '0'); wb_addn(b, t, (uint32_t)l); }   /* SOMA_998: los de mas de cuatro cifras y los de antes de Cristo */
static void p2(struct wb *b, int v) { wb_addc(b, (char)('0' + v / 10 % 10)); wb_addc(b, (char)('0' + v % 10)); }
/* SOMA_349_NAVEGADOR_MEDIDAS: toLocaleString/DateString/TimeString (y por ellas Intl.DateTimeFormat) con las opciones de ECMA-402: solo los componentes
 * pedidos (weekday, year, month, day, hour, minute, second; numeric, 2-digit, long, short) y hour12. Antes salian siempre la fecha
 * entera y los segundos: "26 de noviembre de 2026" y "22:15:07" donde Chrome pone "26 de noviembre" y "22:15". Valores = Chrome. */
static const char *MONES_C[] = { "ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sept", "oct", "nov", "dic" };
static const char *DAYES_C[] = { "dom", "lun", "mar", "mi\303\251", "jue", "vie", "s\303\241b" };
enum { DL_NO = 0, DL_NUM, DL_2D, DL_LONG, DL_SHORT, DL_NARROW };
static int dl_opt(struct jrt *rt, jv o, const char *k)
{
    if (o.t != JT_OBJ) return DL_NO;
    jv v = js_get_c(rt, o, k); if (v.t != JT_STR) return DL_NO;
    const char *x = v.u.s->d;
    return wu_streq(x, "numeric") ? DL_NUM : wu_streq(x, "2-digit") ? DL_2D : wu_streq(x, "long") ? DL_LONG : wu_streq(x, "short") ? DL_SHORT : wu_streq(x, "narrow") ? DL_NARROW : DL_NO;
}
static void dl_num(struct wb *b, int v, int mode) { if (mode == DL_2D) { char t[4] = { (char)('0' + (v / 10) % 10), (char)('0' + v % 10), 0, 0 }; wb_add(b, t); } else wb_addint(b, v); }
static void dt_locale349(struct jrt *rt, struct wb *b, const struct dt *d, int magic, jv locv, jv o)
{
    const char *loc = locv.t == JT_STR ? locv.u.s->d : "es-ES";
    int en = wu_starts(loc, "en"), us = en && !wu_starts(loc, "en-GB") && !wu_starts(loc, "en-AU") && !wu_starts(loc, "en-IE") && !wu_starts(loc, "en-NZ");
    int de = wu_starts(loc, "de");
    int wd = dl_opt(rt, o, "weekday"), yr = dl_opt(rt, o, "year"), mo = dl_opt(rt, o, "month"), dy = dl_opt(rt, o, "day");
    int hr = dl_opt(rt, o, "hour"), mi = dl_opt(rt, o, "minute"), se = dl_opt(rt, o, "second");
    int expd = wd || yr || mo || dy, expt = hr || mi || se;          /* componentes pedidos de forma explicita */
    int defd = (magic == DT_LOCALEDATE && !expd) || (magic == DT_LOCALE && !expd && !expt);
    int deft = (magic == DT_LOCALETIME && !expt) || (magic == DT_LOCALE && !expd && !expt);
    if (defd) { yr = DL_NUM; mo = DL_NUM; dy = DL_NUM; }
    if (deft) { hr = DL_NUM; mi = DL_2D; se = DL_2D; }
    int anyd = wd || yr || mo || dy, anyt = hr || mi || se;
    int h12 = us; jv hh = o.t == JT_OBJ ? js_get_c(rt, o, "hour12") : jundef(); if (hh.t == JT_BOOL) h12 = hh.u.b;
    jv hc = o.t == JT_OBJ ? js_get_c(rt, o, "hourCycle") : jundef(); if (hc.t == JT_STR) h12 = wu_streq(hc.u.s->d, "h12") || wu_streq(hc.u.s->d, "h11");
    int y = yr == DL_2D ? d->y % 100 : d->y;
    if (anyd) {
        int textual = mo == DL_LONG || mo == DL_SHORT || mo == DL_NARROW, more = yr || mo || dy;
        if (wd) { const char *w = en || de ? (wd == DL_LONG ? DAYF[d->wd] : DAY[d->wd]) : (wd == DL_LONG ? DAYES[d->wd] : DAYES_C[d->wd]); wb_add(b, w); if (more) wb_add(b, ", "); }
        if (textual) {
            const char *mn = (en || de) ? (mo == DL_LONG ? MONF[d->mo - 1] : MON[d->mo - 1]) : (mo == DL_LONG ? MONES[d->mo - 1] : MONES_C[d->mo - 1]);
            if (us) {                                                  /* Nov 26, 2026 / November 2026 */
                wb_add(b, mn); if (dy) { wb_addc(b, ' '); dl_num(b, d->d, dy); }
                if (yr) { wb_add(b, dy ? ", " : " "); dl_num(b, y, yr); }
            } else if (en || de) {                                     /* 26 November 2026 */
                if (dy) { dl_num(b, d->d, dy); wb_add(b, de ? ". " : " "); }
                wb_add(b, mn); if (yr) { wb_addc(b, ' '); dl_num(b, y, yr); }
            } else {                                                   /* 26 de noviembre de 2026 / 26 nov 2026 / noviembre de 2026 */
                int lg = mo == DL_LONG;
                if (dy) { dl_num(b, d->d, dy); wb_add(b, lg ? " de " : " "); }
                wb_add(b, mn); if (yr) { wb_add(b, lg ? " de " : " "); dl_num(b, y, yr); }
            }
        } else {
            char sep = de ? '.' : '/'; int n = 0;
            int ord[3]; if (us) { ord[0] = 1; ord[1] = 0; ord[2] = 2; } else { ord[0] = 0; ord[1] = 1; ord[2] = 2; }
            int gbpad = (en && !us) && defd;                           /* en-GB por defecto: 26/11/2026 con dos cifras */
            for (int k = 0; k < 3; k++) {
                int which = ord[k], mode = which == 0 ? dy : which == 1 ? mo : yr; if (!mode) continue;
                if (n++) wb_addc(b, sep);
                int v = which == 0 ? d->d : which == 1 ? d->mo : y;
                dl_num(b, v, (gbpad && which < 2) ? DL_2D : mode);
            }
        }
    }
    if (anyt) {
        if (anyd) wb_add(b, (!en && !de && (mo == DL_LONG)) ? " a las " : ", ");
        int h = d->h; if (h12) { h %= 12; if (!h) h = 12; }
        if (hr) dl_num(b, h, hr == DL_2D ? DL_2D : DL_NUM);
        if (mi) { if (hr) wb_addc(b, ':'); dl_num(b, d->mi, DL_2D); }
        if (se) { if (hr || mi) wb_addc(b, ':'); dl_num(b, d->s, DL_2D); }
        if (h12 && hr) wb_add(b, en ? (d->h < 12 ? " AM" : " PM") : (d->h < 12 ? " a. m." : " p. m."));
    }
}
static jv date_proto(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    if (magic == DT_JSON) {                                            /* SOMA_1006: vale para cualquier objeto con toISOString */
        if (IS_NULLISH(thisv)) js_throw_err(rt, E_TYPE, "toJSON llamado sobre null o undefined");
        jv o = thisv.t == JT_OBJ ? thisv : jobjv(js_toobj(rt, thisv)), v = js_toprim(rt, o, 0); if (v.t == JT_NUM && !f64_is_finite(v.u.n)) return jnull();
        return js_call(rt, js_get_c(rt, o, "toISOString"), o, 0, 0);
    }
    if (thisv.t != JT_OBJ || thisv.u.o->cls != JC_DATE) js_throw_err(rt, E_TYPE, "this no es un objeto Date");
    f64 t = tv(thisv); struct dt d; int valid = !f64_is_nan(t);
    /* SOMA_961_GALLETAS: magic + DUTC = la version UTC del metodo; las demas, en la zona de SOMA (o la de options.timeZone) */
    int utc = (magic & DUTC) != 0 || magic == DT_ISO || magic == DT_UTCSTR; magic &= DUTC - 1; int64_t zo = 0;
    if (valid && !utc) {
        const char *id = 0; int bien = 1;
        if (magic == DT_LOCALE || magic == DT_LOCALEDATE || magic == DT_LOCALETIME) { jv o = ARG(1); if (o.t == JT_OBJ) { jv z = js_get_c(rt, o, "timeZone"); if (z.t == JT_STR) id = z.u.s->d; } }
        zo = js_zona_ms(f64_to_i64(t), id, &bien); if (!bien) js_throw_err(rt, E_RANGE, "Invalid time zone specified: %s", id);
    }
    if (valid) dt_from_ms(f64_to_i64(t) + zo, &d);
    if (magic <= DG_MS || magic == DT_TZO) {
        if (magic == DT_TZO) return valid ? jint(-zo / 60000) : jnum(F64_NAN);
        if (!valid) return jnum(F64_NAN);
        switch (magic) { case DG_TIME: return jnum(t); case DG_YEAR: return jint(d.y); case DG_MONTH: return jint(d.mo - 1); case DG_DATE: return jint(d.d); case DG_DAY: return jint(d.wd); case DG_HOURS: return jint(d.h); case DG_MIN: return jint(d.mi); case DG_SEC: return jint(d.s); default: return jint(d.ms); }
    }
    if (magic >= DS_TIME && magic <= DS_MS) {
        if (magic == DS_TIME) { thisv.u.o->u.date.t = time_clip(js_tonum(rt, ARG(0))); return jnum(thisv.u.o->u.date.t); }
        if (!valid) { if (magic != DS_YEAR) return jnum(F64_NAN); dt_from_ms(0, &d); }
        int64_t v[7] = { d.y, d.mo - 1, d.d, d.h, d.mi, d.s, d.ms };
        int base = magic == DS_YEAR ? 0 : magic == DS_MONTH ? 1 : magic == DS_DATE ? 2 : magic == DS_HOURS ? 3 : magic == DS_MIN ? 4 : magic == DS_SEC ? 5 : 6;
        for (int i = 0; i < argc && base + i < 7; i++) { f64 n = js_tonum(rt, args[i]); if (!f64_is_finite(n)) { thisv.u.o->u.date.t = F64_NAN; return jnum(F64_NAN); } v[base + i] = f64_to_i64(n); if (i >= (magic == DS_YEAR ? 3 : magic == DS_MONTH ? 2 : magic == DS_HOURS ? 4 : magic == DS_MIN ? 3 : magic == DS_SEC ? 2 : 1) - 1 + 1 && 0) break; }
        { int64_t n = ms_from_parts(v[0], v[1], v[2], v[3], v[4], v[5], v[6]); thisv.u.o->u.date.t = time_clip(f64_from_i64(utc ? n : js_zona_a_utc(n))); } return jnum(thisv.u.o->u.date.t);
    }
    if (!valid) { if (magic == DT_ISO) js_throw_err(rt, E_RANGE, "Fecha invalida"); return jstrv(js_intern_c(rt, "Invalid Date")); }
    struct wb b = {0};
    switch (magic) {
    case DT_ISO: { ano(&b, (int)d.y, d.y < 0 || d.y > 9999 ? 6 : 4); wb_addc(&b, '-'); p2(&b, d.mo); wb_addc(&b, '-'); p2(&b, d.d); wb_addc(&b, 'T'); p2(&b, d.h); wb_addc(&b, ':'); p2(&b, d.mi); wb_addc(&b, ':'); p2(&b, d.s); wb_addc(&b, '.'); wb_addc(&b, (char)('0' + d.ms / 100)); p2(&b, d.ms % 100); wb_addc(&b, 'Z'); break; }
    case DT_UTCSTR: wb_add(&b, DAY[d.wd]); wb_add(&b, ", "); p2(&b, d.d); wb_addc(&b, ' '); wb_add(&b, MON[d.mo - 1]); wb_addc(&b, ' '); ano(&b, (int)d.y, 4); wb_addc(&b, ' '); p2(&b, d.h); wb_addc(&b, ':'); p2(&b, d.mi); wb_addc(&b, ':'); p2(&b, d.s); wb_add(&b, " GMT"); break;
    case DT_DATESTR: wb_add(&b, DAY[d.wd]); wb_addc(&b, ' '); wb_add(&b, MON[d.mo - 1]); wb_addc(&b, ' '); p2(&b, d.d); wb_addc(&b, ' '); ano(&b, (int)d.y, 4); break;
    case DT_TIMESTR: case DT_TOSTRING: {
        if (magic == DT_TOSTRING) { wb_add(&b, DAY[d.wd]); wb_addc(&b, ' '); wb_add(&b, MON[d.mo - 1]); wb_addc(&b, ' '); p2(&b, d.d); wb_addc(&b, ' '); ano(&b, (int)d.y, 4); wb_addc(&b, ' '); }
        int m = (int)(zo / 60000), a = m < 0 ? -m : m; p2(&b, d.h); wb_addc(&b, ':'); p2(&b, d.mi); wb_addc(&b, ':'); p2(&b, d.s);
        wb_add(&b, m < 0 ? " GMT-" : " GMT+"); p2(&b, a / 60); p2(&b, a % 60); wb_add(&b, " ("); wb_add(&b, js_zona_id()); wb_addc(&b, ')'); break; }
    case DT_LOCALE: case DT_LOCALEDATE: case DT_LOCALETIME: dt_locale349(rt, &b, &d, magic, ARG(0), ARG(1)); break;
    }
    jstr *r = js_str_new(rt, b.p ? b.p : "", b.len); wb_free(&b); return jstrv(r);
}
/* SOMA_1131_PASOS: __llano(v): la copia de structuredClone cuando dentro solo hay listas, objetos corrientes, cadenas y numeros (casi siempre: IndexedDB, los mensajes);
 * undefined = hay algo mas (o es undefined): que lo haga el JavaScript de web_js_prelude.h */
struct llano { jobj **t; uint32_t cap, n, prof; int mal; };                  /* t: por pares, el objeto y su copia */
static jv llano_v(struct jrt *rt, struct llano *z, jv v);
static jobj **llano_sitio(struct jrt *rt, struct llano *z, jobj *o)
{
    if (z->n * 2 >= z->cap) {
        uint32_t nc = z->cap ? z->cap * 4 : 64; jobj **a = (jobj **)js_alloc(rt, nc * 2 * (uint32_t)sizeof *a), **b = z->t; uint32_t c = z->cap; z->t = a; z->cap = nc;
        for (uint32_t i = 0; i < c; i++) if (b[i * 2]) { uint32_t h = (uint32_t)(((uintptr_t)b[i * 2] >> 4) * 2654435761u) & (nc - 1); while (a[h * 2]) h = (h + 1) & (nc - 1); a[h * 2] = b[i * 2]; a[h * 2 + 1] = b[i * 2 + 1]; }
    }
    uint32_t h = (uint32_t)(((uintptr_t)o >> 4) * 2654435761u) & (z->cap - 1); while (z->t[h * 2] && z->t[h * 2] != o) h = (h + 1) & (z->cap - 1);
    return &z->t[h * 2];
}
static jv llano_v(struct jrt *rt, struct llano *z, jv v)
{
    if (v.t == JT_STR && ES_SIM(v.u.s)) { z->mal = 1; return v; }
    if (v.t != JT_OBJ) return v;
    jobj *o = v.u.o, *q; if (z->prof > 500 || o == rt->global || !(o->cls == JC_ARRAY ? o->proto == rt->p_array && !o->np : o->cls == JC_OBJECT && (o->proto == rt->p_object || !o->proto) && !o->alen)) { z->mal = 1; return v; }
    jobj **s = llano_sitio(rt, z, o); if (*s) return jobjv(s[1]);
    s[0] = o; z->n++; z->prof++;
    if (o->cls == JC_ARRAY) {
        s[1] = q = js_arr_new(rt, o->alen);
        for (uint32_t i = 0; i < o->alen && !z->mal; i++) { if (IS_HOLE(o->el[i])) { z->mal = 1; break; } js_arr_push(rt, q, llano_v(rt, z, o->el[i])); }
    } else {
        s[1] = q = js_obj_new(rt, rt->p_object); const uint32_t n = o->np; int igual = o->fo && !o->fo->propia;
        for (uint32_t i = 0; i < n; i++) { if (js_fl(o, (int)i) & JP_ACC || (uint8_t)o->fo->t->k[i]->d[0] == 0xFF) { z->mal = 1; z->prof--; return v; } if (js_fl(o, (int)i) != JP_ENUM) igual = 0; }
        if (igual && n) { jv *pv = (jv *)js_alloc(rt, n * (uint32_t)sizeof *pv); for (uint32_t i = 0; i < n && !z->mal; i++) pv[i] = llano_v(rt, z, o->pv[i]); q->pv = pv; q->cap = n; q->fo = o->fo; q->np = n; }
        else for (uint32_t i = 0; i < n && !z->mal; i++) if (js_fl(o, (int)i) & JP_ENUM) js_def(rt, q, o->fo->t->k[i], llano_v(rt, z, o->pv[i]), JP_ENUM);
    }
    z->prof--; return jobjv(q);
}
static jv llano_fn(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    (void)thisv; (void)magic; struct llano z = { 0, 0, 0, 0, 0 }; jv r = llano_v(rt, &z, ARG(0)); return z.mal ? jundef() : r;
}
static jv zona_fn(struct jrt *rt, jv thisv, jv *args, int argc, int magic)   /* __tz() -> la zona; __tz(id, ms) -> minutos sobre UTC o null */
{
    if (argc < 1) return jstrv(js_intern_c(rt, js_zona_id()));
    int bien = 0; int64_t m = js_zona_ms(argc > 1 ? f64_to_i64(js_tonum(rt, args[1])) : (int64_t)web_epoch_ms(), js_tostr(rt, args[0])->d, &bien); return bien ? jint(m / 60000) : jnull();
}
static jv date_toprim(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jv h = ARG(0); if (h.t == JT_STR && wu_streq(h.u.s->d, "number")) return thisv.t == JT_OBJ ? jnum(tv(thisv)) : jnum(F64_NAN);
    return date_proto(rt, thisv, args, 0, DT_TOSTRING);
}
/* Intl */
static jv intl_nf_ctor(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    jobj *o = js_obj_new(rt, rt->p_object); rt->new_target = 0; js_def(rt, o, js_intern_c(rt, "_loc"), ARG(0), 0); js_def(rt, o, js_intern_c(rt, "_opt"), ARG(1), 0);
    js_def(rt, o, js_intern_c(rt, "format"), jobjv(js_native(rt, "format", magic ? date_proto : number_proto, 1, magic ? DT_LOCALE : N_TOLOCALE)), 0); /* se sustituye abajo */
    return jobjv(o);
}
static jv intl_format(struct jrt *rt, jv thisv, jv *args, int argc, int magic)
{
    struct jobj *self = rt->cur_native; (void)self;
    return jundef();
}
void js_lib_numbers_init(struct jrt *rt)
{
    jobj *nc = mkctor3(rt, "Number", number_ctor, 1, 0, rt->p_number);
    static const struct { const char *n; const char *v; } NC[] = { { "EPSILON", "2.220446049250313e-16" }, { "MAX_SAFE_INTEGER", "9007199254740991" }, { "MIN_SAFE_INTEGER", "-9007199254740991" }, { "MAX_VALUE", "1.7976931348623157e308" }, { "MIN_VALUE", "5e-324" }, { 0, 0 } };
    for (int i = 0; NC[i].n; i++) js_def(rt, nc, js_intern_c(rt, NC[i].n), jnum(cnum(NC[i].v)), JP_RO);
    js_def(rt, nc, js_intern_c(rt, "POSITIVE_INFINITY"), jnum(F64_INF), JP_RO); js_def(rt, nc, js_intern_c(rt, "NEGATIVE_INFINITY"), jnum(F64_NINF), JP_RO); js_def(rt, nc, js_intern_c(rt, "NaN"), jnum(F64_NAN), JP_RO);
    js_method(rt, nc, "isInteger", number_static, 1, NS_ISINT); js_method(rt, nc, "isSafeInteger", number_static, 1, NS_ISSAFE); js_method(rt, nc, "isFinite", number_static, 1, NS_ISFINITE); js_method(rt, nc, "isNaN", number_static, 1, NS_ISNAN);
    js_def(rt, nc, js_intern_c(rt, "parseFloat"), js_get_c(rt, jobjv(rt->global), "parseFloat"), 0); js_def(rt, nc, js_intern_c(rt, "parseInt"), js_get_c(rt, jobjv(rt->global), "parseInt"), 0);
    js_method(rt, rt->p_number, "toString", number_proto, 1, N_TOSTRING); js_method(rt, rt->p_number, "toFixed", number_proto, 1, N_TOFIXED); js_method(rt, rt->p_number, "toPrecision", number_proto, 1, N_TOPRECISION);
    js_method(rt, rt->p_number, "toExponential", number_proto, 1, N_TOEXP); js_method(rt, rt->p_number, "valueOf", number_proto, 0, N_VALUEOF); js_method(rt, rt->p_number, "toLocaleString", number_proto, 0, N_TOLOCALE);
    jobj *m = js_obj_new(rt, rt->p_object); js_def(rt, rt->global, js_intern_c(rt, "Math"), jobjv(m), 0); js_def(rt, m, js_intern_c(rt, "\377\376toStringTag"), jstrv(js_intern_c(rt, "Math")), 0);
    static const struct { const char *n; int m; } MF[] = { { "abs", M_ABS }, { "ceil", M_CEIL }, { "floor", M_FLOOR }, { "round", M_ROUND }, { "trunc", M_TRUNC }, { "sign", M_SIGN }, { "sqrt", M_SQRT }, { "cbrt", M_CBRT }, { "pow", M_POW }, { "exp", M_EXP }, { "expm1", M_EXPM1 },
        { "log", M_LOG }, { "log2", M_LOG2 }, { "log10", M_LOG10 }, { "log1p", M_LOG1P }, { "sin", M_SIN }, { "cos", M_COS }, { "tan", M_TAN }, { "asin", M_ASIN }, { "acos", M_ACOS }, { "atan", M_ATAN }, { "atan2", M_ATAN2 }, { "sinh", M_SINH }, { "cosh", M_COSH },
        { "tanh", M_TANH }, { "asinh", M_ASINH }, { "acosh", M_ACOSH }, { "atanh", M_ATANH }, { "min", M_MIN }, { "max", M_MAX }, { "random", M_RANDOM }, { "hypot", M_HYPOT }, { "fround", M_FROUND }, { "clz32", M_CLZ32 }, { "imul", M_IMUL }, { 0, 0 } };
    for (int i = 0; MF[i].n; i++) js_method(rt, m, MF[i].n, math_fn, MF[i].m == M_POW || MF[i].m == M_ATAN2 || MF[i].m == M_MIN || MF[i].m == M_MAX || MF[i].m == M_HYPOT || MF[i].m == M_IMUL ? 2 : MF[i].m == M_RANDOM ? 0 : 1, MF[i].m);
    static const struct { const char *n; const char *v; } MC[] = { { "PI", "3.141592653589793" }, { "E", "2.718281828459045" }, { "LN2", "0.6931471805599453" }, { "LN10", "2.302585092994046" }, { "LOG2E", "1.4426950408889634" }, { "LOG10E", "0.4342944819032518" }, { "SQRT2", "1.4142135623730951" }, { "SQRT1_2", "0.7071067811865476" }, { 0, 0 } };
    for (int i = 0; MC[i].n; i++) js_def(rt, m, js_intern_c(rt, MC[i].n), jnum(cnum(MC[i].v)), JP_RO);
    uint64_t seed = web_now_ms() * 2654435761u + 12345; rt->rng[0] = (uint32_t)seed | 1; rt->rng[1] = (uint32_t)(seed >> 16) ^ 0x9E3779B9u; rt->rng[2] = 0x85EBCA6Bu; rt->rng[3] = 0xC2B2AE35u;
    { uint32_t e[4]; rng_bytes(e, sizeof e); for (int i = 0; i < 4; i++) rt->rng[i] ^= e[i]; rt->rng[0] |= 1; }   /* SOMA_192: Math.random ya no se siembra solo con la hora */
    for (int i = 0; i < 16; i++) xr(rt);
    jobj *j = js_obj_new(rt, rt->p_object); js_def(rt, rt->global, js_intern_c(rt, "JSON"), jobjv(j), 0); js_method(rt, j, "parse", json_parse_fn, 2, 0); js_method(rt, j, "stringify", json_str_fn, 3, 0); js_method(rt, j, "rawJSON", json_parse_fn, 1, 1); js_method(rt, j, "isRawJSON", json_parse_fn, 1, 2);
    jobj *dc = mkctor3(rt, "Date", date_ctor, 7, 0, rt->p_date); js_method(rt, dc, "now", date_static, 0, D_NOW); js_method(rt, dc, "parse", date_static, 1, D_PARSE); js_method(rt, dc, "UTC", date_static, 7, D_UTC);
    static const struct { const char *n; int m; } DM[] = { { "getTime", DG_TIME }, { "valueOf", DG_TIME }, { "getFullYear", DG_YEAR }, { "getMonth", DG_MONTH }, { "getDate", DG_DATE }, { "getDay", DG_DAY }, { "getHours", DG_HOURS }, { "getMinutes", DG_MIN }, { "getSeconds", DG_SEC }, { "getMilliseconds", DG_MS },
        { "getUTCFullYear", DG_YEAR | DUTC }, { "getUTCMonth", DG_MONTH | DUTC }, { "getUTCDate", DG_DATE | DUTC }, { "getUTCDay", DG_DAY | DUTC }, { "getUTCHours", DG_HOURS | DUTC }, { "getUTCMinutes", DG_MIN | DUTC }, { "getUTCSeconds", DG_SEC | DUTC }, { "getUTCMilliseconds", DG_MS | DUTC },
        { "setTime", DS_TIME }, { "setFullYear", DS_YEAR }, { "setMonth", DS_MONTH }, { "setDate", DS_DATE }, { "setHours", DS_HOURS }, { "setMinutes", DS_MIN }, { "setSeconds", DS_SEC }, { "setMilliseconds", DS_MS },
        { "setUTCFullYear", DS_YEAR | DUTC }, { "setUTCMonth", DS_MONTH | DUTC }, { "setUTCDate", DS_DATE | DUTC }, { "setUTCHours", DS_HOURS | DUTC }, { "setUTCMinutes", DS_MIN | DUTC }, { "setUTCSeconds", DS_SEC | DUTC }, { "setUTCMilliseconds", DS_MS | DUTC },
        { "toISOString", DT_ISO }, { "toJSON", DT_JSON }, { "toString", DT_TOSTRING }, { "toDateString", DT_DATESTR }, { "toTimeString", DT_TIMESTR }, { "toLocaleString", DT_LOCALE }, { "toLocaleDateString", DT_LOCALEDATE }, { "toLocaleTimeString", DT_LOCALETIME },
        { "getTimezoneOffset", DT_TZO }, { "toUTCString", DT_UTCSTR }, { "toGMTString", DT_UTCSTR }, { 0, 0 } };
    for (int i = 0; DM[i].n; i++) js_method(rt, rt->p_date, DM[i].n, date_proto, 1, DM[i].m);
    js_method(rt, rt->global, "__tz", zona_fn, 2, 0); js_method(rt, rt->global, "__llano", llano_fn, 1, 0);
    js_def(rt, rt->p_date, js_intern_c(rt, "\377\376toPrimitive"), jobjv(js_native(rt, "[Symbol.toPrimitive]", date_toprim, 1, 0)), 0);
    (void)intl_nf_ctor; (void)intl_format; (void)MONES; (void)DAYES;
}
