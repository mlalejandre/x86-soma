/* gui_pantalla.c: SOMA_497_PANTALLA: SOMA mira la pantalla cuando se le pide.
 * NO se compila por separado: lo incluye src/ui/gui.c despues de gui_panel.c.
 *
 * «Analiza lo que estoy viendo», «¿qué pone en este error?», «¿cómo hago esto?», «¿qué hago aquí?»: para contestar hay que ver la
 * pantalla. Al abrirse el panel de SOMA (tecla Windows) se guarda una copia de lo que habia debajo (lo que el usuario estaba mirando,
 * sin el panel ni el puntero), reducida a 1280 px de ancho como mucho; sin panel (dictado con Alt), se copia al empezar la mision.
 * Si la peticion es de este tipo (ar_pantalla, src/agent/agent_ruta.c), el hilo del agente la codifica en JPEG y se la da al modelo
 * de lenguaje con vision junto con la pregunta y la lista de ventanas abiertas; la respuesta va a la conversacion como cualquier otra.
 * La copia solo sale del equipo cuando se pide algo asi y va al modelo configurado (local o en la nube). Tambien queda en
 * /tmp/pantalla_soma.jpg (se borra al apagar) para ver exactamente que se envio. */
#include "jpeg_enc.h"
#include "soma_str.h"   /* SOMA_646_ORQUESTA */

#define PAN_MAXW 1280u
static uint32_t *g_pan_px; static uint32_t g_pan_w, g_pan_h, g_pan_cap;   /* la copia (ARGB) */
static uint64_t g_pan_ms;                                  /* cuando se hizo (0 = no hay) */
static volatile int g_pan_uso;                             /* el hilo del agente la esta leyendo: no se pisa */
static char g_pan_ventanas[600];                           /* ventanas abiertas en ese momento (la de delante, la primera) */

/* copia la pantalla tal y como esta (hilo de la GUI). Rapido: muestreo al tamano final, sin codificar */
static void pantalla_guarda(void)
{
    if (g_pan_uso || !fb_is_active()) return;
    uint32_t W = fb_get_width(), H = fb_get_height();
    const volatile uint32_t *fbp = fb_get_buffer();
    if (!fbp || W < 64u || H < 64u) return;
    uint32_t w = W > PAN_MAXW ? PAN_MAXW : W, h = (uint32_t)((uint64_t)H * w / W);
    if (w * h > g_pan_cap) {
        if (g_pan_px) kfree(g_pan_px);
        g_pan_px = (uint32_t *)kmalloc(w * h * 4u); g_pan_cap = g_pan_px ? w * h : 0;
        if (!g_pan_px) { g_pan_ms = 0; return; }
    }
    for (uint32_t y = 0; y < h; ++y) {
        const volatile uint32_t *fila = fbp + (uint64_t)((uint64_t)y * H / h) * W;
        uint32_t *d = g_pan_px + y * w;
        if (w == W) { for (uint32_t x = 0; x < w; ++x) d[x] = fila[x]; continue; }
        uint32_t paso = (uint32_t)(((uint64_t)W << 16) / w), sx = 0;
        for (uint32_t x = 0; x < w; ++x, sx += paso) d[x] = fila[sx >> 16];
    }
    g_pan_w = w; g_pan_h = h; g_pan_ms = timer_get_uptime_ms();
    uint32_t p = 0; g_pan_ventanas[0] = 0;
    for (int i = her_num_windows - 1; i >= 0 && p + 80 < sizeof g_pan_ventanas; --i) {
        char nm[64]; her_win_nombre(&her_windows[i], nm, sizeof nm);
        if (p) { g_pan_ventanas[p++] = ';'; g_pan_ventanas[p++] = ' '; }
        for (const char *s = nm; *s && p + 2 < sizeof g_pan_ventanas; s++) g_pan_ventanas[p++] = *s;
        if (i == her_num_windows - 1) { const char *a = " (la de delante)"; while (*a && p + 2 < sizeof g_pan_ventanas) g_pan_ventanas[p++] = *a++; }
    }
    g_pan_ventanas[p] = 0;
}

static const char PAN_SYS[] =
    "Eres SOMA, el asistente del sistema operativo SOMA. Te paso una captura de la pantalla del usuario tal y como la estaba "
    "viendo (sin el panel de SOMA) y su pregunta. Contesta en espanol, claro y breve, mirando de verdad la imagen:\n"
    "- Si pregunta que hay, que pone o que significa algo, describe o explica lo que se ve que tenga que ver con su pregunta "
    "(lee los textos que se distingan; si algo no se lee bien, dilo).\n"
    "- Si pregunta como hacer algo, da pasos numerados y concretos con lo que se ve en esa aplicacion (botones, menus, campos, "
    "por su nombre y donde estan). Si hace falta algo que no esta a la vista, di donde buscarlo.\n"
    "- No inventes lo que no aparece en la imagen. Sin preambulos.";

/* SOMA_646_ORQUESTA: la respuesta sobre la copia de la pantalla, en out (antes solo en agent_last_response y solo desde el panel) */
static void pantalla_responde(const char *mision, int modo, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
#define PAN_DI(t) do { const char *s_ = (t); while (*s_ && p + 1 < cap) out[p++] = *s_++; out[p] = 0; } while (0)
    if (!g_pan_ms || !g_pan_px) { PAN_DI("No tengo una imagen de la pantalla. Abre lo que quieras que mire y preg\303\272ntamelo otra vez."); return; }
    if (llm_vision_unsupported()) { PAN_DI("El modelo de IA que tienes elegido no ve im\303\241genes. Elige uno con visi\303\263n en Ajustes > IA y preg\303\272ntamelo otra vez."); return; }
    gui_aviso(modo == 2 ? "Miro la pantalla y te digo c\303\263mo hacerlo." : "Miro la pantalla.");
    g_pan_uso = 1;
    uint32_t w = g_pan_w, h = g_pan_h;
    size_t jcap = (size_t)w * h * 3u / 4u + 65536u;
    uint8_t *j = (uint8_t *)kmalloc(jcap);
    size_t jn = j ? jpeg_encode_rgb(g_pan_px, (int)w, (int)h, (int)w, 85, j, jcap) : 0;
    static char ventanas[600];
    { uint32_t k = 0; while (g_pan_ventanas[k] && k + 1 < sizeof ventanas) { ventanas[k] = g_pan_ventanas[k]; k++; } ventanas[k] = 0; }
    g_pan_uso = 0;
    if (!jn) { if (j) kfree(j); PAN_DI("No he podido preparar la imagen de la pantalla (falta memoria)."); return; }
    (void)vfs_write("/tmp/pantalla_soma.jpg", (const char *)j, (uint32_t)jn);
    static char pr[1400]; uint32_t q = 0;
#define PAN_PR(t) do { const char *s_ = (t); while (*s_ && q + 1 < sizeof pr) pr[q++] = *s_++; pr[q] = 0; } while (0)
    PAN_PR("PREGUNTA DEL USUARIO: "); PAN_PR(mision);
    PAN_PR("\n\nVENTANAS ABIERTAS: "); PAN_PR(ventanas[0] ? ventanas : "ninguna (el escritorio vacio)");
    PAN_PR(modo == 2 ? "\n\nQuiere saber COMO HACERLO en lo que tiene a la vista: pasos concretos." : "\n\nQuiere que MIRES lo que tiene a la vista.");
    struct llm_img im = { j, (uint32_t)jn, "image/jpeg" };
    gui_fase("pensar");
    llm_trace_tag("pantalla");
    char *r = (char *)kmalloc(AGENT_RESP_MAX);                         /* SOMA_640_GITHUB: del monton (eran 384 KiB fijos) */
    if (!r) { kfree(j); PAN_DI("Sin memoria para mirar la pantalla."); gui_fase("hecho"); return; }
    r[0] = 0;
    int ok = llm_chat_ex(PAN_SYS, pr, &im, 1, 1500, r, AGENT_RESP_MAX, 180000u);
    kfree(j);
    if (ok == 1 && r[0]) PAN_DI(r);
    else if (ok == -2) PAN_DI("El modelo de IA que tienes elegido no ve im\303\241genes. Elige uno con visi\303\263n en Ajustes > IA y preg\303\272ntamelo otra vez.");
    else { PAN_DI("No he podido mirar la pantalla: "); PAN_DI(llm_last_error[0] ? llm_last_error : "el modelo no contesta"); PAN_DI("."); }
    kfree(r);
    gui_fase("hecho");
#undef PAN_DI
#undef PAN_PR
}

/* la mision en el hilo del agente: modo 1 = analizar lo que hay, 2 = como hacer algo aqui */
static void pantalla_run(const char *mision, int modo)
{
    agentes_reg_mision(mision);
    gui_fase("lcm");
    pantalla_responde(mision, modo, agent_last_response, sizeof agent_last_response);
}

/* SOMA_646_ORQUESTA: preguntar por lo que hay en pantalla desde cualquier sitio: la Terminal de texto, la orden soma, el bucle del
 * modelo (mirar pantalla "<pregunta>") o una peticion que encarga pide. Con el panel de SOMA abierto vale la copia que se hizo al
 * abrirlo (lo que el usuario miraba, sin el panel); si no, se copia la pantalla ahora, pidiendo turno a la GUI (no se lee a medio
 * pintar). Respeta el permiso de pantalla (Ajustes > Privacidad) igual que las capturas. 0 = respondida (en out), -1 = no se pudo. */
int gui_pantalla_pregunta(const char *pregunta, int modo, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (!g_gui_loop_on || !fb_is_active()) { soma_str_put(out, cap, &p, "Para mirar la pantalla hace falta el escritorio de SOMA (vsoma)."); return -1; }
    if (!perm_ok(PR_PANTALLA)) { soma_str_put(out, cap, &p, "No tengo permiso para ver la pantalla: se da en Ajustes > Privacidad (pantalla)."); return -1; }
    uint64_t ahora = timer_get_uptime_ms();
    int vale = hzp_abierto && g_pan_ms && g_pan_px && ahora - g_pan_ms < 10u * 60u * 1000u;
    if (!vale) {
        int tok = gui_turn_begin();
        pantalla_guarda();
        gui_turn_end(tok);
        if (!g_pan_ms || timer_get_uptime_ms() - g_pan_ms > 5000u) { soma_str_put(out, cap, &p, "No he podido copiar la pantalla."); return -1; }
    }
    kprint("\n[PANTALLA] Copio la pantalla y se la paso al modelo con vision: "); kprint(pregunta ? pregunta : ""); kprint("\n");
    pantalla_responde(pregunta && *pregunta ? pregunta : "Describe lo que se ve en la pantalla.", modo == 2 ? 2 : 1, out, cap);
    return 0;
}
