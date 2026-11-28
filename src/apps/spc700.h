/* SOMA_380_SNES: la CPU de sonido de la Super Nintendo, el SPC700 (dentro del S-SMP de Sony). Interprete con los accesos al
 * bus de cada instruccion en su orden (tambien las lecturas de relleno, que en los registros de E/S tienen efecto) y sus
 * ciclos internos. Puro: se prueba con SingleStepTests/spc700. */
#ifndef SOMA_SPC700_H
#define SOMA_SPC700_H
#include <stdint.h>

enum { S_C = 1, S_Z = 2, S_I = 4, S_H = 8, S_B = 0x10, S_P = 0x20, S_V = 0x40, S_N = 0x80 };

struct spc700 {
    uint16_t pc;
    uint8_t a, x, y, sp, psw;
    uint8_t parada;                    /* SLEEP o STOP */
    uint64_t ciclos;
    void *ctx;
    uint8_t (*lee)(void *ctx, uint16_t a);
    void (*esc)(void *ctx, uint16_t a, uint8_t v);
    void (*io)(void *ctx);
};

void spc700_reinicia(struct spc700 *s);   /* PC desde $FFFE (la ROM de arranque de la consola) */
void spc700_paso(struct spc700 *s);       /* una instruccion */
#endif
