#ifndef SOMA_GUI_H
#define SOMA_GUI_H

#include <stdint.h>

int  cmd_vsoma(const char *args, char *out_buf, uint32_t max_out);
void gui_open_browser(const char *url);
int  gui_hz_peticion(int tipo, char *out, uint32_t max);   /* SOMA_470_HZ_IDENT: 1 lista de ventanas, 2 prueba de todas las aplicaciones */
int  gui_hz_peticion_arg(int tipo, const char *arg, char *out, uint32_t max);   /* SOMA_473_HZ_VENTANAS: 3 = accion sobre una ventana */
int  gui_barra_arriba(void);                 /* SOMA_489_HZ_UNICO: 1 = la barra de Horizonte arriba (por defecto), 0 = abajo */
void gui_barra_pon(int arriba);              /* lo aplica el escritorio y lo guarda (/etc/escritorio.conf, linea BARRA) */
void gui_horizonte_abierto(void);            /* SOMA_474_HZ_ABIERTO: abre «Todo lo abierto» */
void gui_horizonte_ayuda(void);              /* SOMA_475_HZ_TECLAS: abre la ayuda de Horizonte */
void gui_open_file_manager(const char *folder);
void gui_open_memview(void);
void gui_open_layout(void);
void gui_open_settings(void);
void gui_estado_cambia(void);                /* SOMA_615_BATERIA: la bateria o el cargador cambiaron: releer y repintar la barra */
void gui_despierta(void);                     /* SOMA_560_ESCRITORIO_ESPERA: algo nuevo para el escritorio (deja de esperar) */
void gui_open_web(void);
void gui_open_pdf(const char *path);        /* PARCHE 088 */
void gui_open_sysmon(void);                  /* PARCHE 089 */
void gui_open_recorder(void);                /* SOMA_177_T480S */
void gui_open_capture(void);                /* SOMA_179_T480S */
void gui_open_camera(void);                  /* SOMA_178_T480S */
const char *gui_app_title(int app);
int  gui_app_list(int *apps, int max);
int  gui_close_app(int app);
extern const int gui_app_sysmon;
extern const int gui_app_agenda;                /* SOMA_272_AGENDA */
void gui_open_agenda(void);                     /* SOMA_272_AGENDA */
extern const int gui_app_correo;                /* SOMA_295_CORREO */
void gui_open_correo(void);                     /* SOMA_295_CORREO */
void gui_open_contactos(void);                  /* SOMA_357_CONTACTOS */
void gui_open_ssh(const char *equipo);          /* SOMA_370_SSH: la aplicacion SSH (y conectar con ese equipo) */
void gui_open_vpn(void);                        /* SOMA_371_VPN: la aplicacion VPN */
void gui_open_megadrive(const char *rom);       /* SOMA_372_MEGADRIVE: la consola (y jugar esa ROM) */
void gui_open_descargas(void);                   /* SOMA_733_GESTOR_DESCARGAS: el Gestor de descargas */
void gui_open_modelado(const char *ruta);       /* SOMA_813_MODELADO_3D: Modelado 3D (y ese archivo .s3d, .obj o .stl) */
void gui_open_somapc(void);   /* SOMA_1203_PC_VENTANA: SOMA PC */
void gui_open_somamac(void);   /* SOMA_1224_MAC_VENTANA: SOMA MAC */
void gui_open_observatorio(void);   /* SOMA_1065_OBS_APP: el Observatorio */
void gui_open_calculadora(const char *expr);    /* SOMA_373_MATEMATICO: la calculadora (y calcular esa expresion) */
void gui_open_problema(const char *enunciado);  /* SOMA_464_PROBLEMAS: la calculadora en modo Problemas con ese enunciado */
void gui_open_minero(void);                     /* SOMA_415_MINERO: El Minero */
void gui_open_vpn_importa(const char *ruta, const char *nombre);   /* SOMA_371_VPN: con ese .conf listo para guardar */
void gui_open_documento(const char *ruta);      /* SOMA_368_DOCUMENTOS: el procesador de textos (ruta 0 = el documento actual) */
void gui_open_red(void);                        /* SOMA_437_RED: el mapa de la red local */
void gui_open_wiki(const char *titulo);         /* SOMA_438_WIKIPEDIA: la Wikipedia (y ese articulo) */
void gui_open_montaje(void);                    /* SOMA_624_MONTAJE_APP: el editor de video */
void gui_open_presenta(void);                   /* SOMA_633_PRES_VENTANA: Presentaciones */
void gui_open_partitura(const char *ruta);      /* SOMA_451_PARTITURAS: el editor de partituras (y ese archivo .spt, .mid o .musicxml) */
void gui_open_neoest(const char *proyecto);    /* SOMA_1411_NEOGEO_ESTUDIO: Crear juegos (y ese proyecto, si se dice) */
void gui_open_hoja(const char *ruta);           /* SOMA_359_HOJA_VENTANA: la ventana de la hoja (ruta 0 = el libro actual) */
extern const int gui_app_contactos;             /* SOMA_357_CONTACTOS */
/* PARCHE 091: el agente corre en su hilo; para tocar la pantalla pide turno (0 = no hacia falta) */
int  gui_enter(void);
void gui_leave(int tok);
int  gui_turn_begin(void);                  /* SOMA_248_DOC: turno de pantalla desde cualquier hilo (0/1/2) */
void gui_turn_end(int tok);
int  gui_agent_busy(void);                   /* PARCHE 085 */
int  gui_agent_submit(const char *mission);  /* SOMA_248_DOC: mision al agente (como escrita en el orbe); 0 enviada, -1 ocupado */
void gui_open_layout_file(const char *path);   /* PARCHE 084: abre un .tex en el maquetador */
void gui_open_notepad(const char *path);
void gui_open_paint(const char *path);
void gui_open_imgview(const char *path);   /* SOMA_PARCHE_ARCHIVOS */
void gui_open_terminal(int debug);         /* SOMA_PARCHE_024_TERM: abre la ventana del terminal (debug = traza por serie de la geometria y del portapapeles) */
void gui_open_media(const char *path);     /* SOMA_PARCHE_023_MEDIA: abre la ventana del reproductor (y reproduce path si se da) */
void gui_open_youtube(const char *query);  /* SOMA_250_YOUTUBE: abre la ventana de YouTube (y busca query si se da) */
void gui_open_coder_app(void);

/* HER-AURA v4: razonamiento en vivo y streaming de la respuesta */
void gui_thought_update(const char *txt);
void gui_stream_begin(void);
void gui_stream_push(const char *chunk);

/*PL12_SOMA_WIN_H*/
/* API de Ventana Estandar SOMA-LANG */
int         gui_soma_win_open(const char *title, int w, int h);
int         gui_soma_win_is_active(void);
void        gui_soma_win_close(void);
void        gui_soma_win_on_close(void);
void        gui_soma_win_clear(uint32_t color);
void        gui_soma_win_rect(int x, int y, int w, int h, uint32_t color);
void        gui_soma_win_pixel(int x, int y, uint32_t color);
void        gui_soma_win_line(int x0, int y0, int x1, int y1, uint32_t color);
void        gui_soma_win_circle(int cx, int cy, int r, uint32_t color);
void        gui_soma_win_text(int x, int y, const char *str, uint32_t color);
void        gui_soma_win_present(void);
void        gui_soma_win_get_mouse(int *out_rx, int *out_ry, int *out_btn, int *out_inside, int *out_clicked);
int         gui_soma_win_get_key(void);
void        gui_soma_win_push_key(int key);
void        gui_soma_win_record_click(void);
void        gui_soma_win_sim_click(int x, int y);       /* SOMA_365_CODER_VISUAL: clic simulado en (x, y) del contenido */
void        gui_soma_win_get_size(int *out_w, int *out_h);
uint32_t    gui_soma_win_snapshot(uint32_t **px, int *w, int *h);   /* SOMA_248_DOC: captura de la ventana del programa (kmalloc) */
uint32_t    gui_soma_win_presents(void);                             /* SOMA_248_DOC: fotogramas presentados */
const char *gui_soma_win_get_title(void);
void        gui_terminal_run(const char *cmd);   /* SOMA_239: ejecuta una orden en el Terminal del escritorio (lo abre si hace falta) */
void        gui_soma_win_render_body(uint32_t wx, uint32_t wy, uint32_t ww, uint32_t wh);

/* SOMA_394_BLOQUEO: pantalla de bloqueo (src/ui/gui_bloqueo.c). La orden bloqueo deja la peticion; la atiende el escritorio. */
#define GUI_BLQ_BLOQUEAR 1
#define GUI_BLQ_PONER    2
#define GUI_BLQ_QUITAR   3
extern volatile int gui_bloqueo_req, gui_bloqueo_recarga, gui_bloqueo_activo;
extern volatile int gui_pp_req;            /* SOMA_400_PRIMEROS_PASOS: 1 = abrir el asistente (src/ui/gui_primeros.c) */
extern volatile int gui_pp_activo;         /* SOMA_406_ASISTENTE: 1 mientras el asistente esta en pantalla */
int      gui_bloqueo_hay_clave(void);
uint32_t gui_bloqueo_minutos(void);
int      gui_bloqueo_escritorio_vivo(void);
#endif
