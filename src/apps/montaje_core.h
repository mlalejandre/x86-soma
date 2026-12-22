/* SOMA_623_MONTAJE_PROYECTO: el proyecto del editor de video (Montaje) y la composicion de cada fotograma. Puro: sin memoria propia
 * ni dependencias del nucleo (lo prueba tests/test_montaje_623.c).
 *
 * Un proyecto es una lista de clips seguidos. Cada clip es un trozo de un video (de "ent" a "sal" milisegundos del archivo) o una
 * foto (dura "sal" ms; con efecto Ken Burns: se acerca despacio). Cada clip, salvo el primero, entra con una transicion:
 *   corte      sin transicion
 *   fundido    encadenado: el clip anterior se funde con este (se solapan trans_ms)
 *   negro      fundido a negro: el anterior se va a negro y este sale de negro (no se solapan)
 *   desliza    este entra desde la derecha empujando al anterior (se solapan trans_ms)
 * Y puede llevar un titulo (texto sobre la imagen, abajo o en el centro), que aparece y se va con un fundido corto. */
#ifndef SOMA_MONTAJE_CORE_H
#define SOMA_MONTAJE_CORE_H
#include <stdint.h>

#define MJ_MAX        64
#define MJ_RUTA       192
#define MJ_TITULO     96
#define MJ_MIN_MS     200u          /* lo minimo que puede durar un clip */
#define MJ_FOTO_MS    4000u         /* lo que dura una foto al anadirla */
#define MJ_FOTO_MAX   60000u
#define MJ_TRANS_MS   1000u         /* transicion por defecto */
#define MJ_TRANS_MAX  3000u
#define MJ_TIT_FUNDE  400u          /* el titulo aparece y se va en este tiempo */

enum { MJ_VIDEO = 0, MJ_FOTO = 1 };
enum { MJ_T_CORTE = 0, MJ_T_FUNDIDO = 1, MJ_T_NEGRO = 2, MJ_T_DESLIZA = 3, MJ_T_N };
enum { MJ_TIT_ABAJO = 0, MJ_TIT_CENTRO = 1, MJ_TIT_BANDA = 2, MJ_TIT_CREDITOS = 3, MJ_TIT_N };   /* SOMA_630: rotulo en banda y creditos que suben; '|' separa lineas */

struct mj_clip {
    char ruta[MJ_RUTA];
    uint8_t tipo, trans, kb, tit_pos;  /* MJ_VIDEO/MJ_FOTO; transicion de entrada MJ_T_*; Ken Burns (fotos); MJ_TIT_* */
    uint32_t ent, sal;                 /* video: trozo [ent, sal) del archivo en ms. Foto: ent = 0, sal = duracion */
    uint32_t trans_ms;                 /* duracion de la transicion de entrada */
    uint32_t fuente_ms;                /* duracion del archivo (video); 0 = no se sabe */
    char titulo[MJ_TITULO];            /* "" = sin titulo (UTF-8) */
    /* SOMA_626_MONTAJE_SONIDO: el sonido del clip (solo videos) */
    uint16_t vol;                      /* 0 = el normal (100 %); 1..200 = tanto por ciento */
    uint8_t mudo;                      /* 1 = sin sonido */
    uint8_t nosnd;                     /* el archivo no tiene sonido (lo pone quien decodifica; no se guarda) */
    uint16_t fin, fout;                /* fundidos de entrada y salida del sonido, ms (ademas de los de las transiciones) */
    /* SOMA_627_MONTAJE_FILTROS: color y velocidad (todo a 0 = como es) */
    uint8_t filtro;                    /* MJ_F_* */
    int8_t brillo, contraste, satur, temp;   /* -100..100 */
    uint8_t vineta;                    /* 0..100 */
    uint16_t vel;                      /* 0 = normal (100 %); 25..400 = tanto por ciento (solo videos) */
    uint8_t encaje;                    /* SOMA_628: MJ_E_* (como entra la imagen en el formato del montaje) */
};
enum { MJ_E_AUTO = 0, MJ_E_LLENAR = 1, MJ_E_AJUSTAR = 2 };   /* auto: videos ajustados (bandas), fotos llenando */
#define MJ_MARCAS 32
/* SOMA_627_MONTAJE_FILTROS: filtros de color (se suman a los ajustes del clip) */
enum { MJ_F_NADA = 0, MJ_F_BN, MJ_F_SEPIA, MJ_F_VIVO, MJ_F_CALIDO, MJ_F_FRIO, MJ_F_CINE, MJ_F_ANTIGUO, MJ_F_DRAMA, MJ_F_N };
/* SOMA_626_MONTAJE_SONIDO: musica de fondo: trozos de archivos de sonido (o del sonido de un video) sobre la linea de tiempo */
#define MJ_MUS_MAX    8
#define MJ_ATENUA     35            /* la musica baja a este % mientras suena el sonido de un clip (por defecto) */
struct mj_musica {
    char ruta[MJ_RUTA];
    uint32_t ini;                      /* instante del montaje en que empieza */
    uint32_t ent;                      /* desde donde del archivo, ms */
    uint32_t dur;                      /* cuanto dura; 0 = hasta que se acabe el archivo (o el montaje, si va en bucle) */
    uint32_t fuente_ms;                /* duracion del archivo (0 = no se sabe) */
    uint16_t vol;                      /* 0 = el normal (80 %); 1..200 */
    uint16_t fin, fout;                /* fundidos, ms (por defecto 1500 y 2500) */
    uint8_t bucle;                     /* volver a empezar al acabarse (hasta el final del montaje) */
    uint8_t voz;                       /* SOMA_630: es una voz en off: baja la otra musica como el sonido de un clip */
};
struct mj_proy {
    char nombre[64];
    uint32_t w, h, fps;                /* formato de salida (1280x720 a 30 por defecto) */
    uint32_t n;
    struct mj_clip c[MJ_MAX];
    uint32_t nm;                       /* SOMA_626_MONTAJE_SONIDO */
    struct mj_musica m[MJ_MUS_MAX];
    uint16_t atenua;                   /* 0 = la de por defecto (MJ_ATENUA); 1..100 = % de la musica bajo el sonido de los clips */
    /* SOMA_628_MONTAJE_PRO */
    uint32_t nmarca, marca[MJ_MARCAS]; /* marcadores (ms del montaje, en orden) */
    uint8_t calidad;                   /* 0 normal, 1 alta (al exportar) */
    uint8_t normaliza;                 /* SOMA_630: 1 = al exportar, llevar el sonido a un volumen de referencia (-16 dBFS eficaces) */
};

void     mj_nuevo(struct mj_proy *p, const char *nombre);
uint32_t mj_dur_clip(const struct mj_clip *c);
uint32_t mj_solape(const struct mj_proy *p, uint32_t i);        /* lo que el clip i se solapa con el anterior (0 si no) */
uint32_t mj_hueco(const struct mj_proy *p, uint32_t t);         /* SOMA_950: soltando algo en t, el sitio en que entraria (0..n) */
uint32_t mj_inicio(const struct mj_proy *p, uint32_t i);        /* instante del montaje en que empieza el clip i */
uint32_t mj_total(const struct mj_proy *p);
/* el clip que esta en pantalla en el instante t del montaje (el de delante si dos se solapan) y la posicion dentro de el (0..dur) */
int      mj_clip_en(const struct mj_proy *p, uint32_t t, uint32_t *rel);

/* ---- edicion. Devuelven 0 = bien, < 0 = no se puede (indice o valores fuera de sitio, proyecto lleno) */
int mj_anade(struct mj_proy *p, const char *ruta, int tipo, uint32_t fuente_ms);   /* al final; video entero o foto de 4 s */
int mj_inserta(struct mj_proy *p, uint32_t pos, const struct mj_clip *c);
int mj_borra(struct mj_proy *p, uint32_t i);
int mj_mueve(struct mj_proy *p, uint32_t de, uint32_t a);       /* el clip de "de" pasa a estar en la posicion "a" */
int mj_recorta(struct mj_proy *p, uint32_t i, uint32_t ent, uint32_t sal);   /* foto: ent se ignora y sal es la duracion */
int mj_corta(struct mj_proy *p, uint32_t i, uint32_t rel);      /* parte el clip i a "rel" ms de su principio */
int mj_transicion(struct mj_proy *p, uint32_t i, int tipo, uint32_t ms);
int mj_titulo(struct mj_proy *p, uint32_t i, const char *texto, int pos);

/* ---- archivo de proyecto (texto, .montaje). mj_guarda devuelve los bytes escritos (sin el 0 final) o -1 si no cabe. mj_lee: 0 = bien;
 * lee directamente en p (si falla, p queda a medias: leer en uno temporal y copiarlo si sale bien) */
int mj_guarda(const struct mj_proy *p, char *out, uint32_t cap);
int mj_lee(struct mj_proy *p, const char *txt, uint32_t n);

/* ---- que hay en pantalla en un instante */
struct mj_mom {
    int a, b;                          /* clip principal y, durante una transicion con solape, el que entra (-1 = no hay) */
    uint32_t ta, tb;                   /* instante dentro de cada archivo (video) o dentro del clip (foto) */
    uint32_t ra, rb;                   /* posicion dentro de cada clip (0..dur) */
    uint16_t mezcla;                   /* 0..1000: cuanto se ve ya de b */
    uint8_t tipo;                      /* transicion en curso (MJ_T_FUNDIDO o MJ_T_DESLIZA) */
    uint16_t luz;                      /* 0..1000: fundido a negro (1000 = normal) */
    int tit;                           /* clip cuyo titulo se ve (-1 = ninguno) */
    uint16_t tit_alfa;                 /* 0..1000 */
};
void mj_momento(const struct mj_proy *p, uint32_t t, struct mj_mom *m);

/* ---- composicion de un fotograma */
struct mj_img { const uint32_t *px; uint32_t w, h, stride; };   /* XRGB */
/* lleva al fotograma de salida (W x H, XRGB) lo que hay en m: ia e ib son las imagenes de los clips a y b (px = 0: negro).
 * Los videos se ajustan sin recortar (bandas negras si hace falta); las fotos llenan la imagen y, con Ken Burns, se acercan. */
void mj_compone(const struct mj_proy *p, const struct mj_mom *m, const struct mj_img *ia, const struct mj_img *ib, uint32_t *dst, uint32_t W, uint32_t H);
/* SOMA_870_MONTAJE_NUCLEOS: quien reparte las franjas de mj_compone: r(fn, arg) tiene que llamar a fn(idx, n, arg) para idx = 0..n-1
 * (cualquier n >= 1) y volver cuando acaben todas; el nucleo pone smp_parallel. Sin el (0), de una vez, como antes. */
typedef void (*mj_reparte_fn)(void (*fn)(int idx, int n, void *arg), void *arg);
void mj_pon_reparte(mj_reparte_fn r);
/* pone encima una capa con alfa (0xAARRGGBB, aw x ah) en (x, y), con una opacidad extra de 0..1000 */
void mj_capa(uint32_t *dst, uint32_t W, uint32_t H, const uint32_t *capa, uint32_t aw, uint32_t ah, int32_t x, int32_t y, uint32_t alfa);
const char *mj_nombre_trans(int t);
/* ---- SOMA_630_MONTAJE_ACABADO */
const char *mj_nombre_titulo(int pos);       /* "abajo", "centro", "banda", "creditos" */
/* la ganancia (Q15) que lleva una mezcla a -16 dBFS eficaces sin pasar de -1 dBFS de pico; rms2 = media de muestra^2, pico = |max| */
uint32_t mj_normaliza(uint64_t rms2, uint32_t pico);
/* ---- SOMA_628_MONTAJE_PRO */
int mj_formato(struct mj_proy *p, uint32_t w, uint32_t h, uint32_t fps);      /* 160..1920 cada lado, pares; 24, 25 o 30 */
int mj_encaje(struct mj_proy *p, uint32_t i, int e);
int mj_marca(struct mj_proy *p, uint32_t t);                    /* pone un marcador (o lo quita si hay uno a menos de 150 ms): 1 puesto, 0 quitado, -1 lleno */
int mj_marca_sig(const struct mj_proy *p, uint32_t t, int dir, uint32_t *o);   /* el siguiente (dir > 0) o el anterior; 0 = no hay */
int mj_borde_sig(const struct mj_proy *p, uint32_t t, int dir, uint32_t *o);   /* el principio o final de clip siguiente o anterior */
/* imán: el instante mas cercano a t entre bordes de clips, marcadores, la musica y "extra" que este a menos de "radio" ms; si no, t */
uint32_t mj_iman(const struct mj_proy *p, uint32_t t, uint32_t radio, uint32_t extra, int *pegado);
/* ---- SOMA_627_MONTAJE_FILTROS: color y velocidad */
const char *mj_nombre_filtro(int f);          /* "ninguno", "bn", "sepia", "vivo", "calido", "frio", "cine", "antiguo", "drama" */
const char *mj_titulo_filtro(int f);          /* para la ventana: "Ninguno", "B/N", "Sepia"... */
int mj_filtro(struct mj_proy *p, uint32_t i, int f);
int mj_color(struct mj_proy *p, uint32_t i, int brillo, int contraste, int satur, int temp, int vineta);
int mj_velocidad(struct mj_proy *p, uint32_t i, uint32_t pct);   /* videos: 25..400 (100 = normal) */
uint32_t mj_vel(const struct mj_clip *c);                         /* % efectivo */
int mj_tiene_color(const struct mj_clip *c);                      /* 1 = tiene filtro o ajustes */
/* aplica el filtro y los ajustes del clip c a una imagen (XRGB, W x H) ya compuesta: para probar y para las miniaturas */
void mj_colorea(const struct mj_clip *c, uint32_t *px, uint32_t W, uint32_t H);

/* ---- SOMA_626_MONTAJE_SONIDO: el sonido. Todo a 48 kHz estereo (s16) */
#define MJ_HZ 48000u
int mj_volumen(struct mj_proy *p, uint32_t i, uint32_t pct);          /* 0 = silencio (mudo); 1..200 */
int mj_fundidos(struct mj_proy *p, uint32_t i, uint32_t fin, uint32_t fout);
int mj_musica_pon(struct mj_proy *p, const char *ruta, uint32_t ini, uint32_t fuente_ms);   /* devuelve el indice o < 0 */
int mj_musica_quita(struct mj_proy *p, uint32_t k);
int mj_musica_ajusta(struct mj_proy *p, uint32_t k, uint32_t ini, uint32_t ent, uint32_t dur);
uint32_t mj_musica_fin(const struct mj_proy *p, uint32_t k);       /* instante en que acaba (sin pasar del final del montaje) */
uint32_t mj_vol_clip(const struct mj_clip *c);                       /* % efectivo (0 si mudo o foto) */
uint32_t mj_vol_mus(const struct mj_musica *m);
/* el sonido de un archivo: puntero a las muestras (estereo) desde la "muestra" (a 48 kHz) y cuantas siguen seguidas en *n.
 * 0 = no hay sonido ahi (*n = cuantas muestras de silencio saltar; 0 = ninguna en todo el archivo) */
typedef const int16_t *(*mj_pcm_fn)(void *u, const char *ruta, uint64_t muestra, uint32_t *n);
/* mezcla n muestras estereo desde la muestra f0 del montaje: los clips (con sus fundidos y las transiciones), la musica (bajando bajo
 * el sonido de los clips) y un limitador suave */
void mj_mezcla(const struct mj_proy *p, uint64_t f0, uint32_t n, int16_t *out, mj_pcm_fn fn, void *u);
/* ganancia (Q15, 32768 = 1) del clip i y de la musica k en la muestra f del montaje (para dibujar y para probar) */
uint32_t mj_gan_clip(const struct mj_proy *p, uint32_t i, uint64_t f);
uint32_t mj_gan_mus(const struct mj_proy *p, uint32_t k, uint64_t f);
#endif
