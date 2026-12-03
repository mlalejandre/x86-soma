/* SOMA_462_RAR: ver arc_ppmd.h. Ppmd7.c (Igor Pavlov, dominio publico) con referencias de 32 bits y cada acceso comprobado. */
#include "arc_ppmd.h"

#define UNIT 12u
#define MAX_FREQ 124u
#define BIN_SCALE (1u << 14)
#define PERIOD_BITS 7u
#define TOPV (1u << 24)

static const uint16_t kInitBinEsc[8] = { 0x3CDD, 0x1F3F, 0x59BF, 0x48F3, 0x64A1, 0x5ABC, 0x6632, 0x6051 };
static const uint8_t kExpEscape[16] = { 25, 14, 9, 7, 5, 5, 4, 4, 4, 3, 3, 3, 2, 2, 2, 2 };

/* ---------------------------------------------------------------- el monton, comprobado */
static int dentro(struct appm *p, uint32_t o, uint32_t k) { if (o > p->mtam || k > p->mtam - o) { p->err = 1; return 0; } return 1; }
static uint32_t r8(struct appm *p, uint32_t o) { return dentro(p, o, 1) ? p->m[o] : 0; }
static uint32_t r16(struct appm *p, uint32_t o) { return dentro(p, o, 2) ? (uint32_t)p->m[o] | ((uint32_t)p->m[o + 1] << 8) : 0; }
static uint32_t r32(struct appm *p, uint32_t o)
{
    if (!dentro(p, o, 4)) return 0;
    return (uint32_t)p->m[o] | ((uint32_t)p->m[o + 1] << 8) | ((uint32_t)p->m[o + 2] << 16) | ((uint32_t)p->m[o + 3] << 24);
}
static void w8(struct appm *p, uint32_t o, uint32_t v) { if (dentro(p, o, 1)) p->m[o] = (uint8_t)v; }
static void w16(struct appm *p, uint32_t o, uint32_t v) { if (dentro(p, o, 2)) { p->m[o] = (uint8_t)v; p->m[o + 1] = (uint8_t)(v >> 8); } }
static void w32(struct appm *p, uint32_t o, uint32_t v)
{
    if (!dentro(p, o, 4)) return;
    p->m[o] = (uint8_t)v; p->m[o + 1] = (uint8_t)(v >> 8); p->m[o + 2] = (uint8_t)(v >> 16); p->m[o + 3] = (uint8_t)(v >> 24);
}
static void copia12(struct appm *p, uint32_t d, uint32_t s, uint32_t nu)
{
    uint32_t n = nu * UNIT;
    if (!dentro(p, d, n) || !dentro(p, s, n)) return;
    for (uint32_t i = 0; i < n; i++) p->m[d + i] = p->m[s + i];
}
/* un contexto: NumStats @0, SummFreq @2, Stats @4, Suffix @8; su estado unico empieza en +2.
 * un estado (6 bytes): Symbol @0, Freq @1, Successor @2 (32 bits) */
#define NS(c)   r16(p, (c))
#define SF(c)   r16(p, (c) + 2)
#define STATS(c) r32(p, (c) + 4)
#define SUF(c)  r32(p, (c) + 8)
#define SYM(s)  r8(p, (s))
#define FREQ(s) r8(p, (s) + 1)
#define SUCC(s) r32(p, (s) + 2)
#define ONE(c)  ((c) + 2)

static uint32_t i2u(struct appm *p, uint32_t i) { if (i >= APPM_NIDX) { p->err = 1; return 1; } return p->e->indx2units[i]; }
static uint32_t u2i(struct appm *p, uint32_t nu) { if (nu < 1 || nu > 128) { p->err = 1; return 0; } return p->e->units2indx[nu - 1]; }

static void tablas(struct appm_est *e)
{
    uint32_t i, k, m;
    for (i = 0, k = 0; i < APPM_NIDX; i++) {
        uint32_t step = (i >= 12 ? 4 : (i >> 2) + 1);
        do { e->units2indx[k++] = (uint8_t)i; } while (--step);
        e->indx2units[i] = (uint8_t)k;
    }
    e->ns2bsindx[0] = 0; e->ns2bsindx[1] = 2;
    for (i = 2; i < 11; i++) e->ns2bsindx[i] = 4;
    for (i = 11; i < 256; i++) e->ns2bsindx[i] = 6;
    for (i = 0; i < 3; i++) e->ns2indx[i] = (uint8_t)i;
    for (m = i, k = 1; i < 256; i++) {
        e->ns2indx[i] = (uint8_t)m;
        if (--k == 0) k = (++m) - 2;
    }
    for (i = 0; i < 0x40; i++) e->hb2flag[i] = 0;
    for (; i < 0x100; i++) e->hb2flag[i] = 8;
}

/* ---------------------------------------------------------------- el reparto de memoria */
static void inserta(struct appm *p, uint32_t nodo, uint32_t indx)
{
    if (indx >= APPM_NIDX) { p->err = 1; return; }
    w32(p, nodo, p->e->free_list[indx]);
    p->e->free_list[indx] = nodo;
}
static uint32_t quita(struct appm *p, uint32_t indx)
{
    if (indx >= APPM_NIDX) { p->err = 1; return 0; }
    uint32_t nodo = p->e->free_list[indx];
    p->e->free_list[indx] = r32(p, nodo);
    return nodo;
}
static void parte(struct appm *p, uint32_t ptr, uint32_t viejo, uint32_t nuevo)
{
    uint32_t nu = i2u(p, viejo) - i2u(p, nuevo), i;
    ptr += i2u(p, nuevo) * UNIT;
    if (i2u(p, i = u2i(p, nu)) != nu) {
        uint32_t k = i2u(p, --i);
        inserta(p, ptr + k * UNIT, nu - k - 1);
    }
    inserta(p, ptr, i);
}
static void junta_libres(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t head = e->align + e->size, n = head, i, tope = p->mtam / UNIT + 64, vueltas = 0;
    e->glue_count = 255;
    for (i = 0; i < APPM_NIDX; i++) {
        uint32_t nu = i2u(p, i), next = e->free_list[i];
        e->free_list[i] = 0;
        while (next != 0 && !p->err) {
            uint32_t nodo = next;
            w32(p, nodo + 4, n);               /* nodo->Next = n */
            w32(p, n + 8, next);               /* NODE(n)->Prev = next */
            n = next;
            next = r32(p, nodo);
            w16(p, nodo, 0); w16(p, nodo + 2, nu);
            if (++vueltas > tope) { p->err = 1; return; }
        }
    }
    w16(p, head, 1); w32(p, head + 4, n); w32(p, n + 8, head);
    if (e->lo_unit != e->hi_unit) w16(p, e->lo_unit, 1);
    vueltas = 0;
    while (n != head && !p->err) {
        uint32_t nodo = n, nu = r16(p, nodo + 2);
        for (;;) {
            uint32_t nodo2 = nodo + nu * UNIT;
            nu += r16(p, nodo2 + 2);
            if (r16(p, nodo2) != 0 || nu >= 0x10000 || p->err) break;
            w32(p, r32(p, nodo2 + 8) + 4, r32(p, nodo2 + 4));
            w32(p, r32(p, nodo2 + 4) + 8, r32(p, nodo2 + 8));
            w16(p, nodo + 2, nu);
            if (++vueltas > tope) { p->err = 1; return; }
        }
        n = r32(p, nodo + 4);
        if (++vueltas > tope) { p->err = 1; return; }
    }
    vueltas = 0;
    for (n = r32(p, head + 4); n != head && !p->err;) {
        uint32_t nodo = n, nu, next = r32(p, nodo + 4);
        for (nu = r16(p, nodo + 2); nu > 128; nu -= 128, nodo += 128 * UNIT) inserta(p, nodo, APPM_NIDX - 1);
        if (nu == 0) { p->err = 1; return; }
        if (i2u(p, i = u2i(p, nu)) != nu) {
            uint32_t k = i2u(p, --i);
            inserta(p, nodo + k * UNIT, nu - k - 1);
        }
        inserta(p, nodo, i);
        n = next;
        if (++vueltas > tope) { p->err = 1; return; }
    }
}
static uint32_t pide_raro(struct appm *p, uint32_t indx)
{
    struct appm_est *e = p->e;
    uint32_t i;
    if (e->glue_count == 0) {
        junta_libres(p);
        if (p->err) return 0;
        if (e->free_list[indx] != 0) return quita(p, indx);
    }
    i = indx;
    do {
        if (++i == APPM_NIDX) {
            uint32_t nb = i2u(p, indx) * UNIT;
            e->glue_count--;
            return (e->units_start - e->text > nb) ? (e->units_start -= nb) : 0;
        }
    } while (e->free_list[i] == 0);
    uint32_t r = quita(p, i);
    parte(p, r, i, indx);
    return r;
}
static uint32_t pide(struct appm *p, uint32_t indx)
{
    struct appm_est *e = p->e;
    if (indx >= APPM_NIDX) { p->err = 1; return 0; }
    if (e->free_list[indx] != 0) return quita(p, indx);
    uint32_t nb = i2u(p, indx) * UNIT;
    if (nb <= e->hi_unit - e->lo_unit) { uint32_t r = e->lo_unit; e->lo_unit += nb; return r; }
    return pide_raro(p, indx);
}
static uint32_t encoge(struct appm *p, uint32_t viejo, uint32_t old_nu, uint32_t new_nu)
{
    uint32_t i0 = u2i(p, old_nu), i1 = u2i(p, new_nu);
    if (i0 == i1) return viejo;
    if (p->e->free_list[i1] != 0) {
        uint32_t ptr = quita(p, i1);
        copia12(p, ptr, viejo, new_nu);
        inserta(p, viejo, i0);
        return ptr;
    }
    parte(p, viejo, i0, i1);
    return viejo;
}
static void pon_succ(struct appm *p, uint32_t s, uint32_t v) { w32(p, s + 2, v); }
static void cambia(struct appm *p, uint32_t a, uint32_t b)
{
    if (!dentro(p, a, 6) || !dentro(p, b, 6)) return;
    for (int i = 0; i < 6; i++) { uint8_t t = p->m[a + i]; p->m[a + i] = p->m[b + i]; p->m[b + i] = t; }
}
static void copia6(struct appm *p, uint32_t d, uint32_t s)
{
    if (!dentro(p, d, 6) || !dentro(p, s, 6)) return;
    uint8_t t[6]; for (int i = 0; i < 6; i++) t[i] = p->m[s + i];
    for (int i = 0; i < 6; i++) p->m[d + i] = t[i];
}

/* ---------------------------------------------------------------- el modelo */
static void reinicia(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t i, k, m;
    for (i = 0; i < APPM_NIDX; i++) e->free_list[i] = 0;
    e->text = e->align;
    e->hi_unit = e->text + e->size;
    e->lo_unit = e->units_start = e->hi_unit - e->size / 8 / UNIT * 7 * UNIT;
    e->glue_count = 0;
    e->order_fall = e->max_order;
    e->run_length = e->init_rl = -(int32_t)((e->max_order < 12) ? e->max_order : 12) - 1;
    e->prev_success = 0;
    e->hi_unit -= UNIT;
    e->min_ctx = e->max_ctx = e->hi_unit;
    w32(p, e->min_ctx + 8, 0); w16(p, e->min_ctx, 256); w16(p, e->min_ctx + 2, 257);
    e->found = e->lo_unit;
    e->lo_unit += (256 / 2) * UNIT;
    w32(p, e->min_ctx + 4, e->found);
    for (i = 0; i < 256; i++) { uint32_t s = e->found + 6 * i; w8(p, s, i); w8(p, s + 1, 1); w32(p, s + 2, 0); }
    for (i = 0; i < 128; i++)
        for (k = 0; k < 8; k++) {
            uint16_t val = (uint16_t)(BIN_SCALE - kInitBinEsc[k] / (i + 2));
            for (m = 0; m < 64; m += 8) e->binsumm[i][k + m] = val;
        }
    for (i = 0; i < 25; i++)
        for (k = 0; k < 16; k++) {
            struct appm_see *s = &e->see[i][k];
            s->shift = (uint8_t)(PERIOD_BITS - 4);
            s->summ = (uint16_t)((5 * i + 10) << s->shift);
            s->count = 4;
        }
}
int appm_ini(struct appm *p, uint32_t tam, uint32_t orden)
{
    struct appm_est *e = p->e;
    if (tam < UNIT || orden < 2 || orden > 64 || appm_monton(tam) > p->mtam) return -1;
    tablas(e);
    e->magic = APPM_MAGIC;
    e->align = 4 - (tam & 3);
    e->size = tam;
    e->max_order = orden;
    p->err = 0;
    reinicia(p);
    e->dummy.shift = PERIOD_BITS; e->dummy.summ = 0; e->dummy.count = 64;
    return p->err ? -1 : 0;
}
int appm_sano(struct appm *p)
{
    struct appm_est *e = p->e;
    if (e->magic != APPM_MAGIC || e->align < 1 || e->align > 4 || e->size < UNIT || appm_monton(e->size) > p->mtam) return -1;
    if (e->max_order < 2 || e->max_order > 64) return -1;
    tablas(e);                                       /* las tablas fijas: se rehacen siempre */
    for (int i = 0; i < 25; i++) for (int k = 0; k < 16; k++) if (e->see[i][k].shift > PERIOD_BITS) return -1;
    if (e->dummy.shift > PERIOD_BITS) return -1;
    return 0;
}

static uint32_t crea_sucesores(struct appm *p, int salta)
{
    struct appm_est *e = p->e;
    uint32_t c = e->min_ctx, up_branch = SUCC(e->found), ps[64], nps = 0, fsym = SYM(e->found), vueltas = 0;
    if (!salta) ps[nps++] = e->found;
    while (SUF(c) && !p->err) {
        uint32_t s, succ;
        c = SUF(c);
        if (NS(c) != 1) {
            uint32_t ns = NS(c), j = 0;
            for (s = STATS(c); SYM(s) != fsym; s += 6) if (++j >= ns || p->err) { p->err = 1; return 0; }
        } else s = ONE(c);
        succ = SUCC(s);
        if (succ != up_branch) {
            c = succ;
            if (nps == 0) return c;
            break;
        }
        if (nps >= 64 || ++vueltas > 300) { p->err = 1; return 0; }
        ps[nps++] = s;
    }
    uint32_t up_sym = r8(p, up_branch), up_succ = up_branch + 1, up_freq;
    if (NS(c) == 1) up_freq = FREQ(ONE(c));
    else {
        uint32_t s, cf, s0, ns = NS(c), j = 0;
        for (s = STATS(c); SYM(s) != up_sym; s += 6) if (++j >= ns || p->err) { p->err = 1; return 0; }
        cf = FREQ(s) - 1;
        s0 = SF(c) - NS(c) - cf;
        if (2 * cf > s0 && s0 == 0) { p->err = 1; return 0; }
        up_freq = 1 + ((2 * cf <= s0) ? (5 * cf > s0) : ((2 * cf + 3 * s0 - 1) / (2 * s0)));
    }
    while (nps != 0 && !p->err) {
        uint32_t c1;
        if (e->hi_unit != e->lo_unit) c1 = (e->hi_unit -= UNIT);
        else if (e->free_list[0] != 0) c1 = quita(p, 0);
        else { c1 = pide_raro(p, 0); if (!c1) return 0; }
        w16(p, c1, 1);
        w8(p, c1 + 2, up_sym); w8(p, c1 + 3, up_freq); w32(p, c1 + 4, up_succ);
        w32(p, c1 + 8, c);
        pon_succ(p, ps[--nps], c1);
        c = c1;
    }
    return c;
}
static void actualiza(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t succ, fsucc = SUCC(e->found), c, s0, ns, fsym = SYM(e->found), vueltas = 0;
    if (FREQ(e->found) < MAX_FREQ / 4 && SUF(e->min_ctx) != 0) {
        c = SUF(e->min_ctx);
        if (NS(c) == 1) {
            uint32_t s = ONE(c);
            if (FREQ(s) < 32) w8(p, s + 1, FREQ(s) + 1);
        } else {
            uint32_t s = STATS(c), j = 0, nsc = NS(c);
            if (SYM(s) != fsym) {
                do { s += 6; if (++j >= nsc || p->err) { p->err = 1; return; } } while (SYM(s) != fsym);
                if (FREQ(s) >= FREQ(s - 6)) { cambia(p, s, s - 6); s -= 6; }
            }
            if (FREQ(s) < MAX_FREQ - 9) { w8(p, s + 1, FREQ(s) + 2); w16(p, c + 2, SF(c) + 2); }
        }
    }
    if (e->order_fall == 0) {
        e->min_ctx = e->max_ctx = crea_sucesores(p, 1);
        if (e->min_ctx == 0) { if (!p->err) reinicia(p); return; }
        pon_succ(p, e->found, e->min_ctx);
        return;
    }
    w8(p, e->text, fsym); e->text++;
    succ = e->text;
    if (e->text >= e->units_start) { reinicia(p); return; }
    if (fsucc) {
        if (fsucc <= succ) {
            uint32_t cs = crea_sucesores(p, 0);
            if (cs == 0) { if (!p->err) reinicia(p); return; }
            fsucc = cs;
        }
        if (--e->order_fall == 0) {
            succ = fsucc;
            e->text -= (e->max_ctx != e->min_ctx);
        }
    } else {
        pon_succ(p, e->found, succ);
        fsucc = e->min_ctx;
    }
    s0 = SF(e->min_ctx) - (ns = NS(e->min_ctx)) - (FREQ(e->found) - 1);
    for (c = e->max_ctx; c != e->min_ctx && !p->err; c = SUF(c)) {
        uint32_t ns1, cf, sf;
        if (++vueltas > 300) { p->err = 1; return; }
        if ((ns1 = NS(c)) != 1) {
            if ((ns1 & 1) == 0) {
                uint32_t old_nu = ns1 >> 1, i = u2i(p, old_nu);
                if (i != u2i(p, old_nu + 1)) {
                    uint32_t ptr = pide(p, i + 1), old;
                    if (!ptr) { if (!p->err) reinicia(p); return; }
                    old = STATS(c);
                    copia12(p, ptr, old, old_nu);
                    inserta(p, old, i);
                    w32(p, c + 4, ptr);
                }
            }
            w16(p, c + 2, SF(c) + (2 * ns1 < ns) + 2 * ((4 * ns1 <= ns) & (SF(c) <= 8 * ns1)));
        } else {
            uint32_t s = pide(p, 0);
            if (!s) { if (!p->err) reinicia(p); return; }
            copia6(p, s, ONE(c));
            w32(p, c + 4, s);
            if (FREQ(s) < MAX_FREQ / 4 - 1) w8(p, s + 1, FREQ(s) << 1);
            else w8(p, s + 1, MAX_FREQ - 4);
            w16(p, c + 2, FREQ(s) + e->init_esc + (ns > 3));
        }
        cf = 2 * FREQ(e->found) * (SF(c) + 6);
        sf = s0 + SF(c);
        if (cf < 6 * sf) {
            cf = 1 + (cf > sf) + (cf >= 4 * sf);
            w16(p, c + 2, SF(c) + 3);
        } else {
            cf = 4 + (cf >= 9 * sf) + (cf >= 12 * sf) + (cf >= 15 * sf);
            w16(p, c + 2, SF(c) + cf);
        }
        {
            uint32_t s = STATS(c) + ns1 * 6;
            pon_succ(p, s, succ);
            w8(p, s, fsym);
            w8(p, s + 1, cf);
            w16(p, c, ns1 + 1);
        }
    }
    e->max_ctx = e->min_ctx = fsucc;
}
static void reescala(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t i, adder, sum, esc, mc = e->min_ctx, stats = STATS(mc), s = e->found, ns0 = NS(mc), vueltas = 0;
    if (ns0 < 2 || ns0 > 256 || s < stats || (s - stats) % 6 != 0 || (s - stats) / 6 >= ns0) { p->err = 1; return; }
    {
        uint8_t t[6];
        if (!dentro(p, s, 6)) return;
        for (int k = 0; k < 6; k++) t[k] = p->m[s + k];
        for (; s != stats; s -= 6) copia6(p, s, s - 6);
        if (!dentro(p, s, 6)) return;
        for (int k = 0; k < 6; k++) p->m[s + k] = t[k];
    }
    esc = SF(mc) - FREQ(s);
    w8(p, s + 1, FREQ(s) + 4);
    adder = (e->order_fall != 0);
    w8(p, s + 1, (FREQ(s) + adder) >> 1);
    sum = FREQ(s);
    i = ns0 - 1;
    do {
        s += 6;
        esc -= FREQ(s);
        w8(p, s + 1, (FREQ(s) + adder) >> 1);
        sum += FREQ(s);
        if (FREQ(s) > FREQ(s - 6)) {
            uint32_t s1 = s; uint8_t t[6];
            if (!dentro(p, s1, 6)) return;
            for (int k = 0; k < 6; k++) t[k] = p->m[s1 + k];
            do { copia6(p, s1, s1 - 6); s1 -= 6; if (++vueltas > 70000 || p->err) { p->err = 1; return; } } while (s1 != stats && t[1] > FREQ(s1 - 6));
            if (!dentro(p, s1, 6)) return;
            for (int k = 0; k < 6; k++) p->m[s1 + k] = t[k];
        }
    } while (--i && !p->err);
    if (FREQ(s) == 0) {
        uint32_t num = NS(mc), n0, n1;
        i = 0;
        do { i++; s -= 6; if (i >= num) { p->err = 1; return; } } while (FREQ(s) == 0);
        esc += i;
        w16(p, mc, NS(mc) - i);
        if (NS(mc) == 1) {
            uint8_t t[6];
            if (!dentro(p, stats, 6)) return;
            for (int k = 0; k < 6; k++) t[k] = p->m[stats + k];
            do { t[1] = (uint8_t)(t[1] - (t[1] >> 1)); esc >>= 1; } while (esc > 1);
            inserta(p, stats, u2i(p, (num + 1) >> 1));
            e->found = ONE(mc);
            if (!dentro(p, e->found, 6)) return;
            for (int k = 0; k < 6; k++) p->m[e->found + k] = t[k];
            return;
        }
        n0 = (num + 1) >> 1;
        n1 = (NS(mc) + 1) >> 1;
        if (n0 != n1) w32(p, mc + 4, encoge(p, stats, n0, n1));
    }
    w16(p, mc + 2, sum + esc - (esc >> 1));
    e->found = STATS(mc);
}
static struct appm_see *esc_freq(struct appm *p, uint32_t enmasc, uint32_t *escf)
{
    struct appm_est *e = p->e;
    uint32_t mc = e->min_ctx, ns = NS(mc), nomasc = ns - enmasc;
    if (ns != 256) {
        if (nomasc < 1 || nomasc > 256) { p->err = 1; *escf = 1; return &e->dummy; }
        uint32_t fila = e->ns2indx[nomasc - 1];
        uint32_t col = (nomasc < (uint32_t)NS(SUF(mc)) - ns) + 2 * (SF(mc) < 11 * ns) + 4 * (enmasc > nomasc) + e->hibits;
        if (fila >= 25 || col >= 16) { p->err = 1; *escf = 1; return &e->dummy; }
        struct appm_see *see = &e->see[fila][col];
        if (see->shift > PERIOD_BITS) { p->err = 1; *escf = 1; return &e->dummy; }
        uint32_t r = (uint32_t)see->summ >> see->shift;
        see->summ = (uint16_t)(see->summ - r);
        *escf = r + (r == 0);
        return see;
    }
    *escf = 1;
    return &e->dummy;
}
static void see_upd(struct appm_see *s)
{
    if (s->shift < PERIOD_BITS && --s->count == 0) { s->summ = (uint16_t)(s->summ << 1); s->count = (uint8_t)(3u << s->shift++); }
}
static void siguiente(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t c = SUCC(e->found);
    if (e->order_fall == 0 && c > e->text) e->min_ctx = e->max_ctx = c;
    else actualiza(p);
}
static void upd1(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t s = e->found;
    w8(p, s + 1, FREQ(s) + 4);
    w16(p, e->min_ctx + 2, SF(e->min_ctx) + 4);
    if (FREQ(s) > FREQ(s - 6)) {
        cambia(p, s, s - 6);
        e->found = s - 6;
        if (FREQ(e->found) > MAX_FREQ) reescala(p);
    }
    siguiente(p);
}
static void upd1_0(struct appm *p)
{
    struct appm_est *e = p->e;
    e->prev_success = (2 * FREQ(e->found) > SF(e->min_ctx));
    e->run_length += (int32_t)e->prev_success;
    w16(p, e->min_ctx + 2, SF(e->min_ctx) + 4);
    w8(p, e->found + 1, FREQ(e->found) + 4);
    if (FREQ(e->found) > MAX_FREQ) reescala(p);
    siguiente(p);
}
static void upd_bin(struct appm *p)
{
    struct appm_est *e = p->e;
    uint32_t f = FREQ(e->found);
    w8(p, e->found + 1, f + (f < 128 ? 1 : 0));
    e->prev_success = 1;
    e->run_length++;
    siguiente(p);
}
static void upd2(struct appm *p)
{
    struct appm_est *e = p->e;
    w16(p, e->min_ctx + 2, SF(e->min_ctx) + 4);
    w8(p, e->found + 1, FREQ(e->found) + 4);
    if (FREQ(e->found) > MAX_FREQ) reescala(p);
    e->run_length = e->init_rl;
    actualiza(p);
}

/* ---------------------------------------------------------------- el descodificador de rango de RAR */
static uint32_t byte_in(struct appm *p)
{
    if (p->pos < p->n) return p->in[p->pos++];
    if (!p->fin) p->err = 1;                         /* no deberia pasar: quien llama deja margen */
    return 0;
}
void appm_rango_ini(struct appm *p)
{
    struct appm_est *e = p->e;
    e->low = 0; e->bottom = 0; e->range = 0xFFFFFFFFu;
    for (int i = 0; i < 4; i++) e->code = (e->code << 8) | byte_in(p);
    e->bottom = 0x8000;
}
static uint32_t rc_umbral(struct appm *p, uint32_t total)
{
    struct appm_est *e = p->e;
    uint32_t r = total ? e->range / total : 0;
    if (r == 0) { p->err = 1; return 0; }
    e->range = r;
    return (e->code - e->low) / r;
}
static void rc_norm(struct appm *p)
{
    struct appm_est *e = p->e;
    for (int k = 0;; k++) {
        if ((e->low ^ (e->low + e->range)) >= TOPV) {
            if (e->range >= e->bottom) break;
            e->range = (0u - e->low) & (e->bottom - 1);
        }
        if (k > 8) { p->err = 1; break; }
        e->code = (e->code << 8) | byte_in(p);
        e->range <<= 8;
        e->low <<= 8;
    }
}
static void rc_dec(struct appm *p, uint32_t ini, uint32_t tam)
{
    struct appm_est *e = p->e;
    e->low += ini * e->range;
    e->range *= tam;
    rc_norm(p);
}
static uint32_t rc_bit(struct appm *p, uint32_t tam0)
{
    uint32_t v = rc_umbral(p, BIN_SCALE);
    if (v < tam0) { rc_dec(p, 0, tam0); return 0; }
    rc_dec(p, tam0, BIN_SCALE - tam0);
    return 1;
}

/* ---------------------------------------------------------------- un simbolo */
int appm_simbolo(struct appm *p)
{
    struct appm_est *e = p->e;
    uint8_t mask[256];
    uint32_t mc = e->min_ctx, ns = NS(mc);
    if (p->err) return -1;
    if (ns != 1) {
        if (ns < 2 || ns > 256) return -1;
        uint32_t s = STATS(mc), sf = SF(mc), cnt, hi, i;
        if ((cnt = rc_umbral(p, sf)) < (hi = FREQ(s))) {
            rc_dec(p, 0, hi);
            e->found = s;
            uint32_t sym = SYM(s);
            upd1_0(p);
            return p->err ? -1 : (int)sym;
        }
        e->prev_success = 0;
        i = ns - 1;
        do {
            s += 6;
            uint32_t f = FREQ(s);
            if ((hi += f) > cnt) {
                rc_dec(p, hi - f, f);
                e->found = s;
                uint32_t sym = SYM(s);
                upd1(p);
                return p->err ? -1 : (int)sym;
            }
        } while (--i);
        if (cnt >= sf || p->err) return -2;
        e->hibits = e->hb2flag[SYM(e->found)];
        rc_dec(p, hi, sf - hi);
        for (int k = 0; k < 256; k++) mask[k] = 0xFF;
        mask[SYM(s)] = 0;
        i = ns - 1;
        do { s -= 6; mask[SYM(s)] = 0; } while (--i);
    } else {
        uint32_t f = FREQ(ONE(mc));
        if (f < 1 || f > 128) return -1;
        e->hibits = e->hb2flag[SYM(e->found)];
        uint32_t col = e->prev_success + e->ns2bsindx[(NS(SUF(mc)) - 1) & 255] + e->hibits + 2 * e->hb2flag[SYM(ONE(mc))] +
                       (((uint32_t)e->run_length >> 26) & 0x20);
        if (col >= 64) return -1;
        uint16_t *prob = &e->binsumm[f - 1][col];
        if (rc_bit(p, *prob) == 0) {
            *prob = (uint16_t)(*prob + (1u << 7) - ((*prob + 32u) >> 7));
            e->found = ONE(mc);
            uint32_t sym = SYM(e->found);
            upd_bin(p);
            return p->err ? -1 : (int)sym;
        }
        *prob = (uint16_t)(*prob - ((*prob + 32u) >> 7));
        if ((*prob >> 10) >= 16) return -1;
        e->init_esc = kExpEscape[*prob >> 10];
        for (int k = 0; k < 256; k++) mask[k] = 0xFF;
        mask[SYM(ONE(mc))] = 0;
        e->prev_success = 0;
    }
    for (int vuelta = 0; vuelta < 300 && !p->err; vuelta++) {
        uint32_t ps[256], s, fsum, cnt, hi, i, num, enmasc = NS(e->min_ctx), j = 0;
        int k2 = 0;
        do {
            e->order_fall++;
            if (!SUF(e->min_ctx)) return -1;
            e->min_ctx = SUF(e->min_ctx);
            if (++k2 > 300 || p->err) return -1;
        } while (NS(e->min_ctx) == enmasc);
        uint32_t nsm = NS(e->min_ctx);
        if (nsm <= enmasc || nsm > 256) return -1;
        hi = 0;
        s = STATS(e->min_ctx);
        i = 0;
        num = nsm - enmasc;
        do {
            int k = (int)(int8_t)mask[SYM(s)];
            hi += (FREQ(s) & (uint32_t)k);
            ps[i] = s;
            s += 6;
            i -= (uint32_t)k;
            if (++j > nsm || i > 256) return -1;
        } while (i != num);
        struct appm_see *see = esc_freq(p, enmasc, &fsum);
        fsum += hi;
        cnt = rc_umbral(p, fsum);
        if (p->err) return -1;
        if (cnt < hi) {
            uint32_t q = 0;
            hi = 0;
            while ((hi += FREQ(ps[q])) <= cnt) if (++q >= num) return -1;
            s = ps[q];
            rc_dec(p, hi - FREQ(s), FREQ(s));
            see_upd(see);
            e->found = s;
            uint32_t sym = SYM(s);
            upd2(p);
            return p->err ? -1 : (int)sym;
        }
        if (cnt >= fsum) return -2;
        rc_dec(p, hi, fsum - hi);
        see->summ = (uint16_t)(see->summ + fsum);
        do { mask[SYM(ps[--i])] = 0; } while (i != 0);
    }
    return -1;
}
