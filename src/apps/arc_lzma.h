#ifndef SOMA_ARC_LZMA_H
#define SOMA_ARC_LZMA_H
/* SOMA_461_FORMATOS: LZMA y LZMA2 (los de 7-Zip y xz) por trozos, con todo el estado en una estructura plana y el diccionario
 * FUERA de ella: quien llama da un bufer con la historia (los ultimos bytes producidos) delante y sitio detras para lo nuevo. Asi
 * el estado que viaja al servicio aislado (zdec) en cada trozo es pequeno (las probabilidades: unos 30 KiB) y la historia se manda
 * aparte, solo lo que hace falta. Como en xz-embedded, un simbolo solo se descodifica si quedan al menos ALZ_MIN_IN bytes de
 * entrada (o es el final): nunca hay que volver atras. El estado que llega se sanea; todo acceso va comprobado. */
#include <stdint.h>

#define ALZ_MAGIC  0x414D5A4Cu
#define ALZ_LZMA   1
#define ALZ_LZMA2  2
#define ALZ_MIN_IN 21u
#define ALZ_TAM_NO 0xFFFFFFFFFFFFFFFFull     /* tamano sin comprimir desconocido (LZMA: hasta la marca de fin) */

#define ALZ_SIGUE   0
#define ALZ_FIN     1
#define ALZ_E_DATOS (-1)
#define ALZ_E_CORTO (-2)
#define ALZ_E_ESTADO (-3)
#define ALZ_E_PROPS (-4)

struct alz_lon { uint16_t eleccion, eleccion2, baja[16][8], media[16][8], alta[256]; };
struct alz_modelo {
    uint16_t es_coinc[12][16], es_rep[12], es_rep_g0[12], es_rep_g1[12], es_rep_g2[12], es_rep0_larga[12][16];
    uint16_t ranura[4][64], pos[1 + 114], alin[16];
    struct alz_lon lon, lon_rep;
    uint16_t lit[0x300u << 4];
};
struct alz_est {
    uint32_t magic, modo, fase, lc, lp, pb, props_ok, dic_ok;
    uint32_t estado, rep0, rep1, rep2, rep3;
    uint32_t rango, cod, rc_ok;
    uint32_t copia;                    /* bytes que faltan de la coincidencia en curso */
    uint32_t l2_unp, l2_comp;          /* LZMA2: lo que queda del trozo */
    uint32_t dic;                      /* tamano del diccionario (ninguna distancia va mas alla) */
    uint64_t tam, hecho, lleno;        /* tamano esperado (LZMA), producido, bytes de diccionario desde el ultimo reinicio */
    struct alz_modelo m;
};

/* LZMA: props = el byte de propiedades ((pb * 5 + lp) * 9 + lc); LZMA2: props se ignora (van en el flujo) */
int  alz_ini(struct alz_est *e, int modo, uint32_t props, uint32_t dic, uint64_t tam);
/* buf[0..hist) = historia; lo nuevo se escribe en buf[hist..cap). in[0..n) entrada; fin: no hay mas entrada. */
int  alz_paso(struct alz_est *e, uint8_t *buf, uint32_t hist, uint32_t cap, const uint8_t *in, uint32_t n, int fin, uint32_t *usados, uint32_t *hechos);
/* LZMA2: el byte de propiedades del diccionario (xz, 7z) -> tamano en bytes (0 = no valido) */
/* el tamano del diccionario de LZMA2 (un byte); en linea: el nucleo x86 lo usa sin enlazar el descompresor (que va en el servicio aislado) */
static inline uint32_t alz_lzma2_dic(uint8_t b)
{
    if (b > 40) return 0;
    if (b == 40) return 0xFFFFFFFFu;
    return (2u | (b & 1u)) << (b / 2 + 11);
}
#endif
