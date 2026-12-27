/* SOMA_1225_MAC_030: el coprocesador 68882 (MC68881UM). Las cuentas, en pc_fpu.c; aqui, los registros, los formatos y las banderas. Se incluye en mac_cpu.c. */
enum { FS_NAN = 1 << 24, FS_I = 1 << 25, FS_Z = 1 << 26, FS_N = 1 << 27, FE_BSUN = 0x8000, FE_SNAN = 0x4000, FE_OPERR = 0x2000, FE_OVFL = 0x1000, FE_UNFL = 0x800, FE_DZ = 0x400, FE_INEX2 = 0x200, FE_INEX1 = 0x100 };
#define U1 0x8000000000000000ull
INL int fnan(struct f80 a) { return (a.se & 0x7FFF) == 0x7FFF && a.m << 1; }
INL int finf(struct f80 a) { return (a.se & 0x7FFF) == 0x7FFF && !(a.m << 1); }
INL int fcero(struct f80 a) { return !a.m && (a.se & 0x7FFF) != 0x7FFF; }
static uint32_t cuantos(uint32_t v) { uint32_t n = 0; for (; v; v &= v - 1) n++; return n; }      /* bits a uno */
static struct f80 f_nan(void) { struct f80 r = { 0xFFFFFFFFFFFFFFFFull, 0x7FFF }; return r; }
static struct fx fx_cw(const struct mcpu *c, int preciso)        /* la palabra de control del x87 que corresponde a FPCR */
{
    static const uint8_t R[4] = { 0, 3, 1, 2 }, P[4] = { 3, 0, 2, 3 }; struct fx x = { (uint16_t)(0x7F | (uint32_t)(preciso ? 3 : P[c->fpcr >> 6 & 3]) << 8 | (uint32_t)R[c->fpcr >> 4 & 3] << 10), 0 }; return x;
}
static void f_cc(struct mcpu *c, struct f80 a) { uint32_t f = a.se >> 15 ? FS_N : 0; if (fnan(a)) f |= FS_NAN; else if (finf(a)) f |= FS_I; else if (fcero(a)) f |= FS_Z; c->fpsr = (c->fpsr & 0x00FFFFFFu) | f; }
static void f_ex(struct mcpu *c, uint32_t e)                     /* apunta las excepciones de esta operacion y las que se van juntando */
{
    c->fpsr = (c->fpsr & ~0xFF00u) | e; if (e & (FE_BSUN | FE_SNAN | FE_OPERR)) c->fpsr |= 0x80; if (e & FE_OVFL) c->fpsr |= 0x40; if ((e & FE_UNFL) && (e & FE_INEX2)) c->fpsr |= 0x20; if (e & FE_DZ) c->fpsr |= 0x10; if (e & (FE_INEX1 | FE_INEX2 | FE_OVFL)) c->fpsr |= 8;
    e &= c->fpcr; if (!e) return;
    c->fp_pend = e & FE_BSUN ? 48 : e & FE_SNAN ? 54 : e & FE_OPERR ? 52 : e & FE_OVFL ? 53 : e & FE_UNFL ? 51 : e & FE_DZ ? 50 : 49;
}
static uint32_t ex_de(const struct fx *x) { uint32_t e = 0; if (x->ex & FX_IE) e |= FE_OPERR; if (x->ex & FX_ZE) e |= FE_DZ; if (x->ex & FX_OE) e |= FE_OVFL; if (x->ex & FX_UE) e |= FE_UNFL; if (x->ex & FX_PE) e |= FE_INEX2; return e; }
static struct f80 f_de32(uint32_t v) { int d; return fx_crudo32(v, &d); }
static struct f80 f_de64(uint64_t v) { int d; return fx_crudo64(v, &d); }
static struct f80 f_lee_x(struct mcpu *c, uint32_t a) { struct f80 r; r.se = (uint16_t)l16(c, a); r.m = (uint64_t)l32(c, a + 4) << 32; r.m |= l32(c, a + 8); return r; }
static void f_esc_x(struct mcpu *c, uint32_t a, struct f80 v) { e32(c, a, (uint32_t)v.se << 16); e32(c, a + 4, (uint32_t)(v.m >> 32)); e32(c, a + 8, (uint32_t)v.m); }
static const uint64_t P10[20] = { 1ull, 10ull, 100ull, 1000ull, 10000ull, 100000ull, 1000000ull, 10000000ull, 100000000ull, 1000000000ull, 10000000000ull, 100000000000ull, 1000000000000ull, 10000000000000ull, 100000000000000ull, 1000000000000000ull, 10000000000000000ull, 100000000000000000ull, 1000000000000000000ull, 10000000000000000000ull };
static struct f80 diez(uint32_t n) { struct fx x = { 0x37F, 0 }; struct f80 r = { U1, 16383 }, b = { 0xA000000000000000ull, 16386 }; for (; n; n >>= 1) { if (n & 1) (void)fx_mul(&x, r, b, &r); (void)fx_mul(&x, b, b, &b); } return r; }
static struct f80 f_deP(struct mcpu *c, uint32_t w0, uint32_t w1, uint32_t w2)      /* decimal empaquetado: 17 cifras y exponente de tres */
{
    if ((w0 >> 16 & 0x7FFF) == 0x7FFF) { struct f80 r = { (uint64_t)w1 << 32 | w2, (uint16_t)(w0 >> 16) }; return r; }
    uint64_t m = w0 & 15, q = (uint64_t)w1 << 32 | w2; for (int i = 60; i >= 0; i -= 4) m = m * 10 + (q >> i & 15);
    int e = (int)((w0 >> 24 & 15) * 100 + (w0 >> 20 & 15) * 10 + (w0 >> 16 & 15)); if (w0 >> 30 & 1) e = -e;
    struct f80 r = fx_deint((int64_t)m); e -= 16; struct fx x = fx_cw(c, 1); if (m && e) { if (e > 0) (void)fx_mul(&x, r, diez((uint32_t)e), &r); else (void)fx_div(&x, r, diez((uint32_t)-e), &r); if (x.ex & FX_PE) c->f_dato |= FE_INEX1; }
    if (w0 >> 31) r.se |= 0x8000;
    return r;
}
static void f_aP(struct mcpu *c, struct f80 v, int k, uint32_t *w, uint32_t *ex)      /* k > 0: cifras; k <= 0: las que haga falta para -k decimales */
{
    w[0] = (uint32_t)v.se << 16; w[1] = (uint32_t)(v.m >> 32); w[2] = (uint32_t)v.m; if ((v.se & 0x7FFF) == 0x7FFF) return;
    uint32_t s = v.se & 0x8000; v.se &= 0x7FFF; w[0] = s << 16; w[1] = w[2] = 0; if (!v.m) return;
    if (k > 17) { k = 17; *ex |= FE_OPERR; }
    struct fx x = { 0x37F, 0 }; struct f80 l; (void)fx_mas(&x, FXM_LOG10, v, &l); int64_t e = 0; x.cw = 0x77F; (void)fx_aint(&x, l, 64, 0, &e);      /* el exponente: por defecto; quiza uno de menos */
    for (int vez = 0; vez < 3; vez++) {
        int n = k > 0 ? k : (int)e + 1 - k; if (n < 1) n = 1; if (n > 17) n = 17;
        int p = n - 1 - (int)e; struct f80 t; struct fx y = fx_cw(c, 1); if (p >= 0) { if (p > 4900) { (void)fx_mul(&y, v, diez(4900), &t); (void)fx_mul(&y, t, diez((uint32_t)p - 4900), &t); } else (void)fx_mul(&y, v, diez((uint32_t)p), &t); } else (void)fx_div(&y, v, diez((uint32_t)-p), &t);
        if (s) { uint32_t rc = y.cw >> 10 & 3; if (rc == 1 || rc == 2) y.cw ^= 0xC00; }
        int64_t m = 0; (void)fx_aint(&y, t, 64, 0, &m); if ((uint64_t)m >= P10[n]) { e++; continue; } if (n > 1 && (uint64_t)m < P10[n - 1]) { e--; continue; }
        if (y.ex & FX_PE) *ex |= FE_INEX2;
        m *= (int64_t)P10[17 - n]; uint32_t ae = (uint32_t)(e < 0 ? -e : e); w[0] |= (e < 0 ? 1u << 30 : 0) | (ae / 100 % 10) << 24 | (ae / 10 % 10) << 20 | (ae % 10) << 16 | (ae / 1000) << 12;
        for (int i = 0; i < 16; i++) { uint32_t q = (uint32_t)(m % 10); m /= 10; if (i < 8) w[2] |= q << (4 * i); else w[1] |= q << (4 * (i - 8)); } w[0] |= (uint32_t)m; return;
    }
}
static int f_lee(struct mcpu *c, uint32_t op, uint32_t f, struct f80 *r)      /* un operando de memoria o de un registro de datos. -1: no vale */
{
    static const uint8_t N[7] = { 4, 4, 12, 12, 2, 8, 1 }; uint32_t m = op & 63, a = 0, v = 0; int z = f == 4 ? W2 : f == 6 ? B1 : L4; if (!vale(m, DAT)) return -1;
    if (m < 8) { if (f == 2 || f == 3 || f == 5) return -1; v = D(m) & MK[z]; }
    else if (m == 0x3C && N[f] <= 4) v = inm(c, z);
    else { if (m == 0x3C) { a = c->pc; c->pc += N[f]; } else a = dir_de(c, m, N[f]); if (N[f] <= 4) v = lz(c, a, z); }
    switch (f) {
    case 0: *r = fx_deint((int32_t)v); break; case 1: *r = f_de32(v); break; case 2: *r = f_lee_x(c, a); break; case 4: *r = fx_deint((int16_t)v); break; case 6: *r = fx_deint((int8_t)v); break;
    case 5: { uint64_t h = l32(c, a); *r = f_de64(h << 32 | l32(c, a + 4)); break; }
    default: { uint32_t w0 = l32(c, a), w1 = l32(c, a + 4), w2 = l32(c, a + 8); *r = f_deP(c, w0, w1, w2); break; }
    }
    if ((r->se & 0x7FFF) != 0x7FFF && r->se & 0x7FFF && !(r->m >> 63)) { if (!r->m) r->se &= 0x8000; else { int k = __builtin_clzll(r->m), e = r->se & 0x7FFF; if (k > e - 1) k = e - 1; r->m <<= k; r->se = (uint16_t)((r->se & 0x8000) | (r->m >> 63 ? (uint32_t)(e - k) : 0u)); } }      /* sin normalizar: el 68882 los admite */
    if ((r->se & 0x7FFF) == 0x7FFF && !(r->m >> 63)) r->m |= U1 * !!(r->m << 1);
    return 0;
}
static struct f80 f_redondea(struct mcpu *c, struct f80 a, uint32_t *ex) { if (fnan(a) || finf(a) || fcero(a) || !(c->fpcr >> 6 & 3)) return a; struct fx x = fx_cw(c, 0); struct f80 cero = { 0, (uint16_t)(a.se & 0x8000) }, r = a; (void)fx_suma(&x, a, cero, 0, &r); *ex |= ex_de(&x); return r; }
static int f_guarda(struct mcpu *c, uint32_t op, uint32_t f, struct f80 v, int k)      /* FMOVE de registro a memoria */
{
    static const uint8_t N[8] = { 4, 4, 12, 12, 2, 8, 1, 12 }; uint32_t m = op & 63, ex = 0, w[3] = { 0, 0, 0 }; struct fx x = fx_cw(c, 0); if (!vale(m, DAT | ALT) || (m < 8 && N[f] > 4)) return -1;
    if (finf(v) && f != 2) v.m = U1;
    if (fnan(v) && !(v.m >> 62 & 1)) { ex |= FE_SNAN; v.m |= 1ull << 62; }
    switch (f) {
    case 0: case 4: case 6: {
        int b = f == 0 ? 32 : f == 4 ? 16 : 8; int64_t q = 0; if (fnan(v)) { ex |= FE_OPERR; w[0] = (uint32_t)(v.m >> 32) >> (32 - b); break; }
        int64_t mx = ((int64_t)1 << (b - 1)) - 1; if (finf(v) || !fx_aint(&x, v, 64, 0, &q) || (x.ex & FX_IE)) q = v.se >> 15 ? INT64_MIN : INT64_MAX;
        x.ex &= (uint16_t)~FX_IE; if (q > mx || q < -mx - 1) { ex |= FE_OPERR; x.ex = 0; q = q > 0 ? mx : -mx - 1; } w[0] = (uint32_t)q; break; }
    case 1: if (fnan(v)) w[0] = (uint32_t)(v.se & 0x8000) << 16 | 0x7F800000u | (uint32_t)(v.m >> 40 & 0x7FFFFF); else (void)fx_a32(&x, v, &w[0]); break;
    case 5: { uint64_t q = 0; if (fnan(v)) q = (uint64_t)(v.se & 0x8000) << 48 | 0x7FF0000000000000ull | (v.m >> 11 & 0xFFFFFFFFFFFFFull); else (void)fx_a64(&x, v, &q); w[0] = (uint32_t)(q >> 32); w[1] = (uint32_t)q; break; }
    case 2: w[0] = (uint32_t)v.se << 16; w[1] = (uint32_t)(v.m >> 32); w[2] = (uint32_t)v.m; break;
    default: f_aP(c, v, k, w, &ex); break;
    }
    f_ex(c, ex | (ex_de(&x) & (f == 1 || f == 5 ? 0xFFFFu : (uint32_t)FE_INEX2))); int z = f == 4 ? W2 : f == 6 ? B1 : L4;
    if (m < 8) { reg_e(c, m, z, w[0]); return 0; }
    uint32_t a = dir_de(c, m, N[f]); ez(c, a, z, w[0]); if (N[f] > 4) e32(c, a + 4, w[1]); if (N[f] > 8) e32(c, a + 8, w[2]);
    return 0;
}
static int f_cond(struct mcpu *c, uint32_t k)                    /* las 32 condiciones; de la 16 en adelante, un NaN es ademas un error */
{
    int n = c->fpsr >> 27 & 1, z = c->fpsr >> 26 & 1, u = c->fpsr >> 24 & 1, r; if ((k & 16) && u) { c->fpsr |= FE_BSUN | 0x80; if (c->fpcr & FE_BSUN) c->fp_pend = 48; }
    switch (k & 15) {
    case 0: r = 0; break; case 1: r = z; break; case 2: r = !(u | z | n); break; case 3: r = z | !(u | n); break; case 4: r = n & !(u | z); break; case 5: r = z | (n & !u); break; case 6: r = !(u | z); break; case 7: r = !u; break;
    case 8: r = u; break; case 9: r = u | z; break; case 10: r = u | !(n | z); break; case 11: r = u | z | !n; break; case 12: r = u | (n & !z); break; case 13: r = u | z | n; break; case 14: r = !z; break; default: r = 1; break;
    }
    return r;
}
static struct f80 f_rom(struct mcpu *c, uint32_t k, uint32_t *ex)      /* FMOVECR */
{
    struct fx x = fx_cw(c, 0); static const struct f80 T[5] = { { 0xC90FDAA22168C235ull, 0x4000 }, { 0x9A209A84FBCFF798ull, 0x3FFD }, { 0xADF85458A2BB4A9Aull, 0x4000 }, { 0xB8AA3B295C17F0BCull, 0x3FFF }, { 0xDE5BD8A937287195ull, 0x3FFD } };
    struct f80 r = { 0, 0 }; if (!k) r = T[0]; else if (k >= 11 && k <= 14) r = T[k - 10]; else if (k == 0x30) { r.m = 0xB17217F7D1CF79ACull; r.se = 0x3FFE; } else if (k == 0x31) { r.m = 0x935D8DDDAAA8AC17ull; r.se = 0x4000; } else if (k >= 0x32 && k <= 0x3F) { r = diez(k == 0x32 ? 0 : 1u << (k - 0x33)); }
    if (r.m && k != 15) { struct f80 q = f_redondea(c, r, ex); if (k < 0x32 || k > 0x37) *ex |= FE_INEX2; r = q; }
    (void)x; return r;
}
/* b - a x cociente, con el cociente hacia cero (FMOD) o al mas cercano (FREM): restando, bit a bit, y asi salen tambien los siete bits de abajo del cociente */
static struct f80 f_resto(struct f80 b, struct f80 a, int cerca, uint32_t *co)
{
    int ea = a.se & 0x7FFF, eb = b.se & 0x7FFF, s = b.se >> 15, k; if (!ea) ea = 1; if (!eb) eb = 1; k = __builtin_clzll(a.m); a.m <<= k; ea -= k; k = __builtin_clzll(b.m); b.m <<= k; eb -= k;
    int n = eb - ea; uint32_t q = 0; unsigned __int128 r = b.m; int e = eb; if (n >= 0) { e = ea; for (int i = n; ; i--) { q <<= 1; if (r >= a.m) { r -= a.m; q |= 1; } if (!i) break; r <<= 1; } }
    if (cerca && n >= -1) { unsigned __int128 d = n < 0 ? r : r << 1; if (d > a.m || (d == a.m && q & 1)) { if (n < 0) { r = ((unsigned __int128)a.m << 1) - r; } else r = a.m - r; s = !s; q++; } }
    *co = q; struct f80 v = { 0, (uint16_t)(s << 15) }; if (!r) { v.se = (uint16_t)((b.se >> 15) << 15); return v; }
    uint64_t m; if (r >> 64) { m = (uint64_t)(r >> 1); e++; } else m = (uint64_t)r; k = __builtin_clzll(m); m <<= k; e -= k; if (e <= 0) { m = 1 - e > 63 ? 0 : m >> (1 - e); e = 0; } v.m = m; v.se |= (uint16_t)e; return v;
}
static void f_opera(struct mcpu *c, uint32_t q, uint32_t d, struct f80 a)
{
    if (q & 0x40 && c->modelo == 40) {                           /* SOMA_1248_MAC_040: las que redondean a simple (FSxxx) o a doble (FDxxx) diga lo que diga FPCR */
        uint32_t b = (q & 0x3B) == 1 ? 4 : q & 0x3B, k = c->fpcr; if (b != 0 && b != 4 && b != 0x18 && b != 0x1A && b != 0x20 && b != 0x22 && b != 0x23 && b != 0x28) { exc(c, 11, 0, c->pc0); return; }
        c->fpcr = (k & ~0xC0u) | (q & 4 ? 0x80 : 0x40); f_opera(c, b, d, a); c->fpcr = k; return;
    }
    struct f80 r = a, b = c->fp[d]; struct fx x = fx_cw(c, 0); uint32_t ex = c->f_dato; c->f_dato = 0; int una = q < 0x20 || (q >= 0x30 && q < 0x38) || q == 0x3A;
    c->cic += 40; if (fnan(a) && !(a.m >> 62 & 1)) { ex |= FE_SNAN; a.m |= 1ull << 62; } if (!una && fnan(b) && !(b.m >> 62 & 1)) { ex |= FE_SNAN; b.m |= 1ull << 62; }
    if ((a.se & 0x7FFF) == 0x7FFF) a.m |= U1;
    if ((b.se & 0x7FFF) == 0x7FFF) b.m |= U1;
    r = a;
    if (q == 0x38) {                                             /* FCMP */
        uint32_t f = 0; if (fnan(a) || fnan(b)) f = FS_NAN; else { x.ex = 0; fx_compara(&x, b, a, 1); int me = x.ex & FX_C0 ? 1 : 0, ig = x.ex & FX_C3 ? 1 : 0; if (ig) f = FS_Z | (b.se >> 15 ? FS_N : 0); else if (me) f = FS_N; } c->fpsr = (c->fpsr & 0x00FFFFFFu) | f; f_ex(c, ex); return;
    }
    if (q == 0x3A) { f_cc(c, a); f_ex(c, ex); return; }          /* FTST */
    if (una ? fnan(a) : fnan(a) || fnan(b)) { r = !una && fnan(b) ? b : a; if (q >= 0x30 && q < 0x38) c->fp[q & 7] = r; goto fin; }
    switch (q) {
    case 0x00: r = f_redondea(c, a, &ex); break;
    case 0x01: case 0x03: { struct fx y = fx_cw(c, 1); if (q == 3) y.cw |= 0xC00; (void)fx_entero(&y, a, &r); ex |= ex_de(&y); r = f_redondea(c, r, &ex); break; }
    case 0x02: (void)fx_mas(&x, FXM_SINH, a, &r); ex |= ex_de(&x); break;
    case 0x04: (void)fx_raiz(&x, a, &r); ex |= ex_de(&x); break;
    case 0x06: (void)fx_mas(&x, FXM_LN1P, a, &r); ex |= ex_de(&x); break;
    case 0x08: (void)fx_mas(&x, FXM_EXPM1, a, &r); ex |= ex_de(&x); break;
    case 0x09: (void)fx_mas(&x, FXM_TANH, a, &r); ex |= ex_de(&x); break;
    case 0x0A: { struct f80 uno = { U1, 16383 }; if (fcero(a)) r = a; else { (void)fx_atan(&x, a, uno, &r); ex |= ex_de(&x); } break; }
    case 0x0C: (void)fx_mas(&x, FXM_ASIN, a, &r); ex |= ex_de(&x); break;
    case 0x0D: (void)fx_mas(&x, FXM_ATANH, a, &r); ex |= ex_de(&x); break;
    case 0x0E: case 0x0F: case 0x1D: case 0x30: case 0x31: case 0x32: case 0x33: case 0x34: case 0x35: case 0x36: case 0x37: {
        struct f80 s = a, co = a; if (finf(a)) { ex |= FE_OPERR; s = co = f_nan(); }
        else {
            if ((a.se & 0x7FFF) >= 16383 + 63) { struct fx y = { 0x37F, 0 }; struct f80 p = { 0xC90FDAA22168C235ull, 0x4001 }; do { y.ex = 0; (void)fx_resto(&y, a, p, 1, &a); } while (y.ex & FX_C2); }      /* tan grande que ya no dice nada: a la vuelta mas cercana */
            if (q == 0x0F) (void)fx_tan(&x, a, &s); else if (q == 0x0E) (void)fx_seno(&x, a, &s, 0); else if (q == 0x1D) (void)fx_seno(&x, a, 0, &s); else (void)fx_seno(&x, a, &s, &co);
            ex |= ex_de(&x);
        }
        r = s; if (q >= 0x30) { if (finf(co)) co.m = 0; if (fnan(co)) co = f_nan(); c->fp[q & 7] = co; } break; }
    case 0x10: (void)fx_mas(&x, FXM_EXP, a, &r); ex |= ex_de(&x); break;
    case 0x11: (void)fx_mas(&x, FXM_2X, a, &r); ex |= ex_de(&x); break;
    case 0x12: (void)fx_mas(&x, FXM_10X, a, &r); ex |= ex_de(&x); break;
    case 0x14: (void)fx_mas(&x, FXM_LN, a, &r); ex |= ex_de(&x); break;
    case 0x15: (void)fx_mas(&x, FXM_LOG10, a, &r); ex |= ex_de(&x); break;
    case 0x16: (void)fx_mas(&x, FXM_LOG2, a, &r); ex |= ex_de(&x); break;
    case 0x18: r.se &= 0x7FFF; r = f_redondea(c, r, &ex); break;
    case 0x19: (void)fx_mas(&x, FXM_COSH, a, &r); ex |= ex_de(&x); break;
    case 0x1A: r.se ^= 0x8000; r = f_redondea(c, r, &ex); break;
    case 0x1C: (void)fx_mas(&x, FXM_ACOS, a, &r); ex |= ex_de(&x); break;
    case 0x1E: case 0x1F: if (finf(a)) { ex |= FE_OPERR; r = f_nan(); } else if (fcero(a)) r = a; else { struct f80 s, e; (void)fx_extrae(&x, a, &s, &e); r = q == 0x1E ? e : f_redondea(c, s, &ex); } break;
    case 0x20: case 0x24: if (q == 0x24) x.cw &= 0xFCFF; (void)fx_div(&x, b, a, &r); ex |= ex_de(&x); break;
    case 0x21: case 0x25: {
        if (finf(b) || fcero(a)) { ex |= FE_OPERR; r = f_nan(); break; }
        if (finf(a) || fcero(b)) { r = f_redondea(c, b, &ex); c->fpsr = (c->fpsr & 0xFF00FFFFu) | (uint32_t)((a.se ^ b.se) >> 15) << 23; break; }
        uint32_t sg = (a.se ^ b.se) >> 15, co; struct f80 t = f_resto(b, a, q == 0x25, &co); co &= 0x7F;
        c->fpsr = (c->fpsr & 0xFF00FFFFu) | (sg << 7 | co) << 16; r = f_redondea(c, t, &ex); break; }
    case 0x22: (void)fx_suma(&x, b, a, 0, &r); ex |= ex_de(&x); break;
    case 0x23: case 0x27: if (q == 0x27) { x.cw &= 0xFCFF; a.m &= 0xFFFFFF0000000000ull; b.m &= 0xFFFFFF0000000000ull; } (void)fx_mul(&x, b, a, &r); ex |= ex_de(&x); break;
    case 0x26: if (finf(a)) { ex |= FE_OPERR; r = f_nan(); } else { struct fx y = { (uint16_t)(x.cw | 0xC00), 0 }; struct f80 e; (void)fx_entero(&y, a, &e); (void)fx_escala(&x, b, e, &r); ex |= ex_de(&x); r = f_redondea(c, r, &ex); } break;
    case 0x28: (void)fx_suma(&x, b, a, 1, &r); ex |= ex_de(&x); break;
    default: exc(c, 11, 0, c->pc0); return;
    }
    if (fnan(r)) r = f_nan();
fin:
    if (finf(r)) r.m = 0;
    c->fp[d] = r; f_cc(c, r); f_ex(c, ex);
}
static void fpu(struct mcpu *c, uint32_t op)
{
    uint32_t t = op >> 6 & 7;
    if (t == 4) {                                                /* FSAVE: el marco de un 68882 en reposo */
        SUPERV(); if (!vale(op, CTR | ALT) && (op & 0x38) != 0x20) { ilegal(c); return; }
        if (c->modelo == 40) { e32(c, dir_de(c, op & 63, 4), c->fpu_nula ? 0 : 0x41000000u); return; }      /* SOMA_1248: el del 68040, sin nada pendiente */
        uint32_t a = dir_de(c, op & 63, 60); e32(c, a, 0x1F380000u); for (uint32_t i = 4; i < 60; i += 4) e32(c, a + i, i == 56 ? 0x70000000u : 0); return;
    }
    if (t == 5) {                                                /* FRESTORE: el marco nulo reinicia el coprocesador */
        SUPERV(); if (!vale(op, CTR) && (op & 0x38) != 0x18) { ilegal(c); return; }
        uint32_t m = op & 63, a = (m & 0x38) == 0x18 ? A(m & 7) : dir_de(c, m, 0), v = l32(c, a), n = v >> 24 ? (v >> 16 & 255) + 4 : 4; if (c->err) return;
        if ((m & 0x38) == 0x18) A(m & 7) = a + n;
        c->fpu_nula = !(v >> 24); if (!(v >> 24)) { c->fpcr = c->fpsr = c->fpiar = 0; for (int i = 0; i < 8; i++) c->fp[i] = f_nan(); } c->fp_pend = 0; return;
    }
    c->fpu_nula = 0; if (c->fp_pend) { uint32_t v = c->fp_pend; c->fp_pend = 0; exc(c, v, 0, c->pc0); return; }
    if (t == 2 || t == 3) { uint32_t b = c->pc, d = t == 2 ? sx16(pide16(c)) : pide32(c); if (c->err) return; if (f_cond(c, op & 63)) salta(c, b + d); return; }      /* FBcc */
    if (t == 1) {                                                /* FScc, FDBcc, FTRAPcc */
        uint32_t e = pide16(c); if (c->err) return;
        if ((op & 0x38) == 8) { uint32_t b = c->pc, d = sx16(pide16(c)); if (c->err || f_cond(c, e & 63)) return; uint32_t v = (D(op & 7) - 1) & 0xFFFF; reg_e(c, op & 7, W2, v); if (v != 0xFFFF) salta(c, b + d); return; }
        if ((op & 63) >= 0x3A) { if ((op & 7) == 2) (void)pide16(c); else if ((op & 7) == 3) (void)pide32(c); if (!c->err && f_cond(c, e & 63)) exc(c, 7, 2, c->pc); return; }
        EXIGE(DAT | ALT); op_e(c, op, B1, f_cond(c, e & 63) ? 0xFF : 0); return;
    }
    if (t) { exc(c, 11, 0, c->pc0); return; }
    uint32_t e = pide16(c), g = e >> 13, s = e >> 10 & 7, d = e >> 7 & 7; if (c->err) return;
    switch (g) {
    case 0: case 2: {
        struct f80 a; c->f_dato = 0; if (g == 0) a = c->fp[s];
        else if (s == 7) { uint32_t ex = 0; a = f_rom(c, e & 0x7F, &ex); c->fp[d] = a; f_cc(c, a); f_ex(c, ex); c->fpiar = c->pc0; return; }
        else if (f_lee(c, op, s, &a)) { ilegal(c); return; }
        if (c->err) return;
        c->fpiar = c->pc0; f_opera(c, e & 0x7F, d, a); return; }
    case 3: { int k = s == 7 ? (int)(int8_t)(D(e >> 4 & 7) << 1) >> 1 : (int)(int8_t)(e << 1) >> 1; c->fpiar = c->pc0; if (f_guarda(c, op, s, c->fp[d], k)) ilegal(c); return; }
    case 4: case 5: {                                            /* FMOVEM de FPCR, FPSR y FPIAR */
        uint32_t *R[3] = { &c->fpcr, &c->fpsr, &c->fpiar }, m = op & 63, n = cuantos(s); if (m < 16) { if (n != 1 || (m >= 8 && s != 1)) { ilegal(c); return; } uint32_t *r = R[s == 4 ? 0 : s == 2 ? 1 : 2]; if (g == 5) c->r[m] = *r; else *r = c->r[m] & (s == 4 ? 0xFFF0u : s == 2 ? 0x0FFFFFF8u : 0xFFFFFFFFu); return; }
        if (m == 0x3C) { if (g == 5) { ilegal(c); return; } for (uint32_t i = 0; i < 3; i++) if (s >> (2 - i) & 1) { uint32_t v = pide32(c); if (c->err) return; *R[i] = v & (i == 0 ? 0xFFF0u : i == 1 ? 0x0FFFFFF8u : 0xFFFFFFFFu); } return; }
        uint32_t a = dir_de(c, m, (int)(4 * n)); for (uint32_t i = 0; i < 3; i++) if (s >> (2 - i) & 1) { if (g == 5) e32(c, a, *R[i]); else { uint32_t v = l32(c, a); if (c->err) return; *R[i] = v & (i == 0 ? 0xFFF0u : i == 1 ? 0x0FFFFFF8u : 0xFFFFFFFFu); } a += 4; } return; }
    case 6: case 7: {                                            /* FMOVEM de los registros de datos */
        uint32_t l = e & 0x800 ? D(e >> 4 & 7) & 255 : e & 255, m = op & 63, md = m >> 3, n = cuantos(l), a;
        if (md == 4) { if (g == 6) { ilegal(c); return; } a = A(m & 7) - 12 * n; uint32_t b = a; for (int i = 0; i < 8; i++) if (l >> i & 1) { f_esc_x(c, b, c->fp[i]); b += 12; } A(m & 7) = a; return; }      /* -(An): el bit 0 es FP0 */
        if (md != 3 && !vale(m, g == 7 ? CTR | ALT : CTR)) { ilegal(c); return; }
        a = md == 3 ? A(m & 7) : dir_de(c, m, 0); uint32_t b = a; for (int i = 0; i < 8; i++) if (l >> (7 - i) & 1) { if (g == 7) f_esc_x(c, b, c->fp[i]); else { struct f80 v = f_lee_x(c, b); if (c->err) return; c->fp[i] = v; } b += 12; }
        if (md == 3) A(m & 7) = b;
        return; }
    default: exc(c, 11, 0, c->pc0); return;
    }
}
