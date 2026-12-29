/* SOMA_1227_FICHAS: la enciclopedia de SOMA PC y SOMA MAC: la historia de cada ordenador, como es por dentro, lo que se hacia con el, curiosidades y una pregunta.
 * El texto esta en maq_fichas.txt (se puede corregir ahi) y las fotos son de Wikimedia Commons (maq_foto.h). Cada ventana lleva la suya, con su aspecto. */
#ifndef SOMA_MAQ_FICHA_H
#define SOMA_MAQ_FICHA_H
#include <stdint.h>
#include "maq_barra.h"
enum { MFI_PC = 0, MFI_MAC = 1 };                                                 /* el aspecto, y de que familia es la ventana */
enum { MFI_NADA = 0, MFI_SI = 1, MFI_CIERRA = 2, MFI_USA = 3 };                    /* lo que contesta un clic: MFI_USA, que se quiere ese ordenador (mfi_clave) */
enum { MFI_PREG = 8 };                                                             /* SOMA_1293_FICHAS_PC: preguntas por ficha, como mucho */
struct mfi { int estilo, cual, hoja, des, resp[MFI_PREG], foto, grande, pieza, paso; int alto, visto; int x, y, w, h; int mx, my; struct { int x, y, w, h, a, id; } z[160]; int nz; struct mba b; };      /* cual: -1, cerrada; z: donde se pulsa; pieza y paso: del esquema, desde 1 */
int  mfi_n(void);
int  mfi_busca(const char *clave);                                                /* «386», «lcii»...; -1 si no hay */
const char *mfi_clave(int i, char *o, uint32_t max);
const char *mfi_nombre(int i, char *o, uint32_t max);
const char *mfi_sistema(const char *clave, char *o, uint32_t max);                /* SOMA_1237_QUE_INSTALAR: el que se le recomienda */
void mfi_abre(struct mfi *m, int estilo, int cual);
void mfi_pinta(struct mfi *m, int x, int y, int w, int h, int mx, int my);
int  mfi_clic(struct mfi *m, int mx, int my);
int  mfi_mueve(struct mfi *m, int mx, int my, int apretado);                      /* 1 si hay que volver a pintar (SOMA_1252: apretado, para arrastrar la barra) */
int  mfi_desliza(struct mfi *m, int puntos); int  mfi_rueda(struct mfi *m, int pasos);                                         /* pasos > 0, hacia abajo */
int  mfi_tecla(struct mfi *m, char c);                                            /* como mfi_clic */
int  mfi_todas(void);                                                             /* bajar todas las fotos; -1 si no hay Mi unidad */
int  mfi_orden(const char *clave, char *o, uint32_t max);                         /* la ficha, en texto; 0 si no hay de ese */
int  mfi_mal(char *o, uint32_t max);                                              /* para la prueba: lo que falte en alguna; 0 si esta todo */
#ifdef WEB_HOST_TEST
int  mfi_donde(int a, int id, int *x, int *y);
#endif
#endif
