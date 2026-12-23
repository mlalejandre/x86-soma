/* gui_agente.c: el agente en su propio hilo y los turnos de pantalla.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado. Lo incluye src/ui/gui.c en su sitio (una sola unidad de
 * compilacion: comparte el estado del escritorio con gui.c, y el nucleo compilado sale identico). */
/* ====================================================================
 * PARCHE 091: la mision del agente corre en su propio hilo ("soma_agente") y la GUI sigue viva: se pueden mover y
 * redimensionar ventanas, usar otras aplicaciones y escribir mientras SOMA piensa.
 * Cuando el agente necesita la pantalla (abre una ventana, escribe un archivo "en vivo", ejecuta un programa grafico)
 * pide turno con gui_enter(): el bucle principal se detiene en un punto seguro (al principio de la vuelta), le cede la
 * pantalla y, cuando el agente la devuelve con gui_leave(), vuelve a leer la geometria y repinta todo.
 * ==================================================================== */
static volatile int g_agent_thr_on;        /* hay una mision en marcha en el hilo del agente */
static volatile int g_agent_thr_done;      /* la mision termino: el bucle principal cierra el turno */
static volatile uint32_t g_agent_tid;
static volatile int g_gui_loop_on;         /* el bucle principal de la GUI esta corriendo */
static volatile int g_gui_req, g_gui_grant; static int g_gui_depth;
static char g_agent_mission[SOMA_AGENT_CMD_MAX];
static char *g_chat_mis; static const char *g_agent_mis_ptr;   /* SOMA_285_CHAT: la mision del chat (sin el limite de 256 del orbe) */
static int gui_in_agent_thread(void) { struct tcb *t = thread_current(); return g_agent_thr_on && t && t->tid == g_agent_tid; }
/* SOMA_809_TURNO_QUIEN: mientras un hilo tiene el turno de pantalla, el escritorio espera (no responde al raton). Se apunta el turno
 * mas largo: cuanto, el hilo, desde donde se pidio (la direccion: addr2line -f -e build/x86_64/soma.elf 0x...) y, si era el agente,
 * su mision. 'escritorio latencia' lo dice */
uint32_t gui_turno_max_ms, gui_turno_n, gui_turno_lentos; uintptr_t gui_turno_desde; char gui_turno_hilo[32], gui_turno_mision[72];
static uint64_t g_turno_t0[2]; static uintptr_t g_turno_ra[2];
static void gui_turno_empieza(int k, uintptr_t ra) { g_turno_t0[k] = timer_get_uptime_ms(); g_turno_ra[k] = ra; }
static void gui_turno_acaba(int k)
{
    uint64_t t0 = g_turno_t0[k]; if (!t0) return;
    uint32_t d = (uint32_t)(timer_get_uptime_ms() - t0); g_turno_t0[k] = 0;
    gui_turno_n++; if (d >= 100u) gui_turno_lentos++;
    if (d <= gui_turno_max_ms) return;
    gui_turno_max_ms = d; gui_turno_desde = g_turno_ra[k];
    struct tcb *t = thread_current(); int i = 0;
    if (t) for (; i < 31 && t->name[i]; ++i) gui_turno_hilo[i] = t->name[i];
    gui_turno_hilo[i] = 0;
    i = 0;
    if (k == 0) { const char *m = g_agent_mis_ptr ? g_agent_mis_ptr : g_agent_mission; for (; m && i < 71 && m[i]; ++i) gui_turno_mision[i] = m[i]; }
    gui_turno_mision[i] = 0;
}
static int gui_enter_ra(uintptr_t ra)
{
    if (!gui_in_agent_thread() || !g_gui_loop_on) return 0;
    if (g_gui_depth++ > 0) return 1;
    g_gui_req = 1;
    gui_despierta();                                             /* SOMA_560_ESCRITORIO_ESPERA */
    for (uint32_t i = 0; !g_gui_grant && g_gui_loop_on && i < 60000u; i++) thread_sleep(1);
    gui_turno_empieza(0, ra);                                    /* SOMA_809: desde aqui el escritorio espera */
    return 1;
}
int gui_enter(void) { return gui_enter_ra((uintptr_t)__builtin_return_address(0)); }
/* SOMA_810_TURNO_CORTO: esperar sin tener la pantalla. Si el hilo del agente tiene el turno (y no anidado), lo devuelve mientras
 * espera ms y luego lo vuelve a pedir: el escritorio sigue vivo. Para esperas en las que el agente no dibuja (que cargue una pagina) */
static void gui_turno_respira(uint32_t ms)
{
    if (!gui_in_agent_thread() || g_gui_depth != 1 || !g_gui_grant || !g_gui_loop_on) { thread_sleep(ms); return; }
    uintptr_t ra = g_turno_ra[0];
    gui_turno_acaba(0);
    g_gui_req = 0;
    while (g_gui_grant && g_gui_loop_on && g_agent_thr_on) thread_sleep(1);
    thread_sleep(ms);
    g_gui_req = 1;
    gui_despierta();
    for (uint32_t i = 0; !g_gui_grant && g_gui_loop_on && i < 60000u; i++) thread_sleep(1);
    gui_turno_empieza(0, ra);
}
void gui_leave(int tok)
{
    if (!tok) return;
    if (--g_gui_depth > 0) return;
    gui_turno_acaba(0);                                          /* SOMA_809 */
    g_gui_req = 0;
    while (g_gui_grant && g_gui_loop_on && g_agent_thr_on) thread_sleep(1);   /* SOMA_248_DOC: que el bucle lo vea antes de volver a pedir */
}
/* SOMA_248_DOC: turno de pantalla para CUALQUIER hilo (el del agente, ordenes lentas del terminal, trabajos de fondo). Lo usan quienes
 * dibujan fuera de la pantalla con fb_target_begin (motor de documentos), que cambia el destino de todo el dibujo. En el hilo de la GUI
 * o sin GUI no hace nada. gui_enter() sigue siendo solo para el hilo del agente (no frena a los demas hilos que escriben archivos). */
static volatile uint32_t g_turn_gui_tid, g_turn_tid; static volatile int g_turn_req, g_turn_grant; static int g_turn_depth;
int gui_turn_begin(void)
{
    if (!g_gui_loop_on) return 0;
    if (gui_in_agent_thread()) return gui_enter_ra((uintptr_t)__builtin_return_address(0));   /* SOMA_809: quien lo pidio de verdad */
    struct tcb *t = thread_current();
    if (!t || t->tid == g_turn_gui_tid) return 0;
    if (g_turn_tid == t->tid) { g_turn_depth++; return 2; }
    while (!__sync_bool_compare_and_swap(&g_turn_tid, 0u, t->tid)) { if (!g_gui_loop_on) return 0; thread_sleep(1); }
    g_turn_depth = 1; g_turn_req = 1;
    gui_despierta();                                             /* SOMA_560_ESCRITORIO_ESPERA */
    for (uint32_t i = 0; !g_turn_grant && g_gui_loop_on && i < 60000u; i++) thread_sleep(1);
    gui_turno_empieza(1, (uintptr_t)__builtin_return_address(0));   /* SOMA_809 */
    return 2;
}
void gui_turn_end(int tok)
{
    if (tok != 2) { gui_leave(tok); return; }
    if (--g_turn_depth > 0) return;
    gui_turno_acaba(1);                                          /* SOMA_809 */
    g_turn_req = 0;
    while (g_turn_grant && g_gui_loop_on) thread_sleep(1);
    g_turn_tid = 0;
}
static void gui_turn_service(void)              /* bucle principal, punto seguro */
{
    if (!g_turn_req) return;
    g_turn_grant = 1;
    while (g_turn_req && g_gui_loop_on) thread_sleep(1);
    g_turn_grant = 0;
}
#include "agent_ruta.h"                                       /* SOMA_497_PANTALLA: ar_pantalla */
#include "agentes_reg.h"                                     /* SOMA_726_JUGADOR */
static void pantalla_run(const char *mision, int modo);       /* SOMA_497_PANTALLA: gui_pantalla.c */
static void pantalla_guarda(void);
static int g_pan_modo;                                         /* la mision que va al hilo mira la pantalla (ar_pantalla) */
static void agent_thread_main(void *arg)
{
    (void)arg;
    const char *m = g_agent_mis_ptr ? g_agent_mis_ptr : g_agent_mission;
    extern int md_app_jugador_crea(const char *frase, char *out, uint32_t max);
    if (g_pan_modo) pantalla_run(m, g_pan_modo);               /* SOMA_497_PANTALLA */
    else if (md_app_jugador_crea(m, agent_last_response, AGENT_RESP_MAX)) {   /* SOMA_726_JUGADOR: un juego de Mega Drive, al Programador en su lenguaje */
        agentes_reg_mision(m); agentes_reg_fase("jugador"); agentes_reg_fase("programador"); agentes_reg_fin(agent_last_response);
    }
    else if (ar_navega(m)) {                                    /* SOMA_1027_PESTANAS: lo que se le pide a SOMA para el navegador lo hace el navegador, en autonomo, y aqui vuelve lo que cuente */
        extern int browser_haz_soma(const char *encargo, char *out, uint32_t max);
        agentes_reg_mision(m); agentes_reg_fase("navegador"); (void)browser_haz_soma(m, agent_last_response, AGENT_RESP_MAX); agentes_reg_fin(agent_last_response);
    }
    else agent_run("soma", m);
    g_agent_thr_done = 1;
}
/* antes de dar una mision al hilo (hilo de la GUI): si mira la pantalla y el panel no esta abierto, se copia ahora (con el panel, ya
 * se copio al abrirlo: lo que habia debajo) */
static void pantalla_prepara(const char *mision)
{
    int pan = ar_pantalla(mision);
    g_pan_modo = ar_compuesta(mision) ? 0 : pan;                  /* SOMA_646_ORQUESTA: con varias tareas la orquesta el modelo (mirar pantalla) */
    if (pan && !hzp_abierto) pantalla_guarda();
}

/* ====================================================================
 * SOMA_496_COLA: la cola de peticiones (src/agent/cola.c). Lo que se pide desde el orbe o el panel mientras SOMA trabaja se apunta y
 * empieza solo al acabar lo anterior. "Pausar y hacer esta": la mision en marcha se para en su proximo punto seguro (entre dos
 * ordenes del agente, sin la pantalla cogida: ahi no tiene nada a medias) y queda en la cola con los pasos ya hechos; la nueva va
 * delante y, al terminar, la pausada se reanuda con esos pasos como contexto. Un dibujo no hace falta pararlo: lo pinta Paint por su
 * cuenta, asi que el agente lo deja alli (sigue en paralelo, "en segundo plano") y queda libre. La cola la toca solo este hilo (el del
 * escritorio); el del agente deja los pasos en un anillo (cola_anillo) y la orden "agentes cola quita" pide por cola_pide_quitar.
 * ==================================================================== */
#include "cola.h"
#include "llm.h"
#include "llm_proto.h"
#define COLA_NUCLEO 1                          /* misiones a la vez en el agente (agent.c guarda su estado en globales) */
static int g_cola_ok;
static uint32_t g_cola_id;                     /* la tarea de la cola que lleva el agente (0: una del chat o del maquetador) */
static char *g_cola_mis;                       /* el texto que se le dio (con lo hecho, si se reanuda) */
static volatile int g_pausa_pedida, g_pausa_en_punto; static int g_pausa_matada;
static uint32_t g_cola_fondo_id;               /* el dibujo que sigue en Paint por su cuenta */
static uint64_t g_cola_libre_ms;               /* cuando quedo libre el agente: la siguiente espera un poco (se ve la respuesta) */
#define COLA_ANILLO 16
static char g_cola_anillo[COLA_ANILLO][120]; static volatile uint32_t g_anillo_ini, g_anillo_fin;
/* carriles del modelo activo: un proveedor en la nube con clave atiende varias peticiones a la vez (2); un servidor local, las ranuras
 * que se le hayan dado (llama.cpp --parallel N), declaradas en /etc/cola.conf con "ranuras=N" (1 si no se dice) */
static void cola_lee_carriles(void)
{
    const struct llm_conf *lc = llm_conf_get();
    int ranuras = 1, nubes = 0;
    if (lc && (lc->prov == LLM_OPENAI || lc->prov == LLM_CLAUDE || lc->prov == LLM_GEMINI) && lc->key[lc->prov][0]) { nubes = 1; ranuras = 0; }
    else if (lc && lc->prov == LLM_LOCAL) {
        char b[96]; int n = vfs_read("/etc/cola.conf", b, sizeof b - 1);
        if (n > 0) {
            b[n] = 0;
            for (int i = 0; i + 8 < n; i++) if (b[i] == 'r' && b[i + 1] == 'a' && b[i + 2] == 'n' && b[i + 3] == 'u' && b[i + 4] == 'r' && b[i + 5] == 'a' && b[i + 6] == 's' && b[i + 7] == '=') {
                int v = 0; for (int k = i + 8; k < n && b[k] >= '0' && b[k] <= '9' && v < 100; k++) v = v * 10 + (b[k] - '0');
                if (v > 0) ranuras = v;
                break;
            }
        }
    }
    cola_carriles_sis = cola_carriles(ranuras, nubes);
}
static struct cola *cola_g(void) { if (!g_cola_ok) { cola_inicia(&cola_sis); g_cola_ok = 1; cola_nucleo_sis = COLA_NUCLEO; } return &cola_sis; }
static int cola_carriles_ahora(void) { int k = cola_carriles_sis < COLA_NUCLEO ? cola_carriles_sis : COLA_NUCLEO; return k < 1 ? 1 : k; }

/* desde gui_fase_orden (gui_prompter.c), en el hilo del agente, antes de cada orden: aqui se puede pausar */
static void cola_punto_seguro(const char *linea)
{
    if (!gui_in_agent_thread()) return;
    struct tcb *t = thread_current();
    if (g_pausa_pedida && g_gui_depth == 0 && !(t && g_turn_tid == t->tid)) {
        g_pausa_en_punto = 1;
        for (;;) thread_sleep(50);              /* el escritorio termina este hilo aqui (cola_tick): no queda nada a medias */
    }
    if (!g_cola_id || !linea || !*linea) return;
    uint32_t f = g_anillo_fin;
    if (f - g_anillo_ini >= COLA_ANILLO) return;            /* lleno: el escritorio va atrasado, se pierde este paso */
    char *d = g_cola_anillo[f % COLA_ANILLO]; uint32_t k = 0;
    while (linea[k] && linea[k] != '\n' && k + 1 < sizeof g_cola_anillo[0]) { d[k] = linea[k]; k++; }
    d[k] = 0;
    __sync_synchronize(); g_anillo_fin = f + 1;
}
static void cola_vacia_anillo(void)
{
    struct cola *c = cola_g();
    while (g_anillo_ini != g_anillo_fin) {
        uint32_t i = g_anillo_ini;
        int q = cola_busca(c, g_cola_id);
        if (q >= 0) cola_paso(c, q, g_cola_anillo[i % COLA_ANILLO]);
        __sync_synchronize(); g_anillo_ini = i + 1;
    }
}
/* arranca en el hilo del agente la tarea i de la cola (el agente esta libre). 1 si ha salido */
static int cola_arranca(int i)
{
    struct cola *c = cola_g();
    if (i < 0 || i >= c->n || g_agent_thr_on || !g_gui_loop_on) return 0;
    cola_lee_carriles();
    uint32_t cap = COLA_TXT + COLA_HECHO + 300;
    char *m = (char *)kmalloc(cap);
    if (!m) return 0;
    (void)cola_mision(c, i, m, cap);
    if (g_cola_mis) kfree(g_cola_mis);
    g_cola_mis = m;
    struct cola_t *t = &c->t[i];
    int reanuda = t->est == CT_PAUSADA;
    log_add(agent_log, &agent_log_count, "user> ", t->txt, COLOR_CYAN, 76);
    her_begin_turn(t->txt);
    agent_global_scroll = 0; her_prev_len = 0; her_pulse = 0; agent_last_response[0] = '\0';
    g_anillo_ini = g_anillo_fin = 0;
    g_agent_thr_done = 0; g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;
    g_agent_mis_ptr = m;
    pantalla_prepara(t->txt);                                   /* SOMA_497_PANTALLA */
    her_agent_busy = 1; g_agent_thr_on = 1;
    struct tcb *at = thread_create("soma_agente", agent_thread_main, 0);
    if (!at) { g_agent_thr_on = 0; her_agent_busy = 0; g_agent_mis_ptr = 0; return 0; }
    g_agent_tid = at->tid; thread_set_owner(at, ACCT_AGENT);
    g_cola_id = t->id;
    cola_estado(c, i, CT_MARCHA, timer_get_uptime_ms());
    {   char cor[96], msg[160]; uint32_t p = 0; cola_corto(t->txt, cor, sizeof cor, 40);
        const char *pre = reanuda ? "Sigo con \302\253" : "Empiezo con \302\253";
        while (*pre && p + 1 < sizeof msg) msg[p++] = *pre++;
        for (const char *q = cor; *q && p + 4 < sizeof msg; q++) msg[p++] = *q;
        msg[p++] = (char)0xC2; msg[p++] = (char)0xBB; msg[p] = 0;
        clip_toast_ms(msg, 2500u); }
    return 1;
}
/* la mision que acaba de terminar (agent_turn_finish, antes de limpiar): a la cola lo que le toca */
static void cola_turno_fin(void)
{
    struct cola *c = cola_g();
    cola_vacia_anillo();
    int i = g_cola_id ? cola_busca(c, g_cola_id) : -1;
    uint64_t now = timer_get_uptime_ms();
    if (i >= 0) {
        int est = c->t[i].est;
        const char *r = agent_last_response;
        int detenida = r[0] == 'M' && r[1] == 'i' && r[2] == 's' && r[3] == 'i';   /* "Mision detenida." (Esc o Parar) */
        if (g_pausa_matada && est == CT_PAUSANDO) cola_estado(c, i, CT_PAUSADA, now);
        else if (est == CT_FONDO) { }                                         /* sigue en Paint */
        else if (detenida) cola_quita(c, i);
        else cola_fin(c, i, 1, r, now);
    }
    g_cola_libre_ms = g_pausa_matada || (i >= 0 && c->t[i].est == CT_FONDO) ? 0 : now;   /* se paro para hacer otra: esa, ya */
    g_cola_id = 0; g_pausa_pedida = 0; g_pausa_en_punto = 0; g_pausa_matada = 0;
}
/* lo que se pide con SOMA ocupada: a la cola. Devuelve el numero (id) o 0 si esta llena */
static uint32_t cola_apunta(const char *txt)
{
    struct cola *c = cola_g();
    int i = cola_mete(c, txt, timer_get_uptime_ms());
    return i >= 0 ? c->t[i].id : 0;
}
/* "pausar la actual y hacer esta": 2 = el dibujo se queda en Paint y esta empieza ya; 1 = se pausara en su proximo punto seguro
 * (la nueva va la primera de la cola); 0 = no se puede pausar (va la primera de la cola); -1 = la cola esta llena */
static int cola_pausa_y_haz(const char *txt)
{
    struct cola *c = cola_g();
    int j = cola_mete(c, txt, timer_get_uptime_ms());
    if (j < 0) return -1;
    cola_delante(c, j);
    int i = g_cola_id ? cola_busca(c, g_cola_id) : -1;
    if (!g_agent_thr_on || g_agent_thr_done || i < 0) return 0;
    if (cola_dibujo(c->t[i].txt) && paint_ia_slot() >= 0) {                  /* lo pinta Paint: el agente solo espera */
        cola_estado(c, i, CT_FONDO, timer_get_uptime_ms());
        g_cola_fondo_id = c->t[i].id;
        (void)thread_kill(g_agent_tid);
        g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;
        const char *m = "El dibujo sigue en Paint por su cuenta; mientras, atiendo lo que me acabas de pedir.";
        uint32_t k = 0; while (m[k] && k + 1 < sizeof agent_last_response) { agent_last_response[k] = m[k]; k++; } agent_last_response[k] = 0;
        g_agent_thr_done = 1;
        g_cola_libre_ms = 0;
        return 2;
    }
    cola_estado(c, i, CT_PAUSANDO, timer_get_uptime_ms());
    g_pausa_pedida = 1;
    return 1;
}
/* cada vuelta del bucle del escritorio y del panel. espera_ms: lo que se espera antes de arrancar la siguiente. 1 = algo cambio */
static int cola_tick(uint32_t espera_ms)
{
    struct cola *c = cola_g();
    uint32_t v0 = c->ver;
    uint64_t now = timer_get_uptime_ms();
    cola_vacia_anillo();
    if (cola_pide_quitar) {                                               /* "agentes cola quita N" / "vacia" */
        uint32_t id = cola_pide_quitar; cola_pide_quitar = 0;
        for (int i = c->n - 1; i >= 0; i--) {
            int est = c->t[i].est;
            if (est == CT_MARCHA || est == CT_PAUSANDO || est == CT_FONDO) continue;
            if (id == 0xFFFFFFFFu || c->t[i].id == id) cola_quita(c, i);
        }
    }
    if (g_pausa_en_punto && g_agent_thr_on && !g_agent_thr_done) {       /* llego a su punto seguro: se para aqui */
        (void)thread_kill(g_agent_tid);
        g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;
        const char *m = "En pausa: sigo despu\303\251s con esto, en cuanto acabe lo que me acabas de pedir.";
        uint32_t k = 0; while (m[k] && k + 1 < sizeof agent_last_response) { agent_last_response[k] = m[k]; k++; } agent_last_response[k] = 0;
        g_pausa_matada = 1; g_pausa_en_punto = 0; g_pausa_pedida = 0;
        g_agent_thr_done = 1;
        g_cola_libre_ms = 0;
    }
    if (g_cola_fondo_id) {                                                /* el dibujo que sigue en Paint */
        int i = cola_busca(c, g_cola_fondo_id);
        if (i < 0) g_cola_fondo_id = 0;
        else if (paint_ia_slot() < 0) {
            char m[200]; int st = paint_ia_estado(m, sizeof m);
            char r[300]; uint32_t p = 0;
            const char *a = st == -1 ? "No se ha podido terminar el dibujo: " : "Dibujo terminado en Paint: ";
            while (*a && p + 1 < sizeof r) r[p++] = *a++;
            for (const char *q = m; *q && p + 1 < sizeof r; q++) r[p++] = *q;
            r[p] = 0;
            cola_fin(c, i, st != -1, r, now);
            g_cola_fondo_id = 0;
        }
    }
    if (!g_agent_thr_on && g_gui_loop_on && cola_pendientes(c) && now - g_cola_libre_ms >= espera_ms) {
        int i = cola_siguiente(c, cola_carriles_ahora());
        if (i >= 0) (void)cola_arranca(i);
    }
    return c->ver != v0;
}
/* cierre del turno (lo hace el bucle principal) */
/* SOMA_646_ORQUESTA: misiones pedidas desde la Terminal. Lo que SOMA va diciendo (avisos) y su respuesta (la salida de la orden que
 * ejecuto, la lista de archivos, el texto del modelo...) se escriben en la sesion de la Terminal que la pidio, no solo en el panel. */
static int g_term_mis_slot = -1;                /* sesion de la Terminal que espera la mision en marcha (-1: ninguna) */
static uint64_t g_term_mis_t0;                  /* SOMA_649_TERMINAL_VIVA: cuando empezo */
static int term_mis_slot_ok(int s) { return s == 0 || (s > 0 && s < 16 && her_term_sessions[s].used); }
static void term_mis_linea(const char *l)
{
    if (g_term_mis_slot < 0) return;
    if (!term_mis_slot_ok(g_term_mis_slot)) { g_term_mis_slot = -1; return; }
    int old = her_term_live;
    (void)term_ui_select(g_term_mis_slot);
    term_print(l);
    (void)term_ui_select(old > 0 ? old : 0);
}
/* una respuesta de SOMA en la terminal: "[Razonamiento]: ... [Dictamen]: ...", "[LCM] -> orden\nsalida" o texto (Markdown sencillo) */
static void term_mis_texto(const char *t, int atenuado)
{
    static char ln[240];
    if (!atenuado && t && *t) {                                          /* SOMA_665_AVISOS: el Markdown de SOMA, con formato (664) */
        static char md[8192];
        if (tc_md_terminal(t, md, sizeof md)) {
            for (const char *z = md; *z; ) {
                const char *e = z; while (*e && *e != '\n') e++;
                uint32_t k = 0; while (z < e && k + 1 < sizeof ln) ln[k++] = *z++;
                ln[k] = 0; term_mis_linea(ln);
                z = *e ? e + 1 : e;
            }
            return;
        }
    }
    while (t && *t) {
        uint32_t k = 0, pre = 0;
        if (atenuado) { const char *a = "\033[1;30m"; while (a[k]) { ln[k] = a[k]; k++; } pre = k; }
        const char *e = t; while (*e && *e != '\n') e++;
        const char *a = t;
        if (e - a >= 3 && a[0] == '`' && a[1] == '`' && a[2] == '`') { t = *e ? e + 1 : e; continue; }   /* vallas de codigo */
        int cab = 0; while (a < e && *a == '#') { a++; cab = 1; }
        if (cab) { while (a < e && *a == ' ') a++; const char *b = "\033[1;36m"; for (uint32_t i = 0; b[i] && k + 1 < sizeof ln; i++) ln[k++] = b[i]; }
        for (; a < e && k + 12 < sizeof ln; a++) {
            if (a[0] == '*' && a + 1 < e && a[1] == '*') { a++; continue; }                         /* **negrita** -> negrita */
            if (a[0] == '`') continue;                                                               /* `codigo` -> codigo */
            ln[k++] = *a;
        }
        if (cab || atenuado) { const char *z = "\033[0m"; for (uint32_t i = 0; z[i] && k + 1 < sizeof ln; i++) ln[k++] = z[i]; }
        ln[k] = 0;
        term_mis_linea(k > pre ? ln : "");
        if (a < e) { t = a; continue; }                                                              /* linea muy larga: sigue */
        t = *e ? e + 1 : e;
    }
}
static void term_mis_respuesta(const char *r)
{
    if (!r || !*r) { term_mis_linea("SOMA: hecho."); return; }
    static const char tr[] = "[Razonamiento]:\n", td[] = "\n\n[Dictamen]:\n";
    const char *d = 0;
    for (const char *q = r; *q; q++) { uint32_t i = 0; while (td[i] && q[i] == td[i]) i++; if (!td[i]) { d = q; break; } }
    if (d) {
        const char *ra = r; uint32_t i = 0; while (tr[i] && ra[i] == tr[i]) i++;
        if (!tr[i]) ra += i;
        static char razon[600]; uint32_t k = 0;
        while (ra < d && k + 1 < sizeof razon) razon[k++] = *ra++;
        razon[k] = 0;
        if (razon[0] == '[') term_mis_texto(razon, 1);                    /* la orden que se ejecuto, atenuada */
        term_mis_texto(d + sizeof td - 1, 0);
        return;
    }
    if (r[0] == '[' && r[1] == 'L' && r[2] == 'C' && r[3] == 'M' && r[4] == ']') {              /* "[LCM] -> orden\nsalida" */
        const char *e = r; while (*e && *e != '\n') e++;
        static char l1[240]; uint32_t k = 0; const char *a = "\033[1;30m"; while (*a) l1[k++] = *a++;
        for (const char *q = r; q < e && k + 8 < sizeof l1; q++) l1[k++] = *q;
        a = "\033[0m"; while (*a && k + 1 < sizeof l1) l1[k++] = *a++;
        l1[k] = 0; term_mis_linea(l1);
        term_mis_texto(*e ? e + 1 : e, 0);
        return;
    }
    term_mis_texto(r, 0);
}

/* SOMA_671_CONFIRMA: lo que SOMA propuso y no se puede deshacer, preguntado en la Terminal */
extern int shell_confirma_on;
static void term_mis_pregunta(void)
{
    extern const char *shell_confirma_pendiente(const char **motivo);
    shell_confirma_on = 0;
    const char *m = 0, *o = shell_confirma_pendiente(&m);
    { extern int lcm_hay_pendiente(void);                                /* SOMA_678_DIARIO: el LCM pregunto ("Voy a reiniciar. ¿Lo hago?") */
      if (!o && lcm_hay_pendiente() && g_term_mis_slot >= 0) { term_set_prompt(g_term_mis_slot, "\302\277Lo hago? (s/n) "); return; } }
    if (!o || g_term_mis_slot < 0) return;
    static char l[700]; uint32_t q = 0;
    soma_str_put(l, sizeof l, &q, "\033[1;33mSOMA quiere hacer:\033[0m "); soma_str_put(l, sizeof l, &q, o);
    term_mis_linea(l);
    q = 0; soma_str_put(l, sizeof l, &q, "\033[1;30m  ("); soma_str_put(l, sizeof l, &q, m && *m ? m : "no se puede deshacer");
    soma_str_put(l, sizeof l, &q, ")\033[0m"); term_mis_linea(l);
    term_set_prompt(g_term_mis_slot, "\302\277Lo hago? (s/n) ");
}

static void agent_turn_finish(void)
{
    const uint32_t wrap = 76;
    if (g_term_mis_slot >= 0) {                                 /* SOMA_646_ORQUESTA: la respuesta, en la terminal que la pidio */
        term_mis_respuesta(agent_last_response);
        term_mis_pregunta();                                    /* SOMA_671_CONFIRMA */
        if (current_app != APP_TERMINAL_SHELL && timer_get_uptime_ms() - g_term_mis_t0 >= 5000u) clip_toast("Terminal: SOMA ha terminado lo que le pediste");   /* SOMA_665_AVISOS */
        {   uint32_t sg = (uint32_t)((timer_get_uptime_ms() - g_term_mis_t0) / 1000u);   /* SOMA_649_TERMINAL_VIVA: cuanto ha tardado */
            if (sg >= 3) { char l[64]; uint32_t q = 0; soma_str_put(l, sizeof l, &q, "\033[1;30m(");
                soma_str_put_dec(l, sizeof l, &q, sg); soma_str_put(l, sizeof l, &q, " s)\033[0m"); term_mis_linea(l); } }
        term_mis_linea("");
        g_term_mis_slot = -1;
    }
    cola_turno_fin();                                           /* SOMA_496_COLA */
    her_agent_busy = 0;
    agentes_reg_fin(agent_last_response);                       /* SOMA_338_AGENTES: si se detuvo, agent_run no llego a cerrarla */
    (void)chat_agente_fin(agent_last_response);                 /* SOMA_285_CHAT: si el turno era del chat, la respuesta va a su conversacion */
    g_agent_mis_ptr = 0;
    her_finish_turn(agent_last_response);
    if (agent_last_response[0] != '\0')
        log_add(agent_log, &agent_log_count, "[soma]: ", agent_last_response, 0x0034D399, wrap);
    else
        log_add(agent_log, &agent_log_count, "[soma]: ", "Mision ejecutada en hardware.", 0x0034D399, wrap);
    agent_global_scroll = 0;
    g_agent_thr_on = 0; g_agent_thr_done = 0; g_gui_depth = 0; g_gui_req = 0; g_gui_grant = 0;
}
int gui_is_running(void) { return g_gui_loop_on; }   /* PARCHE 097 */
/* SOMA_266_AVISO: el aviso del LCM antes de ir al modelo de lenguaje (src/agent/agent.c). Desde el hilo del agente: se lee en voz alta
 * si Ajustes > Voz lo tiene activado (la respuesta de verdad corta la lectura), y con la pantalla cedida un momento se pone en la
 * conversacion y en el orbe, que siguen trabajando. Sin escritorio, nada (el aviso ya salio por el terminal). */
void gui_aviso(const char *texto);
#if defined(__x86_64__)
/* SOMA_330_RESPUESTA_PRIMERO: el aviso hablado espera un poco. Si la respuesta llega antes (lo normal con un modelo rapido), no se
 * dice: la respuesta tiene prioridad sobre cualquier muletilla. Tampoco se repite la misma frase si se dijo hace poco: en una
 * conversacion seguida, "se lo paso al modelo de IA" no se oye en cada pregunta. En el orbe y en la conversacion sale siempre. */
#define AVISO_ESPERA_MS 2500u
#define AVISO_REPETIR_MS 120000u
static volatile uint32_t g_av_gen;
static char g_av_txt[900];
static uint64_t g_av_dicho_t; static uint32_t g_av_dicho_h;
static uint32_t av_huella(const char *s) { uint32_t h = 2166136261u; for (uint32_t i = 0; s[i] && i < 48; ++i) h = (h ^ (uint8_t)s[i]) * 16777619u; return h; }
static void aviso_voz(void *arg)
{
    uint32_t gen = (uint32_t)(uintptr_t)arg, seq0 = voz_reply_seq();
    for (uint32_t t = 0; t < AVISO_ESPERA_MS; t += 20) {
        thread_sleep(20);
        if (gen != g_av_gen || !g_agent_thr_on || g_agent_thr_done || voz_reply_seq() != seq0) return;   /* ya hay respuesta */
    }
    uint64_t ahora = timer_get_uptime_ms(); uint32_t h = av_huella(g_av_txt);
    if (h == g_av_dicho_h && ahora - g_av_dicho_t < AVISO_REPETIR_MS) return;                             /* la misma, hace poco */
    g_av_dicho_h = h; g_av_dicho_t = ahora;
    (void)voz_speak_reply(g_av_txt);
}
#endif
void gui_aviso(const char *texto)
{
    if (!texto || !*texto || !g_gui_loop_on) return;
#if defined(__x86_64__)
    {
        uint32_t k = 0; while (texto[k] && k + 1 < sizeof g_av_txt) { g_av_txt[k] = texto[k]; k++; }
        g_av_txt[k] = 0;
        uint32_t gen = ++g_av_gen;
        (void)thread_create("aviso_voz", aviso_voz, (void *)(uintptr_t)gen);
    }
#endif
    int tok = gui_enter();
    if (!tok) return;
    const uint32_t wrap = 76;
    if (g_term_mis_slot >= 0) {                                 /* SOMA_646_ORQUESTA: tambien en la terminal que la pidio */
        static char l[960]; uint32_t k = 0; const char *a = "\033[1;33mSOMA:\033[0m ";
        while (*a && k + 1 < sizeof l) l[k++] = *a++;
        for (uint32_t i = 0; texto[i] && k + 1 < sizeof l; i++) l[k++] = texto[i];
        l[k] = 0; term_mis_linea(l);
    }
    log_add(agent_log, &agent_log_count, "[soma]: ", texto, 0x00FBBF24, wrap);
    her_aviso(texto);
    gui_leave(tok);
}
int gui_agent_busy(void) { return g_agent_thr_on; }
/* SOMA_334_ORBE_MD: pone un texto (Markdown) en el orbe desde cualquier hilo ("orbe <archivo.md>"): con el turno de pantalla */
int gui_orbe_texto(const char *texto)
{
    if (!texto || !*texto || !g_gui_loop_on) return 0;
    int tok = gui_turn_begin();
    if (!tok) return 0;
    her_aviso(texto);
    gui_turn_end(tok);
    return 1;
}

/* SOMA_256: detener la mision en marcha. El hilo del agente se mata (thread_kill cierra sus conexiones TCP y suelta sus cerrojos; el
 * cambio de hilo es cooperativo, asi que no queda a medias dentro del montón) y el bucle principal cierra el turno como si hubiera
 * terminado, con el mensaje "Mision detenida.". Si estaba hablando (habla texto) se para primero la lectura. Solo desde el hilo de la GUI.
 * Pierde los buferes de trabajo del agente (~200 KiB) y puede dejar a medias un archivo que estuviera escribiendo. */
int gui_agent_cancel(void)
{
    if (!g_agent_thr_on) return 0;
    if (!g_agent_thr_done) {
#if defined(__x86_64__)
        if (voz_speaking()) { voz_speak_stop(); for (int i = 0; i < 400 && voz_speaking(); i++) thread_sleep(1); }
#endif
        (void)thread_kill(g_agent_tid);
        g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;               /* si estaba pidiendo la pantalla, el bucle no debe esperarle */
        const char *m = "Misi\303\263n detenida.";
        uint32_t k = 0; while (m[k] && k + 1 < sizeof agent_last_response) { agent_last_response[k] = m[k]; k++; }
        agent_last_response[k] = '\0';
        g_agent_thr_done = 1;
    }
    return 1;
}
/* Esc: para la lectura en voz alta si suena; si no, y con el escritorio / el orbe en foco, la mision del agente. 1 = lo ha usado. */
static int her_stop_escape(int agent_ok)
{
#if defined(__x86_64__)
    if (voz_speaking()) { voz_speak_stop(); clip_toast("Lectura detenida"); return 1; }
#endif
    if (agent_ok && g_agent_thr_on) { gui_agent_cancel(); clip_toast("Mision detenida"); return 1; }
    return 0;
}

/* SOMA_175B3: ordenes lentas del terminal (wifi buscar, wifi arrancar; con el 175C wifi conectar y desconectar) en un hilo aparte. Antes se ejecutaban en el hilo de
 * la GUI y el escritorio se quedaba congelado los segundos que dura la busqueda. Su salida se captura en ese hilo y se
 * muestra en el terminal al terminar; mientras, el sistema sigue respondiendo. Una a la vez. */
static volatile int tbg_state;                 /* 0 libre, 1 en marcha, 2 terminada (falta mostrarla) */
static char tbg_cmd[256], tbg_out[4096];
static char *tbg_cap; static uint32_t tbg_n;
enum { TBG_CAP = 64 * 1024 };
static volatile int tbg_live;                  /* SOMA_237_PYTHON: la orden en marcha es python (salida al momento y entrada viva) */
static int tbg_is_python(const char *c)
{
    while (*c == ' ') c++;
    return c[0] == 'p' && c[1] == 'y' && c[2] == 't' && c[3] == 'h' && c[4] == 'o' && c[5] == 'n' && (c[6] == 0 || c[6] == ' ');
}
static int tbg_is_slow(const char *c)
{
    while (*c == ' ') c++;
    { extern int shell_tuberia_ia(const char *linea); if (shell_tuberia_ia(c)) return 1; }   /* SOMA_656_TUBERIA: el modelo tarda */
    {   static const char *const LARGAS[] = { "comprimir ", "extraer ", 0 };   /* SOMA_659_PROGRESO: con su barra, en segundo plano */
        for (int i = 0; LARGAS[i]; i++) { int k = 0; while (LARGAS[i][k] && c[k] == LARGAS[i][k]) k++; if (!LARGAS[i][k]) return 1; } }
    if (tbg_is_python(c)) return 1;                                                             /* SOMA_237: python tarda lo que tarde el script */
    if (c[0] == 'd' && c[1] == 'o' && c[2] == 'c' && c[3] == 'u' && c[4] == 'm' && c[5] == 'e' && c[6] == 'n' && c[7] == 't' && c[8] == 'o' && c[9] == ' ') {   /* SOMA_248_DOC */
        const char *s = c + 10; while (*s == ' ') s++;
        return !(s[0] == 'a' && s[1] == 'b' && s[2] == 'r' && s[3] == 'i' && s[4] == 'r');                  /* el LLM tarda minutos; abrir es al momento */
    }
    if (c[0] == 't' && c[1] == 'l' && c[2] == 's' && c[3] == ' ') return 1;                     /* SOMA_176A: tls <url> tarda segundos */
    {   /* SOMA_600_IMPRESION: "imprimir usar <ip>" pregunta a la impresora (segundos) */
        static const char IM[] = "imprimir usar "; int k = 0; while (IM[k] && c[k] == IM[k]) k++;
        if (!IM[k]) return 1;
    }
    if (c[0] == 'c' && c[1] == 'a' && c[2] == 'm' && c[3] == ' ') {                            /* SOMA_178_T480S: iniciar, foto y video esperan segundos */
        const char *s = c + 4; while (*s == ' ') s++;
        if (s[0] == 'i' && s[1] == 'n' && s[2] == 'i') return 1;
        if (s[0] == 'f' || s[0] == 'v') return 1;
    }
    if ((c[0] == 'c' && c[1] == 'a' && c[2] == 'p' && c[3] == ' ') || (c[0] == 'c' && c[1] == 'a' && c[2] == 'p' && c[3] == 't' && c[4] == 'u' && c[5] == 'r' && c[6] == 'a' && c[7] == ' ')) {   /* SOMA_179_T480S: foto, video, audio y av esperan segundos */
        const char *s = c + (c[3] == ' ' ? 4 : 8); while (*s == ' ') s++;
        if (s[0] == 'f' || s[0] == 'v' || (s[0] == 'a' && s[1] != 'b') || s[0] == 'i' || s[0] == 'p') return 1;
    }
    if (c[0] == 'm' && c[1] == 'i' && c[2] == 'c' && c[3] == ' ') {                            /* SOMA_177B: nivel, grabar y probar esperan segundos */
        const char *s = c + 4; while (*s == ' ') s++;
        if (s[0] == 'n' || s[0] == 'g' || s[0] == 'p') return 1;
    }
    {   /* SOMA_597_BLUETOOTH_AJUSTES: encender (firmware), buscar, emparejar, olvidar y apagar tardan segundos: en su hilo */
        static const char BT[] = "bluetooth "; int k = 0; while (BT[k] && c[k] == BT[k]) k++;
        if (!BT[k]) { const char *s = c + k; while (*s == ' ') s++; return s[0] == 'e' || s[0] == 'b' || s[0] == 'o' || s[0] == 'a'; }
    }
    if (!(c[0] == 'w' && c[1] == 'i' && c[2] == 'f' && c[3] == 'i' && c[4] == ' ')) return 0;
    c += 5; while (*c == ' ') c++;
    /* buscar, arrancar, conectar y desconectar (SOMA_175C) */
    static const char *const slow[6] = { "buscar", "arrancar", "conectar", "desconectar", "prueba", "ipfija" };   /* SOMA_175C5: prueba */
    for (int i = 0; i < 6; i++) { const char *w = slow[i]; int k = 0; while (w[k] && c[k] == w[k]) k++; if (!w[k] && (c[k] == 0 || c[k] == ' ')) return 1; }
    return 0;
}
static void tbg_main(void *a)
{
    (void)a;
    tbg_out[0] = 0; tbg_n = 0;
    int cap = !console_capture_active();
    if (cap) console_capture_begin(tbg_cap, TBG_CAP, "");
    if (cap && tbg_live) console_capture_live(1);                 /* SOMA_237: el terminal le ira dando lineas */
    dispatch_command(tbg_cmd, tbg_out, sizeof tbg_out);
    if (cap) tbg_n = console_capture_end();
    tbg_state = 2;
}
static uint64_t tbg_t0;                                   /* SOMA_660_BLOQUES: cuando empezo */
static int tbg_start(const char *cmd)
{
    if (tbg_state) return -1;
    tbg_t0 = timer_get_uptime_ms();
    if (!tbg_cap) { tbg_cap = (char *)kmalloc(TBG_CAP); if (!tbg_cap) return -2; }
    uint32_t i = 0; while (cmd[i] && i < sizeof tbg_cmd - 1) { tbg_cmd[i] = cmd[i]; i++; } tbg_cmd[i] = 0;
    tbg_live = tbg_is_python(cmd);
    tbg_state = 1;
    if (!thread_create("term_bg", tbg_main, 0)) { tbg_state = 0; tbg_live = 0; return -3; }
    return 0;
}
/* muestra la salida (sin colores ANSI) linea a linea; 1 si habia algo */
static int tbg_show(void)
{
    const char *show = tbg_out;
    if (!show[0]) {
        uint32_t w = 0, cn = tbg_n;
        for (uint32_t r = 0; r < cn; r++) {
            if (tbg_cap[r] == 27 && r + 1 < cn && tbg_cap[r + 1] == '[') {
                r += 2; while (r < cn && !((tbg_cap[r] >= 'A' && tbg_cap[r] <= 'Z') || (tbg_cap[r] >= 'a' && tbg_cap[r] <= 'z'))) r++;
                continue;
            }
            tbg_cap[w++] = tbg_cap[r];
        }
        tbg_cap[w < TBG_CAP ? w : TBG_CAP - 1] = 0;
        show = tbg_cap;
    }
    int any = 0;
    int es_ayuda = tbg_cmd[0] == 'a' && tbg_cmd[1] == 'y' && tbg_cmd[2] == 'u';
    int es_err = !es_ayuda && ay_es_error(show), primera = 1;        /* SOMA_659_PROGRESO: como en primer plano (655) */
    const char *todo = show;
    while (*show) {
        char line[220]; uint32_t lp = 0;
        if (es_err && primera) { const char *a = "\033[1;31m"; while (*a) line[lp++] = *a++; }
        while (*show && *show != '\n' && lp < sizeof line - 6) { if (*show != '\r') line[lp++] = *show; show++; }
        if (es_err && primera) { const char *a = "\033[0m"; while (*a) line[lp++] = *a++; }
        primera = 0;
        line[lp] = 0; if (*show == '\n') show++;
        if (lp) { term_print(line); any = 1; }
    }
    if (!es_ayuda) term_bloque_fin(es_err, (uint32_t)(timer_get_uptime_ms() - tbg_t0));   /* SOMA_660_BLOQUES */
    if (current_app != APP_TERMINAL_SHELL && timer_get_uptime_ms() - tbg_t0 >= 5000u) {   /* SOMA_665_AVISOS: si se esta en otra ventana */
        static char m[120]; uint32_t q = 0; m[0] = 0;
        soma_str_put(m, sizeof m, &q, es_err ? "Terminal: ha fallado " : "Terminal: ha terminado ");
        for (uint32_t i = 0; tbg_cmd[i] && tbg_cmd[i] != ' ' && q + 2 < sizeof m; i++) m[q++] = tbg_cmd[i];
        m[q] = 0; clip_toast(m);
    }
    if (!es_ayuda && !es_err) { static char sg[300]; if (tc_siguiente(tbg_cmd, todo, sg, sizeof sg)) term_set_sugerencia(sg, 0); }   /* SOMA_663_SIGUIENTE */
    if (es_err) {
        extern void ayuda_anota_error(const char *orden, const char *salida);
        ayuda_anota_error(tbg_cmd, todo);
        term_print("\033[1;30m  (escribe \033[1;33m?\033[1;30m y te explico qu\303\251 ha pasado)\033[0m");
    }
    return any;
}

/* SOMA_237_PYTHON: python en el terminal de la GUI. Mientras corre, lo que imprime sale al momento (las lineas completas; lo que
 * queda sin salto, como ">>> " o "nombre? ", hace de prompt), Intro le da la linea escrita y Esc lo para. */
static char tbg_prompt[96];
static int tbg_ui_slot(void) { return her_tbg_slot > 0 && her_tbg_slot < 16 && her_term_sessions[her_tbg_slot].used ? her_tbg_slot : 0; }
static int tbg_live_here(void) { return tbg_state == 1 && tbg_live && (her_term_live > 0 ? her_term_live : 0) == tbg_ui_slot(); }
static void tbg_emit(const char *p, uint32_t n)              /* una linea (troceada si es larga) en la sesion de python */
{
    char line[200]; uint32_t lp = 0;
    for (uint32_t i = 0; i <= n; ++i) {
        if (i == n || lp == sizeof line - 1) { line[lp] = 0; term_print(line); lp = 0; if (i == n) break; }
        if (p[i] != '\r') line[lp++] = p[i];
    }
}
static int tbg_stream(void)                                  /* 1 = hay que redibujar */
{
    if (!(tbg_state == 1 && tbg_live) || !tbg_cap) return 0;
    uint32_t n = console_capture_len(), last = 0; int changed = 0;
    for (uint32_t i = 0; i < n; ++i) if (tbg_cap[i] == '\n') last = i + 1;
    int old_slot = her_term_live;
    (void)term_ui_select(tbg_ui_slot());
    if (last) {
        uint32_t a = 0;
        for (uint32_t i = 0; i < last; ++i) if (tbg_cap[i] == '\n') { tbg_emit(tbg_cap + a, i - a); a = i + 1; }
        console_capture_consume(last);
        n -= last; changed = 1;
    }
    char pr[96]; uint32_t k = 0;
    for (uint32_t i = 0; i < n && k < sizeof pr - 1; ++i) if (tbg_cap[i] != '\r') pr[k++] = tbg_cap[i];
    pr[k] = 0;
    uint32_t j = 0; while (pr[j] && pr[j] == tbg_prompt[j]) j++;
    if (pr[j] || tbg_prompt[j]) { for (uint32_t i = 0; i <= k; ++i) tbg_prompt[i] = pr[i]; term_set_prompt(tbg_ui_slot(), tbg_prompt); changed = 1; }
    (void)term_ui_select(old_slot > 0 ? old_slot : 0);
    return changed;
}
static int tbg_live_enter(const char *cmd, uint32_t len)      /* Intro en el terminal donde corre python: la linea es para el */
{
    if (!tbg_live_here()) return 0;
    char echo[220]; uint32_t e = 0;
    for (uint32_t i = 0; tbg_prompt[i] && e < sizeof echo - 1; ++i) echo[e++] = tbg_prompt[i];
    for (uint32_t i = 0; i < len && e < sizeof echo - 1; ++i) echo[e++] = cmd[i];
    echo[e] = 0;
    term_print(echo);
    console_capture_consume(console_capture_len());              /* el prompt ya forma parte de la linea mostrada */
    tbg_prompt[0] = 0; term_set_prompt(tbg_ui_slot(), "");
    char line[256]; uint32_t k = 0;
    for (uint32_t i = 0; i < len && k < sizeof line - 1; ++i) line[k++] = cmd[i];
    line[k] = 0;
    if (console_capture_feed(line) < 0) term_print("(python: entrada llena; espera a que lea lo anterior)");
    return 1;
}
/* SOMA_239: el programador pide ejecutar una orden en el Terminal (probar un programa Python: su salida, input() y Esc ahi). */
static char g_term_run_req[160];
void gui_terminal_run(const char *cmd)
{
    uint32_t i = 0; while (cmd && cmd[i] && i < sizeof g_term_run_req - 1) { g_term_run_req[i] = cmd[i]; i++; }
    g_term_run_req[i] = 0;
}
static int tbg_live_stop(void)                                /* Esc: parar python */
{
    if (!tbg_live_here()) return 0;
    (void)shell_python_stop();
    console_capture_feed_eof();
    term_print("^ python detenido (Esc)");
    return 1;
}

static void submit_global_agent_prompt(uint32_t win_x, uint32_t win_y, uint32_t win_w, uint32_t win_h)
{
    (void)win_x; (void)win_y; (void)win_w; (void)win_h;
    if (agent_global_len == 0) return;

    char mission_copy[SOMA_AGENT_CMD_MAX];
    uint32_t n = agent_global_len;
    if (n >= sizeof(mission_copy)) n = sizeof(mission_copy) - 1;
    for (uint32_t i = 0; i < n; ++i) mission_copy[i] = agent_global_cmd[i];
    mission_copy[n] = '\0';

    const uint32_t wrap = 76;
    if (g_agent_thr_on) {   /* PARCHE 091: una mision a la vez. SOMA_496_COLA: lo nuevo se apunta en la cola y empieza al acabar */
        uint32_t id = g_gui_loop_on ? cola_apunta(mission_copy) : 0;
        if (id) {
            log_add(agent_log, &agent_log_count, "user> ", mission_copy, COLOR_CYAN, wrap);
            log_add(agent_log, &agent_log_count, "[soma]: ", "Apuntado en la cola: empiezo en cuanto acabe lo de ahora (agentes cola).", 0x00FBBF24, wrap);
            clip_toast_ms("En la cola: empieza al acabar lo de ahora", 2500u);
            agent_global_len = 0; agent_global_cursor = 0; agent_global_cmd[0] = '\0';
        } else log_add(agent_log, &agent_log_count, "[soma]: ", "Sigo trabajando en la mision anterior y la cola esta llena; espera a que termine.", 0x00FBBF24, wrap);
        if (!hzp_abierto) { her_refresh_all(); fb_present(); }
        return;
    }
    log_add(agent_log, &agent_log_count, "user> ", mission_copy, COLOR_CYAN, wrap);
    her_begin_turn(mission_copy);

    agent_global_len = 0;
    agent_global_cursor = 0;
    agent_global_cmd[0] = '\0';
    agent_global_scroll = 0;
    her_prev_len = 0;
    her_pulse = 0;
    agent_last_response[0] = '\0';

    if (!hzp_abierto) {                                     /* SOMA_484_HZ_PANEL: con el panel abierto lo repinta el panel (sin parpadeo) */
    her_refresh_all();
    fb_present();
    }

    /* PARCHE 091: la mision va a su hilo; si no se puede crear, como antes (bloqueando) */
    if (g_gui_loop_on) {
        {   struct cola *cq = cola_g(); cola_lee_carriles(); int qi = cola_mete(cq, mission_copy, timer_get_uptime_ms());   /* SOMA_496_COLA: en la cola, en marcha */
            if (qi >= 0) { cola_estado(cq, qi, CT_MARCHA, timer_get_uptime_ms()); g_cola_id = cq->t[qi].id; } else g_cola_id = 0;
            g_anillo_ini = g_anillo_fin = 0; }
        for (uint32_t i = 0; i < sizeof(g_agent_mission); i++) { g_agent_mission[i] = mission_copy[i]; if (!mission_copy[i]) break; }
        g_agent_thr_done = 0; g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;
        g_agent_mis_ptr = 0;                                    /* SOMA_285_CHAT */
        pantalla_prepara(mission_copy);                         /* SOMA_497_PANTALLA */
        her_agent_busy = 1; g_agent_thr_on = 1;
        struct tcb *at = thread_create("soma_agente", agent_thread_main, 0);
        if (at) { g_agent_tid = at->tid; thread_set_owner(at, ACCT_AGENT); return; }
        g_agent_thr_on = 0; her_agent_busy = 0;
        if (g_cola_id) { int qi = cola_busca(cola_g(), g_cola_id); cola_quita(cola_g(), qi); g_cola_id = 0; }
    }
    her_anim_start();
    agent_run("soma", mission_copy);
    her_anim_stop();

    her_finish_turn(agent_last_response);

    if (agent_last_response[0] != '\0')
        log_add(agent_log, &agent_log_count, "[soma]: ", agent_last_response, 0x0034D399, wrap);
    else
        log_add(agent_log, &agent_log_count, "[soma]: ", "Mision ejecutada en hardware.", 0x0034D399, wrap);

    agent_global_scroll = 0;
    her_refresh_all();
    fb_present();
}

/* SOMA_646_ORQUESTA: una frase escrita en la Terminal (o "soma <mision>") va al agente como si se escribiera en el panel, y lo que
 * SOMA dice y responde vuelve a esa terminal. Solo desde el hilo de la GUI. 0 = enviada, -1 = el agente esta con otra mision. */
/* SOMA_679_PESTANAS_VIVAS: lo que se pide en una Terminal mientras SOMA hace otra cosa se apunta y se hace despues, en su Terminal */
#define TERM_COLA_N 8
static struct { int slot; char txt[512]; } tmis_cola[TERM_COLA_N];
static int tmis_cola_n;
static int term_mision_en(int slot, const char *m);
static int term_mision(const char *m)
{
    if (!m || !*m) return -2;
    if (g_agent_thr_on || g_term_mis_slot >= 0) {
        if (tmis_cola_n >= TERM_COLA_N) return -1;
        tmis_cola[tmis_cola_n].slot = her_term_live > 0 ? her_term_live : 0;
        uint32_t k = 0; while (m[k] && k + 1 < sizeof tmis_cola[0].txt) { tmis_cola[tmis_cola_n].txt[k] = m[k]; k++; }
        tmis_cola[tmis_cola_n].txt[k] = 0; tmis_cola_n++;
        return 1;
    }
    return term_mision_en(her_term_live > 0 ? her_term_live : 0, m);
}
/* en cada vuelta del bucle: si SOMA esta libre, la siguiente de la cola (en la Terminal que la pidio, si sigue abierta) */
static int term_cola_tick(void)
{
    if (!tmis_cola_n || g_agent_thr_on || g_term_mis_slot >= 0) return 0;
    int slot = tmis_cola[0].slot; static char t[512];
    uint32_t k = 0; while (tmis_cola[0].txt[k] && k + 1 < sizeof t) { t[k] = tmis_cola[0].txt[k]; k++; } t[k] = 0;
    for (int i = 1; i < tmis_cola_n; i++) tmis_cola[i - 1] = tmis_cola[i];
    tmis_cola_n--;
    if (!term_mis_slot_ok(slot)) return 0;
    g_term_mis_slot = slot;
    static char ln[600]; uint32_t q = 0; soma_str_put(ln, sizeof ln, &q, "\033[1;30m(ahora: "); soma_str_put(ln, sizeof ln, &q, t); soma_str_put(ln, sizeof ln, &q, ")\033[0m");
    term_mis_linea(ln);
    g_term_mis_slot = -1;
    (void)term_mision_en(slot, t);
    return 1;
}
static int term_mision_en(int slot, const char *m)
{
    if (!m || !*m) return -2;
    if (g_agent_thr_on) return -1;
    uint32_t n = 0;
    while (m[n] && n + 1 < sizeof agent_global_cmd) { agent_global_cmd[n] = m[n]; n++; }
    agent_global_cmd[n] = 0; agent_global_len = n; agent_global_cursor = n;
    g_term_mis_slot = slot;
    g_term_mis_t0 = timer_get_uptime_ms();
    {   extern void shell_confirma_quita(void); shell_confirma_quita(); shell_confirma_on = 1; }   /* SOMA_671_CONFIRMA */
    submit_global_agent_prompt(0, 0, 0, 0);
    if (!g_agent_thr_on && g_term_mis_slot >= 0) {             /* sin hilo: ya ha terminado aqui mismo */
        term_mis_respuesta(agent_last_response);
        term_mis_pregunta();
        g_term_mis_slot = -1;
    }
    return 0;
}

/* SOMA_248_DOC: una aplicacion (el Maquetador) entrega una mision al agente como si se escribiera en el orbe: va a su hilo, el orbe
 * muestra el progreso y la GUI sigue viva. Solo desde el hilo de la GUI. 0 = enviada, -1 = el agente esta ocupado, -2 = vacia. */
int gui_agent_submit(const char *mission)
{
    if (!mission || !*mission) return -2;
    if (g_agent_thr_on) return -1;
    uint32_t n = 0;
    while (mission[n] && n + 1 < sizeof agent_global_cmd) { agent_global_cmd[n] = mission[n]; n++; }
    agent_global_cmd[n] = 0; agent_global_len = n; agent_global_cursor = n;
    submit_global_agent_prompt(0, 0, 0, 0);
    return 0;
}

/* SOMA_285_CHAT: la aplicacion de chat entrega su mision al agente (puede ser larga: lleva los adjuntos). Va al hilo del agente como
 * las del orbe, que muestra el progreso; la respuesta vuelve al chat en agent_turn_finish (chat_agente_fin). Solo desde el hilo de la GUI.
 * 0 = enviada, -1 = el agente esta ocupado (o no hay escritorio), -2 = vacia o sin memoria. */
int gui_agent_submit_chat(const char *mision);
int gui_agent_submit_chat(const char *mision)
{
    if (!mision || !*mision) return -2;
    if (g_agent_thr_on || !g_gui_loop_on) return -1;
    uint32_t n = 0; while (mision[n]) n++;
    char *m = (char *)kmalloc(n + 1);
    if (!m) return -2;
    for (uint32_t i = 0; i <= n; i++) m[i] = mision[i];
    if (g_chat_mis) kfree(g_chat_mis);
    g_chat_mis = m; g_agent_mis_ptr = m;
    {   char corta[200]; uint32_t k = 0; while (k < n && k + 1 < sizeof corta && m[k] != '\n') { corta[k] = m[k]; k++; } corta[k] = 0;
        her_begin_turn(corta); }
    agent_last_response[0] = '\0';
    her_pulse = 0;
    g_agent_thr_done = 0; g_gui_req = 0; g_gui_grant = 0; g_gui_depth = 0;
    g_pan_modo = 0;                                             /* SOMA_497_PANTALLA: el chat no mira la pantalla */
    her_agent_busy = 1; g_agent_thr_on = 1;
    struct tcb *at = thread_create("soma_agente", agent_thread_main, 0);
    if (at) { g_agent_tid = at->tid; thread_set_owner(at, ACCT_AGENT); return 0; }
    g_agent_thr_on = 0; her_agent_busy = 0; g_agent_mis_ptr = 0;
    return -1;
}
