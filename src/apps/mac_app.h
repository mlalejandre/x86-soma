/* SOMA_1224_MAC_VENTANA: la ventana SOMA MAC: un Macintosh de los primeros con su pantalla, sus disquetes, sus discos duros y una carpeta compartida. La ROM la pone
 * quien lo usa en /usuario/SOMA MAC/ROM. La maquina corre en su proceso aislado (src/user/macsvc.c); el plan, en docs/SOMA_MAC.md. */
#ifndef SOMA_MAC_APP_H
#define SOMA_MAC_APP_H
#include <stdint.h>
void mac_app_init(void);
void mac_app_close(void);                         /* al cerrar la ventana: apaga */
void mac_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  mac_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  mac_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held);
int  mac_app_key(char c);                         /* 0 = no la usa */
int  mac_app_tick(void);
uint32_t mac_app_version(void);
int  mac_app_encendida(void);
void mac_app_fin(void);                                                        /* SOMA_1253: SOMA se apaga: apagarlo y esperar a que acabe de escribir (hasta cinco segundos) */
void mac_app_pinta_completa(uint32_t W, uint32_t H);
int  mac_app_completa_pedida(void);
int  mac_app_tapa(int32_t mx, int32_t my);        /* 1 si ahi manda el puntero del Mac */
const char *mac_app_encima(const char *rutas, uint32_t n, int32_t mx, int32_t my);      /* que pasaria al soltar ahi esos archivos (0: nada) */
void mac_app_suelta(const char *rutas, uint32_t n, int32_t mx, int32_t my);
void mac_app_vigila(void);                        /* cada segundo (hilo «medios»): si ha cambiado la carpeta de las ROM */
int  mac_cmd(const char *args, char *out, uint32_t max);      /* «abrir somamac ...» */
#ifdef WEB_HOST_TEST
int  mac_app_donde(int a, int id, int *x, int *y);
int  mac_app_paso(uint32_t us);
const int16_t *mac_app_son(uint32_t *n);
#endif
#endif
