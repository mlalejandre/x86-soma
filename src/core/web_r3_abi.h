/* SOMA_202: ABI del NAVEGADOR AISLADO (nucleo <-> motor web en ring 3, src/user/websvc.c).
 *
 * El motor entero (HTML, CSS, JavaScript, maquetacion, pintado, fuentes, decodificadores de imagen, cliente HTTP y TLS) corre en
 * un proceso de ring 3 con su propio espacio de direcciones. No tiene archivos, ni pantalla, ni mas llamadas al sistema que la red
 * (como capacidad), el reloj y las tres de este canal. Un fallo de memoria del motor ya no es un fallo del nucleo: como mucho se
 * cae ese proceso, y el nucleo lo vuelve a lanzar.
 *
 * Toda la comunicacion va por memoria que POSEE EL NUCLEO (regiones prestadas al proceso) y nunca por punteros del proceso:
 *   W3_IN_VA    (solo lectura para el proceso): la orden en curso (struct w3_cmd + datos) y, mas arriba, el archivo pedido.
 *   W3_OUT_VA   (lectura/escritura): el estado de la pagina (struct w3_state) y la zona de respuestas.
 *   W3_SURF_VA  (lectura/escritura, bajo demanda): los pixeles del ultimo fotograma pintado.
 *   W3_HEAP_VA  (lectura/escritura, bajo demanda): el monton del motor.
 * El nucleo lee esas regiones por sus marcos fisicos, valida cada tamano y termina a la fuerza cada cadena: nada de lo que
 * escribe el proceso se cree sin comprobar. */
#ifndef SOMA_WEB_R3_ABI_H
#define SOMA_WEB_R3_ABI_H
#include <stdint.h>
#include "sbx_abi.h"

#define W3_IN_VA      SBX_IN_VA
#define W3_OUT_VA     SBX_OUT_VA
#define W3_HEAP_VA    SBX_HEAP_VA
#define W3_SURF_VA    0x8100000000ULL            /* USER_BASE + 4 GiB (SOMA_851_MEMORIA_GRANDE: antes + 1 GiB, que limitaba el monton a 768 MiB) */
/* SOMA_341_NAVEGADOR_MEMORIA: el monton del navegador era el de cualquier servicio aislado (192 MiB) y el motor lo tomaba por toda
 * la memoria del equipo: 24 MiB para imagenes y "sin memoria para mas imagenes" en los periodicos aunque QEMU tuviera 4 GiB.
 * Ahora el nucleo le da la mitad de la memoria libre al arrancarlo, entre 192 MiB y 768 MiB (lo que cabe hasta W3_SURF_VA), y se
 * lo dice en W3C_INIT a[4] (MiB). El monton es bajo demanda: solo ocupa lo que se toca. */
/* SOMA_851_MEMORIA_GRANDE: hasta 3 GiB (antes 768 MiB aunque el equipo tuviera 16 GiB: YouTube, con un modulo de 9,5 MiB, no cabia).
 * Sigue siendo la mitad de lo libre al arrancar; con poca memoria nada cambia. */
#define W3_HEAP_MAX   (3072u << 20)
#define W3_HEAP_MIN   (192u << 20)
static inline uint32_t w3_heap_bytes(uint64_t free_bytes)
{
    uint64_t h = free_bytes / 2;
    if (h < W3_HEAP_MIN) h = W3_HEAP_MIN;
    if (h > W3_HEAP_MAX) h = W3_HEAP_MAX;
    return (uint32_t)(h & ~((uint64_t)(1u << 20) - 1u));             /* MiB enteros */
}
#define W3_MAX_W      3840
#define W3_MAX_H      2160
#define W3_SURF_MAX   ((uint64_t)W3_MAX_W * W3_MAX_H * 4u)
#define W3_CMD_DATA_MAX (256u * 1024u)           /* datos de una orden (URL, texto, historial) */
#define W3_FILE_OFF   (1u << 20)                 /* el archivo pedido con SYS_WEB_FS se deja en W3_IN_VA + W3_FILE_OFF */
#define W3_FILE_MAX   (15u << 20)
#define W3_IN_MAX     (W3_FILE_OFF + W3_FILE_MAX)
#define W3_OUT_PAGES  64u                        /* 256 KiB: estado + respuestas */
#define W3_REPLY_MAX  (160u * 1024u)
#define W3_MAGIC      0x33523357u                /* "W3R3" */
/* SOMA_203 */
#define W3_FRAME_MAX_H (W3_MAX_H * 2)            /* un fotograma puede llevar margen por arriba y por abajo de la vista */
#define W3_BLOB_MAX   (32u << 20)                /* pixeles de una imagen pedida por el usuario (Guardar/Copiar imagen) */
#define W3_SAVE_MAX   (5u << 20)                 /* cookies + almacenamiento web que el nucleo guarda por si el proceso se cae */
#define W3_SAVE_MAGIC 0x56533357u                /* "W3SV" */

/* Llamadas al sistema del canal (solo el proceso del navegador las tiene en su filtro) */
#define SYS_WEB_WAIT  27   /* wait(ms) -> 1 hay una orden nueva en W3_IN_VA | 0 se acabo la espera | 2 piden parar la carga (sin consumir nada) */
#define SYS_WEB_POST  28   /* post(que, a, b): W3P_STATE estado actualizado | W3P_FRAME fotograma listo (a = ancho, b = alto) */
#define SYS_WEB_FS    29   /* fs(0): lee el archivo cuya ruta esta en w3_state.fs_path -> longitud (datos en W3_IN_VA + W3_FILE_OFF) | <0
                            * fs(1) (SOMA_203): devuelve igual la ultima copia de cookies y almacenamiento entregada con W3P_SAVE */
#define USER_SYS_WEB_MASK ((1u << SYS_WEB_WAIT) | (1u << SYS_WEB_POST) | (1u << SYS_WEB_FS))
enum { W3P_MEDIO = 3 /* SOMA_1032_VIDEO: que = 3 | gen << 8; a = direccion en el monton, b = octetos (0: se acabo) -> cuantos han cabido */ };
enum { W3P_PAGINAS = 4 /* SOMA_1343_A_LA_VEZ: que = 4 | solo_borrar << 8; a = direccion en el monton (de pagina), b = cuantas paginas -> cuantas se han escrito desde la ultima vez;
                        * cuales, un bit cada una, en W3_IN_VA + W3_FILE_OFF */ };
enum { W3P_DEVUELVE = 5 /* SOMA_1345_DEVUELVE: a = direccion en el monton de una lista de parejas de uint32 (pagina del monton, cuantas), b = cuantas parejas: esas paginas no guardan nada y se devuelven
                         * al sistema (si se vuelven a usar, vendran a cero) -> cuantas */ };
#define W3_DEVUELVE_N 1024u
enum { W3P_STATE = 0, W3P_FRAME = 1, W3P_SAVE = 2 /* SOMA_203: a = direccion en el monton, b = longitud */ };
#define W3F_FIXED 1u         /* frame_flags: la pagina tiene elementos fijos o pegajosos: el fotograma no se puede mostrar corrido */
/* SOMA_525_CAPAS: el fotograma va en dos capas: el fondo (frame_h filas, sin fijos ni pegajosos), que se muestra corrido, y detras,
 * en la misma superficie, la capa de los fijos y los pegajosos ya pegados (frame_ovh filas, en coordenadas de la vista), de la que se
 * ponen sin correr los rectangulos fix[]. SOMA_1305_SCROLL: esa capa lleva su transparencia y nada mas que ellos; antes era la vista entera */
#define W3F_CAPAS 2u
#define W3_NFIX   16

/* SOMA_849_RED_ACTUAL: la IP se mandaba solo al arrancar el proceso: si el navegador se abria antes de que la WiFi tuviera
 * direccion (o se cambiaba de red), las paginas https seguian intentando la pasarela de QEMU en un equipo real. */
#define W3_NET_MARCA 0x4E455431
enum {                     /* ordenes nucleo -> motor (w3_cmd.op) */
    W3C_INIT = 1,          /* a = {vw, vh, verificar_tls, ip, monton_MiB, zona + 10, minutos si es manual}; u64 = hora Unix (0 = desconocida); seed = 32 bytes al azar */
    W3C_NAVIGATE,          /* a = {flags WPN_*}; datos = URL. SOMA_849_RED_ACTUAL: a[6] = IP actual si a[7] == W3_NET_MARCA (tambien en W3C_HISTORY); SOMA_961: a[4] = zona + 10, a[5] = minutos si es manual, u64 = hora Unix */
    W3C_HISTORY,           /* a = {delta} */
    W3C_VIEWPORT,          /* a = {vw, vh} */
    W3C_SCROLL,            /* a = {sx, sy} posicion absoluta */
    W3C_MOVE,              /* a = {x, y} en coordenadas de documento */
    W3C_CLICK,             /* a = {x, y, boton, mods, doble (o clics seguidos), fase}; fase (SOMA_970): 0 el clic entero, 1 pulsar, 2 soltar, 4 salir de la vista, 5 menu -> respuesta: {la pagina pone el suyo} */
    W3C_KEY,               /* a = {tecla, mods}; datos = UTF-8 */
    W3C_SELECT,            /* a = {indice} elige en el <select> desplegado; -1 = cerrar */
    W3C_EVAL,              /* datos = codigo JS */
    W3C_FIND,              /* datos = texto */
    W3C_ALERT_ACK,
    W3C_INNER_SCROLL,      /* a = {x, y, dy, dx, mods} rueda sobre una caja con desplazamiento propio */
    W3C_GET_TEXT,          /* datos = id del elemento -> respuesta: su texto */
    W3C_SET_TEXT,          /* datos = id \0 texto */
    W3C_GET_HIST,          /* respuesta: struct wp_hist[WP_HIST] */
    W3C_SET_HIST,          /* a = {hn, hpos}; datos = struct wp_hist[WP_HIST] */
    W3C_HIT,               /* a = {x, y} -> respuesta: href \0 src de imagen \0 (menu contextual) */
    W3C_GET_IMG,           /* SOMA_203: a = {1 = con pixels}; datos = src -> respuesta: struct w3_img_reply (+ pixels via blob_va/blob_len) */
    W3C_CRASH,             /* solo pruebas (`panic web`): a = {0 puntero nulo | 1 instruccion no valida | 2 bucle sin fin | 3 agotar la memoria} */
    W3C_ZOOM,              /* SOMA_532_ZOOM: a = {porcentaje 30..300}: las unidades absolutas del CSS y las imagenes, como el zoom de Chrome.
                            * SOMA_1334_PINZA: a = {zoom (0 = el que hay), pinza 100..500 (0 = la que hay), x, y, modo}: modo 0, el punto (x, y) de la ventana no se mueve; 1, (x, y) es el desplazamiento.
                            * SOMA_1337_ANCLA: modo 3: no cambia nada: apunta lo que hay bajo (x, y) (a[5]: la serie de esa pinza); 4: lo apuntado queda en (x, y) */
    W3C_SEL,               /* SOMA_818_SELECCION: a = {WSEL_*, x, y} (coordenadas de documento) */
    W3C_SEL_TEXT,          /* SOMA_818_SELECCION: respuesta: el texto seleccionado (UTF-8, sin 0 final) */
    W3C_SET_FILES,
    W3C_BUSCA,             /* SOMA_830_BUSCAR: a = {dir}; datos = lo buscado ("" = borrar) -> respuesta: {total, actual} */
    W3C_TEXTO,             /* SOMA_828_IA: a = {lectura, y0, y1} (SOMA_1024: con y1 > y0, solo ese tramo): respuesta: el texto visible de la pagina (lectura, SOMA_829: solo el articulo) */
    W3C_CONSOLA,           /* SOMA_827_CONSOLA: a = {desde} -> respuesta: uint32 hasta + lineas "nivel\ttexto\n" */
    W3C_EVAL_RES,          /* SOMA_827_CONSOLA: datos = codigo JS -> respuesta: el resultado como texto */
    W3C_IMPRIME,           /* SOMA_826_PDF: a = {ancho, alto, i}: el trozo i de la pagina maquetada a ese ancho (pixeles en blob); i < 0: deshace */
    W3C_AUTOLLENA,         /* SOMA_824_CLAVES: datos = usuario \0 contrasena: rellena el formulario de entrada de la pagina */         /* SOMA_823_SUBIR: datos = rutas elegidas, separadas por "\n" (vacio = cancelado) -> respuesta a[0] cuantas */
    W3C_PESTANA,           /* SOMA_984_PESTANAS: a = {que, id}: 1 ver la pestana id (se crea si no esta) -> {estaba viva}; 2 cerrarla; 3 -> struct w3_pest[] de todas; 4 olvidar todas menos la que se ve; 5 (SOMA_1332) a[2] = flags, datos = direccion: cargarla por detras. La respuesta de 1 es 2 si se ha cargado asi */
    W3C_BAJA,              /* SOMA_1012: respuesta: uint32 n; los n bytes de lo que hay que guardar, via blob_va */
    W3C_PRIVADO,           /* SOMA_831_PRIVADO: a = {on}: entra o sale del modo privado -> respuesta: {modo} */
    W3C_MEDIO,             /* SOMA_1032_VIDEO: a = {gen, VPS_*, pos ms, dur ms, banderas (1 en pausa, 2 esperando datos, 4 con sonido), ancho, alto, orden (0; 1 seguir o parar; 2 saltar a a[2])}; datos = el error */
    W3C_ELEMS,             /* SOMA_1023_ELEMENTOS: respuesta: lo que se puede pulsar de lo que se ve, como texto (web_elems.inc) */
    W3C_GUARDA,            /* SOMA_1121_GUARDA: a = {x, y, perm}; datos = direccion \0 nombre: empieza a guardar lo que hay ahi (wp_guarda) */
    W3C_GUARDA_VA,         /* SOMA_1121_GUARDA: respuesta: como va: un octeto ('0' + wp_guarda_va) y lo que dice */
    W3C_MEDIDAS,           /* SOMA_1326_MEMORIA_JS: a = {modo}: 0 -> respuesta: que ha parado la pagina y en que se va la memoria, como texto (wp_medidas), y vuelta a empezar; 1 y 2: el JavaScript de las paginas que se abran, por el arbol o por instrucciones */
};

struct w3_cmd {            /* al principio de W3_IN_VA; los datos van en W3_IN_VA + 256 */
    uint32_t magic, seq, op, len;
    int32_t  a[8];
    uint64_t u64;
    uint8_t  seed[32];
    uint8_t  pad[256 - 88];
};
_Static_assert(sizeof(struct w3_cmd) == 256, "w3_cmd");
_Static_assert(W3_HEAP_VA + W3_HEAP_MAX <= W3_SURF_VA, "el monton del navegador no puede pisar su superficie");

#define W3_DD_MAX 96
/* SOMA_1032_VIDEO: como tiene que estar el reproductor (struct wp_medio_st). gen cambia con cada cosa que se pone en marcha; tipo: 0 parado, 1 url, 2 lo que
 * llega por W3P_MEDIO. En la pagina, su sitio se pinta de W3_HUECO: ahi, y solo ahi, va la imagen, y lo que la pagina ponga encima se ve encima */
struct w3_medio { uint32_t gen, salto; int32_t tipo, pausa, vol, salto_ms, gesto, mandos, ajuste, dur_ms, x, y, w, h; uint32_t elem; };      /* elem: SOMA_1118_SALTOS: cambia con el <video>, no con cada salto */
#define W3_HUECO 0x5A000001u
struct w3_state {          /* al principio de W3_OUT_VA */
    uint32_t magic;
    uint32_t seq_done;                 /* ultima orden terminada */
    uint32_t frame_seq;                /* fotogramas publicados */
    int32_t  frame_w, frame_h, frame_sx, frame_sy;
    uint32_t frame_flags, paint_ms;    /* SOMA_203: W3F_*; lo que tardo en pintarse el ultimo fotograma */
    int32_t  phase, status_kind, progress;
    int32_t  vw, vh, sx, sy, doc_h;
    int32_t  hn, hpos, can_back, can_fwd;
    int32_t  cursor;                   /* WPK_* bajo el ultimo W3C_MOVE */
    int32_t  focus_text;               /* hay un campo de texto con el foco */
    int32_t  alert_pending;
    int32_t  scroll_req;               /* SOMA_203: suma acumulada de los desplazamientos pedidos por el motor */
    int32_t  dd_open, dd_x, dd_y, dd_w, dd_h, dd_count, dd_cur;
    int32_t  img_ok, img_fail, nimg;
    int32_t  reply_status;             /* de la ultima orden con respuesta */
    uint32_t reply_len;
    uint32_t log_level;                /* aviso para el nucleo (wp_log): 0 = ninguno */
    uint32_t heap_used;
    int32_t  inner_scroll;             /* SOMA_203: 1: la pagina tiene cajas con desplazamiento propio (la rueda se decide en el motor); SOMA_1304: 2: un script escucha la rueda */
    uint32_t blob_len; uint64_t blob_va; /* SOMA_203: datos grandes de la ultima respuesta, dentro del monton del proceso */
    int32_t  sel_on; uint32_t copia_seq;   /* SOMA_969: sube cuando la pagina quiere copiar algo (W3C_SEL_TEXT con a[0] = 1 lo da) */          /* SOMA_818_SELECCION: hay texto seleccionado */
    uint32_t baja_seq, baja_n; char baja_url[2048], baja_nom[160];   /* SOMA_1012: la pagina tiene algo que guardar en Descargas (baja_n = 0: solo la direccion) */
    uint32_t pide_seq; int32_t pide_multi; char pide_acepta[96];   /* SOMA_823_SUBIR: un <input type=file> pide archivo (sube con cada clic) */
    uint32_t pest_seq, pest_id;        /* SOMA_984: sube si hay que mirar la lista de pestanas; la que se ve */
    uint32_t cl_seq, raton_no;   /* SOMA_970: la pagina se ha quedado con el raton: arrastrar no selecciona ni desplaza */
    char cl_origen[128], cl_usuario[128], cl_clave[128];   /* SOMA_824_CLAVES: contrasena enviada (sube con cada una) */
    int32_t  media_x, media_y, media_w, media_h;   /* SOMA_832_VIDEO_EN_PAGINA: el <video> del clic (coordenadas del documento) */
    struct w3_medio medio; char medio_url[2048];   /* SOMA_1032_VIDEO */
    char     url[4096];
    char     title[160];
    char     status[112];
    char     hover_href[2048];
    char     alert_msg[200];
    char     log_msg[200];
    char     fs_path[512];             /* ruta pedida con SYS_WEB_FS */
    char     dd_opt[W3_DD_MAX][64];    /* textos del <select> desplegado */
    int32_t  completa;                 /* SOMA_1037: la pagina tiene algo a pantalla completa (W3C_MEDIO con orden 9 lo quita) */
    uint32_t media_seq;                /* SOMA_350_NAVEGADOR_VIDEO: sube con cada clic en un <video> (0 = ninguno) */
    char     media_url[1024];          /* su MP4 (http/https) */
    int32_t  frame_base, frame_cap;    /* SOMA_1033_COMPOSITOR: la superficie es un anillo de frame_cap filas (web_anillo.h); [frame_sy, frame_sy + frame_h) es lo que vale */
    int32_t  frame_y0, frame_y1, frame_nuevo;   /* las filas recien pintadas; 1 = todo es nuevo: no se mezcla con lo de antes; 2 = esas filas y la capa de los fijos (SOMA_1305) */
    int32_t  frame_ovh, nfix;          /* SOMA_525_CAPAS: filas de la capa de los fijos detras del fondo; rectangulos validos (puede no haber ninguno) */
    int32_t  fix_symin, fix_symax;     /* desplazamientos para los que las capas valen (los pegajosos siguen como estan) */
    int32_t  fix[W3_NFIX][4];          /* x, y, ancho, alto en la vista */
    uint32_t fix_alfa;                 /* SOMA_1305_SCROLL: un bit por cada uno que hay que mezclar con lo de debajo (ARGB ya multiplicado); los demas tapan */
    uint32_t frame_anc; int32_t frame_anc_x, frame_anc_y;   /* SOMA_1337_ANCLA: en el ultimo fotograma, donde esta en la pagina lo apuntado con W3C_ZOOM modo 3, y la serie (0 = nada) */
    int32_t  pinza, frame_pinza, doc_w; /* SOMA_1334_PINZA: la ampliacion con dos dedos (100..500 %) con la que estan sx, sy, doc_h y doc_w, y la del ultimo fotograma */
    uint8_t  reply[W3_REPLY_MAX];
};
struct w3_pest { uint32_t id; int32_t quiere; char titulo[64], url[2048]; };   /* SOMA_984: quiere: 1 es nueva, 2 quiere verse, 4 cerrarse */
struct w3_img_reply { int32_t ok, w, h, pad; char abs[2048]; };          /* SOMA_203 */
_Static_assert(sizeof(struct w3_state) <= W3_OUT_PAGES * 4096u, "w3_state no cabe en la region de salida");
#endif
