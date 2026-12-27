/* SOMA_1248_MAC_040: lo que tiene de distinto el 68040 (MC68040UM y M68000PRM): su MMU, de tres niveles fijos y paginas de 4 u 8 KB, con sus cuatro registros transparentes;
 * MOVE16, CINV, CPUSH, PFLUSH y PTEST; el marco de fallo de acceso ($7) y, en el 68LC040, que no lleva coma flotante, el de «no esta» ($4). Se incluye en mac_cpu.c.
 * El de verdad, tras un fallo, sigue por donde iba y deja las escrituras pendientes en el marco; aqui la instruccion se deshace y se repite entera, y no queda ninguna. */
enum { M4_B = 0x800, M4_G = 0x400, M4_S = 0x80, M4_M = 0x10, M4_U = 8, M4_W = 4, M4_T = 2, M4_R = 1 };
static int trans4(const struct mcpu *c, uint32_t a, uint32_t fc)      /* 0, no; 1, si; 2, si, pero no se puede escribir */
{
    const uint32_t *t = (fc & 3) == 2 ? c->itt : c->dtt;
    for (int i = 0; i < 2; i++) { uint32_t v = t[i]; if (!(v & 0x8000) || ((a ^ v) & ~(v << 8) & 0xFF000000u) || (!(v & 0x4000) && !(v & 0x2000) != !(fc & 4))) continue; return v & M4_W ? 2 : 1; }
    return 0;
}
/* recorre las tablas. Devuelve lo que diria MMUSR: la pagina fisica y sus bits; sin M4_R, no hay pagina */
static uint32_t camina4(struct mcpu *c, uint32_t a, uint32_t fc, int esc)
{
    uint32_t w = 0, g8 = c->tc4 >> 14 & 1, d = ((fc & 4 ? c->srp4 : c->urp) & ~0x1FFu) + (a >> 25) * 4, v = fis_l32(c, d);
    if (!(v & 2)) return 0;
    if (!(v & M4_U)) fis_e32(c, d, v | M4_U);
    w |= v & M4_W; d = (v & ~0x1FFu) + (a >> 18 & 127) * 4; v = fis_l32(c, d); if (!(v & 2)) return 0;
    if (!(v & M4_U)) fis_e32(c, d, v | M4_U);
    w |= v & M4_W; d = g8 ? (v & ~0x7Fu) + (a >> 13 & 31) * 4 : (v & ~0xFFu) + (a >> 12 & 63) * 4; v = fis_l32(c, d);
    if ((v & 3) == 2) { d = v & ~3u; v = fis_l32(c, d); if ((v & 3) == 2) return 0; }      /* indirecto, una vez */
    if (!(v & 3)) return 0;
    uint32_t u = v | M4_U; w |= v & M4_W; if (esc && !w && !(v & M4_S && !(fc & 4))) u |= M4_M;
    if (u != v) fis_e32(c, d, u);
    return (v & (g8 ? ~0x1FFFu : ~0xFFFu)) | (g8 ? a & 0x1000 : 0) | (u & 0x7F8) | w | M4_R;
}
static uint32_t traduce4(struct mcpu *c, uint32_t a, int esc, uint32_t fc)
{
    int t = trans4(c, a, fc); if (t == 1 || (t && !esc)) return a;
    if (!t) { if (!(c->tc4 & 0x8000)) return a; uint32_t s = camina4(c, a, fc, esc); if ((s & M4_R) && !(s & M4_S && !(fc & 4)) && !(esc && s & M4_W)) return (s & ~0xFFFu) | (a & 0xFFF); }
    if (!c->err) { fallo(c, 1, a, fc, esc, 1, 0); c->f_atc = 1; }
    return 0;
}
/* el marco de 60 bytes. En SSW: que ha fallado la traduccion y no el bus (bit 10), si leia (8), el tamano y el espacio */
static void marco7(struct mcpu *c, uint32_t sr, uint32_t vec, uint32_t dir)
{
    uint32_t b = c->r[15] -= 60, siz = c->f_n == 1 ? 1 : c->f_n == 2 ? 2 : 0, ssw = (c->f_atc ? 0x400u : 0) | (c->f_esc ? 0 : 0x100u) | siz << 5 | c->f_fc; for (uint32_t i = 8; i < 60; i += 4) e32(c, b + i, 0);
    e16(c, b, sr); e32(c, b + 2, c->pc0); e16(c, b + 6, 0x7000 | vec * 4); e32(c, b + 8, dir); e16(c, b + 0x0C, ssw); e32(c, b + 0x14, dir);
}
static int movec4(struct mcpu *c, uint32_t q, uint32_t *r, int al)      /* 1: era de los suyos */
{
    uint32_t *x, masc = ~0u;
    switch (q) {
    case 2: x = &c->cacr; masc = 0x80008000u; break; case 3: x = &c->tc4; masc = 0xC000; break;
    case 4: case 5: x = &c->itt[q - 4]; masc = 0xFFFFE364u; break; case 6: case 7: x = &c->dtt[q - 6]; masc = 0xFFFFE364u; break;
    case 0x805: x = &c->mmusr4; break; case 0x806: x = &c->urp; masc = ~0x1FFu; break; case 0x807: x = &c->srp4; masc = ~0x1FFu; break;
    default: return 0;
    }
    if (!al) { *r = *x; return 1; }
    *x = *r & masc; if (q > 2 && q != 0x805) mcpu_vacia(c);
    return 1;
}
static void linea16(struct mcpu *c, uint32_t de, uint32_t a)
{
    uint32_t v[4]; de &= ~15u; a &= ~15u; for (uint32_t i = 0; i < 4; i++) v[i] = l32(c, de + i * 4);
    if (!c->err) for (uint32_t i = 0; i < 4; i++) e32(c, a + i * 4, v[i]);
}
static void grupoF4(struct mcpu *c, uint32_t op)                 /* F400h a F7FFh */
{
    uint32_t i = op & 7;
    if ((op & 0xFF00) == 0xF400) { if (!(op & 0x18)) { exc(c, 11, 0, c->pc0); return; } SUPERV(); c->ipag = 1; return; }      /* CINV y CPUSH: aqui no hay caches */
    if ((op & 0xFFE0) == 0xF500) { SUPERV(); mcpu_vacia(c); return; }      /* PFLUSH, los cuatro */
    if ((op & 0xFFD8) == 0xF548) {                               /* PTEST */
        SUPERV(); uint32_t a = A(i), fc = c->dfc; if (trans4(c, a, fc)) c->mmusr4 = M4_T | M4_R; else c->mmusr4 = camina4(c, a, fc, !(op & 0x20)); mcpu_vacia(c); return;
    }
    if ((op & 0xFFF8) == 0xF620) { uint32_t e = pide16(c), j = e >> 12 & 7; if (c->err) return; linea16(c, A(i), A(j)); A(i) += 16; if (j != i) A(j) += 16; return; }      /* MOVE16 (Ax)+,(Ay)+ */
    if ((op & 0xFFE0) == 0xF600) { uint32_t b = pide32(c), a = A(i); if (c->err) return; if (op & 8) linea16(c, b, a); else linea16(c, a, b); if (!(op & 0x10)) A(i) = a + 16; return; }
    exc(c, 11, 0, c->pc0);
}
/* una de coma flotante en un 68LC040: se guarda donde acaba, la direccion de su dato y donde empezaba, para quien la quiera hacer por programa */
static void sin_fpu(struct mcpu *c, uint32_t op)
{
    static const uint8_t N[8] = { 4, 4, 12, 12, 2, 8, 1, 12 }; uint32_t t = op >> 6 & 7, m = op & 63, ea = 0; int n = 0;
    if (t == 0) { uint32_t e = pide16(c), g = e >> 13; n = g == 2 || g == 3 ? N[e >> 10 & 7] : g > 5 ? 12 : 4; if (g == 0 || (g == 2 && (e >> 10 & 7) == 7)) n = 0; }
    else if (t == 1) { (void)pide16(c); if ((m & 0x38) == 8) (void)pide16(c); else if (m >= 0x3A) { if ((m & 7) == 2) (void)pide16(c); else if ((m & 7) == 3) (void)pide32(c); } else n = 1; }
    else if (t == 2) (void)pide16(c); else if (t == 3) (void)pide32(c); else if (t < 6) { SUPERV(); n = 4; }
    if (n && m >= 16) { if (m == 0x3C) { ea = c->pc; c->pc += (uint32_t)(n < 2 ? 2 : n); } else ea = dir_de(c, m, n); }
    if (c->err) return;
    uint32_t sig = c->pc, de = c->pc0; for (int i = 0; i < 16; i++) c->r[i] = c->g.r[i];
    uint32_t sr = mcpu_sr(c); c->cuenta_exc[11]++; modo(c, 1, c->m); c->t = 0; c->cic += 20; mete32(c, de); mete32(c, ea); mete16(c, 0x4000 | 11 * 4); mete32(c, sig); mete16(c, sr); c->pc = l32(c, c->vbr + 11 * 4);
}
