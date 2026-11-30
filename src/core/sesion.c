/* SOMA_394_BLOQUEO: la contrasena de la sesion. Ver sesion.h. */
#include "sesion.h"
#include "tlscrypto.h"

static size_t ses_len(const char *s) { size_t n = 0; while (s && s[n]) n++; return n; }

void sesion_pbkdf2_sha256(const char *pass, size_t plen, const uint8_t *salt, size_t slen, uint32_t iter, uint8_t out[32])
{
    /* un solo bloque (32 bytes): U1 = HMAC(P, S || 00000001), Uj = HMAC(P, Uj-1), T = U1 ^ ... ^ Uc */
    uint8_t msg[64 + 4], u[32];
    size_t sl = slen > 64 ? 64 : slen;
    for (size_t i = 0; i < sl; i++) msg[i] = salt[i];
    msg[sl] = 0; msg[sl + 1] = 0; msg[sl + 2] = 0; msg[sl + 3] = 1;
    hmac_sha256((const uint8_t *)pass, plen, msg, sl + 4, u);
    for (int i = 0; i < 32; i++) out[i] = u[i];
    for (uint32_t j = 1; j < iter; j++) {
        hmac_sha256((const uint8_t *)pass, plen, u, 32, u);
        for (int i = 0; i < 32; i++) out[i] ^= u[i];
    }
    for (int i = 0; i < 32; i++) u[i] = 0;
}

int sesion_clave_valida(const char *pass)
{
    size_t n = ses_len(pass);
    if (n < SESION_MIN_LEN || n > SESION_MAX_LEN) return 0;
    for (size_t i = 0; i < n; i++) if ((unsigned char)pass[i] < 32 || pass[i] == 127) return 0;
    return 1;
}

static const char ses_hex[] = "0123456789abcdef";
static int ses_hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

/* SOMA_395_LLAVERO: v2. D = PBKDF2(contrasena, sal, iter); en el archivo va HMAC(D, "soma-sesion-verifica") y la clave del
 * llavero es HMAC(D, "soma-sesion-llavero"): del archivo no se puede sacar la clave (en v1 el archivo guardaba D). */
static void ses_deriva(const uint8_t d[32], const char *etq, uint8_t out[32])
{
    size_t n = 0; while (etq[n]) n++;
    hmac_sha256(d, 32, (const uint8_t *)etq, n, out);
}
int sesion_crea(char *out, size_t cap, const char *pass, const uint8_t salt[16], uint32_t iter)
{
    uint8_t k[32]; int r = sesion_crea_k(out, cap, pass, salt, iter, k);
    for (int i = 0; i < 32; i++) k[i] = 0;
    return r;
}
int sesion_crea_k(char *out, size_t cap, const char *pass, const uint8_t salt[16], uint32_t iter, uint8_t k[32])
{
    static const char pre[] = "soma-sesion v2 ";
    uint8_t h[32], d[32];
    char num[12]; int nn = 0;
    if (!out || !sesion_clave_valida(pass) || iter < 1000u || iter > 10000000u) return -1;
    if (cap < sizeof pre - 1 + 10 + 1 + 32 + 1 + 64 + 2) return -1;
    sesion_pbkdf2_sha256(pass, ses_len(pass), salt, 16, iter, d);
    ses_deriva(d, "soma-sesion-verifica", h);
    ses_deriva(d, "soma-sesion-llavero", k);
    for (int i = 0; i < 32; i++) d[i] = 0;
    size_t p = 0;
    for (size_t i = 0; pre[i]; i++) out[p++] = pre[i];
    { uint32_t v = iter; do { num[nn++] = (char)('0' + v % 10u); v /= 10u; } while (v); }
    while (nn) out[p++] = num[--nn];
    out[p++] = ' ';
    for (int i = 0; i < 16; i++) { out[p++] = ses_hex[salt[i] >> 4]; out[p++] = ses_hex[salt[i] & 15]; }
    out[p++] = ' ';
    for (int i = 0; i < 32; i++) { out[p++] = ses_hex[h[i] >> 4]; out[p++] = ses_hex[h[i] & 15]; }
    out[p++] = '\n'; out[p] = 0;
    for (int i = 0; i < 32; i++) h[i] = 0;
    return 0;
}

/* Lee la linea. 1 = valida. */
static int ses_parse(const char *l, uint32_t *iter, uint8_t salt[16], uint8_t hash[32], int *ver)
{
    static const char pre[] = "soma-sesion v";
    if (!l) return 0;
    for (size_t i = 0; pre[i]; i++) if (l[i] != pre[i]) return 0;
    if ((l[13] != '1' && l[13] != '2') || l[14] != ' ') return 0;
    *ver = l[13] - '0';
    l += 2;
    l += sizeof pre - 1;
    uint32_t v = 0; int d = 0;
    while (*l >= '0' && *l <= '9') { if (++d > 8) return 0; v = v * 10u + (uint32_t)(*l - '0'); l++; }
    if (!d || *l != ' ' || v < 1000u) return 0;
    l++;
    for (int i = 0; i < 16; i++) { int a = ses_hexv(l[0]), b = a < 0 ? -1 : ses_hexv(l[1]); if (b < 0) return 0; salt[i] = (uint8_t)(a << 4 | b); l += 2; }
    if (*l != ' ') return 0;
    l++;
    for (int i = 0; i < 32; i++) { int a = ses_hexv(l[0]), b = a < 0 ? -1 : ses_hexv(l[1]); if (b < 0) return 0; hash[i] = (uint8_t)(a << 4 | b); l += 2; }
    while (*l == '\r' || *l == '\n' || *l == ' ') l++;
    if (*l) return 0;
    *iter = v;
    return 1;
}

int sesion_linea_valida(const char *linea)
{
    uint32_t it; uint8_t s[16], h[32]; int v;
    return ses_parse(linea, &it, s, h, &v);
}

int sesion_desbloquea(const char *linea, const char *pass, uint8_t k[32])
{
    uint32_t it; uint8_t s[16], h[32], d[32], c[32]; int v;
    if (k) for (int i = 0; i < 32; i++) k[i] = 0;
    if (!pass || !ses_parse(linea, &it, s, h, &v)) return 0;
    size_t n = ses_len(pass);
    if (n > SESION_MAX_LEN) return 0;
    sesion_pbkdf2_sha256(pass, n, s, 16, it, d);
    if (v == 2) ses_deriva(d, "soma-sesion-verifica", c); else for (int i = 0; i < 32; i++) c[i] = d[i];
    uint8_t x = 0;
    for (int i = 0; i < 32; i++) x |= (uint8_t)(c[i] ^ h[i]);
    if (!x && v == 2 && k) ses_deriva(d, "soma-sesion-llavero", k);
    for (int i = 0; i < 32; i++) { c[i] = 0; d[i] = 0; }
    return x ? 0 : v;
}

int sesion_verifica(const char *linea, const char *pass) { return sesion_desbloquea(linea, pass, 0) != 0; }

uint32_t sesion_espera_ms(uint32_t fallos)
{
    if (fallos < 3u) return 0;
    uint32_t e = fallos - 3u;
    if (e >= 5u) return 30000u;
    uint32_t ms = 1000u << e;
    return ms > 30000u ? 30000u : ms;
}

uint32_t sesion_minutos(const char *conf, uint32_t def)
{
    static const char k[] = "minutos=";
    if (!conf) return def;
    for (const char *p = conf; *p; p++) {
        if (p != conf && p[-1] != '\n') continue;
        size_t i = 0; while (k[i] && p[i] == k[i]) i++;
        if (k[i]) continue;
        const char *q = p + i; uint32_t v = 0; int d = 0;
        while (*q >= '0' && *q <= '9' && d < 5) { v = v * 10u + (uint32_t)(*q - '0'); q++; d++; }
        if (!d) return def;
        return v > 1440u ? 1440u : v;
    }
    return def;
}
