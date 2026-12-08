/* SOMA_625_AAC: codificador AAC-LC propio (ISO/IEC 14496-3), en enteros: vale para el nucleo (sin coma flotante).
 * 44,1 o 48 kHz, mono o estereo, ventanas largas (seno), MDCT por FFT, factores de escala por banda con SNR parejo y un suelo
 * de -40 dB respecto a la banda mas fuerte, ancho de banda segun la tasa, libros 1 a 11 elegidos por banda, reserva de bits.
 * Cada trama son 1024 muestras por canal; la salida va con 1024 muestras de retraso (la primera trama decodificada es la de
 * arranque: en MP4 se salta con una lista de edicion). Puro: sin memoria dinamica; la estructura la da quien llama (~60 KB, sin estado global). */
#ifndef SOMA_AAC_ENC_H
#define SOMA_AAC_ENC_H
#include <stdint.h>

#define AAC_TRAMA     1024u
#define AAC_MAX_BYTES (768u * 2u)                 /* tope de una trama (6144 bits por canal) */

struct aac_enc {
    uint32_t rate, ch, kbps, ancho_hz, max_sfb;
    int32_t  prev[2][AAC_TRAMA];                  /* la mitad anterior de cada canal */
    int64_t  X[2][AAC_TRAMA];                     /* espectro de la trama en curso */
    int16_t  q[2][AAC_TRAMA];
    uint8_t  sf[2][64], cb[2][64];
    int32_t  reserva, reserva_max;
    uint32_t tramas;
    struct { int32_t x[2048], v[1024]; int64_t re[512], im[512]; uint64_t P[64]; } t;   /* trabajo (sin estaticos: dos codificadores a la vez) */
};
int      aac_enc_abre(struct aac_enc *e, uint32_t rate, uint32_t ch, uint32_t kbps);   /* 0 = bien */
uint32_t aac_enc_asc(const struct aac_enc *e, uint8_t asc[2]);                       /* AudioSpecificConfig (2 bytes) */
/* pcm: 1024 muestras por canal, entrelazadas. Devuelve los bytes de la trama (raw_data_block), o 0 si no cabe en max */
uint32_t aac_enc_trama(struct aac_enc *e, const int16_t *pcm, uint8_t *out, uint32_t max);
#endif
