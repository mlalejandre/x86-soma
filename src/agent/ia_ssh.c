/* SOMA_412_IA_SSH: ver ia_ssh.h. Pura. */
#include "ia_ssh.h"

static uint32_t sl(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void pon(char *o, uint32_t cap, uint32_t *k, const char *s)
{
    while (s && *s) { if (*k + 1 < cap) o[*k] = *s; (*k)++; s++; }
    if (cap) o[*k < cap ? *k : cap - 1] = 0;
}
static void pon_num(char *o, uint32_t cap, uint32_t *k, uint32_t v)
{
    char t[12]; int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11);
    char r[12]; for (int i = 0; i < n; i++) r[i] = t[n - 1 - i]; r[n] = 0;
    pon(o, cap, k, r);
}

/* Lo que hace en el servidor (sin comillas simples dentro: va entre ellas):
 *  - sube el lanzador a ~/.local/share/soma/soma_lanzador.py leyendo exactamente n bytes (no hay fin de entrada) y lo comprueba;
 *  - lo instala o actualiza como servicio de usuario conservando sus variables (--actualizar-servicio) y lo reinicia; si systemd de
 *    usuario no va, para el que hubiera y lo arranca con nohup. El patron de pkill exige que el proceso sea "python... ruta/soma_lanzador.py":
 *    la propia orden (sh -c '...') tambien lleva "soma_lanzador.py" en su linea y con un patron suelto se mataba a si misma;
 *  - linger (que arranque con el equipo) si ya esta o si sudo no pide contrasena;
 *  - escribe la clave. */
int ia_ssh_orden(char *o, uint32_t cap, uint32_t n)
{
    uint32_t k = 0;
    pon(o, cap, &k, "sh -c 'umask 077; D=\"$HOME/.local/share/soma\"; L=\"$D/soma_lanzador.py\"; "
                    "command -v python3 >/dev/null || { echo SOMA_SIN_PYTHON; exit 3; }; "
                    "mkdir -p \"$D\" && head -c ");
    pon_num(o, cap, &k, n);
    pon(o, cap, &k, " >\"$L.nuevo\" && [ \"$(wc -c <\"$L.nuevo\" | tr -d \" \")\" = ");
    pon_num(o, cap, &k, n);
    pon(o, cap, &k, " ] && mv \"$L.nuevo\" \"$L\" && echo SOMA_SUBIDO || { echo SOMA_SUBIDA_MAL; exit 4; }; cd \"$HOME\"; "
                    "if python3 \"$L\" --actualizar-servicio >/dev/null 2>&1 && systemctl --user daemon-reload 2>/dev/null && "
                    "systemctl --user enable soma-lanzador >/dev/null 2>&1 && systemctl --user restart soma-lanzador 2>/dev/null; "
                    "then echo SOMA_SERVICIO; else pkill -f \"^[^ ]*python[0-9.]* [^ ]*soma_lanzador[.]py\" 2>/dev/null; sleep 1; "
                    "nohup python3 \"$L\" >\"/tmp/soma-lanzador-$USER.log\" 2>&1 </dev/null & echo SOMA_NOHUP; fi; "
                    "loginctl show-user \"$USER\" -p Linger 2>/dev/null | grep -q yes && echo SOMA_LINGER || "
                    "{ sudo -n loginctl enable-linger \"$USER\" >/dev/null 2>&1 && echo SOMA_LINGER; }; "
                    "echo \"SOMA_CLAVE=$(python3 \"$L\" --clave)\"'");
    if (k + 1 > cap || k + 1 > IA_SSH_ORDEN_MAX) return -1;
    return (int)k;
}

static int empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }
static int clave_ok(const char *c)
{
    uint32_t n = sl(c);
    if (n < 8 || n > 40) return 0;
    for (uint32_t i = 0; i < n; i++) {
        char x = c[i];
        if (!((x >= 'a' && x <= 'z') || (x >= '2' && x <= '9'))) return 0;
    }
    return 1;
}
int ia_ssh_lee(const char *s, struct ia_ssh_res *r)
{
    for (uint32_t i = 0; i < sizeof *r; i++) ((uint8_t *)r)[i] = 0;
    const char *p = s ? s : "";
    while (*p) {
        while (*p == ' ' || *p == '\r') p++;
        if (empieza(p, "SOMA_SUBIDO")) r->subido = 1;
        else if (empieza(p, "SOMA_SUBIDA_MAL")) r->subida_mal = 1;
        else if (empieza(p, "SOMA_SERVICIO")) r->servicio = 1;
        else if (empieza(p, "SOMA_NOHUP")) r->nohup = 1;
        else if (empieza(p, "SOMA_LINGER")) r->linger = 1;
        else if (empieza(p, "SOMA_SIN_PYTHON")) r->sin_python = 1;
        else if (empieza(p, "SOMA_CLAVE=")) {
            const char *c = p + 11; uint32_t k = 0;
            while (c[k] && c[k] != '\n' && c[k] != '\r' && c[k] != ' ' && k + 1 < sizeof r->clave) { r->clave[k] = c[k]; k++; }
            r->clave[k] = 0;
            if (!clave_ok(r->clave)) r->clave[0] = 0;
        }
        while (*p && *p != '\n') p++;
        if (*p) p++;
    }
    return r->subido && r->clave[0] ? 1 : 0;
}

void ia_ssh_mensaje(const struct ia_ssh_res *r, const char *host, int responde, char *o, uint32_t cap)
{
    uint32_t k = 0; if (cap) o[0] = 0;
    if (r->sin_python) { pon(o, cap, &k, "El servidor no tiene python3 (el lanzador lo necesita): instalalo alli (apt install python3)."); return; }
    if (!r->subido) { pon(o, cap, &k, "No se pudo subir el lanzador a "); pon(o, cap, &k, host); pon(o, cap, &k, " (sin sitio en el disco o sin permiso en tu carpeta)."); return; }
    if (!r->clave[0]) { pon(o, cap, &k, "Lanzador subido a "); pon(o, cap, &k, host); pon(o, cap, &k, ", pero no dio su clave. Mira /tmp/soma-lanzador-*.log alli."); return; }
    pon(o, cap, &k, "Lanzador "); pon(o, cap, &k, r->servicio ? "instalado como servicio" : "arrancado con nohup");
    pon(o, cap, &k, " en "); pon(o, cap, &k, host); pon(o, cap, &k, " y su clave puesta.");
    if (!responde) pon(o, cap, &k, " Pero aun no contesta en el puerto 8086 (un cortafuegos?).");
    else pon(o, cap, &k, " Elige un modelo para arrancarlo.");
    if (!r->servicio) pon(o, cap, &k, " Tras reiniciar el servidor, repite Preparar por SSH.");
    else if (!r->linger) pon(o, cap, &k, " Para que arranque solo al encenderlo: sudo loginctl enable-linger (alli, una vez).");
}
