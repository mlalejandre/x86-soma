/* SOMA_1211_PC_JUEGOS: los juegos de DOS de SOMA PC: cada carpeta de C:\JUEGOS es uno. Se busca con que programa se arranca, y cada uno recuerda la maquina
 * y la velocidad que le van bien. Puro (sobre pc_fat.h): se prueba en tests/test_pc_juegos_1211.c. */
#ifndef SOMA_PC_JUEGOS_H
#define SOMA_PC_JUEGOS_H
#include <stdint.h>
#include "pc_fat.h"
#define PCJ_MAX 96
#define PCJ_PROG 8
#define PCJ_NOM 64
struct pcj {
    char nombre[PCJ_NOM], corto[13];          /* el de la carpeta y el que ve DOS */
    char prog[PCJ_PROG][13]; int n, cual;     /* sus programas, del mas probable al menos; el elegido */
    uint8_t per, vel, visto, oculto;          /* oculto: el usuario lo ha quitado de la lista (SOMA_1294_QUITAR_JUEGOS); maquina y velocidad (los indices de pc_app.c); visto: ya lo ha tocado el usuario */
};
int  pcj_puntos(const char *carpeta, const char *prog);            /* cuanto parece el programa del juego; < 0: es de instalar, configurar o leer */
int  pcj_escanea(struct pcf_vol *v, struct pcj *o, int max);       /* cuantos hay en /JUEGOS (por orden alfabetico); -1 si no esta la carpeta */
uint32_t pcj_bat(const struct pcj *j, char *o, uint32_t cap);      /* el C:\SOMA\JUEGO.BAT que lo arranca */
/* lo que recuerda cada uno: una linea por juego («CORTO.EXT PROG.EXE maquina velocidad», y « -» detras si esta quitado) */
uint32_t pcj_guarda(const struct pcj *j, int n, char *o, uint32_t cap);
int  pcj_aparta(struct pcj *j, int n);                             /* los quitados, al final; devuelve cuantos quedan a la vista */
void pcj_lee(struct pcj *j, int n, const char *t, int pers, int vels);
#endif
