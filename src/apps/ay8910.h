/* SOMA_705_MSX: el General Instrument AY-3-8910 (el sonido del MSX; tambien en el Super Game Module de la ColecoVision): tres
 * canales de onda cuadrada con periodo de 12 bits, ruido con su periodo de 5 bits y un registro de 17, el mezclador (tono y ruido
 * por canal), la envolvente de 16 pasos con sus 16 formas, el volumen logaritmico y sus dos puertos de entrada y salida (los lee y
 * escribe la consola). Lleva su propio remuestreo y quita la continua (la salida del chip es positiva).
 * Puro: se prueba en el anfitrion (tests/test_msx_705.c). */
#ifndef SOMA_AY8910_H
#define SOMA_AY8910_H
#include <stdint.h>

struct ay8910 {
    uint8_t reg[16], dir;
    int cnt[3], sal[3];
    int cnt_ruido, ruido_sal; uint32_t lfsr;
    int cnt_env, paso_env, sube, para, envol;
    uint32_t reloj;                    /* el del chip (1 789 772 en el MSX) */
    int32_t resto;                     /* ciclos del chip pendientes (cada 8 da un paso) */
    int frec_salida; uint32_t pos;
    int32_t acc, acc_n, cc;            /* suma de la muestra en curso; cc: la continua que se quita */
    int16_t buf[4096]; int n;
    int32_t extra;                     /* lo que suma otro chip a la muestra (el SCC del MSX), en la escala del AY */
};
void ay_reinicia(struct ay8910 *a, uint32_t reloj);
void ay_dir(struct ay8910 *a, uint8_t r);
void ay_escribe(struct ay8910 *a, uint8_t v);
uint8_t ay_lee_reg(const struct ay8910 *a);                /* el registro elegido (el 14 y el 15, los pone la consola) */
void ay_avanza(struct ay8910 *a, int ciclos);              /* ciclos del reloj del chip */
void ay_salida(struct ay8910 *a, int frec);
int  ay_saca(struct ay8910 *a, int16_t *o, int max);
void ay_sanea(struct ay8910 *a);
#endif
