/* SOMA_648_AYUDA: la ayuda interactiva de la Terminal. "? como comprimo una carpeta", "ayuda: como se copia un archivo",
 * "¿que orden muestra la memoria?", "¿para que sirve grep?". Contesta con la orden exacta, como se usa, un ejemplo y como pedirselo a
 * SOMA con una frase, y deja la orden escrita en la linea (ayuda_toma_sugerencia). Por orden, del mas rapido al mas lento:
 *   1. la orden que se nombra ("para que sirve grep"): su descripcion y su uso, de la tabla de ordenes
 *   2. las tareas habituales (ayuda_core.c): comprimir, copiar, mover, renombrar, borrar, carpetas, buscar, agenda, contactos...
 *   3. el LCM: la orden que entiende para esa peticion, sin ejecutarla (lcm_sugiere)
 *   4. el modelo de lenguaje, con la documentacion REAL de las ordenes que mas tienen que ver (no puede inventarse ordenes)
 *   5. sin modelo: las ordenes relacionadas, con su descripcion
 * No ejecuta nada. */
#include <stdint.h>
#include "ayuda_core.h"
#include "agent_ruta.h"
#include "console.h"
#include "mem.h"
#include "llm.h"
#include "shell.h"

int shell_command_info(const char *name, uint32_t *flags_out, const char **help_out);
const char *shell_command_uso(const char *name);
int lcm_sugiere(const char *frase, char *orden, uint32_t cap);
void gui_fase(const char *fase);

static char g_sugerencia[256];
const char *ayuda_toma_sugerencia(void);
const char *ayuda_toma_sugerencia(void)
{
    static char t[256]; uint32_t i = 0;
    while (g_sugerencia[i] && i + 1 < sizeof t) { t[i] = g_sugerencia[i]; i++; }
    t[i] = 0; g_sugerencia[0] = 0;
    return t;
}
static void sug(const char *s) { uint32_t i = 0; while (s && s[i] && i + 1 < sizeof g_sugerencia) { g_sugerencia[i] = s[i]; i++; } g_sugerencia[i] = 0; }
static void put(char *o, uint32_t cap, uint32_t *p, const char *s) { while (s && *s && *p + 1 < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1] = 0; }
static void nom_de(const char *orden, char *nom, uint32_t cap) { uint32_t i = 0; while (orden[i] && orden[i] != ' ' && i + 1 < cap) { nom[i] = orden[i]; i++; } nom[i] = 0; }
static int completa(const char *o) { for (; *o; o++) if (*o == '<' || *o == '{') return 0; return 1; }

#define AM "\033[1;33m"
#define VE "\033[1;32m"
#define GR "\033[1;30m"
#define NO "\033[0m"

static int g_titulo_orden;
/* "Para eso: orden" + descripcion + uso (+ ejemplo y frase) */
static void explica(const char *orden, const char *uso, const char *ejemplo, const char *frase, char *out, uint32_t cap, uint32_t *p)
{
    char nom[32]; nom_de(orden, nom, sizeof nom);
    const char *desc = 0; uint32_t fl = 0; (void)shell_command_info(nom, &fl, &desc);
    const char *u = uso ? uso : shell_command_uso(nom);
    if (g_titulo_orden) { put(out, cap, p, AM); put(out, cap, p, orden); put(out, cap, p, NO ":\n"); }
    else { put(out, cap, p, "Para eso: " AM); put(out, cap, p, orden); put(out, cap, p, NO "\n"); }
    if (desc) { put(out, cap, p, "  "); put(out, cap, p, desc); put(out, cap, p, "\n"); }
    if (u) { put(out, cap, p, "  Uso: "); put(out, cap, p, u); put(out, cap, p, "\n"); }
    if (ejemplo) { put(out, cap, p, "  Ejemplo: " VE); put(out, cap, p, ejemplo); put(out, cap, p, NO "\n"); }
    if (frase) { put(out, cap, p, "  O p\303\255deselo a SOMA con una frase: \302\253"); put(out, cap, p, frase); put(out, cap, p, "\302\273\n"); }
}

static const char SYS_AYUDA[] =
    "Eres la ayuda de la Terminal de SOMA. La persona pregunta como hacer algo. Contesta en espanol, breve (como mucho 6 lineas), "
    "sin preambulos. La PRIMERA linea debe ser exactamente: ORDEN: <la orden lista para escribir en la Terminal, con un ejemplo real "
    "de argumentos> (o ORDEN: - si ninguna sirve). Despues, en 2-4 lineas: que hace y como se adapta (argumentos). Usa SOLO las "
    "ordenes de la lista que te paso, con su sintaxis exacta; no inventes ordenes ni opciones. Si ninguna sirve, dilo y propone "
    "pedirselo a SOMA con una frase (la Terminal entiende frases en lenguaje natural).";

int ayuda_cmd(const char *args, char *out, uint32_t cap)
{
    uint32_t p = 0; if (cap) out[0] = 0;
    g_sugerencia[0] = 0;
    const char *q = args ? args : ""; while (*q == ' ' || *q == '?' || *q == ':') q++;
    if (!*q) {
        put(out, cap, &p, "Preg\303\272ntame c\303\263mo se hace algo y te digo la orden:\n"
                          "  " AM "? c\303\263mo comprimo una carpeta" NO "     " AM "? qu\303\251 orden muestra la memoria" NO "\n"
                          "  " AM "? para qu\303\251 sirve grep" NO "           " AM "\302\277c\303\263mo copio un archivo a Descargas?" NO "\n"
                          "Y si prefieres que lo haga SOMA, p\303\255deselo con una frase: " VE "comprime la carpeta Proyectos" NO "\n"
                          "Las \303\263rdenes por temas: " AM "help" NO ".  Tab completa \303\263rdenes y rutas.\n");
        kprint(out); return 1;
    }
    static const char *nombres[400];
    int nn = shell_autocomplete("", 0, nombres, 400);
    /* 1. la orden nombrada */
    int i = ay_orden_nombrada(q, nombres, nn);
    if (i >= 0) {
        char o[40]; uint32_t k = 0; put(o, sizeof o, &k, nombres[i]);
        g_titulo_orden = 1;                                               /* "grep:" en vez de "Para eso: grep" */
        explica(o, 0, 0, 0, out, cap, &p);
        g_titulo_orden = 0;
        put(out, cap, &p, GR "  (help " ); put(out, cap, &p, o); put(out, cap, &p, " da todos los detalles)" NO "\n");
        char s[48]; uint32_t z = 0; put(s, sizeof s, &z, o); put(s, sizeof s, &z, " "); sug(s);
        kprint(out); return 1;
    }
    char pet[400]; ay_peticion(q, pet, sizeof pet);
    /* 2. las tareas habituales */
    const struct ay_tarea *t = ay_tarea(pet);
    if (t) {
        explica(t->orden, t->uso, t->ejemplo, t->frase, out, cap, &p);
        char s[48]; uint32_t z = 0; put(s, sizeof s, &z, t->orden); put(s, sizeof s, &z, " "); sug(s);
        kprint(out); return 1;
    }
    /* 3. el LCM */
    char ord[300];
    int l = lcm_sugiere(pet, ord, sizeof ord);
    if (!l) l = lcm_sugiere(q, ord, sizeof ord);
    if (l) {
        explica(ord, 0, 0, l == 1 ? pet : 0, out, cap, &p);
        if (l == 1 && completa(ord)) sug(ord);
        else { char nom[32], s[48]; uint32_t z = 0; nom_de(ord, nom, sizeof nom); put(s, sizeof s, &z, nom); put(s, sizeof s, &z, " "); sug(s); }
        kprint(out); return 1;
    }
    /* 4. el modelo, con las ordenes que mas tienen que ver */
    int top[10], pts[10], nt = 0;
    for (int j = 0; j < nn; j++) {
        const char *desc = 0; uint32_t fl = 0; if (!shell_command_info(nombres[j], &fl, &desc) || !desc) continue;
        int s = ay_puntua(q, nombres[j], desc);
        if (s <= 0) continue;
        int k;
        if (nt < 10) k = nt++;
        else { if (s <= pts[9]) continue; k = 9; }
        top[k] = j; pts[k] = s;
        while (k > 0 && pts[k] > pts[k - 1]) { int a = top[k]; top[k] = top[k - 1]; top[k - 1] = a; a = pts[k]; pts[k] = pts[k - 1]; pts[k - 1] = a; k--; }
    }
    static char ctx[6000]; uint32_t c = 0; ctx[0] = 0;
    put(ctx, sizeof ctx, &c, "PREGUNTA: "); put(ctx, sizeof ctx, &c, q);
    put(ctx, sizeof ctx, &c, "\n\nORDENES DE SOMA QUE PUEDEN SERVIR (nombre - que hace - uso):\n");
    for (int j = 0; j < nt; j++) {
        const char *desc = 0; uint32_t fl = 0; (void)shell_command_info(nombres[top[j]], &fl, &desc);
        const char *u = shell_command_uso(nombres[top[j]]);
        put(ctx, sizeof ctx, &c, "- "); put(ctx, sizeof ctx, &c, nombres[top[j]]); put(ctx, sizeof ctx, &c, " - "); put(ctx, sizeof ctx, &c, desc ? desc : "");
        if (u) { put(ctx, sizeof ctx, &c, " - Uso: "); put(ctx, sizeof ctx, &c, u); }
        put(ctx, sizeof ctx, &c, "\n");
    }
    put(ctx, sizeof ctx, &c, "\nAdemas, en la Terminal: cd/pwd (carpeta actual), Tab completa, flechas = historial, y cualquier frase se la pide a SOMA.\n");
    char *r = (char *)kmalloc(4096);
    int ok = 0;
    if (r && nt) {
        kprint("[AYUDA] Se lo pregunto al modelo con la documentacion de las ordenes que mas tienen que ver.\n");
        gui_fase("pensar");
        r[0] = 0;
        ok = llm_chat_ex(SYS_AYUDA, ctx, 0, 0, 600, r, 4096, 90000) == 1 && r[0];
    }
    if (ok) {
        const char *a = r; while (*a == ' ' || *a == '\n') a++;
        /* la linea ORDEN: va resaltada y a la linea de ordenes */
        const char *o = a; int hay = 0;
        while (*o) { if (o[0] == 'O' && o[1] == 'R' && o[2] == 'D' && o[3] == 'E' && o[4] == 'N' && o[5] == ':') { hay = 1; break; } while (*o && *o != '\n') o++; if (*o) o++; }
        if (hay) {
            const char *v = o + 6; while (*v == ' ' || *v == '`') v++;
            char ordm[256]; uint32_t k = 0; while (v[k] && v[k] != '\n' && k + 1 < sizeof ordm) { ordm[k] = v[k]; k++; }
            while (k && (ordm[k - 1] == ' ' || ordm[k - 1] == '`' || ordm[k - 1] == '\r')) k--;
            ordm[k] = 0;
            if (ordm[0] && !(ordm[0] == '-' && !ordm[1])) {
                char nom[32]; nom_de(ordm, nom, sizeof nom); uint32_t fl = 0;
                if (shell_command_info(nom, &fl, 0)) {                       /* solo si la orden existe de verdad */
                    put(out, cap, &p, "Para eso: " AM); put(out, cap, &p, ordm); put(out, cap, &p, NO "\n");
                    sug(completa(ordm) ? ordm : nom);
                }
            }
            for (const char *z = a; z < o; ) { const char *e = z; while (*e && *e != '\n') e++; char ln[300]; uint32_t k2 = 0; while (z < e && k2 + 1 < sizeof ln) ln[k2++] = *z++; ln[k2] = 0; if (k2) { put(out, cap, &p, "  "); put(out, cap, &p, ln); put(out, cap, &p, "\n"); } if (*z) z++; }
            while (*o && *o != '\n') o++;
            a = *o ? o + 1 : o;
        }
        for (const char *z = a; *z; ) {
            const char *e = z; while (*e && *e != '\n') e++;
            char ln[300]; uint32_t k = 0; while (z < e && k + 1 < sizeof ln) { if (*z != '`' && *z != '*') ln[k++] = *z; z++; }
            ln[k] = 0;
            if (k) { put(out, cap, &p, "  "); put(out, cap, &p, ln); put(out, cap, &p, "\n"); }
            if (*z) z++;
        }
    } else {
        /* 5. sin modelo: lo que hay */
        if (nt) {
            put(out, cap, &p, "No s\303\251 la orden exacta; estas tienen que ver:\n");
            for (int j = 0; j < nt && j < 5; j++) {
                const char *desc = 0; uint32_t fl = 0; (void)shell_command_info(nombres[top[j]], &fl, &desc);
                put(out, cap, &p, "  " AM); put(out, cap, &p, nombres[top[j]]); put(out, cap, &p, NO "  "); put(out, cap, &p, desc ? desc : ""); put(out, cap, &p, "\n");
            }
        } else put(out, cap, &p, "No encuentro ninguna orden para eso.\n");
        put(out, cap, &p, GR "  (o p\303\255deselo a SOMA con una frase: la Terminal tambi\303\251n entiende lenguaje natural)" NO "\n");
    }
    if (r) kfree(r);
    kprint(out);
    return 1;
}
