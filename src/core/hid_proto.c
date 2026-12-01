/* PARCHE 047: ver hid_proto.h */
#include "hid_proto.h"

#define E0 0x100u
/* usage HID (indice) -> scancode PS/2 juego 1 (bit 8 = prefijo E0). 0 = sin equivalente. */
static const uint16_t map[0x66] = {
    [0x04] = 0x1E, [0x05] = 0x30, [0x06] = 0x2E, [0x07] = 0x20, [0x08] = 0x12, [0x09] = 0x21, [0x0A] = 0x22, [0x0B] = 0x23,
    [0x0C] = 0x17, [0x0D] = 0x24, [0x0E] = 0x25, [0x0F] = 0x26, [0x10] = 0x32, [0x11] = 0x31, [0x12] = 0x18, [0x13] = 0x19,
    [0x14] = 0x10, [0x15] = 0x13, [0x16] = 0x1F, [0x17] = 0x14, [0x18] = 0x16, [0x19] = 0x2F, [0x1A] = 0x11, [0x1B] = 0x2D,
    [0x1C] = 0x15, [0x1D] = 0x2C,
    [0x1E] = 0x02, [0x1F] = 0x03, [0x20] = 0x04, [0x21] = 0x05, [0x22] = 0x06, [0x23] = 0x07, [0x24] = 0x08, [0x25] = 0x09,
    [0x26] = 0x0A, [0x27] = 0x0B,
    [0x28] = 0x1C, [0x29] = 0x01, [0x2A] = 0x0E, [0x2B] = 0x0F, [0x2C] = 0x39, [0x2D] = 0x0C, [0x2E] = 0x0D, [0x2F] = 0x1A,
    [0x30] = 0x1B, [0x31] = 0x2B, [0x32] = 0x2B, [0x33] = 0x27, [0x34] = 0x28, [0x35] = 0x29, [0x36] = 0x33, [0x37] = 0x34,
    [0x38] = 0x35, [0x39] = 0x3A,
    [0x3A] = 0x3B, [0x3B] = 0x3C, [0x3C] = 0x3D, [0x3D] = 0x3E, [0x3E] = 0x3F, [0x3F] = 0x40, [0x40] = 0x41, [0x41] = 0x42,
    [0x42] = 0x43, [0x43] = 0x44, [0x44] = 0x57, [0x45] = 0x58,
    [0x46] = E0 | 0x37,                                                       /* SOMA_179_T480S: ImprPant */
    [0x49] = E0 | 0x52, [0x4A] = E0 | 0x47, [0x4B] = E0 | 0x49, [0x4C] = E0 | 0x53, [0x4D] = E0 | 0x4F, [0x4E] = E0 | 0x51,
    [0x4F] = E0 | 0x4D, [0x50] = E0 | 0x4B, [0x51] = E0 | 0x50, [0x52] = E0 | 0x48,
    [0x54] = E0 | 0x35, [0x55] = 0x37, [0x56] = 0x4A, [0x57] = 0x4E, [0x58] = E0 | 0x1C,
    [0x59] = 0x4F, [0x5A] = 0x50, [0x5B] = 0x51, [0x5C] = 0x4B, [0x5D] = 0x4C, [0x5E] = 0x4D, [0x5F] = 0x47, [0x60] = 0x48,
    [0x61] = 0x49, [0x62] = 0x52, [0x63] = 0x53, [0x64] = 0x56,
};
/* modificadores: bit 0..7 = LCtrl LShift LAlt LGUI RCtrl RShift RAlt RGUI */
static const uint16_t modmap[8] = { 0x1D, 0x2A, 0x38, E0 | 0x5B, E0 | 0x1D, 0x36, E0 | 0x38, E0 | 0x5C };

int hid_usage_to_set1(uint8_t usage, uint8_t *out)
{
    if (usage >= sizeof map / sizeof map[0] || map[usage] == 0) return 0;
    uint16_t v = map[usage]; int n = 0;
    if (v & E0) out[n++] = 0xE0;
    out[n++] = (uint8_t)(v & 0xFF);
    return n;
}

static int emit(uint16_t v, int brk, uint8_t *out, int *n, int max)
{
    int need = (v & E0) ? 2 : 1;
    if (*n + need > max) return 0;
    if (v & E0) out[(*n)++] = 0xE0;
    out[(*n)++] = (uint8_t)((v & 0xFF) | (brk ? 0x80 : 0));
    return 1;
}

static int has(const uint8_t r[8], uint8_t u) { for (int i = 2; i < 8; i++) if (r[i] == u) return 1; return 0; }

int hid_kbd_diff(const uint8_t prev[8], const uint8_t cur[8], uint8_t *out, int max)
{
    int n = 0;
    for (int i = 2; i < 8; i++) if (cur[i] == 1) return 0;                    /* ErrorRollOver */
    for (int b = 0; b < 8; b++) if ((cur[0] >> b & 1) && !(prev[0] >> b & 1)) emit(modmap[b], 0, out, &n, max);
    for (int i = 2; i < 8; i++) {
        uint8_t u = prev[i];
        if (u > 3 && !has(cur, u) && u < sizeof map / sizeof map[0] && map[u]) emit(map[u], 1, out, &n, max);
    }
    for (int i = 2; i < 8; i++) {
        uint8_t u = cur[i];
        if (u > 3 && !has(prev, u) && u < sizeof map / sizeof map[0] && map[u]) emit(map[u], 0, out, &n, max);
    }
    for (int b = 0; b < 8; b++) if (!(cur[0] >> b & 1) && (prev[0] >> b & 1)) emit(modmap[b], 1, out, &n, max);
    return n;
}

int hid_mouse_parse(const uint8_t *r, uint32_t len, struct hid_mouse *m)
{
    if (len < 3) return 0;
    m->buttons = r[0]; m->dx = (int8_t)r[1]; m->dy = (int8_t)r[2]; m->wheel = len >= 4 ? (int8_t)r[3] : 0;
    return 1;
}

/* ---------------------------------------------------------------- SOMA_434_RUEDA: descriptor de informe */
#define HM_IDS 16
int hid_mouse_map_parse(const uint8_t *d, uint32_t n, struct hid_mouse_map *m)
{
    struct glob { uint16_t page; int32_t lmin; uint32_t rsize, rcount; uint8_t rid; } g = { 0, 0, 0, 0, 0 }, pila[4];
    int np = 0, any_id = 0;
    uint32_t usages[16]; int nu = 0; uint32_t umin = 0, umax = 0; int range = 0;
    uint8_t ids[HM_IDS]; uint16_t offs[HM_IDS]; int nid = 0;
    struct hid_mouse_map r; uint8_t *z = (uint8_t *)&r; for (uint32_t i = 0; i < sizeof r; i++) z[i] = 0;
    uint8_t bt_id = 0, x_id = 0, y_id = 0, w_id = 0; int bt_ok = 0, x_ok = 0, y_ok = 0, w_ok = 0;
    uint32_t i = 0;
    while (i < n) {
        uint8_t b = d[i];
        if (b == 0xFE) { if (i + 2 >= n) break; i += 3u + d[i + 1]; continue; }   /* elemento largo */
        uint32_t sz = (b & 3u) == 3u ? 4u : (b & 3u), type = (b >> 2) & 3u, tag = b >> 4;
        if (i + 1 + sz > n) break;
        uint32_t u = 0; for (uint32_t k = 0; k < sz; k++) u |= (uint32_t)d[i + 1 + k] << (8 * k);
        int32_t sv = sz == 1 ? (int32_t)(int8_t)u : sz == 2 ? (int32_t)(int16_t)u : (int32_t)u;
        i += 1 + sz;
        if (type == 1) {                                                         /* global */
            if (tag == 0) g.page = (uint16_t)u;
            else if (tag == 1) g.lmin = sv;
            else if (tag == 7) g.rsize = u;
            else if (tag == 8) { g.rid = (uint8_t)u; any_id = 1; }
            else if (tag == 9) g.rcount = u;
            else if (tag == 10 && np < 4) pila[np++] = g;
            else if (tag == 11 && np > 0) g = pila[--np];
        } else if (type == 2) {                                                  /* local */
            if (tag == 0 && nu < 16) usages[nu++] = sz == 4 ? u : ((uint32_t)g.page << 16 | u);
            else if (tag == 1) { umin = sz == 4 ? u : ((uint32_t)g.page << 16 | u); range = 1; }
            else if (tag == 2) { umax = sz == 4 ? u : ((uint32_t)g.page << 16 | u); range = 1; }
        } else if (type == 0) {                                                  /* main */
            if (tag == 8) {                                                      /* Input */
                int slot = -1; for (int k = 0; k < nid; k++) if (ids[k] == g.rid) slot = k;
                if (slot < 0) { if (nid >= HM_IDS) return 0; slot = nid++; ids[slot] = g.rid; offs[slot] = 0; }
                uint32_t off = offs[slot];
                if (g.rsize == 0 || g.rsize > 32 || g.rcount > 64 || off + g.rsize * g.rcount > 8 * 64) return 0;
                if (!(u & 1)) {                                                  /* datos (no constante) */
                    for (uint32_t j = 0; j < g.rcount; j++) {
                        uint32_t us;
                        if (range && umax >= umin) { us = umin + j; if (us > umax) us = umax; }
                        else if (nu) us = usages[j < (uint32_t)nu ? j : (uint32_t)nu - 1];
                        else us = 0;
                        uint32_t fo = off + j * g.rsize;
                        uint16_t pg = (uint16_t)(us >> 16), id = (uint16_t)(us & 0xFFFF);
                        if (pg == 0x09 && g.rsize == 1 && !bt_ok && id >= 1) { bt_ok = 1; bt_id = g.rid; r.bt_off = (uint16_t)fo; r.bt_n = (uint8_t)(g.rcount - j > 8 ? 8 : g.rcount - j); }
                        else if (pg == 0x01 && id == 0x30 && !x_ok) { x_ok = 1; x_id = g.rid; r.x_off = (uint16_t)fo; r.x_sz = (uint8_t)g.rsize; }
                        else if (pg == 0x01 && id == 0x31 && !y_ok) { y_ok = 1; y_id = g.rid; r.y_off = (uint16_t)fo; r.y_sz = (uint8_t)g.rsize; }
                        else if (pg == 0x01 && id == 0x38 && !w_ok) { w_ok = 1; w_id = g.rid; r.w_off = (uint16_t)fo; r.w_sz = (uint8_t)g.rsize; }
                    }
                }
                offs[slot] = (uint16_t)(off + g.rsize * g.rcount);
            }
            nu = 0; range = 0; umin = umax = 0;                                  /* los locales valen para un elemento main */
        }
    }
    if (!x_ok || !y_ok || x_id != y_id || r.x_sz < 2 || r.y_sz < 2) return 0;
    r.ok = 1; r.has_id = (uint8_t)any_id; r.id = x_id;
    if (bt_ok && bt_id != x_id) { r.bt_n = 0; }
    if (w_ok && (w_id != x_id || r.w_sz < 2)) r.w_sz = 0;
    if (!w_ok) r.w_sz = 0;
    for (int k = 0; k < nid; k++) if (ids[k] == x_id) r.bytes = (uint16_t)((offs[k] + 7) / 8);
    *m = r;
    return 1;
}
static int32_t campo(const uint8_t *r, uint32_t len, uint32_t off, uint32_t sz, int con_signo)
{
    uint32_t v = 0;
    for (uint32_t b = 0; b < sz; b++) { uint32_t p = off + b; if (p / 8 >= len) return 0; v |= (uint32_t)((r[p / 8] >> (p % 8)) & 1u) << b; }
    if (con_signo && sz < 32 && (v >> (sz - 1)) & 1u) v |= ~0u << sz;
    return (int32_t)v;
}
int hid_mouse_parse_map(const struct hid_mouse_map *mp, const uint8_t *r, uint32_t len, struct hid_mouse *m)
{
    if (!mp || !mp->ok || !r) return 0;
    if (mp->has_id) { if (len < 1 || r[0] != mp->id) return 0; r++; len--; }
    if (len * 8 < (uint32_t)mp->y_off + mp->y_sz || len * 8 < (uint32_t)mp->x_off + mp->x_sz) return 0;
    int32_t x = campo(r, len, mp->x_off, mp->x_sz, 1), y = campo(r, len, mp->y_off, mp->y_sz, 1), w = mp->w_sz ? campo(r, len, mp->w_off, mp->w_sz, 1) : 0;
    if (x > 32767) x = 32767;
    if (x < -32768) x = -32768;
    if (y > 32767) y = 32767;
    if (y < -32768) y = -32768;
    if (w > 127) w = 127;
    if (w < -127) w = -127;
    m->dx = (int16_t)x; m->dy = (int16_t)y; m->wheel = (int8_t)w;
    m->buttons = mp->bt_n ? (uint8_t)campo(r, len, mp->bt_off, mp->bt_n, 0) : 0;
    return 1;
}
