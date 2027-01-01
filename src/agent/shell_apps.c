/* shell_apps.c: aplicaciones y portatil: abrir apps, pantalla, teclado, disco, informe, bateria, escritorio, orbe, energia, brillo, trackpad, ACPI, fuentes y cursor.
 * SOMA_233_SHELL_PARTIDO: NO se compila por separado. Lo incluye src/agent/shell.c en su sitio (una sola unidad de
 * compilacion: usa las funciones auxiliares y la tabla de ordenes de shell.c, y el nucleo compilado sale identico). */
/* ====================================================================
 * TABLA DECLARATIVA CANÓNICA DE COMANDOS DE SOMA
 * ==================================================================== */

static int cmd_history(const char *args, char *out_buf, uint32_t max_out)
{
    {   /* SOMA_651_HISTORIAL: en el escritorio, el de la Terminal (el que se guarda entre reinicios) */
        extern int gui_is_running(void);
        static char t[64 * 257 + 8];
        int r = gui_is_running() ? vfs_read("/etc/terminal_historial.txt", t, sizeof t - 1) : 0;
        if (r > 0 && out_buf && max_out > 64) {
            t[r] = 0; uint32_t pos = 0, n = 0;
            uint32_t ultimas = 0, total = 0;                              /* SOMA_687_UNIX2: "history 5": las 5 ultimas */
            { const char *a = args ? args : ""; while (*a == ' ') a++; while (*a >= '0' && *a <= '9') ultimas = ultimas * 10 + (uint32_t)(*a++ - '0'); }
            for (const char *z = t; *z; z++) if (*z == '\n' && z > t && z[-1] != '\n') total++;
            if (r > 0 && t[r - 1] != '\n') total++;
            uint32_t salta = ultimas && ultimas < total ? total - ultimas : 0;
            for (const char *p = t; *p; ) {
                const char *e = p; while (*e && *e != '\n') e++;
                if (e > p && salta) { salta--; n++; p = *e ? e + 1 : e; continue; }
                if (e > p) { soma_str_put(out_buf, max_out, &pos, n + 1 < 10 ? "   " : "  "); soma_str_put_dec(out_buf, max_out, &pos, ++n); soma_str_put(out_buf, max_out, &pos, "  ");
                    for (const char *c = p; c < e && pos + 2 < max_out; c++) { out_buf[pos++] = *c; }
                    out_buf[pos] = 0; soma_str_put(out_buf, max_out, &pos, "\n"); }
                p = *e ? e + 1 : e;
            }
            soma_str_put(out_buf, max_out, &pos, "(Ctrl+R busca en el historial; flecha arriba lo recorre)");
            return 1;
        }
    }
    return console_history_dump(out_buf, max_out);
}

/* PARCHE 046: banco de pruebas de la politica del Agente (solo usuario). */
static int cmd_agent_sim(const char *args, char *out_buf, uint32_t max_out)
{
    char cmd[256];
    uint32_t n = 0;
    char q = 0;

    while (*args == ' ') args++;
    if (*args == '\0') {
        kprint("Uso: agent_sim <comando>   (usa comillas si contiene ; | > &&)\n");
        return 1;
    }
    if (*args == '"' || *args == '\'') q = *args++;
    while (*args && n < sizeof(cmd) - 1) {
        if (q && *args == q && args[1] == '\0') break;
        cmd[n++] = *args++;
    }
    cmd[n] = '\0';

    int r = dispatch_agent_command(cmd, out_buf, max_out);
    kprint("[agent_sim] rc="); kprint_dec(r ? 1 : 0); kprint("\n");
    return 1;
}


/* PARCHE 089: "monitor" - monitor del sistema */
static int cmd_monitor(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args; uint32_t p = 0;
    gui_open_sysmon();
    soma_str_put(out_buf, max_out, &p, "Monitor del sistema abierto.");
    return 1;
}

/* SOMA_338_AGENTES: "agentes" - la mision en curso, los especialistas, las misiones recientes y la actividad */
void gui_open_agentes(void);
static int cmd_agentes(const char *args, char *out_buf, uint32_t max_out)
{
    { extern int gui_is_running(void); const char *q = args; while (q && *q == ' ') q++;
      int cola = q && (q[0] | 32) == 'c' && (q[1] | 32) == 'o' && (q[2] | 32) == 'l' && (q[3] | 32) == 'a';   /* SOMA_496_COLA: "agentes cola", sin ventana */
      if (gui_is_running() && !cola) gui_open_agentes(); }   /* y la ventana, si hay escritorio */
    return agentes_cmd(args, out_buf, max_out);
}

/* SOMA_337_NOTICIAS: "noticias" - sin argumentos abre la aplicacion; con categoria, los titulares; resumen, guardar, ajustes */
void gui_open_noticias(void);
int gui_is_running(void);
static int cmd_noticias(const char *args, char *out_buf, uint32_t max_out)
{
    if (agent_net_denied("noticias", args, out_buf, max_out)) return 1;
    while (args && *args == ' ') args++;
    if ((!args || !*args) && gui_is_running()) gui_open_noticias();
    return noticias_cmd(args, out_buf, max_out);
}
/* SOMA_438_WIKIPEDIA: "wiki" - la Wikipedia sin conexion (y que la IA la use) */
#include "horizonte_catalogo.h"   /* SOMA_472_HZ_CAMPO: escritorio buscar */
#include "gui.h"   /* SOMA_448_ICONOS */
#include "wiki.h"
#include "irq_espera.h"
static int cmd_wiki(const char *args, char *out_buf, uint32_t max_out) { return wiki_cmd(args, out_buf, max_out); }
/* SOMA_436_EJECUTAR: "archivos [carpeta]" abre Archivos en esa carpeta (por defecto /usuario) */
void gui_open_file_manager(const char *folder);
static int cmd_archivos(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (!gui_is_running()) { kprint("archivos: hace falta el escritorio (vsoma)\n"); return 1; }
    gui_open_file_manager(args && *args ? args : "/usuario");
    return 1;
}

/* SOMA_331_DISCOS: "discos" - gestor de discos (sin argumentos abre la aplicacion y da la lista) */
void gui_open_discos(void);
int gui_is_running(void);
static int cmd_discos(const char *args, char *out_buf, uint32_t max_out)
{
    while (args && *args == ' ') args++;
    if ((!args || !*args) && gui_is_running()) gui_open_discos();
    return discos_cmd(args, out_buf, max_out);
}

/* PARCHE 088: "imagen [archivo]" - visor de imagenes */
static int cmd_imagen(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    char path[128]; uint32_t k = 0;
    while (args && *args && *args != ' ' && k < sizeof path - 1) path[k++] = *args++;
    path[k] = 0;
    if (k && path[0] != '/') { char t[128] = "/workspace/"; uint32_t l = 11; for (uint32_t i = 0; path[i] && l < sizeof t - 1; i++) t[l++] = path[i]; t[l] = 0; if (vfs_size(t) >= 0) { for (uint32_t i = 0; i <= l; i++) path[i] = t[i]; } }
    gui_open_imgview(path);
    soma_str_put(out_buf, max_out, &p, "Visor de imagenes abierto.");
    return 1;
}

/* PARCHE 088: "pdf [archivo]" - lector de PDF */
static int cmd_pdf(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    char path[128]; uint32_t k = 0;
    while (args && *args && *args != ' ' && k < sizeof path - 1) path[k++] = *args++;
    path[k] = 0;
    if (k && path[0] != '/') { char t[128] = "/workspace/"; uint32_t l = 11; for (uint32_t i = 0; path[i] && l < sizeof t - 1; i++) t[l++] = path[i]; t[l] = 0; if (vfs_size(t) >= 0) { for (uint32_t i = 0; i <= l; i++) path[i] = t[i]; } }
    gui_open_pdf(path);
    soma_str_put(out_buf, max_out, &p, "Lector PDF abierto.");
    return 1;
}

/* SOMA_251_RUTAS: "traza" - tiempo, tamanos y tokens de las ultimas llamadas al modelo */
static int cmd_traza(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    static char b[8192];
    int n = vfs_read("/agent/traza.txt", b, sizeof b - 1);
    if (n <= 0) { shell_emit("traza: aun no hay llamadas al modelo registradas\n", out_buf, max_out); return 1; }
    b[n] = 0;
    shell_emit(b, out_buf, max_out);
    return 1;
}

/* SOMA_248_DOC: documentos con acabado profesional (ver src/agent/docagent.h)
 *   documento <peticion>                         redacta, maqueta, revisa (con vision si el modelo la tiene) y exporta a PDF
 *   documento exportar <ruta> [pdf|html|png] [destino]
 *   documento revisar <ruta> [indicaciones]       revision de director de arte con IA; guarda la version anterior
 *   documento abrir <ruta>                       en el Maquetador (vista de paginas) */
static void doc_resolve(const char *in, char *out, uint32_t max)
{
    uint32_t k = 0;
    if (in[0] == '/') { while (in[k] && k + 1 < max) { out[k] = in[k]; k++; } out[k] = 0; return; }
    static const char *const pre[2] = { "/workspace/docs/", "/workspace/" };
    static const char *const ext[3] = { "", ".html", ".tex" };            /* "documento exportar informe" vale */
    for (int i = 0; i < 2; i++) for (int e = 0; e < 3; e++) {
        uint32_t q = 0; out[0] = 0; soma_str_put(out, max, &q, pre[i]); soma_str_put(out, max, &q, in); soma_str_put(out, max, &q, ext[e]);
        if (vfs_size(out) >= 0) return;
    }
    uint32_t q = 0; out[0] = 0; soma_str_put(out, max, &q, "/workspace/docs/"); soma_str_put(out, max, &q, in);
}
static int cmd_documento(const char *args, char *out_buf, uint32_t max_out)
{
    static char rep[8192]; uint32_t p = 0; rep[0] = 0;
    while (args && *args == ' ') args++;
    if (!args || !*args) {
        soma_str_put(rep, sizeof rep, &p, "Uso:\n  documento <peticion>      p. ej. documento informe trimestral de ventas con graficos, en PDF\n"
                                          "  documento exportar <ruta> [pdf|html|png] [destino]\n  documento revisar <ruta> [indicaciones]\n  documento abrir <ruta>\n"
                                          "Tipos: informe, paper (HTML o LaTeX), revista, presentacion 16:9, carta, curriculum, email, libro A5.\n"
                                          "Se guardan en /workspace/docs/ (fuente y PDF).\n");
        shell_emit(rep, out_buf, max_out); return 1;
    }
    char w[16]; uint32_t k = 0; const char *a = args;
    while (*a && *a != ' ' && k < sizeof w - 1) w[k++] = *a++;
    w[k] = 0; while (*a == ' ') a++;
    if (str_eq(w, "exportar") || str_eq(w, "abrir") || str_eq(w, "revisar")) {
        char rp[64]; uint32_t j = 0; while (*a && *a != ' ' && j < sizeof rp - 1) rp[j++] = *a++;
        rp[j] = 0; while (*a == ' ') a++;
        if (!rp[0]) { shell_emit("documento: falta la ruta\n", out_buf, max_out); return 1; }
        char path[96]; doc_resolve(rp, path, sizeof path);
        if (str_eq(w, "abrir")) { gui_open_layout_file(path); soma_str_put(rep, sizeof rep, &p, "Abierto en el Procesador de textos: "); soma_str_put(rep, sizeof rep, &p, path); soma_str_put(rep, sizeof rep, &p, "\n"); }
        else if (str_eq(w, "exportar")) {
            char fmt[12]; j = 0; while (*a && *a != ' ' && j < sizeof fmt - 1) fmt[j++] = *a++;
            fmt[j] = 0; while (*a == ' ') a++;
            (void)docagent_export(path, fmt[0] ? fmt : "pdf", *a ? a : 0, rep, sizeof rep - 2);
            p = 0; while (rep[p]) p++; soma_str_put(rep, sizeof rep, &p, "\n");
        } else { (void)docagent_review(path, a, rep, sizeof rep - 2); p = 0; while (rep[p]) p++; soma_str_put(rep, sizeof rep, &p, "\n"); }
        shell_emit(rep, out_buf, max_out); return 1;
    }
    static char path[96];
    int ok = docagent_run(args, rep, sizeof rep - 2, path, sizeof path);
    p = 0; while (rep[p]) p++; soma_str_put(rep, sizeof rep, &p, "\n");
    shell_emit(rep, out_buf, max_out);
    if (ok && path[0]) { extern int gui_is_running(void); if (gui_is_running()) gui_open_layout_file(path); }
    return 1;
}

/* PARCHE 087: "suma <archivo>" - tamano y CRC-32 (comprobar que un archivo grande llega y se guarda entero) */
static int cmd_suma(const char *args, char *out_buf, uint32_t max_out)
{
    char rep[200]; uint32_t p = 0; rep[0] = 0;
    while (args && *args == ' ') args++;
    uint32_t n = 0; char *d = (args && *args) ? vfs_read_alloc(args, &n) : 0;
    if (!d) { soma_str_put(rep, sizeof rep, &p, "suma: no existe (uso: suma <archivo>)\n"); shell_emit(rep, out_buf, max_out); return 1; }
    uint32_t c = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < n; i++) { c ^= (uint8_t)d[i]; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
    c = ~c; kfree(d);
    static const char hx[] = "0123456789abcdef"; char h[9]; for (int i = 0; i < 8; i++) h[i] = hx[(c >> (28 - 4 * i)) & 15]; h[8] = 0;
    soma_str_put_dec(rep, sizeof rep, &p, n); soma_str_put(rep, sizeof rep, &p, " bytes  crc32 "); soma_str_put(rep, sizeof rep, &p, h); soma_str_put(rep, sizeof rep, &p, "  "); soma_str_put(rep, sizeof rep, &p, args); soma_str_put(rep, sizeof rep, &p, "\n");
    shell_emit(rep, out_buf, max_out);
    return 1;
}

/* PARCHE 087: "descargar <url> [archivo]" - guarda en el VFS lo que devuelve una URL (http directo; https por la pasarela) */
static int cmd_descargar(const char *args, char *out_buf, uint32_t max_out)
{
    if (agent_net_denied("descargar", args, out_buf, max_out)) return 1;   /* SOMA_193 */
    {   /* SOMA_733_GESTOR_DESCARGAS: descargar gestor <url> | lista | pausa | sigue | cancela | quita | limpia | ventana (el Gestor) */
        extern int gestor_orden(const char *a, char *o, uint32_t m); extern void gui_open_descargas(void);
        const char *a = args ? args : ""; while (*a == ' ') a++;
        if (a[0] == 'v' && a[1] == 'e' && a[2] == 'n' && a[3] == 't' && a[4] == 'a' && a[5] == 'n' && a[6] == 'a') { gui_open_descargas(); uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Gestor de descargas abierto.\n"); return 1; }
        if (!agent_dispatch_mode && gestor_orden(a, out_buf, max_out)) return 1;
    }
    char rep[256]; rep[0] = 0;
    char url[300], dst[192]; uint32_t p = 0, k = 0;                 /* SOMA_363: las rutas de /usuario pueden ser largas */
    while (args && *args == ' ') args++;
    while (args && *args && *args != ' ' && k < sizeof url - 1) url[k++] = *args++;
    url[k] = 0;
    while (args && *args == ' ') args++;
    k = 0; while (args && *args && *args != ' ' && k < sizeof dst - 1) dst[k++] = *args++;
    dst[k] = 0;
    if (!url[0]) { soma_str_put(rep, sizeof rep, &p, "Uso: descargar <url> [archivo]"); { soma_str_put(rep, sizeof rep, &p, "\n"); shell_emit(rep, out_buf, max_out); } return 1; }
    if (!dst[0] && !agent_dispatch_mode) {   /* SOMA_363_ACCESO: la persona descarga en /usuario/Descargas (los agentes, en /workspace) */
        const char *b = url, *q; for (q = url; *q && *q != '?' && *q != '#'; q++) if (*q == '/') b = q + 1;
        char nm[64]; uint32_t n = 0; for (q = b; *q && *q != '?' && *q != '#' && n < sizeof nm - 1; q++) nm[n++] = *q;
        nm[n] = 0; if (!n) { const char *d = "descarga"; while (*d) nm[n++] = *d++; nm[n] = 0; }
        uint32_t l = 0; char car[64]; acceso_carpeta(ACC_DESCARGAS, car, sizeof car);
        soma_str_put(dst, sizeof dst, &l, car); soma_str_put(dst, sizeof dst, &l, "/"); soma_str_put(dst, sizeof dst, &l, nm);
    }
    if (!dst[0]) {   /* nombre: lo ultimo de la ruta, en /workspace */
        const char *b = url, *q; for (q = url; *q && *q != '?' && *q != '#'; q++) if (*q == '/') b = q + 1;
        char nm[40]; uint32_t n = 0; for (q = b; *q && *q != '?' && *q != '#' && n < sizeof nm - 1; q++) nm[n++] = *q;
        nm[n] = 0; if (!n) { const char *d = "descarga"; while (*d) nm[n++] = *d++; nm[n] = 0; }
        const char *ws = "/workspace/"; uint32_t l = 0; while (ws[l]) { dst[l] = ws[l]; l++; }
        for (n = 0; nm[n] && l < sizeof dst - 1; n++) dst[l++] = nm[n];
        dst[l] = 0;
    }
    if (agent_write_denied(dst, "descargar", out_buf, max_out)) return 1;
    struct wn_req rq; struct wn_resp rs; memset(&rq, 0, sizeof rq); memset(&rs, 0, sizeof rs);
    rq.url = url; rq.timeout_ms = 30000; rq.max_body = 24u << 20; rq.want_binary = 1;
#if defined(__x86_64__)
#define wn_fetch wn_fetch_isolated      /* PARCHE 142: el kernel no interpreta HTTP: lo hace el servicio aislado netsvc */
#define wn_free  wn_free_isolated
#endif
    if (wn_fetch(&rq, &rs) != 0 || !rs.body) { soma_str_put(rep, sizeof rep, &p, "descargar: error de red "); soma_str_put(rep, sizeof rep, &p, rs.err); wn_free(&rs); { soma_str_put(rep, sizeof rep, &p, "\n"); shell_emit(rep, out_buf, max_out); } return 1; }
    if (rs.status < 200 || rs.status >= 300) { soma_str_put(rep, sizeof rep, &p, "descargar: estado HTTP "); soma_str_put_dec(rep, sizeof rep, &p, (uint64_t)rs.status); wn_free(&rs); { soma_str_put(rep, sizeof rep, &p, "\n"); shell_emit(rep, out_buf, max_out); } return 1; }
    int w = vfs_write(dst, rs.body, rs.len);
    if (w < 0) soma_str_put(rep, sizeof rep, &p, w == -2 ? "descargar: demasiado grande (max 32 MiB)" : "descargar: no se pudo guardar (sin memoria o ruta no valida)");
    else {
        soma_str_put(rep, sizeof rep, &p, "descargados "); soma_str_put_dec(rep, sizeof rep, &p, rs.len); soma_str_put(rep, sizeof rep, &p, " bytes en "); soma_str_put(rep, sizeof rep, &p, dst);
        int pers = vfs_big_persist();
        if (rs.len >= FS_DATA_MAX && pers == 0) soma_str_put(rep, sizeof rep, &p, " (solo en memoria: BIGFS sin formatear)");
    }
    wn_free(&rs);
    { soma_str_put(rep, sizeof rep, &p, "\n"); shell_emit(rep, out_buf, max_out); } return 1;
}

/* PARCHE 097: "programa [archivo.soma] <mision>" crea o modifica un programa con el programador de SOMA (SOMA_239: o archivo.py) */
static int cmd_programa(const char *args, char *out_buf, uint32_t max_out)
{
    while (args && *args == ' ') args++;
    if (!args || !*args) { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: programa [archivo.soma|archivo.py] <que debe hacer>   (\"en Python\" en la descripcion elige Python)"); return 1; }
    char target[128]; target[0] = 0;
    const char *m = args;
    { const char *e = args; while (*e && *e != ' ') e++;
      uint32_t n = (uint32_t)(e - args);
      if ((n > 5 && n < sizeof target && args[n - 5] == '.' && args[n - 4] == 's' && args[n - 3] == 'o' && args[n - 2] == 'm' && args[n - 1] == 'a') ||
          (n > 3 && n < sizeof target && args[n - 3] == '.' && args[n - 2] == 'p' && args[n - 1] == 'y')) {   /* SOMA_239: o archivo.py */
          for (uint32_t i = 0; i < n; i++) target[i] = args[i];
          target[n] = 0; m = e; while (*m == ' ') m++;
      } }
    if (!*m) { uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Falta la descripcion de lo que debe hacer el programa."); return 1; }
    coder_run_mission(target, m, out_buf, max_out);
    return 1;
}
/* PARCHE 097: "coderlog" muestra el detalle del ultimo trabajo del programador */
static int cmd_coderlog(const char *args, char *out_buf, uint32_t max_out)
{
    static char t[6144]; uint32_t p = 0;
    int sz = vfs_size("/agent/coder_ultimo.txt");
    if (sz <= 0) { soma_str_put(out_buf, max_out, &p, "Aun no hay ningun trabajo del programador registrado."); return 1; }
    int full = args && (args[0] == 't' || args[0] == 'c');                 /* "coderlog todo" */
    char *b = (char *)kmalloc((uint32_t)sz + 1);
    if (!b) return 1;
    int r = vfs_read("/agent/coder_ultimo.txt", b, (uint32_t)sz); if (r < 0) r = 0; b[r] = 0;
    t[0] = 0; uint32_t k = 0;
    /* resumen: solo las lineas de bitacora (# ...) y las cabeceras; "coderlog todo" incluye las respuestas del modelo */
    for (char *l = b; *l; ) {
        char *e = l; while (*e && *e != '\n') e++;
        int keep = full || l[0] == '#' || l[0] == '=' || (l[0] == 'M' && l[1] == 'i') || (l[0] == 'A' && l[1] == 'r');
        if (keep) for (char *q = l; q < e && k + 2 < sizeof t; q++) t[k++] = *q;
        if (keep && k + 2 < sizeof t) t[k++] = '\n';
        l = *e ? e + 1 : e;
    }
    t[k] = 0;
    kfree(b);
    kprint(t);                                                             /* SOMA_235: una sola vez (antes salia dos veces) */
    soma_str_put(out_buf, max_out, &p, full ? "" : "(Con 'coderlog todo' ves tambien lo que respondio el modelo. Archivo completo: /agent/coder_ultimo.txt)");
    return 1;
}

/* PARCHE 093: "studio [archivo.soma]" abre SOMA Studio con el editor */
static int studio_pal(const char *a, const char *w) { while (*w && *a == *w) { a++; w++; } return !*w && (*a == 0 || *a == ' '); }
static int cmd_studio(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    /* SOMA_333_SALIDA: studio salida (lo que imprimio el programa); lanzarlo es la orden "ejecutar" */
    if (args && studio_pal(args, "salida")) {
        (void)crun_poll();
        int n = crun_lineas();
        for (int i = 0; i < n; i++) { soma_str_put(out_buf, max_out, &p, crun_linea(i)); soma_str_put(out_buf, max_out, &p, "\n"); }
        if (crun_prompt()[0]) { soma_str_put(out_buf, max_out, &p, crun_prompt()); soma_str_put(out_buf, max_out, &p, "\n"); }
        soma_str_put(out_buf, max_out, &p, crun_estado() == CRUN_MARCHA ? "[en marcha]" : crun_estado() == CRUN_FIN ? (crun_parado() ? "[parado]" : crun_fallo() ? "[termino con error]" : "[terminado]") : "[nada en marcha]");
        soma_str_put(out_buf, max_out, &p, crun_visible() ? " [panel visible]" : " [panel oculto]");
        return 1;
    }
    if (args && *args) coder_app_load_project(args);
    gui_open_coder_app();
    soma_str_put(out_buf, max_out, &p, "SOMA Studio abierto.");
    return 1;
}

/* SOMA_333_SALIDA: "ejecutar <archivo>" lanza un programa como el boton Ejecutar de SOMA Studio (su salida en el panel Salida);
 * "ejecutar escribir <linea>" le da una linea (input()); "ejecutar parar" lo detiene. No es segura para el agente: ejecuta codigo. */
static int cmd_ejecutar(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (!args || !*args) { soma_str_put(out_buf, max_out, &p, "uso: ejecutar /workspace/programa.py | ejecutar escribir <linea> | ejecutar parar   (salida: studio salida)"); return 1; }
    if (studio_pal(args, "escribir")) {
        const char *l = args + 8; if (*l == ' ') l++;
        (void)crun_poll();
        soma_str_put(out_buf, max_out, &p, crun_feed(l) == 0 ? "Enviado." : "No hay ningun programa esperando.");
        return 1;
    }
    if (studio_pal(args, "parar")) { crun_parar(); soma_str_put(out_buf, max_out, &p, "Parado."); return 1; }
    coder_app_load_project(args); gui_open_coder_app();
    int r = coder_app_run_path(args);
    soma_str_put(out_buf, max_out, &p, r == 0 ? "En marcha; su salida, con: studio salida" : r == -1 ? "Ya hay un programa en marcha (ejecutar parar)." : "No se pudo lanzar.");
    return 1;
}

#if defined(__x86_64__)
#include "barrido.h"                                                 /* SOMA_904_LEER_BARRIDO */
#include "pc_intel_calculo.h"                                        /* SOMA_1620_INTEL_MOTOR, SOMA_1623_INTEL_CALCULO */
#include "pc_intel.h"                                                /* SOMA_1614_INTEL_CAMBIO */
#include "pc_intel_panel.h"                                          /* SOMA_1627_INTEL_PANEL */
#include "gpu_sonda.h"                                               /* SOMA_1600_GPU_SONDA */
#include "virtio_gpu.h"                                              /* SOMA_1603_VIRTIO_GPU */
/* SOMA_154_T480S: "pantalla" */
static int cmd_pantalla(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'r' && args[1] == 'a' && args[2] == 's') {   /* SOMA_852_RASTRO_RATON: "pantalla rastro" */
        char r[96]; fb_rastro_prueba(r, sizeof r); kprint("pantalla rastro: "); kprint(r); kprint("\n"); soma_str_put(out_buf, max_out, &p, r); return 1;
    }
    if (args && args[0] == 'b' && args[1] == 'a' && args[2] == 'r' && args[3] == 'r') {   /* SOMA_904_LEER_BARRIDO: "pantalla barrido [reintenta]" */
        const char *rr = args + 4; while (*rr && *rr != ' ') rr++; while (*rr == ' ') rr++;
        if (studio_pal(rr, "reintenta") && fb_barrido_reintenta) { int r = fb_barrido_reintenta(); soma_str_put(out_buf, max_out, &p, r == 0 ? "Barrido: ya se puede usar.\n" : "Barrido: sigue sin poder usarse.\n"); }
        static char d[1200]; (void)barrido_diag(d, sizeof d);
        kprint(d); soma_str_put(out_buf, max_out, &p, d); return 1;
    }
    if (args && args[0] == 'c' && args[1] == 'o' && args[2] == 'n' && args[3] == 't') {   /* SOMA_1602_CAMBIO_BUFER: "pantalla controlador" */
        static char d[3000]; uint32_t n = fb_ctl_texto(d, sizeof d);
        if (n < sizeof d) n += virtio_gpu_texto(d + n, (uint32_t)sizeof d - n);   /* SOMA_1603_VIRTIO_GPU */
        if (n < sizeof d) (void)pc_intel_texto(d + n, (uint32_t)sizeof d - n);    /* SOMA_1614_INTEL_CAMBIO */
        kprint(d); soma_str_put(out_buf, max_out, &p, d); return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'u' && args[2] == 'n' && args[3] == 't') {   /* SOMA_1604_PUNTERO: "pantalla puntero [on|off]" */
        const char *q = args + 4; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        const int pide = studio_pal(q, "on") ? 1 : studio_pal(q, "off") ? 0 : -1;
        (void)fb_puntero_orden(pide);
        if (pide >= 0) fb_present();                                    /* que cambie ya, y no al primer movimiento */
        const char *t = fb_puntero_orden(-1) ? "pantalla puntero: lo pinta el controlador de la pantalla\n"
                      : pide == 0 ? "pantalla puntero: apagado (lo pinta SOMA en la pantalla, como siempre)\n"
                      : "pantalla puntero: lo pinta SOMA (pantalla controlador dice si la pantalla sabe hacerlo)\n";
        kprint(t); soma_str_put(out_buf, max_out, &p, t); return 1;
    }
    if (args && args[0] == 'm' && args[1] == 'o' && args[2] == 't') {   /* SOMA_1620_INTEL_MOTOR: "pantalla motor" */
        static char d[2600]; const uint32_t n = pc_intel_motor_prueba(d, sizeof d);
        if (pc_intel_acceso()) (void)pc_intel_calculo_prueba(d + n, (uint32_t)sizeof d - n);   /* SOMA_1623_INTEL_CALCULO: y dos imagenes hechas con un programa */
        kprint(d); soma_str_put(out_buf, max_out, &p, d); return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'a' && args[2] == 'n') {   /* SOMA_1627_INTEL_PANEL: "pantalla panel" */
        static char d[900]; (void)pn_texto(pc_intel_acceso(), d, sizeof d);
        kprint(d); soma_str_put(out_buf, max_out, &p, d); return 1;
    }
    if (args && args[0] == 'f' && args[1] == 'i' && args[2] == 'l') {   /* SOMA_1624_FILTRO_GRAFICA: "pantalla filtro [on|off]" */
        const char *q = args + 4; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        const int pide = studio_pal(q, "on") ? 1 : studio_pal(q, "off") ? 0 : -1;
        static char d[1700]; d[0] = 0; int bien = 1;
        if (pide == 1 && pc_intel_acceso()) { (void)pc_intel_calculo_prueba(d, sizeof d); bien = pc_intel_calculo_bien(); kprint(d); soma_str_put(out_buf, max_out, &p, d); }   /* antes de usarlos, que salga lo mismo */
        const char *t = fb_filtro_orden(pide == 1 && !bien ? 0 : pide) ? "pantalla filtro: encendido (a pantalla completa, los modos de Consolas y los colores del v\303\255deo los hace la gr\303\241fica)\n"
                      : !bien ? "pantalla filtro: no sale lo mismo que con el procesador: los sigue haciendo \303\251l\n"
                      : pide == 1 ? "pantalla filtro: esta pantalla no sabe hacerlo, o el plano est\303\241 apagado (pantalla plano on)\n"
                      : "pantalla filtro: apagado (los hace el procesador, como siempre)\n";
        kprint(t); soma_str_put(out_buf, max_out, &p, t); return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'l' && args[2] == 'a' && args[3] == 'n') {   /* SOMA_1617_INTEL_PLANO: "pantalla plano [on|off]" */
        const char *q = args + 4; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        const int pide = studio_pal(q, "on") ? 1 : studio_pal(q, "off") ? 0 : -1;
        const char *t = fb_plano_orden(pide) ? "pantalla plano: encendido (el video, y los juegos en el modo Suave, a pantalla completa los estira la grafica)\n"
                      : pide == 1 ? "pantalla plano: esta pantalla no sabe hacerlo (pantalla controlador dice lo que hay)\n"
                      : "pantalla plano: apagado (los estira SOMA, como siempre)\n";
        kprint(t); soma_str_put(out_buf, max_out, &p, t); return 1;
    }
    if (args && args[0] == 'c' && args[1] == 'a' && args[2] == 'm' && args[3] == 'b') {   /* SOMA_1602_CAMBIO_BUFER: "pantalla cambio [on|off]" */
        const char *q = args + 4; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (studio_pal(q, "comprueba")) {                               /* la memoria que se ve, contra el bufer de dibujo */
            static char d[120]; uint32_t k = 0; const uint32_t mal = fb_cambio_comprueba();
            soma_str_put(d, sizeof d, &k, "pantalla cambio comprueba: "); soma_str_put_dec(d, sizeof d, &k, mal);
            soma_str_put(d, sizeof d, &k, fb_cambio_orden(-1) ? " puntos distintos (con cambio de bufer)\n" : " puntos distintos (sin cambio de bufer)\n");
            kprint(d); soma_str_put(out_buf, max_out, &p, d); return 1;
        }
        if (studio_pal(q, "prueba")) {                                  /* SOMA_1614_INTEL_CAMBIO: 20 segundos y vuelve solo */
            pc_cambio_prueba_async(); fb_present_full();
            const char *t = fb_cambio_orden(-1) ? "pantalla cambio prueba: en uso durante 20 segundos; despues vuelve solo (pantalla cambio on lo deja puesto)\n"
                                                : "pantalla cambio prueba: no se ha podido (pantalla controlador dice por que); la pantalla sigue como estaba\n";
            kprint(t); soma_str_put(out_buf, max_out, &p, t); return 1;
        }
        const int pide = studio_pal(q, "on") ? 1 : studio_pal(q, "off") ? 0 : -1;
        (void)fb_cambio_orden(pide);
        if (pide == 1) fb_present_full();                                         /* que se pruebe ya, y no al primer cambio de la pantalla */
        const char *t = fb_cambio_orden(-1) ? "pantalla cambio: en uso (cada cuadro se vuelca en la memoria que no se ve)\n"
                      : pide == 0 ? "pantalla cambio: apagado (se vuelca en la memoria que se ve, como siempre)\n"
                      : "pantalla cambio: no esta en uso (pantalla controlador dice por que)\n";
        kprint(t); soma_str_put(out_buf, max_out, &p, t); return 1;
    }
    if (args && args[0] == 'g' && args[1] == 'r' && args[2] == 'a' && args[3] == 'f') {   /* SOMA_1600_GPU_SONDA: "pantalla grafica [lee DESPL [N]]", solo lectura */
        const char *q = args + 4; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        const uint32_t cap = 24u * 1024u; char *b = (char *)kmalloc(cap);
        if (!b) { kprint("pantalla grafica: sin memoria\n"); soma_str_put(out_buf, max_out, &p, "sin memoria"); return 1; }
        if (q[0] == 'l' && q[1] == 'e' && q[2] == 'e') {                /* registros sueltos en crudo: pantalla grafica lee 70180 8 */
            uint32_t off = 0, n = 0; int cifras = 0;
            q += 3; while (*q == ' ') q++;
            if (q[0] == '0' && (q[1] == 'x' || q[1] == 'X')) q += 2;
            for (; cifras < 8; q++, cifras++) {
                uint32_t d = *q >= '0' && *q <= '9' ? (uint32_t)(*q - '0') : *q >= 'a' && *q <= 'f' ? (uint32_t)(*q - 'a' + 10) : *q >= 'A' && *q <= 'F' ? (uint32_t)(*q - 'A' + 10) : 16u;
                if (d > 15u) break;
                off = off * 16u + d;
            }
            while (*q == ' ') q++;
            while (*q >= '0' && *q <= '9' && n < 1000u) n = n * 10u + (uint32_t)(*q++ - '0');
            if (!cifras) off = 3u;                                      /* sin numero: que salga el modo de uso */
            (void)gpu_sonda_lee(off, n, b, cap);
            kprint(b);
        } else {
            (void)gpu_sonda_informe(b, cap);
            kprint(b);
            gpu_sonda_guarda_async();
            kprint("pantalla grafica: se guarda en segundo plano en GRAFICA.TXT del pendrive y en /grafica.txt. Registros sueltos: pantalla grafica lee 70180 8\n");
        }
        soma_str_put(out_buf, max_out, &p, b); kfree(b); return 1;
    }
    bootfb_print_info();
    soma_str_put(out_buf, max_out, &p, "");
    return 1;
}
#endif
#if defined(__x86_64__)
/* SOMA_155_T480S: "teclado [es|us]" */
static int cmd_teclado(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'e' && args[1] == 's') keyboard_set_layout(1);
    else if (args && args[0] == 'u' && args[1] == 's') keyboard_set_layout(0);
    if (args && ((args[0] == 'e' && args[1] == 's') || (args[0] == 'u' && args[1] == 's')))   /* SOMA_400_PRIMEROS_PASOS: se recuerda */
        (void)vfs_write("/etc/teclado.conf", keyboard_get_layout() ? "es\n" : "us\n", 3);
    i8042_print_info();
    kprint("  Distribucion: "); kprint(keyboard_get_layout() ? "espanola (es)\n" : "la de siempre (us + n y tildes)\n");
    kprint("  Cambiar: teclado es | teclado us   (al arrancar: soma.teclado=es|us en la linea de GRUB)\n");
    kprint("  Se recuerda en /etc/teclado.conf (SOMA_400); la linea de GRUB manda si la hay.\n");
    soma_str_put(out_buf, max_out, &p, "");
    return 1;
}
#endif
#if defined(__x86_64__)
/* SOMA_157_T480S: "ramtest [MiB]": comprueba la memoria alta (reserva, escribe, verifica, libera) */
static int cmd_ramtest(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t mib = 0;
    while (args && *args == ' ') args++;
    while (args && *args >= '0' && *args <= '9') mib = mib * 10 + (uint32_t)(*args++ - '0');
    static char b[1024];
    hw_ramtest(mib, b, sizeof b);
    kprint(b);
    if (out_buf && max_out) out_buf[0] = 0;
    return 1;
}
#endif
#if defined(__x86_64__)
/* SOMA_162_T480S: "disco": donde guarda SOMA los archivos (pendrive SOMADATA, virtio o solo RAM) */
static int cmd_disco(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out;
    if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    const struct usbdisk_info *u = usbdisk_info();
    if (args && args[0] == 's') {
        uint32_t pend = vfs_sin_guardar();                                  /* SOMA_269_RAM */
        int g = vfs_sync();
        int r = usbdisk_flush();
        if (pend) { kprint("disco: "); kprint_dec(pend); kprint(g == 0 ? " archivos guardados\n" : " archivos: ERROR al guardar\n"); }
        kprint(r == 0 ? "disco: cache del pendrive vaciada\n" : "disco: no hay pendrive como disco del sistema\n");
        return 1;
    }
    kprint("Disco del sistema: "); kprint(sysdisk_describe()); kprint("\n");
    if (u->active) {
        uint64_t r, w, e, t; usbdisk_stats(&r, &w, &e, &t);
        if (u->in_file) { kprint("  pendrive: fichero SOMADATA.IMG de la particion "); kprint_dec((uint32_t)u->part_index); kprint(", sectores "); }   /* SOMA_238 */
        else { kprint("  pendrive: particion "); kprint_dec((uint32_t)u->part_index); kprint(" del MBR, sectores "); }
        kprint_dec((uint32_t)u->part_lba);
        kprint(".."); kprint_dec((uint32_t)(u->part_lba + u->part_sectors - 1)); kprint(" (SOMA usa "); kprint_dec((uint32_t)(u->sectors / 2048)); kprint(" MiB)\n");
        kprint("  estado: "); kprint(u->readonly ? (u->lost ? "SOLO LECTURA (el pendrive cambio o no responde)" : "solo lectura") : "lectura y escritura");
        kprint(u->dirty ? " | cambios pendientes de vaciar\n" : " | todo vaciado al pendrive\n");
        kprint("  peticiones: lecturas "); kprint_dec((uint32_t)r); kprint(", escrituras "); kprint_dec((uint32_t)w); kprint(", errores "); kprint_dec((uint32_t)e);
        kprint(", reintentos "); kprint_dec((uint32_t)t); kprint(", vaciados "); kprint_dec((uint32_t)u->syncs); kprint("\n");
        if (u->remarked) kprint("  nota: la marca de SOMADATA no cuadraba con la tabla de particiones y se actualizo en este arranque\n");
        if (u->wait_ms >= 100) { kprint("  nota: el pendrive tardo "); kprint_dec(u->wait_ms); kprint(" ms en responder al arrancar\n"); }
    } else {
        kprint("  pendrive: "); kprint(u->why && u->why[0] ? u->why : "no se intento"); kprint("\n");
    }
    if (vfs_modo_ram_activo()) { kprint("  MODO RAM: activo, archivos sin guardar: "); kprint_dec(vfs_sin_guardar()); kprint(" ('disco sync' los guarda; tambien al apagar)\n"); }   /* SOMA_269_RAM */
    kprint("Unidades del pendrive (tus archivos y los modelos de IA):\n");                 /* SOMA_267_DISCOS */
    usbdisk_unidades_info();
    kprint("uso: disco | disco sync (vacia la cache del pendrive; se hace sola cada 5 s). Archivos: ls /usuario, cat /usuario/...\n");
    return 1;
}
/* SOMA_228_ARRANQUE: "informe": guarda el informe de arranque y hardware (INFORME.TXT del pendrive y /informe.txt); "informe ver" lo muestra */
static int cmd_informe(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out;
    if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'v') {
        uint32_t cap = 240u * 1024u; char *b = (char *)kmalloc(cap);
        if (!b) { kprint("informe: sin memoria\n"); return 1; }
        bootdiag_report(b, cap); kprint(b); kfree(b);
        return 1;
    }
    const char *pf = bootdiag_prev_failure();
    kprint("Arranque: "); if (bootdiag_in_boot()) kprint("en curso"); else { kprint("completo en "); kprint_dec(bootdiag_boot_ms()); kprint(" ms"); } kprint("\n");
    if (pf[0]) { kprint("El arranque anterior no llego al escritorio: se quedo en la "); kprint(pf); kprint("\n"); }
    bootdiag_report_save_async();
    kprint("informe: generando y guardando en segundo plano (INFORME.TXT de la particion de arranque del pendrive y /informe.txt).\n");
    kprint("'informe ver' lo muestra aqui. El estado aparece tambien en Ajustes > Sistema.\n");
    return 1;
}

/* SOMA_165_T480S: "bateria": carga, autonomia, salud y cargador */
static void pr_cap(uint32_t v, int ma) { if (v == 0xFFFFFFFF) { kprint("?"); return; } kprint_dec(v); kprint(ma ? " mAh" : " mWh"); }
static void pr_min(uint32_t m) { kprint_dec(m / 60); kprint(" h "); if (m % 60 < 10) kprint("0"); kprint_dec(m % 60); kprint(" min"); }
static int cmd_bateria(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    {   /* SOMA_615_BATERIA: "bateria simula N [cargando|enchufado]" / "bateria simula no" (para probar la barra y los avisos) */
        const char *a = args ? args : ""; while (*a == ' ') a++;
        const char *w = "simula"; uint32_t k = 0; while (w[k] && a[k] == w[k]) k++;
        if (!w[k] && (a[k] == ' ' || !a[k])) {
            struct tcb *t = thread_current();
            if (t && t->agent_mode) { kprint("bateria: la simulacion no es para el agente\n"); return 1; }
            a += k; while (*a == ' ') a++;
            if (a[0] == 'n' && a[1] == 'o') { acpi_power_simula(-1, 0); kprint("bateria: simulacion quitada\n"); return 1; }
            int v = -1; if (*a >= '0' && *a <= '9') { v = 0; while (*a >= '0' && *a <= '9') v = v * 10 + (*a++ - '0'); }
            while (*a == ' ') a++;
            if (v < 0 || v > 100) { kprint("uso: bateria simula 0..100 [cargando|enchufado] | bateria simula no\n"); return 1; }
            int c = a[0] == 'c' ? 1 : a[0] == 'e' ? 2 : 0;
            acpi_power_simula(v, c);
            kprint("bateria: simulada al "); kprint_dec((uint32_t)v); kprint(c == 1 ? " % cargando\n" : c == 2 ? " % enchufada\n" : " % descargando\n");
            return 1;
        }
    }
    if (acpi_power_simulada()) kprint("(bateria simulada: 'bateria simula no' la quita)\n");
    const struct acpi_sys_info *a = acpi_sys_info();
    if (!a->active) { kprint("bateria: sin ACPI ("); kprint(a->why); kprint(")\n"); return 1; }
    acpi_power_refresh_now();
    struct acpi_power_state ps; acpi_power_state(&ps);
    kprint("Cargador: "); kprint(ps.ac == 1 ? "enchufado" : ps.ac == 0 ? "desenchufado" : "desconocido");
    kprint(" | tapa: "); kprint(ps.lid == 1 ? "abierta" : ps.lid == 0 ? "cerrada" : "desconocida"); kprint("\n");
    if (!a->nbat) { kprint("No hay baterias en el firmware.\n"); return 1; }
    if (ps.percent != 0xFFFFFFFF) {
        kprint("Total: "); kprint_dec(ps.percent); kprint(" %");
        kprint(ps.charging ? " | cargando" : ps.discharging ? " | descargando" : " | sin carga ni descarga");
        if (ps.minutes != 0xFFFFFFFF) { kprint(ps.discharging ? " | quedan " : " | llena en "); pr_min(ps.minutes); }
        kprint("\n");
    }
    for (int i = 0; i < a->nbat; i++) {
        struct acpi_battery b; int r = acpi_battery_read(i, &b);
        kprint("  bateria "); kprint_dec((uint32_t)i); kprint(": ");
        if (r <= 0) { kprint(r == 0 ? "no colocada\n" : "no se pudo leer\n"); continue; }
        if (b.model[0]) { kprint(b.oem); kprint(" "); kprint(b.model); kprint(" | "); }
        if (b.percent != 0xFFFFFFFF) { kprint_dec(b.percent); kprint(" % | "); }
        kprint("queda "); pr_cap(b.remaining, b.unit_ma); kprint(" de "); pr_cap(b.full, b.unit_ma);
        kprint(" (de fabrica "); pr_cap(b.design, b.unit_ma); kprint(")");
        if (b.health != 0xFFFFFFFF) { kprint(" | salud "); kprint_dec(b.health); kprint(" %"); }
        kprint("\n    ");
        kprint(b.critical ? "CRITICA | " : ""); kprint(b.charging ? "cargando" : b.discharging ? "descargando" : "en reposo");
        if (b.rate != 0xFFFFFFFF) { kprint(" a "); kprint_dec(b.rate); kprint(b.unit_ma ? " mA" : " mW"); }
        if (b.voltage != 0xFFFFFFFF) { kprint(" | "); kprint_dec(b.voltage); kprint(" mV"); }
        if (b.cycles != 0xFFFFFFFF && b.cycles) { kprint(" | ciclos "); kprint_dec(b.cycles); }
        kprint("\n");
    }
    uint32_t pb, lid, bat; acpi_event_counts(&pb, &lid, &bat);
    kprint("Eventos: boton "); kprint_dec(pb); kprint(", tapa "); kprint_dec(lid); kprint(", bateria "); kprint_dec(bat);
    kprint(a->pb_fixed ? " | el boton de encendido apaga SOMA limpiamente\n" : "\n");
    return 1;
}
/* SOMA_208: "escritorio reiniciar" devuelve iconos y gadget a su sitio de fabrica */
extern void gui_desktop_layout_reset(void);
extern int gui_stress_request(int n, char *out, uint32_t max);   /* SOMA_220_PRUEBA */
#if defined(__x86_64__)
extern volatile int gui_rescue_inject;                            /* SOMA_221_RESCATE */
#endif
static int cmd_escritorio(const char *args, char *out_buf, uint32_t max_out)
{
    while (args && *args == ' ') args++;
    if (args && args[0] == 'b' && args[1] == 'a' && args[2] == 'n' && args[3] == 'c') {   /* SOMA_1601_BANCO: escritorio banco [estado] */
        extern int banco_esc_orden(const char *a, char *o, uint32_t m);
        const char *q = args; while (*q && *q != ' ') q++;
        (void)banco_esc_orden(q, out_buf, max_out);
        return 1;
    }
    else if (args && args[0] == 'r' && args[1] != 'u' && !(args[1] == 'a' && args[2] == 't') && !(args[1] == 'e' && args[2] == 's')) {   /* SOMA_816: "rescate" no es reiniciar */ gui_desktop_layout_reset(); kprint("escritorio: la barra arriba, como al principio\n"); }   /* SOMA_489_HZ_UNICO */
    else if (args && args[0] == 'b' && args[1] == 'o') {     /* SOMA_452_BORDE_VIVO: escritorio borde on|off (SOMA_489: 'ba' es la barra) */
        extern int her_borde_on;
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') her_borde_on = 0; else if (q[0] == 'o' && q[1] == 'n') her_borde_on = 1;
        kprint(her_borde_on ? "escritorio: el borde de las ventanas brilla mientras su programa trabaja (escritorio borde off para quitarlo)\n" : "escritorio: borde sin destello (escritorio borde on para volver a ponerlo)\n");
    }
    else if (args && args[0] == 'f' && args[1] == 'o') {     /* SOMA_501_FONDO: escritorio fondo [aurora|atardecer|oceano|nebulosa|bosque|grafito|ninguno|/ruta.jpg] */
        extern void gui_fondo_pide(const char *spec); extern const char *gui_fondo_actual(void);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (*q) { gui_fondo_pide(q); kprint("escritorio: fondo de pantalla -> "); kprint(q); kprint("\n"); }
        else { kprint("escritorio: fondo de pantalla "); kprint(gui_fondo_actual()); kprint(" | escritorio fondo aurora|atardecer|oceano|nebulosa|bosque|grafito|ninguno|/ruta/imagen.jpg\n"); }
    }
    else if (args && args[0] == 't' && args[1] == 'a' && args[2] == 'p') {   /* SOMA_519_TAPADAS: escritorio tapadas on|off */
        extern int hz_tapadas_on;
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') hz_tapadas_on = 0; else if (q[0] == 'o' && q[1] == 'n') hz_tapadas_on = 1;
        kprint(hz_tapadas_on ? "escritorio: las ventanas tapadas no se dibujan (y de las tapadas a medias, solo lo que se ve)\n" : "escritorio: se dibujan todas las ventanas enteras\n");
    }
    else if (args && args[0] == 'l' && args[1] == 'a' && args[2] == 't' && args[3] == 'i') {   /* SOMA_545_LATIDO_QUIETO: escritorio latido [on|off] */
        extern int hz_lq_on; extern uint32_t hz_lq_stat[2];
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') hz_lq_on = 0; else if (q[0] == 'o' && q[1] == 'n') hz_lq_on = 1;
        kprint(hz_lq_on ? "escritorio: con todo quieto, el latido solo repinta la barra" : "escritorio: cada latido recompone la pantalla entera");
        kprint(" | latidos solo de la barra: "); kprint_dec(hz_lq_stat[0]); kprint(", completos: "); kprint_dec(hz_lq_stat[1]); kprint("\n");
        { extern const char *hz_lq_porque; extern uint32_t hz_lq_stat_dir;   /* SOMA_801_LATIDO_JUSTO */
          kprint("  la ventana de arriba se pinto sola y ya estaba al dia: "); kprint_dec(hz_lq_stat_dir); kprint(" veces\n");
          if (hz_lq_porque) { kprint("  el ultimo latido tuvo que ser completo por: "); kprint(hz_lq_porque); kprint("\n"); }
          { extern const char *hz_lq_dir_porque; if (hz_lq_dir_porque) { kprint("  la ultima vez que no estaba al dia: "); kprint(hz_lq_dir_porque); kprint("\n"); } }
          { extern uint32_t hz_lq_fallo[7]; static const char *const n[7] = { "sin firma del ultimo latido", "otra ventana arriba", "el dock", "sin firma", "cambio algo mas", "sin firma nueva", "transparencia" };
            { extern uint32_t hz_lq_raton_info(int32_t *x, int32_t *y); int32_t rx, ry; uint32_t w = hz_lq_raton_info(&rx, &ry);
              kprint("  el raton: ("); kprint_dec((uint32_t)rx); kprint(","); kprint_dec((uint32_t)ry); kprint(") ");
              if (w) { kprint("dentro de la ventana #"); kprint_dec(w); kprint("\n"); } else kprint("fuera del cuerpo de las ventanas (cuenta el punto exacto)\n"); }
            kprint("  no estaba al dia por:"); for (int i = 0; i < 7; i++) if (hz_lq_fallo[i]) { kprint(" "); kprint(n[i]); kprint(" "); kprint_dec(hz_lq_fallo[i]); kprint(";"); } kprint("\n"); } }
    }
    else if (args && args[0] == 'l' && args[1] == 'i' && args[2] == 's') {   /* SOMA_1610_ARRASTRE_LISO: escritorio liso [on|off|simula|real] */
        extern int fb_liso_on; extern uint32_t fb_liso_stat[3]; extern void gui_liso_simula(int on);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') fb_liso_on = 0; else if (q[0] == 'o' && q[1] == 'n') fb_liso_on = 1;
        else if (q[0] == 's') { gui_liso_simula(1); fb_liso_stat[0] = fb_liso_stat[1] = fb_liso_stat[2] = 0; } else if (q[0] == 'r') gui_liso_simula(0);
        kprint(!fb_liso_on ? "escritorio: al arrastrar una ventana se copia sin mirar el barrido del panel\n" : fb_barrido_espera ? "escritorio: al arrastrar una ventana se copia cuando el barrido del panel no pasa por ella\n"
                           : "escritorio: esta pantalla no dice por donde va su barrido: al arrastrar se copia sin esperar\n");
        kprint("  fotogramas que lo han mirado: "); kprint_dec(fb_liso_stat[0]); kprint("; han esperado: "); kprint_dec(fb_liso_stat[1]); kprint(", "); kprint_dec(fb_liso_stat[1] ? fb_liso_stat[2] / fb_liso_stat[1] : 0); kprint(" ms de media\n");
    }
    else if (args && args[0] == 'c' && args[1] == 'a' && args[2] == 'p' && args[3] == 'a') {   /* SOMA_1606_CAPA_ARRASTRE: escritorio capa [on|off|comprueba [off]|reinicia] */
        extern int her_capa_on, her_capa_comprueba; extern uint32_t her_capa_stat[8]; extern int32_t her_capa_dmal[8]; extern size_t gui_capa_memoria(void);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') her_capa_on = 0; else if (q[0] == 'o' && q[1] == 'n') her_capa_on = 1;
        else if (q[0] == 'c') { const char *v = q; while (*v && *v != ' ') v++; while (*v == ' ') v++; her_capa_comprueba = !(v[0] == 'o' && v[1] == 'f'); }
        else if (q[0] == 'r') for (int i = 0; i < 8; i++) her_capa_stat[i] = 0;
        kprint(her_capa_on ? "escritorio: al arrastrar una ventana, lo de detras se pinta una vez y se guarda\n" : "escritorio: al arrastrar una ventana se repinta todo en cada movimiento\n");
        kprint("  fotogramas con lo de detras guardado: "); kprint_dec(her_capa_stat[0]); kprint("; veces que se ha pintado: "); kprint_dec(her_capa_stat[1]);
        kprint("; interiores reutilizados: "); kprint_dec(her_capa_stat[2]); kprint("; sin memoria: "); kprint_dec(her_capa_stat[7]);
        kprint("; memoria cogida ahora: "); kprint_dec((uint32_t)(gui_capa_memoria() >> 10)); kprint(" KiB\n");
        if (her_capa_stat[3] || her_capa_stat[6]) {
            kprint("  comprobados contra pintarlo todo: "); kprint_dec(her_capa_stat[3]); kprint(", distintos "); kprint_dec(her_capa_stat[4]); kprint(" ("); kprint_dec(her_capa_stat[5]); kprint(" puntos), sin comparar "); kprint_dec(her_capa_stat[6]);
            if (her_capa_stat[4]) { kprint("; el primero en x="); kprint_dec((uint32_t)her_capa_dmal[0]); kprint(" y="); kprint_dec((uint32_t)her_capa_dmal[1]); kprint(" "); kprint_dec((uint32_t)her_capa_dmal[2]); kprint("x"); kprint_dec((uint32_t)her_capa_dmal[3]);
                                    kprint(", con la ventana en x="); kprint_dec((uint32_t)her_capa_dmal[4]); kprint(" y="); kprint_dec((uint32_t)her_capa_dmal[5]); kprint(" "); kprint_dec((uint32_t)her_capa_dmal[6]); kprint("x"); kprint_dec((uint32_t)her_capa_dmal[7]); }
            kprint("\n");
        }
    }
    else if (args && args[0] == 'z' && args[1] == 'o') {     /* SOMA_807_RECOMPONER_ZONA: escritorio zona [on|off|comprueba|reinicia] */
        extern int her_zona_activo, her_zona_comprueba; extern uint32_t her_zona_stat[8];
        extern int hz_late_tr_on; extern uint32_t hz_late_stat[5];   /* SOMA_1605_LATIDO_TRANSLUCIDO */
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'r') {                           /* escritorio zona orbe [on|off] */
            const char *v = q; while (*v && *v != ' ') v++; while (*v == ' ') v++;
            if (v[0] == 'o' && v[1] == 'f') hz_late_tr_on = 0; else if (v[0] == 'o' && v[1] == 'n') hz_late_tr_on = 1;
        }
        else if (q[0] == 'o' && q[1] == 'f') her_zona_activo = 0; else if (q[0] == 'o' && q[1] == 'n') her_zona_activo = 1;
        else if (q[0] == 'c') { const char *v = q; while (*v && *v != ' ') v++; while (*v == ' ') v++; her_zona_comprueba = !(v[0] == 'o' && v[1] == 'f'); }   /* SOMA_1605: comprueba off la quita */
        else if (q[0] == 'r') { for (int i = 0; i < 8; i++) her_zona_stat[i] = 0; for (int i = 0; i < 5; i++) hz_late_stat[i] = 0; extern uint32_t hz_anima_stat[2]; hz_anima_stat[0] = hz_anima_stat[1] = 0; }
        kprint(her_zona_activo ? "escritorio: si solo cambian algunas ventanas, se recompone solo lo suyo\n" : "escritorio: se recompone siempre entero\n");
        kprint("  recomposiciones por zona: "); kprint_dec(her_zona_stat[0]);
        if (her_zona_stat[6]) { kprint(" (de media, el "); kprint_dec((uint32_t)((uint64_t)her_zona_stat[5] * 100u / her_zona_stat[6])); kprint(" % de la pantalla)"); }
        kprint("; enteras porque la zona no bastaba: "); kprint_dec(her_zona_stat[1]); kprint("\n");
        kprint(hz_late_tr_on ? "  con ventanas translucidas, el latido que solo mueve el orbe recompone su boton: " : "  con ventanas translucidas, el latido que solo mueve el orbe recompone el escritorio entero (escritorio zona orbe on); por zona: ");
        kprint_dec(hz_late_stat[0]); kprint(" veces");
        if (hz_late_stat[1] || hz_late_stat[4]) { kprint("; comprobadas "); kprint_dec(hz_late_stat[1]); kprint(", distintas "); kprint_dec(hz_late_stat[2]); kprint(" ("); kprint_dec(hz_late_stat[3]); kprint(" puntos), sin comparar "); kprint_dec(hz_late_stat[4]); }
        kprint("\n");
        { extern uint32_t hz_anima_stat[2]; kprint("  barra saliendo o escondiendose: "); kprint_dec(hz_anima_stat[0]); kprint(" franjas y "); kprint_dec(hz_anima_stat[1]); kprint(" enteras\n"); }   /* SOMA_1607_RITMO */
        if (her_zona_comprueba || her_zona_stat[2]) { kprint("  comprobadas contra recomponer entero: "); kprint_dec(her_zona_stat[2]); kprint(", distintas "); kprint_dec(her_zona_stat[3]); kprint(" ("); kprint_dec(her_zona_stat[4]); kprint(" puntos)");
            if (her_zona_stat[7]) { kprint("; sin comparar porque una ventana cambio entretanto: "); kprint_dec(her_zona_stat[7]); }
            kprint("\n");
            extern int32_t her_zona_dmal[8];
            if (her_zona_dmal[2]) { kprint("  la primera en x="); kprint_dec((uint32_t)her_zona_dmal[0]); kprint(" y="); kprint_dec((uint32_t)her_zona_dmal[1]); kprint(" "); kprint_dec((uint32_t)her_zona_dmal[2]); kprint("x"); kprint_dec((uint32_t)her_zona_dmal[3]);
                                    kprint(", con la zona en x="); kprint_dec((uint32_t)her_zona_dmal[4]); kprint(" y="); kprint_dec((uint32_t)her_zona_dmal[5]); kprint(" "); kprint_dec((uint32_t)her_zona_dmal[6]); kprint("x"); kprint_dec((uint32_t)her_zona_dmal[7]); kprint("\n"); } }
    }
    else if (args && args[0] == 'o' && args[1] == 'p') {     /* SOMA_803_LATIDO_TRANSPARENTE: escritorio opacidad [40..100] (sin guardarla) */
        extern int settings_opacity(void); extern void settings_pon_opacidad(int v);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (*q >= '0' && *q <= '9') { int v = 0; while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0'); settings_pon_opacidad(v); }
        kprint("escritorio: opacidad de las ventanas "); kprint_dec((uint32_t)settings_opacity()); kprint(" % (100: opacas; no se guarda: para guardarla, Ajustes)\n");
    }
    else if (args && args[0] == 'c' && args[1] == 'u' && args[2] == 'e') {   /* SOMA_804_CUERPO_AL_DIA: escritorio cuerpo [on|off|comprueba|reinicia] */
        extern int her_ca_on, her_ca_comprueba; extern uint32_t her_ca_stat[6];
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') her_ca_on = 0; else if (q[0] == 'o' && q[1] == 'n') her_ca_on = 1;
        else if (q[0] == 'c') her_ca_comprueba = 1; else if (q[0] == 'r') for (int i = 0; i < 6; i++) her_ca_stat[i] = 0;
        kprint(her_ca_on ? "escritorio: al recomponer, la ventana de arriba al dia se pone de la pantalla (sin pintarla)\n" : "escritorio: al recomponer, la ventana de arriba se pinta siempre\n");
        kprint("  recomposiciones con la de arriba puesta de la pantalla: "); kprint_dec(her_ca_stat[0]); kprint("; pintandola: "); kprint_dec(her_ca_stat[1]);
        kprint("; quedo al dia "); kprint_dec(her_ca_stat[5]); kprint(" veces\n");
        if (her_ca_comprueba || her_ca_stat[2]) { kprint("  comprobadas contra pintarla: "); kprint_dec(her_ca_stat[2]); kprint(", distintas "); kprint_dec(her_ca_stat[3]); kprint(" ("); kprint_dec(her_ca_stat[4]); kprint(" puntos)\n"); }
    }
    else if (args && args[0] == 'e' && args[1] == 's' && args[2] == 'p' && args[3] == 'e') {   /* SOMA_560_ESCRITORIO_ESPERA: escritorio espera [on|off] */
        extern int gui_espera_on;
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') gui_espera_on = 0; else if (q[0] == 'o' && q[1] == 'n') gui_espera_on = 1;
        kprint(gui_espera_on ? "escritorio: entre vuelta y vuelta espera al siguiente latido (como mucho 8 ms) o a que llegue algo\n" : "escritorio: entre vuelta y vuelta duerme 1 ms\n");
    }
    else if (args && args[0] == 't' && args[1] == 'e') {     /* SOMA_502_TEMA: escritorio tema claro|oscuro */
        extern void gui_tema_pide(int claro); extern int gui_tema_claro(void);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'c') gui_tema_pide(1); else if (q[0] == 'o') gui_tema_pide(0);
        kprint(q[0] == 'c' ? "escritorio: tema claro\n" : q[0] == 'o' ? "escritorio: tema oscuro\n" : gui_tema_claro() ? "escritorio: tema claro | escritorio tema claro|oscuro\n" : "escritorio: tema oscuro | escritorio tema claro|oscuro\n");
    }
    else if (args && args[0] == 'd' && args[1] == 'i' && args[2] == "dictado texto "[2] && args[7] == ' ' && args[8] == 't') {   /* SOMA_672_DICTADO */
        extern void her_voz_simula(const char *t); her_voz_simula(args + 14);
        kprint("escritorio: como si se hubiera dictado eso\n");
    }
    else if (args && args[0] == 'd' && args[1] == 'i') {     /* SOMA_500_VOZ_ORBE: escritorio dictado prueba */
        extern volatile int her_voz_demo_pedida; her_voz_demo_pedida = 1;
        kprint("escritorio: la tarjeta del dictado (4 s escuchando, 2,5 s transcribiendo), sin grabar\n");
    }
    else if (args && args[0] == 'o' && args[1] == 's') {     /* SOMA_500_OSD: escritorio osd brillo|volumen N */
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        int tipo = (q[0] == 'b') ? 1 : 2; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        int v = 0; while (*q >= '0' && *q <= '9') v = v * 10 + (*q++ - '0');
        extern void clip_osd(int tipo, int pct); clip_osd(tipo, v); kprint("escritorio: tarjeta del brillo / volumen\n");
    }
    else if (args && args[0] == 'r' && args[1] == 'u') {   /* SOMA_1304_RUEDA: escritorio rueda [on|off|dedos N] */
        extern int gui_rueda_on; extern uint32_t gui_rueda_cuadros, gui_rueda_peor, gui_rueda_suma; extern void gui_dedos_ve(int32_t muescas);
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o') { gui_rueda_on = q[1] == 'n'; kprint(gui_rueda_on ? "escritorio: el desplazamiento, repartido en cuadros\n" : "escritorio: el desplazamiento, de muesca en muesca (hasta reiniciar)\n"); }
        else if (q[0] == 'd') { while (*q && *q != ' ') q++; while (*q == ' ') q++; int neg = *q == '-', v = 0; if (neg) q++; while (*q >= '0' && *q <= '9' && v < 1000) v = v * 10 + (*q++ - '0'); gui_dedos_ve(neg ? -v : v); }
        else {
            const uint32_t n = gui_rueda_cuadros; kprint("desplazamiento: "); kprint(gui_rueda_on ? "repartido en cuadros; " : "de muesca en muesca; "); kprint_dec(n); kprint(" cuadros");
            if (n) { kprint(", uno cada "); kprint_dec(gui_rueda_suma / n); kprint(" ms, el peor "); kprint_dec(gui_rueda_peor); kprint(" ms"); }
            kprint("\n"); gui_rueda_cuadros = gui_rueda_peor = gui_rueda_suma = 0;
        }
    }
    else if (args && args[0] == 'r' && args[1] == 'a' && args[2] == 't') {   /* SOMA_801_LATIDO_JUSTO: escritorio raton X Y [rueda N] */
        extern void gui_raton_ve(int32_t x, int32_t y, int rueda);
        const char *q = args; while (*q && *q != ' ') q++;
        { const char *z = q; while (*z == ' ') z++;                 /* SOMA_1611: escritorio raton velocidad N (sin guardarla; la de Ajustes > Pantalla) */
          if (z[0] == 'v') { while (*z && *z != ' ') z++; while (*z == ' ') z++; int s = 0; while (*z >= '0' && *z <= '9' && s < 1000) s = s * 10 + (*z++ - '0'); if (s) (void)mouse_set_speed(s);
                             kprint("escritorio: velocidad del puntero "); kprint_dec((uint32_t)mouse_get_speed()); kprint(" %\n"); if (out_buf && max_out) out_buf[0] = 0; return 1; } }
        int32_t v[3] = { 0, 0, 0 }; int n = 0;
        for (; n < 3; n++) {
            while (*q == ' ') q++;
            if (n == 2) { if (q[0] != 'r') break; while (*q && *q != ' ') q++; while (*q == ' ') q++; }
            int neg = *q == '-'; if (neg) q++;
            if (*q < '0' || *q > '9') break;
            while (*q >= '0' && *q <= '9') v[n] = v[n] * 10 + (*q++ - '0');
            if (neg) v[n] = -v[n];
        }
        if (n < 2) kprint("uso: escritorio raton X Y [rueda N] (lleva el puntero alli y gira la rueda; para las pruebas)\n");
        else gui_raton_ve(v[0], v[1], v[2]);
    }
    else if (args && args[0] == 'm' && args[1] == 'e') {     /* SOMA_800_ESCRITORIO_MEDIR: escritorio medir (la primera vez empieza, la segunda informa) */
        extern uint32_t gui_escritorio_medir(char *out, uint32_t max);
        static char inf[4096];
        uint32_t n = gui_escritorio_medir(inf, sizeof inf);
        if (!n) kprint("Midiendo el escritorio. Usalo con normalidad (abre, mueve y desplaza ventanas) y vuelve a escribir escritorio medir: "
                       "dire cuanto trabaja cada vuelta, que ventana se lleva mas tiempo y cuanto cuesta volcar a la pantalla.\n");
        else { kprint(inf); if (vfs_write("/usuario/medida_escritorio.txt", inf, n) == (int)n) kprint("(Guardado tambien en /usuario/medida_escritorio.txt)\n"); }
    }
    else if (args && ((args[0] == 'a' && args[1] == 'g') || (args[0] == 'v' && args[1] == 'i' && args[2] == 's'))) {   /* SOMA_909_BARRA_GRUPOS */
        extern int hz_agrupar, hz_agrupar_previa;
        int previa = args[0] == 'v';
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (previa) { while (*q && *q != ' ') q++; while (*q == ' ') q++; }                     /* "vista previa on|off" */
        int *x = previa ? &hz_agrupar_previa : &hz_agrupar;
        if (q[0] == 'o' && q[1] == 'f') *x = 0; else if (q[0] == 'o' && q[1] == 'n') *x = 1;
        if (q[0] == 'o' && (q[1] == 'f' || q[1] == 'n')) { extern void gui_escritorio_guarda_pide(void); gui_escritorio_guarda_pide(); }   /* SOMA_913_CONF_GUARDA */
        if (previa) kprint(*x ? "escritorio: con el raton quieto sobre una ficha de la barra, sus ventanas en miniatura (escritorio vista previa off para quitarlo)\n"
                              : "escritorio: sin vista previa en la barra (escritorio vista previa on para volver a ponerla)\n");
        else kprint(*x ? "escritorio: las ventanas de la misma aplicacion van juntas en una ficha de la barra (escritorio agrupar off: una ficha por ventana)\n"
                       : "escritorio: una ficha por ventana en la barra (escritorio agrupar on para juntarlas por aplicacion)\n");
    }
    else if (args && args[0] == 'm' && args[1] == 'o') {     /* SOMA_498_MOVIMIENTO: escritorio movimiento on|off */
        extern int hz_mov_on;
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') hz_mov_on = 0; else if (q[0] == 'o' && q[1] == 'n') hz_mov_on = 1;
        kprint(hz_mov_on ? "escritorio: las ventanas y el panel se deslizan al moverse (escritorio movimiento off para que salten)\n" : "escritorio: sin movimiento (escritorio movimiento on para volver a ponerlo)\n");
    }
    else if (args && args[0] == 'r' && args[1] == 'e' && args[2] == 's' && args[3] == 'c' && args[4] == 'a') {   /* SOMA_816_RATON_PRIMERO: escritorio rescate [on|off|prueba] */
        extern int gui_rescate_on, gui_rescate_prueba(char *o, uint32_t cap); extern uint32_t gui_rescates;
        const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        if (q[0] == 'p') { static char o[200]; o[0] = 0; if (q[1] == 's') { o[0] = 'p'; o[1] = 0; } (void)gui_rescate_prueba(o, sizeof o); kprint(o); }   /* SOMA_837: escritorio rescate ps2 */
        else {
            if (q[0] == 'o' && q[1] == 'f') gui_rescate_on = 0; else if (q[0] == 'o' && q[1] == 'n') gui_rescate_on = 1;
            kprint(gui_rescate_on ? "escritorio: el puntero se mueve aunque el escritorio este ocupado (escritorio rescate off para quitarlo); veces: "
                                  : "escritorio: el puntero espera al escritorio (escritorio rescate on para volver a ponerlo); veces: ");
            kprint_dec(gui_rescates); kprint("\n");
        }
    }
    else if (args && args[0] == 'l' && args[1] == 'a' && args[2] == 't' && args[3] == 'e' && args[4] == 'n') {   /* SOMA_515_FLUIDEZ: escritorio latencia (y la pone a cero); no confundir con escritorio lateral */
        extern uint32_t gui_lat_max, gui_lat_lentas, gui_lat_vueltas;
        kprint("escritorio: vuelta mas larga "); kprint_dec(gui_lat_max); kprint(" ms; de 100 ms o mas: "); kprint_dec(gui_lat_lentas);
        kprint(" de "); kprint_dec(gui_lat_vueltas); kprint("\n");
        { extern void gui_vl_texto(char *o, uint32_t max); static char vl[1024]; gui_vl_texto(vl, sizeof vl); kprint(vl); }   /* SOMA_806_VUELTA_LENTA; SOMA_815: 1024, dice de donde venia */
        {   /* SOMA_809_TURNO_QUIEN: el turno de pantalla mas largo (el escritorio esperaba) y quien lo tuvo */
            extern uint32_t gui_turno_max_ms, gui_turno_n, gui_turno_lentos; extern uintptr_t gui_turno_desde; extern char gui_turno_hilo[32], gui_turno_mision[72];
            extern void panic_hex64(uint64_t v);
            if (gui_turno_n) {
                kprint("  turnos de pantalla (el escritorio espera a otro hilo): "); kprint_dec(gui_turno_n); kprint(", de 100 ms o mas "); kprint_dec(gui_turno_lentos);
                kprint("; el mas largo "); kprint_dec(gui_turno_max_ms); kprint(" ms, del hilo "); kprint(gui_turno_hilo[0] ? gui_turno_hilo : "?");
                kprint(", pedido desde "); panic_hex64((uint64_t)gui_turno_desde); kprint("\n");
                if (gui_turno_mision[0]) { kprint("    mision del agente: "); kprint(gui_turno_mision); kprint("\n"); }
                gui_turno_max_ms = gui_turno_n = gui_turno_lentos = 0; gui_turno_hilo[0] = 0; gui_turno_mision[0] = 0;
            }
        }
        {   /* SOMA_812_CEDER_QUIEN: cuando el escritorio cede la CPU tras un fotograma, cuanto tarda en volver y quien la uso */
            extern uint32_t gui_cede_max_ms, gui_cede_n, gui_cede_lentos, gui_cede_hilo_ms; extern char gui_cede_hilo[32];
            if (gui_cede_n) {
                kprint("  ceder la CPU tras un fotograma: "); kprint_dec(gui_cede_n); kprint(" veces, de 20 ms o mas "); kprint_dec(gui_cede_lentos);
                kprint("; la mas larga "); kprint_dec(gui_cede_max_ms); kprint(" ms");
                if (gui_cede_hilo[0]) { kprint(", el hilo que mas CPU uso mientras: "); kprint(gui_cede_hilo); kprint(" ("); kprint_dec(gui_cede_hilo_ms); kprint(" ms)"); }
                kprint("\n");
                gui_cede_max_ms = gui_cede_n = gui_cede_lentos = gui_cede_hilo_ms = 0; gui_cede_hilo[0] = 0;
            }
        }
        {   extern uint32_t gui_rescates; static uint32_t visto;   /* SOMA_816_RATON_PRIMERO */
            if (gui_rescates != visto) { kprint("  el puntero se movio sin el escritorio (estaba ocupado): "); kprint_dec(gui_rescates - visto); kprint(" veces\n"); visto = gui_rescates; } }
        gui_lat_max = 0; gui_lat_lentas = 0; gui_lat_vueltas = 0;
        {   /* SOMA_518_DIAGNOSTICO: las recomposiciones enteras y quien las pidio (archivo y linea de la llamada) */
            extern uint32_t gui_ra_n, gui_ra_max; extern uint64_t gui_ra_ms; extern const char *gui_ra_arch[8]; extern int gui_ra_linea[8]; extern uint32_t gui_ra_cuantas[8], gui_ra_lenta[8];
            kprint("escritorio: recomposiciones enteras "); kprint_dec(gui_ra_n); kprint(", la mas lenta "); kprint_dec(gui_ra_max);
            kprint(" ms, en total "); kprint_dec((uint32_t)gui_ra_ms); kprint(" ms\n");
            for (int k = 0; k < 8; k++) if (gui_ra_arch[k]) { kprint("  desde "); kprint(gui_ra_arch[k]); kprint(":"); kprint_dec((uint32_t)gui_ra_linea[k]); kprint(": "); kprint_dec(gui_ra_cuantas[k]); kprint(" veces, la mas lenta "); kprint_dec(gui_ra_lenta[k]); kprint(" ms\n"); }
            { extern uint32_t hz_tapadas_stat[3]; kprint("  ventanas en esas recomposiciones: "); kprint_dec(hz_tapadas_stat[2]); kprint(" enteras, ");
              kprint_dec(hz_tapadas_stat[1]); kprint(" solo lo que se ve, "); kprint_dec(hz_tapadas_stat[0]); kprint(" tapadas (sin dibujar)\n");
              hz_tapadas_stat[0] = hz_tapadas_stat[1] = hz_tapadas_stat[2] = 0; }   /* SOMA_519_TAPADAS */
            gui_ra_n = 0; gui_ra_max = 0; gui_ra_ms = 0; for (int k = 0; k < 8; k++) { gui_ra_arch[k] = 0; gui_ra_linea[k] = 0; gui_ra_cuantas[k] = 0; gui_ra_lenta[k] = 0; }
        }
    }
    else if (args && args[0] == 'i') kprint("escritorio: los iconos del escritorio clasico se han quitado; las aplicaciones estan en el panel de SOMA (tecla Windows)\n");   /* SOMA_489_HZ_UNICO */
    else if (args && args[0] == 'h') {                       /* SOMA_471_HZ_BARRA; SOMA_489_HZ_UNICO: Horizonte es el escritorio */
        kprint("escritorio: SOMA Horizonte es el escritorio (el clasico se ha quitado) | escritorio barra arriba|abajo para mover la barra\n");
    }
    else if (args && args[0] == 'b' && args[1] == 'a') {     /* SOMA_489_HZ_UNICO: escritorio barra [arriba|abajo] */
        extern int gui_barra_arriba(void); extern void gui_barra_pon(int arriba);
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        extern int gui_barra_auto(void); extern void gui_barra_auto_pon(int autom);   /* SOMA_938_BARRA_ESCONDIDA */
        if ((q[0] == 'a' && q[1] == 'u') || q[0] == 'f') {       /* escritorio barra auto|fija */
            int au = q[0] == 'a';
            gui_barra_auto_pon(au);
            for (int k = 0; k < 100 && gui_barra_auto() != au; ++k) thread_sleep(5);
            kprint(gui_barra_auto() ? "escritorio: la barra se esconde cuando una ventana la tapa (como el dock) | escritorio barra fija para dejarla quieta\n"
                                    : "escritorio: la barra esta fija (las ventanas no suben a su franja) | escritorio barra auto para que se esconda\n");
            if (out_buf && max_out) out_buf[0] = 0;
            return 1;
        }
        if (q[0] == 'a' && q[1] == 'r') gui_barra_pon(1);
        else if (q[0] == 'a' && q[1] == 'b') gui_barra_pon(0);
        else if (q[0]) { kprint("uso: escritorio barra [arriba | abajo | auto | fija]\n"); if (out_buf && max_out) out_buf[0] = 0; return 1; }
        int arriba = q[0] ? q[1] == 'r' : gui_barra_arriba();
        if (q[0]) for (int k = 0; k < 100 && gui_barra_arriba() != arriba; ++k) thread_sleep(5);
        kprint(arriba ? "escritorio: la barra esta arriba | escritorio barra abajo para bajarla (o en Ajustes)\n"
                      : "escritorio: la barra esta abajo | escritorio barra arriba para subirla (o en Ajustes)\n");
    }
    else if (args && args[0] == 't') {                       /* SOMA_471_HZ_BARRA: escritorio tamano ANCHOxALTO (resolucion de trabajo, como Ajustes) */
        extern void gui_request_resolution(uint32_t w, uint32_t h);
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        uint32_t w = 0, h = 0; while (*q >= '0' && *q <= '9') w = w * 10 + (uint32_t)(*q++ - '0');
        if (*q == 'x' || *q == 'X') { ++q; while (*q >= '0' && *q <= '9') h = h * 10 + (uint32_t)(*q++ - '0'); }
        if (w < 640 || h < 480 || w > 7680 || h > 4320) kprint("uso: escritorio tamano 1280x720 (resolucion de trabajo, como en Ajustes)\n");
        else { gui_request_resolution(w, h); kprint("escritorio: resolucion de trabajo pedida\n"); }
    }
    else if (args && args[0] == 'b' && args[1] == 'u') {     /* SOMA_472_HZ_CAMPO: escritorio buscar TEXTO (lo que propondria el campo) */
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        int idx[8], pts[8], n = hz_busca(q, idx, pts, 8);
        const char *o = hz_es_orden(q);
        if (o) { kprint("  > Ejecutar en el Terminal: "); kprint(o); kprint("\n"); }
        else if (!*q) kprint("uso: escritorio buscar TEXTO\n");
        else {
            for (int i = 0; i < n; ++i) {
                kprint("  "); kprint_dec((uint32_t)pts[i]); kprint("  "); kprint(hz_catalogo[idx[i]].nombre);
                if (hz_catalogo[idx[i]].orden[0]) { kprint("   (orden: "); kprint(hz_catalogo[idx[i]].orden); kprint(")"); }
                kprint("\n");
            }
            kprint(n && pts[0] >= 85 ? "  Intro abriria la primera; la frase tambien se puede preguntar a SOMA\n" : "  Intro se lo preguntaria a SOMA (ninguna aplicacion coincide claramente)\n");
        }
    }
    else if (args && args[0] == 'c' && args[1] == 'o') {     /* SOMA_476_HZ_COLUMNAS: escritorio columna izquierda|derecha|centro|soltar [N] */
        static char res[512];
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        int r = gui_hz_peticion_arg(5, q, res, sizeof res);
        kprint(r == -1 ? "escritorio columna: el escritorio no esta en marcha\n" : r == -2 ? "escritorio columna: no termino a tiempo\n" : res);
    }
    else if (args && args[0] == 'l') {                       /* SOMA_484_HZ_PANEL: escritorio lateral prueba (el panel es el unico: SOMA_489_HZ_UNICO) */
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        if (q[0] == 'p') {
            static char res[2048];
            int r = gui_hz_peticion(7, res, sizeof res);
            kprint(r == -1 ? "escritorio lateral: el escritorio no esta en marcha\n" : r == -2 ? "escritorio lateral: no termino a tiempo\n" : res);
        } else kprint("escritorio: SOMA vive en el panel de la izquierda (tecla Windows) | escritorio lateral prueba\n");
    }
    else if (args && args[0] == 'a' && args[1] == 'y') {     /* SOMA_475_HZ_TECLAS: escritorio ayuda */
        gui_horizonte_ayuda(); kprint("escritorio: la ayuda de Horizonte en pantalla\n");
    }
    else if (args && args[0] == 'a') {                       /* SOMA_474_HZ_ABIERTO: escritorio abierto */
        gui_horizonte_abierto(); kprint("escritorio: \302\253Todo lo abierto\302\273 en pantalla (escritorio ventanas lo lista aqui)\n");
    }
    else if (args && args[0] == 'v') {                       /* SOMA_470_HZ_IDENT: escritorio ventanas */
        static char res[4096];
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        int r = (*q >= '0' && *q <= '9') || *q == 'd' ? gui_hz_peticion_arg(3, q, res, sizeof res) : gui_hz_peticion(1, res, sizeof res);   /* SOMA_473_HZ_VENTANAS */
        kprint(r == -1 ? "escritorio ventanas: el escritorio no esta en marcha\n" : r == -2 ? "escritorio ventanas: no termino a tiempo\n" : res);
    }
    else if (args && args[0] == 'p') {                       /* SOMA_220_PRUEBA: escritorio prueba [n] | SOMA_470_HZ_IDENT: escritorio prueba todas */
        int n = 0; const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        if (q[0] == 't' || q[0] == 'h') {                    /* SOMA_479_HZ_VALIDA: escritorio prueba horizonte */
            static char rt[6144];
            int r = gui_hz_peticion(q[0] == 'h' ? 6 : 2, rt, sizeof rt);
            kprint(r == -1 ? "escritorio prueba: el escritorio no esta en marcha\n" : r == -2 ? "escritorio prueba: no termino a tiempo\n" : rt);
            if (out_buf && max_out) out_buf[0] = 0;
            return 1;
        }
        while (*q >= '0' && *q <= '9') n = n * 10 + (*q++ - '0');
        static char res[2048];
        int r = gui_stress_request(n ? n : 20, res, sizeof res);
        if (r == -1) kprint("escritorio prueba: el escritorio no esta en marcha\n");
        else if (r == -2) kprint("escritorio prueba: no termino a tiempo\n");
        else kprint(res);
    }
    else if (args && args[0] == 'o') {                       /* SOMA_469_HZ_ORBE; SOMA_489_HZ_UNICO: el orbe clasico y el de fondo se han quitado */
        kprint("escritorio: el orbe de fondo ya no existe; SOMA vive en el panel (tecla Windows o su orbe en la barra)\n");
    }
#if defined(__x86_64__)
    else if (args && args[0] == 'f') {                       /* SOMA_221_RESCATE: escritorio fallo memoria|cuelgue */
        const char *q = args; while (*q && *q != ' ') ++q; while (*q == ' ') ++q;
        int mont = q[0] == 'm' && q[1] == 'o' && q[2] == 'n';                  /* SOMA_391_RESCATE_SANO: escritorio fallo monticulo */
        gui_rescue_inject = (*q == 'c') ? 2 : mont ? 3 : 1;
        kprint(*q == 'c' ? "escritorio: la proxima aplicacion que se dibuje entra en un bucle sin fin (se rescata a los 10 s)\n"
               : mont ? "escritorio: la proxima aplicacion que se dibuje estropea el monticulo y falla (el sistema debe detenerse)\n"
                      : "escritorio: la proxima aplicacion que se dibuje hace un acceso a memoria no valido\n");
    }
#endif
    else kprint("uso: escritorio reiniciar | escritorio medir | escritorio raton X Y [rueda N] | escritorio rueda [on|off|dedos N] | escritorio borde on|off | escritorio barra [arriba|abajo] | escritorio lateral prueba | escritorio buscar TEXTO | escritorio tamano 1280x720 | escritorio ventanas [N apartar|traer|maximizar|cerrar | deshacer] | escritorio abierto | escritorio ayuda | escritorio columna izquierda|derecha|centro|soltar [N] | escritorio prueba [n|todas|horizonte] | escritorio fallo memoria|cuelgue|monticulo\n");
    if (out_buf && max_out) out_buf[0] = 0;
    return 1;
}
/* SOMA_334_ORBE_MD: "orbe <archivo.md>" (una ruta) pone ese texto en el orbe, con su formato (para ver como queda una respuesta) */
int gui_orbe_texto(const char *texto);
static int orbe_muestra(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (!args || !*args) { soma_str_put(out_buf, max_out, &p, "uso: orbe /workspace/texto.md"); return 1; }
    if (!gui_is_running()) { soma_str_put(out_buf, max_out, &p, "orbe: el escritorio no esta en marcha"); return 1; }
    const uint32_t CAP = 64u * 1024u;
    char *b = (char *)kmalloc(CAP + 1);
    if (!b) { soma_str_put(out_buf, max_out, &p, "orbe: sin memoria"); return 1; }
    int n = vfs_read(args, b, CAP);
    if (n <= 0) { kfree(b); soma_str_put(out_buf, max_out, &p, "orbe: no se puede leer "); soma_str_put(out_buf, max_out, &p, args); return 1; }
    b[n] = 0;
    int ok = gui_orbe_texto(b);
    kfree(b);
    soma_str_put(out_buf, max_out, &p, ok ? "En el orbe." : "orbe: el escritorio no ha dado turno de pantalla");
    return 1;
}

static int cmd_orbe(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    while (args && *args == ' ') args++;
    if (args && args[0] == '/') return orbe_muestra(args, out_buf, max_out);   /* SOMA_334_ORBE_MD */
    if (args && args[0] == 'p') { kprint("orbe prueba: el orbe clasico se ha quitado (SOMA vive en el panel)\n"); if (out_buf && max_out) out_buf[0] = 0; return 1; }   /* SOMA_489_HZ_UNICO */
    extern uint64_t orb_perf_last[16]; extern uint32_t orb_perf_period, orb_perf_windows; extern uint64_t tsc_ticks_per_ms;
    {   /* SOMA_209: orbe eco on|off | orbe cintas on|off | orbe verifica [on|off] */
        extern int her_eco_on, her_eco_verify; extern uint32_t her_eco_stat[10];
        const char *q = args ? args : ""; while (*q && *q != ' ') q++; while (*q == ' ') q++;
        int on = (q[0] == 'o' && q[1] == 'n'), off = (q[0] == 'o' && q[1] == 'f');
        if (args && args[0] == 'e') {
            if (on) her_eco_on = 1; else if (off) her_eco_on = 0;
            kprint("ahorro por fotograma (borrado y volcado por zonas): "); kprint(her_eco_on ? "activado\n" : "desactivado\n");
            if (out_buf && max_out) out_buf[0] = 0;
            return 1;
        }
        if (args && args[0] == 'v' && args[1] == 'e' && args[2] == 'n') {
            extern int her_bc_on;
            if (on) her_bc_on = 1; else if (off) her_bc_on = 0;
            kprint("contenido de ventanas en cache (hasta 70 ms): "); kprint(her_bc_on ? "activado" : "desactivado");
            kprint(" | copiado "); kprint_dec(her_eco_stat[2]); kprint(", pintado "); kprint_dec(her_eco_stat[3]); kprint("\n");
            her_eco_stat[2] = her_eco_stat[3] = 0;
            if (out_buf && max_out) out_buf[0] = 0;
            return 1;
        }
        if (args && args[0] == 'v') {
            static char b[384];
            if (on || off) { extern int32_t fb_verify_box[4]; fb_verify_box[0] = fb_verify_box[1] = 1 << 30; fb_verify_box[2] = fb_verify_box[3] = -1; her_eco_verify = on; for (int z = 0; z < 10; z++) her_eco_stat[z] = 0; kprint(on ? "verificacion en marcha (1 de cada 8 fotogramas; la interfaz ira algo mas lenta): usa el escritorio y repite 'orbe verifica'\n" : "verificacion apagada\n"); }
            else {
                (void)b;
                kprint("en vivo ("); kprint(her_eco_verify ? "verificando" : "sin verificar: 'orbe verifica on'"); kprint("): fotogramas "); kprint_dec(her_eco_stat[7]);
                kprint(" | pixeles sin borrar "); kprint_dec(her_eco_stat[5]); kprint(" | pantalla distinta del bufer "); kprint_dec(her_eco_stat[6]);
                kprint(" | contenidos de ventana distintos "); kprint_dec(her_eco_stat[4]); kprint("\n");
                { extern int32_t fb_verify_box[4]; if (fb_verify_box[2] >= 0) { kprint("  pixeles sin borrar en la caja "); kprint_dec((uint32_t)fb_verify_box[0]); kprint(","); kprint_dec((uint32_t)fb_verify_box[1]); kprint(" - "); kprint_dec((uint32_t)fb_verify_box[2]); kprint(","); kprint_dec((uint32_t)fb_verify_box[3]); kprint("\n"); } }
                kprint("contenido de ventanas: copiado "); kprint_dec(her_eco_stat[2]); kprint(", pintado "); kprint_dec(her_eco_stat[3]); kprint("\n");
            }
            if (out_buf && max_out) out_buf[0] = 0;
            return 1;
        }
    }
    if (args && args[0] == 'c') {            /* SOMA_207; SOMA_491_LIMPIEZA: la capa del fondo era del orbe clasico */
        kprint("orbe capa: ya no hay capa de fondo guardada (el fondo en calma se dibuja en una fraccion de milisegundo)\n");
        if (out_buf && max_out) out_buf[0] = 0;
        return 1;
    }
    uint64_t d = tsc_ticks_per_ms / 100; if (!d) d = 1;                       /* centesimas de ms */
    static const char *nm[] = { "fondo", "marcos", "contenido de ventanas", "mezcla", "volcado a pantalla" };
    static const char *sub[] = { "borrado", "fondo en calma", "", "", "", "barra y avisos", "sombras", "marcos y titulos" };   /* SOMA_489_HZ_UNICO: sin orbe; SOMA_518_SOMBRAS: 6 y 7 van con los marcos */
    kprint("Fotograma del escritorio (media de 60; "); kprint_dec(orb_perf_windows); kprint(orb_perf_windows == 1 ? " ventana abierta)\n" : " ventanas abiertas)\n");
    uint64_t tot = 0;
    for (int i = 0; i < 5; i++) { uint64_t v = orb_perf_last[i] / d; tot += v; kprint("  "); kprint(nm[i]); kprint(": "); kprint_dec((uint32_t)(v / 100)); kprint(","); if (v % 100 < 10) kprint("0"); kprint_dec((uint32_t)(v % 100)); kprint(" ms\n");
        if (i <= 1) for (int k = 0; k < 8; k++) { if (!sub[k][0] || (k >= 6) != (i == 1)) continue; uint64_t w = orb_perf_last[8 + k] / d; kprint("      "); kprint(sub[k]); kprint(": "); kprint_dec((uint32_t)(w / 100)); kprint(","); if (w % 100 < 10) kprint("0"); kprint_dec((uint32_t)(w % 100)); kprint(" ms\n"); } }
    kprint("  total "); kprint_dec((uint32_t)(tot / 100)); kprint(","); if (tot % 100 < 10) kprint("0"); kprint_dec((uint32_t)(tot % 100));
    kprint(" ms | el escritorio va a "); kprint_dec(orb_perf_period ? 1000u / orb_perf_period : 0); kprint(" fps (cada "); kprint_dec(orb_perf_period); kprint(" ms) | nucleos "); kprint_dec((uint32_t)smp_cpus()); kprint("\n");
    {   /* SOMA_209: parte de la pantalla que se vuelca de media por fotograma desde la ultima consulta */
        extern uint64_t fb_dirty_px; extern uint32_t fb_dirty_n; static uint64_t lp; static uint32_t ln;
        uint64_t dpx = fb_dirty_px - lp; uint32_t dn = fb_dirty_n - ln; lp = fb_dirty_px; ln = fb_dirty_n;
        uint64_t scr = (uint64_t)fb_get_width() * fb_get_height();
        if (dn && scr) { kprint("  volcado medio: "); kprint_dec((uint32_t)(dpx * 100u / dn / scr)); kprint(" % de la pantalla por volcado ("); kprint_dec(dn); kprint(" volcados)\n"); }
    }
    kprint("uso: orbe | orbe eco|ventanas [on|off] | orbe verifica [on|off] | orbe /archivo.md (en el panel de SOMA)\n");
    if (out_buf && max_out) out_buf[0] = 0;
    return 1;
}
/* SOMA_166_T480S: "energia": perfil, temperatura, frecuencia real y consumo del procesador */
static void pr_w(uint32_t mw) { kprint_dec(mw / 1000); kprint(","); kprint_dec((mw % 1000) / 100); kprint(" W"); }
/* SOMA_1642_AHORRO_A_PRUEBA */
static int cmd_ahorro(const char *args, char *out_buf, uint32_t max_out) { (void)max_out; if (out_buf) out_buf[0] = 0; void ahorro_orden(const char *); ahorro_orden(args); return 1; }
static int cmd_energia(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    while (args && *args == ' ') args++;
    const struct cpupower_info *ci = cpupower_info();
    if (args && *args) {
        int p = args[0] == 'r' ? CP_RENDIMIENTO : args[0] == 'e' ? CP_EQUILIBRADO : args[0] == 'a' ? CP_AHORRO : -1;
        if (p < 0) { kprint("uso: energia | energia rendimiento | energia equilibrado | energia ahorro\n"); return 1; }
        cpupower_set_profile(p, 1);
        kprint("energia: perfil "); kprint(cpupower_profile_name(p)); kprint(" (guardado en /etc/energia.conf)\n");
    }
    kprint("Perfil: "); kprint(cpupower_profile_name(ci->profile)); if (cpupower_empujando()) kprint(" (con un ordenador emulado en marcha: toda la frecuencia)");
    if (ci->hwp_on) {
        kprint(" | HWP (Speed Shift): de "); kprint_dec(ci->hwp_lowest * 100); kprint(" a "); kprint_dec((ci->profile == CP_AHORRO ? ci->hwp_guaranteed : ci->hwp_highest) * 100);
        kprint(" MHz (base "); kprint_dec(ci->hwp_guaranteed * 100); kprint(", turbo "); kprint_dec(ci->hwp_highest * 100); kprint(")");
    } else kprint(" | sin HWP (frecuencia que deja el firmware)");
    kprint("\nReposo: "); if (ci->mwait) { kprint("MWAIT hasta C"); kprint_dec((uint32_t)ci->deep_c); kprint(ci->profile == CP_RENDIMIENTO ? " (en rendimiento: C1)" : ""); if (!ci->arat) kprint(" (el nucleo 0 en C1: sin ARAT)"); }
    else kprint(ci->hypervisor ? "HLT (C1; en maquina virtual no se usa MWAIT)" : "HLT (C1)");
    if (ci->pkg_cst_known) { kprint(" | limite del firmware para el paquete: "); kprint_dec(ci->pkg_cst_limit); }
    kprint("\n");
    struct cpupower_sample sm;
    if (cpupower_measure(&sm, 500) != 0) { kprint("(sin lecturas)\n"); return 1; }
    if (ci->rapl) { kprint("Consumo (0,5 s): paquete "); pr_w(sm.pkg_mw); if (ci->rapl_pp0) { kprint(" | nucleos "); pr_w(sm.cores_mw); } if (ci->rapl_pp1) { kprint(" | grafica "); pr_w(sm.gfx_mw); } kprint("\n"); }
    else kprint("Consumo: sin medidor RAPL\n");
    if (sm.pkg_temp > -1000) { kprint("Temperatura del paquete: "); kprint_dec((uint32_t)sm.pkg_temp); kprint(" C (limite "); kprint_dec((uint32_t)ci->tjmax); kprint(" C)\n"); }
    for (int i = 0; i < sm.ncores && i < CP_MAXCORE; i++) {
        kprint("  nucleo "); kprint_dec((uint32_t)i); kprint(": ");
        if (sm.temp[i] > -1000) { kprint_dec((uint32_t)sm.temp[i]); kprint(" C  "); }
        if (sm.mhz[i]) { kprint_dec(sm.mhz[i]); kprint(" MHz  despierto "); kprint_dec(sm.busy_pm[i] / 10); kprint(","); kprint_dec(sm.busy_pm[i] % 10); kprint(" %"); }
        else kprint("(sin APERF/MPERF)");
        kprint("\n");
    }
    kprint("uso: energia | energia rendimiento | energia equilibrado | energia ahorro\n");
    return 1;
}
/* SOMA_168_T480S: "brillo": luz del panel y teclas Fn del ThinkPad */
#include "backlight.h"
#include "acpi_sys.h"
#include "hda.h"
static int cmd_brillo(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    struct backlight_info b; backlight_get(&b);
    while (args && *args == ' ') args++;
    if (args && *args) {
        if (!b.ok) { kprint("brillo: "); kprint(b.why); kprint("\n"); return 1; }
        uint32_t p = b.pct;
        if (*args == '+') p = p + 10 > 100 ? 100 : p + 10;
        else if (*args == '-') p = p < 10 ? 0 : p - 10;
        else if (*args >= '0' && *args <= '9') { p = 0; while (*args >= '0' && *args <= '9') p = p * 10 + (uint32_t)(*args++ - '0'); if (p > 100) p = 100; }
        else { kprint("uso: brillo | brillo 0-100 | brillo + | brillo -\n"); return 1; }
        if (backlight_set_pct(p, 1) != 0) kprint("brillo: la grafica no acepto el cambio\n");
        backlight_get(&b);
    }
    kprint("Brillo: ");
    if (b.ok) {
        kprint_dec(b.pct); kprint(" %"); if (b.blanked) kprint(" (apagado: tapa cerrada)");
        kprint(" | PWM del chipset: ciclo "); kprint_dec(b.duty); kprint(" de "); kprint_dec(b.max);
        kprint(" (minimo "); kprint_dec(b.max / 50 ? b.max / 50 : 1); kprint(")\n");
    } else { kprint("no disponible: "); kprint(b.why); kprint("\n"); }
    if (b.gpu_vendor && b.gpu_vendor != 0xFFFF) {
        kprint("  grafica "); kprint_hex32(b.gpu_vendor); kprint(":"); kprint_hex32(b.gpu_device);
        kprint(" | BAR0 0x"); kprint_hex32((uint32_t)(b.bar >> 32)); kprint_hex32((uint32_t)b.bar);
        if (b.ok || b.ctl1 || b.ctl2) { kprint(" | CTL1 0x"); kprint_hex32(b.ctl1); kprint(" CTL2 0x"); kprint_hex32(b.ctl2); }
        kprint("\n");
    }
    const struct acpi_sys_info *ai = acpi_sys_info();
    kprint("Teclas: volumen y silencio por el teclado | EC "); kprint(ai->ec_node ? "si" : "no");
    kprint(" (consultas "); kprint_dec(ai->ec_queries); kprint(") | HKEY ");
    if (ai->hkey) { kprint("activo, version 0x"); kprint_hex32(ai->hkey_ver); kprint(", teclas 0x"); kprint_hex32(ai->hkey_mask); }
    else kprint("no");
    kprint(" | F1-F12 en los emuladores: "); kprint(!ai->hkey ? "las del teclado" : ai->fnlock > 0 ? "bloqueo Fn del firmware" : ai->fnlock < 0 ? "traducidas" : "sin probar");
    kprint(" | video "); kprint(ai->video_bcl ? (ai->dos_ok ? "si (_DOS 4)" : "si") : "no"); 
    kprint(" | volumen "); if (hda_ready()) { kprint_dec((uint32_t)hda_get_volume()); kprint(" %"); } else kprint("sin audio"); kprint("\n");
    kprint("  pulsaciones "); kprint_dec(b.key_events); kprint(" | avisos de video "); kprint_dec(b.video_events);
    kprint(" | eventos HKEY "); kprint_dec(b.hkey_events); kprint(" | tapa "); kprint_dec(ai->lid_actions); kprint("\n");
    uint32_t c[8]; int k[8], n = 0; hotkey_recent(c, k, &n);
    if (n) {
        kprint("  ultimos eventos:");
        for (int i = 0; i < n; i++) { kprint(k[i] == 1 ? " EC _Q" : k[i] == 2 ? " HKEY " : " video "); kprint_hex32(c[i]); }
        kprint("\n");
    }
    kprint("uso: brillo 0-100 | brillo + | brillo -   (Fn+F5/F6 cambian el brillo; Fn+F1/F2/F3 el volumen)\n");
    return 1;
}
/* SOMA_167_T480S: "trackpad": gestos del trackpad Synaptics */
#include "syn_gest.h"
extern int trackpad_save_config(int gestos, int natural, int tap, int speed);
extern void trackpad_status(int *gestos, int *natural, int *tap, int *speed, const struct syn_state **st, uint32_t *fallbacks);
static int cmd_trackpad(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    if (!i8042_touchpad()) { kprint("trackpad: no hay un trackpad Synaptics (raton PS/2 normal o USB)\n"); return 1; }
    int g, nat, tap, sp; const struct syn_state *st; uint32_t fb;
    trackpad_status(&g, &nat, &tap, &sp, &st, &fb);
    while (args && *args == ' ') args++;
    if (args && *args) {
        const char *a = args, *v = a; while (*v && *v != ' ') v++; while (*v == ' ') v++;
        int on = !(v[0] == 'n' && v[1] == 'o') && !(v[0] == 'o' && v[1] == 'f') && v[0] != '0';
        int want_g = g;
        if (a[0] == 'g') want_g = 1;
        else if (a[0] == 'r') want_g = 0;
        else if (a[0] == 'n') nat = *v ? on : !nat;
        else if (a[0] == 't') tap = *v ? on : !tap;
        else if (a[0] == 'v') { int n = 0; while (*v >= '0' && *v <= '9') n = n * 10 + (*v++ - '0'); if (n >= 1 && n <= 10) sp = n; }
        else { kprint("uso: trackpad | trackpad gestos | trackpad relativo | trackpad natural si|no | trackpad toque si|no | trackpad velocidad 1-10\n"); return 1; }
        trackpad_save_config(want_g, nat, tap, sp);
        trackpad_status(&g, &nat, &tap, &sp, &st, &fb);
        if (want_g && !g) kprint("trackpad: el trackpad no acepto el modo absoluto\n");
    }
    uint32_t e09, e0c, caps = i8042_syn_caps(&e09, &e0c);
    kprint("Trackpad Synaptics: modo "); kprint(g ? "GESTOS (absoluto)" : "relativo (el de fabrica)");
    kprint(" | clickpad "); kprint(i8042_syn_clickpad() ? "si" : "no"); kprint(" | TrackPoint por pass-through "); kprint(i8042_syn_passthrough() ? "si" : "no");
    kprint("\n  capacidades 0x"); kprint_hex32(caps); kprint(" ext09 0x"); kprint_hex32(e09); kprint(" ext0C 0x"); kprint_hex32(e0c); kprint("\n");
    kprint("  toque = clic: "); kprint(tap ? "si" : "no"); kprint(" | desplazamiento "); kprint(nat ? "natural (como el Mac)" : "clasico"); kprint(" | velocidad "); kprint_dec((uint32_t)sp); kprint("\n");
    if (g) {
        kprint("  paquetes "); kprint_dec(st->packets); kprint(" (malos "); kprint_dec(st->bad); kprint(") | TrackPoint "); kprint_dec(st->tp_packets);
        kprint(" | toques "); kprint_dec(st->taps); kprint(", con dos dedos "); kprint_dec(st->rtaps); kprint(" | desplazamientos "); kprint_dec(st->scrolls);
        kprint(" | palmas "); kprint_dec(st->palms); kprint("\n  ultimo: W "); kprint_dec((uint32_t)st->last_w); kprint(", presion "); kprint_dec((uint32_t)st->last_z);
        kprint(", dedos "); kprint_dec((uint32_t)st->last_fingers); kprint("\n");
    }
    if (fb) { kprint("  vueltas automaticas al modo relativo: "); kprint_dec(fb); kprint("\n"); }
    kprint("Gestos: un dedo mueve | toque = clic | toque con dos dedos = clic derecho | dos dedos arriba/abajo = desplazar |\n");
    kprint("        clic con dos dedos = clic derecho | TrackPoint + boton central = desplazar\n");
    kprint("uso: trackpad gestos | relativo | natural si|no | toque si|no | velocidad 1-10\n");
    return 1;
}
/* SOMA_164_T480S: "acpi": estado del interprete y dispositivos del firmware */
struct acpi_ls { int n, shown, all; };
static const char *acpi_hid_what(const char *h)
{
    static const struct { const char *hid, *what; } t[] = {
        { "PNP0C0A", "bateria" }, { "PNP0C0D", "tapa" }, { "PNP0C0C", "boton de encendido" }, { "PNP0C0E", "boton de suspender" },
        { "PNP0C09", "controlador embebido (EC)" }, { "ACPI0003", "cargador (AC)" }, { "LEN0068", "ThinkPad ACPI (teclas Fn)" },
        { "LEN0268", "ThinkPad ACPI (teclas Fn)" }, { "PNP0C14", "WMI" }, { "INT33A1", "energia de Intel" }, { "PNP0A08", "bus PCI Express" },
        { "PNP0A03", "bus PCI" }, { "PNP0103", "HPET" }, { "ACPI000C", "procesadores (agregador)" }, { "PNP0C0B", "ventilador" },
    };
    for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) { const char *x = t[i].hid, *y = h; while (*x && *x == *y) { x++; y++; } if (!*x && !*y) return t[i].what; }
    return 0;
}
static void acpi_dev_cb(const char *path, const char *hid, uint32_t sta, void *u)
{
    struct acpi_ls *l = u; l->n++;
    if (!(sta & 1)) return;                                          /* no presente */
    const char *what = acpi_hid_what(hid);
    if (!l->all && !what) return;
    l->shown++;
    kprint("  "); kprint(hid); { int k = 0; while (hid[k]) k++; for (; k < 9; k++) kprint(" "); }
    kprint(path);
    if (what) { kprint("  <- "); kprint(what); }
    kprint("\n");
}
static int cmd_acpi(const char *args, char *out_buf, uint32_t max_out)
{
    (void)max_out; if (out_buf) out_buf[0] = 0;
    const struct acpi_sys_info *a = acpi_sys_info();
    kprint("ACPI: "); kprint(a->active ? "interprete uACPI activo" : a->why);
    if (!a->active && a->status) { kprint(" ("); kprint(a->status); kprint(")"); }
    kprint("\n");
    {   char s5[400]; acpi_s5_info(s5, sizeof s5); kprint(s5); }          /* SOMA_434_APAGADO: con que se apagaria */
    if (!a->active) return 1;
    kprint("  arranque "); kprint_dec(a->init_ms); kprint(" ms | avisos "); kprint_dec(a->warnings); kprint(", errores "); kprint_dec(a->errors); kprint("\n");
    kprint("  EC: ");
    if (a->ec_present) {
        kprint("puertos 0x"); kprint_hex16(a->ec_cmd); kprint("/0x"); kprint_hex16(a->ec_data); kprint(a->ec_from_ecdt ? " (ECDT)" : " (por defecto)");
        kprint(" | accesos "); kprint_dec((uint32_t)a->ec_ops); kprint(", sin respuesta "); kprint_dec((uint32_t)a->ec_timeouts);
    } else kprint("no hay");
    kprint("\n  SCI: IRQ "); kprint_dec(a->sci_irq); kprint(" por sondeo cada 100 ms | eventos atendidos "); kprint_dec((uint32_t)a->sci_handled); kprint("\n");
    while (args && *args == ' ') args++;
    struct acpi_ls l = { 0, 0, args && args[0] == 't' };
    kprint(l.all ? "Dispositivos presentes (_HID):\n" : "Dispositivos conocidos ('acpi todos' para la lista completa):\n");
    acpi_for_each_device(acpi_dev_cb, &l);
    kprint("  ("); kprint_dec((uint32_t)l.shown); kprint(" mostrados de "); kprint_dec((uint32_t)l.n); kprint(" con _HID)\n");
    kprint("uso: acpi | acpi todos | poweroff (apaga por ACPI S5) | reboot\n");
    return 1;
}
/* SOMA_158_T480S: "irq": como llegan las interrupciones (PIC o APIC), el reloj y los contadores */
static int cmd_irq(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    const struct apic_sys_info *ai = apic_system_info();
#if defined(__x86_64__)
    {   /* SOMA_562_RELOJ_SIN_TIC: irq reposo [on|off] */
        extern int reloj_reposo_on; extern uint32_t rr_stat[4];
        if (args && args[0] == 'r' && args[1] == 'e' && args[2] == 'p') {
            const char *q = args; while (*q && *q != ' ') q++; while (*q == ' ') q++;
            if (q[0] == 'o' && q[1] == 'f') reloj_reposo_on = 0; else if (q[0] == 'o' && q[1] == 'n') reloj_reposo_on = 1;
        }
        kprint("Reposo sin tic: "); kprint(reloj_reposo_on ? "si" : "no (tic de 1 ms siempre)");
        kprint(" | reposos "); kprint_dec(rr_stat[0]); kprint(", tics ahorrados "); kprint_dec(rr_stat[3]);
        kprint(", despertados antes de tiempo "); kprint_dec(rr_stat[2]); kprint("\n");
    }
#endif
    kprint("Interrupciones: "); kprint(ai->active ? "APIC (LAPIC + IOAPIC), PIC 8259 enmascarado" : "PIC 8259 (modo antiguo)");
    kprint("\n  estado: "); kprint(ai->why ? ai->why : "sin iniciar"); kprint("\n");
    if (ai->active) {
        kprint("  LAPIC id "); kprint_dec(ai->lapic_id); kprint(ai->x2apic ? " (x2APIC)" : " (xAPIC)");
        kprint(" | ARAT "); kprint(ai->arat ? "si" : "no");
        kprint(" | IOAPIC id "); kprint_dec(ai->ioapic_id); kprint(" en 0x"); kprint_hex32(ai->ioapic_addr); kprint("\n");
        kprint("  reloj: ");
        if (ai->timer_lapic) {
            kprint("temporizador del LAPIC, "); kprint_dec(ai->ticks_per_ms); kprint(" cuentas/ms (bus del LAPIC ");
            kprint_dec(ai->ticks_per_ms * 16u / 1000u); kprint(" MHz)");
        } else kprint("PIT 1 kHz por el IOAPIC");
        kprint(" | comprobacion: "); kprint_dec(ai->verify_ticks); kprint(" ticks en 30 ms\n");
        const char *nm[3] = { "IRQ0  PIT     ", "IRQ1  teclado ", "IRQ12 trackpad" };
        for (int i = 0; i < 3; i++) {
            kprint("  "); kprint(nm[i]); kprint(" -> GSI "); kprint_dec(ai->gsi[i]);
            kprint(ai->level[i] ? " nivel" : " flanco"); kprint(ai->low[i] ? "/baja" : "/alta");
            if (ai->io_used[i]) { uint64_t e = apic_io_redir(ai->io_index[i]); kprint(" | IOAPIC: vector "); kprint_dec((uint32_t)(e & 0xFF)); kprint((e >> 16) & 1 ? " ENMASCARADA" : " activa"); }
            else kprint(" | no se usa");
            kprint("\n");
        }
    }
    kprint("  atendidas: reloj "); kprint_dec((uint32_t)idt_irq_count(32)); kprint(", teclado "); kprint_dec((uint32_t)idt_irq_count(33));
    kprint(", trackpad "); kprint_dec((uint32_t)idt_irq_count(44)); kprint(", espurias LAPIC "); kprint_dec((uint32_t)idt_irq_count(255));
    kprint("\n  controlador USB: "); kprint_dec(xhci_avisos()); kprint(" avisos, "); kprint(irq_espera_texto(xhci_avisa_estado()));      /* SOMA_1640_USB_AVISA */
    {   int nvme_avisa_estado(void); uint32_t nvme_avisos(void); int ahci_avisa_estado(void); uint32_t ahci_avisos(void);               /* SOMA_1641_DISCO_AVISA */
        if (nvme_avisa_estado() >= 0) { kprint("\n  disco NVMe: "); kprint_dec(nvme_avisos()); kprint(" avisos, "); kprint(irq_espera_texto(nvme_avisa_estado())); }
        if (ahci_avisa_estado() >= 0) { kprint("\n  disco SATA: "); kprint_dec(ahci_avisos()); kprint(" avisos, "); kprint(irq_espera_texto(ahci_avisa_estado())); } }
    kprint(", EOI LAPIC "); kprint_dec(apic_eoi_count()); kprint("\n  uptime "); kprint_dec((uint32_t)(timer_get_uptime_ms() / 1000)); kprint(" s\n");
    if (ai->active) {
        uint64_t tk = 0, ts = 0; apic_clock_drift(&tk, &ts);
        kprint("  precision: el reloj conto "); kprint_dec((uint32_t)tk); kprint(" ms; el TSC mide "); kprint_dec((uint32_t)ts); kprint(" ms");
        if (ts > 1000) {
            int64_t dpm = ((int64_t)tk - (int64_t)ts) * 1000 / (int64_t)ts;    /* por mil */
            kprint(" (deriva "); if (dpm < 0) { kprint("-"); dpm = -dpm; } kprint_dec((uint32_t)dpm); kprint(" por mil)");
        }
        kprint("\n");
    }
    if (out_buf && max_out) out_buf[0] = 0;
    return 1;
}
#endif
#ifdef __x86_64__
#include "caja.h"     /* SOMA_1632_CAJA_NEGRA */
#endif
/* SOMA_156_T480S: "dmesg [N | texto]": registro del nucleo desde el arranque (ultimas N lineas, o las que contienen texto) */
static int dmesg_has(const char *l, uint32_t n, const char *w)
{
    for (uint32_t i = 0; i < n; i++) { uint32_t k = 0; while (w[k] && i + k < n && l[i + k] == w[k]) k++; if (!w[k]) return 1; }
    return 0;
}
static int cmd_dmesg(const char *args, char *out_buf, uint32_t max_out)
{
    while (args && *args == ' ') args++;
    uint32_t want = 60; const char *filt = 0;
    if (args && *args >= '0' && *args <= '9') { want = 0; while (*args >= '0' && *args <= '9') want = want * 10 + (uint32_t)(*args++ - '0'); if (want > 3000) want = 3000; }
    else if (args && *args) { filt = args; want = 300; }
    if (!want) want = 1;
    char *snap = (char *)kmalloc(256u * 1024u + 1);
    if (!snap) { kprint("dmesg: sin memoria\n"); return 1; }
    uint32_t n = 0;
#ifdef __x86_64__
    if (filt && dmesg_has("anterior", 8, filt) && dmesg_has(filt, 8, "anterior") && !filt[8]) {                /* SOMA_1632_CAJA_NEGRA: el del arranque anterior, si se reinicio en caliente */
        filt = 0; want = 3000; n = caja_anterior_lee(snap, 256u * 1024u + 1);
        kprint("El arranque anterior "); kprint(caja_anterior_como()); kprint("\n");
    } else
#endif
    n = klog_snapshot(snap, 256u * 1024u + 1);
    /* 1) cuantas lineas cumplen (todas, o las que contienen el texto) */
    uint32_t total = 0;
    for (uint32_t i = 0; i < n;) {
        uint32_t j = i; while (j < n && snap[j] != '\n') j++;
        if (!filt || dmesg_has(snap + i, j - i, filt)) total++;
        i = j + 1;
    }
    /* 2) se imprimen solo las `want` ultimas */
    uint32_t skip = total > want ? total - want : 0, idx = 0, shown = 0;
    klog_pause(1);                                             /* lo que imprime dmesg no se vuelve a registrar */
    for (uint32_t i = 0; i < n;) {
        uint32_t j = i; while (j < n && snap[j] != '\n') j++;
        if (!filt || dmesg_has(snap + i, j - i, filt)) {
            if (idx++ >= skip) {                                 /* SOMA_156C: sin codigos de control (un "clear" registrado borraba la pantalla) */
                char ln[256]; uint32_t w = 0;
                for (uint32_t r = i; r < j && w < sizeof ln - 1; r++) {
                    char ch = snap[r];
                    if (ch == 27) { if (r + 1 < j && snap[r + 1] == '[') { r += 2; while (r < j && !((snap[r] >= 'A' && snap[r] <= 'Z') || (snap[r] >= 'a' && snap[r] <= 'z'))) r++; } continue; }
                    if ((unsigned char)ch < 32 && ch != '\t') continue;
                    ln[w++] = ch;
                }
                ln[w] = 0; kprint(ln); kprint("\n"); shown++;
            }
        }
        i = j + 1;
    }
    kprint("[dmesg: "); kprint_dec(shown); kprint(" de "); kprint_dec(total); kprint(filt ? " lineas con ese texto" : " lineas");
    kprint(" | "); kprint_dec((uint32_t)(klog_written() / 1024)); kprint(" KiB registrados. Uso: dmesg [N | texto | anterior]]\n");
    klog_pause(0);
    kfree(snap);
    if (out_buf && max_out) out_buf[0] = 0;
    return 1;
}
/* PARCHE 085: "navegador [url]" */
static int soma_empieza(const char *s, const char *p) { while (*p) if (*s++ != *p++) return 0; return 1; }   /* SOMA_856_YOUTUBE_ARRANCA */
#if defined(__x86_64__)
#include "web_r3.h"                                                   /* SOMA_1297 */
#endif
static int cmd_navegador(const char *args, char *out_buf, uint32_t max_out)
{
    if (agent_net_denied("navegador", args, out_buf, max_out)) return 1;   /* SOMA_193 */
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (args && soma_empieza(args, "diagnostico")) {               /* SOMA_959_DIAGNOSTICO: "navegador diagnostico [web ...]" */
        int browser_diagnostico(const char *webs); const char *q = args + 11; while (*q == ' ') q++;
        int r = browser_diagnostico(q);
        soma_str_put(out_buf, max_out, &p, r > 0 ? (*q ? "Abriendo esas webs; el informe quedar\303\241 en Descargas (diagnostico_web.txt)."
            : "Abriendo 16 webs conocidas (unos 8 minutos); el informe quedar\303\241 en Descargas (diagnostico_web.txt).") : r == 0 ? "Ya hay un diagn\303\263stico en marcha." : "No se pudo empezar (sin hilos libres).");
        return 1;
    }
    if (args && soma_empieza(args, "banco") && (args[5] == 0 || args[5] == ' ')) {   /* SOMA_1330_BANCO: "navegador banco [1-6] [lista]" | "navegador banco para" */
        int browser_banco(const char *args); int r = browser_banco(args + 5);
        soma_str_put(out_buf, max_out, &p, r == 1 ? "En marcha: SOMA hace los encargos uno detr\303\241s de otro en el navegador (sin tocarlo). El informe se va guardando en Descargas (banco_navegador.txt)." : r == 2 ? "Parando." : r == 0 ? "El navegador ya est\303\241 con un encargo (o no hay banco que parar)." : "No se pudo empezar (sin hilos libres).");
        return 1;
    }
    if (args && soma_empieza(args, "haz") && (args[3] == 0 || args[3] == ' ')) {   /* SOMA_1025_MODOS: "navegador haz <encargo>" | "navegador haz para" */
        int browser_haz(const char *encargo); const char *q = args + 3; while (*q == ' ') q++;
        if (!*q) { soma_str_put(out_buf, max_out, &p, "Uso: navegador haz <lo que quieras hacer> (empieza de cero; con \"sigue\" o \"en esta pagina\", con lo que hay abierto) | navegador haz de cero | navegador haz para"); return 1; }
        if (!str_eq(q, "para")) gui_open_web();
        int r = browser_haz(q);
        soma_str_put(out_buf, max_out, &p, r == 1 ? "En marcha: lo ver\303\241s en el navegador. Los permisos se dan all\303\255." : r == 2 ? "Parando." : r == 3 ? "Hecho: el navegador empieza de cero. Lo que hab\303\255a abierto sigue en sus pesta\303\261as." : "SOMA ya est\303\241 ocupado en el navegador (o no hay nada que parar).");
        return 1;
    }
#if defined(__x86_64__)
    int es_medidas = 0; { const char *w = "medidas"; int i = 0; while (args && w[i] && args[i] == w[i]) i++; es_medidas = args && !w[i] && (args[i] == 0 || args[i] == ' '); }
    if (args && args[0] == 'r' && args[1] == 'a' && args[2] == 'p' && args[3] == 'i' && args[4] == 'd' && args[5] == 'o') {   /* SOMA_523: "navegador rapido on|off" */
        extern int web_r3_rapido; const char *q = args + 6; while (*q == ' ') q++;
        if (q[0] == 'o' && q[1] == 'f') web_r3_rapido = 0; else if (q[0] == 'o' && q[1] == 'n') web_r3_rapido = 1;
        kprint(web_r3_rapido ? "navegador: la pagina se desplaza aunque el motor este ocupado\n" : "navegador: la pagina solo se desplaza cuando el motor acaba lo que hace (como antes)\n");
        soma_str_put(out_buf, max_out, &p, "Hecho.");
        return 1;
    }
    if (args && args[0] == 'z' && args[1] == 'o' && args[2] == 'o' && args[3] == 'm') {   /* SOMA_532_ZOOM: "navegador zoom +|-|0" */
        void browser_zoom(int dir); int browser_zoom_actual(void);
        const char *q = args + 4; while (*q == ' ') q++;
        browser_zoom(*q == '+' ? 1 : *q == '-' ? -1 : 0);
        kprint("navegador: zoom "); kprint_dec((uint32_t)browser_zoom_actual()); kprint(" %\n");
        soma_str_put(out_buf, max_out, &p, "Hecho.");
        return 1;
    }
    if (args && args[0] == 'h' && args[1] == 'i' && args[2] == 'l' && args[3] == 'o' && args[4] == 's') {   /* SOMA_841_HILOS: "navegador hilos" (prueba) */
        int browser_hilos_prueba(char *o, uint32_t cap); char r[200];
        browser_hilos_prueba(r, sizeof r);
        kprint("navegador hilos: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'w' && args[1] == 'o' && args[2] == 'r' && args[3] == 'k' && args[4] == 'e' && args[5] == 'r') {   /* SOMA_840_WEB_WORKERS: "navegador worker" (prueba) */
        int browser_worker_prueba(char *o, uint32_t cap); char r[200];
        browser_worker_prueba(r, sizeof r);
        kprint("navegador worker: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && (soma_empieza(args, "js arbol") || soma_empieza(args, "js instrucciones"))) {      /* SOMA_1326_MEMORIA_JS: para saber si un fallo es de las instrucciones, sin reiniciar */
        static char mt[600]; int browser_medidas(int modo, char *o, uint32_t cap);
        if (browser_medidas(args[3] == 'a' ? 1 : 2, mt, sizeof mt) <= 0) soma_str_put(out_buf, max_out, &p, "El navegador no est\303\241 abierto."); else soma_str_put(out_buf, max_out, &p, mt);
        return 1;
    }
    if (args && soma_empieza(args, "fluidez")) {                    /* SOMA_1297_RITMO: "navegador fluidez": empieza a medir; la segunda vez, el informe */
        void web_r3_rueda_stats(uint32_t *max, uint32_t *n, uint32_t *lentas, uint32_t *media, int reset);
        struct w3_fluidez f; web_r3_fluidez(&f, 1); uint32_t mx = 0, n = 0, le = 0, me = 0; web_r3_rueda_stats(&mx, &n, &le, &me, 1);
        static char mt[1200]; int browser_medidas(int modo, char *o, uint32_t cap); const int hay = browser_medidas(0, mt, sizeof mt);      /* SOMA_1326: lo que cuenta el motor; tambien empieza de nuevo */
        if (!f.t0 || f.ms > 600000u) { soma_str_put(out_buf, max_out, &p, "Midiendo el navegador. \303\232salo con normalidad (mueve el rat\303\263n, pulsa, escribe, desplaza) y vuelve a escribir navegador fluidez."); return 1; }
        static char o[2000]; uint32_t k = 0; static const char *const Q[2] = { "\n  mover el rat\303\263n: ", "\n  clics y teclas: " };
        #define FL_T(t) soma_str_put(o, sizeof o, &k, t)
        #define FL_N(v) do { char d_[12]; int i_ = 11; uint32_t v_ = (v); d_[i_] = 0; do d_[--i_] = (char)('0' + v_ % 10); while (v_ /= 10); FL_T(&d_[i_]); } while (0)
        FL_T("Fluidez del navegador: "); FL_N(f.ms / 1000); FL_T(" s"); FL_T("\n  fotogramas: "); FL_N(f.cuadros); FL_T(" ("); FL_N(f.ms ? (uint32_t)((uint64_t)f.cuadros * 1000u / f.ms) : 0); FL_T(" por segundo); pintar cada uno: media "); FL_N(f.cuadros ? f.pinta / f.cuadros : 0); FL_T(" ms, el peor "); FL_N(f.pinta_peor); FL_T(" ms");
        for (int i = 0; i < 2; i++) { FL_T(Q[i]); FL_N(f.n[i]); FL_T(" veces; el motor tarda de media "); FL_N(f.n[i] ? f.suma[i] / f.n[i] : 0); FL_T(" ms, el peor "); FL_N(f.peor[i]); FL_T(" ms; de m\303\241s de 16 ms: "); FL_N(f.mas16[i]); FL_T("; de m\303\241s de 50: "); FL_N(f.mas50[i]); }
        FL_T("\n  desplazarse: sin pintar a tiempo "); FL_N(n); FL_T(" veces, la peor "); FL_N(mx); FL_T(" ms\n");
        if (hay > 0) FL_T(mt);
        #undef FL_T
        #undef FL_N
        soma_str_put(out_buf, max_out, &p, o); return 1;
    }
    if (args && args[0] == 'v' && args[1] == 'e' && args[2] == 'l' && args[3] == 'o' && args[4] == 'c') {   /* SOMA_845_F64_HW: "navegador velocidad" */
        int browser_velocidad_prueba(char *o, uint32_t cap); char r[300];
        browser_velocidad_prueba(r, sizeof r);
        kprint("navegador velocidad: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'm' && args[1] == 'e' && args[2] == 'm') {   /* SOMA_851_MEMORIA_GRANDE: "navegador memoria" */
        int browser_memoria_prueba(char *o, uint32_t cap); char r[200];
        browser_memoria_prueba(r, sizeof r);
        kprint("navegador memoria: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'w' && args[1] == 'a' && args[2] == 's' && args[3] == 'm') {   /* SOMA_833_WASM: "navegador wasm" (prueba) */
        int browser_wasm_prueba(char *o, uint32_t cap); char r[200];
        browser_wasm_prueba(r, sizeof r);
        kprint("navegador wasm: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'v' && args[1] == 'i' && args[2] == 'd' && args[3] == 'e' && args[4] == 'o' && args[5] == ' ') {   /* SOMA_832_VIDEO_EN_PAGINA: "navegador video <url>" (prueba) */
        int browser_vid_prueba(const char *url, char *o, uint32_t cap); char r[200];
        browser_vid_prueba(args + 6, r, sizeof r);
        kprint("navegador video: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'r' && args[2] == 'i' && args[3] == 'v') {   /* SOMA_831_PRIVADO: "navegador privado" (prueba) */
        int browser_priv_prueba(char *o, uint32_t cap); char r[200];
        browser_priv_prueba(r, sizeof r);
        kprint("navegador privado: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'b' && args[1] == 'u' && args[2] == 's') {   /* SOMA_830_BUSCAR: "navegador buscar" (prueba) */
        int browser_bus_prueba(char *o, uint32_t cap); char r[200];
        browser_bus_prueba(r, sizeof r);
        kprint("navegador buscar: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'l' && args[1] == 'e' && args[2] == 'c') {   /* SOMA_829_LECTURA: "navegador lectura" (prueba) */
        int browser_lec_prueba(char *o, uint32_t cap); char r[200];
        browser_lec_prueba(r, sizeof r);
        kprint("navegador lectura: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && soma_empieza(args, "turnos")) {                   /* SOMA_1333_DESGASTE: "navegador turnos" (prueba): parar y lanzar el proceso mientras otro hilo pregunta por el */
#if defined(__x86_64__)
        int web_r3_prueba_turnos(void); const int r = web_r3_prueba_turnos(); const char *t = r == 12 ? "navegador turnos: bien, 12 de 12" : r == -1 ? "navegador turnos: cierra antes el navegador" : "navegador turnos: MAL";
#else
        const char *t = "navegador turnos: solo en x86_64";
#endif
        kprint(t); kprint("\n"); soma_str_put(out_buf, max_out, &p, t); return 1;
    }
    if (args && soma_empieza(args, "modos")) {                    /* SOMA_1025_MODOS: "navegador modos" (prueba) */
        int browser_modos_prueba(char *o, uint32_t cap); char r[200];
        browser_modos_prueba(r, sizeof r);
        kprint("navegador modos: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'i' && args[1] == 'a' && (args[2] == 0 || args[2] == ' ')) {   /* SOMA_828_IA: "navegador ia" (prueba) */
        int browser_ia_prueba(char *o, uint32_t cap); char r[200];
        browser_ia_prueba(r, sizeof r);
        kprint("navegador ia: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && soma_empieza(args, "consola vuelca")) {   /* SOMA_856_YOUTUBE_ARRANCA: la consola de la pagina, a la serie */
        int browser_con_vuelca(const char *js, char *o, uint32_t cap); char r[80];
        browser_con_vuelca(0, r, sizeof r); soma_str_put(out_buf, max_out, &p, r); return 1;
    }
    if (args && soma_empieza(args, "consola ejecuta ")) {   /* SOMA_856_YOUTUBE_ARRANCA: ejecutar en la pagina y volcar */
        int browser_con_vuelca(const char *js, char *o, uint32_t cap); char r[80];
        browser_con_vuelca(args + 16, r, sizeof r); soma_str_put(out_buf, max_out, &p, r); return 1;
    }
    if (args && args[0] == 'c' && args[1] == 'o' && args[2] == 'n') {   /* SOMA_827_CONSOLA: "navegador consola" (prueba) */
        int browser_con_prueba(char *o, uint32_t cap); char r[200];
        browser_con_prueba(r, sizeof r);
        kprint("navegador consola: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'd' && args[2] == 'f') {   /* SOMA_826_PDF: "navegador pdf" (prueba) */
        int browser_pdf_prueba(char *o, uint32_t cap); char r[200];
        browser_pdf_prueba(r, sizeof r);
        kprint("navegador pdf: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'd' && args[1] == 'e' && args[2] == 's') {   /* SOMA_825_DESCARGAS: "navegador descargas <url>" (prueba) */
        int browser_dl_prueba(const char *url, char *o, uint32_t cap); char r[200]; const char *u = args + 10; while (*u == ' ') u++;
        browser_dl_prueba(u, r, sizeof r);
        kprint("navegador descargas: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'c' && args[1] == 'l' && args[2] == 'a') {   /* SOMA_824_CLAVES: "navegador claves <url>" (prueba) */
        int browser_claves_prueba(const char *url, char *o, uint32_t cap); char r[200]; const char *u = args + 6; while (*u == ' ') u++;
        browser_claves_prueba(u, r, sizeof r);
        kprint("navegador claves: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 's' && args[1] == 'u' && args[2] == 'b') {   /* SOMA_823_SUBIR: "navegador subir [url]" (prueba) */
        int browser_subir_prueba(const char *url, char *o, uint32_t cap); char r[200]; const char *u = args + 5; while (*u == ' ') u++;
        browser_subir_prueba(u, r, sizeof r);
        kprint("navegador subir: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'p' && args[1] == 'e' && args[2] == 's') {   /* SOMA_822_PESTANAS: "navegador pestanas" (prueba) */
        int browser_pest_prueba(char *o, uint32_t cap); char r[200];
        browser_pest_prueba(r, sizeof r);
        kprint("navegador pestanas: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'm' && args[1] == 'a' && args[2] == 'r') {   /* SOMA_821_MARCADORES: "navegador marcadores" (prueba) */
        int browser_marc_prueba(char *o, uint32_t cap); char r[200];
        browser_marc_prueba(r, sizeof r);
        kprint("navegador marcadores: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'h' && args[1] == 'i' && args[2] == 's') {   /* SOMA_820_HISTORIAL: "navegador historial" (prueba) */
        int browser_hist_prueba(char *o, uint32_t cap); char r[200];
        browser_hist_prueba(r, sizeof r);
        kprint("navegador historial: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 'c' && args[1] == 'a' && args[2] == 'm') {   /* SOMA_819_CAMPOS: "navegador campos" (prueba) */
        int browser_campos_prueba(char *o, uint32_t cap); char r[200];
        browser_campos_prueba(r, sizeof r);
        kprint("navegador campos: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (args && args[0] == 's' && args[1] == 'e' && args[2] == 'l') {   /* SOMA_818_SELECCION: "navegador seleccion" (prueba) */
        int browser_sel_prueba(char *o, uint32_t cap); char r[160];
        browser_sel_prueba(r, sizeof r);
        kprint("navegador seleccion: "); kprint(r); kprint("\n");
        soma_str_put(out_buf, max_out, &p, r);
        return 1;
    }
    if (es_medidas) {   /* SOMA_523_NAVEGADOR: "navegador medidas" */
        void web_r3_rueda_stats(uint32_t *max, uint32_t *n, uint32_t *lentas, uint32_t *media, int reset);
        uint32_t mx = 0, n = 0, le = 0, me = 0; web_r3_rueda_stats(&mx, &n, &le, &me, 1);
        kprint("navegador: tras desplazar, la vista tardo en pintarse "); kprint_dec(n); kprint(" veces; media "); kprint_dec(me);
        kprint(" ms, la peor "); kprint_dec(mx); kprint(" ms, de 250 ms o mas: "); kprint_dec(le); kprint("\n");
        soma_str_put(out_buf, max_out, &p, "Medidas del navegador en la consola.");
        return 1;
    }
#endif
    if (args && *args) gui_open_browser(args); else gui_open_web();
    soma_str_put(out_buf, max_out, &p, "Navegador abierto.");
    return 1;
}

/* PARCHE 085: "ajustes" - transparencia de las ventanas y fuente de la interfaz */
static int cmd_ajustes(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'v' && args[1] == 'o' && args[2] == 'z') { void settings_goto_voz(void); settings_goto_voz(); }   /* SOMA_246: "ajustes voz" */
    if (args && args[0] == 's' && args[1] == 'o' && args[2] == 'n') { void settings_goto_sonido(void); settings_goto_sonido(); }   /* SOMA_250: "ajustes sonido" */
    if (args && args[0] == 'l' && args[1] == 'c' && args[2] == 'm') { void settings_goto_lcm(void); settings_goto_lcm(); }     /* SOMA_257_LCM: "ajustes lcm" */
    if (args && args[0] == 'f' && args[1] == 'u') { void settings_goto_fuentes(void); settings_goto_fuentes(); }   /* SOMA_517_FUENTES: "ajustes fuentes" */
    if (args && args[0] == 'b' && args[1] == 'l') { void settings_goto_bluetooth(void); settings_goto_bluetooth(); }   /* SOMA_597: "ajustes bluetooth" */
    if (args && args[0] == 'a' && args[1] == 'c') { void settings_goto_accesibilidad(void); settings_goto_accesibilidad(); }   /* SOMA_601: "ajustes accesibilidad" */
    if (args && args[0] == 'p' && args[1] == 'r') { void settings_goto_privacidad(void); settings_goto_privacidad(); }   /* SOMA_604: "ajustes privacidad" */
    if (args && (args[0] == 'h' || args[0] == 'f') && (args[1] == 'o' || args[1] == 'e')) { void settings_goto_hora(void); settings_goto_hora(); }   /* SOMA_332_HORA: "ajustes hora" / "ajustes fecha" */
    gui_open_settings();
    soma_str_put(out_buf, max_out, &p, "Ajustes abiertos.");
    return 1;
}

/* PARCHE 084: "latex [archivo.tex]" - abre el maquetador (documento LaTeX) */
static int cmd_latex(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    uint32_t p = 0;
    if (*args) gui_open_layout_file(args); else gui_open_layout();   /* SOMA_457_MAQUETA: en el Procesador de textos */
    soma_str_put(out_buf, max_out, &p, "Procesador de textos abierto (maquetaci\303\263n).");
    return 1;
}

static int cmd_paint(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    uint32_t p = 0;
    kprint("Iniciando SOMA Paint...\n");
    gui_open_paint(args);
    soma_str_put(out_buf, max_out, &p, "SOMA Paint abierto.");
    return 1;
}

/* SOMA_PARCHE_024_TERM: terminal [debug] -> abre la ventana del terminal de la GUI */
static int cmd_terminal(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    int dbg = (args[0] == 'd' && args[1] == 'e' && args[2] == 'b');
    kprint("Iniciando Terminal SOMA...\n");
    gui_open_terminal(dbg);
    uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Terminal cerrado.");
    return 1;
}

/* SOMA_250_YOUTUBE: youtube [texto] | servidor <ip[:puerto]>|auto | clave <texto>|- | calidad 240|360|480 | fps N | estado */
static int cmd_youtube(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (out_buf && max_out) out_buf[0] = 0;
    { extern int gui_agent_busy(void); youtube_hablar(gui_agent_busy()); }   /* SOMA_286_YOUTUBE: desde el orbe, resultados y respuestas en voz alta */
    int r = youtube_command(args, out_buf, max_out);
    if (r == 3) { gui_open_youtube(""); return 1; }               /* SOMA_286_YOUTUBE: ver, pausa, resumen, pregunta...: la ventana delante */
    if (r == 1) return 1;
    if (r == 2) args = "";                                       /* SOMA_252: "youtube mp4 <direccion>": abrir la ventana sin buscar */
    gui_open_youtube(args);
    uint32_t p = 0; soma_str_put(out_buf, max_out, &p, r == 2 ? "YouTube abierto: reproduciendo." : *args ? "YouTube abierto: buscando." : "YouTube abierto.");
    return 1;
}

/* SOMA_PARCHE_023_MEDIA: media gui [ruta] | list | play ruta | pause | stop | seek seg | status */
static int cmd_media(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (args[0] == 'g' && args[1] == 'u' && args[2] == 'i' && (args[3] == ' ' || args[3] == 0)) {
        args += 3; while (*args == ' ') args++;
        kprint("Iniciando SOMA Media...\n");
        gui_open_media(args);
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "SOMA Media cerrado.");
        return 1;
    }
    if (media_command(args, out_buf, max_out)) return 1;
    uint32_t p = 0;
    soma_str_put(out_buf, max_out, &p, "uso: media gui [ruta] | list | play <ruta> | pause | stop | seek <segundos> | status\n(rutas del almacen BIGFS: .avi con video MJPG + audio PCM, o .wav)");
    kprint(out_buf); kprint("\n");
    return 1;
}

static int cmd_memview(const char *args, char *out_buf, uint32_t max_out)
{
    (void)args;
    uint32_t p = 0;
    kprint("Iniciando Visor de Memoria Multi-Agente...\n");
    gui_open_memview();
    soma_str_put(out_buf, max_out, &p, "Visor de memoria multi-agente abierto.");
    return 1;
}

static int cmd_view(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    if (!*args) {
        kprint("Uso: view <archivo.bmp|ppm>\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "Uso: view <archivo.bmp>");
        return 1;
    }

    static uint8_t v_buf[24576];
    int r = vfs_read(args, (char *)v_buf, sizeof(v_buf) - 1);
    if (r <= 0) {
        kprint("view: archivo no encontrado: '"); kprint(args); kprint("'\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "view: archivo no encontrado");
        return 1;
    }

    struct image img;
    if (image_decode(v_buf, (size_t)r, &img) == 0) {
        kprint("\n[IMAGEN]: "); kprint(args);
        kprint(" | Formato: "); kprint(img.format == IMAGE_FMT_BMP ? "BMP TrueColor" : "PPM");
        kprint(" | Dimensiones: "); kprint_dec(img.width); kprint("x"); kprint_dec(img.height);
        kprint(" px | Pixeles: "); kprint_dec(img.width * img.height); kprint("\n");

        if (fb_is_active()) {
            image_render(&img, 100, 100, (int32_t)img.width, (int32_t)img.height);
            fb_present();
            kprint("[view]: Renderizada en pantalla grafica activa.\n");
        } else {
            kprint("[view]: Para verla en pantalla completa, abre el navegador con 'vsoma'.\n");
        }

        uint32_t p = 0;
        soma_str_put(out_buf, max_out, &p, "Imagen valida: ");
        soma_str_put_dec(out_buf, max_out, &p, img.width); soma_str_put(out_buf, max_out, &p, "x");
        soma_str_put_dec(out_buf, max_out, &p, img.height);
        image_free(&img);
    } else {
        kprint("view: formato de imagen no reconocido o archivo corrupto.\n");
        uint32_t p = 0; soma_str_put(out_buf, max_out, &p, "view: formato no soportado");
    }
    return 1;
}

static int cmd_font(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    uint32_t pos = 0;

    /* SOMA_VECTOR_FONTS_PATCH: 'font size <40-300>' y 'font contrast <0-100>' */
    if (args[0] == 's' && args[1] == 'i' && args[2] == 'z' && args[3] == 'e' &&
        (args[4] == ' ' || args[4] == '\0')) {
        const char *q = args + 4;
        while (*q == ' ') q++;
        if (*q >= '0' && *q <= '9') {
            int v = 0;
            while (*q >= '0' && *q <= '9' && v < 100000) { v = v * 10 + (*q - '0'); q++; }
            font_vector_set_size(v);
        }
        kprint("\n\033[1;32m[FONT]: tamano vectorial = ");
        kprint_dec((uint32_t)font_vector_get_size());
        kprint("%\033[0m\n\n");
        soma_str_put(out_buf, max_out, &pos, "Tamano vectorial: ");
        soma_str_put_dec(out_buf, max_out, &pos, font_vector_get_size());
        soma_str_put(out_buf, max_out, &pos, "%");
        if (fb_is_active()) fb_present_full();
        return 1;
    }
    if (args[0] == 'c' && args[1] == 'o' && args[2] == 'n' && args[3] == 't' &&
        args[4] == 'r' && args[5] == 'a' && args[6] == 's' && args[7] == 't' &&
        (args[8] == ' ' || args[8] == '\0')) {
        const char *q = args + 8;
        while (*q == ' ') q++;
        if (*q >= '0' && *q <= '9') {
            int v = 0;
            while (*q >= '0' && *q <= '9' && v < 100000) { v = v * 10 + (*q - '0'); q++; }
            font_vector_set_contrast(v);
        }
        kprint("\n\033[1;32m[FONT]: contraste vectorial = ");
        kprint_dec((uint32_t)font_vector_get_contrast());
        kprint("\033[0m\n\n");
        soma_str_put(out_buf, max_out, &pos, "Contraste vectorial: ");
        soma_str_put_dec(out_buf, max_out, &pos, font_vector_get_contrast());
        if (fb_is_active()) fb_present_full();
        return 1;
    }


    if (*args == '\0') {
        kprint("\nFUENTES TIPOGRAFICAS DISPONIBLES EN SOMA:\n");
        kprint("------------------------------------------\n");
        soma_str_put(out_buf, max_out, &pos, "Fuentes disponibles:\n");
        int cur = font_get_current();
        for (int order = 0; order < font_get_count(); ++order) {
            int i = font_get_sorted_id(order);
            if (i < 0) continue;
            kprint("  ["); kprint_dec((uint32_t)i); kprint("] ");
            kprint(font_get_name(i));
            kprint(" - ");
            kprint(font_get_desc(i));
            if (i == cur) kprint("  \033[1;32m<-- ACTIVA\033[0m");
            kprint("\n");

            soma_str_put(out_buf, max_out, &pos, "  [");
            soma_str_put_dec(out_buf, max_out, &pos, i);
            soma_str_put(out_buf, max_out, &pos, "] ");
            soma_str_put(out_buf, max_out, &pos, font_get_name(i));
            soma_str_put(out_buf, max_out, &pos, " - ");
            soma_str_put(out_buf, max_out, &pos, font_get_desc(i));
            if (i == cur) soma_str_put(out_buf, max_out, &pos, " (ACTIVA)");
            soma_str_putc(out_buf, max_out, &pos, '\n');
        }
        kprint("------------------------------------------\n");
        kprint("Uso: font <nombre|id>  (ej. 'font modern' o 'font 0')\n\n");
        return 1;
    }

    int ok = 0;
    if (*args >= '0' && *args <= '9') {
        int fid = 0;
        const char *q = args;
        while (*q >= '0' && *q <= '9' && fid < 100000) { fid = fid * 10 + (*q - '0'); q++; }
        while (*q == ' ') q++;
        if (*q != '\0') fid = -1;
        ok = font_set(fid);
    } else {
        ok = font_set_by_name(args);
    }

    if (ok) {
        int cur = font_get_current();
        kprint("\n\033[1;32m[FONT]: Fuente del sistema cambiada a: '");
        kprint(font_get_name(cur));
        kprint("' (");
        kprint(font_get_desc(cur));
        kprint(")\033[0m\n\n");

        soma_str_put(out_buf, max_out, &pos, "Fuente cambiada a: ");
        soma_str_put(out_buf, max_out, &pos, font_get_name(cur));

        if (fb_is_active()) {
            fb_present_full();
        }
    } else {
        kprint("\n\033[1;31m[ERROR]: Fuente no reconocida '");
        kprint(args);
        kprint("'. Escribe 'font' para listar las disponibles.\033[0m\n\n");
        soma_str_put(out_buf, max_out, &pos, "Error: fuente no reconocida");
    }
    return 1;
}

static int cmd_cursor(const char *args, char *out_buf, uint32_t max_out)
{
    while (*args == ' ') args++;
    uint32_t pos = 0;

    if (*args == '\0') {
        kprint("\nPUNTEROS DE RATON DISPONIBLES EN SOMA:\n");
        kprint("---------------------------------------\n");
        soma_str_put(out_buf, max_out, &pos, "Punteros disponibles:\n");
        int cur = mouse_get_current_cursor();
        for (int i = 0; i < mouse_get_cursor_count(); ++i) {
            kprint("  ["); kprint_dec((uint32_t)i); kprint("] ");
            kprint(mouse_get_cursor_name(i));
            kprint(" - ");
            kprint(mouse_get_cursor_desc(i));
            if (i == cur) kprint("  \033[1;32m<-- ACTIVO\033[0m");
            kprint("\n");

            soma_str_put(out_buf, max_out, &pos, "  [");
            soma_str_put_dec(out_buf, max_out, &pos, i);
            soma_str_put(out_buf, max_out, &pos, "] ");
            soma_str_put(out_buf, max_out, &pos, mouse_get_cursor_name(i));
            soma_str_put(out_buf, max_out, &pos, " - ");
            soma_str_put(out_buf, max_out, &pos, mouse_get_cursor_desc(i));
            if (i == cur) soma_str_put(out_buf, max_out, &pos, " (ACTIVO)");
            soma_str_putc(out_buf, max_out, &pos, '\n');
        }
        kprint("---------------------------------------\n");
        kprint("Uso: cursor <nombre|id>  (ej. 'cursor crosshair' o 'cursor 2')\n\n");
        return 1;
    }

    int ok = 0;
    if (*args >= '0' && *args <= '9' && *(args + 1) == '\0') {
        ok = mouse_set_cursor(*args - '0');
    } else {
        ok = mouse_set_cursor_by_name(args);
    }

    if (ok) {
        int cur = mouse_get_current_cursor();
        kprint("\n\033[1;32m[CURSOR]: Puntero cambiado a: '");
        kprint(mouse_get_cursor_name(cur));
        kprint("' (");
        kprint(mouse_get_cursor_desc(cur));
        kprint(")\033[0m\n\n");

        soma_str_put(out_buf, max_out, &pos, "Puntero cambiado a: ");
        soma_str_put(out_buf, max_out, &pos, mouse_get_cursor_name(cur));

        if (fb_is_active()) {
            fb_present_full();
        }
    } else {
        kprint("\n\033[1;31m[ERROR]: Puntero no reconocido '");
        kprint(args);
        kprint("'. Escribe 'cursor' para ver la lista.\033[0m\n\n");
        soma_str_put(out_buf, max_out, &pos, "Error: puntero no reconocido");
    }
    return 1;
}

/* SOMA_257_LCM: frases para la voz con datos que las ordenes 'bateria' y 'energia' solo escriben en pantalla. Las usa el LCM
 * (src/agent/lcm_soma.inc) cuando la peticion la decide el; la orden escrita en el terminal sigue igual. */
static uint32_t lcm_voz_vuelta;
static void lcm_voz_min(char *o, uint32_t cap, uint32_t *p, uint32_t min)
{
    uint32_t h = min / 60, m = min % 60;
    if (h) { if (h == 1) soma_str_put(o, cap, p, "una hora"); else { soma_str_put_dec(o, cap, p, h); soma_str_put(o, cap, p, " horas"); } }
    if (h && m) soma_str_put(o, cap, p, " y ");
    if (m || !h) { soma_str_put_dec(o, cap, p, m); soma_str_put(o, cap, p, m == 1 ? " minuto" : " minutos"); }
}
#ifdef __x86_64__   /* SOMA_299_CI */
int lcm_voz_bateria(char *o, uint32_t cap);
int lcm_voz_bateria(char *o, uint32_t cap)
{
    uint32_t p = 0; o[0] = 0; ++lcm_voz_vuelta;
    const struct acpi_sys_info *a = acpi_sys_info();
    if (!a->active) { soma_str_put(o, cap, &p, "No puedo leer la batería en este equipo."); return 1; }
    acpi_power_refresh_now();
    struct acpi_power_state ps; acpi_power_state(&ps);
    if (!a->nbat) { soma_str_put(o, cap, &p, ps.ac == 1 ? "Este equipo no tiene batería; está enchufado a la corriente." : "No encuentro ninguna batería."); return 1; }
    if (ps.percent == 0xFFFFFFFF) { soma_str_put(o, cap, &p, "No sé cuánta batería queda."); return 1; }
    uint32_t v = lcm_voz_vuelta % 3;
    if (ps.charging) {
        soma_str_put(o, cap, &p, v == 0 ? "Está cargando: va por el " : v == 1 ? "Cargando, ya tiene un " : "Se está cargando; ahora mismo está al ");
        soma_str_put_dec(o, cap, &p, ps.percent); soma_str_put(o, cap, &p, " por ciento");
        if (ps.minutes != 0xFFFFFFFF && ps.minutes) { soma_str_put(o, cap, &p, ". Estará llena en "); lcm_voz_min(o, cap, &p, ps.minutes); }
        soma_str_put(o, cap, &p, ".");
    } else if (ps.discharging) {
        if (ps.percent < 15) { soma_str_put(o, cap, &p, "Ojo, solo queda un "); soma_str_put_dec(o, cap, &p, ps.percent); soma_str_put(o, cap, &p, " por ciento. Conviene enchufarlo"); }
        else {
            soma_str_put(o, cap, &p, v == 0 ? "Te queda un " : v == 1 ? "Queda un " : "Tienes un ");
            soma_str_put_dec(o, cap, &p, ps.percent); soma_str_put(o, cap, &p, v == 2 ? " por ciento de batería" : " por ciento");
        }
        if (ps.minutes != 0xFFFFFFFF && ps.minutes) { soma_str_put(o, cap, &p, ps.percent < 15 ? "; aguanta " : ", unas "); lcm_voz_min(o, cap, &p, ps.minutes); }
        soma_str_put(o, cap, &p, ".");
    } else {
        soma_str_put(o, cap, &p, "La batería está al "); soma_str_put_dec(o, cap, &p, ps.percent); soma_str_put(o, cap, &p, " por ciento");
        soma_str_put(o, cap, &p, ps.ac == 1 ? " y el cargador está enchufado." : ".");
    }
    return 1;
}
int lcm_voz_energia(char *o, uint32_t cap);
int lcm_voz_energia(char *o, uint32_t cap)
{
    uint32_t p = 0; o[0] = 0; ++lcm_voz_vuelta;
    const struct cpupower_info *ci = cpupower_info();
    struct cpupower_sample sm;
    int hay = cpupower_measure(&sm, 300) == 0 && sm.pkg_temp > -1000;
    if (hay) {
        int t = sm.pkg_temp;
        soma_str_put(o, cap, &p, t >= 85 ? "Cuidado: el procesador está muy caliente, a " : (lcm_voz_vuelta & 1) ? "El procesador está a " : "Ahora mismo el procesador va a ");
        soma_str_put_dec(o, cap, &p, (uint32_t)t); soma_str_put(o, cap, &p, " grados");
        soma_str_put(o, cap, &p, t >= 85 ? "" : t >= 70 ? ", algo caliente" : t <= 50 ? ", fresquito" : "");
        soma_str_put(o, cap, &p, ", en modo "); soma_str_put(o, cap, &p, cpupower_profile_name(ci->profile)); soma_str_put(o, cap, &p, ".");
    } else {
        soma_str_put(o, cap, &p, "El procesador está en modo "); soma_str_put(o, cap, &p, cpupower_profile_name(ci->profile));
        soma_str_put(o, cap, &p, "; no puedo leer su temperatura.");
    }
    return 1;
}
#else   /* SOMA_299_CI: en aarch64 no hay ACPI ni cpupower */
int lcm_voz_bateria(char *o, uint32_t cap);
int lcm_voz_bateria(char *o, uint32_t cap) { uint32_t p = 0; o[0] = 0; soma_str_put(o, cap, &p, "No puedo leer la batería en este equipo."); return 1; }
int lcm_voz_energia(char *o, uint32_t cap);
int lcm_voz_energia(char *o, uint32_t cap) { uint32_t p = 0; o[0] = 0; ++lcm_voz_vuelta; soma_str_put(o, cap, &p, "No puedo leer el procesador en este equipo."); return 1; }
#endif
/* SOMA_257_LCM fin */
