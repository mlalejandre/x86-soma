/* SOMA_608_BLUETOOTH_AUDIO: codificador SBC (el codec obligatorio de A2DP, Bluetooth Specification A2DP 1.3, apendice B).
 * Punto fijo, sin memoria dinamica ni coma flotante: lo usa el proceso aislado btsvc y se prueba en el anfitrion contra el
 * decodificador de ffmpeg. Solo 8 subbandas (las aceptan todos los auriculares). */
#ifndef SOMA_SBC_ENC_H
#define SOMA_SBC_ENC_H
#include <stdint.h>

enum { SBC_F16 = 0, SBC_F32 = 1, SBC_F44 = 2, SBC_F48 = 3 };
enum { SBC_MONO = 0, SBC_DUAL = 1, SBC_ESTEREO = 2, SBC_CONJUNTO = 3 };   /* modo de canal (CONJUNTO = joint stereo) */
enum { SBC_SONORIDAD = 0, SBC_SNR = 1 };                                     /* reparto de bits */

struct sbc_enc {
    uint8_t frec, bloques, modo, reparto, bitpool;      /* bloques: 4, 8, 12 o 16 */
    int32_t X[2][80];                                    /* lo ultimo que entro, por canal (el mas nuevo en X[0]) */
};
/* 0 = configuracion valida (y estado a cero) */
int      sbc_enc_inicia(struct sbc_enc *e, int frec, int bloques, int modo, int reparto, int bitpool);
uint32_t sbc_enc_muestras(const struct sbc_enc *e);     /* muestras por canal de cada trama (bloques * 8) */
uint32_t sbc_enc_tam(const struct sbc_enc *e);          /* bytes de cada trama */
/* una trama con sbc_enc_muestras() muestras por canal (PCM de 16 bits; en estereo, intercaladas I D I D...). Devuelve los bytes
 * escritos o -1 si no caben en cap. */
int      sbc_enc_trama(struct sbc_enc *e, const int16_t *pcm, uint8_t *out, uint32_t cap);
#endif
