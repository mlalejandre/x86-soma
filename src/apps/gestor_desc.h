/* SOMA_733_GESTOR_DESCARGAS: el motor del Gestor de descargas (logica pura: la red, los archivos, la hora y el cerrojo llegan por
 * gd_ops; lo prueba tests/test_gestor_733.c en el anfitrion).
 *  - Cada descarga se baja A TROZOS (GD_TROZO) con "Range: bytes=a-b": se puede PAUSAR en cualquier momento y REANUDAR mas tarde,
 *    tambien despues de apagar, desde el ultimo byte guardado (el archivo .part en la carpeta de descargas es la verdad).
 *  - Si el servidor no sabe de trozos (contesta 200 en vez de 206), se baja de una vez (hasta GD_ENTERA_MAX) y se dice que esa no se
 *    puede reanudar a medias: al reanudar, empieza de nuevo.
 *  - Errores de red: se reintenta sola (GD_INTENTOS, con espera creciente); despues queda en error y "Reintentar" sigue donde iba.
 *  - Al acabar, el .part pasa a su nombre (sin pisar nada: "nombre (2).ext").
 *  - El estado (la lista) se guarda en texto en cada cambio: gd1 y una linea por descarga.
 * Hilos: gd_trabaja la llaman los trabajadores (uno o varios: cada uno coge una descarga distinta); el resto, la ventana o el
 * navegador. Todo lo compartido va con el cerrojo de las ops. */
#ifndef SOMA_GESTOR_DESC_H
#define SOMA_GESTOR_DESC_H
#include <stdint.h>

#define GD_MAX        64
#define GD_URL_MAX    1024
#define GD_NOMBRE_MAX 160
#define GD_RUTA_MAX   256
#define GD_TROZO      (2u << 20)          /* lo que se pide de cada vez (al pausar se pierde como mucho el que esta llegando) */
#define GD_ENTERA_MAX (128u << 20)        /* un servidor sin trozos: lo mas que se baja de una vez */
#define GD_INTENTOS   4

enum { GD_ESPERA = 0, GD_BAJANDO, GD_PAUSA, GD_HECHA, GD_ERROR, GD_CANCELADA, GD_N_ESTADOS };
enum { GD_REANUDA_NOSE = 0, GD_REANUDA_SI, GD_REANUDA_NO };

/* lo que contesto el servidor a un trozo */
struct gd_resp {
    int status;                           /* 0 = no hubo respuesta (red) */
    const uint8_t *body; uint32_t len;
    uint64_t inicio, total;               /* de Content-Range (total 0 = no se sabe); o total = Content-Length con 200 */
    int con_rango;                        /* habia Content-Range */
    char nombre[GD_NOMBRE_MAX];           /* de Content-Disposition ("" = no decia) */
    int cortada;                          /* llego a medias (red, plazo) */
    char err[96];
    void *priv;                           /* de quien la pidio (las ops) */
};
struct gd_ops {
    /* pide [desde, desde+cuanto) (cuanto 0 = entero, sin Range). vivo(llegados) mientras llega. 0 = hubo respuesta (mira status).
     * Lo que deja en r->body es valido hasta suelta() */
    int  (*pide)(const char *url, uint64_t desde, uint32_t cuanto, const volatile int *parar, struct gd_resp *r,
                 void (*vivo)(void *a, uint64_t llegados, uint64_t total), void *a);
    void (*suelta)(struct gd_resp *r);
    int  (*escribe)(const char *ruta, uint64_t off, const uint8_t *d, uint32_t n);   /* off 0: crea (o vacia) el archivo. 0 bien */
    int64_t (*tam)(const char *ruta);                                                 /* -1 no existe */
    int  (*renombra)(const char *de, const char *a);                                  /* 0 bien */
    int  (*borra)(const char *ruta);
    int  (*guarda)(const char *txt, uint32_t n);                                     /* el estado */
    char *(*lee)(uint32_t *n);                                                        /* el estado (lo libera libera) */
    void (*libera)(void *p);
    uint64_t (*ms)(void);
    int64_t  (*segundos)(void);                                                       /* reloj de pared (para "hace...") */
    void (*cierra)(void), (*abre)(void);                                              /* el cerrojo */
    const char *(*carpeta)(void);                                                     /* donde van ("/usuario/Descargas") */
};
void gd_pon_ops(const struct gd_ops *o);

struct gd_info {                          /* una foto de una descarga (para pintar) */
    uint32_t id; int estado, reanudable;
    char url[GD_URL_MAX], nombre[GD_NOMBRE_MAX], ruta[GD_RUTA_MAX];
    uint64_t total, hecho;                /* hecho incluye lo que esta llegando */
    uint32_t vel;                         /* bytes por segundo (media) */
    int64_t creada, acabada;
    char err[120];
};
int  gd_carga(void);                      /* lee el estado (una vez); las que estaban bajando quedan en espera. Las que hay */
uint32_t gd_anade(const char *url);       /* nueva (o la que ya esta con esa URL sin acabar): su id, 0 si no cabe o no vale */
int  gd_pausa(uint32_t id);
int  gd_reanuda(uint32_t id);             /* tambien "Reintentar" */
int  gd_cancela(uint32_t id);             /* para y borra el .part */
int  gd_quita(uint32_t id);               /* de la lista (no borra el archivo acabado) */
int  gd_limpia(void);                     /* quita las acabadas y canceladas: cuantas */
int  gd_pausa_todas(void), gd_reanuda_todas(void);
int  gd_n(void);
int  gd_info_i(int i, struct gd_info *o); /* la i-esima (la mas nueva primero). 0 bien */
int  gd_info_id(uint32_t id, struct gd_info *o);
uint32_t gd_por_url(const char *url);     /* la ultima con esa URL (0 = ninguna) */
uint32_t gd_version(void);                /* cambia con cada cambio (para repintar) */
int  gd_activas(void);                    /* en espera o bajando */
uint64_t gd_vel_total(void);
/* el trabajador: un paso (un trozo de una descarga). 1 si hizo algo, 0 si no habia nada que hacer ahora */
int  gd_trabaja(void);

/* piezas (tambien para las pruebas) */
void gd_nombre_limpio(const char *s, char *o, uint32_t cap);                 /* sin / \ : * ? " < > | ni de control */
void gd_nombre_de_url(const char *url, char *o, uint32_t cap);              /* el ultimo trozo de la ruta, %XX decodificado */
int  gd_cabeceras(const char *raw, uint32_t n, struct gd_resp *r);          /* lee Content-Range, -Length, -Disposition. Fin de las cabeceras o -1 */
void gd_tam_txt(uint64_t b, char *o, uint32_t cap);                          /* "3,4 MB" */
void gd_tiempo_txt(uint64_t s, char *o, uint32_t cap);                       /* "2 min 5 s" */
#endif
