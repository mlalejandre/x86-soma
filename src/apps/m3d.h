/* SOMA_813_MODELADO_3D: el modelo de la aplicacion Modelado 3D (al estilo de Blender, sencillo). Logica pura (sin ventana ni
 * archivos): se prueba en el anfitrion (tests/test_m3d_813.c).
 *
 * La escena es una lista de objetos. Cada objeto es una primitiva (cubo, esfera, cilindro, cono, plano, toro, piramide) o una malla
 * importada (OBJ o STL), con su posicion (el centro), su tamano (las medidas enteras en X, Y y Z), su giro (grados en X, Y y Z,
 * como Blender: primero X, luego Y, luego Z) y su color. Las medidas van en milimetros enteros: el nucleo no usa coma flotante
 * (-mgeneral-regs-only); en el texto se escriben en metros con punto decimal ("1.25").
 *
 * El formato de texto (.s3d) es el mismo que escribe la IA y el que se puede teclear en la barra de la ventana:
 *     # SOMA-3D 1
 *     titulo Mesa de comedor
 *     cubo tablero pos=0,0,0.74 tam=1.6,0.9,0.04 color=#8B5A2B
 *     cilindro pata1 pos=0.7,0.35,0.36 tam=0.06,0.06,0.72 color=madera
 *     esfera lampara pos=0,0,1.8 tam=0.3,0.3,0.3 color=amarillo flota=si
 *     malla estatua archivo=/usuario/estatua.obj pos=2,0,0.5 tam=1,1,1
 * Z hacia arriba y el suelo en z = 0. Una linea que empieza por un nombre que ya existe cambia ese objeto ("tablero color=rojo") y
 * "borra <nombre>" lo quita. Lo que no se entiende se cuenta (y se dice cual), no rompe la lectura.
 *
 * Cada primitiva se genera una vez en un cubo unidad (-0.5..0.5, coma fija Q16); el tamano, el giro y la posicion la llevan al
 * mundo (m3d_mundo). Ahi lo usan el dibujo (m3d_vista.h), las comprobaciones de la IA (m3d_problemas) y la exportacion. */
#ifndef SOMA_M3D_H
#define SOMA_M3D_H
#include <stdint.h>

#define M3D_MAX_OBJ     256
#define M3D_NOMBRE      32
#define M3D_TITULO      64
#define M3D_RUTA        200
#define M3D_MAX_TRI_MALLA 65536u        /* una malla importada */
#define M3D_TAM_MIN     1               /* mm */
#define M3D_TAM_MAX     1000000         /* 1 km */

enum m3d_tipo { M3D_CUBO = 0, M3D_ESFERA, M3D_CILINDRO, M3D_CONO, M3D_PLANO, M3D_TORO, M3D_PIRAMIDE, M3D_MALLA, M3D_NTIPOS };

/* una malla importada: triangulos en el cubo unidad (Q16), tres vertices seguidos por triangulo. Compartida (cuenta de usos) */
struct m3d_malla {
    int32_t *v;                         /* ntri * 9 */
    uint32_t ntri;
    int usos;
    char archivo[M3D_RUTA];
};

struct m3d_obj {
    char nombre[M3D_NOMBRE];
    uint8_t tipo;                       /* enum m3d_tipo */
    uint8_t flota;                      /* 1: no tiene que apoyarse (una lampara colgada, un pajaro) */
    uint8_t falta;                      /* interno de m3d_lee: lo que no dijo la linea (una malla lo toma de su archivo) */
    int16_t rot[3];                     /* grados */
    int32_t pos[3];                     /* mm, el centro */
    int32_t tam[3];                     /* mm, las medidas enteras */
    uint32_t color;                     /* 0xRRGGBB */
    struct m3d_malla *malla;            /* solo M3D_MALLA */
};

struct m3d_escena {
    char titulo[M3D_TITULO];
    int n;
    struct m3d_obj o[M3D_MAX_OBJ];
};

/* lo que ha pasado al leer un texto */
#define M3D_MALAS 8
struct m3d_lectura {
    int lineas, objetos, cambios, borrados;
    int malas;                          /* lineas que no se entienden */
    int mala_linea[M3D_MALAS];          /* su numero (desde 1) */
    char mala_por[M3D_MALAS][80];       /* por que */
};

/* ---- la escena */
struct m3d_escena *m3d_nueva(void);                         /* vacia (kmalloc); 0 sin memoria */
void m3d_vacia(struct m3d_escena *E);                        /* quita todo (suelta las mallas) */
void m3d_libera(struct m3d_escena *E);                       /* vacia y kfree */
int  m3d_copia(struct m3d_escena *dst, const struct m3d_escena *src);   /* dst se vacia antes; las mallas se comparten */
int  m3d_busca(const struct m3d_escena *E, const char *nombre);         /* indice o -1 */
/* anade una primitiva con medidas por defecto sobre el suelo, cerca del centro y con un nombre libre ("cubo", "cubo.001"...).
 * Devuelve su indice o -1 (llena) */
int  m3d_anade(struct m3d_escena *E, int tipo, int32_t x, int32_t y);
int  m3d_duplica(struct m3d_escena *E, int i);               /* la copia, al lado; su indice o -1 */
void m3d_quita(struct m3d_escena *E, int i);
void m3d_nombre_libre(const struct m3d_escena *E, const char *base, char *out, uint32_t cap);
const char *m3d_tipo_nombre(int tipo);                       /* "cubo", "esfera"... */
int  m3d_tipo_de(const char *palabra);                       /* -1 si no es un tipo */

/* ---- texto (.s3d). m3d_lee anade/cambia sobre lo que haya (para empezar de cero, m3d_vacia antes). La carga de las mallas
 * ("archivo=") la hace quien llama con m3d_carga_mallas (lee archivos). Devuelve 0 si se entendio al menos algo o no habia nada */
int  m3d_lee(struct m3d_escena *E, const char *txt, uint32_t n, struct m3d_lectura *L);
int  m3d_escribe(const struct m3d_escena *E, char *out, uint32_t cap);  /* bytes escritos o -1 si no cabe */
int  m3d_escribe_obj(const struct m3d_obj *o, char *out, uint32_t cap); /* una linea (sin \n) */
int  m3d_color_de(const char *s, uint32_t *rgb);              /* "#AABBCC", "rojo", "madera"... 0 bien */
const char *m3d_color_nombre(uint32_t rgb);                   /* el nombre si es de la paleta, o 0 */
int  m3d_num_mm(const char *s, int32_t *mm, const char **fin);  /* "1.25" -> 1250 (tambien "-0.5", "3"); 0 bien */
void m3d_mm_txt(int32_t mm, char *out, uint32_t cap);         /* 1250 -> "1.25" */

/* las mallas: de un OBJ o un STL (texto o binario) ya leido. Devuelve la malla (usos = 0) y su caja en mm (centro y medidas), o 0 */
struct m3d_malla *m3d_malla_de(const char *datos, uint32_t n, int32_t centro[3], int32_t medidas[3], char *por, uint32_t pcap);
void m3d_malla_suelta(struct m3d_malla *m);
/* para cada objeto M3D_MALLA sin malla, lee su archivo con `lee` (devuelve kmalloc o 0) y la carga. Cuantas no se pudieron */
typedef char *(*m3d_lee_fn)(const char *ruta, uint32_t *n);
int  m3d_carga_mallas(struct m3d_escena *E, m3d_lee_fn lee);

/* ---- geometria */
/* sin y cos de grados enteros (Q16) */
int32_t m3d_sen(int grados);
int32_t m3d_cos(int grados);
uint32_t m3d_isqrt64(uint64_t v);
/* los triangulos de un objeto en el mundo (mm): llama a `f` con cada triangulo (9 enteros). Devuelve cuantos */
typedef void (*m3d_tri_fn)(void *a, const int32_t t[9]);
uint32_t m3d_mundo(const struct m3d_obj *o, m3d_tri_fn f, void *a);
uint32_t m3d_triangulos(const struct m3d_obj *o);            /* sin calcularlos */
void m3d_caja(const struct m3d_obj *o, int32_t mn[3], int32_t mx[3]);   /* la caja en el mundo (con el giro) */
int  m3d_caja_escena(const struct m3d_escena *E, int32_t mn[3], int32_t mx[3]);   /* 0 si esta vacia */

/* ---- exportar (para Blender, impresoras 3D...). Bytes o -1 si no cabe. El MTL lleva un material por color */
int  m3d_a_obj(const struct m3d_escena *E, const char *mtl_nombre, char *out, uint32_t cap);
int  m3d_a_mtl(const struct m3d_escena *E, char *out, uint32_t cap);
int  m3d_a_stl(const struct m3d_escena *E, char *out, uint32_t cap);   /* STL de texto, en milimetros */
uint32_t m3d_cap_obj(const struct m3d_escena *E);                     /* lo que hace falta (por arriba) */

/* ---- lo que no cuadra en una escena (para la IA): objetos que atraviesan el suelo, que flotan sin nada debajo, medidas
 * imposibles. Escribe una linea por problema ("- ...") y devuelve cuantos */
int  m3d_problemas(const struct m3d_escena *E, char *out, uint32_t cap);
#endif
