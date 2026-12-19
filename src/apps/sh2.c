/* SOMA_711_32X: ver sh2.h */
#include "sh2.h"

#define T_ 0x001u
#define S_ 0x002u
#define Q_ 0x100u
#define M_ 0x200u
#define SR_MASC 0x3F3u

/* ---------------------------------------------------------------- memoria */
static struct sh2_zona *zona(struct sh2 *c, uint32_t a)
{
    for (int i = 0; i < SH2_ZONAS; i++) { struct sh2_zona *z = &c->zona[i]; if (z->p && (a & ~z->mascara) == z->ini) return z; }
    return 0;
}
static uint32_t oc_lee(struct sh2 *c, uint32_t a, int tam);
static void oc_esc(struct sh2 *c, uint32_t a, uint32_t v, int tam);

static uint8_t lee8(struct sh2 *c, uint32_t a)
{
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z) return z->p[a & z->mascara];
        if (c->espera) c->t += c->espera(c->ctx, a);
        return c->lee8(c->ctx, a);
    }
    case 6: return c->cache[a & 0xFFF];
    case 7: if (a >= 0xFFFFFE00u) return (uint8_t)oc_lee(c, a, 1); return 0;
    default: return 0;
    }
}
static uint16_t lee16(struct sh2 *c, uint32_t a)
{
    a &= ~1u;
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z) { const uint8_t *p = z->p + (a & z->mascara); return (uint16_t)(p[0] << 8 | p[1]); }
        if (c->espera) c->t += c->espera(c->ctx, a);
        return c->lee16(c->ctx, a);
    }
    case 6: return (uint16_t)(c->cache[a & 0xFFF] << 8 | c->cache[(a + 1) & 0xFFF]);
    case 7: if (a >= 0xFFFFFE00u) return (uint16_t)oc_lee(c, a, 2); return 0;
    default: return 0;
    }
}
static uint32_t lee32(struct sh2 *c, uint32_t a)
{
    a &= ~3u;
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z) { const uint8_t *p = z->p + (a & z->mascara); return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
        if (c->espera) c->t += c->espera(c->ctx, a);
        return c->lee32(c->ctx, a);
    }
    case 6: { uint32_t k = a & 0xFFF; return (uint32_t)c->cache[k] << 24 | (uint32_t)c->cache[k + 1] << 16 | (uint32_t)c->cache[k + 2] << 8 | c->cache[k + 3]; }
    case 7: if (a >= 0xFFFFFE00u) return oc_lee(c, a, 4); return 0;
    default: return 0;
    }
}
static void esc8(struct sh2 *c, uint32_t a, uint8_t v)
{
    c->escrito = 1;
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z && z->escribible) { z->p[a & z->mascara] = v; return; }
        c->esc8(c->ctx, a, v); return;
    }
    case 6: c->cache[a & 0xFFF] = v; return;
    case 7: if (a >= 0xFFFFFE00u) oc_esc(c, a, v, 1); return;
    default: return;
    }
}
static void esc16(struct sh2 *c, uint32_t a, uint16_t v)
{
    c->escrito = 1;
    a &= ~1u;
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z && z->escribible) { uint8_t *p = z->p + (a & z->mascara); p[0] = (uint8_t)(v >> 8); p[1] = (uint8_t)v; return; }
        c->esc16(c->ctx, a, v); return;
    }
    case 6: c->cache[a & 0xFFF] = (uint8_t)(v >> 8); c->cache[(a + 1) & 0xFFF] = (uint8_t)v; return;
    case 7: if (a >= 0xFFFFFE00u) oc_esc(c, a, v, 2); return;
    default: return;
    }
}
static void esc32(struct sh2 *c, uint32_t a, uint32_t v)
{
    c->escrito = 1;
    a &= ~3u;
    switch (a >> 29) {
    case 0: case 1: {
        a &= 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, a);
        if (z && z->escribible) { uint8_t *p = z->p + (a & z->mascara); p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; return; }
        c->esc32(c->ctx, a, v); return;
    }
    case 6: { uint32_t k = a & 0xFFF; c->cache[k] = (uint8_t)(v >> 24); c->cache[k + 1] = (uint8_t)(v >> 16); c->cache[k + 2] = (uint8_t)(v >> 8); c->cache[k + 3] = (uint8_t)v; return; }
    case 7: if (a >= 0xFFFFFE00u) oc_esc(c, a, v, 4); return;
    default: return;
    }
}
uint32_t sh2_lee32(struct sh2 *c, uint32_t a) { return lee32(c, a); }
void sh2_esc32(struct sh2 *c, uint32_t a, uint32_t v) { esc32(c, a, v); }
static uint16_t busca(struct sh2 *c, uint32_t a)
{
    if (a < 0x40000000u) {
        uint32_t b = a & 0x1FFFFFFF;
        struct sh2_zona *z = zona(c, b);
        if (z) { const uint8_t *p = z->p + (b & z->mascara & ~1u); return (uint16_t)(p[0] << 8 | p[1]); }
        return c->lee16(c->ctx, b & ~1u);
    }
    return lee16(c, a);
}

/* ---------------------------------------------------------------- lo de dentro del chip */
enum { O_SMR = 0x00, O_BRR = 0x01, O_SCR = 0x02, O_TDR = 0x03, O_SSR = 0x04, O_RDR = 0x05,
       O_TIER = 0x10, O_FTCSR = 0x11, O_FRCH = 0x12, O_FRCL = 0x13, O_OCRH = 0x14, O_OCRL = 0x15, O_TCR = 0x16, O_TOCR = 0x17,
       O_ICRH = 0x18, O_ICRL = 0x19, O_IPRB = 0x60, O_VCRA = 0x62, O_VCRB = 0x64, O_VCRC = 0x66, O_VCRD = 0x68, O_DRCR0 = 0x71,
       O_DRCR1 = 0x72, O_WTCSR = 0x80, O_WTCNT = 0x81, O_RSTCSR = 0x83, O_SBYCR = 0x91, O_CCR = 0x92, O_ICR = 0xE0, O_IPRA = 0xE2,
       O_VCRWDT = 0xE4 };
static uint16_t oc16(const struct sh2 *c, int o) { return (uint16_t)(c->oc[o] << 8 | c->oc[o + 1]); }

static void reeval(struct sh2 *c)
{
    int niv = 0, vec = 0;
    uint16_t ipra = oc16(c, O_IPRA), iprb = oc16(c, O_IPRB);
#define CAND(n, v) do { int n_ = (n); if (n_ > niv) { niv = n_; vec = (v) & 0x7F; } } while (0)
    if ((c->dvcr & 3) == 3) CAND(ipra >> 12 & 15, c->vcrdiv);
    for (int k = 0; k < 2; k++) if ((c->chcr[k] & 6) == 6) CAND(ipra >> 8 & 15, c->vcrdma[k]);
    if ((c->wtcsr & 0xC0) == 0x80) CAND(ipra >> 4 & 15, oc16(c, O_VCRWDT) >> 8);
    {   int p = iprb >> 12 & 15;
        if ((c->scr & 0x40) && (c->ssr & 0x40)) CAND(p, c->oc[O_VCRA + 1]);
        if ((c->scr & 0x80) && (c->ssr & 0x80)) CAND(p, c->oc[O_VCRB]);
        if ((c->scr & 0x04) && (c->ssr & 0x04)) CAND(p, c->oc[O_VCRB + 1]); }
    {   int p = iprb >> 8 & 15; uint8_t ti = c->oc[O_TIER], fl = c->oc[O_FTCSR];
        if ((ti & 0x80) && (fl & 0x80)) CAND(p, c->oc[O_VCRC]);
        if (((ti & 8) && (fl & 8)) || ((ti & 4) && (fl & 4))) CAND(p, c->oc[O_VCRC + 1]);
        if ((ti & 2) && (fl & 2)) CAND(p, c->oc[O_VCRD]); }
#undef CAND
    c->oc_nivel = niv; c->oc_vec = vec;
}

static const int WDT_DIV[8] = { 2, 64, 128, 256, 512, 1024, 4096, 8192 };
static void temporizadores(struct sh2 *c)
{
    int cambio = 0;
    int64_t sig = c->t + (1 << 30);
    /* FRT */
    {   int cks = c->oc[O_TCR] & 3;
        if (cks == 3) c->frt_t = c->t;
        else {
            int div = 8 << (2 * cks);
            int64_t n = (c->t - c->frt_t) / div;
            c->frt_t += n * div;
            uint32_t frc = c->frc;
            while (n > 0) {
                uint32_t da = ((c->ocra - frc - 1) & 0xFFFF) + 1, db = ((c->ocrb - frc - 1) & 0xFFFF) + 1, dov = 0x10000 - frc;
                uint32_t d = da < db ? da : db; if (dov < d) d = dov;
                if ((int64_t)d > n) { frc = (frc + (uint32_t)n) & 0xFFFF; break; }
                frc = (frc + d) & 0xFFFF; n -= d;
                if (d == da) { c->oc[O_FTCSR] |= 8; cambio = 1; if (c->oc[O_FTCSR] & 1) frc = 0; }
                if (d == db) { c->oc[O_FTCSR] |= 4; cambio = 1; }
                if (d == dov) { c->oc[O_FTCSR] |= 2; cambio = 1; }
            }
            c->frc = (uint16_t)frc;
            uint32_t da = ((c->ocra - frc - 1) & 0xFFFF) + 1, db = ((c->ocrb - frc - 1) & 0xFFFF) + 1, dov = 0x10000 - frc;
            uint32_t d = da < db ? da : db; if (dov < d) d = dov;
            int64_t e = c->frt_t + (int64_t)d * div;
            if (e < sig) sig = e;
        } }
    /* WDT */
    if (c->wtcsr & 0x20) {
        int div = WDT_DIV[c->wtcsr & 7];
        int64_t n = (c->t - c->wdt_t) / div;
        c->wdt_t += n * div;
        while (n > 0) {
            int64_t d = 256 - c->wtcnt;
            if (d > n) { c->wtcnt = (uint8_t)(c->wtcnt + n); break; }
            n -= d; c->wtcnt = 0;
            c->wtcsr |= 0x80; cambio = 1;
            if (c->wtcsr & 0x40) { c->oc[O_RSTCSR] |= 0x80; }     /* modo perro guardian: no reinicia nada aqui */
        }
        int64_t e = c->wdt_t + (int64_t)(256 - c->wtcnt) * div;
        if (e < sig) sig = e;
    } else c->wdt_t = c->t;
    c->t_evento = sig;
    if (cambio) reeval(c);
}

/* la division: 64/32 con signo; el cociente que no cabe desborda */
static void divide(struct sh2 *c, int64_t dividendo)
{
    int32_t d = (int32_t)c->dvsr;
    if (d == 0) {
        c->dvcr |= 1;
        c->dvdnth = (uint32_t)(dividendo >> 32);
        c->dvdntl = c->dvdnt = dividendo < 0 ? 0x80000000u : 0x7FFFFFFFu;
    } else {
        int64_t q, r;
        if (dividendo == (int64_t)0x8000000000000000ull && d == -1) { q = 0x7FFFFFFF + 1LL; r = 0; }
        else { q = dividendo / d; r = dividendo % d; }
        if (q > 0x7FFFFFFF || q < -0x80000000LL) {
            c->dvcr |= 1;
            c->dvdntl = c->dvdnt = q < 0 ? 0x80000000u : 0x7FFFFFFFu;
        } else c->dvdntl = c->dvdnt = (uint32_t)(int32_t)q;
        c->dvdnth = (uint32_t)(int32_t)r;
    }
    c->t += 39;
    reeval(c);
}

/* la DMA: una transferencia del canal k */
static void dma_una(struct sh2 *c, int k)
{
    uint32_t ch = c->chcr[k];
    int ts = (int)(ch >> 10 & 3), n = ts == 0 ? 1 : ts == 1 ? 2 : ts == 2 ? 4 : 16;
    uint32_t s = c->sar[k], d = c->dar[k];
    if (ts == 3) {
        for (int i = 0; i < 16; i += 4) esc32(c, d + (uint32_t)i, lee32(c, s + (uint32_t)i));
    } else if (n == 4) esc32(c, d, lee32(c, s));
    else if (n == 2) esc16(c, d, lee16(c, s));
    else esc8(c, d, lee8(c, s));
    int dm = (int)(ch >> 14 & 3), sm = (int)(ch >> 12 & 3);
    if (dm == 1) c->dar[k] += (uint32_t)n; else if (dm == 2) c->dar[k] -= (uint32_t)(ts == 3 ? 4 : n);
    if (sm == 1) c->sar[k] += (uint32_t)n; else if (sm == 2) c->sar[k] -= (uint32_t)(ts == 3 ? 4 : n);
    uint32_t cuenta = ts == 3 ? 4 : 1;
    /* SOMA_906_32X_JUEGOS: TCR a 0 son 0x1000000 transferencias (antes acababa en la primera) */
    uint32_t antes = c->tcr[k] ? c->tcr[k] : 0x1000000u;
    c->tcr[k] = antes > cuenta ? (antes - cuenta) & 0xFFFFFF : 0;
    if (antes <= cuenta) {
        c->tcr[k] = 0;
        c->chcr[k] |= 2;
        reeval(c);
    }
    c->t += 2;
}
int sh2_dma_activo(const struct sh2 *c, int canal)
{
    return (c->dmaor & 7) == 1 && (c->chcr[canal] & 3) == 1;
}
static void dma_auto(struct sh2 *c, int k)
{
    if (!sh2_dma_activo(c, k) || !(c->chcr[k] & 0x200)) return;     /* AR: peticion propia */
    int guarda = 0x100000;
    while (sh2_dma_activo(c, k) && guarda--) dma_una(c, k);
}
int sh2_dreq(struct sh2 *c, int canal)
{
    if (!sh2_dma_activo(c, canal) || (c->chcr[canal] & 0x200)) return 0;
    dma_una(c, canal);
    return 1;
}

/* el puerto serie: el byte va al otro SH-2 */
static void sci_envia(struct sh2 *c)
{
    if (!(c->scr & 0x20) || (c->ssr & 0x80)) return;
    struct sh2 *o = c->otro;
    if (o && (o->scr & 0x10)) {
        if (o->ssr & 0x40) o->ssr |= 0x20;
        o->rdr = c->tdr; o->ssr |= 0x40;
        reeval(o);
    }
    c->ssr |= 0x84;
    reeval(c);
}

static uint32_t oc_lee(struct sh2 *c, uint32_t a, int tam)
{
    uint32_t o = a & 0x1FF;
    if (o >= 0x100) {
        uint32_t k = o & ~3u, v;
        if (k >= 0x100 && k < 0x140) {
            switch (k & 0x1C) {
            case 0x00: v = c->dvsr; break;
            case 0x04: v = c->dvdnt; break;
            case 0x08: v = c->dvcr; break;
            case 0x0C: v = c->vcrdiv; break;
            case 0x10: v = c->dvdnth; break;
            case 0x14: v = c->dvdntl; break;
            case 0x18: v = c->dvdnth; break;
            default: v = c->dvdntl; break;
            }
        } else switch (k) {
            case 0x180: v = c->sar[0]; break; case 0x184: v = c->dar[0]; break; case 0x188: v = c->tcr[0]; break; case 0x18C: v = c->chcr[0]; break;
            case 0x190: v = c->sar[1]; break; case 0x194: v = c->dar[1]; break; case 0x198: v = c->tcr[1]; break; case 0x19C: v = c->chcr[1]; break;
            case 0x1A0: v = c->vcrdma[0]; break; case 0x1A8: v = c->vcrdma[1]; break; case 0x1B0: v = c->dmaor; break;
            case 0x1E0: v = (c->esclavo ? 0x8000u : 0) | (uint32_t)(c->oc[0x1E2] << 8 | c->oc[0x1E3]) | 0x03F0; v &= 0x9FF7; break;
            default: v = (uint32_t)c->oc[k] << 24 | (uint32_t)c->oc[k + 1] << 16 | (uint32_t)c->oc[k + 2] << 8 | c->oc[k + 3]; break;
        }
        if (tam == 4) return v;
        if (tam == 2) return (o & 2) ? (v & 0xFFFF) : (v >> 16);
        return v >> (8 * (3 - (o & 3))) & 0xFF;
    }
    if (tam == 2) return (uint32_t)(oc_lee(c, a, 1) << 8 | oc_lee(c, a + 1, 1));
    if (tam == 4) return oc_lee(c, a, 2) << 16 | oc_lee(c, a + 2, 2);
    switch (o) {
    case O_SCR: return c->scr;
    case O_TDR: return c->tdr;
    case O_SSR: return c->ssr;
    case O_RDR: return c->rdr;
    case O_FTCSR: temporizadores(c); return c->oc[O_FTCSR];
    case O_FRCH: temporizadores(c); c->frc_tmp = (uint8_t)c->frc; return c->frc >> 8;
    case O_FRCL: return c->frc_tmp;
    case O_OCRH: return ((c->oc[O_TOCR] & 0x10) ? c->ocrb : c->ocra) >> 8;
    case O_OCRL: return ((c->oc[O_TOCR] & 0x10) ? c->ocrb : c->ocra) & 0xFF;
    case O_ICRH: return c->icr >> 8;
    case O_ICRL: return c->icr & 0xFF;
    case O_WTCSR: temporizadores(c); return c->wtcsr | 0x18;
    case O_WTCNT: temporizadores(c); return c->wtcnt;
    default: return c->oc[o];
    }
}
static void oc_esc(struct sh2 *c, uint32_t a, uint32_t v, int tam)
{
    uint32_t o = a & 0x1FF;
    if (o >= 0x100) {
        uint32_t k = o & ~3u;
        if (tam != 4) {                                   /* las de 32 bits escritas por partes */
            uint32_t sh = tam == 2 ? ((o & 2) ? 0 : 16) : 8 * (3 - (o & 3)), m = (tam == 2 ? 0xFFFFu : 0xFFu) << sh;
            uint32_t ant = oc_lee(c, 0xFFFFFE00u + k, 4);
            if (k >= 0x100 && k < 0x140 && tam == 2) { v &= 0xFFFF; }      /* la DIVU no acepta medias escrituras: se toman como 32 */
            else v = (ant & ~m) | ((v << sh) & m);
        }
        if (k >= 0x100 && k < 0x140) {
            switch (k & 0x1C) {
            case 0x00: c->dvsr = v; break;
            case 0x04: c->dvdnt = v; c->dvdntl = v; c->dvdnth = (v & 0x80000000u) ? 0xFFFFFFFFu : 0; divide(c, (int64_t)(int32_t)v); break;
            case 0x08: c->dvcr = v & 3; reeval(c); break;
            case 0x0C: c->vcrdiv = v & 0xFFFF; break;
            case 0x10: c->dvdnth = v; break;
            case 0x14: c->dvdntl = v; divide(c, (int64_t)((uint64_t)c->dvdnth << 32 | v)); break;
            case 0x18: c->dvdnth = v; break;
            default: c->dvdntl = v; break;
            }
            return;
        }
        switch (k) {
        case 0x180: c->sar[0] = v; return; case 0x184: c->dar[0] = v; return; case 0x188: c->tcr[0] = v & 0xFFFFFF; return;
        case 0x18C: c->chcr[0] = (v & 0xFFFD) | (c->chcr[0] & v & 2); reeval(c); dma_auto(c, 0); return;
        case 0x190: c->sar[1] = v; return; case 0x194: c->dar[1] = v; return; case 0x198: c->tcr[1] = v & 0xFFFFFF; return;
        case 0x19C: c->chcr[1] = (v & 0xFFFD) | (c->chcr[1] & v & 2); reeval(c); dma_auto(c, 1); return;
        case 0x1A0: c->vcrdma[0] = v & 0x7F; return; case 0x1A8: c->vcrdma[1] = v & 0x7F; return;
        case 0x1B0: c->dmaor = (v & 0xF9) | (c->dmaor & v & 6); dma_auto(c, 0); dma_auto(c, 1); return;
        default: c->oc[k] = (uint8_t)(v >> 24); c->oc[k + 1] = (uint8_t)(v >> 16); c->oc[k + 2] = (uint8_t)(v >> 8); c->oc[k + 3] = (uint8_t)v; return;
        }
    }
    if (tam == 4) { oc_esc(c, a, v >> 16, 2); oc_esc(c, a + 2, v & 0xFFFF, 2); return; }
    if (tam == 2) {
        if (o == O_WTCSR) {                               /* el perro guardian: con clave */
            temporizadores(c);
            if ((v >> 8) == 0x5A) c->wtcnt = (uint8_t)v;
            else if ((v >> 8) == 0xA5) { c->wtcsr = (uint8_t)((v & 0x67) | (c->wtcsr & v & 0x80)); c->wdt_t = c->t; }
            temporizadores(c); reeval(c);
            return;
        }
        if (o == 0x82) { if ((v >> 8) == 0xA5) c->oc[O_RSTCSR] = (uint8_t)(v & 0x7F); else if ((v >> 8) == 0x5A) c->oc[O_RSTCSR] &= 0x7F; return; }
        oc_esc(c, a, v >> 8, 1); oc_esc(c, a + 1, v & 0xFF, 1);
        return;
    }
    uint8_t b = (uint8_t)v;
    switch (o) {
    case O_SCR: c->scr = b; reeval(c); return;
    case O_TDR: c->tdr = b; return;
    case O_SSR: c->ssr = (uint8_t)((c->ssr & (b | 0x06)) & 0xFE) | (b & 1); sci_envia(c); reeval(c); return;
    case O_RDR: return;
    case O_TIER: temporizadores(c); c->oc[O_TIER] = b | 1; temporizadores(c); reeval(c); return;
    case O_FTCSR: temporizadores(c); c->oc[O_FTCSR] = (uint8_t)((c->oc[O_FTCSR] & b & 0x8E) | (b & 1)); reeval(c); return;
    case O_FRCH: c->frc_tmp = b; return;
    case O_FRCL: temporizadores(c); c->frc = (uint16_t)(c->frc_tmp << 8 | b); temporizadores(c); return;
    case O_OCRH: c->frc_tmp = b; return;
    case O_OCRL: temporizadores(c); if (c->oc[O_TOCR] & 0x10) c->ocrb = (uint16_t)(c->frc_tmp << 8 | b); else c->ocra = (uint16_t)(c->frc_tmp << 8 | b); temporizadores(c); return;
    case O_TCR: temporizadores(c); c->oc[O_TCR] = b; c->frt_t = c->t; temporizadores(c); return;
    case O_TOCR: c->oc[O_TOCR] = b | 0xE0; return;
    case O_CCR: c->oc[O_CCR] = (uint8_t)(b & 0xEF); return;
    default: c->oc[o] = b; if (o >= 0x60 && o < 0x6A) reeval(c); if (o >= 0xE0 && o < 0xE6) reeval(c); return;
    }
}

/* ---------------------------------------------------------------- excepciones */
static void excepcion(struct sh2 *c, int vec, uint32_t pc_vuelta)
{
    c->r[15] -= 4; esc32(c, c->r[15], c->sr);
    c->r[15] -= 4; esc32(c, c->r[15], pc_vuelta);
    c->pc = lee32(c, c->vbr + (uint32_t)vec * 4);
    c->t += 8;
}
void sh2_pon_irl(struct sh2 *c, int nivel) { c->irl = nivel & 15; }
static int interrupcion(struct sh2 *c)
{
    int imask = (int)(c->sr >> 4 & 15);
    int niv = c->irl, vec = 64 + (c->irl >> 1);
    if (c->oc_nivel > niv) { niv = c->oc_nivel; vec = c->oc_vec; }
    if (niv <= imask) return 0;
    c->dormido = 0;
    excepcion(c, vec, c->pc);
    c->sr = (c->sr & ~0xF0u) | (uint32_t)niv << 4;
    return 1;
}

void sh2_reinicia(struct sh2 *c)
{
    for (int i = 0; i < 16; i++) c->r[i] = 0;
    c->pr = c->gbr = c->mach = c->macl = 0; c->vbr = 0; c->sr = 0xF0;
    for (int i = 0; i < 512; i++) c->oc[i] = 0;
    c->dvsr = c->dvdnt = c->dvcr = c->vcrdiv = c->dvdnth = c->dvdntl = 0;
    for (int k = 0; k < 2; k++) { c->sar[k] = c->dar[k] = c->tcr[k] = c->chcr[k] = c->vcrdma[k] = 0; }
    c->dmaor = 0;
    c->frc = 0; c->ocra = c->ocrb = 0xFFFF; c->icr = 0; c->frc_tmp = 0; c->oc[O_TIER] = 1; c->oc[O_TOCR] = 0xE0;
    c->wtcnt = 0; c->wtcsr = 0x18; c->scr = 0; c->ssr = 0x84; c->tdr = 0xFF; c->rdr = 0; c->oc[O_BRR] = 0xFF;
    c->oc[0x1E2] = 0x03; c->oc[0x1E3] = 0xF0;
    c->frt_t = c->wdt_t = c->t; c->t_evento = c->t;
    c->dormido = 0; c->irl = 0; c->oc_nivel = 0; c->oc_vec = 0;
    c->bucle_pc = 0xFFFFFFFFu; c->bucle_firma = 0; c->escrito = 0;
    c->pc = lee32(c, 0); c->r[15] = lee32(c, 4);
}
void sh2_sanea(struct sh2 *c)
{
    c->irl &= 15; c->sr &= SR_MASC;
    if (c->t_evento < c->t - 0x40000000LL || c->t_evento > c->t + 0x40000000LL) c->t_evento = c->t;
    c->frt_t = c->t; c->wdt_t = c->t;
    reeval(c);
}

/* ---------------------------------------------------------------- las instrucciones */
static uint32_t firma(const struct sh2 *c)
{
    uint32_t h = c->sr * 0x9E3779B1u ^ c->mach ^ (c->macl * 31u) ^ c->gbr;
    for (int i = 0; i < 16; i++) h = (h ^ c->r[i]) * 0x01000193u;
    return h;
}
static void ejecuta(struct sh2 *c, uint16_t op);
/* salto con ranura de retardo */
static void retardo(struct sh2 *c, uint32_t destino)
{
    uint32_t pc_slot = c->pc;
    uint16_t op = busca(c, pc_slot);
    c->pc = pc_slot + 2;
    ejecuta(c, op);
    c->pc = destino;
}
static void salto_atras(struct sh2 *c, uint32_t destino, uint32_t desde)
{
    if (destino > desde || desde - destino > 24) return;
    uint32_t f = firma(c);
    if (destino == c->bucle_pc && !c->escrito && f == c->bucle_firma && !c->irl && !c->oc_nivel) {
        if (c->meta > c->t) { int64_t s = c->meta - c->t; if (c->t_evento > c->t && c->t_evento < c->meta) s = c->t_evento - c->t; c->saltado += s; c->t += s; }
    }
    c->bucle_pc = destino; c->bucle_firma = f; c->escrito = 0;
}

#define RN c->r[(op >> 8) & 15]
#define RM c->r[(op >> 4) & 15]
#define PONT(x) do { if (x) c->sr |= T_; else c->sr &= ~T_; } while (0)
static int32_t sx8(uint32_t v) { return (int32_t)(int8_t)(uint8_t)v; }
static int32_t sx16(uint32_t v) { return (int32_t)(int16_t)(uint16_t)v; }

static void div1(struct sh2 *c, uint32_t *rn, uint32_t rm)
{
    uint32_t q_ant = (c->sr & Q_) != 0, m = (c->sr & M_) != 0, q = (*rn >> 31) & 1, t0, t1;
    *rn = (*rn << 1) | (c->sr & T_);
    if (!q_ant) {
        if (!m) { t0 = *rn; *rn -= rm; t1 = *rn > t0; q = q ? !t1 : t1; }
        else { t0 = *rn; *rn += rm; t1 = *rn < t0; q = q ? t1 : !t1; }
    } else {
        if (!m) { t0 = *rn; *rn += rm; t1 = *rn < t0; q = q ? !t1 : t1; }
        else { t0 = *rn; *rn -= rm; t1 = *rn > t0; q = q ? t1 : !t1; }
    }
    if (q) c->sr |= Q_; else c->sr &= ~Q_;
    PONT(q == m);
}
static void mac_l(struct sh2 *c, int n, int m)
{
    int32_t a = (int32_t)lee32(c, c->r[n]); c->r[n] += 4;
    int32_t b = (int32_t)lee32(c, c->r[m]); c->r[m] += 4;
    int64_t acc = (int64_t)((uint64_t)c->mach << 32 | c->macl);
    acc = (int64_t)((uint64_t)acc + (uint64_t)((int64_t)a * b));
    if (c->sr & S_) {
        if (acc > 0x00007FFFFFFFFFFFLL) acc = 0x00007FFFFFFFFFFFLL;
        else if (acc < -0x0000800000000000LL) acc = -0x0000800000000000LL;
    }
    c->mach = (uint32_t)((uint64_t)acc >> 32); c->macl = (uint32_t)acc;
    c->t += 2;
}
static void mac_w(struct sh2 *c, int n, int m)
{
    int32_t a = sx16(lee16(c, c->r[n])); c->r[n] += 2;
    int32_t b = sx16(lee16(c, c->r[m])); c->r[m] += 2;
    int64_t p = (int64_t)a * b;
    if (c->sr & S_) {
        int64_t s = (int64_t)(int32_t)c->macl + p;
        if (s > 0x7FFFFFFF) { c->macl = 0x7FFFFFFF; c->mach |= 1; }
        else if (s < -0x80000000LL) { c->macl = 0x80000000u; c->mach |= 1; }
        else c->macl = (uint32_t)s;
    } else {
        int64_t acc = (int64_t)((uint64_t)c->mach << 32 | c->macl);
        acc = (int64_t)((uint64_t)acc + (uint64_t)p);
        c->mach = (uint32_t)((uint64_t)acc >> 32); c->macl = (uint32_t)acc;
    }
    c->t += 2;
}

static void ilegal(struct sh2 *c, int ranura)
{
    c->ilegales++; c->pc_ilegal = c->pc - 2;                          /* SOMA_906_32X_JUEGOS */
    excepcion(c, ranura ? 6 : 4, c->pc - 2);
}

static void ejecuta(struct sh2 *c, uint16_t op)
{
    uint32_t *rn = &c->r[(op >> 8) & 15], *rm = &c->r[(op >> 4) & 15];
    c->t += 1;
    switch (op >> 12) {
    case 0x0:
        switch (op & 0xF) {
        case 0x2: switch (op & 0xF0) { case 0x00: *rn = c->sr; return; case 0x10: *rn = c->gbr; return; case 0x20: *rn = c->vbr; return; default: ilegal(c, 0); return; }
        case 0x3:
            switch (op & 0xF0) {
            case 0x00: { uint32_t d = c->pc + 2 + *rn; c->pr = c->pc + 2; c->t += 1; retardo(c, d); return; }      /* BSRF */
            case 0x20: { uint32_t d = c->pc + 2 + *rn; c->t += 1; retardo(c, d); return; }                         /* BRAF */
            default: ilegal(c, 0); return;
            }
        case 0x4: esc8(c, *rn + c->r[0], (uint8_t)*rm); return;
        case 0x5: esc16(c, *rn + c->r[0], (uint16_t)*rm); return;
        case 0x6: esc32(c, *rn + c->r[0], *rm); return;
        case 0x7: c->macl = *rn * *rm; c->t += 1; return;
        case 0x8: switch (op & 0xFF0) { case 0x000: c->sr &= ~T_; return; case 0x010: c->sr |= T_; return; case 0x020: c->mach = c->macl = 0; return; default: ilegal(c, 0); return; }
        case 0x9: switch (op & 0xF0) { case 0x00: if (op & 0xF00) ilegal(c, 0); return;
                                       case 0x10: c->sr &= ~(M_ | Q_ | T_); return;
                                       case 0x20: *rn = c->sr & T_; return; default: ilegal(c, 0); return; }
        case 0xA: switch (op & 0xF0) { case 0x00: *rn = c->mach; return; case 0x10: *rn = c->macl; return; case 0x20: *rn = c->pr; return; default: ilegal(c, 0); return; }
        case 0xB:
            switch (op & 0xFF0) {
            case 0x000: c->t += 1; retardo(c, c->pr); return;                       /* RTS */
            case 0x010: c->dormido = 1; c->t += 2; return;                          /* SLEEP */
            case 0x020: {                                                           /* RTE */
                uint32_t pc = lee32(c, c->r[15]); c->r[15] += 4;
                c->sr = lee32(c, c->r[15]) & SR_MASC; c->r[15] += 4;
                c->t += 3; retardo(c, pc); return; }
            default: ilegal(c, 0); return;
            }
        case 0xC: *rn = (uint32_t)sx8(lee8(c, *rm + c->r[0])); return;
        case 0xD: *rn = (uint32_t)sx16(lee16(c, *rm + c->r[0])); return;
        case 0xE: *rn = lee32(c, *rm + c->r[0]); return;
        case 0xF: mac_l(c, (op >> 8) & 15, (op >> 4) & 15); return;
        default: ilegal(c, 0); return;
        }
    case 0x1: esc32(c, *rn + (uint32_t)(op & 15) * 4, *rm); return;
    case 0x2:
        switch (op & 0xF) {
        case 0x0: esc8(c, *rn, (uint8_t)*rm); return;
        case 0x1: esc16(c, *rn, (uint16_t)*rm); return;
        case 0x2: esc32(c, *rn, *rm); return;
        case 0x4: { uint32_t v = *rm; *rn -= 1; esc8(c, *rn, (uint8_t)v); return; }
        case 0x5: { uint32_t v = *rm; *rn -= 2; esc16(c, *rn, (uint16_t)v); return; }
        case 0x6: { uint32_t v = *rm; *rn -= 4; esc32(c, *rn, v); return; }
        case 0x7: {
            uint32_t q = *rn >> 31, m = *rm >> 31;
            c->sr = (c->sr & ~(Q_ | M_ | T_)) | (q ? Q_ : 0) | (m ? M_ : 0) | (q != m ? T_ : 0); return; }
        case 0x8: PONT(!(*rn & *rm)); return;
        case 0x9: *rn &= *rm; return;
        case 0xA: *rn ^= *rm; return;
        case 0xB: *rn |= *rm; return;
        case 0xC: { uint32_t x = *rn ^ *rm; PONT(!(x & 0xFF000000u) || !(x & 0xFF0000) || !(x & 0xFF00) || !(x & 0xFF)); return; }
        case 0xD: *rn = (*rn >> 16) | (*rm << 16); return;
        case 0xE: c->macl = (uint32_t)(uint16_t)*rn * (uint16_t)*rm; return;
        case 0xF: c->macl = (uint32_t)(sx16(*rn) * sx16(*rm)); return;
        default: ilegal(c, 0); return;
        }
    case 0x3:
        switch (op & 0xF) {
        case 0x0: PONT(*rn == *rm); return;
        case 0x2: PONT(*rn >= *rm); return;
        case 0x3: PONT((int32_t)*rn >= (int32_t)*rm); return;
        case 0x4: div1(c, rn, *rm); return;
        case 0x5: { uint64_t p = (uint64_t)*rn * *rm; c->mach = (uint32_t)(p >> 32); c->macl = (uint32_t)p; c->t += 1; return; }
        case 0x6: PONT(*rn > *rm); return;
        case 0x7: PONT((int32_t)*rn > (int32_t)*rm); return;
        case 0x8: *rn -= *rm; return;
        case 0xA: { uint32_t a = *rn, b = *rm, t = c->sr & T_, r = a - b - t; PONT(a < b || (a - b) < t); *rn = r; return; }
        case 0xB: { uint32_t a = *rn, b = *rm, r = a - b; PONT(((a ^ b) & (a ^ r)) >> 31); *rn = r; return; }
        case 0xC: *rn += *rm; return;
        case 0xD: { int64_t p = (int64_t)(int32_t)*rn * (int32_t)*rm; c->mach = (uint32_t)((uint64_t)p >> 32); c->macl = (uint32_t)p; c->t += 1; return; }
        case 0xE: { uint32_t a = *rn, b = *rm, t = c->sr & T_, s = a + b, r = s + t; PONT(s < a || r < s); *rn = r; return; }
        case 0xF: { uint32_t a = *rn, b = *rm, r = a + b; PONT((~(a ^ b) & (a ^ r)) >> 31); *rn = r; return; }
        default: ilegal(c, 0); return;
        }
    case 0x4:
        switch (op & 0xFF) {
        case 0x00: case 0x20: PONT(*rn >> 31); *rn <<= 1; return;
        case 0x01: PONT(*rn & 1); *rn >>= 1; return;
        case 0x21: PONT(*rn & 1); *rn = (uint32_t)((int32_t)*rn >> 1); return;
        case 0x02: *rn -= 4; esc32(c, *rn, c->mach); return;
        case 0x12: *rn -= 4; esc32(c, *rn, c->macl); return;
        case 0x22: *rn -= 4; esc32(c, *rn, c->pr); return;
        case 0x03: *rn -= 4; esc32(c, *rn, c->sr); c->t += 1; return;
        case 0x13: *rn -= 4; esc32(c, *rn, c->gbr); c->t += 1; return;
        case 0x23: *rn -= 4; esc32(c, *rn, c->vbr); c->t += 1; return;
        case 0x04: { uint32_t t = *rn >> 31; *rn = (*rn << 1) | t; PONT(t); return; }
        case 0x05: { uint32_t t = *rn & 1; *rn = (*rn >> 1) | (t << 31); PONT(t); return; }
        case 0x24: { uint32_t t = *rn >> 31; *rn = (*rn << 1) | (c->sr & T_); PONT(t); return; }
        case 0x25: { uint32_t t = *rn & 1; *rn = (*rn >> 1) | ((c->sr & T_) << 31); PONT(t); return; }
        case 0x06: c->mach = lee32(c, *rn); *rn += 4; return;
        case 0x16: c->macl = lee32(c, *rn); *rn += 4; return;
        case 0x26: c->pr = lee32(c, *rn); *rn += 4; return;
        case 0x07: c->sr = lee32(c, *rn) & SR_MASC; *rn += 4; c->t += 2; return;
        case 0x17: c->gbr = lee32(c, *rn); *rn += 4; c->t += 2; return;
        case 0x27: c->vbr = lee32(c, *rn); *rn += 4; c->t += 2; return;
        case 0x08: *rn <<= 2; return;
        case 0x09: *rn >>= 2; return;
        case 0x18: *rn <<= 8; return;
        case 0x19: *rn >>= 8; return;
        case 0x28: *rn <<= 16; return;
        case 0x29: *rn >>= 16; return;
        case 0x0A: c->mach = *rn; return;
        case 0x1A: c->macl = *rn; return;
        case 0x2A: c->pr = *rn; return;
        case 0x0B: { uint32_t d = *rn; c->pr = c->pc + 2; c->t += 1; retardo(c, d); return; }      /* JSR */
        case 0x2B: { uint32_t d = *rn; c->t += 1; retardo(c, d); return; }                         /* JMP */
        case 0x0E: c->sr = *rn & SR_MASC; return;
        case 0x1E: c->gbr = *rn; return;
        case 0x2E: c->vbr = *rn; return;
        case 0x10: *rn -= 1; PONT(*rn == 0); return;
        case 0x11: PONT((int32_t)*rn >= 0); return;
        case 0x15: PONT((int32_t)*rn > 0); return;
        case 0x1B: { uint8_t v = lee8(c, *rn); PONT(v == 0); esc8(c, *rn, v | 0x80); c->t += 3; return; }
        default:
            if ((op & 0xF) == 0xF) { mac_w(c, (op >> 8) & 15, (op >> 4) & 15); return; }
            ilegal(c, 0); return;
        }
    case 0x5: *rn = lee32(c, *rm + (uint32_t)(op & 15) * 4); return;
    case 0x6:
        switch (op & 0xF) {
        case 0x0: *rn = (uint32_t)sx8(lee8(c, *rm)); return;
        case 0x1: *rn = (uint32_t)sx16(lee16(c, *rm)); return;
        case 0x2: *rn = lee32(c, *rm); return;
        case 0x3: *rn = *rm; return;
        case 0x4: { uint32_t v = (uint32_t)sx8(lee8(c, *rm)); if (rn != rm) *rm += 1; *rn = v; return; }
        case 0x5: { uint32_t v = (uint32_t)sx16(lee16(c, *rm)); if (rn != rm) *rm += 2; *rn = v; return; }
        case 0x6: { uint32_t v = lee32(c, *rm); if (rn != rm) *rm += 4; *rn = v; return; }
        case 0x7: *rn = ~*rm; return;
        case 0x8: *rn = (*rm & 0xFFFF0000u) | (*rm & 0xFF) << 8 | (*rm >> 8 & 0xFF); return;
        case 0x9: *rn = (*rm << 16) | (*rm >> 16); return;
        case 0xA: { uint32_t b = *rm, t = c->sr & T_, r = 0 - b - t; PONT(b || t); *rn = r; return; }
        case 0xB: *rn = 0 - *rm; return;
        case 0xC: *rn = *rm & 0xFF; return;
        case 0xD: *rn = *rm & 0xFFFF; return;
        case 0xE: *rn = (uint32_t)sx8(*rm); return;
        default: *rn = (uint32_t)sx16(*rm); return;
        }
    case 0x7: *rn += (uint32_t)sx8(op); return;
    case 0x8:
        switch ((op >> 8) & 15) {
        case 0x0: esc8(c, *rm + (op & 15), (uint8_t)c->r[0]); return;
        case 0x1: esc16(c, *rm + (uint32_t)(op & 15) * 2, (uint16_t)c->r[0]); return;
        case 0x4: c->r[0] = (uint32_t)sx8(lee8(c, *rm + (op & 15))); return;
        case 0x5: c->r[0] = (uint32_t)sx16(lee16(c, *rm + (uint32_t)(op & 15) * 2)); return;
        case 0x8: PONT(c->r[0] == (uint32_t)sx8(op)); return;
        case 0x9: case 0xB: {                                       /* BT / BF */
            int t = (c->sr & T_) != 0;
            if (t == (((op >> 8) & 15) == 9)) {
                uint32_t d = c->pc + 2 + (uint32_t)(sx8(op) * 2);
                uint32_t desde = c->pc - 2;
                c->pc = d; c->t += 2;
                salto_atras(c, d, desde);
            }
            return; }
        case 0xD: case 0xF: {                                       /* BT/S / BF/S */
            int t = (c->sr & T_) != 0;
            if (t == (((op >> 8) & 15) == 0xD)) {
                uint32_t d = c->pc + 2 + (uint32_t)(sx8(op) * 2);
                uint32_t desde = c->pc - 2;
                c->t += 1; retardo(c, d);
                salto_atras(c, d, desde);
            }
            return; }
        default: ilegal(c, 0); return;
        }
    case 0x9: *rn = (uint32_t)sx16(lee16(c, c->pc + 2 + (uint32_t)(op & 0xFF) * 2)); return;
    case 0xA: case 0xB: {                                           /* BRA / BSR */
        int32_t d12 = (int32_t)((op & 0xFFF) ^ 0x800) - 0x800;
        uint32_t d = c->pc + 2 + (uint32_t)(d12 * 2), desde = c->pc - 2;
        if (op & 0x1000) c->pr = c->pc + 2;
        c->t += 1; retardo(c, d);
        if (!(op & 0x1000)) salto_atras(c, d, desde);
        return; }
    case 0xC: {
        uint32_t d = op & 0xFF;
        switch ((op >> 8) & 15) {
        case 0x0: esc8(c, c->gbr + d, (uint8_t)c->r[0]); return;
        case 0x1: esc16(c, c->gbr + d * 2, (uint16_t)c->r[0]); return;
        case 0x2: esc32(c, c->gbr + d * 4, c->r[0]); return;
        case 0x3: excepcion(c, (int)d, c->pc); c->t += 4; return;          /* TRAPA */
        case 0x4: c->r[0] = (uint32_t)sx8(lee8(c, c->gbr + d)); return;
        case 0x5: c->r[0] = (uint32_t)sx16(lee16(c, c->gbr + d * 2)); return;
        case 0x6: c->r[0] = lee32(c, c->gbr + d * 4); return;
        case 0x7: c->r[0] = ((c->pc + 2) & ~3u) + d * 4; return;           /* MOVA */
        case 0x8: PONT(!(c->r[0] & d)); return;
        case 0x9: c->r[0] &= d; return;
        case 0xA: c->r[0] ^= d; return;
        case 0xB: c->r[0] |= d; return;
        case 0xC: PONT(!(lee8(c, c->gbr + c->r[0]) & d)); c->t += 2; return;
        case 0xD: { uint32_t a = c->gbr + c->r[0]; esc8(c, a, (uint8_t)(lee8(c, a) & d)); c->t += 2; return; }
        case 0xE: { uint32_t a = c->gbr + c->r[0]; esc8(c, a, (uint8_t)(lee8(c, a) ^ d)); c->t += 2; return; }
        default: { uint32_t a = c->gbr + c->r[0]; esc8(c, a, (uint8_t)(lee8(c, a) | d)); c->t += 2; return; }
        } }
    case 0xD: *rn = lee32(c, ((c->pc + 2) & ~3u) + (uint32_t)(op & 0xFF) * 4); return;
    case 0xE: *rn = (uint32_t)sx8(op); return;
    default: ilegal(c, 0); return;
    }
}

int sh2_paso(struct sh2 *c)
{
    int64_t t0 = c->t;
    if (c->t >= c->t_evento) temporizadores(c);
    if ((c->irl || c->oc_nivel) && interrupcion(c)) return (int)(c->t - t0);
    if (c->dormido) { c->t += 1; return 1; }
    if (c->deco_traza) c->deco_traza(c->deco_ctx, c->pc);              /* SOMA_790 */
    uint16_t op = busca(c, c->pc);
    c->pc += 2;
    ejecuta(c, op);
    return (int)(c->t - t0);
}
void sh2_corre(struct sh2 *c, int64_t hasta)
{
    c->meta = hasta;
    while (c->t < hasta) {
        if (c->t >= c->t_evento) temporizadores(c);
        if ((c->irl || c->oc_nivel) && interrupcion(c)) continue;
        if (c->dormido) {                     /* dormido hasta la siguiente interrupcion o el siguiente evento */
            int64_t s = hasta - c->t;
            if (c->t_evento > c->t && c->t_evento - c->t < s) s = c->t_evento - c->t;
            c->saltado += s; c->t += s;
            continue;
        }
        if (c->deco_traza) c->deco_traza(c->deco_ctx, c->pc);          /* SOMA_790 */
        uint16_t op = busca(c, c->pc);
        c->pc += 2;
        ejecuta(c, op);
    }
}
