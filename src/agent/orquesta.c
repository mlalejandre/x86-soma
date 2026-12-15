/* SOMA_646_ORQUESTA: hacer lo que se pide con un archivo o una carpeta de la persona, con sus palabras ("crea una carpeta Viajes en
 * Documentos", "renombra carta_banco.txt a carta_al_banco.txt", "copia la receta de la paella a Proyectos", "borra aviso.log de
 * Descargas", "comprime la carpeta Proyectos", "lee acta_reunion.txt", "resume el documento acta_reunion.txt", "busca el archivo que
 * habla de la paella"). El enrutador puro (agent_ruta.c: ar_accion_archivo) dice QUE y con que palabras; aqui se encuentra cada cosa en
 * Mi unidad (arch_lista.c: al_busca, al_resuelve) y se hace con las ordenes y funciones de siempre. Sin modelo, salvo para resumir,
 * traducir o explicar un archivo (una llamada con su contenido). Borrar va a la Papelera (se puede recuperar). */
#include "deshaz_core.h"                                 /* SOMA_653_DESHAZ */
#include <stdint.h>
#include "orquesta.h"
#include "agent_ruta.h"
#include "arch_lista.h"
#include "unidades.h"
#include "console.h"
#include "mem.h"
#include "fs.h"
#include "llm.h"
#include "shell.h"

void gui_fase(const char *fase);
void gui_aviso(const char *texto);

static uint32_t or_len(const char *s) { uint32_t n = 0; while (s && s[n]) n++; return n; }
static void or_put(char *o, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void or_cpy(char *d, uint32_t cap, const char *s) { uint32_t p = 0; if (cap) d[0] = 0; or_put(d, cap, &p, s); }
static const char *or_base(const char *r) { const char *b = r; for (const char *p = r; *p; p++) if (*p == '/') b = p + 1; return b; }
static void or_dir(const char *r, char *o, uint32_t cap)
{
    or_cpy(o, cap, r);
    uint32_t l = or_len(o); while (l && o[l - 1] != '/') l--;
    if (l > 1) l--;
    o[l] = 0;
    if (!o[0]) or_cpy(o, cap, "/");
}
static void or_une(char *o, uint32_t cap, const char *a, const char *b)
{
    uint32_t p = 0; if (cap) o[0] = 0;
    or_put(o, cap, &p, a);
    if (p && o[p - 1] != '/') or_put(o, cap, &p, "/");
    or_put(o, cap, &p, b);
}
static const char *or_ext(const char *n) { const char *e = 0; for (const char *p = n; *p; p++) if (*p == '.') e = p; return e && e != n ? e : 0; }

/* ¿se puede ensenar como texto? (UTF-8 o ASCII sin bytes de control raros) */
static int or_es_texto(const char *b, uint32_t n)
{
    uint32_t malos = 0;
    for (uint32_t i = 0; i < n; i++) { unsigned char c = (unsigned char)b[i]; if (c == 0) return 0; if (c < 9 || (c > 13 && c < 32)) malos++; }
    return malos * 50 <= n;
}

static int or_no_hallado(const char *que, const char *desc, int r, const char *otros, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    if (r == -2) {
        or_put(out, cap, &p, "Hay varios "); or_put(out, cap, &p, que); or_put(out, cap, &p, " que encajan con \""); or_put(out, cap, &p, desc);
        or_put(out, cap, &p, "\": "); or_put(out, cap, &p, otros); or_put(out, cap, &p, ". Dime cual (con su nombre o su ruta).");
    } else {
        or_put(out, cap, &p, "No encuentro "); or_put(out, cap, &p, que); or_put(out, cap, &p, " \""); or_put(out, cap, &p, desc);
        or_put(out, cap, &p, "\" en Mi unidad. Puedes ver lo que hay con: listar /usuario -r");
    }
    return 1;
}

/* SOMA_671_CONFIRMA: "elimina mi nota.txt": el enrutador quita "mi" (como "el"), pero el archivo puede llamarse "mi nota.txt" */
static int or_busca(struct al_trabajo *w, const char *dir, const char *que, int modo, char *src, uint32_t scap, char *otros, uint32_t ocap)
{
    int r = al_busca(arch_lee_carpeta, 0, w, dir, que, modo, src, scap, otros, ocap);
    if (r == -1) {
        static char con[260]; uint32_t p = 0; con[0] = 0; or_put(con, sizeof con, &p, "mi "); or_put(con, sizeof con, &p, que);
        if (al_busca(arch_lee_carpeta, 0, w, dir, con, modo, src, scap, otros, ocap) == 0) r = 0;
    }
    return r;
}
static int or_ejecuta(const char *orden, char *out, uint32_t cap)
{
    kprint("\n[ORQUESTA] -> "); kprint(orden); kprint("\n");
    gui_fase("lcm");
    int mu = console_muted; console_muted = 1;
    int r = dispatch_command(orden, out, cap);
    console_muted = mu;
    return r;
}

/* el contenido de un archivo de texto (como mucho `max` bytes); 0 si no es texto */
static char *or_lee(const char *ruta, uint32_t max, uint32_t *n, int *binario)
{
    *n = 0; *binario = 0;
    uint32_t t = 0; char *b = vfs_read_alloc(ruta, &t);
    if (!b) return 0;
    if (!or_es_texto(b, t < 4096 ? t : 4096)) { kfree(b); *binario = 1; return 0; }
    if (t > max) t = max;
    b[t] = 0; *n = t;
    return b;
}

static const char SYS_ARCHIVO[] =
    "Eres SOMA, el asistente del sistema operativo SOMA. Te paso el contenido de un archivo de la persona y lo que quiere hacer con el. "
    "Hazlo directamente, en el idioma de la persona, sin preambulos ni JSON. Usa solo lo que dice el archivo: si algo no esta, dilo.";

int md_app_jugador_agente(const char *frase, char *out, uint32_t max);   /* SOMA_726_JUGADOR: src/apps/md_jugador.inc */
int orquesta_archivo(const char *mision, char *out, uint32_t cap)
{
    /* SOMA_726_JUGADOR: "quiero jugar al Sonic de Mega Drive", "pon el ultimo juego", "guarda la partida": el jugador (Consolas), sin
     * modelo y al momento. Va lo primero porque "abre el juego Tetris" o "carga la partida" no son de archivos */
    if (md_app_jugador_agente(mision, out, cap)) { gui_fase("jugador"); return 1; }
    /* SOMA_813_MODELADO_3D: "disena una silla en 3D", "hazme un modelo 3D de una casa", "abre el modelado 3D": la IA escribe la escena,
     * se comprueba (nada atraviesa el suelo ni flota sin motivo), se guarda en Proyectos/Modelos 3D y se abre en Modelado 3D */
    {   extern int m3d_ia_quiere(const char *m), m3d_ia_orbe(const char *m, char *o, uint32_t c);
        if (m3d_ia_quiere(mision)) {
            kprint("\n\033[1;36m[MODELADO 3D] La IA dise\303\261a la escena y te la dejo abierta en Modelado 3D.\033[0m\n");
            gui_fase("escribir"); gui_aviso("La IA dise\303\261a la escena y te la dejo abierta en Modelado 3D.");
            (void)m3d_ia_orbe(mision, out, cap);
            return 1;
        }
    }
    struct ar_accion q;
    if (!ar_accion_archivo(mision, &q)) return 0;
    uint32_t p = 0; if (cap) out[0] = 0;
    if (q.op == AR_AA_BUSCA) {
        char ord[260]; uint32_t k = 0; or_put(ord, sizeof ord, &k, "buscar "); or_put(ord, sizeof ord, &k, q.a);
        (void)or_ejecuta(ord, out, cap);
        if (!out[0]) or_cpy(out, cap, "No he encontrado nada.");
        return 1;
    }
    struct al_trabajo w;
    if (arch_trabajo_pide(&w) != 0) { or_cpy(out, cap, "Sin memoria para buscar en Mi unidad."); return 1; }
    static char src[AL_RUTA], dst[AL_RUTA], dir[AL_RUTA], otros[400];
    int r;
    if (q.formato[0] == 's' && q.formato[1] == 'u' && (q.op == AR_AA_LEE || q.op == AR_AA_IA)   /* SOMA_678_DIARIO: si no hay ese archivo, */
        && or_busca(&w, "/usuario", q.a, 1, src, sizeof src, otros, sizeof otros) != 0) return 0;         /* el camino de siempre */
    switch (q.op) {
    case AR_AA_CARPETA: {
        if (q.b[0]) { if (al_resuelve(arch_lee_carpeta, 0, &w, "/usuario", q.b, dir, sizeof dir) != 0) { or_no_hallado("la carpeta", q.b, -1, "", out, cap); break; } }
        else or_cpy(dir, sizeof dir, "/usuario");
        or_une(dst, sizeof dst, dir, q.a);
        uint64_t t = 0; int es = 0;
        if (unid_tam(dst, &t, &es) == 0) { or_put(out, cap, &p, es ? "Ya existe la carpeta " : "Ya hay un archivo que se llama asi: "); or_put(out, cap, &p, dst); break; }
        r = unid_mkdir(dst, 0);
        kprint("\n[ORQUESTA] mkdir "); kprint(dst); kprint("\n");
        or_put(out, cap, &p, r == 0 ? "He creado la carpeta " : "No he podido crear la carpeta ");
        or_put(out, cap, &p, dst); or_put(out, cap, &p, r == 0 ? "." : " (la unidad no lo ha permitido).");
        break; }
    case AR_AA_RENOMBRA: case AR_AA_MUEVE: case AR_AA_COPIA: {
        r = or_busca(&w, "/usuario", q.a, q.op == AR_AA_COPIA ? 1 : 0, src, sizeof src, otros, sizeof otros);
        if (r != 0) { or_no_hallado("el archivo", q.a, r, otros, out, cap); break; }
        if (q.op == AR_AA_RENOMBRA) {
            char nuevo[AL_NOMBRE]; or_cpy(nuevo, sizeof nuevo, q.b);
            for (uint32_t i = 0; nuevo[i]; i++) if (nuevo[i] == '/') nuevo[i] = '_';
            const char *ev = or_ext(or_base(src));
            if (ev && !or_ext(nuevo)) { uint32_t k = or_len(nuevo); or_put(nuevo, sizeof nuevo, &k, ev); }   /* "renombra x.txt a notas" -> notas.txt */
            or_dir(src, dir, sizeof dir); or_une(dst, sizeof dst, dir, nuevo);
        } else {
            if (al_resuelve(arch_lee_carpeta, 0, &w, "/usuario", q.b, dir, sizeof dir) != 0) { or_no_hallado("la carpeta", q.b, -1, "", out, cap); break; }
            or_une(dst, sizeof dst, dir, or_base(src));
        }
        uint64_t t = 0; int es = 0;
        if (unid_tam(dst, &t, &es) == 0) { or_put(out, cap, &p, "No lo hago: ya existe "); or_put(out, cap, &p, dst); or_put(out, cap, &p, " (no quiero pisarlo)."); break; }
        if (q.op == AR_AA_COPIA) {
            uint32_t n = 0; char *b = vfs_read_alloc(src, &n);
            r = b ? unid_escribir(dst, b, n, 0) : -1;
            if (b) kfree(b);
            r = r < 0 ? r : 0;
        } else { r = unid_renombrar(src, dst, 0); if (r == 0) deshaz_anota(DZ_MUEVE, src, dst); }   /* SOMA_653_DESHAZ */
        kprint("\n[ORQUESTA] "); kprint(q.op == AR_AA_COPIA ? "copia " : "renombra "); kprint(src); kprint(" -> "); kprint(dst); kprint("\n");
        if (r != 0) { or_put(out, cap, &p, "No he podido hacerlo (la unidad no lo ha permitido): "); or_put(out, cap, &p, src); break; }
        or_put(out, cap, &p, q.op == AR_AA_COPIA ? "Copiado: " : q.op == AR_AA_MUEVE ? "Movido: " : "Renombrado: ");
        or_put(out, cap, &p, src); or_put(out, cap, &p, " -> "); or_put(out, cap, &p, dst);
        if (q.op != AR_AA_COPIA) or_put(out, cap, &p, "   (deshaz lo devuelve)");     /* SOMA_653_DESHAZ */
        break; }
    case AR_AA_BORRA: {
        if (q.b[0]) { if (al_resuelve(arch_lee_carpeta, 0, &w, "/usuario", q.b, dir, sizeof dir) != 0) { or_no_hallado("la carpeta", q.b, -1, "", out, cap); break; } }
        else or_cpy(dir, sizeof dir, "/usuario");
        r = or_busca(&w, dir, q.a, 0, src, sizeof src, otros, sizeof otros);
        if (r != 0) { or_no_hallado("el archivo", q.a, r, otros, out, cap); break; }
        {   /* SOMA_671_CONFIRMA: "para siempre": se propone y la Terminal pregunta */
            extern int shell_confirma_on; extern int shell_confirma_propone(const char *orden, const char *motivo);
            if (q.formato[0] == 's' && shell_confirma_on) {
                char o[AL_RUTA + 16]; uint32_t z = 0; or_put(o, sizeof o, &z, "rm -f \""); or_put(o, sizeof o, &z, src); or_put(o, sizeof o, &z, "\"");
                (void)shell_confirma_propone(o, "lo borra para siempre, sin pasar por la Papelera");
                or_put(out, cap, &p, "Lo borro para siempre (no ir\303\241 a la Papelera).");
                break;
            }
        }
        char ord[AL_RUTA + 32]; uint32_t k = 0; or_put(ord, sizeof ord, &k, "papelera mueve "); or_put(ord, sizeof ord, &k, src);   /* la ruta tal cual: admite espacios */
        static char sal[600]; sal[0] = 0;
        (void)or_ejecuta(ord, sal, sizeof sal);
        uint64_t t = 0; int es = 0;
        int ido = unid_tam(src, &t, &es) != 0;                              /* ya no esta en su sitio: se ha movido de verdad */
        or_put(out, cap, &p, sal[0] ? sal : (ido ? "Hecho." : "No se ha podido mover a la Papelera."));
        (void)ido;                                                          /* SOMA_653_DESHAZ: "papelera mueve" ya dice "(deshaz la devuelve)" */
        break; }
    case AR_AA_COMPRIME: {
        r = or_busca(&w, "/usuario", q.a, 0, src, sizeof src, otros, sizeof otros);
        if (r != 0) { or_no_hallado("lo que quieres comprimir:", q.a, r, otros, out, cap); break; }
        or_cpy(dst, sizeof dst, src);
        { uint32_t k = or_len(dst); or_put(dst, sizeof dst, &k, "."); or_put(dst, sizeof dst, &k, q.formato[0] ? q.formato : "zip"); }
        char ord[2 * AL_RUTA + 32]; uint32_t k = 0;
        or_put(ord, sizeof ord, &k, "comprimir \""); or_put(ord, sizeof ord, &k, dst); or_put(ord, sizeof ord, &k, "\" \""); or_put(ord, sizeof ord, &k, src); or_put(ord, sizeof ord, &k, "\"");
        gui_aviso("Lo comprimo; si es grande tarda un poco.");
        (void)or_ejecuta(ord, out, cap);
        if (!out[0]) or_cpy(out, cap, "Hecho.");
        break; }
    case AR_AA_LEE: case AR_AA_IA: {
        r = or_busca(&w, "/usuario", q.a, 1, src, sizeof src, otros, sizeof otros);
        if (r != 0) {
            if (q.a[0] == '/' ) or_cpy(src, sizeof src, q.a);                /* una ruta fuera de Mi unidad (/workspace...) */
            else { or_no_hallado("el archivo", q.a, r, otros, out, cap); break; }
        }
        uint32_t n = 0; int bin = 0;
        char *t = or_lee(src, q.op == AR_AA_LEE ? 6000u : 24000u, &n, &bin);
        if (!t) {
            or_put(out, cap, &p, bin ? "No es un archivo de texto: " : "No he podido leer ");
            or_put(out, cap, &p, src);
            if (bin) or_put(out, cap, &p, ". Si es un documento, abrelo con: textos abrir <ruta> (y luego: textos ver).");
            break;
        }
        if (q.op == AR_AA_LEE) {
            or_put(out, cap, &p, src); or_put(out, cap, &p, ":\n```\n"); or_put(out, cap, &p, t);
            if (n && t[n - 1] != '\n') or_put(out, cap, &p, "\n");
            or_put(out, cap, &p, "```");
            if (n >= 6000u) or_put(out, cap, &p, "\n(solo el principio: es largo)");
            kfree(t);
            break;
        }
        { char av[300]; uint32_t k = 0; or_put(av, sizeof av, &k, "Leo "); or_put(av, sizeof av, &k, or_base(src)); or_put(av, sizeof av, &k, " y se lo paso al modelo de IA con lo que pides.");
          gui_aviso(av); kprint("\n[ORQUESTA] "); kprint(av); kprint("\n"); }
        const struct llm_tam *T = llm_tam();
        uint32_t PC = T->directa > n + 2048u ? T->directa : n + 2048u, RC = T->texto;
        char *pr = (char *)kmalloc(PC + 1), *rep = (char *)kmalloc(RC + 1);
        if (!pr || !rep) { if (pr) kfree(pr); if (rep) kfree(rep); kfree(t); or_cpy(out, cap, "Sin memoria."); break; }
        uint32_t k = 0;
        or_put(pr, PC, &k, "LO QUE PIDE LA PERSONA: "); or_put(pr, PC, &k, mision);
        or_put(pr, PC, &k, "\n\nARCHIVO: "); or_put(pr, PC, &k, src); or_put(pr, PC, &k, "\n<<<\n"); or_put(pr, PC, &k, t); or_put(pr, PC, &k, "\n>>>\n");
        kfree(t);
        gui_fase("pensar");
        int ok = llm_chat_ex(SYS_ARCHIVO, pr, 0, 0, 6000, rep, RC, 300000);
        kfree(pr);
        if (ok != 1) { or_put(out, cap, &p, "No pude hablar con el modelo: "); or_put(out, cap, &p, llm_last_error[0] ? llm_last_error : "sin respuesta"); kfree(rep); break; }
        { char *a = rep; while (*a == ' ' || *a == '\n') a++; or_put(out, cap, &p, a); }
        kfree(rep);
        break; }
    default: break;
    }
    arch_trabajo_suelta(&w);
    return 1;
}
