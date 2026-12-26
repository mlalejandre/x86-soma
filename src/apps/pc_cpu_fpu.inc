/* SOMA_1212_PC_X87: las instrucciones D8-DF y WAIT (lo incluye pc_cpu.c). Las cuentas, en pc_fpu.c. Como en el resto del procesador, primero se lee la memoria,
 * despues se calcula, se escribe en memoria y lo ultimo se cambia el estado: si falta una pagina, la instruccion no ha empezado. */
#define F (&c->fpu)
#define FREG(i) ((F->top + (i)) & 7)
#define FVACIO(i) (!(F->hay >> FREG(i) & 1))
static void f_pon(struct pcc *c, uint32_t i, struct f80 v) { uint32_t k = FREG(i); F->r[k] = v; F->hay |= (uint8_t)(1u << k); }
static void f_quita(struct pcc *c) { F->hay &= (uint8_t)~(1u << F->top); F->top = (F->top + 1) & 7; }
static uint16_t f_sw(const struct pcc *c) { return (uint16_t)((c->fpu.sw & ~0x3800) | c->fpu.top << 11); }
/* tras cada una: C1 (y los que diga cambia) y las excepciones; si alguna no esta tapada, se avisa */
static void f_acaba(struct pcc *c, uint16_t ex, uint16_t cambia)
{
    F->sw = (uint16_t)((F->sw & ~(cambia | FX_C1)) | ex);
    if (F->sw & ~F->cw & 0x3F) { if (!(F->sw & FX_ES) && !(c->cr0 & 0x20)) { c->ferr = 1; c->pide_salir = 1; } F->sw |= FX_ES | 0x8000; }      /* sin CR0.NE, por la IRQ 13, como en el AT */
}
static void f_mira(struct pcc *c) { uint16_t v = F->sw & (uint16_t)~(FX_ES | 0x8000); if (v & ~F->cw & 0x3F) v |= FX_ES | 0x8000; F->sw = v; }
static void f_inicia(struct pcc *c) { F->cw = 0x37F; F->sw = 0; F->top = 0; F->hay = 0; F->ip = F->dp = 0; F->cs = F->ds = F->op = 0; }
/* la pila no tenia lo que se pide (o no cabe mas: llena): el resultado, si esta tapado, es el NaN de siempre */
static int f_pila(struct pcc *c, struct fx *x, int llena, struct f80 *r) { x->ex |= FX_IE | FX_SF | (llena ? FX_C1 : 0); r->m = 0xC000000000000000ull; r->se = 0xFFFF; return F->cw & 1; }
static void f_mete(struct pcc *c, struct fx *x, struct f80 v)
{
    if (!FVACIO(7) && !f_pila(c, x, 1, &v)) return;
    F->top = (F->top - 1) & 7; f_pon(c, 0, v);
}
static uint16_t f_etiquetas(const struct pcc *c)
{
    uint32_t t = 0; for (uint32_t i = 0; i < 8; i++) { int k = fx_clase(c->fpu.r[i]); t |= (uint32_t)(!(c->fpu.hay >> i & 1) ? 3 : k == 2 ? 0 : k == 4 ? 1 : 2) << (2 * i); }
    return (uint16_t)t;
}
/* la memoria del coprocesador va en trozos de 2 o 4; antes de escribir se mira que se pueda en el primero y en el ultimo */
#define FA(k) (c->a32 ? a + (k) : (a + (k)) & 0xFFFFu)
static uint64_t f_l64(struct pcc *c, uint32_t a) { uint32_t l = lee(c, c->eas, a, 4); return l | (uint64_t)lee(c, c->eas, FA(4), 4) << 32; }
static void f_cabe(struct pcc *c, uint32_t a, uint32_t n) { (void)leem(c, c->eas, a, 1); (void)leem(c, c->eas, FA(n - 1), 1); }
static void f_e64(struct pcc *c, uint32_t a, uint64_t v) { f_cabe(c, a, 8); esc(c, c->eas, a, (uint32_t)v, 4); esc(c, c->eas, FA(4), (uint32_t)(v >> 32), 4); }
static struct f80 f_l80(struct pcc *c, uint32_t a) { struct f80 r; r.m = f_l64(c, a); r.se = (uint16_t)lee(c, c->eas, FA(8), 2); return r; }
static void f_e80(struct pcc *c, uint32_t a, struct f80 v) { f_cabe(c, a, 10); esc(c, c->eas, a, (uint32_t)v.m, 4); esc(c, c->eas, FA(4), (uint32_t)(v.m >> 32), 4); esc(c, c->eas, FA(8), v.se, 2); }
static uint32_t f_guarda_ent(struct pcc *c, uint32_t a, int n)          /* FNSTENV; cuanto ocupa */
{
    uint32_t v[7] = { F->cw, f_sw(c), f_etiquetas(c), F->ip, F->cs, F->dp, F->ds }, b = (uint32_t)n;
    if (!PM(c)) { uint32_t i = (F->cs << 4) + F->ip, d = (F->ds << 4) + F->dp; v[3] = i & 0xFFFF; v[4] = (i >> 16 & 15) << 12 | F->op; v[5] = d & 0xFFFF; v[6] = (d >> 16 & 15) << 12; }
    else if (n == 4) v[4] |= (uint32_t)F->op << 16;
    if (n == 4) for (uint32_t i = 0; i < 7; i++) if (i != 3 && i != 5 && !(i == 4 && PM(c))) v[i] |= 0xFFFF0000u * (i < 3 || i == 6);
    for (uint32_t i = 0; i < 7; i++) esc(c, c->eas, FA(i * b), v[i], n);
    return 7 * b;
}
static uint32_t f_carga_ent(struct pcc *c, uint32_t a, int n)
{
    uint32_t v[7], b = (uint32_t)n; for (uint32_t i = 0; i < 7; i++) v[i] = lee(c, c->eas, FA(i * b), n);
    (void)lee(c, c->eas, FA(7 * b - 1), 1);
    F->cw = (uint16_t)(v[0] & 0x1F7F) | 0x40; F->sw = (uint16_t)v[1]; F->top = v[1] >> 11 & 7; F->hay = 0;
    for (uint32_t i = 0; i < 8; i++) if ((v[2] >> (2 * i) & 3) != 3) F->hay |= (uint8_t)(1u << i);
    if (PM(c)) { F->ip = v[3]; F->cs = (uint16_t)v[4]; F->dp = v[5]; F->ds = (uint16_t)v[6]; F->op = n == 4 ? v[4] >> 16 & 0x7FF : 0; }
    else { F->op = v[4] & 0x7FF; F->cs = F->ds = 0; F->ip = (v[3] & 0xFFFF) | (v[4] >> 12 & 15) << 16; F->dp = (v[5] & 0xFFFF) | (v[6] >> 12 & 15) << 16; }
    f_mira(c); return 7 * b;
}
/* las cuatro reglas y las comparaciones: k como en D8 */
static int f_cuenta(struct fx *x, uint32_t k, struct f80 a, struct f80 b, struct f80 *r)
{
    switch (k) {
    case 0: return fx_suma(x, a, b, 0, r);
    case 1: return fx_mul(x, a, b, r);
    case 4: return fx_suma(x, a, b, 1, r);
    case 5: return fx_suma(x, b, a, 1, r);
    case 6: return fx_div(x, a, b, r);
    default: return fx_div(x, b, a, r);
    }
}
#define CCC (FX_C0 | FX_C2 | FX_C3)
/* ST(0) con v (o con ST(i), si vacio lo dice); k: 2 compara, 3 compara y saca */
static void f_st0(struct pcc *c, struct fx *x, uint32_t k, struct f80 v, int vacio, int den, int callado, int saca)
{
    struct f80 r; int falta_ = vacio || FVACIO(0), cl = fx_clase(F->r[FREG(0)]);
    /* v era un desnormal de 32 o 64 bits: avisa, salvo que mande otra cosa (un NaN, dividir entre cero) */
    if (den && !falta_ && cl != 0 && cl != 1 && !(k == 7 && cl == 4)) { x->ex |= FX_DE; if (!(F->cw & FX_DE) && k != 2 && k != 3) { f_acaba(c, x->ex, 0); return; } }
    if (k == 2 || k == 3) {
        int si = 1; if (falta_) { si = f_pila(c, x, 0, &r); x->ex |= CCC; } else { uint16_t e = 0; fx_compara(x, F->r[FREG(0)], v, callado); e = x->ex; si = !(e & ~F->cw & 3); }
        f_acaba(c, x->ex, CCC); if (si) for (int i = 0; i < saca; i++) f_quita(c);
        return;
    }
    if (falta_ ? f_pila(c, x, 0, &r) : f_cuenta(x, k, F->r[FREG(0)], v, &r)) f_pon(c, 0, r);
    f_acaba(c, x->ex, 0);
}
static NOINL void fpu(struct pcc *c, uint32_t op, int n)
{
    if (c->cr0 & 12) falta(c, PCX_NM, 0);
    uint32_t m = f8(c), g = m >> 3 & 7, i = m & 7, a = 0, k = (op & 7) << 8 | m; struct f80 r = { 0, 0 }, q; struct fx x = { F->cw, 0 };
    if (m < 0xC0) a = ea(c, m);
    int control = (op == 0xD9 && m < 0xC0 && g >= 4) || (op == 0xDD && m < 0xC0 && (g == 4 || g >= 6)) || (op == 0xDB && m >= 0xE0 && m < 0xE8) || (op == 0xDF && m == 0xE0);
    if (!control || (m < 0xC0 && (g == 4 || (op == 0xD9 && g == 5)))) {       /* las que esperan: si habia un error sin atender, ahora */
        if ((F->sw & FX_ES) && (c->cr0 & 0x20)) falta(c, PCX_MF, 0);
    }
#define ACABA(cambia) do { f_acaba(c, x.ex, cambia); goto fin; } while (0)
    if (m < 0xC0) {
        int64_t v; uint32_t w; uint64_t d; int den = 0, saca = g == 3 || g == 7, vac;
        switch (op) {
        case 0xD8: case 0xDC: case 0xDA: case 0xDE:                      /* ST(0) con memoria: real de 32, de 64, entero de 32, de 16 */
            if (op == 0xD8) r = fx_crudo32(lee(c, c->eas, a, 4), &den); else if (op == 0xDC) r = fx_crudo64(f_l64(c, a), &den);
            else r = fx_deint(op == 0xDA ? (int32_t)lee(c, c->eas, a, 4) : (int16_t)lee(c, c->eas, a, 2));
            f_st0(c, &x, g, r, 0, den, 0, g == 3); goto fin;
        case 0xD9: switch (g) {
            case 0: q = fx_crudo32(lee(c, c->eas, a, 4), &den); if (!FVACIO(7)) { f_mete(c, &x, r); ACABA(0); } if (fx_carga(&x, q, den, &r)) f_mete(c, &x, r); ACABA(0);
            case 2: case 3: vac = FVACIO(0); w = 0xFFC00000u; if (vac ? f_pila(c, &x, 0, &q) : fx_a32(&x, F->r[FREG(0)], &w)) { esc(c, c->eas, a, w, 4); if (saca) f_quita(c); } ACABA(0);
            case 4: (void)f_carga_ent(c, a, n); return;
            case 5: F->cw = (uint16_t)((lee(c, c->eas, a, 2) & 0x1F7F) | 0x40); f_mira(c); return;
            case 6: (void)leem(c, c->eas, FA(7 * (uint32_t)n - 1), 1); (void)f_guarda_ent(c, a, n); F->cw |= 0x3F; f_mira(c); return;
            case 7: esc(c, c->eas, a, F->cw, 2); return;
            default: ilegal(c);
            }
        case 0xDB: case 0xDF: case 0xDD: {
            int b = op == 0xDB ? 32 : 16;
            if (op == 0xDD) {
                if (g == 0) { q = fx_crudo64(f_l64(c, a), &den); if (!FVACIO(7)) { f_mete(c, &x, r); ACABA(0); } if (fx_carga(&x, q, den, &r)) f_mete(c, &x, r); ACABA(0); }
                if (g == 2 || g == 3) { vac = FVACIO(0); d = 0xFFF8000000000000ull; if (vac ? f_pila(c, &x, 0, &q) : fx_a64(&x, F->r[FREG(0)], &d)) { f_e64(c, a, d); if (saca) f_quita(c); } ACABA(0); }
                if (g == 7) { esc(c, c->eas, a, f_sw(c), 2); return; }
                if (g == 6) { (void)leem(c, c->eas, a, 1); (void)leem(c, c->eas, FA(7 * (uint32_t)n + 79), 1); uint32_t o = f_guarda_ent(c, a, n); for (uint32_t j = 0; j < 8; j++) f_e80(c, FA(o + j * 10), F->r[FREG(j)]); f_inicia(c); return; }
                if (g == 4) { struct f80 t[8]; uint32_t o = 7 * (uint32_t)n; for (uint32_t j = 0; j < 8; j++) t[j] = f_l80(c, FA(o + j * 10)); (void)f_carga_ent(c, a, n); for (uint32_t j = 0; j < 8; j++) F->r[FREG(j)] = t[j]; return; }
                ilegal(c);
            }
            if (g == 0) { v = b == 32 ? (int32_t)lee(c, c->eas, a, 4) : (int16_t)lee(c, c->eas, a, 2); f_mete(c, &x, fx_deint(v)); ACABA(0); }
            if (g == 2 || g == 3 || (op == 0xDF && g == 7)) {
                if (g == 7) b = 64;
                vac = FVACIO(0); v = b == 64 ? INT64_MIN : -(1ll << (b - 1));
                if (vac ? f_pila(c, &x, 0, &q) : fx_aint(&x, F->r[FREG(0)], b, 0, &v)) { if (b == 64) f_e64(c, a, (uint64_t)v); else esc(c, c->eas, a, (uint32_t)v, b / 8); if (saca) f_quita(c); }
                ACABA(0);
            }
            if (op == 0xDB && g == 5) { r = f_l80(c, a); f_mete(c, &x, r); ACABA(0); }
            if (op == 0xDB && g == 7) { if (FVACIO(0) ? !f_pila(c, &x, 0, &r) : (r = F->r[FREG(0)], 0)) ACABA(0); f_e80(c, a, r); f_quita(c); ACABA(0); }
            if (op == 0xDF && g == 5) { f_mete(c, &x, fx_deint((int64_t)f_l64(c, a))); ACABA(0); }
            if (op == 0xDF && g == 4) { r = f_l80(c, a); uint8_t t[10]; for (int j = 0; j < 10; j++) t[j] = (uint8_t)(j < 8 ? r.m >> (8 * j) : (uint32_t)r.se >> (8 * (j - 8))); f_mete(c, &x, fx_debcd(t)); ACABA(0); }
            if (op == 0xDF && g == 6) {
                uint8_t t[10] = { 0, 0, 0, 0, 0, 0, 0, 0xC0, 0xFF, 0xFF }; if (FVACIO(0) ? !f_pila(c, &x, 0, &q) : !fx_abcd(&x, F->r[FREG(0)], t)) ACABA(0);
                r.m = 0; for (int j = 7; j >= 0; j--) r.m = r.m << 8 | t[j];
                r.se = (uint16_t)(t[8] | t[9] << 8); f_e80(c, a, r); f_quita(c); ACABA(0);
            }
            ilegal(c); }
        default: ilegal(c);
        }
    }
    /* ---- con registros */
    int v0 = FVACIO(0), vi = FVACIO(i); struct f80 s0 = F->r[FREG(0)], si = F->r[FREG(i)], r2 = { 0, 0 };
    switch (op) {
    case 0xD8: f_st0(c, &x, g, si, vi, 0, 0, g == 3); goto fin;
    case 0xDC: case 0xDE:
        if (g == 2 || g == 3) { if (op == 0xDE && g == 3 && i != 1) ilegal(c); f_st0(c, &x, 3, si, vi, 0, 0, op == 0xDE ? (g == 3 ? 2 : 1) : g == 3); goto fin; }
        if (v0 || vi ? f_pila(c, &x, 0, &r) : f_cuenta(&x, g, s0, si, &r)) { f_pon(c, i, r); if (op == 0xDE) f_quita(c); }
        ACABA(0);
    case 0xDA: if (m != 0xE9) ilegal(c); f_st0(c, &x, 3, F->r[FREG(1)], FVACIO(1), 0, 1, 2); goto fin;        /* FUCOMPP */
    case 0xDB: if (m == 0xE2) { F->sw &= 0x7F00; return; } if (m == 0xE3) { f_inicia(c); return; } if (m == 0xE0 || m == 0xE1 || m == 0xE4) return; ilegal(c);
    case 0xDF: if (m == 0xE0) { AX = f_sw(c); return; } if (g == 0) { F->hay &= (uint8_t)~(1u << FREG(i)); f_quita(c); ACABA(0); }
        if (g == 1) goto xch;
        if (g < 4) goto saca;
        ilegal(c);
    case 0xDD: switch (g) {
        case 0: F->hay &= (uint8_t)~(1u << FREG(i)); ACABA(0);
        case 1: goto xch;
        case 2: case 3: saca: if (v0 && !f_pila(c, &x, 0, &s0)) ACABA(0); f_pon(c, i, s0); if (g == 3 || op == 0xDF) f_quita(c); ACABA(0);
        case 4: case 5: f_st0(c, &x, 3, si, vi, 0, 1, g == 5); goto fin;
        default: ilegal(c);
        }
    default: break;
    }
    if (m < 0xC8) { if (vi) { if (f_pila(c, &x, 0, &si)) { F->top = (F->top - 1) & 7; f_pon(c, 0, si); } ACABA(0); } f_mete(c, &x, si); ACABA(0); }       /* FLD ST(i) */
    if (m < 0xD0) {
xch:    if (v0 || vi) { if (v0 && !f_pila(c, &x, 0, &s0)) ACABA(0); if (vi && !f_pila(c, &x, 0, &si)) ACABA(0); }
        f_pon(c, 0, si); f_pon(c, i, s0); if (!i) f_pon(c, 0, s0); ACABA(0);
    }
    if (m == 0xD0) goto fin;                                              /* FNOP */
    if (m >= 0xD8 && m < 0xE0) { if (!v0) f_pon(c, i, s0); f_quita(c); ACABA(0); }           /* FSTPNCE, que no avisa */
    if (m >= 0xE8 && m < 0xEF) { f_mete(c, &x, fx_const(&x, (int)(m - 0xE8))); ACABA(0); }
    if (m < 0xE0 || m == 0xE2 || m == 0xE3 || m == 0xE6 || m == 0xE7 || m == 0xEF) ilegal(c);
    if (m == 0xE5) { int cl = v0 ? 5 : fx_clase(s0); x.ex = (uint16_t)((cl & 1 ? FX_C0 : 0) | (cl & 2 ? FX_C2 : 0) | (cl & 4 ? FX_C3 : 0) | (s0.se & 0x8000 ? FX_C1 : 0)); ACABA(CCC); }
    if (m == 0xF6 || m == 0xF7) { F->top = (F->top + (m == 0xF6 ? 7 : 1)) & 7; ACABA(0); }
    if (m == 0xE4) { q.m = 0; q.se = 0; f_st0(c, &x, 2, q, 0, 0, 0, 0); goto fin; }
    if (v0) { int t = f_pila(c, &x, 0, &r); if (t) { if (m == 0xF1 || m == 0xF3 || m == 0xF9) f_quita(c); f_pon(c, 0, r); if (m == 0xF2 || m == 0xF4 || m == 0xFB) f_mete(c, &x, r); } ACABA(m == 0xF2 || m == 0xFB || m >= 0xFE || m == 0xF5 || m == 0xF8 ? FX_C2 : 0); }
    int v1 = FVACIO(1); struct f80 s1 = F->r[FREG(1)];
    if (v1 && (m == 0xF1 || m == 0xF3 || m == 0xF5 || m == 0xF8 || m == 0xF9 || m == 0xFD)) { if (f_pila(c, &x, 0, &r)) { if (m == 0xF1 || m == 0xF3 || m == 0xF9) f_quita(c); f_pon(c, 0, r); } ACABA(m == 0xF5 || m == 0xF8 ? FX_C2 : 0); }
    if (!FVACIO(7) && (m == 0xF2 || m == 0xF4 || m == 0xFB)) { if (f_pila(c, &x, 1, &r)) { f_pon(c, 0, r); F->top = (F->top - 1) & 7; f_pon(c, 0, r); } ACABA(m != 0xF4 ? FX_C2 : 0); }
    int si_ = 1; uint16_t cambia = 0;
    switch (m) {
    case 0xE0: s0.se ^= 0x8000; r = s0; break;
    case 0xE1: s0.se &= 0x7FFF; r = s0; break;
    case 0xF0: si_ = fx_2xm1(&x, s0, &r); break;
    case 0xF1: case 0xF9: if (fx_yl2x(&x, s0, s1, m == 0xF9, &r)) { f_quita(c); f_pon(c, 0, r); } ACABA(0);
    case 0xF2: if (fx_tan(&x, s0, &r)) { f_pon(c, 0, r); q.m = 1ull << 63; q.se = 16383; if (fx_clase(r) == 1) q = r; f_mete(c, &x, q); } ACABA(FX_C2);
    case 0xF3: if (fx_atan(&x, s1, s0, &r)) { f_quita(c); f_pon(c, 0, r); } ACABA(0);
    case 0xF4: if (fx_extrae(&x, s0, &r, &r2)) { f_pon(c, 0, r2); f_mete(c, &x, r); } ACABA(0);
    case 0xF5: case 0xF8: si_ = fx_resto(&x, s0, s1, m == 0xF5, &r); cambia = !si_ || (x.ex & 1) || fx_clase(r) == 1 ? FX_C2 : CCC; break;   /* si no hay cuenta, C0 y C3 se quedan */
    case 0xFA: si_ = fx_raiz(&x, s0, &r); break;
    case 0xFB: if (fx_seno(&x, s0, &r, &r2)) { f_pon(c, 0, r); f_mete(c, &x, r2); } ACABA(FX_C2);
    case 0xFC: si_ = fx_entero(&x, s0, &r); break;
    case 0xFD: si_ = fx_escala(&x, s0, s1, &r); break;
    case 0xFE: si_ = fx_seno(&x, s0, &r, 0); cambia = FX_C2; break;
    case 0xFF: si_ = fx_seno(&x, s0, 0, &r); cambia = FX_C2; break;
    default: ilegal(c);
    }
    if (si_) f_pon(c, 0, r);
    f_acaba(c, x.ex, cambia);
fin:
    F->ip = c->eip0; F->cs = c->s[PC_CS].sel; F->op = (uint16_t)k; if (m < 0xC0) { F->dp = a; F->ds = c->s[c->eas].sel; }
#undef ACABA
}
#undef F
