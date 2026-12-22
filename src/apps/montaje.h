/* SOMA_622_MONTAJE_DECOD: el editor de video (Montaje). Este parche: los archivos como fuente del decodificador aislado y la orden
 * "montaje" para probarlo. */
#ifndef SOMA_MONTAJE_H
#define SOMA_MONTAJE_H
#include <stdint.h>
#if defined(__x86_64__) && !defined(WEB_HOST_TEST)
#define MONTAJE_VIDEO 1           /* el decodificador aislado (vplay) solo existe en x86_64 */
#include "../user/vplay/vp_abi.h"
/* Un archivo (/usuario/..., del almacen BIGFS o del sistema) como fuente para vps_start/vpf_start. La fuente se libera sola cuando el
 * reproductor la suelta (close). 1 = bien; 0 = no se puede (err dice por que). *tam = tamano del archivo (puede ser 0). */
int montaje_fuente(const char *ruta, struct vps_source *src, uint64_t *tam, char *err, uint32_t emax);
/* SOMA_623_MONTAJE_PROYECTO: el proyecto en curso (lo comparten las ordenes y la ventana) y la exportacion a MP4 en segundo plano */
struct mj_proy;
struct mj_proy *montaje_proyecto(void);
int  montaje_anade(const char *ruta, char *err, uint32_t emax);                /* video (se mide su duracion) o foto */
int  montaje_guarda(const char *ruta, char *usada, uint32_t ucap);              /* ruta 0: Mi unidad/Proyectos/<nombre>.montaje */
int  montaje_abre(const char *ruta, char *err, uint32_t emax);
int  montaje_exporta(const char *ruta, char *err, uint32_t emax);               /* ruta 0: Mi unidad/Videos/<nombre> NNN.mp4 */
void montaje_exporta_estado(int *estado, uint32_t *hechos, uint32_t *total, const char **ruta, const char **err);
void montaje_cancela(void);
int  montaje_exporta_fase(void);               /* SOMA_626: 1 = preparando el sonido; SOMA_630: 2 = midiendo el volumen */
/* SOMA_624_MONTAJE_APP: para la ventana */
uint32_t montaje_version(void);                 /* sube con cada cambio del proyecto */
void montaje_tocado(void);                      /* quien cambia el proyecto lo avisa */
#define MINI_W 160u
#define MINI_H 90u
const uint32_t *montaje_miniatura(const char *ruta, uint32_t *dur);   /* MINI_W x MINI_H o 0 (se pide y llegara) */
uint32_t montaje_miniaturas_listas(void);
/* SOMA_949_MONTAJE_AGIL: anadir sin esperar (la duracion de un video se mide en un hilo) */
int  montaje_anade_en(const char *ruta, int pos, char *err, uint32_t emax);   /* >= 0 puesto; -1 error; -2 en marcha */
int  montaje_anade_fin(int *clip, char *msg, uint32_t max);
int  montaje_anadiendo(void);
uint32_t montaje_vista_pendiente(void);                       /* ms que lleva esperando el instante pedido; 0 = ya se ve */
const uint32_t *montaje_miniatura_cerca(const char *ruta, uint32_t ms);   /* la ya hecha mas cercana, o 0 */
/* ---- SOMA_630_MONTAJE_ACABADO */
const uint32_t *montaje_miniatura_en(const char *ruta, uint32_t ms);  /* la de un instante de un video (tira de la linea de tiempo) */
int  montaje_voz_empieza(uint32_t t_ms, char *err, uint32_t emax);     /* graba la voz en off desde t_ms */
int  montaje_voz_grabando(uint32_t *ms, int *nivel);                    /* 1 = grabando; lo grabado y el nivel 0-100 */
uint32_t montaje_voz_inicio(void);
int  montaje_voz_termina(char *msg, uint32_t mmax);                     /* 1 anadida (msg = ruta), 0 corta, < 0 error */
void montaje_vista_pide(uint32_t t_ms, int reproducir);              /* vista previa en ese instante (y reproducir desde ahi) */
int  montaje_vista_jugando(uint32_t *t_ms);
uint32_t montaje_vista_copia(uint32_t *dst, uint32_t *t_ms);          /* 640x360; devuelve el numero de fotograma (0 = aun no) */
uint32_t montaje_vista_seq(void);
const char *montaje_vista_error(void);
void montaje_vista_apaga(void);
/* SOMA_628_MONTAJE_PRO */
void montaje_vista_dim(uint32_t *w, uint32_t *h);   /* tamano real de lo ultimo copiado (la vista tiene la forma del montaje) */
void montaje_vista_rapido(uint32_t mult);          /* reproduciendo: 1, 2 o 4 veces mas deprisa */
int  montaje_deshacer(void);
int  montaje_rehacer(void);
void montaje_historia(int *puede_deshacer, int *puede_rehacer);
/* SOMA_629_MONTAJE_IA */
int  montaje_nota_video(const char *ruta, uint32_t paso_ms, uint32_t max_ms, uint16_t *nota, uint32_t max, uint32_t *nn, uint32_t *dur, volatile int *cancela);
int  montaje_nota_foto(const char *ruta, uint16_t *nota);
struct montaje_bib { char ruta[192]; const char *nombre; uint64_t tam; };
int  montaje_que_es(const char *ruta);                 /* SOMA_950: 0 video, 1 foto, 2 proyecto, 3 musica (por el nombre); -1 otra cosa */
int  montaje_biblioteca(int tipo, struct montaje_bib *b, int max);   /* tipo 0 videos, 1 fotos, 2 proyectos, 3 musica (SOMA_626) */
#endif
int cmd_montaje(const char *args, char *out, uint32_t max);
#endif
