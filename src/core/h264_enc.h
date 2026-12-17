/* SOMA_616_GRABACION_HD: codificador H.264 para grabar la pantalla (perfil Baseline restringido, CAVLC, sin filtro de bloques).
 *
 * Pensado para lo que se ve en un escritorio: la mayor parte de la pantalla no cambia de una trama a otra. Cada macrobloque
 * (16x16) que no ha cambiado desde la trama anterior se salta (P_Skip: no cuesta casi nada); los que cambian van como P 16x16
 * con movimiento cero y su diferencia, y las tramas clave (IDR) con prediccion intra 16x16 (vertical, horizontal o DC). Sin
 * movimiento estimado ni filtro de bloques: rapido y exacto. El resultado lo reproducen todos (VLC, navegadores, moviles...).
 *
 * Puro: sin memoria propia (la da quien llama, h264e_tam) y sin dependencias del nucleo; tests/test_h264_616.c lo compara bit a
 * bit con ffmpeg. Colores: BT.709 de rango limitado, 4:2:0. */
#ifndef SOMA_H264_ENC_H
#define SOMA_H264_ENC_H
#include <stdint.h>

struct h264e;
/* bytes de memoria que necesita para w x h (pixeles) */
uint64_t h264e_tam(uint32_t w, uint32_t h);
/* prepara el codificador en mem (h264e_tam bytes, alineada a 16). qp 16..40 (menos = mas calidad; 22 va bien para texto).
 * clave: una trama clave cada tantas (>= 1). Devuelve el codificador o 0. */
struct h264e *h264e_init(void *mem, uint32_t w, uint32_t h, int qp, uint32_t clave);
/* codifica una trama. rgb: 0x00RRGGBB, stride en pixeles. forzar_clave: esta trama sera IDR. Escribe en out las unidades NAL con
 * su longitud delante (4 bytes, como en MP4) o con codigo de inicio (anexo_b != 0, para un .h264 suelto). Devuelve los bytes
 * escritos (>= 0) o -1 si no caben en cap. *es_clave = 1 si es IDR. */
int32_t h264e_trama(struct h264e *e, const uint32_t *rgb, uint32_t stride, int forzar_clave, int anexo_b,
                    uint8_t *out, uint32_t cap, int *es_clave);
/* SPS y PPS sin longitud ni codigo de inicio (para la caja avcC del MP4). Devuelven bytes. */
uint32_t h264e_sps(struct h264e *e, uint8_t *out, uint32_t cap);
uint32_t h264e_pps(struct h264e *e, uint8_t *out, uint32_t cap);
/* la imagen que vera quien lo reproduzca (planos Y, U y V del tamano de macrobloques), para las pruebas */
void h264e_recon(struct h264e *e, const uint8_t **y, const uint8_t **u, const uint8_t **v, uint32_t *ancho_y, uint32_t *alto_y);
/* estadistica de la ultima trama: macrobloques codificados y saltados */
void h264e_estad(struct h264e *e, uint32_t *codificados, uint32_t *saltados);
/* SOMA_869_GRABAR_NUCLEOS: la trama en n cortes (slices) de filas de macrobloques que se codifican a la vez. reparte(fn, arg, ctx)
 * tiene que llamar a fn(idx, m, arg) para idx = 0..m-1 con cualquier m >= 1 (por ejemplo, smp_parallel, uno en cada nucleo) y
 * volver cuando acaben todos; sin reparte (0), uno detras de otro. Por defecto, 1 corte (como antes del 869). */
#define H264E_CORTES_MAX 8
typedef void (*h264e_reparte)(void (*fn)(int idx, int n, void *arg), void *arg, void *ctx);
void h264e_cortes(struct h264e *e, uint32_t n, h264e_reparte reparte, void *ctx);
/* tope razonable de bytes de una trama para w x h (para reservar el bufer de salida) */
uint32_t h264e_max_trama(uint32_t w, uint32_t h);
#endif
