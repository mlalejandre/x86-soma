/* SOMA_733_GESTOR_DESCARGAS: el Gestor de descargas (la ventana "Descargas" y el servicio que baja). El motor es gestor_desc.c; aqui,
 * la red (netsvc, ring 3, con "Range"), los archivos (/usuario/Descargas), el estado (/etc/descargas.txt), los trabajadores y la
 * ventana: cada descarga con su barra, velocidad y tiempo que queda; pausar, reanudar, cancelar, reintentar, abrir la carpeta, quitar
 * de la lista, pausar o reanudar todas, limpiar las terminadas y pegar una direccion para bajarla. */
#ifndef SOMA_GESTOR_APP_H
#define SOMA_GESTOR_APP_H
#include <stdint.h>
uint32_t gestor_pide(const char *url);        /* empieza (o sigue) a bajar esa direccion: su id (0 si no vale). Arranca el servicio */
void gestor_arranca(void);                    /* el servicio (lee la lista y sigue con lo que quedo a medias); una vez */
void gestor_app_init(void);
void gestor_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  gestor_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  gestor_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  gestor_app_key(char c);                  /* 0 = Esc sin nada que hacer (cerrar la ventana) */
int  gestor_app_tick(void);                   /* 1 = repintar (avanzo alguna descarga) */
uint32_t gestor_app_version(void);
int  gestor_app_clip_op(int op);
int  gestor_orden(const char *args, char *out, uint32_t max);   /* la orden "descargas" de la Terminal */
#endif
