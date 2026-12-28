/* SOMA_1268_MIDI: el sintetizador General MIDI de SOMA PC, enchufado al puerto MIDI (MPU-401, 330h). Todo calculado: ni muestras grabadas ni bancos de nadie. Cada voz
 * son dos parejas de osciladores (el segundo cambia el timbre del primero), con sus envolventes, un filtro y algo de ruido; la bateria, aparte; y al final, una sala.
 * Solo enteros. Se escribio a partir de la norma General MIDI 1 y de como suena cada familia de instrumentos. */
#ifndef SOMA_PC_MIDI_H
#define SOMA_PC_MIDI_H
#include <stdint.h>
#define GM_VOCES 28
#define GM_TROZO 32u                          /* muestras entre cuenta y cuenta de las envolventes: 0,64 ms */
struct gm_voz {
    uint8_t viva, can, tecla, vel, perc, suelta, sost, ins; uint32_t edad;
    uint32_t f[4], inc[4], x[2]; int32_t env[2], menv[2], amp[2], amp2[2], fb[2], lp, g[2], ruido, nenv;
};
struct gm_can { uint8_t prog, vol, expr, pan, pedal, sala, bank, rpn, rpl; int16_t rueda; uint16_t margen; uint8_t mod; };
struct pc_midi {
    struct gm_voz v[GM_VOCES]; struct gm_can c[16]; uint32_t edad, azar, lfo, callado; uint8_t est, dato[2], nd, sysex, sx[12], sxn, mt32;
    uint32_t i; int16_t bloque[GM_TROZO][2]; uint32_t sp; int16_t pe[4][2400], pt[2][400]; int32_t pd[4], dc[2];
};
void gm_reinicia(struct pc_midi *g);
void gm_byte(struct pc_midi *g, uint8_t b);       /* lo que llega por el cable */
void gm_par(struct pc_midi *g, int32_t *o);       /* una muestra, de los dos lados */
#endif
