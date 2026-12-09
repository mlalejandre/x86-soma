#include "lang/lang.h"
#include "hora.h"     /* SOMA_332_HORA */
#include "agentes_reg.h"  /* SOMA_338_AGENTES */
#include "arch.h"
#include "agent_net.h"
#include "agent.h"
#include "coder_app.h"
#include "docagent.h"   /* SOMA_248_DOC */
#include "agent_ruta.h"  /* SOMA_251_RUTAS */
#include "orquesta.h"    /* SOMA_646_ORQUESTA */
#include "agent_protegidos.h"   /* SOMA_307_SEGURIDAD: archivos que la IA no puede parchear (la lista del anfitrion) */
#include "memoria.h"      /* SOMA_277_MEMORIA: la memoria de SOMA (portada de memorIA) sustituye a la ventana de STM y al arbol /mem */
#include "coder_core.h"  /* SOMA_266_AVISO: en que lenguaje se va a programar (para el aviso) */
#include "prog_voz.h"    /* SOMA_290_VOZ_CODIGO */
#include "paint.h"       /* SOMA_292_PAINT_IA */
#include "matematico.h"  /* SOMA_373_MATEMATICO */
#include "paint_svg.h"
#include "thread.h"
#include "lcm_ordenes.inc"   /* SOMA_253_LCM: traductor del LCM (solo enteros) */
#include "rtc.h"
#include "console.h"
#include "llm.h"
#include "fs.h"
#include "sysdisk.h"
#include "shell.h"
#include "mem.h"
#include "io.h"
#include "gui.h"
#include "fb.h"

#define RESULT_LBA          20
#define RESUME_FLAG_LBA     25
#define AGENT_STATE_FILE    "/agent/state"
#define AGENT_MAX_PATCHES   3
#define AGENT_HIST_KEEP     4000
#define AGENT_HIST_MARK     "\n@@HISTORY@@\n"

#define MAILBOX_SIZE        8192
#define MAILBOX_LBA         1
#define MAILBOX_HDR         12

#define MAX_STM_ENTRIES     8
#define STM_PROMPT_WINDOW   2
#define MAX_DELEGATION_DEPTH 2   /* SOMA_251_RUTAS: antes 3 (y un agente podia delegarse a si mismo) */

struct agent_profile {
    const char *name;
    const char *display_title;
    const char *role_desc;
    const char *profile_file;
    const char *stm_file;
};

static const struct agent_profile AGENT_REGISTRY[] = {
    {
        "soma",
        "SOMA CORE - AI KERNEL AGENT",
        "Eres SOMA, el orquestador principal de SOMA OS. Coordina a los agentes especializados, decide a quien delegar y resume resultados verificables. No ejecutes directamente las operaciones ordinarias del sistema: delegalas a Mayordomo.",
        "/agent/soma.txt",
        "/agent/soma_stm.txt"
    },
            {
        "coder",
        "CODER - BARE-METAL SOMA-LANG DEVELOPER (AUTONOMOUS CODE-COMPILE-REPAIR)",
        "Eres Coder, ingeniero autonomo de software de SOMA OS. Creas y corriges programas en SOMA-LANG (.soma) en Ring 0.\n"
        "REGLAS ESTRICTAS DE SOMA-LANG (NO PYTHON, NO BASH):\n"
        "1. PROHIBIDO USAR PYTHON: No uses import, def, for..in, elif ni f-strings. NUNCA.\n"
        "2. Variables: let x = 0; o asignaciones directas x = 10;.\n"
        "3. Condicionales: if (c) { ... } else if (c) { ... } else { ... }.\n"
        "4. Bucles: while (c) { ... } o for (let i = 0; i < N; i += 1) { ... }.\n"
        "5. Cadenas: comillas dobles o simples. Concatenacion con +. Conversion con to_int(s), to_str(n).\n"
        "6. Arrays y Tablas: [1, 2, 3] con .push(), .pop(), .len(). Tablas: { a: 1 } con t.a.\n"
        "7. Ventanas Graficas: win.create(titulo, x, y, w, h); win.clear(color); win.rect(x,y,w,h,col); win.text(x,y,txt,col); win.present();\n"
        "8. Bucle interactivo con raton: while (win.active()) { let m = win.mouse(); if (m.clicked) { ... } sys.sleep(30); }\n"
        "9. PROHIBIDO USAR '...' O PLACEHOLDERS: Escribe SIEMPRE el codigo COMPLETO, linea por linea, sin abreviar.\n"
        "10. BUCLE DE DESARROLLO OBLIGATORIO (WRITE -> COMPILE -> REPAIR -> APP):\n"
        "    Paso 1: Emite UN solo write inicial con el archivo completo; no escribas fragmentos ni reinicies la creacion por etapas.\n"
        "    Paso 2: El usuario/ejecutor debe recibir una sola orden concreta en cmd. Mantén thought en 1-2 frases; nunca repitas el codigo dentro de thought.\n"
        "    Paso 3: Cada write debe ir seguido de compile antes de otra escritura. Si falla, corrige ese error concreto; no hagas escrituras exploratorias.\n"
        "    Paso 4: Si compile y lint pasan, no vuelvas a escribir: ejecuta app <ruta.soma> una sola vez.\n"
        "    Paso 5: Solo emite action='final' despues de write, compile correcto y lanzamiento app confirmado.\n"
        "    Paso 6: No incluyas '...', pseudocodigo, bloques omitidos ni marcadores en el archivo. Si no cabe, simplifica el programa completo en vez de truncarlo.\n"
        "    Paso 7: Tras dos reparaciones fallidas, detente con el ultimo error concreto; no agotes ciclos repitiendo escrituras.\n"
        "    Paso 8: Distingue lanzamiento de funcionamiento probado: no afirmes que los clics o toda la logica fueron probados automaticamente.",
        "/agent/coder.txt", /*PL5_CODER_PROFILE*/
        "/agent/coder_stm.txt"
    },
    {
        "mayordomo",
        "MAYORDOMO - AGENTE DE OPERACIONES DEL SISTEMA",
        "Eres Mayordomo, agente operativo determinista de SOMA. Atiendes operaciones de RAM, disco, VFS, listados, lectura/busqueda de archivos y creacion de carpetas. Prioriza comandos nativos, respuestas breves y ejecucion directa; no uses razonamiento LLM para estas tareas.",
        "/agent/mayordomo.txt",
        "/agent/mayordomo_stm.txt"
    },
    {
        "buscador",
        "BUSCADOR - WEB & SYSTEM RESEARCH AGENT",
        "Eres Buscador, el agente de exploracion web, investigacion de actualidad, analisis de datos y navegacion del arbol de memoria estructurada de SOMA.",
        "/agent/buscador.txt",
        "/agent/buscador_stm.txt"
    },
    {
        "maquetador",
        "MAQUETADOR - DOCUMENT LAYOUT AGENT",
        "Eres Maquetador, el agente de diseno editorial de SOMA (SOMA_248_DOC). Escribes documentos con acabado profesional en HTML con la hoja de estilo de la casa "
        "(o LaTeX para papers con formulas): informes, papers, revistas, presentaciones 16:9, cartas, CV, email y libros. SOMA los pagina, los revisa (con vision si el "
        "modelo la tiene) y los exporta a PDF. Las misiones de documentos las resuelve el modulo docagent; si te llega una aqui, responde solo con el documento completo.",
        "/agent/maquetador.txt",
        "/agent/maquetador_stm.txt"
    },
    {
        "matematico",                                                     /* SOMA_373_MATEMATICO */
        "EL MATEMATICO - MOTOR MATEMATICO EXACTO",
        "Eres el Matematico de SOMA. Resuelves problemas de matematicas sin calcular nunca de memoria: cada operacion la hace el motor "
        "exacto del sistema (calc), el mismo de la hoja de calculo y la calculadora; tu planteas el problema y razonas con sus resultados.",
        "/agent/matematico.txt",
        "/agent/matematico_stm.txt"
    }
};

static const int NUM_AGENTS = sizeof(AGENT_REGISTRY) / sizeof(AGENT_REGISTRY[0]);

static char agent_state_buf[4096];
static char resume_history_stash[4096];
char agent_resume_mission[512];
char agent_resume_name[32];
char agent_last_response[AGENT_RESP_MAX] = {0};   /* SOMA_260_LLM_TAM */
int  agent_resume_pending = 0;
static int agent_patch_attempts = 0;
static int delegation_depth = 0;
static int g_solo_rutas;           /* SOMA_646_ORQUESTA: la peticion viene de "pide": solo las aplicaciones especialistas */
static int g_ruta_atendida;        /* SOMA_646_ORQUESTA: alguna la atendio */
static const char *g_deleg_chain[MAX_DELEGATION_DEPTH + 2];     /* SOMA_251_RUTAS: agentes de la cadena actual (no se delega en uno de ellos) */
int agent_in_delegation(void) { return delegation_depth > 0; }

static char mailbox_buf[MAILBOX_SIZE];
static char hpatch_buf[2048];

static const char *find_substr(const char *haystack, const char *needle)
{
    if (!haystack || !needle) return 0;
    if (!*needle) return haystack;
    for (; *haystack; haystack++) {
        const char *h = haystack;
        const char *n = needle;
        while (*h && *n && (*h == *n)) {
            h++;
            n++;
        }
        if (!*n) return haystack;
    }
    return 0;
}

static int str_eq_ci(const char *a, const char *b)
{
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return 0;
        a++; b++;
    }
    return (*a == *b);
}

static void fb_puts(char *out, uint32_t max, uint32_t *pos, const char *s)
{
    if (!out || max == 0 || !pos || *pos >= max - 1) return;
    while (*s && *pos + 1 < max) {
        out[(*pos)++] = *s++;
    }
    out[*pos] = '\0';
}

static void fb_putc(char *out, uint32_t max, uint32_t *pos, char c)
{
    if (!out || max == 0) return;
    if (*pos + 1 < max) {
        out[(*pos)++] = c;
        out[*pos] = '\0';
    }
}

static void fb_put_dec(char *out, uint32_t max, uint32_t *pos, uint64_t v)
{
    char tmp[10];
    int n = 0;
    if (v == 0) { fb_putc(out, max, pos, '0'); return; }
    while (v) { tmp[n++] = (char)('0' + v % 10); v /= 10; }
    while (n) fb_putc(out, max, pos, tmp[--n]);
}

static const struct agent_profile *resolve_agent(const char *name)
{
    if (name) {
        for (int i = 0; i < NUM_AGENTS; ++i) {
            if (str_eq_ci(name, AGENT_REGISTRY[i].name)) {
                return &AGENT_REGISTRY[i];
            }
        }
    }
    return &AGENT_REGISTRY[0];
}

/* ====================================================================
 * MEMORIA A CORTO PLAZO (STM) CON VENTANA DESLIZANTE
 * ==================================================================== */

static void stm_load_into_prompt(const struct agent_profile *agent, char *dst, uint32_t max, uint32_t *pos)
{
    static char stm_raw[2048];
    int r = vfs_read(agent->stm_file, stm_raw, sizeof(stm_raw) - 1);
    if (r > 0) {
        stm_raw[r] = '\0';
        fb_puts(dst, max, pos, "\n[MEMORIA RECIENTE (ULTIMAS INTERACCIONES CON EL USUARIO)]:\n");
        
        const char *p = stm_raw;
        int entries = 0;
        while (*p && entries < STM_PROMPT_WINDOW && *pos < max - 300) {
            dst[(*pos)++] = *p++;
            if (*p == '*' && *(p - 1) == '\n') entries++;
        }
        dst[*pos] = '\0';
        fb_puts(dst, max, pos, "\n");
    }
}

/* SOMA_285_CHAT: contexto que pone la aplicacion de chat para su turno: la conversacion en curso y si se usa la memoria */
static const char *g_chat_hist; static int g_chat_sinmem;
void agent_chat_contexto(const char *historial, int sin_memoria);
void agent_chat_contexto(const char *historial, int sin_memoria) { g_chat_hist = historial; g_chat_sinmem = sin_memoria; }
static void stm_append_interaction(const struct agent_profile *agent, const char *user_msg, const char *verdict_msg)
{
    if (g_chat_sinmem && delegation_depth == 0) return;       /* SOMA_285_CHAT: conversacion sin memoria: no deja recuerdos */
    if (memoria_activa()) {                                    /* SOMA_277_MEMORIA: el intercambio va a la memoria nueva (solo lo que escribe el usuario, no las sub-misiones) */
        if (delegation_depth == 0) memoria_registra(user_msg, verdict_msg);
        return;
    }
    static char existing[2048];
    static char updated[3072];
    int r = vfs_read(agent->stm_file, existing, sizeof(existing) - 1);
    if (r < 0) r = 0;
    existing[r] = '\0';

    uint32_t pos = 0;
    fb_puts(updated, sizeof(updated), &pos, "* Usuario: \"");
    const char *um = user_msg;
    while (*um && pos < sizeof(updated) - 500) {
        if (*um != '\n' && *um != '\r') fb_putc(updated, sizeof(updated), &pos, *um);
        um++;
    }
    fb_puts(updated, sizeof(updated), &pos, "\"\n  Respuesta: \"");
    const char *vm = verdict_msg;
    uint32_t vcount = 0;                                       /* SOMA_251_RUTAS: un extracto (una redaccion entera inflaba todos los prompts siguientes) */
    while (*vm && pos < sizeof(updated) - 300 && vcount < 600) {
        if (*vm != '\n' && *vm != '\r') fb_putc(updated, sizeof(updated), &pos, *vm);
        vm++; vcount++;
    }
    if (*vm) fb_puts(updated, sizeof(updated), &pos, " [...]");
    fb_puts(updated, sizeof(updated), &pos, "\"\n");

    if (r > 0) {
        const char *p = existing;
        int entries = 1;
        while (*p && entries < MAX_STM_ENTRIES && pos < sizeof(updated) - 2) {
            updated[pos++] = *p++;
            if (*p == '*' && *(p - 1) == '\n') entries++;
        }
        updated[pos] = '\0';
    }

    vfs_write(agent->stm_file, updated, pos);
}

/* ====================================================================
 * MEMORIA DEL SISTEMA Y PIZARRA COMPARTIDA
 * ==================================================================== */

static void inject_agent_memory(const struct agent_profile *agent, char *dst, uint32_t max, uint32_t *pos, const char *mission)
{
    fb_puts(dst, max, pos, "\n[MEMORIA DEL SISTEMA]:\n");

    /* 1. Core Profile: Usuario y Entorno Hardware */
    char buf[384];
    int n = vfs_read("/etc/mem_user.txt", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fb_puts(dst, max, pos, "- Usuario: ");
        fb_puts(dst, max, pos, buf);
        fb_puts(dst, max, pos, "\n");
    }
    n = vfs_read("/etc/mem_hw.txt", buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fb_puts(dst, max, pos, "- Hardware: ");
        fb_puts(dst, max, pos, buf);
        fb_puts(dst, max, pos, "\n");
    }

    /* 2. Perfil Individual del Agente */
    n = vfs_read(agent->profile_file, buf, sizeof(buf) - 1);
    if (n > 0) {
        buf[n] = '\0';
        fb_puts(dst, max, pos, "- Perfil Agente: ");
        fb_puts(dst, max, pos, buf);
        fb_puts(dst, max, pos, "\n");
    }

    /* 3. Pizarra Compartida Multi-Agente (Shared Blackboard). SOMA_251_RUTAS: solo dentro de una delegacion (antes el ultimo
     *    dictamen, de cualquier mision, se colaba en el prompt de todos los agentes) */
    n = delegation_depth > 0 ? vfs_read("/agent/blackboard.txt", buf, sizeof(buf) - 1) : 0;
    if (n > 0) {
        buf[n] = '\0';
        fb_puts(dst, max, pos, "- Pizarra Compartida Multi-Agente: ");
        fb_puts(dst, max, pos, buf);
        fb_puts(dst, max, pos, "\n");
    }

    /* 4. Directiva de Memoria Semántica y Delegación */
    fb_puts(dst, max, pos, "- Herramientas: usa una herramienta solo si la mision la necesita; si puedes responder con lo que sabes, responde con action=final en el primer paso.\n");

    /* 5. Inyección de Ventana Deslizante de STM */
    {   /* MAYORDOMO_V2_KNOWLEDGE: catalogo vivo de comandos autorizados. */
        char caps[1280];
        if (shell_format_names(caps, sizeof(caps), 1) > 0) {
            fb_puts(dst, max, pos, "- Comandos nativos autorizados (catalogo vivo; Mayordomo los ejecuta directamente): ");
            fb_puts(dst, max, pos, caps);
            fb_puts(dst, max, pos, "\n");
        }
    }
    if (g_chat_hist && g_chat_hist[0] && delegation_depth == 0) {            /* SOMA_285_CHAT: lo hablado antes en esta conversacion del chat */
        fb_puts(dst, max, pos, "- Conversacion en curso con el usuario (mensajes anteriores; la mision es su ultimo mensaje):\n");
        uint32_t room = *pos < max ? max - *pos : 0, lim = room > 2400 ? room - 2400 : 0, n = 0;
        while (g_chat_hist[n]) n++;
        const char *h = g_chat_hist; if (n > lim) { h += n - lim; while (*h && *h != '\n') h++; }
        fb_puts(dst, max, pos, h);
        fb_puts(dst, max, pos, "\n");
    }
    if (g_chat_sinmem) { }                                                   /* SOMA_285_CHAT: el usuario apago la memoria en esta conversacion */
    else if (!memoria_activa()) stm_load_into_prompt(agent, dst, max, pos);  /* SOMA_277_MEMORIA: con la memoria nueva, esto lo pone memoria_contexto */
    else memoria_contexto(mission, dst, max, pos);
    { extern void oficina_contexto(const char *m, char *d, uint32_t mx, uint32_t *ps); oficina_contexto(mission, dst, max, pos); }   /* SOMA_369_OFICINA: el documento y el libro abiertos y sus ordenes, con o sin memoria */
}

/* ====================================================================
 * DELEGACIÓN JERÁRQUICA MULTI-AGENTE
 * ==================================================================== */

int delegate_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (!*args) {
        kprint("Uso: delegate <agente> \"<sub-mision>\"\n");
        uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Uso: delegate <agente> \"<sub-mision>\"");
        return 1;
    }

    char target_agent[32];
    uint32_t ap = 0;
    while (*args && *args != ' ' && ap < sizeof(target_agent) - 1) {
        target_agent[ap++] = *args++;
    }
    target_agent[ap] = '\0';
    while (*args == ' ') args++;

    char q = 0;
    if (*args == '"' || *args == '\'') q = *args++;

    char sub_mission[512];
    uint32_t sp = 0;
    while (*args && sp < sizeof(sub_mission) - 1) {
        if (q && *args == q && *(args + 1) == '\0') break;
        sub_mission[sp++] = *args++;
    }
    sub_mission[sp] = '\0';

    if (sp == 0) {
        kprint("delegate: falta la sub-mision para el agente '"); kprint(target_agent); kprint("'\n");
        uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Error: sub-mision vacia");
        return 1;
    }

    if (delegation_depth >= MAX_DELEGATION_DEPTH) {
        kprint("delegate: profundidad maxima de delegacion alcanzada\n");
        uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Error: limite de delegacion alcanzado. Responde con lo que ya tienes (action=final).");
        return 1;
    }
    for (int i = 0; i <= delegation_depth && i < MAX_DELEGATION_DEPTH + 2; i++) {    /* SOMA_251_RUTAS: ni a si mismo ni hacia atras */
        if (g_deleg_chain[i] && str_eq_ci(g_deleg_chain[i], target_agent)) {
            kprint("delegate: '"); kprint(target_agent); kprint("' ya esta en la cadena de delegacion: no se delega\n");
            uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Error: no puedes delegar en ti mismo ni en un agente que ya esta trabajando en esta mision. Hazlo tu o responde con action=final.");
            return 1;
        }
    }

    kprint("\n\033[1;33m[ORQUESTACION MULTI-AGENTE] Delegando tarea a '");
    kprint(target_agent);
    kprint("'...\033[0m\n");

    delegation_depth++;
    agent_last_response[0] = '\0';
    agent_run(target_agent, sub_mission);
    g_deleg_chain[delegation_depth] = 0;
    delegation_depth--;

    /* SOMA_251_RUTAS: el resultado REAL del subagente (antes la pizarra: recortada a ~500 caracteres, y vieja si el subagente
     * era el maquetador o el programador, que no la escriben) */
    static char bb[4096];
    uint32_t r = 0;
    while (agent_last_response[r] && r + 1 < sizeof bb) { bb[r] = agent_last_response[r]; r++; }
    bb[r] = '\0';

    uint32_t pos = 0;
    fb_puts(out_buf, max_out, &pos, "[DELEGACION A ");
    fb_puts(out_buf, max_out, &pos, target_agent);
    fb_puts(out_buf, max_out, &pos, " COMPLETADA]: ");
    if (bb[0]) {
        fb_puts(out_buf, max_out, &pos, bb);
    } else {
        fb_puts(out_buf, max_out, &pos, "Sub-mision ejecutada exitosamente.");
    }

    return 1;
}

/* ====================================================================
 * COMANDOS DE MEMORIA ESTRUCTURADA EN ÁRBOL Y BÚSQUEDA
 * ==================================================================== */

int mem_search_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (!*args) {
        kprint("Uso: mem_search <palabras_clave>\n");
        uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Uso: mem_search <palabras_clave>");
        return 1;
    }
    static char search_res[2048];
    search_res[0] = '\0';
    if (memoria_activa()) {                                    /* SOMA_277_MEMORIA: primero la memoria nueva (embeddings); si no hay nada, la busqueda de siempre */
        static char nueva[3072];
        if (memoria_busca_agente(args, nueva, sizeof nueva) > 0) {
            kprint("\n--- Memoria de SOMA ---\n"); kprint(nueva); kprint("-----------------------\n");
            uint32_t pp = 0; fb_puts(out_buf, max_out, &pp, nueva);
            return 1;
        }
    }
    int hits = vfs_search_bm25(args, "", search_res, sizeof(search_res));

    uint32_t pos = 0;
    if (hits <= 0) {
        kprint("mem_search (BM25): sin coincidencias para '"); kprint(args); kprint("'\n");
        fb_puts(out_buf, max_out, &pos, "Sin coincidencias en memoria persistente.");
    } else {
        kprint("\n--- Resultados BM25 en Memoria Persistente ---\n");
        kprint(search_res);
        kprint("----------------------------------------------\n");
        fb_puts(out_buf, max_out, &pos, search_res);
    }
    return 1;
}

int mem_tree_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    if (memoria_activa()) {                                    /* SOMA_277_MEMORIA: el arbol de temas de la memoria (SOMA_279_SUENO) */
        memoria_cmd("arbol", out_buf, max_out);
        kprint(out_buf); kprint("\n");
        return 1;
    }
    static char tree_idx[1024];
    uint32_t pos = 0;
    int r = vfs_read("/mem/indice.txt", tree_idx, sizeof(tree_idx) - 1);
    if (r > 0) {
        tree_idx[r] = '\0';
        kprint("\nARBOL DE MEMORIA ESTRUCTURADA:\n--------------------------------\n");
        kprint(tree_idx);
        kprint("--------------------------------\n");
        fb_puts(out_buf, max_out, &pos, tree_idx);
    } else {
        const char *fallback = "/mem/ (Arbol de Memoria)\n+-- ciencia/\n|   +-- ciencia_fisica.txt\n|   +-- ciencia_computacion.txt\n+-- historia/\n|   +-- historia_antigua.txt\n|   +-- historia_moderna.txt\n+-- conversaciones/\n    +-- conversaciones.txt\n";
        kprint(fallback);
        fb_puts(out_buf, max_out, &pos, fallback);
    }
    return 1;
}

int mem_read_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (!*args) {
        kprint("Uso: mem_read <nodo_o_ruta>  (ejemplo: mem_read /mem/historia_moderna.txt)\n");
        uint32_t p = 0; fb_puts(out_buf, max_out, &p, "Uso: mem_read <nodo>");
        return 1;
    }

    if (memoria_activa() && args[0] >= '0' && args[0] <= '9') {  /* SOMA_277_MEMORIA: mem_read 12 = el recuerdo numero 12 */
        char cmd[40]; uint32_t cp = 0; fb_puts(cmd, sizeof cmd, &cp, "ver ");
        while (*args >= '0' && *args <= '9' && cp < sizeof cmd - 1) cmd[cp++] = *args++;
        cmd[cp] = 0;
        memoria_cmd(cmd, out_buf, max_out); kprint(out_buf); kprint("\n");
        return 1;
    }
    char target[64];
    uint32_t tp = 0;
    if (args[0] != '/') {
        fb_puts(target, sizeof(target), &tp, "/mem/");
    }
    while (*args && *args != ' ' && tp < sizeof(target) - 1) {
        target[tp++] = *args++;
    }
    target[tp] = '\0';

    static char node_data[2048];
    int r = vfs_read(target, node_data, sizeof(node_data) - 1);
    uint32_t pos = 0;
    if (r >= 0) {
        node_data[r] = '\0';
        kprint("\n[NODO "); kprint(target); kprint("]:\n");
        kprint(node_data);
        kprint("\n");
        fb_puts(out_buf, max_out, &pos, node_data);
    } else {
        kprint("mem_read: nodo no encontrado '"); kprint(target); kprint("'\n");
        fb_puts(out_buf, max_out, &pos, "Error: nodo de memoria no encontrado.");
    }
    return 1;
}

int mem_write_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    char node[64];
    uint32_t np = 0;
    if (*args != '/') fb_puts(node, sizeof(node), &np, "/mem/");
    while (*args && *args != ' ' && np < sizeof(node) - 1) node[np++] = *args++;
    node[np] = '\0';
    while (*args == ' ') args++;

    char q = 0;
    if (*args == '"' || *args == '\'') q = *args++;

    char text[2048];
    uint32_t tp = 0;
    while (*args && tp < sizeof(text) - 1) {
        if (q && *args == q && *(args + 1) == '\0') break;
        text[tp++] = *args++;
    }
    text[tp] = '\0';

    if (memoria_activa() && tp > 0) {                          /* SOMA_277_MEMORIA: lo que el agente quiere recordar va a la memoria (el nodo queda como fuente) */
        memoria_recuerda_agente(text, node, out_buf, max_out);
        kprint("mem_write: "); kprint(out_buf); kprint("\n");
        return 1;
    }
    int r = vfs_write(node, text, tp);
    uint32_t pos = 0;
    if (r >= 0) {
        kprint("mem_write: nodo '"); kprint(node); kprint("' actualizado (");
        kprint_dec(tp); kprint(" bytes)\n");
        fb_puts(out_buf, max_out, &pos, "Nodo de memoria actualizado.");
    } else {
        kprint("mem_write: error al escribir nodo '"); kprint(node); kprint("'\n");
        fb_puts(out_buf, max_out, &pos, "Error al escribir nodo de memoria.");
    }
    return 1;
}

/* ====================================================================
 * GESTIÓN DE PARCHES Y ESTADO DE REANUDACIÓN
 * ==================================================================== */

/* SOMA_307_SEGURIDAD: la lista y la comparacion por nombre de archivo estan en agent_protegidos.h (la misma que el anfitrion). */
static int is_patch_target_protected(const char *name)
{
    return agent_ruta_protegida(name);
}

static void host_submit_patch(const char *text)
{
    uint32_t n = 0;
    while (text[n]) n++;

    if (n == 0 || n > MAILBOX_SIZE - MAILBOX_HDR) {
        kprint("\n[PARCHE] Rechazado: tamano invalido.\n");
        return;
    }

    memset(mailbox_buf, 0, sizeof(mailbox_buf));
    memcpy(mailbox_buf, "PATCHv02", 8);
    memcpy(mailbox_buf + 8, &n, 4);
    memcpy(mailbox_buf + MAILBOX_HDR, text, n);

    for (int s = 0; s < MAILBOX_SIZE / 512; ++s) {
        if (sysdisk_write(MAILBOX_LBA + s, mailbox_buf + s * 512) != 0) {
            kprint("\n[PARCHE] Error de I/O escribiendo el buzon.\n");
            return;
        }
    }

    kprint("\n========================================================================\n");
    kprint("!!! PUENTE HOST-BRIDGE: PARCHE ENVIADO, SOLICITANDO RECOMPILACION !!!\n");
    kprint("========================================================================\n");

    qemu_exit(0x10);
    for (;;) { arch_interrupts_disable(); arch_halt(); }
}

static void agent_state_save(const char *agent_name, const char *mission, const char *history, uint32_t hist_len)
{
    static uint8_t zero_sec[512];
    uint32_t pos = 0;
    uint32_t start = hist_len > AGENT_HIST_KEEP ? hist_len - AGENT_HIST_KEEP : 0;

    if (start > 0) {
        const char *nx = find_substr(history + start, "\n- Paso ");
        start = nx ? (uint32_t)(nx + 1 - history) : hist_len;
    }

    agent_state_buf[0] = '\0';
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, "AGENT:");
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, agent_name);
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, "\nATTEMPTS:");
    fb_put_dec(agent_state_buf, sizeof(agent_state_buf), &pos, (uint32_t)(agent_patch_attempts + 1));
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, "\n");
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, mission);
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, AGENT_HIST_MARK);
    fb_puts(agent_state_buf, sizeof(agent_state_buf), &pos, history + start);

    vfs_write(AGENT_STATE_FILE, agent_state_buf, pos);
    sysdisk_write(RESULT_LBA, zero_sec);
}

void agent_state_load(void)
{
    static uint8_t sec[512];
    static uint8_t res[512];

    if (sysdisk_read(RESUME_FLAG_LBA, sec) != 0 || memcmp(sec, "RESUME_REQ", 10) != 0) {
        return;
    }

    memset(sec, 0, sizeof(sec));
    sysdisk_write(RESUME_FLAG_LBA, sec);

    if (vfs_read(AGENT_STATE_FILE, agent_state_buf, sizeof(agent_state_buf)) <= 0) {
        return;
    }
    vfs_delete(AGENT_STATE_FILE);

    const char *p = agent_state_buf;
    agent_resume_name[0] = '\0';
    if (memcmp(p, "AGENT:", 6) == 0) {
        p += 6;
        uint32_t ap = 0;
        while (*p && *p != '\n' && ap < sizeof(agent_resume_name) - 1) {
            agent_resume_name[ap++] = *p++;
        }
        agent_resume_name[ap] = '\0';
        if (*p == '\n') p++;
    }
    if (agent_resume_name[0] == '\0') {
        fb_puts(agent_resume_name, sizeof(agent_resume_name), &(uint32_t){0}, "soma");
    }

    if (memcmp(p, "ATTEMPTS:", 9) != 0) return;
    p += 9;

    int n = 0;
    while (*p >= '0' && *p <= '9') { n = n * 10 + (*p - '0'); p++; }
    if (*p == '\n') p++;

    const char *hm = find_substr(p, AGENT_HIST_MARK);
    if (!hm) return;

    uint32_t m = 0;
    while (p + m < hm && m < sizeof(agent_resume_mission) - 1) {
        agent_resume_mission[m] = p[m];
        m++;
    }
    agent_resume_mission[m] = '\0';
    if (m == 0) return;

    uint32_t pos = 0;
    resume_history_stash[0] = '\0';
    fb_puts(resume_history_stash, sizeof(resume_history_stash), &pos, hm + (sizeof(AGENT_HIST_MARK) - 1));
    if (pos > 0 && resume_history_stash[pos - 1] != '\n') fb_putc(resume_history_stash, sizeof(resume_history_stash), &pos, '\n');

    if (sysdisk_read(RESULT_LBA, res) == 0 && res[0] != 0) {
        res[511] = 0;
        for (int i = 0; res[i]; ++i) if (res[i] < 32 || res[i] > 126) res[i] = ' ';
    } else {
        res[0] = '\0';
    }

    if (find_substr((const char *)res, "BOOT_OK")) {
        fb_puts(resume_history_stash, sizeof(resume_history_stash), &pos,
                "- Paso R: El host APROBO y COMPILO tu parche con exito (BOOT_OK).\n"
                "  [DIRECTIVA]: Tu parche ya esta aplicado. NO envies mas parches. Concluye con action=\"final\".\n");
    } else if (find_substr((const char *)res, "FAILED") || find_substr((const char *)res, "REJECTED")) {
        fb_puts(resume_history_stash, sizeof(resume_history_stash), &pos,
                "- Paso R: El parche NO fue aceptado (rollback aplicado).\n  [DETALLE]: ");
        fb_puts(resume_history_stash, sizeof(resume_history_stash), &pos, (const char *)res);
        fb_puts(resume_history_stash, sizeof(resume_history_stash), &pos, "\n  [DIRECTIVA]: Corrige tu SEARCH/REPLACE y reintenta.\n");
    }

    agent_patch_attempts = n;
    agent_resume_pending = 1;
}

static void history_add_note(char *hbuf, uint32_t *hist_len, uint32_t max_hist, int step, const char *msg)
{
    if (!hbuf || !hist_len) return;
    if (*hist_len >= max_hist - 400) {
        uint32_t drop = 0;
        const char *next_step = find_substr(hbuf + 100, "\n- Paso ");
        if (next_step) drop = (uint32_t)(next_step + 1 - hbuf);
        else drop = *hist_len / 2;
        if (drop > 0 && drop < *hist_len) {
            uint32_t rem = *hist_len - drop;
            for (uint32_t k = 0; k < rem; ++k) hbuf[k] = hbuf[drop + k];
            *hist_len = rem;
            hbuf[rem] = '\0';
        }
    }
    uint32_t pos = *hist_len;
    fb_puts(hbuf, max_hist, &pos, "- Paso ");
    fb_put_dec(hbuf, max_hist, &pos, (uint64_t)step);
    fb_puts(hbuf, max_hist, &pos, ": ");
    fb_puts(hbuf, max_hist, &pos, msg);
    fb_puts(hbuf, max_hist, &pos, "\n");
    *hist_len = pos;
}

static const char *find_substr_last(const char *haystack, const char *needle)
{
    const char *last = 0;
    const char *p = haystack;
    if (!haystack || !needle || !*needle) return 0;
    while ((p = find_substr(p, needle)) != 0) {
        last = p;
        p++;
    }
    return last;
}

static int coder_write_blocked_by_sequence(const char *history)
{
    const char *last_write = find_substr_last(history, "ejecutaste 'write ");
    const char *last_compile = find_substr_last(history, "ejecutaste 'compile ");
    const char *ok = find_substr_last(history, "COMPILE OK");
    const char *ok_alt = find_substr_last(history, "Compilacion exitosa");
    const char *err = find_substr_last(history, "COMPILE ERROR");
    const char *err_alt = find_substr_last(history, "COMPILER ERROR");
    const char *auto_ce = find_substr_last(history, "AUTO-COMPILE-ERROR");
    const char *auto_le = find_substr_last(history, "AUTO-LINT-ERROR");
    const char *auto_ae = find_substr_last(history, "AUTO-APP-ERROR");
    const char *success = ok;
    const char *failure = err;
    if (ok_alt && (!success || ok_alt > success)) success = ok_alt;
    if (err_alt && (!failure || err_alt > failure)) failure = err_alt;
    if (auto_ce && (!failure || auto_ce > failure)) failure = auto_ce;
    if (auto_le && (!failure || auto_le > failure)) failure = auto_le;
    if (auto_ae && (!failure || auto_ae > failure)) failure = auto_ae;
    if (!last_write) return 0;
    if (!last_compile || last_compile < last_write) return 1;
    /* Un error concreto posterior al ultimo compile habilita UNA reparacion. */
    if (failure && failure > last_compile && (!success || failure > success)) return 0;
    /* Incluso despues de compile OK + app, una escritura repetida se intercepta:
       el llamador verifica la secuencia y termina, en vez de abrir otro ciclo. */
    if (success && success > last_compile) return 1;
    return 1; /* resultado ambiguo: validar antes de volver a escribir */
}

/* Helpers del gate dinamico: parseo limitado, historial reproducible y salida honesta. */
static int coder_extract_soma_target(const char *cmd, char *out, uint32_t cap)
{
    const char *p;
    uint32_t n = 0;
    if (!cmd || !out || cap < 8) return 0;
    out[0] = '\0';
    if (!(cmd[0] == 'w' && cmd[1] == 'r' && cmd[2] == 'i' &&
          cmd[3] == 't' && cmd[4] == 'e' && cmd[5] == ' ')) return 0;
    p = cmd + 5;
    while (*p == ' ') p++;
    if (*p == '\'' || *p == '"') p++;
    while (*p && *p != ' ' && *p != '\'' && *p != '"' && n + 1 < cap) out[n++] = *p++;
    out[n] = '\0';
    if (n < 6 || out[0] != '/' || find_substr(out, "..") || !find_substr(out, ".soma")) return 0;
    if (!(find_substr(out, "/workspace/") == out || find_substr(out, "/apps/") == out)) return 0;
    return 1;
}

static uint32_t coder_text_len(const char *s)
{
    uint32_t n = 0;
    while (s && s[n]) n++;
    return n;
}

static int coder_count_marker(const char *history, const char *marker)
{
    const char *p = history;
    int n = 0;
    if (!history || !marker || !*marker) return 0;
    while ((p = find_substr(p, marker)) != 0) { n++; p++; }
    return n;
}

static void coder_record_auto_result(char *history, uint32_t *hist_len, uint32_t max_hist,
                                     int step, const char *cmd, const char *result)
{
    char note[720];
    uint32_t p = 0, i = 0;
    fb_puts(note, sizeof(note), &p, "AUTO-GATE: ejecutaste '");
    fb_puts(note, sizeof(note), &p, cmd ? cmd : "(comando desconocido)");
    fb_puts(note, sizeof(note), &p, "' -> Resultado: '");
    while (result && result[i] && i < 360 && p + 4 < sizeof(note)) note[p++] = result[i++];
    if (result && result[i]) fb_puts(note, sizeof(note), &p, " [... salida completa en /tmp/last_tool.log ...]");
    fb_puts(note, sizeof(note), &p, "'");
    history_add_note(history, hist_len, max_hist, step, note);
}

static int coder_compile_output_ok(const char *s)
{
    return s && (find_substr(s, "COMPILE OK") || find_substr(s, "Compilacion exitosa"));
}

static int coder_app_output_started(const char *s)
{
    return s && (find_substr(s, "SPAWN OK") || find_substr(s, "[SPAWN]") ||
                  find_substr(s, "TID=") || find_substr(s, "Programa ejecutado con exito") ||
                  find_substr(s, "Programa finalizado con exito"));
}

static int coder_sequence_completed(const char *history)
{
    const char *w = find_substr_last(history, "ejecutaste 'write ");
    const char *c = find_substr_last(history, "ejecutaste 'compile ");
    const char *ok = find_substr_last(history, "COMPILE OK");
    const char *ok2 = find_substr_last(history, "Compilacion exitosa");
    const char *a = find_substr_last(history, "ejecutaste 'app ");
    const char *spawn = find_substr_last(history, "SPAWN OK");
    const char *tid = find_substr_last(history, "TID=");
    const char *run = find_substr_last(history, "Programa ejecutado con exito");
    if (ok2 && (!ok || ok2 > ok)) ok = ok2;
    if (tid && (!spawn || tid > spawn)) spawn = tid;
    if (run && (!spawn || run > spawn)) spawn = run;
    return w && c && ok && a && spawn && w < c && c < ok && a > ok && spawn > a;
}

/* Evita volver a incluir cientos o miles de bytes de codigo en cada prompt.
 * Conserva la ruta de write, pero omite el cuerpo; otros comandos se limitan
 * a 220 caracteres cuando son largos. */
static void history_append_command(char *dst, uint32_t max, uint32_t *pos, const char *cmd)
{
    uint32_t n = 0, i;
    if (!dst || !pos || !cmd) return;
    while (cmd[n]) n++;
    if (cmd[0] == 'w' && cmd[1] == 'r' && cmd[2] == 'i' && cmd[3] == 't' && cmd[4] == 'e' && cmd[5] == ' ') {
        const char *p = cmd + 6;
        char path[96];
        uint32_t pn = 0;
        while (*p == ' ') p++;
        while (*p && *p != ' ' && pn + 1 < sizeof(path)) path[pn++] = *p++;
        path[pn] = '\0';
        fb_puts(dst, max, pos, "write ");
        fb_puts(dst, max, pos, path);
        fb_puts(dst, max, pos, " '<contenido omitido para ahorrar contexto>'");
        return;
    }
    if (n > 220) {
        for (i = 0; i < 180 && cmd[i] && *pos + 1 < max; ++i) {
            dst[(*pos)++] = cmd[i];
        }
        dst[*pos] = '\0';
        fb_puts(dst, max, pos, " [comando largo resumido]");
        return;
    }
    fb_puts(dst, max, pos, cmd);
}



/* ====================================================================
 * BUCLE AUTÓNOMO REACT MULTI-AGENTE (Contexto Aislado en KHeap)
 * ==================================================================== */

/* AGENTE_MAYORDOMO_PATCH_V1: operaciones del sistema sin bucle LLM. */
/* Un solo buffer auxiliar: el resultado final reutiliza agent_last_response. */
static char mayordomo_listing[4096];

static char mayordomo_lower(char c)
{
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

static const char *mayordomo_find_ci(const char *text, const char *needle)
{
    if (!text || !needle) return 0;
    if (!*needle) return text;
    for (; *text; ++text) {
        const char *a = text, *b = needle;
        while (*a && *b && mayordomo_lower(*a) == mayordomo_lower(*b)) {
            ++a; ++b;
        }
        if (!*b) return text;
    }
    return 0;
}

static int mayordomo_has(const char *text, const char *needle)
{
    return mayordomo_find_ci(text, needle) != 0;
}

static int mayordomo_starts_word(const char *text, const char *word)
{
    uint32_t i = 0;
    while (word[i] && text[i] && mayordomo_lower(text[i]) == mayordomo_lower(word[i])) ++i;
    return word[i] == '\0' && (text[i] == '\0' || text[i] == ' ' || text[i] == '\t');
}

static void mayordomo_store_reply(const char *reply, int print_reply)
{
    if (reply != agent_last_response) {
        uint32_t p = 0;
        agent_last_response[0] = '\0';
        fb_puts(agent_last_response, sizeof(agent_last_response), &p,
                reply ? reply : "[Mayordomo] Operacion terminada.");
    }
    uint32_t n = 0;
    while (agent_last_response[n] && n < sizeof(agent_last_response) - 1) ++n;
    vfs_write("/agent/blackboard.txt", agent_last_response, n);
    if (print_reply) {
        kprint("\n");
        kprint(agent_last_response);
        kprint("\n");
    }
}

static void mayordomo_dispatch(const char *label, const char *command)
{
    kprint("\n[Mayordomo] ");
    kprint(label);
    kprint("\n");
    agent_last_response[0] = '\0';
    int rc = dispatch_agent_command(command, agent_last_response,
                                    sizeof(agent_last_response));
    uint32_t body_len = 0;
    while (agent_last_response[body_len] && body_len < sizeof(agent_last_response) - 1) ++body_len;
    if (!body_len) {
        uint32_t q = 0;
        fb_puts(agent_last_response, sizeof(agent_last_response), &q,
                rc ? "Comando ejecutado." : "No se pudo ejecutar el comando solicitado.");
        body_len = q;
    }

    char prefix[160];
    uint32_t prefix_len = 0;
    fb_puts(prefix, sizeof(prefix), &prefix_len, "[Mayordomo] ");
    fb_puts(prefix, sizeof(prefix), &prefix_len, label);
    fb_puts(prefix, sizeof(prefix), &prefix_len, "\n");
    uint32_t max_body = sizeof(agent_last_response) - prefix_len - 1;
    if (body_len > max_body) body_len = max_body;
    agent_last_response[body_len] = '\0';
    for (uint32_t i = body_len; i > 0; --i)
        agent_last_response[i + prefix_len - 1] = agent_last_response[i - 1];
    for (uint32_t i = 0; i < prefix_len; ++i) agent_last_response[i] = prefix[i];
    agent_last_response[prefix_len + body_len] = '\0';
    mayordomo_store_reply(agent_last_response, 0);
}

/* Extrae un nombre/ruta despues de expresiones habituales del usuario. */
static int mayordomo_extract_value(const char *mission, char *out, uint32_t cap)
{
    static const char *const markers[] = {
        /* Los marcadores especificos preceden a los sustantivos genericos. */
        "llamado ", "llamada ", "denominado ", "denominada ",
        "ruta ", "nombre ", "archivo ", "fichero ", "carpeta ", "directorio ",
        "file ", "folder ", "directory ", 0
    };
    const char *p = 0;
    if (!out || cap < 2) return 0;
    out[0] = '\0';
    for (int i = 0; markers[i]; ++i) {
        const char *m = mayordomo_find_ci(mission, markers[i]);
        if (m) { p = m; while (*p && *p != ' ') ++p; if (*p == ' ') ++p; break; }
    }
    if (!p || !*p) {
        /* Fallback: primera ruta absoluta o token con extension de archivo. */
        const char *s = mission;
        while (*s) {
            while (*s == ' ' || *s == '\t' || *s == '\'' || *s == '"') ++s;
            const char *b = s;
            while (*s && *s != ' ' && *s != '\t' && *s != '\'' && *s != '"' && *s != ',' && *s != ';') ++s;
            uint32_t n = (uint32_t)(s - b);
            int has_dot = 0;
            for (uint32_t j = 0; j < n; ++j) if (b[j] == '.') has_dot = 1;
            if (n && (b[0] == '/' || has_dot)) { p = b; break; }
            if (*s) ++s;
        }
    }
    if (!p) return 0;
    while (*p == ' ' || *p == '\t' || *p == '\'' || *p == '"') ++p;
    uint32_t n = 0;
    while (*p && *p != ' ' && *p != '\t' && *p != '\'' && *p != '"' &&
           *p != ',' && *p != ';' && *p != '\r' && *p != '\n' && n + 1 < cap) {
        out[n++] = *p++;
    }
    while (n && (out[n - 1] == '.' || out[n - 1] == ':' || out[n - 1] == '!' || out[n - 1] == '?')) --n;
    out[n] = '\0';
    if (!n || mayordomo_has(out, "llamado") || mayordomo_has(out, "llamada") ||
        mayordomo_has(out, "denominado") || mayordomo_has(out, "denominada")) {
        out[0] = '\0'; return 0;
    }
    return 1;
}

static int mayordomo_resolve_path(const char *value, char *out, uint32_t cap)
{
    uint32_t p = 0;
    if (!value || !*value || !out || cap < 2) return 0;
    out[0] = '\0';
    if (value[0] == '/') {
        while (value[p] && p + 1 < cap) { out[p] = value[p]; ++p; }
    } else {
        static const char prefix[] = "/workspace/";
        while (prefix[p] && p + 1 < cap) { out[p] = prefix[p]; ++p; }
        for (uint32_t i = 0; value[i] && p + 1 < cap; ++i) out[p++] = value[i];
    }
    while (p > 1 && out[p - 1] == '/') --p;
    out[p] = '\0';
    if (p >= FS_NAME_MAX) { out[0] = '\0'; return 0; }
    return p > 1;
}

/* Las mutaciones naturales se limitan a espacios de usuario; las rutas del
 * sistema (/etc, /agent, /proc, etc.) no se modifican por una interpretacion. */
static int mayordomo_is_user_path(const char *path)
{
    static const char *const roots[] = { "/workspace", "/mis_archivos", 0 };
    for (int r = 0; roots[r]; ++r) {
        uint32_t i = 0;
        while (roots[r][i] && path[i] == roots[r][i]) ++i;
        if (!roots[r][i] && (path[i] == '\0' || path[i] == '/')) return 1;
    }
    return 0;
}

static void mayordomo_make_folder(const char *raw)
{
    char value[FS_NAME_MAX + 8];
    char path[FS_NAME_MAX + 8];
    char marker[FS_NAME_MAX];
    if (!raw || !*raw) {
        mayordomo_store_reply("[Mayordomo] Uso: crea una carpeta llamada <nombre> (ruta relativa en /workspace/).", 1);
        return;
    }
    uint32_t n = 0;
    while (*raw == ' ' || *raw == '\t' || *raw == '\'' || *raw == '"') ++raw;
    while (*raw && *raw != ' ' && *raw != '\t' && *raw != '\'' && *raw != '"' && n + 1 < sizeof(value)) value[n++] = *raw++;
    value[n] = '\0';
    if (!mayordomo_resolve_path(value, path, sizeof(path))) {
        mayordomo_store_reply("[Mayordomo] Nombre de carpeta no valido.", 1);
        return;
    }
    if (!mayordomo_is_user_path(path)) {
        mayordomo_store_reply("[Mayordomo] Por seguridad solo creo carpetas en /workspace o /mis_archivos.", 1);
        return;
    }
    n = 0;
    while (path[n] && n < sizeof(path) - 1) ++n;
    /* SOMA VFS representa los directorios de forma implicita mediante prefijos. */
    if (n + 5 >= sizeof(marker)) {
        mayordomo_store_reply("[Mayordomo] Ruta demasiado larga para el VFS (limite de 47 bytes).", 1);
        return;
    }
    for (uint32_t i = 0; i < n; ++i) marker[i] = path[i];
    marker[n++] = '/'; marker[n++] = '.'; marker[n++] = 'd'; marker[n++] = 'i'; marker[n++] = 'r'; marker[n] = '\0';
    if (n >= FS_NAME_MAX || vfs_write(marker, "", 0) < 0) {
        mayordomo_store_reply("[Mayordomo] No se pudo crear la carpeta: VFS sin espacio o ruta demasiado larga.", 1);
        return;
    }
    char reply[256];
    uint32_t p = 0;
    fb_puts(reply, sizeof(reply), &p, "[Mayordomo] Carpeta creada: ");
    fb_puts(reply, sizeof(reply), &p, path);
    fb_puts(reply, sizeof(reply), &p, " (directorio implicito del VFS; marcador .dir oculto).");
    mayordomo_store_reply(reply, 1);
}

static void mayordomo_find_file(const char *mission)
{
    char term[FS_NAME_MAX + 8];
    term[0] = '\0';
    if (!mayordomo_extract_value(mission, term, sizeof(term))) {
        mayordomo_store_reply("[Mayordomo] Indica el nombre o una parte del nombre: 'busca un archivo llamado config.txt'.", 1);
        return;
    }
    mayordomo_listing[0] = '\0';
    vfs_format_list_ext(1, 0, mayordomo_listing, sizeof(mayordomo_listing) - 1);
    uint32_t rp = 0;
    agent_last_response[0] = '\0';
    fb_puts(agent_last_response, sizeof(agent_last_response), &rp, "[Mayordomo] Busqueda de archivos: ");
    fb_puts(agent_last_response, sizeof(agent_last_response), &rp, term);
    fb_puts(agent_last_response, sizeof(agent_last_response), &rp, "\n");
    const char *p = mayordomo_listing;
    const char *colon = mayordomo_find_ci(p, ": ");
    if (colon) p = colon + 2;
    int hits = 0;
    while (*p && rp < sizeof(agent_last_response) - 100) {
        char item[FS_NAME_MAX + 4];
        uint32_t ip = 0;
        while (*p == ' ') ++p;
        while (*p && *p != ',' && ip + 1 < sizeof(item)) item[ip++] = *p++;
        item[ip] = '\0';
        while (ip && item[ip - 1] == ' ') item[--ip] = '\0';
        if (ip && mayordomo_find_ci(item, term)) {
            fb_puts(agent_last_response, sizeof(agent_last_response), &rp, "  ");
            fb_puts(agent_last_response, sizeof(agent_last_response), &rp, item);
            fb_puts(agent_last_response, sizeof(agent_last_response), &rp, "\n");
            ++hits;
        }
        if (*p == ',') ++p;
    }
    if (!hits) fb_puts(agent_last_response, sizeof(agent_last_response), &rp, "Sin coincidencias en el sistema de archivos.\n");
    mayordomo_store_reply(agent_last_response, 1);
}

static int mayordomo_should_handle_base(const char *mission)
{
    int action = mayordomo_has(mission, "muestra") || mayordomo_has(mission, "mostrar") ||
        mayordomo_has(mission, "lista") || mayordomo_has(mission, "listar") ||
        mayordomo_has(mission, "busca") || mayordomo_has(mission, "buscar") ||
        mayordomo_has(mission, "encuentra") || mayordomo_has(mission, "localiza") ||
        mayordomo_has(mission, "crea") || mayordomo_has(mission, "crear") ||
        mayordomo_has(mission, "lee ") || mayordomo_has(mission, "leer") ||
        mayordomo_has(mission, "escribe") || mayordomo_has(mission, "escribir") ||
        mayordomo_has(mission, "elimina") || mayordomo_has(mission, "borrar") ||
        mayordomo_has(mission, "borra") || mayordomo_has(mission, "copia") ||
        mayordomo_has(mission, "copiar") || mayordomo_has(mission, "mueve") ||
        mayordomo_has(mission, "renombra") || mayordomo_has(mission, "consulta") ||
        mayordomo_has(mission, "dime") || mayordomo_has(mission, "indica") ||
        mayordomo_has(mission, "diagnostica") || mayordomo_has(mission, "comprueba") ||
        mayordomo_has(mission, "revisa") || mayordomo_has(mission, "cuanta") ||
        mayordomo_has(mission, "how much") || mayordomo_has(mission, "show ") ||
        mayordomo_has(mission, "list ") || mayordomo_has(mission, "find ") ||
        mayordomo_has(mission, "create ") || mayordomo_has(mission, "read ") ||
        mayordomo_has(mission, "inspect ");
    int object = mayordomo_has(mission, "ram") || mayordomo_has(mission, "memoria") ||
        mayordomo_has(mission, "heap") || mayordomo_has(mission, "disco") ||
        mayordomo_has(mission, "archivo") || mayordomo_has(mission, "archivos") ||
        mayordomo_has(mission, "fichero") || mayordomo_has(mission, "ficheros") ||
        mayordomo_has(mission, "carpeta") || mayordomo_has(mission, "directorio") ||
        mayordomo_has(mission, "almacenamiento") || mayordomo_has(mission, "espacio") ||
        mayordomo_has(mission, "inodo") || mayordomo_has(mission, "vfs") ||
        mayordomo_has(mission, "ramfs") || mayordomo_has(mission, "hardware") ||
        mayordomo_has(mission, "estado del sistema") || mayordomo_has(mission, "uptime") ||
        mayordomo_has(mission, "/workspace/") || mayordomo_has(mission, "/mis_archivos/") ||
        mayordomo_has(mission, "disk") || mayordomo_has(mission, "file ") ||
        mayordomo_has(mission, "folder ") || mayordomo_has(mission, "directory ") ||
        mayordomo_has(mission, "memory");
    /* No interceptar redaccion/generacion de documentos que requiera al LLM. */
    if ((mayordomo_has(mission, "redacta") || mayordomo_has(mission, "informe") ||
         mayordomo_has(mission, "escribe sobre") || mayordomo_has(mission, "contenido sobre") ||
         mayordomo_has(mission, "documento sobre") || mayordomo_has(mission, "write about") ||
         mayordomo_has(mission, "texto") || mayordomo_has(mission, "sobre ") ||
         mayordomo_has(mission, "contenido") || mayordomo_has(mission, "redactar") ||
         mayordomo_has(mission, "nota sobre")) &&
        !mayordomo_has(mission, "ram") && !mayordomo_has(mission, "disco")) return 0;
    return action && object;
}

/* MAYORDOMO_V2_KNOWLEDGE: conocimiento vivo de las herramientas del sistema.
 * El catalogo sale de la tabla de comandos del shell: cualquier comando nuevo
 * marcado CMD_F_SAFE queda disponible para Mayordomo sin modificar este archivo. */
#define MAYORDOMO_KNOWLEDGE_FILE "/mem/herramientas_sistema.txt"
#define MAYORDOMO_KNOWLEDGE_MAX  12288

/* Minusculas y sin tildes (UTF-8) para que "qué" y "que" sean equivalentes. */
static void mayordomo_fold(const char *in, char *out, uint32_t cap)
{
    uint32_t n = 0;
    while (*in && n + 1 < cap) {
        unsigned char c = (unsigned char)*in++;
        if (c == 0xC3 && *in) {
            unsigned char d = (unsigned char)*in++;
            char r = ' ';
            if (d == 0xA1 || d == 0x81) r = 'a';
            else if (d == 0xA9 || d == 0x89) r = 'e';
            else if (d == 0xAD || d == 0x8D) r = 'i';
            else if (d == 0xB3 || d == 0x93) r = 'o';
            else if (d == 0xBA || d == 0x9A || d == 0xBC || d == 0x9C) r = 'u';
            else if (d == 0xB1 || d == 0x91) r = 'n';
            out[n++] = r;
        } else if (c >= 'A' && c <= 'Z') {
            out[n++] = (char)(c + 32);
        } else {
            out[n++] = (char)c;
        }
    }
    out[n] = '\0';
}

/* Peticiones que pertenecen a Buscador o a operaciones de un archivo concreto. */
static int mayordomo_blocked_context(const char *f)
{
    static const char *const blockers[] = {
        "noticia", "internet", " web", "google", "clima", "meteorolog",
        "archivo ", "fichero ", "carpeta ", ".txt", ".log", "/workspace", "/mis_archivos", 0
    };
    for (int i = 0; blockers[i]; ++i)
        if (mayordomo_find_ci(f, blockers[i])) return 1;
    return 0;
}

static int mayordomo_is_request(const char *f)
{
    static const char *const words[] = {
        "muestra", "mostrar", "ensena", "dime", "indica", "lista", "listar", "consulta",
        "comprueba", "revisa", "diagnostica", "cuant", "que ", "cual", "como ", "ver ",
        "dame", "necesito", "quiero", "hay ", "show", "check", "status", "estado",
        "verifica", "ejecuta", "haz ", "crea ", "sincroniza", "genera", 0
    };
    for (int i = 0; words[i]; ++i)
        if (mayordomo_find_ci(f, words[i])) return 1;
    return 0;
}

struct mayordomo_skill {
    const char *keys;      /* frases clave separadas por '|' (sin tildes) */
    const char *command;   /* comando nativo del shell a ejecutar */
    const char *label;
};

/* Tabla de lenguaje natural -> comando. Los comandos directos ('ps', 'pci'...) ya
 * funcionan sin tabla porque Mayordomo consulta cmd_table en vivo. */
static const struct mayordomo_skill MAYORDOMO_SKILLS[] = {
    { "arbol de memoria|memoria estructurada|memoria de los agentes|memoria cognitiva", "mem_tree", "Arbol de memoria de los agentes" },
    { "estado del sistema|resumen del sistema|informacion del sistema|info del sistema|diagnostico general|panorama general|como esta el sistema|como va el sistema", "sysinfo", "Resumen del estado del sistema" },
    { "procesos|proceso |hilos|threads|tareas en segundo plano|tabla de hilos", "ps", "Procesos e hilos del kernel" },
    { "uptime|tiempo encendido|tiempo de actividad|cuanto lleva encendido|cuanto tiempo lleva", "uptime", "Tiempo de actividad" },
    { "fecha|que hora es|hora del sistema|que dia es", "date", "Fecha y hora del sistema" },
    { "variables de entorno|variables del sistema", "env", "Variables de entorno" },
    { "dispositivos pci|bus pci|dispositivos conectados|hardware pci", "pci", "Dispositivos PCI" },
    { "tabla arp|cache arp", "arp", "Cache ARP" },
    { "estadisticas de red|trafico de red|paquetes de red", "stats", "Estadisticas de red" },
    { "la red|conectividad|direccion ip|tarjeta de red|configuracion de red", "status", "Estado de la red" },
    { "servidor llm|estado del llm|modelo de lenguaje", "health", "Estado del servidor LLM" },
    { "suite de pruebas|autotest|integridad del sistema|verifica el sistema|pruebas del sistema", "test_suite", "Suite de verificacion del kernel" },
    { "registros de la cpu|paginacion|cr0|cr3|cr4|modo largo|estado de la cpu", "mem", "Estado de CPU y paginacion" },
    { "arbol de archivos|estructura de archivos|arbol del disco|arbol de directorios", "tree", "Arbol de archivos" },
    { "historial de comandos|historial", "history", "Historial de comandos" },
    { "codigo fuente|fuentes del kernel|archivos fuente", "src_ls", "Fuentes del kernel" },
    { "fuentes tipograficas|tipografias|fuentes disponibles", "font", "Fuentes tipograficas" },
    { "punteros del raton|cursores del raton", "cursor", "Punteros del raton" },
    { "haz un checkpoint|crea un checkpoint|guarda un checkpoint|copia de seguridad del sistema de archivos", "checkpoint", "Checkpoint del sistema de archivos" },
    { "sincroniza el disco|sincroniza los archivos|fs-sync|vuelca a disco", "fs-sync", "Sincronizacion con el disco" },
    { "ficha del sistema|somafetch", "somafetch", "Ficha del sistema" },
    { "cuanto ocupan|uso del disco por archivo|que archivos ocupan", "du", "Uso de disco por archivo" },
    { 0, 0, 0 }
};

static const struct mayordomo_skill *mayordomo_skill_find(const char *f)
{
    for (int i = 0; MAYORDOMO_SKILLS[i].keys; ++i) {
        const char *k = MAYORDOMO_SKILLS[i].keys;
        while (*k) {
            char key[48];
            uint32_t n = 0;
            while (*k && *k != '|' && n + 1 < sizeof(key)) key[n++] = *k++;
            key[n] = '\0';
            if (*k == '|') ++k;
            if (n && mayordomo_find_ci(f, key)) return &MAYORDOMO_SKILLS[i];
        }
    }
    return 0;
}

static const struct mayordomo_skill *mayordomo_skill_for(const char *mission)
{
    char f[512];
    const struct mayordomo_skill *s;
    mayordomo_fold(mission, f, sizeof(f));
    if (mayordomo_blocked_context(f)) return 0;
    s = mayordomo_skill_find(f);
    if (!s || !mayordomo_is_request(f)) return 0;
    return s;
}

static int mayordomo_is_catalog_query(const char *mission)
{
    char f[512];
    mayordomo_fold(mission, f, sizeof(f));
    return mayordomo_starts_word(f, "ayuda") ||
           mayordomo_find_ci(f, "que puedes hacer") || mayordomo_find_ci(f, "que sabes hacer") ||
           mayordomo_find_ci(f, "que comandos") || mayordomo_find_ci(f, "comandos disponibles") ||
           mayordomo_find_ci(f, "lista de comandos") || mayordomo_find_ci(f, "catalogo") ||
           mayordomo_find_ci(f, "herramientas del sistema") || mayordomo_find_ci(f, "que herramientas") ||
           mayordomo_find_ci(f, "capacidades") || mayordomo_find_ci(f, "funcionalidades") ||
           mayordomo_find_ci(f, "que funciones");
}

/* Primer termino de la peticion que es un comando real del shell. */
static int mayordomo_command_token(const char *f, char *out, uint32_t cap)
{
    static const char *const skip[] = { "ayuda", "help", "comando", "comandos", "herramientas", 0 };
    while (*f) {
        uint32_t n = 0;
        while (*f && !((*f >= 'a' && *f <= 'z') || (*f >= '0' && *f <= '9') || *f == '_' || *f == '-')) ++f;
        while ((*f >= 'a' && *f <= 'z') || (*f >= '0' && *f <= '9') || *f == '_' || *f == '-') {
            if (n + 1 < cap) out[n] = *f;
            ++n; ++f;
        }
        if (n >= 2 && n < cap) {
            int ignore = 0;
            out[n] = '\0';
            for (int i = 0; skip[i]; ++i)
                if (mayordomo_starts_word(out, skip[i]) && out[mayordomo_lower(0) * 0 + 0] != '\0') {
                    uint32_t l = 0;
                    while (skip[i][l]) ++l;
                    if (l == n) ignore = 1;
                }
            if (!ignore && shell_command_info(out, 0, 0)) return 1;
        }
    }
    return 0;
}

static const char *mayordomo_ram_command(const char *mission)
{
    char f[512];
    mayordomo_fold(mission, f, sizeof(f));
    if (mayordomo_find_ci(f, "detall") || mayordomo_find_ci(f, "desglos") ||
        mayordomo_find_ci(f, "completo") || mayordomo_find_ci(f, "completa") ||
        mayordomo_find_ci(f, "a fondo")) return "ram -v";
    if (mayordomo_find_ci(f, "resumen") || mayordomo_find_ci(f, "breve") ||
        mayordomo_find_ci(f, "rapido") || mayordomo_find_ci(f, "corto") ||
        mayordomo_find_ci(f, "una linea")) return "ram -s";
    return "ram";
}

/* Regenera el catalogo de herramientas en /mem (solo escribe si ha cambiado). */
void agent_refresh_knowledge(void)
{
    uint32_t p = 0, n = 0;
    char *fresh = (char *)kmalloc(MAYORDOMO_KNOWLEDGE_MAX);
    char *old   = (char *)kmalloc(MAYORDOMO_KNOWLEDGE_MAX);
    if (!fresh || !old) {
        if (fresh) kfree(fresh);
        if (old) kfree(old);
        return;
    }
    fresh[0] = '\0';
    fb_puts(fresh, MAYORDOMO_KNOWLEDGE_MAX, &p,
            "HERRAMIENTAS DEL SISTEMA (generado automaticamente desde la tabla de comandos del shell)\n"
            "[A] = ejecutable por los agentes (SOMA y Mayordomo). El resto solo desde la terminal del usuario.\n"
            "Mayordomo ejecuta directamente cualquier comando [A] y entiende lenguaje natural sobre RAM, disco,\n"
            "archivos, procesos, red, PCI, fecha, uptime, variables de entorno y estado general del sistema.\n\n");
    shell_format_catalog(fresh + p, MAYORDOMO_KNOWLEDGE_MAX - p, 0, 1, 1);
    while (fresh[n]) ++n;
    {
        int r = vfs_read(MAYORDOMO_KNOWLEDGE_FILE, old, MAYORDOMO_KNOWLEDGE_MAX);
        if (r < 0 || (uint32_t)r != n || memcmp(old, fresh, n) != 0) {
            /* Sin hook: no queremos que el escritorio abra el Notepad por esto. */
            void (*hook)(const char *, const char *, uint32_t) = vfs_live_hook;
            vfs_live_hook = 0;
            vfs_write(MAYORDOMO_KNOWLEDGE_FILE, fresh, n);
            vfs_live_hook = hook;
        }
    }
    kfree(fresh);
    kfree(old);
}

static int mayordomo_should_handle(const char *mission)
{
    if (ar_mayordomo(mission)) return 1;                       /* SOMA_251_RUTAS: por palabras (antes "programa" contenia "ram") */
    (void)mayordomo_should_handle_base;
    if (mayordomo_skill_for(mission)) return 1;
    return mayordomo_is_catalog_query(mission);
}

static int mayordomo_try_catalog(const char *mission)
{
    char f[512], tok[32], cmd[48];
    uint32_t p = 0;
    if (!mayordomo_is_catalog_query(mission)) return 0;
    mayordomo_fold(mission, f, sizeof(f));
    if (mayordomo_command_token(f, tok, sizeof(tok))) {
        cmd[0] = '\0';
        fb_puts(cmd, sizeof(cmd), &p, "help ");
        fb_puts(cmd, sizeof(cmd), &p, tok);
        mayordomo_dispatch("Ayuda del comando", cmd);
        return 1;
    }
    {
        int detail = mayordomo_find_ci(f, "detalle") || mayordomo_find_ci(f, "descrip") ||
                     mayordomo_find_ci(f, "explica") || mayordomo_find_ci(f, "todos");
        agent_last_response[0] = '\0';
        fb_puts(agent_last_response, sizeof(agent_last_response), &p,
                "[Mayordomo] Herramientas del sistema que conozco (catalogo vivo del shell; los comandos nuevos se incorporan solos):\n");
        shell_format_catalog(agent_last_response + p, (uint32_t)sizeof(agent_last_response) - p - 220, 1, detail, 0);
        while (agent_last_response[p]) ++p;
        fb_puts(agent_last_response, sizeof(agent_last_response), &p,
                "Pidelo en lenguaje natural ('muestra la RAM', 'que procesos hay', 'busca un archivo llamado X') "
                "o con 'ayuda <comando>'.\n");
        mayordomo_store_reply(agent_last_response, 1);
    }
    return 1;
}

static int mayordomo_try_skill(const char *mission)
{
    const struct mayordomo_skill *s = mayordomo_skill_for(mission);
    if (!s) return 0;
    mayordomo_dispatch(s->label, s->command);
    return 1;
}

static int mayordomo_try_command(const char *mission)
{
    static const char *const excluded[] = { "find", "delegate", "vsoma", "gui", "source", "sh", "spawn", "bg", 0 };
    char name[32];
    uint32_t n = 0, flags = 0;

    if (mayordomo_starts_word(mission, "mkdir")) {
        const char *p = mission + 5;
        while (*p == ' ' || *p == '\t') ++p;
        mayordomo_make_folder(p);
        return 1;
    }
    while (mission[n] && mission[n] != ' ' && mission[n] != '\t' && n + 1 < sizeof(name)) {
        name[n] = mayordomo_lower(mission[n]);
        ++n;
    }
    name[n] = '\0';
    if (!n || (mission[n] && mission[n] != ' ' && mission[n] != '\t')) return 0;
    for (int i = 0; excluded[i]; ++i)
        if (mayordomo_starts_word(name, excluded[i])) return 0;
    if (!shell_command_info(name, &flags, 0)) return 0;
    if (!(flags & CMD_F_SAFE)) {
        char reply[200];
        uint32_t p = 0;
        reply[0] = '\0';
        fb_puts(reply, sizeof(reply), &p, "[Mayordomo] El comando '");
        fb_puts(reply, sizeof(reply), &p, name);
        fb_puts(reply, sizeof(reply), &p, "' no esta autorizado para agentes; ejecutalo tu desde la terminal.");
        mayordomo_store_reply(reply, 1);
        return 1;
    }
    mayordomo_dispatch("Comando nativo", mission);
    return 1;
}


#include "lcm_soma.inc"   /* SOMA_257_LCM: el LCM en el agente (charla, voz natural, correcciones; sustituye al pegamento del 253) */

/* SOMA_266_AVISO: antes de ir al modelo de lenguaje, el LCM dice al momento que se va a hacer y cuanto suele tardar (en el orbe, en
 * la conversacion, en voz alta si esta activado y en el terminal). Al acabar se apunta lo que tardo de verdad, para la proxima. */
uint64_t timer_get_uptime_ms(void);
void gui_aviso(const char *texto);                     /* src/ui/gui_agente.c */
static int g_av_tipo; static uint64_t g_av_t0;
static void agent_aviso(int tipo, const char *mission)
{
    static char t[900];
    const char *lenguaje = 0; int editar = 0;
    if (tipo == LCM_AV_PROGRAMA) {
        lenguaje = cc_mission_wants_html(mission) ? "HTML" : cc_mission_wants_js(mission) ? "JavaScript"   /* SOMA_290_VOZ_CODIGO: tambien web */
                 : cc_mission_wants_c(mission) ? "C" : cc_mission_wants_python(mission) ? "Python" : "SOMA-LANG";
        static const char *const ed[] = { "modifica", "corrige", "arregla", "mejora", "cambia", "anade", "añade", "quita", "actualiza", 0 };
        for (int i = 0; ed[i] && !editar; ++i) editar = mayordomo_has(mission, ed[i]);
    }
    if (tipo == LCM_AV_DOCUMENTO) editar = mayordomo_has(mission, "maquetador revisa") || mayordomo_has(mission, "revisa el documento");
    g_av_tipo = lcm_del_usuario() ? tipo : 0;                    /* lo que pide otro agente no se cuenta */
    g_av_t0 = timer_get_uptime_ms();
    if (!lcm_aviso_texto(tipo, mission, lenguaje, editar, t, sizeof t)) return;
    kprint("\n\033[1;33m[SOMA] "); kprint(t); kprint("\033[0m\n");
    gui_fase("lcm");                                             /* lo dice el LCM: primero en la barra de fases */
    gui_aviso(t);
}
static void agent_aviso_fin(int contar)
{
    if (g_av_tipo && contar) lcm_aviso_mide(g_av_tipo, timer_get_uptime_ms() - g_av_t0);
    g_av_tipo = 0;
}

static void mayordomo_run(const char *mission)
{
    while (*mission == ' ' || *mission == '\t') ++mission;
    if (!*mission) {
        mayordomo_store_reply("[Mayordomo] Especifica una tarea del sistema (RAM, disco, archivos, busqueda o carpetas).", 1);
        return;
    }
    agent_refresh_knowledge();
    if (mayordomo_try_command(mission)) return;
    if (lcm_mayordomo(mission)) return;      /* SOMA_253_LCM: una orden clara la arma el LCM */
    if (mayordomo_try_catalog(mission)) return;
    if (mayordomo_try_skill(mission)) return;

    if (mayordomo_has(mission, "ejecuta") || mayordomo_has(mission, "run ") ||
        mayordomo_has(mission, "corre ") || mayordomo_has(mission, "lanza ")) {
        char value[FS_NAME_MAX + 8], path[FS_NAME_MAX + 8], command[FS_NAME_MAX + 16];
        if (mayordomo_extract_value(mission, value, sizeof(value)) &&
            mayordomo_resolve_path(value, path, sizeof(path))) {
            uint32_t p = 0;
            fb_puts(command, sizeof(command), &p, "run ");
            fb_puts(command, sizeof(command), &p, path);
            mayordomo_dispatch("Ejecutando script SOMA-LANG", command);
            return;
        }
    }
    if (ar_word(mission, "ram") || ar_word(mission, "heap") ||
        ar_word(mission, "memoria")) {
        mayordomo_dispatch("Telemetria de RAM y heap", mayordomo_ram_command(mission));
        return;
    }
    if (mayordomo_has(mission, "espacio") || mayordomo_has(mission, "almacenamiento") ||
        mayordomo_has(mission, "capacidad") || mayordomo_has(mission, "df")) {
        mayordomo_dispatch("Capacidad de disco y VFS", "df");
        return;
    }
    if ((mayordomo_has(mission, "busca") || mayordomo_has(mission, "buscar") ||
         mayordomo_has(mission, "encuentra") || mayordomo_has(mission, "localiza") ||
         mayordomo_has(mission, "find ")) &&
        (mayordomo_has(mission, "archivo") || mayordomo_has(mission, "fichero") ||
         mayordomo_has(mission, "file ") || mayordomo_has(mission, ".txt") ||
         mayordomo_has(mission, ".c") || mayordomo_has(mission, ".h") ||
         mayordomo_has(mission, ".log"))) {
        mayordomo_find_file(mission);
        return;
    }
    if ((mayordomo_has(mission, "crea") || mayordomo_has(mission, "crear") ||
         mayordomo_has(mission, "create ")) &&
        (mayordomo_has(mission, "carpeta") || mayordomo_has(mission, "directorio") ||
         mayordomo_has(mission, "folder ") || mayordomo_has(mission, "directory "))) {
        char value[FS_NAME_MAX + 8];
        if (mayordomo_extract_value(mission, value, sizeof(value))) mayordomo_make_folder(value);
        else mayordomo_store_reply("[Mayordomo] Indica el nombre de la carpeta que debo crear.", 1);
        return;
    }
    if ((mayordomo_has(mission, "elimina") || mayordomo_has(mission, "borrar") ||
         mayordomo_has(mission, "borra") || mayordomo_has(mission, "delete ") ||
         mayordomo_has(mission, "remove ")) &&
        (mayordomo_has(mission, "archivo") || mayordomo_has(mission, "fichero") ||
         mayordomo_has(mission, "ruta ") || mayordomo_has(mission, "/workspace/"))) {
        char value[FS_NAME_MAX + 8], path[FS_NAME_MAX + 8];
        if (!mayordomo_extract_value(mission, value, sizeof(value)) ||
            !mayordomo_resolve_path(value, path, sizeof(path))) {
            mayordomo_store_reply("[Mayordomo] Indica la ruta exacta del archivo a eliminar.", 1);
        } else if (!mayordomo_is_user_path(path)) {
            mayordomo_store_reply("[Mayordomo] Por seguridad solo elimino archivos de /workspace o /mis_archivos.", 1);
        } else if (vfs_delete(path) == 0) {
            char reply[256]; uint32_t p = 0;
            fb_puts(reply, sizeof(reply), &p, "[Mayordomo] Archivo eliminado: ");
            fb_puts(reply, sizeof(reply), &p, path);
            mayordomo_store_reply(reply, 1);
        } else {
            mayordomo_store_reply("[Mayordomo] No se pudo eliminar el archivo (ruta inexistente o protegida).", 1);
        }
        return;
    }
    if ((mayordomo_has(mission, "contenido del archivo") || mayordomo_has(mission, "contenido del fichero") ||
         mayordomo_has(mission, "lee archivo") || mayordomo_has(mission, "leer archivo") ||
         mayordomo_has(mission, "cat ")) &&
        (mayordomo_has(mission, ".txt") || mayordomo_has(mission, ".log") ||
         mayordomo_has(mission, ".c") || mayordomo_has(mission, "/workspace/") ||
         mayordomo_has(mission, "/mis_archivos/"))) {
        char value[FS_NAME_MAX + 8], path[FS_NAME_MAX + 8], command[FS_NAME_MAX + 16];
        if (!mayordomo_extract_value(mission, value, sizeof(value)) ||
            !mayordomo_resolve_path(value, path, sizeof(path))) {
            mayordomo_store_reply("[Mayordomo] Indica la ruta del archivo que debo leer.", 1);
        } else {
            uint32_t p = 0;
            fb_puts(command, sizeof(command), &p, "cat ");
            fb_puts(command, sizeof(command), &p, path);
            mayordomo_dispatch("Contenido del archivo", command);
        }
        return;
    }
    if ((mayordomo_has(mission, "crea") || mayordomo_has(mission, "crear") ||
         mayordomo_has(mission, "create ")) && mayordomo_has(mission, "archivo") &&
        !mayordomo_has(mission, "contenido") && !mayordomo_has(mission, "texto") &&
        !mayordomo_has(mission, "sobre ") && !mayordomo_has(mission, "informe")) {
        char value[FS_NAME_MAX + 8], path[FS_NAME_MAX + 8];
        if (!mayordomo_extract_value(mission, value, sizeof(value)) ||
            !mayordomo_resolve_path(value, path, sizeof(path))) {
            mayordomo_store_reply("[Mayordomo] Indica el nombre del archivo que debo crear.", 1);
        } else if (!mayordomo_is_user_path(path)) {
            mayordomo_store_reply("[Mayordomo] Por seguridad solo creo archivos en /workspace o /mis_archivos.", 1);
        } else if (vfs_write(path, "", 0) >= 0) {
            char reply[256]; uint32_t p = 0;
            fb_puts(reply, sizeof(reply), &p, "[Mayordomo] Archivo vacio creado: ");
            fb_puts(reply, sizeof(reply), &p, path);
            mayordomo_store_reply(reply, 1);
        } else {
            mayordomo_store_reply("[Mayordomo] No se pudo crear el archivo (VFS sin espacio o ruta demasiado larga).", 1);
        }
        return;
    }
    if (mayordomo_has(mission, "disco") || mayordomo_has(mission, "archivos") ||
        mayordomo_has(mission, "ficheros") || mayordomo_has(mission, "contenido del disco") ||
        mayordomo_has(mission, "listar") || mayordomo_has(mission, "lista los archivos") ||
        mayordomo_has(mission, "list files") || mayordomo_has(mission, "ls ")) {
        mayordomo_dispatch("Listado completo del sistema de archivos", "ls -a /");
        return;
    }
    if (mayordomo_has(mission, "sistema") || mayordomo_has(mission, "hardware") ||
        mayordomo_has(mission, "estado") || mayordomo_has(mission, "uptime")) {
        mayordomo_dispatch("Estado del sistema", "status");
        return;
    }
    mayordomo_store_reply("[Mayordomo] No he identificado la operacion. Usa una tarea concreta: 'muestra la RAM', 'muestra el contenido del disco', 'busca un archivo llamado X' o 'crea una carpeta llamada X'.", 1);
}

/* SOMA_LLM_COMPLETENESS_GUARD_V1
 * Detecta JSON incompleto y evita escribir programas .soma truncados.
 * Se ejecuta antes de dispatch_agent_command: el VFS nunca recibe ese cuerpo.
 */
static uint32_t llmfix_len(const char *s)
{
    uint32_t n = 0;
    while (s && s[n]) ++n;
    return n;
}

static int llmfix_count(const char *hay, const char *needle)
{
    int count = 0;
    uint32_t nlen = llmfix_len(needle);
    const char *p = hay;
    if (!hay || !needle || !nlen) return 0;
    while ((p = find_substr(p, needle)) != 0) { ++count; p += nlen; }
    return count;
}

/* Valida que exista un objeto JSON equilibrado, ignorando llaves dentro de strings.
 * Acepta texto explicativo antes/despues; el parser actual sigue extrayendo campos.
 */
static int llmfix_json_complete(const char *s)
{
    const char *p = s;
    char stack[64];
    uint32_t depth = 0;
    int in_string = 0, escaped = 0, started = 0, closed = 0;
    if (!s) return 0;
    while (*p) {
        char c = *p++;
        if (!started) {
            if (c != '{') continue;
            started = 1;
            stack[depth++] = '{';
            continue;
        }
        if (closed) continue;
        if (in_string) {
            if (escaped) { escaped = 0; continue; }
            if (c == '\\') { escaped = 1; continue; }
            if (c == '"') in_string = 0;
            continue;
        }
        if (c == '"') { in_string = 1; continue; }
        if (c == '{' || c == '[') {
            if (depth >= sizeof(stack)) return 0;
            stack[depth++] = c;
        } else if (c == '}' || c == ']') {
            char want = (c == '}') ? '{' : '[';
            if (!depth || stack[depth - 1] != want) return 0;
            --depth;
            if (depth == 0) closed = 1;
        }
    }
    return started && closed && !in_string && !escaped && depth == 0;
}

static int llmfix_is_soma_write(const char *cmd)
{
    const char *p = cmd;
    const char *start;
    uint32_t n = 0;
    if (!p) return 0;
    while (*p == ' ' || *p == '\t') ++p;
    if (!(p[0] == 'w' && p[1] == 'r' && p[2] == 'i' &&
          p[3] == 't' && p[4] == 'e' && (p[5] == ' ' || p[5] == '\t'))) return 0;
    p += 5;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p == '\'' || *p == '"') ++p;
    start = p;
    while (*p && *p != ' ' && *p != '\t' && *p != '\'' && *p != '"') { ++p; ++n; }
    return n >= 6 && n >= 5 && start[n-5] == '.' &&
           (start[n-4] == 's' || start[n-4] == 'S') &&
           (start[n-3] == 'o' || start[n-3] == 'O') &&
           (start[n-2] == 'm' || start[n-2] == 'M') &&
           (start[n-1] == 'a' || start[n-1] == 'A');
}

/* Solo acepta write <ruta.soma> '<programa>' con delimitadores balanceados.
 * No intenta demostrar semantica; compile/lint siguen siendo obligatorios.
 */
static int llmfix_soma_write_complete(const char *cmd)
{
    const char *p = cmd, *q, *body, *end;
    char outer, quote = 0, stack[256];
    uint32_t depth = 0;
    int escaped = 0, in_line_comment = 0;
    if (!llmfix_is_soma_write(cmd)) return 1;
    while (*p == ' ' || *p == '\t') ++p;
    p += 5;
    while (*p == ' ' || *p == '\t') ++p;
    /* Saltar primero la ruta; la comilla del cuerpo aparece despues del espacio. */
    if (*p == '\'' || *p == '\"') {
        char path_quote = *p++;
        while (*p && *p != path_quote) { if (*p == '\\' && p[1]) ++p; ++p; }
        if (*p != path_quote) return 0;
        ++p;
    } else {
        while (*p && *p != ' ' && *p != '\t') ++p;
    }
    while (*p == ' ' || *p == '\t') ++p;
    if (*p != '\'' && *p != '\"') return 0;
    outer = *p++;
    body = p;
    end = cmd + llmfix_len(cmd);
    while (end > body && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
    if (end <= body || end[-1] != outer) return 0;
    --end; /* excluye comilla externa de cierre */
    if (end <= body) return 0;

    /* '...' es un marcador prohibido en el perfil SOMA Coder. */
    for (q = body; end - q >= 3; ++q)
        if (q[0] == '.' && q[1] == '.' && q[2] == '.') return 0;

    for (q = body; q < end; ++q) {
        char c = *q;
        if (in_line_comment) {
            if (c == '\n') in_line_comment = 0;
            continue;
        }
        if (quote) {
            if (escaped) { escaped = 0; continue; }
            if (c == '\\') { escaped = 1; continue; }
            if (c == quote) quote = 0;
            continue;
        }
        if (c == '/' && q + 1 < end && q[1] == '/') { in_line_comment = 1; ++q; continue; }
        if (c == '"' || c == '\'') { quote = c; continue; }
        if (c == '{' || c == '(' || c == '[') {
            if (depth >= sizeof(stack)) return 0;
            stack[depth++] = c;
        } else if (c == '}' || c == ')' || c == ']') {
            char want = (c == '}') ? '{' : ((c == ')') ? '(' : '[');
            if (!depth || stack[depth - 1] != want) return 0;
            --depth;
        }
    }
    if (quote || escaped || depth) return 0;
    /* Rechaza finales típicos cortados aunque los delimitadores anteriores cierren. */
    while (end > body && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n')) --end;
    if (end <= body) return 0;
    if (end[-1] == '=' || end[-1] == '+' || end[-1] == '-' || end[-1] == '*' ||
        end[-1] == '/' || end[-1] == ',' || end[-1] == '.') return 0;
    return 1;
}

static void llmfix_save_debug(const char *path, const char *text)
{
    uint32_t n = llmfix_len(text);
    if (path && text && n) (void)vfs_write(path, text, n);
}

/* PARCHE 097: las misiones de programacion van al programador (coder_core), no al bucle generico */
static int programador_should_handle(const char *m)
{
    /* SOMA_251_RUTAS: por palabras completas, y "programa" solo cuenta como verbo al principio ("programa un reloj"): "dime un
     * resumen del programa Erasmus" iba al programador */
    static const char *const no[] = { "historia", "cuento", "documento", "maquet*", "poema", "carta", "informe", "redacta", "redactar", "redaccion",
                                      "noticia", "noticias", "busca en", "investiga", "resumen", "resume", "explica", "explicame",
                                      "articulo", "texto", "post", "entrada", "eslogan", "descripcion", 0 };
    static const char *const verb[] = { "crea", "creame", "haz", "hazme", "escribe", "escribeme", "genera", "desarrolla", "construye", "disena", "modifica",
                                        "mejora", "corrige", "arregla", "implementa", "codifica", "programame", 0 };
    static const char *const noun[] = { "app", "apps", "aplicacion", "programa", "programita", "juego", "calculadora", "reloj", "contador", "cronometro",
                                        "temporizador", "script", "codigo", "soma lang", "snake", "pong", "tetris", "ventana", "boton", "conversor", "agenda",
                                        "lista de tareas",
                                        "pagina web", "paginas web", "sitio web", "una web", "web para", "landing", "pagina html", "en html", "con html",
                                        "en javascript", "con javascript", 0 };   /* SOMA_290_VOZ_CODIGO: las webs (HTML con su JavaScript) tambien */
    if (mayordomo_has(m, ".soma")) return 1;
    if (ar_any(m, no)) return 0;
    const char *t = m; while (*t == ' ') t++;
    int starts_prog = 1; { static const char pg[] = "programa"; for (int i = 0; i < 8; i++) if ((t[i] | 32) != pg[i]) { starts_prog = 0; break; } if (starts_prog && t[8] != ' ' && t[8]) starts_prog = 0; }
    int v = ar_any(m, verb) || starts_prog;
    return v && ar_any(m, noun);
}
/* SOMA_251_RUTAS: respuesta directa (una llamada, texto normal). 1 = respondida, 0 = necesita herramientas, -1 = el modelo fallo. */
static int direct_answer(const struct agent_profile *agent, const char *mission)
{
    static const char SYS_DIRECTO[] =
        "Eres SOMA, el asistente del sistema operativo SOMA. Responde directamente, en el idioma del usuario, con calidad y sin "
        "preambulos: si te piden una redaccion, un texto, una lista, una explicacion o una traduccion, escribela completa y bien "
        "organizada; si es una pregunta, contestala. No uses JSON ni bloques de codigo salvo que te pidan codigo. "
        "Si para responder BIEN necesitas datos actuales de internet, leer o cambiar archivos del equipo, ejecutar programas u "
        "ordenes del sistema, o informacion del propio equipo, responde exactamente " AR_TOOLS_MARK " y nada mas. "
        "Tambien si te piden HACER algo en el equipo (apuntar en la agenda o recordar algo, guardar un contacto, mandar un correo, "
        "poner musica o un video, abrir una aplicacion, crear o cambiar archivos, documentos o presentaciones): tu no puedes hacerlo "
        "desde aqui, asi que responde " AR_TOOLS_MARK ". Nunca digas que has hecho algo que no has hecho.";   /* SOMA_646_ORQUESTA */
    const uint32_t PC = llm_tam()->directa, RC = llm_tam()->texto;   /* SOMA_260_LLM_TAM: antes 8 KB y 32 KB */
    char *prompt = (char *)kmalloc(PC + 1), *reply = (char *)kmalloc(RC + 1);
    if (!prompt || !reply) { if (prompt) kfree(prompt); if (reply) kfree(reply); return 0; }
    uint32_t pl = 0;
    struct rtc_time t; hora_local(&t);                                   /* SOMA_332_HORA: la fecha de donde esta la persona */
    fb_puts(prompt, PC, &pl, "FECHA: "); fb_put_dec(prompt, PC, &pl, t.year); fb_putc(prompt, PC, &pl, '-');
    if (t.month < 10) fb_putc(prompt, PC, &pl, '0');
    fb_put_dec(prompt, PC, &pl, t.month); fb_putc(prompt, PC, &pl, '-');
    if (t.day < 10) fb_putc(prompt, PC, &pl, '0');
    fb_put_dec(prompt, PC, &pl, t.day); fb_puts(prompt, PC, &pl, "\n");
    stm_load_into_prompt(agent, prompt, 6144, &pl);                      /* lo ultimo que se hablo ("ahora en ingles", "mas corto"...) */
    fb_puts(prompt, PC, &pl, "\nPETICION DEL USUARIO:\n");
    fb_puts(prompt, PC, &pl, mission);
    prompt[pl < PC ? pl : PC - 1] = 0;
    gui_thought_update("Respondiendo directamente...");
    kprint("\n\033[1;36m[SOMA] Respuesta directa (una llamada al modelo, sin herramientas)\033[0m\n");
    llm_trace_tag("directa");
    int ok = llm_chat_ex(SYS_DIRECTO, prompt, 0, 0, 6000, reply, RC, 300000);
    kfree(prompt);
    if (ok != 1) {
        uint32_t p = 0; agent_last_response[0] = 0;
        fb_puts(agent_last_response, sizeof agent_last_response, &p, "No pude hablar con el modelo: ");
        fb_puts(agent_last_response, sizeof agent_last_response, &p, llm_last_error[0] ? llm_last_error : "sin respuesta");
        kprint(agent_last_response); kprint("\n");
        kfree(reply);
        return -1;
    }
    { char *a = (char *)find_substr(reply, "<think>"), *b = a ? (char *)find_substr(a, "</think>") : 0;       /* razonamiento fuera */
      if (a && b) { b += 8; uint32_t k = 0; while (b[k]) { a[k] = b[k]; k++; } a[k] = 0; } }
    const char *r = reply; while (*r == ' ' || *r == '\n' || *r == '\r') r++;
    { const char *mk = find_substr(r, AR_TOOLS_MARK); if (mk && mk - r < 40) { kfree(reply); return 0; } }
    char path[96]; uint32_t ap = 0;
    agent_last_response[0] = 0;
    fb_puts(agent_last_response, sizeof agent_last_response, &ap, r);
    if (ar_wants_save(mission, path, sizeof path)) {                           /* se guarda LO YA ESCRITO (sin volver a generarlo) */
        if (!path[0]) { uint32_t q = 0; fb_puts(path, sizeof path, &q, "/workspace/respuesta.txt"); }
        uint32_t n = 0; while (r[n]) n++;
        int w = vfs_write(path, r, n);
        fb_puts(agent_last_response, sizeof agent_last_response, &ap, w >= 0 ? "\n\n(Guardado en " : "\n\n(No se pudo guardar en ");
        fb_puts(agent_last_response, sizeof agent_last_response, &ap, path);
        fb_puts(agent_last_response, sizeof agent_last_response, &ap, ")");
    }
    kprint("\n\033[1;32m[soma] - DICTAMEN FINAL\033[0m\n  \033[1;36m"); kprint(agent_last_response); kprint("\033[0m\n\n");
    stm_append_interaction(agent, mission, agent_last_response);
    kfree(reply);
    return 1;
}

/* SOMA_248_DOC: los documentos con formato (informes, papers, presentaciones, revistas, cartas, CV, email...) los hace el maquetador */
static void maquetador_run(const char *mission)
{
    extern int gui_is_running(void);
    static char path[96];
    kprint("\n\033[1;35m[MAQUETADOR] La mision es un documento con formato: lo redacta, maqueta, revisa y exporta el maquetador.\033[0m\n");
    agent_last_response[0] = '\0';
    /* desde el Maquetador: "maquetador: <tema>" y "maquetador revisa <ruta> [indicaciones]" */
    if ((mission[0] | 32) == 'm' && (mission[1] | 32) == 'a' && (mission[2] | 32) == 'q' && (mission[3] | 32) == 'u' && (mission[4] | 32) == 'e' &&
        (mission[5] | 32) == 't' && (mission[6] | 32) == 'a' && (mission[7] | 32) == 'd' && (mission[8] | 32) == 'o' && (mission[9] | 32) == 'r') {
        mission += 10; while (*mission == ':' || *mission == ' ') mission++;
        if (mission[0] == 'r' && mission[1] == 'e' && mission[2] == 'v' && mission[3] == 'i' && mission[4] == 's' && mission[5] == 'a' && mission[6] == ' ') {
            const char *a = mission + 7; while (*a == ' ') a++;
            uint32_t k = 0; while (a[k] && a[k] != ' ' && k < sizeof path - 1) { path[k] = a[k]; k++; }
            path[k] = 0; a += k; while (*a == ' ') a++;
            int okr = docagent_review(path, a, agent_last_response, sizeof(agent_last_response));
            mayordomo_store_reply(agent_last_response, 1);
            if (okr && gui_is_running()) gui_open_layout_file(path);
            return;
        }
    }
    int ok = docagent_run(mission, agent_last_response, sizeof(agent_last_response), path, sizeof path);
    mayordomo_store_reply(agent_last_response, 1);
    if (ok && path[0] && gui_is_running()) gui_open_layout_file(path);
}
/* SOMA_290_VOZ_CODIGO: SOMA habla mientras programa. Cada fase importante (corregir un fallo, probar otra version, la revision final)
 * se dice en una frase (en el orbe y en voz alta si la voz esta activada), sin pisar lo que se este leyendo y como mucho una cada 8 s.
 * Al terminar, el modelo explica en dos o tres frases que hace el programa y SOMA lo dice; el informe tecnico sigue en el texto. */
extern int voz_speaking(void) __attribute__((weak));
static char g_voz_resp[1400];                          /* lo que el orbe dice al terminar (en vez de leer el informe) */
const char *agent_voz_toma(void);
const char *agent_voz_toma(void) { static char b[sizeof g_voz_resp]; uint32_t i = 0; for (; g_voz_resp[i] && i + 1 < sizeof b; i++) b[i] = g_voz_resp[i]; b[i] = 0; g_voz_resp[0] = 0; return b; }
static int g_pv_rep; static uint64_t g_pv_t;
static void prog_narra(int fase, const char *desc, const char *det)
{
    char t[220]; int n = g_pv_rep;
    if (fase == 4 && !mayordomo_has(desc, "Regenerando")) g_pv_rep++;
    if (!pv_narra(fase, desc, det, n, t, sizeof t)) return;
    uint64_t now = timer_get_uptime_ms();
    if (g_pv_t && now - g_pv_t < 8000) return;
    if (voz_speaking && voz_speaking()) return;                       /* no se corta el aviso ni la frase anterior */
    g_pv_t = now;
    kprint("\033[1;33m[SOMA] "); kprint(t); kprint("\033[0m\n");
    gui_aviso(t);
}
static void programador_run(const char *mission)
{
    extern int gui_is_running(void);
    extern void gui_open_coder_file(const char *path);
    static char target[128];
    kprint("\n\033[1;36m[PROGRAMADOR] La mision es de programacion: la resuelve el programador de SOMA.\033[0m\n");
    coder_pick_target(mission, target, sizeof target);
    agent_last_response[0] = '\0';
    int usuario = delegation_depth == 0;
    static const char *const ed[] = { "modifica", "corrige", "arregla", "mejora", "cambia", "anade", "añade", "quita", "actualiza", 0 };
    int editar = 0; for (int i = 0; ed[i] && !editar; ++i) editar = mayordomo_has(mission, ed[i]);
    editar = editar && vfs_size(target) > 0;
    g_pv_rep = 0; g_pv_t = timer_get_uptime_ms();                    /* el aviso de salida acaba de decirse */
    if (usuario) coder_narrador = prog_narra;
    int ok = coder_run_mission(target, mission, agent_last_response, sizeof(agent_last_response));
    coder_narrador = 0;
    if (usuario) {
        static char expl[700]; expl[0] = 0;
        if (ok) {                                                      /* que hace el programa, dicho para escucharlo */
            uint32_t n = 0; char *src = vfs_read_alloc(target, &n);
            char *pr = src ? (char *)kmalloc(9000) : 0;
            if (pr) {
                static const char SYS_EXPL[] = "Eres SOMA. Explica en 2 o 3 frases cortas, en espanol sencillo y para decirlas en voz alta, que hace este programa "
                                               "y como se usa (teclas, botones). Sin codigo, sin Markdown, sin listas y sin repetir el nombre del archivo.";
                uint32_t q = 0; fb_puts(pr, 9000, &q, "Tarea: "); fb_puts(pr, 9000, &q, mission); fb_puts(pr, 9000, &q, "\n\nPrograma:\n");
                uint32_t k = n < 7000 ? n : 7000; for (uint32_t i = 0; i < k && q + 2 < 9000; i++) pr[q++] = src[i];
                pr[q] = 0;
                gui_fase("escribir");
                llm_trace_tag("explica");
                if (llm_chat_ex(SYS_EXPL, pr, 0, 0, 220, expl, sizeof expl, 60000u) == 1) pv_limpia(expl, 420); else expl[0] = 0;
            }
            if (pr) kfree(pr);
            if (src) kfree(src);
        }
        const char *err = "";
        for (const char *c = agent_last_response; *c; c++) { static const char ue[] = "Ultimo error: "; uint32_t k = 0; while (ue[k] && c[k] == ue[k]) k++; if (!ue[k]) { err = c + k; break; } }
        pv_final(ok, editar, target, expl, err, g_voz_resp, sizeof g_voz_resp);
        /* el texto empieza con lo mismo que se dice; despues, el informe tecnico de siempre */
        uint32_t ln = 0; while (agent_last_response[ln]) ln++;
        char *viejo = (char *)kmalloc(ln + 1);
        if (viejo) {
            for (uint32_t i = 0; i <= ln; i++) viejo[i] = agent_last_response[i];
            uint32_t p = 0; agent_last_response[0] = 0;
            fb_puts(agent_last_response, sizeof agent_last_response, &p, g_voz_resp);
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "\n\n");
            fb_puts(agent_last_response, sizeof agent_last_response, &p, viejo);
            kfree(viejo);
        }
    }
    mayordomo_store_reply(agent_last_response, 1);
    if (ok && gui_is_running()) gui_open_coder_file(target);   /* SOMA_217_STUDIO: la ventana de ese archivo, o una nueva */
}

static void agent_run_core(const char *agent_name, const char *mission);
void agent_run(const char *agent_name, const char *mission)     /* SOMA_277_MEMORIA: la extraccion de hechos espera a que ningun agente este usando el LLM */
{
    if (delegation_depth == 0) g_voz_resp[0] = 0;                      /* SOMA_290_VOZ_CODIGO: nada de una mision anterior */
    agentes_reg_mision(mission);                                        /* SOMA_338_AGENTES (las delegaciones cuentan en la de fuera) */
    memoria_agente_entra();
    agent_run_core(agent_name, mission);
    memoria_agente_sale();
    agentes_reg_fin(agent_last_response);
}
static void agent_run_core(const char *agent_name, const char *mission)
{
    while (*mission == ' ') mission++;
    /* SOMA_193: las URL que escribe el USUARIO en su mision son destinos permitidos. Las de una mision delegada por otro agente no
     * (las redacta el modelo: podrian llevar datos pegados). */
    { extern int shell_agent_mode(void); if (!shell_agent_mode()) agent_net_observe(mission); }
    { extern int shell_agent_mode(void); extern void agent_ordenes_mision(const char *m); if (!shell_agent_mode()) agent_ordenes_mision(mission); }   /* SOMA_398_ORDENES_AGENTE */
    const char *requested_agent = agent_name ? agent_name : "soma";
    extern int pres_ia_quiere(const char *f);                         /* SOMA_636_PRES_IA: las presentaciones van a Presentaciones */
    /* SOMA_646_ORQUESTA: "una carta ... en word" o "una hoja de calculo con ..." son del Procesador de textos y de la Hoja (ar_oficina),
     * no del Maquetador (que hace un PDF/HTML maquetado): antes la carta en Word acababa en el Maquetador */
    int of646 = str_eq_ci(requested_agent, "soma") ? ar_oficina(mission) : 0;
    /* SOMA_646_ORQUESTA: dos tareas encadenadas ("lee el acta y hazme una presentacion con los acuerdos"): al bucle del modelo, que hace
     * cada parte con su herramienta y encarga lo especializado con pide; no a la primera aplicacion que reconozca una palabra */
    int compuesta = str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && !g_solo_rutas && *mission && ar_compuesta(mission);
    if (compuesta) {
        kprint("\n\033[1;33m[ORQUESTACION] Peticion con varias tareas: la hago por pasos con el modelo y las aplicaciones de SOMA.\033[0m\n");
        goto orquesta_llm;
    }
    if (str_eq_ci(requested_agent, "maquetador") || (str_eq_ci(requested_agent, "soma") && docagent_should_handle(mission) && !pres_ia_quiere(mission)
                                                      && of646 != AR_OF_TEXTO && of646 != AR_OF_HOJA)) {   /* SOMA_248_DOC */
        while (*mission == ' ') mission++;
        if (*mission) { agent_aviso(LCM_AV_DOCUMENTO, mission); gui_fase("documento"); maquetador_run(mission); agent_aviso_fin(1); return; }   /* SOMA_259_ORBE; SOMA_266_AVISO */
    }
    if (str_eq_ci(requested_agent, "mayordomo")) {
        gui_fase("mayordomo");                           /* SOMA_259_ORBE */
        mayordomo_run(mission);
        return;
    }
    /* SOMA_251_RUTAS: el programador antes que el Mayordomo ("crea un programa..." acababa ensenando la RAM) */
    if (str_eq_ci(requested_agent, "coder") || (str_eq_ci(requested_agent, "soma") && programador_should_handle(mission))) {
        while (*mission == ' ') mission++;
        if (*mission) { agent_aviso(LCM_AV_PROGRAMA, mission); gui_fase("programador"); programador_run(mission); agent_aviso_fin(1); return; }   /* SOMA_259_ORBE; SOMA_266_AVISO */
    }
    /* SOMA_646_ORQUESTA: una pregunta por lo que hay en pantalla ("que me sale aqui", "lee el error de la terminal", "haz una captura y
     * dime que ves"): se copia la pantalla y se le pasa la imagen al modelo con vision. Desde el panel ya lo hacia el hilo del agente
     * (SOMA_497); esto cubre la Terminal de texto, la orden soma, pide y cualquier otra entrada. */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        int pm = ar_pantalla(mission);
        extern int gui_is_running(void);
        extern int gui_pantalla_pregunta(const char *pregunta, int modo, char *out, uint32_t cap);
        if (pm && gui_is_running()) {
            agent_aviso(LCM_AV_AGENTE, mission);
            int r = gui_pantalla_pregunta(mission, pm, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(r == 0);
            return;
        }
    }
    /* SOMA_646_ORQUESTA: "muestrame los archivos de Documentos que empiecen por a", "cuantos pdf hay en Descargas": una orden exacta
     * (listar), sin modelo y al momento. La lista sale tal cual en el panel y en la Terminal. */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        static char ord_a[320];
        if (ar_archivos(mission, ord_a, sizeof ord_a)) {
            static char sal_a[3000];
            kprint("\n[ARCHIVOS] -> "); kprint(ord_a); kprint("\n");
            gui_fase("lcm"); gui_fase_orden(ord_a);
            sal_a[0] = 0;
            int mu = console_muted; console_muted = 1;
            (void)dispatch_command(ord_a, sal_a, sizeof sal_a);
            console_muted = mu;
            uint32_t p = 0; agent_last_response[0] = 0;
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "[Razonamiento]:\n[ARCHIVOS] ");
            fb_puts(agent_last_response, sizeof agent_last_response, &p, ord_a);
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "\n\n[Dictamen]:\n```\n");
            fb_puts(agent_last_response, sizeof agent_last_response, &p, sal_a[0] ? sal_a : "(la orden no ha devuelto nada)\n");
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "```");
            mayordomo_store_reply(agent_last_response, 0);
            kprint(sal_a); kprint("\n");
            return;
        }
    }
    /* SOMA_646_ORQUESTA: crear carpetas, renombrar, mover, copiar, borrar (a la Papelera), comprimir, leer, resumir/traducir un archivo y
     * buscar por lo que contiene, con las palabras de la persona (orquesta.c). Antes "crea una carpeta Viajes en Documentos" acababa en
     * "mkdir Documentos" y "lee acta_reunion.txt" en "cat acta_reunion.txt" (no encontrado) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        if (orquesta_archivo(mission, agent_last_response, sizeof agent_last_response)) {
            mayordomo_store_reply(agent_last_response, 1);
            return;
        }
    }
    /* SOMA_295_CORREO: el correo desde el orbe (redactar, "envialo", leer y resumir, buscar, abrir). Antes que investigar en internet:
     * "busca el correo de Amazon" es del correo; lo que dice "en internet" no lo coge ar_correo. */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        extern int correo_orbe_hay_borrador(void);
        extern int correo_orbe(int que, const char *mision, char *out, uint32_t cap);
        extern int gui_is_running(void);
        int cr = ar_correo(mission);
        if (cr == AR_CO_ENVIA && !correo_orbe_hay_borrador()) cr = 0;          /* "envialo" sin borrador del orbe: no es del correo */
        if (cr) {
            uint32_t p = 0; agent_last_response[0] = 0;
            if (!gui_is_running()) fb_puts(agent_last_response, sizeof agent_last_response, &p, "El correo vive en el escritorio de SOMA: \303\241brelo con vsoma y p\303\255demelo otra vez.");
            else {
                const char *av = cr == AR_CO_REDACTA ? "Voy a escribir el correo con la IA y te lo dejo en Correo para que lo revises: no se env\303\255a hasta que me lo digas."
                               : cr == AR_CO_LEE ? "Miro tu correo y te cuento lo que hay." : cr == AR_CO_BUSCA ? "Busco en tu correo con la IA." : cr == AR_CO_ENVIA ? "Env\303\255o el correo que te prepar\303\251." : 0;
                if (av) { kprint("\n\033[1;36m[CORREO] "); kprint(av); kprint("\033[0m\n"); gui_fase("lcm"); gui_aviso(av); }
                (void)correo_orbe(cr, mission, agent_last_response, sizeof agent_last_response);
            }
            mayordomo_store_reply(agent_last_response, 1);
            return;
        }
    }
    /* SOMA_433_NOTICIAS_IA: "ultimas noticias sobre Apple": busqueda a fondo de noticias recientes (la IA hace varias busquedas en
     * Google Noticias y escribe un informe con las fuentes). Se ve tambien en la aplicacion Noticias, pestana "Buscar con IA". */
    /* (las de una categoria o un lugar, "noticias de tecnologia", "noticias de Leon", las da la aplicacion: ver SOMA_367 abajo) */
    int nt_tema = 0;
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission && ar_noticias(mission)) {
        extern int nt_intencion(const char *peticion, int *cat, char *lugar, uint32_t lcap);
        int c0 = 0; char l0[64]; l0[0] = 0;                        /* c0 = 0: NTC_PORTADA (no dice categoria) */
        nt_tema = !(nt_intencion(mission, &c0, l0, sizeof l0) && (c0 != 0 || l0[0]));
    }
    if (nt_tema) {
        agent_aviso(LCM_AV_AGENTE, mission);
        extern int noticias_busca_espera(const char *peticion, int ver, char *out, uint32_t cap);
        kprint("\n\033[1;36m[NOTICIAS] Busco las noticias mas recientes (varias busquedas) y te preparo un informe con las fuentes.\033[0m\n");
        gui_fase("buscar");
        agent_last_response[0] = '\0';
        int ok = noticias_busca_espera(mission, 1, agent_last_response, sizeof agent_last_response);
        mayordomo_store_reply(agent_last_response, 1);
        agent_aviso_fin(ok);
        return;
    }
    /* SOMA_438_WIKIPEDIA: "abre la wikipedia" y "busca en la wikipedia..." / "segun la wikipedia...": con una Wikipedia descargada,
     * responde la IA con ella (sin conexion); sin descargar, lo de siempre (buscar en internet) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        int wr = ar_wiki(mission);
        extern int wiki_disponible(void);
        extern int wiki_pregunta(const char *pregunta, char *out, uint32_t cap);
        extern void gui_open_wiki(const char *titulo);
        extern int gui_is_running(void);
        if (wr == AR_WI_ABRE || (wr == AR_WI_PREGUNTA && wiki_disponible())) {
            uint32_t p = 0; agent_last_response[0] = 0;
            if (wr == AR_WI_ABRE) {
                if (gui_is_running()) { gui_open_wiki(0); fb_puts(agent_last_response, sizeof agent_last_response, &p, "Wikipedia abierta. Desde Biblioteca puedes descargarla o actualizarla para usarla sin conexi\303\263n."); }
                else fb_puts(agent_last_response, sizeof agent_last_response, &p, "La Wikipedia es una ventana del escritorio (vsoma); desde aqu\303\255: wiki pregunta <pregunta>.");
                mayordomo_store_reply(agent_last_response, 1); return;
            }
            static const char av[] = "Busco en la Wikipedia descargada (sin conexi\303\263n) y la IA te responde con el art\303\255culo.";
            agent_aviso(LCM_AV_AGENTE, mission);
            kprint("\n\033[1;36m[WIKIPEDIA] "); kprint(av); kprint("\033[0m\n");
            gui_fase("buscar"); gui_aviso(av);
            int ok = wiki_pregunta(mission, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(ok);
            return;
        }
    }
    /* SOMA_367_NOTICIAS_ORBE: "noticias locales", "que ha pasado hoy en Espana", "noticias tecnologicas": las da la aplicacion Noticias
     * (sus canales, su resumen con IA citando cada titular), no una busqueda general */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        extern int nt_intencion(const char *peticion, int *cat, char *lugar, uint32_t lcap);
        extern int noticias_responde(int cat, const char *lugar, char *o, uint32_t cap);
        int ncat; char nlugar[64];
        if (nt_intencion(mission, &ncat, nlugar, sizeof nlugar)) {
            agent_aviso(LCM_AV_AGENTE, mission);
            kprint("\n\033[1;36m[NOTICIAS] Lo miro en la aplicacion Noticias y te lo resumo.\033[0m\n");
            { extern void chat_fase(const char *que); chat_fase("noticias"); }
            agent_last_response[0] = '\0';
            int ok = noticias_responde(ncat, nlugar, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(ok);
            return;
        }
    }
    /* SOMA_463_PARTITURA_IA: "crea una melodia allegro en do mayor, 3/4, doce compases": la IA la escribe (en ABC), se comprueba y
     * queda en Partituras (guardada en Audio y abierta, lista para oirla) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission && ar_partitura(mission)) {
        extern int partitura_ia_orbe(const char *m, char *o, uint32_t c);
        const char *av = "La compongo con la IA y te la dejo escrita en Partituras.";
        agent_aviso(LCM_AV_PARTITURA, mission);
        kprint("\n\033[1;36m[PARTITURA] "); kprint(av); kprint("\033[0m\n");
        gui_fase("escribir"); gui_aviso(av);
        agent_last_response[0] = '\0';
        int r = partitura_ia_orbe(mission, agent_last_response, sizeof agent_last_response);
        mayordomo_store_reply(agent_last_response, 1);
        agent_aviso_fin(r == 0);
        return;
    }
    /* SOMA_636_PRES_IA: "hazme una presentacion sobre ...": Presentaciones (guion del modelo, un documento, unas notas o la Wikipedia;
     * queda abierta en su ventana para retocarla) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        extern int pres_ia_quiere(const char *f), pres_ia_orbe(const char *f, char *o, uint32_t c);
        if (pres_ia_quiere(mission)) {
            const char *av = "Preparo el guion, lo convierto en diapositivas con su tema y te la dejo abierta en Presentaciones.";
            agent_aviso(LCM_AV_PRESENTA, mission);
            kprint("\n\033[1;36m[PRESENTA] "); kprint(av); kprint("\033[0m\n");
            gui_fase("escribir"); gui_aviso(av);
            agent_last_response[0] = '\0';
            int r = pres_ia_orbe(mission, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(r == 0);
            return;
        }
    }
    /* SOMA_629_MONTAJE_IA: "haz un montaje con los videos de ayer": el montaje automatico (mira los videos, escucha la musica, elige y
     * monta; queda abierto en Montaje) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        extern int montaje_ia_quiere(const char *f), montaje_ia_orbe(const char *f, char *o, uint32_t c);
        if (montaje_ia_quiere(mission)) {
            const char *av = "Busco tus v\303\255deos y fotos, miro cada fotograma, escucho la m\303\272sica y te monto lo mejor en Montaje.";
            agent_aviso(LCM_AV_MONTAJE, mission);
            kprint("\n\033[1;36m[MONTAJE] "); kprint(av); kprint("\033[0m\n");
            gui_fase("escribir"); gui_aviso(av);
            agent_last_response[0] = '\0';
            int r = montaje_ia_orbe(mission, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(r == 0);
            return;
        }
    }
    /* SOMA_369_OFICINA: "escribe una carta ... en Word", "hazme una hoja de calculo con ...", "corrige el documento": el Procesador de textos
     * y la Hoja de calculo (el modelo redacta o da la tabla; queda guardado en Documentos y abierto en su ventana) */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        extern int doc_actual(void);
        extern int oficina_texto(const char *m, char *o, uint32_t c), oficina_hoja(const char *m, char *o, uint32_t c), oficina_edita(const char *m, char *o, uint32_t c);
        int of = ar_oficina(mission);
        if (of == AR_OF_EDITA && doc_actual() < 0) of = 0;
        if (of) {
            const char *av = of == AR_OF_TEXTO ? "Lo redacto con la IA y te lo dejo en el Procesador de textos." : of == AR_OF_HOJA ? "Preparo la tabla con la IA y te la dejo en la Hoja de c\303\241lculo." : "Lo hago con la IA sobre el documento abierto.";
            agent_aviso(LCM_AV_DOCUMENTO, mission);
            kprint("\n\033[1;36m[OFICINA] "); kprint(av); kprint("\033[0m\n");
            gui_fase("escribir"); gui_aviso(av);
            agent_last_response[0] = '\0';
            int r = of == AR_OF_TEXTO ? oficina_texto(mission, agent_last_response, sizeof agent_last_response)
                  : of == AR_OF_HOJA ? oficina_hoja(mission, agent_last_response, sizeof agent_last_response)
                  : oficina_edita(mission, agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(r == 0);
            return;
        }
    }
    /* SOMA_373_MATEMATICO: las matematicas las hace el motor exacto. Un calculo directo ("cuanto es 2+2", "integral de x^2 entre 0 y 3")
     * no pasa por el modelo; un problema con enunciado lo plantea el modelo pidiendo cada operacion al motor (agente "el matematico"). */
    if (str_eq_ci(requested_agent, "matematico") || (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission && matematico_should_handle(mission))) {
        while (*mission == ' ') mission++;
        if (*mission) {
            gui_fase("matematico");
            agent_last_response[0] = '\0';
            if (matematico_directo(mission, agent_last_response, sizeof agent_last_response)) {   /* sin modelo: al momento */
                kprint(agent_last_response); kprint("\n");
                mayordomo_store_reply(agent_last_response, 1);
                return;
            }
            agent_aviso(LCM_AV_AGENTE, mission);
            kprint("\n\033[1;36m[MATEMATICO] El modelo plantea el problema; las cuentas las hace el motor matematico exacto de SOMA.\033[0m\n");
            int ok = matematico_run(mission, agent_last_response, sizeof agent_last_response);
            kprint(agent_last_response); kprint("\n");
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(ok);
            return;
        }
    }
    /* SOMA_288_INVESTIGA: investigar en internet de verdad (varias busquedas, leer las paginas, informe con fuentes) */
    int inv_modo = (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) ? ar_investiga(mission) : 0;
    if (inv_modo) {
        agent_aviso(LCM_AV_AGENTE, mission);
        extern int soma_investiga(const char *pregunta, int profundo, char *out, uint32_t cap);
        kprint("\n\033[1;36m[INVESTIGA] Busco en internet, leo las paginas y te preparo un informe con fuentes.\033[0m\n");
        agent_last_response[0] = '\0';
        int ok = soma_investiga(mission, inv_modo == 2, agent_last_response, sizeof agent_last_response);
        mayordomo_store_reply(agent_last_response, 1);
        agent_aviso_fin(ok);
        return;
    }
    /* SOMA_292_PAINT_IA: "dibujame un faro", "pinta un gato en paint": el modelo lo dibuja y Paint lo pinta paso a paso */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission && ar_dibujo(mission)) {
        extern int gui_is_running(void);
        extern void gui_open_paint(const char *path);
        static char tema[120], t[400];
        ps_tema(mission, tema, sizeof tema);
        uint32_t p = 0; agent_last_response[0] = 0;
        if (!gui_is_running()) {
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "Para dibujar hace falta el escritorio de SOMA (Paint es una ventana): abrelo con vsoma y pidemelo otra vez.");
            mayordomo_store_reply(agent_last_response, 1); return;
        }
        p = 0; t[0] = 0; fb_puts(t, sizeof t, &p, "Voy a dibujar "); fb_puts(t, sizeof t, &p, tema);
        fb_puts(t, sizeof t, &p, " en Paint: le pido el dibujo al modelo de IA y lo pinto paso a paso, del fondo a los detalles.");
        kprint("\n\033[1;33m[SOMA] "); kprint(t); kprint("\033[0m\n");
        gui_fase("lcm"); gui_aviso(t);
        gui_open_paint("");
        p = 0;
        if (paint_ia_encargar(tema) != 0) {
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "Paint ya esta haciendo otro dibujo con la IA: espera a que termine y pidemelo otra vez.");
            mayordomo_store_reply(agent_last_response, 1); return;
        }
        gui_fase("pensar");
        static char m[200]; int st = 0, fase = 0; uint64_t t0 = timer_get_uptime_ms(), t2 = 0;
        for (;;) {
            st = paint_ia_estado(m, sizeof m);
            if (st == 1 || st == -1) break;
            uint64_t now = timer_get_uptime_ms();
            if (st == 2 && !fase) { fase = 1; t2 = now; gui_fase("escribir"); }
            if (st == 0 && now - t0 > 420000u) break;                 /* el modelo no termina (el encargo sigue: si llega, se pinta) */
            if (st == 2 && now - t2 > 30000u) break;                  /* Paint no esta a la vista: lo pintara al volver */
            thread_sleep(250);
        }
        if (st == 1) {
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "Listo: he dibujado "); fb_puts(agent_last_response, sizeof agent_last_response, &p, tema);
            fb_puts(agent_last_response, sizeof agent_last_response, &p, " en Paint. Puedes retocarlo con las herramientas, guardarlo con Ctrl+S o quitarlo con Ctrl+Z.");
        } else if (st == -1) {
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "No he podido dibujarlo: "); fb_puts(agent_last_response, sizeof agent_last_response, &p, m[0] ? m : "el modelo no ha dado un dibujo valido");
            fb_puts(agent_last_response, sizeof agent_last_response, &p, ". Prueba a pedirlo de otra forma o mas sencillo.");
        } else if (st == 2) {
            fb_puts(agent_last_response, sizeof agent_last_response, &p, "Ya tengo el dibujo de "); fb_puts(agent_last_response, sizeof agent_last_response, &p, tema);
            fb_puts(agent_last_response, sizeof agent_last_response, &p, ": se esta pintando en la ventana de Paint.");
        } else fb_puts(agent_last_response, sizeof agent_last_response, &p, "El modelo esta tardando mucho con el dibujo; si termina, aparecera solo en Paint.");
        mayordomo_store_reply(agent_last_response, 1);
        return;
    }
    /* SOMA_437_RED: "que dispositivos hay en mi red" (barrido y resumen; se ve en el mapa de la ventana Red) y "abre el mapa de la red" */
    if (str_eq_ci(requested_agent, "soma") && delegation_depth == 0 && *mission) {
        int re = ar_red(mission);
        if (re) {
            extern int gui_is_running(void);
            extern void gui_open_red(void);
            extern int red_cmd(const char *args, char *out, uint32_t cap);
            uint32_t p = 0; agent_last_response[0] = 0;
            if (re == AR_RE_ABRE) {
                if (gui_is_running()) { gui_open_red(); fb_puts(agent_last_response, sizeof agent_last_response, &p, "Mapa de la red abierto: los equipos aparecen seg\303\272n contestan. Elige uno para ver qu\303\251 es y entrar en \303\251l."); }
                else red_cmd("escanea", agent_last_response, sizeof agent_last_response);
                mayordomo_store_reply(agent_last_response, 1); return;
            }
            static const char av[] = "Busco los equipos de tu red local, les pregunto el nombre y miro qu\303\251 servicios tienen (lo ves en el mapa de la Red).";
            agent_aviso(LCM_AV_AGENTE, mission);
            kprint("\n\033[1;36m[RED] "); kprint(av); kprint("\033[0m\n");
            gui_fase("buscar"); gui_aviso(av);
            red_cmd("escanea", agent_last_response, sizeof agent_last_response);
            mayordomo_store_reply(agent_last_response, 1);
            agent_aviso_fin(1);
            return;
        }
    }
    if (g_solo_rutas) { g_ruta_atendida = 0; return; }            /* SOMA_646_ORQUESTA: "pide" no abre otro bucle del modelo */
    int lcm_v = str_eq_ci(requested_agent, "soma") ? lcm_soma(mission) : LCM_SIGUE;   /* SOMA_253_LCM */
    if (lcm_v == LCM_HECHO) return;
    if (((lcm_v == LCM_SIGUE && mayordomo_should_handle(mission)) || (lcm_v == LCM_DUDA_LLM && mayordomo_is_catalog_query(mission)))
        && str_eq_ci(requested_agent, "soma")) {
        agent_run("mayordomo", mission);
        return;
    }
orquesta_llm:                                            /* SOMA_646_ORQUESTA */
    ;
    const struct agent_profile *agent = resolve_agent(requested_agent);
    gui_fase(agent->name);                               /* SOMA_259_ORBE: otro agente (soma no cuenta) */
    if (delegation_depth < MAX_DELEGATION_DEPTH + 2) g_deleg_chain[delegation_depth] = agent->name;   /* SOMA_251_RUTAS */
    /* SOMA_251_RUTAS: respuesta directa. Conversacion, redacciones, explicaciones, traducciones...: UNA llamada al modelo, sin JSON
     * ni herramientas. Si el modelo dice que necesita herramientas (AR_TOOLS_MARK), se sigue por el bucle de siempre. */
    int av_herr = 0;                                                     /* SOMA_266_AVISO */
    if (*mission && str_eq_ci(agent->name, "soma") && delegation_depth == 0 && !compuesta && ar_direct_ok(mission)) {   /* SOMA_646_ORQUESTA: !compuesta */
        agent_aviso(LCM_AV_DIRECTA, mission);                            /* SOMA_266_AVISO */
        int dr = direct_answer(agent, mission);
        agent_aviso_fin(dr == 1);
        if (dr != 0) return;                                             /* 1 respondida; -1 el modelo no contesto (ya se dijo) */
        kprint("[SOMA] La mision necesita herramientas: paso al bucle de agente.\n");
        av_herr = 1;
    }
    if (*mission) agent_aviso(av_herr ? LCM_AV_HERRAMIENTA : LCM_AV_AGENTE, mission);   /* SOMA_266_AVISO */

    if (*mission == '\0') {
        kprint("Uso: "); kprint(agent->name); kprint(" <mision en lenguaje natural>\n");
        return;
    }

    /* Asignación dinámica para soportar delegación y respuestas completas sin truncamiento */
    /* SOMA_260_LLM_TAM: tamanos segun /etc/llm_limites.conf (llm-limites); sin archivo, los de siempre */
    const struct llm_tam *T_ = llm_tam();
    const uint32_t TP = T_->prompt, TR = T_->texto, TT = T_->herramienta, TH = T_->historial, TPASO = T_->paso;
    char *agent_prompt_buf  = (char *)kmalloc(TP + 64);
    char *agent_reply_buf   = (char *)kmalloc(TR + 1);
    char *tool_feedback_buf = (char *)kmalloc(TT + 1);
    char *history_buf       = (char *)kmalloc(TH + 64);
    char *th                = (char *)kmalloc(TR + 1);
    char *cmd_f             = (char *)kmalloc(TR + 1);
    char *patch_f           = (char *)kmalloc(8192);
    char *verdict           = (char *)kmalloc(TR + 1);

    if (!agent_prompt_buf || !agent_reply_buf || !tool_feedback_buf || !history_buf ||
        !th || !cmd_f || !patch_f || !verdict) {
        kprint("agent: error de memoria al inicializar contexto de agente.\n");
        if (agent_prompt_buf) kfree(agent_prompt_buf);
        if (agent_reply_buf) kfree(agent_reply_buf);
        if (tool_feedback_buf) kfree(tool_feedback_buf);
        if (history_buf) kfree(history_buf);
        if (th) kfree(th);
        if (cmd_f) kfree(cmd_f);
        if (patch_f) kfree(patch_f);
        if (verdict) kfree(verdict);
        agent_aviso_fin(0);                                              /* SOMA_266_AVISO */
        return;
    }

    char agent_created_html[128];
    agent_created_html[0] = '\0';

    int requested_files_info = 0;
    (void)requested_files_info;
    if (find_substr(mission, "archivo") != 0 || find_substr(mission, "archivos") != 0 ||
        find_substr(mission, "disco") != 0 || find_substr(mission, "almacenamiento") != 0 ||
        find_substr(mission, "fichero") != 0 || find_substr(mission, "ficheros") != 0 ||
        find_substr(mission, "carpeta") != 0 || find_substr(mission, "carpetas") != 0 ||
        find_substr(mission, "directorio") != 0 || find_substr(mission, "directorios") != 0 ||
        find_substr(mission, "espacio") != 0 || find_substr(mission, "inodo") != 0 ||
        find_substr(mission, "inodos") != 0 || find_substr(mission, "vfs") != 0 ||
        find_substr(mission, "ramfs") != 0 || find_substr(mission, "file") != 0 ||
        find_substr(mission, "files") != 0 || find_substr(mission, "disk") != 0 ||
        find_substr(mission, "storage") != 0) {
        requested_files_info = 1;
    }

    kprint("\n\033[1;35m===============================================================\033[0m\n");
    kprint(" \033[1;36m");
    kprint(agent->display_title);
    kprint("\033[0m\n");
    kprint("\033[1;35m===============================================================\033[0m\n");
    kprint(" Mision: \033[1;37m");
    kprint(mission);
    kprint("\033[0m\n");

    uint32_t hist_len = 0;
    if (agent_resume_pending == 1) {
        agent_resume_pending = 0;
        fb_puts(history_buf, TH, &hist_len, resume_history_stash);
    } else {
        history_buf[0] = '\0';
    }

    uint32_t ap_len = 0;
    int finished = 0;
    int coder_mode = (str_eq_ci(agent->name, "coder") || find_substr(mission, ".soma") != 0);
    int max_steps = coder_mode ? 10 : 8;                              /* SOMA_251_RUTAS: antes 14 */
    int llm_down = 0;
    char save_path[96]; int wants_save = ar_wants_save(mission, save_path, sizeof save_path);

    for (int step = 1; step <= max_steps; ++step) {
        ap_len = 0;
        struct rtc_time cur_t;
        hora_local(&cur_t);                                   /* SOMA_332_HORA: en la zona elegida (antes UTC+2 fijo) */
        uint32_t cur_y = cur_t.year, cur_mo = cur_t.month, cur_d = cur_t.day;

        /* SOMA_251_RUTAS: primero lo que no cambia (identidad, herramientas, reglas) y al final la mision y el historial: el servidor
         * reutiliza el prompt ya procesado de una mision a otra (antes la mision iba al principio y se procesaba todo cada vez) */
        fb_puts(agent_prompt_buf, TP, &ap_len, "IDENTIDAD: ");
        fb_puts(agent_prompt_buf, TP, &ap_len, agent->role_desc);
        fb_puts(agent_prompt_buf, TP, &ap_len, "\nEntorno: SOMA OS Bare-Metal (" MYOS_ARCH_NAME "). Archivos de la persona: Mi unidad en /usuario "
                 "(Documentos, Descargas, Imagenes, Audio, Videos, Proyectos). Tu espacio de trabajo: /workspace.\n\n");   /* SOMA_646_ORQUESTA */

        const char *p_ctx = "HERRAMIENTAS BARE-METAL DISPONIBLES:\n"
                            "  delegate <agente> \"<mision>\"  Delega a mayordomo, buscador o maquetador.\n"
                                                        "  run <ruta.soma>           Compila y ejecuta codigo nativo SOMA-LANG en Ring 0.\n"
                            "  win.*                     Primitivas de ventanas y raton en .soma (create, clear, rect, text, present, mouse).\n" /*PL5_TOOL_WIN*/
                            "  search <consulta>         Busca informacion web en vivo (noticias, eventos, fechas, datos).\n"
                            "  investiga <pregunta>      Investiga en internet: varias busquedas, lee las paginas y devuelve un informe con fuentes [n].\n"   /* SOMA_288_INVESTIGA */
                            "  calc <expresion>          Motor matematico EXACTO (2^100, 1/3+1/6, resuelve(x^2-2=0), deriva(f,x), integra(f,x,a,b), PAGO(...)).\n"   /* SOMA_373_MATEMATICO */
                            "  noticias busca <tema>     Noticias recientes de un tema: varias busquedas en Google Noticias e informe con fuentes [n].\n"   /* SOMA_433_NOTICIAS_IA */
                            "  mem_search <termino>      Busca conceptos o palabras clave en el arbol de memoria /mem/.\n"
                            "  mem_tree                  Muestra el arbol general de memoria estructurada.\n"
                            "  mem_read <nodo>           Lee el contenido de una rama/nodo del arbol de memoria.\n"
                            "  mem_write <nodo> \"<txt>\"  Actualiza o crea un nodo en el arbol de memoria.\n"
                            "  pide \"<peticion>\"         Encarga una parte de la mision a la aplicacion especialista de SOMA, en lenguaje natural, y\n"
                            "                            devuelve su resultado: presentaciones (\"hazme una presentacion de 8 diapositivas sobre X\",\n"
                            "                            \"... a partir de /workspace/notas.md\"), partituras (\"compon una sonata en re menor\"),\n"
                            "                            documentos Word y hojas de calculo (\"escribe una carta ... en word\", \"hazme una hoja de\n"
                            "                            calculo con ...\"), dibujos en Paint, investigar con fuentes, noticias, correo, Wikipedia,\n"
                            "                            la red local, montajes de video y listas de archivos. Usala para lo especializado.\n"
                            "  listar [carpeta] [patron] [-c] [-d] [-f] [-r]   Archivos de una carpeta con filtros (listar Documentos a*,\n"
                            "                            listar /usuario/Descargas *.pdf -c, listar clase *.txt -r). -c cuenta, -d carpetas, -r subcarpetas.\n"
                            "  buscar <palabras>         Busca en Mi unidad por nombre y por contenido (y en el correo).\n"                            "  mirar pantalla \"<pregunta>\"  Copia la pantalla y te devuelve lo que ve en ella un modelo con vision (textos,\n"
                            "                            errores, ventanas, botones). Usala cuando la mision hable de lo que la persona tiene delante.\n"
                            "  mirar <ruta imagen> [pregunta]  Lo mismo con una imagen de Mi unidad.\n"
                            "  textos | hoja | agenda | contactos | correo | partitura | presenta | comprimir | extraer | papelera\n"
                            "                            Ordenes de las aplicaciones (help <orden> da su uso exacto).\n"
                            "  ls [-a] [ruta]            Lista una carpeta (/usuario/..., /workspace). Con comodines: ls /usuario/Documentos/*.txt\n"
                            "  cat <ruta>                Lee el contenido de un archivo.\n"
                            "  write <ruta> \"<texto>\"    Crea o sobrescribe un archivo con texto.\n"
                            "  touch <ruta> | rm <ruta>  Crea archivo vacio o elimina archivo.\n"
                            "  cp <src> <dst> | mv <src> <dst>\n"
                            "  grep [-i] [-l] <patron> [arch]\n"
                            "  ram [-s|-v] | df | sysinfo | status | uptime | date | env | find | du | stat | help [tema]\n"
                            "  ping <ip> | dns <host> | curl <host> [puerto] [ruta]\n"
                            "  src_ls | src_cat <f> [off] | src_grep <f> <pat>\n"
                            "\n"
                            "FORMATO OBLIGATORIO DE RESPUESTA JSON:\n"
                            "{\"thought\":\"resumen operativo breve\",\"action\":\"tool|patch|final\","
                            "\"cmd\":\"comando\",\"patch\":{\"file\":\"src/f.c\","
                            "\"search\":\"exacto\",\"replace\":\"nuevo\"},"
                            "\"verdict\":\"respuesta final si action=final\"}\n"
                            "\n"
                            "EFICIENCIA: si puedes cumplir la mision con lo que sabes (redactar, explicar, responder), hazlo YA con action='final' y el texto completo en verdict. "
                            "Usa herramientas solo para lo que no sabes o no puedes hacer sin ellas, y delega solo tareas especializadas (nunca en ti mismo).\n"
                            "POLITICA DE DIRECTORIOS Y ESPACIOS DE TRABAJO:\n"
                            "1) RUTA PREFERENTE PARA AGENTES: Si creas notas, informes o borradores generados por la IA, usa preferentemente '/workspace/' (ej. '/workspace/notas.txt' o '/workspace/informe.txt') salvo que el usuario pida otra ruta explicita.\n"
                            "2) ARCHIVOS DE USUARIO: los de la persona estan en Mi unidad, /usuario (Documentos, Descargas, Imagenes, Audio, Videos, "
                            "Proyectos). Usa rutas completas (/usuario/Documentos/acta.txt); si no sabes donde esta algo, listar o buscar.\n"   /* SOMA_646_ORQUESTA */
                            "3) Si la mision pide expresamente guardar el resultado en un archivo, SOMA guarda el texto de verdict por ti: no repitas el texto en un write.\n" /*PL7_SOMA_PROMPT SOMA_251_RUTAS*/
                            "4) Solo emite action='final' cuando TODOS los objetivos de la mision esten completamente cumplidos en el hardware.\n"
                            "ORQUESTACION (SOMA_646): una mision con varias partes se hace por pasos, una herramienta por paso: primero averigua lo que "
                            "necesites (investiga, listar, cat, calc), guarda el material en /workspace con write si otra aplicacion lo va a usar, y "
                            "encarga lo especializado con pide. En verdict cuenta lo que se hizo de verdad (rutas, cifras) segun lo que devolvieron las herramientas.\n"
                            "MATEMATICAS (SOMA_373): NUNCA calcules de memoria, ni siquiera 2+2: toda operacion se hace con la herramienta calc y en la "
                            "respuesta solo van cifras que haya devuelto calc o que esten en la mision.\n";
        fb_puts(agent_prompt_buf, TP, &ap_len, p_ctx);
        /* SOMA_CODER_DYNAMIC_GATE_V3 */
        /* SOMA_CODER_CONTEXT_INJECTION: Inyectar el codigo actual del archivo al Coder */
        if (str_eq_ci(agent->name, "coder") && ap_len < 12000) {
            char target_p[96];
            const char *fs;
            target_p[0] = '\0';
            fs = find_substr(mission, "/workspace/");
            if (!fs) fs = find_substr(mission, "/apps/");
            if (!fs) fs = find_substr(mission, "/");
            if (fs) {
                uint32_t pi = 0;
                while (*fs && *fs != ' ' && *fs != ':' && *fs != '\'' && *fs != '"' && pi < sizeof(target_p) - 1)
                    target_p[pi++] = *fs++;
                target_p[pi] = '\0';
            }
            if (target_p[0] != '\0') {
                char *ex_buf = (char *)kmalloc(4096);
                if (ex_buf) {
                    int ex_r = vfs_read(target_p, ex_buf, 4095);
                    if (ex_r > 0) {
                        uint32_t lim, k;
                        ex_buf[ex_r] = '\0';
                        fb_puts(agent_prompt_buf, TP, &ap_len, "\n[CODIGO ACTUAL EN ");
                        fb_puts(agent_prompt_buf, TP, &ap_len, target_p);
                        fb_puts(agent_prompt_buf, TP, &ap_len, " (Base para modificar)]:\n");
                        lim = (ex_r > 1800) ? 1800 : (uint32_t)ex_r;
                        for (k = 0; k < lim && ap_len < TP - 2400; ++k)
                            agent_prompt_buf[ap_len++] = ex_buf[k];
                        if (ex_r > 1800) fb_puts(agent_prompt_buf, TP, &ap_len, "\n[EXTRACTO INCOMPLETO: no copiar como programa completo; solo contexto parcial]\n");
                        fb_puts(agent_prompt_buf, TP, &ap_len, "\n");
                    }
                    kfree(ex_buf);
                }
            }
        }

        inject_agent_memory(agent, agent_prompt_buf, TP, &ap_len, mission);
        fb_puts(agent_prompt_buf, TP, &ap_len, "\nFECHA ACTUAL DEL SISTEMA: ");
        fb_put_dec(agent_prompt_buf, TP, &ap_len, cur_y);
        fb_putc(agent_prompt_buf, TP, &ap_len, '-');
        if (cur_mo < 10) fb_putc(agent_prompt_buf, TP, &ap_len, '0');
        fb_put_dec(agent_prompt_buf, TP, &ap_len, cur_mo);
        fb_putc(agent_prompt_buf, TP, &ap_len, '-');
        if (cur_d < 10) fb_putc(agent_prompt_buf, TP, &ap_len, '0');
        fb_put_dec(agent_prompt_buf, TP, &ap_len, cur_d);
        {   /* SOMA_332_HORA: y la hora local, con su zona */
            char zn[64]; hora_nombre_zona(zn, sizeof zn);
            fb_putc(agent_prompt_buf, TP, &ap_len, ' ');
            if (cur_t.hour < 10) fb_putc(agent_prompt_buf, TP, &ap_len, '0');
            fb_put_dec(agent_prompt_buf, TP, &ap_len, cur_t.hour); fb_putc(agent_prompt_buf, TP, &ap_len, ':');
            if (cur_t.min < 10) fb_putc(agent_prompt_buf, TP, &ap_len, '0');
            fb_put_dec(agent_prompt_buf, TP, &ap_len, cur_t.min);
            fb_puts(agent_prompt_buf, TP, &ap_len, " (hora local: "); fb_puts(agent_prompt_buf, TP, &ap_len, zn); fb_putc(agent_prompt_buf, TP, &ap_len, ')');
        }
        fb_puts(agent_prompt_buf, TP, &ap_len, "\n\nMISION DEL USUARIO: '");
        { const char *p_mval = mission; while (*p_mval && ap_len < TP - 2400) agent_prompt_buf[ap_len++] = *p_mval++; }
        fb_puts(agent_prompt_buf, TP, &ap_len, "'.\n");

        if (hist_len > 0) {
            const char *h_hdr = "\nAcciones ya ejecutadas en pasos anteriores (los cuerpos de write se omiten):\n";
            uint32_t hist_start = 0;
            while (*h_hdr && ap_len < TP - 1) agent_prompt_buf[ap_len++] = *h_hdr++;
            /* El historial completo permanece para auditoría; al LLM solo se le pasan
             * los últimos ~2600 caracteres para que los errores recientes no se pierdan
             * detrás de códigos antiguos y evitar el crecimiento exponencial del prompt. */
            if (coder_mode && hist_len > 2600u) {
                hist_start = hist_len - 2600u;
                while (hist_start < hist_len && history_buf[hist_start] != '\n') hist_start++;
                if (hist_start < hist_len) hist_start++;
                fb_puts(agent_prompt_buf, TP, &ap_len, "[historial Coder reducido a los pasos recientes]\n");
            }
            for (uint32_t h = hist_start; h < hist_len && ap_len < TP - 600; ++h) {
                agent_prompt_buf[ap_len++] = history_buf[h];
            }
        }

        const char *p_rules = "\nInstruccion: Devuelve solo un JSON valido. Para Coder, thought debe ser un resumen operativo de 1-2 frases; no repitas el codigo en thought. cmd debe contener una sola accion concreta y el contenido completo solo dentro de write.";
        while (*p_rules && ap_len < TP - 1) agent_prompt_buf[ap_len++] = *p_rules++;
        agent_prompt_buf[ap_len] = '\0';

        { char tg[40]; uint32_t tq = 0; fb_puts(tg, sizeof tg, &tq, agent->name); fb_puts(tg, sizeof tg, &tq, "/paso "); fb_put_dec(tg, sizeof tg, &tq, (uint64_t)step); llm_trace_tag(tg); }
        if (!llm_chat_json(agent_prompt_buf, agent_reply_buf, TR, 240000)) {   /* SOMA_251_RUTAS: 60 s cortaban textos largos */
            kprint("Error en comunicacion estructurada con el agente.\n");
            llm_down = 1;
            break;
        }

        /* No extraer ni ejecutar campos si el cuerpo JSON del LLM llego truncado. */
        if (!llmfix_json_complete(agent_reply_buf)) {
            const char *why = "LLM-TRUNCATED-JSON: respuesta incompleta o JSON desequilibrado; no se ejecuto ninguna accion. Reintenta con un JSON mas corto y una unica accion.";
            llmfix_save_debug("/tmp/llm_respuesta_incompleta.json", agent_reply_buf);
            history_add_note(history_buf, &hist_len, TH, step, why);
            kprint("\n[LLM TRUNCADO]: JSON incompleto; respuesta guardada en /tmp/llm_respuesta_incompleta.json. Accion no ejecutada.\n");
            if (llmfix_count(history_buf, "LLM-TRUNCATED-") >= 3) {
                const char *fail = "[LLM RESPUESTA INCOMPLETA] Tres respuestas llegaron truncadas o como JSON invalido. No se ejecuto la accion parcial. Revisa /tmp/llm_respuesta_incompleta.json y la capa HTTP del cliente LLM.";
                uint32_t rp = 0, sl = 0;
                agent_last_response[0] = '\0';
                fb_puts(agent_last_response, sizeof(agent_last_response), &rp, fail);
                while (fail[sl]) ++sl;
                (void)vfs_write("/agent/blackboard.txt", fail, sl);
                kprint(fail); kprint("\n");
                finished = 1;
                break;
            }
            continue;
        }

        char act[32];
        act[0] = '\0'; th[0] = '\0'; cmd_f[0] = '\0'; patch_f[0] = '\0'; verdict[0] = '\0';

        llm_json_get(agent_reply_buf, "action", act, sizeof(act));
        llm_json_get(agent_reply_buf, "thought", th, TR);
        { extern void chat_pensamiento(const char *t); chat_pensamiento(th); }   /* SOMA_364_CHAT_VIVO: el chat lo ensena al pulsar "pensando" */
        llm_json_get(agent_reply_buf, "cmd", cmd_f, TR);
        llm_json_get(agent_reply_buf, "patch", patch_f, 8192);
        llm_json_get(agent_reply_buf, "verdict", verdict, TR);


        /* Una respuesta JSON puede estar completa y contener un programa cortado.
         * En ese caso se rechaza ANTES de dispatch_agent_command/write al RamFS. */
        if (str_eq_ci(agent->name, "coder") && llmfix_is_soma_write(cmd_f) &&
            !llmfix_soma_write_complete(cmd_f)) {
            const char *why = "LLM-TRUNCATED-CODE: write .soma incompleto (comillas o delimitadores sin cerrar, o placeholder). No se escribio. Reenvia el programa completo en una sola accion write; reduce thought y no incluyas explicaciones.";
            llmfix_save_debug("/tmp/llm_comando_write_rechazado.txt", cmd_f);
            history_add_note(history_buf, &hist_len, TH, step, why);
            kprint("\n[LLM TRUNCADO]: bloqueada escritura .soma incompleta; diagnostico en /tmp/llm_comando_write_rechazado.txt.\n");
            if (llmfix_count(history_buf, "LLM-TRUNCATED-") >= 3) {
                const char *fail = "[CODER NO VERIFICADO] Tres respuestas generaron JSON/codigo incompleto. Ningun write parcial adicional se ejecutara. Revisa /tmp/llm_comando_write_rechazado.txt y el cliente HTTP LLM.";
                uint32_t rp = 0, sl = 0;
                agent_last_response[0] = '\0';
                fb_puts(agent_last_response, sizeof(agent_last_response), &rp, fail);
                while (fail[sl]) ++sl;
                (void)vfs_write("/agent/blackboard.txt", fail, sl);
                kprint(fail); kprint("\n");
                finished = 1;
                break;
            }
            continue;
        }

        /* Si el modelo produjo razonamiento en <think>...</think>, capturarlo */
        if (th[0] == '\0') {
            const char *t_start = find_substr(agent_reply_buf, "<think>");
            const char *t_end = find_substr(agent_reply_buf, "</think>");
            if (t_start) {
                t_start += 7;
                uint32_t tp = 0;
                while (*t_start && t_start != t_end && tp < 32767) {
                    th[tp++] = *t_start++;
                }
                th[tp] = '\0';
            }
        }

        if (th[0]) {
            gui_thought_update(th);
            kprint("\n  \033[1;35m+-------------------------------------------------------------+\033[0m\n");
            kprint("  \033[1;35m| [Paso ");
            kprint_dec((uint32_t)step);
            kprint(" : Razonamiento IA (");
            kprint(agent->name);
            kprint(")]\033[0m\n");
            kprint("  \033[1;35m+-------------------------------------------------------------+\033[0m\n");
            kprint("   ");
            kprint(th);
            kprint("\n");
        }

        /* Gestión de Parches de Kernel */
                if (find_substr(act, "patch")) {
            const char *ptext = patch_f[0] ? patch_f : agent_reply_buf;
            const char *pfile = find_substr(ptext, "FILE: src/");
            if (pfile) {
                const char *tf = pfile + 10;
                while (*tf == ' ') tf++;
                /* SOMA_307_SEGURIDAD: se mira la RUTA del parche, no todo el texto que la sigue (antes un ".txt" o un ".c"
                 * en cualquier parte de la respuesta del modelo cambiaba la decision) */
                char tf_ruta[160]; agent_ruta_parche(tf, tf_ruta, sizeof tf_ruta);
                int is_c_src = agent_ruta_termina(tf_ruta, ".c") || agent_ruta_termina(tf_ruta, ".h") || agent_ruta_termina(tf_ruta, ".s");
                int is_workspace = (find_substr(tf_ruta, "workspace") != 0 || find_substr(tf_ruta, "mis_archivos") != 0 || agent_ruta_termina(tf_ruta, ".txt"));

                if (is_c_src && !is_workspace) {
                    if (is_patch_target_protected(tf)) {
                        kprint("\n[SEGURIDAD KERNEL] Modificacion denegada: Subsistema protegido.\n");
                        history_add_note(history_buf, &hist_len, TH, step, "tu parche fue rechazado: los subsistemas del core estan PROTEGIDOS.");
                        continue;
                    }
                    kprint("\n[AGENTE AUTONOMO]: Parche de kernel C emitido. Enviando al host...\n");
                    if (agent_patch_attempts >= AGENT_MAX_PATCHES) {
                        kprint("\n[AGENTE AUTONOMO]: limite de parches por mision alcanzado.\n");
                        finished = 1;
                        break;
                    }
                    agent_state_save(agent->name, mission, history_buf, hist_len);
                    host_submit_patch(pfile);
                    vfs_delete(AGENT_STATE_FILE);
                    finished = 1;
                    break;
                }
            }
            kprint("\n[AVISO KERNEL]: 'patch' interceptado. Los archivos en RamFS (/workspace/) deben crearse con 'write'.\n");
            history_add_note(history_buf, &hist_len, TH, step, "RECHAZADO: 'patch' es exclusivo para codigo del kernel (src/*.c). Para crear o editar archivos en RamFS o /workspace/ DEBES usar action='tool' con 'write <ruta> \"<contenido>\"'.");
            continue;
        }

        if (find_substr(act, "tool") || (cmd_f[0] != '\0' && !find_substr(act, "final"))) {
            const char *clean_cmd = cmd_f;
            while (*clean_cmd == ' ') clean_cmd++;

            if (coder_mode && clean_cmd[0] == 'w' && clean_cmd[1] == 'r' &&
                clean_cmd[2] == 'i' && clean_cmd[3] == 't' && clean_cmd[4] == 'e' &&
                clean_cmd[5] == ' ' && find_substr(clean_cmd, ".soma") &&
                coder_write_blocked_by_sequence(history_buf)) {
                char auto_target[96];
                char auto_cmd[128];
                uint32_t acp = 0;

                /* Si la secuencia ya termino, no ejecutar otra escritura redundante. */
                if (coder_sequence_completed(history_buf)) {
                    const char *summary = "[CODER VERIFICADO PARCIALMENTE] El archivo se escribio, compile confirmo 0 errores, lint no encontro errores graves y app fue lanzada. La interaccion grafica y la logica funcional completa requieren prueba manual; no se declara una prueba funcional que no se haya observado.";
                    uint32_t rp = 0, sl = 0;
                    agent_last_response[0] = '\0';
                    fb_puts(agent_last_response, sizeof(agent_last_response), &rp, summary);
                    while (summary[sl]) sl++;
                    vfs_write("/agent/blackboard.txt", summary, sl);
                    stm_append_interaction(agent, mission, summary);
                    kprint("\n"); kprint(summary); kprint("\n");
                    finished = 1;
                    break;
                }

                if (!coder_extract_soma_target(clean_cmd, auto_target, sizeof(auto_target))) {
                    kprint("\n>> [GUARDIA CODER]: Ruta .soma no valida; no se ejecutara ni compilara esa ruta.\n");
                    history_add_note(history_buf, &hist_len, TH, step,
                        "AUTO-COMPILE-ERROR: ruta de write rechazada. Usa una ruta .soma absoluta dentro de /workspace o /apps.");
                    continue;
                }

                /* En vez de repetir 'write' a ciegas, compilar la version que ya esta guardada. */
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, "compile ");
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, auto_target);
                tool_feedback_buf[0] = '\0';
                dispatch_agent_command(auto_cmd, tool_feedback_buf, TT);
                coder_record_auto_result(history_buf, &hist_len, TH, step, auto_cmd, tool_feedback_buf);
                vfs_write("/tmp/last_tool.log", tool_feedback_buf, coder_text_len(tool_feedback_buf));

                if (!coder_compile_output_ok(tool_feedback_buf)) {
                    history_add_note(history_buf, &hist_len, TH, step,
                        "AUTO-COMPILE-ERROR: la version previamente escrita no compila o la salida es ambigua. La siguiente write se permite como reparacion; corrige el diagnostico concreto y vuelve a compilar.");
                    if (coder_count_marker(history_buf, "AUTO-COMPILE-ERROR") >= 3) {
                        const char *failure_summary = "[CODER NO VERIFICADO] Se agotaron la creacion inicial y dos reparaciones: el archivo sigue sin una compilacion confirmada. No se declara exito. Revisa /tmp/last_tool.log y el ultimo diagnostico del compilador.";
                        uint32_t rp = 0, sl = 0;
                        agent_last_response[0] = '\0';
                        fb_puts(agent_last_response, sizeof(agent_last_response), &rp, failure_summary);
                        while (failure_summary[sl]) sl++;
                        vfs_write("/agent/blackboard.txt", failure_summary, sl);
                        stm_append_interaction(agent, mission, failure_summary);
                        kprint("\n"); kprint(failure_summary); kprint("\n");
                        finished = 1;
                        break;
                    }
                    kprint("\n>> [GUARDIA CODER]: Compile automatico detecto un fallo; se habilita una reparacion dirigida.\n");
                    continue;
                }

                /* Compile OK: detectar problemas graves de lint antes del lanzamiento. */
                acp = 0; auto_cmd[0] = '\0';
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, "lint ");
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, auto_target);
                tool_feedback_buf[0] = '\0';
                dispatch_agent_command(auto_cmd, tool_feedback_buf, TT);
                coder_record_auto_result(history_buf, &hist_len, TH, step, auto_cmd, tool_feedback_buf);
                vfs_write("/tmp/last_tool.log", tool_feedback_buf, coder_text_len(tool_feedback_buf));
                if (find_substr(tool_feedback_buf, "E:") || find_substr(tool_feedback_buf, "Placeholder '...'") ||
                    find_substr(tool_feedback_buf, "Codigo vacio")) {
                    history_add_note(history_buf, &hist_len, TH, step,
                        "AUTO-LINT-ERROR: lint detecto uno o mas errores graves. La siguiente write se permite como reparacion dirigida; elimina placeholders y resuelve los avisos E: antes de volver a compilar.");
                    kprint("\n>> [GUARDIA CODER]: Lint detecto errores graves; se habilita reparacion dirigida.\n");
                    continue;
                }

                /* Si compile y lint pasan, completar una sola vez el lanzamiento de la app. */
                acp = 0; auto_cmd[0] = '\0';
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, "app ");
                fb_puts(auto_cmd, sizeof(auto_cmd), &acp, auto_target);
                tool_feedback_buf[0] = '\0';
                dispatch_agent_command(auto_cmd, tool_feedback_buf, TT);
                coder_record_auto_result(history_buf, &hist_len, TH, step, auto_cmd, tool_feedback_buf);
                vfs_write("/tmp/last_tool.log", tool_feedback_buf, coder_text_len(tool_feedback_buf));
                if (!coder_app_output_started(tool_feedback_buf)) {
                    history_add_note(history_buf, &hist_len, TH, step,
                        "AUTO-APP-ERROR: compile y lint pasaron pero no se confirmo el lanzamiento. No afirmes exito; inspecciona el resultado y corrige la causa concreta antes de otra escritura.");
                    kprint("\n>> [GUARDIA CODER]: No se pudo confirmar el lanzamiento; se permite una reparacion dirigida.\n");
                    continue;
                }

                {
                    const char *summary = "[CODER VERIFICADO PARCIALMENTE] Compile OK, lint sin errores graves y lanzamiento de app confirmado. El lanzamiento no demuestra por si solo que todos los botones, eventos o reglas funcionen; realiza una prueba manual de la interfaz antes de afirmar funcionalidad completa.";
                    uint32_t rp = 0, sl = 0;
                    agent_last_response[0] = '\0';
                    fb_puts(agent_last_response, sizeof(agent_last_response), &rp, summary);
                    while (summary[sl]) sl++;
                    vfs_write("/agent/blackboard.txt", summary, sl);
                    stm_append_interaction(agent, mission, summary);
                    kprint("\n"); kprint(summary); kprint("\n");
                    finished = 1;
                    break;
                }
            }

            kprint("\n  \033[1;33m[Accion Hardware] -> Ejecutando:\033[0m \033[1;32m$ ");
            kprint(clean_cmd);
            kprint("\033[0m\n");

            tool_feedback_buf[0] = '\0';
            dispatch_agent_command(clean_cmd, tool_feedback_buf, TT);

            if (clean_cmd[0] == 'w' && clean_cmd[1] == 'r' && clean_cmd[2] == 'i') {
                const char *wp = clean_cmd + 5;
                while (*wp == ' ') wp++;
                char target_f[128]; uint32_t tfp = 0;
                while (*wp && *wp != ' ' && tfp < sizeof(target_f) - 1) target_f[tfp++] = *wp++;
                target_f[tfp] = '\0';
                if (find_substr(target_f, ".html") != 0 || find_substr(target_f, ".htm") != 0) {
                    uint32_t k = 0;
                    while (target_f[k] && k < sizeof(agent_created_html) - 1) {
                        agent_created_html[k] = target_f[k];
                        k++;
                    }
                    agent_created_html[k] = '\0';
                }
            }
            if (find_substr(clean_cmd, "ls") != 0 || find_substr(clean_cmd, "df") != 0 ||
                find_substr(clean_cmd, "tree") != 0) {
                requested_files_info = 1;
            }

            kprint("  \033[0;36m+--- [Resultado Hardware] ----------------------------------+\033[0m\n");
            kprint("  \033[0;36m| \033[0m");
            kprint(tool_feedback_buf);
            kprint("\n  \033[0;36m+-----------------------------------------------------------+\033[0m\n");

            uint32_t fb_len = 0;
            while (tool_feedback_buf[fb_len]) fb_len++;
            vfs_write("/tmp/last_tool.log", tool_feedback_buf, fb_len);

            fb_puts(history_buf, TH, &hist_len, "- Paso ");
fb_put_dec(history_buf, TH, &hist_len, (uint64_t)step);
fb_puts(history_buf, TH, &hist_len, ": ejecutaste '");
            history_append_command(history_buf, TH, &hist_len, clean_cmd);
            fb_puts(history_buf, TH, &hist_len, "' -> Resultado: '");

            if (fb_len > TPASO) {                               /* SOMA_260_LLM_TAM: antes el modelo veia 400 caracteres */
                for (uint32_t k = 0; k < TPASO - 50 && hist_len < TH - 200; ++k) {
                    history_buf[hist_len++] = tool_feedback_buf[k];
                }
                fb_puts(history_buf, TH, &hist_len, " [... salida resumida; completa en /tmp/last_tool.log ...]");
            } else {
                for (uint32_t k = 0; k < fb_len && hist_len < TH - 30; ++k) {
                    history_buf[hist_len++] = tool_feedback_buf[k];
                }
            }
            fb_puts(history_buf, TH, &hist_len, "'\n");
            history_buf[hist_len] = '\0';
            continue;
        }

        /* Evaluación de Dictamen Final */
        if (find_substr(act, "final") || verdict[0] != '\0') {
            /* Manejador Dual: si emitió final pero incluyó un comando write en el mismo paso, ejecutarlo */
            if (cmd_f[0] != '\0') {
                const char *clean_cmd = cmd_f;
                while (*clean_cmd == ' ') clean_cmd++;

                if (coder_mode && clean_cmd[0] == 'w' && clean_cmd[1] == 'r' &&
                    clean_cmd[2] == 'i' && clean_cmd[3] == 't' && clean_cmd[4] == 'e' &&
                    clean_cmd[5] == ' ' && find_substr(clean_cmd, ".soma")) {
                    history_add_note(history_buf, &hist_len, TH, step,
                        "RECHAZADO: no combines write y final. Ejecuta write como accion tool separada, luego compile y app.");
                    continue;
                }
                kprint("\n  \033[1;33m[Accion Hardware Pre-Final] -> Ejecutando:\033[0m \033[1;32m$ ");
                kprint(clean_cmd);
                kprint("\033[0m\n");
                tool_feedback_buf[0] = '\0';
                dispatch_agent_command(clean_cmd, tool_feedback_buf, TT);

                if (clean_cmd[0] == 'w' && clean_cmd[1] == 'r' && clean_cmd[2] == 'i') {
                    const char *wp = clean_cmd + 5;
                    while (*wp == ' ') wp++;
                    char target_f[128]; uint32_t tfp = 0;
                    while (*wp && *wp != ' ' && tfp < sizeof(target_f) - 1) target_f[tfp++] = *wp++;
                    target_f[tfp] = '\0';
                    if (find_substr(target_f, ".html") != 0 || find_substr(target_f, ".htm") != 0) {
                        uint32_t k = 0;
                        while (target_f[k] && k < sizeof(agent_created_html) - 1) {
                            agent_created_html[k] = target_f[k];
                            k++;
                        }
                        agent_created_html[k] = '\0';
                    }
                }
            }

            /* SOMA_251_RUTAS: antes "crea"/"escribe"/"guarda" como trozos de palabra ("describe", "creacion"...) obligaban a escribir un
             * archivo: se rechazaba la respuesta y el modelo tenia que repetir el texto en un write y otra vez en final. Ahora solo si la
             * mision pide guardar, y lo guarda SOMA con el texto que ya hay (sin volver a generarlo). */
            int demands_file = wants_save;
            int file_written = (find_substr(history_buf, "ejecutaste 'write ") != 0 ||
                                find_substr(history_buf, "ejecutaste 'echo ") != 0 ||
                                (cmd_f[0] == 'w' && cmd_f[1] == 'r' && cmd_f[2] == 'i'));

            /* SOMA_CODER_VERIFICATION_GATE */
            int is_coder_mission = (str_eq_ci(agent->name, "coder") || find_substr(mission, ".soma") != 0);
            if (is_coder_mission) {
                const char *write_seen = find_substr_last(history_buf, "ejecutaste 'write ");
                const char *compile_seen = find_substr_last(history_buf, "ejecutaste 'compile ");
                const char *compile_ok = find_substr_last(history_buf, "COMPILE OK");
                const char *compile_ok_alt = find_substr_last(history_buf, "Compilacion exitosa");
                const char *app_seen = find_substr_last(history_buf, "ejecutaste 'app ");
                const char *compile_success = compile_ok;
                const char *launch_seen = find_substr_last(history_buf, "SPAWN OK");
                const char *run_ok = find_substr_last(history_buf, "Programa ejecutado con exito");
                const char *run_done = find_substr_last(history_buf, "Programa finalizado con exito");
                if (compile_ok_alt && (!compile_success || compile_ok_alt > compile_success)) compile_success = compile_ok_alt;
                if (run_ok && (!launch_seen || run_ok > launch_seen)) launch_seen = run_ok;
                if (run_done && (!launch_seen || run_done > launch_seen)) launch_seen = run_done;
                /* Exigir que el ultimo compile tenga exito y que app se lance despues de esa compilacion. */
                if (!write_seen || !compile_seen || !compile_success ||
                    write_seen > compile_seen || compile_seen > compile_success) {
                    kprint("\n>> [GUARDIA CODER]: Falta una compilacion correcta registrada.\n");
                    history_add_note(history_buf, &hist_len, TH, step,
                        "RECHAZADO: ejecuta compile y espera el resultado COMPILE OK antes de finalizar.");
                    continue;
                }
                if (!app_seen || app_seen < write_seen || app_seen < compile_success || app_seen < compile_seen) {
                    kprint("\n>> [GUARDIA CODER]: Falta lanzar app despues de compilar.\n");
                    history_add_note(history_buf, &hist_len, TH, step,
                        "RECHAZADO: tras COMPILE OK ejecuta app <ruta.soma> una vez y espera confirmacion de lanzamiento.");
                    continue;
                }
                if (!launch_seen || launch_seen < app_seen) {
                    history_add_note(history_buf, &hist_len, TH, step,
                        "RECHAZADO: app no tiene confirmacion de lanzamiento/ejecucion en el historial; comprueba su resultado real.");
                    continue;
                }
                char target_soma[80]; target_soma[0] = '\0';
                const char *sm = find_substr(mission, "/workspace/");
                if (!sm) sm = find_substr(mission, "/apps/");
                if (!sm) sm = find_substr(mission, "/");
                if (sm) {
                    uint32_t sp = 0;
                    while (*sm && *sm != ' ' && *sm != ':' && *sm != '\'' && *sm != '"' && sp < sizeof(target_soma) - 1) {
                        target_soma[sp++] = *sm++;
                    }
                    target_soma[sp] = '\0';
                }

                if (target_soma[0] != '\0') {
                    static char chk_code[16384];
                    int r_code = vfs_read(target_soma, chk_code, sizeof(chk_code) - 1);
                    if (r_code <= 0) {
                        kprint("\n>> [GUARDIA CODER]: Bloqueada finalizacion. Archivo vacio o no escrito.\n");
                        history_add_note(history_buf, &hist_len, TH, step, "RECHAZADO: El archivo no fue escrito o contiene un placeholder vacio. Debes escribir el codigo SOMA-LANG COMPLETO con 'write'.");
                        continue;
                    }
                    chk_code[r_code] = '\0';

                    if (find_substr(chk_code, "...") != 0 && r_code < 30) {
                        kprint("\n>> [GUARDIA CODER]: Bloqueada finalizacion. El archivo contiene solo '...'.\n");
                        history_add_note(history_buf, &hist_len, TH, step, "RECHAZADO: Escribiste un placeholder '...'. Escribe el programa completo real con logica de ventanas y botones.");
                        continue;
                    }

                    static uint8_t chk_bc[32768]; uint32_t chk_bclen = 0;
                    int comp_err = lang_compile(chk_code, (uint32_t)r_code, chk_bc, sizeof(chk_bc), &chk_bclen);
                    if (comp_err != 0) {
                        const char *c_msg = lang_get_last_error_msg();
                        uint32_t c_line = lang_get_last_error_line();
                        const char *c_tok = lang_get_last_error_token();

                        kprint("\n>> [GUARDIA CODER]: Bloqueada finalizacion. El archivo NO compila.\n");
                        char rej_buf[384]; uint32_t rp = 0;
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, "RECHAZADO: El archivo ");
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, target_soma);
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, " NO compila. [COMPILER ERROR L");
                        fb_put_dec(rej_buf, sizeof(rej_buf), &rp, c_line);
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, "]: ");
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, c_msg);
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, " (cerca de: '");
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, c_tok);
                        fb_puts(rej_buf, sizeof(rej_buf), &rp, "'). Corrige el codigo usando 'write' y verifica con 'compile'.");

                        history_add_note(history_buf, &hist_len, TH, step, rej_buf);
                        continue;
                    }

                    /* La finalización del Coder exige compilación y ausencia de errores graves de lint. */
                    struct soma_lint_report chk_lint;
                    lang_lint(chk_code, (uint32_t)r_code, &chk_lint);
                    if (chk_lint.hard > 0) {
                        char lint_rej[384];
                        uint32_t lp = 0;
                        int li = 0;
                        while (li < (int)chk_lint.count && chk_lint.msg[li][0] != 'E') li++;
                        fb_puts(lint_rej, sizeof(lint_rej), &lp,
                                "RECHAZADO: lint detectó errores graves; corrige el archivo completo. ");
                        if (li < (int)chk_lint.count)
                            fb_puts(lint_rej, sizeof(lint_rej), &lp, chk_lint.msg[li]);
                        history_add_note(history_buf, &hist_len, TH, step, lint_rej);
                        kprint("\n>> [GUARDIA CODER]: Bloqueada finalización. Lint detectó errores graves.\n");
                        continue;
                    }
                }
            }

            static char saved_note[160]; saved_note[0] = 0;
            if (demands_file && !file_written && !coder_mode && verdict[0]) {
                if (!save_path[0]) { uint32_t q = 0; fb_puts(save_path, sizeof save_path, &q, "/workspace/respuesta.txt"); }
                uint32_t vn = 0; while (verdict[vn]) vn++;
                int w = vfs_write(save_path, verdict, vn);
                uint32_t q = 0; fb_puts(saved_note, sizeof saved_note, &q, w >= 0 ? "\n\n(Guardado en " : "\n\n(No se pudo guardar en ");
                fb_puts(saved_note, sizeof saved_note, &q, save_path); fb_puts(saved_note, sizeof saved_note, &q, ")");
                kprint("\n>> [SOMA]: texto guardado en "); kprint(save_path); kprint("\n");
            }

            const char *v_final = verdict[0] ? verdict : (th[0] ? th : "Mision completada y cambios persistidos en el sistema.");
            kprint("\n\033[1;32m===============================================================\033[0m\n");
            kprint(" \033[1;32m[");
            kprint(agent->name);
            kprint("] - DICTAMEN FINAL\033[0m\n");
            kprint("\033[1;32m===============================================================\033[0m\n");
            kprint("  \033[1;36m");
            kprint(v_final);
            kprint("\033[0m\n\033[1;32m===============================================================\033[0m\n\n");

            stm_append_interaction(agent, mission, v_final);

            uint32_t alr_p = 0;
            if (th[0] != '\0' && verdict[0] != '\0') {
                fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, "[Razonamiento]:\n");
                fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, th);
                fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, "\n\n[Dictamen]:\n");
                fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, v_final);
            } else {
                fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, v_final);
            }
            fb_puts(agent_last_response, sizeof(agent_last_response), &alr_p, saved_note);   /* SOMA_251_RUTAS */

            char bb_update[512];
            uint32_t bbp = 0;
            fb_puts(bb_update, sizeof(bb_update), &bbp, "Ultimo dictamen de [");
            fb_puts(bb_update, sizeof(bb_update), &bbp, agent->name);
            fb_puts(bb_update, sizeof(bb_update), &bbp, "]: ");
            const char *vp = v_final;
            while (*vp && bbp < sizeof(bb_update) - 10) {
                if (*vp != '\n' && *vp != '\r') bb_update[bbp++] = *vp;
                vp++;
            }
            bb_update[bbp] = '\0';
            vfs_write("/agent/blackboard.txt", bb_update, bbp);

            finished = 1;
            break;
        }

        history_add_note(history_buf, &hist_len, TH, step, "formato JSON no reconocido.");
    }

    if (!finished && coder_mode) {
        const char *failure = "[CODER NO VERIFICADO] Se agotaron los pasos sin confirmar escritura, compilacion correcta y lanzamiento. No se declara la tarea terminada; revisa /tmp/last_tool.log y corrige el ultimo error concreto.";
        uint32_t fp = 0, fl = 0;
        agent_last_response[0] = '\0';
        fb_puts(agent_last_response, sizeof(agent_last_response), &fp, failure);
        while (failure[fl]) fl++;
        vfs_write("/agent/blackboard.txt", failure, fl);
        kprint("\n"); kprint(failure); kprint("\n");
        stm_append_interaction(agent, mission, failure);
        finished = 1;
    }

    if (!finished && llm_down) {                                   /* SOMA_251_RUTAS: sin modelo no se pide otro resumen al modelo */
        uint32_t p = 0; agent_last_response[0] = 0;
        fb_puts(agent_last_response, sizeof agent_last_response, &p, "No pude completar la mision: ");
        fb_puts(agent_last_response, sizeof agent_last_response, &p, llm_last_error[0] ? llm_last_error : "el modelo no respondio");
        kprint(agent_last_response); kprint("\n");
        finished = 1;
    }
    if (!finished) {
        kprint("\n>> [SOMA AGENT]: Sintetizando dictamen con la informacion disponible...\n");
        llm_trace_tag("resumen final");
        ap_len = 0;
        fb_puts(agent_prompt_buf, TP, &ap_len, "MISION: '");
        const char *pm = mission;
        while (*pm && ap_len < TP - 2200) agent_prompt_buf[ap_len++] = *pm++;
        fb_puts(agent_prompt_buf, TP, &ap_len, "'\n\nHistorial de acciones previas:\n");
        for (uint32_t h = 0; h < hist_len && ap_len < TP - 800; ++h) {
            agent_prompt_buf[ap_len++] = history_buf[h];
        }
        fb_puts(agent_prompt_buf, TP, &ap_len,
                "\nInstruccion: Responde de forma veraz y directa al usuario basandote estrictamente en los hechos ejecutados.");

        if (llm_chat(agent_prompt_buf, agent_reply_buf, TR, 45000)) {
            kprint("\n\033[1;32m===============================================================\033[0m\n");
            kprint(" \033[1;32m[");
            kprint(agent->name);
            kprint("] - DICTAMEN FINAL\033[0m\n");
            kprint("\033[1;32m===============================================================\033[0m\n");
            kprint("  \033[1;36m");
            kprint(agent_reply_buf);
            kprint("\033[0m\n\033[1;32m===============================================================\033[0m\n\n");
            stm_append_interaction(agent, mission, agent_reply_buf);

            uint32_t alr_p = 0;
            while (agent_reply_buf[alr_p] && alr_p < sizeof(agent_last_response) - 1) {
                agent_last_response[alr_p] = agent_reply_buf[alr_p];
                alr_p++;
            }
            agent_last_response[alr_p] = '\0';

            char bb_update[512];
            uint32_t bbp = 0;
            fb_puts(bb_update, sizeof(bb_update), &bbp, "Ultimo dictamen de [");
            fb_puts(bb_update, sizeof(bb_update), &bbp, agent->name);
            fb_puts(bb_update, sizeof(bb_update), &bbp, "]: ");
            const char *vp = agent_reply_buf;
            while (*vp && bbp < sizeof(bb_update) - 10) {
                if (*vp != '\n' && *vp != '\r') bb_update[bbp++] = *vp;
                vp++;
            }
            bb_update[bbp] = '\0';
            vfs_write("/agent/blackboard.txt", bb_update, bbp);
        } else {
            kprint("\nMision finalizada.\n\n");
        }
    }

    /* Automatización visual: solo abrir navegador si se generó HTML y hay GUI activa */
    if (agent_created_html[0] != '\0' && fb_is_active()) {
        kprint("\n\033[1;36m[SOMA GUI] Abriendo pagina web generada en el navegador: ");
        kprint(agent_created_html);
        kprint("\033[0m\n");
        gui_open_browser(agent_created_html);
    }

    agent_aviso_fin(!llm_down);                                          /* SOMA_266_AVISO */
    kfree(agent_prompt_buf);
    kfree(agent_reply_buf);
    kfree(tool_feedback_buf);
    kfree(history_buf);
    kfree(th);
    kfree(cmd_f);
    kfree(patch_f);
    kfree(verdict);
}

void hpatch_command(const char *arg)
{
    while (*arg == ' ') arg++;

    if (arg[0] == 'o' && arg[1] == 'k') {
        host_submit_patch("FILE: src/console.h\n<<<<<<< SEARCH\n#define MYOS_CONSOLE_H\n=======\n#define MYOS_CONSOLE_H\n/* hpatch ok */\n>>>>>>> REPLACE\n");
    } else if (arg[0] == 'b' && arg[1] == 'a' && arg[2] == 'd') {
        host_submit_patch("FILE: src/console.h\n<<<<<<< SEARCH\n#define MYOS_CONSOLE_H\n=======\n#define MYOS_CONSOLE_H\n#error hpatch_bad_test\n>>>>>>> REPLACE\n");
    } else if (arg[0] == 'b' && arg[1] == 'o' && arg[2] == 'o' && arg[3] == 't') {
        host_submit_patch("FILE: src/llm.c\n<<<<<<< SEARCH\nint llm_health(void)\n{\n=======\nint llm_health(void)\n{\n    return 0;\n>>>>>>> REPLACE\n");
    } else if (arg[0] == 'r' && arg[1] == 'a' && arg[2] == 'w') {
        arg += 3;
        while (*arg == ' ') arg++;
        uint32_t n = 0;
        while (*arg && n < sizeof(hpatch_buf) - 1) {
            if (arg[0] == '\\' && arg[1] == 'n') {
                hpatch_buf[n++] = '\n';
                arg += 2;
            } else {
                hpatch_buf[n++] = *arg++;
            }
        }
        hpatch_buf[n] = '\0';
        host_submit_patch(hpatch_buf);
    } else {
        kprint("Uso: hpatch ok | hpatch bad | hpatch bootfail | hpatch raw <texto con \\n>\n");
    }
}

/* SOMA_646_ORQUESTA: pide "<peticion>". El modelo, en el bucle del agente, encarga una parte de la mision a la aplicacion de SOMA
 * que sabe hacerla (presentaciones, partituras, procesador de textos, hoja de calculo, Paint, investigacion, noticias, correo,
 * archivos, Wikipedia, red, montaje...), con las mismas rutas que si la pidiera la persona. Asi una mision compuesta ("investiga X y
 * hazme una presentacion") se orquesta por pasos. Si ninguna aplicacion la atiende, se le dice al modelo para que la haga el. */
int pide_cmd(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t pos = 0;
    if (out_buf && max_out) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (!args || !*args) { fb_puts(out_buf, max_out, &pos, "Uso: pide \"<peticion en lenguaje natural>\""); kprint("Uso: pide \"<peticion>\"\n"); return 1; }
    static char pet[900];
    char q = 0; uint32_t k = 0;
    if (*args == '"' || *args == '\'') q = *args++;
    while (*args && k + 1 < sizeof pet) { if (q && *args == q && !args[1]) break; pet[k++] = *args++; }
    while (k && (pet[k - 1] == ' ' || (q && pet[k - 1] == q))) k--;
    pet[k] = 0;
    if (!pet[0]) { fb_puts(out_buf, max_out, &pos, "Error: peticion vacia"); return 1; }
    if (g_solo_rutas) { fb_puts(out_buf, max_out, &pos, "Error: pide no se puede usar dentro de otra peticion pide."); return 1; }
    kprint("\n\033[1;33m[ORQUESTACION] Encargo a la aplicacion especialista: \033[0m"); kprint(pet); kprint("\n");
    int d0 = delegation_depth;
    delegation_depth = 0;
    g_solo_rutas = 1; g_ruta_atendida = 1;
    agent_last_response[0] = 0;
    agent_run_core("soma", pet);
    int atendida = g_ruta_atendida;
    g_solo_rutas = 0;
    delegation_depth = d0;
    if (!atendida) {
        fb_puts(out_buf, max_out, &pos, "[PIDE] Ninguna aplicacion especialista atiende esa peticion. Hazla tu con las herramientas, o reformulala "
                "con lo que es (una presentacion, una partitura, un documento en word, una hoja de calculo, un dibujo, investigar, noticias, "
                "un correo, listar archivos...).");
        return 1;
    }
    fb_puts(out_buf, max_out, &pos, "[PIDE COMPLETADO]: ");
    fb_puts(out_buf, max_out, &pos, agent_last_response[0] ? agent_last_response : "hecho.");
    return 1;
}

