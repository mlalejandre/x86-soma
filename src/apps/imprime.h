#ifndef SOMA_IMPRIME_H
#define SOMA_IMPRIME_H
/* SOMA_600_IMPRESION: imprimir sin controladores en impresoras de red IPP Everywhere (casi todas las de los ultimos diez anos).
 * Se busca en la red local (los equipos con el puerto 631), se pregunta a la impresora que admite (Get-Printer-Attributes) y se le
 * manda el PDF si lo acepta; si no, las paginas dibujadas en PWG Raster. Todo en un hilo ("imprime"): nada espera en el escritorio.
 * La impresora elegida se guarda en /etc/impresora.conf. Orden: imprimir. */
#include <stdint.h>

#define IMP_MAX 8
struct imp_impresora {
    char uri[128];            /* http://IP:631/ipp/print */
    char nombre[96];          /* el modelo o el nombre que da la impresora */
    int estado;               /* 3 lista, 4 imprimiendo, 5 parada (IPP) */
    int pdf, raster, color, doble_cara;
};
enum { IMP_LIBRE = 0, IMP_BUSCANDO, IMP_PREPARANDO, IMP_ENVIANDO, IMP_EN_IMPRESORA, IMP_HECHO, IMP_ERROR };
struct imp_estado {
    int fase;                 /* IMP_* */
    char msg[192];
    int paginas, pagina;      /* del trabajo en curso */
    int32_t job_id;
    uint32_t ver;             /* cambia cuando cambia algo */
};
struct imp_opciones { int copias; int doble_cara; int gris; };

int  imp_busca(void);                                   /* en segundo plano; 0 empieza, -1 ya ocupado */
int  imp_lista(struct imp_impresora *out, int max);     /* las encontradas */
int  imp_elige(const char *uri_o_ip);                   /* la guarda como la de siempre; 0 bien */
const char *imp_elegida(void);                          /* "" si no hay */
/* imprime un archivo (.pdf o un documento: .docx .odt .md .txt .html .tex .sdoc) en la impresora elegida, en segundo plano */
int  imp_imprime(const char *ruta, const struct imp_opciones *o);   /* 0 empieza, -1 ocupado, -2 sin impresora */
/* lo mismo con un PDF ya hecho (el procesador de textos); el bufer pasa a ser del modulo (kmalloc) */
int  imp_imprime_pdf(uint8_t *pdf, uint32_t n, const char *titulo, const struct imp_opciones *o);
void imp_estado(struct imp_estado *e);
int  imp_cmd(const char *args, char *out, uint32_t max);   /* la orden "imprimir" */

#endif
