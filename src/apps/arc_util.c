/* SOMA_461_FORMATOS: ver arc_util.h */
#include "arc_util.h"
#include "tlscrypto.h"

/* ================================================================ CRC-64 (ECMA-182, reflejado: el de xz) */
static uint64_t c64[256];
static volatile int c64_ok;
uint64_t arc_crc64(uint64_t crc, const void *p, uint32_t n)
{
    if (!c64_ok) {
        for (uint32_t i = 0; i < 256; i++) { uint64_t c = i; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xC96C5795D7870F42ull & (0ull - (c & 1u))); c64[i] = c; }
        c64_ok = 1;
    }
    const uint8_t *b = (const uint8_t *)p;
    crc = ~crc;
    while (n--) crc = c64[(crc ^ *b++) & 0xFFu] ^ (crc >> 8);
    return ~crc;
}

/* ================================================================ XXH64 (semilla 0) */
#define P1 11400714785074694791ull
#define P2 14029467366897019727ull
#define P3 1609587929392839161ull
#define P4 9650029242287828579ull
#define P5 2870177450012600261ull
static uint64_t rotl(uint64_t x, int r) { return (x << r) | (x >> (64 - r)); }
static uint64_t ld64(const uint8_t *p) { uint64_t v = 0; for (int i = 7; i >= 0; i--) v = (v << 8) | p[i]; return v; }
static uint32_t ld32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static uint64_t ronda(uint64_t acc, uint64_t in) { acc += in * P2; acc = rotl(acc, 31); return acc * P1; }
static uint64_t mezcla(uint64_t acc, uint64_t v) { v = ronda(0, v); acc ^= v; return acc * P1 + P4; }
void arc_xxh64_ini(struct arc_xxh64 *x)
{
    x->v[0] = P1 + P2; x->v[1] = P2; x->v[2] = 0; x->v[3] = 0ull - P1; x->total = 0; x->memn = 0;
}
void arc_xxh64_pon(struct arc_xxh64 *x, const void *pv, uint32_t n)
{
    const uint8_t *p = (const uint8_t *)pv;
    x->total += n;
    if (x->memn + n < 32) { for (uint32_t i = 0; i < n; i++) x->mem[x->memn++] = p[i]; return; }
    if (x->memn) {
        uint32_t k = 32 - x->memn;
        for (uint32_t i = 0; i < k; i++) x->mem[x->memn + i] = p[i];
        for (int j = 0; j < 4; j++) x->v[j] = ronda(x->v[j], ld64(x->mem + 8 * j));
        p += k; n -= k; x->memn = 0;
    }
    while (n >= 32) { for (int j = 0; j < 4; j++) x->v[j] = ronda(x->v[j], ld64(p + 8 * j)); p += 32; n -= 32; }
    for (uint32_t i = 0; i < n; i++) x->mem[i] = p[i];
    x->memn = n;
}
uint64_t arc_xxh64_fin(const struct arc_xxh64 *x)
{
    uint64_t h;
    if (x->total >= 32) {
        h = rotl(x->v[0], 1) + rotl(x->v[1], 7) + rotl(x->v[2], 12) + rotl(x->v[3], 18);
        for (int j = 0; j < 4; j++) h = mezcla(h, x->v[j]);
    } else h = x->v[2] + P5;
    h += x->total;
    const uint8_t *p = x->mem; uint32_t n = x->memn;
    while (n >= 8) { h ^= ronda(0, ld64(p)); h = rotl(h, 27) * P1 + P4; p += 8; n -= 8; }
    if (n >= 4) { h ^= (uint64_t)ld32(p) * P1; h = rotl(h, 23) * P2 + P3; p += 4; n -= 4; }
    while (n) { h ^= (*p) * P5; h = rotl(h, 11) * P1; p++; n--; }
    h ^= h >> 33; h *= P2; h ^= h >> 29; h *= P3; h ^= h >> 32;
    return h;
}

/* ================================================================ AES: descifrar (un bloque) */
static uint8_t inv_s[256];
static volatile int inv_ok;
static uint8_t xt(uint8_t a) { return (uint8_t)((a << 1) ^ ((a & 0x80) ? 0x1B : 0)); }
static uint8_t mul(uint8_t a, uint8_t b) { uint8_t r = 0; while (b) { if (b & 1) r ^= a; a = xt(a); b >>= 1; } return r; }
void arc_aes_descifra(const struct arc_aes *a, const uint8_t in[16], uint8_t out[16])
{
    if (!inv_ok) {
        /* la caja S se saca cifrando: S(x) es el primer byte de SubBytes; mas sencillo: la del cifrado via arc_aes_caja */
        for (int i = 0; i < 256; i++) inv_s[arc_aes_caja((uint8_t)i)] = (uint8_t)i;
        inv_ok = 1;
    }
    uint8_t s[16], t[16];
    const uint8_t *rk = a->rk;
    for (int i = 0; i < 16; i++) s[i] = (uint8_t)(in[i] ^ rk[16 * a->nr + i]);
    for (int r = (int)a->nr - 1; r >= 0; r--) {
        for (int c = 0; c < 4; c++) for (int f = 0; f < 4; f++) t[c * 4 + f] = inv_s[s[((c - f + 4) & 3) * 4 + f]];   /* InvShiftRows + InvSubBytes */
        for (int i = 0; i < 16; i++) t[i] ^= rk[16 * r + i];
        if (r == 0) { for (int i = 0; i < 16; i++) out[i] = t[i]; return; }
        for (int c = 0; c < 4; c++) {
            uint8_t a0 = t[c * 4], a1 = t[c * 4 + 1], a2 = t[c * 4 + 2], a3 = t[c * 4 + 3];
            s[c * 4 + 0] = (uint8_t)(mul(a0, 14) ^ mul(a1, 11) ^ mul(a2, 13) ^ mul(a3, 9));
            s[c * 4 + 1] = (uint8_t)(mul(a0, 9) ^ mul(a1, 14) ^ mul(a2, 11) ^ mul(a3, 13));
            s[c * 4 + 2] = (uint8_t)(mul(a0, 13) ^ mul(a1, 9) ^ mul(a2, 14) ^ mul(a3, 11));
            s[c * 4 + 3] = (uint8_t)(mul(a0, 11) ^ mul(a1, 13) ^ mul(a2, 9) ^ mul(a3, 14));
        }
    }
}

/* ================================================================ UTF-16LE */
uint32_t arc_utf8_a_utf16le(const char *s, uint8_t *out, uint32_t cap)
{
    const uint8_t *p = (const uint8_t *)s; uint32_t o = 0;
    while (*p) {
        uint32_t u = *p++;
        if (u >= 0xF0 && p[0] && p[1] && p[2]) { u = ((u & 7) << 18) | ((uint32_t)(p[0] & 63) << 12) | ((uint32_t)(p[1] & 63) << 6) | (p[2] & 63); p += 3; }
        else if (u >= 0xE0 && p[0] && p[1]) { u = ((u & 15) << 12) | ((uint32_t)(p[0] & 63) << 6) | (p[1] & 63); p += 2; }
        else if (u >= 0xC0 && p[0]) { u = ((u & 31) << 6) | (p[0] & 63); p += 1; }
        if (u >= 0x10000) {
            u -= 0x10000;
            uint32_t a = 0xD800 + (u >> 10), b = 0xDC00 + (u & 0x3FF);
            if (o + 4 > cap) break;
            out[o++] = (uint8_t)a; out[o++] = (uint8_t)(a >> 8); out[o++] = (uint8_t)b; out[o++] = (uint8_t)(b >> 8);
        } else { if (o + 2 > cap) break; out[o++] = (uint8_t)u; out[o++] = (uint8_t)(u >> 8); }
    }
    return o;
}
uint32_t arc_utf16le_a_utf8(const uint8_t *s, uint32_t nunid, char *out, uint32_t cap)
{
    uint32_t o = 0;
    for (uint32_t i = 0; i < nunid; i++) {
        uint32_t u = (uint32_t)s[2 * i] | ((uint32_t)s[2 * i + 1] << 8);
        if (u >= 0xD800 && u < 0xDC00 && i + 1 < nunid) {
            uint32_t v = (uint32_t)s[2 * i + 2] | ((uint32_t)s[2 * i + 3] << 8);
            if (v >= 0xDC00 && v < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00); i++; }
            else u = 0xFFFD;
        } else if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
        uint8_t b[4]; uint32_t k;
        if (u < 0x80) { b[0] = (uint8_t)u; k = 1; }
        else if (u < 0x800) { b[0] = (uint8_t)(0xC0 | (u >> 6)); b[1] = (uint8_t)(0x80 | (u & 63)); k = 2; }
        else if (u < 0x10000) { b[0] = (uint8_t)(0xE0 | (u >> 12)); b[1] = (uint8_t)(0x80 | ((u >> 6) & 63)); b[2] = (uint8_t)(0x80 | (u & 63)); k = 3; }
        else { b[0] = (uint8_t)(0xF0 | (u >> 18)); b[1] = (uint8_t)(0x80 | ((u >> 12) & 63)); b[2] = (uint8_t)(0x80 | ((u >> 6) & 63)); b[3] = (uint8_t)(0x80 | (u & 63)); k = 4; }
        if (o + k + 1 > cap) break;
        for (uint32_t j = 0; j < k; j++) out[o++] = (char)b[j];
    }
    if (cap) out[o] = 0;
    return o;
}

/* ================================================================ 7zAES: la clave */
int arc_7zaes_clave(const char *clave_utf8, const uint8_t *sal, uint32_t nsal, uint32_t ciclos, uint8_t out[32])
{
    uint8_t pw[512];
    uint32_t np = arc_utf8_a_utf16le(clave_utf8, pw, sizeof pw);
    if (nsal > 16) return -1;
    if (ciclos == 0x3F) {
        uint32_t k = 0;
        for (uint32_t i = 0; i < nsal && k < 32; i++) out[k++] = sal[i];
        for (uint32_t i = 0; i < np && k < 32; i++) out[k++] = pw[i];
        while (k < 32) out[k++] = 0;
        return 0;
    }
    if (ciclos > 24) return -1;                         /* 7-Zip usa 19; mas de 2^24 vueltas seria un ataque de tiempo */
    struct sha256_ctx c; sha256_init(&c);
    uint8_t cont[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    uint64_t vueltas = 1ull << ciclos;
    for (uint64_t r = 0; r < vueltas; r++) {
        sha256_update(&c, sal, nsal); sha256_update(&c, pw, np); sha256_update(&c, cont, 8);
        for (int i = 0; i < 8; i++) if (++cont[i]) break;
    }
    sha256_final(&c, out);
    for (uint32_t i = 0; i < sizeof pw; i++) ((volatile uint8_t *)pw)[i] = 0;
    return 0;
}

/* ================================================================ filtros (los de xz y 7-Zip: liblzma/simple) */
void arc_filtro_ini(struct arc_filtro *f, int tipo, uint32_t inicio, uint32_t dist)
{
    uint8_t *z = (uint8_t *)f; for (uint32_t i = 0; i < sizeof *f; i++) z[i] = 0;
    f->tipo = tipo; f->pos = inicio; f->prev_pos = (uint32_t)-5; f->dist = dist ? dist : 1;
}
static int msb86(uint8_t b) { return b == 0 || b == 0xFF; }
static uint32_t x86(struct arc_filtro *f, uint8_t *buf, uint32_t size)
{
    static const uint8_t PERMITIDO[8] = { 1, 1, 1, 0, 1, 0, 0, 0 };
    static const uint32_t BITN[8] = { 0, 1, 2, 2, 3, 3, 3, 3 };
    uint32_t prev_mask = f->prev_mask, prev_pos = f->prev_pos, now = f->pos;
    if (size < 5) return 0;
    if (now - prev_pos > 5) prev_pos = now - 5;
    uint32_t limit = size - 5, i = 0;
    while (i <= limit) {
        uint8_t b = buf[i];
        if (b != 0xE8 && b != 0xE9) { i++; continue; }
        uint32_t off = now + i - prev_pos;
        prev_pos = now + i;
        if (off > 5) prev_mask = 0;
        else for (uint32_t k = 0; k < off; k++) { prev_mask &= 0x77; prev_mask <<= 1; }
        b = buf[i + 4];
        if (msb86(b) && PERMITIDO[(prev_mask >> 1) & 7] && (prev_mask >> 1) < 0x10) {
            uint32_t src = ((uint32_t)b << 24) | ((uint32_t)buf[i + 3] << 16) | ((uint32_t)buf[i + 2] << 8) | buf[i + 1], dest;
            for (;;) {
                dest = src - (now + i + 5);
                if (prev_mask == 0) break;
                uint32_t k = BITN[prev_mask >> 1];
                b = (uint8_t)(dest >> (24 - k * 8));
                if (!msb86(b)) break;
                src = dest ^ ((1u << (32 - k * 8)) - 1);
            }
            buf[i + 4] = (uint8_t)(~(((dest >> 24) & 1) - 1));
            buf[i + 3] = (uint8_t)(dest >> 16); buf[i + 2] = (uint8_t)(dest >> 8); buf[i + 1] = (uint8_t)dest;
            i += 5; prev_mask = 0;
        } else {
            i++; prev_mask |= 1;
            if (msb86(b)) prev_mask |= 0x10;
        }
    }
    f->prev_mask = prev_mask; f->prev_pos = prev_pos;
    return i;
}
static uint32_t arm(uint32_t now, uint8_t *b, uint32_t size)
{
    uint32_t i;
    for (i = 0; i + 4 <= size; i += 4) {
        if (b[i + 3] != 0xEB) continue;
        uint32_t src = (((uint32_t)b[i + 2] << 16) | ((uint32_t)b[i + 1] << 8) | b[i]) << 2;
        uint32_t dest = (src - (now + i + 8)) >> 2;
        b[i + 2] = (uint8_t)(dest >> 16); b[i + 1] = (uint8_t)(dest >> 8); b[i] = (uint8_t)dest;
    }
    return i;
}
static uint32_t armt(uint32_t now, uint8_t *b, uint32_t size)
{
    uint32_t i;
    for (i = 0; i + 4 <= size; i += 2) {
        if ((b[i + 1] & 0xF8) != 0xF0 || (b[i + 3] & 0xF8) != 0xF8) continue;
        uint32_t src = ((((uint32_t)b[i + 1] & 7) << 19) | ((uint32_t)b[i] << 11) | (((uint32_t)b[i + 3] & 7) << 8) | b[i + 2]) << 1;
        uint32_t dest = (src - (now + i + 4)) >> 1;
        b[i + 1] = (uint8_t)(0xF0 | ((dest >> 19) & 7)); b[i] = (uint8_t)(dest >> 11); b[i + 3] = (uint8_t)(0xF8 | ((dest >> 8) & 7)); b[i + 2] = (uint8_t)dest;
        i += 2;
    }
    return i;
}
static uint32_t ppc(uint32_t now, uint8_t *b, uint32_t size)
{
    uint32_t i;
    for (i = 0; i + 4 <= size; i += 4) {
        if ((b[i] >> 2) != 0x12 || (b[i + 3] & 3) != 1) continue;
        uint32_t src = (((uint32_t)b[i] & 3) << 24) | ((uint32_t)b[i + 1] << 16) | ((uint32_t)b[i + 2] << 8) | ((uint32_t)b[i + 3] & ~3u);
        uint32_t dest = src - (now + i);
        b[i] = (uint8_t)(0x48 | ((dest >> 24) & 3)); b[i + 1] = (uint8_t)(dest >> 16); b[i + 2] = (uint8_t)(dest >> 8); b[i + 3] = (uint8_t)((b[i + 3] & 3) | (dest & ~3u));
    }
    return i;
}
static uint32_t sparc(uint32_t now, uint8_t *b, uint32_t size)
{
    uint32_t i;
    for (i = 0; i + 4 <= size; i += 4) {
        if (!((b[i] == 0x40 && (b[i + 1] & 0xC0) == 0) || (b[i] == 0x7F && (b[i + 1] & 0xC0) == 0xC0))) continue;
        uint32_t src = (((uint32_t)b[i] << 24) | ((uint32_t)b[i + 1] << 16) | ((uint32_t)b[i + 2] << 8) | b[i + 3]) << 2;
        uint32_t dest = (src - (now + i)) >> 2;
        dest = (((0u - ((dest >> 22) & 1)) << 22) & 0x3FFFFFFFu) | (dest & 0x3FFFFFu) | 0x40000000u;
        b[i] = (uint8_t)(dest >> 24); b[i + 1] = (uint8_t)(dest >> 16); b[i + 2] = (uint8_t)(dest >> 8); b[i + 3] = (uint8_t)dest;
    }
    return i;
}
uint32_t arc_filtro_aplica(struct arc_filtro *f, uint8_t *b, uint32_t n)
{
    uint32_t k;
    switch (f->tipo) {
    case ARC_F_X86: k = x86(f, b, n); break;
    case ARC_F_ARM: k = arm(f->pos, b, n); break;
    case ARC_F_ARMT: k = armt(f->pos, b, n); break;
    case ARC_F_PPC: k = ppc(f->pos, b, n); break;
    case ARC_F_SPARC: k = sparc(f->pos, b, n); break;
    case ARC_F_DELTA:
        for (uint32_t i = 0; i < n; i++) { b[i] = (uint8_t)(b[i] + f->hist[(uint8_t)(f->dist + f->dpos)]); f->hist[f->dpos--] = b[i]; }
        k = n; break;
    default: k = n; break;
    }
    f->pos += k;
    return k;
}

/* ================================================================ SOMA_462_RAR: los filtros de RAR (sobre un bloque entero) */
static uint32_t g32(const uint8_t *p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void p32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint32_t ita_get(const uint8_t *d, uint32_t bp, uint32_t nb)
{
    uint32_t a = bp / 8, bit = bp & 7;
    uint32_t v = (uint32_t)d[a] | ((uint32_t)d[a + 1] << 8) | ((uint32_t)d[a + 2] << 16) | ((uint32_t)d[a + 3] << 24);
    v >>= bit;
    return v & (0xffffffffu >> (32 - nb));
}
static void ita_set(uint8_t *d, uint32_t v, uint32_t bp, uint32_t nb)
{
    uint32_t a = bp / 8, bit = bp & 7, am = 0xffffffffu >> (32 - nb);
    am = ~(am << bit);
    v <<= bit;
    for (uint32_t i = 0; i < 4; i++) { d[a + i] &= (uint8_t)am; d[a + i] |= (uint8_t)v; am = (am >> 8) | 0xff000000u; v >>= 8; }
}
static int iabs(int x) { return x < 0 ? -x : x; }
uint8_t *arc_rarfil(const struct ard_filtro *f, uint8_t *src, uint8_t *dst, uint32_t len, uint64_t fpos, int v5)
{
    uint32_t off = (uint32_t)fpos;
    switch (f->tipo) {
    case ARD_F_E8: case ARD_F_E8E9: {
        const uint32_t fsz = 0x1000000u;
        uint8_t c2 = f->tipo == ARD_F_E8E9 ? 0xe9 : 0xe8;
        if (!v5 && (len > 0x40000u || len < 4)) return src;
        for (uint32_t cp = 0; cp + 4 < len;) {
            uint8_t b = src[cp++];
            if (b == 0xe8 || b == c2) {
                uint32_t o = v5 ? (cp + off) % fsz : cp + off, a = g32(src + cp);
                if (a & 0x80000000u) { if (((a + o) & 0x80000000u) == 0) p32(src + cp, a + fsz); }
                else if (((a - fsz) & 0x80000000u) != 0) p32(src + cp, a - o);
                cp += 4;
            }
        }
        return src;
    }
    case ARD_F_ARM:
        for (uint32_t cp = 0; cp + 3 < len; cp += 4) {
            uint8_t *d = src + cp;
            if (d[3] == 0xeb) {
                uint32_t o = d[0] + (uint32_t)d[1] * 0x100u + (uint32_t)d[2] * 0x10000u;
                o -= (off + cp) / 4;
                d[0] = (uint8_t)o; d[1] = (uint8_t)(o >> 8); d[2] = (uint8_t)(o >> 16);
            }
        }
        return src;
    case ARD_F_DELTA: {
        uint32_t ch = f->r0, sp = 0;
        if (!v5 && (len > 0x20000u || ch > 1024 || ch == 0)) return src;
        if (ch == 0) return src;
        for (uint32_t c = 0; c < ch; c++) {
            uint8_t prev = 0;
            for (uint32_t dp = c; dp < len; dp += ch) dst[dp] = (prev = (uint8_t)(prev - src[sp++]));
        }
        return dst;
    }
    case ARD_F_ITANIUM: {
        static const uint8_t masks[16] = { 4,4,6,6,0,0,7,7,4,4,0,0,4,4,0,0 };
        if (len > 0x40000u || len < 21) return src;
        uint8_t *d = src;
        uint32_t cp = 0, fo = off >> 4;
        while (cp < len - 21) {
            int byte = (d[0] & 0x1f) - 0x10;
            if (byte >= 0) {
                uint8_t cm = masks[byte];
                if (cm != 0)
                    for (uint32_t i = 0; i <= 2; i++)
                        if (cm & (1u << i)) {
                            uint32_t sp = i * 41 + 5;
                            if (ita_get(d, sp + 37, 4) == 5) {
                                uint32_t o = ita_get(d, sp + 13, 20);
                                ita_set(d, (o - fo) & 0xfffff, sp + 13, 20);
                            }
                        }
            }
            d += 16; cp += 16; fo++;
        }
        return src;
    }
    case ARD_F_RGB: {
        uint32_t w = f->r0 - 3, posr = f->r1;
        if (len > 0x20000u || len < 3 || w > len || posr > 2) return src;
        const uint8_t *s = src;
        for (uint32_t c = 0; c < 3; c++) {
            uint32_t prev = 0;
            for (uint32_t i = c; i < len; i += 3) {
                uint32_t pr;
                if (i >= w + 3) {
                    uint32_t up = dst[i - w], ul = dst[i - w - 3];
                    pr = prev + up - ul;
                    int pa = iabs((int)(pr - prev)), pb = iabs((int)(pr - up)), pc = iabs((int)(pr - ul));
                    if (pa <= pb && pa <= pc) pr = prev; else if (pb <= pc) pr = up; else pr = ul;
                } else pr = prev;
                prev = dst[i] = (uint8_t)(pr - *(s++));
            }
        }
        for (uint32_t i = posr, bd = len - 2; i < bd; i += 3) { uint8_t g = dst[i + 1]; dst[i] = (uint8_t)(dst[i] + g); dst[i + 2] = (uint8_t)(dst[i + 2] + g); }
        return dst;
    }
    case ARD_F_AUDIO: {
        uint32_t ch = f->r0;
        if (len > 0x20000u || ch > 128 || ch == 0) return src;
        const uint8_t *s = src;
        for (uint32_t c = 0; c < ch; c++) {
            uint32_t prev = 0, pd = 0, dif[7] = { 0, 0, 0, 0, 0, 0, 0 };
            int d1 = 0, d2 = 0, d3, k1 = 0, k2 = 0, k3 = 0;
            for (uint32_t i = c, bc = 0; i < len; i += ch, bc++) {
                d3 = d2; d2 = (int)pd - d1; d1 = (int)pd;
                uint32_t pr = 8 * prev + (uint32_t)(k1 * d1) + (uint32_t)(k2 * d2) + (uint32_t)(k3 * d3);
                pr = (pr >> 3) & 0xff;
                uint32_t cb = *(s++);
                pr -= cb;
                dst[i] = (uint8_t)pr;
                pd = (uint32_t)(int32_t)(int8_t)(uint8_t)(pr - prev);
                prev = pr & 0xff;
                int d = (int8_t)cb;
                d = (int)((uint32_t)d << 3);
                dif[0] += (uint32_t)iabs(d); dif[1] += (uint32_t)iabs(d - d1); dif[2] += (uint32_t)iabs(d + d1);
                dif[3] += (uint32_t)iabs(d - d2); dif[4] += (uint32_t)iabs(d + d2); dif[5] += (uint32_t)iabs(d - d3); dif[6] += (uint32_t)iabs(d + d3);
                if ((bc & 0x1f) == 0) {
                    uint32_t md = dif[0], nm = 0;
                    dif[0] = 0;
                    for (uint32_t j = 1; j < 7; j++) { if (dif[j] < md) { md = dif[j]; nm = j; } dif[j] = 0; }
                    switch (nm) {
                    case 1: if (k1 >= -16) k1--; break;
                    case 2: if (k1 < 16) k1++; break;
                    case 3: if (k2 >= -16) k2--; break;
                    case 4: if (k2 < 16) k2++; break;
                    case 5: if (k3 >= -16) k3--; break;
                    case 6: if (k3 < 16) k3++; break;
                    }
                }
            }
        }
        return dst;
    }
    default: return 0;
    }
}

/* ================================================================ SOMA_462_RAR: BLAKE2s y BLAKE2sp (la suma de RAR 5) */
static const uint32_t B2IV[8] = { 0x6A09E667u, 0xBB67AE85u, 0x3C6EF372u, 0xA54FF53Au, 0x510E527Fu, 0x9B05688Cu, 0x1F83D9ABu, 0x5BE0CD19u };
static const uint8_t B2SIG[10][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }, { 14, 10, 4, 8, 9, 15, 13, 6, 1, 12, 0, 2, 11, 7, 5, 3 },
    { 11, 8, 12, 0, 5, 2, 15, 13, 10, 14, 3, 6, 7, 1, 9, 4 }, { 7, 9, 3, 1, 13, 12, 11, 14, 2, 6, 5, 10, 4, 0, 15, 8 },
    { 9, 0, 5, 7, 2, 4, 10, 15, 14, 1, 11, 12, 6, 8, 3, 13 }, { 2, 12, 6, 10, 0, 11, 8, 3, 4, 13, 7, 5, 15, 14, 1, 9 },
    { 12, 5, 1, 15, 14, 13, 4, 10, 0, 7, 6, 3, 9, 2, 8, 11 }, { 13, 11, 7, 14, 12, 1, 3, 9, 5, 0, 15, 4, 8, 6, 2, 10 },
    { 6, 15, 14, 9, 11, 3, 0, 8, 12, 2, 13, 7, 1, 4, 10, 5 }, { 10, 2, 8, 4, 7, 6, 1, 5, 15, 11, 9, 14, 3, 12, 13, 0 } };
static uint32_t rotr32(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
static void b2s_comp(struct arc_b2s *s, const uint8_t *blk)
{
    uint32_t m[16], v[16];
    for (int i = 0; i < 16; i++) m[i] = g32(blk + 4 * i);
    for (int i = 0; i < 8; i++) { v[i] = s->h[i]; v[i + 8] = B2IV[i]; }
    v[12] ^= s->t[0]; v[13] ^= s->t[1]; v[14] ^= s->f[0]; v[15] ^= s->f[1];
#define B2G(a, b, c, d, x, y) do { v[a] += v[b] + (x); v[d] = rotr32(v[d] ^ v[a], 16); v[c] += v[d]; v[b] = rotr32(v[b] ^ v[c], 12); \
        v[a] += v[b] + (y); v[d] = rotr32(v[d] ^ v[a], 8); v[c] += v[d]; v[b] = rotr32(v[b] ^ v[c], 7); } while (0)
    for (int r = 0; r < 10; r++) {
        const uint8_t *g = B2SIG[r];
        B2G(0, 4, 8, 12, m[g[0]], m[g[1]]); B2G(1, 5, 9, 13, m[g[2]], m[g[3]]);
        B2G(2, 6, 10, 14, m[g[4]], m[g[5]]); B2G(3, 7, 11, 15, m[g[6]], m[g[7]]);
        B2G(0, 5, 10, 15, m[g[8]], m[g[9]]); B2G(1, 6, 11, 12, m[g[10]], m[g[11]]);
        B2G(2, 7, 8, 13, m[g[12]], m[g[13]]); B2G(3, 4, 9, 14, m[g[14]], m[g[15]]);
    }
#undef B2G
    for (int i = 0; i < 8; i++) s->h[i] ^= v[i] ^ v[i + 8];
}
static void b2s_ini(struct arc_b2s *s, uint32_t nodo, uint32_t prof, int ultimo)
{
    for (int i = 0; i < 8; i++) s->h[i] = B2IV[i];
    s->h[0] ^= 32u | (8u << 16) | (2u << 24);                  /* 32 bytes, sin clave, abanico 8, profundidad 2 */
    s->h[2] ^= nodo;
    s->h[3] ^= (prof << 16) | (32u << 24);
    s->t[0] = s->t[1] = s->f[0] = s->f[1] = 0; s->n = 0; s->ultimo = ultimo;
}
static void b2s_cuenta(struct arc_b2s *s, uint32_t k) { s->t[0] += k; if (s->t[0] < k) s->t[1]++; }
static void b2s_pon(struct arc_b2s *s, const uint8_t *p, uint32_t n)
{
    if (!n) return;
    uint32_t libre = 64 - s->n;
    if (n > libre) {
        for (uint32_t i = 0; i < libre; i++) s->buf[s->n + i] = p[i];
        s->n = 0; b2s_cuenta(s, 64); b2s_comp(s, s->buf);
        p += libre; n -= libre;
        while (n > 64) { b2s_cuenta(s, 64); b2s_comp(s, p); p += 64; n -= 64; }
    }
    for (uint32_t i = 0; i < n; i++) s->buf[s->n + i] = p[i];
    s->n += n;
}
static void b2s_fin(struct arc_b2s *s, uint8_t out[32])
{
    b2s_cuenta(s, s->n);
    s->f[0] = 0xFFFFFFFFu;
    if (s->ultimo) s->f[1] = 0xFFFFFFFFu;
    for (uint32_t i = s->n; i < 64; i++) s->buf[i] = 0;
    b2s_comp(s, s->buf);
    for (int i = 0; i < 8; i++) p32(out + 4 * i, s->h[i]);
}
void arc_b2sp_ini(struct arc_b2sp *b)
{
    for (uint32_t i = 0; i < 8; i++) b2s_ini(&b->s[i], i, 0, i == 7);
    b2s_ini(&b->r, 0, 1, 1);
    b->n = 0;
}
void arc_b2sp_pon(struct arc_b2sp *b, const void *pp, uint32_t n)
{
    const uint8_t *p = (const uint8_t *)pp;
    uint32_t izq = b->n, lleno = 512 - izq;
    if (izq && n >= lleno) {
        for (uint32_t i = 0; i < lleno; i++) b->buf[izq + i] = p[i];
        for (uint32_t i = 0; i < 8; i++) b2s_pon(&b->s[i], b->buf + i * 64, 64);
        p += lleno; n -= lleno; izq = 0;
    }
    for (uint32_t i = 0; i < 8; i++) {
        uint32_t k = n; const uint8_t *q = p + i * 64;
        while (k >= 512) { b2s_pon(&b->s[i], q, 64); q += 512; k -= 512; }
    }
    p += n - n % 512; n %= 512;
    for (uint32_t i = 0; i < n; i++) b->buf[izq + i] = p[i];
    b->n = izq + n;
}
void arc_b2sp_fin(struct arc_b2sp *b, uint8_t out[32])
{
    uint8_t h[8][32];
    for (uint32_t i = 0; i < 8; i++) {
        if (b->n > i * 64) { uint32_t k = b->n - i * 64; if (k > 64) k = 64; b2s_pon(&b->s[i], b->buf + i * 64, k); }
        b2s_fin(&b->s[i], h[i]);
    }
    for (uint32_t i = 0; i < 8; i++) b2s_pon(&b->r, h[i], 32);
    b2s_fin(&b->r, out);
}

/* ================================================================ SOMA_462_RAR: las claves de RAR */
/* RAR 5: PBKDF2-HMAC-SHA256 (2^lg2 vueltas) y, siguiendo, 16 y 32 vueltas mas: la clave AES, la de las sumas y la comprobacion */
int arc_rar5_clave(const char *clave, const uint8_t sal[16], uint32_t lg2, uint8_t key[32], uint8_t hashkey[32], uint8_t check[8])
{
    if (lg2 > 24) return -1;
    uint32_t pl = 0; while (clave[pl]) pl++;
    uint8_t sd[20], u[32], f[32];
    for (int i = 0; i < 16; i++) sd[i] = sal[i];
    sd[16] = 0; sd[17] = 0; sd[18] = 0; sd[19] = 1;
    hmac_sha256((const uint8_t *)clave, pl, sd, 20, u);
    for (int i = 0; i < 32; i++) f[i] = u[i];
    uint32_t cuantas[3] = { (1u << lg2) - 1, 16, 16 };
    uint8_t *dst[3] = { key, hashkey, 0 };
    uint8_t v2[32];
    dst[2] = v2;
    for (int k = 0; k < 3; k++) {
        for (uint32_t j = 0; j < cuantas[k]; j++) {
            uint8_t u2[32];
            hmac_sha256((const uint8_t *)clave, pl, u, 32, u2);
            for (int i = 0; i < 32; i++) { u[i] = u2[i]; f[i] ^= u[i]; }
        }
        for (int i = 0; i < 32; i++) dst[k][i] = f[i];
    }
    for (int i = 0; i < 8; i++) check[i] = 0;
    for (int i = 0; i < 32; i++) check[i % 8] ^= v2[i];
    for (int i = 0; i < 32; i++) { u[i] = f[i] = v2[i] = 0; }
    return 0;
}
/* RAR 3: SHA-1 de 2^18 vueltas sobre (contrasena en UTF-16LE || sal || contador), con el fallo de RAR 2.9 (la entrada se
 * reescribe con lo que deja la transformacion cuando hay bloques enteros); el IV sale de 16 de las vueltas */
struct s1r { uint32_t h[5]; uint64_t cnt; uint8_t buf[64]; };
static uint32_t rotl32(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
static void s1r_tr(uint32_t h[5], uint32_t w[16])
{
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k, x;
        if (i < 16) x = w[i];
        else { x = rotl32(w[(i + 13) & 15] ^ w[(i + 8) & 15] ^ w[(i + 2) & 15] ^ w[i & 15], 1); w[i & 15] = x; }
        if (i < 20) { f = (b & (c ^ d)) ^ d; k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1u; }
        else if (i < 60) { f = ((b | c) & d) | (b & c); k = 0x8F1BBCDCu; }
        else { f = b ^ c ^ d; k = 0xCA62C1D6u; }
        uint32_t t = rotl32(a, 5) + f + e + k + x;
        e = d; d = c; c = rotl32(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void s1r_bloque(struct s1r *c, uint8_t *p, int reescribe)
{
    uint32_t w[16];
    for (int i = 0; i < 16; i++) w[i] = ((uint32_t)p[4 * i] << 24) | ((uint32_t)p[4 * i + 1] << 16) | ((uint32_t)p[4 * i + 2] << 8) | p[4 * i + 3];
    s1r_tr(c->h, w);
    if (reescribe) for (int i = 0; i < 16; i++) p32(p + 4 * i, w[i]);
}
static void s1r_ini(struct s1r *c) { c->h[0] = 0x67452301u; c->h[1] = 0xEFCDAB89u; c->h[2] = 0x98BADCFEu; c->h[3] = 0x10325476u; c->h[4] = 0xC3D2E1F0u; c->cnt = 0; }
static void s1r_pon(struct s1r *c, uint8_t *p, uint32_t n, int rar29)
{
    uint32_t j = (uint32_t)(c->cnt & 63), i;
    c->cnt += n;
    if (j + n > 63) {
        i = 64 - j;
        for (uint32_t k = 0; k < i; k++) c->buf[j + k] = p[k];
        s1r_bloque(c, c->buf, 0);
        for (; i + 63 < n; i += 64) s1r_bloque(c, p + i, rar29);
        j = 0;
    } else i = 0;
    for (uint32_t k = 0; k < n - i; k++) c->buf[j + k] = p[i + k];
}
static void s1r_fin(const struct s1r *c0, uint32_t dig[5])
{
    struct s1r c = *c0;
    uint64_t bits = c.cnt * 8;
    uint32_t pos = (uint32_t)(c.cnt & 63);
    c.buf[pos++] = 0x80;
    if (pos > 56) { while (pos < 64) c.buf[pos++] = 0; s1r_bloque(&c, c.buf, 0); pos = 0; }
    while (pos < 56) c.buf[pos++] = 0;
    for (int i = 0; i < 8; i++) c.buf[56 + i] = (uint8_t)(bits >> (56 - 8 * i));
    s1r_bloque(&c, c.buf, 0);
    for (int i = 0; i < 5; i++) dig[i] = c.h[i];
}
int arc_rar3_clave(const char *clave, const uint8_t *sal, uint8_t key[16], uint8_t iv[16])
{
    uint8_t raw[2 * 128 + 8];
    uint32_t rl = arc_utf8_a_utf16le(clave, raw, 2 * 127);
    if (sal) { for (int i = 0; i < 8; i++) raw[rl + i] = sal[i]; rl += 8; }
    struct s1r c; s1r_ini(&c);
    uint32_t dig[5];
    for (uint32_t i = 0; i < 0x40000u; i++) {
        s1r_pon(&c, raw, rl, 1);
        uint8_t num[3] = { (uint8_t)i, (uint8_t)(i >> 8), (uint8_t)(i >> 16) };
        s1r_pon(&c, num, 3, 0);
        if (i % 0x4000u == 0) { s1r_fin(&c, dig); iv[i / 0x4000u] = (uint8_t)dig[4]; }
    }
    s1r_fin(&c, dig);
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) key[i * 4 + j] = (uint8_t)(dig[i] >> (j * 8));
    for (uint32_t i = 0; i < sizeof raw; i++) raw[i] = 0;
    return 0;
}
