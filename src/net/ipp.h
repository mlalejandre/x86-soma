#ifndef SOMA_IPP_H
#define SOMA_IPP_H
/* SOMA_600_IMPRESION: protocolo IPP/2.0 (RFC 8010/8011) para imprimir sin controladores (IPP Everywhere). Solo construye y lee
 * mensajes: el transporte (HTTP POST a http://impresora:631/ipp/print, Content-Type application/ipp) va aparte. Sin memoria
 * dinamica, sin coma flotante; se prueba en el anfitrion (tests/test_ipp_600.c). */
#include <stdint.h>

enum { IPP_OP_PRINT_JOB = 0x0002, IPP_OP_GET_JOB_ATTRIBUTES = 0x0009, IPP_OP_GET_PRINTER_ATTRIBUTES = 0x000B };
enum { IPP_TAG_OPERATION = 0x01, IPP_TAG_JOB = 0x02, IPP_TAG_END = 0x03, IPP_TAG_PRINTER = 0x04, IPP_TAG_UNSUPPORTED = 0x05 };
enum { IPP_V_INTEGER = 0x21, IPP_V_BOOLEAN = 0x22, IPP_V_ENUM = 0x23, IPP_V_RESOLUTION = 0x32, IPP_V_TEXT = 0x41, IPP_V_NAME = 0x42,
       IPP_V_KEYWORD = 0x44, IPP_V_URI = 0x45, IPP_V_CHARSET = 0x47, IPP_V_LANGUAGE = 0x48, IPP_V_MIME = 0x49 };

/* ---- construir peticiones (devuelven la longitud o -1 si no cabe) ---- */
struct ipp_w { uint8_t *b; uint32_t n, cap; int err; };
void ipp_w_ini(struct ipp_w *w, uint8_t *buf, uint32_t cap, uint16_t op, uint32_t req_id);
void ipp_w_grupo(struct ipp_w *w, uint8_t tag);
void ipp_w_attr(struct ipp_w *w, uint8_t vtag, const char *nombre, const void *v, uint32_t vn);   /* nombre 0 = otro valor del anterior */
void ipp_w_str(struct ipp_w *w, uint8_t vtag, const char *nombre, const char *s);
void ipp_w_int(struct ipp_w *w, uint8_t vtag, const char *nombre, int32_t v);
int  ipp_w_fin(struct ipp_w *w);

/* Get-Printer-Attributes con lo que hace falta para decidir como mandar el trabajo */
int ipp_pide_atributos(uint8_t *buf, uint32_t cap, const char *uri, uint32_t req_id);
/* Print-Job: solo la cabecera IPP; el documento va detras, en el mismo cuerpo HTTP */
struct ipp_trabajo {
    const char *uri, *usuario, *nombre, *formato;      /* formato: "application/pdf", "image/pwg-raster"... */
    int copias;                                        /* 1.. */
    const char *papel;                                 /* "iso_a4_210x297mm" (0 = el de la impresora) */
    const char *caras;                                 /* "one-sided" / "two-sided-long-edge" (0 = el de la impresora) */
    const char *color;                                 /* "color" / "monochrome" (0 = el de la impresora) */
};
int ipp_pide_imprimir(uint8_t *buf, uint32_t cap, const struct ipp_trabajo *t, uint32_t req_id);
int ipp_pide_estado_trabajo(uint8_t *buf, uint32_t cap, const char *uri, int32_t job_id, uint32_t req_id);

/* ---- leer respuestas ---- */
#define IPP_MAX_FMT 12
#define IPP_MAX_RES 6
struct ipp_resp {
    int ok;                         /* 1 si el mensaje se pudo leer entero */
    uint16_t version, estado;       /* estado: 0x0000..0x00FF bien; 0x04xx error del cliente; 0x05xx de la impresora */
    uint32_t req_id;
    /* impresora */
    char modelo[96], nombre[64], info[64], mensaje[128], ubicacion[64];
    int estado_impresora;           /* 3 libre, 4 imprimiendo, 5 parada (0 = no lo dijo) */
    char formatos[IPP_MAX_FMT][40]; int nformatos;
    int res_x[IPP_MAX_RES], res_y[IPP_MAX_RES]; int nres;          /* pwg-raster-document-resolution-supported (ppp) */
    int raster_srgb8, raster_sgray8;                                /* pwg-raster-document-type-supported */
    int color;                      /* color-supported: 1 si, 0 no, -1 no lo dijo */
    int doble_cara;                 /* sides-supported incluye two-sided */
    char papel[48];                 /* media-default */
    /* trabajo */
    int32_t job_id; int estado_trabajo;   /* job-state: 3 pendiente, 5 imprimiendo, 7 cancelado, 8 abortado, 9 terminado */
    char razones[96];               /* job-state-reasons / printer-state-reasons (el primero) */
};
int  ipp_lee(const uint8_t *m, uint32_t n, struct ipp_resp *r);   /* 0 bien, -1 mensaje roto */
int  ipp_admite(const struct ipp_resp *r, const char *formato);   /* 1 si document-format-supported lo incluye */
const char *ipp_estado_texto(uint16_t estado);                    /* "correcto", "documento no admitido"... */
const char *ipp_estado_impresora_texto(int e);                    /* "lista", "imprimiendo", "parada" */
const char *ipp_estado_trabajo_texto(int e);

#endif
