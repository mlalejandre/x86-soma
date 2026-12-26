/* SOMA_1136_WEBGL: de simbolos a arbol, con los tipos ya comprobados. Incluido en sl.c */
enum { N_CTE, N_VAR, N_CAMPO, N_IDX, N_SWZ, N_LLAMA, N_CTOR, N_BI, N_TEX, N_NEG, N_NO, N_INV, N_BIN, N_ASIG, N_PRE, N_POS, N_TER, N_COMA, N_BLOQUE, N_DECL, N_EXPR, N_IF, N_FOR, N_DO, N_RET, N_BRK, N_CONT, N_DISC, N_SWITCH, N_CASE };
struct gn { uint8_t op, cte; struct sl_ty t; int lin, k, k2; struct gn *a, *b, *c, *d, *sig; struct va *v; struct fn *f; uint32_t u; };
enum { Q_LOCAL, Q_CONST, Q_UNI, Q_ENT, Q_SAL, Q_PARAM, Q_ESP };
struct va { struct idn *id; struct sl_ty t; uint8_t cal, dir, usado, escrito, solo; int slot, tam, lin, idx; int *b; int dm; struct gn *ini; int bloque; int esp; };
struct fn { struct fn *sig; struct idn *id; struct sl_ty t; int np, def, usada, corr; struct va *p[32]; struct gn *cpo; int en; };
struct sim { struct sim *ant, *tapa; struct idn *id; int prof; struct va *v; struct fn *f; int st; };
#define TY(b, c, r) ((struct sl_ty){ b, c, r, 0, -1, 0 })
#define FLO(x) ((x) == SB_FLOAT)
#define ENT(x) ((x) == SB_INT || (x) == SB_UINT)
#define NUMER(x) ((x) >= SB_FLOAT && (x) <= SB_UINT)
static int ty_ig(struct sl_ty a, struct sl_ty b) { return a.b == b.b && a.c == b.c && a.r == b.r && a.n == b.n && (a.b != SB_STRUCT || a.s == b.s); }
static struct sl_ty ty_el(struct sl_ty t) { t.n = 0; return t; }
int sl_tam(const struct sl_prog *P, struct sl_ty t) { int n = t.b == SB_VOID ? 0 : t.b == SB_STRUCT ? P->st[t.s].tam : t.c * t.r; return t.n > 0 ? n * t.n : n; }
static const char *const NSAM[SS_NUM] = { "sampler2D", "samplerCube", "sampler3D", "sampler2DArray", "sampler2DShadow", "samplerCubeShadow", "sampler2DArrayShadow", "isampler2D", "isamplerCube", "isampler3D", "isampler2DArray", "usampler2D", "usamplerCube", "usampler3D", "usampler2DArray" };
static const char *const NTY[4][4] = { { "float", "vec2", "vec3", "vec4" }, { "int", "ivec2", "ivec3", "ivec4" }, { "uint", "uvec2", "uvec3", "uvec4" }, { "bool", "bvec2", "bvec3", "bvec4" } }, *const NMAT[3][3] = { { "mat2", "mat2x3", "mat2x4" }, { "mat3x2", "mat3", "mat3x4" }, { "mat4x2", "mat4x3", "mat4" } };
const char *sl_nombre(const struct sl_prog *P, struct sl_ty t) { return t.b == SB_VOID ? "void" : t.b == SB_STRUCT ? P->st[t.s].nom : t.b >= SB_SAM ? NSAM[t.b - SB_SAM] : t.c > 1 ? NMAT[t.c - 2][t.r - 2] : NTY[t.b - 1][t.r - 1]; }
static struct sl_ty ty_de(struct sl *S, const char *s)            /* b = 255: no es un tipo */
{
    if (!strcmp(s, "void")) return TY(SB_VOID, 1, 1);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) if (!strcmp(s, NTY[i][j]) && (i != 2 || S->ver >= 300)) return TY(i + 1, 1, j + 1);
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) if (!strcmp(s, NMAT[i][j]) && (i == j || S->ver >= 300)) return TY(SB_FLOAT, i + 2, j + 2);
    if (S->ver >= 300 && !strncmp(s, "mat", 3) && s[3] >= '2' && s[3] <= '4' && s[4] == 'x' && s[5] == s[3] && !s[6]) return TY(SB_FLOAT, s[3] - '0', s[3] - '0');
    for (int i = 0; i < SS_NUM; i++) if (!strcmp(s, NSAM[i]) && (i < 2 || S->ver >= 300)) return TY(SB_SAM + i, 1, 1);
    return TY(255, 0, 0);
}
static struct tk *tk(struct sl *S) { return &S->tok.v[S->tp]; }
static void av(struct sl *S) { if (S->tp < S->tok.n - 1) S->tp++; }
#define O2(a, b) ((uint32_t)(a) | (uint32_t)(b) << 8)
static int esop(struct sl *S, uint32_t o) { return tk(S)->t == T_OP && tk(S)->v == o; }
static int come(struct sl *S, uint32_t o) { if (esop(S, o)) { av(S); return 1; } return 0; }
static void pide(struct sl *S, uint32_t o) { if (!come(S, o)) falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); }
static int espal(struct sl *S, const char *w) { return es_id(tk(S), w); }
static int comep(struct sl *S, const char *w) { if (espal(S, w)) { av(S); return 1; } return 0; }
static struct gn *nn(struct sl *S, int op, struct sl_ty t, int lin) { struct gn *n = (struct gn *)al(S, sizeof *n); n->op = (uint8_t)op; n->t = t; n->lin = lin; return n; }
static struct gn *ncte(struct sl *S, int b, uint32_t u, int lin) { struct gn *n = nn(S, N_CTE, TY(b, 1, 1), lin); n->u = u; n->cte = 1; return n; }
static const char *const KW[] = { "attribute", "const", "uniform", "varying", "break", "continue", "do", "for", "while", "if", "else", "in", "out", "inout", "true", "false", "lowp", "mediump", "highp", "precision", "invariant", "discard", "return", "struct",
    "asm", "class", "union", "enum", "typedef", "template", "this", "goto", "inline", "noinline", "volatile", "public", "static", "extern", "external", "interface", "long", "short", "double", "half", "fixed", "unsigned", "superp", "input", "output", "hvec2", "hvec3", "hvec4", "dvec2", "dvec3", "dvec4", "fvec2", "fvec3", "fvec4", "sampler1D", "sampler3DRect", "sampler1DShadow", "sampler2DRect", "sampler2DRectShadow", "sizeof", "cast", "namespace", "using", "switch", "default", 0 },
    *const KW3[] = { "case", "layout", "centroid", "flat", "smooth", "coherent", "restrict", "readonly", "writeonly", "resource", "patch", "sample", "subroutine", "common", "partition", "active", "filter", "atomic_uint", "varying", "attribute", 0 }, *const KW1[] = { "packed", "flat", 0 };
static int es_kw(struct sl *S, struct idn *id)                    /* no puede ser un nombre */
{
    if (!id->kw) { id->kw = 1; for (int i = 0; KW[i]; i++) if (!strcmp(KW[i], id->s)) id->kw = 2; const char *const *q = S->ver >= 300 ? KW3 : KW1; for (int i = 0; q[i]; i++) if (!strcmp(q[i], id->s)) id->kw = 2; if (ty_de(S, id->s).b != 255) id->kw = 2; if (!strcmp(id->s, "sampler3D") || !strcmp(id->s, "sampler2DShadow")) id->kw = 2; }
    return id->kw == 2;
}
static struct sim *simbolo(struct sl *S, struct idn *id)
{
    struct sim *s = (struct sim *)al(S, sizeof *s); s->id = id; s->prof = S->prof; s->st = -1; s->tapa = id->sim; s->ant = S->amb; S->amb = s; id->sim = s; return s;
}
static void abre(struct sl *S) { S->prof++; }
static void cierra(struct sl *S) { while (S->amb && S->amb->prof == S->prof) { S->amb->id->sim = S->amb->tapa; S->amb = S->amb->ant; } S->prof--; }
static struct idn *nombre_nuevo(struct sl *S)
{
    struct tk *t = tk(S); struct idn *id = t->id; if (t->t != T_ID || es_kw(S, id)) { falla(S, t->lin, t->id->s, "syntax error"); return id; }
    if (!strncmp(id->s, "gl_", 3)) falla(S, t->lin, id->s, "identifiers starting with \"gl_\" are reserved"); else if (!strncmp(id->s, "webgl_", 6) || !strncmp(id->s, "_webgl_", 7)) falla(S, t->lin, id->s, "identifiers starting with \"webgl_\" or \"_webgl_\" are reserved");
    else if (id->n > (S->ver < 300 && !S->gl2 ? 256u : 1024u)) falla(S, t->lin, "", "identifier too long");
    av(S); return id;
}
static struct va *variable(struct sl *S, struct idn *id, struct sl_ty t, int cal, int lin)
{
    if (id->sim && id->sim->prof == S->prof && !(id->sim->f && S->ver < 300 && S->prof == 0 && 0)) { falla(S, lin, id->s, "redefinition"); }
    struct va *v = (struct va *)al(S, sizeof *v); v->id = id; v->t = t; v->cal = (uint8_t)cal; v->lin = lin; v->tam = sl_tam(S->P, t); v->bloque = -1; v->slot = -1; v->idx = -1; v->dm = -1; simbolo(S, id)->v = v; return v;
}
static struct gn *expr(struct sl *S); static struct gn *asig(struct sl *S); static struct gn *unario(struct sl *S);
/* ---- constantes enteras (tamano de una lista, layout, case) */
static int cent(struct gn *n, int64_t *o)
{
    int64_t a, b, c; if (!n) return 0;
    switch (n->op) {
    case N_CTE: *o = n->t.b == SB_FLOAT ? (int64_t)bf(n->u) : n->t.b == SB_UINT ? (int64_t)n->u : (int32_t)n->u; return 1;
    case N_VAR: return n->v->cal == Q_CONST && !n->t.n && n->t.c * n->t.r == 1 && n->v->ini && cent(n->v->ini, o);
    case N_COMA: return cent(n->b, o);
    case N_NEG: if (!cent(n->a, &a)) return 0; *o = -a; return 1;
    case N_NO: if (!cent(n->a, &a)) return 0; *o = !a; return 1;
    case N_INV: if (!cent(n->a, &a)) return 0; *o = ~a; return 1;
    case N_TER: if (!cent(n->a, &a)) return 0; return cent(a ? n->b : n->c, o);
    case N_CTOR: if (n->t.c * n->t.r != 1 || n->t.n || n->t.b == SB_STRUCT || !n->a) return 0; if (n->a->t.c * n->a->t.r != 1 || !cent(n->a, &a)) return 0; *o = n->t.b == SB_BOOL ? a != 0 : a; return 1;
    case N_BIN: if (!cent(n->a, &a) || !cent(n->b, &b) || n->a->t.b == SB_FLOAT) return 0;
        switch ((uint32_t)n->k) { case '+': c = a + b; break; case '-': c = a - b; break; case '*': c = a * b; break; case '/': if (!b) return 0; c = a / b; break; case '%': if (!b) return 0; c = a % b; break; case '&': c = a & b; break; case '|': c = a | b; break; case '^': c = a ^ b; break;
        case O2('<', '<'): c = a << (b & 31); break; case O2('>', '>'): c = a >> (b & 31); break; case '<': c = a < b; break; case '>': c = a > b; break; case O2('<', '='): c = a <= b; break; case O2('>', '='): c = a >= b; break; case O2('=', '='): c = a == b; break; case O2('!', '='): c = a != b; break; case O2('&', '&'): c = a && b; break; case O2('|', '|'): c = a || b; break; case O2('^', '^'): c = !a != !b; break; default: return 0; }
        *o = c; return 1;
    }
    return 0;
}
static int es_cte(struct gn *n) { return n && n->cte; }
/* ---- funciones de la norma */
enum { BI_RAD = 1, BI_DEG, BI_SIN, BI_COS, BI_TAN, BI_ASIN, BI_ACOS, BI_ATAN, BI_ATAN2, BI_POW, BI_EXP, BI_LOG, BI_EXP2, BI_LOG2, BI_SQRT, BI_RSQ, BI_ABS, BI_SIGN, BI_FLOOR, BI_CEIL, BI_FRACT, BI_MOD, BI_MIN, BI_MAX, BI_CLAMP, BI_MIX, BI_MIXB, BI_STEP, BI_SMOOTH,
    BI_LEN, BI_DIST, BI_DOT, BI_CROSS, BI_NORM, BI_FFWD, BI_REFL, BI_REFR, BI_MCM, BI_LT, BI_LE, BI_GT, BI_GE, BI_EQ, BI_NE, BI_ANY, BI_ALL, BI_NOT, BI_DX, BI_DY, BI_FW, BI_SINH, BI_COSH, BI_TANH, BI_ASINH, BI_ACOSH, BI_ATANH, BI_TRUNC, BI_ROUND, BI_MODF, BI_NAN, BI_INF, BI_BITS,
    BI_PS2, BI_US2, BI_PU2, BI_UU2, BI_PH2, BI_UH2, BI_OUTER, BI_TRANS, BI_DET, BI_INV };
/* F genFType, I genIType, U genUType, B genBType, f i u b: escalar, V vec2-4, N ivec, W uvec, L bvec, 2 3 4: vec, u; M matriz cuadrada; X cualquier matriz; * solo en 3.00; + con derivadas */
static const struct { const char *n; uint8_t id, v3; char r; char a[5]; } BI[] = {
    { "radians", BI_RAD, 0, 'F', "F" }, { "degrees", BI_DEG, 0, 'F', "F" }, { "sin", BI_SIN, 0, 'F', "F" }, { "cos", BI_COS, 0, 'F', "F" }, { "tan", BI_TAN, 0, 'F', "F" }, { "asin", BI_ASIN, 0, 'F', "F" }, { "acos", BI_ACOS, 0, 'F', "F" }, { "atan", BI_ATAN, 0, 'F', "F" }, { "atan", BI_ATAN2, 0, 'F', "FF" },
    { "pow", BI_POW, 0, 'F', "FF" }, { "exp", BI_EXP, 0, 'F', "F" }, { "log", BI_LOG, 0, 'F', "F" }, { "exp2", BI_EXP2, 0, 'F', "F" }, { "log2", BI_LOG2, 0, 'F', "F" }, { "sqrt", BI_SQRT, 0, 'F', "F" }, { "inversesqrt", BI_RSQ, 0, 'F', "F" }, { "abs", BI_ABS, 0, 'F', "F" }, { "abs", BI_ABS, 1, 'I', "I" }, { "sign", BI_SIGN, 0, 'F', "F" }, { "sign", BI_SIGN, 1, 'I', "I" },
    { "floor", BI_FLOOR, 0, 'F', "F" }, { "ceil", BI_CEIL, 0, 'F', "F" }, { "fract", BI_FRACT, 0, 'F', "F" }, { "mod", BI_MOD, 0, 'F', "FF" }, { "mod", BI_MOD, 0, 'F', "Ff" },
    { "min", BI_MIN, 0, 'F', "FF" }, { "min", BI_MIN, 0, 'F', "Ff" }, { "min", BI_MIN, 1, 'I', "II" }, { "min", BI_MIN, 1, 'I', "Ii" }, { "min", BI_MIN, 1, 'U', "UU" }, { "min", BI_MIN, 1, 'U', "Uu" }, { "max", BI_MAX, 0, 'F', "FF" }, { "max", BI_MAX, 0, 'F', "Ff" }, { "max", BI_MAX, 1, 'I', "II" }, { "max", BI_MAX, 1, 'I', "Ii" }, { "max", BI_MAX, 1, 'U', "UU" }, { "max", BI_MAX, 1, 'U', "Uu" },
    { "clamp", BI_CLAMP, 0, 'F', "FFF" }, { "clamp", BI_CLAMP, 0, 'F', "Fff" }, { "clamp", BI_CLAMP, 1, 'I', "III" }, { "clamp", BI_CLAMP, 1, 'I', "Iii" }, { "clamp", BI_CLAMP, 1, 'U', "UUU" }, { "clamp", BI_CLAMP, 1, 'U', "Uuu" }, { "mix", BI_MIX, 0, 'F', "FFF" }, { "mix", BI_MIX, 0, 'F', "FFf" }, { "mix", BI_MIXB, 1, 'F', "FFB" },
    { "step", BI_STEP, 0, 'F', "FF" }, { "step", BI_STEP, 0, 'F', "fF" }, { "smoothstep", BI_SMOOTH, 0, 'F', "FFF" }, { "smoothstep", BI_SMOOTH, 0, 'F', "ffF" }, { "length", BI_LEN, 0, 'f', "F" }, { "distance", BI_DIST, 0, 'f', "FF" }, { "dot", BI_DOT, 0, 'f', "FF" }, { "cross", BI_CROSS, 0, '3', "33" }, { "normalize", BI_NORM, 0, 'F', "F" }, { "faceforward", BI_FFWD, 0, 'F', "FFF" }, { "reflect", BI_REFL, 0, 'F', "FF" }, { "refract", BI_REFR, 0, 'F', "FFf" },
    { "matrixCompMult", BI_MCM, 0, 'X', "XX" }, { "lessThan", BI_LT, 0, 'L', "VV" }, { "lessThan", BI_LT, 0, 'L', "NN" }, { "lessThan", BI_LT, 1, 'L', "WW" }, { "lessThanEqual", BI_LE, 0, 'L', "VV" }, { "lessThanEqual", BI_LE, 0, 'L', "NN" }, { "lessThanEqual", BI_LE, 1, 'L', "WW" }, { "greaterThan", BI_GT, 0, 'L', "VV" }, { "greaterThan", BI_GT, 0, 'L', "NN" }, { "greaterThan", BI_GT, 1, 'L', "WW" }, { "greaterThanEqual", BI_GE, 0, 'L', "VV" }, { "greaterThanEqual", BI_GE, 0, 'L', "NN" }, { "greaterThanEqual", BI_GE, 1, 'L', "WW" },
    { "equal", BI_EQ, 0, 'L', "VV" }, { "equal", BI_EQ, 0, 'L', "NN" }, { "equal", BI_EQ, 1, 'L', "WW" }, { "equal", BI_EQ, 0, 'L', "LL" }, { "notEqual", BI_NE, 0, 'L', "VV" }, { "notEqual", BI_NE, 0, 'L', "NN" }, { "notEqual", BI_NE, 1, 'L', "WW" }, { "notEqual", BI_NE, 0, 'L', "LL" }, { "any", BI_ANY, 0, 'b', "L" }, { "all", BI_ALL, 0, 'b', "L" }, { "not", BI_NOT, 0, 'L', "L" },
    { "dFdx", BI_DX, 2, 'F', "F" }, { "dFdy", BI_DY, 2, 'F', "F" }, { "fwidth", BI_FW, 2, 'F', "F" }, { "sinh", BI_SINH, 1, 'F', "F" }, { "cosh", BI_COSH, 1, 'F', "F" }, { "tanh", BI_TANH, 1, 'F', "F" }, { "asinh", BI_ASINH, 1, 'F', "F" }, { "acosh", BI_ACOSH, 1, 'F', "F" }, { "atanh", BI_ATANH, 1, 'F', "F" }, { "trunc", BI_TRUNC, 1, 'F', "F" }, { "round", BI_ROUND, 1, 'F', "F" }, { "roundEven", BI_ROUND, 1, 'F', "F" }, { "modf", BI_MODF, 1, 'F', "FF" },
    { "isnan", BI_NAN, 1, 'B', "F" }, { "isinf", BI_INF, 1, 'B', "F" }, { "floatBitsToInt", BI_BITS, 1, 'I', "F" }, { "floatBitsToUint", BI_BITS, 1, 'U', "F" }, { "intBitsToFloat", BI_BITS, 1, 'F', "I" }, { "uintBitsToFloat", BI_BITS, 1, 'F', "U" }, { "packSnorm2x16", BI_PS2, 1, 'u', "2" }, { "unpackSnorm2x16", BI_US2, 1, '2', "u" }, { "packUnorm2x16", BI_PU2, 1, 'u', "2" }, { "unpackUnorm2x16", BI_UU2, 1, '2', "u" }, { "packHalf2x16", BI_PH2, 1, 'u', "2" }, { "unpackHalf2x16", BI_UH2, 1, '2', "u" },
    { "outerProduct", BI_OUTER, 1, 'O', "VV" }, { "transpose", BI_TRANS, 1, 'T', "X" }, { "determinant", BI_DET, 1, 'f', "M" }, { "inverse", BI_INV, 1, 'M', "M" } };
#define NBI ((int)(sizeof BI / sizeof *BI))
static int bi_casa(char p, struct sl_ty t, int *r)
{
    if (t.n) return 0; int v = 0, b = SB_FLOAT, mn = 1;
    switch (p) { case 'F': v = 1; break; case 'I': b = SB_INT; v = 1; break; case 'U': b = SB_UINT; v = 1; break; case 'B': b = SB_BOOL; v = 1; break; case 'V': mn = 2; v = 1; break; case 'N': b = SB_INT; mn = 2; v = 1; break; case 'W': b = SB_UINT; mn = 2; v = 1; break; case 'L': b = SB_BOOL; mn = 2; v = 1; break;
    case 'f': return t.b == SB_FLOAT && t.c * t.r == 1; case 'i': return t.b == SB_INT && t.c * t.r == 1; case 'u': return t.b == SB_UINT && t.c * t.r == 1; case '2': return t.b == SB_FLOAT && t.c == 1 && t.r == 2; case '3': return t.b == SB_FLOAT && t.c == 1 && t.r == 3;
    case 'M': return t.b == SB_FLOAT && t.c > 1 && t.c == t.r; case 'X': return t.b == SB_FLOAT && t.c > 1; }
    if (!v || t.b != b || t.c != 1 || t.r < mn) return 0;
    if (*r && *r != t.r) return 0; *r = t.r; return 1;
}
static int bi_existe(struct sl *S, const char *s) { for (int i = 0; i < NBI; i++) if (!strcmp(BI[i].n, s) && (BI[i].v3 != 1 || S->ver >= 300)) return 1; return 0; }
/* texturas: el nombre dice que recibe */
static struct gn *textura(struct sl *S, struct idn *id, struct gn **a, int n, int lin)
{
    const char *s = id->s; int k = 0, proy = 0, desp = 0, viejo = 0, sam = -1; if (n < 1 || a[0]->t.b < SB_SAM || a[0]->t.n) return 0;
    int st = a[0]->t.b - SB_SAM, dim, sombra = st >= SS_2DS && st <= SS_2DAS, capa = st == SS_2DA || st == SS_2DAS || st == SS_I2DA || st == SS_U2DA, base = st >= SS_U2D ? SB_UINT : st >= SS_I2D ? SB_INT : SB_FLOAT; int cubo = st == SS_CUBE || st == SS_CUBES || st == SS_ICUBE || st == SS_UCUBE, vol = st == SS_3D || st == SS_I3D || st == SS_U3D;
    dim = cubo || vol || capa ? 3 : 2;
    if (!strncmp(s, "texture2D", 9) && S->ver < 300) { s += 9; viejo = 1; sam = SS_2D; } else if (!strncmp(s, "textureCube", 11) && S->ver < 300) { s += 11; viejo = 1; sam = SS_CUBE; } else if (!strncmp(s, "texture", 7) && S->ver >= 300) s += 7; else if (!strncmp(s, "texel", 5) && S->ver >= 300) s += 5; else return 0;
    if (sam >= 0 && sam != st) return 0;
    if (!strcmp(s, "Size") && !viejo) { if (n != 2 || a[1]->t.b != SB_INT || a[1]->t.c * a[1]->t.r != 1) return 0; struct gn *r = nn(S, N_TEX, TY(SB_INT, 1, vol || capa ? 3 : 2), lin); r->k = -1; r->a = a[0]; a[0]->sig = a[1]; return r; }
    if (!strncmp(s, "Proj", 4)) { proy = 1; s += 4; if (cubo || capa) return 0; }
    if (!strncmp(s, "Lod", 3)) { k |= TX_LOD; s += 3; } else if (!strncmp(s, "Grad", 4)) { k |= TX_GRAD; s += 4; } else if (!strncmp(s, "Fetch", 5) && !viejo && !proy) { k |= TX_FETCH; s += 5; if (cubo || sombra) return 0; }
    if (viejo) { int e = !strcmp(s, "EXT"); if (e) { if (!(S->ext & SLX_LOD) || !(k & (TX_LOD | TX_GRAD)) || !S->P->frag) return 0; s += 3; } else if (k & TX_GRAD || ((k & TX_LOD) && S->P->frag)) return 0; }
    if (!strcmp(s, "Offset") && !viejo) { desp = 1; s += 6; if (cubo) return 0; }
    if (*s) return 0;
    struct sl_ty c = a[1 < n ? 1 : 0]->t; int nc = c.r, i = 2; if (n < 2 || c.n || c.c != 1 || c.b != (k & TX_FETCH ? SB_INT : SB_FLOAT)) return 0;
    int pide = dim + (sombra ? 1 : 0) + (proy ? 1 : 0); if (nc != pide && !(proy && nc == 4 && dim == 2 && !sombra)) return 0;
    if (k & (TX_LOD | TX_FETCH)) { if (i >= n || a[i]->t.c * a[i]->t.r != 1 || a[i]->t.b != (k & TX_FETCH ? SB_INT : SB_FLOAT)) return 0; i++; }
    if (k & TX_GRAD) { int dg = capa ? 2 : dim; for (int q = 0; q < 2; q++, i++) if (i >= n || a[i]->t.b != SB_FLOAT || a[i]->t.c != 1 || a[i]->t.r != dg) return 0; }
    if (desp) { int dg = capa ? 2 : dim; if (i >= n || a[i]->t.b != SB_INT || a[i]->t.r != dg) return 0; if (!es_cte(a[i])) { falla(S, lin, id->s, "texture offset must be a constant expression"); return a[0]; } i++; k |= TX_DESP; }
    if (i < n && !(k & (TX_LOD | TX_GRAD | TX_FETCH)) && S->P->frag && st != SS_2DAS) { if (a[i]->t.b != SB_FLOAT || a[i]->t.c * a[i]->t.r != 1) return 0; i++; k |= TX_BIAS; }
    if (i != n) return 0;
    if (sombra) k |= TX_SOMBRA;
    struct gn *r = nn(S, N_TEX, sombra ? TY(SB_FLOAT, 1, 1) : TY(base, 1, 4), lin); r->k = k; r->k2 = proy; r->a = a[0]; for (int q = 0; q + 1 < n; q++) a[q]->sig = a[q + 1]; return r;
}
static int escribible(struct sl *S, struct gn *n, const char *op)
{
    struct gn *q = n; if (n->op == N_SWZ) { int m = 0; for (int i = 0; i < n->t.r; i++) { int b = 1 << ((n->k >> (2 * i)) & 3); if (m & b) { falla(S, n->lin, op, "l-value required (swizzle with repeated components)"); return 0; } m |= b; } }
    while (q->op == N_CAMPO || q->op == N_IDX || q->op == N_SWZ) q = q->a;
    if (q->op != N_VAR) { falla(S, n->lin, op, "l-value required"); return 0; }
    struct va *v = q->v; const char *m = v->solo ? "can't modify a read-only variable" : v->cal == Q_CONST ? "can't modify a const" : v->cal == Q_UNI ? "can't modify a uniform" : v->cal == Q_ENT ? S->P->frag ? "can't modify a varying" : "can't modify an attribute" : n->t.b >= SB_SAM ? "can't modify a sampler" : 0;
    if (m) { falla(S, n->lin, v->id->s, m); return 0; }
    v->escrito = 1; return 1;
}
static void usa(struct gn *n) { while (n && (n->op == N_CAMPO || n->op == N_IDX || n->op == N_SWZ)) n = n->a; if (n && n->op == N_VAR) n->v->usado = 1; }
static struct gn *llamada(struct sl *S, struct idn *id, struct sl_ty ct, int lin)      /* detras del nombre; ct.b = 255: no es un constructor */
{
    struct gn *a[260]; int n = 0; pide(S, '(');
    if (!come(S, ')')) { if (espal(S, "void") && S->tok.v[S->tp + 1].v == ')') { av(S); av(S); } else for (;;) { struct gn *e = asig(S); if (S->mal) return e; if (n >= 256) { falla(S, lin, id->s, "too many arguments"); return e; } if (e->t.b == SB_VOID) falla(S, lin, "", "void argument"); a[n++] = e; if (come(S, ')')) break; pide(S, ','); if (S->mal) return e; } }
    for (int i = 0; i < n; i++) usa(a[i]);
    if (ct.b != 255) {
        struct gn *r = nn(S, N_CTOR, ct, lin); int cte = 1, tot = 0; for (int i = 0; i < n; i++) { cte &= es_cte(a[i]); if (i + 1 < n) a[i]->sig = a[i + 1]; tot += sl_tam(S->P, a[i]->t); }
        r->a = n ? a[0] : 0; r->k = n; r->cte = (uint8_t)cte;
        if (ct.b == SB_VOID || ct.b >= SB_SAM) { falla(S, lin, id->s, "cannot construct this type"); return r; }
        if (ct.n) { if (ct.n < 0) r->t.n = n; if (r->t.n != n || !n) { falla(S, lin, "constructor", "array constructor needs one argument per array element"); return r; } for (int i = 0; i < n; i++) if (!ty_ig(a[i]->t, ty_el(ct))) falla(S, lin, "constructor", "array constructor argument has the wrong type"); return r; }
        if (ct.b == SB_STRUCT) { const struct sl_st *s = &S->P->st[ct.s]; if (n != s->nc) { falla(S, lin, id->s, "Number of constructor parameters does not match the number of structure fields"); return r; } for (int i = 0; i < n; i++) if (!ty_ig(a[i]->t, s->c[i].t)) falla(S, lin, id->s, "Structure constructor arguments do not match structure fields"); return r; }
        if (!n) { falla(S, lin, id->s, "constructor does not have any arguments"); return r; }
        for (int i = 0; i < n; i++) if (a[i]->t.n || a[i]->t.b == SB_STRUCT || a[i]->t.b >= SB_SAM) { falla(S, lin, id->s, "cannot convert this argument"); return r; }
        int q = ct.c * ct.r, mt = 0; for (int i = 0; i < n; i++) mt |= a[i]->t.c > 1; if (ct.c > 1 && mt) { if (n != 1) falla(S, lin, id->s, "constructing matrix from matrix can only take one argument"); return r; }
        if (n == 1 && tot == 1) return r;
        if (q == 1) { if (n > 1) falla(S, lin, id->s, "too many arguments"); return r; }
        if (tot < q) falla(S, lin, id->s, "not enough data provided for construction"); else if (tot - sl_tam(S->P, a[n - 1]->t) >= q) falla(S, lin, id->s, "too many arguments");
        return r;
    }
    /* funciones de la pagina: las de la norma tambien se pueden sobrecargar en 1.00 */
    struct sim *s = id->sim; struct fn *f = s ? s->f : 0;
    if (s && !f) { falla(S, lin, id->s, "function name expected"); return nn(S, N_CTE, TY(SB_FLOAT, 1, 1), lin); }
    for (; f; f = f->sig) { int ok = f->np == n; for (int i = 0; ok && i < n; i++) ok = ty_ig(f->p[i]->t, a[i]->t); if (ok) break; }
    if (f) {
        struct gn *r = nn(S, N_LLAMA, f->t, lin); r->f = f; r->k = n; r->a = n ? a[0] : 0; for (int i = 0; i + 1 < n; i++) a[i]->sig = a[i + 1];
        for (int i = 0; i < n; i++) if (f->p[i]->dir & 2) escribible(S, a[i], "assign");
        f->usada = 1; return r;
    }
    int hay = 0;
    for (int i = 0; i < NBI; i++) if (!strcmp(BI[i].n, id->s) && (BI[i].v3 != 1 || S->ver >= 300)) {
        hay = 1; if (BI[i].v3 == 2 && (!S->P->frag || (S->ver < 300 && !(S->ext & SLX_DERIV)))) { falla(S, lin, id->s, "extension is disabled or function not available here"); return nn(S, N_CTE, TY(SB_FLOAT, 1, 1), lin); }
        if ((int)strlen(BI[i].a) != n) continue; int r = 0, ok = 1; if (BI[i].id == BI_OUTER) { ok = a[0]->t.b == SB_FLOAT && a[1]->t.b == SB_FLOAT && a[0]->t.c == 1 && a[1]->t.c == 1 && a[0]->t.r > 1 && a[1]->t.r > 1 && !a[0]->t.n && !a[1]->t.n; }
        else for (int q = 0; ok && q < n; q++) ok = bi_casa(BI[i].a[q], a[q]->t, &r);
        if (ok && BI[i].id == BI_MCM) ok = ty_ig(a[0]->t, a[1]->t);
        if (!ok) continue;
        struct sl_ty t; switch (BI[i].r) { case 'F': t = TY(SB_FLOAT, 1, r); break; case 'I': t = TY(SB_INT, 1, r); break; case 'U': t = TY(SB_UINT, 1, r); break; case 'B': case 'L': t = TY(SB_BOOL, 1, r); break; case 'f': t = TY(SB_FLOAT, 1, 1); break; case 'b': t = TY(SB_BOOL, 1, 1); break; case 'u': t = TY(SB_UINT, 1, 1); break; case '2': t = TY(SB_FLOAT, 1, 2); break; case '3': t = TY(SB_FLOAT, 1, 3); break;
            case 'O': t = TY(SB_FLOAT, a[1]->t.r, a[0]->t.r); break; case 'T': t = TY(SB_FLOAT, a[0]->t.r, a[0]->t.c); break; default: t = a[0]->t; }
        struct gn *g = nn(S, N_BI, t, lin); g->k = BI[i].id; g->a = a[0]; int cte = BI[i].v3 != 2 && BI[i].id != BI_MODF; for (int q = 0; q < n; q++) { cte &= es_cte(a[q]); if (q + 1 < n) a[q]->sig = a[q + 1]; } g->cte = (uint8_t)cte; if (BI[i].id == BI_MODF) escribible(S, a[1], "assign"); if (BI[i].v3 == 2) S->P->usa_deriv = 1; return g;
    }
    struct gn *x = textura(S, id, a, n, lin); if (x) { S->P->hay_tex = 1; return x; }
    falla(S, lin, id->s, s || hay || !strncmp(id->s, "tex", 3) ? "no matching overloaded function found" : "no matching overloaded function found (undeclared)"); return nn(S, N_CTE, TY(SB_FLOAT, 1, 1), lin);
}
static struct sl_ty tipo(struct sl *S, int *hay);
static struct gn *primario(struct sl *S)
{
    struct tk *t = tk(S); int lin = t->lin;
    if (t->t == T_FLT || t->t == T_INT || t->t == T_UINT) { av(S); if (t->t == T_INT && t->id->n > 0 && dig(t->id->s[0]) && S->ver < 300 && 0) falla(S, lin, t->id->s, "integer overflow"); return ncte(S, t->t == T_FLT ? SB_FLOAT : t->t == T_INT ? SB_INT : SB_UINT, t->v, lin); }
    if (come(S, '(')) { struct gn *e = expr(S); pide(S, ')'); if (e->op == N_VAR || e->op == N_SWZ || e->op == N_IDX || e->op == N_CAMPO) return e; return e; }
    if (t->t != T_ID) { falla(S, lin, t->id->s, "syntax error"); return ncte(S, SB_FLOAT, 0, lin); }
    if (comep(S, "true")) return ncte(S, SB_BOOL, 0xFFFFFFFFu, lin);
    if (comep(S, "false")) return ncte(S, SB_BOOL, 0, lin);
    struct sl_ty ty = ty_de(S, t->id->s); if (ty.b == 255 && t->id->sim && t->id->sim->st >= 0) { ty = TY(SB_STRUCT, 1, 1); ty.s = (int16_t)t->id->sim->st; }
    if (ty.b != 255) { av(S); if (S->ver >= 300 && come(S, '[')) { ty.n = -1; if (!esop(S, ']')) { int64_t v = 0; struct gn *e = expr(S); if (!cent(e, &v) || v < 1 || v > 65536) falla(S, lin, "", "array size must be a positive integer constant"); ty.n = (int)v; } pide(S, ']'); } if (!esop(S, '(')) { falla(S, lin, t->id->s, "syntax error"); return ncte(S, SB_FLOAT, 0, lin); } return llamada(S, t->id, ty, lin); }
    av(S);
    if (esop(S, '(')) return llamada(S, t->id, TY(255, 0, 0), lin);
    struct sim *s = t->id->sim; if (!s || !s->v) { falla(S, lin, t->id->s, s && s->f ? "variable expected" : "undeclared identifier"); return ncte(S, SB_FLOAT, 0, lin); }
    struct gn *n = nn(S, N_VAR, s->v->t, lin); n->v = s->v; n->cte = s->v->cal == Q_CONST; return n;
}
static struct gn *posfijo(struct sl *S)
{
    struct gn *e = primario(S);
    while (!S->mal) {
        int lin = tk(S)->lin;
        if (come(S, '[')) {
            struct gn *i = expr(S); pide(S, ']'); usa(i); struct sl_ty t = e->t; if (S->mal) return e;
            if (i->t.b != SB_INT && i->t.b != SB_UINT) { falla(S, lin, "[]", "integer expression required"); return e; } if (i->t.c * i->t.r != 1) { falla(S, lin, "[]", "integer expression required"); return e; }
            int max; if (t.n) { max = t.n; t.n = 0; } else if (t.b == SB_STRUCT || t.b >= SB_SAM || t.b == SB_VOID) { falla(S, lin, "[]", "left of '[' is not of type array, matrix, or vector"); return e; } else if (t.c > 1) { max = t.c; t.c = 1; } else if (t.r > 1) { max = t.r; t.r = 1; } else { falla(S, lin, "[]", "left of '[' is not of type array, matrix, or vector"); return e; }
            int64_t v; if (max > 0 && es_cte(i) && cent(i, &v) && (v < 0 || v >= max)) { falla(S, lin, "[]", v < 0 ? "negative index" : "array index out of range"); return e; }
            struct gn *n = nn(S, N_IDX, t, lin); n->a = e; n->b = i; n->k = max; n->cte = es_cte(e) && es_cte(i); e = n; continue;
        }
        if (come(S, '.')) {
            struct tk *t = tk(S); if (t->t != T_ID) { falla(S, lin, t->id->s, "syntax error"); return e; } av(S); const char *s = t->id->s;
            if (e->t.n) { if (S->ver >= 300 && !strcmp(s, "length") && come(S, '(')) { pide(S, ')'); e = ncte(S, SB_INT, (uint32_t)e->t.n, lin); continue; } falla(S, lin, ".", "cannot apply dot operator to an array"); return e; }
            if (e->t.b == SB_STRUCT) { const struct sl_st *st = &S->P->st[e->t.s]; int k = -1; for (int i = 0; i < st->nc; i++) if (!strcmp(st->c[i].nom, s)) k = i; if (k < 0) { falla(S, lin, s, "no such field in structure"); return e; } struct gn *n = nn(S, N_CAMPO, st->c[k].t, lin); n->a = e; n->k = st->c[k].off; n->cte = es_cte(e); e = n; continue; }
            if (e->t.c > 1 || e->t.r < 2 || e->t.b >= SB_STRUCT || t->id->n > 4) { falla(S, lin, s, e->t.c > 1 || e->t.r < 2 ? "field selection requires structure or vector on left hand side" : "illegal vector field selection"); return e; }
            int k = 0, juego = -1; for (uint32_t i = 0; i < t->id->n; i++) { static const char J[3][5] = { "xyzw", "rgba", "stpq" }; int c = -1; for (int j = 0; j < 3; j++) for (int q = 0; q < 4; q++) if (J[j][q] == s[i] && (juego < 0 || juego == j)) { c = q; juego = j; } if (c < 0 || c >= e->t.r) { falla(S, lin, s, "illegal vector field selection"); return e; } k |= c << (2 * i); }
            struct gn *n = nn(S, N_SWZ, TY(e->t.b, 1, (int)t->id->n), lin); n->a = e; n->k = k; n->cte = es_cte(e); e = n; continue;
        }
        if (esop(S, O2('+', '+')) || esop(S, O2('-', '-'))) { int k = tk(S)->v == O2('+', '+') ? 1 : -1; av(S); if (!NUMER(e->t.b) || e->t.n) { falla(S, lin, "++", "wrong operand type"); return e; } usa(e); escribible(S, e, "++"); struct gn *n = nn(S, N_POS, e->t, lin); n->a = e; n->k = k; e = n; continue; }
        break;
    }
    return e;
}
static struct gn *unario(struct sl *S)
{
    int lin = tk(S)->lin; uint32_t o = tk(S)->t == T_OP ? tk(S)->v : 0;
    if (++S->nmas > 1500) { falla(S, lin, "", "expression too complex"); return ncte(S, SB_FLOAT, 0, lin); }
    struct gn *r = 0;
    if (o == O2('+', '+') || o == O2('-', '-')) { av(S); struct gn *e = unario(S); if (!NUMER(e->t.b) || e->t.n) falla(S, lin, "++", "wrong operand type"); else { usa(e); escribible(S, e, "++"); } r = nn(S, N_PRE, e->t, lin); r->a = e; r->k = o == O2('+', '+') ? 1 : -1; }
    else if (o == '+' || o == '-' || o == '!' || o == '~') {
        av(S); struct gn *e = unario(S); usa(e); int ok = o == '!' ? e->t.b == SB_BOOL && e->t.c * e->t.r == 1 : o == '~' ? S->ver >= 300 && ENT(e->t.b) : NUMER(e->t.b); if (!ok || e->t.n) falla(S, lin, o == '!' ? "!" : o == '~' ? "~" : "-", "wrong operand type");
        if (o == '+') r = e; else { r = nn(S, o == '-' ? N_NEG : o == '!' ? N_NO : N_INV, e->t, lin); r->a = e; r->cte = es_cte(e); if (o == '+') r = e; }
    } else r = posfijo(S);
    S->nmas--; return r;
}
static int bin_ty(struct sl *S, uint32_t o, struct sl_ty a, struct sl_ty b, struct sl_ty *t)
{
    int ea = a.c * a.r == 1, eb = b.c * b.r == 1, v3 = S->ver >= 300; if (a.b == SB_VOID || b.b == SB_VOID) return 0;
    switch (o) {
    case O2('=', '='): case O2('!', '='): *t = TY(SB_BOOL, 1, 1); if ((a.n && !v3) || a.b >= SB_SAM) return 0; if (a.b == SB_STRUCT) { const struct sl_st *s = &S->P->st[a.s]; for (int i = 0; i < s->nc; i++) if (s->c[i].t.b >= SB_SAM || (s->c[i].t.n && !v3)) return 0; } return ty_ig(a, b);
    case O2('&', '&'): case O2('|', '|'): case O2('^', '^'): *t = a; return a.b == SB_BOOL && b.b == SB_BOOL && ea && eb && !a.n && !b.n;
    case '<': case '>': case O2('<', '='): case O2('>', '='): *t = TY(SB_BOOL, 1, 1); return NUMER(a.b) && a.b == b.b && ea && eb && !a.n && !b.n;
    }
    if (a.n || b.n) return 0;
    if (o == O2('<', '<') || o == O2('>', '>')) { *t = a; return v3 && ENT(a.b) && ENT(b.b) && (eb || a.r == b.r); }
    if (o == '%' || o == '&' || o == '|' || o == '^') { *t = ea ? b : a; return v3 && ENT(a.b) && a.b == b.b && (ea || eb || a.r == b.r); }
    if (!NUMER(a.b) || a.b != b.b) return 0;
    if (ea || eb) { *t = ea ? b : a; return 1; }
    if (o == '*' && (a.c > 1 || b.c > 1)) {
        if (a.c > 1 && b.c > 1) { *t = TY(SB_FLOAT, b.c, a.r); return a.c == b.r; }
        if (a.c > 1) { *t = TY(SB_FLOAT, 1, a.r); return a.c == b.r; }
        *t = TY(SB_FLOAT, 1, b.c); return a.r == b.r;
    }
    *t = a; return a.c == b.c && a.r == b.r;
}
static struct gn *binario(struct sl *S, int niv)
{
    static const struct { uint32_t o; int n; } T[] = { { O2('|', '|'), 0 }, { O2('^', '^'), 1 }, { O2('&', '&'), 2 }, { '|', 3 }, { '^', 4 }, { '&', 5 }, { O2('=', '='), 6 }, { O2('!', '='), 6 }, { '<', 7 }, { '>', 7 }, { O2('<', '='), 7 }, { O2('>', '='), 7 }, { O2('<', '<'), 8 }, { O2('>', '>'), 8 }, { '+', 9 }, { '-', 9 }, { '*', 10 }, { '/', 10 }, { '%', 10 } };
    struct gn *a = unario(S);
    while (tk(S)->t == T_OP && !S->mal) {
        struct tk *t = tk(S); int k = -1; for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (T[i].o == t->v) k = T[i].n; if (k < niv) break;
        av(S); struct gn *b = binario(S, k + 1); struct sl_ty r = a->t; if (S->mal) return a; usa(a); usa(b);
        if (!bin_ty(S, t->v, a->t, b->t, &r)) { char m[200]; int q = 0; const char *p[6] = { "wrong operand types - no operation exists that takes a left-hand operand of type '", sl_nombre(S->P, a->t), "' and a right operand of type '", sl_nombre(S->P, b->t), "'", 0 }; for (int i = 0; p[i]; i++) for (const char *c = p[i]; *c && q < 198; ) m[q++] = *c++; m[q] = 0; falla(S, t->lin, t->id->s, m); return a; }
        struct gn *n = nn(S, N_BIN, r, t->lin); n->a = a; n->b = b; n->k = (int)t->v; n->cte = es_cte(a) && es_cte(b); a = n;
    }
    return a;
}
static struct gn *asig(struct sl *S)
{
    struct gn *a = binario(S, 0); struct tk *t = tk(S); if (S->mal) return a;
    if (come(S, '?')) {
        struct gn *b = expr(S); pide(S, ':'); struct gn *c = asig(S); if (S->mal) return a; usa(a); usa(b); usa(c);
        if (a->t.b != SB_BOOL || a->t.c * a->t.r != 1 || a->t.n) falla(S, t->lin, "?:", "boolean expression expected"); else if (!ty_ig(b->t, c->t) || b->t.b >= SB_SAM || (b->t.n && S->ver < 300)) falla(S, t->lin, "?:", "mismatching ternary operator operand types");
        struct gn *n = nn(S, N_TER, b->t, t->lin); n->a = a; n->b = b; n->c = c; n->cte = es_cte(a) && es_cte(b) && es_cte(c); return n;
    }
    if (t->t != T_OP) return a;
    uint32_t o = t->v, k; switch (o) { case '=': k = 0; break; case O2('+', '='): k = '+'; break; case O2('-', '='): k = '-'; break; case O2('*', '='): k = '*'; break; case O2('/', '='): k = '/'; break; case O2('%', '='): k = '%'; break; case O2('&', '='): k = '&'; break; case O2('|', '='): k = '|'; break; case O2('^', '='): k = '^'; break;
        case '<' | '<' << 8 | '=' << 16: k = O2('<', '<'); break; case '>' | '>' << 8 | '=' << 16: k = O2('>', '>'); break; default: return a; }
    av(S); struct gn *b = asig(S); if (S->mal) return a; usa(b); if (k) usa(a); if (!escribible(S, a, "assign")) return a;
    struct sl_ty r = a->t; int ok = k ? bin_ty(S, k, a->t, b->t, &r) && ty_ig(r, a->t) : ty_ig(a->t, b->t) && (!a->t.n || S->ver >= 300);
    if (ok && !k && a->t.b == SB_STRUCT && S->ver < 300) { const struct sl_st *s = &S->P->st[a->t.s]; for (int i = 0; i < s->nc; i++) if (s->c[i].t.n) ok = 0; }
    if (!ok) { char m[160]; int q = 0; const char *p[6] = { "cannot convert from '", sl_nombre(S->P, b->t), "' to '", sl_nombre(S->P, a->t), "'", 0 }; for (int i = 0; p[i]; i++) for (const char *c = p[i]; *c && q < 158; ) m[q++] = *c++; m[q] = 0; falla(S, t->lin, "=", m); return a; }
    struct gn *n = nn(S, N_ASIG, a->t, t->lin); n->a = a; n->b = b; n->k = (int)k; return n;
}
static struct gn *expr(struct sl *S)
{
    struct gn *a = asig(S); while (come(S, ',') && !S->mal) { struct gn *b = asig(S), *n = nn(S, N_COMA, b->t, b->lin); usa(b); n->a = a; n->b = b; n->cte = S->ver < 300 && es_cte(a) && es_cte(b); a = n; } return a;
}
/* ---- declaraciones */
struct cali { int cal, dir, prec, inv, plano, loc, std140, bind, fila, lay; };
static int precision(struct sl *S) { if (comep(S, "lowp")) return 1; if (comep(S, "mediump")) return 2; if (comep(S, "highp")) return 3; return 0; }
static void mete_st(struct sl *S, struct sl_st *s) { struct sl_prog *P = S->P; if (!(P->nst & (P->nst - 1)) ) { int c = P->nst ? P->nst * 2 : 1; struct sl_st *v = (struct sl_st *)kmalloc(sizeof *v * (size_t)c); if (!v) { S->mal = 2; return; } if (P->st) { memcpy(v, P->st, sizeof *v * (size_t)P->nst); kfree(P->st); } P->st = v; } P->st[P->nst++] = *s; }
static struct sl_ty lista(struct sl *S, struct sl_ty t)            /* [n] detras del nombre o del tipo */
{
    if (!esop(S, '[')) return t; int lin = tk(S)->lin; av(S); if (t.n) { falla(S, lin, "[]", "cannot declare arrays of arrays"); return t; }
    if (esop(S, ']') && S->ver >= 300) { av(S); t.n = -1; return t; }
    struct gn *e = binario(S, 0); int64_t v = 0; if (S->mal) return t; if (!ENT(e->t.b) || !es_cte(e) || !cent(e, &v)) falla(S, lin, "", "array size must be a constant integer expression"); else if (v <= 0) falla(S, lin, "", v ? "array size must be non-negative" : "array size must be greater than zero"); else if (v > 65536) falla(S, lin, "", "array size too large");
    pide(S, ']'); t.n = v > 0 && v <= 65536 ? (int)v : 1; return t;
}
static struct sl_ty estructura(struct sl *S)
{
    int lin = tk(S)->lin; struct sl_ty r = TY(SB_STRUCT, 1, 1); struct sl_st st; memset(&st, 0, sizeof st); struct idn *id = 0; int cap = 0;
    if (!esop(S, '{')) id = nombre_nuevo(S); pide(S, '{'); if (S->mal) return r;
    if (id) memcpy(st.nom, id->s, id->n < 63 ? id->n : 63);
    while (!come(S, '}') && !S->mal) {
        int pr = precision(S), hay = 0; if (espal(S, "struct")) { falla(S, tk(S)->lin, "struct", "embedded structure definitions are not allowed"); break; } struct sl_ty t = tipo(S, &hay); if (!hay || t.b == SB_VOID) { falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); break; } t.prec = (uint8_t)pr;
        do { struct idn *c = nombre_nuevo(S); struct sl_ty q = lista(S, t); if (S->mal) break; if (q.n < 0) { falla(S, lin, c->s, "array size required"); break; } for (int i = 0; i < st.nc; i++) if (!strcmp(st.c[i].nom, c->s)) falla(S, lin, c->s, "duplicate field name in structure"); if (st.nc >= cap) { cap = cap ? cap * 2 : 8; void *v = al(S, (uint32_t)sizeof *st.c * (uint32_t)cap); if (st.nc) memcpy(v, st.c, sizeof *st.c * (size_t)st.nc); st.c = v; } memset(&st.c[st.nc], 0, sizeof *st.c); memcpy(st.c[st.nc].nom, c->s, c->n < SL_NOM - 1 ? c->n : SL_NOM - 1); st.c[st.nc].t = q; st.c[st.nc].off = st.tam; st.tam += sl_tam(S->P, q); st.nc++; if (st.tam > 1000000) { falla(S, lin, "", "structure too large"); break; } } while (come(S, ',')); pide(S, ';');
    }
    if (S->mal) return r; if (!st.nc) { falla(S, lin, "struct", "structure without members"); return r; }
    void *v = kmalloc(sizeof *st.c * (size_t)st.nc); if (!v) { S->mal = 2; return r; } memcpy(v, st.c, sizeof *st.c * (size_t)st.nc); st.c = v; r.s = (int16_t)S->P->nst; mete_st(S, &st);
    if (id) { if (id->sim && id->sim->prof == S->prof) falla(S, lin, id->s, "redefinition"); simbolo(S, id)->st = r.s; }
    return r;
}
static struct sl_ty tipo(struct sl *S, int *hay)
{
    struct tk *t = tk(S); *hay = 0; if (t->t != T_ID) return TY(SB_VOID, 1, 1);
    if (comep(S, "struct")) { *hay = 1; return estructura(S); }
    struct sl_ty r = ty_de(S, t->id->s); if (r.b == 255) { if (!t->id->sim || t->id->sim->st < 0) return TY(SB_VOID, 1, 1); r = TY(SB_STRUCT, 1, 1); r.s = (int16_t)t->id->sim->st; }
    *hay = 1; av(S); if (S->ver >= 300 && esop(S, '[')) r = lista(S, r); return r;
}
static int tiene_sam(struct sl_prog *P, struct sl_ty t) { if (t.b >= SB_SAM) return 1; if (t.b == SB_STRUCT) for (int i = 0; i < P->st[t.s].nc; i++) if (tiene_sam(P, P->st[t.s].c[i].t)) return 1; return 0; }
static void sin_prec(struct sl *S, struct sl_ty t, int pr, int lin)
{
    if (S->P->frag && t.b == SB_FLOAT && !pr && !S->pfloat) falla(S, lin, "", "No precision specified for (float)");
    if (S->ver >= 300 && !pr && t.b >= SB_SAM + SS_3D) { int k = t.b - SB_SAM; if (!(S->pint & 1 << (k & 7)) && !S->P->nmb) { /* precision por omision de los muestreadores nuevos: la norma la pide */ } }
}
static struct sl_var *mete_var(struct sl *S, struct sl_var **l, int *n)
{
    if (!(*n & 15)) { struct sl_var *v = (struct sl_var *)kmalloc(sizeof *v * (size_t)(*n + 16)); if (!v) { S->mal = 2; static struct sl_var nada; return &nada; } if (*l) { memcpy(v, *l, sizeof *v * (size_t)*n); kfree(*l); } *l = v; }
    struct sl_var *v = &(*l)[(*n)++]; memset(v, 0, sizeof *v); v->loc = v->bloque = -1; return v;
}
static struct gn *decl_ini(struct sl *S, struct va *v, struct gn *e)
{
    struct gn *n = nn(S, N_DECL, v->t, v->lin); n->v = v; n->a = e; return n;
}
static void cola(struct gn ***f, struct gn *n) { if (!n) return; **f = n; while (n->sig) n = n->sig; *f = &n->sig; }
/* detras del tipo, en local o global: una lista de N_DECL */
static struct gn *declaradores(struct sl *S, struct cali *q, struct sl_ty t)
{
    struct gn *pri = 0, **f = &pri; if (come(S, ';')) { if (t.b != SB_STRUCT && 0) falla(S, 0, "", ""); return 0; }
    if (esop(S, ',')) av(S);                                               /* "float, a;" vale: un declarador vacio y otro */
    do {
        int lin = tk(S)->lin; struct idn *id = nombre_nuevo(S); struct sl_ty y = lista(S, t); y.prec = (uint8_t)q->prec; struct gn *e = 0; if (S->mal) return pri;
        const int glob = S->prof == 0;
        if (y.b == SB_VOID) { falla(S, lin, id->s, "illegal use of type 'void'"); return pri; }
        if (tiene_sam(S->P, y) && q->cal != Q_UNI) { falla(S, lin, id->s, "samplers must be uniform"); return pri; }
        if (q->prec && (y.b == SB_BOOL || y.b == SB_STRUCT)) falla(S, lin, id->s, "illegal type for precision qualifier"); sin_prec(S, y, q->prec, lin);
        if (esop(S, '=')) {
            int l2 = tk(S)->lin; av(S); e = asig(S); if (S->mal) return pri; usa(e); if (y.n < 0 && e->t.n) y.n = e->t.n;
            if (q->cal != Q_CONST && q->cal != Q_LOCAL) falla(S, l2, id->s, "cannot initialize this type of qualifier"); else if (!ty_ig(y, e->t) || (y.n && S->ver < 300)) { char m[160]; int k = 0; const char *p[6] = { "cannot convert from '", sl_nombre(S->P, e->t), "' to '", sl_nombre(S->P, y), "'", 0 }; for (int i = 0; p[i]; i++) for (const char *c = p[i]; *c && k < 158; ) m[k++] = *c++; m[k] = 0; falla(S, l2, "=", m); }
            else if ((q->cal == Q_CONST || (glob && S->ver >= 300)) && !es_cte(e)) falla(S, l2, "=", "assigning non-constant to a constant or global variable");
        } else if (q->cal == Q_CONST) falla(S, lin, id->s, "variables with qualifier 'const' must be initialized");
        if (y.n < 0) falla(S, lin, id->s, "array size required");
        if (S->mal) return pri;
        struct va *v = variable(S, id, y, q->cal, lin); v->ini = e; struct sl_prog *P = S->P; struct sl_var *g = 0; if (S->mal) return pri;
        if (q->cal == Q_UNI) { g = mete_var(S, &P->uni, &P->nuni); g->slot = v->slot = P->tuni; P->tuni += v->tam; v->idx = P->nuni - 1; if (P->tuni > 60000) falla(S, lin, id->s, "too many uniforms"); }
        else if (q->cal == Q_ENT) { g = mete_var(S, &P->ent, &P->nent); g->slot = v->slot = P->tent; P->tent += v->tam; v->idx = P->nent - 1; if (P->frag ? y.b == SB_BOOL || (ENT(y.b) && !q->plano) || (y.b == SB_STRUCT && S->ver < 300) : y.n || y.b == SB_STRUCT || y.b == SB_BOOL || (S->ver < 300 && y.b != SB_FLOAT)) falla(S, lin, id->s, P->frag && ENT(y.b) ? "must use 'flat' interpolation here" : "cannot be used with this type"); else if (S->ver < 300 && P->frag && y.b != SB_FLOAT) falla(S, lin, id->s, "varying must be a float type"); }
        else if (q->cal == Q_SAL) { g = mete_var(S, &P->sal, &P->nsal); g->slot = v->slot = P->tsal; P->tsal += v->tam; v->idx = P->nsal - 1; if (P->frag ? y.c > 1 || y.b == SB_STRUCT || y.b == SB_BOOL : y.b == SB_BOOL || (S->ver < 300 && y.b != SB_FLOAT) || (ENT(y.b) && !q->plano)) falla(S, lin, id->s, "cannot be used with this type"); }
        if (g) { memcpy(g->nom, id->s, id->n < SL_NOM - 1 ? id->n : SL_NOM - 1); g->t = y; g->tam = v->tam; g->loc = q->loc; g->plano = q->plano; if (q->lay && q->loc < 0) q->lay = 0; }
        if (q->cal == Q_UNI && q->loc >= 0) falla(S, lin, "location", "invalid layout qualifier: only valid on shader inputs and outputs");
        if (q->cal != Q_UNI && q->cal != Q_ENT && q->cal != Q_SAL) cola(&f, decl_ini(S, v, e));
    } while (come(S, ',') && !S->mal);
    pide(S, ';'); return pri;
}
static int redondea(int v, int a) { return (v + a - 1) / a * a; }
/* std140: donde cae cada variable del bloque. Las matrices, por columnas (o filas): paso de 16 */
static int al140(struct sl_prog *P, struct sl_ty t, int *tam, int fila)
{
    int a; if (t.b == SB_STRUCT) { int o = 0; a = 16; for (int i = 0; i < P->st[t.s].nc; i++) { int s, k = al140(P, P->st[t.s].c[i].t, &s, fila); o = redondea(o, k) + s; if (k > a) a = k; } *tam = redondea(o, a); }
    else if (t.c > 1) { a = 16; *tam = 16 * (fila ? t.r : t.c); } else { a = t.r == 1 ? 4 : t.r == 2 ? 8 : 16; *tam = t.r * 4; }
    if (t.n) { a = 16; *tam = redondea(*tam, 16) * t.n; } return a;
}
static void bloque_un(struct sl *S, struct cali *q, int lin)            /* uniform Nombre { ... } instancia[n]; */
{
    struct sl_prog *P = S->P; struct idn *nom = nombre_nuevo(S); pide(S, '{'); if (S->mal) return; if (nom->sim && nom->sim->prof == 0) falla(S, lin, nom->s, "redefinition");
    struct sl_st st; memset(&st, 0, sizeof st); memcpy(st.nom, nom->s, nom->n < 63 ? nom->n : 63); st.c = al(S, (uint32_t)sizeof *st.c * 256u); int fila[256]; struct idn *ids[256];
    while (!come(S, '}') && !S->mal) {
        int fi = q->fila; if (comep(S, "layout")) { pide(S, '('); do { if (comep(S, "row_major")) fi = 1; else if (comep(S, "column_major")) fi = 0; else falla(S, tk(S)->lin, tk(S)->id->s, "invalid layout qualifier"); } while (come(S, ',') && !S->mal); pide(S, ')'); }
        comep(S, "uniform"); int pr = precision(S), hay; struct sl_ty t = tipo(S, &hay); if (!hay || t.b == SB_VOID || tiene_sam(P, t)) { falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); return; } t.prec = (uint8_t)pr;
        do { struct idn *c = nombre_nuevo(S); struct sl_ty y = lista(S, t); if (S->mal) return; if (st.nc >= 256) { falla(S, lin, nom->s, "too many members"); return; } ids[st.nc] = c; fila[st.nc] = fi; memcpy(st.c[st.nc].nom, c->s, c->n < SL_NOM - 1 ? c->n : SL_NOM - 1); st.c[st.nc].t = y; st.c[st.nc].off = st.tam; st.tam += sl_tam(P, y); st.nc++; } while (come(S, ',')); pide(S, ';');
    }
    if (S->mal) return; struct idn *inst = 0; int n = 0; if (!esop(S, ';')) { inst = nombre_nuevo(S); struct sl_ty a = lista(S, TY(SB_FLOAT, 1, 1)); n = a.n; } pide(S, ';'); if (S->mal) return;
    void *v = kmalloc(sizeof *st.c * (size_t)st.nc); if (!v) { S->mal = 2; return; } memcpy(v, st.c, sizeof *st.c * (size_t)st.nc); st.c = v; const int is = P->nst; mete_st(S, &st); simbolo(S, nom);
    int nb = n ? n : 1, base = P->tuni, off = 0; if (P->tuni + st.tam * nb > 60000) { falla(S, lin, nom->s, "uniform block too large"); return; }
    struct sl_bloque *b = (struct sl_bloque *)kmalloc(sizeof *b * (size_t)(P->nbl + 1)); struct sl_miembro *m = (struct sl_miembro *)kmalloc(sizeof *m * (size_t)(P->nmb + st.nc)); if (!b || !m) { S->mal = 2; return; }
    if (P->bl) { memcpy(b, P->bl, sizeof *b * (size_t)P->nbl); kfree(P->bl); } if (P->mb) { memcpy(m, P->mb, sizeof *m * (size_t)P->nmb); kfree(P->mb); } P->bl = b; P->mb = m; b += P->nbl; memset(b, 0, sizeof *b);
    memcpy(b->nom, st.nom, sizeof b->nom); if (inst) memcpy(b->inst, inst->s, inst->n < 63 ? inst->n : 63); b->n = n; b->m0 = P->nmb; b->nm = st.nc; b->bind = -1;
    for (int i = 0; i < st.nc; i++) { m = &P->mb[P->nmb++]; memset(m, 0, sizeof *m); memcpy(m->nom, st.c[i].nom, SL_NOM); m->t = st.c[i].t; int s, a = al140(P, m->t, &s, fila[i]); off = redondea(off, a); m->off = off; m->slot = base + st.c[i].off; m->fila = fila[i]; off += s; }
    b->tam = off; P->tuni += st.tam * nb; const int ib = P->nbl++;
    if (inst) { struct sl_ty y = TY(SB_STRUCT, 1, 1); y.s = (int16_t)is; y.n = n; struct va *w = variable(S, inst, y, Q_UNI, lin); w->slot = base; w->bloque = ib; }
    else for (int i = 0; i < st.nc; i++) { struct va *w = variable(S, ids[i], st.c[i].t, Q_UNI, lin); w->slot = base + st.c[i].off; w->bloque = ib; }
}
static void layout(struct sl *S, struct cali *q)
{
    pide(S, '('); do { struct tk *t = tk(S); av(S); int64_t v = 0; if (come(S, '=')) { struct gn *e = binario(S, 0); if (!cent(e, &v) || v < 0) falla(S, t->lin, t->id->s, "invalid layout value"); if (!strcmp(t->id->s, "location")) q->loc = (int)v; else falla(S, t->lin, t->id->s, "invalid layout qualifier"); } else if (!strcmp(t->id->s, "std140") || !strcmp(t->id->s, "shared") || !strcmp(t->id->s, "packed")) q->std140 = 1; else if (!strcmp(t->id->s, "row_major")) q->fila = 1; else if (!strcmp(t->id->s, "column_major")) q->fila = 0; else falla(S, t->lin, t->id->s, "invalid layout qualifier"); } while (come(S, ',') && !S->mal); pide(S, ')'); q->lay = 1;
}
static void calificadores(struct sl *S, struct cali *q)
{
    memset(q, 0, sizeof *q); q->loc = -1; q->bind = -1; int nuevo = S->ver >= 300, hay = 0;
    for (; !S->mal; ) {
        struct tk *t = tk(S); int c = -1; const char *w = t->t == T_ID ? t->id->s : "";
        if (nuevo && comep(S, "layout")) { layout(S, q); continue; }
        if (comep(S, "invariant")) { q->inv = 1; continue; } if (nuevo && comep(S, "centroid")) continue; if (nuevo && comep(S, "smooth")) continue; if (nuevo && comep(S, "flat")) { q->plano = 1; continue; }
        int p = precision(S); if (p) { q->prec = p; continue; }
        if (!strcmp(w, "const")) c = Q_CONST; else if (!strcmp(w, "uniform")) c = Q_UNI; else if (!nuevo && !strcmp(w, "attribute") && !S->P->frag) c = Q_ENT; else if (!nuevo && !strcmp(w, "varying")) c = S->P->frag ? Q_ENT : Q_SAL; else if (nuevo && !strcmp(w, "in")) c = Q_ENT; else if (nuevo && !strcmp(w, "out")) c = Q_SAL; else break;
        if (hay) falla(S, t->lin, w, "multiple storage qualifiers"); else if (S->prof && c != Q_CONST) falla(S, t->lin, w, "only allowed at global scope"); hay = 1; q->cal = c; av(S);
    }
}
static int es_tipo(struct sl *S) { struct tk *t = tk(S); if (t->t != T_ID) return 0; if (ty_de(S, t->id->s).b != 255) return S->tok.v[S->tp + 1].v != '(' && !(S->ver >= 300 && S->tok.v[S->tp + 1].v == '[' && S->tok.v[S->tp + 2].t != T_ID && ({ int k = S->tp + 1, p = 0; for (; k < S->tok.n; k++) { if (S->tok.v[k].v == '[') p++; if (S->tok.v[k].v == ']' && !--p) break; } k + 1 < S->tok.n && S->tok.v[k + 1].v == '('; })); if (t->id->sim && t->id->sim->st >= 0) return S->tok.v[S->tp + 1].v != '('; const char *s = t->id->s; if (S->ver < 300 && (!strcmp(s, "layout") || !strcmp(s, "flat"))) return 0; return !strcmp(s, "const") || !strcmp(s, "lowp") || !strcmp(s, "mediump") || !strcmp(s, "highp") || !strcmp(s, "struct") || !strcmp(s, "uniform") || !strcmp(s, "varying") || !strcmp(s, "attribute") || !strcmp(s, "in") || !strcmp(s, "out") || !strcmp(s, "invariant") || !strcmp(s, "flat") || !strcmp(s, "layout"); }
static void prec_decl(struct sl *S) { int l = tk(S)->lin, p = precision(S), h; struct sl_ty t = tipo(S, &h); if (!p || !h || !(t.b == SB_FLOAT || t.b == SB_INT || t.b >= SB_SAM) || t.c * t.r != 1 || t.n) falla(S, l, "precision", "illegal type argument for default precision qualifier"); if (t.b == SB_FLOAT) S->pfloat = (uint8_t)p; pide(S, ';'); }
static struct gn *sentencia(struct sl *S, int ambito);
static struct gn *cond_bool(struct sl *S, struct gn *e) { usa(e); if (!S->mal && (e->t.b != SB_BOOL || e->t.c * e->t.r != 1 || e->t.n)) falla(S, e->lin, "", "boolean expression expected"); return e; }
static struct gn *condicion(struct sl *S)                          /* de while y for: puede declarar */
{
    if (es_tipo(S)) { struct cali q; calificadores(S, &q); int h, lin; struct sl_ty t = tipo(S, &h); lin = tk(S)->lin; struct idn *id = nombre_nuevo(S); pide(S, '='); struct gn *e = asig(S); if (S->mal) return e; if (!ty_ig(t, e->t)) falla(S, lin, "=", "cannot convert"); struct va *v = variable(S, id, t, Q_LOCAL, lin); struct gn *n = decl_ini(S, v, e), *r = nn(S, N_VAR, t, lin), *c = nn(S, N_COMA, t, lin); r->v = v; c->a = n; c->b = r; return cond_bool(S, c); }
    return cond_bool(S, expr(S));
}
static struct gn *bloque(struct sl *S, int ambito)
{
    struct gn *b = nn(S, N_BLOQUE, TY(SB_VOID, 1, 1), tk(S)->lin), **f = &b->a; pide(S, '{'); if (ambito) abre(S); while (!come(S, '}') && !S->mal) cola(&f, sentencia(S, 1)); if (ambito) cierra(S); return b;
}
static struct gn *sentencia(struct sl *S, int ambito)
{
    int lin = tk(S)->lin; struct sl_ty vo = TY(SB_VOID, 1, 1); struct gn *n; if (S->mal) return 0;
    if (++S->nmas > 1000) { falla(S, lin, "", "statement nesting too deep"); return 0; }
    struct gn *r = 0;
    if (esop(S, '{')) r = bloque(S, ambito);
    else if (come(S, ';')) r = 0;
    else if (comep(S, "if")) { n = nn(S, N_IF, vo, lin); pide(S, '('); n->a = cond_bool(S, expr(S)); pide(S, ')'); abre(S); n->b = sentencia(S, 0); cierra(S); if (comep(S, "else")) { abre(S); n->c = sentencia(S, 0); cierra(S); } r = n; }
    else if (comep(S, "for")) {
        n = nn(S, N_FOR, vo, lin); pide(S, '('); abre(S); if (!come(S, ';')) n->a = sentencia(S, 1); if (!esop(S, ';')) n->b = condicion(S); pide(S, ';'); if (!esop(S, ')')) { n->c = expr(S); usa(n->c); } pide(S, ')'); S->bucle++; int se = S->selec; S->selec = 0; n->d = sentencia(S, 0); S->selec = se; S->bucle--; cierra(S); r = n;
    }
    else if (comep(S, "while")) { n = nn(S, N_FOR, vo, lin); pide(S, '('); abre(S); n->b = condicion(S); pide(S, ')'); S->bucle++; int se = S->selec; S->selec = 0; n->d = sentencia(S, 0); S->selec = se; S->bucle--; cierra(S); r = n; }
    else if (comep(S, "do")) { n = nn(S, N_DO, vo, lin); S->bucle++; int se = S->selec; S->selec = 0; abre(S); n->d = sentencia(S, 0); cierra(S); S->selec = se; S->bucle--; if (!comep(S, "while")) falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); pide(S, '('); n->b = cond_bool(S, expr(S)); pide(S, ')'); pide(S, ';'); r = n; }
    else if (S->ver >= 300 && comep(S, "switch")) {
        n = nn(S, N_SWITCH, vo, lin); pide(S, '('); n->a = expr(S); usa(n->a); if (!ENT(n->a->t.b) || n->a->t.r != 1 || n->a->t.n) falla(S, lin, "switch", "init-expression in a switch statement must be a scalar integer"); pide(S, ')'); S->selec++; n->b = bloque(S, 1); S->selec--; r = n;
    }
    else if (S->ver >= 300 && S->selec && (espal(S, "case") || espal(S, "default"))) { n = nn(S, N_CASE, vo, lin); if (comep(S, "case")) { n->a = expr(S); int64_t v = 0; if (!cent(n->a, &v)) falla(S, lin, "case", "case label must be constant"); n->u = (uint32_t)v; } else { av(S); n->k = 1; } pide(S, ':'); r = n; }
    else if (comep(S, "return")) { n = nn(S, N_RET, vo, lin); if (!esop(S, ';')) { n->a = expr(S); usa(n->a); } if (!S->mal && (n->a ? !ty_ig(n->a->t, S->fact->t) || S->fact->t.b == SB_VOID : S->fact->t.b != SB_VOID)) falla(S, lin, "return", n->a ? "function return is not matching type" : "non-void function must return a value"); S->fact->corr = 1; pide(S, ';'); r = n; }
    else if (comep(S, "break")) { if (!S->bucle && !S->selec) falla(S, lin, "break", "break statement only allowed in loops and switch statements"); r = nn(S, N_BRK, vo, lin); pide(S, ';'); }
    else if (comep(S, "continue")) { if (!S->bucle) falla(S, lin, "continue", "continue statement only allowed in loops"); r = nn(S, N_CONT, vo, lin); pide(S, ';'); }
    else if (comep(S, "discard")) { if (!S->P->frag) falla(S, lin, "discard", "discard supported in fragment shaders only"); r = nn(S, N_DISC, vo, lin); pide(S, ';'); }
    else if (comep(S, "precision")) prec_decl(S);
    else if (es_tipo(S)) { struct cali q; calificadores(S, &q); int h; struct sl_ty t = tipo(S, &h); if (!h) falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); if (!S->mal) r = declaradores(S, &q, t); }
    else { n = nn(S, N_EXPR, vo, lin); n->a = expr(S); pide(S, ';'); r = n; }
    S->nmas--; return r;
}
static void funcion(struct sl *S, struct cali *q, struct sl_ty t)
{
    struct tk *nt = tk(S); struct idn *id = nombre_nuevo(S); int lin = nt->lin; pide(S, '('); if (S->mal) return; if (q->cal != Q_LOCAL) falla(S, lin, id->s, "no qualifiers allowed for function return");
    struct fn *f = (struct fn *)al(S, sizeof *f); f->id = id; f->t = t; f->t.prec = 0; abre(S); struct sim *antes = S->amb;
    if (tiene_sam(S->P, t)) falla(S, lin, id->s, "samplers can't be function return values"); if (t.n && S->ver < 300) falla(S, lin, id->s, "arrays can't be returned"); sin_prec(S, t, q->prec, lin);
    struct idn *noms[32]; int l2[32];
    if (espal(S, "void") && S->tok.v[S->tp + 1].v == ')') { av(S); av(S); }
    else if (!come(S, ')')) for (;;) {
        int dir = 1, c = 0, pr = 0; for (;;) { if (comep(S, "const")) c = 1; else if (comep(S, "in")) dir = 1; else if (comep(S, "out")) dir = 2; else if (comep(S, "inout")) dir = 3; else { int p = precision(S); if (!p) break; pr = p; } }
        int h; struct sl_ty y = tipo(S, &h); if (!h || y.b == SB_VOID) { falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); return; } if (f->np >= 32) { falla(S, lin, id->s, "too many parameters"); return; }
        l2[f->np] = tk(S)->lin; noms[f->np] = 0; if (tk(S)->t == T_ID) noms[f->np] = nombre_nuevo(S); y = lista(S, y); y.prec = 0; if (S->mal) return; if (y.n < 0) falla(S, lin, "", "array size required"); if (dir != 1 && tiene_sam(S->P, y)) falla(S, lin, "", "samplers cannot be output parameters"); if (c && dir != 1) falla(S, lin, "", "qualifier not allowed on function parameter"); sin_prec(S, y, pr, lin);
        struct va *v = noms[f->np] ? variable(S, noms[f->np], y, Q_PARAM, l2[f->np]) : (struct va *)al(S, sizeof *v); v->t = y; v->cal = Q_PARAM; v->dir = (uint8_t)dir; v->solo = (uint8_t)c; v->tam = sl_tam(S->P, y); v->bloque = v->slot = v->idx = v->dm = -1; f->p[f->np++] = v; if (come(S, ')')) break; pide(S, ','); if (S->mal) return;
    }
    (void)antes; struct fn *y = 0;
    { struct sim *s = id->sim; while (s && s->prof > 0) s = s->tapa; if (s && !s->f) { falla(S, lin, id->s, "redefinition"); return; }
      if (S->ver >= 300 && bi_existe(S, id->s)) { falla(S, lin, id->s, "Name of a built-in function cannot be redeclared as function"); return; }
      for (struct fn *k = s ? s->f : 0; k; k = k->sig) { int ig = k->np == f->np; for (int i = 0; ig && i < f->np; i++) ig = ty_ig(k->p[i]->t, f->p[i]->t); if (ig) y = k; }
      if (y && (!ty_ig(y->t, f->t))) { falla(S, lin, id->s, "overloaded functions must have the same return type"); return; }
      if (y) for (int i = 0; i < f->np; i++) if (y->p[i]->dir != f->p[i]->dir) { falla(S, lin, id->s, "overloaded functions must have the same parameter qualifiers"); return; }
      if (!y) { if (!s) { int p = S->prof; struct sim *a = S->amb; /* en el ambito global */ struct sim *n = (struct sim *)al(S, sizeof *n); n->id = id; n->prof = 0; n->st = -1; n->tapa = 0; struct sim **c = &S->amb; while (*c && (*c)->prof > 0) c = &(*c)->ant; n->ant = *c; *c = n; struct sim *u = id->sim; if (!u) id->sim = n; else { while (u->tapa) u = u->tapa; u->tapa = n; } s = n; (void)p; (void)a; } f->sig = s->f; s->f = f; y = f; } }
    if (come(S, ';')) { cierra(S); return; }
    if (y->def) { falla(S, lin, id->s, "function already has a body"); return; }
    if (y != f) memcpy(y->p, f->p, sizeof f->p);
    y->def = 1; S->fact = y; y->corr = 0; y->cpo = bloque(S, 0); cierra(S); if (S->mal) return;
    if (t.b != SB_VOID && !y->corr) falla(S, lin, id->s, "function does not return a value");
    if (!strcmp(id->s, "main")) { if (t.b != SB_VOID || f->np) falla(S, lin, "main", "main function cannot have parameters or a return type"); S->main = y; }
}
static struct va *propia(struct sl *S, const char *n, struct sl_ty t, int cal, int esp) { struct va *v = variable(S, idde(S, n, (uint32_t)strlen(n)), t, cal, 0); v->esp = esp; return v; }
enum { ES_POS = 100, ES_TAM, ES_COLOR, ES_DATA, ES_PROF, ES_FC = 200, ES_FR, ES_PC, ES_VI, ES_II };
static void cte_propia(struct sl *S, const char *n, int v) { struct va *a = propia(S, n, TY(SB_INT, 1, 1), Q_CONST, 0); a->ini = ncte(S, SB_INT, (uint32_t)v, 0); }
static void propias(struct sl *S)
{
    int f = S->P->frag, n3 = S->ver >= 300; struct sl_ty v4 = TY(SB_FLOAT, 1, 4), f1 = TY(SB_FLOAT, 1, 1), i1 = TY(SB_INT, 1, 1);
    cte_propia(S, "gl_MaxVertexAttribs", 16); cte_propia(S, "gl_MaxVertexUniformVectors", 1024); if (n3) { cte_propia(S, "gl_MaxVertexOutputVectors", 16); cte_propia(S, "gl_MaxFragmentInputVectors", 15); cte_propia(S, "gl_MinProgramTexelOffset", -8); cte_propia(S, "gl_MaxProgramTexelOffset", 7); } else cte_propia(S, "gl_MaxVaryingVectors", 15);
    cte_propia(S, "gl_MaxVertexTextureImageUnits", 16); cte_propia(S, "gl_MaxCombinedTextureImageUnits", 32); cte_propia(S, "gl_MaxTextureImageUnits", 16); cte_propia(S, "gl_MaxFragmentUniformVectors", 1024); cte_propia(S, "gl_MaxDrawBuffers", n3 || (S->disp & SLX_DBUF) ? 8 : 1);
    if (!f) { propia(S, "gl_Position", v4, Q_ESP, ES_POS); propia(S, "gl_PointSize", f1, Q_ESP, ES_TAM); if (n3) { propia(S, "gl_VertexID", i1, Q_ENT, ES_VI); propia(S, "gl_InstanceID", i1, Q_ENT, ES_II); } }
    else {
        propia(S, "gl_FragCoord", v4, Q_ENT, ES_FC); propia(S, "gl_FrontFacing", TY(SB_BOOL, 1, 1), Q_ENT, ES_FR); propia(S, "gl_PointCoord", TY(SB_FLOAT, 1, 2), Q_ENT, ES_PC);
        if (!n3) { propia(S, "gl_FragColor", v4, Q_ESP, ES_COLOR); struct sl_ty d = v4; d.n = S->ext & SLX_DBUF ? 8 : 1; propia(S, "gl_FragData", d, Q_ESP, ES_DATA); if (S->ext & SLX_FDEPTH) propia(S, "gl_FragDepthEXT", f1, Q_ESP, ES_PROF); } else propia(S, "gl_FragDepth", f1, Q_ESP, ES_PROF);
    }
    struct sl_st st; memset(&st, 0, sizeof st); memcpy(st.nom, "gl_DepthRangeParameters", 24); st.nc = 3; st.tam = 3; st.c = kmalloc(sizeof *st.c * 3); if (!st.c) { S->mal = 2; return; } memset(st.c, 0, sizeof *st.c * 3); static const char *const N3[3] = { "near", "far", "diff" }; for (int i = 0; i < 3; i++) { memcpy(st.c[i].nom, N3[i], strlen(N3[i])); st.c[i].t = f1; st.c[i].off = i; } mete_st(S, &st);
    struct sl_ty y = TY(SB_STRUCT, 1, 1); y.s = 0; struct va *v = propia(S, "gl_DepthRange", y, Q_UNI, 0); struct sl_var *g = mete_var(S, &S->P->uni, &S->P->nuni); memcpy(g->nom, "gl_DepthRange", 14); g->t = y; g->tam = 3; g->slot = v->slot = 0; v->idx = 0; S->P->tuni = 3;
}
static struct gn *analiza(struct sl *S)                                  /* devuelve las declaraciones globales con valor */
{
    struct gn *pri = 0, **fc = &pri; propias(S); S->pfloat = S->P->frag ? 0 : 3;
    while (tk(S)->t != T_FIN && !S->mal) {
        if (come(S, ';')) continue; if (comep(S, "precision")) { prec_decl(S); continue; }
        struct cali q; int lin = tk(S)->lin; calificadores(S, &q); if (S->mal) break;
        if (q.inv && tk(S)->t == T_ID && S->tok.v[S->tp + 1].v == ';' && q.cal == Q_LOCAL) { if (!tk(S)->id->sim) falla(S, lin, tk(S)->id->s, "undeclared identifier declared as invariant"); av(S); pide(S, ';'); continue; }
        if (S->ver >= 300 && (q.cal == Q_UNI || q.cal == Q_LOCAL) && esop(S, ';') && q.lay) { av(S); continue; }
        if (S->ver >= 300 && q.cal == Q_UNI && tk(S)->t == T_ID && S->tok.v[S->tp + 1].v == '{') { bloque_un(S, &q, lin); continue; }
        int h; struct sl_ty t = tipo(S, &h); if (!h) { falla(S, tk(S)->lin, tk(S)->id->s, "syntax error"); break; } if (S->mal) break;
        if (tk(S)->t == T_ID && S->tok.v[S->tp + 1].t == T_OP && S->tok.v[S->tp + 1].v == '(') { funcion(S, &q, t); continue; }
        struct gn *d = declaradores(S, &q, t); if (d) cola(&fc, d);
    }
    if (!S->mal && !S->main) falla(S, tk(S)->lin, "", "Missing main()");
    return pri;
}
