/* SOMA_1603_VIRTIO_GPU: controlador de pantalla para virtio-gpu (QEMU: -device virtio-vga o -device virtio-gpu-pci). Ver virtio_gpu.c. */
#ifndef SOMA_VIRTIO_GPU_H
#define SOMA_VIRTIO_GPU_H
#include <stdint.h>
int virtio_gpu_activa(void);                          /* 0 = hay dispositivo y se ofrece a fb.c; 1 = no toca; -1 = lo hay pero no arranca */
const char *virtio_gpu_por_que(void);                 /* por que no arranco */
uint32_t virtio_gpu_texto(char *o, uint32_t cap);     /* estado y cuentas, para `pantalla controlador` */
#endif
