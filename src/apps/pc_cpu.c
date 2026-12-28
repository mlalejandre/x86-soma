/* SOMA_1201_PC_CPU: el procesador x86 de SOMA PC (ver pc_cpu.h). Las instrucciones estan en pc_cpu_op.inc, que se incluye dos
 * veces: con operandos de 16 bits y de 32. Aqui, lo comun: memoria, codigo, banderas, direcciones, segmentos e interrupciones. */
#include "pc_cpu.h"
/* SOMA_1269_MAS_DEPRISA: con los comprobadores de memoria, compilar el bucle rapido tarda 17 s mas, y son treinta pruebas: ahi va solo en las del procesador (-DPCC_PRISA) */
#if defined(__SANITIZE_ADDRESS__) && !defined(PCC_PRISA)
#define PCC_SIN_PRISA
#endif

#define NOINL __attribute__((noinline))
#define INL static inline __attribute__((always_inline))
#define RARO(x) __builtin_expect(!!(x), 0)
#define NADA 0xFFFFFFFFu

/* ---------------------------------------------------------------- las faltas: vuelven a pcc_corre con la instruccion sin hacer */
static NOINL __attribute__((noreturn)) void falta(struct pcc *c, uint32_t vec, uint32_t err)
{
    c->ex_vec = vec; c->ex_err = err | (vec >= PCX_TS && vec <= PCX_GP ? c->ext : 0u); c->ext = 0; c->t = c->tlb[c->cpl == 3];
    if (c->suelta) { void (*s)(void *) = c->suelta; c->suelta = 0; s(c->ctx); }
    SALTO_VE(c->salto);
}

/* ---------------------------------------------------------------- memoria lineal */
void pcc_tlb_vacia(struct pcc *c)
{
    /* Windows la vacia miles de veces por segundo: solo los huecos que se han llenado */
    if (c->tn <= 256) for (uint32_t i = 0; i < c->tn; i++) { struct pcc_tlb *t = &c->tlb[c->tu[i] >> 15][c->tu[i] & (PCC_TLB - 1)]; t->r = t->w = NADA; }
    else for (uint32_t u = 0; u < 2; u++) for (uint32_t i = 0; i < PCC_TLB; i++) c->tlb[u][i].r = c->tlb[u][i].w = NADA;
    c->tn = 0; c->grande = 0;
    for (uint32_t i = 0; i < 32; i++) c->mm[i >> 3][i & 7].pag = NADA;
    uint32_t e = pcc_eip(c);
    c->fp = c->fe = c->fw = 0; c->fbias = (uintptr_t)0 - e;
}
/* SOMA_1208_PC_PROTEGIDO: la paginacion del 386. Las tablas se leen y se marcan (usada, escrita) en la memoria de la maquina */
static uint32_t fis32(struct pcc *c, uint32_t f)
{
    f &= c->a20; const uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, 0); uint32_t v = 0;
    if (p) { __builtin_memcpy(&v, p + (f & 0xFFC), 4); return v; }
    for (uint32_t i = 0; i < 4; i++) v |= (uint32_t)c->lee(c->ctx, f + i) << (8 * i);
    return v;
}
static void fis8_e(struct pcc *c, uint32_t f, uint8_t v) { f &= c->a20; uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, 1); if (p) p[f & 0xFFF] = v; else c->esc(c->ctx, f, v); }
static NOINL uint32_t traduce(struct pcc *c, uint32_t lin, int escribe)
{
    uint32_t us = c->t == c->tlb[1], ef = us << 2 | (escribe ? 2u : 0), pd = (c->cr3 & ~0xFFFu) + (lin >> 22) * 4, e = fis32(c, pd), t;
    if (!(e & 1)) goto no;
    if ((e & 0x80) && c->nivel >= PCN_586 && (c->cr4 & 16)) {      /* pagina de 4 MB */
        c->grande = 1; ef |= 1; if (us ? !(e & 4) || (escribe && !(e & 2)) : escribe && !(e & 2) && (c->cr0 & 0x10000)) goto no;
        if (!(e & 0x20) || (escribe && !(e & 0x40))) fis8_e(c, pd, (uint8_t)(e | 0x20 | (escribe ? 0x40 : 0)));
        return (e & 0xFFC00000u) | (lin & 0x3FFFFF);
    }
    t = fis32(c, (e & ~0xFFFu) + (lin >> 12 & 0x3FF) * 4);
    if (!(t & 1)) goto no;
    ef |= 1;
    if (us ? !(e & t & 4) || (escribe && !(e & t & 2)) : escribe && !(e & t & 2) && c->nivel >= PCN_486 && (c->cr0 & 0x10000)) goto no;
    if (!(e & 0x20)) fis8_e(c, pd, (uint8_t)(e | 0x20));
    if (!(t & 0x20) || (escribe && !(t & 0x40))) fis8_e(c, (e & ~0xFFFu) + (lin >> 12 & 0x3FF) * 4, (uint8_t)(t | 0x20 | (escribe ? 0x40 : 0)));
    return (t & ~0xFFFu) | (lin & 0xFFF);
no: c->cr2 = lin; falta(c, PCX_PF, ef);
}
static inline uint32_t fisica(struct pcc *c, uint32_t lin, int escribe) { return (c->cr0 & 0x80000000u ? traduce(c, lin, escribe) : lin) & c->a20; }
/* la pagina del anfitrion para esa direccion; 0 si hay que ir byte a byte. Rellena la TLB */
static NOINL uint8_t *tlb_busca(struct pcc *c, uint32_t lin, int escribe)
{
    uint32_t pag = lin >> 12, k = (uint32_t)(c->t == c->tlb[1]) * 2 + (uint32_t)(escribe != 0); if (c->mm[k][pag & 7].pag == pag) return 0;
    uint32_t f = fisica(c, lin, escribe);
    struct pcc_tlb *t = &c->t[pag & (PCC_TLB - 1)];
    uint8_t *p = c->pagina(c->ctx, f & ~0xFFFu, escribe);
    if (!p) { if (f >= 0xA0000 && (f < 0xC0000 || f - c->ancho_ini < c->ancho_n || f - c->lin_ini < c->lin_n)) { c->mm[k][pag & 7].pag = pag; c->mm[k][pag & 7].fis = f & ~0xFFFu; } return 0; }
    uintptr_t d = (uintptr_t)p - (lin & ~0xFFFu);
    if ((t->r & t->w) == NADA && c->tn <= 256) { if (c->tn < 256) c->tu[c->tn] = (uint16_t)((pag & (PCC_TLB - 1)) | (c->t == c->tlb[1]) << 15); c->tn++; }
    if (t->d != d) t->r = t->w = NADA;
    t->d = d;
    if (escribe) t->w = pag; else t->r = pag;
    return p + (lin & 0xFFFu);
}
/* tras un dir_l o un dir_e que ha dado 0: la direccion fisica */
static inline uint32_t fis_mm(struct pcc *c, uint32_t lin, int escribe)
{
    uint32_t pag = lin >> 12, k = (uint32_t)(c->t == c->tlb[1]) * 2 + (uint32_t)(escribe != 0);
    return c->mm[k][pag & 7].pag == pag ? c->mm[k][pag & 7].fis | (lin & 0xFFF) : fisica(c, lin, escribe);
}
INL uint8_t *dir_l(struct pcc *c, uint32_t lin)
{
    struct pcc_tlb *t = &c->t[(lin >> 12) & (PCC_TLB - 1)];
    if (__builtin_expect(t->r == lin >> 12, 1)) return (uint8_t *)(t->d + lin);
    return tlb_busca(c, lin, 0);
}
INL uint8_t *dir_e(struct pcc *c, uint32_t lin)
{
    struct pcc_tlb *t = &c->t[(lin >> 12) & (PCC_TLB - 1)];
    if (__builtin_expect(t->w == lin >> 12, 1)) return (uint8_t *)(t->d + lin);
    return tlb_busca(c, lin, 1);
}
uint8_t pcc_l8(struct pcc *c, uint32_t lin)
{
    uint8_t *p = dir_l(c, lin);
    return p ? *p : c->lee(c->ctx, fis_mm(c, lin, 0));
}
void pcc_e8(struct pcc *c, uint32_t lin, uint8_t v)
{
    uint8_t *p = dir_e(c, lin);
    if (p) *p = v; else c->esc(c->ctx, fis_mm(c, lin, 1), v);
}
static NOINL uint32_t ln_lento(struct pcc *c, uint32_t lin, int n)
{
    uint32_t v = 0;
    if (c->ancho_n && (lin & 0xFFF) + (uint32_t)n <= 0x1000 && !dir_l(c, lin)) { uint32_t f = fis_mm(c, lin, 0); if (f - c->ancho_ini < c->ancho_n) return c->lee_n(c->ctx, f, n); }     /* SOMA_1221_PC_VOODOO */
    for (int i = 0; i < n; i++) v |= (uint32_t)pcc_l8(c, lin + (uint32_t)i) << (8 * i);
    return v;
}
static NOINL void en_lento(struct pcc *c, uint32_t lin, uint32_t v, int n)
{
    if ((lin & 0xFFF) + (uint32_t)n > 0x1000) (void)dir_e(c, (lin | 0xFFF) + 1);   /* que falte antes de escribir la mitad */
    else if (c->ancho_n && !dir_e(c, lin)) { uint32_t f = fis_mm(c, lin, 1); if (f - c->ancho_ini < c->ancho_n) { c->esc_n(c->ctx, f, v, n); return; } }
    for (int i = 0; i < n; i++) pcc_e8(c, lin + (uint32_t)i, (uint8_t)(v >> (8 * i)));
}
static inline uint32_t ln(struct pcc *c, uint32_t lin, int n)
{
    if (n == 1) return pcc_l8(c, lin);
    if (__builtin_expect((lin & 0xFFF) <= 0x1000u - (uint32_t)n, 1)) {
        uint8_t *p = dir_l(c, lin);
        if (__builtin_expect(p != 0, 1)) {
            if (n == 2) { uint16_t v; __builtin_memcpy(&v, p, 2); return v; }
            uint32_t v; __builtin_memcpy(&v, p, 4); return v;
        }
    }
    return ln_lento(c, lin, n);
}
static inline void en(struct pcc *c, uint32_t lin, uint32_t v, int n)
{
    if (n == 1) { pcc_e8(c, lin, (uint8_t)v); return; }
    if (__builtin_expect((lin & 0xFFF) <= 0x1000u - (uint32_t)n, 1)) {
        uint8_t *p = dir_e(c, lin);
        if (__builtin_expect(p != 0, 1)) {
            if (n == 2) { uint16_t w = (uint16_t)v; __builtin_memcpy(p, &w, 2); } else __builtin_memcpy(p, &v, 4);
            return;
        }
    }
    en_lento(c, lin, v, n);
}
uint16_t pcc_l16(struct pcc *c, uint32_t lin) { return (uint16_t)ln(c, lin, 2); }
void pcc_e16(struct pcc *c, uint32_t lin, uint16_t v) { en(c, lin, v, 2); }

/* ---------------------------------------------------------------- memoria por segmento y desplazamiento */
static int permite(const struct pcc *c, const struct pcc_seg *s, uint32_t off, int n, int escribe);
static NOINL uint32_t fuera_l(struct pcc *c, int s, uint32_t off, int n)
{
    if (c->nivel >= PCN_286 && permite(c, &c->s[s], off, n, 0)) return ln(c, c->s[s].base + off, n);
    if (c->nivel >= PCN_286) falta(c, s == PC_SS ? PCX_SS : PCX_GP, 0);
    uint32_t v = 0;                                                       /* 8086 y 186: da la vuelta al segmento */
    for (int i = 0; i < n; i++) v |= (uint32_t)pcc_l8(c, c->s[s].base + ((off + (uint32_t)i) & 0xFFFF)) << (8 * i);
    return v;
}
static NOINL void fuera_e(struct pcc *c, int s, uint32_t off, uint32_t v, int n)
{
    if (c->nivel >= PCN_286 && permite(c, &c->s[s], off, n, 1)) { en(c, c->s[s].base + off, v, n); return; }
    if (c->nivel >= PCN_286) falta(c, s == PC_SS ? PCX_SS : PCX_GP, 0);
    for (int i = 0; i < n; i++) pcc_e8(c, c->s[s].base + ((off + (uint32_t)i) & 0xFFFF), (uint8_t)(v >> (8 * i)));
}
INL int cabe(uint64_t tope, uint32_t off, int n) { return __builtin_expect((uint64_t)off + (uint32_t)n <= tope, 1); }
static inline uint32_t lee(struct pcc *c, int s, uint32_t off, int n)
{
    if (!cabe(c->s[s].nr, off, n)) return fuera_l(c, s, off, n);
    return ln(c, c->s[s].base + off, n);
}
static inline void esc(struct pcc *c, int s, uint32_t off, uint32_t v, int n)
{
    if (!cabe(c->s[s].nw, off, n)) { fuera_e(c, s, off, v, n); return; }
    en(c, c->s[s].base + off, v, n);
}
/* leer algo que se va a escribir en el mismo sitio: si no se puede escribir, falta ahora, con las banderas aun sin tocar */
static inline uint32_t leem(struct pcc *c, int s, uint32_t off, int n)
{
    if (!cabe(c->s[s].nw < c->s[s].nr ? c->s[s].nw : c->s[s].nr, off, n)) {
        if (c->nivel >= PCN_286 && !permite(c, &c->s[s], off, n, 1)) falta(c, s == PC_SS ? PCX_SS : PCX_GP, 0);
        return fuera_l(c, s, off, n);
    }
    uint32_t lin = c->s[s].base + off;
    (void)dir_e(c, lin); if (RARO((lin & 0xFFF) + (uint32_t)n > 0x1000)) (void)dir_e(c, (lin | 0xFFF) + 1);      /* SOMA_1285_LAR: y la pagina de al lado: si no, faltaba con las banderas ya cambiadas, y un ADC se repetia con otro acarreo */
    return ln(c, lin, n);
}

/* ---------------------------------------------------------------- el codigo */
INL uint32_t EIP(const struct pcc *c) { return (uint32_t)(c->fp - c->fbias); }
uint32_t pcc_eip(const struct pcc *c) { return EIP(c); }
INL void sin_codigo(struct pcc *c, uint32_t e) { c->fp = c->fe = c->fw = 0; c->fbias = (uintptr_t)0 - e; }
static NOINL void mas_codigo(struct pcc *c)
{
    uint32_t e = EIP(c), lim = c->s[PC_CS].lim;
    if (c->nivel < PCN_286) e &= 0xFFFF;
    if (e > lim) falta(c, PCX_GP, 0);
    uint32_t lin = c->s[PC_CS].base + e, n = 0x1000u - (lin & 0xFFF);
    if (n - 1 > lim - e) n = lim - e + 1;
    uint8_t *p = dir_l(c, lin);
    if (!p) { c->cbuf[0] = c->lee(c->ctx, fisica(c, lin, 0)); p = c->cbuf; n = 1; }
    c->fp = c->fw = (uintptr_t)p; c->fe = c->fp + n; c->fbias = c->fp - e;
    if (p != c->cbuf) {                                                   /* la ventana entera, para los saltos hacia atras */
        uint32_t a = lin & 0xFFF; if (a > e) a = e;
        c->fw -= a;
    }
}
INL uint32_t f8(struct pcc *c)
{
    if (RARO(c->fp >= c->fe)) mas_codigo(c);
    return *(const uint8_t *)c->fp++;
}
INL uint32_t f16(struct pcc *c)
{
    if (__builtin_expect(c->fe - c->fp >= 2 && c->fp, 1)) { uint16_t v; __builtin_memcpy(&v, (const void *)c->fp, 2); c->fp += 2; return v; }
    uint32_t l = f8(c); return l | f8(c) << 8;
}
INL uint32_t f32(struct pcc *c)
{
    if (__builtin_expect(c->fe - c->fp >= 4 && c->fp, 1)) { uint32_t v; __builtin_memcpy(&v, (const void *)c->fp, 4); c->fp += 4; return v; }
    uint32_t l = f16(c); return l | f16(c) << 16;
}
INL uint32_t s_ext16(uint32_t v) { return (uint32_t)(int32_t)(int16_t)v; }
INL uint32_t s8(struct pcc *c) { return (uint32_t)(int32_t)(int8_t)f8(c); }
/* un salto dentro del segmento */
static inline void salta(struct pcc *c, uint32_t e)
{
    if (RARO(e > c->s[PC_CS].lim)) { if (c->nivel >= PCN_286) falta(c, PCX_GP, 0); e &= 0xFFFF; }
    uintptr_t p = c->fbias + e;
    if (__builtin_expect(p - c->fw < c->fe - c->fw, 1)) c->fp = p;
    else sin_codigo(c, e);
}

/* ---------------------------------------------------------------- banderas */
INL uint32_t CF(const struct pcc *c) { return c->aux >> 31; }
INL uint32_t OF(const struct pcc *c) { return ((c->aux >> 31) ^ (c->aux >> 30)) & 1; }
INL uint32_t ZF(const struct pcc *c) { return c->rz == 0; }
INL uint32_t SF(const struct pcc *c) { return c->rs >> 31; }
INL uint32_t AF(const struct pcc *c) { return (c->aux >> 3) & 1; }
INL uint32_t PF(const struct pcc *c) { uint32_t v = c->rp & 0xFF; v ^= v >> 4; return (0x9669u >> (v & 15)) & 1; }
INL uint32_t aux_de(uint32_t cf, uint32_t of, uint32_t af) { return cf << 31 | (cf ^ of) << 30 | af << 3; }
INL void pon_cf(struct pcc *c, uint32_t cf) { c->aux = aux_de(cf, OF(c), AF(c)); }
uint32_t pcc_flags(const struct pcc *c)
{
    uint32_t f = c->fl | 2 | CF(c) | PF(c) << 2 | AF(c) << 4 | ZF(c) << 6 | SF(c) << 7 | OF(c) << 11;
    if (c->nivel <= PCN_186) f |= 0xF000;
    return f;
}
void pcc_flags_pon(struct pcc *c, uint32_t f)
{
    uint32_t m = PF_T | PF_I | PF_D;
    if (c->nivel == PCN_286 && (c->cr0 & 1)) m |= PF_IOPL | PF_NT;      /* en modo real, los del 286 siempre a cero: asi se le reconoce */
    if (c->nivel >= PCN_386) m |= PF_IOPL | PF_NT | PF_RF | PF_VM;
    if (c->nivel >= PCN_486) m |= PF_AC | PF_ID;
    c->fl = f & m;
    c->rz = !(f & PF_Z); c->rs = (f & PF_S) ? 0x80000000u : 0; c->rp = (f & PF_P) ? 0 : 1;
    c->aux = aux_de(f & 1, (f >> 11) & 1, (f >> 4) & 1);
}
INL void szp(struct pcc *c, uint32_t r, int n)
{
    uint32_t v = n == 1 ? (uint32_t)(int32_t)(int8_t)r : n == 2 ? (uint32_t)(int32_t)(int16_t)r : r;
    uint64_t p = v | (uint64_t)v << 32; __builtin_memcpy(&c->rz, &p, 8); c->rp = v;
}
/* de un vector de acarreos (bit i: el que sale del bit i) a aux */
INL uint32_t aux_v(uint32_t v, int n) { return ((v << (32 - 8 * n)) & 0xC0000000u) | (v & 8); }
INL uint32_t suma(struct pcc *c, uint32_t a, uint32_t b, uint32_t cin, int n)
{
    uint32_t r = a + b + cin;
    c->aux = aux_v((a & b) | ((a | b) & ~r), n); szp(c, r, n);
    return r;
}
INL uint32_t resta(struct pcc *c, uint32_t a, uint32_t b, uint32_t cin, int n)
{
    uint32_t r = a - b - cin;
    c->aux = aux_v((~a & b) | ((~a | b) & r), n); szp(c, r, n);
    return r;
}
INL uint32_t logica(struct pcc *c, uint32_t r, int n) { c->aux = 0; szp(c, r, n); return r; }
static inline uint32_t alu(struct pcc *c, uint32_t op, uint32_t a, uint32_t b, int n)
{
    switch (op & 7) {
    case 0: return suma(c, a, b, 0, n);
    case 1: return logica(c, a | b, n);
    case 2: return suma(c, a, b, CF(c), n);
    case 3: return resta(c, a, b, CF(c), n);
    case 4: return logica(c, a & b, n);
    case 6: return logica(c, a ^ b, n);
    default: return resta(c, a, b, 0, n);
    }
}
INL uint32_t incr(struct pcc *c, uint32_t a, int n) { uint32_t cf = CF(c), r = suma(c, a, 1, 0, n); pon_cf(c, cf); return r; }
INL uint32_t decr(struct pcc *c, uint32_t a, int n) { uint32_t cf = CF(c), r = resta(c, a, 1, 0, n); pon_cf(c, cf); return r; }
INL int cond(const struct pcc *c, uint32_t k)
{
    uint32_t v;
    switch ((k >> 1) & 7) {
    case 0: v = OF(c); break;
    case 1: v = CF(c); break;
    case 2: v = ZF(c); break;
    case 3: v = CF(c) | ZF(c); break;
    case 4: v = SF(c); break;
    case 5: v = PF(c); break;
    case 6: v = SF(c) ^ OF(c); break;
    default: v = ZF(c) | (SF(c) ^ OF(c)); break;
    }
    return (int)(v ^ (k & 1));
}
/* rotaciones y desplazamientos (grupo 2) */
static uint32_t gira(struct pcc *c, uint32_t op, uint32_t v, uint32_t k, int n)
{
    uint32_t w = (uint32_t)n * 8, cf, of, msb = w - 1, m = n == 4 ? NADA : (1u << w) - 1, r;
    if (c->nivel >= PCN_186) k &= 31;
    if (!k) return v;
    v &= m;
    if (n == 1 && k > 8 && !(k & 7) && c->nivel == PCN_386 && (op & 7) >= 4 && (op & 7) != 7) k = 8;   /* asi lo hace el 386 */
    switch (op & 7) {
    case 0: { uint32_t j = k & (w - 1); r = j ? ((v << j) | (v >> (w - j))) & m : v; cf = r & 1; of = cf ^ (r >> msb); c->aux = aux_de(cf, of & 1, AF(c)); return r; }
    case 1: { uint32_t j = k & (w - 1); r = j ? ((v >> j) | (v << (w - j))) & m : v; cf = r >> msb; of = cf ^ (r >> (msb - 1)); c->aux = aux_de(cf & 1, of & 1, AF(c)); return r; }
    case 2: case 3: {
        uint32_t t = k % (w + 1); uint64_t x = (uint64_t)CF(c) << w | v, mm = ((uint64_t)1 << (w + 1)) - 1;
        if (t) x = (op & 1) ? ((x >> t) | (x << (w + 1 - t))) & mm : ((x << t) | (x >> (w + 1 - t))) & mm;
        r = (uint32_t)x & m; cf = (uint32_t)(x >> w) & 1;
        of = (op & 1) ? (r >> msb) ^ (r >> (msb - 1)) : cf ^ (r >> msb);
        c->aux = aux_de(cf, of & 1, AF(c)); return r; }
    case 5: r = k >= w ? 0 : v >> k; cf = k > w ? 0 : (v >> (k - 1)) & 1; of = (r >> msb) ^ (r >> (msb - 1)); break;
    case 7: { int32_t x = n == 1 ? (int8_t)v : n == 2 ? (int16_t)v : (int32_t)v; uint32_t j = k > 31 ? 31 : k;
        r = (uint32_t)(x >> j) & m; cf = (uint32_t)(x >> (k > 32 ? 31 : k - 1)) & 1; of = 0; break; }
    default: { uint64_t x = k > 32 ? 0 : (uint64_t)v << k; r = (uint32_t)x & m; cf = (uint32_t)(x >> w) & 1; of = cf ^ (r >> msb); break; }   /* SHL (y el 6, igual) */
    }
    szp(c, r, n); c->aux = aux_de(cf, of & 1, 0);
    return r;
}

/* ---------------------------------------------------------------- registros y direcciones */
#define R8(i)  c->r[(i) & 3].b[((i) >> 2) & 1]
#define R16(i) c->r[(i) & 7].w
#define R32(i) c->r[(i) & 7].d
#define AL c->r[PC_AX].b[0]
#define AH c->r[PC_AX].b[1]
#define AX c->r[PC_AX].w
#define DX c->r[PC_DX].w
#define CL c->r[PC_CX].b[0]
INL uint32_t segm(const struct pcc *c, uint32_t s) { return c->sov >= 0 ? (uint32_t)c->sov : s; }
/* la direccion efectiva de un ModRM con mod != 3; deja el segmento en eas */
static inline uint32_t ea(struct pcc *c, uint32_t m)
{
    uint32_t a, s = PC_DS;
    if (!c->a32) {
        switch (m & 7) {
        case 0: a = (uint32_t)R16(PC_BX) + R16(PC_SI); break;
        case 1: a = (uint32_t)R16(PC_BX) + R16(PC_DI); break;
        case 2: a = (uint32_t)R16(PC_BP) + R16(PC_SI); s = PC_SS; break;
        case 3: a = (uint32_t)R16(PC_BP) + R16(PC_DI); s = PC_SS; break;
        case 4: a = R16(PC_SI); break;
        case 5: a = R16(PC_DI); break;
        case 6: if (m < 0x40) { a = f16(c); break; } a = R16(PC_BP); s = PC_SS; break;
        default: a = R16(PC_BX); break;
        }
        if (m >= 0x80) a += f16(c); else if (m >= 0x40) a += s8(c);
        a &= 0xFFFF;
    } else {
        uint32_t b = m & 7;
        if (b == 4) {
            uint32_t i = f8(c); b = i & 7;
            if (b == 5 && m < 0x40) a = f32(c); else { a = R32(b); if (((i >> 3) & 7) == 4) a <<= i >> 6; if (b == 4 || b == 5) s = PC_SS; }   /* sin indice, la escala va a la base: no documentado; asi el 386 */
            if (((i >> 3) & 7) != 4) a += R32(i >> 3) << (i >> 6);
        } else if (b == 5 && m < 0x40) a = f32(c);
        else { a = R32(b); if (b == 5) s = PC_SS; }
        if (m >= 0x80) a += f32(c); else if (m >= 0x40) a += s8(c);
    }
    c->eas = (uint8_t)segm(c, s);
    return a;
}

/* ---------------------------------------------------------------- pila */
#define SPM (c->s[PC_SS].attr & 0x4000 ? NADA : 0xFFFFu)
INL void sp_pon(struct pcc *c, uint32_t v) { if (c->s[PC_SS].attr & 0x4000) c->r[PC_SP].d = v; else c->r[PC_SP].w = (uint16_t)v; }
static inline void push(struct pcc *c, uint32_t v, int n) { uint32_t sp = (c->r[PC_SP].d - (uint32_t)n) & SPM; esc(c, PC_SS, sp, v, n); sp_pon(c, sp); }
static inline uint32_t pop(struct pcc *c, int n) { uint32_t sp = c->r[PC_SP].d & SPM, v = lee(c, PC_SS, sp, n); sp_pon(c, sp + (uint32_t)n); return v; }
/* lo que hay k bytes mas arriba, sin sacarlo */
static inline uint32_t pila(struct pcc *c, uint32_t k, int n) { return lee(c, PC_SS, (c->r[PC_SP].d + k) & SPM, n); }

#include "pc_cpu_prot.inc"
void pcc_salta_a(struct pcc *c, uint16_t cs, uint32_t eip) { carga_real(c, PC_CS, cs); sin_codigo(c, eip); }

/* c->excep: 1, la falta; 2, otra al entregarla. Dos que se estorban son una falta doble; si no, va la segunda. A la tercera la CPU se apaga (pcc_corre) */
static int pesada(uint32_t v) { return v == PCX_DE || (v >= PCX_TS && v <= PCX_GP); }
static NOINL void entrega_falta(struct pcc *c)
{
    uint32_t v = c->ex_vec, e = c->ex_err;
    if (c->excep > 1 && (v == PCX_DF || !(c->cr0 & 1) || (pesada(c->ex_ant) && pesada(v)) || (c->ex_ant == PCX_PF && (pesada(v) || v == PCX_PF)))) { v = PCX_DF; e = 0; }
    c->ex_ant = (uint8_t)v;
    /* los 8086 y 186 vuelven de la division a la instruccion siguiente; desde el 286, a la que falto */
    interrumpe(c, v, v == PCX_DE && c->nivel < PCN_286 ? EIP(c) : c->eip0, v == PCX_DF || (v >= PCX_TS && v <= PCX_PF) ? I_FALTA_ERR : I_FALTA, e);
    c->excep = 0;
}

/* ---------------------------------------------------------------- lo que no depende del tamano del operando */
static uint32_t puerto_l(struct pcc *c, uint32_t p, int n) { if (RARO(c->cr0 & 1)) mira_puerto(c, p & 0xFFFF, n); return c->ent(c->ctx, (uint16_t)p, n); }
static void puerto_e(struct pcc *c, uint32_t p, uint32_t v, int n) { if (RARO(c->cr0 & 1)) mira_puerto(c, p & 0xFFFF, n); c->sal(c->ctx, (uint16_t)p, v, n); }
static void op_daa(struct pcc *c, int das)
{
    uint32_t a = AL, cf = CF(c), af = AF(c), r = a, k = 0;
    if ((a & 15) > 9 || af) { k = 6; af = 1; }
    if (a > 0x99 || cf) { k += 0x60; cf = 1; }
    else if (das && k && a < 6) cf = 1;                                    /* el acarreo de restar 6 */
    else cf = 0;
    r = (das ? a - k : a + k) & 0xFF;
    uint32_t of = das ? ((a ^ k) & (a ^ r)) >> 7 : ((a ^ r) & (k ^ r)) >> 7;
    AL = (uint8_t)r; szp(c, r, 1); c->aux = aux_de(cf, of & 1, af);
}
static void op_aaa(struct pcc *c, int aas)
{
    uint32_t si = (AL & 15) > 9 || AF(c), a0 = AL, r = a0;
    if (si) {
        if (c->nivel >= PCN_286) { AX = (uint16_t)(aas ? AX - 0x106 : AX + 0x106); r = AL; }
        else { AL = (uint8_t)(aas ? AL - 6 : AL + 6); AH = (uint8_t)(aas ? AH - 1 : AH + 1); r = AL; }
    }
    szp(c, r, 1); c->aux = aux_de(si, 0, si);
    AL &= 15;
}
static void op_mul8(struct pcc *c, uint32_t b, int s)
{
    uint32_t r = s ? (uint32_t)((int32_t)(int8_t)AL * (int8_t)b) : (uint32_t)AL * (b & 0xFF);
    AX = (uint16_t)r; uint32_t x = s ? (r & 0xFFFF) != ((uint32_t)(int32_t)(int8_t)r & 0xFFFF) : (r >> 8) != 0;
    szp(c, r, 1); c->aux = aux_de(x, x, 0);
}
static void op_div8(struct pcc *c, uint32_t b, int s)
{
    if (!(b & 0xFF)) falta(c, PCX_DE, 0);
    if (!s) { uint32_t q = AX / b; if (q > 0xFF) falta(c, PCX_DE, 0); uint32_t m = AX % b; AL = (uint8_t)q; AH = (uint8_t)m; if (c->nivel >= PCN_386) (void)resta(c, (m + (q & 1 ? b : 0)) & 0xFF, b, 0, 1); return; }      /* SOMA_1287_BANDERAS: ver N(div) */
    int32_t a = (int16_t)AX, d = (int8_t)b, q = a / d, m = a % d;
    if (q > 127 || q < -128 || (q == -128 && c->nivel < PCN_186)) falta(c, PCX_DE, 0);
    AL = (uint8_t)q; AH = (uint8_t)m;
}
static __attribute__((noreturn)) NOINL void ilegal(struct pcc *c) { falta(c, PCX_UD, 0); }
/* cuantas vueltas de un REP se hacen de una vez: las que queden del tramo */
INL uint32_t vueltas(const struct pcc *c, uint32_t n) { uint32_t q = c->quedan > 1 ? (uint32_t)c->quedan : 1; return n < q ? n : q; }

/* LOCK, desde el 386, solo vale con las instrucciones que leen y escriben memoria; con las demas, instruccion ilegal */
static NOINL int lock_vale(struct pcc *c)
{
    uint32_t e = EIP(c), op, m; int si = 0;
    do op = f8(c); while (op == 0x66 || op == 0x67 || op == 0x26 || op == 0x2E || op == 0x36 || op == 0x3E || op == 0x64 || op == 0x65 || op == 0xF2 || op == 0xF3 || op == 0xF0);
    if (op < 0x38 && (op & 7) < 2) { m = f8(c); si = m < 0xC0; }
    else if (op >= 0x80 && op <= 0x83) { m = f8(c); si = m < 0xC0 && ((m >> 3) & 7) != 7; }
    else if (op == 0x86 || op == 0x87) { m = f8(c); si = m < 0xC0; }
    else if (op == 0xF6 || op == 0xF7) { m = f8(c); si = m < 0xC0 && (((m >> 3) & 7) == 2 || ((m >> 3) & 7) == 3); }
    else if (op == 0xFE || op == 0xFF) { m = f8(c); si = m < 0xC0 && ((m >> 3) & 7) < 2; }
    else if (op == 0x0F) {
        op = f8(c); m = f8(c);
        si = m < 0xC0 && (op == 0xAB || op == 0xB3 || op == 0xBB || (op == 0xBA && ((m >> 3) & 7) > 4) || (c->nivel >= PCN_486 && (op == 0xB0 || op == 0xB1 || op == 0xC0 || op == 0xC1 || op == 0xC7)));
    }
    sin_codigo(c, e);
    return si;
}

#include "pc_cpu_fpu.inc"
#include "pc_cpu_mmx.inc"
/* LOADALL del 286 (0F 05), que usan HIMEM, RAMDRIVE y los extensores de entonces: todo el estado, de 000800h */
static void loadall(struct pcc *c)
{
    static const uint8_t R[8] = { 0x34, 0x32, 0x30, 0x2E, 0x2C, 0x2A, 0x28, 0x26 }, S[4] = { 0x24, 0x22, 0x20, 0x1E }, D[4] = { 0x36, 0x3C, 0x42, 0x48 }; uint8_t b[0x66];
    for (uint32_t i = 0; i < sizeof b; i++) b[i] = pcc_l8(c, 0x800 + i);
#define W(o) ((uint32_t)b[o] | (uint32_t)b[(o) + 1] << 8)
#define CACHE(q, o) do { (q).base = W(o) | (uint32_t)b[(o) + 2] << 16; (q).attr = b[(o) + 3]; (q).lim = W((o) + 4); } while (0)
    c->cr0 = (c->cr0 & 1) | (W(6) & 15) | 0x10; for (int i = 0; i < 8; i++) c->r[i].w = (uint16_t)W(R[i]);
    for (int i = 0; i < 4; i++) { c->s[i].sel = (uint16_t)W(S[i]); CACHE(c->s[i], D[i]); }
    c->gdt.base = W(0x4E) | (uint32_t)b[0x50] << 16; c->gdt.lim = (uint16_t)W(0x52); c->idt.base = W(0x5A) | (uint32_t)b[0x5C] << 16; c->idt.lim = (uint16_t)W(0x5E);
    c->ldt.sel = (uint16_t)W(0x1C); CACHE(c->ldt, 0x54); c->tr.sel = (uint16_t)W(0x16); CACHE(c->tr, 0x60);
#undef W
#undef CACHE
    pcc_flags_pon(c, (uint32_t)b[0x18] | (uint32_t)b[0x19] << 8); pon_cpl(c, c->cr0 & 1 ? c->s[PC_SS].attr >> 5 & 3 : 0); derechos_todos(c); sin_codigo(c, (uint32_t)b[0x1A] | (uint32_t)b[0x1B] << 8);
}
/* SOMA_1213_PC_PENTIUM: lo que trajeron el 486 y el Pentium */
static void cpuid(struct pcc *c)
{
    uint32_t n = c->r[PC_AX].d, p = c->nivel >= PCN_586;
    if (!n) { c->r[PC_AX].d = 1; c->r[PC_BX].d = 0x756E6547; c->r[PC_DX].d = 0x49656E69; c->r[PC_CX].d = 0x6C65746E; return; }     /* GenuineIntel */
    /* las senas: 486 DX2 y Pentium a 133. Lo que dice tener es lo que tiene: x87; y el Pentium, puntos de E/S (DE), paginas de 4 MB, RDTSC, MSR y CMPXCHG8B */
    c->r[PC_AX].d = c->nivel >= PCN_586M ? 0x0543 : p ? 0x052C : 0x0435; c->r[PC_BX].d = c->r[PC_CX].d = 0; c->r[PC_DX].d = c->nivel >= PCN_586M ? 0x80013D : p ? 0x13D : 1;
}
static uint64_t tsc(struct pcc *c) { return (c->ciclos ? c->ciclos(c->ctx) : c->hechas - (uint64_t)c->quedan) + c->tsc_mas; }
static void pon_edxeax(struct pcc *c, uint64_t v) { c->r[PC_AX].d = (uint32_t)v; c->r[PC_DX].d = (uint32_t)(v >> 32); }
static void msr(struct pcc *c, int escribe)
{
    uint32_t n = c->r[PC_CX].d; if (c->cpl) falta(c, PCX_GP, 0);
    if (n > 0x13 || n == 3 || n == 10 || n == 15) falta(c, PCX_GP, 0);                        /* los del Pentium */
    if (!escribe) pon_edxeax(c, n == 0x10 ? tsc(c) : 0);
    else if (n == 0x10) { c->tsc_mas = 0; c->tsc_mas = (c->r[PC_AX].d | (uint64_t)c->r[PC_DX].d << 32) - tsc(c); }
}
static void pon_cr4(struct pcc *c, uint32_t v) { if (v & (c->nivel >= PCN_586M ? ~0x17Fu : c->nivel >= PCN_586 ? ~0x7Fu : NADA)) falta(c, PCX_GP, 0); c->cr4 = v; pcc_tlb_vacia(c); }
/* DR4 y DR5 son otros nombres de DR6 y DR7, menos en un Pentium con CR4.DE */
static uint32_t cual_dr(struct pcc *c, uint32_t n) { if (n == 4 || n == 5) { if (c->cr4 & 8) falta(c, PCX_UD, 0); return n + 2; } return n; }
/* una pagina menos en la TLB; con paginas de 4 MB, toda */
static void invlpg(struct pcc *c, uint32_t lin)
{
    if (c->grande) { pcc_tlb_vacia(c); return; }
    for (int i = 0; i < 2; i++) { struct pcc_tlb *t = &c->tlb[i][lin >> 12 & (PCC_TLB - 1)]; t->r = t->w = NADA; }
    for (int i = 0; i < 4; i++) c->mm[i][lin >> 12 & 7].pag = NADA;
    if (((c->fp - c->fbias + c->s[PC_CS].base) ^ lin) >> 12 == 0) sin_codigo(c, EIP(c));
}
/* SOMA_1282_WINDOWS_APM: esta instruccion esta en la ROM de la BIOS? En modo real, en F000; un sistema con paginas la ve donde quiere: Windows 95, en C00Fxxxx. Mandan las paginas */
static NOINL int en_bios(struct pcc *c)
{
    uint32_t b = c->s[PC_CS].base; if (b == 0xF0000) return 1;
    return (c->cr0 & 1) && fisica(c, b + c->eip0, 0) >> 16 == 0xF;
}
static void op_16(struct pcc *c, uint32_t op);
static void op_32(struct pcc *c, uint32_t op);

#define TAM 2
#define UW uint16_t
#define SW int16_t
#define UD uint32_t
#define SD int32_t
#define RW(i) c->r[(i) & 7].w
#define FW f16(c)
#define N(x) x##_16
#include "pc_cpu_op.inc"
#undef TAM
#undef UW
#undef SW
#undef UD
#undef SD
#undef RW
#undef FW
#undef N
#define TAM 4
#define UW uint32_t
#define SW int32_t
#define UD uint64_t
#define SD int64_t
#define RW(i) c->r[(i) & 7].d
#define FW f32(c)
#define N(x) x##_32
#include "pc_cpu_op.inc"
#ifndef PCC_SIN_PRISA
#undef TAM
#undef UW
#undef SW
#undef UD
#undef SD
#undef RW
#undef FW
#undef N
/* SOMA_1278_VENTANAS: tras un prefijo: operandos de 32 o 16 bits, con direcciones de 32 o 16 */
#define UNA
#define TAM 4
#define UW uint32_t
#define SW int32_t
#define RW(i) c->r[(i) & 7].d
#define ADR 4
#define N(x) x##_3232
#define NG(x) x##_32
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#define TAM 2
#define UW uint16_t
#define SW int16_t
#define RW(i) c->r[(i) & 7].w
#define ADR 4
#define N(x) x##_1632
#define NG(x) x##_16
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#define TAM 4
#define UW uint32_t
#define SW int32_t
#define RW(i) c->r[(i) & 7].d
#define ADR 2
#define N(x) x##_3216
#define NG(x) x##_32
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#define TAM 2
#define UW uint16_t
#define SW int16_t
#define RW(i) c->r[(i) & 7].w
#define ADR 2
#define N(x) x##_1616
#define NG(x) x##_16
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#undef UNA
#define TAM 4
#define UW uint32_t
#define SW int32_t
#define RW(i) c->r[(i) & 7].d
#define ADR 4
#define N(x) x##_r32
#define NG(x) x##_32
#define NS(x) x##_3232
#define NT(x) x##_1632
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#undef NS
#undef NT
#define TAM 2
#define UW uint16_t
#define SW int16_t
#define RW(i) c->r[(i) & 7].w
#define ADR 2
#define N(x) x##_r16
#define NG(x) x##_16
#define NS(x) x##_1616
#define NT(x) x##_3216
#include "pc_cpu_rap.inc"
#undef TAM
#undef UW
#undef SW
#undef RW
#undef NG
#undef N
#undef ADR
#undef NS
#undef NT
#endif

/* ---------------------------------------------------------------- el bucle */
void pcc_reinicia(struct pcc *c, int nivel)
{
    for (int i = 0; i < 8; i++) c->r[i].d = 0;
    for (int i = 0; i < 6; i++) { c->s[i].sel = 0; c->s[i].base = 0; c->s[i].lim = 0xFFFF; c->s[i].attr = 0x93; c->s[i].nr = c->s[i].nw = 0x10000; }
    __builtin_memset(&c->ldt, 0, sizeof c->ldt); __builtin_memset(&c->tr, 0, sizeof c->tr); c->cpl = c->ext = c->ex_ant = 0;
    __builtin_memset(&c->fpu, 0, sizeof c->fpu); c->fpu.cw = 0x37F; c->x87 = nivel >= PCN_386; c->ferr = 0; c->t = c->tlb[0];
    c->nivel = (uint8_t)nivel; c->fl = 0; c->rz = 1; c->rs = 0; c->rp = 1; c->aux = 0;
    c->parado = c->sombra = c->muerto = c->excep = c->intr = c->pide_salir = 0; c->sov = -1; c->rep = 0;
    c->cr0 = nivel >= PCN_486 ? 0x60000010u : nivel >= PCN_386 ? 0x10u : 0; c->cr2 = c->cr3 = c->cr4 = 0;
    for (int i = 0; i < 8; i++) c->dr[i] = 0;
    c->tsc_mas = 0;
    c->gdt.base = c->idt.base = 0; c->gdt.lim = 0xFFFF; c->idt.lim = 0x3FF;
    c->a20 = nivel >= PCN_386 ? NADA : nivel == PCN_286 ? 0xFFFFFFu : 0xFFFFFu;
    if (nivel >= PCN_386) c->r[PC_DX].d = nivel == PCN_386 ? 0x0308 : nivel == PCN_486 ? 0x0435 : nivel == PCN_586 ? 0x052C : 0x0543;
    if (nivel >= PCN_286) pcc_salta_a(c, 0xF000, 0xFFF0); else pcc_salta_a(c, 0xFFFF, 0);
    c->tn = 0xFFFF; pcc_tlb_vacia(c);
}
/* aparte de pcc_corre: quien hace SALTO_PON no puede llevar nada suyo en registros */
static NOINL void tramo(struct pcc *c)
{
    if (c->excep) entrega_falta(c);
    while (c->quedan > 0) {
        if (RARO(c->muerto)) return;                                      /* antes de atender nada: si no, con una interrupcion esperando, faltaba sin fin */
        if (RARO(c->intr) && (c->fl & PF_I) && !c->sombra) {
            int v = c->acepta(c->ctx);
            if (v >= 0) { c->parado = 0; c->eip0 = EIP(c); interrumpe(c, (uint32_t)v, c->eip0, I_FUERA, 0); }
        }
        if (RARO(c->parado | c->muerto | c->pide_salir)) return;
        uint32_t tf = c->fl & PF_T;
#ifndef PCC_SIN_PRISA                                                       /* tests/test_pc_deprisa_1269.c: el camino de siempre, para comparar */
        if (__builtin_expect(!tf && !c->raros && c->nivel >= PCN_286, 1)) { if (c->s[PC_CS].attr & 0x4000) deprisa_r32(c); else deprisa_r16(c); continue; }
#endif
        c->sombra = 0;
        c->eip0 = EIP(c); c->sov = -1; c->rep = 0;
        c->quedan--;
        if (c->s[PC_CS].attr & 0x4000) { c->o32 = c->a32 = 1; op_32(c, f8(c)); }
        else { c->o32 = c->a32 = 0; op_16(c, f8(c)); }
        if (RARO(tf) && !c->sombra) { c->dr[6] |= 0x4000; interrumpe(c, PCX_DB, EIP(c), I_FALTA, 0); }
    }
}
int pcc_vedado(struct pcc *c, uint32_t p)
{
    if (!(c->cr0 & 1) || !(c->fl & PF_VM) || !(c->tr.attr & 8) || c->tr.lim < 0x67) return 0;
    uint32_t o = sis_l(c, c->tr.base + 0x66, 2) + (p >> 3); return o > c->tr.lim || (sis_l(c, c->tr.base + o, 1) >> (p & 7) & 1);
}
int NOINL pcc_corre(struct pcc *c, int n)
{
    c->quedan = n; c->excep = 0; c->pide_salir = 0;
    if (SALTO_PON(c->salto)) {                                            /* una falta: la entrega tramo, y si falta otra vez, vuelve aqui */
        c->parado = 0;
        if (++c->excep > 2) { c->excep = 0; c->muerto = 1; sin_codigo(c, c->eip0); }
    }
    tramo(c);
    int h = n - (c->quedan > 0 ? c->quedan : 0);
    c->hechas += (uint64_t)h;
    return h;
}
