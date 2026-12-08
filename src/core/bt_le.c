/* SOMA_590_BLUETOOTH_LE: ver bt_le.h */
#include "bt_le.h"
#include "crypto.h"

static void rev(uint8_t *d, const uint8_t *s, int n) { for (int i = 0; i < n; i++) d[i] = s[n - 1 - i]; }
void bt_e(const uint8_t k[16], const uint8_t p[16], uint8_t out[16])
{
    uint8_t kk[16], pp[16], o[16]; struct aes128 a;
    rev(kk, k, 16); rev(pp, p, 16);
    aes128_init(&a, kk); aes128_encrypt(&a, pp, o);
    rev(out, o, 16);
    for (int i = 0; i < 16; i++) { kk[i] = 0; ((volatile uint8_t *)a.rk)[i] = 0; }
}
void bt_c1(const uint8_t k[16], const uint8_t r[16], const uint8_t preq[7], const uint8_t pres[7], uint8_t iat, const uint8_t ia[6],
           uint8_t rat, const uint8_t ra[6], uint8_t out[16])
{
    uint8_t p1[16], p2[16], t[16];
    p1[0] = iat; p1[1] = rat;
    for (int i = 0; i < 7; i++) { p1[2 + i] = preq[i]; p1[9 + i] = pres[i]; }
    for (int i = 0; i < 6; i++) { p2[i] = ra[i]; p2[6 + i] = ia[i]; }
    p2[12] = p2[13] = p2[14] = p2[15] = 0;
    for (int i = 0; i < 16; i++) t[i] = r[i] ^ p1[i];
    bt_e(k, t, t);
    for (int i = 0; i < 16; i++) t[i] ^= p2[i];
    bt_e(k, t, out);
}
void bt_s1(const uint8_t k[16], const uint8_t r1[16], const uint8_t r2[16], uint8_t out[16])
{
    uint8_t r[16];
    for (int i = 0; i < 8; i++) { r[i] = r2[i]; r[8 + i] = r1[i]; }     /* r1' || r2': los 64 bits bajos de cada uno */
    bt_e(k, r, out);
}

/* ------------------------------------------------------------------ SOMA_591: AES-CMAC (RFC 4493) y f4, f5, f6 */
static void dobla(uint8_t b[16]) { uint8_t c = b[0] >> 7; for (int i = 0; i < 15; i++) b[i] = (uint8_t)(b[i] << 1 | b[i + 1] >> 7); b[15] = (uint8_t)(b[15] << 1); if (c) b[15] ^= 0x87; }
void bt_cmac(const uint8_t k[16], const uint8_t *m, uint32_t n, uint8_t out[16])
{
    struct aes128 a; uint8_t l[16], z[16], x[16], y[16];
    aes128_init(&a, k);
    for (int i = 0; i < 16; i++) z[i] = 0;
    aes128_encrypt(&a, z, l);
    uint8_t k1[16], k2[16];
    for (int i = 0; i < 16; i++) k1[i] = l[i];
    dobla(k1); for (int i = 0; i < 16; i++) k2[i] = k1[i]; dobla(k2);
    uint32_t nb = n ? (n + 15) / 16 : 1; int completo = n && n % 16 == 0;
    for (int i = 0; i < 16; i++) x[i] = 0;
    for (uint32_t b = 0; b + 1 < nb; b++) { for (int i = 0; i < 16; i++) y[i] = x[i] ^ m[16 * b + i]; aes128_encrypt(&a, y, x); }
    uint8_t ult[16]; uint32_t r = n - 16 * (nb - 1);
    for (uint32_t i = 0; i < 16; i++) ult[i] = i < r ? m[16 * (nb - 1) + i] : (i == r ? 0x80 : 0);
    for (int i = 0; i < 16; i++) ult[i] ^= completo ? k1[i] : k2[i];
    for (int i = 0; i < 16; i++) y[i] = x[i] ^ ult[i];
    aes128_encrypt(&a, y, out);
    for (int i = 0; i < 176; i++) ((volatile uint8_t *)a.rk)[i] = 0;
}
void bt_f4(const uint8_t u[32], const uint8_t v[32], const uint8_t x[16], uint8_t z, uint8_t out[16])
{
    uint8_t m[65]; for (int i = 0; i < 32; i++) { m[i] = u[i]; m[32 + i] = v[i]; }
    m[64] = z; bt_cmac(x, m, 65, out);
}
void bt_f5(const uint8_t w[32], const uint8_t n1[16], const uint8_t n2[16], const uint8_t a1[7], const uint8_t a2[7], uint8_t mackey[16], uint8_t ltk[16])
{
    static const uint8_t SALT[16] = { 0x6C,0x88,0x83,0x91,0xAA,0xF5,0xA5,0x38,0x60,0x37,0x0B,0xDB,0x5A,0x60,0x83,0xBE };
    uint8_t t[16], m[53];
    bt_cmac(SALT, w, 32, t);
    m[1] = 'b'; m[2] = 't'; m[3] = 'l'; m[4] = 'e';
    for (int i = 0; i < 16; i++) { m[5 + i] = n1[i]; m[21 + i] = n2[i]; }
    for (int i = 0; i < 7; i++) { m[37 + i] = a1[i]; m[44 + i] = a2[i]; }
    m[51] = 0x01; m[52] = 0x00;
    m[0] = 0; bt_cmac(t, m, 53, mackey);
    m[0] = 1; bt_cmac(t, m, 53, ltk);
    for (int i = 0; i < 16; i++) t[i] = 0;
}
void bt_f6(const uint8_t w[16], const uint8_t n1[16], const uint8_t n2[16], const uint8_t r[16], const uint8_t io[3], const uint8_t a1[7],
           const uint8_t a2[7], uint8_t out[16])
{
    uint8_t m[65];
    for (int i = 0; i < 16; i++) { m[i] = n1[i]; m[16 + i] = n2[i]; m[32 + i] = r[i]; }
    for (int i = 0; i < 3; i++) m[48 + i] = io[i];
    for (int i = 0; i < 7; i++) { m[51 + i] = a1[i]; m[58 + i] = a2[i]; }
    bt_cmac(w, m, 65, out);
}

/* ------------------------------------------------------------------ teclado en un Report Map (como hid_mouse_map_parse) */
int bt_kbd_map_parse(const uint8_t *d, uint32_t n, struct bt_kbd_map *m)
{
    struct glob { uint16_t page; uint32_t rsize, rcount; uint8_t rid; } g = { 0, 0, 0, 0 }, pila[4];
    int np = 0, any_id = 0, mod_ok = 0, keys_ok = 0;
    uint32_t umin = 0, umax = 0, us1 = 0; int nu = 0;
    uint8_t ids[16]; uint16_t offs[16]; int nid = 0;
    struct bt_kbd_map r; uint8_t *z = (uint8_t *)&r; for (uint32_t i = 0; i < sizeof r; i++) z[i] = 0;
    uint8_t mod_id = 0, keys_id = 0;
    uint32_t i = 0;
    while (i < n) {
        uint8_t b = d[i];
        if (b == 0xFE) { if (i + 2 >= n) break; i += 3u + d[i + 1]; continue; }
        uint32_t sz = (b & 3u) == 3u ? 4u : (b & 3u), type = (b >> 2) & 3u, tag = b >> 4;
        if (i + 1 + sz > n) break;
        uint32_t u = 0; for (uint32_t k = 0; k < sz; k++) u |= (uint32_t)d[i + 1 + k] << (8 * k);
        i += 1 + sz;
        if (type == 1) {
            if (tag == 0) g.page = (uint16_t)u;
            else if (tag == 7) g.rsize = u;
            else if (tag == 8) { g.rid = (uint8_t)u; any_id = 1; }
            else if (tag == 9) g.rcount = u;
            else if (tag == 10 && np < 4) pila[np++] = g;
            else if (tag == 11 && np > 0) g = pila[--np];
        } else if (type == 2) {
            uint32_t full = sz == 4 ? u : ((uint32_t)g.page << 16 | u);
            if (tag == 0) { if (!nu) us1 = full; nu++; }
            else if (tag == 1) umin = full;
            else if (tag == 2) umax = full;
        } else if (type == 0) {
            if (tag == 8) {
                int slot = -1; for (int k = 0; k < nid; k++) if (ids[k] == g.rid) slot = k;
                if (slot < 0) { if (nid >= 16) return 0; slot = nid++; ids[slot] = g.rid; offs[slot] = 0; }
                uint32_t off = offs[slot];
                if (g.rsize == 0 || g.rsize > 32 || g.rcount > 64 || off + g.rsize * g.rcount > 8 * 64) return 0;
                if (!(u & 1)) {
                    uint32_t lo = umin ? umin : us1;
                    if (!mod_ok && g.rsize == 1 && g.rcount == 8 && lo == 0x000700E0u) { mod_ok = 1; mod_id = g.rid; r.mod_off = (uint16_t)off; }
                    else if (!keys_ok && g.rsize == 8 && g.rcount >= 1 && !(u & 2) && (lo >> 16) == 0x0007) {   /* matriz de teclas */
                        keys_ok = 1; keys_id = g.rid; r.keys_off = (uint16_t)off; r.keys_n = (uint8_t)(g.rcount > 6 ? 6 : g.rcount);
                    }
                }
                offs[slot] = (uint16_t)(off + g.rsize * g.rcount);
            }
            nu = 0; umin = umax = 0; us1 = 0;
        }
    }
    (void)umax;
    if (!keys_ok || (mod_ok && mod_id != keys_id)) return 0;
    r.ok = 1; r.has_id = (uint8_t)any_id; r.id = keys_id;
    if (!mod_ok) r.mod_off = 0xFFFF;
    for (int k = 0; k < nid; k++) if (ids[k] == keys_id) r.bytes = (uint16_t)((offs[k] + 7) / 8);
    *m = r;
    return 1;
}
int bt_kbd_boot(const struct bt_kbd_map *m, const uint8_t *r, uint32_t len, uint8_t out[8])
{
    if (!m->ok || len * 8u < (uint32_t)m->keys_off + 8u * m->keys_n) return 0;
    for (int i = 0; i < 8; i++) out[i] = 0;
    if (m->mod_off != 0xFFFF && m->mod_off + 8u <= len * 8u) {
        uint32_t o = m->mod_off;
        for (int b = 0; b < 8; b++) if (r[(o + b) >> 3] >> ((o + b) & 7) & 1) out[0] |= (uint8_t)(1u << b);
    }
    for (int k = 0; k < m->keys_n; k++) {
        uint32_t o = m->keys_off + 8u * k, v = 0;
        for (int b = 0; b < 8; b++) v |= (uint32_t)(r[(o + b) >> 3] >> ((o + b) & 7) & 1) << b;
        out[2 + k] = (uint8_t)v;
    }
    return 1;
}
