/* SOMA_1225_MAC_030: la MMU del 68030 (MC68030UM, capitulo 9): registros transparentes, arboles de hasta cuatro niveles con descriptores cortos y largos, limites,
 * paginas anticipadas, indirectos, y las instrucciones PMOVE, PTEST, PLOAD y PFLUSH. Se incluye en mac_cpu.c. */
static uint32_t fis_l32(struct mcpu *c, uint32_t a) { uint8_t *p = c->pagina(c->ctx, a & ~0xFFFu, 0); uint32_t v = 0; c->cic += 3; if (p) return g32(p + (a & 0xFFC)); if (c->lee(c->ctx, a & ~3u, 4, &v)) return 0; return v; }
static void fis_e32(struct mcpu *c, uint32_t a, uint32_t v) { uint8_t *p = c->pagina(c->ctx, a & ~0xFFFu, 1); if (p) p32(p + (a & 0xFFC), v); }
static int transparente(const struct mcpu *c, uint32_t a, int esc, uint32_t fc)
{
    for (int i = 0; i < 2; i++) { uint32_t t = c->tt[i]; if (!(t & 0x8000) || ((a ^ t) & ~(t << 8) & 0xFF000000u) || ((fc ^ t >> 4) & ~t & 7)) continue; if ((t & 0x100) || !!(t & 0x200) == !esc) return 1; }
    return 0;
}
enum { MS_B = 0x8000, MS_L = 0x4000, MS_S = 0x2000, MS_W = 0x800, MS_I = 0x400, MS_M = 0x200, MS_T = 0x40 };
/* recorre el arbol. Devuelve los bits de MMUSR; con marca, pone los bits de usada y modificada */
static uint32_t camina(struct mcpu *c, uint32_t a, uint32_t fc, int esc, int niveles, int marca, uint32_t *fis, uint32_t *cual)
{
    uint64_t rp = (c->tc >> 25 & 1) && (fc & 4) ? c->srp : c->crp; uint32_t h = (uint32_t)(rp >> 32), tabla = (uint32_t)rp & ~15u, dt = h & 3, lim = h >> 16, st = 0, n = 0, dado = c->tc >> 16 & 15; int k = c->tc >> 24 & 1 ? -1 : 0, conlim = 1;
    *cual = 0; if (!dt) return MS_I;
    if (dt == 1) { *fis = tabla + a; return 0; }
    for (;;) {
        uint32_t ti = k < 0 ? 0 : c->tc >> (12 - 4 * k) & 15, i = k < 0 ? fc : a << dado >> (32 - ti); if (k >= 0) { if (!ti) return st | MS_I | n; dado += ti; }
        if (conlim && (lim >> 15 ? i < (lim & 0x7FFF) : i > lim)) return st | MS_L | MS_I | n;
        uint32_t d = tabla + i * (dt == 3 ? 8 : 4), v = fis_l32(c, d), lo = v; *cual = d; n++; k++;
        int largo = dt == 3, fin = k > 3 || !(c->tc >> (12 - 4 * k) & 15); if (largo) { lo = fis_l32(c, d + 4); if (v & 0x100 && !(fc & 4)) st |= MS_S; }
        uint32_t ty = v & 3; if (!ty) return st | MS_I | n;
        if (ty != 1 && fin) {                                    /* indirecto: el de verdad esta en otra parte */
            if (v & 4) st |= MS_W;
            d = lo & ~3u; largo = ty == 3; v = lo = fis_l32(c, d); *cual = d; n++; if (largo) { lo = fis_l32(c, d + 4); if (v & 0x100 && !(fc & 4)) st |= MS_S; }
            if ((v & 3) != 1) return st | MS_I | n;
            ty = 1;
        }
        if (v & 4) st |= MS_W;
        uint32_t u = v | 8; if (ty == 1 && esc && !(st & (MS_W | MS_S))) u |= 16;
        if (marca && u != v) fis_e32(c, d, u);
        if (ty == 1) { if (v & 16) st |= MS_M; *fis = (lo & (0xFFFFFFFFu << (c->tc >> 20 & 15)) & 0xFFFFFF00u) + (dado ? a << dado >> dado : a); return st | n; }
        if ((int)n == niveles) return st | n;
        conlim = largo; lim = v >> 16; tabla = lo & ~15u; dt = ty;
    }
}
static uint32_t traduce4(struct mcpu *c, uint32_t a, int esc, uint32_t fc);      /* SOMA_1248_MAC_040 */
static uint32_t traduce(struct mcpu *c, uint32_t a, int esc, uint32_t fc)
{
    if (c->modelo == 40) return traduce4(c, a, esc, fc);
    if (c->modelo != 30 || !(c->tc >> 31) || fc == 7 || transparente(c, a, esc, fc)) return a;
    uint32_t f = 0, q, s = camina(c, a, fc, esc, 7, 1, &f, &q); if (s & (MS_I | MS_S | MS_L) || (esc && s & MS_W)) { fallo(c, 1, a, fc, esc, 1, 0); return 0; }
    return f;
}
static uint32_t cod_fc(struct mcpu *c, uint32_t e) { e &= 31; return e == 0 ? c->sfc : e == 1 ? c->dfc : e & 16 ? e & 7 : D(e & 7) & 7; }
static void mmu(struct mcpu *c, uint32_t op)
{
    if ((op & 0xFFC0) != 0xF000) { exc(c, 11, 0, c->pc0); return; }
    SUPERV(); uint32_t e = pide16(c), g = e >> 13; if (c->err) return;
    if (g == 0 || g == 2 || g == 3) {                            /* PMOVE */
        EXIGE(CTR | ALT); uint32_t a = dir_de(c, op & 63, 0), p = e >> 10 & 7; int sale = e >> 9 & 1; if (c->err) return;
        if (g == 0) { if (p != 2 && p != 3) { ilegal(c); return; } if (sale) e32(c, a, c->tt[p - 2]); else { uint32_t v = l32(c, a); if (!c->err) c->tt[p - 2] = v & 0xFFFF8777u; } }
        else if (g == 3) { if (sale) e16(c, a, c->mmusr); else { uint32_t v = l16(c, a); if (!c->err) c->mmusr = (uint16_t)(v & 0xEE47); } return; }
        else if (p == 0) {
            if (sale) e32(c, a, c->tc);
            else {
                uint32_t v = l32(c, a); if (c->err) return; c->tc = v & 0x83FFFFFFu;
                if (v >> 31) { uint32_t s = (v >> 20 & 15) + (v >> 16 & 15); for (int i = 12; i >= 0 && (v >> i & 15); i -= 4) s += v >> i & 15; if (s != 32 || !(v >> 23 & 1)) { c->tc &= 0x7FFFFFFFu; exc(c, 56, 2, c->pc); return; } }      /* mal hecho: MMU configuration error */
            }
        }
        else if (p == 2 || p == 3) {
            uint64_t *r = p == 2 ? &c->srp : &c->crp; if (sale) { e32(c, a, (uint32_t)(*r >> 32)); e32(c, a + 4, (uint32_t)*r); } else { uint32_t h = l32(c, a), l = l32(c, a + 4); if (c->err) return; if (!(h & 3)) { exc(c, 56, 2, c->pc); return; } *r = (uint64_t)h << 32 | l; }
        } else { ilegal(c); return; }
        if (!sale) mcpu_vacia(c);
        return;
    }
    if (g == 1) {                                                /* PFLUSH y PLOAD: aqui no se guardan traducciones, solo las paginas ya encontradas */
        if ((e >> 10 & 7) == 0) { EXIGE(CTR | ALT); uint32_t a = dir_de(c, op & 63, 0), f, q; if (c->err) return; (void)camina(c, a, cod_fc(c, e), !(e >> 9 & 1), 7, 1, &f, &q); }
        else if ((e >> 10 & 7) == 6) { EXIGE(CTR | ALT); (void)dir_de(c, op & 63, 0); if (c->err) return; }
        mcpu_vacia(c); return;
    }
    if (g == 4) {                                                /* PTEST */
        EXIGE(CTR | ALT); uint32_t a = dir_de(c, op & 63, 0), fc = cod_fc(c, e), f, q = 0, s; int esc = !(e >> 9 & 1), niv = e >> 10 & 7; if (c->err) return;
        if (transparente(c, a, esc, fc)) s = MS_T; else if (!(c->tc >> 31)) s = MS_I; else s = camina(c, a, fc, esc, niv ? niv : 7, 0, &f, &q);
        if (!niv) s &= ~7u; else if (s == MS_T) s = 0;
        c->mmusr = (uint16_t)s; if (e & 0x100) A(e >> 5 & 7) = q;
        return;
    }
    exc(c, 11, 0, c->pc0);
}
