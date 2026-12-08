/* SOMA_616_GRABACION_HD: escritor de MP4/MOV para grabar la pantalla: video H.264 y, si hay, audio PCM de 16 bits ('sowt').
 * Se escribe mientras se graba (no hace falta tener el video en memoria): ftyp, mdat con las tramas y el audio intercalados, y al
 * cerrar la caja moov con los indices; luego se corrige el tamano de mdat reescribiendo los primeros 512 bytes (asi vale tambien
 * para exFAT, que solo reescribe sectores enteros). Puro: la memoria y la salida las da quien llama. */
#ifndef SOMA_MP4_WR_H
#define SOMA_MP4_WR_H
#include <stdint.h>

typedef int (*mp4w_pon_fn)(void *u, uint64_t off, const void *b, uint32_t n);   /* anadir al final (off = lo escrito); 0 = bien */
struct mp4w_cfg {
    uint32_t w, h;                     /* pixeles */
    uint32_t max_tramas;               /* tope de tramas (memoria de los indices) */
    uint32_t arate;                    /* 0 = sin audio; si no, Hz (mono, 16 bits) */
    int mov;                           /* 1 = marca QuickTime (.mov, lo natural con audio PCM); 0 = .mp4 */
    const uint8_t *sps, *pps; uint32_t sps_n, pps_n;
    mp4w_pon_fn pon;                   /* anadir */
    mp4w_pon_fn reescribe;             /* reescribir 512 bytes en el desplazamiento 0 */
    void *u;
    /* SOMA_625_AAC: audio AAC en vez de PCM: cada mp4w_audio_aac es una trama (1024 muestras); "retraso" muestras del principio
     * no se muestran (lista de edicion: la trama de arranque del codificador) */
    int aac; uint32_t ach, aac_kbps, retraso; uint8_t asc[2];
};
struct mp4w {
    struct mp4w_cfg c;
    uint64_t pos, mdat_ini;            /* bytes escritos; donde empiezan los datos de mdat */
    uint8_t cab[512]; uint32_t cab_n;  /* los primeros 512 bytes del archivo (para corregir el tamano de mdat) */
    uint32_t n, nclave, nach;          /* tramas, tramas clave, trozos de audio */
    uint32_t *tam, *dur, *clave; uint64_t *off;
    uint64_t *a_off; uint32_t *a_n; uint32_t max_a; uint64_t a_tot;
    uint64_t dur_ms;
    int err;
};
uint64_t mp4w_tam_indices(uint32_t max_tramas, uint32_t max_trozos_audio);   /* memoria para mp4w_abre */
int mp4w_abre(struct mp4w *m, const struct mp4w_cfg *c, void *mem, uint32_t max_trozos_audio);
int mp4w_video(struct mp4w *m, const uint8_t *d, uint32_t n, uint32_t dur_ms, int clave);   /* una trama (NAL con longitud) */
int mp4w_audio(struct mp4w *m, const int16_t *s, uint32_t muestras);                     /* un trozo de audio */
int mp4w_audio_aac(struct mp4w *m, const uint8_t *d, uint32_t n);                       /* SOMA_625_AAC: una trama AAC */
int mp4w_cierra(struct mp4w *m, uint32_t dur_ultima_ms);   /* escribe moov y corrige mdat. 0 = bien */
#endif
