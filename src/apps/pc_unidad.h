/* SOMA_1204_PC_DISCO: el disco C: de SOMA PC, como una carpeta de SOMA: /usb/SOMA_PC. Lo ven Archivos, la Terminal, los cuadros de abrir y
 * guardar y todas las aplicaciones, porque entra por la capa de unidades (src/core/unidades.c). Con la maquina apagada se lee y se
 * escribe; encendida, solo se lee: DOS guarda la FAT en memoria, y escribir por debajo estropearia el disco. */
#ifndef SOMA_PC_UNIDAD_H
#define SOMA_PC_UNIDAD_H
#include <stdint.h>
#define PCU_RUTA "/usb/SOMA_PC"
void pcu_quiere(const char *imagen, int encendida);   /* que imagen (0 o "": ninguna) y si la maquina la esta usando */
void pcu_mira(void);                                   /* monta o desmonta lo que toque (tambien cada segundo, el hilo «medios») */
int  pcu_montada(void);
struct pcj; int pcu_juegos(struct pcj *o, int max);    /* SOMA_1211_PC_JUEGOS: los de C:\JUEGOS (pcj_escanea); -1 si no hay carpeta o disco */
/* un disco duro nuevo, ya con su particion y su FAT16, de cil cilindros (504 KB cada uno). avance(por ciento) puede parar (1). 0 bien */
int  pcu_crea(const char *imagen, uint32_t cil, int (*avance)(int pc));
#endif
