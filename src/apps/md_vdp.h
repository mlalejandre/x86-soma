/* SOMA_372_MEGADRIVE: el VDP de la Mega Drive (315-5313). Puertos de datos y control, registros, VRAM/CRAM/VSRAM, las tres clases
 * de DMA, contador HV, interrupciones H y V, y el dibujo linea a linea: planos A y B con desplazamiento completo/por celdas/por
 * lineas y vertical por columnas, ventana, sprites (lista enlazada, limites por linea, mascara, colision), prioridades, sombra y
 * brillo y el modo entrelazado 2 (celdas de 8x16). Puro: se compara con Genesis Plus GX (tests/test_md_372.py). */
#ifndef SOMA_MD_VDP_H
#define SOMA_MD_VDP_H
#include <stdint.h>

#define VDP_ANCHO 320
#define VDP_ALTO  240

struct vdp {
    uint8_t vram[65536];
    uint16_t cram[64], vsram[40];
    uint8_t reg[32];
    uint16_t dir; uint8_t codigo; int pendiente;
    uint16_t estado;
    int linea, lineas_cuadro, pal;
    int hint_cont, hint_pend, vint_pend;
    int dma_fill_pend; int dma_ciclos;         /* SOMA_718_MD_FLUIDEZ: palabras de la ultima DMA de la 68000 (md_core.c las convierte en tiempo) */
    uint16_t leido;                            /* el dato precargado para las lecturas */
    int impar;                                 /* cuadro impar (entrelazado) */
    uint32_t pal_rgb[64];                      /* CRAM ya convertida (normal, sombra, brillo se calculan al vuelo) */
    uint32_t *pantalla; int ancho_px, alto_px; /* lo dibujado: ancho 256 o 320; alto 224 o 240 */
    void *ctx;
    uint16_t (*lee_bus)(void *ctx, uint32_t dir);   /* DMA de 68000 */
    int  hcont_ciclos;                         /* ciclos de 68000 dentro de la linea (contador H) */
    /* SOMA_896_DECO_ORIGEN: el rastreo de origen (0 al jugar). De cada byte de la VRAM y de cada color de la CRAM, de donde vino (una
     * direccion de la ROM + 1, o 0). Lo que escribe la 68000 por el puerto de datos trae sus etiquetas en ti_pend (md_core.c); la DMA
     * las pide a ti_bus */
    uint32_t *ti_vram, *ti_cram;
    uint32_t ti_pend[4]; int ti_np;
    uint32_t (*ti_bus)(void *ctx, uint32_t dir);
};
void vdp_reinicia(struct vdp *v, int pal);
void vdp_esc_ctrl(struct vdp *v, uint16_t d);
void vdp_esc_datos(struct vdp *v, uint16_t d);
uint16_t vdp_lee_ctrl(struct vdp *v);
uint16_t vdp_lee_datos(struct vdp *v);
uint16_t vdp_lee_hv(struct vdp *v);
void vdp_linea(struct vdp *v, int y);          /* dibuja la linea visible y */
extern uint8_t vdp_fondo[VDP_ANCHO];           /* SOMA_711_32X: de la ultima linea dibujada, 1 donde se ve el color de fondo */
int  vdp_alto(const struct vdp *v);            /* 224 o 240 */
int  vdp_ancho(const struct vdp *v);           /* 256 o 320 */
int  vdp_nivel_irq(const struct vdp *v);       /* 6, 4 o 0 */
void vdp_ack(struct vdp *v, int nivel);
#endif
