/* SOMA_1208_PC_PROTEGIDO: el modo protegido del 286 y el 386 (lo incluye pc_cpu.c): descriptores, puertas, los cuatro anillos, tareas, modo
 * virtual 8086 y los permisos de los puertos. Cada transferencia comprueba y escribe todo antes de cambiar nada: si falta, la instruccion no ha
 * empezado. La paginacion esta en pc_cpu.c, junto a la TLB. */
#define PM(c)  (((c)->cr0 & 1) && !((c)->fl & PF_VM))            /* modo protegido de verdad (no el virtual 8086) */
#define V86(c) ((c)->fl & PF_VM)
#define IOPL(c) (((c)->fl >> 12) & 3)

static void pon_cpl(struct pcc *c, uint32_t n) { c->cpl = (uint8_t)n; c->t = c->tlb[n == 3]; }
/* las tablas del sistema se leen y escriben con permiso de supervisor, sea cual sea el anillo */
static uint32_t sis_l(struct pcc *c, uint32_t lin, int n) { c->t = c->tlb[0]; uint32_t v = ln(c, lin, n); c->t = c->tlb[c->cpl == 3]; return v; }
static void sis_e(struct pcc *c, uint32_t lin, uint32_t v, int n) { c->t = c->tlb[0]; en(c, lin, v, n); c->t = c->tlb[c->cpl == 3]; }

struct desc { uint32_t a, b; };                                    /* b: base 31-24, G D, limite 19-16, P DPL S tipo, base 23-16 */
#define D_TIPO(d) ((d).b >> 8 & 31)
#define D_DPL(d)  ((d).b >> 13 & 3)
#define D_P(d)    ((d).b >> 15 & 1)
static uint32_t d_base(const struct pcc *c, struct desc d) { return d.a >> 16 | (d.b & 0xFF) << 16 | (c->nivel >= PCN_386 ? d.b & 0xFF000000u : 0); }
static uint32_t d_lim(const struct pcc *c, struct desc d)
{
    uint32_t l = d.a & 0xFFFF; if (c->nivel < PCN_386) return l;
    l |= d.b & 0xF0000u; return d.b & 0x800000u ? l << 12 | 0xFFF : l;
}
static uint32_t d_dir(struct pcc *c, uint32_t sel, uint32_t vec)
{
    uint32_t b = sel & 4 ? c->ldt.base : c->gdt.base, l = sel & 4 ? c->ldt.lim : c->gdt.lim;
    if ((sel | 7) > l || ((sel & 4) && !c->ldt.sel)) falta(c, vec, sel & 0xFFFC);
    return b + (sel & 0xFFF8);
}
/* el 286 no conoce los de sistema del 386 (tipos 8 a 15): no valen */
static struct desc d_286(const struct pcc *c, struct desc d) { if (c->nivel < PCN_386 && (d.b & 0x1800) == 0x800) d.b &= ~0x1F00u; return d; }
static struct desc d_lee(struct pcc *c, uint32_t sel, uint32_t vec) { uint32_t p = d_dir(c, sel, vec); struct desc d; d.a = sis_l(c, p, 4); d.b = sis_l(c, p + 4, 4); return d_286(c, d); }
static struct pcc_seg d_seg(const struct pcc *c, uint32_t sel, struct desc d)
{
    struct pcc_seg s;                                      /* la cabecera, de una vez: a trozos, leerla despues entera hace esperar */
    s.cab = (uint64_t)d_base(c, d) << 32 | ((d.b >> 8) & (c->nivel >= PCN_386 ? 0xF0FFu : 0xFFu)) << 16 | (sel & 0xFFFF); s.lim = d_lim(c, d); s.nada = 0; s.nr = s.nw = 0;
    return s;
}
/* cuanto se puede leer y escribir en el segmento sin mirar mas (0: por el camino lento, que decide) */
static void derechos(const struct pcc *c, struct pcc_seg *s)
{
    uint64_t t = (uint64_t)s->lim + 1; uint32_t a = s->attr;
    s->nr = s->nw = t;
    if (!PM(c)) return;
    if (!(a & 0x80) || !(a & 0x10) || (a & 0x0C) == 4) { s->nr = s->nw = 0; return; }        /* nulo, de sistema o que crece hacia abajo */
    if (a & 8) { s->nw = 0; if (!(a & 2)) s->nr = 0; } else if (!(a & 2)) s->nw = 0;
}
static void derechos_todos(struct pcc *c) { for (int i = 0; i < 6; i++) derechos(c, &c->s[i]); }
static void pon_seg(struct pcc *c, int s, struct pcc_seg n) { derechos(c, &n); c->s[s] = n; }
static void usado(struct pcc *c, uint32_t sel, struct desc d) { if (!(d.b & 0x100)) sis_e(c, d_dir(c, sel, PCX_GP) + 5, (d.b >> 8 & 0xFF) | 1, 1); }
/* cabe un acceso de n bytes en off (tambien en los que crecen hacia abajo) */
static int en_limite(const struct pcc_seg *s, uint32_t off, int n)
{
    if ((s->attr & 0x1C) == 0x14) { uint32_t m = s->attr & 0x4000 ? NADA : 0xFFFFu; return off > s->lim && off <= m && m - off >= (uint32_t)n - 1u; }
    return off <= s->lim && s->lim - off >= (uint32_t)n - 1u;
}
static int permite(const struct pcc *c, const struct pcc_seg *s, uint32_t off, int n, int escribe)
{
    if (PM(c)) { uint32_t a = s->attr; if ((a & 0x90) != 0x90 || (a & 8 ? escribe || !(a & 2) : escribe && !(a & 2))) return 0; }
    return en_limite(s, off, n);
}

/* ---------------------------------------------------------------- cargar un segmento de datos o de pila */
/* SOMA_1278_VENTANAS: un programa de ventanas de 16 bits carga un segmento cada cuatro o cinco instrucciones, y casi siempre los mismos. Las comprobaciones dependen del
 * selector, del anillo, de para que es y de los ocho bytes del descriptor: si todo es igual que la ultima vez que valio, vale otra vez. Los ocho bytes se leen siempre */
enum { DC_DATOS, DC_PILA, DC_CODIGO };
INL uint32_t dc_clave(uint32_t sel, uint32_t que, uint32_t cpl) { return sel | que << 16 | cpl << 18 | 0x80000000u; }
#define DC(c, sel) (&(c)->dc[((sel) >> 3 ^ (sel) >> 9) & 63])
INL const struct pcc_seg *dc_mira(struct pcc *c, uint32_t sel, uint32_t que, uint32_t cpl)
{
#ifdef PCC_SIN_PRISA                                                        /* las pruebas: el camino de siempre, para comparar */
    return 0;
#endif
    if (DC(c, sel)->clave != dc_clave(sel, que, cpl)) return 0;
    uint32_t b = sel & 4 ? c->ldt.base : c->gdt.base, l = sel & 4 ? c->ldt.lim : c->gdt.lim, p = b + (sel & 0xFFF8);
    const struct pcc_tlb *t = &c->tlb[0][p >> 12 & (PCC_TLB - 1)]; uint64_t v;
    if ((sel | 7) > l || ((sel & 4) && !c->ldt.sel) || t->r != p >> 12 || (p & 0xFFF) > 0xFF8) return 0;
    __builtin_memcpy(&v, (const void *)(t->d + p), 8);
    return v == DC(c, sel)->crudo ? &DC(c, sel)->s : 0;
}
static void dc_pon(struct pcc *c, uint32_t sel, uint32_t que, uint32_t cpl, struct desc d, const struct pcc_seg *s)      /* d: como estaba en la tabla, ya usado */
{
    if (!(d.b & 0x100) || !PM(c)) return;
    DC(c, sel)->clave = dc_clave(sel, que, cpl); DC(c, sel)->crudo = (uint64_t)d.b << 32 | d.a; DC(c, sel)->s = *s; derechos(c, &DC(c, sel)->s);
}
static struct pcc_seg pila_nueva(struct pcc *c, uint32_t sel, uint32_t cpl, uint32_t vec)
{
    { const struct pcc_seg *q = dc_mira(c, sel, DC_PILA, cpl); if (q) return *q; }
    if (!(sel & 0xFFFC)) falta(c, vec, vec == PCX_GP ? 0 : sel & 0xFFFC);
    struct desc d = d_lee(c, sel, vec);
    if ((sel & 3) != cpl || D_DPL(d) != cpl || (D_TIPO(d) & 0x1A) != 0x12) falta(c, vec, sel & 0xFFFC);
    if (!D_P(d)) falta(c, PCX_SS, sel & 0xFFFC);
    usado(c, sel, d); struct desc o = d; d.b |= 0x100;
    struct pcc_seg s = d_seg(c, sel, d); dc_pon(c, sel, DC_PILA, cpl, o, &s); return s;
}
static void carga_real(struct pcc *c, int s, uint32_t sel)
{
    struct pcc_seg *q = &c->s[s]; q->sel = (uint16_t)sel; q->base = (sel & 0xFFFF) << 4;      /* el limite se queda como este (el «modo irreal») */
    if (V86(c)) { q->lim = 0xFFFF; q->attr = 0xF3; }
    else if (!(q->attr & 0x80)) { q->lim = 0xFFFF; q->attr = 0x93; }          /* SOMA_1234_PC_WINDOWS: el que volvio vacio del modo protegido (FS y GS, casi siempre) vale otra vez al cargarlo */
    derechos(c, q);
}
static void datos_vec(struct pcc *c, int s, uint32_t sel, uint32_t vec)
{
    if (!(sel & 0xFFFC)) { struct pcc_seg n; __builtin_memset(&n, 0, sizeof n); n.sel = (uint16_t)sel; c->s[s] = n; return; }
    struct desc d = d_lee(c, sel, vec); uint32_t t = D_TIPO(d);
    if (!(t & 0x10) || (t & 0x0A) == 8) falta(c, vec, sel & 0xFFFC);                          /* de sistema, o codigo que no se lee */
    if ((t & 0x0C) != 0x0C && (D_DPL(d) < (sel & 3) || D_DPL(d) < c->cpl)) falta(c, vec, sel & 0xFFFC);
    if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
    usado(c, sel, d); struct desc o = d; d.b |= 0x100;
    pon_seg(c, s, d_seg(c, sel, d)); dc_pon(c, sel, DC_DATOS, c->cpl, o, &c->s[s]);
}
static void carga_seg(struct pcc *c, int s, uint32_t sel)
{
    if (!PM(c)) { carga_real(c, s, sel); return; }
    { const struct pcc_seg *q = dc_mira(c, sel, s == PC_SS ? DC_PILA : DC_DATOS, c->cpl); if (q) { c->s[s] = *q; return; } }
    if (s == PC_SS) pon_seg(c, s, pila_nueva(c, sel, c->cpl, PCX_GP)); else datos_vec(c, s, sel, PCX_GP);
}

/* ---------------------------------------------------------------- escribir en una pila que aun no es la nuestra */
struct pilon { struct pcc_seg s; uint32_t sp; int sup; uint32_t err; };
static void mete(struct pcc *c, struct pilon *p, uint32_t v, int n)
{
    uint32_t m = p->s.attr & 0x4000 ? NADA : 0xFFFFu, sp = (p->sp - (uint32_t)n) & m;
    if (!en_limite(&p->s, sp, n)) falta(c, PCX_SS, p->err);
    if (p->sup) sis_e(c, p->s.base + sp, v, n); else en(c, p->s.base + sp, v, n);
    p->sp = p->s.attr & 0x4000 ? sp : (p->sp & 0xFFFF0000u) | sp;
}
static struct pilon la_mia(const struct pcc *c) { struct pilon p; p.s = c->s[PC_SS]; p.sp = c->r[PC_SP].d; p.sup = c->cpl != 3; p.err = 0; return p; }
/* la del anillo n, que esta en la TSS */
static struct pilon la_de(struct pcc *c, uint32_t n)
{
    struct pilon p; uint32_t ss, k = c->tr.attr & 8 ? 4 + n * 8 : 2 + n * 4;
    if (k + (c->tr.attr & 8 ? 5 : 3) > c->tr.lim) falta(c, PCX_TS, c->tr.sel & 0xFFFC);
    if (c->tr.attr & 8) { p.sp = sis_l(c, c->tr.base + k, 4); ss = sis_l(c, c->tr.base + k + 4, 2); } else { p.sp = sis_l(c, c->tr.base + k, 2); ss = sis_l(c, c->tr.base + k + 2, 2); }
    p.s = pila_nueva(c, ss, n, PCX_TS); p.sup = 1; p.err = ss & 0xFFFC;
    return p;
}
static void pon_pila(struct pcc *c, const struct pilon *p) { pon_seg(c, PC_SS, p->s); if (p->s.attr & 0x4000) c->r[PC_SP].d = p->sp; else c->r[PC_SP].w = (uint16_t)p->sp; }

/* ---------------------------------------------------------------- tareas */
enum { T_SALTO, T_LLAMADA, T_VUELTA };
static void tarea(struct pcc *c, uint32_t sel, struct desc d, int modo, uint32_t vuelve, int hay_err, uint32_t err)
{
    uint32_t e32 = D_TIPO(d) & 8, nb = d_base(c, d), nl = d_lim(c, d), ob = c->tr.base, v[11], sg[6] = { 0, 0, 0, 0, 0, 0 }, ldt, cr3 = 0;
    if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
    if (nl < (e32 ? 0x67u : 0x2Bu)) falta(c, PCX_TS, sel & 0xFFFC);
    /* la de ahora, a su TSS */
    uint32_t f = pcc_flags(c); if (modo == T_VUELTA) f &= ~(uint32_t)PF_NT;
    if (c->tr.attr & 8) {
        sis_e(c, ob + 0x20, vuelve, 4); sis_e(c, ob + 0x24, f, 4);
        for (uint32_t i = 0; i < 8; i++) sis_e(c, ob + 0x28 + i * 4, c->r[i].d, 4);
        for (uint32_t i = 0; i < 6; i++) sis_e(c, ob + 0x48 + i * 4, c->s[i].sel, 2);
    } else {
        sis_e(c, ob + 0x0E, vuelve, 2); sis_e(c, ob + 0x10, f, 2);
        for (uint32_t i = 0; i < 8; i++) sis_e(c, ob + 0x12 + i * 2, c->r[i].w, 2);
        for (uint32_t i = 0; i < 4; i++) sis_e(c, ob + 0x22 + i * 2, c->s[i].sel, 2);
    }
    if (e32) {
        cr3 = sis_l(c, nb + 0x1C, 4); for (uint32_t i = 0; i < 10; i++) v[i] = sis_l(c, nb + 0x20 + i * 4, 4);
        for (uint32_t i = 0; i < 6; i++) sg[i] = sis_l(c, nb + 0x48 + i * 4, 2);
        ldt = sis_l(c, nb + 0x60, 2);
    } else {
        for (uint32_t i = 0; i < 10; i++) v[i] = sis_l(c, nb + 0x0E + i * 2, 2) | (i > 1 && c->nivel >= PCN_386 ? 0xFFFF0000u : 0);
        for (uint32_t i = 0; i < 4; i++) sg[i] = sis_l(c, nb + 0x22 + i * 2, 2);
        ldt = sis_l(c, nb + 0x2A, 2);
    }
    if (modo != T_LLAMADA) { uint32_t p = d_dir(c, c->tr.sel, PCX_TS) + 5; sis_e(c, p, sis_l(c, p, 1) & ~2u, 1); }     /* la vieja ya no esta ocupada */
    else { sis_e(c, nb, c->tr.sel, 2); v[1] |= PF_NT; }
    if (modo != T_VUELTA) sis_e(c, d_dir(c, sel, PCX_TS) + 5, (d.b >> 8 & 0xFF) | 2, 1);
    d.b |= 0x200; c->tr = d_seg(c, sel, d); c->cr0 |= 8;
    if (e32 && (c->cr0 & 0x80000000u) && cr3 != c->cr3) { c->cr3 = cr3; pcc_tlb_vacia(c); }
    /* desde aqui, las faltas son de la nueva */
    for (int i = 0; i < 8; i++) c->r[i].d = v[i + 2];
    pcc_flags_pon(c, v[1]); c->eip0 = v[0]; sin_codigo(c, v[0]);
    __builtin_memset(&c->ldt, 0, sizeof c->ldt); for (int i = 0; i < 6; i++) { struct pcc_seg n; __builtin_memset(&n, 0, sizeof n); n.sel = (uint16_t)sg[i]; c->s[i] = n; }
    if (V86(c)) { pon_cpl(c, 3); for (int i = 0; i < 6; i++) carga_real(c, i, sg[i]); }
    else {
        pon_cpl(c, sg[PC_CS] & 3);
        if (ldt & 0xFFFC) { if (ldt & 4) falta(c, PCX_TS, ldt & 0xFFFC); struct desc l = d_lee(c, ldt, PCX_TS); if (D_TIPO(l) != 2 || !D_P(l)) falta(c, PCX_TS, ldt & 0xFFFC); c->ldt = d_seg(c, ldt, l); }
        if (!(sg[PC_CS] & 0xFFFC)) falta(c, PCX_TS, 0);
        struct desc q = d_lee(c, sg[PC_CS], PCX_TS); uint32_t t = D_TIPO(q);
        if ((t & 0x18) != 0x18 || (t & 4 ? D_DPL(q) > c->cpl : D_DPL(q) != c->cpl)) falta(c, PCX_TS, sg[PC_CS] & 0xFFFC);
        if (!D_P(q)) falta(c, PCX_NP, sg[PC_CS] & 0xFFFC);
        usado(c, sg[PC_CS], q); q.b |= 0x100; pon_seg(c, PC_CS, d_seg(c, sg[PC_CS], q));
        pon_seg(c, PC_SS, pila_nueva(c, sg[PC_SS], c->cpl, PCX_TS));
        datos_vec(c, PC_DS, sg[PC_DS], PCX_TS); datos_vec(c, PC_ES, sg[PC_ES], PCX_TS); datos_vec(c, PC_FS, sg[PC_FS], PCX_TS); datos_vec(c, PC_GS, sg[PC_GS], PCX_TS);
    }
    if (hay_err) { struct pilon p = la_mia(c); mete(c, &p, err, e32 ? 4 : 2); pon_pila(c, &p); }
    if (v[0] > c->s[PC_CS].lim) falta(c, PCX_GP, 0);
}
static void tarea_sel(struct pcc *c, uint32_t sel, int modo, uint32_t vuelve, int hay_err, uint32_t err)      /* el de una puerta de tarea o el del eslabon */
{
    uint32_t vec = modo == T_VUELTA ? PCX_TS : PCX_GP; if ((sel & 4) || !(sel & 0xFFFC)) falta(c, vec, sel & 0xFFFC);
    struct desc d = d_lee(c, sel, vec); uint32_t t = D_TIPO(d);
    if ((t & 0x17) != (modo == T_VUELTA ? 3u : 1u)) falta(c, vec, sel & 0xFFFC);
    tarea(c, sel, d, modo, vuelve, hay_err, err);
}

/* ---------------------------------------------------------------- saltos y llamadas lejanas */
/* el segmento de codigo sel sirve para seguir en el anillo de ahora (o en rpl, al volver); lo deja listo para cargar */
static struct pcc_seg codigo(struct pcc *c, uint32_t sel, struct desc d, uint32_t cpl)
{
    uint32_t t = D_TIPO(d);
#ifndef PCC_SIN_PRISA
    if (DC(c, sel)->clave == dc_clave(sel, DC_CODIGO, cpl) && DC(c, sel)->crudo == ((uint64_t)d.b << 32 | d.a)) return DC(c, sel)->s;
#endif
    if ((t & 0x18) != 0x18 || (t & 4 ? D_DPL(d) > cpl : D_DPL(d) != cpl)) falta(c, PCX_GP, sel & 0xFFFC);
    if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
    usado(c, sel, d); struct desc o = d; d.b |= 0x100;
    struct pcc_seg s = d_seg(c, (sel & 0xFFFC) | cpl, d); dc_pon(c, sel, DC_CODIGO, cpl, o, &s); return s;
}
static void lejos_prot(struct pcc *c, uint32_t sel, uint32_t e, int llama, int n)
{
    const struct pcc_seg *sa = dc_mira(c, sel, DC_CODIGO, c->cpl);
    if (sa && e <= sa->lim) {
        const struct pcc_seg *pi = &c->s[PC_SS]; uint32_t m = pi->attr & 0x4000 ? NADA : 0xFFFFu, sp = c->r[PC_SP].d, a = (sp - (uint32_t)n) & m, b = (sp - 2u * (uint32_t)n) & m;
        if (!llama || (cabe(pi->nw, a, n) && cabe(pi->nw, b, n))) {
            if (llama) { en(c, pi->base + a, c->s[PC_CS].sel, n); en(c, pi->base + b, EIP(c), n); sp_pon(c, b); }
            c->s[PC_CS] = *sa; sin_codigo(c, e); return;
        }
    }
    if (!(sel & 0xFFFC)) falta(c, PCX_GP, 0);
    struct desc d = d_lee(c, sel, PCX_GP); uint32_t t = D_TIPO(d), sale = EIP(c);
    if (t & 0x10) {
        if ((t & 0x0C) != 0x0C && (sel & 3) > c->cpl) falta(c, PCX_GP, sel & 0xFFFC);
        struct pcc_seg s = codigo(c, sel, d, c->cpl);
        if (e > s.lim) falta(c, PCX_GP, 0);
        if (llama) { struct pilon p = la_mia(c); mete(c, &p, c->s[PC_CS].sel, n); mete(c, &p, sale, n); pon_pila(c, &p); }
        pon_seg(c, PC_CS, s); sin_codigo(c, e);
        return;
    }
    if (D_DPL(d) < c->cpl || D_DPL(d) < (sel & 3)) falta(c, PCX_GP, sel & 0xFFFC);
    if ((t & 7) == 1) { if (sel & 4) falta(c, PCX_GP, sel & 0xFFFC); tarea(c, sel, d, llama ? T_LLAMADA : T_SALTO, sale, 0, 0); return; }                 /* TSS libre (1, 9) */
    if (t == 5) { if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC); tarea_sel(c, d.a >> 16, llama ? T_LLAMADA : T_SALTO, sale, 0, 0); return; }
    if (t != 4 && t != 12) falta(c, PCX_GP, sel & 0xFFFC);
    if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
    /* puerta de llamada */
    uint32_t s2 = d.a >> 16, tam = t == 12 ? 4 : 2, np = d.b & 31; e = (d.a & 0xFFFF) | (t == 12 ? d.b & 0xFFFF0000u : 0);
    if (!(s2 & 0xFFFC)) falta(c, PCX_GP, 0);
    struct desc q = d_lee(c, s2, PCX_GP); uint32_t tq = D_TIPO(q), dentro = c->cpl;
    if ((tq & 0x18) != 0x18 || D_DPL(q) > c->cpl) falta(c, PCX_GP, s2 & 0xFFFC);
    if (llama && !(tq & 4)) dentro = D_DPL(q);
    struct pcc_seg s = codigo(c, s2, q, dentro);
    if (e > s.lim) falta(c, PCX_GP, 0);
    if (llama && dentro < c->cpl) {
        struct pilon p = la_de(c, dentro); uint32_t m = c->s[PC_SS].attr & 0x4000 ? NADA : 0xFFFFu, sp = c->r[PC_SP].d;
        mete(c, &p, c->s[PC_SS].sel, (int)tam); mete(c, &p, sp, (int)tam);
        for (uint32_t i = np; i--; ) { uint32_t o = (sp + i * tam) & m; if (!en_limite(&c->s[PC_SS], o, (int)tam)) falta(c, PCX_SS, 0); mete(c, &p, ln(c, c->s[PC_SS].base + o, (int)tam), (int)tam); }
        mete(c, &p, c->s[PC_CS].sel, (int)tam); mete(c, &p, sale, (int)tam);
        pon_cpl(c, dentro); pon_pila(c, &p);
    } else if (llama) { struct pilon p = la_mia(c); mete(c, &p, c->s[PC_CS].sel, (int)tam); mete(c, &p, sale, (int)tam); pon_pila(c, &p); }
    pon_seg(c, PC_CS, s); sin_codigo(c, e);
}
/* SOMA_1259_WINDOWS_95: un salto a la tabla de vectores no es de ningun programa sano: de donde viene (n: que INT, o -1) */
static NOINL void perdido(struct pcc *c, uint32_t cs, uint32_t e, int n) { if (c->perd.hay) return; c->perd.hay = 1; c->perd.cs = c->s[PC_CS].sel; c->perd.ip = (uint16_t)c->eip0; c->perd.a_cs = (uint16_t)cs; c->perd.a_ip = (uint16_t)e; c->perd.ax = c->r[PC_AX].w; c->perd.n = (int16_t)n; c->perd.uin = c->uin; }
#define MIRA_PERDIDO(cs, e, n) if (RARO(!(cs) && (e) < 0x400)) perdido(c, cs, e, n)
static void salta_lejos(struct pcc *c, uint32_t cs, uint32_t e)
{
    if (PM(c)) { lejos_prot(c, cs, e, 0, 0); return; }
    MIRA_PERDIDO(cs, e, -1);
    if (c->nivel >= PCN_286 && e > c->s[PC_CS].lim) falta(c, PCX_GP, 0);
    carga_real(c, PC_CS, cs); sin_codigo(c, e);
}
static void llama_lejos(struct pcc *c, uint32_t cs, uint32_t e, int n)
{
    if (PM(c)) { lejos_prot(c, cs, e, 1, n); return; }
    MIRA_PERDIDO(cs, e, -1);
    if (c->nivel >= PCN_286 && e > c->s[PC_CS].lim) falta(c, PCX_GP, 0);
    uint32_t sp = c->r[PC_SP].d;
    uint32_t a = (sp - (uint32_t)n) & SPM, b = (sp - 2u * (uint32_t)n) & SPM;
    esc(c, PC_SS, a, c->s[PC_CS].sel, n == 4 && c->nivel < PCN_486 ? 2 : n);
    esc(c, PC_SS, b, EIP(c), n); sp_pon(c, b);
    carga_real(c, PC_CS, cs); sin_codigo(c, e);
}
/* al salir a un anillo de fuera, los segmentos que eran del de dentro se quedan nulos */
static void limpia_segs(struct pcc *c)
{
    static const uint8_t K[4] = { PC_ES, PC_DS, PC_FS, PC_GS };
    for (int i = 0; i < 4; i++) { struct pcc_seg *s = &c->s[K[i]]; if ((s->attr & 0x1C) != 0x1C && (s->attr >> 5 & 3u) < c->cpl) { __builtin_memset(s, 0, sizeof *s); } }
}
/* RETF (k: lo que se quita ademas) e IRET sin tarea: e, sel y, si se sale a un anillo de fuera, tambien la pila. ya: bytes sacados hasta ahora */
static void vuelve_a(struct pcc *c, uint32_t sel, uint32_t e, uint32_t ya, uint32_t k, int n)
{
    uint32_t rpl = sel & 3;
    if (rpl == c->cpl) { const struct pcc_seg *q = dc_mira(c, sel, DC_CODIGO, c->cpl); if (q && e <= q->lim) { sp_pon(c, c->r[PC_SP].d + ya + k); c->s[PC_CS] = *q; sin_codigo(c, e); return; } }
    if (!(sel & 0xFFFC)) falta(c, PCX_GP, 0);
    struct desc d = d_lee(c, sel, PCX_GP);
    if (rpl < c->cpl) falta(c, PCX_GP, sel & 0xFFFC);
    struct pcc_seg s = codigo(c, sel, d, rpl);
    if (rpl == c->cpl) { if (e > s.lim) falta(c, PCX_GP, 0); sp_pon(c, c->r[PC_SP].d + ya + k); }
    else {
        uint32_t sp = pila(c, ya + k, n), ss = pila(c, ya + k + (uint32_t)n, 2); struct pcc_seg q = pila_nueva(c, ss, rpl, PCX_GP);
        if (e > s.lim) falta(c, PCX_GP, 0);
        pon_cpl(c, rpl); pon_seg(c, PC_SS, q); sp_pon(c, sp + k); limpia_segs(c);
    }
    pon_seg(c, PC_CS, s); sin_codigo(c, e);
}
static void ret_lejos(struct pcc *c, uint32_t k, int n)
{
    uint32_t e = pila(c, 0, n), s = pila(c, (uint32_t)n, n);
    if (PM(c)) { vuelve_a(c, s & 0xFFFF, e, 2u * (uint32_t)n, k, n); return; }
    salta_lejos(c, s, e); sp_pon(c, c->r[PC_SP].d + 2u * (uint32_t)n + k);
}

/* ---------------------------------------------------------------- banderas, IRET e interrupciones */
/* POPF e IRET: quien no manda no cambia IOPL ni IF; con 16 bits, la mitad de arriba se queda; VM no se pone asi */
static void flags_de_pila(struct pcc *c, uint32_t f, int n, int iret, uint32_t cpl)
{
    uint32_t v = c->fl & (PF_VM | PF_RF | PF_AC | PF_ID), fijo = 0;
    if (n == 4) v = (c->fl & PF_VM) | (iret ? f & PF_RF : 0) | (f & (PF_AC | PF_ID));
    if (c->cr0 & 1) { if (cpl) fijo |= PF_IOPL; if (cpl > IOPL(c)) fijo |= PF_I; if (V86(c)) fijo |= PF_IOPL; }
    pcc_flags_pon(c, (f & 0xFFFF & ~0x8000u & ~fijo) | (c->fl & fijo) | v);
}
static void iret(struct pcc *c, int n)
{
    uint32_t e, s, f, b = (uint32_t)n, cpl = c->cpl;
    if (PM(c)) {
        if (c->fl & PF_NT) { tarea_sel(c, sis_l(c, c->tr.base, 2), T_VUELTA, EIP(c), 0, 0); return; }
        e = pila(c, 0, n); s = pila(c, b, n); f = pila(c, 2 * b, n);
        if (n == 4 && (f & PF_VM) && !cpl) {                       /* al modo virtual 8086 */
            uint32_t v[6]; for (uint32_t i = 0; i < 6; i++) v[i] = pila(c, 12 + i * 4, 4);
            if ((e & 0xFFFF0000u) != 0) falta(c, PCX_GP, 0);
            pcc_flags_pon(c, f); pon_cpl(c, 3);
            carga_real(c, PC_CS, s); carga_real(c, PC_SS, v[1]); carga_real(c, PC_ES, v[2]); carga_real(c, PC_DS, v[3]); carga_real(c, PC_FS, v[4]); carga_real(c, PC_GS, v[5]);
            c->r[PC_SP].d = v[0]; sin_codigo(c, e);
            return;
        }
        vuelve_a(c, s & 0xFFFF, e, 3 * b, 0, n);
        flags_de_pila(c, f, n, 1, cpl);
        return;
    }
    if (V86(c) && IOPL(c) < 3) falta(c, PCX_GP, 0);
    e = pila(c, 0, n); s = pila(c, b, n); f = pila(c, 2 * b, n);
    salta_lejos(c, s, e); sp_pon(c, c->r[PC_SP].d + 3 * b); flags_de_pila(c, f, n, 1, cpl);
}
/* SOMA_1284_VUELTA: lo que hay en la pila del que llama, si esta a mano: sin provocar faltas ni marcar paginas */
static uint32_t ojea(const struct pcc *c, uint32_t lin, uint32_t n)
{
    uint32_t v = 0; const struct pcc_tlb *t = &c->tlb[1][lin >> 12 & (PCC_TLB - 1)]; if ((t->r != lin >> 12 && t->w != lin >> 12) || (lin & 0xFFF) > 0x1000 - n) return 0;
    __builtin_memcpy(&v, (const void *)(t->d + lin), n); return v;
}
static NOINL void apunta_fallo(struct pcc *c, uint32_t n, uint32_t ip, uint32_t err);
static NOINL void apunta_hilo(struct pcc *c, uint32_t sp0, uint32_t n)
{
    struct pcc_llama x, *q = &c->hilo[0]; int g = (c->s[PC_SS].attr & 0x4000) != 0; uint32_t sp = g ? c->r[PC_SP].d : c->r[PC_SP].w;
    x.h = c->hechas; x.sp0 = sp0; x.ip = c->eip0; x.ax = c->r[PC_AX].d; x.cs = c->s[PC_CS].sel; x.ss = c->s[PC_SS].sel; x.n = (uint8_t)n; for (uint32_t i = 0; i < 12; i++) x.p[i] = ojea(c, c->s[PC_SS].base + sp + i * (g ? 4 : 2), g ? 4 : 2);
    for (uint32_t i = 0; i < 32; i++) { if (c->hilo[i].sp0 == sp0) { q = &c->hilo[i]; break; } if (c->hilo[i].h < q->h) q = &c->hilo[i]; }
    *q = x; q = &c->ll[(c->lln + 23) % 24]; if (c->lln && q->ip == x.ip && q->cs == x.cs && q->ax == x.ax && q->p[0] == x.p[0]) { q->h = x.h; return; }
    c->ll[c->lln % 24] = x; if (++c->lln >= 48) c->lln -= 24;
}
enum { I_PROG, I_FUERA, I_FALTA, I_FALTA_ERR };                    /* INT n; del PIC; excepcion; excepcion con codigo de error */
static void int_prot(struct pcc *c, uint32_t n, uint32_t vuelve, int clase, uint32_t err)
{
    uint32_t eg = n * 8 + 2; struct desc d; int con = clase == I_FALTA_ERR;
    if (n * 8 + 7 > c->idt.lim) falta(c, PCX_GP, eg);
    d.a = sis_l(c, c->idt.base + n * 8, 4); d.b = sis_l(c, c->idt.base + n * 8 + 4, 4); d = d_286(c, d); uint32_t t = D_TIPO(d);
    if (t != 5 && (t & 0x17) != 6 && (t & 0x17) != 7) falta(c, PCX_GP, eg);
    if (clase == I_PROG && D_DPL(d) < c->cpl) falta(c, PCX_GP, eg);
    if (!D_P(d)) falta(c, PCX_NP, eg);
    if (t == 5) { tarea_sel(c, d.a >> 16, T_LLAMADA, vuelve, con, err); return; }
    uint32_t sel = d.a >> 16, tam = t & 8 ? 4 : 2, e = (d.a & 0xFFFF) | (t & 8 ? d.b & 0xFFFF0000u : 0), f = pcc_flags(c), v86 = V86(c);
    if (clase >= I_FALTA && c->nivel >= PCN_386) f |= PF_RF;
    if (!(sel & 0xFFFC)) falta(c, PCX_GP, 0);
    struct desc q = d_lee(c, sel, PCX_GP); uint32_t tq = D_TIPO(q), dentro = tq & 4 ? c->cpl : D_DPL(q);
    if ((tq & 0x18) != 0x18 || D_DPL(q) > c->cpl) falta(c, PCX_GP, sel & 0xFFFC);
    if (!D_P(q)) falta(c, PCX_NP, sel & 0xFFFC);
    if (v86 && dentro) falta(c, PCX_GP, sel & 0xFFFC);
    struct pcc_seg s = codigo(c, sel, q, dentro); struct pilon p;
    if (e > s.lim) falta(c, PCX_GP, 0);
    if (dentro < c->cpl) {
        p = la_de(c, dentro); if (clase == I_PROG && !v86) apunta_hilo(c, p.sp, n);
        if (v86) { mete(c, &p, c->s[PC_GS].sel, (int)tam); mete(c, &p, c->s[PC_FS].sel, (int)tam); mete(c, &p, c->s[PC_DS].sel, (int)tam); mete(c, &p, c->s[PC_ES].sel, (int)tam); }
        mete(c, &p, c->s[PC_SS].sel, (int)tam); mete(c, &p, c->r[PC_SP].d, (int)tam);
    } else p = la_mia(c);
    mete(c, &p, f, (int)tam); mete(c, &p, c->s[PC_CS].sel, (int)tam); mete(c, &p, vuelve, (int)tam);
    if (con) mete(c, &p, err, (int)tam);
    c->fl &= ~(uint32_t)(PF_T | PF_NT | PF_RF | PF_VM); if (!(t & 1)) c->fl &= ~(uint32_t)PF_I;
    pon_cpl(c, dentro); pon_pila(c, &p);
    if (v86) { struct pcc_seg z; __builtin_memset(&z, 0, sizeof z); c->s[PC_ES] = c->s[PC_DS] = c->s[PC_FS] = c->s[PC_GS] = z; }
    pon_seg(c, PC_CS, s); sin_codigo(c, e);
}
static NOINL void apunta_fallo(struct pcc *c, uint32_t n, uint32_t ip, uint32_t err)
{
    uint32_t k = 0, x = n == PCX_PF ? c->cr2 : 0; for (uint32_t i = 0; i < 24; i++) { if (c->uf[i].veces && c->uf[i].n == n && c->uf[i].cs == c->s[PC_CS].sel && c->uf[i].ip == ip && c->uf[i].cr2 == x) { c->uf[i].veces++; c->uf[i].h = c->hechas; k = i; goto mas; } if (c->uf[i].h < c->uf[k].h) k = i; }
    c->uf[k].h = c->hechas; c->uf[k].ip = ip; c->uf[k].err = err; c->uf[k].cr2 = x; c->uf[k].veces = 1; c->uf[k].cs = c->s[PC_CS].sel; c->uf[k].n = (uint8_t)n;
mas:
    if (n != PCX_GP || c->cpl != 3) return;                                /* SOMA_1292_QUE_ESPERA: que instruccion era y con que: para ver a que puerto llama un controlador de Windows */
    c->uf[k].dx = c->r[PC_DX].w; c->uf[k].ax = c->r[PC_AX].w; c->uf[k].hilo = (uint16_t)(la_de(c, 0).sp >> 12);      /* el hilo: como en pcm_hilos, por su pila del anillo 0 */ uint32_t sp = c->s[PC_SS].attr & 0x4000 ? c->r[PC_SP].d : c->r[PC_SP].w;
    for (uint32_t i = 0; i < 6; i++) { c->uf[k].cod[i] = (uint8_t)ojea(c, c->s[PC_CS].base + ip + i, 1); c->uf[k].p[i] = (uint16_t)ojea(c, c->s[PC_SS].base + sp + i * 2, 2); }
}
static void interrumpe(struct pcc *c, uint32_t n, uint32_t vuelve, int clase, uint32_t err)
{
    if (clase >= I_FALTA && !V86(c) && (n != PCX_PF || c->cpl == 3)) apunta_fallo(c, n, vuelve, clase == I_FALTA_ERR ? err : 0);
    if (c->cr0 & 1) { c->ext = clase != I_PROG; int_prot(c, n, vuelve, clase, err); c->ext = 0; return; }
    if (n * 4 + 3 > c->idt.lim) falta(c, PCX_DF, 0);
    uint32_t v = ln(c, c->idt.base + n * 4, 4), sp = c->r[PC_SP].d;
    esc(c, PC_SS, (sp - 2) & SPM, pcc_flags(c) & 0xFFFF, 2);
    esc(c, PC_SS, (sp - 4) & SPM, c->s[PC_CS].sel, 2);
    esc(c, PC_SS, (sp - 6) & SPM, vuelve, 2);
    sp_pon(c, (sp - 6) & SPM);
    MIRA_PERDIDO(v >> 16, v & 0xFFFF, (int)n);
    c->fl &= ~(uint32_t)(PF_I | PF_T | PF_RF | PF_AC);
    carga_real(c, PC_CS, v >> 16); sin_codigo(c, v & 0xFFFF);
}
/* SOMA_1272_RATON_DOS: el controlador de raton de la BIOS pone el puntero justo donde esta el de SOMA. Si al acabar un programa queda puesto otro (MOUSE.COM, CTMOUSE, que
 * FreeDOS carga solo), los dos punteros se separan: se vuelve a poner el de la BIOS. El que solo lo cambia mientras corre no se toca, ni el que ya estaba al arrancarlo */
static NOINL void deja_raton(struct pcc *c, uint32_t n)
{
    uint32_t a = c->r[PC_AX].w >> 8, v; if (!c->raton || ((c->cr0 & 1) && !(c->fl & PF_VM)) || (n == 0x21 && a != 0x4B && a != 0x4C && a != 0x31 && a)) return;
    v = ln(c, 0xCC, 4); if (n == 0x21 && a == 0x4B) { if (c->raton_ex || v == c->raton || v >> 16 >= 0xF000) { if (!(c->r[PC_AX].w & 0xFF)) c->raton_ex = v; return; } }      /* el primero de todos: si ya hay otro, viene del CONFIG.SYS */
    if (v != c->raton && v != c->raton_ex && v >> 16 && v >> 16 < 0xF000) { en(c, 0xCC, c->raton, 4); v = c->raton; }
    c->raton_ex = v;
}
static void int_soft(struct pcc *c, uint32_t n) { if (n - 0x20 < 8 && (n < 0x22 || n == 0x27)) deja_raton(c, n); uint32_t k = (n == 0x1C || (n == 0x30 && (c->cr0 & 1)) ? c->uin : c->uin++) & 63;      /* el del reloj, y las puertas de Windows, no tapan a los demas */
    c->ui[k].cs = c->s[PC_CS].sel; c->ui[k].ip = (uint16_t)c->eip0; c->ui[k].ax = c->r[PC_AX].w; c->ui[k].n = (uint8_t)n; interrumpe(c, n, EIP(c), I_PROG, 0); c->sombra = 1; }      /* tras un INT no hay aviso de paso a paso */

/* ---------------------------------------------------------------- lo que esta reservado */
INL void solo0(struct pcc *c) { if (RARO(c->cpl)) falta(c, PCX_GP, 0); }
INL void mira_iopl(struct pcc *c) { if (RARO(c->cr0 & 1) && c->cpl > IOPL(c)) falta(c, PCX_GP, 0); }        /* CLI, STI */
INL void mira_v86(struct pcc *c) { if (RARO(V86(c)) && IOPL(c) < 3) falta(c, PCX_GP, 0); }                    /* INT n, PUSHF, POPF, IRET */
static NOINL void mira_puerto(struct pcc *c, uint32_t p, int n)                                                 /* el mapa de permisos de la TSS */
{
    if (!V86(c) && c->cpl <= IOPL(c)) return;
    if (!(c->tr.attr & 8) || c->tr.lim < 0x67) falta(c, PCX_GP, 0);
    uint32_t o = sis_l(c, c->tr.base + 0x66, 2) + (p >> 3); if (o + 1 > c->tr.lim) falta(c, PCX_GP, 0);
    if (sis_l(c, c->tr.base + o, 2) >> (p & 7) & ((1u << n) - 1)) falta(c, PCX_GP, 0);
}
/* LAR, LSL, VERR y VERW: 1 si el selector se puede mirar desde aqui; deja el descriptor en *d */
static int alcanza(struct pcc *c, uint32_t sel, struct desc *d)
{
    uint32_t b = sel & 4 ? c->ldt.base : c->gdt.base, l = sel & 4 ? c->ldt.lim : c->gdt.lim;
    if (!(sel & 0xFFFC) || (sel | 7) > l || ((sel & 4) && !c->ldt.sel)) return 0;
    d->a = sis_l(c, b + (sel & 0xFFF8), 4); d->b = sis_l(c, b + (sel & 0xFFF8) + 4, 4);
    return (D_TIPO(*d) & 0x1C) == 0x1C || (D_DPL(*d) >= c->cpl && D_DPL(*d) >= (sel & 3));
}
static void op_0f00(struct pcc *c, uint32_t g, uint32_t sel)      /* LLDT, LTR, VERR, VERW */
{
    struct desc d;
    if (g == 2) {
        solo0(c); if (!(sel & 0xFFFC)) { __builtin_memset(&c->ldt, 0, sizeof c->ldt); return; }
        if (sel & 4) falta(c, PCX_GP, sel & 0xFFFC);
        d = d_lee(c, sel, PCX_GP); if (D_TIPO(d) != 2) falta(c, PCX_GP, sel & 0xFFFC);
        if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
        c->ldt = d_seg(c, sel, d);
    } else if (g == 3) {
        solo0(c); if ((sel & 4) || !(sel & 0xFFFC)) falta(c, PCX_GP, sel & 0xFFFC);
        d = d_lee(c, sel, PCX_GP); if ((D_TIPO(d) & 0x17) != 1) falta(c, PCX_GP, sel & 0xFFFC);
        if (!D_P(d)) falta(c, PCX_NP, sel & 0xFFFC);
        sis_e(c, d_dir(c, sel, PCX_GP) + 5, (d.b >> 8 & 0xFF) | 2, 1); d.b |= 0x200; c->tr = d_seg(c, sel, d);
    } else {
        int si = alcanza(c, sel, &d); uint32_t t = si ? D_TIPO(d) : 0;
        si = si && (t & 0x10) && (g == 4 ? !(t & 8) || (t & 2) : (t & 0x0A) == 2);
        uint32_t f = pcc_flags(c); pcc_flags_pon(c, si ? f | PF_Z : f & ~(uint32_t)PF_Z);
    }
}
static void pon_cr0(struct pcc *c, uint32_t v)
{
    if ((v & 0x80000001u) == 0x80000000u) falta(c, PCX_GP, 0);
    if (c->nivel < PCN_486) v = (v & 0x8000000Fu) | 0x10; else { if ((v & 0x60000000u) == 0x20000000u) falta(c, PCX_GP, 0); v = (v & 0xE005003Fu) | 0x10; }
    if ((c->cr0 ^ v) & 0x80010000u) pcc_tlb_vacia(c);
    c->cr0 = v;
    if (!(v & 1)) pon_cpl(c, 0);
    derechos_todos(c);
}
