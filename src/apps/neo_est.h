/* SOMA_1411_NEOGEO_ESTUDIO: la ventana para hacer juegos de Neo Geo ("Crear juegos"). A la izquierda, lo que tiene el juego; en medio, el editor de lo
 * elegido; a la derecha, el juego en marcha, que se para, vuelve atras y se repite; abajo, sus numeros, en barras. Lo que se cambia se guarda
 * solo, se monta y, si el programa es el mismo, sigue en la partida que habia. Los archivos son los de texto y PNG del proyecto: lo que se hace
 * aqui se puede seguir a mano, y al reves (docs/NEOGEO_ESTUDIO.md). El juego lo mueve neo_juego.h. */
#ifndef SOMA_NEO_EST_H
#define SOMA_NEO_EST_H
#include <stdint.h>
void neo_est_init(void);
void neo_est_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  neo_est_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  neo_est_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  neo_est_key(char c);                 /* 0 = Esc sin nada que hacer (cerrar la ventana) */
int  neo_est_tick(void);                  /* 1 = repintar; 2 = solo hay otra imagen del juego */
int  neo_est_render_rapido(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int32_t r[4]);   /* solo esa imagen (r: donde); 0 = hace falta todo */
uint32_t neo_est_version(void);
int  neo_est_clip_op(int op);
int  neo_est_ocupada(void);               /* esta montando (borde vivo) */
int  neo_est_jugando(void);               /* el juego esta en marcha en esta ventana (hay que esperar al retrazado) */
void neo_est_abre(const char *proyecto);  /* por su carpeta en neogeo/; 0 o "": la pantalla de inicio */
/* SOMA_1429_NEOGEO_ORDENES: el depurador, desde la Terminal. La orden la hace la ventana en su turno; lo que contesta, en neo_est_depura_dice (0: aun no) */
void neo_est_depura(const char *orden);
const char *neo_est_depura_dice(void);
void neo_est_cierra(void);                /* se ha cerrado la ventana */
void neo_est_fuera(void);                 /* la ventana ya no esta delante: guarda lo que falte y para el juego */
#endif
