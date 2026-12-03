/* SOMA_451_PARTITURAS: sintetizador MIDI por software (General MIDI sencillo), solo con enteros (el nucleo no usa coma
 * flotante). 32 voces; cada familia de instrumentos tiene su modelo: piano (armonicos que se apagan y brillo que baja), organo,
 * cuerda pulsada (Karplus-Strong: guitarra, bajo, arpa), cuerdas y coro (diente de sierra suave, vibrato, ataque lento), metales,
 * lengueta, flauta (con soplo), sintetizador y bateria (canal 10). Sin memoria dinamica: todo va en struct sinte. */
#ifndef SOMA_SINTE_H
#define SOMA_SINTE_H
#include <stdint.h>

#define SN_VOCES 32
#define SN_TAB   2048                   /* muestras de una forma de onda */
#define SN_KS    2048                   /* linea de retardo de la cuerda pulsada (hasta 24 Hz a 48 kHz) */
enum { SN_PIANO, SN_ORGANO, SN_PULSADA, SN_CUERDAS, SN_COROS, SN_METAL, SN_LENGUETA, SN_FLAUTA, SN_SINTE, SN_BATERIA, SN_CAMPANA, SN_MODELOS };

struct sn_voz {
    uint8_t on, suelta, canal, nota, vel, modelo;
    uint32_t ph, inc, ph2, inc2, edad;
    int32_t env, env_d, env_r, env_a, env_pico, env_s;    /* envolvente en Q24 */
    int32_t brillo, brillo_d, lp1, lp2;                    /* filtro paso bajo de un polo (dos en serie) */
    int32_t gl, gr;                                        /* ganancia izquierda/derecha (Q15) */
    uint32_t ruido;
    uint16_t ks_len, ks_pos; int32_t ks_frac;               /* cuerda pulsada */
    int32_t barrido;                                       /* bateria: el tono baja */
};
struct sn_canal { uint8_t programa, volumen, pan, expresion; };
struct sinte {
    uint32_t frec;
    struct sn_voz v[SN_VOCES];
    struct sn_canal c[16];
    int16_t tab[SN_MODELOS][SN_TAB];
    int16_t ks[SN_VOCES][SN_KS];
    uint32_t reloj;
    int32_t volumen;                                       /* general, Q8 (256 = 1) */
};
void sn_init(struct sinte *s, uint32_t frec);
/* tipo: 0 suelta la nota, 1 la toca (vel 1..127), 2 cambio de programa (nota = programa), 3 volumen del canal (nota = 0..127),
 * 4 pan (nota), 5 todas fuera */
void sn_evento(struct sinte *s, int tipo, int canal, int nota, int vel);
void sn_mezcla(struct sinte *s, int16_t *estereo, int muestras);
int  sn_activas(const struct sinte *s);
int  sn_modelo(int programa);
#endif
