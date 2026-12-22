/* SOMA_370_SSH: la aplicacion SSH: equipos guardados, buscar equipos con SSH en la red local, conectar (la huella del equipo se
 * confirma la primera vez y se recuerda; si cambia, se avisa y no se entra), entrar con la clave de SOMA o con contrasena, una
 * terminal xterm completa (colores, nano, vim, htop, tmux...), copiar y pegar, historial con la rueda y tamano de letra.
 * La clave de SOMA (Ed25519) se crea sola; "Instalar mi clave" la pone en un equipo para no volver a escribir la contrasena.
 * El SSH de verdad corre en el proceso aislado sshtun (ssh_tun.h). */
#ifndef SSH_APP_H
#define SSH_APP_H
#include <stdint.h>
void ssh_app_init(void);
void ssh_app_render(uint32_t x, uint32_t y, uint32_t w, uint32_t h, int focused);
int  ssh_app_click(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int  ssh_app_key(char c);                         /* 0 = Esc sin nada abierto (cerrar la ventana) */
int  ssh_app_mouse(int32_t mx, int32_t my, uint32_t x, uint32_t y, uint32_t w, uint32_t h, int wheel, int held, int rclick);
int  ssh_app_tick(void);                          /* 1 = repintar (llega salida, cambia el estado) */
uint32_t ssh_app_version(void);
int  ssh_app_en_sesion(void);
int  ssh_app_clip_op(int op);                     /* 0 = que la tecla siga hasta la terminal (Ctrl+C sin seleccion) */
void ssh_app_conecta(const char *equipo);         /* abre la sesion con un equipo guardado (o usuario@host[:puerto]) */
/* la orden `ssh` (consola y agente) */
int  ssh_cmd(const char *args, char *out, uint32_t max);
/* SOMA_412_IA_SSH: orden en el equipo guardado con esa direccion (clave de SOMA), con datos por la entrada; 0 = hecha (salida en out) */
#define SSH_OD_SIN_EQUIPO (-1)                    /* no hay equipo guardado con esa direccion */
#define SSH_OD_HUELLA     (-2)                    /* su huella no esta confirmada (o cambio) */
#define SSH_OD_CLAVE      (-3)                    /* pide contrasena: la clave de SOMA no esta instalada alli */
#define SSH_OD_LLAVERO    (-4)                    /* la clave de SOMA esta en el llavero cerrado */
#define SSH_OD_ERROR      (-5)                    /* fallo la conexion (motivo en out) */
int  ssh_orden_datos(const char *host, const char *orden, const void *datos, uint32_t n, char *out, uint32_t max, char *usuario, uint32_t ucap);
/* piezas puras (pruebas) */
int  ssh_destino(const char *s, char *usuario, uint32_t ucap, char *host, uint32_t hcap, uint16_t *puerto);   /* "ana@10.0.0.5:2222" */
#endif
