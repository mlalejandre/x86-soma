#ifndef SOMA_WEB_GIRA_H
#define SOMA_WEB_GIRA_H
#include <stdint.h>
/* SOMA_1325: hacia donde estaba la camara (Exif, etiqueta 0x0112): 1 = derecha, 3 = del reves, 6 y 8 = de lado, y sus espejos. Las fotos de un movil salian tumbadas */
static inline int wi_jpeg_gira(const uint8_t *d, uint32_t n)
{
    if (n < 24 || d[0] != 0xFF || d[1] != 0xD8) return 1;
    for (uint32_t i = 2; i + 4 < n && d[i] == 0xFF;) {
        const uint8_t m = d[i + 1]; if (m == 0xFF) { i++; continue; }
        if (m == 0xDA || m == 0xD9 || (m >= 0xC0 && m <= 0xC3)) return 1;
        const uint32_t l = (uint32_t)d[i + 2] << 8 | d[i + 3]; if (l < 2 || l > n - i - 2) return 1;
        if (m == 0xE1 && l >= 22 && d[i + 4] == 'E' && d[i + 5] == 'x' && d[i + 6] == 'i' && d[i + 7] == 'f' && !d[i + 8] && !d[i + 9]) {
            const uint8_t *t = d + i + 10; const uint32_t tn = l - 8; const int le = t[0] == 'I';
#define X16(k) (le ? (uint32_t)t[k] | (uint32_t)t[(k) + 1] << 8 : (uint32_t)t[k] << 8 | t[(k) + 1])
            if (t[0] != t[1] || (t[0] != 'I' && t[0] != 'M') || X16(2) != 42) return 1;
            const uint32_t z = le ? X16(4) | X16(6) << 16 : X16(4) << 16 | X16(6); if (z > tn - 2) return 1;
            const uint32_t c = X16(z);
            for (uint32_t k = 0, q = z + 2; k < c && k < 256 && q + 12 <= tn; k++, q += 12) if (X16(q) == 0x112) { const uint32_t v = X16(q + 8); return v >= 1 && v <= 8 ? (int)v : 1; }
#undef X16
            return 1;
        }
        i += 2 + l;
    }
    return 1;
}
#endif
