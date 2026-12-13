#ifndef MYOS_AUDIO_SYS_H
#define MYOS_AUDIO_SYS_H

#include <stdint.h>

/* SOMA_PARCHE_020_AUDIO: pegamento del audio con el kernel (hilo audiod, comandos, API para procesos). */
void audio_sys_init(void);                              /* arranque: hda_init + hilo audiod (no falla si no hay dispositivo) */
int  audio_sys_available(void);
int  audio_sys_open(uint32_t rate, uint32_t owner_tid); /* 0 = OK; -16 ocupado; -19 sin dispositivo; -22 frecuencia no soportada */
int  audio_sys_write(const void *pcm, uint32_t n);      /* bloquea hasta aceptarlo todo (o 3 s sin avance); devuelve los bytes aceptados */
int  audio_sys_status(uint64_t out[3]);                 /* out = {espacio libre en la FIFO (bytes), reloj de audio (us), huecos}; 0 = OK */
uint32_t audio_sys_flush(void);                        /* descarta la FIFO y devuelve los bytes descartados (0 si cerrado) */
uint32_t audio_sys_fifo_bytes(void);                   /* capacidad de la FIFO */
uint32_t audio_sys_por_delante_ms(void);              /* SOMA_759_BANCO_SNES: ms de sonido por delante de lo que suena (cola + tarjeta) */
void audio_sys_close(int drain);                        /* drain = esperar a que suene lo escrito */
void audio_sys_owner_died(uint32_t tid);                /* un proceso termino: si tenia el audio abierto, se cierra */
/* SOMA_179_T480S: copia de lo que suena. Se llama tras cada porcion aceptada por la FIFO: PCM de 16 bits estereo (frames), frecuencia y
 * frames que aun esperan en la FIFO (sirven para situar el sonido en el tiempo). NULL = sin copia. Quien la da no debe bloquear. */
typedef void (*audio_tap_fn)(const int16_t *stereo, uint32_t frames, uint32_t rate, uint32_t queued_frames);
void audio_sys_set_tap(audio_tap_fn f);
/* SOMA_608_BLUETOOTH_AUDIO: la salida. hw = 0 vuelve a la tarjeta de sonido; si no, todo lo que suene va a ese "hardware" (los
 * auriculares Bluetooth), tambien lo que ya estaba sonando. nombre: para "audio info" y el aviso. */
struct audio_hw;
void audio_sys_salida(const struct audio_hw *hw, const char *nombre);
const char *audio_sys_salida_nombre(void);              /* "" = la tarjeta */
int  audio_sys_command(const char *args, char *out, uint32_t max);   /* shell: audio info|tone|test|play|stop|vol|stat */

#endif
