/* SOMA_382_MANDOS: mandos de juego USB. Puro (sin hardware ni memoria dinamica): lo usa el controlador xHCI, que le pasa el
 * descriptor HID y los informes de cada mando, y la aplicacion Consolas, que lee lo que el jugador pulsa y deja cambiar los botones.
 *  - Mandos HID (los "genericos", DualShock 4, DualSense, 8BitDo en modo DInput, clones de SNES...): se lee su descriptor de
 *    informe y se sacan los botones, los ejes y la cruceta (hat), con o sin identificador de informe.
 *  - Mandos Xbox 360 y Xbox One/Series (XInput y GIP, que no son HID): formato fijo.
 * Todo acaba en un estado comun (hasta 32 botones, 8 ejes de -32768 a 32767 y la cruceta) y un perfil por modelo (VID:PID)
 * dice que control hace cada funcion (arriba, botones de la cara, gatillos, Start, Select...). */
#ifndef SOMA_MANDOS_H
#define SOMA_MANDOS_H
#include <stdint.h>

#define MANDOS_MAX 4                    /* conectados a la vez */
#define MANDOS_PERFILES 16              /* modelos recordados */
#define MANDOS_CAMPOS 64

enum { MT_NINGUNO, MT_HID, MT_XBOX360, MT_XBOXONE };

/* un control fisico, en 16 bits: 0 = ninguno */
#define MC_BOTON(n)      ((uint16_t)(0x0100 | (n)))                      /* n = 1..32 */
#define MC_EJE(e, pos)   ((uint16_t)(0x0200 | ((e) << 1) | ((pos) ? 1 : 0)))   /* e = 0..7 (X Y Z Rx Ry Rz deslizador rueda) */
#define MC_HAT(d)        ((uint16_t)(0x0300 | (d)))                      /* 0 arriba 1 derecha 2 abajo 3 izquierda */

/* lo que hace cada control en las consolas */
enum { MF_ARRIBA, MF_ABAJO, MF_IZQ, MF_DCHA, MF_SUR, MF_ESTE, MF_OESTE, MF_NORTE, MF_L, MF_R, MF_START, MF_SELECT, MF_PAUSA, MF_N };

struct mando_campo { uint16_t bit, tam; int32_t lmin, lmax; uint8_t tipo, indice, id, con_signo; };   /* tipo 1 boton, 2 eje, 3 hat */
struct mando_disp {                     /* como leer los informes de un mando HID */
    struct mando_campo c[MANDOS_CAMPOS]; int n;
    int con_id;                         /* los informes llevan un byte de identificador delante */
    int botones, ejes, hat;             /* cuantos hay (ejes: mascara de los ejes presentes) */
};
struct mando_estado { uint32_t botones; int16_t ejes[8]; int8_t hat; };   /* hat: -1 suelta, 0..7 (0 arriba, en sentido horario) */

struct mando_perfil { uint16_t vid, pid; uint16_t c[MF_N][2]; };   /* dos controles por funcion (el segundo, alternativo) */

struct mando {
    int usado, tipo, dueno; uint16_t vid, pid; char nombre[48];
    struct mando_disp d;
    struct mando_estado e, reposo;      /* reposo: el primer informe (los gatillos descansan en -32768, los sticks en 0) */
    int con_reposo; uint32_t informes;
};

/* el descriptor de informe dice que es un mando (coleccion de aplicacion Joystick o Game Pad) */
int  mandos_es_mando(const uint8_t *desc, uint32_t n);
/* 0 si lo entiende (y hay al menos un boton o un eje) */
int  mandos_parsea(const uint8_t *desc, uint32_t n, struct mando_disp *d);
void mandos_decodifica(const struct mando_disp *d, const uint8_t *rep, uint32_t len, struct mando_estado *e);   /* solo cambia lo que trae ese informe */
int  mandos_xbox360(const uint8_t *rep, uint32_t len, struct mando_estado *e);   /* 1 si era un informe de controles */
int  mandos_xboxone(const uint8_t *rep, uint32_t len, struct mando_estado *e);

/* los conectados (los registra el controlador USB; dueno distingue los dos controladores de la Raspberry Pi 5) */
int  mandos_conecta(int dueno, int tipo, uint16_t vid, uint16_t pid, const char *nombre, const uint8_t *desc, uint32_t n);   /* ranura o -1 */
void mandos_desconecta_dueno(int dueno);
void mandos_informe(int ranura, const uint8_t *rep, uint32_t len);
const struct mando *mandos_get(int ranura);   /* 0 si esa ranura esta libre */
int  mandos_cuantos(void);
uint32_t mandos_cambios(void);                /* sube con cada conexion, desconexion o perfil cambiado */

/* controles y funciones */
int  mandos_activo(const struct mando *m, uint16_t c);                       /* el control esta pulsado (los ejes, respecto a su reposo) */
uint32_t mandos_funciones(const struct mando *m, const struct mando_perfil *p);   /* mascara de MF_* */
uint16_t mandos_captura(const struct mando *m, uint32_t base[2]);            /* el primer control que se pulse y no estaba en base (0 si ninguno) */
void mandos_base(const struct mando *m, uint32_t base[2]);                   /* foto de lo pulsado ahora */
const char *mandos_nombre_control(uint16_t c, int tipo, uint16_t vid, char *b, int cap);
const char *mandos_nombre_tipo(int tipo);

/* perfiles */
void mandos_perfil_defecto(int tipo, uint16_t vid, uint16_t pid, int tiene_hat, struct mando_perfil *p);
struct mando_perfil *mandos_perfil(int ranura);           /* el del modelo de ese mando (lo crea con los de fabrica) */
void mandos_perfil_restablece(int ranura);
void mandos_perfil_pon(int ranura, int f, int alt, uint16_t c);   /* y sube mandos_cambios() */
int  mandos_perfiles_texto(char *b, int cap);             /* para guardarlos: bytes escritos */
int  mandos_perfiles_lee(const char *t, int n);           /* cuantos ha leido */

/* jugadores: el primer mando conectado es el jugador 1 y el segundo el 2 (o al reves, si se intercambian) */
void mandos_intercambia(void);
int  mandos_intercambiados(void);
int  mandos_jugador(int j);                               /* ranura o -1 */
int  mandos_jugador_de(int ranura);                       /* 0, 1 o -1 (sin jugador) */
/* la luz de los mandos de PlayStation: el informe de salida que la pone segun el jugador (0 si ese mando no lleva luz) */
int  mandos_informe_luz(uint16_t vid, uint16_t pid, int jugador, uint8_t *out, int cap);
uint32_t mandos_funciones_jugador(int j);                 /* lo que pulsa el jugador j (0 o 1) */
void mandos_reinicia(void);                               /* para las pruebas */
#endif
