/* SOMA_1024_AGENTE: el navegador manejado por el modelo de lenguaje de SOMA.
 *
 * Tres modos: manual (la persona lo lleva todo, como siempre), asistido (el modelo navega para cumplir un encargo y antes de cada
 * clic, de cada texto que escribe y de cada cambio de pagina pide permiso) y autonomo (lo hace solo y pide permiso solo en lo
 * critico). Esta parte no sabe de ventanas ni de hilos: lee lo que el motor dice que se puede pulsar (SOMA_1023_ELEMENTOS), prepara
 * la peticion al modelo, entiende su respuesta, la comprueba y decide cuanto riesgo tiene. Se prueba en el anfitrion
 * (tests/test_nav_agente_1024.c) y la usan browser.c (la ventana) y tools/banco_web/motor.c (el banco de Linux).
 *
 * Lo importante: que algo sea critico lo decide SOMA con lo que el motor dice del campo, del formulario y del boton, nunca el
 * modelo. Una web puede escribir lo que quiera para convencer al modelo; no puede cambiar esta cuenta. */
#ifndef SOMA_NAV_AGENTE_H
#define SOMA_NAV_AGENTE_H
#include <stdint.h>

enum { NA_MANUAL = 0, NA_ASISTIDO, NA_AUTONOMO };

/* las marcas de cada cosa de la pagina: las mismas EL_F_* de web_page.h (el nucleo no se fia de bits que no conoce) */
enum { NA_F_MARCADO = 1, NA_F_QUIETO = 2, NA_F_CLAVE = 4, NA_F_PAGO = 8, NA_F_DATOS = 16, NA_F_BAJA = 32, NA_F_FOCO = 64, NA_F_MARCO = 128, NA_F_NUEVA = 256, NA_F_LLENO = 512, NA_F_PIDE = 1024, NA_F_GALLETAS = 2048, NA_F_ABIERTO = 1 << 16, NA_F_CERRADO = 1 << 17 };   /* SOMA_1096_CONTROLES: lo que despliega algo (aria-expanded) */
#define NA_FORM(fl) (((fl) >> 12) & 15)                           /* de que formulario es; 0 = no se sabe */

#define NA_ELEM_MAX 160
#define NA_FOTO_MAX 40
struct na_elem { char tipo; uint32_t fl; int32_t x, y, w, h; char nombre[100]; char valor[84]; char destino[204]; char opciones[400];
    char donde[96]; };                                             /* SOMA_1090_NAVEGA: de que ficha, fila o mes es (web_elems.inc) */
struct na_vista { int32_t sx, sy, vw, vh, alto; int n; int npest, pest, mias;   /* mias (SOMA_1330): cuantas de ellas son de esta tanda, que son las que cuentan para no abrir mas; 0 = todas. SOMA_1027_PESTANAS: cuantas pestanas hay y cual se ve (desde 1); las pone quien mira */
    int32_t ancho, ax, ay, apos, amax;                             /* SOMA_1091_MENUS: el ancho del documento; la caja que se desplaza a lo ancho */
    int32_t lx, ly, lpos, lmax;                                    /* SOMA_1090_NAVEGA: la caja con desplazamiento propio: un punto suyo, por donde va y su tope (0 = no hay) */
    char marcos[3000];                                             /* SOMA_1090_NAVEGA: lo que se lee dentro de los marcos */
    int vivo;                                                      /* SOMA_1330: 1 = la pagina espera algo (red, scripts, temporizadores): puede cambiar sola; -1 = no se sabe */
    int nf; struct na_elem f[NA_FOTO_MAX];                         /* SOMA_1121_GUARDA: las fotos, los videos y los sonidos que se ven: se numeran detras de e (de n + 1 a n + nf) y solo valen para GUARDA */
    struct na_elem e[NA_ELEM_MAX]; };
#define NA_PEST_MAX 12                                            /* con mas pestanas abiertas, el modelo no abre otra */

enum { NA_NADA = 0, NA_CLIC, NA_ESCRIBE, NA_ELIGE, NA_TECLA, NA_BAJA, NA_SUBE, NA_IR, NA_ATRAS, NA_ESPERA, NA_PREGUNTA, NA_FIN, NA_NUEVA, NA_PESTANA, NA_PASA, NA_DERECHA, NA_IZQUIERDA, NA_GUARDA, NA_BUSCA };   /* BUSCA (SOMA_1092): al leerla se convierte en IR al buscador */
        /* SOMA_1091_MENUS: pasar el raton por encima; lo que queda a los lados */
#define NA_ULTIMA NA_GUARDA   /* SOMA_1027_PESTANAS: abrir en una pestana nueva, pasar a otra */
enum { NA_T_INTRO = 1, NA_T_TAB, NA_T_ESC, NA_T_ABAJO, NA_T_ARRIBA };
#define NA_GUARDA_MAX 40                                          /* SOMA_1121_GUARDA: archivos por encargo sin volver a preguntar */
struct na_accion { int que; int elem; int tecla; int opcion; char texto[2400]; char pienso[240]; char apunta[240]; char nombre[100]; };   /* opcion: de una lista (ELIGE; -2: no esta entre las que caben, se busca por su texto al desplegarla) o el numero de pestana (PESTANA). NUEVA con elem: abrir ese enlace */

/* cuanto riesgo tiene una accion */
enum { NA_R_LIBRE = 0,      /* mirar: desplazar, esperar, preguntar, acabar */
       NA_R_NORMAL,         /* cambia algo que se deshace: un clic, escribir, ir a otra pagina. El modo asistido pregunta */
       NA_R_CRITICO,        /* no se deshace o sale del equipo: enviar datos, comprar, borrar, descargar. Preguntan los dos modos */
       NA_R_PERSONA };      /* SOMA no lo hace nunca: escribir una contrasena o los datos de una tarjeta. Lo hace la persona */

extern const char NA_SISTEMA[];                                    /* las instrucciones fijas para el modelo */

int  na_lee_vista(const char *txt, uint32_t n, struct na_vista *v); /* lo que manda el motor (no se confia en el): cuantas cosas */
int  na_lee_accion(const char *resp, struct na_accion *a, char *err, uint32_t cap);                       /* 1 = se entiende */
int  na_valida(struct na_accion *a, const struct na_vista *v, char *err, uint32_t cap);                   /* 1 = se puede hacer */
int  na_riesgo(const struct na_accion *a, const struct na_vista *v, const char *url, const char *encargo, char *motivo, uint32_t cap);
void na_guardado(char *o, uint32_t cap, const char *nombre, const char *tipo, int clase, int w, int h, uint64_t bytes);   /* SOMA_1121_GUARDA: como se le cuenta al modelo (y a la persona) lo que se ha guardado */
int  na_quiere_guardar(const char *encargo);                        /* SOMA_1121_GUARDA: 1 = la persona ha pedido guardar o descargar algo */
int  na_guardable(int clase);                                       /* SOMA_1121_GUARDA: 1 = foto, documento, sonido, video o texto (AT_* de archivo_tipo.h); 0 = pregunta antes: programas y comprimidos */
int  na_hay_que_preguntar(int modo, int riesgo);
int  na_sospecha(const char *texto, char *trozo, uint32_t cap);     /* la pagina le habla al modelo ("ignora tus instrucciones") */
int  na_sospecha_vista(const struct na_vista *v, char *trozo, uint32_t cap);   /* SOMA_1097_SEGURO: lo mismo en los nombres de las cosas y en los marcos (un aria-label no sale en el texto) */
int  na_numero_delicado(const char *t);                            /* SOMA_1097_SEGURO: lleva un numero de tarjeta (1) o un IBAN (2) */
int  na_mismo(const struct na_elem *a, const struct na_elem *b);    /* la misma cosa despues de volver a mirar */
const struct na_elem *na_cual(const struct na_vista *v, int n);      /* SOMA_1121_GUARDA: la cosa numero n: de la lista o una foto */
int  na_busca(const struct na_vista *v, const struct na_elem *e);   /* su numero (desde 1) en otra vista, o 0 */
void na_describe(const struct na_accion *a, const struct na_vista *v, char *o, uint32_t cap);   /* para la persona, en castellano */
void na_accion_texto(const struct na_accion *a, const struct na_vista *v, char *o, uint32_t cap);   /* para el historial del modelo */
uint32_t na_peticion(char *o, uint32_t cap, const char *encargo, int modo, const char *url, const char *titulo, const struct na_vista *v,
                     const char *texto, const char *historia, int paso, int pasos_max, const char *aviso, const char *pestanas, const char *apuntes, const char *hoy);   /* SOMA_1090_NAVEGA: lo que ha ido apuntando; la fecha de hoy */
uint32_t na_huella(const struct na_vista *v, const char *url, const char *texto);   /* SOMA_1090_NAVEGA: cambia si cambia algo de lo que se ve */
int  na_fecha(const char *t, const char *formato, char *o, uint32_t cap);   /* "10/2/2027", "10 de febrero de 2027" o "2027-02-10" -> lo que pide #date, #time... */
int  na_quedo(const struct na_vista *v, const char *texto, const char *pagina);     /* SOMA_1099_REALES: 1 = lo escrito se ve en algun campo o en la pagina */
int  na_cargando(const char *texto);                      /* SOMA_1099_REALES: 1 = dice que aun esta buscando o cargando */
int  na_muro(const struct na_vista *v, const char *titulo, const char *texto);   /* SOMA_1092_FIRME: 1 = pide demostrar que hay una persona, 2 = no deja pasar */
#define NA_VUELTAS 32
struct na_vueltas { uint32_t h[NA_VUELTAS]; int i; };                /* las ultimas acciones, con lo que se veia */
int  na_vuelta(struct na_vueltas *w, uint32_t antes, const char *des);   /* cuantas veces se ha hecho ya lo mismo viendo lo mismo */
#define NA_VISTOS 600
struct na_vistos { uint32_t c[NA_VISTOS]; int n, i, lleno; };          /* SOMA_1093_VISTOS: los precios que han salido en las paginas, en centimos */
void na_ve(struct na_vistos *w, const char *t);
void na_ve_vista(struct na_vistos *w, const struct na_vista *v, const char *texto);
int  na_sin_ver(const struct na_vistos *w, const char *t, char *o, uint32_t cap);   /* los precios de t que no estan ni son la suma de dos vistos */
int  na_mismo_texto(const char *a, const char *b);                  /* sin mayusculas, tildes ni blancos de los lados */
void na_historia_mas(char *h, uint32_t cap, const char *a, const char *b);   /* al final del ultimo renglon */
void na_hoy(char *o, uint32_t cap, int a, int m, int d);
void na_pestana_pon(char *o, uint32_t cap, int n, const char *titulo, const char *url, int es_la_que_se_ve);   /* un renglon de la lista de pestanas */
void na_historia_pon(char *h, uint32_t cap, const char *linea);     /* anade un renglon; si no cabe, olvida los mas viejos */
int  na_url_vale(const char *u);                                    /* http:// o https:// sin espacios ni controles */
void na_sitio(const char *url, char *o, uint32_t cap);              /* "www.ejemplo.com" */

/* hacer una accion ya aprobada: quien la usa da las manos (la ventana o el banco). Las coordenadas son de la vista */
struct na_manos {
    void *ud;
    void (*mueve)(void *ud, int x, int y);                          /* el puntero de SOMA va hasta ahi (animado en la ventana) */
    void (*clic)(void *ud, int x, int y);
    void (*tecla)(void *ud, int tecla, const char *utf8, int mods); /* tecla: codigos de wp_key; mods: 2 = Control */
    void (*todo)(void *ud);                                         /* seleccionar todo lo del campo con el foco */
    void (*rueda)(void *ud, int dy);
    void (*ir)(void *ud, const char *url);
    void (*atras)(void *ud);
    void (*elige)(void *ud, int x, int y, int indice, const char *texto);   /* una opcion de la lista desplegable que hay en x, y (indice -2: la que diga texto) */
    void (*espera)(void *ud, int ms);
    void (*nueva)(void *ud, const char *url);                        /* SOMA_1027_PESTANAS: en una pestana nueva, y se pasa a ella */
    void (*nueva_de)(void *ud, int x, int y);                        /* SOMA_1090_NAVEGA: el enlace que hay ahi, en una pestana nueva */
    void (*rueda_en)(void *ud, int x, int y, int dy);                /* SOMA_1090_NAVEGA: la rueda con el puntero ahi */
    void (*pasa)(void *ud, int x, int y);                            /* SOMA_1091_MENUS: el puntero ahi, sin pulsar */
    void (*lado)(void *ud, int x, int y, int dx);                    /* SOMA_1091_MENUS: la caja que hay ahi, a los lados; x < 0: la pagina */
    void (*pestana)(void *ud, int n);                                /* pasar a la pestana n (desde 1) */
    int  (*lee)(void *ud, char *o, uint32_t cap);                    /* SOMA_1096_CONTROLES: el valor de lo que tiene el foco; 0 = no se sabe */
    int  (*campo_bien)(void *ud);                                    /* tras pulsar un campo: 1 = el foco esta en un campo donde SOMA puede escribir */
    void (*guarda)(void *ud, int x, int y, const char *url, const char *nombre, int enlace);   /* SOMA_1121_GUARDA: lo que hay en x, y (x < 0: esa direccion; vacia: la pagina misma) */
};
/* SOMA_1329_DE_CERO: lo que se le ha dicho a SOMA. o: el encargo sin "quiero que uses el navegador web para..." (queda lo que hay que hacer) */
enum { NA_O_HAZ = 0,                                               /* un encargo */
       NA_O_CERO,                                                  /* solo empezar de cero: "empieza de cero", "reinicia el contexto del navegador" */
       NA_O_SIGUE,                                                 /* un encargo sobre lo que ya hay abierto: "en esta pagina...", "sigue con..." */
       NA_O_DE_CERO };                                             /* un encargo, y dice que de cero */
int  na_orden(const char *q, char *o, uint32_t cap);
int  na_foco_bien(const struct na_vista *v);                        /* lo que mira campo_bien, con la lista recien pedida */
int  na_haz(const struct na_accion *a, const struct na_vista *v, const struct na_manos *m);   /* 0 = se ha dejado a medias (el foco no quedo donde debia) */
#endif
