/* SOMA_1203_PC_VENTANA: la ventana SOMA PC: un ordenador de los 90 con su pantalla, su boton de encendido, sus disquetes y su disco
 * duro. La maquina corre en su proceso aislado (src/user/pcsvc.c); aqui estan la ventana, el teclado y los discos (docs/SOMA_PC.md). */
#ifndef SOMA_PC_APP_H
#define SOMA_PC_APP_H
#include <stdint.h>
void pc_app_init(void);
void pc_app_close(void);                          /* al cerrar la ventana: apaga */
void pc_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  pc_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
void pc_app_pinta_completa(uint32_t W, uint32_t H);   /* SOMA_1210_PC_COMPLETA: solo la pantalla del PC, a 4:3 */
int  pc_app_completa_pedida(void);                    /* 1 una vez: entrar, o salir si ya se esta (Alt+Intro, el boton o la orden) */
int  pc_app_tapa(int32_t mx, int32_t my);       /* SOMA_1206_PC_VGA: 1 si ahi el raton es del programa de DOS: el puntero de SOMA sobra */
void pc_app_empuja(int32_t dx, int32_t dy, uint32_t W, uint32_t H);                      /* SOMA_1257: a pantalla completa, lo que se mueve el raton contra el borde */
int  pc_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held);
/* SOMA_1218_PC_ASPECTO: arrastrar archivos encima: que pasaria al soltarlos ahi (0: nada), y soltarlos. rutas, separadas por '\n' */
const char *pc_app_encima(const char *rutas, uint32_t n, int32_t mx, int32_t my);
void pc_app_suelta(const char *rutas, uint32_t n, int32_t mx, int32_t my);
int  pc_app_key(char c);                          /* 0 = no la usa (Esc con la maquina apagada: cerrar) */
int  pc_app_tick(void);
int  pc_app_clip_op(int op);
uint32_t pc_app_version(void);
int  pc_app_encendida(void);
void pc_app_fin(void);                                                        /* SOMA_1253: SOMA se apaga: apagarlo y esperar a que acabe de escribir (hasta cinco segundos) */
void pc_app_vigila(void);                        /* SOMA_1204_PC_DISCO: cada segundo (hilo «medios»): el disco C:, a la vista en /usb/SOMA_PC */
/* las ordenes: «abrir somapc [enciende|apaga|reinicia|disco a|b|c RUTA|fuera|velocidad N|teclea TEXTO|texto|estado]» */
int  pc_cmd(const char *args, char *out, uint32_t max);
#ifdef WEB_HOST_TEST
int  pc_app_donde(int a, int id, int *x, int *y);
int  pc_app_paso(uint32_t us);                    /* las pruebas hacen de hilo */
const int16_t *pc_app_son(uint32_t *n);           /* y miran lo que ha sonado en el ultimo paso */
#endif
#endif
