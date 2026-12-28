/* SOMA_1269_MAS_DEPRISA: las instrucciones de todos los dias (parte de pc_cpu.c, que lo incluye dos veces: codigo de 32 bits y de 16, de operandos y de direcciones, sin prefijos). Hace
 * lo mismo que pc_cpu_op.inc, pero sabiendo ya los tamanos y el segmento, y sin salir de la funcion entre una y otra. Lo que no este aqui va por el camino de siempre.
 * Al empezar cada una: o32 y a32 como el codigo, rep a 0 y sov a -1; solo los prefijos los cambian, y esos van por el otro lado, que al volver los deja como estaban. */
/* el codigo, con su puntero en un registro (p; fe, donde acaba lo que hay a mano): en c->fp, cada byte esperaba al anterior */
#ifndef P8
#define P8() ({ if (RARO(p >= fe)) { c->fp = p; mas_codigo(c); p = c->fp; fe = c->fe; } (uint32_t)*(const uint8_t *)p++; })
#define P16() ({ uint32_t l_; if (__builtin_expect(fe - p >= 2 && p, 1)) { uint16_t v_; __builtin_memcpy(&v_, (const void *)p, 2); p += 2; l_ = v_; } else { l_ = P8(); l_ |= P8() << 8; } l_; })
#define P32() ({ uint32_t q_; if (__builtin_expect(fe - p >= 4 && p, 1)) { __builtin_memcpy(&q_, (const void *)p, 4); p += 4; } else { q_ = P16(); q_ |= P16() << 16; } q_; })
#define PS8() ((uint32_t)(int32_t)(int8_t)P8())
#define IR(e) do { uint32_t e_ = (e); if (RARO(e_ > c->s[PC_CS].lim)) falta(c, PCX_GP, 0); uintptr_t n_ = c->fbias + e_; if (__builtin_expect(n_ - c->fw < fe - c->fw, 1)) p = n_; else { sin_codigo(c, e_); p = fe = 0; } } while (0)
#endif
#define PW() (TAM == 2 ? P16() : P32())
#define REG  (m >= 0xC0)
#define G    ((m >> 3) & 7)
#define MIP(e) (TAM == 2 ? (e) & 0xFFFFu : (e))
#define REA  uint32_t m = P8(), sg = PC_DS, a = m < 0xC0 ? N(rea)(c, m, &sg, &p, &fe) : 0; (void)a; (void)sg
#define RL8  (REG ? R8(m) : lee(c, (int)sg, a, 1))
#define RM8  (REG ? R8(m) : leem(c, (int)sg, a, 1))
#define RE8(v) do { uint32_t v_ = (v); if (REG) R8(m) = (uint8_t)v_; else esc(c, (int)sg, a, v_, 1); } while (0)
#define RL   (REG ? RW(m) : lee(c, (int)sg, a, TAM))
#define RM   (REG ? RW(m) : leem(c, (int)sg, a, TAM))
#define RE(v) do { uint32_t v_ = (v); if (REG) RW(m) = (UW)v_; else esc(c, (int)sg, a, v_, TAM); } while (0)
INL uint32_t N(rea)(struct pcc *c, uint32_t m, uint32_t *sg, uintptr_t *pp, uintptr_t *pf)
{
    uintptr_t p = *pp, fe = *pf;
    uint32_t a, b = m & 7;
    if (TAM == 4) {
        if (b == 4) {
            uint32_t i = P8(); b = i & 7;
            if (b == 5 && m < 0x40) a = P32(); else { a = R32(b); if (((i >> 3) & 7) == 4) a <<= i >> 6; if (b == 4 || b == 5) *sg = PC_SS; }
            if (((i >> 3) & 7) != 4) a += R32(i >> 3) << (i >> 6);
        } else if (b == 5 && m < 0x40) a = P32();
        else { a = R32(b); if (b == 5) *sg = PC_SS; }
        if (m >= 0x80) a += P32(); else if (m >= 0x40) a += PS8();
        *pp = p; *pf = fe; return a;
    }
    switch (b) {
    case 0: a = (uint32_t)R16(PC_BX) + R16(PC_SI); break;
    case 1: a = (uint32_t)R16(PC_BX) + R16(PC_DI); break;
    case 2: a = (uint32_t)R16(PC_BP) + R16(PC_SI); *sg = PC_SS; break;
    case 3: a = (uint32_t)R16(PC_BP) + R16(PC_DI); *sg = PC_SS; break;
    case 4: a = R16(PC_SI); break;
    case 5: a = R16(PC_DI); break;
    case 6: if (m < 0x40) { a = P16(); break; } a = R16(PC_BP); *sg = PC_SS; break;
    default: a = R16(PC_BX); break;
    }
    if (m >= 0x80) a += P16(); else if (m >= 0x40) a += PS8();
    *pp = p; *pf = fe; return a & 0xFFFF;
}
static NOINL void N(deprisa)(struct pcc *c)
{
    const uint32_t D = TAM == 4 ? 0x4000 : 0;
    c->o32 = c->a32 = TAM == 4; c->rep = 0; c->sov = -1;
    uintptr_t p = c->fp, fe = c->fe;
    for (;;) {
        c->eip0 = (uint32_t)(p - c->fbias); c->quedan--;
        uint32_t op = P8();
        switch (op) {
#define ALU(b, k) \
        case (b):     { REA; uint32_t v = (k) == 7 ? RL8 : RM8, g = R8(G); if ((k) == 7) { resta(c, v, g, 0, 1); break; } RE8(alu(c, k, v, g, 1)); break; } \
        case (b) + 1: { REA; uint32_t v = (k) == 7 ? RL : RM, g = RW(G); if ((k) == 7) { resta(c, v, g, 0, TAM); break; } RE(alu(c, k, v, g, TAM)); break; } \
        case (b) + 2: { REA; uint32_t v = RL8, r = alu(c, k, R8(G), v, 1); if ((k) != 7) R8(G) = (uint8_t)r; break; } \
        case (b) + 3: { REA; uint32_t v = RL, r = alu(c, k, RW(G), v, TAM); if ((k) != 7) RW(G) = (UW)r; break; } \
        case (b) + 4: { uint32_t r = P8(); r = alu(c, k, AL, r, 1); if ((k) != 7) AL = (uint8_t)r; break; } \
        case (b) + 5: { uint32_t r = PW(); r = alu(c, k, RW(PC_AX), r, TAM); if ((k) != 7) RW(PC_AX) = (UW)r; break; }
        ALU(0x00, 0) ALU(0x08, 1) ALU(0x10, 2) ALU(0x18, 3) ALU(0x20, 4) ALU(0x28, 5) ALU(0x30, 6) ALU(0x38, 7)
#undef ALU
        case 0x40 ... 0x47: RW(op) = (UW)incr(c, RW(op), TAM); break;
        case 0x48 ... 0x4F: RW(op) = (UW)decr(c, RW(op), TAM); break;
        case 0x50 ... 0x57: push(c, RW(op), TAM); break;
        case 0x58 ... 0x5F: { uint32_t v = pop(c, TAM); RW(op) = (UW)v; break; }
        case 0x68: push(c, PW(), TAM); break;
        case 0x6A: push(c, PS8(), TAM); break;
        /* los saltos, cada uno con lo suyo: la condicion se sabe sin otra tabla */
#define J(k) case 0x70 + (k): { uint32_t d = PS8(); if (cond(c, k)) IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
        J(0) J(1) J(2) J(3) J(4) J(5) J(6) J(7) J(8) J(9) J(10) J(11) J(12) J(13) J(14) J(15)
#undef J
        case 0x80: { REA; uint32_t k = G, v = k == 7 ? RL8 : RM8, i = P8(); if (k == 7) { resta(c, v, i, 0, 1); break; } RE8(alu(c, k, v, i, 1)); break; }
        case 0x81: case 0x83: { REA; uint32_t k = G, i, v = k == 7 ? RL : RM; i = op == 0x81 ? PW() : PS8(); if (TAM == 2) i &= 0xFFFF; if (k == 7) { resta(c, v, i, 0, TAM); break; } if (!k) { RE(suma(c, v, i, 0, TAM)); break; } if (k == 5) { RE(resta(c, v, i, 0, TAM)); break; } RE(alu(c, k, v, i, TAM)); break; }
        case 0x84: { REA; logica(c, RL8 & R8(G), 1); break; }
        case 0x85: { REA; logica(c, RL & RW(G), TAM); break; }
        case 0x88: { REA; RE8(R8(G)); break; }
        case 0x89: { REA; RE(RW(G)); break; }
        case 0x8A: { REA; R8(G) = (uint8_t)RL8; break; }
        case 0x8B: { REA; RW(G) = (UW)RL; break; }
        case 0x8D: { REA; if (REG) ilegal(c); RW(G) = (UW)a; break; }
        case 0x90: break;
        case 0x91 ... 0x97: { uint32_t v = RW(op); RW(op) = RW(PC_AX); RW(PC_AX) = (UW)v; break; }
        case 0x98: if (TAM == 2) AX = (uint16_t)(int16_t)(int8_t)AL; else c->r[PC_AX].d = s_ext16(AX); break;
        case 0x99: RW(PC_DX) = (UW)((SW)RW(PC_AX) < 0 ? NADA : 0); break;
        case 0xA0: { uint32_t a = PW(); AL = (uint8_t)lee(c, PC_DS, a, 1); break; }
        case 0xA1: { uint32_t a = PW(); RW(PC_AX) = (UW)lee(c, PC_DS, a, TAM); break; }
        case 0xA2: { uint32_t a = PW(); esc(c, PC_DS, a, AL, 1); break; }
        case 0xA3: { uint32_t a = PW(); esc(c, PC_DS, a, RW(PC_AX), TAM); break; }
        case 0xA8: logica(c, AL & P8(), 1); break;
        case 0xA9: logica(c, RW(PC_AX) & PW(), TAM); break;
        case 0xB0 ... 0xB7: R8(op) = (uint8_t)P8(); break;
        case 0xB8 ... 0xBF: RW(op) = (UW)PW(); break;
        case 0xC1: case 0xD1: { REA; uint32_t v = RM, k = op == 0xC1 ? P8() & 31 : 1, w = TAM * 8, r;
            if (k && k < w && G == 4) { r = v << k; szp(c, r, TAM); uint32_t cf = v >> (w - k) & 1; c->aux = aux_de(cf, cf ^ (r >> (w - 1) & 1), 0); }
            else if (k && k < w && G == 5) { r = v >> k; szp(c, r, TAM); c->aux = aux_de(v >> (k - 1) & 1, ((r >> (w - 1)) ^ (r >> (w - 2))) & 1, 0); }
            else if (k && k < w && G == 7) { r = (uint32_t)((int32_t)(SW)v >> k); szp(c, r, TAM); c->aux = aux_de((uint32_t)((int32_t)(SW)v >> (k - 1)) & 1, 0, 0); }
            else r = gira(c, G, v, k, TAM);
            RE(r); break; }
        case 0xC2: { uint32_t n = P16(), e = pila(c, 0, TAM); IR(e); sp_pon(c, c->r[PC_SP].d + TAM + n); break; }
        case 0xC3: { uint32_t e = pila(c, 0, TAM); IR(e); sp_pon(c, c->r[PC_SP].d + TAM); break; }
        case 0xC6: { REA; if (G) ilegal(c); uint32_t v = P8(); RE8(v); break; }
        case 0xC7: { REA; if (G) ilegal(c); uint32_t v = PW(); RE(v); break; }
        case 0xC9: { uint32_t bp = c->r[PC_BP].d & SPM, v = lee(c, PC_SS, bp, TAM); sp_pon(c, bp + TAM); RW(PC_BP) = (UW)v; break; }
        case 0xE8: { uint32_t d = PW(), v = (uint32_t)(p - c->fbias), e = MIP(v + (TAM == 2 ? s_ext16(d) : d)); if (e > c->s[PC_CS].lim) falta(c, PCX_GP, 0); push(c, v, TAM); IR(e); break; }
        case 0xE9: { uint32_t d = PW(); IR(MIP((uint32_t)(p - c->fbias) + (TAM == 2 ? s_ext16(d) : d))); break; }
        case 0xEB: { uint32_t d = PS8(); IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
        case 0x0F: {
            if (c->nivel < PCN_386) goto otra;
            uint32_t e1 = (uint32_t)(p - c->fbias), o2 = P8();
            switch (o2) {
#define J(k) case 0x80 + (k): { uint32_t d = TAM == 2 ? s_ext16(P16()) : P32(); if (cond(c, k)) IR(MIP((uint32_t)(p - c->fbias) + d)); break; }
            J(0) J(1) J(2) J(3) J(4) J(5) J(6) J(7) J(8) J(9) J(10) J(11) J(12) J(13) J(14) J(15)
#undef J
            case 0x90 ... 0x9F: { REA; RE8((uint32_t)cond(c, o2)); break; }
            case 0xAF: { REA; uint32_t v = RL; RW(G) = (UW)NG(imul)(c, RW(G), v); break; }
            case 0xB6: { REA; RW(G) = (UW)RL8; break; }
            case 0xB7: { REA; RW(G) = (UW)(REG ? R16(m) : lee(c, (int)sg, a, 2)); break; }
            case 0xBE: { REA; RW(G) = (UW)(int32_t)(int8_t)RL8; break; }
            case 0xBF: { REA; RW(G) = (UW)s_ext16(REG ? R16(m) : lee(c, (int)sg, a, 2)); break; }
            default: IR(e1); goto otra;
            }
            break; }
        default:
        otra:
            c->fp = p; NG(op)(c, op); p = c->fp; fe = c->fe;
            c->o32 = c->a32 = TAM == 4; c->rep = 0; c->sov = -1;
            if (RARO((c->s[PC_CS].attr & 0x4000) != D || (c->fl & PF_T))) return;
            break;
        }
        if (RARO(c->quedan <= 0 || *(volatile uint64_t *)&c->raros)) { c->fp = p; return; }
    }
}
#undef REG
#undef G
#undef MIP
#undef PW
#undef REA
#undef RL8
#undef RM8
#undef RE8
#undef RL
#undef RM
#undef RE
