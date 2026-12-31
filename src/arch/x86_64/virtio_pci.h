/* SOMA_1603_VIRTIO_GPU: transporte virtio moderno (1.x) por PCI, sin interrupciones. Los controladores virtio que habia (disco, red)
 * usan el transporte antiguo, y virtio-gpu solo existe en el moderno. Ver virtio_pci.c. */
#ifndef SOMA_VIRTIO_PCI_H
#define SOMA_VIRTIO_PCI_H
#include <stdint.h>

struct vp_desc { uint64_t dir; uint32_t largo; uint16_t flags, sig; };
struct vp_cola {
    volatile struct vp_desc *desc; volatile uint16_t *disp, *usado;    /* disp: flags, idx, anillo[n]. usado: flags, idx, {id, largo}[n] */
    uint16_t n, indice, puestos, cab[64]; uint32_t ncab; volatile uint16_t *aviso;
};
struct vp_disp { uint8_t b, s, f; volatile uint8_t *comun, *aviso; uint32_t aviso_mult; const char *por_que; };
struct vp_trozo { const void *p; uint32_t n; };

int  vp_busca(uint16_t id, struct vp_disp *d);                  /* 1AF4:id. 0 = encontrado y con sus registros a mano; 1 = no hay; -1 = hay pero no vale (por_que) */
int  vp_arranca(struct vp_disp *d);                             /* reinicia y negocia (solo VERSION_1). 0 = bien */
int  vp_cola_pon(struct vp_disp *d, uint16_t indice, struct vp_cola *q);
void vp_listo(struct vp_disp *d);
/* Un lote: se ponen cadenas (primero los trozos que lee el dispositivo, luego los que escribe) y se envian todas de una vez, esperando
 * a que el dispositivo las devuelva. 0 = devueltas todas; -1 = no caben; -2 = no contesto a tiempo */
void vp_lote(struct vp_cola *q);
int  vp_pon(struct vp_cola *q, const struct vp_trozo *t, int lee, int escribe);
int  vp_envia(struct vp_cola *q, uint32_t espera_ms);
#endif
