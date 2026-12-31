/* SOMA_1603_VIRTIO_GPU: prueba de anfitrion de lo que no toca el sistema (src/arch/x86_64/vg_orden.h): las ordenes de virtio-gpu,
 * byte a byte como las pide la norma (virtio 1.x, dispositivo de graficos, ordenes 2D), y la reduccion de las zonas de un cuadro. */
#include <stdio.h>
#include <string.h>
#include <stddef.h>
#include "vg_orden.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static uint32_t le32(const void *p, int o) { const uint8_t *b = (const uint8_t *)p + o; return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24; }
static uint64_t le64(const void *p, int o) { return (uint64_t)le32(p, o) | (uint64_t)le32(p, o + 4) << 32; }

int main(void)
{
    /* los numeros de las ordenes y de las respuestas */
    CK(VG_GET_DISPLAY_INFO == 0x100 && VG_RESOURCE_CREATE_2D == 0x101 && VG_RESOURCE_UNREF == 0x102 && VG_SET_SCANOUT == 0x103 && VG_RESOURCE_FLUSH == 0x104 &&
       VG_TRANSFER_TO_HOST_2D == 0x105 && VG_RESOURCE_ATTACH_BACKING == 0x106 && VG_OK_NODATA == 0x1100 && VG_OK_DISPLAY_INFO == 0x1101, "numeros de orden");
    CK(offsetof(struct vg_cab, fence) == 8 && offsetof(struct vg_cab, ctx) == 16 && offsetof(struct vg_cab, anillo) == 20, "cabecera");

    struct vg_crea c; memset(&c, 0xEE, sizeof c); vg_o_crea(&c, 7, 1920, 1080);
    CK(le32(&c, 0) == 0x101 && le32(&c, 4) == 0 && le64(&c, 8) == 0 && le32(&c, 24) == 7 && le32(&c, 28) == 2 && le32(&c, 32) == 1920 && le32(&c, 36) == 1080, "crear la imagen");
    struct vg_memoria m; memset(&m, 0xEE, sizeof m); vg_o_memoria(&m, 7, 0x123456789ABCull, 1920u * 1080u * 4u);
    CK(le32(&m, 0) == 0x106 && le32(&m, 24) == 7 && le32(&m, 28) == 1 && le64(&m, 32) == 0x123456789ABCull && le32(&m, 40) == 8294400u && le32(&m, 44) == 0, "darle la memoria (un trozo)");
    struct vg_salida s; memset(&s, 0xEE, sizeof s); vg_o_salida(&s, 7, 1920, 1080);
    CK(le32(&s, 0) == 0x103 && le32(&s, 24) == 0 && le32(&s, 28) == 0 && le32(&s, 32) == 1920 && le32(&s, 36) == 1080 && le32(&s, 40) == 0 && le32(&s, 44) == 7, "engancharla a la salida 0");
    vg_o_salida(&s, 0, 0, 0); CK(le32(&s, 44) == 0 && le32(&s, 32) == 0, "soltar la salida");
    struct vg_suelta u; memset(&u, 0xEE, sizeof u); vg_o_suelta(&u, 7); CK(le32(&u, 0) == 0x102 && le32(&u, 24) == 7 && le32(&u, 28) == 0, "soltar la imagen");

    struct pc_zona z = { 100, 50, 300, 90 };
    struct vg_pasa p; memset(&p, 0xEE, sizeof p); vg_o_pasa(&p, 7, &z, 1920);
    CK(le32(&p, 0) == 0x105 && le32(&p, 24) == 100 && le32(&p, 28) == 50 && le32(&p, 32) == 200 && le32(&p, 36) == 40 && le64(&p, 40) == (50ull * 1920 + 100) * 4 && le32(&p, 48) == 7 && le32(&p, 52) == 0, "pasar una zona: el desplazamiento es el de su primer punto");
    struct vg_vuelca v; memset(&v, 0xEE, sizeof v); vg_o_vuelca(&v, 7, &z);
    CK(le32(&v, 0) == 0x104 && le32(&v, 24) == 100 && le32(&v, 28) == 50 && le32(&v, 32) == 200 && le32(&v, 36) == 40 && le32(&v, 40) == 7 && le32(&v, 44) == 0, "que se vea esa zona");

    /* la reduccion de zonas */
    struct pc_zona o[6];
    CK(vg_reduce(0, 0, 1920, 1080, o, 6) == 1 && o[0].x0 == 0 && o[0].y0 == 0 && o[0].x1 == 1920 && o[0].y1 == 1080, "sin zonas: la pantalla entera");
    struct pc_zona a[] = { { -10, -10, 20, 20 }, { 1900, 1070, 2000, 1200 }, { 5, 5, 5, 9 }, { 3000, 10, 3100, 20 }, { 50, 60, 70, 80 } };
    int k = vg_reduce(a, 5, 1920, 1080, o, 6);
    CK(k == 3 && o[0].x0 == 0 && o[0].y0 == 0 && o[0].x1 == 20 && o[1].x1 == 1920 && o[1].y1 == 1080 && o[2].x0 == 50 && o[2].y1 == 80, "recorta a la pantalla y quita las vacias (%d)", k);
    struct pc_zona b[10]; for (int i = 0; i < 10; i++) { b[i].x0 = 100 * i; b[i].y0 = 10 * i; b[i].x1 = 100 * i + 30; b[i].y1 = 10 * i + 8; }
    k = vg_reduce(b, 10, 1920, 1080, o, 4);
    CK(k == 4 && o[0].x0 == 0 && o[2].x0 == 200 && o[3].x0 == 300 && o[3].y0 == 30 && o[3].x1 == 930 && o[3].y1 == 98, "las que no caben se funden en la ultima (%d: %d,%d-%d,%d)", k, o[3].x0, o[3].y0, o[3].x1, o[3].y1);
    /* todo punto de las zonas de entrada queda dentro de alguna de salida */
    int fuera = 0;
    for (int i = 0; i < 10; i++) for (int y = b[i].y0; y < b[i].y1; y++) for (int x = b[i].x0; x < b[i].x1; x++) {
        int d = 0; for (int j = 0; j < k; j++) d |= x >= o[j].x0 && x < o[j].x1 && y >= o[j].y0 && y < o[j].y1;
        fuera += !d;
    }
    CK(fuera == 0, "la reduccion no pierde puntos (%d fuera)", fuera);
    CK(vg_reduce(b, 10, 1920, 1080, o, 0) == 0 && vg_reduce(b, 10, 0, 0, o, 4) == 0, "sin sitio o sin pantalla, nada");

    printf("test_virtio_gpu_1603: %d comprobaciones, %d fallos\n", total, fallos);
    return fallos ? 1 : 0;
}
