/* SOMA_744_COMMODORE64: la maquina (ver c64.h): memoria, CIA, el bucle de cada linea, la carga de programas y discos */
#include "c64.h"
#include <stddef.h>

#define EST_MAGIA 0x34345443u           /* "CT44" */
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, uint32_t n) { uint8_t *a = (uint8_t *)d; while (n--) *a++ = 0; }
static int acaba(const char *s, const char *e)
{
    if (!s) return 0;
    uint32_t n = 0, k = 0; while (s[n]) n++; while (e[k]) k++;
    if (k > n) return 0;
    for (uint32_t i = 0; i < k; i++) { char a = s[n - k + i]; if (a >= 'A' && a <= 'Z') a = (char)(a + 32); if (a != e[i]) return 0; }
    return 1;
}

/* ---------------------------------------------------------------- los formatos */
static int es_d64(uint32_t n) { return n == 174848 || n == 175531 || n == 196608 || n == 197376; }
static int es_crt(const uint8_t *d, uint32_t n) { static const char F[] = "C64 CARTRIDGE"; if (n < 0x40) return 0; for (int i = 0; F[i]; i++) if (d[i] != (uint8_t)F[i]) return 0; return 1; }
static int es_t64(const uint8_t *d, uint32_t n) { return n >= 0x60 && d[0] == 'C' && d[1] == '6' && d[2] == '4' && (d[3] == ' ' || d[3] == 'S'); }
int c64_tipo_de(const uint8_t *d, uint32_t n, const char *ruta)
{
    if (!d || n < 3) return 0;
    if (es_crt(d, n)) return C64_CRT;
    if (es_t64(d, n)) return C64_T64;
    if (es_d64(n) && (acaba(ruta, ".d64") || !acaba(ruta, ".prg"))) return C64_D64;
    if (acaba(ruta, ".prg") && n <= 65536 + 2) return C64_PRG;
    return 0;
}
/* el sector (pista 1-40, sector) de un .d64 */
static const uint8_t *sector(const uint8_t *d, uint32_t tam, int t, int s)
{
    static const uint8_t SPT[41] = { 0, 21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21,21, 19,19,19,19,19,19,19, 18,18,18,18,18,18, 17,17,17,17,17, 17,17,17,17,17 };
    if (t < 1 || t > 40 || s < 0 || s >= SPT[t]) return 0;
    uint32_t off = 0;
    for (int i = 1; i < t; i++) off += SPT[i];
    off = (off + (uint32_t)s) * 256u;
    return off + 256 <= tam ? d + off : 0;
}
static int coincide(const uint8_t *nom16, const uint8_t *pide, int largo)
{
    for (int i = 0; i < 16; i++) {
        uint8_t a = nom16[i] == 0xA0 ? 0 : nom16[i];
        if (i >= largo) return a == 0;
        if (pide[i] == '*') return 1;
        if (pide[i] == '?') { if (!a) return 0; continue; }
        if (pide[i] != a) return 0;
    }
    return 1;
}
/* sigue la cadena de sectores del archivo y lo copia (con sus dos bytes de direccion) */
static uint32_t lee_archivo(const uint8_t *d, uint32_t tam, int t, int s, uint8_t *dest, uint32_t cap)
{
    uint32_t n = 0;
    for (int vueltas = 0; vueltas < 800 && t; vueltas++) {
        const uint8_t *b = sector(d, tam, t, s);
        if (!b) break;
        int usados = b[0] ? 254 : (b[1] >= 1 ? b[1] - 1 : 0);
        for (int i = 0; i < usados && n < cap; i++) dest[n++] = b[2 + i];
        t = b[0]; s = b[1];
    }
    return n;
}
const uint8_t *c64_d64_busca(const uint8_t *d, uint32_t tam, const uint8_t *nombre, int largo, uint8_t *dest, uint32_t cap, uint32_t *n)
{
    int t = 18, s = 1;
    for (int vueltas = 0; vueltas < 40 && t; vueltas++) {
        const uint8_t *b = sector(d, tam, t, s);
        if (!b) return 0;
        for (int e = 0; e < 8; e++) {
            const uint8_t *en = b + e * 32;
            if ((en[2] & 7) != 2 || !(en[2] & 0x80)) continue;           /* solo PRG cerrados */
            if (largo > 0 && !coincide(en + 5, nombre, largo)) continue;
            *n = lee_archivo(d, tam, en[3], en[4], dest, cap);
            return *n >= 2 ? dest : 0;
        }
        t = b[0]; s = b[1];
    }
    return 0;
}
/* el directorio ("$") como programa BASIC en $0801; los bytes que ocupa */
static uint32_t directorio(const uint8_t *d, uint32_t tam, uint8_t *o, uint32_t cap)
{
    uint32_t k = 0; uint16_t dir = 0x0801;
    const uint8_t *bam = sector(d, tam, 18, 0);
    if (!bam || cap < 600) return 0;
#define PON(x) do { if (k < cap) o[k++] = (uint8_t)(x); } while (0)
#define LINEA(num, txt, n) do { uint16_t sig = (uint16_t)(dir + 4 + (n) + 1); PON(sig & 255); PON(sig >> 8); PON((num) & 255); PON((num) >> 8); for (int i_ = 0; i_ < (n); i_++) PON((txt)[i_]); PON(0); dir = sig; } while (0)
    uint8_t t[40]; int n = 0;
    t[n++] = 0x12; t[n++] = '"'; for (int i = 0; i < 16; i++) t[n++] = bam[0x90 + i] == 0xA0 ? ' ' : bam[0x90 + i]; t[n++] = '"'; t[n++] = ' ';
    t[n++] = bam[0xA2]; t[n++] = bam[0xA3]; t[n++] = ' '; t[n++] = bam[0xA5]; t[n++] = bam[0xA6];
    LINEA(0, t, n);
    int ts = 18, ss = 1, libres = 0;
    for (int tr = 1; tr <= 35; tr++) if (tr != 18) libres += bam[4 * tr];
    for (int vueltas = 0; vueltas < 40 && ts; vueltas++) {
        const uint8_t *b = sector(d, tam, ts, ss);
        if (!b) break;
        for (int e = 0; e < 8; e++) {
            const uint8_t *en = b + e * 32;
            if (!(en[2] & 7) && !en[3]) continue;
            int bl = en[30] | en[31] << 8; n = 0;
            if (bl < 100) t[n++] = ' ';
            if (bl < 10) t[n++] = ' ';
            t[n++] = '"'; int f = 16; while (f > 0 && en[5 + f - 1] == 0xA0) f--;
            for (int i = 0; i < f; i++) t[n++] = en[5 + i];
            t[n++] = '"'; for (int i = f; i < 17; i++) t[n++] = ' ';
            static const char *const TIPO[] = { "DEL", "SEQ", "PRG", "USR", "REL" };
            const char *tp = TIPO[(en[2] & 7) < 5 ? (en[2] & 7) : 0]; for (int i = 0; i < 3; i++) t[n++] = (uint8_t)tp[i];
            LINEA(bl, t, n);
            if (k > cap - 64) break;
        }
        ts = b[0]; ss = b[1];
    }
    static const char LIB[] = "BLOCKS FREE."; n = 0; for (int i = 0; LIB[i]; i++) t[n++] = (uint8_t)LIB[i];
    LINEA(libres, t, n);
    PON(0); PON(0);
#undef LINEA
#undef PON
    return k;
}

/* ---------------------------------------------------------------- la memoria */
static int cfg(const struct c64 *m) { return (m->puerto | (uint8_t)~m->ddr) & 7; }
static const uint8_t *roml(const struct c64 *m) { return m->exrom ? 0 : m->crt_l[m->crt_banco & 63]; }
static const uint8_t *romh(const struct c64 *m)
{
    if (m->exrom || m->game) return 0;
    const uint8_t *h = m->crt_h[m->crt_banco & 63];
    return h ? h : m->crt_l[m->crt_banco & 63];                            /* (Ocean: el mismo banco tambien arriba) */
}
static uint8_t cia_lee(struct c64 *m, int n, uint8_t r);
static void cia_esc(struct c64 *m, int n, uint8_t r, uint8_t v);
uint8_t c64_lee(struct c64 *m, uint16_t a)
{
    int c = cfg(m), lo = c & 1, hi = (c >> 1) & 1, ch = (c >> 2) & 1;
    switch (a >> 12) {
    case 0x0: if (a == 0) return m->ddr; if (a == 1) return (uint8_t)((m->puerto & m->ddr) | (~m->ddr & 0x17)); break;
    case 0x8: case 0x9: { const uint8_t *r = roml(m); if (r && lo && hi) return r[a & 0x1FFF]; break; }
    case 0xA: case 0xB: { const uint8_t *r = romh(m); if (r && hi) return r[a & 0x1FFF]; if (lo && hi && m->basic) return m->basic[a & 0x1FFF]; break; }
    case 0xD:
        if (!(lo || hi)) break;
        if (!ch) return m->chargen ? m->chargen[a & 0x0FFF] : 0xFF;
        if (a < 0xD400) return c64_vic_lee(m, (uint8_t)a);
        if (a < 0xD800) return c64_sid_lee(&m->sid, (uint8_t)a);
        if (a < 0xDC00) return (uint8_t)((m->color[a & 0x3FF] & 15) | 0xF0);
        if (a < 0xDD00) return cia_lee(m, 0, (uint8_t)(a & 15));
        if (a < 0xDE00) return cia_lee(m, 1, (uint8_t)(a & 15));
        return 0xFF;                                                     /* E/S 1 y 2 (cartuchos): bus abierto */
    case 0xE: case 0xF: if (hi && m->kernal) return m->kernal[a & 0x1FFF]; break;
    default: break;
    }
    return m->ram[a];
}
int c64_vista(const struct c64 *m, uint16_t a)
{
    int c = cfg(m), lo = c & 1, hi = (c >> 1) & 1, ch = (c >> 2) & 1;
    switch (a >> 12) {
    case 0x0: if (a < 2) return -1; break;
    case 0x8: case 0x9: { const uint8_t *r = roml(m); if (r && lo && hi) return r[a & 0x1FFF]; break; }
    case 0xA: case 0xB: { const uint8_t *r = romh(m); if (r && hi) return r[a & 0x1FFF]; if (lo && hi && m->basic) return -2; break; }
    case 0xD: if (!(lo || hi)) break; return ch ? -1 : -2;
    case 0xE: case 0xF: if (hi && m->kernal) return -2; break;
    default: break;
    }
    return m->ram[a];
}
void c64_esc(struct c64 *m, uint16_t a, uint8_t v)
{
    if (a == 0) { m->ddr = v; return; }
    if (a == 1) { m->puerto = v; return; }
    if ((a >> 12) == 0xD) {
        int c = cfg(m);
        if ((c & 3) && (c & 4)) {
            if (a < 0xD400) { c64_vic_esc(m, (uint8_t)a, v); return; }
            if (a < 0xD800) { c64_sid_esc(&m->sid, (uint8_t)a, v); return; }
            if (a < 0xDC00) { m->color[a & 0x3FF] = v & 15; return; }
            if (a < 0xDD00) { cia_esc(m, 0, (uint8_t)(a & 15), v); return; }
            if (a < 0xDE00) { cia_esc(m, 1, (uint8_t)(a & 15), v); return; }
            if (m->crt_tipo == 5 && a < 0xDF00) { m->crt_banco = v & 63; return; }                      /* Ocean */
            if (m->crt_tipo == 19 && a < 0xDF00) { m->crt_banco = v & 63; m->exrom = (v >> 7) & 1; return; }   /* Magic Desk */
            return;
        }
    }
    m->ram[a] = v;
}
static uint8_t cpu_lee(void *x, uint16_t a) { return c64_lee((struct c64 *)x, a); }
static void cpu_esc(void *x, uint16_t a, uint8_t v) { c64_esc((struct c64 *)x, a, v); }

/* ---------------------------------------------------------------- las CIA */
static uint8_t bcd_inc(uint8_t v) { v++; if ((v & 15) > 9) v = (uint8_t)((v & 0xF0) + 0x10); return v; }
static void cia_pide(struct c64_cia *c, uint8_t bit) { c->icr |= bit; if (c->icr & c->icr_masc & 0x1F) c->icr |= 0x80; }
static void cia_tod(struct c64_cia *c, uint32_t ciclos)
{
    if (c->tod_parado) return;
    uint32_t per = (c->cra & 0x80) ? C64_RELOJ / 10 : C64_RELOJ / 10;   /* 50 o 60 Hz de la red: aqui la decima de segundo */
    c->tod_div += ciclos;
    while (c->tod_div >= per) {
        c->tod_div -= per;
        c->tod[0] = (uint8_t)((c->tod[0] + 1) % 10);
        if (!c->tod[0]) { c->tod[1] = bcd_inc(c->tod[1]); if (c->tod[1] >= 0x60) { c->tod[1] = 0; c->tod[2] = bcd_inc(c->tod[2]); if (c->tod[2] >= 0x60) {
            c->tod[2] = 0; uint8_t h = c->tod[3] & 0x1F, pm = c->tod[3] & 0x80;
            h = bcd_inc(h); if (h == 0x12) pm ^= 0x80; if (h == 0x13) h = 1; c->tod[3] = (uint8_t)(h | pm); } } }
        if (c->tod[0] == c->alarma[0] && c->tod[1] == c->alarma[1] && c->tod[2] == c->alarma[2] && c->tod[3] == c->alarma[3]) cia_pide(c, 4);
    }
}
static void cia_tic(struct c64_cia *c, uint32_t ciclos)
{
    uint32_t sub_a = 0;
    if (c->cra & 1) {
        if (!(c->cra & 0x20)) {                                          /* cuenta ciclos (no CNT) */
            uint32_t t = c->ta;
            if (ciclos > t) {
                uint32_t sobra = ciclos - t - 1, per = (uint32_t)c->ta_l + 1;
                sub_a = 1 + sobra / per;
                cia_pide(c, 1);
                if (c->cra & 8) { c->cra &= (uint8_t)~1; c->ta = c->ta_l; sub_a = 1; }
                else c->ta = (uint16_t)(c->ta_l - sobra % per);
            } else c->ta = (uint16_t)(t - ciclos);
        }
    }
    if (c->crb & 1) {
        int modo = (c->crb >> 5) & 3;
        uint32_t pasos = modo == 0 ? ciclos : (modo >= 2 ? sub_a : 0);
        if (pasos) {
            uint32_t t = c->tb;
            if (pasos > t) {
                uint32_t sobra = pasos - t - 1, per = (uint32_t)c->tb_l + 1;
                cia_pide(c, 2);
                if (c->crb & 8) { c->crb &= (uint8_t)~1; c->tb = c->tb_l; }
                else c->tb = (uint16_t)(c->tb_l - sobra % per);
            } else c->tb = (uint16_t)(t - pasos);
        }
    }
    cia_tod(c, ciclos);
}
static uint8_t puerto_a1(const struct c64 *m)                           /* lo que hay en el puerto A de la CIA 1 (con el joystick 2) */
{
    const struct c64_cia *c = &m->cia[0];
    uint8_t v = (uint8_t)(c->pra | (uint8_t)~c->ddra);
    return (uint8_t)(v & ~(m->joy[0] & 0x1F));
}
static uint8_t cia_lee(struct c64 *m, int n, uint8_t r)
{
    struct c64_cia *c = &m->cia[n];
    switch (r) {
    case 0:
        if (n == 0) {                                                    /* las columnas elegidas, y lo que llega de las filas */
            m->lee_dc00++;
            uint8_t v = puerto_a1(m), filas = (uint8_t)(c->prb | (uint8_t)~c->ddrb);
            filas &= (uint8_t)~(m->joy[1] & 0x1F);
            for (int col = 0; col < 8; col++) for (int f = 0; f < 8; f++) if (((m->teclado[col] >> f) & 1) && !((filas >> f) & 1)) v &= (uint8_t)~(1 << col);
            return v;
        }
        return (uint8_t)((c->pra | (uint8_t)~c->ddra) & 0x3F) | 0xC0;     /* el bus serie: sin 1541, las lineas arriba */
    case 1:
        if (n == 0) {
            m->lee_dc01++;                                               /* (el teclado, o el joystick del puerto 1) */
            uint8_t sel = (uint8_t)~puerto_a1(m), v = (uint8_t)(c->prb | (uint8_t)~c->ddrb);
            for (int col = 0; col < 8; col++) if ((sel >> col) & 1) v &= (uint8_t)~m->teclado[col];
            return (uint8_t)(v & ~(m->joy[1] & 0x1F));
        }
        return (uint8_t)(c->prb | (uint8_t)~c->ddrb);
    case 2: return c->ddra;
    case 3: return c->ddrb;
    case 4: return (uint8_t)c->ta;
    case 5: return (uint8_t)(c->ta >> 8);
    case 6: return (uint8_t)c->tb;
    case 7: return (uint8_t)(c->tb >> 8);
    case 8: { uint8_t v = c->tod_latch ? c->tod_lat[0] : c->tod[0]; c->tod_latch = 0; return v; }
    case 9: return c->tod_latch ? c->tod_lat[1] : c->tod[1];
    case 10: return c->tod_latch ? c->tod_lat[2] : c->tod[2];
    case 11: for (int i = 0; i < 4; i++) c->tod_lat[i] = c->tod[i]; c->tod_latch = 1; return c->tod[3];
    case 12: return c->sdr;
    case 13: { uint8_t v = c->icr; c->icr = 0; return v; }
    case 14: return c->cra & 0xEF;
    default: return c->crb & 0xEF;
    }
}
static void cia_esc(struct c64 *m, int n, uint8_t r, uint8_t v)
{
    struct c64_cia *c = &m->cia[n];
    switch (r) {
    case 0: c->pra = v; break;
    case 1: c->prb = v; break;
    case 2: c->ddra = v; break;
    case 3: c->ddrb = v; break;
    case 4: c->ta_l = (uint16_t)((c->ta_l & 0xFF00) | v); break;
    case 5: c->ta_l = (uint16_t)((c->ta_l & 0x00FF) | v << 8); if (!(c->cra & 1)) c->ta = c->ta_l; break;
    case 6: c->tb_l = (uint16_t)((c->tb_l & 0xFF00) | v); break;
    case 7: c->tb_l = (uint16_t)((c->tb_l & 0x00FF) | v << 8); if (!(c->crb & 1)) c->tb = c->tb_l; break;
    case 8: case 9: case 10: case 11: {
        uint8_t *d = (c->crb & 0x80) ? c->alarma : c->tod;
        int i = r - 8;
        d[i] = i == 0 ? (uint8_t)(v & 15) : i == 3 ? (uint8_t)(v & 0x9F) : (uint8_t)(v & 0x7F);
        if (!(c->crb & 0x80)) c->tod_parado = i == 3 ? 1 : i == 0 ? 0 : c->tod_parado;   /* escribir la hora lo para; las decimas lo arrancan */
        break; }
    case 12: c->sdr = v; cia_pide(c, 8); break;
    case 13:
        if (v & 0x80) c->icr_masc |= v & 0x1F; else c->icr_masc &= (uint8_t)~(v & 0x1F);
        if (c->icr & c->icr_masc & 0x1F) c->icr |= 0x80;
        break;
    case 14: if (v & 0x10) c->ta = c->ta_l; c->cra = v & 0xEF; break;
    default: if (v & 0x10) c->tb = c->tb_l; c->crb = v & 0xEF; break;
    }
}

/* ---------------------------------------------------------------- el teclado */
static uint8_t TECLA[256];                                              /* codigo del PC -> columna * 8 + fila (0xFF: nada) */
static void prepara_teclas(void)
{
    static int hecho; if (hecho) return;
    for (int i = 0; i < 256; i++) TECLA[i] = 0xFF;
    /* la matriz: columna (bit de $DC00) * 8 + fila (bit de $DC01) */
    static const uint8_t P[][2] = {
        { 0x0E, 0x00 }, { 0x1C, 0x01 }, { 0x9C, 0x01 }, { 0x3B, 0x04 }, { 0x3C, 0x05 }, { 0x3D, 0x06 }, { 0x3E, 0x03 },   /* DEL RETURN F1 F3 F5 F7 (F1-F4 del PC) */
        { 0x04, 0x08 }, { 0x11, 0x09 }, { 0x1E, 0x0A }, { 0x05, 0x0B }, { 0x2C, 0x0C }, { 0x1F, 0x0D }, { 0x12, 0x0E }, { 0x2A, 0x0F },   /* 3 W A 4 Z S E LSHIFT */
        { 0x06, 0x10 }, { 0x13, 0x11 }, { 0x20, 0x12 }, { 0x07, 0x13 }, { 0x2E, 0x14 }, { 0x21, 0x15 }, { 0x14, 0x16 }, { 0x2D, 0x17 },   /* 5 R D 6 C F T X */
        { 0x08, 0x18 }, { 0x15, 0x19 }, { 0x22, 0x1A }, { 0x09, 0x1B }, { 0x30, 0x1C }, { 0x23, 0x1D }, { 0x16, 0x1E }, { 0x2F, 0x1F },   /* 7 Y G 8 B H U V */
        { 0x0A, 0x20 }, { 0x17, 0x21 }, { 0x24, 0x22 }, { 0x0B, 0x23 }, { 0x32, 0x24 }, { 0x25, 0x25 }, { 0x18, 0x26 }, { 0x31, 0x27 },   /* 9 I J 0 M K O N */
        { 0x0D, 0x28 }, { 0x19, 0x29 }, { 0x26, 0x2A }, { 0x0C, 0x2B }, { 0x34, 0x2C }, { 0x27, 0x2D }, { 0x1A, 0x2E }, { 0x33, 0x2F },   /* + P L - . : @ , */
        { 0x2B, 0x30 }, { 0x1B, 0x31 }, { 0x28, 0x32 }, { 0xC7, 0x33 }, { 0x36, 0x34 }, { 0x29, 0x35 }, { 0x35, 0x37 },               /* libra * ; HOME RSHIFT = (`) / */
        { 0x02, 0x38 }, { 0x56, 0x39 }, { 0x1D, 0x3A }, { 0x9D, 0x3A }, { 0x03, 0x3B }, { 0x39, 0x3C }, { 0x38, 0x3D }, { 0xB8, 0x3D }, { 0x10, 0x3E }, { 0x43, 0x3F },   /* 1 <- CTRL 2 SPACE C= Q RUN/STOP (F9) */
        { 0xD3, 0x00 } };                                                /* Supr tambien borra */
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) TECLA[P[i][0]] = P[i][1];
    hecho = 1;
}
void c64_teclas_pc(struct c64 *m, const uint8_t *pul)
{
    prepara_teclas();
    for (int c = 0; c < 8; c++) m->teclado[c] = 0;
    for (int k = 0; k < 256; k++)
        if ((pul[k >> 3] >> (k & 7)) & 1) { uint8_t t = TECLA[k]; if (t != 0xFF) m->teclado[t >> 3] |= (uint8_t)(1 << (t & 7)); }
    m->restore = (pul[0x44 >> 3] >> (0x44 & 7)) & 1;                     /* F10: RESTORE (la NMI) */
}

/* ---------------------------------------------------------------- cargar */
static uint8_t g_tmp[65536 + 256];
static void teclea(struct c64 *m, const char *s) { int k = m->teclea_n; while (*s && k < (int)sizeof m->teclea) m->teclea[k++] = *s++; m->teclea_n = k; }
static int ocioso(const struct c64 *m) { return m->cpu.pc >= 0xE5CD && m->cpu.pc <= 0xE5D6; }   /* el KERNAL espera una tecla */
static void pon_numero(char *o, unsigned v) { char t[8]; int k = 0; do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v); int j = 0; while (k) o[j++] = t[--k]; o[j] = 0; }
/* un programa en memoria (con sus dos bytes de direccion delante): los punteros del BASIC y lo que hay que teclear */
static void pon_programa(struct c64 *m, const uint8_t *d, uint32_t n)
{
    if (n < 3) return;
    uint16_t dir = (uint16_t)(d[0] | d[1] << 8); uint32_t largo = n - 2;
    if (dir + largo > 0x10000u) largo = 0x10000u - dir;
    for (uint32_t i = 0; i < largo; i++) m->ram[(uint16_t)(dir + i)] = d[2 + i];
    uint16_t fin = (uint16_t)(dir + largo);
    if (dir == 0x0801) {
        m->ram[0x2D] = m->ram[0x2F] = m->ram[0x31] = (uint8_t)fin; m->ram[0x2E] = m->ram[0x30] = m->ram[0x32] = (uint8_t)(fin >> 8);
        teclea(m, "RUN\r");
    } else { char t[16] = "SYS "; pon_numero(t + 4, dir); teclea(m, t); teclea(m, "\r"); }
    m->ram[0xAE] = (uint8_t)fin; m->ram[0xAF] = (uint8_t)(fin >> 8);
}
static void arranca_carga(struct c64 *m)                                /* con el BASIC ya esperando: lo que toque segun el archivo */
{
    if (m->tipo == C64_PRG) pon_programa(m, m->img, m->img_tam);
    else if (m->tipo == C64_T64) {
        const uint8_t *d = m->img; uint32_t n = m->img_tam;
        int usadas = d[0x24] | d[0x25] << 8; if (!usadas) usadas = 1;
        for (int e = 0; e < usadas && e < 64; e++) {
            const uint8_t *en = d + 0x40 + e * 32;
            if (0x40u + (uint32_t)e * 32u + 32u > n || !en[0]) continue;
            uint16_t ini = (uint16_t)(en[2] | en[3] << 8), fin = (uint16_t)(en[4] | en[5] << 8);
            uint32_t off = (uint32_t)en[8] | (uint32_t)en[9] << 8 | (uint32_t)en[10] << 16 | (uint32_t)en[11] << 24;
            uint32_t largo = fin > ini ? (uint32_t)(fin - ini) : 0;
            if (off >= n) continue;
            if (!largo || off + largo > n) largo = n - off;                /* (hay .t64 con el final mal puesto) */
            if (largo > 65536) largo = 65536;
            g_tmp[0] = (uint8_t)ini; g_tmp[1] = (uint8_t)(ini >> 8); cp(g_tmp + 2, d + off, largo);
            pon_programa(m, g_tmp, largo + 2);
            break;
        }
    } else if (m->tipo == C64_D64) teclea(m, "LOAD\"*\",8,1\rRUN\r");
}
/* la orden LOAD del KERNAL ($F4A5) con la unidad 8: se atiende aqui, del .d64 */
static int trampa_load(struct c64 *m)
{
    if (m->tipo != C64_D64 || !m->img || m->ram[0xBA] != 8 || !(cfg(m) & 2)) return 0;
    uint8_t nombre[17]; int largo = m->ram[0xB7]; if (largo > 16) largo = 16;
    uint16_t pn = (uint16_t)(m->ram[0xBB] | m->ram[0xBC] << 8);
    for (int i = 0; i < largo; i++) nombre[i] = c64_lee(m, (uint16_t)(pn + i));
    uint32_t n = 0; const uint8_t *d = 0; uint16_t dir;
    if (largo == 1 && nombre[0] == '$') { n = directorio(m->img, m->img_tam, g_tmp + 2, 65536); if (n) { g_tmp[0] = 0x01; g_tmp[1] = 0x08; d = g_tmp; n += 2; } }
    else d = c64_d64_busca(m->img, m->img_tam, nombre, largo, g_tmp, sizeof g_tmp, &n);
    uint8_t lo = m->cpu.s, a1, a2;
    if (!d || n < 2) { m->cpu.a = 4; m->cpu.p |= C6_C; }               /* FILE NOT FOUND */
    else {
        dir = (m->ram[0xB9] == 0 && !(largo == 1 && nombre[0] == '$')) ? (uint16_t)(m->cpu.x | m->cpu.y << 8) : (uint16_t)(d[0] | d[1] << 8);
        if (largo == 1 && nombre[0] == '$') dir = (uint16_t)(m->cpu.x | m->cpu.y << 8);
        for (uint32_t i = 2; i < n; i++) m->ram[(uint16_t)(dir + i - 2)] = d[i];
        uint16_t fin = (uint16_t)(dir + n - 2);
        m->cpu.x = (uint8_t)fin; m->cpu.y = (uint8_t)(fin >> 8); m->ram[0xAE] = (uint8_t)fin; m->ram[0xAF] = (uint8_t)(fin >> 8);
        m->ram[0x90] = 0x40; m->cpu.p &= (uint8_t)~C6_C; m->cpu.a = 0;
    }
    /* RTS */
    lo++; a1 = m->ram[0x100 + lo]; lo++; a2 = m->ram[0x100 + lo]; m->cpu.s = lo;
    m->cpu.pc = (uint16_t)((a1 | a2 << 8) + 1);
    return 1;
}
static void carga_crt(struct c64 *m, const uint8_t *d, uint32_t n)
{
    uint32_t cab = (uint32_t)d[0x10] << 24 | (uint32_t)d[0x11] << 16 | (uint32_t)d[0x12] << 8 | d[0x13];
    m->crt_tipo = d[0x16] << 8 | d[0x17]; m->exrom = d[0x18] ? 1 : 0; m->game = d[0x19] ? 1 : 0;
    int k = 0; for (int i = 0; i < 32 && d[0x20 + i] && k < (int)sizeof m->titulo - 1; i++) { uint8_t ch = d[0x20 + i]; m->titulo[k++] = (char)(ch >= 0x20 && ch < 0x7F ? ch : ' '); }
    m->titulo[k] = 0;
    uint32_t p = cab < 0x40 ? 0x40 : cab;
    while (p + 16 <= n && d[p] == 'C' && d[p + 1] == 'H' && d[p + 2] == 'I' && d[p + 3] == 'P') {
        uint32_t lp = (uint32_t)d[p + 4] << 24 | (uint32_t)d[p + 5] << 16 | (uint32_t)d[p + 6] << 8 | d[p + 7];
        int banco = (d[p + 10] << 8 | d[p + 11]) & 63; uint16_t dir = (uint16_t)(d[p + 12] << 8 | d[p + 13]); uint32_t t = (uint32_t)(d[p + 14] << 8 | d[p + 15]);
        if (p + 16 + t > n || lp < 16) break;
        if (dir == 0x8000) { m->crt_l[banco] = d + p + 16; if (t > 0x2000) m->crt_h[banco] = d + p + 16 + 0x2000; }
        else if (dir == 0xA000 || dir == 0xE000) m->crt_h[banco] = d + p + 16;
        p += lp;
    }
}
int c64_carga(struct c64 *m, uint8_t *rom, uint32_t tam, const uint8_t *kernal, const uint8_t *basic, const uint8_t *chargen, const char *ruta)
{
    int tipo = c64_tipo_de(rom, tam, ruta);
    if (!tipo) return -1;
    if (!kernal) return -2;                                              /* (sin BASIC ni caracteres arrancan los cartuchos que no los usan) */
    int frec = m->frec_salida;
    cero(m, (uint32_t)sizeof *m);
    m->frec_salida = frec;
    m->kernal = kernal; m->basic = basic; m->chargen = chargen;
    m->img = rom; m->img_tam = tam; m->tipo = tipo; m->exrom = m->game = 1;
    if (tipo == C64_CRT) carga_crt(m, rom, tam);
    if (!m->titulo[0]) {                                                 /* el nombre del archivo, sin la carpeta ni la extension */
        const char *b = ruta ? ruta : ""; for (const char *q = b; *q; q++) if (*q == '/') b = q + 1;
        int k = 0; while (b[k] && b[k] != '.' && k < (int)sizeof m->titulo - 1) { m->titulo[k] = b[k]; k++; } m->titulo[k] = 0;
    }
    c64_reinicia(m);
    return 0;
}
void c64_reinicia(struct c64 *m)
{
    uint8_t ex = m->exrom, ga = m->game;
    cero(&m->cpu, sizeof m->cpu);
    cero(m->ram, sizeof m->ram); for (uint32_t i = 0; i < sizeof m->ram; i += 128) for (int k = 64; k < 128; k++) m->ram[i + k] = 0xFF;   /* el patron de la RAM al encender */
    cero(m->color, sizeof m->color); cero(m->vic, sizeof m->vic); cero(m->cia, sizeof m->cia);
    for (int i = 0; i < 2; i++) { m->cia[i].ta = m->cia[i].tb = m->cia[i].ta_l = m->cia[i].tb_l = 0xFFFF; m->cia[i].tod[3] = 1; }
    c64_sid_reinicia(&m->sid);
    m->puerto = 0; m->ddr = 0; m->raster = 0; m->vc = m->vcbase = 0; m->rc = 0; m->muestra = 0; m->borde_v = 1; m->irq_vic = 0;
    cero(m->spr_act, 8);
    m->teclea_pos = m->teclea_n = 0; m->listo = 0; m->crt_banco = 0;
    if (m->crt_tipo == 19) ex = 0;
    m->exrom = ex; m->game = ga;
    m->cpu.ctx = m; m->cpu.lee = cpu_lee; m->cpu.esc = cpu_esc; m->cpu.decimal = 1;
    c6502_reinicia(&m->cpu);
    m->n = 0;
}

/* ---------------------------------------------------------------- un cuadro */
static void corre(struct c64 *m, int ciclos)
{
    m->credito += ciclos;
    while (m->credito > 0) {
        if (m->cpu.pc == 0xF4A5 && trampa_load(m)) { m->credito -= 30; continue; }
        m->cpu.irq = m->irq_vic || (m->cia[0].icr & 0x80);
        if (m->deco_traza) m->deco_traza(m->deco_ctx, m->cpu.pc);          /* SOMA_791 */
        int c = c6502_paso(&m->cpu);
        if (c <= 0) c = 2;
        m->credito -= c;
        cia_tic(&m->cia[0], (uint32_t)c);
        int nmi_ant = (m->cia[1].icr & 0x80) != 0;
        cia_tic(&m->cia[1], (uint32_t)c);
        if (!nmi_ant && (m->cia[1].icr & 0x80)) m->cpu.nmi_pend = 1;      /* la NMI va por flanco */
    }
}
static void sonido(struct c64 *m)
{
    if (m->frec_salida <= 0) return;
    uint32_t per = (uint32_t)(((uint64_t)C64_RELOJ << 16) / (uint32_t)m->frec_salida);
    m->sid.frac += (uint32_t)C64_CICLOS << 16;
    while (m->sid.frac >= per) {
        m->sid.frac -= per;
        int16_t s = c64_sid_muestra(&m->sid, per >> 16);
        int32_t x = s, y = x - m->hp_x + (int32_t)((int64_t)m->hp_y * 1015 / 1024); m->hp_x = x; m->hp_y = y;   /* sin la continua */
        if (y > 32767) y = 32767;
        if (y < -32768) y = -32768;
        if (m->n + 2 <= (int)(sizeof m->buf / sizeof m->buf[0])) { m->buf[m->n++] = (int16_t)y; m->buf[m->n++] = (int16_t)y; }
    }
}
void c64_cuadro(struct c64 *m)
{
    /* el mando 1 al puerto que lee el juego: el 2 casi siempre ($DC00); el 1 si el juego nunca mira el 2 y si $DC01 (Gridrunner y
     * otros de los primeros) */
    if (m->lee_dc01 > 0 && m->lee_dc00 == 0) { if (m->prefiere_p1 < 50) m->prefiere_p1++; }
    else if (m->lee_dc00 > 0 && m->prefiere_p1 > 0) m->prefiere_p1--;
    m->ult_dc00 = m->lee_dc00; m->ult_dc01 = m->lee_dc01; m->lee_dc00 = m->lee_dc01 = 0;
    int p1 = m->prefiere_p1 > 25;
    m->joy[0] = p1 ? m->pad[1] : m->pad[0]; m->joy[1] = p1 ? m->pad[0] : m->pad[1];
    if (m->restore && !m->restore_ant) m->cpu.nmi_pend = 1;               /* RESTORE */
    m->restore_ant = m->restore;
    for (m->raster = 0; m->raster < C64_LINEAS; m->raster++) {
        corre(m, 13);                                                    /* el principio de la linea, antes de que el VIC lea */
        c64_vic_linea(m);
        int robo = c64_vic_robo(m);
        if (robo) { cia_tic(&m->cia[0], (uint32_t)robo); cia_tic(&m->cia[1], (uint32_t)robo); }   /* la CPU parada, el resto no */
        corre(m, C64_CICLOS - 13 - robo);
        c64_vic_fin_linea(m);
        sonido(m);
    }
    m->raster = 0;
    m->cuadros++;
    /* el BASIC espera una tecla: lo que haya que teclear (de 10 en 10, lo que cabe en su bufer) */
    if (ocioso(m)) { if (m->listo < 1000) m->listo++; } else if (m->listo < 50) m->listo = 0;
    if (m->listo == 3 && !m->run_tras_load && m->tipo != C64_CRT) { m->run_tras_load = 1; arranca_carga(m); }
    if (m->listo >= 3 && m->teclea_pos < m->teclea_n && m->ram[0xC6] == 0 && ocioso(m)) {
        int k = 0;
        while (k < 10 && m->teclea_pos < m->teclea_n) m->ram[0x277 + k++] = (uint8_t)m->teclea[m->teclea_pos++];
        m->ram[0xC6] = (uint8_t)k;
    }
}
void c64_pon_salida(struct c64 *m, int frec) { m->frec_salida = frec; m->n = 0; m->sid.frac = 0; }
int c64_saca(struct c64 *m, int16_t *o, int max)
{
    int k = m->n / 2; if (k > max) k = max;
    for (int i = 0; i < k * 2; i++) o[i] = m->buf[i];
    int resto = m->n - k * 2;
    for (int i = 0; i < resto; i++) m->buf[i] = m->buf[k * 2 + i];
    m->n = resto;
    return k;
}

/* ---------------------------------------------------------------- partidas guardadas */
#define EST_HASTA ((uint32_t)offsetof(struct c64, kernal))
uint32_t c64_estado_tam(void) { return 8 + EST_HASTA; }
uint32_t c64_estado_guarda(const struct c64 *m, uint8_t *b, uint32_t cap)
{
    uint32_t t = c64_estado_tam();
    if (cap < t) return 0;
    uint32_t mg = EST_MAGIA; cp(b, &mg, 4); cp(b + 4, &t, 4); cp(b + 8, m, EST_HASTA);
    return t;
}
int c64_estado_carga(struct c64 *m, const uint8_t *b, uint32_t n)
{
    uint32_t mg, t;
    if (n < 8) return -1;
    cp(&mg, b, 4); cp(&t, b + 4, 4);
    if (mg != EST_MAGIA || t != c64_estado_tam() || n < t) return -1;
    int frec = m->frec_salida; uint8_t tec[8]; uint8_t joy[2] = { m->joy[0], m->joy[1] }; cp(tec, m->teclado, 8);
    int tipo = m->tipo, crt = m->crt_tipo;
    cp(m, b + 8, EST_HASTA);
    if (m->tipo != tipo || m->crt_tipo != crt) { m->tipo = tipo; m->crt_tipo = crt; }
    m->cpu.ctx = m; m->cpu.lee = cpu_lee; m->cpu.esc = cpu_esc;
    m->frec_salida = frec; m->n = 0; cp(m->teclado, tec, 8); m->joy[0] = joy[0]; m->joy[1] = joy[1];
    if (m->raster < 0 || m->raster >= C64_LINEAS) m->raster = 0;
    m->vc &= 0x3FF; m->vcbase &= 0x3FF; m->rc &= 7; m->crt_banco &= 63;
    if (m->teclea_pos < 0 || m->teclea_pos > (int)sizeof m->teclea) m->teclea_pos = 0;
    if (m->teclea_n < 0 || m->teclea_n > (int)sizeof m->teclea) m->teclea_n = 0;
    for (int i = 0; i < 8; i++) { if (m->spr_fila[i] > 20) m->spr_fila[i] = 0; }
    for (int i = 0; i < 3; i++) { m->sid.v[i].acc &= 0xFFFFFF; m->sid.v[i].ruido &= 0x7FFFFF; if (m->sid.v[i].est > 2) m->sid.v[i].est = 2; }
    return 0;
}
