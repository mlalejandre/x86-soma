/* SOMA_412_IA_SSH: preparar el servidor de IA desde SOMA, por SSH. Ver ia_prepara.h y src/agent/ia_ssh.h. */
#include <stdint.h>
#include "ia_prepara.h"
#include "ia_ssh.h"
#include "ssh_app.h"
#include "llm.h"
#include "llm_proto.h"
#include "idt.h"
#include "thread.h"

/* el lanzador va dentro del nucleo: siempre la version de este SOMA (la ruta es relativa a la raiz del proyecto, desde donde corre make) */
__asm__(".section .rodata\n"
        ".balign 4\n"
        ".globl ia_lanzador_py\n.globl ia_lanzador_py_fin\n"
        "ia_lanzador_py:\n"
        ".incbin \"tools/soma_lanzador.py\"\n"
        "ia_lanzador_py_fin:\n"
        ".byte 0\n"
        ".previous\n");
extern const uint8_t ia_lanzador_py[];
extern const uint8_t ia_lanzador_py_fin[];

static void pon(char *o, uint32_t cap, const char *s)
{
    uint32_t k = 0; while (k < cap && o[k]) k++;
    while (s && *s && k + 1 < cap) o[k++] = *s++;
    if (cap) o[k < cap ? k : cap - 1] = 0;
}
/* la direccion del servidor local ("http://192.168.1.200:8087" -> "192.168.1.200") */
static void host_de(const char *base, char *h, uint32_t cap)
{
    const char *p = base;
    for (const char *q = base; q[0] && q[1] && q[2]; q++) if (q[0] == ':' && q[1] == '/' && q[2] == '/') { p = q + 3; break; }
    uint32_t k = 0;
    while (*p && *p != ':' && *p != '/' && k + 1 < cap) h[k++] = *p++;
    h[k] = 0;
}

int ia_prepara_ssh(char *msg, uint32_t cap)
{
    msg[0] = 0;
    static struct llm_conf c; c = *llm_conf_get();
    static char host[128], usuario[64], orden[IA_SSH_ORDEN_MAX], salida[4096];
    host_de(c.base[LLM_LOCAL], host, sizeof host);
    if (!host[0]) { pon(msg, cap, "Escribe primero la direccion del servidor (Servidor)."); return -1; }
    uint32_t n = (uint32_t)(ia_lanzador_py_fin - ia_lanzador_py);
    if (ia_ssh_orden(orden, sizeof orden, n) < 0) { pon(msg, cap, "La orden para el servidor no cabe (error de SOMA)."); return -1; }
    int r = ssh_orden_datos(host, orden, ia_lanzador_py, n, salida, sizeof salida, usuario, sizeof usuario);
    if (r == SSH_OD_SIN_EQUIPO) {
        pon(msg, cap, "Primero guarda "); pon(msg, cap, host);
        pon(msg, cap, " en la aplicacion SSH (Buscar en mi red > Anadir), conectate una vez y pulsa Instalar clave. Despues, otra vez Preparar por SSH.");
        return -1;
    }
    if (r == SSH_OD_HUELLA) { pon(msg, cap, "Conectate una vez a "); pon(msg, cap, host); pon(msg, cap, " desde la aplicacion SSH para confirmar su huella. Despues, otra vez Preparar por SSH."); return -1; }
    if (r == SSH_OD_CLAVE) { pon(msg, cap, host); pon(msg, cap, " pide contrasena: en la aplicacion SSH pulsa Instalar clave en ese equipo. Despues, otra vez Preparar por SSH."); return -1; }
    if (r == SSH_OD_LLAVERO) { pon(msg, cap, "La clave SSH de SOMA esta en el llavero: desbloquea la sesion."); return -1; }
    if (r < 0) { pon(msg, cap, "SSH con "); pon(msg, cap, host); pon(msg, cap, ": "); pon(msg, cap, salida); return -1; }
    struct ia_ssh_res res;
    int ok = ia_ssh_lee(salida, &res);
    for (uint32_t i = 0; i < sizeof salida; i++) salida[i] = 0;          /* la clave no se queda en memoria */
    if (!ok) { ia_ssh_mensaje(&res, host, 0, msg, cap); return -1; }
    int g = llm_conf_set(&c, LLM_LOCAL, "clave-lanzador", res.clave);
    if (g == 0) g = llm_conf_save(&c);
    for (uint32_t i = 0; i < sizeof res.clave; i++) res.clave[i] = 0;
    res.clave[0] = '*';                                                  /* borrada, pero la hubo (para el mensaje) */
    for (uint32_t i = 0; i < sizeof c.launcher_key; i++) c.launcher_key[i] = 0;
    if (g != 0) { pon(msg, cap, "Lanzador listo, pero no se pudo guardar su clave en /etc/llm.conf."); return -1; }
    /* hasta 10 s a que conteste (systemd lo reinicia, nohup tarda un poco en abrir el puerto) */
    int responde = 0; static char d[300];
    for (int i = 0; i < 20 && !responde; i++) {
        int k = llm_diagnostico(d, sizeof d);
        if (k == LLM_D_APAGADO || k == LLM_D_LISTO || k == LLM_D_CARGANDO) responde = 1;
        else thread_sleep(500);
    }
    ia_ssh_mensaje(&res, host, responde, msg, cap);
    return responde ? 1 : 2;
}
