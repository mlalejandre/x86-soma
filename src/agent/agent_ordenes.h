/* SOMA_398_ORDENES_AGENTE: lo que un agente no puede CAMBIAR con las ordenes que si puede usar.
 *
 * Un agente solo ejecuta ordenes marcadas CMD_F_SAFE (consultar el sistema, leer archivos, buscar...). Varias de esas ordenes
 * tienen ademas una suborden que cambia el equipo: conectarse a otra WiFi u olvidar la guardada, apagar el teclado y el raton
 * USB, abrir el servidor web a la red, cambiar la distribucion del teclado (y con ella lo que se escribe en la pantalla de
 * bloqueo), mover un pin GPIO de la Pi... Una pagina o un correo con instrucciones escondidas podria pedirselo al agente.
 * Regla (como la de red del 193, "procedencia"): el agente solo puede hacer ese cambio si lo pidio el USUARIO, es decir, si su
 * mision habla de eso ("baja el brillo" deja `brillo -`; "conectate a la WiFi Casa" deja `wifi conectar Casa`, pero no
 * `wifi conectar OtraRed`). Lo que llega de una pagina, un correo o un resultado de busqueda no cuenta, ni la mision que un
 * agente delega a otro (la redacta el modelo). La consulta (la orden sola o con "buscar", "prueba"...) sigue igual.
 *
 * Funciones puras (tests/test_ordenes_agente_398.c): las usa el despachador de src/agent/shell.c con el nombre de la orden, lo
 * que va detras y la mision del usuario. */
#ifndef SOMA_AGENT_ORDENES_H
#define SOMA_AGENT_ORDENES_H

void agent_ordenes_mision(const char *m);     /* src/agent/shell.c: la guarda agent.c al empezar una mision del usuario */

static inline int agent_ord_igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
/* la primera palabra de `a` es exactamente `w` */
static inline int agent_ord_palabra(const char *a, const char *w)
{
    while (*w) { if (*a != *w) return 0; a++; w++; }
    return *a == 0 || *a == ' ' || *a == '\t';
}
static inline const char *agent_ord_salta(const char *a)
{
    while (*a && *a != ' ' && *a != '\t') a++;
    while (*a == ' ' || *a == '\t') a++;
    return a;
}

/* 1 si un agente no puede ejecutar `cmd args` porque cambiaria el equipo (no solo lo consultaria). */
static inline int agent_orden_cambia_sistema(const char *cmd, const char *args)
{
    const char *a = args ? args : "";
    if (!cmd) return 0;
    while (*a == ' ' || *a == '\t') a++;
    if (!*a) return 0;                                                  /* la orden sola: solo dice como esta */
    if (agent_ord_igual(cmd, "wifi"))                                   /* buscar, guardadas, registro, prueba... si */
        return agent_ord_palabra(a, "conectar") || agent_ord_palabra(a, "desconectar") || agent_ord_palabra(a, "olvidar")
            || agent_ord_palabra(a, "wr");                              /* wr: escribe registros de la tarjeta (Pi 5) */
    if (agent_ord_igual(cmd, "usb")) {                                  /* usb hid on|off: el teclado y el raton USB */
        if (!agent_ord_palabra(a, "hid")) return 0;
        const char *b = agent_ord_salta(a);
        return *b && !agent_ord_palabra(b, "status") && !agent_ord_palabra(b, "estado");
    }
    if (agent_ord_igual(cmd, "httpd")) return agent_ord_palabra(a, "on") || agent_ord_palabra(a, "off");
    if (agent_ord_igual(cmd, "cpus")) return !agent_ord_palabra(a, "prueba");      /* cpus 1 | cpus todos */
    if (agent_ord_igual(cmd, "netif")) return agent_ord_palabra(a, "usar");
    if (agent_ord_igual(cmd, "fan")) return 1;                                     /* on | off | inv */
    if (agent_ord_igual(cmd, "gpio")) return *agent_ord_salta(a) != 0;            /* gpio N si; gpio N out|1|... no */
    if (agent_ord_igual(cmd, "hdmi")) return agent_ord_palabra(a, "swap");
    if (agent_ord_igual(cmd, "energia") || agent_ord_igual(cmd, "brillo") || agent_ord_igual(cmd, "trackpad")
        || agent_ord_igual(cmd, "teclado"))
        return 1;                                                       /* con algo detras, todas cambian un ajuste */
    if (agent_ord_igual(cmd, "escritorio")) return 1;                  /* reiniciar (iconos) | prueba (abre y cierra todo) */
    return 0;
}

/* `m` contiene `w` sin distinguir mayusculas ASCII (los acentos se comparan tal cual: se buscan raices sin ellos) */
static inline int agent_ord_contiene(const char *m, const char *w)
{
    if (!m || !w || !*w) return 0;
    for (; *m; m++) {
        const char *a = m, *b = w;
        while (*a && *b) { char x = *a, y = *b; if (x >= 'A' && x <= 'Z') x = (char)(x + 32); if (y >= 'A' && y <= 'Z') y = (char)(y + 32); if (x != y) break; a++; b++; }
        if (!*b) return 1;
    }
    return 0;
}
static inline int agent_ord_alguna(const char *m, const char *const *ws) { for (; *ws; ws++) if (agent_ord_contiene(m, *ws)) return 1; return 0; }

/* 1 si la mision del usuario `mision` pide el cambio `cmd args` (solo tiene sentido si agent_orden_cambia_sistema dio 1). */
static inline int agent_orden_pedida(const char *cmd, const char *args, const char *mision)
{
    const char *a = args ? args : "";
    if (!cmd || !mision || !*mision) return 0;
    while (*a == ' ' || *a == '\t') a++;
    if (agent_ord_igual(cmd, "wifi")) {
        if (agent_ord_palabra(a, "wr")) return 0;                                  /* registros de la tarjeta: nunca */
        static const char *const t[] = { "wifi", "wi-fi", "wlan", "red inalambrica", "red inal\303\241mbrica", 0 };
        if (!agent_ord_alguna(mision, t)) return 0;
        if (agent_ord_palabra(a, "conectar")) {                                     /* y el nombre de la red, tal cual */
            const char *r = agent_ord_salta(a); char red[40]; unsigned n = 0;
            while (r[n] && r[n] != ' ' && r[n] != '\t' && n < sizeof red - 1u) { red[n] = r[n]; n++; }
            red[n] = 0;
            return n > 0 && agent_ord_contiene(mision, red);
        }
        return 1;
    }
    if (agent_ord_igual(cmd, "usb")) { static const char *const t[] = { "usb", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "httpd")) { static const char *const t[] = { "httpd", "servidor web", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "cpus")) { static const char *const t[] = { "cpus", "nucleo", "n\303\272cleo", "procesador", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "netif")) { static const char *const t[] = { "netif", "interfaz", "ethernet", "cable", "wifi", "wlan", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "fan")) { static const char *const t[] = { "ventilador", "fan", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "gpio")) { static const char *const t[] = { "gpio", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "hdmi")) { static const char *const t[] = { "hdmi", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "energia")) { static const char *const t[] = { "energia", "energ\303\255a", "ahorro", "rendimiento", "equilibrado", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "brillo")) { static const char *const t[] = { "brillo", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "trackpad")) { static const char *const t[] = { "trackpad", "touchpad", "panel tactil", "panel t\303\241ctil", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "teclado")) { static const char *const t[] = { "teclado", 0 }; return agent_ord_alguna(mision, t); }
    if (agent_ord_igual(cmd, "escritorio")) { static const char *const t[] = { "escritorio", "iconos", 0 }; return agent_ord_alguna(mision, t); }
    return 0;
}

#endif
