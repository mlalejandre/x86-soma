/* SOMA_1251_LISA: ver lisa_maq.h */
#include "lisa_maq.h"
#define FLO (m->ram + LISA_MEM)
#define ETI (m->ram + LISA_MEM + LISA_FLO * 512u)        /* las etiquetas de un disquete que no las trae */
#define CUADRO (LISA_LINEA * LISA_LIN)
static uint64_t ms(uint32_t n) { return (uint64_t)n * (LISA_HZ / 1000u); }
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static uint64_t ya(const struct lisa_maq *m) { return m->t + m->sub; }
static int en_rom(const struct lisa_maq *m) { return m->puesta || m->c.pc >= 0xFE0000; }      /* la ROM cuenta vueltas para medir el tiempo de todo: con ella va todo igual de deprisa */
static uint64_t yd(const struct lisa_maq *m) { return m->d + (en_rom(m) ? m->sub : m->sub / m->factor); }

/* ---------------------------------------------------------------- los dos 6522 (a una decima parte del procesador) */
static void via_t(struct lisa_maq *m, struct lisa_via *v)
{
    uint64_t t = yd(m) / 10;
    if (v->t1_va && t >= v->t1) { v->ifr |= 0x40; if (v->acr & 0x40) { uint32_t n = ((uint32_t)v->t1l[1] << 8 | v->t1l[0]) + 2u; v->t1 += ((t - v->t1) / n + 1) * n; } else v->t1_va = 0; }
    if (v->t2_va && t >= v->t2) { v->ifr |= 0x20; v->t2_va = 0; }
}
static int via_irq(const struct lisa_via *v) { return (v->ifr & v->ier & 0x7F) != 0; }
static void escucha(struct lisa_maq *m); static void pf_orden(struct lisa_maq *m, uint8_t antes); static void pf_vez(struct lisa_maq *m, int esc, uint8_t v); static uint8_t pf_dato(const struct lisa_maq *m);
static uint8_t via_entra(struct lisa_maq *m, struct lisa_via *v, int b)      /* lo que ponen los de fuera en cada puerto */
{
    if (v == &m->k) return !b ? m->cdato : (uint8_t)(0xAF | (m->fdir ? 0x10 : 0) | ((ya(m) % ms(1)) * 4 >= ms(1) * 3 || m->cmudo ? 0x40 : 0));
    return !b ? pf_dato(m) : (uint8_t)(0xFC | (m->pf_n ? 0 : 1) | (m->pf_bsy ? 0 : 2));
}
static uint8_t via_lee(struct lisa_maq *m, struct lisa_via *v, uint32_t r)
{
    if (v == &m->k) escucha(m);
    via_t(m, v); uint64_t t = yd(m) / 10; uint32_t n;
    switch (r) {
    case 0: v->ifr &= 0xE7; return (uint8_t)((v->orb & v->ddrb) | (via_entra(m, v, 1) & ~v->ddrb));
    case 1: { uint8_t x = via_entra(m, v, 0); v->ifr &= 0xFC; if (v == &m->p) pf_vez(m, 0, 0); else if (m->clisto) { m->clisto = 0; m->ct = ya(m) + ms(1) / 2; } return (uint8_t)((v->ora & v->ddra) | (x & ~v->ddra)); }
    case 15: return (uint8_t)((v->ora & v->ddra) | (via_entra(m, v, 0) & ~v->ddra));
    case 2: return v->ddrb; case 3: return v->ddra;
    case 4: case 5: n = v->t1_va ? (uint32_t)(v->t1 - t) : (uint32_t)(v->t1 - t) & 0xFFFF; n -= 1; if (r == 4) { v->ifr &= 0xBF; return (uint8_t)n; } return (uint8_t)(n >> 8);
    case 6: return v->t1l[0]; case 7: return v->t1l[1];
    case 8: v->ifr &= 0xDF; return (uint8_t)(v->t2 - t - 1); case 9: return (uint8_t)((v->t2 - t - 1) >> 8);
    case 10: v->ifr &= 0xFB; return v->sr; case 11: return v->acr; case 12: return v->pcr;
    case 13: return (uint8_t)(v->ifr | (via_irq(v) ? 0x80 : 0)); default: return (uint8_t)(v->ier | 0x80);
    }
}
static void via_esc(struct lisa_maq *m, struct lisa_via *v, uint32_t r, uint8_t x)
{
    if (v == &m->k) escucha(m);
    via_t(m, v); uint64_t t = yd(m) / 10; uint8_t a = (uint8_t)(v->orb | ~v->ddrb);
    switch (r) {
    case 0: v->ifr &= 0xE7; v->orb = x; break;
    case 1: v->ifr &= 0xFC; v->ora = x; if (v == &m->p) pf_vez(m, 1, x); break;
    case 15: v->ora = x; break;
    case 2: v->ddrb = x; break; case 3: v->ddra = x; if (v == &m->k && x != 0xFF) m->lat = 0; break;
    case 4: case 6: v->t1l[0] = x; break; case 7: v->t1l[1] = x; v->ifr &= 0xBF; break;
    case 5: v->t1l[1] = x; v->ifr &= 0xBF; v->t1 = t + ((uint32_t)x << 8 | v->t1l[0]) + 2u; v->t1_va = 1; break;
    case 8: v->t2l = x; break; case 9: v->ifr &= 0xDF; v->t2 = t + ((uint32_t)x << 8 | v->t2l) + 2u; v->t2_va = 1; break;
    case 10: v->ifr &= 0xFB; v->sr = x; break; case 11: v->acr = x; break; case 12: v->pcr = x; break;
    case 13: v->ifr &= (uint8_t)~x & 0x7F; break; case 14: if (x & 0x80) v->ier |= x & 0x7F; else v->ier &= (uint8_t)~x; break; default: break;
    }
    if (r != 0 && r != 2) return;
    uint8_t b = (uint8_t)(v->orb | ~v->ddrb), s = a ^ b;                              /* las patillas de salida; una entrada queda arriba */
    if (v == &m->p) { if ((s & b) & 0x80) { m->contraste = m->p.ora; m->pinta = 1; } if (s & 0x10) pf_orden(m, a); return; }
    if ((s & 0x80) && !(b & 0x80)) { m->pf_fase = m->pf_bsy = m->pf_op = m->pf_luego = 0; }
    if (s & 1) { if (!(b & 1)) { m->kreset = 1; m->cq_l = m->cq_e = m->clisto = 0; m->k.ifr &= 0xFD; } else if (m->kreset) { m->kreset = 2; m->kreset_t = ya(m) + ms(30); } }
}

/* ---------------------------------------------------------------- el COPS: teclado, raton, reloj y encendido */
static void pone(struct lisa_maq *m, uint8_t c) { if ((uint8_t)(m->cq_e - m->cq_l) < 60) m->cq[m->cq_e++ & 63] = c; }
static int bis(uint32_t a) { return !(a & 3) && (a % 100 || !(a % 400)); }
static uint32_t bcd(uint32_t v) { return (v / 10) << 4 | v % 10; }
static void da_hora(struct lisa_maq *m)
{
    uint32_t d = m->dia, h = m->segs / 3600, i = m->segs / 60 % 60, s = m->segs % 60; pone(m, 0x80); pone(m, (uint8_t)(0xE0 | m->anio)); pone(m, (uint8_t)bcd(d / 10)); pone(m, (uint8_t)(d % 10 << 4 | h / 10));
    pone(m, (uint8_t)(h % 10 << 4 | i / 10)); pone(m, (uint8_t)(i % 10 << 4 | s / 10)); pone(m, (uint8_t)(s % 10 << 4 | (uint32_t)((m->r - m->seg_t) * 10 / LISA_HZ) % 10));
}
static void pon_hora(struct lisa_maq *m)                 /* diez cifras tras las cinco de la alarma: a ddd hh mm ss d */
{
    const uint8_t *r = m->reloj + 5; m->anio = r[0]; m->dia = r[1] * 100u + r[2] * 10u + r[3]; m->segs = ((r[4] * 10u + r[5]) * 60u + r[6] * 10u + r[7]) * 60u + r[8] * 10u + r[9];
    if (!m->dia || m->dia > 366) m->dia = 1;
    m->segs %= 86400u; m->seg_t = m->r;
}
static void cops_haz(struct lisa_maq *m, uint8_t c)
{
    switch (c >> 4) {
    case 0: if (c == 2) da_hora(m); break;
    case 1: if (m->rmodo && m->rn < 16) { m->reloj[m->rn++] = c & 15; if (m->rn == 15 || m->rn == 16) pon_hora(m); } break;
    case 2: m->rmodo = c >> 3 & 1; m->rn = 0; if (!(c & 4)) m->apagado = 1; break;
    case 7: m->raton_ms = c & 8 ? (c & 7u) * 4u + (c & 7 ? 0 : 4) : 0; m->raton_t = m->d; break;
    default: break;
    }
}
static int32_t entre(int32_t v, int32_t a, int32_t b) { return v < a ? a : v > b ? b : v; }
static void raton_manda(struct lisa_maq *m)              /* de poco en poco: si se mueve deprisa, el sistema multiplica lo que se le dice. Y contra un borde se sigue empujando, que asi se corrige lo que se haya desviado */
{
    int32_t a = m->dx - m->rx, b = m->dy - m->ry, dx = entre(a, -4, 4), dy; if (m->bordes & 1) dx = -4;
    if (m->bordes & 2) dx = 4;
    dy = entre(b, -2, 2); if (m->bordes & 4) dy = -2;
    if (m->bordes & 8) dy = 2;
    if (!dx && !dy) return;
    m->rx = entre(m->rx + dx, 0, 719); m->ry = entre(m->ry + dy, 0, 363); dy = dy * 8 / 5; pone(m, 0); pone(m, (uint8_t)dx); pone(m, (uint8_t)dy);      /* de arriba abajo cuenta cinco octavos: los puntos son altos */
}
static void escucha(struct lisa_maq *m)                 /* un rato si y otro no, el COPS mira si hay una orden: al acabar, la recoge */
{
    uint64_t t = ya(m); if (t < m->crdy_t) return;
    m->crdy_t = t - t % ms(1) + ms(1) * 3 / 4; if (m->crdy_t <= t) m->crdy_t += ms(1);
    if (m->k.ddra == 0xFF && !m->lat) { m->lat = 1; cops_haz(m, m->k.ora); }
}
static void teclas_sigue(struct lisa_maq *m)
{
    uint64_t t = ya(m), r = m->r; escucha(m);
    if (m->kreset == 2 && t >= m->kreset_t) { m->kreset = 0; pone(m, 0x80); pone(m, 0xBF); pone(m, 0x87); m->cmudo = 0; }      /* BF: el teclado de alla. 87: hay raton */
    while (r - m->seg_t >= LISA_HZ) { m->seg_t += LISA_HZ; if (++m->segs >= 86400u) { m->segs = 0; if (++m->dia > (bis(1980 + m->anio) ? 366u : 365u)) { m->dia = 1; m->anio = (m->anio + 1) & 15; } } }
    if (m->raton_ms && m->d >= m->raton_t && m->cq_l == m->cq_e) { m->raton_t = m->d + ms(m->raton_ms > 8 ? 8 : m->raton_ms); raton_manda(m); }
    if (!m->kreset && !m->clisto && m->cq_l != m->cq_e && t >= m->ct) { m->cdato = m->cq[m->cq_l++ & 63]; m->clisto = 1; m->k.ifr |= 2; }
}
static const uint8_t TEC[128] = {      /* de las teclas de un Mac a las del Lisa */
    0x70, 0x76, 0x7B, 0x69, 0x6B, 0x6A, 0x79, 0x7A, 0x6D, 0x6C, 0x42, 0x6E, 0x75, 0x77, 0x60, 0x65,  0x67, 0x66, 0x74, 0x71, 0x72, 0x73, 0x61, 0x64, 0x41, 0x50, 0x62, 0x40, 0x63, 0x51, 0x57, 0x5F,
    0x52, 0x56, 0x53, 0x44, 0x48, 0x59, 0x54, 0x5B, 0x55, 0x5A, 0x43, 0x5D, 0x4C, 0x6F, 0x58, 0x5E,  0x78, 0x5C, 0x68, 0x45, 0x46, 0x20, 0,    0x7F, 0x7E, 0x7D, 0x7C, 0x7F, 0x7E, 0x4E, 0,    0,
    0,    0x2C, 0,    0x23, 0,    0x22, 0,    0x20, 0,    0,    0,    0x27, 0x2F, 0,    0x21, 0,     0,    0,    0x49, 0x4D, 0x2D, 0x2E, 0x28, 0x29, 0x2A, 0x24, 0,    0x25, 0x26, 0,    0,    0,
    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,     0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0,    0x22, 0x23, 0x2B, 0x27, 0 };
void lisa_tecla(struct lisa_maq *m, uint32_t mac, int abajo) { uint8_t c = mac < 128 ? TEC[mac] : 0; if (c) pone(m, (uint8_t)(c | (abajo ? 0x80 : 0))); }
void lisa_raton(struct lisa_maq *m, int32_t x, int32_t y, int boton)
{
    m->bordes = (uint8_t)((x <= 1) | (x >= 718) << 1 | (y <= 1) << 2 | (y >= 362) << 3); m->dx = entre(x, 0, 719); m->dy = entre(y, 0, 363);
    if (boton != m->boton) { m->boton = (uint8_t)boton; pone(m, boton ? 0x86 : 0x06); }
}
void lisa_boton(struct lisa_maq *m) { pone(m, 0x80); pone(m, 0xFB); }

/* ---------------------------------------------------------------- la disquetera: se le habla por 1 KB de memoria compartida */
enum { F_ORDEN = 0, F_CMD, F_UNI, F_CARA, F_SECT, F_PISTA, F_VEL, F_SI, F_ERR, F_INTER, F_TIPO, F_PRUEBA, F_ROM = 0x18, F_DENTRO = 0x20, F_PISTA_YA = 0x22, F_CONEX = 0x24, F_MASC = 0x2C, F_INT = 0x2F, F_PARAM = 0xC0, F_CAB = 0x1F4, F_DAT = 0x200 };
static void f_avisa(struct lisa_maq *m) { m->fist = (uint8_t)((m->fist & 0x77) | (m->fist & 7 ? 8 : 0) | (m->fist & 0x70 ? 0x80 : 0)); m->f[F_INT] = m->fist; m->f[F_MASC] = m->fmask; m->fdir = (m->fist & m->fmask & 0x88) != 0; }
static void f_nace(struct lisa_maq *m)
{
    for (uint32_t i = 0; i < 0x40; i++) m->f[i] = 0;
    m->f[F_ROM] = 0xA8; m->f[F_TIPO] = 1; m->f[F_CONEX + 1] = 0xFF; m->fmask = m->fist = m->fmudo = 0; m->f_t = 0; m->f[F_DENTRO] = m->flo_n ? 0xFF : 0; if (m->flo_n) m->fist = 0x10;
    f_avisa(m);
}
static uint32_t ese(uint32_t pista, uint32_t sect, int *mal)      /* 80 pistas, con 12 sectores las de fuera y 8 las de dentro */
{
    uint32_t z = pista >> 4, n = 12 - z; *mal = pista >= 80 ? 5 : sect >= n ? 3 : 0; if (*mal) return 0;
    return 16 * (12 * z - z * (z - 1) / 2) + (pista & 15) * n + sect;
}
static uint8_t *eti(struct lisa_maq *m, uint32_t s) { return (m->flo_tag ? FLO + m->flo_tag : ETI) + s * 12; }
static void f_sucia(struct lisa_maq *m, uint32_t a, uint32_t n) { for (uint32_t b = a >> 9; b <= (a + n - 1) >> 9; b++) m->flo_su[b >> 3] |= (uint8_t)(1u << (b & 7)); m->flo_t = ya(m) + ms(400); m->flo_suma = m->flo_dat != 0; }
static void f_guarda(struct lisa_maq *m, uint32_t s, const uint8_t *cab, const uint8_t *d)
{
    uint8_t *e = eti(m, s); if (cab) __builtin_memcpy(e, cab, 12);
    __builtin_memcpy(FLO + m->flo_dat + s * 512, d, 512); f_sucia(m, m->flo_dat + s * 512, 512); if (cab && m->flo_tag) f_sucia(m, m->flo_tag + s * 12, 12);
}
static void f_haz(struct lisa_maq *m)                    /* acaba la orden */
{
    uint8_t c = m->fp[F_CMD], u = m->fp[F_UNI], *f = m->f; int e = 0; uint32_t s = 0, p = m->fp[F_PISTA]; f[F_ERR] = 0;
    if (c > 9) e = 1; else if (u != 0x80) e = 2; else if (c == 2) { if (m->flo_n) { m->saca = 1; f[F_DENTRO] = 0; } }
    else if (!m->flo_n || m->saca) e = 7;
    else if (c != 9) {
        if (m->fp[F_CARA]) e = 4; else s = ese(p, c == 3 || c == 4 || c == 5 || c == 6 ? 0 : m->fp[F_SECT], &e);
        if (!e) f[F_PISTA_YA] = (uint8_t)p;
        if (!e && (c == 1 || c == 3 || c == 5 || c == 8) && m->flo_solo) e = 0x14;
        if (!e && (c == 0 || c == 7)) { __builtin_memcpy(f + F_CAB, eti(m, s), 12); __builtin_memcpy(f + F_DAT, FLO + m->flo_dat + s * 512, 512); }
        if (!e && (c == 1 || c == 8)) f_guarda(m, s, f + F_CAB, f + F_DAT);
        if (!e && (c == 3 || c == 5)) { static const uint8_t Z[512]; uint32_t n = c == 3 ? 800 : 12 - (p >> 4); if (c == 3) s = 0; for (uint32_t i = 0; i < n; i++) f_guarda(m, s + i, Z, Z); }
    }
    f[F_ERR] = (uint8_t)e; m->fist |= u == 0 ? 4 : 0x40; f_avisa(m);
}
static void f_mira(struct lisa_maq *m)                   /* hay algo en el byte de ordenes */
{
    uint8_t *f = m->f, o = f[F_ORDEN], c = f[F_CMD]; if (!(o & 0x80) || m->fmudo || m->f_t) return;
    if (o == 0x81) { if (m->flo_n && m->flo_l < m->flo_n && c != 2) return; __builtin_memcpy(m->fp, f, 8); m->f_t = ya(m) + ms(c == 2 ? 300 : c == 3 || c == 4 ? 2000 : 16 + (f[F_PISTA] != f[F_PISTA_YA] ? 14 : 0)); }
    else if (o == 0x85) { m->fist &= (uint8_t)~(c & 0x77); f_avisa(m); }
    else if (o == 0x86) { m->fmask |= c & 0x88; f_avisa(m); }
    else if (o == 0x87) { m->fmask &= (uint8_t)~(c & 0x88); f_avisa(m); }
    else if (o == 0x83) f[F_PISTA_YA] = f[F_PISTA];
    else if (o == 0x88 || o == 0x89) m->fmudo = 1;
    f[F_ORDEN] = 0;
}
static uint32_t suma42(const uint8_t *p, uint32_t n) { uint32_t s = 0; for (uint32_t i = 0; i + 1 < n; i += 2) { s += (uint32_t)p[i] << 8 | p[i + 1]; s = s >> 1 | s << 31; } return s; }      /* la de DiskCopy 4.2 */
static int f_disco(struct lisa_maq *m, int ahora)        /* 1: espera. Trae la imagen entera y guarda lo que cambie, al rato de la ultima escritura o ahora mismo */
{
    if (m->flo_l < m->flo_n) {
        uint32_t n = m->flo_n - m->flo_l; if (n > 64) n = 64;
        int e = m->sectores(m->x, 0, m->flo_l, n, FLO + m->flo_l * 512, 0); if (e > 0) return 1;
        m->flo_l = e < 0 ? m->flo_n : m->flo_l + n;
        if (m->flo_l == m->flo_n) {
            const uint8_t *b = FLO; m->flo_dat = m->flo_tag = 0; for (uint32_t i = 0; i < 9600; i++) ETI[i] = 0;
            if (b[0x52] == 1 && !b[0x53] && b[0] < 64 && g32(b + 0x40) == 409600) { m->flo_dat = 84; if (g32(b + 0x44) >= 9600) m->flo_tag = 84 + 409600; }
            if (!m->flo_tag) ETI[4] = ETI[5] = 0xAA;      /* sin etiquetas, se da por bueno para arrancar */
        }
        return 0;
    }
    if (!m->flo_n || (!m->saca && !ahora && ya(m) < m->flo_t)) return 0;
    if (m->flo_suma) { uint8_t *b = FLO; m->flo_suma = 0; p32(b + 0x48, suma42(b + m->flo_dat, 409600)); if (m->flo_tag) p32(b + 0x4C, suma42(b + m->flo_tag + 12, 9600 - 12)); m->flo_su[0] |= 1; }
    for (uint32_t i = 0; i < m->flo_n; i++) if (m->flo_su[i >> 3] >> (i & 7) & 1) {
        uint32_t n = 1; while (n < 64 && i + n < m->flo_n && (m->flo_su[(i + n) >> 3] >> ((i + n) & 7) & 1)) n++;
        if (m->sectores(m->x, 0, i, n, FLO + i * 512, 1) > 0) return 1;
        while (n--) m->flo_su[(i + n) >> 3] &= (uint8_t)~(1u << ((i + n) & 7));
        return 0;
    }
    m->flo_t = ~0ull; if (m->saca == 1) { m->saca = 2; m->flo_n = m->flo_l = 0; }
    return 0;
}

/* ---------------------------------------------------------------- el ProFile: bloques de 532 bytes (20 de etiqueta y 512) por el puerto paralelo */
static uint8_t pf_dato(const struct lisa_maq *m) { return m->pf_fase == 2 || m->pf_fase == 6 ? m->pf_resp : m->pf_fase == 5 && m->pf_i < 536 ? m->pf_b[m->pf_i] : 0; }
static void pf_linea(struct lisa_maq *m, uint8_t b) { m->pf_luego = 0; if (b == m->pf_bsy) return; m->pf_bsy = b; if ((m->p.pcr & 1) != b) m->p.ifr |= 2; }      /* el hilo de ocupado, que tambien le llega al 6522: con flanco de subida o de bajada, segun le digan */
static void pf_dentro(struct lisa_maq *m, uint8_t b) { if (m->pf_luego) pf_linea(m, m->pf_luego - 1); m->pf_luego = (uint8_t)(b + 1); m->pf_lt = ya(m) + 300; }      /* contesta al cabo de unos microsegundos, como el de verdad */
static void pf_libre(struct lisa_maq *m) { pf_dentro(m, 0); }
static void pf_orden(struct lisa_maq *m, uint8_t antes)
{
    if (!m->pf_n) return;
    if (antes & 0x10) {                                  /* el Lisa pide la vez */
        m->pf_resp = m->pf_fase == 3 && m->pf_ci >= 6 ? (uint8_t)(m->pf_cmd[0] + 2) : m->pf_fase == 4 ? 6 : 1; m->pf_fase = m->pf_resp == 1 ? 2 : 6; pf_dentro(m, 1); return;
    }
    if (m->pf_fase != 2 && m->pf_fase != 6) return;      /* y contesta con 55 si le vale */
    uint8_t r = m->p.ddra ? m->p.ora : 0; if (r != 0x55) { m->pf_fase = 0; pf_libre(m); return; }
    if (m->pf_fase == 2) { m->pf_fase = 3; m->pf_ci = 0; pf_libre(m); }
    else if (m->pf_resp == 3 || m->pf_resp == 4 || m->pf_resp == 5) { m->pf_fase = 4; m->pf_i = 0; pf_libre(m); }
    else { m->pf_fase = 7; m->pf_op = m->pf_resp == 6 ? 2 : 1; m->pf_paso = 0; m->pf_t = ya(m) + ms(6); }
}
static void pf_vez(struct lisa_maq *m, int esc, uint8_t v)      /* cada lectura o escritura con su aviso, un byte */
{
    if (!m->pf_n) return;
    if (esc) { if (m->pf_fase == 3 && m->pf_ci < 8) m->pf_cmd[m->pf_ci++] = v; else if (m->pf_fase == 4 && m->pf_i < 532) m->pf_b[4 + m->pf_i++] = v; }
    else if (m->pf_fase == 5 && m->pf_i < 536) m->pf_i++;
}
static void pf_ficha(struct lisa_maq *m)                 /* el bloque FFFFFF: que disco es */
{
    static const char N[] = "PROFILE      "; uint8_t *b = m->pf_b + 4; for (uint32_t i = 0; i < 532; i++) b[i] = 0;
    __builtin_memcpy(b, N, 13); b[15] = m->pf_n >= 19456 ? 0x10 : 0; b[16] = 3; b[17] = 0x98; b[18] = (uint8_t)(m->pf_n >> 16); b[19] = (uint8_t)(m->pf_n >> 8); b[20] = (uint8_t)m->pf_n; b[21] = 2; b[22] = 0x14; b[23] = 32; b[26] = b[27] = b[28] = b[29] = b[30] = b[31] = 0xFF;
}
static int pf_trozo(struct lisa_maq *m, uint32_t a, uint8_t *d, uint32_t n, int esc)      /* bytes sueltos del archivo: 0, hecho; 1, espera; -1, mal */
{
    uint32_t l = a >> 9, k = ((a + n - 1) >> 9) - l + 1, o = a & 511; int e;
    if (!(m->pf_paso & 1)) { e = m->sectores(m->x, 2, l, k, m->pf_s, 0); if (e) return e; if (!esc) { __builtin_memcpy(d, m->pf_s + o, n); return 0; } __builtin_memcpy(m->pf_s + o, d, n); m->pf_paso |= 1; }
    e = m->sectores(m->x, 2, l, k, m->pf_s, 1); if (!e) m->pf_paso &= 0xFE;
    return e;
}
static int pf_corre(struct lisa_maq *m)                  /* 1: espera */
{
    if (m->pf_mira) {                                    /* que clase de imagen es: los bloques enteros, o de DiskCopy con sus etiquetas detras */
        int e = m->sectores(m->x, 2, 0, 1, m->pf_s, 0); if (e > 0) return 1;
        const uint8_t *b = m->pf_s; m->pf_mira = 0; m->pf_dat = 0; m->pf_tag = 20; m->pf_n = (uint32_t)((uint64_t)m->pf_sect * 512u / 532u); if (e) { m->pf_n = 0; return 0; }
        if (b[0x52] == 1 && !b[0x53] && b[0] < 64 && g32(b + 0x40) >= 4980736 && !(g32(b + 0x40) & 511)) { uint32_t t = g32(b + 0x40); m->pf_n = t >> 9; m->pf_dat = 84; m->pf_tag = g32(b + 0x44) >= m->pf_n * 20 ? 84 + t : 0; }
        if (m->pf_n > 0xFFFF00) m->pf_n = 0;
        return 0;
    }
    if (m->pf_luego && ya(m) >= m->pf_lt) pf_linea(m, m->pf_luego - 1);
    if (!m->pf_op || ya(m) < m->pf_t) return 0;
    uint32_t n = (uint32_t)m->pf_cmd[1] << 16 | (uint32_t)m->pf_cmd[2] << 8 | m->pf_cmd[3], esc = m->pf_op == 2; uint8_t *b = m->pf_b + 4, s0 = 0, s2 = 0; int e = 0;
    if (n >= m->pf_n) { if (n == 0xFFFFFF && !esc) pf_ficha(m); else if (n != 0xFFFFFE) { s0 = 1; s2 = 0x40; } }
    else if (esc && m->pf_solo) s0 = 1;
    else if (!m->pf_dat) e = pf_trozo(m, n * 532, b, 532, (int)esc);
    else {
        if (!(m->pf_paso & 2)) { e = pf_trozo(m, m->pf_dat + n * 512, b + 20, 512, (int)esc); if (!e) m->pf_paso |= 2; }
        if (!e) { if (m->pf_tag) e = pf_trozo(m, m->pf_tag + n * 20, b, 20, (int)esc); else if (!esc) for (uint32_t i = 0; i < 20; i++) b[i] = !n && (i == 4 || i == 5) ? 0xAA : 0; }
    }
    if (e > 0) return 1;
    if (e < 0) s0 = 1;
    m->pf_b[0] = s0; m->pf_b[1] = 0; m->pf_b[2] = s2; m->pf_b[3] = 0; m->pf_op = 0; m->pf_fase = 5; m->pf_i = 0; m->pf_tot++; pf_linea(m, 0); return 0;
}
/* SOMA_1253_DISQUETES: antes de apagar o de cambiar el disquete. 1: espera */
int lisa_guarda(struct lisa_maq *m)
{
    if (!m->flo_n || m->flo_l < m->flo_n || m->flo_solo) return 0;
    for (;;) { int queda = m->flo_suma; for (uint32_t i = 0; i < sizeof m->flo_su && !queda; i++) queda = m->flo_su[i]; if (!queda) return 0; if (f_disco(m, 1)) return 1; }
}
void lisa_disco(struct lisa_maq *m, int u, uint32_t sect, int solo)
{
    if (u == 2) { m->pf_sect = sect; m->pf_solo = (uint32_t)solo & 1; m->pf_n = 0; m->pf_mira = sect != 0; m->pf_fase = m->pf_bsy = m->pf_op = m->pf_luego = 0; return; }
    if (u) return;
    m->flo_n = sect && sect <= LISA_FLO ? sect : 0; m->flo_l = 0; m->flo_solo = (uint32_t)solo & 1; m->saca = 0; m->flo_t = ~0ull; m->flo_suma = 0; for (uint32_t i = 0; i < sizeof m->flo_su; i++) m->flo_su[i] = 0;
    m->f[F_DENTRO] = m->flo_n ? 0xFF : 0; if (m->flo_n) { m->fist |= 0x10; f_avisa(m); }
}

/* ---------------------------------------------------------------- la memoria, por la MMU */
enum { S_NO, S_RAM, S_RAM_L, S_ES, S_ESP };
static void segm(struct lisa_maq *m, uint32_t c, uint32_t s)
{
    static const uint8_t M[16] = { 0, 0, 0, 0, S_RAM_L, S_RAM_L, S_RAM, S_RAM, 0, S_ES, 0, 0, 0, 0, 0, S_ESP }; struct lisa_seg *g = &m->seg[c][s]; uint32_t q = m->slr[c][s] >> 8 & 15, l = m->slr[c][s] & 255;
    g->base = (uint32_t)(m->sor[c][s] & 0xFFF) << 9; g->modo = M[q]; if (q == 4 || q == 6) { g->desde = (255 - l) << 9; g->hasta = 0x20000; } else { g->desde = 0; g->hasta = (256 - l) << 9; }      /* las pilas crecen hacia abajo: su limite es por debajo */
}
static int serie(struct lisa_maq *m)                     /* el numero de serie va en la memoria de la pantalla: un bit cada cuatro ciclos, y cada linea se repite; en el retorno, los siete primeros bytes, y despues los otros. La cuenta es del procesador, que es quien lo lee al compas */
{
    uint64_t c = ya(m) - m->vt_t; uint32_t b = (uint32_t)(c % LISA_LINEA / 4); return m->sn[c / LISA_LINEA < 15 ? 0 : 1][b >> 3] >> (7 - (b & 7)) & 1;
}
static void nmi(struct lisa_maq *m) { if (m->par_hay && !m->par_no) { m->par_mal = 1; m->nmi = 1; } }
static uint16_t estado(struct lisa_maq *m)
{
    uint32_t c = (uint32_t)(yd(m) - m->cuadro_t) % CUADRO, y = c / LISA_LINEA, x = c % LISA_LINEA;
    return (uint16_t)(0x81 | (m->par_mal ? 0 : 2) | (m->vt_va & 1 ? 0 : 4) | (x < 180 && y < 364 ? 0x10 : 0) | (x >= 188 && x < 200 ? 0 : 0x20));
}
static uint8_t scc_l(struct lisa_maq *m, uint32_t a)
{
    struct lisa_scc *s = &m->s[a >> 1 & 1]; if (a & 4) { s->hay = 0; return s->rx; }
    uint32_t r = s->ptr; s->ptr = 0; return (uint8_t)(r == 0 ? 0x2C | s->hay : r == 1 ? 7 : r == 2 ? m->s[1].w[2] : r == 8 ? s->rx : r == 12 || r == 13 || r == 15 ? s->w[r] : 0);
}
static void scc_e(struct lisa_maq *m, uint32_t a, uint8_t v)
{
    struct lisa_scc *s = &m->s[a >> 1 & 1]; uint32_t r = a & 4 ? 8 : s->ptr;
    if (!(a & 4) && !r) { s->ptr = (uint8_t)((v & 7) | ((v & 0x38) == 8 ? 8 : 0)); return; }
    if (!(a & 4)) s->ptr = 0;
    if (r == 8) { if (s->w[14] & 0x10) { s->rx = v; s->hay = 1; } return; }      /* no hay nada enchufado, salvo la prueba de hablar solo */
    s->w[r] = v; if (r == 2) m->s[1].w[2] = v;
    if (r == 9 && (v & 0xC0)) for (uint32_t i = 0; i < 2; i++) if (v & 0x40u << i) { m->s[i].hay = 0; m->s[i].w[14] = 0; }
}
static void mando(struct lisa_maq *m, uint32_t n)        /* cada direccion, un interruptor: con tocarla basta */
{
    switch (n) {
    case 3: m->par_nmi = 1; break; case 2: m->par_nmi = 0; break;
    case 4: m->ctx &= 2; break; case 5: m->ctx |= 1; break; case 6: m->ctx &= 1; break; case 7: m->ctx |= 2; break;
    case 8: m->puesta = 1; break; case 9: m->puesta = 0; break; case 12: m->vt_no = 1; m->vt_va = 0; break; case 13: m->vt_no = 0; break;
    case 14: m->par_no = 1; m->par_mal = 0; break; case 15: m->par_no = 0; break; default: break;
    }
}
static uint16_t es_l(struct lisa_maq *m, uint32_t a, int n)      /* n: 1, un byte; 2, una palabra. En los de 8 bits, el impar */
{
    a &= 0xFFFF; uint16_t v = 0xFFFF;
    if (a < 0xC000) { m68k_fallo_bus(1); return 0; }          /* las tres ranuras, vacias */
    if (a < 0xD000) { if (n == 2 || (a & 1)) v = (uint16_t)(0xFF00 | m->f[a >> 1 & 0x3FF]); }
    else if (a < 0xD800) { if (n == 2 || (a & 1)) v = (uint16_t)(0xFF00 | scc_l(m, a)); }
    else if (a < 0xDC00) { if (n == 2 || (a & 1)) v = (uint16_t)(0xFF00 | via_lee(m, &m->p, a >> 3 & 15)); }
    else if (a < 0xE000) { if (n == 2 || (a & 1)) v = (uint16_t)(0xFF00 | via_lee(m, &m->k, a >> 1 & 15)); }
    else if (a < 0xE800) mando(m, a >> 1 & 15);
    else if (a < 0xF000) v = (uint16_t)(m->pag << 8 | m->pag);
    else if (a < 0xF800) v = (uint16_t)(m->par_dir >> 5);
    else v = estado(m);
    return n == 1 ? (a & 1 ? v & 255 : v >> 8) : v;
}
static void es_e(struct lisa_maq *m, uint32_t a, int n, uint16_t v)
{
    a &= 0xFFFF; int si = n == 2 || (a & 1); uint8_t b = (uint8_t)v;
    if (a < 0xC000) { m68k_fallo_bus(1); return; }
    if (a < 0xD000) { if (si) { m->f[a >> 1 & 0x3FF] = b; } }
    else if (a < 0xD800) { if (si) scc_e(m, a, b); }
    else if (a < 0xDC00) { if (si) via_esc(m, &m->p, a >> 3 & 15, b); }
    else if (a < 0xE000) { if (si) via_esc(m, &m->k, a >> 1 & 15, b); }
    else if (a < 0xE800) mando(m, a >> 1 & 15);
    else if (a < 0xF000 && (n == 2 || !(a & 1))) { m->pag = (uint8_t)(n == 2 ? v >> 8 : v); m->pinta = 1; }
}
static int donde(struct lisa_maq *m, uint32_t a, int esc, uint32_t *f)      /* que hay en esa direccion */
{
    uint32_t c = m->c.sr & 0x2000 ? 0 : m->ctx, s = a >> 17 & 127, o = a & 0x1FFFF;
    if (m->puesta) { if (!(a & 0x4000)) { *f = a; return S_ESP; } c = 0; }
    const struct lisa_seg *g = &m->seg[c][s]; *f = g->base + o; if (g->modo == S_NO || o < g->desde || o >= g->hasta || (esc && g->modo == S_RAM_L)) { m68k_fallo_bus(1); return S_NO; }
    return g->modo == S_RAM_L ? S_RAM : g->modo;
}
static uint16_t lee_n(struct lisa_maq *m, uint32_t a, int n)
{
    uint32_t f; int k = donde(m, a, 0, &f); uint16_t v = 0;
    if (k == S_RAM) { f &= LISA_MEM - 1; if (__builtin_expect(m->par_hay, 0) && (f & ~1u) == m->par_dir) nmi(m); v = n == 1 ? m->ram[f] : (uint16_t)(m->ram[f] << 8 | m->ram[f + 1]); }
    else if (k == S_ES) v = es_l(m, f, n);
    else if (k == S_ESP) {
        if (f & 0x8000) { uint32_t s = f >> 17 & 127; v = (uint16_t)(((f & 8 ? m->sor : m->slr)[m->ctx][s] & 0xFFF) | (serie(m) ? 0x8000 : 0)); if (n == 1) v = f & 1 ? v & 255 : v >> 8; }
        else { f &= 0x3FFF; v = n == 1 ? m->rom[f] : (uint16_t)(m->rom[f] << 8 | m->rom[f + 1]); }
    }
    m->sub += 4; return v;
}
static void esc_n(struct lisa_maq *m, uint32_t a, int n, uint16_t v)
{
    uint32_t f; int k = donde(m, a, 1, &f);
    if (k == S_RAM) {
        f &= LISA_MEM - 1; if (n == 1) m->ram[f] = (uint8_t)v; else { m->ram[f] = (uint8_t)(v >> 8); m->ram[f + 1] = (uint8_t)v; }
        if (__builtin_expect(m->par_nmi, 0)) { m->par_dir = f & ~1u; m->par_hay = 1; } else if (__builtin_expect(m->par_hay, 0) && (f & ~1u) == m->par_dir) m->par_hay = 0;
    } else if (k == S_ES) es_e(m, f, n, v);
    else if (k == S_ESP && (f & 0x8000)) {
        uint32_t s = f >> 17 & 127; uint16_t *r = &(f & 8 ? m->sor : m->slr)[m->ctx][s]; if (n == 1) *r = f & 1 ? (uint16_t)((*r & 0xF00) | v) : (uint16_t)((*r & 0xFF) | (v & 15) << 8); else *r = v & 0xFFF;
        segm(m, m->ctx, s);
    }
    m->sub += 4;
}
static uint8_t l8(void *x, uint32_t a) { return (uint8_t)lee_n((struct lisa_maq *)x, a, 1); }
static uint16_t l16(void *x, uint32_t a) { return lee_n((struct lisa_maq *)x, a, 2); }
static void e8(void *x, uint32_t a, uint8_t v) { esc_n((struct lisa_maq *)x, a, 1, v); }
static void e16(void *x, uint32_t a, uint16_t v) { esc_n((struct lisa_maq *)x, a, 2, v); }
static void ack(void *x, int n) { if (n == 7) ((struct lisa_maq *)x)->nmi = 0; }
static void via_cero(struct lisa_via *v) { uint8_t a = v->t1l[0], b = v->t1l[1]; __builtin_memset(v, 0, sizeof *v); v->t1l[0] = a; v->t1l[1] = b; }
static void reset_ext(void *x) { struct lisa_maq *m = (struct lisa_maq *)x; via_cero(&m->k); via_cero(&m->p); m->pf_fase = m->pf_bsy = m->pf_op = m->pf_luego = 0; __builtin_memset(m->s, 0, sizeof m->s); f_nace(m); m->raton_ms = 0; }

/* ---------------------------------------------------------------- encender y andar */
static void numero(struct lisa_maq *m)                   /* FF, fabrica, anio, dia, orden | FF, red, suma. Es el de SOMA, no el de ningun Lisa */
{
    static const uint8_t N[28] = { 15, 15, 0, 0, 8, 3, 0, 1, 9, 0, 0, 0, 1, 0,  15, 15, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0 }; uint8_t n[28]; uint32_t s = 0; __builtin_memcpy(n, N, 28);
    for (uint32_t i = 0; i < 24; i++) s += n[i];
    s += n[27]; s -= 60; n[24] = (uint8_t)(s / 100); n[25] = (uint8_t)(s / 10 % 10); n[26] = (uint8_t)(s % 10); for (uint32_t i = 0; i < 14; i++) m->sn[i / 7][i % 7] = (uint8_t)(n[i * 2] << 4 | n[i * 2 + 1]);
}
void lisa_reinicia(struct lisa_maq *m)
{
    m->ctx = 0; m->puesta = 1; m->vt_no = 1; m->vt_va = m->par_mal = m->par_hay = m->par_nmi = m->nmi = m->apagado = 0; m->par_no = 1; m->pag = 0x2F; m->contraste = 0x80; m->cq_l = m->cq_e = m->clisto = m->kreset = 0; m->boton = 0; m->pinta = 1;
    for (uint32_t c = 0; c < 4; c++) for (uint32_t s = 0; s < 128; s++) { m->sor[c][s] = m->slr[c][s] = 0; segm(m, c, s); }
    reset_ext(m); m->sub = 0; m68k_reinicia(&m->c); m68k_fallo_bus(0);
}
static void hora_pon(struct lisa_maq *m, uint32_t h)     /* su reloj acaba en 1995: se le da el anio de los suyos que tenga el mismo calendario */
{
    uint32_t d = h / 86400u, a = 1904, y; m->segs = h % 86400u; while (d >= (bis(a) ? 366u : 365u)) { d -= bis(a) ? 366 : 365; a++; } m->dia = d + 1;
    uint32_t s = (h / 86400u - d) % 7; for (y = 1995; y > 1983; y--) { uint32_t q = 0; for (uint32_t i = 1904; i < y; i++) q += bis(i) ? 366 : 365; if (q % 7 == s && bis(y) == bis(a)) break; }
    if (y == 1983) y = bis(a) ? 1992 : 1995;
    m->anio = a >= 1980 && a <= 1995 ? a - 1980 : y - 1980;
}
int lisa_enciende(struct lisa_maq *m, uint8_t *ram, const uint8_t *rom, uint32_t rom_n, uint32_t hora, const uint8_t *pram)
{
    if (rom_n < 16384) return -1;
    m->ram = ram; m->rom = rom; if (!m->factor) m->factor = 1;
    for (uint32_t i = 0; i < LISA_MEM; i++) ram[i] = 0;
    for (uint32_t i = 0; i < 64; i++) m->f[F_PARAM + i] = pram[i];
    m->c.ctx = m; m->c.lee8 = l8; m->c.lee16 = l16; m->c.esc8 = e8; m->c.esc16 = e16; m->c.ack = ack; m->c.reset_ext = reset_ext; m68k_con_bus(&m->c); m->flo_t = ~0ull; numero(m); hora_pon(m, hora); m->seg_t = m->r; m->crdy_t = m->t; m->rx = m->dx = 360; m->ry = m->dy = 182;
    lisa_reinicia(m); return 0;
}
static void sonido(struct lisa_maq *m)                   /* el registro que desplaza el 6522 del teclado, dando vueltas, y tres bits de volumen */
{
    int32_t v = 0; if ((m->k.acr & 0x1C) == 0x10) { uint32_t p = 2u * (m->k.t2l + 2u), i = (uint32_t)(m->t / m->factor / 10 / p) & 7; if (m->k.sr >> (7 - i) & 1) v = 1500 + (int32_t)((m->k.orb >> 1 & 7) * 1500u); }
    m->son_med += (v * 256 - m->son_med) / 256; if (m->son_n < sizeof m->son / sizeof *m->son) m->son[m->son_n++] = (int16_t)(v - m->son_med / 256);
}
int lisa_corre(struct lisa_maq *m, uint32_t us, uint32_t *faltan)
{
    uint64_t hz = (uint64_t)LISA_HZ * m->factor, q = us * hz + m->resto, fin = m->t + q / 1000000u; m->resto = (uint32_t)(q % 1000000u); *faltan = 0; uint32_t paso = (uint32_t)(hz * 256 / 22255u);
    while (m->t < fin && !m->apagado) {
        if (f_disco(m, 0) || pf_corre(m)) { *faltan = (uint32_t)((fin - m->t) * 1000000u / hz); m->resto = 0; return 1; }
        uint64_t alto = m->t + 200; if (alto > fin) alto = fin;      /* lo demas se mira cada poco */
        while (m->t < alto) {
            if (m->f[F_ORDEN]) f_mira(m);
            if ((m->k.t1_va | m->k.t2_va)) via_t(m, &m->k);
            if ((m->p.t1_va | m->p.t2_va)) via_t(m, &m->p);
            m->c.ipl = m->nmi ? 7 : via_irq(&m->k) ? 2 : m->vt_va || m->fdir || via_irq(&m->p) ? 1 : 0;
            m->sub = 0; int rom = en_rom(m); uint32_t n = (uint32_t)(m68k_paso(&m->c) + 3) & ~3u; m->sub = 0; m->t += n; if (m->factor == 1) { m->r += n; m->d += n; } else { m->dr += n; uint32_t k = m->dr / m->factor; m->dr %= m->factor; m->r += k; m->d += rom ? n : k; }      /* los accesos van de cuatro en cuatro ciclos */
            if (m->pf_op || m->pf_luego) break;
        }
        teclas_sigue(m); if (m->f_t && m->t >= m->f_t) { m->f_t = 0; f_haz(m); }
        while (m->t * 256 >= m->son_sig) { sonido(m); m->son_sig += paso; if (m->son_sig + ((uint64_t)paso << 12) < m->t * 256) m->son_sig = m->t * 256; }
        uint32_t y = (uint32_t)((m->d - m->cuadro_t) / LISA_LINEA);
        if (y >= 364 && !m->vt_ya) { m->vt_ya = 1; if (!m->vt_no) { m->vt_va = 1; m->vt_t = m->t; } m->cuadros++; m->pinta = 1; if (m->cuadro) m->cuadro(m->x); }
        if (y >= LISA_LIN) { m->cuadro_t += CUADRO; m->vt_ya = 0; }
    }
    if (m->apagado) m->t = fin;
    return 0;
}

/* ---------------------------------------------------------------- la pantalla */
static const uint8_t *video(const struct lisa_maq *m) { return m->ram + (((uint32_t)(m->pag & 0x3F) << 15) & (LISA_MEM - 1)); }
static uint32_t luz(const struct lisa_maq *m) { uint32_t v = (255u - m->contraste) * 2u; return v > 254 ? 255 : v; }      /* cuanto mas alto, mas oscura */
void lisa_imagen(const struct lisa_maq *m, uint32_t *px)
{
    const uint8_t *v = video(m); uint32_t b = luz(m), T[5]; for (uint32_t i = 0; i < 5; i++) { uint32_t c = (255u - i * 255u / 4u) * b / 255u; T[i] = c << 16 | c << 8 | c; }
    for (uint32_t y = 0; y < LISA_H; y++) {              /* de cada dos lineas salen tres; la de en medio, mitad y mitad */
        const uint8_t *a = v + (y / 3 * 2 + (y % 3 == 2)) * 90, *c = y % 3 == 1 ? a + 90 : a; uint32_t *l = px + y * LISA_W;
        for (uint32_t x = 0; x < LISA_W; x++) { uint32_t k = 7 - (x & 7); l[x] = T[((a[x >> 3] >> k & 1) + (c[x >> 3] >> k & 1)) * 2]; }
    }
}
uint64_t lisa_firma(const struct lisa_maq *m)
{
    uint64_t h = 1469598103934665603ull ^ luz(m); const uint8_t *v = video(m); for (uint32_t i = 0; i < 32760; i += 8) { uint64_t w; __builtin_memcpy(&w, v + i, 8); h = (h ^ w) * 1099511628211ull; h ^= h >> 29; } return h;
}
static uint32_t sale(char *o, uint32_t cap, uint32_t n, const char *s) { while (*s && n + 1 < cap) o[n++] = *s++; o[n] = 0; return n; }
static uint32_t sx(char *o, uint32_t cap, uint32_t n, const char *s, uint32_t v, int d) { char t[12]; n = sale(o, cap, n, s); for (int i = 0; i < d; i++) t[i] = "0123456789ABCDEF"[v >> (4 * (d - 1 - i)) & 15]; t[d] = 0; return sale(o, cap, n, t); }
uint32_t lisa_informe(const struct lisa_maq *m, char *o, uint32_t cap)
{
    uint32_t n = sale(o, cap, 0, "Apple Lisa"); if (m->c.doble_fallo) n = sale(o, cap, n, " (parado: un fallo dentro de otro)");
    n = sx(o, cap, n, "\nPC ", m->c.pc, 6); n = sx(o, cap, n, " SR ", m->c.sr, 4); for (uint32_t i = 0; i < 8; i++) n = sx(o, cap, n, i ? " " : "\nD ", m->c.d[i], 8);
    for (uint32_t i = 0; i < 8; i++) n = sx(o, cap, n, i ? " " : "\nA ", m->c.a[i], 8);
    n = sx(o, cap, n, "\nCuadros ", m->cuadros, 8); n = sx(o, cap, n, " contexto ", m->ctx, 1); n = sx(o, cap, n, " arranque ", m->puesta, 1); n = sx(o, cap, n, " pagina ", m->pag, 2); n = sx(o, cap, n, " contraste ", m->contraste, 2);
    n = sx(o, cap, n, "\nPrueba de la ROM ", g32(m->ram + 0x180), 8); n = sx(o, cap, n, " ", g32(m->ram + 0x184), 8); n = sx(o, cap, n, " serie ", g32(m->ram + 0x240), 8); n = sx(o, cap, n, " ", g32(m->ram + 0x244), 8);
    n = sx(o, cap, n, "\nTeclado IFR ", m->k.ifr, 2); n = sx(o, cap, n, " IER ", m->k.ier, 2); n = sx(o, cap, n, " raton ", m->raton_ms, 2); n = sx(o, cap, n, "  paralelo IFR ", m->p.ifr, 2); n = sx(o, cap, n, " IER ", m->p.ier, 2);
    n = sx(o, cap, n, "\nDisquete ", m->flo_n, 3); n = sx(o, cap, n, " etiquetas ", m->flo_tag != 0, 1); n = sx(o, cap, n, " orden ", m->fp[F_CMD], 2); n = sx(o, cap, n, " pista ", m->f[F_PISTA], 2); n = sx(o, cap, n, " sector ", m->f[F_SECT], 2); n = sx(o, cap, n, " error ", m->f[F_ERR], 2); n = sx(o, cap, n, " avisos ", m->fist, 2); n = sx(o, cap, n, "/", m->fmask, 2);
    n = sx(o, cap, n, "\nProFile ", m->pf_n, 6); n = sx(o, cap, n, " fase ", m->pf_fase, 1); n = sx(o, cap, n, " orden ", g32(m->pf_cmd), 8); n = sx(o, cap, n, " bloques ", m->pf_tot, 8); return sale(o, cap, n, "\n");
}
