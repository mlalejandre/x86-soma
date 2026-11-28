/* SOMA_378_MASTER_SYSTEM: lo que la aplicacion Consolas (md_app.c) necesita de cada sistema que emula: reconocer la ROM, cargarla,
 * hacer un cuadro, dar la imagen y el sonido, los mandos, las partidas guardadas y la memoria del cartucho. Cada consola es un
 * struct emu_sis con sus funciones; la aplicacion no sabe nada mas de ellas. */
#ifndef SOMA_EMU_SIS_H
#define SOMA_EMU_SIS_H
#include <stdint.h>

/* botones comunes (los de la Mega Drive tienen el mismo valor que en md_core.h) */
enum { EB_ARRIBA = 1, EB_ABAJO = 2, EB_IZQ = 4, EB_DCHA = 8, EB_B = 16, EB_C = 32, EB_A = 64, EB_START = 128,
       EB_Z = 256, EB_Y = 512, EB_X = 1024, EB_MODO = 2048, EB_L = 4096, EB_R = 8192, EB_MONEDA = 16384, EB_SELECT = 32768 };

struct emu_sis {
    const char *nombre;                /* "Master System" */
    const char *carpeta;               /* donde van sus partidas: "/md", "/sms"... */
    uint32_t tam;                      /* bytes de su estado (lo reserva la aplicacion) */
    uint32_t rom_max;
    int seis;                          /* tiene el mando de 6 botones */
    int region;                        /* se puede elegir la region */
    /* 2 = seguro que es suya (cabecera), 1 = por la extension, 0 = no */
    int  (*reconoce)(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam);
    int  (*carga)(void *e, uint8_t *rom, uint32_t tam, int region, const char *ruta);   /* 0 bien */
    void (*reinicia)(void *e);
    void (*cuadro)(void *e, int dibuja);
    const uint32_t *(*imagen)(void *e, int *w, int *h, int *stride);
    int  (*ancho_tv)(void *e, int w);  /* ancho en pantalla a escala 1 (la Mega Drive estira los 256 a 320) */
    int  aspecto_w, aspecto_h;         /* proporcion de la imagen en "Ajustar" (0 = la de los pixeles) */
    void (*mandos)(void *e, uint32_t b0, uint32_t b1, int seis);
    void (*salida)(void *e, int frec);
    int  (*saca)(void *e, int16_t *out, int max);
    int  (*pal)(void *e);
    const char *(*titulo)(void *e);
    const char *(*region_txt)(void *e);
    uint32_t (*estado_tam)(void);
    uint32_t (*estado_guarda)(void *e, uint8_t *b, uint32_t cap);
    int  (*estado_carga)(void *e, const uint8_t *b, uint32_t n);
    uint8_t *(*sram)(void *e, uint32_t *tam, int *sucia);   /* la memoria de partidas del cartucho (0 si no tiene) */
    void (*sram_limpia)(void *e);
    const char *const (*controles)[2]; /* { "Accion", "Tecla" }... terminado en { 0, 0 } */
    /* SOMA_380_SNES: (opcional) por que no se puede jugar esa ROM, para el aviso; 0 si no hay nada que decir */
    const char *(*no_juega)(const uint8_t *rom, uint32_t tam);
};
extern const struct emu_sis EMU_MD, EMU_SMS, EMU_GG, EMU_NES, EMU_SNES;   /* SOMA_379_NES, SOMA_380_SNES */
extern const struct emu_sis *const EMU_SISTEMAS[];          /* terminado en 0 */
const struct emu_sis *emu_detecta(const char *ruta, const uint8_t *cab, uint32_t n, uint32_t tam);
int  emu_es_rom(const char *nombre);                        /* por la extension: de alguna consola */
const char *emu_extensiones(void);                          /* ".md .bin .gen .smd .sms .gg .nes .sfc .smc" (para los avisos) */
#endif
