#ifndef SOMA_IA_SSH_H
#define SOMA_IA_SSH_H
/* SOMA_412_IA_SSH: preparar el servidor de IA desde el propio SOMA, por SSH (sin el Mac).
 * Ajustes > IA > "Preparar por SSH" (y llm-config preparar) entra con la clave de SOMA en el equipo guardado de la aplicacion SSH
 * que tiene la direccion del servidor, le sube el lanzador (tools/soma_lanzador.py va dentro del nucleo) por la entrada de la
 * orden, lo instala o actualiza como servicio de usuario (conservando sus variables) o, sin systemd, lo arranca con nohup, intenta
 * que arranque solo con el equipo y devuelve su clave, que SOMA guarda en la configuracion cifrada.
 * Aqui, la parte pura (pruebas en el anfitrion): la orden remota y la lectura de lo que contesta. */
#include <stdint.h>

#define IA_SSH_ORDEN_MAX 1024u                 /* lo que cabe en ssht_req.exec */
/* La orden (sh -c '...', vale con bash, zsh o fish como shell del usuario) para subir n bytes del lanzador por la entrada.
 * Devuelve su longitud, o -1 si no cabe. */
int ia_ssh_orden(char *o, uint32_t cap, uint32_t n);

struct ia_ssh_res {
    int subido, servicio, nohup, linger, sin_python, subida_mal;
    char clave[64];
};
/* lee las marcas SOMA_* de la salida; 1 si trae una clave valida (y el lanzador quedo subido) */
int ia_ssh_lee(const char *salida, struct ia_ssh_res *r);
/* el texto para la persona (Ajustes > IA tiene sitio para unos 200 caracteres) */
void ia_ssh_mensaje(const struct ia_ssh_res *r, const char *host, int responde, char *o, uint32_t cap);
#endif
