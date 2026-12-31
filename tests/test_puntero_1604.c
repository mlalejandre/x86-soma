/* SOMA_1604_PUNTERO: prueba de anfitrion de lo que no toca el sistema del puntero de virtio-gpu (src/arch/x86_64/vg_orden.h): la orden,
 * byte a byte como la pide la norma, y la forma de SOMA puesta en la imagen de 64x64. */
#include <stdio.h>
#include <string.h>
#include "vg_orden.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t le32(const void *p, int o) { const uint8_t *b = (const uint8_t *)p + o; return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }

int main(void)
{
    struct vg_puntero o; memset(&o, 0xEE, sizeof o);
    vg_o_puntero(&o, 1, 0x70000001u, 958, 539, 2, 1);
    CK(le32(&o, 0) == 0x300 && le32(&o, 24) == 0 && le32(&o, 28) == 958 && le32(&o, 32) == 539 && le32(&o, 36) == 0 && le32(&o, 40) == 0x70000001u && le32(&o, 44) == 2 && le32(&o, 48) == 1 && le32(&o, 52) == 0, "poner la forma");
    vg_o_puntero(&o, 0, 0x70000001u, 10, 20, 2, 1);
    CK(le32(&o, 0) == 0x301 && le32(&o, 28) == 10 && le32(&o, 32) == 20, "mover");
    vg_o_puntero(&o, 1, 0, 10, 20, 2, 1);
    CK(le32(&o, 0) == 0x300 && le32(&o, 40) == 0, "esconder: poner la imagen 0");
    struct vg_crea c; vg_o_crea_f(&c, 5, 64, 64, VG_FORMATO_BGRA);
    CK(le32(&c, 28) == 1 && le32(&c, 32) == 64 && le32(&c, 36) == 64, "la imagen del puntero lleva alfa");
    vg_o_crea(&c, 5, 800, 600); CK(le32(&c, 28) == 2, "la de la pantalla, no");

    static uint32_t d[64 * 64]; uint32_t f[12 * 19];
    for (int i = 0; i < 12 * 19; i++) f[i] = 0xFF000000u | (uint32_t)i;
    f[0] = 0x80FFFFFFu; f[5] = 0;
    memset(d, 0x55, sizeof d);
    CK(vg_forma(d, f, 12, 19) == 0, "una forma de 12x19 cabe");
    int mal = 0;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) mal += d[y * 64 + x] != (x < 12 && y < 19 ? f[y * 12 + x] : 0u);
    CK(mal == 0, "la forma queda en la esquina, tal cual, y el resto transparente (%d puntos mal)", mal);
    CK(vg_forma(d, f, 65, 10) != 0 && vg_forma(d, f, 10, 65) != 0 && vg_forma(d, f, 0, 5) != 0 && vg_forma(0, f, 5, 5) != 0 && vg_forma(d, 0, 5, 5) != 0, "lo que no cabe o no existe, no");
    static uint32_t g[64 * 64]; for (int i = 0; i < 64 * 64; i++) g[i] = (uint32_t)i * 2654435761u;
    CK(vg_forma(d, g, 64, 64) == 0 && memcmp(d, g, sizeof d) == 0, "una de 64x64 justa");

    printf("test_puntero_1604: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
