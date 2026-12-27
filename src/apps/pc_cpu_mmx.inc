/* SOMA_1217_PC_286_MMX: las 57 instrucciones MMX del Pentium MMX (lo incluye pc_cpu.c). Los ocho registros MM son la mantisa de los del coprocesador: usarlos
 * los marca todos como ocupados, con la cima en 0, hasta EMMS. Las cuentas, por partes de una palabra de 64 bits, con enteros. */
static inline int64_t mm_s(uint64_t v, int i, int b) { return (int64_t)(v << (64 - b * (i + 1))) >> (64 - b); }       /* la parte i de b bits, con signo y sin el */
static inline uint64_t mm_u(uint64_t v, int i, int b) { return v << (64 - b * (i + 1)) >> (64 - b); }
static inline uint64_t mm_p(int64_t v, int i, int b) { return ((uint64_t)v << (64 - b) >> (64 - b)) << (b * i); }
static inline int64_t mm_tope(int64_t v, int64_t a, int64_t b) { return v < a ? a : v > b ? b : v; }
static uint64_t mmx_cuenta(uint32_t op, uint64_t a, uint64_t b)
{
    int t = 8 << (op & 3), n; uint64_t r = 0; int64_t M; if (t > 64) t = 64;
    switch (op) {
    case 0xDB: return a & b; case 0xDF: return ~a & b; case 0xEB: return a | b; case 0xEF: return a ^ b;
    case 0x60: case 0x61: case 0x62: case 0x68: case 0x69: case 0x6A:                     /* PUNPCK: intercalar la mitad de abajo o la de arriba */
        n = 32 / t; for (int i = 0; i < n; i++) { int k = op & 8 ? i + n : i; r |= mm_p((int64_t)mm_u(a, k, t), 2 * i, t) | mm_p((int64_t)mm_u(b, k, t), 2 * i + 1, t); } return r;
    case 0x63: for (int i = 0; i < 8; i++) r |= mm_p(mm_tope(mm_s(i < 4 ? a : b, i & 3, 16), -128, 127), i, 8); return r;
    case 0x67: for (int i = 0; i < 8; i++) r |= mm_p(mm_tope(mm_s(i < 4 ? a : b, i & 3, 16), 0, 255), i, 8); return r;
    case 0x6B: for (int i = 0; i < 4; i++) r |= mm_p(mm_tope(mm_s(i < 2 ? a : b, i & 1, 32), -32768, 32767), i, 16); return r;
    case 0x64: case 0x65: case 0x66: for (int i = 0; i < 64 / t; i++) if (mm_s(a, i, t) > mm_s(b, i, t)) r |= mm_p(-1, i, t); return r;
    case 0x74: case 0x75: case 0x76: for (int i = 0; i < 64 / t; i++) if (mm_u(a, i, t) == mm_u(b, i, t)) r |= mm_p(-1, i, t); return r;
    case 0xFC: case 0xFD: case 0xFE: for (int i = 0; i < 64 / t; i++) r |= mm_p(mm_s(a, i, t) + mm_s(b, i, t), i, t); return r;
    case 0xF8: case 0xF9: case 0xFA: for (int i = 0; i < 64 / t; i++) r |= mm_p(mm_s(a, i, t) - mm_s(b, i, t), i, t); return r;
    case 0xEC: case 0xED: case 0xE8: case 0xE9: M = (int64_t)1 << (t - 1);
        for (int i = 0; i < 64 / t; i++) r |= mm_p(mm_tope(op & 4 ? mm_s(a, i, t) + mm_s(b, i, t) : mm_s(a, i, t) - mm_s(b, i, t), -M, M - 1), i, t);
        return r;
    case 0xDC: case 0xDD: case 0xD8: case 0xD9: M = (int64_t)1 << t;
        for (int i = 0; i < 64 / t; i++) { int64_t x = (int64_t)mm_u(a, i, t), y = (int64_t)mm_u(b, i, t); r |= mm_p(mm_tope(op & 4 ? x + y : x - y, 0, M - 1), i, t); }
        return r;
    case 0xD5: for (int i = 0; i < 4; i++) r |= mm_p(mm_s(a, i, 16) * mm_s(b, i, 16), i, 16); return r;
    case 0xE5: for (int i = 0; i < 4; i++) r |= mm_p(mm_s(a, i, 16) * mm_s(b, i, 16) >> 16, i, 16); return r;
    case 0xF5: for (int i = 0; i < 2; i++) r |= mm_p(mm_s(a, 2 * i, 16) * mm_s(b, 2 * i, 16) + mm_s(a, 2 * i + 1, 16) * mm_s(b, 2 * i + 1, 16), i, 32); return r;
    case 0xD1: case 0xD2: case 0xD3: if (b >= (uint64_t)t) return 0;
        for (int i = 0; i < 64 / t; i++) r |= mm_p((int64_t)(mm_u(a, i, t) >> b), i, t);
        return r;
    case 0xF1: case 0xF2: case 0xF3: if (b >= (uint64_t)t) return 0;
        for (int i = 0; i < 64 / t; i++) r |= mm_p((int64_t)(mm_u(a, i, t) << b), i, t);
        return r;
    default: if (b >= (uint64_t)t) b = (uint64_t)t - 1;                                   /* E1 y E2: a la derecha, con signo */
        for (int i = 0; i < 64 / t; i++) r |= mm_p(mm_s(a, i, t) >> b, i, t);
        return r;
    }
}
static int mmx_hay(uint32_t op)
{
    static const uint16_t H[16] = { 0, 0, 0, 0, 0, 0, 0xCFFF, 0xC0FE, 0, 0, 0, 0, 0, 0xBB2E, 0xBB26, 0x772E };      /* por la cifra de arriba, que cifras de abajo existen */
    return H[op >> 4 & 15] >> (op & 15) & 1;
}
static NOINL void mmx(struct pcc *c, uint32_t op)
{
    struct pcc_fpu *F = &c->fpu; if ((c->cr0 & 4) || !mmx_hay(op)) ilegal(c);
    if (c->cr0 & 8) falta(c, PCX_NM, 0);
    if ((F->sw & FX_ES) && (c->cr0 & 0x20)) falta(c, PCX_MF, 0);
    if (op == 0x77) { F->hay = 0; F->top = 0; return; }                                   /* EMMS */
    uint32_t m = f8(c), g = m >> 3 & 7, i = m & 7, a = 0; uint64_t v, r = F->r[g].m; if (m < 0xC0) a = ea(c, m);
#define MM8 (m >= 0xC0 ? F->r[i].m : f_l64(c, a))
    switch (op) {
    case 0x6E: r = m >= 0xC0 ? c->r[i].d : lee(c, c->eas, a, 4); break;                    /* MOVD mm, r/m32 */
    case 0x6F: r = MM8; break;
    case 0x7E: v = F->r[g].m; if (m >= 0xC0) c->r[i].d = (uint32_t)v; else esc(c, c->eas, a, (uint32_t)v, 4); g = 8; break;
    case 0x7F: if (m >= 0xC0) { r = F->r[g].m; g = i; } else { f_e64(c, a, F->r[g].m); g = 8; } break;
    case 0x71: case 0x72: case 0x73:                                                       /* con el numero de bits detras */
        if (m < 0xC0 || (g != 2 && g != 6 && (g != 4 || op == 0x73))) ilegal(c);
        v = f8(c); r = mmx_cuenta((g == 2 ? 0xD0 : g == 4 ? 0xE0 : 0xF0) | (op & 3), F->r[i].m, v); g = i; break;
    case 0x60: case 0x61: case 0x62: v = m >= 0xC0 ? F->r[i].m : lee(c, c->eas, a, 4); r = mmx_cuenta(op, r, v); break;       /* estas solo leen 32 bits */
    default: v = MM8; r = mmx_cuenta(op, r, v); break;
    }
#undef MM8
    if (g < 8) { F->r[g].m = r; F->r[g].se = 0xFFFF; }
    F->hay = 0xFF; F->top = 0; F->sw &= (uint16_t)~0x3800;
}
