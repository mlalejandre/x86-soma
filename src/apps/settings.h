#ifndef SOMA_SETTINGS_H
#define SOMA_SETTINGS_H
/* PARCHE 085: Ajustes de la interfaz (de momento: transparencia de las ventanas y fuente). Se guardan en /etc/ui.conf. */
#include <stdint.h>
void settings_load(void);                   /* lee /etc/ui.conf y aplica (al arrancar la GUI) */
int  settings_opacity(void);                /* 40..100 % */
void settings_pon_opacidad(int v);         /* SOMA_803: sin guardarla */
int  settings_active_opaque(void);          /* 1 = la ventana activa no se transparenta */
void settings_render_window(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focus);
/* devuelven 1 si cambio la apariencia (la GUI debe repintar todas las ventanas) */
int  settings_handle_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  settings_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int held);
int  settings_wheel(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel);   /* SOMA_227_IMAGEN: rueda */
int  settings_handle_key(char c);
int  settings_editor_face(void);            /* SOMA_184: cara del editor de texto (FFACE_*, 0 = DejaVu Sans Mono) */
void settings_goto_voz(void);
void settings_goto_redes(void);            /* SOMA_507_CAJONES */
void settings_goto_bluetooth(void);        /* SOMA_597_BLUETOOTH_AJUSTES: "ajustes bluetooth" */
void settings_goto_hora(void);             /* SOMA_332_HORA: "ajustes hora" */
void settings_goto_sonido(void);           /* SOMA_250_TTS: "ajustes sonido" */              /* SOMA_246_VOZ_MODELOS: la proxima vez se ve la pagina Voz ("ajustes voz") */
uint32_t settings_version(void);           /* SOMA_559_AJUSTES_QUIETOS: cambia cuando cambia algo que se ve */
int  settings_tick(void);                   /* SOMA_175C: 1 = la pagina Redes cambio (la GUI repinta) */
#endif
