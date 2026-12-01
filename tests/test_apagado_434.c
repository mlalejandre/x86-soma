/* SOMA_434: el apagado S5 sin interprete (src/core/acpi_s5.c) y la rueda de los ratones USB (descriptor de informe, src/core/hid_proto.c) */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "acpi_s5.h"
#include "hid_proto.h"

static int g_n, g_mal;
#define CK(c) do { g_n++; if (!(c)) { g_mal++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)

static void p32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static void p64(uint8_t *p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }

int main(void)
{
    /* ---- FADT ---- */
    static uint8_t f[276]; memset(f, 0, sizeof f);
    memcpy(f, "FACP", 4); p32(f + 4, sizeof f); p32(f + 40, 0x7FF00000u); p32(f + 48, 0xB2); f[52] = 0xA0;
    p32(f + 56, 0x1800); p32(f + 64, 0x1804);
    struct s5_fadt o;
    CK(s5_fadt_parse(f, sizeof f, &o) == 0 && o.dsdt == 0x7FF00000u && o.smi_cmd == 0xB2 && o.acpi_enable == 0xA0);
    CK(o.pm1a.space == 1 && o.pm1a.addr == 0x1804 && o.pm1b.addr == 0 && o.evta.addr == 0x1800 && !o.hw_reduced && !o.sleep_ctl.addr);
    p64(f + 140, 0x1234567000ULL);                                         /* X_DSDT */
    f[172] = 1; f[173] = 16; p64(f + 176, 0x404);                          /* X_PM1a_CNT en E/S */
    f[184] = 0; f[185] = 16; p64(f + 188, 0xFED80000ULL);                  /* X_PM1b_CNT en memoria */
    p32(f + 112, 1u << 20); f[244] = 1; f[245] = 8; p64(f + 248, 0x408);   /* hardware-reduced con SLEEP_CONTROL */
    CK(s5_fadt_parse(f, sizeof f, &o) == 0 && o.dsdt == 0x1234567000ULL && o.pm1a.addr == 0x404 && o.pm1b.space == 0 && o.pm1b.addr == 0xFED80000ULL);
    CK(o.hw_reduced && o.sleep_ctl.addr == 0x408 && o.sleep_ctl.space == 1);
    CK(s5_fadt_parse(f, 100, &o) != 0);
    memcpy(f, "APIC", 4); CK(s5_fadt_parse(f, sizeof f, &o) != 0);
    { uint8_t c[116]; memset(c, 0, sizeof c); memcpy(c, "FACP", 4); p32(c + 4, 116); p32(c + 64, 0x404);   /* ACPI 1.0: sin X_ */
      CK(s5_fadt_parse(c, sizeof c, &o) == 0 && o.pm1a.addr == 0x404); }
    /* ---- \_S5 ---- */
    uint8_t ta = 9, tb = 9;
    { static const uint8_t a[] = { 0x10, 0x20, 0x08, '_', 'S', '5', '_', 0x12, 0x0A, 0x04, 0x0A, 0x07, 0x0A, 0x07, 0x00, 0x00 };
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 1 && ta == 7 && tb == 7); }
    { static const uint8_t a[] = { 0x08, '\\', '_', 'S', '5', '_', 0x12, 0x06, 0x04, 0x0A, 0x05, 0x0A, 0x05, 0x00, 0x00 };   /* AMD: 5 */
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 1 && ta == 5 && tb == 5); }
    { static const uint8_t a[] = { 0x08, '_', 'S', '5', '_', 0x12, 0x06, 0x02, 0x01, 0x00 };                    /* OneOp, ZeroOp */
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 1 && ta == 1 && tb == 0); }
    { static const uint8_t a[] = { 0x08, '_', 'S', '5', '_', 0x12, 0x40, 0x0A, 0x02, 0x0A, 0x06, 0x0A, 0x06 };  /* PkgLength de 2 bytes */
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 1 && ta == 6 && tb == 6); }
    { static const uint8_t a[] = { 'x', '_', 'S', '5', '_', 0x12, 0x06, 0x02, 0x01, 0x00 };                     /* sin NameOp: es otra cosa */
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 0); }
    { static const uint8_t a[] = { 0x08, '_', 'S', '5', '_', 0x12, 0x06 };                                         /* cortado */
      CK(s5_aml_find(a, sizeof a, &ta, &tb) == 0); }
    CK(s5_pm1_valor(0x0001, 7, 0) == 0x1C01 && s5_pm1_valor(0x0001, 7, 1) == 0x3C01 && s5_pm1_valor(0xFFFF, 5, 1) == 0xF7FF);
    CK(s5_sleepctl_valor(5) == 0x34);
    /* ---- raton USB: el de siempre (boot con rueda) ---- */
    static const uint8_t D1[] = { 0x05,0x01,0x09,0x02,0xA1,0x01,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x03,0x15,0x00,0x25,0x01,0x95,0x03,0x75,0x01,
        0x81,0x02,0x95,0x01,0x75,0x05,0x81,0x03,0x05,0x01,0x09,0x30,0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x03,0x81,0x06,0xC0,0xC0 };
    struct hid_mouse_map m; struct hid_mouse e;
    CK(hid_mouse_map_parse(D1, sizeof D1, &m) == 1 && !m.has_id && m.bt_off == 0 && m.bt_n == 3 && m.x_off == 8 && m.x_sz == 8 && m.y_off == 16 && m.w_off == 24 && m.w_sz == 8 && m.bytes == 4);
    { uint8_t r[4] = { 0x05, 0xFE, 0x03, 0xFF };
      CK(hid_mouse_parse_map(&m, r, 4, &e) == 1 && e.buttons == 5 && e.dx == -2 && e.dy == 3 && e.wheel == -1); }
    /* ---- con Report ID, 16 botones, ejes de 12 bits, rueda y desplazamiento horizontal (como los Logitech) ---- */
    static const uint8_t D2[] = { 0x05,0x01,0x09,0x02,0xA1,0x01,0x85,0x02,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x10,0x15,0x00,0x25,0x01,0x95,0x10,0x75,0x01,
        0x81,0x02,0x05,0x01,0x16,0x01,0xF8,0x26,0xFF,0x07,0x75,0x0C,0x95,0x02,0x09,0x30,0x09,0x31,0x81,0x06,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x01,
        0x09,0x38,0x81,0x06,0x05,0x0C,0x0A,0x38,0x02,0x95,0x01,0x81,0x06,0xC0,0xC0 };
    CK(hid_mouse_map_parse(D2, sizeof D2, &m) == 1 && m.has_id && m.id == 2 && m.bt_n == 8 && m.x_off == 16 && m.x_sz == 12 && m.y_off == 28 && m.w_off == 40 && m.bytes == 7);
    { uint8_t r[8] = { 0x02, 0x01, 0x00, 0xFD, 0x5F, 0x00, 0xFF, 0x00 };
      CK(hid_mouse_parse_map(&m, r, 8, &e) == 1 && e.buttons == 1 && e.dx == -3 && e.dy == 5 && e.wheel == -1);
      r[0] = 0x01; CK(hid_mouse_parse_map(&m, r, 8, &e) == 0);                /* otro Report ID: no es del raton */
      r[0] = 0x02; CK(hid_mouse_parse_map(&m, r, 3, &e) == 0); }              /* corto */
    /* ---- teclado y raton en la misma interfaz (Report ID 1 teclado, 2 raton de 16 bits) ---- */
    static const uint8_t D3[] = { 0x05,0x01,0x09,0x06,0xA1,0x01,0x85,0x01,0x05,0x07,0x19,0xE0,0x29,0xE7,0x15,0x00,0x25,0x01,0x75,0x01,0x95,0x08,0x81,0x02,
        0x95,0x06,0x75,0x08,0x81,0x00,0xC0,
        0x05,0x01,0x09,0x02,0xA1,0x01,0x85,0x02,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x05,0x95,0x05,0x75,0x01,0x81,0x02,0x95,0x01,0x75,0x03,0x81,0x01,
        0x05,0x01,0x09,0x30,0x09,0x31,0x16,0x00,0x80,0x26,0xFF,0x7F,0x75,0x10,0x95,0x02,0x81,0x06,0x09,0x38,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x01,0x81,0x06,0xC0,0xC0 };
    CK(hid_mouse_map_parse(D3, sizeof D3, &m) == 1 && m.id == 2 && m.bt_n == 5 && m.x_off == 8 && m.x_sz == 16 && m.y_off == 24 && m.w_off == 40 && m.bytes == 6);
    { uint8_t r[7] = { 0x02, 0x02, 0x00, 0x01, 0x18, 0xFC, 0x02 };           /* X = 0x0100 = 256, Y = 0xFC18 = -1000, rueda 2 */
      CK(hid_mouse_parse_map(&m, r, 7, &e) == 1 && e.buttons == 2 && e.dx == 256 && e.dy == -1000 && e.wheel == 2); }
    /* sin X o Y no sirve; sin rueda vale (w_sz 0) */
    { static const uint8_t D4[] = { 0x05,0x01,0x09,0x30,0x75,0x08,0x95,0x01,0x81,0x06 }; CK(hid_mouse_map_parse(D4, sizeof D4, &m) == 0); }
    { static const uint8_t D5[] = { 0x05,0x09,0x19,0x01,0x29,0x02,0x95,0x02,0x75,0x01,0x81,0x02,0x95,0x06,0x81,0x03,0x05,0x01,0x09,0x30,0x09,0x31,0x75,0x08,0x95,0x02,0x81,0x06 };
      CK(hid_mouse_map_parse(D5, sizeof D5, &m) == 1 && m.w_sz == 0 && m.bt_n == 2);
      uint8_t r[3] = { 2, 10, 0xF6 }; CK(hid_mouse_parse_map(&m, r, 3, &e) == 1 && e.dx == 10 && e.dy == -10 && e.wheel == 0 && e.buttons == 2); }
    /* lo de antes sigue igual */
    { uint8_t mr[4] = { 1, 0xFE, 5, 0xFF }; CK(hid_mouse_parse(mr, 4, &e) == 1 && e.dx == -2 && e.dy == 5 && e.wheel == -1); }
    /* hostil (con ASan) */
    static uint8_t b[1024]; uint32_t x = 363;
    for (int r = 0; r < 30000; r++) {
        uint32_t L = 1 + x % sizeof b;
        for (uint32_t i = 0; i < L; i++) { x = x * 1103515245u + 12345u; b[i] = (uint8_t)(x >> 16); if ((x >> 8) % 7 == 0) b[i] = (uint8_t)"\x05\x09\x75\x95\x81\x85\xA1\xC0\x08\x12\x5F"[(x >> 4) % 11]; }
        if (hid_mouse_map_parse(b, L, &m)) { if (!(m.x_off + m.x_sz <= 512 && m.bytes <= 64)) { CK(0); break; } (void)hid_mouse_parse_map(&m, b, L > 64 ? 64 : L, &e); }
        (void)s5_aml_find(b, L, &ta, &tb); (void)s5_fadt_parse(b, L, &o);
        if (L >= 4) { memcpy(b, "FACP", 4); (void)s5_fadt_parse(b, L, &o); }
    }
    printf("test_apagado_434: %d comprobaciones, %d fallos\n", g_n, g_mal);
    return g_mal != 0;
}
