/* SOMA_590_BLUETOOTH_LE: c1 y s1 con los vectores de la especificacion (Core 5.x, Vol 3, Parte H, 2.2.3 y 2.2.4) y los Report Map
 * de un teclado normal, uno con Report ID y otro sin byte reservado. */
#include <stdio.h>
#include <string.h>
#include "soma_test.h"
#include "bt_le.h"
#include "hid_proto.h"
#include "x509.h"
static void hexle(const char *h, uint8_t *o, int n) { for (int i = 0; i < n; i++) { unsigned v; sscanf(h + 2 * (n - 1 - i), "%2x", &v); o[i] = (uint8_t)v; } }   /* MSB en el texto -> LSB primero */
static uint8_t want2[64];
int main(void)
{
    uint8_t k[16] = { 0 }, r[16], preq[7], pres[7], ia[6], ra[6], out[16], want[16];
    hexle("5783D52156AD6F0E6388274EC6702EE0", r, 16); hexle("07071000000101", preq, 7); hexle("05000800000302", pres, 7);
    hexle("A1A2A3A4A5A6", ia, 6); hexle("B1B2B3B4B5B6", ra, 6);
    bt_c1(k, r, preq, pres, 1, ia, 0, ra, out);
    hexle("1E1E3FEF878988EAD2A74DC5BEF13B86", want, 16);
    CHECK(!memcmp(out, want, 16));
    uint8_t r1[16], r2[16];
    hexle("000F0E0D0C0B0A091122334455667788", r1, 16); hexle("010203040506070899AABBCCDDEEFF00", r2, 16);
    bt_s1(k, r1, r2, out);
    hexle("9A1FE1F0E8B0F49B5B4216AE796DA062", want, 16);
    CHECK(!memcmp(out, want, 16));
    /* teclado boot sin Report ID */
    static const uint8_t kb[] = { 0x05,0x01,0x09,0x06,0xA1,0x01,0x05,0x07,0x19,0xE0,0x29,0xE7,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,
        0x95,0x01,0x75,0x08,0x81,0x01,0x95,0x06,0x75,0x08,0x15,0x00,0x25,0x65,0x05,0x07,0x19,0x00,0x29,0x65,0x81,0x00,0xC0 };
    struct bt_kbd_map m; uint8_t boot[8];
    CHECK(bt_kbd_map_parse(kb, sizeof kb, &m) && !m.has_id && m.mod_off == 0 && m.keys_off == 16 && m.keys_n == 6 && m.bytes == 8);
    { uint8_t rep[8] = { 0x02, 0, 0x04, 0x05, 0, 0, 0, 0 }; CHECK(bt_kbd_boot(&m, rep, 8, boot) && boot[0] == 2 && boot[2] == 4 && boot[3] == 5); }
    CHECK(!bt_kbd_boot(&m, boot, 3, boot));
    /* con Report ID 1, sin byte reservado, y un raton con ID 2 en el mismo mapa */
    static const uint8_t kb2[] = { 0x05,0x01,0x09,0x06,0xA1,0x01,0x85,0x01,0x05,0x07,0x19,0xE0,0x29,0xE7,0x75,0x01,0x95,0x08,0x81,0x02,
        0x95,0x06,0x75,0x08,0x19,0x00,0x29,0xFF,0x81,0x00,0xC0,
        0x05,0x01,0x09,0x02,0xA1,0x01,0x85,0x02,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x03,0x75,0x01,0x95,0x03,0x81,0x02,0x95,0x05,0x81,0x01,
        0x05,0x01,0x09,0x30,0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x03,0x81,0x06,0xC0,0xC0 };
    CHECK(bt_kbd_map_parse(kb2, sizeof kb2, &m) && m.has_id && m.id == 1 && m.mod_off == 0 && m.keys_off == 8 && m.bytes == 7);
    { uint8_t rep[7] = { 0x01, 0x1E, 0, 0, 0, 0, 0 }; CHECK(bt_kbd_boot(&m, rep, 7, boot) && boot[0] == 1 && boot[2] == 0x1E && boot[1] == 0); }
    struct hid_mouse_map mm; CHECK(hid_mouse_map_parse(kb2, sizeof kb2, &mm) && mm.has_id && mm.id == 2 && mm.w_sz == 8);
    /* basura: no revienta */
    for (int s = 0; s < 2000; s++) { uint8_t g[64]; for (int i = 0; i < 64; i++) g[i] = (uint8_t)(s * 131 + i * 17 + (s >> 3)); (void)bt_kbd_map_parse(g, (uint32_t)(s % 65), &m); }
    CHECK(!bt_kbd_map_parse(kb, 3, &m));
    /* SOMA_591_BLUETOOTH_SC: AES-CMAC (RFC 4493), f4, f5, f6 (Apendice D) y la clave de depuracion P-256 de SMP */
    { uint8_t hb[64];
#define HX(s, o, n) do { for (int _i = 0; _i < (n); _i++) { unsigned _v; sscanf((s) + 2 * _i, "%2x", &_v); (o)[_i] = (uint8_t)_v; } } while (0)
      uint8_t ck[16], cm[16]; HX("2b7e151628aed2a6abf7158809cf4f3c", ck, 16);
      bt_cmac(ck, cm, 0, out); HX("bb1d6929e95937287fa37d129b756746", want, 16); CHECK(!memcmp(out, want, 16));
      HX("6bc1bee22e409f96e93d7e117393172a", cm, 16); bt_cmac(ck, cm, 16, out); HX("070a16b46b4d4144f79bdd9dd04a287c", want, 16); CHECK(!memcmp(out, want, 16));
      uint8_t u[32], v[32], x[16], w[32], n2[16], a1[7], a2[7], mk[16], lt[16], rr[16], io[3];
      HX("20b003d2f297be2c5e2c83a7e9f9a5b9eff49111acf4fddbcc0301480e359de6", u, 32); HX("55188b3d32f6bb9a900afcfbeed4e72a59cb9ac2f19d7cfb6b4fdd49f47fc5fd", v, 32);
      HX("d5cb8454d177733effffb2ec712baeab", x, 16);
      bt_f4(u, v, x, 0, out); HX("f2c916f107a9bd1cf1eda1bea974872d", want, 16); CHECK(!memcmp(out, want, 16));
      HX("ec0234a357c8ad05341010a60a397d9b99796b13b4f866f1868d34f373bfa698", w, 32); HX("a6e8e7cc25a75f6e216583f7ff3dc4cf", n2, 16);
      HX("0056123737bfce", a1, 7); HX("00a713702dcfc1", a2, 7);
      bt_f5(w, x, n2, a1, a2, mk, lt);
      HX("2965f176a1084a02fd3f6a20ce636e20", want, 16); CHECK(!memcmp(mk, want, 16));
      HX("6986791169d7cd23980522b594750a38", want, 16); CHECK(!memcmp(lt, want, 16));
      HX("12a3343bb453bb5408da42d20c2d0fc8", rr, 16); HX("010102", io, 3);
      bt_f6(mk, x, n2, rr, io, a1, a2, out); HX("e3c473989cd0e8c5d26c0b09da958f61", want, 16); CHECK(!memcmp(out, want, 16));
      uint8_t priv[32]; HX("3f49f6d4a3c55f3874c9b3e3d2103f504aff607beb40b7995899b8a6cd3c1abd", priv, 32);
      CHECK(x509_p256_mul(priv, 0, hb));
      HX("20b003d2f297be2c5e2c83a7e9f9a5b9eff49111acf4fddbcc0301480e359de6dc809c49652aeb6d63329abf5a52155c766345c28fed3024741c8ed01589d28b", want2, 64);
      CHECK(!memcmp(hb, want2, 64));
      /* ECDH: a*(b*G) == b*(a*G) */
      uint8_t pa[64], pb[64], s1v[64], s2v[64], kb[32]; for (int i = 0; i < 32; i++) kb[i] = (uint8_t)(i * 7 + 3);
      CHECK(x509_p256_mul(kb, 0, pb) && x509_p256_mul(priv, pb, s1v) && x509_p256_mul(priv, 0, pa) && x509_p256_mul(kb, pa, s2v) && !memcmp(s1v, s2v, 32));
      pb[63] ^= 1; CHECK(!x509_p256_mul(priv, pb, s1v));          /* fuera de la curva: no */
      uint8_t cero[32] = { 0 }; CHECK(!x509_p256_mul(cero, 0, s1v));
    }
    TEST_MAIN_END("bt_590");
}
