/* SOMA_372_MEGADRIVE: la aplicacion Mega Drive (al estilo de Gens). Biblioteca de juegos (busca .md .bin .gen .smd en tus carpetas),
 * jugar a pantalla ajustada o a pixel exacto, sonido, pausa, reinicio, 10 ranuras de partida guardada (F5 guardar, F8 cargar, F6/F7
 * ranura), la memoria del cartucho se guarda sola, mando de 3 o 6 botones y la region (Japon, America, Europa) automatica.
 * Teclado como en Gens: flechas, Intro = Start, A S D = A B C, Q W E = X Y Z, Mayus derecha = Modo, Tab = reiniciar, Esc = pausa.
 * La consola se emula en su propio hilo (md_core.h); la ventana solo pinta el ultimo cuadro. */
#ifndef MD_APP_H
#define MD_APP_H
#include <stdint.h>
void md_app_init(void);
void md_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  md_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  md_app_key(char c);                          /* 0 = Esc en la biblioteca (cerrar la ventana) */
int  md_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  md_app_tick(void);
int  md_app_render_rapido(uint32_t x, uint32_t y, uint32_t w, uint32_t h);   /* SOMA_743: solo la imagen del juego (0 = pinta la ventana entera) */
int  md_app_render_parcial(uint32_t x, uint32_t y, uint32_t w, uint32_t h);  /* SOMA_802: la Juegoteca, solo lo que cambio (0 = entera) */
int  md_app_pintado(int32_t *xywh, int max);   /* SOMA_808: lo que pinto el ultimo trozo o cuadro (-1: no cabe) */
int  md_app_sincro(void);       /* SOMA_725_CONSOLAS_REVISION: 1 si se esta jugando (la ventana espera al retrazado para copiar el cuadro) */
int  md_app_teclado(void);      /* SOMA_1276_TECLAS_F: 1 si lo que se juega es un ordenador con teclado: F1-F12 son suyas */
void md_app_retrazo(uint64_t ciclos);   /* SOMA_796_CAMINO: lo que espero el escritorio al retrazado (para megadrive medir) */
uint32_t md_app_version(void);
int  md_app_clip_op(int op);
void md_app_abre(const char *ruta);               /* juega esa ROM */
int  md_cmd(const char *args, char *out, uint32_t max);   /* la orden `megadrive` */
/* piezas puras (pruebas) */
int  md_es_rom(const char *nombre);               /* por la extension */
int  md_cabecera_ok(const uint8_t *cab, uint32_t n, uint32_t tam);   /* los primeros 0x200 bytes parecen de Mega Drive (.md tambien es Markdown) */
void md_base(const char *ruta, char *o, uint32_t cap);   /* "/usuario/roms/Sonic (W).md" -> "Sonic (W)" (para los guardados) */
int  md_app_tactil_px(int32_t mx, int32_t my);   /* SOMA_910_TACTIL_DESLIZA: 0 = arrastrar un dedo no desplaza aqui (el juego); px por muesca */
/* SOMA_931_CONSOLAS_COMPLETA: pantalla completa de verdad (la atiende el escritorio: src/ui/gui_md_completa.c) */
void md_app_pide_completa(void);
int  md_app_completa_pedida(void);              /* 1 (y la consume) si se pidio y el juego esta en marcha */
int  md_app_en_juego(void);
void md_app_pinta_completa(uint32_t W, uint32_t H);   /* el juego (y el menu de pausa o la guia) en toda la pantalla */
int  md_app_en_plano(void); void md_app_plano_puede(int si);              /* SOMA_1617_INTEL_PLANO */
uint32_t md_app_cuadro(void);                   /* sube con cada cuadro del juego */
int  md_app_pausada(void);
void md_app_completa_raton(int32_t mx, int held);
extern int g_completa_dentro;
#endif
