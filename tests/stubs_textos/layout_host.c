/* SOMA_457_MAQUETA: el Maquetador, de mentira, para las pruebas de la ventana del procesador de textos en el anfitrion: apunta lo que
 * se le pide (el motor de verdad, docgen + tex.c + el agente, se prueba aparte) y pinta un rectangulo donde irian las paginas. */
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "layout.h"
void fb_fill_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
char g_lh_ruta[256] = "", g_lh_fuente[4096] = "", g_lh_pedido[600] = "", g_lh_revisa[600] = "", g_lh_exporta[8] = "", g_lh_estado[160] = "";
int g_lh_vista, g_lh_zoom = 100, g_lh_recargas, g_lh_ediciones, g_lh_copias, g_lh_teclas, g_lh_ocupado, g_lh_rueda, g_lh_areas;
uint32_t g_lh_ver = 1;
int  layout_hay(void) { return g_lh_fuente[0] != 0; }
uint32_t layout_version(void) { return g_lh_ver; }
const char *layout_ruta(void) { return g_lh_ruta; }
const char *layout_estado(int *ok) { if (ok) *ok = 1; return g_lh_estado; }
const char *layout_fuente(uint32_t *n) { if (n) *n = (uint32_t)strlen(g_lh_fuente); return g_lh_fuente; }
void layout_info(char *o, int cap) { snprintf(o, (size_t)cap, "%s", g_lh_fuente[0] ? "1 p\303\241gina  \302\267  A4  \302\267  LaTeX" : ""); }
int  layout_viendo_fuente(void) { return g_lh_vista; }
void layout_ver(int fuente) { g_lh_vista = fuente != 0; g_lh_ver++; }
void layout_zoom(int d) { g_lh_zoom += d * 10; g_lh_ver++; }
void layout_zoom_txt(char *o, int cap) { snprintf(o, (size_t)cap, "%d %%", g_lh_zoom); }
void layout_recargar(void) { g_lh_recargas++; }
void layout_editar(void) { g_lh_ediciones++; }
void layout_copiar(void) { g_lh_copias++; }
int  layout_ocupado(void) { return g_lh_ocupado; }
int  layout_exportar(const char *fmt) { if (!g_lh_fuente[0]) return -1; snprintf(g_lh_exporta, sizeof g_lh_exporta, "%s", fmt); g_lh_ver++; return 0; }
int  layout_generar(const char *desc) { if (!desc || !desc[0]) { snprintf(g_lh_estado, sizeof g_lh_estado, "Escribe primero qu\303\251 documento quieres"); return -2; } snprintf(g_lh_pedido, sizeof g_lh_pedido, "%s", desc); g_lh_ver++; return 0; }
int  layout_revisar(const char *deseos) { if (!g_lh_fuente[0]) return -2; snprintf(g_lh_revisa, sizeof g_lh_revisa, "[%s]", deseos ? deseos : ""); return 0; }
void layout_abre_fuente(const char *src, uint32_t len, const char *ruta) { if (len >= sizeof g_lh_fuente) len = sizeof g_lh_fuente - 1; memcpy(g_lh_fuente, src, len); g_lh_fuente[len] = 0; if (ruta) snprintf(g_lh_ruta, sizeof g_lh_ruta, "%s", ruta); g_lh_ver++; }
void layout_abre_fuente_ruta(const char *ruta) { snprintf(g_lh_ruta, sizeof g_lh_ruta, "%s", ruta); snprintf(g_lh_fuente, sizeof g_lh_fuente, "\\documentclass{article} (de %s)", ruta); snprintf(g_lh_estado, sizeof g_lh_estado, "Abierto: %s", ruta); g_lh_ver++; }
void layout_area(int x, int y, int w, int h) { g_lh_areas++; if (w > 40 && h > 40) fb_fill_rect((uint32_t)(x + 20), (uint32_t)(y + 20), (uint32_t)(w - 40), (uint32_t)(h - 40), g_lh_vista ? 0x00102030u : 0x00F0F0F0u); }
int  layout_area_raton(int32_t mx, int32_t my, int x, int y, int w, int h, int wheel, int held, int clic) { (void)mx; (void)my; (void)x; (void)y; (void)w; (void)h; (void)held; (void)clic; if (wheel) { g_lh_rueda += wheel; return 1; } return 0; }
int  layout_area_tecla(char c, int ctrl) { (void)c; (void)ctrl; g_lh_teclas++; return 1; }
