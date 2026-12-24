#ifndef SOMA_OBS_SRV_H
#define SOMA_OBS_SRV_H
/* SOMA_1065_OBS_APP: el servicio del Observatorio. Un hilo pasa lo que oyen las radios (obs_radio.h, bt.h) al nucleo de calculo
 * (obs_nucleo.h), reconoce a los emisores con nombre, lleva el diario y las escenas, y da a la ventana copias de todo.
 *
 * Todo se queda en el equipo, en /etc/secreto/observatorio/ (los agentes de SOMA no lo leen y no se exporta). */
#include "obs_nucleo.h"
#include "obs_meta.h"
#include "obs_pos.h"
#include "obs_hab.h"
#include "obs_act.h"
#include "obs_graba.h"

enum { OC_NADA = 0, OC_ROUTER, OC_MOVIL, OC_PC, OC_RELOJ, OC_CASCOS, OC_ALTAVOZ, OC_TECLADO, OC_RATON, OC_TV, OC_BALIZA, OC_LLAVES, OC_CASA, OC_IMPRESORA, OC_COCHE, OC_N };
enum { OBS_TEND_QUIETO = 0, OBS_TEND_CERCA, OBS_TEND_LEJOS };

struct obs_fila {                               /* un emisor, listo para ensenar */
    int      i;                                 /* su indice en el nucleo */
    uint8_t  tipo, dir, clase, presente, conocido, calibrado, marcas, tend, nredes, canal;
    int      rssi, seg;                         /* dBm; seguridad Wi-Fi (SEC_*) o -1 */
    uint16_t mhz, fab, grupo;
    int      rumbo, rumbo_conf;                 /* grados desde el frente del giro (-1 = no se sabe) */
    uint32_t dist_mm, lo_mm, hi_mm, n_medidas;
    uint64_t primera_ms, ultima_ms;
    uint8_t  id[6];
    char     titulo[OBS_ETIQUETA];              /* el nombre que le puso la persona; si no, el suyo; si no, lo que parece */
    char     nombre[OBS_NOMBRE];                /* el que anuncia ("" = no lo dice) */
    /* SOMA_1066_OBS_RECORRIDO: situado midiendo desde varios puntos: donde esta respecto a donde se esta ahora (x a la derecha, y al frente) */
    uint8_t  situado; int abre; int32_t x_mm, y_mm; uint32_t err_mm;
    /* SOMA_1067_OBS_PREGUNTA: lo que contesto al preguntarle (preguntado: 0 no, 1 en ello, 2 contesto, 3 no pudo ser) */
    uint8_t  preguntado, conectable; char r_fab[24], r_modelo[24];
    const char *marca;                          /* fabricante, o "" */
    /* SOMA_1068_OBS_METADATOS: lo demas que dice de si mismo (obs_meta.h). Wi-Fi: w, cuanto lleva encendido su reloj, cuantas veces se ha
     * reiniciado a la vista, la huella de su reloj (decimas de parte por millon) y si dos emisores comparten su direccion. Bluetooth: b */
    uint8_t  hay_w, hay_b, deriva_ok, doble; uint16_t reinicios; int32_t deriva_dppm; uint64_t encendido_s;
    struct obs_wmeta w; struct obs_bmeta b;
    /* SOMA_1069_OBS_POSICION: ancla: 0 no, 1 sirve para situar el equipo, 2 apartada porque no encaja; su planta respecto al plano; si se puede
     * usar de ancla (esta situado); y con que se calcula su distancia: intensidad a 1 m, la de ahora y su incertidumbre (q8) */
    uint8_t  ancla, puede_ancla; int8_t ancla_planta; int32_t p0_q8, rssi_q8, var_q8;
    /* SOMA_1070_OBS_ESFERA: su altura respecto a la del equipo (mm) y lo que se sabe de ella: 0 nada (se le supone a la misma), 1 cuanta pero
     * no si arriba o abajo (alto_mm > 0), 2 se sabe. elev: grados sobre el horizonte (-90..90) */
    uint8_t  en_foco;                           /* SOMA_1074_OBS_FOCO: cae dentro de lo que se enfoca */
    int8_t   hab;                               /* SOMA_1071_OBS_PLANO: en que habitacion del plano cae (-1: en ninguna, o no esta situado) */
    int32_t  alto_mm; uint8_t alto_ok; int16_t elev; int8_t piso;   /* piso: en cual cae (0 el del equipo), segun lo que mide cada uno */
};
struct obs_resumen {
    int on, demo, fondo, con_red, avisar;
    int wifi_hay, wifi_va, wifi_barre, asociada, bt_hay, bt_encendido, bt_va, bt_ocupado;
    const char *wifi_porque;
    uint32_t n_wifi, n_bt, n_anon, n_conocidos;
    uint32_t barridos, balizas, anuncios;
    int mov_listo, mov_aprende, mov_nivel, mov_activo;   /* mov_aprende: 0..100 */
    int giro, giro_sector, giro_pct; uint32_t giro_oidos; int giro_listo;   /* giro en marcha: sector actual, avance de su medida */
    int hay_rumbos; uint32_t ver;
    int entorno;                                /* 0 abierto, 1 casa, 2 paredes gruesas */
    int nombres;                                /* SOMA_1066_OBS_NOMBRES: se pregunta su nombre a los Bluetooth (emite) */
    /* SOMA_1066_OBS_RECORRIDO: el recorrido en marcha: puntos medidos, donde se esta, avance de la medida de este punto, y si ya valen */
    int calculando, rec_hecho, rec_routers, rec_bt;          /* SOMA_1080_OBS_ARREGLOS */
    int rec, rec_n, rec_pct, rec_listo, rec_vale; struct { int32_t x, y, z; } rec_p[OBS_MAX_PUNTOS]; uint32_t n_situados;
    int lugar_cambios, plano_de;                /* SOMA_1067_OBS_LUGARES: lo que se sale de lo normal alli; de que lugar es el plano puesto (-1 = de ninguno) */
    uint32_t q_fin; int q_ok; const char *q_porque;   /* SOMA_1067_OBS_PREGUNTA: sube al acabar una pregunta; como fue */
    int lugar, lugar_pct;                       /* la escena guardada a la que mas se parece esto ahora (-1 = ninguna lo bastante) */
    /* SOMA_1069_OBS_POSICION: yo: 0 no hay anclas, 1 las hay pero no se oyen bastantes, 2 el equipo esta situado en (yo_x, yo_y) mm del plano,
     * con el 68 % de la probabilidad a menos de yo_r68; la planta (0 la del plano; 2 = otra, sin saber cual); en que sitio con nombre */
    int yo, yo_planta, yo_anclas, yo_oidas, yo_apartadas, yo_puntos, yo_quieto; int32_t yo_x, yo_y; uint32_t yo_r68, yo_r95;
    char sitio[OBS_SITIO_N]; int sitio_mil, n_sitios, situarme, plantas;
    int pisos_arriba, pisos_abajo, alto_planta_mm, pisos_ver;
    /* SOMA_1072_OBS_MOVIMIENTO: act: 0 no se vigila, 1 aprendiendo el reposo, 2 vigilando; cuantas senales fijas hay y cuantas han aprendido;
     * si ahora mismo se da por cierto que algo se mueve, con que probabilidad (0..1000) y si es junto al equipo */
    int act, act_enlaces, act_listos, act_situados, act_activo, act_p_mil, act_junto, act_sin_sitio; int32_t act_x, act_y;
    /* SOMA_1074_OBS_FOCO: en que se centra (0 nada, 1 un emisor, 2 una habitacion, 3 un piso, 4 una zona redonda del plano), cual, cuantos emisores
     * caen dentro, en cuantos canales Wi-Fi se centra la escucha, y cuantas medidas por segundo (x10) llegan de lo enfocado */
    int foco, foco_a, foco_n, foco_canales, foco_hz10; int32_t foco_x, foco_y, foco_r;
    /* SOMA_1076_OBS_GRABADORA: si se esta grabando, cuanto lleva (segundos y KB), y como acabo la ultima (1 guardada, 2 guardada en la raiz porque
     * no hay unidad del usuario, -1 no se pudo); la comprobacion
     * del equipo: si esta en marcha, por que segundo va (de OBS_CHK_SEG) y como acabo la ultima */
    int graba, graba_seg, graba_kb, graba_fin, chk, chk_seg, chk_fin;
    uint32_t carga_us, cerrojo_max_us, cesiones, descartes;   /* SOMA_1075_OBS_HILOS: procesador gastado en el ultimo segundo, el rato mas largo con el cerrojo, cesiones de CPU por segundo y cuentas tiradas */
    int32_t aqui_x, aqui_y; int yo_hab, n_hab;   /* SOMA_1071_OBS_PLANO: donde esta el equipo en los ejes del plano (situado, o el punto de medida), en que habitacion y cuantas hay */   /* SOMA_1070_OBS_ESFERA: la disposicion de los pisos */
    int32_t n_q8, sombra_q8;                    /* con que se calculan las distancias */
    /* situar en el mapa (opcional): geo 0 nada, 1 preguntando, 2 hecho, 3 no pudo ser */
    int mapa, geo; int32_t geo_lat, geo_lon; uint32_t geo_m; int geo_n; const char *geo_porque;
    uint32_t clientes, routers_carga, sensores; int dicho24[14];   /* SOMA_1068_OBS_METADATOS: clientes que dicen tener los routers (y cuantos lo dicen), sensores a la vista, y la ocupacion que dicen ver en cada canal (0..100; -1 = nadie lo dice) */
    int mejor24, ocup24[14];                    /* canal de 2,4 GHz mas libre (1, 6 u 11); ocupacion por canal (0..100) */
};

void obs_srv_abre(void);                        /* al abrir la ventana: carga lo guardado y se pone a escuchar */
void obs_srv_cierra(void);                      /* al cerrarla: deja de escuchar, salvo que se pidiera seguir en segundo plano */
void obs_srv_pon(int on);
int  obs_srv_on(void);
void obs_srv_demo(int on);                      /* demostracion: emisores inventados, sin tocar la radio ni guardar nada */
void obs_srv_fondo(int on);
void obs_srv_con_red(int on);                   /* barrer todos los canales aunque se este conectado a una red */
void obs_srv_avisar(int on);                    /* avisos en pantalla de los emisores con nombre */
void obs_srv_entorno(int k);
void obs_srv_resumen(struct obs_resumen *r);
uint32_t obs_srv_ver(void);                     /* cambia cuando cambia algo que se ve */
int  obs_srv_lista(struct obs_fila *o, int max);   /* los presentes, y los conocidos que no estan; de mas cerca a mas lejos */
int  obs_srv_grafica(int i, struct obs_muestra *o, int max, uint32_t *ahora_ds);   /* del mas viejo al mas nuevo */
int  obs_srv_etiqueta(int i, const char *t);    /* "" la quita. 0 bien */
int  obs_srv_calibra(int i, uint32_t mm);
void obs_srv_nombres(int on);                   /* SOMA_1066_OBS_NOMBRES */
/* SOMA_1066_OBS_RECORRIDO: 1 empieza (aqui es el punto 0); 2 ahora se esta en (x, y) mm respecto al punto 0, mirando al mismo lado; 3 termina
 * y situa; 0 lo deja */
void obs_srv_recorrido(int que, int32_t x_mm, int32_t y_mm);
void obs_srv_giro(int que);                     /* 1 empieza, 2 siguiente sector, 0 cancela */
/* el diario, del mas nuevo al mas viejo */
struct obs_linea { struct obs_apunte a; char quien[OBS_ETIQUETA]; uint8_t clase, conocido; int64_t fuera_seg; };   /* fuera_seg: en un "vuelve", cuanto falto (-1 = no se sabe) */
int  obs_srv_diario(struct obs_linea *o, int desde, int max, int solo_conocidos, int *total);
void obs_srv_diario_borra(void);
/* las escenas */
#define OBS_NESC 8
struct obs_ficha_esc { int hay; int64_t utc_seg; uint32_t n, rotatorios, visitas, situados; char nombre[OBS_ETIQUETA]; int parecido; };
int  obs_srv_escenas(struct obs_ficha_esc o[OBS_NESC]);
int  obs_srv_escena_guarda(const char *nombre);   /* su sitio, o -1 si no caben mas */
void obs_srv_escena_borra(int k);
struct obs_dif { uint8_t clase, oc; int dif_db; char quien[OBS_ETIQUETA]; };
int  obs_srv_escena_dif(int k, struct obs_dif *o, int max);
/* SOMA_1067_OBS_LUGARES: el plano guardado de un lugar (para dibujarlo), y ponerlo en el radar */
struct obs_pt { int32_t x_mm, y_mm; uint32_t err_mm; uint8_t oc, tipo; char quien[OBS_ETIQUETA]; };
int  obs_srv_escena_puntos(int k, struct obs_pt *o, int max);
int  obs_srv_escena_usa(int k);                 /* cuantos emisores quedan situados */
/* SOMA_1067_OBS_PREGUNTA: preguntarle a ese emisor Bluetooth quien es (conecta un momento con el). 0 = en marcha */
int  obs_srv_pregunta(int i);
uint32_t obs_srv_preguntas(void);               /* sube cada vez que acaba una */
/* SOMA_1069_OBS_POSICION */
void obs_srv_situarme(int on);                  /* situar el equipo con las anclas (solo escucha) */
/* SOMA_1071_OBS_PLANO: las habitaciones del lugar en que se esta (o las de fuera de todos). pon: k < 0 anade; devuelve su numero o -1 */
int  obs_srv_habs(struct obs_hab *o, int max);
int  obs_srv_hab_pon(int k, const struct obs_hab *h);
int  obs_srv_hab_quita(int k);
/* SOMA_1072_OBS_MOVIMIENTO: vigilar por donde se mueve algo, con el equipo quieto. El mapa (0 si no se vigila) y, para ver las cuentas, cada
 * senal fija: de quien es, donde esta, cuanto tiembla en reposo y ahora (dB2 en 1/256), con cuantas medidas y la evidencia (nats en 1/256) */
struct obs_act_fila { int emisor, situado; int32_t x, y, base_q8, ahora_q8, llr_q8; int gl, nivel, listo; };
/* SOMA_1074_OBS_FOCO: centrar la escucha y las cuentas. tipo: 0 nada, 1 el emisor a, 2 la habitacion a, 3 el piso a, 4 la zona de centro (x, y) y radio r */
void obs_srv_foco(int tipo, int a, int32_t x, int32_t y, int32_t r);
void obs_srv_actividad(int on);
int  obs_srv_act_mapa(struct obs_act_mapa *o);
int  obs_srv_act_enlaces(struct obs_act_fila *o, int max);
/* SOMA_1076_OBS_GRABADORA: grabar lo que se oye (sin nombres ni direcciones: cada emisor es un numero) en OBS_F_GRABA; apuntar en la grabacion
 * y en el informe una nota, y lo de la camara al medir; y la comprobacion del equipo: un minuto de medidas, sola, que acaba en OBS_F_INFORME */
#define OBS_F_GRABA   "/usuario/observatorio_grabacion.txt"
#define OBS_F_INFORME "/usuario/observatorio_informe.txt"
#define OBS_CHK_SEG   60
int  obs_srv_graba(int on);
void obs_srv_nota(const char *t);
void obs_srv_graba_camara(int vuelta, int calidad, const int16_t *perfil, int n, int marca);   /* marca < 0: una imagen; si no, la marca de ese tipo */
void obs_srv_comprueba(void);
uint32_t obs_srv_informe(char *o, uint32_t cap);    /* el ultimo informe, en texto */
void obs_srv_carga_texto(char *o, uint32_t cap);   /* SOMA_1075_OBS_HILOS: lo que gasta el servicio: procesador por segundo, cesiones, el cerrojo, las escrituras */
void obs_srv_pisos(int arriba, int abajo, int alto_mm, int ver);   /* SOMA_1070_OBS_ESFERA: cuantos pisos hay encima y debajo, cuanto mide cada uno y si se dibujan */
void obs_srv_plantas(int on);                   /* considerar tambien la planta de arriba y la de abajo */
int  obs_srv_ancla(int i, int que);             /* 0 no usarlo de ancla, 1 usarlo, 2 cambiar su planta (esta, arriba, abajo). 0 = hecho */
int  obs_srv_sitio_marca(const char *nombre);   /* guarda como se oye todo desde aqui, con ese nombre, en el lugar en que se esta. 0 = hecho */
void obs_srv_sitio_borra(int k);
struct obs_calc_ancla { char quien[OBS_ETIQUETA]; int i; int32_t x, y; int8_t planta; uint8_t oida, movida; int32_t rssi_q8, esp_q8, res_q8, p0_q8, z_q8; uint32_t d_mm; };
struct obs_calculo {                            /* todo lo que entra y sale del calculo de la posicion, para ensenarlo */
    int hay;                                    /* como yo en el resumen */
    int n_anclas, n_oidas; struct obs_calc_ancla a[OBS_POS_ANCLAS];
    int32_t x, y, mx, my; int planta, p_planta[OBS_POS_F]; uint32_t r50, r68, r95, cota_mm; int64_t vxx, vyy, vxy;
    int32_t chi2_q8, rms_q8, sesgo_q8, escala_q8; int gl;
    struct obs_pos_conf conf;
    int32_t gx0, gy0, celda; uint8_t mapa[OBS_POS_G * OBS_POS_G];
    int n_puntos, quieto; struct { int32_t x, y; uint32_t err; } pt[OBS_MAX_PUNTOS];
    int n_sitios, sitio, sitio_mil; int32_t sitio_rms_q8; struct { char nombre[OBS_SITIO_N]; int con_pos, veces; int32_t x, y; } s[OBS_SITIOS];
    int lugar;
};
void obs_srv_calculo(struct obs_calculo *c);
void obs_srv_posicion_texto(char *o, uint32_t cap);   /* lo mismo, en texto (la orden "red observatorio posicion") */
void obs_srv_mapa(int on);                      /* permitir preguntar a un servicio de internet donde esta esto en el mapa */
int  obs_srv_geo(void);                         /* pregunta ahora (manda las redes Wi-Fi que se oyen). 0 = en marcha */
void obs_srv_recorrido_alto(int32_t x_mm, int32_t y_mm, int32_t z_mm);   /* SOMA_1070_OBS_ESFERA: como obs_srv_recorrido(2, x, y), con el equipo a otra altura (en el suelo, en alto) */
void obs_srv_demo_mueve(int32_t x_mm, int32_t y_mm);   /* en la demostracion: el equipo esta ahora ahi (sin decirselo al programa) */
const char *obs_clase_nombre(int oc);
int  obs_clase_de(const char *texto);           /* lo que parece por su nombre ("Movil de Marcos" -> OC_MOVIL) */
const char *obs_empresa(uint16_t fab);          /* empresa Bluetooth, o "" */
#endif
