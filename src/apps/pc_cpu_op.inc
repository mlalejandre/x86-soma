/* SOMA_1201_PC_CPU: las instrucciones, con operandos de TAM bytes (2 o 4). Lo incluye pc_cpu.c dos veces. */
#define EA   uint32_t m = f8(c), a = m < 0xC0 ? ea(c, m) : 0; (void)a
#define REG  (m >= 0xC0)
#define L8() (REG ? R8(m) : lee(c, c->eas, a, 1))
#define M8() (REG ? R8(m) : leem(c, c->eas, a, 1))
#define E8(v) do { uint32_t v_ = (v); if (REG) R8(m) = (uint8_t)v_; else esc(c, c->eas, a, v_, 1); } while (0)
#define LW() (REG ? RW(m) : lee(c, c->eas, a, TAM))
#define MW() (REG ? RW(m) : leem(c, c->eas, a, TAM))
#define EW(v) do { uint32_t v_ = (v); if (REG) RW(m) = (UW)v_; else esc(c, c->eas, a, v_, TAM); } while (0)
#define G    ((m >> 3) & 7)
#define BITS (TAM * 8u)
#define MIP(e) (TAM == 2 ? (e) & 0xFFFFu : (e))
#define MAS(k) (c->a32 ? a + (k) : (a + (k)) & 0xFFFFu)      /* k bytes mas alla en la misma direccion */
#define SOLO(n) do { if (c->nivel < (n)) ilegal(c); } while (0)

static inline void N(div)(struct pcc *c, uint32_t b, int s)
{
    UD a = (UD)c->r[PC_DX].d << BITS;
    if (TAM == 2) a = (UD)((uint32_t)DX << 16 | AX); else a |= c->r[PC_AX].d;
    if (!(UW)b) falta(c, PCX_DE, 0);
    if (!s) {
        UD q = a / (UW)b;
        if (q >> BITS) falta(c, PCX_DE, 0);
        UW m = (UW)(a % (UW)b); RW(PC_DX) = m; RW(PC_AX) = (UW)q;
        /* SOMA_1287_BANDERAS: los manuales las dan por indefinidas, pero un 386 deja las de la ultima resta del divisor (igual en 1.708 divisiones de uno de verdad). Con ellas
         * distinguian los programas un Intel de un Cyrix o un NexGen, que las dejan como estaban */
        if (c->nivel >= PCN_386) (void)resta(c, (UW)(m + (q & 1 ? (UW)b : 0)), (UW)b, 0, TAM);
    } else {
        /* con valores absolutos: el minimo entre -1 no cabe en el tipo */
        int na = (int)(a >> (2 * BITS - 1)), nb = (int)((UW)b >> (BITS - 1));
        UD ua = na ? (UD)0 - a : a; UW ub = nb ? (UW)(0u - (UW)b) : (UW)b;
        UD q = ua / ub; UW r = (UW)(ua % ub);
        UD max = ((UD)1 << (BITS - 1)) - (na == nb ? 1 : 0);
        if (c->nivel < PCN_186) max = ((UD)1 << (BITS - 1)) - 1;
        if (q > max) falta(c, PCX_DE, 0);
        RW(PC_AX) = (UW)(na != nb ? 0u - (UW)q : (UW)q); RW(PC_DX) = (UW)(na ? 0u - r : r);
    }
}
static inline void N(mul)(struct pcc *c, uint32_t b, int s)
{
    UD r = s ? (UD)((SD)(SW)RW(PC_AX) * (SW)b) : (UD)RW(PC_AX) * (UW)b;
    RW(PC_AX) = (UW)r; RW(PC_DX) = (UW)(r >> BITS);
    uint32_t x = s ? r != (UD)(SD)(SW)r : (r >> BITS) != 0;
    szp(c, (uint32_t)(UW)r, TAM); c->aux = aux_de(x, x, 0);
}
static inline uint32_t N(imul)(struct pcc *c, uint32_t x, uint32_t y)
{
    UD r = (UD)((SD)(SW)x * (SW)y);
    uint32_t o = r != (UD)(SD)(SW)r;
    szp(c, (uint32_t)(UW)r, TAM); c->aux = aux_de(o, o, 0);
    return (uint32_t)(UW)r;
}

/* ---- cadenas: op 0 MOVS, 1 STOS, 2 LODS, 3 CMPS, 4 SCAS, 5 INS, 6 OUTS; t bytes por vuelta */
static NOINL void N(cadena)(struct pcc *c, int op, int t)
{
    uint32_t am = c->a32 ? NADA : 0xFFFFu, d = c->fl & PF_D ? (uint32_t)-t : (uint32_t)t, s = segm(c, PC_DS);
    uint32_t si = c->r[PC_SI].d & am, di = c->r[PC_DI].d & am, cx = 1, k = 1, hechas = 0;
    int rep = c->rep;
    if (rep) {
        cx = c->r[PC_CX].d & am;
        if (!cx) return;
        k = vueltas(c, cx);
    }
#define GUARDA() do { \
        if (c->a32) { c->r[PC_SI].d = si; c->r[PC_DI].d = di; if (rep) c->r[PC_CX].d = cx; } \
        else { c->r[PC_SI].w = (uint16_t)si; c->r[PC_DI].w = (uint16_t)di; if (rep) c->r[PC_CX].w = (uint16_t)cx; } } while (0)
    /* lo corriente, de un golpe: hacia delante, dentro de una pagina, de memoria a memoria */
    if (rep && op <= 1 && !(c->fl & PF_D)) {
        while (k) {
            uint32_t ld = c->s[PC_ES].base + di, n = (0x1000u - (ld & 0xFFF)) / (uint32_t)t, ls = 0;
            if (op == 0) { ls = c->s[s].base + si; uint32_t q = (0x1000u - (ls & 0xFFF)) / (uint32_t)t; if (q < n) n = q; }
            if (k < n) n = k;
            uint32_t b = n * (uint32_t)t;
            if (n < 2 || !cabe(c->s[PC_ES].nw, di, (int)b) || (op == 0 && !cabe(c->s[s].nr, si, (int)b))) break;
            uint8_t *pd = dir_e(c, ld); if (!pd) break;
            if (op == 0) {
                uint8_t *ps = dir_l(c, ls); if (!ps) break;
                if (pd > ps && pd < ps + b) { for (uint32_t i = 0; i < b; i++) pd[i] = ps[i]; if (t > 1 && (uint32_t)(pd - ps) < (uint32_t)t) break; }
                else __builtin_memmove(pd, ps, b);
                si = (si + b) & am;
            } else if (t == 1) __builtin_memset(pd, AL, b);
            else for (uint32_t i = 0; i < b; i += (uint32_t)t) __builtin_memcpy(pd + i, &c->r[PC_AX].d, (uint32_t)t);
            di = (di + b) & am; cx = (cx - n) & am; k -= n; hechas += n;
        }
        GUARDA();
        if (!k) goto fin;
    }
    while (k) {
        uint32_t v, w;
        switch (op) {
        case 0: v = lee(c, (int)s, si, t); esc(c, PC_ES, di, v, t); si = (si + d) & am; di = (di + d) & am; break;
        case 1: esc(c, PC_ES, di, c->r[PC_AX].d, t); di = (di + d) & am; break;
        case 2: v = lee(c, (int)s, si, t); if (t == 1) AL = (uint8_t)v; else RW(PC_AX) = (UW)v; si = (si + d) & am; break;
        case 3: v = lee(c, (int)s, si, t); w = lee(c, PC_ES, di, t); (void)(t == 1 ? resta(c, v, w, 0, 1) : resta(c, v, w, 0, TAM));
                si = (si + d) & am; di = (di + d) & am; break;
        case 4: w = lee(c, PC_ES, di, t); (void)(t == 1 ? resta(c, AL, w, 0, 1) : resta(c, RW(PC_AX), w, 0, TAM)); di = (di + d) & am; break;
        case 5: (void)leem(c, PC_ES, di, t); v = puerto_l(c, DX, t); esc(c, PC_ES, di, v, t); di = (di + d) & am; break;
        default: v = lee(c, (int)s, si, t); puerto_e(c, DX, v, t); si = (si + d) & am; break;
        }
        if (rep) cx = (cx - 1) & am;
        k--; hechas++;
        GUARDA();
        if (rep && (op == 3 || op == 4) && (ZF(c) ? rep == 0xF2 : rep == 0xF3)) { cx = 0; break; }
        if (c->pide_salir) break;
    }
fin:
    c->quedan -= (int32_t)(hechas ? hechas - 1 : 0);
    if (rep && cx) salta(c, c->eip0);                    /* sigue en el tramo que viene, tras mirar las interrupciones */
#undef GUARDA
}

static NOINL void N(enter)(struct pcc *c, uint32_t n, uint32_t nv)
{
    uint32_t sp = c->r[PC_SP].d, bp = c->r[PC_BP].d, f;
    nv &= 31;
    sp = (sp - TAM) & SPM; esc(c, PC_SS, sp, bp, TAM); f = sp | (c->r[PC_SP].d & ~SPM);        /* con pila de 16 bits, la mitad de arriba de ESP pasa a EBP */
    if (nv) {
        for (uint32_t i = 1; i < nv; i++) {
            bp = (bp - TAM) & SPM;
            uint32_t v = lee(c, PC_SS, bp, TAM); sp = (sp - TAM) & SPM; esc(c, PC_SS, sp, v, TAM);
        }
        sp = (sp - TAM) & SPM; esc(c, PC_SS, sp, f, TAM);
    }
    sp = (sp - n) & SPM;
    if (c->nivel >= PCN_286) (void)leem(c, PC_SS, sp, TAM);
    RW(PC_BP) = (UW)f; sp_pon(c, sp);
}

/* POP de un segmento: aunque avance 4, solo lee 2 */
static void N(saca_seg)(struct pcc *c, int s) { uint32_t v = pila(c, 0, 2), g = SPM, sp = c->r[PC_SP].d + TAM; carga_seg(c, s, v); if (g == NADA) c->r[PC_SP].d = sp; else c->r[PC_SP].w = (uint16_t)sp; }

/* PUSH de un segmento: con 32 bits baja 4, pero solo escribe 2 */
static void N(mete_seg)(struct pcc *c, int s) { uint32_t sp = (c->r[PC_SP].d - TAM) & SPM; esc(c, PC_SS, sp, c->s[s].sel, 2); sp_pon(c, sp); }

static NOINL void N(op0f)(struct pcc *c)
{
    uint32_t op = f8(c);
    if (op == 0x3F && c->servicio && en_bios(c)) {        /* un servicio de la BIOS de SOMA PC */
        uint32_t n = f8(c);
        int r = c->servicio(c->ctx, (uint8_t)n);
        if (r) { sin_codigo(c, c->eip0); c->fl |= PF_I; if (r == 2) c->pide_salir = 1; else c->parado = 1; }
        return;
    }
    SOLO(PCN_286);
    switch (op) {
    case 0x00: {                                                           /* SOMA_1208_PC_PROTEGIDO: SLDT, STR, LLDT, LTR, VERR, VERW */
        if (!PM(c)) ilegal(c);
        EA; if (G > 5) ilegal(c);
        if (G < 2) { uint32_t v = G ? c->tr.sel : c->ldt.sel; if (REG) RW(m) = (UW)v; else esc(c, c->eas, a, v, 2); break; }
        op_0f00(c, G, REG ? R16(m) : lee(c, c->eas, a, 2)); break; }
    case 0x02: case 0x03: {                                                /* LAR, LSL */
        if (!PM(c)) ilegal(c);
        EA; uint32_t s = REG ? R16(m) : lee(c, c->eas, a, 2), t = 0, v = 0; struct desc d; int si = alcanza(c, s, &d);
        if (si) { t = D_TIPO(d); if (!(t & 0x10)) si = (op == 2 ? 0x1A3Eu : 0x0A0Eu) >> t & 1; }      /* cuales de sistema se pueden mirar */
        if (si) v = op == 3 ? d_lim(c, d) : d.b & 0xFFFF00u;      /* SOMA_1285_LAR: con los cuatro bits altos del limite. Los manuales los dan por indefinidos, pero un Intel los devuelve, y Windows los vuelve a escribir en el descriptor: a cero, sus bloques de mas de 64 KB se quedaban recortados */
        if (si) RW(G) = (UW)v;
        { uint32_t f = pcc_flags(c); pcc_flags_pon(c, si ? f | PF_Z : f & ~(uint32_t)PF_Z); } break; }
    case 0x01: {
        EA;
        if (G != 0 && G != 1 && G != 4) solo0(c);
        switch (G) {
        case 0: case 1: if (REG) ilegal(c);
            esc(c, c->eas, a, G ? c->idt.lim : c->gdt.lim, 2);
            esc(c, c->eas, a + 2, c->nivel == PCN_286 ? (G ? c->idt.base : c->gdt.base) | 0xFF000000u : (G ? c->idt.base : c->gdt.base) & (TAM == 2 ? 0xFFFFFFu : NADA), 4); break;      /* SOMA_1274_COMO_IBM: el 286 deja unos en el ultimo byte, y asi lo reconocen los programas */
        case 2: case 3: { if (REG) ilegal(c);
            uint32_t l = lee(c, c->eas, a, 2), b = lee(c, c->eas, a + 2, 4) & (TAM == 2 ? 0xFFFFFFu : NADA);
            if (G == 2) { c->gdt.lim = (uint16_t)l; c->gdt.base = b; } else { c->idt.lim = (uint16_t)l; c->idt.base = b; }
            break; }
        case 4: { uint32_t v = c->nivel == PCN_286 ? c->cr0 | 0xFFF0 : c->cr0; if (REG) RW(m) = (UW)v; else esc(c, c->eas, a, v, 2); break; }
        case 6: { uint32_t v = REG ? R16(m) : lee(c, c->eas, a, 2); pon_cr0(c, (c->cr0 & ~0xEu) | (v & 0xF)); break; }
        case 7: SOLO(PCN_486); if (REG) ilegal(c); solo0(c); invlpg(c, c->s[c->eas].base + a); break;
        default: ilegal(c);
        }
        break; }
    case 0x05: if (c->nivel != PCN_286) ilegal(c); solo0(c); loadall(c); break;       /* SOMA_1217_PC_286_MMX */
    case 0x33: SOLO(PCN_586M); if (c->cpl && !(c->cr4 & 0x100)) falta(c, PCX_GP, 0); if (c->r[PC_CX].d > 1) falta(c, PCX_GP, 0); pon_edxeax(c, 0); break;   /* RDPMC */
    case 0x06: solo0(c); c->cr0 &= ~8u; break;                                       /* CLTS */
    case 0x08: case 0x09: SOLO(PCN_486); solo0(c); break;                            /* INVD, WBINVD */
    case 0x20: { SOLO(PCN_386); solo0(c); uint32_t m = f8(c), v = 0;
        switch (G) { case 0: v = c->cr0; break; case 2: v = c->cr2; break; case 3: v = c->cr3; break; case 4: SOLO(PCN_486); v = c->cr4; break; default: ilegal(c); }
        R32(m) = v; break; }
    case 0x21: { SOLO(PCN_386); solo0(c); uint32_t m = f8(c); R32(m) = c->dr[cual_dr(c, G)]; break; }
    case 0x22: { SOLO(PCN_386); solo0(c); uint32_t m = f8(c), v = R32(m);
        switch (G) { case 0: pon_cr0(c, v); break; case 2: c->cr2 = v; break; case 3: c->cr3 = v; pcc_tlb_vacia(c); break; case 4: SOLO(PCN_486); pon_cr4(c, v); break; default: ilegal(c); }
        break; }
    case 0x23: { SOLO(PCN_386); solo0(c); uint32_t m = f8(c); c->dr[cual_dr(c, G)] = R32(m); break; }
    case 0x24: case 0x26: { SOLO(PCN_386); if (c->nivel > PCN_486) ilegal(c); solo0(c); uint32_t m = f8(c); if (op == 0x24) R32(m) = 0; break; }    /* los registros de prueba de la TLB: no hay nada que probar */
    case 0x30: case 0x32: SOLO(PCN_586); msr(c, op == 0x30); break;                    /* SOMA_1213_PC_PENTIUM */
    case 0x31: SOLO(PCN_586); if ((c->cr4 & 4) && c->cpl) falta(c, PCX_GP, 0); pon_edxeax(c, tsc(c)); break;
    case 0xA2: SOLO(PCN_486); cpuid(c); break;
    case 0xC7: { SOLO(PCN_586); EA; if (REG || G != 1) ilegal(c);                  /* CMPXCHG8B */
        uint32_t l = leem(c, c->eas, a, 4), h = leem(c, c->eas, MAS(4), 4), si = l == c->r[PC_AX].d && h == c->r[PC_DX].d;
        esc(c, c->eas, a, si ? c->r[PC_BX].d : l, 4); esc(c, c->eas, MAS(4), si ? c->r[PC_CX].d : h, 4);
        if (!si) { c->r[PC_AX].d = l; c->r[PC_DX].d = h; }
        { uint32_t f = pcc_flags(c); pcc_flags_pon(c, si ? f | PF_Z : f & ~(uint32_t)PF_Z); } break; }
    case 0x80 ... 0x8F: { SOLO(PCN_386); uint32_t d = TAM == 2 ? s_ext16(f16(c)) : f32(c); if (cond(c, op)) salta(c, MIP(EIP(c) + d)); break; }
    case 0x90 ... 0x9F: { SOLO(PCN_386); EA; E8((uint32_t)cond(c, op)); break; }
    case 0xA0: SOLO(PCN_386); N(mete_seg)(c, PC_FS); break;
    case 0xA8: SOLO(PCN_386); N(mete_seg)(c, PC_GS); break;
    case 0xA1: SOLO(PCN_386); N(saca_seg)(c, PC_FS); break;
    case 0xA9: SOLO(PCN_386); N(saca_seg)(c, PC_GS); break;
    case 0xA3: case 0xAB: case 0xB3: case 0xBB: case 0xBA: {               /* BT, BTS, BTR, BTC */
        SOLO(PCN_386); EA; uint32_t b, k, v;
        if (op == 0xBA) { if (G < 4) ilegal(c); b = f8(c); k = G & 3; }
        else { b = RW(G); k = (op >> 3) & 3; if (!REG) { a += (uint32_t)((int32_t)(SW)b >> (TAM == 2 ? 4 : 5)) * TAM; if (!c->a32) a &= 0xFFFF; } }
        b &= BITS - 1;
        v = k ? MW() : LW();
        uint32_t bit = (v >> b) & 1;
        if (k == 1) EW(v | (uint32_t)1 << b); else if (k == 2) EW(v & ~((uint32_t)1 << b)); else if (k == 3) EW(v ^ (uint32_t)1 << b);
        pon_cf(c, bit); break; }
    case 0xA4: case 0xA5: case 0xAC: case 0xAD: {                          /* SHLD, SHRD */
        SOLO(PCN_386); EA; uint32_t v = MW(), y = RW(G), k = (op & 1 ? CL : f8(c)) & 31, r, cf;
        if (!k) break;
        if (TAM == 2) {
            uint64_t x;
            if (op < 0xA8) { x = (uint64_t)v << 32 | (uint64_t)y << 16 | y; x <<= k; r = (uint32_t)(x >> 32) & 0xFFFF; cf = (uint32_t)(x >> 48) & 1; }
            else { x = (uint64_t)y << 32 | (uint64_t)y << 16 | v; cf = (uint32_t)(x >> (k - 1)) & 1; r = (uint32_t)(x >> k) & 0xFFFF; }
        } else if (op < 0xA8) { r = v << k | y >> (32 - k); cf = (v >> (32 - k)) & 1; }
        else { r = v >> k | y << (32 - k); cf = (v >> (k - 1)) & 1; }
        EW(r); szp(c, r, TAM);
        c->aux = aux_de(cf, op < 0xA8 ? cf ^ (r >> (BITS - 1)) : ((r >> (BITS - 1)) ^ (r >> (BITS - 2))) & 1, 0); break; }
    case 0xAF: { SOLO(PCN_386); EA; uint32_t v = LW(); RW(G) = (UW)N(imul)(c, RW(G), v); break; }
    case 0xB0: { SOLO(PCN_486); EA; uint32_t v = M8(); uint32_t al = AL; if (v == al) E8(R8(G)); else { E8(v); AL = (uint8_t)v; } resta(c, al, v, 0, 1); break; }
    case 0xB1: { SOLO(PCN_486); EA; uint32_t v = MW(), ax = RW(PC_AX); if (v == ax) EW(RW(G)); else { EW(v); RW(PC_AX) = (UW)v; } resta(c, ax, v, 0, TAM); break; }
    case 0xB2: case 0xB4: case 0xB5: {                                     /* LSS, LFS, LGS */
        SOLO(PCN_386); EA; if (REG) ilegal(c);
        uint32_t v = lee(c, c->eas, a, TAM), s = lee(c, c->eas, MAS(TAM), 2);
        carga_seg(c, op == 0xB2 ? PC_SS : op == 0xB4 ? PC_FS : PC_GS, s); RW(G) = (UW)v; if (op == 0xB2) c->sombra = 1; break; }
    case 0xB6: { SOLO(PCN_386); EA; RW(G) = (UW)L8(); break; }
    case 0xB7: { SOLO(PCN_386); EA; RW(G) = (UW)(REG ? R16(m) : lee(c, c->eas, a, 2)); break; }
    case 0xBE: { SOLO(PCN_386); EA; RW(G) = (UW)(int32_t)(int8_t)L8(); break; }
    case 0xBF: { SOLO(PCN_386); EA; RW(G) = (UW)s_ext16(REG ? R16(m) : lee(c, c->eas, a, 2)); break; }
    case 0xBC: case 0xBD: { SOLO(PCN_386); EA; uint32_t v = LW(); c->rz = v; if (v) RW(G) = (UW)(op == 0xBC ? __builtin_ctz(v) : 31 - __builtin_clz(v)); break; }
    case 0xC0: { SOLO(PCN_486); EA; uint32_t v = M8(), g = R8(G); E8(v + g); R8(G) = (uint8_t)v; if (REG) R8(m) = (uint8_t)(v + g); suma(c, v, g, 0, 1); break; }
    case 0xC1: { SOLO(PCN_486); EA; uint32_t v = MW(), g = RW(G); EW(v + g); RW(G) = (UW)v; if (REG) RW(m) = (UW)(v + g); suma(c, v, g, 0, TAM); break; }
    case 0xC8 ... 0xCF: SOLO(PCN_486); R32(op) = __builtin_bswap32(R32(op)); break;
    default: if (c->nivel >= PCN_586M) { mmx(c, op); break; } ilegal(c);
    }
}

static void N(op)(struct pcc *c, uint32_t op)
{
    switch (op) {
    /* ---- la aritmetica de dos operandos: 00-3D */
#define ALU(b, k) \
    case (b):     { EA; uint32_t v = (k) == 7 ? L8() : M8(), g = R8(G); if ((k) == 7) { resta(c, v, g, 0, 1); break; } \
                    if (REG) R8(m) = (uint8_t)alu(c, k, v, g, 1); else esc(c, c->eas, a, alu(c, k, v, g, 1), 1); break; } \
    case (b) + 1: { EA; uint32_t v = (k) == 7 ? LW() : MW(), g = RW(G); if ((k) == 7) { resta(c, v, g, 0, TAM); break; } \
                    if (REG) RW(m) = (UW)alu(c, k, v, g, TAM); else esc(c, c->eas, a, alu(c, k, v, g, TAM), TAM); break; } \
    case (b) + 2: { EA; uint32_t v = L8(), r = alu(c, k, R8(G), v, 1); if ((k) != 7) R8(G) = (uint8_t)r; break; } \
    case (b) + 3: { EA; uint32_t v = LW(), r = alu(c, k, RW(G), v, TAM); if ((k) != 7) RW(G) = (UW)r; break; } \
    case (b) + 4: { uint32_t r = f8(c); r = alu(c, k, AL, r, 1); if ((k) != 7) AL = (uint8_t)r; break; } \
    case (b) + 5: { uint32_t r = FW; r = alu(c, k, RW(PC_AX), r, TAM); if ((k) != 7) RW(PC_AX) = (UW)r; break; }
    ALU(0x00, 0) ALU(0x08, 1) ALU(0x10, 2) ALU(0x18, 3) ALU(0x20, 4) ALU(0x28, 5) ALU(0x30, 6) ALU(0x38, 7)
#undef ALU
    case 0x06: N(mete_seg)(c, PC_ES); break;
    case 0x0E: N(mete_seg)(c, PC_CS); break;
    case 0x16: N(mete_seg)(c, PC_SS); break;
    case 0x1E: N(mete_seg)(c, PC_DS); break;
    case 0x07: N(saca_seg)(c, PC_ES); break;
    case 0x17: N(saca_seg)(c, PC_SS); c->sombra = 1; break;
    case 0x1F: N(saca_seg)(c, PC_DS); break;
    case 0x0F: N(op0f)(c); break;
    /* ---- prefijos */
    case 0x26: case 0x2E: case 0x36: case 0x3E: c->sov = (int8_t)((op >> 3) & 3); N(op)(c, f8(c)); return;
    case 0x64: case 0x65: if (c->nivel < PCN_386) goto nohay; c->sov = (int8_t)(op == 0x64 ? PC_FS : PC_GS); N(op)(c, f8(c)); return;
    case 0x66: if (c->nivel < PCN_386) goto nohay;
        c->o32 = !(c->s[PC_CS].attr & 0x4000); if (c->o32) op_32(c, f8(c)); else op_16(c, f8(c)); return;
    case 0x67: if (c->nivel < PCN_386) goto nohay; c->a32 = !(c->s[PC_CS].attr & 0x4000); N(op)(c, f8(c)); return;
    case 0xF0: if (c->nivel >= PCN_386 && !lock_vale(c)) ilegal(c); N(op)(c, f8(c)); return;
    case 0xF2: case 0xF3: c->rep = (uint8_t)op; N(op)(c, f8(c)); return;
    case 0x27: op_daa(c, 0); break;
    case 0x2F: op_daa(c, 1); break;
    case 0x37: op_aaa(c, 0); break;
    case 0x3F: op_aaa(c, 1); break;
    case 0x40 ... 0x47: RW(op) = (UW)incr(c, RW(op), TAM); break;
    case 0x48 ... 0x4F: RW(op) = (UW)decr(c, RW(op), TAM); break;
    case 0x50 ... 0x57: { uint32_t v = RW(op); if (op == 0x54 && c->nivel < PCN_286) v -= 2; push(c, v, TAM); break; }
    case 0x58 ... 0x5F: { uint32_t v = pop(c, TAM); RW(op) = (UW)v; break; }
    case 0x60: if (c->nivel < PCN_186) goto salto70; {
        uint32_t sp = c->r[PC_SP].d;
        for (uint32_t i = 0; i < 8; i++) esc(c, PC_SS, (sp - TAM * (i + 1)) & SPM, i == 4 ? sp : c->r[i].d, TAM);
        sp_pon(c, (sp - TAM * 8) & SPM); break; }
    case 0x61: if (c->nivel < PCN_186) goto salto70; {
        uint32_t v[8]; for (uint32_t i = 0; i < 8; i++) v[i] = pila(c, i * TAM, TAM);
        sp_pon(c, (c->r[PC_SP].d + 8 * TAM) & SPM);
        if (TAM == 4 && c->nivel == PCN_386 && SPM == 0xFFFFu) c->r[PC_SP].d = (v[3] & 0xFFFF0000u) | c->r[PC_SP].w;   /* asi lo hace el 386 */
        for (uint32_t i = 0; i < 8; i++) if (i != 3) RW(7 - i) = (UW)v[i];
        break; }
    case 0x62: if (c->nivel < PCN_186) goto salto70; {
        EA; if (REG) ilegal(c);
        SW lo = (SW)lee(c, c->eas, a, TAM), hi = (SW)lee(c, c->eas, MAS(TAM), TAM), v = (SW)RW(G);
        if (v < lo || v > hi) falta(c, PCX_BR, 0);
        break; }
    case 0x68: if (c->nivel < PCN_186) goto salto70; push(c, FW, TAM); break;
    case 0x6A: if (c->nivel < PCN_186) goto salto70; push(c, s8(c), TAM); break;
    case 0x69: if (c->nivel < PCN_186) goto salto70; { EA; uint32_t v = LW(), i = FW; RW(G) = (UW)N(imul)(c, v, i); break; }
    case 0x6B: if (c->nivel < PCN_186) goto salto70; { EA; uint32_t v = LW(), i = s8(c); RW(G) = (UW)N(imul)(c, v, i); break; }
    case 0x6C: case 0x6D: if (c->nivel < PCN_186) goto salto70; N(cadena)(c, 5, op & 1 ? TAM : 1); break;
    case 0x6E: case 0x6F: if (c->nivel < PCN_186) goto salto70; N(cadena)(c, 6, op & 1 ? TAM : 1); break;
    salto70:                                                               /* el 8086 no mira ese bit: 60-6F son 70-7F */
    case 0x70 ... 0x7F: { uint32_t d = s8(c); if (cond(c, op)) salta(c, MIP(EIP(c) + d)); break; }
    case 0x80: case 0x82: { EA; uint32_t k = G, v = k == 7 ? L8() : M8(), i = f8(c); if (k == 7) { resta(c, v, i, 0, 1); break; }
        if (REG) R8(m) = (uint8_t)alu(c, k, v, i, 1); else esc(c, c->eas, a, alu(c, k, v, i, 1), 1); break; }
    case 0x81: case 0x83: { EA; uint32_t k = G, i, v = k == 7 ? LW() : MW(); i = op == 0x81 ? FW : s8(c); if (TAM == 2) i &= 0xFFFF; if (k == 7) { resta(c, v, i, 0, TAM); break; }
        if (REG) RW(m) = (UW)alu(c, k, v, i, TAM); else esc(c, c->eas, a, alu(c, k, v, i, TAM), TAM); break; }
    case 0x84: { EA; logica(c, L8() & R8(G), 1); break; }
    case 0x85: { EA; logica(c, LW() & RW(G), TAM); break; }
    case 0x86: { EA; uint32_t v = M8(), g = R8(G); E8(g); R8(G) = (uint8_t)v; break; }
    case 0x87: { EA; uint32_t v = MW(), g = RW(G); EW(g); RW(G) = (UW)v; break; }
    case 0x88: { EA; E8(R8(G)); break; }
    case 0x89: { EA; EW(RW(G)); break; }
    case 0x8A: { EA; R8(G) = (uint8_t)L8(); break; }
    case 0x8B: { EA; RW(G) = (UW)LW(); break; }
    case 0x8C: { EA; uint32_t k = G; if (k > (c->nivel >= PCN_386 ? 5u : 3u)) { if (c->nivel < PCN_286) k &= 3; else ilegal(c); }
        if (REG) RW(m) = (UW)c->s[k].sel; else esc(c, c->eas, a, c->s[k].sel, 2); break; }
    case 0x8D: { EA; if (REG) ilegal(c); RW(G) = (UW)a; break; }
    case 0x8E: { EA; uint32_t k = G; if (c->nivel < PCN_286) k &= 3; else if (k == PC_CS || k > (c->nivel >= PCN_386 ? 5u : 3u)) ilegal(c);
        uint32_t v = REG ? R16(m) : lee(c, c->eas, a, 2); carga_seg(c, (int)k, v); if (k == PC_SS) c->sombra = 1; if (k == PC_CS) sin_codigo(c, EIP(c)); break; }
    case 0x8F: { uint32_t sp0 = c->r[PC_SP].d, v = pop(c, TAM), sp1 = c->r[PC_SP].d; EA; if (G && c->nivel >= PCN_286) { c->r[PC_SP].d = sp0; ilegal(c); }   /* la direccion, con ESP ya subido */
        if (REG) { RW(m) = (UW)v; break; }
        c->r[PC_SP].d = sp0; esc(c, c->eas, a, v, TAM); c->r[PC_SP].d = sp1; break; }
    case 0x90: break;
    case 0x91 ... 0x97: { uint32_t v = RW(op); RW(op) = RW(PC_AX); RW(PC_AX) = (UW)v; break; }
    case 0x98: if (TAM == 2) AX = (uint16_t)(int16_t)(int8_t)AL; else c->r[PC_AX].d = s_ext16(AX); break;
    case 0x99: RW(PC_DX) = (UW)((SW)RW(PC_AX) < 0 ? NADA : 0); break;
    case 0x9A: { uint32_t e = FW, s = f16(c); llama_lejos(c, s, e, TAM); break; }
    case 0x9B: if ((c->cr0 & 10) == 10) falta(c, PCX_NM, 0);                 /* WAIT */
        if (c->x87 && (c->fpu.sw & FX_ES) && (c->cr0 & 0x20)) falta(c, PCX_MF, 0);
        break;
    case 0x9C: mira_v86(c); push(c, pcc_flags(c) & 0xFCFFFFu, TAM); break;
    case 0x9D: { mira_v86(c); uint32_t f = pop(c, TAM); flags_de_pila(c, f, TAM, 0, c->cpl); break; }
    case 0x9E: { uint32_t f = AH; c->rz = !(f & PF_Z); c->rs = f << 24 & 0x80000000u; c->rp = f & PF_P ? 0 : 1; c->aux = aux_de(f & 1, OF(c), (f >> 4) & 1); break; }
    case 0x9F: AH = (uint8_t)pcc_flags(c); break;
    case 0xA0: { uint32_t a = c->a32 ? f32(c) : f16(c); AL = (uint8_t)lee(c, (int)segm(c, PC_DS), a, 1); break; }
    case 0xA1: { uint32_t a = c->a32 ? f32(c) : f16(c); RW(PC_AX) = (UW)lee(c, (int)segm(c, PC_DS), a, TAM); break; }
    case 0xA2: { uint32_t a = c->a32 ? f32(c) : f16(c); esc(c, (int)segm(c, PC_DS), a, AL, 1); break; }
    case 0xA3: { uint32_t a = c->a32 ? f32(c) : f16(c); esc(c, (int)segm(c, PC_DS), a, RW(PC_AX), TAM); break; }
    case 0xA4: case 0xA5: N(cadena)(c, 0, op & 1 ? TAM : 1); break;
    case 0xA6: case 0xA7: N(cadena)(c, 3, op & 1 ? TAM : 1); break;
    case 0xAA: case 0xAB: N(cadena)(c, 1, op & 1 ? TAM : 1); break;
    case 0xAC: case 0xAD: N(cadena)(c, 2, op & 1 ? TAM : 1); break;
    case 0xAE: case 0xAF: N(cadena)(c, 4, op & 1 ? TAM : 1); break;
    case 0xA8: logica(c, AL & f8(c), 1); break;
    case 0xA9: logica(c, RW(PC_AX) & FW, TAM); break;
    case 0xB0 ... 0xB7: R8(op) = (uint8_t)f8(c); break;
    case 0xB8 ... 0xBF: RW(op) = (UW)FW; break;
    case 0xC0: if (c->nivel < PCN_186) goto retc2; { EA; uint32_t v = M8(), k = f8(c), r = gira(c, G, v, k, 1); E8(r); break; }
    case 0xC1: if (c->nivel < PCN_186) goto retc3; { EA; uint32_t v = MW(), k = f8(c), r = gira(c, G, v, k, TAM); EW(r); break; }
    case 0xD0: { EA; uint32_t r = gira(c, G, M8(), 1, 1); E8(r); break; }
    case 0xD1: { EA; uint32_t r = gira(c, G, MW(), 1, TAM); EW(r); break; }
    case 0xD2: { EA; uint32_t r = gira(c, G, M8(), CL, 1); E8(r); break; }
    case 0xD3: { EA; uint32_t r = gira(c, G, MW(), CL, TAM); EW(r); break; }
    retc2:
    case 0xC2: { uint32_t n = f16(c), e = pila(c, 0, TAM); salta(c, e); sp_pon(c, c->r[PC_SP].d + TAM + n); break; }
    retc3:
    case 0xC3: { uint32_t e = pila(c, 0, TAM); salta(c, e); sp_pon(c, c->r[PC_SP].d + TAM); break; }
    case 0xC4: case 0xC5: { EA; if (REG) ilegal(c); uint32_t v = lee(c, c->eas, a, TAM), s = lee(c, c->eas, MAS(TAM), 2);
        carga_seg(c, op == 0xC4 ? PC_ES : PC_DS, s); RW(G) = (UW)v; break; }
    case 0xC6: { EA; if (G && c->nivel >= PCN_286) ilegal(c); uint32_t i = f8(c); E8(i); break; }
    case 0xC7: { EA; if (G && c->nivel >= PCN_286) ilegal(c); uint32_t i = FW; EW(i); break; }
    case 0xC8: if (c->nivel < PCN_186) goto retc2f; { uint32_t n = f16(c), nv = f8(c); N(enter)(c, n, nv); break; }
    case 0xC9: if (c->nivel < PCN_186) goto retc3f; { uint32_t bp = c->r[PC_BP].d & SPM, v = lee(c, PC_SS, bp, TAM); sp_pon(c, bp + TAM); RW(PC_BP) = (UW)v; break; }
    retc2f:
    case 0xCA: { uint32_t n = f16(c); ret_lejos(c, n, TAM); break; }
    retc3f:
    case 0xCB: ret_lejos(c, 0, TAM); break;
    case 0xCC: int_soft(c, 3); break;
    case 0xCD: { uint32_t n = f8(c); mira_v86(c); int_soft(c, n); break; }
    case 0xCE: if (OF(c)) int_soft(c, 4); break;
    case 0xCF: iret(c, TAM); break;
    case 0xD4: { uint32_t b = f8(c); if (!b) falta(c, PCX_DE, 0); uint32_t v = AL; AH = (uint8_t)(v / b); AL = (uint8_t)(v % b); logica(c, AL, 1); break; }
    case 0xD5: { uint32_t b = f8(c); uint32_t v = suma(c, AL, (AH * b) & 0xFF, 0, 1); AX = (uint8_t)v; break; }
    case 0xD6: if (c->nivel >= PCN_286) { if (c->nivel < PCN_386) ilegal(c); } AL = CF(c) ? 0xFF : 0; break;   /* SALC */
    case 0xD7: { uint32_t a = c->a32 ? c->r[PC_BX].d + AL : (uint32_t)(uint16_t)(c->r[PC_BX].w + AL); AL = (uint8_t)lee(c, (int)segm(c, PC_DS), a, 1); break; }
    case 0xD8 ... 0xDF: if (c->x87) { fpu(c, op, TAM); break; } { if (c->cr0 & 12) falta(c, PCX_NM, 0); EA; if (!REG && c->nivel < PCN_286) (void)lee(c, c->eas, a, 1); break; }   /* sin coprocesador: no hacen nada */
    case 0xE0 ... 0xE2: { uint32_t d = s8(c), n = c->a32 ? c->r[PC_CX].d - 1 : (uint32_t)(uint16_t)(c->r[PC_CX].w - 1);
        if (n && (op == 0xE2 || ZF(c) == (op & 1))) salta(c, MIP(EIP(c) + d));
        if (c->a32) c->r[PC_CX].d = n; else c->r[PC_CX].w = (uint16_t)n;
        break; }
    case 0xE3: { uint32_t d = s8(c); if (!(c->a32 ? c->r[PC_CX].d : c->r[PC_CX].w)) salta(c, MIP(EIP(c) + d)); break; }
    case 0xE4: { uint32_t p = f8(c); AL = (uint8_t)puerto_l(c, p, 1); break; }
    case 0xE5: { uint32_t p = f8(c); RW(PC_AX) = (UW)puerto_l(c, p, TAM); break; }
    case 0xE6: { uint32_t p = f8(c); puerto_e(c, p, AL, 1); break; }
    case 0xE7: { uint32_t p = f8(c); puerto_e(c, p, RW(PC_AX), TAM); break; }
    case 0xEC: AL = (uint8_t)puerto_l(c, DX, 1); break;
    case 0xED: RW(PC_AX) = (UW)puerto_l(c, DX, TAM); break;
    case 0xEE: puerto_e(c, DX, AL, 1); break;
    case 0xEF: puerto_e(c, DX, RW(PC_AX), TAM); break;
    case 0xE8: { uint32_t d = FW, v = EIP(c), e = MIP(v + (TAM == 2 ? s_ext16(d) : d));
        if (e > c->s[PC_CS].lim && c->nivel >= PCN_286) falta(c, PCX_GP, 0);
        push(c, v, TAM); salta(c, e); break; }
    case 0xE9: { uint32_t d = FW; salta(c, MIP(EIP(c) + (TAM == 2 ? s_ext16(d) : d))); break; }
    case 0xEA: { uint32_t e = FW, s = f16(c); salta_lejos(c, s, e); break; }
    case 0xEB: { uint32_t d = s8(c); salta(c, MIP(EIP(c) + d)); break; }
    case 0xF1: if (c->nivel >= PCN_386) int_soft(c, 1); break;
    case 0xF4: solo0(c); c->parado = 1; break;
    case 0xF5: pon_cf(c, !CF(c)); break;
    case 0xF6: { EA;
        switch (G) {
        case 0: case 1: { uint32_t v = L8(); logica(c, v & f8(c), 1); break; }
        case 2: { uint32_t v = M8(); E8(~v); break; }
        case 3: { uint32_t v = M8(), r = resta(c, 0, v, 0, 1); E8(r); break; }
        case 4: op_mul8(c, L8(), 0); break;
        case 5: op_mul8(c, L8(), 1); break;
        case 6: op_div8(c, L8(), 0); break;
        default: op_div8(c, L8(), 1); break;
        } break; }
    case 0xF7: { EA;
        switch (G) {
        case 0: case 1: { uint32_t v = LW(); logica(c, v & FW, TAM); break; }
        case 2: { uint32_t v = MW(); EW(~v); break; }
        case 3: { uint32_t v = MW(), r = resta(c, 0, v, 0, TAM); EW(r); break; }
        case 4: N(mul)(c, LW(), 0); break;
        case 5: N(mul)(c, LW(), 1); break;
        case 6: N(div)(c, LW(), 0); break;
        default: N(div)(c, LW(), 1); break;
        } break; }
    case 0xF8: pon_cf(c, 0); break;
    case 0xF9: pon_cf(c, 1); break;
    case 0xFA: mira_iopl(c); c->fl &= ~(uint32_t)PF_I; break;
    case 0xFB: mira_iopl(c); if (!(c->fl & PF_I)) c->sombra = 1; c->fl |= PF_I; break;
    case 0xFC: c->fl &= ~(uint32_t)PF_D; break;
    case 0xFD: c->fl |= PF_D; break;
    case 0xFE: { EA; uint32_t k = G; if (k > 1) ilegal(c); uint32_t v = M8(), r = k ? decr(c, v, 1) : incr(c, v, 1); E8(r); break; }
    case 0xFF: { EA;
        switch (G) {
        case 0: { uint32_t v = MW(), r = incr(c, v, TAM); EW(r); break; }
        case 1: { uint32_t v = MW(), r = decr(c, v, TAM); EW(r); break; }
        case 2: { uint32_t e = LW(); if (e > c->s[PC_CS].lim && c->nivel >= PCN_286) falta(c, PCX_GP, 0); push(c, EIP(c), TAM); salta(c, e); break; }
        case 4: salta(c, LW()); break;
        case 3: case 5: { if (REG) ilegal(c); uint32_t e = lee(c, c->eas, a, TAM), s = lee(c, c->eas, MAS(TAM), 2);
            if (G == 3) llama_lejos(c, s, e, TAM); else salta_lejos(c, s, e); break; }
        case 6: { uint32_t v = LW(); if (m == 0xF4 && c->nivel < PCN_286) v -= 2; push(c, v, TAM); break; }
        default: ilegal(c);
        } break; }
    case 0x63: if (c->nivel < PCN_186) goto salto70;
        if (!PM(c)) ilegal(c);
        { EA; uint32_t v = REG ? R16(m) : lee(c, c->eas, a, 2), g = R16(G), si = (v & 3) < (g & 3), f = pcc_flags(c);                    /* ARPL */
        if (si) { v = (v & ~3u) | (g & 3); if (REG) R16(m) = (uint16_t)v; else esc(c, c->eas, a, v, 2); }
        pcc_flags_pon(c, si ? f | PF_Z : f & ~(uint32_t)PF_Z); break; }
    nohay: if (c->nivel < PCN_186) goto salto70; ilegal(c);
    default: ilegal(c);
    }
}
#undef EA
#undef REG
#undef L8
#undef M8
#undef E8
#undef LW
#undef MW
#undef EW
#undef G
#undef BITS
#undef MIP
#undef SOLO
#undef MAS
