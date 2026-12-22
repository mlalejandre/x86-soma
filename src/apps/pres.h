#ifndef SOMA_PRES_H
#define SOMA_PRES_H
/* SOMA_632_PRES_NUCLEO: Presentaciones en el nucleo: la presentacion abierta, las letras y las imagenes para dibujarla, los archivos
 * (.pres, "SOMA-PRES 1") y la orden "presenta". Las imagenes se decodifican en ring 3 (imgdec), como en el resto de SOMA. */
#include <stdint.h>
#include "pres_core.h"

struct pr_pres *pres_actual(void);               /* la presentacion abierta (se crea la primera vez; 0 sin memoria) */
void pres_tocada(void);                          /* avisa de un cambio (sube la version) */
uint32_t pres_version(void);
int  pres_cambiada(void);                                        /* SOMA_953_A_SALVO: hay cambios sin guardar */
void pres_como_guardada(void);
/* dibuja la diapositiva d en buf (W x H); modo PR_MODO_*; an = 0 sin animaciones. Desde cualquier hilo. */
void pres_pinta(const struct pr_pres *p, int d, uint32_t *buf, int W, int H, uint32_t modo, const struct pr_anim *an);
int  pres_guarda(const char *ruta, char *usada, uint32_t ucap);   /* 0 bien; ruta 0 = Documentos/<nombre>.pres */
int  pres_abre(const char *ruta, char *err, uint32_t emax);
int  pres_pdf(const char *ruta, char *usada, uint32_t ucap, char *err, uint32_t emax);   /* cada diapositiva una pagina (1920x1080) */
int  pres_png(int d, const char *ruta, int ancho, char *err, uint32_t emax);
uint8_t *pres_lee_archivo(const char *ruta, uint32_t max, uint32_t *n);   /* kmalloc; 0 si no se puede */
int  pres_escribe_archivo(const char *ruta, const void *d, uint32_t n);  /* Mi unidad, el almacen o el sistema */
int  cmd_presenta(const char *args, char *out, uint32_t max);
/* ---- SOMA_633_PRES_VENTANA */
const struct pr_lienzo *pres_lienzo(void);       /* las letras y las imagenes de SOMA (para maquetar en la ventana) */
struct pres_arch { char ruta[PR_RUTA]; char nombre[72]; uint64_t tam; };
int  pres_archivos(int imagenes, struct pres_arch *a, int max);   /* .pres (Documentos y /presentaciones) o imagenes */
const char *pres_ruta(void);
/* ---- SOMA_634_PRES_PRESENTAR: pide la pantalla completa (la atiende el escritorio: gui_pres_completa.c) */
void pres_presentar(int desde);
/* ---- SOMA_635_PRES_PPTX: PowerPoint */
int  pres_importa_pptx(const char *ruta, int *avisos, char *err, uint32_t emax);   /* lo lee aislado (ring 3) y guarda sus imagenes al lado */
int  pres_exporta_pptx(const char *ruta, char *usada, uint32_t ucap, char *err, uint32_t emax);
int  pres_completa_pedida(int *desde);         /* 1 = pedida (y se borra el aviso); la atiende el escritorio con pres_completa() */                     /* donde se guardo o abrio por ultima vez ("" = ninguna) */
#endif
