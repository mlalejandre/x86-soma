#ifndef SOMA_OBS_NUCLEO_H
#define SOMA_OBS_NUCLEO_H
/* SOMA_1062_OBS_NUCLEO: el nucleo de calculo del Observatorio (mapa del entorno radioelectrico con el Wi-Fi y el Bluetooth del equipo).
 * Logica pura: solo enteros, sin memoria dinamica ni llamadas al sistema; se prueba en el anfitrion (tests/test_obs_nucleo.c).
 *
 * El observatorio SOLO ESCUCHA: aqui entran medidas (quien emite, con que intensidad y cuando) que las fuentes sacan de lo que
 * cualquier emisor anuncia en abierto. Nada de este modulo envia, pregunta ni se conecta a nada.
 *
 * Unidades: intensidades en dBm con 8 bits de fraccion ("q8": -57,5 dBm = -14720); distancias en milimetros; tiempos en
 * milisegundos desde que arranco el equipo; frecuencias en MHz.
 *
 * Un solo receptor mide a que distancia esta un emisor, no en que direccion. Por eso cada emisor tiene una distancia con su
 * margen (el anillo), y cada medida recuerda desde que punto se tomo (obs_punto): con varios puntos se podra situar en 2D o 3D. */
#include <stdint.h>

#define OBS_MAX_EMISORES 256
#define OBS_HIST         180                   /* puntos de la grafica de cada emisor (anillo): uno cada conf.hist_ms */
#define OBS_MAX_EVENTOS  128
#define OBS_MAX_PUNTOS   16
#define OBS_NOMBRE       33

#define OBS_SIN_DATO     (-128)                /* intensidad que no se sabe */
#define OBS_TX_NO        127                   /* potencia de emision no anunciada */
#define OBS_FAB_NO       0xFFFFu               /* fabricante Bluetooth no anunciado */
#define OBS_GIRO_S       8                     /* sectores del giro guiado (cada 45 grados) */
#define OBS_DIST_MIN     100u                  /* 10 cm */
#define OBS_DIST_MAX     1000000u              /* 1 km */

enum { OBS_T_WIFI = 1, OBS_T_BT_CLASICO = 2, OBS_T_BT_LE = 3 };
/* la direccion del emisor: de fabrica, o inventada (y entonces puede cambiar: el mismo aparato parecera otro) */
enum { OBS_D_PUBLICA = 0, OBS_D_ALEATORIA_FIJA = 1, OBS_D_ROTATORIA = 2,
       OBS_D_NOMBRE = 3 };                     /* SOMA_1066_OBS_NOMBRES: cambia de direccion pero dice su nombre: se le reconoce por el (obs_id_de_nombre) */
enum { OBS_E_LIBRE = 0, OBS_E_CANDIDATO, OBS_E_PRESENTE, OBS_E_PERDIDO };
enum { OBS_EV_APARECE = 1, OBS_EV_DESAPARECE, OBS_EV_VUELVE, OBS_EV_SE_ACERCA, OBS_EV_SE_ALEJA,
       OBS_EV_EMPIEZA, OBS_EV_PARA,           /* solo en el diario: el Observatorio se puso a escuchar o dejo de hacerlo */
       OBS_EV_REINICIO,                       /* SOMA_1068_OBS_METADATOS, solo en el diario: un router se reinicio (su reloj volvio a empezar) */
       OBS_EV_MOVIMIENTO };                   /* SOMA_1072_OBS_MOVIMIENTO, solo en el diario: algo se movio entre ese emisor fijo y el equipo (valor: probabilidad, 0..1) */

/* una medida, tal como la da una fuente */
struct obs_medida {
    uint64_t t_ms;
    uint8_t  tipo, dir;                        /* OBS_T_*, OBS_D_* */
    uint8_t  id[6];                            /* BSSID o direccion Bluetooth */
    int8_t   rssi, rssi2;                      /* dBm; rssi2 = la otra antena (OBS_SIN_DATO si no hay) */
    int8_t   tx;                               /* dBm que el emisor dice emitir (OBS_TX_NO si no lo dice) */
    uint16_t mhz;                              /* 0 = no se sabe */
    uint16_t extra;                            /* Wi-Fi: seguridad; Bluetooth: apariencia o clase resumida */
    uint16_t fab;                              /* Bluetooth: numero de empresa que anuncia (OBS_FAB_NO si no) */
    char     nombre[OBS_NOMBRE];               /* "" = no lo dice */
};

struct obs_muestra { uint32_t t_ds; int16_t filt_q8; int8_t bruto; uint8_t punto; };   /* t_ds: decimas de segundo */

struct obs_emisor {
    uint8_t  estado, tipo, dir, punto_ult;
    uint8_t  id[6];
    int8_t   tx; uint8_t calibrado;
    uint16_t mhz, extra, fab, grupo;                /* grupo: indice del primer emisor del mismo aparato (ver obs_mismo_aparato) */
    char     nombre[OBS_NOMBRE];
    uint64_t primera_ms, ultima_ms;
    uint32_t n_medidas;
    int32_t  rssi_q8;                          /* intensidad filtrada */
    int32_t  var_q8;                           /* su incertidumbre (dB al cuadrado, q8) */
    int32_t  p0_q8;                            /* intensidad esperada a 1 m (por defecto o calibrada) */
    int32_t  ref_q8;                           /* nivel del ultimo aviso de acercarse o alejarse */
    int32_t  tend_q8;                          /* dB por minuto, suavizado: > 0 se acerca */
    int32_t  agit_q8;                          /* cuanto se mueve la senal alrededor de su nivel (dB al cuadrado, q8) */
    int32_t  dif_ant_q8;                       /* diferencia media entre las dos antenas */
    int8_t   rssi_min, rssi_max;
    int8_t   u3[2]; uint8_t u3n;               /* SOMA_1066_OBS_NOMBRES: las dos medidas anteriores (se filtra la mediana de tres: quita los picos sueltos) */
    /* SOMA_1066_OBS_RECORRIDO: su sitio, medido desde varios puntos (obs_situa): mm respecto al punto 0, x a la derecha e y al frente */
    int32_t  pos_x, pos_y; uint32_t pos_err_mm; uint8_t pos_ok, pos_n;   /* pos_n: desde cuantos puntos se le oyo */
    int32_t  pos_z; uint8_t pos_z_ok;          /* SOMA_1070_OBS_ESFERA: su altura respecto a la del recorrido (mm). 0 no se sabe (se le supone a la misma); 1 se sabe cuanta pero no si arriba o abajo (pos_z > 0); 2 se sabe */
    uint8_t  ancla;                            /* SOMA_1069_OBS_POSICION: no se mueve y sirve para situar el equipo: obs_situa_resto no lo toca */
    uint32_t dist_mm, dist_lo_mm, dist_hi_mm;  /* la distancia y su anillo (lo <= dist <= hi) */
    int16_t  rumbo; uint8_t rumbo_conf, rumbo_punto;   /* direccion medida con el giro guiado: grados desde el frente, en el sentido de
                                                * las agujas (-1 = no se sabe), y cuanto fiarse (0..100) */
    uint32_t h_t_ds;                           /* cuando empezo el ultimo punto de la grafica */
    uint16_t h_pos, h_n;
    struct obs_muestra hist[OBS_HIST];
};

struct obs_evento { uint64_t t_ms; uint8_t tipo; uint16_t emisor; int32_t valor_q8; };   /* valor: lo que cambio, en dB */

struct obs_punto { int32_t x_mm, y_mm, z_mm; char nombre[16]; };

struct obs_conf {
    int32_t  p0_wifi24_q8, p0_wifi5_q8, p0_bt_q8, p0_le_q8;   /* intensidad a 1 m segun el tipo */
    int32_t  le_tx_a_p0_q8;                    /* a 1 m, un LE que anuncia su potencia llega con tx + esto */
    int32_t  n_q8;                             /* exponente de propagacion: 2 al aire libre, 3 entre paredes */
    int32_t  sombra_q8;                        /* lo que un obstaculo cambia la senal sin que cambie la distancia (dB) */
    int32_t  ruido_medida_q8;                  /* varianza de una medida (dB al cuadrado) */
    int32_t  ruido_proceso_q8;                 /* cuanto puede cambiar el nivel por segundo (dB al cuadrado) */
    int32_t  umbral_mov_q8;                    /* cambio de nivel que cuenta como acercarse o alejarse (dB) */
    uint32_t perdido_wifi_ms, perdido_bt_ms;   /* sin oirlo este tiempo: ha desaparecido */
    uint32_t hist_ms;                          /* separacion de los puntos de la grafica */
    uint8_t  confirma;                         /* medidas para dar por bueno un emisor nuevo */
};

/* el giro guiado: la persona gira con el portatil y se mide en 8 orientaciones. Su cuerpo y la tapa hacen sombra: cada emisor se
 * oye mejor cuando se mira hacia el, y de ahi sale su direccion aproximada. */
struct obs_giro { uint8_t activo, sector; int32_t suma[OBS_MAX_EMISORES][OBS_GIRO_S]; uint16_t n[OBS_MAX_EMISORES][OBS_GIRO_S]; };

struct obs {
    struct obs_conf conf;
    uint64_t t0_ms, ahora_ms;
    uint32_t n;                                /* emisores usados alguna vez (indices 0..n-1) */
    uint32_t medidas, descartadas, reciclados;
    uint8_t  punto, n_puntos;
    uint8_t  sin_punto;                        /* SOMA_1069_OBS_POSICION: el equipo se esta moviendo: lo que se oye no se apunta a ningun punto */
    struct obs_punto puntos[OBS_MAX_PUNTOS];
    uint32_t ev_pon, ev_saca, ev_perdidos;
    struct obs_evento ev[OBS_MAX_EVENTOS];
    struct obs_giro giro;
    int32_t  rec_suma[OBS_MAX_EMISORES][OBS_MAX_PUNTOS]; uint16_t rec_n[OBS_MAX_EMISORES][OBS_MAX_PUNTOS];   /* SOMA_1066_OBS_RECORRIDO: lo oido desde cada punto */
    struct obs_emisor e[OBS_MAX_EMISORES];
};

void obs_conf_defecto(struct obs_conf *c);
void obs_inicia(struct obs *o, uint64_t ahora_ms);
/* una medida nueva. Devuelve el indice del emisor, o -1 si la medida no vale */
int  obs_mide(struct obs *o, const struct obs_medida *m);
/* el paso del tiempo: da por desaparecidos los que callan. Llamarlo cada segundo o asi */
void obs_tic(struct obs *o, uint64_t ahora_ms);
/* el aviso mas antiguo sin leer. 1 = habia */
int  obs_evento_saca(struct obs *o, struct obs_evento *ev);
uint32_t obs_presentes(const struct obs *o);

/* distancia en mm de una intensidad, dada la de 1 m y el exponente (todo q8). Acotada a [OBS_DIST_MIN, OBS_DIST_MAX] */
uint32_t obs_distancia_mm(int32_t rssi_q8, int32_t p0_q8, int32_t n_q8);
/* el emisor i esta de verdad a dist_mm: ajusta su intensidad a 1 m. 0 = hecho */
int  obs_calibra(struct obs *o, uint32_t i, uint32_t dist_mm);
/* desde donde se mide a partir de ahora (un punto nuevo o uno ya dado). Devuelve su indice o -1 si no caben mas */
int  obs_punto_pon(struct obs *o, int32_t x_mm, int32_t y_mm, int32_t z_mm, const char *nombre);

/* el giro guiado: empieza (sector 0 = el frente de ahora), se pasa de sector en sector (en el sentido de las agujas) y se acaba.
 * obs_giro_fin calcula el rumbo de cada emisor y devuelve de cuantos se sabe */
void obs_giro_empieza(struct obs *o);
void obs_giro_sector(struct obs *o, uint32_t sector);
uint32_t obs_giro_fin(struct obs *o);
void obs_giro_cancela(struct obs *o);
uint32_t obs_giro_medidas(const struct obs *o, uint32_t sector);   /* emisores oidos en ese sector */
int  obs_seno(int grados);                                 /* seno en milesimas */

/* el detector de movimiento: las balizas del propio router llegan 10 veces por segundo; una persona que cruza el camino cambia
 * como llegan. Aprende el ruido del lugar en reposo y avisa cuando la agitacion lo supera. Experimental: dice que algo se mueve,
 * no que ni donde. */
struct obs_mov {
    uint64_t t_ini, t_ult; int32_t n; int64_t suma, suma2;
    int32_t  base_q8, ult_q8;                  /* agitacion en reposo y la de la ultima ventana (dB al cuadrado) */
    uint8_t  aprendidas, nivel, activo, calma; /* nivel 0..100; activo = hay movimiento */
};
#define OBS_MOV_APRENDE 10                     /* ventanas de 2 s para aprender el reposo */
void obs_mov_inicia(struct obs_mov *m);
int  obs_mov_mide(struct obs_mov *m, uint64_t t_ms, int rssi);   /* 1 = acaba de empezar, -1 = acaba de parar, 0 = igual */

/* SOMA_1066_OBS_NOMBRES: la identidad de un emisor que cambia de direccion pero anuncia siempre el mismo nombre: seis bytes sacados
 * del nombre. Solo usa lo que el propio aparato dice de si mismo en abierto; a los que no dicen nada no se les sigue */
void obs_id_de_nombre(const char *nombre, uint8_t id[6]);

/* SOMA_1066_OBS_RECORRIDO: situar los emisores midiendo desde varios puntos (obs_punto_pon antes de medir en cada uno).
 * obs_situa busca, para cada emisor, el sitio que mejor explica lo fuerte que se le oyo desde cada punto; como no se sabe con que
 * potencia emite cada uno, esa potencia se ajusta a la vez (hacen falta al menos 3 puntos que no esten en linea; mejor 5).
 * Devuelve cuantos quedan situados. Con 4 puntos o mas, ademas, cada emisor queda calibrado con lo que salio. */
uint32_t obs_situa(struct obs *o);
/* SOMA_1069_OBS_POSICION: lo mismo, pero sin tocar las anclas (e->ancla) y dejando como estaba al que ahora no se puede situar */
uint32_t obs_situa_resto(struct obs *o);
/* SOMA_1075_OBS_HILOS: las cuentas largas (situar emisores, la rejilla de la posicion, el mapa del movimiento) llaman aqui cada poco, si se
 * ha puesto: quien las usa dentro del sistema lo aprovecha para ceder la CPU a quien la este esperando. Por defecto, nada */
extern void (*obs_cede)(void);
void obs_puntos_borra(struct obs *o);          /* vuelve a haber solo el punto 0 y se olvida lo situado */
void obs_puntos_limpia(struct obs *o);         /* SOMA_1069_OBS_POSICION: lo mismo, pero lo situado se queda donde esta */
int  obs_puntos_valen(const struct obs *o);    /* 1 si ya hay 3 puntos o mas, medidos y que no estan en linea */
int  obs_rumbo(int32_t dx, int32_t dy);        /* grados desde el frente (y), en el sentido de las agujas, de ese desplazamiento */
int32_t obs_perdida_q8(uint32_t d_mm, int32_t n_q8);   /* dB (q8) que se pierden a esa distancia respecto a 1 m */

/* como es una direccion (por sus bits; no hace falta preguntar nada al emisor) */
int  obs_dir_bt_le(const uint8_t id[6], int aleatoria);   /* OBS_D_* de una direccion LE */
int  obs_dir_wifi(const uint8_t id[6]);                   /* OBS_D_PUBLICA o OBS_D_ROTATORIA (administrada localmente) */
/* dos BSSID que casi seguro son el mismo router (varias redes o las dos bandas de un aparato) */
int  obs_mismo_aparato(const uint8_t a[6], const uint8_t b[6]);
uint16_t obs_canal_a_mhz(uint32_t canal);                 /* canal Wi-Fi (1-14, 36-177) -> MHz; 0 si no existe */

/* la grabacion: una linea de texto por medida, para guardar una sesion y volver a pasarla por el nucleo.
 *   M <t_ms> <W|C|L> <aa:bb:cc:dd:ee:ff> <p|f|r|n> <rssi> <rssi2> <tx> <mhz> <extra> <fab> <nombre...>
 * obs_traza_pon escribe una linea (con su \n y el 0 final) y devuelve su longitud sin el 0, o 0 si no cabe.
 * obs_traza_lee lee una linea (hasta \n o n) y devuelve 1 si era una medida valida. Nunca lee fuera de [s, s+n). */
uint32_t obs_traza_pon(const struct obs_medida *m, char *o, uint32_t cap);
int      obs_traza_lee(const char *s, uint32_t n, struct obs_medida *m);

/* la agenda: el nombre que la persona le da a un emisor ("Movil de Marcos"), para reconocerlo la proxima vez. Solo vale para
 * emisores de direccion fija: uno de direccion rotatoria parecera otro en unos minutos (obs_ag_pon lo acepta; avisar es cosa de
 * la interfaz). Se guarda como texto, una linea por emisor:   C <W|C|L> <aa:bb:cc:dd:ee:ff> <etiqueta...> */
#define OBS_AG_MAX   128
#define OBS_ETIQUETA 48
struct obs_conocido { uint8_t tipo, id[6]; char etiqueta[OBS_ETIQUETA]; };
struct obs_agenda { uint32_t n; struct obs_conocido c[OBS_AG_MAX]; };
/* pone o cambia una etiqueta; con "" la quita. Devuelve 0, o -1 si no caben mas o el emisor no vale */
int  obs_ag_pon(struct obs_agenda *a, uint8_t tipo, const uint8_t id[6], const char *etiqueta);
const char *obs_ag_busca(const struct obs_agenda *a, uint8_t tipo, const uint8_t id[6]);   /* 0 = no se conoce */
uint32_t obs_ag_guarda(const struct obs_agenda *a, char *o, uint32_t cap);    /* longitud escrita (con 0 final aparte); 0 si no cabe */
uint32_t obs_ag_lee(struct obs_agenda *a, const char *s, uint32_t n);         /* anade las lineas validas; devuelve cuantas */

/* el diario: lo que pasa, con su fecha, para poder contestar despues "salio a las 8:40 y volvio a las 9:20". Una linea por aviso:
 *   E <segundos UTC desde 1970> <A|D|V|+|-> <W|C|L> <aa:bb:cc:dd:ee:ff> <valor q8>
 * (A aparece, D desaparece, V vuelve, + se acerca, - se aleja, R se reinicio; y sin emisor, "E <segundos> I|P - 00:00:00:00:00:00 0": empieza o para
 * la escucha, para no tomar por ausencia lo que nadie miraba). La etiqueta no va en la linea: se busca en la agenda al leer. */
struct obs_apunte { int64_t utc_seg; uint8_t ev, tipo, id[6]; int32_t valor_q8; };
uint32_t obs_diario_pon(const struct obs_apunte *d, char *o, uint32_t cap);
int      obs_diario_lee(const char *s, uint32_t n, struct obs_apunte *d);
/* el apunte de un aviso del nucleo (utc_seg: la hora del reloj cuando paso). 0 si el aviso no tiene emisor valido */
int      obs_apunte_de(const struct obs *o, const struct obs_evento *ev, int64_t utc_seg, struct obs_apunte *d);

/* una escena: la composicion del lugar en un momento, para compararla despues. Los de direccion rotatoria no entran (parecerian
 * nuevos siempre); solo se cuentan. Texto:   S <segundos UTC> <rotatorios> <nombre...>   y una linea por emisor:
 *   X <W|C|L> <aa:bb:cc:dd:ee:ff> <rssi> <dist_mm> <nombre...>
 * SOMA_1067_OBS_LUGARES: una escena es tambien un lugar conocido ("Salon"). Tras la cabecera puede ir "V <visitas>", y tras cada X,
 *   P <situado 0|1> <x> <y> <err> <med_q4> <var_q4> <veces>
 * Un emisor que estaba en menos de la mitad de las visitas es ocasional: que falte no es una variacion. */
#define OBS_ESC_MAX 96
struct obs_esc_e { uint8_t tipo, id[6]; int8_t rssi; uint32_t dist_mm; char nombre[OBS_NOMBRE];
    /* SOMA_1067_OBS_LUGARES: lo normal de este emisor en este lugar: su nivel medio y cuanto varia (dB y dB al cuadrado, con 4 bits de
     * fraccion), en cuantas visitas estaba, y su sitio si se midio con un recorrido (mm respecto a donde estaba el equipo) */
    int16_t med_q4; uint16_t var_q4, veces; uint8_t situado; int32_t x_mm, y_mm; uint32_t err_mm; };
struct obs_escena { int64_t utc_seg; uint32_t n, rotatorios, visitas; char nombre[OBS_ETIQUETA]; struct obs_esc_e e[OBS_ESC_MAX]; };
enum { OBS_C_IGUAL = 0, OBS_C_NUEVO, OBS_C_FALTA, OBS_C_CERCA, OBS_C_LEJOS };
struct obs_cambio { uint8_t clase; int16_t emisor, escena; int16_t dif_db; };   /* indices (-1 = no aplica); dif_db: ahora menos antes */
void obs_escena_toma(const struct obs *o, const char *nombre, int64_t utc_seg, struct obs_escena *s);
/* compara lo de ahora con la escena: los cambios en c (como mucho max; los que faltan y los nuevos, primero). Devuelve cuantos hay
 * en c; *parecido: 0..100 */
uint32_t obs_escena_compara(const struct obs *o, const struct obs_escena *s, struct obs_cambio *c, uint32_t max, int *parecido);
/* SOMA_1067_OBS_LUGARES: una visita mas al lugar: cada emisor ajusta su nivel normal y lo que suele variar; los nuevos se apuntan */
void obs_escena_aprende(const struct obs *o, struct obs_escena *s);
/* pone a los emisores el sitio que tenian en el lugar (vale con el equipo donde estaba y mirando al mismo lado). Cuantos */
uint32_t obs_escena_plano(struct obs *o, const struct obs_escena *s);
uint32_t obs_escena_guarda(const struct obs_escena *s, char *o, uint32_t cap);
int      obs_escena_lee(const char *t, uint32_t n, struct obs_escena *s);   /* 1 si la cabecera era valida */
#endif
