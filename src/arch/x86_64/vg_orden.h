/* SOMA_1603_VIRTIO_GPU: las ordenes de virtio-gpu (2D) y la reduccion de zonas. Sin tocar el sistema: lo usa virtio_gpu.c y lo
 * comprueba tests/test_virtio_gpu_1603.c. Todo en el orden de bytes del x86 (little-endian), como pide virtio 1.x. */
#ifndef SOMA_VG_ORDEN_H
#define SOMA_VG_ORDEN_H
#include <stdint.h>
#include "pantalla_ctl.h"

enum { VG_GET_DISPLAY_INFO = 0x0100, VG_RESOURCE_CREATE_2D, VG_RESOURCE_UNREF, VG_SET_SCANOUT, VG_RESOURCE_FLUSH, VG_TRANSFER_TO_HOST_2D,
       VG_RESOURCE_ATTACH_BACKING, VG_RESOURCE_DETACH_BACKING,
       VG_OK_NODATA = 0x1100, VG_OK_DISPLAY_INFO = 0x1101, VG_FORMATO_BGRX = 2 };   /* BGRX en memoria = 0x00RRGGBB como entero: el de SOMA */

struct vg_cab { uint32_t tipo, flags; uint64_t fence; uint32_t ctx; uint8_t anillo, r[3]; };
struct vg_rect { uint32_t x, y, w, h; };
struct vg_crea { struct vg_cab c; uint32_t id, formato, ancho, alto; };
struct vg_suelta { struct vg_cab c; uint32_t id, r; };
struct vg_salida { struct vg_cab c; struct vg_rect z; uint32_t salida, id; };
struct vg_vuelca { struct vg_cab c; struct vg_rect z; uint32_t id, r; };
struct vg_pasa { struct vg_cab c; struct vg_rect z; uint64_t despl; uint32_t id, r; };
struct vg_memoria { struct vg_cab c; uint32_t id, n; uint64_t dir; uint32_t largo, r; };   /* con un solo trozo de memoria */
struct vg_pantallas { struct vg_cab c; struct { struct vg_rect z; uint32_t puesta, flags; } p[16]; };
_Static_assert(sizeof(struct vg_cab) == 24 && sizeof(struct vg_crea) == 40 && sizeof(struct vg_suelta) == 32 && sizeof(struct vg_salida) == 48 &&
               sizeof(struct vg_vuelca) == 48 && sizeof(struct vg_pasa) == 56 && sizeof(struct vg_memoria) == 48 && sizeof(struct vg_pantallas) == 408,
               "las ordenes de virtio-gpu tienen el tamano de la norma");

static inline void vg_cero(void *p, uint32_t n) { uint8_t *b = (uint8_t *)p; while (n--) *b++ = 0; }
static inline void vg_o_crea(struct vg_crea *o, uint32_t id, uint32_t w, uint32_t h) { vg_cero(o, sizeof *o); o->c.tipo = VG_RESOURCE_CREATE_2D; o->id = id; o->formato = VG_FORMATO_BGRX; o->ancho = w; o->alto = h; }
static inline void vg_o_suelta(struct vg_suelta *o, uint32_t id) { vg_cero(o, sizeof *o); o->c.tipo = VG_RESOURCE_UNREF; o->id = id; }
static inline void vg_o_memoria(struct vg_memoria *o, uint32_t id, uint64_t dir, uint32_t largo) { vg_cero(o, sizeof *o); o->c.tipo = VG_RESOURCE_ATTACH_BACKING; o->id = id; o->n = 1; o->dir = dir; o->largo = largo; }
static inline void vg_o_salida(struct vg_salida *o, uint32_t id, uint32_t w, uint32_t h) { vg_cero(o, sizeof *o); o->c.tipo = VG_SET_SCANOUT; o->id = id; o->z.w = w; o->z.h = h; }
/* pasar una zona de la memoria de SOMA a la imagen del anfitrion (despl = donde empieza la zona en la memoria) y pedir que se vea */
static inline void vg_o_pasa(struct vg_pasa *o, uint32_t id, const struct pc_zona *z, uint32_t ancho)
{
    vg_cero(o, sizeof *o); o->c.tipo = VG_TRANSFER_TO_HOST_2D; o->id = id;
    o->z.x = (uint32_t)z->x0; o->z.y = (uint32_t)z->y0; o->z.w = (uint32_t)(z->x1 - z->x0); o->z.h = (uint32_t)(z->y1 - z->y0);
    o->despl = ((uint64_t)(uint32_t)z->y0 * ancho + (uint32_t)z->x0) * 4u;
}
static inline void vg_o_vuelca(struct vg_vuelca *o, uint32_t id, const struct pc_zona *z)
{
    vg_cero(o, sizeof *o); o->c.tipo = VG_RESOURCE_FLUSH; o->id = id;
    o->z.x = (uint32_t)z->x0; o->z.y = (uint32_t)z->y0; o->z.w = (uint32_t)(z->x1 - z->x0); o->z.h = (uint32_t)(z->y1 - z->y0);
}

/* Las zonas de un cuadro, recortadas a la pantalla y reducidas a `max` como mucho (cada una son dos ordenes): las que no caben se
 * funden en la ultima. n = 0 es la pantalla entera. Devuelve cuantas quedan (0 = nada que enviar). */
static inline int vg_reduce(const struct pc_zona *z, int n, int32_t ancho, int32_t alto, struct pc_zona *o, int max)
{
    int k = 0;
    if (max < 1 || ancho <= 0 || alto <= 0) return 0;
    if (n <= 0 || !z) { o[0].x0 = 0; o[0].y0 = 0; o[0].x1 = ancho; o[0].y1 = alto; return 1; }
    for (int i = 0; i < n; i++) {
        struct pc_zona r = z[i];
        if (r.x0 < 0) r.x0 = 0;
        if (r.y0 < 0) r.y0 = 0;
        if (r.x1 > ancho) r.x1 = ancho;
        if (r.y1 > alto) r.y1 = alto;
        if (r.x0 >= r.x1 || r.y0 >= r.y1) continue;
        if (k < max) { o[k++] = r; continue; }
        struct pc_zona *u = &o[max - 1];
        if (r.x0 < u->x0) u->x0 = r.x0;
        if (r.y0 < u->y0) u->y0 = r.y0;
        if (r.x1 > u->x1) u->x1 = r.x1;
        if (r.y1 > u->y1) u->y1 = r.y1;
    }
    return k;
}
#endif
