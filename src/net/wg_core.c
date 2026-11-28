/* SOMA_371_VPN: ver wg_core.h. El saludo sigue el documento de WireGuard (5.4) paso a paso. */
#include "wg_core.h"
#include "wgcrypto.h"
#include "tlscrypto.h"       /* x25519 */

static const char CONSTRUCCION[] = "Noise_IKpsk2_25519_ChaChaPoly_BLAKE2s";
static const char IDENTIFICADOR[] = "WireGuard v1 zx2c4 Jason@zx2c4.com";
static const char ETQ_MAC1[] = "mac1----";
#define VENTANA 1024u
#define REKEY_TIEMPO   120000u
#define RECHAZO_TIEMPO 180000u
#define REKEY_ESPERA   5000u
#define KEEPALIVE_PASIVO 10000u

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cp(void *d, const void *s, size_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void cero(void *d, size_t n) { volatile uint8_t *a = (volatile uint8_t *)d; while (n--) *a++ = 0; }
static uint32_t le32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void ple32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static uint64_t le64(const uint8_t *p) { return (uint64_t)le32(p) | (uint64_t)le32(p + 4) << 32; }
static void ple64(uint8_t *p, uint64_t v) { ple32(p, (uint32_t)v); ple32(p + 4, (uint32_t)(v >> 32)); }
static char baja(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

/* ---------------------------------------------------------------- claves y base64 */
static int b64v(char c) { return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1; }
int wg_b64_clave(const char *s, uint8_t out[32])
{
    while (*s == ' ' || *s == '\t') s++;
    uint32_t n = 0; while (s[n] && s[n] != ' ' && s[n] != '\t' && s[n] != '\r' && s[n] != '\n' && s[n] != '#') n++;
    if (n != 44 || s[43] != '=') return -1;
    uint8_t o[33]; uint32_t k = 0;
    for (uint32_t i = 0; i < 44; i += 4) {
        int a = b64v(s[i]), b = b64v(s[i + 1]), c = s[i + 2] == '=' ? 0 : b64v(s[i + 2]), d = s[i + 3] == '=' ? 0 : b64v(s[i + 3]);
        if (a < 0 || b < 0 || c < 0 || d < 0) return -1;
        uint32_t v = (uint32_t)a << 18 | (uint32_t)b << 12 | (uint32_t)c << 6 | (uint32_t)d;
        if (k < 33) o[k++] = (uint8_t)(v >> 16);
        if (k < 33) o[k++] = (uint8_t)(v >> 8);
        if (k < 33) o[k++] = (uint8_t)v;
    }
    cp(out, o, 32); cero(o, sizeof o);
    return 0;
}
void wg_clave_b64(const uint8_t k[32], char out[45])
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t j = 0;
    for (int i = 0; i < 33; i += 3) {
        uint32_t v = (uint32_t)k[i] << 16 | (i + 1 < 32 ? (uint32_t)k[i + 1] << 8 : 0) | (i + 2 < 32 ? k[i + 2] : 0);
        out[j++] = T[v >> 18 & 63]; out[j++] = T[v >> 12 & 63]; out[j++] = i + 1 < 32 ? T[v >> 6 & 63] : '='; out[j++] = i + 2 < 32 ? T[v & 63] : '=';
    }
    out[44] = 0;
}
void wg_publica(const uint8_t priv[32], uint8_t pub[32]) { x25519_base(pub, priv); }

/* ---------------------------------------------------------------- el archivo .conf */
static const char *ipv4(const char *s, uint8_t ip[4], uint8_t *pref)
{
    while (*s == ' ' || *s == '\t') s++;
    for (int i = 0; i < 4; i++) {
        uint32_t v = 0; int d = 0;
        while (*s >= '0' && *s <= '9' && d < 4) { v = v * 10 + (uint32_t)(*s++ - '0'); d++; }
        if (!d || v > 255) return 0;
        ip[i] = (uint8_t)v;
        if (i < 3) { if (*s != '.') return 0; s++; }
    }
    if (pref) {
        *pref = 32;
        if (*s == '/') { s++; uint32_t v = 0; int d = 0; while (*s >= '0' && *s <= '9' && d < 3) { v = v * 10 + (uint32_t)(*s++ - '0'); d++; } if (!d || v > 32) return 0; *pref = (uint8_t)v; }
    }
    return s;
}
static int clave_es(const char *l, const char *k, const char **v)
{
    while (*l == ' ' || *l == '\t') l++;
    uint32_t n = sl(k);
    for (uint32_t i = 0; i < n; i++) if (baja(l[i]) != k[i]) return 0;
    l += n; while (*l == ' ' || *l == '\t') l++;
    if (*l != '=') return 0;
    l++; while (*l == ' ' || *l == '\t') l++;
    *v = l; return 1;
}
static void cpy_err(char *e, uint32_t cap, const char *a) { uint32_t k = 0; if (!cap) return; while (a[k] && k + 1 < cap) { e[k] = a[k]; k++; } e[k] = 0; }
int wg_conf_lee(const char *txt, struct wg_conf *c, char *err, uint32_t ecap)
{
    cero(c, sizeof *c); if (ecap) err[0] = 0;
    int sec = 0, hay_priv = 0, hay_pub = 0, hay_dir = 0, peers = 0;
    char linea[512];
    for (const char *p = txt; *p; ) {
        uint32_t k = 0;
        while (*p && *p != '\n') { if (k + 1 < sizeof linea) linea[k++] = *p; p++; }
        if (*p) p++;
        while (k && (linea[k - 1] == '\r' || linea[k - 1] == ' ' || linea[k - 1] == '\t')) k--;
        linea[k] = 0;
        const char *l = linea; while (*l == ' ' || *l == '\t') l++;
        if (!*l || *l == '#' || *l == ';') continue;
        if (*l == '[') {
            if (baja(l[1]) == 'i') sec = 1;
            else if (baja(l[1]) == 'p') { sec = 2; peers++; }
            else sec = 0;
            continue;
        }
        const char *v;
        if (sec == 1) {
            if (clave_es(l, "privatekey", &v)) { if (wg_b64_clave(v, c->priv)) { cpy_err(err, ecap, "PrivateKey no es una clave v\303\241lida"); return -1; } hay_priv = 1; }
            else if (clave_es(l, "address", &v)) {
                for (const char *q = v; *q && !hay_dir; ) { uint8_t ip[4], pf; const char *r = ipv4(q, ip, &pf); if (r) { cp(c->dir, ip, 4); c->pref = pf; hay_dir = 1; } while (*q && *q != ',') q++; if (*q) q++; }
            }
            else if (clave_es(l, "dns", &v)) {
                for (const char *q = v; *q && !c->hay_dns; ) { uint8_t ip[4]; const char *r = ipv4(q, ip, 0); if (r && (*r == 0 || *r == ',' || *r == ' ')) { cp(c->dns, ip, 4); c->hay_dns = 1; } while (*q && *q != ',') q++; if (*q) q++; }
            }
            else if (clave_es(l, "mtu", &v)) { int m = 0; while (*v >= '0' && *v <= '9' && m < 100000) m = m * 10 + (*v++ - '0'); c->mtu = m; }
        } else if (sec == 2 && peers == 1) {
            if (clave_es(l, "publickey", &v)) { if (wg_b64_clave(v, c->pub_srv)) { cpy_err(err, ecap, "PublicKey no es una clave v\303\241lida"); return -1; } hay_pub = 1; }
            else if (clave_es(l, "presharedkey", &v)) { if (wg_b64_clave(v, c->psk)) { cpy_err(err, ecap, "PresharedKey no es una clave v\303\241lida"); return -1; } c->hay_psk = 1; }
            else if (clave_es(l, "endpoint", &v)) {
                if (*v == '[') { cpy_err(err, ecap, "Endpoint IPv6: SOMA todav\303\255a no tiene IPv6"); return -1; }
                const char *dp = 0; for (const char *q = v; *q; q++) if (*q == ':') dp = q;
                if (!dp) { cpy_err(err, ecap, "Endpoint sin puerto (servidor:puerto)"); return -1; }
                uint32_t hn = (uint32_t)(dp - v); if (!hn || hn >= sizeof c->endpoint) { cpy_err(err, ecap, "Endpoint no v\303\241lido"); return -1; }
                cp(c->endpoint, v, hn); c->endpoint[hn] = 0;
                uint32_t pv = 0; int d = 0; for (const char *q = dp + 1; *q >= '0' && *q <= '9' && d < 6; q++, d++) pv = pv * 10 + (uint32_t)(*q - '0');
                if (!d || !pv || pv > 65535) { cpy_err(err, ecap, "Endpoint con un puerto imposible"); return -1; }
                c->puerto = (uint16_t)pv;
            }
            else if (clave_es(l, "allowedips", &v)) {
                for (const char *q = v; *q; ) {
                    uint8_t ip[4], pf; const char *r = ipv4(q, ip, &pf);
                    if (r && c->nperm < WG_PERMITIDAS) { cp(c->perm[c->nperm].ip, ip, 4); c->perm[c->nperm].pref = pf; c->nperm++; }
                    while (*q && *q != ',') q++;
                    if (*q) q++;
                }
            }
            else if (clave_es(l, "persistentkeepalive", &v)) { uint32_t m = 0; while (*v >= '0' && *v <= '9' && m < 100000) m = m * 10 + (uint32_t)(*v++ - '0'); c->keepalive = (uint16_t)(m > 3600 ? 3600 : m); }
        }
    }
    if (!hay_priv) { cpy_err(err, ecap, "Falta PrivateKey en [Interface]"); return -1; }
    if (!hay_dir) { cpy_err(err, ecap, "Falta Address (una IPv4) en [Interface]"); return -1; }
    if (!peers || !hay_pub) { cpy_err(err, ecap, "Falta [Peer] con su PublicKey"); return -1; }
    if (!c->endpoint[0]) { cpy_err(err, ecap, "Falta Endpoint en [Peer]"); return -1; }
    if (!c->nperm) { cpy_err(err, ecap, "Falta AllowedIPs (IPv4) en [Peer]"); return -1; }
    if (peers > 1) { /* solo el primer servidor */ }
    if (c->mtu < 576 || c->mtu > WG_MTU) c->mtu = WG_MTU;
    return 0;
}
static void put(char *o, uint32_t cap, uint32_t *k, const char *s) { while (*s && *k + 1 < cap) o[(*k)++] = *s++; if (cap) o[*k < cap ? *k : cap - 1] = 0; }
static void putip(char *o, uint32_t cap, uint32_t *k, const uint8_t ip[4], int pref)
{
    for (int i = 0; i < 4; i++) { char d[4]; int n = 0; uint32_t v = ip[i]; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) { char z[2] = { d[--n], 0 }; put(o, cap, k, z); } if (i < 3) put(o, cap, k, "."); }
    if (pref >= 0) { char d[4]; int n = 0; uint32_t v = (uint32_t)pref; put(o, cap, k, "/"); do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) { char z[2] = { d[--n], 0 }; put(o, cap, k, z); } }
}
uint32_t wg_conf_escribe(const struct wg_conf *c, char *o, uint32_t cap)
{
    uint32_t k = 0; char b[45];
    put(o, cap, &k, "[Interface]\nPrivateKey = "); wg_clave_b64(c->priv, b); put(o, cap, &k, b);
    put(o, cap, &k, "\nAddress = "); putip(o, cap, &k, c->dir, c->pref);
    if (c->hay_dns) { put(o, cap, &k, "\nDNS = "); putip(o, cap, &k, c->dns, -1); }
    put(o, cap, &k, "\n\n[Peer]\nPublicKey = "); wg_clave_b64(c->pub_srv, b); put(o, cap, &k, b);
    if (c->hay_psk) { put(o, cap, &k, "\nPresharedKey = "); wg_clave_b64(c->psk, b); put(o, cap, &k, b); }
    put(o, cap, &k, "\nEndpoint = "); put(o, cap, &k, c->endpoint); put(o, cap, &k, ":");
    { char d[8]; int n = 0; uint32_t v = c->puerto; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) { char z[2] = { d[--n], 0 }; put(o, cap, &k, z); } }
    put(o, cap, &k, "\nAllowedIPs = ");
    for (int i = 0; i < c->nperm; i++) { if (i) put(o, cap, &k, ", "); putip(o, cap, &k, c->perm[i].ip, c->perm[i].pref); }
    if (c->keepalive) { put(o, cap, &k, "\nPersistentKeepalive = "); char d[8]; int n = 0; uint32_t v = c->keepalive; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) { char z[2] = { d[--n], 0 }; put(o, cap, &k, z); } }
    put(o, cap, &k, "\n");
    cero(b, sizeof b);
    return k;
}
int wg_permitida(const struct wg_conf *c, const uint8_t ip[4])
{
    uint32_t a = (uint32_t)ip[0] << 24 | (uint32_t)ip[1] << 16 | (uint32_t)ip[2] << 8 | ip[3];
    for (int i = 0; i < c->nperm; i++) {
        uint32_t b = (uint32_t)c->perm[i].ip[0] << 24 | (uint32_t)c->perm[i].ip[1] << 16 | (uint32_t)c->perm[i].ip[2] << 8 | c->perm[i].ip[3];
        uint32_t m = c->perm[i].pref ? 0xFFFFFFFFu << (32 - c->perm[i].pref) : 0;
        if ((a & m) == (b & m)) return 1;
    }
    return 0;
}

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static int prefijo_mas_largo(const struct wg_conf *c, const uint8_t dst[4])
{
    uint32_t a = be32(dst); int mejor = -1;
    for (int i = 0; i < c->nperm; i++) {
        uint32_t m = c->perm[i].pref ? 0xFFFFFFFFu << (32 - c->perm[i].pref) : 0;
        if ((a & m) == (be32(c->perm[i].ip) & m) && c->perm[i].pref > mejor) mejor = c->perm[i].pref;
    }
    return mejor;
}
int wg_decide(const struct wg_conf *c, const uint8_t srv[4], const uint8_t local[4], const uint8_t mascara[4], const uint8_t dst[4])
{
    uint32_t d = be32(dst);
    if (d == 0xFFFFFFFFu || d == be32(srv) || dst[0] == 0 || dst[0] == 127 || (dst[0] >= 224 && dst[0] <= 239)) return 0;
    int p = prefijo_mas_largo(c, dst);
    if (p < 0) return 0;
    uint32_t m = be32(mascara), l = be32(local);
    if (l && (d & m) == (l & m)) {
        int pm = 0; while (pm < 32 && (m & (0x80000000u >> pm))) pm++;
        if (p < pm) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- Noise */
static void hash2(uint8_t out[32], const void *a, size_t an, const void *b, size_t bn)
{
    struct blake2s s; blake2s_ini(&s, 32, 0, 0); blake2s_mas(&s, a, an); blake2s_mas(&s, b, bn); blake2s_fin(&s, out);
}
static void nonce(uint64_t ctr, uint8_t n[12]) { for (int i = 0; i < 4; i++) n[i] = 0; ple64(n + 4, ctr); }
void wg_inicia(struct wg *w, const struct wg_conf *c, void (*rng)(uint8_t *, size_t))
{
    cero(w, sizeof *w);
    w->c = *c; w->rng = rng;
    wg_publica(c->priv, w->pub_local);
}
void wg_olvida(struct wg *w) { cero(w, sizeof *w); }
void wg_tai64n(uint64_t unix_s, uint32_t ns, uint8_t out[12])
{
    uint64_t s = 0x400000000000000aULL + unix_s;
    for (int i = 0; i < 8; i++) out[i] = (uint8_t)(s >> (56 - 8 * i));
    for (int i = 0; i < 4; i++) out[8 + i] = (uint8_t)(ns >> (24 - 8 * i));
}
int wg_saludo(struct wg *w, uint64_t ahora, const uint8_t tai[12], uint8_t m[148])
{
    uint8_t ck[32], h[32], k[32], dh[32], epub[32];
    blake2s(ck, 32, 0, 0, CONSTRUCCION, sl(CONSTRUCCION));
    hash2(h, ck, 32, IDENTIFICADOR, sl(IDENTIFICADOR));
    hash2(h, h, 32, w->c.pub_srv, 32);
    w->rng(w->hs_e, 32); w->hs_e[0] &= 248; w->hs_e[31] = (uint8_t)((w->hs_e[31] & 127) | 64);
    x25519_base(epub, w->hs_e);
    wg_kdf(ck, epub, 32, ck, 0, 0);
    uint8_t idb[4]; w->rng(idb, 4); w->hs_id = le32(idb);
    for (int i = 0; i < 148; i++) m[i] = 0;
    m[0] = 1; ple32(m + 4, w->hs_id); cp(m + 8, epub, 32);
    hash2(h, h, 32, epub, 32);
    x25519(dh, w->hs_e, w->c.pub_srv);
    wg_kdf(ck, dh, 32, ck, k, 0);
    uint8_t n[12]; nonce(0, n);
    aead_sella(k, n, h, 32, w->pub_local, 32, m + 40, m + 72);
    hash2(h, h, 32, m + 40, 48);
    x25519(dh, w->c.priv, w->c.pub_srv);
    wg_kdf(ck, dh, 32, ck, k, 0);
    aead_sella(k, n, h, 32, tai, 12, m + 88, m + 100);
    hash2(h, h, 32, m + 88, 28);
    uint8_t mk[32]; hash2(mk, ETQ_MAC1, 8, w->c.pub_srv, 32);
    blake2s(m + 116, 16, mk, 32, m, 116);
    cp(w->hs_ck, ck, 32); cp(w->hs_h, h, 32);
    if (!w->hs_activo) w->hs_primero = ahora;
    w->hs_activo = 1; w->hs_t = ahora; w->hs_intentos++;
    cero(k, 32); cero(dh, 32); cero(ck, 32); cero(h, 32);
    return 148;
}
static int respuesta(struct wg *w, const uint8_t *m, uint32_t n, uint64_t ahora)
{
    if (n != 92 || !w->hs_activo || le32(m + 8) != w->hs_id) return WG_NADA;
    uint8_t mk[32], mac[16]; hash2(mk, ETQ_MAC1, 8, w->pub_local, 32);
    blake2s(mac, 16, mk, 32, m, 60);
    uint8_t d = 0; for (int i = 0; i < 16; i++) d |= (uint8_t)(mac[i] ^ m[60 + i]);
    if (d) { w->errores++; return WG_NADA; }
    uint8_t ck[32], h[32], dh[32], tau[32], k[32];
    cp(ck, w->hs_ck, 32); cp(h, w->hs_h, 32);
    const uint8_t *er = m + 12;
    wg_kdf(ck, er, 32, ck, 0, 0);
    hash2(h, h, 32, er, 32);
    x25519(dh, w->hs_e, er); wg_kdf(ck, dh, 32, ck, 0, 0);
    x25519(dh, w->c.priv, er); wg_kdf(ck, dh, 32, ck, 0, 0);
    uint8_t q[32]; for (int i = 0; i < 32; i++) q[i] = w->c.hay_psk ? w->c.psk[i] : 0;
    wg_kdf(ck, q, 32, ck, tau, k);
    hash2(h, h, 32, tau, 32);
    uint8_t non[12], vacio[1]; nonce(0, non);
    if (aead_abre(k, non, h, 32, m + 44, 0, m + 44, vacio)) { w->errores++; cero(ck, 32); cero(k, 32); return WG_NADA; }
    /* claves de transporte: (envio, recepcion) = KDF2(C, vacio) */
    w->anterior = w->actual;
    struct wg_par *p = &w->actual; cero(p, sizeof *p);
    wg_kdf(ck, 0, 0, p->k_env, p->k_rec, 0);
    p->id_local = w->hs_id; p->id_remoto = le32(m + 4); p->t_creado = ahora; p->valido = 1;
    w->hs_activo = 0; w->hs_intentos = 0; w->t_hs_ok = ahora;
    cero(w->hs_e, 32); cero(ck, 32); cero(h, 32); cero(dh, 32); cero(tau, 32); cero(k, 32);
    return WG_LISTO;
}
static int ventana_ok(struct wg_par *p, uint64_t c)
{
    if (c >= 0xFFFFFFFFFFFFE000ULL) return 0;
    uint64_t top = p->rec_max;
    if (c + 1 > top) {
        uint64_t desde = top, hasta = c;
        if (hasta - desde >= VENTANA) { for (int i = 0; i < 16; i++) p->ventana[i] = 0; }
        else for (uint64_t i = desde; i <= hasta; i++) p->ventana[(i % VENTANA) / 64] &= ~(1ULL << (i % 64));
        p->rec_max = c + 1;
    } else {
        if (top - c > VENTANA) return 0;
        if (p->ventana[(c % VENTANA) / 64] & (1ULL << (c % 64))) return 0;
    }
    p->ventana[(c % VENTANA) / 64] |= 1ULL << (c % 64);
    return 1;
}
int wg_recibe(struct wg *w, const uint8_t *d, uint32_t n, uint64_t ahora, uint8_t *out, uint32_t *out_n)
{
    *out_n = 0;
    if (n < 4 || d[1] || d[2] || d[3]) return WG_NADA;
    if (d[0] == 2) return respuesta(w, d, n, ahora);
    if (d[0] != 4 || n < 32) return WG_NADA;                              /* 1 (no somos servidor) y 3 (cookie: se reintenta luego) */
    uint32_t id = le32(d + 4);
    struct wg_par *p = w->actual.valido && w->actual.id_local == id ? &w->actual : w->anterior.valido && w->anterior.id_local == id ? &w->anterior : 0;
    if (!p || ahora - p->t_creado > RECHAZO_TIEMPO) return WG_NADA;
    uint64_t c = le64(d + 8);
    uint32_t cn = n - 16 - 16;
    if (cn > WG_MTU + 16) return WG_NADA;
    uint8_t non[12]; nonce(c, non);
    if (aead_abre(p->k_rec, non, 0, 0, d + 16, cn, d + n - 16, out)) { w->errores++; return WG_NADA; }
    if (!ventana_ok(p, c)) return WG_NADA;                               /* despues de autenticar: nadie puede mover la ventana */
    w->t_rec = ahora; w->paquetes_rec++; w->bytes_rec += n;
    if (!cn) return WG_NADA;                                              /* keepalive */
    if (cn < 20 || (out[0] >> 4) != 4) return WG_NADA;                    /* solo IPv4 */
    uint32_t tot = (uint32_t)out[2] << 8 | out[3];
    if (tot < 20 || tot > cn) return WG_NADA;
    if (!wg_permitida(&w->c, out + 12)) return WG_NADA;                   /* encaminamiento por clave: el origen tiene que estar en AllowedIPs */
    *out_n = tot;
    return WG_IP;
}
int wg_cifra(struct wg *w, const uint8_t *ip, uint32_t n, uint64_t ahora, uint8_t *out, uint32_t cap)
{
    struct wg_par *p = &w->actual;
    if (!p->valido || ahora - p->t_creado > RECHAZO_TIEMPO || p->ctr_env >= 0xFFFFFFFFFFFFE000ULL) return -1;
    uint32_t pn = (n + 15) & ~15u; if (pn > (uint32_t)w->c.mtu && n <= (uint32_t)w->c.mtu) pn = (uint32_t)w->c.mtu;
    if (n > (uint32_t)w->c.mtu || 16 + pn + 16 > cap) return -1;
    for (uint32_t i = n; i-- > 0; ) out[16 + i] = ip[i];                 /* hacia atras: ip puede ser el mismo buffer que out */
    for (uint32_t i = n; i < pn; i++) out[16 + i] = 0;
    uint8_t non[12]; nonce(p->ctr_env, non);
    aead_sella(p->k_env, non, 0, 0, out + 16, pn, out + 16, out + 16 + pn);
    out[0] = 4; out[1] = out[2] = out[3] = 0;
    ple32(out + 4, p->id_remoto); ple64(out + 8, p->ctr_env);
    p->ctr_env++; w->t_env = ahora; w->paquetes_env++; w->bytes_env += 32 + pn;
    return (int)(32 + pn);
}
int wg_tarea(struct wg *w, uint64_t ahora)
{
    struct wg_par *p = &w->actual;
    int viva = p->valido && ahora - p->t_creado <= RECHAZO_TIEMPO;
    if (w->hs_activo) return ahora - w->hs_t >= REKEY_ESPERA ? WG_T_SALUDO : WG_T_NADA;
    if (!viva) return WG_T_SALUDO;
    if (ahora - p->t_creado >= REKEY_TIEMPO) return WG_T_SALUDO;
    if (w->c.keepalive && ahora - w->t_env >= (uint64_t)w->c.keepalive * 1000u) return WG_T_KEEPALIVE;
    if (w->t_rec > w->t_env && ahora - w->t_rec >= KEEPALIVE_PASIVO) return WG_T_KEEPALIVE;
    return WG_T_NADA;
}

/* ---------------------------------------------------------------- perfiles */
int wg_perfiles_lee(const char *txt, struct wg_perfil *p, int max)
{
    int n = -1; uint32_t k = 0;
    for (const char *l = txt; l && *l; ) {
        const char *fin = l; while (*fin && *fin != '\n') fin++;
        if (fin - l >= 4 && l[0] == '#' && l[1] == '#' && l[2] == '#' && l[3] == ' ') {
            if (n + 1 >= max) break;
            n++; k = 0; p[n].conf[0] = 0;
            uint32_t j = 0; for (const char *z = l + 4; z < fin && j + 1 < sizeof p[n].nombre; z++) if (*z != '\r') p[n].nombre[j++] = *z;
            while (j && p[n].nombre[j - 1] == ' ') j--;
            p[n].nombre[j] = 0;
        } else if (n >= 0) {
            for (const char *z = l; z < fin && k + 2 < sizeof p[n].conf; z++) if (*z != '\r') p[n].conf[k++] = *z;
            if (k + 1 < sizeof p[n].conf) p[n].conf[k++] = '\n';
            p[n].conf[k] = 0;
        }
        l = *fin ? fin + 1 : fin;
    }
    return n + 1;
}
uint32_t wg_perfiles_escribe(const struct wg_perfil *p, int n, char *o, uint32_t cap)
{
    uint32_t k = 0; if (cap) o[0] = 0;
    for (int i = 0; i < n; i++) {
        put(o, cap, &k, "### "); put(o, cap, &k, p[i].nombre); put(o, cap, &k, "\n");
        put(o, cap, &k, p[i].conf);
        if (k && o[k - 1] != '\n') put(o, cap, &k, "\n");
    }
    return k;
}
void wg_nombre_de_ruta(const char *ruta, char *o, uint32_t cap)
{
    const char *b = ruta; for (const char *z = ruta; *z; z++) if (*z == '/') b = z + 1;
    uint32_t n = sl(b); if (n > 5 && b[n - 5] == '.' && baja(b[n - 4]) == 'c' && baja(b[n - 3]) == 'o' && baja(b[n - 2]) == 'n' && baja(b[n - 1]) == 'f') n -= 5;
    uint32_t k = 0; for (uint32_t i = 0; i < n && k + 1 < cap; i++) o[k++] = b[i] == '\n' ? ' ' : b[i];
    if (cap) o[k] = 0;
}
