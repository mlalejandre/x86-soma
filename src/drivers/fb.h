#ifndef SOMA_FB_H
#define SOMA_FB_H

#include <stdint.h>
#include <stddef.h>
#include "medida_barrido.h"   /* SOMA_903_MEDIR_VOLCADO */

/* Resoluciones estándar */
#define FB_RES_FHD_W     1920
#define FB_RES_FHD_H     1080

#define FB_RES_HD_W      1280
#define FB_RES_HD_H      720

#define FB_RES_SVGA_W    800
#define FB_RES_SVGA_H    600

#define FB_VIRT_ADDR     0x00000000E0000000ULL
#define FB_BGA_PAGINAS   4096u                 /* SOMA_1602_CAMBIO_BUFER: lo que fb_init proyecta de la tarjeta Bochs (16 MB) */

/* Paleta de colores TrueColor (0x00RRGGBB / 0xAARRGGBB) */
#define COLOR_DEEP_NAVY  0x000F172A
#define COLOR_ROYAL_BLUE 0x001E3A8A
#define COLOR_PURPLE     0x00311042
#define COLOR_EMERALD    0x00064E3B
#define COLOR_DARK       0x00090D13
#define COLOR_WHITE      0x00FFFFFF
#define COLOR_CYAN       0x0038BDF8
#define COLOR_CARD_BG    0x001E293B

/* Inicialización y control de resolución */
int  fb_init(void);
int  fb_set_mode(uint32_t width, uint32_t height);
int  fb_set_logical(uint32_t w, uint32_t h);   /* SOMA_225_AJUSTES: resolucion de trabajo escalada a la pantalla (0 = nativa) */
uint32_t fb_hw_width(void);                    /* resolucion real de la pantalla */
uint32_t fb_hw_height(void);
int  fb_scaled(void);
void fb_restore_text_mode(void);
int  fb_is_active(void);

uint32_t fb_get_width(void);
uint32_t fb_get_height(void);
volatile uint32_t *fb_get_buffer(void);

/* Gestión de Doble Búfer y Presentación (lista de rectángulos sucios) */
void fb_damage(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_present(void);

/* SOMA_PARCHE_012_RENDER */
void fb_clear_changed(uint32_t color);
/* SOMA_1610_ARRASTRE_LISO: 1 mientras se arrastra o estira una ventana: copiar cuando el barrido no pase por ella */
void fb_liso(int on);
/* SOMA_1606_CAPA_ARRASTRE: guardar el bufer de dibujo y volver a el reponiendo solo lo dibujado desde entonces (1 = hecho) */
int  fb_capa_guarda(void);
int  fb_capa_repone(void);
void fb_capa_suelta(void);
int  fb_capa_aparta(void);                          /* solo para comprobarla: aparta el bufer y su cuenta, y vuelve a ellos */
void fb_capa_vuelve(void);
size_t fb_capa_bytes(void);               /* borra solo lo dibujado desde el ultimo borrado */
void fb_fondo_pon(const uint32_t *px, uint32_t w, uint32_t h);   /* SOMA_501_FONDO: imagen de fondo del escritorio (0 = color) */
void fb_fondo_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);   /* SOMA_921_BARRA_FLOTANTE: el fondo del escritorio en un rectangulo */
void fb_clear_fondo(uint32_t color);                 /* SOMA_501_FONDO: como fb_clear, con la imagen de fondo si la hay */
void fb_clear_changed_fondo(uint32_t color);         /* SOMA_501_FONDO: como fb_clear_changed, reponiendo la imagen */
void fb_tema_pon(int claro);                         /* SOMA_502_TEMA: 1 = las primitivas pintan con los colores del tema claro */
int  fb_tema_puesto(void);
uint32_t fb_tema_color(uint32_t c);   /* SOMA_927_TEMA_BARRA: el color como lo pintan las primitivas con el tema puesto (para quien escribe pixeles) */
int  fb_arranque_pendiente(void);    /* SOMA_929_TRANSICION: 1 = el logo de arranque sigue a la vista, esperando al escritorio */
void fb_arranque_transicion(void);   /* el escritorio ya pinto lo que toca: fundido del logo a eso (una vez) */
void fb_arranque_tick(void);         /* en cada vuelta de los bucles que esperan: el fundido cuando toca */
extern volatile int fb_verify_enabled;               /* depuracion: ver fb_debug_verify */
uint32_t fb_debug_vram_diff(void);                   /* SOMA_209: pixeles de pantalla distintos del backbuffer */
uint32_t fb_debug_verify(uint32_t bg);               /* pixeles != fondo fuera de lo marcado sucio */
void fb_debug_stats(uint32_t *frames, uint32_t *bad_total, uint32_t *bad_worst);
void fb_present_full(void);
/* SOMA_725_CONSOLAS_REVISION: espera al retrazado vertical si la tarjeta lo dice (el bit 3 del puerto VGA 3DA; se comprueba una vez
 * que cambia de verdad). 1 si se espero; 0 si no se puede saber (y no espera). Para los juegos: sin el, la copia a la pantalla
 * puede caer a mitad del barrido y se ve un corte horizontal. */
int  fb_espera_retrazo(void);

/* SOMA_PARCHE_021_FPU: pantalla en exclusiva para un proceso de usuario. Mientras dura, la GUI no dibuja. */
int  fb_user_begin(uint32_t w, uint32_t h);      /* 0 | -16 ocupada | -19 sin pantalla grafica | -22 tamano no valido */
void fb_user_end(void);
int  fb_user_exclusive(void);

/* Recorte (Scissor Clipping) */
void fb_set_clip(int32_t x, int32_t y, int32_t w, int32_t h);
void fb_reset_clip(void);
void fb_clip_limite(int32_t x, int32_t y, int32_t w, int32_t h);   /* SOMA_519_TAPADAS: ningun recorte sale de ahi */
void fb_clip_ventana(int32_t x, int32_t y, int32_t w, int32_t h);  /* SOMA_947_VENTANA_RECORTADA: el cuerpo de la ventana que se pinta: ni quitando el recorte se sale */
void fb_clip_ventana_quita(void);
void fb_clip_sin_limite(void);
void fb_zona(int32_t x, int32_t y, int32_t w, int32_t h);   /* SOMA_807: todo el dibujo, solo dentro de ahi */
void fb_zona_quita(void);
int  fb_zona_fallo(void);
int  fb_zona_rect(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);
void fb_get_clip_logico(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);   /* SOMA_802: el pedido, antes del limite */
void fb_mueve_v(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dy);         /* SOMA_802: mover lo pintado dy filas */
int  fb_tr_activa(void);
int  fb_tr_fuerza(int32_t x, int32_t y, int32_t w, int32_t h);   /* SOMA_808: recien pintado: se mezcla siempre al volcar */
int  fb_tr_fuerza_ok(void);
void fb_tr_no_cabe(void);
void fb_vigila(int32_t x, int32_t y, int32_t w, int32_t h);                      /* SOMA_804: contar lo que se dibuja ahi */
uint32_t fb_vigila_cuenta(void);                                                         /* SOMA_802: la ventana activa es translucida */
void fb_get_clip(int32_t *x0, int32_t *y0, int32_t *x1, int32_t *y1);

/* Primitivas gráficas optimizadas */
void fb_clear(uint32_t color);
void fb_draw_pixel(uint32_t x, uint32_t y, uint32_t color);
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb_draw_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);

/* Geometría moderna para UI y Web */
void fb_fill_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color);
void fb_draw_rounded_rect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t color);
void fb_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t color);
void fb_fill_circle(int32_t cx, int32_t cy, int32_t r, uint32_t color);
void fb_gradient_v(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c_top, uint32_t c_bottom);

/* SOMA_PARCHE_028_UI: geometria suavizada, sombras y esquinas redondeadas de ventana.
 * fb_fill_rounded_rect / fb_draw_rounded_rect ya dibujan con antialias; estas variantes aceptan alfa (0xAARRGGBB). */
void fb_fill_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);
void fb_stroke_rrect_aa(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t argb);     /* contorno de 1 px */
void fb_draw_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t blur, int32_t off_y, uint32_t argb);
void fb_draw_box_shadow(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, int32_t dx, int32_t dy, int32_t spread, int32_t blur, uint32_t argb);
void fb_line_aa(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t width16, uint32_t argb);   /* unidades: 1/16 px */
int  fb_read_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t *out);
int  fb_corners_save(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t *buf);          /* buf: 4*r*r pixeles; 1 = guardado */
void fb_corners_restore(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, const uint32_t *buf);
#define FB_CGUARD_R 16
struct fb_cguard { int32_t x, y, w, h, r; uint32_t border; int valid, applied; uint32_t save[2][FB_CGUARD_R * FB_CGUARD_R]; uint32_t res[2][FB_CGUARD_R * FB_CGUARD_R]; };
void fb_cguard_capture(struct fb_cguard *g, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r);
void fb_cguard_apply(struct fb_cguard *g, uint32_t border_argb);
void fb_cguard_keep(const struct fb_cguard *g);                                                     /* NULL = ninguna */

/* Transparencias y Composición Alfa */
uint32_t fb_blend_color(uint32_t bg, uint32_t fg);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color);

/* Renderizado de Mapas de Bits, Fotografías y Frames de Vídeo */
void fb_blit(int32_t dx, int32_t dy, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride);
void fb_blit_alpha(int32_t dx, int32_t dy, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride);
void fb_blit_scale(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride);
void fb_pantalla_sola(int on);
void fb_acc_pon(int filtro, int lupa);           /* SOMA_601_ACCESIBILIDAD: 0 normal 1 contraste 2 invertido 3 grises; lupa 0 o 2..6 */
int  fb_acc_filtro_de(void);
int  fb_acc_lupa_de(void);   /* SOMA_579: 1 = fb_present no pinta capas del escritorio encima */
void fb_blit_scale_suave(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride);   /* SOMA_579: bilineal */
void fb_blit_scale_nitida(int32_t dx, int32_t dy, int32_t dw, int32_t dh, const uint32_t *src, int32_t sw, int32_t sh, int32_t stride);   /* SOMA_1254: bloques limpios, sin escalones desiguales; para las pantallas de los ordenadores */

/* SOMA_VECTOR_FONTS_PATCH: mascara alfa 8 bpp (texto e iconos vectoriales) */
void fb_draw_mask8(int32_t x, int32_t y, const uint8_t *mask, int32_t w, int32_t h,
                   uint32_t rgb, uint32_t alpha);

/* Glifos 8x8 1bpp */
void fb_draw_glyph8(int32_t x, int32_t y, const uint8_t *glyph, uint32_t fg, int scale);
void fb_draw_glyph8_nodmg(int32_t x, int32_t y, const uint8_t *glyph, uint32_t fg, int scale);

/* Cursor overlay: compuesto directamente en VRAM al presentar */
void fb_cursor_set_image(const uint32_t *argb, int32_t w, int32_t h);
/* PARCHE 085: punto activo del puntero y ventanas translucidas */
void fb_cursor_set_hotspot(int32_t hx, int32_t hy);
void fb_tr_begin(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha);   /* captura lo de debajo; alpha 255 = opaca */
void fb_tr_off(void);
void fb_tr_release(void);
/* SOMA_963_TRANSFORMA: capas que se anidan (dibujar aparte y colocar despues) */
/* SOMA_1132_FIRMA: el proceso del navegador puede pasar una pagina sin pintarla (fb_firma = 1): cada primitiva, en vez de escribir puntos, se apunta en los
 * cuadros de FF_W x FF_H que toca. Dos pasadas con el mismo numero en un cuadro lo dejan igual: solo hay que pintar los que cambian (web_vivos.inc) */
#define FF_W 64
#define FF_H 32
#ifdef SOMA_WEBSVC
extern int fb_firma;
void fb_firma_pon(uint64_t *t, int cols, int32_t y0);       /* t: cols por fila, desde la fila y0 / FF_H del documento; la fila 0 del bufer es y0. t = 0: se acabo */
void fb_firma_op(int32_t x, int32_t y, int32_t w, int32_t h, uint64_t que);      /* algo pintado en ese sitio que depende de `que` */
uint64_t fb_firma_de(uint64_t h, const void *d, size_t n);  /* un numero de lo que hay en d */
int fb_firma_rejilla(uint64_t *g, int c0, int f0, int cols, int filas, int32_t dx, int32_t dy, int32_t *y0);      /* SOMA_1306: el grupo que viene, tambien por cuadros */
uint64_t fb_firma_grupo(void);                               /* de lo que se ha pintado entre el ultimo fb_capa_mete y su fb_capa_saca */
#else
#define fb_firma 0
static inline void fb_firma_op(int32_t x, int32_t y, int32_t w, int32_t h, uint64_t que) { (void)x; (void)y; (void)w; (void)h; (void)que; }
static inline uint64_t fb_firma_de(uint64_t h, const void *d, size_t n) { (void)d; (void)n; return h; }
static inline uint64_t fb_firma_grupo(void) { return 0; }
static inline int fb_firma_rejilla(uint64_t *g, int c0, int f0, int cols, int filas, int32_t dx, int32_t dy, int32_t *y0) { (void)g; (void)c0; (void)f0; (void)cols; (void)filas; (void)dx; (void)dy; (void)y0; return 0; }
#endif
int  fb_capa_mete(uint32_t *buf, uint32_t w, uint32_t h);      /* 1 = se dibuja en buf hasta fb_capa_saca */
void fb_capa_saca(void);
void fb_mezcla_pre(int32_t x, int32_t y, const uint32_t *src, int32_t w, uint32_t op);   /* una fila premultiplicada */
void fb_funde(int32_t x, int32_t y, int32_t w, int32_t h, const uint32_t *antes, uint32_t op);
void fb_target_begin(uint32_t *buf, uint32_t w, uint32_t h);   /* PARCHE 088: dibujar en un bufer propio */
void fb_target_end(void);
int  fb_target_on(void);   /* SOMA_526_CANVAS: 1 si ya se dibuja en un bufer propio (no se anida) */
struct fb_info { uint32_t w, h, bpp, pitch, active, hw_id; uint64_t phys, backbuffer_bytes, tr_bytes, presents; const char *driver; };
/* SOMA_885_SIN_DESGARRO: con fb_sincro activo (lo piden los emuladores mientras se juega; se cuentan las peticiones), fb_present espera
 * a que el barrido de la pantalla no este en las lineas que va a copiar (fb_barrido_espera; solo si la plataforma la da) */
extern uint32_t (*fb_barrido_espera)(int32_t y0, int32_t y1);
void fb_sincro(int on);
/* SOMA_903_MEDIR_VOLCADO: megadrive medir. fb_barrido_med lo da la plataforma (barrido.c); el volcado mide cada copia de la zona del
 * juego y, si antes se aviso con fb_juego_cuadro (la aplicacion acaba de pintar un cuadro nuevo), cuenta ese cuadro. */
extern const struct barrido_med_ops *fb_barrido_med;
extern const char *fb_barrido_why;                 /* por que no hay barrido (lo pone el arranque) */
extern int (*fb_barrido_reintenta)(void);          /* SOMA_904_LEER_BARRIDO: 0 = ya se puede; fb_sincro lo llama al empezar a jugar si aun no hay barrido */
/* SOMA_1602_CAMBIO_BUFER: el controlador de la pantalla ofrece cambio de bufer (pantalla_ctl.h); 0 lo retira. No en el proceso del navegador */
struct pantalla_cambio;
void fb_cambio_pon(const struct pantalla_cambio *c);
void fb_cambio_apagado(void);          /* SOMA_1614_INTEL_CAMBIO */
void fb_cambio_prueba(uint32_t ms); int fb_cambio_probando(void); void fb_cambio_corta(void);
int  fb_cambio_orden(int on);                      /* 0 o 1: lo apaga o lo enciende; otro valor: solo consulta. Devuelve 1 si esta en uso */
uint32_t fb_ctl_texto(char *o, uint32_t cap);      /* pantalla controlador */
uint32_t fb_cambio_comprueba(void);                /* puntos de la memoria que se ve distintos del bufer de dibujo (sin puntero ni destellos) */
/* SOMA_1603_VIRTIO_GPU: un controlador con salida propia (pone el modo y la memoria; se le envian las zonas que cambian) */
struct pantalla_salida;
void fb_salida_pon(const struct pantalla_salida *s);
/* SOMA_1604_PUNTERO: un controlador que pinta el puntero por su cuenta; fb_puntero_orden: 0/1 lo apaga o enciende, devuelve 1 si lo lleva el */
struct pantalla_puntero;
void fb_puntero_pon(const struct pantalla_puntero *c);
void fb_puntero_apagado(void);         /* SOMA_1616_INTEL_PUNTERO */
/* SOMA_1617_INTEL_PLANO: la imagen de un video o un juego a pantalla completa, estirada por la grafica. fb_plano_imagen: 1 = la ensena ella
 * (no hay que pintar ni volcar nada); 0 = no puede, o esta apagado: pintala como siempre, vuelca y llama a fb_plano_quita */
struct pantalla_plano;
void fb_plano_pon(const struct pantalla_plano *p, int encendido);
int  fb_plano_imagen(const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh);
void fb_plano_quita(void);
int  fb_plano_cede(uint32_t ms);       /* para las capturas de pantalla */
/* SOMA_1624_FILTRO_GRAFICA: lo mismo, con un modo de imagen de Consolas hecho por la grafica. fb_filtro_orden: 0 o 1 lo apaga o lo enciende; otro
 * valor solo consulta. 1 = encendido y con quien */
int  fb_plano_filtro(int modo, const uint32_t *px, int32_t w, int32_t h, int32_t paso, int32_t x, int32_t y, int32_t dw, int32_t dh);
int64_t fb_reparto(int64_t n);                 /* SOMA_1642_AHORRO_A_PRUEBA: 0 = solo consultar */
int  fb_plano_video(const uint8_t *yuv, int32_t w, int32_t h, int32_t x, int32_t y, int32_t dw, int32_t dh);   /* SOMA_1625_VIDEO_GRAFICA: YUV 4:2:0 seguido */
int  fb_filtro_orden(int on);
int  fb_plano_orden(int on);           /* 0 o 1 lo apaga o lo enciende; otro valor solo consulta. 1 = encendido y con quien */
int  fb_puntero_orden(int on);
void fb_juego_cuadro(void);
int32_t fb_linea_fisica(int32_t y);                /* SOMA_905_ATAR_RETRAZADO: y del escritorio -> linea del panel (si Ajustes lo estira) */
void fb_medida_cero(void);
int  fb_medida_lee(struct barrido_medida *o);      /* 1 = hay medidas del barrido; 0 = no (o->why dice por que si lo sabe) */
int  fb_sincro_activa(void);
int  fb_juego_activo(void);        /* SOMA_886_GRABAR_60: alguien pidio fb_sincro (una partida en marcha), haya o no barrido */
uint64_t fb_volcados(void);        /* SOMA_886_GRABAR_60: volcados hechos (fb_present) */
uint32_t fb_hw_alto(void);
void fb_get_info(struct fb_info *o);   /* PARCHE 089 */   /* PARCHE 086: libera las capas (opacidad 100 %) */
void fb_tr_exclude(int32_t x, int32_t y, int32_t w, int32_t h);                /* zona opaca solo en el proximo volcado */
uint32_t *fb_rect_save(int32_t x, int32_t y, int32_t w, int32_t h);
int fb_rect_mini(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t *out, int32_t ow, int32_t oh);   /* SOMA_909_BARRA_GRUPOS: miniatura de la pantalla */
void fb_rect_blend_saved(uint32_t *saved, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t alpha);
void fb_mezcla_rect(int32_t x, int32_t y, int32_t w, int32_t h, const uint32_t *de, const uint32_t *a, uint32_t alfa);   /* SOMA_567_PANEL_SUAVE */
void fb_cursor_show(int32_t x, int32_t y);
/* SOMA_452_BORDE_VIVO: destello que gira por el borde de una ventana (i = 0..5), pintado solo en pantalla al volcar. fase16: donde va
 * la cabeza (0..65535 = una vuelta); ex: rectangulos (x, y, w, h) de las ventanas de delante, donde no se pinta. */
void fb_halo(int i, int on, int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, uint32_t rgb, uint32_t fase16, const int32_t (*ex)[4], int nex);
int  fb_halo_activos(void);
void fb_cursor_hide(void);
int  fb_rastro_prueba(char *o, uint32_t cap);   /* SOMA_852_RASTRO_RATON: "pantalla rastro" */
int  fb_cursor_rescate(int32_t x, int32_t y);   /* SOMA_816_RATON_PRIMERO: mover el puntero sin esperar al escritorio */
void fb_cursor_pintado(int32_t *x, int32_t *y); /* SOMA_816: donde esta pintado (el punto activo) */

#include "gui_font.h"
#include "mouse.h"
#include "gui.h"

#endif
