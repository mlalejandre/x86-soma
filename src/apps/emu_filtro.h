/* SOMA_695_FILTROS: los modos de imagen de Consolas. Se calculan en el proceso de ring 3 de cada partida, justo despues del cuadro y
 * en el mismo nucleo secundario, y salen ya al tamano exacto con el que se van a ver (el nucleo solo copia y pinta):
 *   NITIDA   pixeles tal cual (al mas cercano)
 *   SUAVE    interpolacion bilineal (suaviza los bordes y las texturas)
 *   LINEAS   las lineas de barrido de un televisor (cada linea del juego, con su hueco oscuro debajo)
 *   CRT      un televisor de tubo: lineas de barrido con su perfil, mascara de apertura RGB, un poco de curvatura, vineta en las
 *            esquinas y el brillo compensado
 *   LCD      una pantalla de portatil: rejilla entre los pixeles y un poco de estela (el cuadro anterior se ve detras)
 *   PIXEL    pixel art suavizado sin emborronar: Scale2x / Scale3x (AdvMAME) y luego al tamano de la ventana
 * Solo enteros (el programa se compila con -mgeneral-regs-only). Las tablas de cada modo se calculan una vez por tamano. */
#ifndef SOMA_EMU_FILTRO_H
#define SOMA_EMU_FILTRO_H
#include <stdint.h>

enum { EF_NITIDA = 0, EF_SUAVE, EF_LINEAS, EF_CRT, EF_LCD, EF_PIXEL, EF_N };
#define EF_MAX_W 1280
#define EF_MAX_H 960
#define EF_SRC_MAX (512 * 480)

struct ef_estado {
    int modo, sw, sh, ow, oh;                     /* para que tamanos estan hechas las tablas */
    uint32_t ant[EF_SRC_MAX];                     /* LCD: el cuadro anterior (la estela) */
    int hay_ant;
    /* tablas: por columna y por fila de la salida */
    int32_t cx[EF_MAX_W], cy[EF_MAX_H];           /* coordenada de origen en 16.16 */
    int32_t nx[EF_MAX_W], fx[EF_MAX_W], ny[EF_MAX_H], fy[EF_MAX_H];   /* CRT: posicion normalizada y curvatura (Q15) */
    uint16_t vx[EF_MAX_W], vy[EF_MAX_H];          /* CRT: vineta (Q12) */
    int16_t cerca[EF_MAX_W], x0[EF_MAX_W], x1[EF_MAX_W], px[EF_MAX_W];   /* SOMA_717_REVISION_USUARIO: por columna, la de origen mas cercana, las dos de la mezcla y la de PIXEL */
    uint8_t fxb[EF_MAX_W], borde[EF_MAX_W];       /* SOMA_717: su peso (Q8) y si la siguiente columna es otra (LCD) */
    uint32_t fila[512];                              /* SOMA_717: SUAVE, una fila ya mezclada en vertical */
    uint32_t fila2[512];                             /* SOMA_797_CRT: la de la otra mitad (en el segundo nucleo) */
    uint32_t tmp[EF_MAX_W * EF_MAX_H];            /* PIXEL: Scale2x / Scale3x antes de ajustar; CRT: su tabla por punto (SOMA_797) */
    uint8_t crt_m[EF_MAX_W * EF_MAX_H];           /* SOMA_797_CRT: CRT, el brillo de cada punto (perfil x vineta, Q8) */
    int crt_ok;                                   /* SOMA_797_CRT: la tabla del CRT esta hecha para estos tamanos */
};
extern int ef_crt_tablas;                         /* SOMA_797_CRT: 1 (siempre); 0 = el calculo de antes, para la prueba que los compara */
const char *ef_nombre(int modo);
/* aplica el modo a src (w x h, stride st) y deja ow x oh pixeles seguidos en dst (ow <= EF_MAX_W, oh <= EF_MAX_H) */
void ef_aplica(struct ef_estado *e, int modo, const uint32_t *src, int w, int h, int st, uint32_t *dst, int ow, int oh);
/* SOMA_797_CRT: en dos nucleos. ef_prepara (una vez por cuadro, antes que nada) deja las tablas y dice si el modo se reparte por
 * filas (1) o no (LCD y Pixel art: 0, ef_aplica entero); despues cada nucleo hace sus filas [y0, y1) con ef_filas, parte 0 o 1 */
int ef_prepara(struct ef_estado *e, int modo, int w, int h, int st, int ow, int oh);
void ef_filas(struct ef_estado *e, int modo, const uint32_t *src, int w, int h, int st, uint32_t *dst, int ow, int oh, int y0, int y1, int parte);
#endif
