#ifndef SOMA_OBS_SRV_H
#define SOMA_OBS_SRV_H
/* SOMA_1065_OBS_APP: el servicio del Observatorio. Un hilo pasa lo que oyen las radios (obs_radio.h, bt.h) al nucleo de calculo
 * (obs_nucleo.h), reconoce a los emisores con nombre, lleva el diario y las escenas, y da a la ventana copias de todo.
 *
 * Todo se queda en el equipo, en /etc/secreto/observatorio/ (los agentes de SOMA no lo leen y no se exporta). */
#include "obs_nucleo.h"
#include "obs_meta.h"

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
    int rec, rec_n, rec_pct, rec_listo, rec_vale; struct { int32_t x, y; } rec_p[OBS_MAX_PUNTOS]; uint32_t n_situados;
    int lugar_cambios, plano_de;                /* SOMA_1067_OBS_LUGARES: lo que se sale de lo normal alli; de que lugar es el plano puesto (-1 = de ninguno) */
    uint32_t q_fin; int q_ok; const char *q_porque;   /* SOMA_1067_OBS_PREGUNTA: sube al acabar una pregunta; como fue */
    int lugar, lugar_pct;                       /* la escena guardada a la que mas se parece esto ahora (-1 = ninguna lo bastante) */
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
const char *obs_clase_nombre(int oc);
int  obs_clase_de(const char *texto);           /* lo que parece por su nombre ("Movil de Marcos" -> OC_MOVIL) */
const char *obs_empresa(uint16_t fab);          /* empresa Bluetooth, o "" */
#endif
