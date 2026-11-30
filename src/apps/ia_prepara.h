#ifndef SOMA_IA_PREPARA_H
#define SOMA_IA_PREPARA_H
/* SOMA_412_IA_SSH: Ajustes > IA > "Preparar por SSH" y llm-config preparar. Ver src/agent/ia_ssh.h.
 * Devuelve 1 si el lanzador quedo listo y responde, 2 si quedo instalado (clave puesta) pero aun no responde, <0 si no se pudo;
 * en msg, lo que hay que saber o hacer. Tarda (SSH, subir 30 KB, systemd): llamarlo desde un hilo. */
#include <stdint.h>
int ia_prepara_ssh(char *msg, uint32_t cap);
#endif
