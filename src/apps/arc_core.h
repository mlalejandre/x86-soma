#ifndef SOMA_ARC_CORE_H
#define SOMA_ARC_CORE_H
/* SOMA_460_COMPRESOR: archivos comprimidos (ZIP, TAR, GZ, TAR.GZ). Logica pura, sin dependencias del nucleo: la E/S entra por
 * funciones y la memoria por arc_alloc/arc_free (las pone quien enlaza: el nucleo en arc.c, las pruebas con malloc).
 *
 * Que se hace donde: aqui solo se leen las CABECERAS (directorio central del ZIP, cabeceras de TAR y de gzip), siempre con los
 * limites comprobados. SOMA_588_COMPRESOR_AISLADO: en x86_64 esa lectura (y la descompresion, arc_inflate.c) corre en el proceso
 * aislado arcsvc; en el nucleo solo quedan escribir (comprimir) y la lista que devuelve arcsvc (arcm_lista_de, comprobada).
 * Descifrar (ZipCrypto y AES de WinZip) y comprimir (arc_deflate.c) no analizan nada: corren en el nucleo.
 *
 * Los nombres de dentro del archivo nunca se usan tal cual: arc_ruta_segura quita lo que podria escribir fuera de la carpeta
 * de destino ("..", rutas absolutas, letras de unidad) y los caracteres que exFAT no admite. */
#include <stdint.h>
#include "crypto.h"

void *arc_alloc(uint32_t n);
void  arc_free(void *p);

/* ---- formatos */
#define ARC_DESCONOCIDO 0
#define ARC_ZIP  1
#define ARC_TAR  2
#define ARC_GZ   3      /* un solo archivo comprimido con gzip */
#define ARC_TGZ  4      /* .tar.gz / .tgz */
#define ARC_7Z   5      /* SOMA_461_FORMATOS: ya se leen 7Z, XZ, BZ2 y ZST */
#define ARC_RAR  6
#define ARC_XZ   7
#define ARC_BZ2  8
#define ARC_ZST  9
#define ARC_LZMA 10     /* SOMA_461_FORMATOS: .lzma (LZMA "alone") */
#define ARC_TXZ  11     /* SOMA_461_FORMATOS: TAR dentro de xz, bzip2 y zstd */
#define ARC_TBZ2 12
#define ARC_TZST 13
#define ARC_NFORMATOS 14
int         arc_formato(const uint8_t *cab, uint32_t n, const char *nombre);   /* por la firma; si no hay, por la extension */
const char *arc_formato_nombre(int f);
int         arc_es_tar(const uint8_t *b, uint32_t n);                           /* 1 si b empieza por una cabecera TAR valida */
int         arc_formato_de_nombre(const char *nombre);                          /* por la extension (para crear) */

/* ---- entradas */
#define ARC_T_ARCHIVO 0
#define ARC_T_CARPETA 1
#define ARC_T_ENLACE  2
#define ARC_T_OTRO    3
#define ARC_C_NO       0
#define ARC_C_ZIPCRYPTO 1
#define ARC_C_AES      2
struct arc_ent {
    uint32_t nombre;            /* desplazamiento en arc_lista.nombres (UTF-8, terminado en 0, tal cual viene en el archivo) */
    uint16_t nlen;
    uint8_t  tipo, cifrado;
    uint16_t metodo;            /* ZIP: 0 guardado, 8 deflate (el real si es AES); TAR: 0 */
    uint16_t flags;             /* ZIP: bits de proposito general */
    uint8_t  aes_fuerza;        /* 1 = 128, 2 = 192, 3 = 256 */
    uint8_t  aes_ver;           /* 1 = AE-1 (con CRC), 2 = AE-2 */
    uint16_t extra;             /* SOMA_461_FORMATOS: ARC_X_TAM_NO = el tamano no se sabe sin descomprimir */
    uint32_t crc, fecha;        /* fecha y hora DOS */
    uint32_t modo;              /* permisos Unix (0 = no se sabe) */
    uint64_t tam, comp;         /* sin comprimir / comprimido (TAR: igual) */
    uint64_t off;               /* ZIP: cabecera local; TAR: datos dentro del flujo */
};
#define ARC_X_TAM_NO 1u
#define ARC_X_SIN_CRC 2u
struct arc_lista {
    int formato;
    struct arc_ent *e; uint32_t n, cap;
    char *nombres; uint32_t nn, ncap;
    uint64_t total_tam, total_comp;
    uint32_t cifradas, raras;   /* entradas cifradas / con metodo que no se sabe leer */
};
#define ARC_MAX_ENTRADAS 200000u
#define ARC_MAX_NOMBRE   1024u
void arc_lista_ini(struct arc_lista *l, int formato);
void arc_lista_libera(struct arc_lista *l);
int  arc_lista_pon(struct arc_lista *l, const struct arc_ent *e, const char *nombre, uint32_t nlen);   /* 0 bien, <0 sin memoria/limite */
static inline const char *arc_nombre(const struct arc_lista *l, uint32_t i) { return l->nombres + l->e[i].nombre; }

/* ---- errores */
#define ARC_OK          0
#define ARC_E_LEER    (-1)
#define ARC_E_FORMATO (-2)
#define ARC_E_MEMORIA (-3)
#define ARC_E_METODO  (-4)    /* metodo de compresion que no se sabe leer */
#define ARC_E_CLAVE   (-5)    /* falta la contrasena o no es la buena */
#define ARC_E_CRC     (-6)    /* los datos no coinciden con su suma de comprobacion */
#define ARC_E_ESCRIBIR (-7)
#define ARC_E_LIMITE  (-8)
#define ARC_E_CORTADO (-9)    /* el archivo se acaba antes de tiempo */
#define ARC_E_CANCELA (-10)
const char *arc_error(int e);

/* ---- lectura aleatoria del archivo */
typedef int (*arc_lee_fn)(void *ctx, uint64_t off, void *buf, uint32_t n);   /* bytes leidos (n salvo al final) o <0 */

/* ---- ZIP */
int arc_zip_lista(struct arc_lista *l, arc_lee_fn f, void *ctx, uint64_t tam);
/* donde empiezan los datos (tras la cabecera local) de la entrada e */
int arc_zip_datos(arc_lee_fn f, void *ctx, uint64_t tam, const struct arc_ent *e, uint64_t *off);

/* ---- flujo secuencial (TAR, y TAR dentro de gzip) */
struct arc_flujo {
    int (*lee)(void *ctx, uint8_t *b, uint32_t n);      /* exactamente n salvo al final; <0 error */
    int (*salta)(void *ctx, uint64_t n);                 /* 0 bien */
    void *ctx;
    uint64_t pos;
};
int arc_flujo_lee(struct arc_flujo *f, void *b, uint32_t n);    /* n leidos, o <0 (ARC_E_CORTADO si no llegan) */
int arc_flujo_salta(struct arc_flujo *f, uint64_t n);
/* la siguiente entrada del TAR (resuelve nombres largos GNU y cabeceras pax). 1 = hay entrada (sus datos empiezan en f->pos y
 * miden e->tam; despues hay que saltar arc_tar_resto(e) bytes o leerlos), 0 = fin, <0 error. nombre: hasta ARC_MAX_NOMBRE. */
int      arc_tar_siguiente(struct arc_flujo *f, struct arc_ent *e, char *nombre, uint32_t cap);
uint64_t arc_tar_relleno(uint64_t tam);                          /* bytes de relleno hasta 512 */
/* lista un TAR entero (los datos se saltan) */
int arc_tar_lista(struct arc_lista *l, struct arc_flujo *f);

/* ---- gzip */
/* cabecera: longitud (>0), 0 si faltan bytes, <0 si no es gzip. nombre (opcional) = FNAME. */
int arc_gz_cabecera(const uint8_t *p, uint32_t n, char *nombre, uint32_t cap, uint32_t *mtime);

/* ---- CRC-32 */
uint32_t arc_crc32(uint32_t crc, const void *p, uint32_t n);

/* ---- nombres y fechas */
/* convierte un nombre de dentro del archivo en una ruta relativa segura (componentes separados por '/'). 0 = vacio (no extraer). */
uint32_t arc_ruta_segura(const char *nombre, char *out, uint32_t cap);
uint32_t arc_dos_de_unix(uint64_t t);
uint64_t arc_unix_de_dos(uint32_t dos);
int      arc_utf8_valido(const uint8_t *s, uint32_t n);
uint32_t arc_cp437_a_utf8(const uint8_t *s, uint32_t n, char *out, uint32_t cap);
int      arc_ya_comprimido(const char *nombre);   /* jpg, png, zip, mp3...: no vale la pena comprimirlos otra vez */

/* ---- descifrado / cifrado ZIP */
struct arc_aes { uint32_t nr; uint8_t rk[240]; };
void arc_aes_ini(struct arc_aes *a, const uint8_t *clave, uint32_t bytes);   /* 16, 24 o 32 */
void arc_aes_bloque(const struct arc_aes *a, const uint8_t in[16], uint8_t out[16]);
uint8_t arc_aes_caja(uint8_t x);                                              /* SOMA_461_FORMATOS: la caja S */

struct arc_cifra {
    int tipo;                    /* ARC_C_* */
    uint32_t k0, k1, k2;         /* ZipCrypto */
    struct arc_aes aes;          /* WinZip AES: CTR con contador little-endian desde 1 */
    uint8_t ctr[16], ks[16]; uint32_t ksn;
    struct sha1_ctx hin;         /* HMAC-SHA1 en marcha sobre los datos cifrados */
    uint8_t hopad[64];
};
/* ZipCrypto: cab = las 12 primeras bytes de los datos. check = byte de comprobacion (crc >> 24, o hora >> 8 con el bit 3). 0 = clave aparentemente buena */
int  arc_zc_ini(struct arc_cifra *c, const char *clave, const uint8_t cab[12], uint8_t check);
/* WinZip AES: sal (8/12/16 bytes segun fuerza) + 2 bytes de verificacion al principio de los datos. 0 = clave buena */
int  arc_aes_zip_ini(struct arc_cifra *c, const char *clave, int fuerza, const uint8_t *sal, const uint8_t verif[2]);
uint32_t arc_aes_sal_len(int fuerza);
void arc_descifra(struct arc_cifra *c, uint8_t *p, uint32_t n);          /* in situ */
void arc_cifra_aes(struct arc_cifra *c, uint8_t *p, uint32_t n);         /* in situ (solo AES) */
int  arc_aes_zip_mac_ok(struct arc_cifra *c, const uint8_t mac[10]);     /* 1 si los 10 bytes del final coinciden */
void arc_aes_zip_mac(struct arc_cifra *c, uint8_t mac[10]);
/* prepara el cifrado AES-256 para escribir: sal (16 bytes, al azar) -> verif */
int  arc_aes_zip_nuevo(struct arc_cifra *c, const char *clave, const uint8_t sal[16], uint8_t verif[2]);

/* ---- escribir ZIP (las cabeceras; los datos los pone quien llama) */
typedef int (*arc_escribe_fn)(void *ctx, uint64_t off, const void *p, uint32_t n);   /* 0 bien */
struct arc_zipw_ent { char *nombre; uint32_t crc, fecha, modo; uint64_t tam, comp, off; uint16_t metodo, flags; uint8_t aes, carpeta, z64; };
struct arc_zipw {
    arc_escribe_fn esc; void *ctx;
    uint64_t pos;
    struct arc_zipw_ent *e; uint32_t n, cap;
    int err;
};
void arc_zipw_ini(struct arc_zipw *w, arc_escribe_fn esc, void *ctx);
/* empieza una entrada: escribe la cabecera local (con huecos) y deja w->pos al principio de los datos. metodo 0/8. aes: cifrada con AES-256.
 * grande: el archivo puede pasar de 4 GiB (reserva el campo ZIP64). */
int  arc_zipw_entrada(struct arc_zipw *w, const char *nombre, int carpeta, uint32_t fecha, uint32_t modo, int metodo, int aes, int grande);
/* tras escribir `comp` bytes de datos (ya avanzados en w->pos por quien llama): completa la cabecera local */
int  arc_zipw_cierra(struct arc_zipw *w, uint32_t crc, uint64_t tam, uint64_t comp);
int  arc_zipw_fin(struct arc_zipw *w, const char *comentario);   /* directorio central y final */
void arc_zipw_libera(struct arc_zipw *w);

/* ---- escribir TAR y gzip */
/* cabecera(s) TAR para una entrada (con nombre largo GNU si hace falta). Devuelve bytes escritos en out (cap >= 2048) o <0. */
int  arc_tar_cabecera(uint8_t *out, uint32_t cap, const char *nombre, int carpeta, uint64_t tam, uint64_t mtime, uint32_t modo);
int  arc_gz_escribe_cabecera(uint8_t *out, uint32_t cap, const char *nombre, uint32_t mtime);   /* bytes */
#endif
