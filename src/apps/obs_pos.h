#ifndef SOMA_OBS_POS_H
#define SOMA_OBS_POS_H
/* SOMA_1069_OBS_POSICION: donde esta el equipo. Los routers no se mueven: una vez situados (con un recorrido, o con el plano guardado de un
 * lugar) sirven de anclas, y de lo fuerte que se oye cada uno sale el sitio del equipo. Logica pura, solo enteros, sin memoria dinamica
 * ni azar: la prueba (tests/test_obs_pos.c) comprueba con miles de casas simuladas que el margen que se da es el que se cumple.
 *
 * EL MODELO. Un ancla i, en (xi, yi) y en la planta ki, se oye desde el sitio p = (x, y) de la planta f con
 *
 *     Pi = P0i - 10 n log10(di / 1 m) - F |f - ki| + b + ei          di = distancia de p al ancla (con la altura entre plantas)
 *
 * P0i es la intensidad a 1 m (sale del recorrido), n el exponente de propagacion y F lo que quita un forjado. (P0i se ajusto
 * oyendo al ancla desde la planta del plano, asi que ya lleva dentro los forjados que haya entre ella y esa planta: en el calculo F
 * solo multiplica a los que se anaden o se quitan al cambiar de planta, |f - ki| - |ki|.) Hay dos errores:
 * ei ~ N(0, s^2), lo que cada camino tiene de particular (paredes, muebles), y b ~ N(0, sb^2), comun a todas las anclas (como se
 * sujeta el equipo, quien esta delante). Con los residuos ri = Pi medida - Pi esperada en p, y N anclas oidas:
 *
 *     -2 ln L(p) = Q(p) = [ suma(ri^2) - suma(ri)^2 / (N + s^2/sb^2) ] / s^2
 *
 * (es r' C^-1 r con C = s^2 I + sb^2 11': b queda integrado, no hay que estimarlo).
 *
 * El sitio de cada ancla tampoco se sabe del todo (salio de un recorrido, con su margen ui). Un error ui en su sitio cambia lo que se
 * espera oir en (10 n / ln 10) ui / di dB, asi que cada ancla lleva su propia varianza si^2 = s^2 + [(10 n / ln 10) ui / di]^2 y pesa
 * wi = 1/si^2:     Q(p) = suma(wi ri^2) - suma(wi ri)^2 / (suma(wi) + 1/sb^2)     (lo de arriba es el caso ui = 0).
 *
 * EL CALCULO. Una rejilla de OBS_POS_G x OBS_POS_G celdas por planta cubre la zona de las anclas, y cada celda guarda el logaritmo de
 * la probabilidad de que el equipo este en ella. No es un filtro de particulas: es lo mismo sin azar (un filtro de histograma), y asi
 * el mapa de probabilidad se puede ensenar. Cada segundo:
 *
 *     G(c) <- (1 - a) G(c) + a (-Q(c) / 2)
 *
 * Esa memoria que se desvanece (a = 1/4) es deliberada. Quedarse quieto no da informacion nueva: las paredes siguen donde estaban y el
 * error ei no se promedia con el tiempo. Si se multiplicaran las verosimilitudes segundo a segundo, el margen se encogeria sin razon.
 * Asi, en reposo, G tiende a -Q/2: lo que dice una sola medida, ni mas ni menos, con el ruido rapido suavizado.
 *
 * LO QUE SE DA. La media de la probabilidad (el sitio), su covarianza, y los radios que encierran el 50, el 68 y el 95 % de ella.
 * La comprobacion: chi2 = Q en el sitio hallado, que con el modelo cierto vale de media N - 2; si sale mayor es que el modelo no
 * explica lo que se oye, y entonces s^2 se multiplica por chi2/(N - 2) y el margen crece lo que toca. La cota de Cramer-Rao: lo mejor
 * que ningun metodo podria afinar con estas anclas y este ruido, J^-1 con
 *
 *     J = suma(wi gi gi') - suma(wi gi) suma(wi gi)' / (suma(wi) + 1/sb^2)        gi = (10 n / ln 10) (p - pi) / di^2
 *
 * Un ancla que no encaja con las demas (la han movido o tiene algo delante) se aparta del calculo: cada segundo se prueba una, por
 * turno, buscando el sitio sin ella; si lo que se le oye se aparta mas de 3,5 s de lo que tocaria alli cinco veces seguidas, fuera.
 * Vuelve si pasa un minuto encajando. Un cambio de menos de unos 18 dB no se distingue de una pared. */
#include <stdint.h>

#define OBS_POS_G       48
#define OBS_POS_F       3                      /* plantas que se consideran: la de abajo, esta y la de arriba */
#define OBS_POS_ANCLAS  24

struct obs_pos_conf {
    int32_t n_q8;                              /* exponente de propagacion */
    int32_t sigma_q8;                          /* s: dB */
    int32_t sesgo_q8;                          /* sb: dB */
    int32_t faf_q8;                            /* F: dB por forjado */
    int32_t alto_mm;                           /* de una planta a la siguiente */
    int32_t alfa_q8;                           /* a: lo que pesa la medida nueva (64 = 1/4) */
    uint8_t plantas;                           /* 0 = solo esta planta */
};
struct obs_ancla {
    uint8_t  tipo, id[6]; int8_t planta;       /* planta: -1, 0, 1 respecto a la del plano */
    uint8_t  oida, movida;                     /* se la oye ahora; apartada porque ya no encaja */
    int32_t  x, y, p0_q8, rssi_q8;             /* mm; dBm q8 */
    uint32_t err_mm;                           /* lo que puede fallar el sitio del ancla (una desviacion tipica; 0 = exacto) */
    /* lo que deja obs_pos_paso */
    int32_t  esp_q8, res_q8;                   /* lo que se esperaba oir desde el sitio hallado, y la diferencia (quitado lo comun) */
    uint32_t d_mm;                             /* a que distancia queda */
    int32_t  z_q8;                             /* su residuo normalizado, medido sin contar con ella */
    uint16_t mal_s, bien_s;                    /* veces seguidas que no encaja; segundos seguidos encajando (una apartada) */
};
struct obs_pos {
    struct obs_pos_conf conf;
    int32_t  x0, y0, celda;                    /* esquina de la rejilla y lado de una celda (mm) */
    uint32_t pasos; uint8_t listo, salto, turno;
    int32_t  chi_m_q8; uint8_t chi_n;          /* chi2/(N-2) suavizado, y con cuantos pasos */
    /* resultado */
    int32_t  x, y; int8_t planta;              /* el sitio (mm) y la planta mas probable */
    int32_t  mx, my;                           /* la celda mas probable */
    uint16_t p_planta[OBS_POS_F];              /* milesimas */
    int64_t  vxx, vyy, vxy;                    /* covarianza (mm^2) */
    uint32_t r50, r68, r95;                    /* radios que encierran esa probabilidad (mm) */
    uint32_t cota_mm;                          /* raiz de la traza de la cota de Cramer-Rao (0 = no se puede calcular) */
    int32_t  chi2_q8; uint8_t gl, n_oidas;     /* chi2 en el sitio, grados de libertad (N - 2), anclas usadas */
    int32_t  rms_q8, sesgo_est_q8, escala_q8;  /* residuo cuadratico medio; b estimado; por cuanto se ha multiplicado s^2 */
    int32_t  G[OBS_POS_F][OBS_POS_G * OBS_POS_G];
    uint8_t  mapa[OBS_POS_G * OBS_POS_G];      /* la probabilidad en la planta mas probable, 0..255 (255 = la celda mas probable) */
};

void obs_pos_conf_defecto(struct obs_pos_conf *c);
void obs_pos_inicia(struct obs_pos *p, const struct obs_pos_conf *c);
/* un paso (uno por segundo). Hacen falta 3 anclas oidas que no esten en linea. 1 = hay posicion */
int  obs_pos_paso(struct obs_pos *p, struct obs_ancla *a, uint32_t na);
uint32_t obs_pos_exp_q24(uint32_t x_q8);      /* e^(-x), con x en q8 y el resultado en q24 */
uint32_t obs_pos_raiz(uint64_t v);

/* ------------------------------------------------------------------ sitios con nombre dentro de un lugar ("Sofa", "Mesa de la cocina")
 * Cada sitio guarda como se oye todo desde el (su huella). Para reconocerlo, la huella de ahora se compara con cada una con el mismo
 * modelo de errores (lo comun integrado), y se reparte la probabilidad entre los sitios y "ninguno de ellos" (uno que explicaria lo
 * que se oye con 1,6 s de error en cada emisor). Lo que un sitio oia fuerte y ahora no se oye cuenta como oido en el umbral. */
#define OBS_SITIOS   12
#define OBS_SITIO_E  24
#define OBS_SITIO_N  24
struct obs_huella { uint8_t n; struct { uint8_t tipo, id[6]; int16_t med_q4; } e[OBS_SITIO_E]; };   /* dBm con 4 bits de fraccion */
struct obs_sitio { char nombre[OBS_SITIO_N]; uint8_t con_pos; uint16_t veces; int32_t x, y; struct obs_huella h; };
struct obs_sitios { uint32_t n; struct obs_sitio s[OBS_SITIOS]; };
/* guarda (o repasa, si ya existe ese nombre: media con lo anterior) un sitio. Su indice, o -1 si no caben mas o no vale */
int  obs_sitio_pon(struct obs_sitios *s, const char *nombre, const struct obs_huella *h, int con_pos, int32_t x, int32_t y);
void obs_sitio_quita(struct obs_sitios *s, uint32_t k);
/* a que sitio se parece mas lo de ahora: su indice o -1. *mil: probabilidad en milesimas; *rms_q8: desajuste medio en dB */
int  obs_sitio_reconoce(const struct obs_sitios *s, const struct obs_huella *ahora, int32_t sigma_q8, int *mil, int32_t *rms_q8);

/* lo que se guarda de cada lugar, como texto:
 *   A <W|C|L> <aa:bb:cc:dd:ee:ff> <planta> <usar 0|1> <p0 q8>      un ancla: su planta, si se usa, y su intensidad a 1 m (0 = no se sabe)
 *   Z <W|C|L> <aa:bb:cc:dd:ee:ff> <altura mm> <1|2>                la altura de un emisor situado (1: no se sabe si arriba o abajo)
 *   H <x> <y> <con sitio 0|1> <veces> <nombre...>                  un sitio con nombre, y detras una linea por emisor de su huella:
 *   h <W|C|L> <aa:bb:cc:dd:ee:ff> <dBm q4>                                                                                          */
#define OBS_ANCLAS_G 32
#define OBS_ALTOS_G  64
struct obs_ancla_g { uint8_t tipo, id[6]; int8_t planta; uint8_t usar; int32_t p0_q8; };
struct obs_alto_g { uint8_t tipo, id[6], ok; int32_t z; };   /* SOMA_1070_OBS_ESFERA: la altura de un emisor situado (ok: 1 sin saber si arriba o abajo, 2 sabiendolo) */
struct obs_lugar_pos { uint32_t na; struct obs_ancla_g a[OBS_ANCLAS_G]; uint32_t nz; struct obs_alto_g z[OBS_ALTOS_G]; struct obs_sitios s; };
uint32_t obs_lugar_pos_guarda(const struct obs_lugar_pos *l, char *o, uint32_t cap);   /* longitud (sin el 0 final); 0 si no cabe o no hay nada */
void     obs_lugar_pos_lee(struct obs_lugar_pos *l, const char *t, uint32_t n);        /* nunca lee fuera de [t, t+n) */
struct obs_ancla_g *obs_ancla_g_de(struct obs_lugar_pos *l, uint8_t tipo, const uint8_t id[6], int crea);
struct obs_alto_g *obs_alto_g_de(struct obs_lugar_pos *l, uint8_t tipo, const uint8_t id[6], int crea);

/* ------------------------------------------------------------------ situar en el mapa (opcional y solo si la persona lo pide)
 * La peticion que entienden los servicios de posicion por Wi-Fi (el formato de Mozilla y de Google):
 *   {"considerIp":false,"wifiAccessPoints":[{"macAddress":"aa:bb:cc:dd:ee:ff","signalStrength":-51},...]}
 * y su respuesta: {"location":{"lat":40.4168,"lng":-3.7038},"accuracy":35.0} */
struct obs_geo_ap { uint8_t id[6]; int8_t rssi; };
uint32_t obs_geo_pide(const struct obs_geo_ap *a, uint32_t n, char *o, uint32_t cap);   /* el JSON; 0 si no cabe o hay menos de 2 */
/* lee la respuesta: latitud y longitud en millonesimas de grado y el margen en metros. 1 = valida */
int  obs_geo_lee(const char *t, uint32_t n, int32_t *lat_e6, int32_t *lon_e6, uint32_t *margen_m);
#endif
