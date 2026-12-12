/* SOMA_703_SG1000: el Texas Instruments SN76489AN, el sonido de la SG-1000 y la ColecoVision: tres canales de onda cuadrada y uno
 * de ruido (registro de 15 bits con las tomas 0 y 1, el de TI; el de la Master System es el de Sega, de 16), cada uno con su
 * volumen de 2 dB por paso. Lleva su propio remuestreo (media de los pasos de cada muestra) a la frecuencia de salida.
 * Puro: se prueba en el anfitrion (tests/test_sg_703.c). */
#ifndef SOMA_SN76489_H
#define SOMA_SN76489_H
#include <stdint.h>

struct sn76489 {
    int per[4], vol[4], cnt[4], sal[4], ult, ruido;
    uint16_t lfsr;
    int32_t resto;                    /* ciclos de reloj que faltan para el siguiente paso (cada 16) */
    uint32_t frec_reloj;              /* el reloj del chip (3 579 545 en NTSC) */
    int frec_salida; uint32_t pos;
    int32_t acc; int32_t acc_n;
    int16_t buf[4096]; int n;         /* muestras estereo (las dos iguales) */
};
void sn_reinicia(struct sn76489 *p, uint32_t frec_reloj);
void sn_escribe(struct sn76489 *p, uint8_t v);
void sn_avanza(struct sn76489 *p, int ciclos);        /* ciclos del reloj del chip */
void sn_salida(struct sn76489 *p, int frec);
int  sn_saca(struct sn76489 *p, int16_t *o, int max);  /* marcos estereo */
void sn_sanea(struct sn76489 *p);                       /* tras cargar una partida: nada fuera de sus tablas */
#endif
