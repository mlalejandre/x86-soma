/* SOMA_1204_PC_DISCO: los discos de SOMA PC por dentro: hacer uno nuevo (tabla de particiones y FAT16 vacia) y abrirlo desde SOMA:
 * listar, leer, escribir, crear carpetas, borrar y cambiar de nombre en FAT12 y FAT16, con nombres largos como los de Windows 95 (DOS ve
 * los cortos). Puro: los sectores se leen y se escriben con dos funciones. Lo que viene del disco no se cree: todo con limites.
 *
 * Orden de lo que se escribe, para que un corte no estropee nada: primero los datos, despues la FAT y lo ultimo la entrada. */
#ifndef SOMA_PC_FAT_H
#define SOMA_PC_FAT_H
#include <stdint.h>

#define PCF_NOM 256                       /* nombre largo en UTF-8, con el 0 */
enum { PCF_BIEN = 0, PCF_E_NOENT = -1, PCF_E_IO = -2, PCF_E_LLENO = -3, PCF_E_NOMBRE = -4, PCF_E_EXISTE = -5, PCF_E_LLENA = -6, PCF_E_SOLO = -7, PCF_E_MAL = -8, PCF_E_CARPETA = -9 };
struct pcf_io {
    void *ctx;
    int (*lee)(void *ctx, uint32_t lba, uint32_t n, void *b);
    int (*esc)(void *ctx, uint32_t lba, uint32_t n, const void *b);        /* 0: solo lectura */
    uint32_t total;
};
struct pcf_vol {
    struct pcf_io io;
    uint32_t ini, total, spc, fat, spf, nfat, raiz, raiz_n, datos, clus;   /* raiz_n: entradas de la carpeta raiz; clus: el ultimo + 1 */
    int bits;                                                               /* 12 o 16 */
    uint32_t pista;                                                         /* por donde seguir buscando sitio libre */
    char etiqueta[12];
    uint32_t c_lba; int c_sucio, c_ok; uint8_t c[1024];                    /* dos sectores de la FAT */
    uint8_t s[512];
};
struct pcf_ent {
    char nombre[PCF_NOM];                                                   /* el largo, o el corto si no hay */
    char corto[13];
    uint8_t attr; int carpeta;
    uint32_t tam, clus; uint16_t hora, fecha;
    uint32_t e_lba, e_pos;                                                  /* donde esta su entrada corta */
    uint32_t dir;                                                           /* la carpeta que la contiene (0: la raiz) */
    uint32_t indice, largas;                                                /* su numero en la carpeta y cuantas entradas largas lleva delante */
};
int  pcf_monta(struct pcf_vol *v, const struct pcf_io *io);                 /* con tabla de particiones (la primera FAT) o sin ella (disquete) */
int  pcf_busca(struct pcf_vol *v, const char *ruta, struct pcf_ent *e);     /* "/JUEGOS/MONKEY"; "/" es la raiz (carpeta con clus 0) */
/* las entradas de una carpeta, de una en una: *i empieza en 0; 1 hay, 0 se acabaron, <0 error */
int  pcf_sigue(struct pcf_vol *v, const struct pcf_ent *dir, uint32_t *i, struct pcf_ent *e);
int  pcf_lee(struct pcf_vol *v, const struct pcf_ent *e, uint32_t off, void *b, uint32_t n);   /* bytes */
/* el archivo entero (lo crea o lo cambia por este); fecha y hora, las de DOS */
int  pcf_escribe(struct pcf_vol *v, const char *ruta, const void *b, uint32_t n, uint16_t fecha, uint16_t hora);
int  pcf_pon(struct pcf_vol *v, const char *ruta, uint32_t off, const void *b, uint32_t n);    /* dentro de lo que ya mide, o justo detras (lo alarga) */
int  pcf_carpeta(struct pcf_vol *v, const char *ruta, uint16_t fecha, uint16_t hora);
int  pcf_borra(struct pcf_vol *v, const char *ruta);                        /* un archivo o una carpeta vacia */
int  pcf_renombra(struct pcf_vol *v, const char *de, const char *a);        /* y mueve */
int  pcf_fecha(struct pcf_vol *v, const char *ruta, uint16_t fecha, uint16_t hora);
/* nombres: a 8.3 en la pagina 437 (11 bytes, con espacios); 1 si cabe sin perder nada mas que las mayusculas. Y al reves, en UTF-8 (o: 40 bytes) */
int  pcf_corto(const char *n, uint8_t *e);
void pcf_de_corto(const uint8_t *e, char *o);
uint32_t pcf_libres(struct pcf_vol *v);                                     /* clusters libres (recorre la FAT) */
/* ---- un disco duro nuevo de cil cilindros (16 cabezas, 63 sectores: 504 KB cada uno, hasta 1024) */
#define PCF_CIL_SECT 1008u
/* el sector lba de un disco recien hecho; 0 si es todo ceros (no hace falta escribirlo si ya lo esta) */
int  pcf_nuevo(uint32_t cil, uint32_t serie, uint32_t lba, uint8_t *b);
uint32_t pcf_nuevo_ocupa(uint32_t cil);                                     /* desde este sector, todo son ceros */
#endif
