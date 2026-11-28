/* SOMA_370_SSH: ver ssh_proto.h */
#include "ssh_proto.h"
#include "tlscrypto.h"       /* sha256, hmac_sha256, x25519, gcm128 */
#include "crypto.h"          /* aes128 */
#include "x509.h"            /* sha512, firmas RSA y P-256 */
#include "ed25519.h"

void *kmalloc(size_t n);
void  kfree(void *p);

enum { M_DISCONNECT = 1, M_IGNORE = 2, M_UNIMPL = 3, M_DEBUG = 4, M_SERVICE_REQ = 5, M_SERVICE_OK = 6, M_EXT_INFO = 7, M_KEXINIT = 20, M_NEWKEYS = 21,
       M_ECDH_INIT = 30, M_ECDH_REPLY = 31, M_UA_REQ = 50, M_UA_FAIL = 51, M_UA_OK = 52, M_UA_BANNER = 53, M_UA_INFO_REQ = 60, M_UA_INFO_RESP = 61,
       M_GLOBAL_REQ = 80, M_REQ_OK = 81, M_REQ_FAIL = 82, M_CH_OPEN = 90, M_CH_OPEN_OK = 91, M_CH_OPEN_FAIL = 92, M_CH_WINDOW = 93, M_CH_DATA = 94,
       M_CH_EXT = 95, M_CH_EOF = 96, M_CH_CLOSE = 97, M_CH_REQ = 98, M_CH_OK = 99, M_CH_FAIL = 100 };

static const char V_C[] = "SSH-2.0-SOMA_1.0";

/* ---------------------------------------------------------------- utilidades */
static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void cp(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; while (n--) *a++ = *b++; }
static void mv(void *d, const void *s, uint32_t n) { uint8_t *a = (uint8_t *)d; const uint8_t *b = (const uint8_t *)s; if (a < b) while (n--) *a++ = *b++; else { a += n; b += n; while (n--) *--a = *--b; } }
static void cero(void *d, uint32_t n) { volatile uint8_t *a = (volatile uint8_t *)d; while (n--) *a++ = 0; }
static void error(struct ssh *s, const char *a, const char *b)
{
    uint32_t k = 0;
    for (; a && *a && k + 1 < sizeof s->err; ) s->err[k++] = *a++;
    for (; b && *b && k + 1 < sizeof s->err; ) { char c = *b++; s->err[k++] = (uint8_t)c < 32 ? ' ' : c; }
    s->err[k] = 0;
}
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static void pbe32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)(v >> 24); p[1] = (uint8_t)(v >> 16); p[2] = (uint8_t)(v >> 8); p[3] = (uint8_t)v; }
static int igual_n(const uint8_t *a, uint32_t an, const char *b) { uint32_t bn = sl(b); if (an != bn) return 0; for (uint32_t i = 0; i < an; i++) if (a[i] != (uint8_t)b[i]) return 0; return 1; }

/* escritor */
struct bw { uint8_t *p; uint32_t n, cap; int err; };
static void bw_hueco(struct bw *b, uint32_t k)
{
    if (b->err) return;
    if (b->n + k <= b->cap) return;
    uint32_t c = b->cap ? b->cap : 256; while (c < b->n + k) c *= 2;
    if (c > SSH_PKT_MAX + 1024) { b->err = 1; return; }
    uint8_t *q = (uint8_t *)kmalloc(c); if (!q) { b->err = 1; return; }
    if (b->p) { cp(q, b->p, b->n); kfree(b->p); }
    b->p = q; b->cap = c;
}
static void bw_u8(struct bw *b, uint8_t v) { bw_hueco(b, 1); if (!b->err) b->p[b->n++] = v; }
static void bw_u32(struct bw *b, uint32_t v) { bw_hueco(b, 4); if (!b->err) { pbe32(b->p + b->n, v); b->n += 4; } }
static void bw_raw(struct bw *b, const void *d, uint32_t n) { bw_hueco(b, n); if (!b->err) { cp(b->p + b->n, d, n); b->n += n; } }
static void bw_str(struct bw *b, const void *d, uint32_t n) { bw_u32(b, n); bw_raw(b, d, n); }
static void bw_cstr(struct bw *b, const char *s) { bw_str(b, s, sl(s)); }
static void bw_mpint(struct bw *b, const uint8_t *d, uint32_t n)
{
    while (n && !*d) { d++; n--; }
    if (n && (d[0] & 0x80)) { bw_u32(b, n + 1); bw_u8(b, 0); bw_raw(b, d, n); }
    else bw_str(b, d, n);
}
static void bw_libera(struct bw *b) { if (b->p) { cero(b->p, b->cap); kfree(b->p); } b->p = 0; b->n = b->cap = 0; }
/* lector */
struct br { const uint8_t *p; uint32_t n, o; int err; };
static uint8_t br_u8(struct br *r) { if (r->o + 1 > r->n) { r->err = 1; return 0; } return r->p[r->o++]; }
static uint32_t br_u32(struct br *r) { if (r->o + 4 > r->n) { r->err = 1; return 0; } uint32_t v = be32(r->p + r->o); r->o += 4; return v; }
static const uint8_t *br_str(struct br *r, uint32_t *len)
{
    uint32_t n = br_u32(r); *len = 0;
    if (r->err || n > r->n - r->o) { r->err = 1; return 0; }
    const uint8_t *q = r->p + r->o; r->o += n; *len = n; return q;
}

/* ---------------------------------------------------------------- base64 y huella */
uint32_t ssh_b64(const uint8_t *d, uint32_t n, char *o, uint32_t cap, int relleno)
{
    static const char T[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    uint32_t k = 0;
    for (uint32_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)d[i] << 16 | (i + 1 < n ? (uint32_t)d[i + 1] << 8 : 0) | (i + 2 < n ? d[i + 2] : 0);
        char c[4] = { T[v >> 18 & 63], T[v >> 12 & 63], i + 1 < n ? T[v >> 6 & 63] : '=', i + 2 < n ? T[v & 63] : '=' };
        for (int j = 0; j < 4; j++) { if (c[j] == '=' && !relleno) break; if (k + 1 < cap) o[k++] = c[j]; }
    }
    if (cap) o[k < cap ? k : cap - 1] = 0;
    return k;
}
void ssh_huella_de(const uint8_t *blob, uint32_t n, char out[64])
{
    uint8_t h[32]; sha256(blob, n, h);
    cp(out, "SHA256:", 7);
    ssh_b64(h, 32, out + 7, 64 - 7, 0);
}
void ssh_linea_publica(const uint8_t pub[32], const char *com, char *o, uint32_t cap)
{
    uint8_t blob[51]; pbe32(blob, 11); cp(blob + 4, "ssh-ed25519", 11); pbe32(blob + 15, 32); cp(blob + 19, pub, 32);
    uint32_t k = 0; const char *a = "ssh-ed25519 ";
    while (*a && k + 1 < cap) o[k++] = *a++;
    k += ssh_b64(blob, 51, o + k, cap - k, 1);
    if (com && *com && k + 2 < cap) { o[k++] = ' '; while (*com && k + 1 < cap) o[k++] = *com++; }
    if (cap) o[k < cap ? k : cap - 1] = 0;
}

/* ---------------------------------------------------------------- paquetes */
static int lee_mas(struct ssh *s, uint32_t quiero, uint32_t ms)       /* hasta tener `quiero` bytes en rb. 0 bien, -1 plazo, -2 cerrado/error */
{
    uint64_t t0 = s->io.now();
    while (s->rn < quiero) {
        if (quiero > s->rcap) {
            uint32_t c = s->rcap ? s->rcap : 4096; while (c < quiero) c *= 2;
            uint8_t *q = (uint8_t *)kmalloc(c); if (!q) { error(s, "sin memoria", 0); return -2; }
            if (s->rb) { cp(q, s->rb, s->rn); kfree(s->rb); }
            s->rb = q; s->rcap = c;
        }
        uint64_t pasado = s->io.now() - t0;
        if (pasado >= ms) return -1;
        uint32_t lim = s->rcap - s->rn; if (lim > 65536) lim = 65536;
        int r = s->io.recv(s->io.c, s->rb + s->rn, lim, (uint32_t)(ms - pasado));
        if (r == 0) continue;
        if (r < 0) { error(s, r == -1 ? "el servidor cerr\303\263 la conexi\303\263n" : "la conexi\303\263n fall\303\263", 0); return -2; }
        s->rn += (uint32_t)r;
    }
    return 0;
}
static void consume(struct ssh *s, uint32_t n) { mv(s->rb, s->rb + n, s->rn - n); s->rn -= n; }
static int pk_hueco(struct ssh *s, uint32_t n)
{
    if (n <= s->pk_cap) return 0;
    uint32_t c = s->pk_cap ? s->pk_cap : 4096; while (c < n) c *= 2;
    uint8_t *q = (uint8_t *)kmalloc(c); if (!q) { error(s, "sin memoria", 0); return -1; }
    if (s->pk) kfree(s->pk);
    s->pk = q; s->pk_cap = c; return 0;
}
static void ctr(uint8_t *rk, uint8_t iv[16], uint8_t *d, uint32_t n)            /* n multiplo de 16 */
{
    uint8_t ks[16];
    for (uint32_t i = 0; i < n; i += 16) {
        aes128_encrypt((const struct aes128 *)rk, iv, ks);
        for (int j = 0; j < 16; j++) d[i + j] ^= ks[j];
        for (int j = 15; j >= 0; j--) if (++iv[j]) break;
    }
}
static void gcm_sig(uint8_t iv[12]) { for (int j = 11; j >= 4; j--) if (++iv[j]) break; }
static int envia_pkt(struct ssh *s, const uint8_t *pl, uint32_t n)
{
    uint32_t blk = s->tx_on ? 16 : 8;
    uint32_t base = s->tx_on && s->tx_gcm ? 1 + n : 4 + 1 + n;            /* en GCM la longitud no entra en los bloques */
    uint32_t pad = blk - base % blk; if (pad < 4) pad += blk;
    uint32_t len = 1 + n + pad, tot = 4 + len + (s->tx_on ? (s->tx_gcm ? 16 : 32) : 0);
    if (n > SSH_PKT_MAX || pk_hueco(s, tot + 4)) return -1;
    uint8_t *p = s->pk + 4;                                           /* pk[0..3]: el numero de secuencia (para el MAC) */
    pbe32(p, len); p[4] = (uint8_t)pad; cp(p + 5, pl, n); s->io.rng(p + 5 + n, pad);
    if (!s->tx_on) {}
    else if (s->tx_gcm) {
        uint8_t tag[16];
        gcm128_seal(s->k_tx, s->iv_tx, p, 4, p + 4, len, p + 4, tag);
        cp(p + 4 + len, tag, 16); gcm_sig(s->iv_tx);
    } else {
        pbe32(s->pk, s->seq_tx);
        uint8_t mac[32]; hmac_sha256(s->mac_tx, 32, s->pk, 4 + 4 + len, mac);
        ctr(s->rk_tx, s->iv_tx, p, 4 + len);
        cp(p + 4 + len, mac, 32);
    }
    s->seq_tx++;
    if (s->io.send(s->io.c, p, tot)) { error(s, "no se pudo enviar", 0); return -1; }
    return 0;
}
static int envia_bw(struct ssh *s, struct bw *b) { int r = b->err ? -1 : envia_pkt(s, b->p, b->n); if (b->err) error(s, "sin memoria", 0); bw_libera(b); return r; }
/* un paquete: *pl apunta al contenido (dentro de s->pk). 0 bien, -1 plazo, -2 error */
static int recibe_pkt(struct ssh *s, const uint8_t **pl, uint32_t *n, uint32_t ms)
{
    uint32_t len, tot, mlen = s->rx_on ? (s->rx_gcm ? 16 : 32) : 0;
    int r;
    if (!s->rx_on || s->rx_gcm) {
        if ((r = lee_mas(s, 4, ms))) return r;
        len = be32(s->rb);
        if (len < 5 || len > SSH_PKT_MAX || (s->rx_on && len % 16)) { error(s, "paquete con longitud imposible", 0); return -2; }
        tot = 4 + len + mlen;
        if ((r = lee_mas(s, tot, ms))) return r;
        if (pk_hueco(s, tot + 4)) return -2;
        uint8_t *p = s->pk + 4;
        if (s->rx_on) {
            if (gcm128_open(s->k_rx, s->iv_rx, s->rb, 4, s->rb + 4, len, s->rb + 4 + len, p + 4)) { error(s, "paquete alterado (GCM)", 0); return -2; }
            gcm_sig(s->iv_rx); cp(p, s->rb, 4);
        } else cp(p, s->rb, 4 + len);
        consume(s, tot);
    } else {
        /* CTR: el primer bloque dice la longitud; se descifra una vez y se guarda en pk */
        if ((r = lee_mas(s, 16, ms))) return r;
        if (pk_hueco(s, 64)) return -2;
        uint8_t prim[16]; cp(prim, s->rb, 16);
        uint8_t ivg[16]; cp(ivg, s->iv_rx, 16);
        ctr(s->rk_rx, ivg, prim, 16);
        len = be32(prim);
        if (len < 12 || len > SSH_PKT_MAX || (len + 4) % 16) { error(s, "paquete con longitud imposible", 0); return -2; }
        tot = 4 + len + mlen;
        if ((r = lee_mas(s, tot, ms))) return r;
        if (pk_hueco(s, tot + 4)) return -2;
        uint8_t *p = s->pk + 4;
        cp(p, s->rb, 4 + len);
        ctr(s->rk_rx, s->iv_rx, p, 4 + len);
        pbe32(s->pk, s->seq_rx);
        uint8_t mac[32]; hmac_sha256(s->mac_rx, 32, s->pk, 4 + 4 + len, mac);
        uint32_t d = 0; for (int i = 0; i < 32; i++) d |= (uint32_t)(mac[i] ^ s->rb[4 + len + i]);
        if (d) { error(s, "paquete alterado (MAC)", 0); return -2; }
        consume(s, tot);
    }
    s->seq_rx++;
    uint8_t *p = s->pk + 4;
    uint32_t pad = p[4];
    if (pad < 4 || pad + 1 > len) { error(s, "relleno imposible", 0); return -2; }
    *pl = p + 5; *n = len - pad - 1;
    if (!*n) { error(s, "paquete vacio", 0); return -2; }
    return 0;
}

/* ---------------------------------------------------------------- intercambio de claves */
static const char KEX_C[] = "curve25519-sha256,curve25519-sha256@libssh.org,kex-strict-c-v00@openssh.com";
static const char HK_C[] = "ssh-ed25519,ecdsa-sha2-nistp256,rsa-sha2-512,rsa-sha2-256";
static const char ENC_C[] = "aes128-gcm@openssh.com,aes128-ctr";
static const char MAC_C[] = "hmac-sha2-256";
/* el primero de la lista del cliente que este en la del servidor; -1 ninguno. Devuelve su posicion en la lista del cliente */
static int elige(const char *cli, const uint8_t *srv, uint32_t sn)
{
    int idx = 0;
    for (const char *a = cli; *a; idx++) {
        const char *e = a; while (*e && *e != ',') e++;
        uint32_t L = (uint32_t)(e - a);
        for (uint32_t i = 0; i < sn; ) {
            uint32_t j = i; while (j < sn && srv[j] != ',') j++;
            if (j - i == L) { uint32_t k = 0; while (k < L && srv[i + k] == (uint8_t)a[k]) k++; if (k == L) return idx; }
            i = j + 1;
        }
        a = *e ? e + 1 : e;
    }
    return -1;
}
static int tiene_nombre(const uint8_t *l, uint32_t n, const char *nombre) { uint32_t L = sl(nombre); for (uint32_t i = 0; i < n; ) { uint32_t j = i; while (j < n && l[j] != ',') j++; if (j - i == L) { uint32_t k = 0; while (k < L && l[i + k] == (uint8_t)nombre[k]) k++; if (k == L) return 1; } i = j + 1; } return 0; }
static int kexinit_propio(struct ssh *s)
{
    struct bw b = { 0 };
    uint8_t cookie[16]; s->io.rng(cookie, 16);
    bw_u8(&b, M_KEXINIT); bw_raw(&b, cookie, 16);
    bw_cstr(&b, KEX_C); bw_cstr(&b, HK_C); bw_cstr(&b, ENC_C); bw_cstr(&b, ENC_C); bw_cstr(&b, MAC_C); bw_cstr(&b, MAC_C);
    bw_cstr(&b, "none"); bw_cstr(&b, "none"); bw_cstr(&b, ""); bw_cstr(&b, ""); bw_u8(&b, 0); bw_u32(&b, 0);
    if (b.err) { bw_libera(&b); error(s, "sin memoria", 0); return -1; }
    if (s->i_c) kfree(s->i_c);
    s->i_c = (uint8_t *)kmalloc(b.n); if (!s->i_c) { bw_libera(&b); error(s, "sin memoria", 0); return -1; }
    cp(s->i_c, b.p, b.n); s->i_c_n = b.n;
    return envia_bw(s, &b);
}
/* KEXINIT del servidor (pl, n): se negocia */
static int negocia(struct ssh *s, const uint8_t *pl, uint32_t n, int primera)
{
    struct br r = { pl, n, 17, 0 };
    uint32_t L[10]; const uint8_t *P[10];
    for (int i = 0; i < 10; i++) P[i] = br_str(&r, &L[i]);
    (void)br_u8(&r); (void)br_u32(&r);
    if (r.err) { error(s, "KEXINIT del servidor mal formado", 0); return -1; }
    if (s->i_s) kfree(s->i_s);
    s->i_s = (uint8_t *)kmalloc(n); if (!s->i_s) { error(s, "sin memoria", 0); return -1; }
    cp(s->i_s, pl, n); s->i_s_n = n;
    if (primera) s->estricto = tiene_nombre(P[0], L[0], "kex-strict-s-v00@openssh.com");
    int k = elige(KEX_C, P[0], L[0]);
    if (k < 0 || k > 1) { error(s, "el servidor no habla curve25519-sha256 (intercambio de claves)", 0); return -1; }
    int h = elige(HK_C, P[1], L[1]);
    if (h < 0) { error(s, "el servidor no tiene una clave Ed25519, ECDSA P-256 o RSA", 0); return -1; }
    s->hk_alg = h == 0 ? SSH_HK_ED25519 : h == 1 ? SSH_HK_P256 : h == 2 ? SSH_HK_RSA512 : SSH_HK_RSA256;
    int e1 = elige(ENC_C, P[2], L[2]), e2 = elige(ENC_C, P[3], L[3]);
    if (e1 < 0 || e2 < 0 || e1 != e2) { error(s, "el servidor no admite aes128-gcm ni aes128-ctr", 0); return -1; }
    s->gcm = e1 == 0;
    if (!s->gcm && (elige(MAC_C, P[4], L[4]) < 0 || elige(MAC_C, P[5], L[5]) < 0)) { error(s, "el servidor no admite hmac-sha2-256", 0); return -1; }
    if (elige("none", P[6], L[6]) < 0 || elige("none", P[7], L[7]) < 0) { error(s, "el servidor exige compresi\303\263n", 0); return -1; }
    return 0;
}
static void deriva(struct ssh *s, const uint8_t *K, uint32_t kn, const uint8_t H[32], char letra, uint8_t *out, uint32_t n)
{
    struct bw b = { 0 }; bw_mpint(&b, K, kn); bw_raw(&b, H, 32); bw_u8(&b, (uint8_t)letra); bw_raw(&b, s->sesion, 32);
    uint8_t h[32]; sha256(b.p, b.n, h);
    if (n > 32) n = 32;
    cp(out, h, n); cero(h, 32);
    bw_libera(&b);
}
static int firma_ok(struct ssh *s, const uint8_t *ks, uint32_t ksn, const uint8_t *sig, uint32_t sign, const uint8_t H[32])
{
    struct br k = { ks, ksn, 0, 0 }, g = { sig, sign, 0, 0 };
    uint32_t tl, gl; const uint8_t *t = br_str(&k, &tl), *gt = br_str(&g, &gl);
    uint32_t sl_; const uint8_t *sv = br_str(&g, &sl_);
    if (k.err || g.err) return 0;
    switch (s->hk_alg) {
    case SSH_HK_ED25519: {
        uint32_t pl; const uint8_t *pub = br_str(&k, &pl);
        if (k.err || !igual_n(t, tl, "ssh-ed25519") || !igual_n(gt, gl, "ssh-ed25519") || pl != 32 || sl_ != 64) return 0;
        cp(s->hk_tipo, "ssh-ed25519", 12);
        return ed25519_verifica(pub, H, 32, sv);
    }
    case SSH_HK_P256: {
        uint32_t cl, ql; const uint8_t *cv = br_str(&k, &cl), *q = br_str(&k, &ql);
        if (k.err || !igual_n(t, tl, "ecdsa-sha2-nistp256") || !igual_n(cv, cl, "nistp256") || !igual_n(gt, gl, "ecdsa-sha2-nistp256")) return 0;
        struct br rs = { sv, sl_, 0, 0 }; uint32_t rl, ssl; const uint8_t *rr = br_str(&rs, &rl), *ss = br_str(&rs, &ssl);
        if (rs.err) return 0;
        uint8_t hh[32]; sha256(H, 32, hh);
        cp(s->hk_tipo, "ecdsa-sha2-nistp256", 20);
        return x509_ssh_p256(q, ql, hh, rr, rl, ss, ssl);
    }
    default: {
        uint32_t el, nl; const uint8_t *e = br_str(&k, &el), *nn = br_str(&k, &nl);
        int s512 = s->hk_alg == SSH_HK_RSA512;
        if (k.err || !igual_n(t, tl, "ssh-rsa") || !igual_n(gt, gl, s512 ? "rsa-sha2-512" : "rsa-sha2-256")) return 0;
        uint8_t hh[64]; if (s512) sha512(H, 32, hh); else sha256(H, 32, hh);
        cp(s->hk_tipo, "ssh-rsa", 8);
        return x509_ssh_rsa(nn, nl, e, el, s512, hh, sv, sl_);
    }
    }
}
/* el intercambio desde que ya se tienen los dos KEXINIT */
static int kex(struct ssh *s, uint32_t ms)
{
    int inicial = !s->hay_sesion;
    uint8_t priv[32], pub[32]; s->io.rng(priv, 32); x25519_base(pub, priv);
    struct bw b = { 0 }; bw_u8(&b, M_ECDH_INIT); bw_str(&b, pub, 32);
    if (envia_bw(s, &b)) return -1;
    const uint8_t *pl; uint32_t n; int r;
    for (;;) {
        if ((r = recibe_pkt(s, &pl, &n, ms))) { if (r == -1) error(s, "el servidor no termina el intercambio de claves", 0); return -1; }
        if (pl[0] == M_ECDH_REPLY) break;
        if (s->estricto && inicial) { error(s, "mensaje inesperado en el intercambio (strict KEX)", 0); return -1; }
        if (pl[0] == M_IGNORE || pl[0] == M_DEBUG) continue;
        error(s, "mensaje inesperado en el intercambio de claves", 0); return -1;
    }
    struct br rd = { pl, n, 1, 0 };
    uint32_t ksn, qn, sgn; const uint8_t *ks = br_str(&rd, &ksn), *q = br_str(&rd, &qn), *sg = br_str(&rd, &sgn);
    if (rd.err || qn != 32 || ksn > sizeof s->hk_blob) { error(s, "respuesta del intercambio mal formada", 0); return -1; }
    uint8_t K[32]; x25519(K, priv, q); cero(priv, 32);
    { uint8_t z = 0; for (int i = 0; i < 32; i++) z |= K[i]; if (!z) { error(s, "clave compartida nula", 0); return -1; } }
    /* H */
    struct bw h = { 0 };
    bw_cstr(&h, V_C); bw_cstr(&h, s->v_s); bw_str(&h, s->i_c, s->i_c_n); bw_str(&h, s->i_s, s->i_s_n);
    bw_str(&h, ks, ksn); bw_str(&h, pub, 32); bw_str(&h, q, 32);
    bw_mpint(&h, K, 32);                                              /* RFC 8731: los 32 bytes tal cual, como entero sin signo */
    if (h.err) { bw_libera(&h); error(s, "sin memoria", 0); return -1; }
    uint8_t H[32]; sha256(h.p, h.n, H); bw_libera(&h);
    if (s->hay_sesion) {
        /* renegociacion: la clave del servidor no puede cambiar */
        if (ksn != s->hk_n) { error(s, "la clave del servidor ha cambiado en la renegociaci\303\263n", 0); return -1; }
        for (uint32_t i = 0; i < ksn; i++) if (ks[i] != s->hk_blob[i]) { error(s, "la clave del servidor ha cambiado en la renegociaci\303\263n", 0); return -1; }
    }
    if (!firma_ok(s, ks, ksn, sg, sgn, H)) { error(s, "la firma del servidor no es v\303\241lida (\302\277alguien en medio?)", 0); return -1; }
    cp(s->hk_blob, ks, ksn); s->hk_n = ksn; ssh_huella_de(ks, ksn, s->huella);
    if (!s->hay_sesion) { cp(s->sesion, H, 32); s->hay_sesion = 1; }
    /* NEWKEYS */
    uint8_t nk = M_NEWKEYS;
    if (envia_pkt(s, &nk, 1)) return -1;
    uint8_t ivc[32], ivs[32], kc[32], ksv[32], mc[32], msv[32];
    deriva(s, K, 32, H, 'A', ivc, 32); deriva(s, K, 32, H, 'B', ivs, 32); deriva(s, K, 32, H, 'C', kc, 32);
    deriva(s, K, 32, H, 'D', ksv, 32); deriva(s, K, 32, H, 'E', mc, 32); deriva(s, K, 32, H, 'F', msv, 32);
    cero(K, 32);
    cp(s->k_tx, kc, 16); cp(s->iv_tx, ivc, 16); cp(s->mac_tx, mc, 32); aes128_init((struct aes128 *)s->rk_tx, s->k_tx);
    s->tx_on = 1; s->tx_gcm = s->gcm;
    if (s->estricto) s->seq_tx = 0;
    for (;;) {
        if ((r = recibe_pkt(s, &pl, &n, ms))) { if (r == -1) error(s, "el servidor no confirma las claves nuevas", 0); return -1; }
        if (pl[0] == M_NEWKEYS) break;
        if (s->estricto && inicial) { error(s, "mensaje inesperado antes de NEWKEYS", 0); return -1; }
        if (pl[0] == M_IGNORE || pl[0] == M_DEBUG) continue;
        error(s, "mensaje inesperado antes de NEWKEYS", 0); return -1;
    }
    cp(s->k_rx, ksv, 16); cp(s->iv_rx, ivs, 16); cp(s->mac_rx, msv, 32); aes128_init((struct aes128 *)s->rk_rx, s->k_rx);
    s->rx_on = 1; s->rx_gcm = s->gcm;
    if (s->estricto) s->seq_rx = 0;
    cero(ivc, 32); cero(ivs, 32); cero(kc, 32); cero(ksv, 32); cero(mc, 32); cero(msv, 32);
    return 0;
}
int ssh_conecta(struct ssh *s, const struct ssh_io *io, uint32_t ms)
{
    struct ssh_io guard = *io;
    cero(s, sizeof *s); s->io = guard; s->salida = -1;
    /* version: el servidor puede mandar lineas antes de la suya */
    { struct bw b = { 0 }; bw_raw(&b, V_C, sl(V_C)); bw_raw(&b, "\r\n", 2); int e = b.err || s->io.send(s->io.c, b.p, b.n); bw_libera(&b); if (e) { error(s, "no se pudo enviar", 0); return -1; } }
    for (int lineas = 0; ; lineas++) {
        if (lineas > 50) { error(s, "el servidor no habla SSH", 0); return -1; }
        uint32_t i = 0;
        for (;;) {
            if (i >= s->rn) { int r = lee_mas(s, s->rn + 1, ms); if (r) { if (r == -1) error(s, "el servidor no responde (\302\277es SSH?)", 0); return -1; } }
            if (s->rb[i] == '\n') break;
            if (++i > 255) { error(s, "linea de version demasiado larga", 0); return -1; }
        }
        uint32_t L = i; if (L && s->rb[L - 1] == '\r') L--;
        int es = L >= 8 && s->rb[0] == 'S' && s->rb[1] == 'S' && s->rb[2] == 'H' && s->rb[3] == '-';
        if (es) {
            if (!(L >= 8 && (igual_n(s->rb, 8, "SSH-2.0-") || (L >= 9 && igual_n(s->rb, 9, "SSH-1.99-"))))) { error(s, "el servidor solo habla SSH 1 (inseguro)", 0); return -1; }
            for (uint32_t k = 0; k < L; k++) s->v_s[k] = (char)s->rb[k];
            s->v_s[L] = 0; consume(s, i + 1);
            break;
        }
        consume(s, i + 1);
    }
    if (kexinit_propio(s)) return -1;
    const uint8_t *pl; uint32_t n;
    int r = recibe_pkt(s, &pl, &n, ms);
    if (r) { if (r == -1) error(s, "el servidor no manda KEXINIT", 0); return -1; }
    if (pl[0] != M_KEXINIT) { error(s, "el servidor no empieza por KEXINIT", 0); return -1; }
    if (negocia(s, pl, n, 1) || kex(s, ms)) return -1;
    return 0;
}

/* ---------------------------------------------------------------- mensajes durante la sesion */
static int rekey(struct ssh *s, const uint8_t *pl, uint32_t n, uint32_t ms)
{
    if (negocia(s, pl, n, 0) || kexinit_propio(s) || kex(s, ms)) return -1;
    return 0;
}
/* atiende lo que no es de autenticacion ni datos: 1 atendido, 0 no es de aqui, -1 error */
static int atiende(struct ssh *s, const uint8_t *pl, uint32_t n, uint32_t ms)
{
    struct br r = { pl, n, 1, 0 };
    switch (pl[0]) {
    case M_IGNORE: case M_DEBUG: case M_UNIMPL: case M_EXT_INFO: return 1;
    case M_DISCONNECT: { (void)br_u32(&r); uint32_t dl; const uint8_t *d = br_str(&r, &dl); char m[120]; uint32_t k = 0; for (; d && k < dl && k + 1 < sizeof m; k++) m[k] = (char)d[k]; m[k] = 0; error(s, "el servidor ha cortado: ", m); return -1; }
    case M_KEXINIT: return rekey(s, pl, n, ms) ? -1 : 1;
    case M_GLOBAL_REQ: { uint32_t nl; (void)br_str(&r, &nl); uint8_t wr = br_u8(&r); if (wr && !r.err) { uint8_t f = M_REQ_FAIL; if (envia_pkt(s, &f, 1)) return -1; } return 1; }
    case M_CH_OPEN: {                                                    /* el servidor quiere abrir un canal (agente, X11...): no */
        uint32_t tl; (void)br_str(&r, &tl); uint32_t emisor = br_u32(&r); if (r.err) return 1;
        struct bw b = { 0 }; bw_u8(&b, M_CH_OPEN_FAIL); bw_u32(&b, emisor); bw_u32(&b, 1); bw_cstr(&b, "no"); bw_cstr(&b, "");
        return envia_bw(s, &b) ? -1 : 1;
    }
    }
    return 0;
}

/* ---------------------------------------------------------------- entrar */
static int peticion(struct ssh *s, const char *usuario, const char *metodo, struct bw *b)
{
    (void)s;
    bw_u8(b, M_UA_REQ); bw_cstr(b, usuario); bw_cstr(b, "ssh-connection"); bw_cstr(b, metodo);
    return b->err;
}
static void pon_banner(struct ssh *s, const uint8_t *d, uint32_t n)
{
    if (n > 4096) n = 4096;
    uint8_t *q = (uint8_t *)kmalloc(s->banner_n + n + 1); if (!q) return;
    if (s->banner) { cp(q, s->banner, s->banner_n); kfree(s->banner); }
    cp(q + s->banner_n, d, n); s->banner_n += n; q[s->banner_n] = 0; s->banner = (char *)q;
}
/* respuesta a una peticion de entrada: 1 dentro, 0 fallo (metodos en s->metodos), -1 error; kbd: preguntas de keyboard-interactive */
static int respuesta(struct ssh *s, const char *clave, uint32_t ms)
{
    const uint8_t *pl; uint32_t n; int r;
    for (;;) {
        if ((r = recibe_pkt(s, &pl, &n, ms))) { if (r == -1) error(s, "el servidor no contesta al entrar", 0); return -1; }
        int a = atiende(s, pl, n, ms); if (a < 0) return -1; if (a) continue;
        struct br rd = { pl, n, 1, 0 };
        if (pl[0] == M_UA_OK) return 1;
        if (pl[0] == M_UA_BANNER) { uint32_t bl; const uint8_t *bt = br_str(&rd, &bl); if (!rd.err) pon_banner(s, bt, bl); continue; }
        if (pl[0] == M_UA_FAIL) { uint32_t ml; const uint8_t *m = br_str(&rd, &ml); uint32_t k = 0; for (; m && k < ml && k + 1 < sizeof s->metodos; k++) s->metodos[k] = (char)m[k]; s->metodos[k] = 0; return 0; }
        if (pl[0] == M_UA_INFO_REQ && clave) {                         /* keyboard-interactive: a cada pregunta oculta, la contrasena */
            uint32_t l1, l2, l3; (void)br_str(&rd, &l1); (void)br_str(&rd, &l2); (void)br_str(&rd, &l3);
            uint32_t np = br_u32(&rd); if (rd.err || np > 16) { error(s, "pregunta del servidor mal formada", 0); return -1; }
            struct bw b = { 0 }; bw_u8(&b, M_UA_INFO_RESP); bw_u32(&b, np);
            for (uint32_t i = 0; i < np; i++) { uint32_t pl2; (void)br_str(&rd, &pl2); uint8_t eco = br_u8(&rd); (void)eco; bw_cstr(&b, clave); }
            if (rd.err) { bw_libera(&b); error(s, "pregunta del servidor mal formada", 0); return -1; }
            if (envia_bw(s, &b)) return -1;
            continue;
        }
        error(s, "respuesta inesperada al entrar", 0); return -1;
    }
}
static int metodo(const struct ssh *s, const char *m) { return tiene_nombre((const uint8_t *)s->metodos, sl(s->metodos), m); }
int ssh_entra(struct ssh *s, const char *usuario, const uint8_t *semilla, const char *clave, uint32_t ms)
{
    struct bw b = { 0 }; const uint8_t *pl; uint32_t n; int r;
    if (!s->metodos[0]) {
        bw_u8(&b, M_SERVICE_REQ); bw_cstr(&b, "ssh-userauth");
        if (envia_bw(s, &b)) return SSH_AUTH_FALLO;
        for (;;) {
            if ((r = recibe_pkt(s, &pl, &n, ms))) { if (r == -1) error(s, "el servidor no acepta el servicio de entrada", 0); return SSH_AUTH_FALLO; }
            int a = atiende(s, pl, n, ms); if (a < 0) return SSH_AUTH_FALLO; if (a) continue;
            if (pl[0] == M_SERVICE_OK) break;
            error(s, "el servidor no acepta el servicio de entrada", 0); return SSH_AUTH_FALLO;
        }
        b = (struct bw){ 0 }; peticion(s, usuario, "none", &b);
        if (envia_bw(s, &b)) return SSH_AUTH_FALLO;
        r = respuesta(s, 0, ms); if (r < 0) return SSH_AUTH_FALLO; if (r) return SSH_AUTH_OK;
    }
    /* la clave de SOMA */
    if (semilla && metodo(s, "publickey")) {
        uint8_t pub[32]; ed25519_publica(semilla, pub);
        struct bw blob = { 0 }; bw_cstr(&blob, "ssh-ed25519"); bw_str(&blob, pub, 32);
        struct bw m = { 0 }; bw_str(&m, s->sesion, 32); peticion(s, usuario, "publickey", &m); bw_u8(&m, 1); bw_cstr(&m, "ssh-ed25519"); bw_str(&m, blob.p, blob.n);
        uint8_t sig[64]; int e = m.err || blob.err || ed25519_firma(semilla, m.p, m.n, sig);
        b = (struct bw){ 0 };
        if (!e) { peticion(s, usuario, "publickey", &b); bw_u8(&b, 1); bw_cstr(&b, "ssh-ed25519"); bw_str(&b, blob.p, blob.n);
                  struct bw sb = { 0 }; bw_cstr(&sb, "ssh-ed25519"); bw_str(&sb, sig, 64); bw_str(&b, sb.p, sb.n); bw_libera(&sb); }
        bw_libera(&m); bw_libera(&blob);
        if (e) { bw_libera(&b); error(s, "sin memoria", 0); return SSH_AUTH_FALLO; }
        if (envia_bw(s, &b)) return SSH_AUTH_FALLO;
        r = respuesta(s, 0, ms); if (r < 0) return SSH_AUTH_FALLO; if (r) return SSH_AUTH_OK;
    }
    int pw = metodo(s, "password"), kb = metodo(s, "keyboard-interactive");
    if (!pw && !kb) { error(s, metodo(s, "publickey") ? "el servidor solo deja entrar con clave: a\303\261ade la clave de SOMA a ~/.ssh/authorized_keys" : "el servidor no deja entrar con contrase\303\261a", 0); return SSH_AUTH_FALLO; }
    if (!clave || !clave[0]) return SSH_AUTH_PIDE_CLAVE;
    b = (struct bw){ 0 };
    if (pw) { peticion(s, usuario, "password", &b); bw_u8(&b, 0); bw_cstr(&b, clave); }
    else { peticion(s, usuario, "keyboard-interactive", &b); bw_cstr(&b, ""); bw_cstr(&b, ""); }
    if (envia_bw(s, &b)) return SSH_AUTH_FALLO;
    r = respuesta(s, clave, ms);
    if (r < 0) return SSH_AUTH_FALLO;
    if (r) return SSH_AUTH_OK;
    error(s, "usuario o contrase\303\261a incorrectos", 0);
    return SSH_AUTH_FALLO;
}

/* ---------------------------------------------------------------- el canal */
static int espera_canal(struct ssh *s, uint32_t ms, int quiero)        /* quiero: M_CH_OPEN_OK o M_CH_OK. 0 bien */
{
    const uint8_t *pl; uint32_t n; int r;
    for (;;) {
        if ((r = recibe_pkt(s, &pl, &n, ms))) { if (r == -1) error(s, "el servidor no contesta", 0); return -1; }
        int a = atiende(s, pl, n, ms); if (a < 0) return -1; if (a) continue;
        struct br rd = { pl, n, 1, 0 };
        if (pl[0] == M_CH_OPEN_OK && quiero == M_CH_OPEN_OK) {
            uint32_t yo = br_u32(&rd); s->ch_remoto = br_u32(&rd); s->win_remota = br_u32(&rd); s->maxpk_remoto = br_u32(&rd);
            if (rd.err || yo != 0) { error(s, "confirmaci\303\263n de canal mal formada", 0); return -1; }
            if (s->maxpk_remoto > SSH_TROZO) s->maxpk_remoto = SSH_TROZO;
            if (s->maxpk_remoto < 64) s->maxpk_remoto = 64;
            s->ch_abierto = 1; return 0;
        }
        if (pl[0] == M_CH_OPEN_FAIL) { error(s, "el servidor no abre la sesi\303\263n", 0); return -1; }
        if ((pl[0] == M_CH_OK || pl[0] == M_CH_FAIL) && quiero == M_CH_OK) { if (pl[0] == M_CH_FAIL) { error(s, "el servidor no acepta la petici\303\263n", 0); return -1; } return 0; }
        if (pl[0] == M_CH_WINDOW) { (void)br_u32(&rd); uint32_t k = br_u32(&rd); if (!rd.err) s->win_remota += k; continue; }
        if (pl[0] == M_CH_DATA || pl[0] == M_CH_EXT || pl[0] == M_CH_REQ || pl[0] == M_UA_BANNER) continue;   /* raro antes de tiempo: se ignora */
        error(s, "mensaje inesperado al abrir la sesi\303\263n", 0); return -1;
    }
}
int ssh_sesion(struct ssh *s, const char *term, int cols, int filas, const char *exec, uint32_t ms)
{
    struct bw b = { 0 };
    bw_u8(&b, M_CH_OPEN); bw_cstr(&b, "session"); bw_u32(&b, 0); bw_u32(&b, SSH_VENTANA); bw_u32(&b, SSH_TROZO);
    if (envia_bw(s, &b) || espera_canal(s, ms, M_CH_OPEN_OK)) return -1;
    s->win_local = SSH_VENTANA;
    if (!exec || cols > 0) {
        b = (struct bw){ 0 };
        bw_u8(&b, M_CH_REQ); bw_u32(&b, s->ch_remoto); bw_cstr(&b, "pty-req"); bw_u8(&b, 1);
        bw_cstr(&b, term && *term ? term : "xterm-256color"); bw_u32(&b, (uint32_t)(cols > 0 ? cols : 80)); bw_u32(&b, (uint32_t)(filas > 0 ? filas : 24)); bw_u32(&b, 0); bw_u32(&b, 0);
        { uint8_t modos[] = { 3, 0, 0, 0, 127, 53, 0, 0, 0, 1, 0 }; bw_str(&b, modos, sizeof modos); }   /* VERASE=127, ECHO=1, fin */
        if (envia_bw(s, &b) || espera_canal(s, ms, M_CH_OK)) return -1;
    }
    b = (struct bw){ 0 };
    bw_u8(&b, M_CH_REQ); bw_u32(&b, s->ch_remoto);
    if (exec) { bw_cstr(&b, "exec"); bw_u8(&b, 1); bw_cstr(&b, exec); } else { bw_cstr(&b, "shell"); bw_u8(&b, 1); }
    if (envia_bw(s, &b) || espera_canal(s, ms, M_CH_OK)) return -1;
    return 0;
}
int ssh_envia(struct ssh *s, const uint8_t *d, uint32_t n, uint32_t ms)
{
    (void)ms;
    if (!s->ch_abierto || s->ch_cerrado) return -1;
    uint32_t hecho = 0;
    while (hecho < n && s->win_remota) {
        uint32_t k = n - hecho; if (k > s->win_remota) k = s->win_remota; if (k > s->maxpk_remoto) k = s->maxpk_remoto;
        struct bw b = { 0 }; bw_u8(&b, M_CH_DATA); bw_u32(&b, s->ch_remoto); bw_str(&b, d + hecho, k);
        if (envia_bw(s, &b)) return -1;
        s->win_remota -= k; hecho += k;
    }
    return (int)hecho;
}
static int saca_pend(struct ssh *s, uint8_t *o, uint32_t cap)
{
    uint32_t k = s->pend_n - s->pend_off; if (k > cap) k = cap;
    cp(o, s->pend + s->pend_off, k); s->pend_off += k;
    if (s->pend_off >= s->pend_n) { s->pend_n = s->pend_off = 0; }
    return (int)k;
}
int ssh_lee(struct ssh *s, uint8_t *o, uint32_t cap, uint32_t ms)
{
    if (s->pend_n > s->pend_off) return saca_pend(s, o, cap);
    if (s->ch_cerrado) return -1;
    uint64_t t0 = s->io.now();
    for (;;) {
        uint64_t pasado = s->io.now() - t0;
        uint32_t quedan = pasado >= ms ? 0 : (uint32_t)(ms - pasado);
        if (!quedan && s->rn == 0) return 0;
        const uint8_t *pl; uint32_t n;
        int r = recibe_pkt(s, &pl, &n, quedan ? quedan : 1);
        if (r == -1) return 0;
        if (r) return -2;
        int a = atiende(s, pl, n, 30000); if (a < 0) return -2; if (a) continue;
        struct br rd = { pl, n, 1, 0 };
        uint32_t canal = br_u32(&rd);
        if (rd.err || (pl[0] >= M_CH_WINDOW && pl[0] <= M_CH_FAIL && canal != 0)) { if (pl[0] >= M_CH_WINDOW && pl[0] <= M_CH_FAIL) { error(s, "mensaje de un canal que no existe", 0); return -2; } }
        switch (pl[0]) {
        case M_CH_WINDOW: { uint32_t k = br_u32(&rd); if (!rd.err) { uint64_t w = (uint64_t)s->win_remota + k; s->win_remota = w > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)w; } continue; }
        case M_CH_DATA: case M_CH_EXT: {
            if (pl[0] == M_CH_EXT) (void)br_u32(&rd);
            uint32_t dl; const uint8_t *d = br_str(&rd, &dl);
            if (rd.err || dl > SSH_TROZO || dl > s->win_local) { error(s, "el servidor manda m\303\241s datos de los permitidos", 0); return -2; }
            s->win_local -= dl; s->bytes_rx += dl;
            if (s->win_local < SSH_VENTANA / 2) {
                struct bw b = { 0 }; bw_u8(&b, M_CH_WINDOW); bw_u32(&b, s->ch_remoto); bw_u32(&b, SSH_VENTANA - s->win_local);
                if (envia_bw(s, &b)) return -2;
                s->win_local = SSH_VENTANA;
            }
            if (!dl) continue;
            uint32_t k = dl < cap ? dl : cap;
            cp(o, d, k);
            if (k < dl) {
                if (!s->pend) s->pend = (uint8_t *)kmalloc(SSH_TROZO);
                if (!s->pend) { error(s, "sin memoria", 0); return -2; }
                cp(s->pend, d + k, dl - k); s->pend_n = dl - k; s->pend_off = 0;
            }
            return (int)k;
        }
        case M_CH_EOF: s->ch_eof = 1; continue;
        case M_CH_CLOSE: {
            if (!s->ch_cerrado) { struct bw b = { 0 }; bw_u8(&b, M_CH_CLOSE); bw_u32(&b, s->ch_remoto); (void)envia_bw(s, &b); }
            s->ch_cerrado = 1; return -1;
        }
        case M_CH_REQ: {
            uint32_t tl; const uint8_t *t = br_str(&rd, &tl); uint8_t wr = br_u8(&rd);
            if (rd.err) continue;
            if (igual_n(t, tl, "exit-status")) { uint32_t v = br_u32(&rd); if (!rd.err) s->salida = (int32_t)v; }
            if (wr) { struct bw b = { 0 }; bw_u8(&b, M_CH_FAIL); bw_u32(&b, s->ch_remoto); if (envia_bw(s, &b)) return -2; }
            continue;
        }
        case M_CH_OK: case M_CH_FAIL: case M_UA_BANNER: case M_UA_OK: continue;
        default: {
            uint8_t u[5] = { M_UNIMPL, 0, 0, 0, 0 }; pbe32(u + 1, s->seq_rx - 1);
            if (envia_pkt(s, u, 5)) return -2;
            continue;
        }
        }
    }
}
int ssh_tamano(struct ssh *s, int cols, int filas)
{
    if (!s->ch_abierto || s->ch_cerrado || cols < 2 || filas < 2) return -1;
    struct bw b = { 0 };
    bw_u8(&b, M_CH_REQ); bw_u32(&b, s->ch_remoto); bw_cstr(&b, "window-change"); bw_u8(&b, 0);
    bw_u32(&b, (uint32_t)cols); bw_u32(&b, (uint32_t)filas); bw_u32(&b, 0); bw_u32(&b, 0);
    return envia_bw(s, &b);
}
void ssh_cierra(struct ssh *s)
{
    if (s->ch_abierto && !s->ch_cerrado) {
        struct bw b = { 0 }; bw_u8(&b, M_CH_EOF); bw_u32(&b, s->ch_remoto); (void)envia_bw(s, &b);
        b = (struct bw){ 0 }; bw_u8(&b, M_CH_CLOSE); bw_u32(&b, s->ch_remoto); (void)envia_bw(s, &b);
        s->ch_cerrado = 1;
    }
    if (s->tx_on) { struct bw b = { 0 }; bw_u8(&b, M_DISCONNECT); bw_u32(&b, 11); bw_cstr(&b, "adios"); bw_cstr(&b, ""); (void)envia_bw(s, &b); }
}
void ssh_libera(struct ssh *s)
{
    if (s->rb) kfree(s->rb);
    if (s->pk) { cero(s->pk, s->pk_cap); kfree(s->pk); }
    if (s->i_c) kfree(s->i_c);
    if (s->i_s) kfree(s->i_s);
    if (s->banner) kfree(s->banner);
    if (s->pend) kfree(s->pend);
    struct ssh_io io = s->io;
    cero(s, sizeof *s); s->io = io;
}
