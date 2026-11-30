/* SOMA_387_LECTURA: lo que un AGENTE no puede leer. Funciones puras (se prueban en el anfitrion: tests/test_agent_lectura_387.c).
 *
 * 1. Archivos con secretos (los usa vfs_agent_secret en src/fs/fs.c). Antes la lista estaba dentro de fs.c, faltaba /etc/correo.conf
 *    (la contrasena del correo va ahi en base64, que no es cifrado) y /etc/secreto/ solo se reconocia con la barra inicial: el VFS
 *    encuentra "etc/secreto/x" igual que "/etc/secreto/x", y la primera forma se saltaba el filtro. Ahora la ruta se normaliza
 *    (//, /./, /../, sin barra inicial) antes de comparar, y una ruta que no se puede normalizar se trata como secreta.
 *
 * 2. Ordenes que leen un disco en crudo, por debajo del VFS (las usa el despachador de ordenes en src/agent/shell.c). sector_read ya
 *    limitaba a los agentes a la zona libre del disco (parche 122), pero blk read, ahci read, nvme read y fat cat leian cualquier
 *    sector o archivo de cualquier disco, tambien el del sistema: la PMK de la WiFi, las claves del LLM y del correo, la memoria.
 *    Las mismas ordenes sin suborden (la lista de discos y su estado) siguen permitidas. */
#ifndef SOMA_AGENT_LECTURA_H
#define SOMA_AGENT_LECTURA_H
#include "agent_policy.h"

static inline int agent_lect_streq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }

/* 1 si un agente no puede leer el archivo `name` (ruta del VFS, con o sin barra inicial). */
static inline int agent_nombre_secreto(const char *name)
{
    static const char *const secretos[] = { "/etc/wifi.conf", "/etc/history.txt", "/etc/llm.conf", "/etc/correo.conf", 0 };
    char c[AGENT_POLICY_PATH_MAX + 1];
    if (!name) return 0;
    if (!agent_path_canon(name, c, sizeof c)) return 1;                       /* demasiado larga: mejor no */
    if (agent_path_has_prefix(c, "/etc/secreto")) return 1;
    for (int i = 0; secretos[i]; ++i) if (agent_lect_streq(c, secretos[i])) return 1;
    if (agent_lect_streq(c, "/etc/ssh_clave_soma") || agent_lect_streq(c, "/etc/vpn_perfiles.conf")) return 1;   /* SOMA_397_CLAVES_RED: identidad SSH y claves WireGuard */
    return 0;
}

/* SOMA_397_CLAVES_RED: lo que el agente puede LEER pero no cambiar, tambien en el VFS (las ordenes ya no le dejan escribir en /etc;
 * esto es la segunda barrera): las autoridades TLS de confianza (una propia = leer todo el HTTPS, la clave de la IA incluida), las
 * huellas SSH conocidas (cambiar una = suplantar un equipo) y los destinos de red permitidos a los propios agentes. `c`: ruta normalizada. */
static inline int agent_lect_fijado(const char *c)
{
    static const char *const fijos[] = { "/etc/tls_confianza.pem", "/etc/ssh_conocidos", "/etc/agente_red.conf", 0 };
    for (int i = 0; fijos[i]; ++i) if (agent_lect_streq(c, fijos[i])) return 1;
    return 0;
}

/* SOMA_394_BLOQUEO: 1 si un agente no puede ESCRIBIR ni BORRAR `name` (lo comprueba el VFS, por debajo de cualquier orden).
 * Los secretos (no los puede leer, y tampoco cambiarlos: borrar /etc/secreto/sesion.conf quitaria la contrasena de la sesion y
 * reescribir /etc/llm.conf mandaria las conversaciones a otro servidor) y los ajustes del bloqueo (minutos=0 lo desactivaria). */
static inline int agent_no_modifica(const char *name)
{
    char c[AGENT_POLICY_PATH_MAX + 1];
    if (!name) return 0;
    if (agent_nombre_secreto(name)) return 1;
    if (!agent_path_canon(name, c, sizeof c)) return 1;
    if (agent_lect_fijado(c)) return 1;                                      /* SOMA_397_CLAVES_RED */
    return agent_lect_streq(c, "/etc/bloqueo.conf");
}

/* `w` empieza por `pre` (las ordenes comparan asi: "readx" cuenta como "read") */
static inline int agent_lect_empieza(const char *w, const char *pre) { while (*pre) { if (*w != *pre) return 0; w++; pre++; } return 1; }

/* 1 si un agente no puede ejecutar la orden `cmd` con estos argumentos porque leeria o escribiria un disco por debajo del VFS. */
static inline int agent_orden_disco_cruda(const char *cmd, const char *args)
{
    const char *a = args ? args : "";
    if (!cmd) return 0;
    while (*a == ' ' || *a == '\t') a++;
    if (!*a) return 0;                                                        /* sin suborden: solo la lista de discos y su estado */
    if (agent_lect_streq(cmd, "blk"))
        return agent_lect_empieza(a, "read") || agent_lect_empieza(a, "copy") || agent_lect_empieza(a, "test");
    if (agent_lect_streq(cmd, "ahci") || agent_lect_streq(cmd, "nvme"))
        return agent_lect_empieza(a, "read") || agent_lect_empieza(a, "test");
    if (agent_lect_streq(cmd, "fat")) return 1;                               /* ls, cat y get leen el disco directamente */
    return 0;
}
#endif
