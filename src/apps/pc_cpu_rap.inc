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
#define PA() (ADR == 2 ? P16() : P32())
#define MAS(k) (ADR == 4 ? a + (k) : (a + (k)) & 0xFFFFu)
#define IX(r_) (ADR == 4 ? c->r[r_].d : (uint32_t)c->r[r_].w)
#define IXP(r_, v_, n_) do { uint32_t w_ = c->fl & PF_D ? (v_) - (uint32_t)(n_) : (v_) + (uint32_t)(n_); if (ADR == 4) c->r[r_].d = w_; else c->r[r_].w = (uint16_t)w_; } while (0)
#define MIP(e) (TAM == 2 ? (e) & 0xFFFFu : (e))
#define REA  uint32_t m = P8(), sg = PC_DS, a = m < 0xC0 ? N(rea)(c, m, &sg, &p, &fe) : 0; (void)a; if (SOB >= 0) sg = (uint32_t)SOB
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
    if (ADR == 4) {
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
#ifdef UNA
/* la que va detras de un prefijo de segmento (so: cual, o -1), de tamano (TAM, el de los operandos; ADR, el de las direcciones) o de los dos. 0: no esta aqui */
static NOINL int N(una)(struct pcc *c, uint32_t op, int so)
{
    uintptr_t p = c->fp, fe = c->fe;
    switch (op) {
#define SOB so
#define SEGDS (so >= 0 ? so : PC_DS)
#define OTRA return 0
#define VUELTA return 1
#include "pc_cpu_rap_op.inc"
    default: return 0;
    }
    c->fp = p; return 1;
}
#else
static NOINL void N(deprisa)(struct pcc *c)
{
    const uint32_t D = TAM == 4 ? 0x4000 : 0;
    c->o32 = c->a32 = TAM == 4; c->rep = 0; c->sov = -1;
    uintptr_t p = c->fp, fe = c->fe;
    for (;;) {
        c->eip0 = (uint32_t)(p - c->fbias); c->quedan--;
        uint32_t op = P8();
        switch (op) {
#define SOB (-1)
#define SEGDS PC_DS
#define OTRA goto otra
#define VUELTA goto vuelta
#include "pc_cpu_rap_op.inc"
        case 0x64: case 0x65: case 0x66: if (c->nivel < PCN_386) goto otra;      /* FALLTHROUGH */
        case 0x26: case 0x2E: case 0x36: case 0x3E: {                            /* un prefijo o dos, de segmento y de tamano */
            uint32_t e1 = (uint32_t)(p - c->fbias), o2 = op; int so = -1, t = 0;
            for (int i = 0; i < 2; i++) {
                if (o2 == 0x66) t = 1; else if (o2 == 0x64 || o2 == 0x65) so = (int)o2 - 0x60; else if ((o2 & 0xE7) == 0x26) so = (int)(o2 >> 3 & 3); else break;
                o2 = P8(); if (c->nivel < PCN_386) break;
            }
            c->fp = p; if (t ? NT(una)(c, o2, so) : NS(una)(c, o2, so)) goto vuelta;
            IR(e1); goto otra; }
        default:
        otra:
            c->fp = p; NG(op)(c, op);
            c->o32 = c->a32 = TAM == 4; c->rep = 0; c->sov = -1;
        vuelta:
            p = c->fp; fe = c->fe;
            if (RARO((c->s[PC_CS].attr & 0x4000) != D || (c->fl & PF_T))) return;
            break;
        }
        if (RARO(c->quedan <= 0 || *(volatile uint64_t *)&c->raros)) { c->fp = p; return; }
    }
}
#endif
#undef SOB
#undef SEGDS
#undef OTRA
#undef VUELTA
#undef PA
#undef MAS
#undef IX
#undef IXP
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
