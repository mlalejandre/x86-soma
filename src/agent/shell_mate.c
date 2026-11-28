/* SOMA_373_MATEMATICO: las ordenes `calc` y `mate`: el motor matematico exacto del sistema (el mismo de la hoja, la calculadora
 * y el agente). Se incluye desde shell.c. La sesion (variables a := 3, funciones f(x) := ..., ans) dura mientras SOMA este en marcha. */
#include "mate.h"

static struct mate_sesion *shell_mate_ses;
extern void gui_open_calculadora(const char *expr);
static int cmd_calculadora(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0; out_buf[0] = 0;
    while (args && *args == ' ') args++;
    gui_open_calculadora(args ? args : "");                 /* arranca el escritorio si hace falta */
    soma_str_put(out_buf, max_out, &p, "Calculadora abierta.\n");
    return 1;
}
static int cmd_calc(const char *args, char *out_buf, uint32_t max_out)
{
    uint32_t p = 0; out_buf[0] = 0;
    while (args && (*args == ' ' || *args == '\t')) args++;
    if (!shell_mate_ses) { shell_mate_ses = (struct mate_sesion *)kmalloc(sizeof *shell_mate_ses); if (!shell_mate_ses) return 1; memset(shell_mate_ses, 0, sizeof *shell_mate_ses); }
    if (!args || !*args || str_eq(args, "--ayuda") || str_eq(args, "ayuda") || str_eq(args, "-h")) {
        soma_str_put(out_buf, max_out, &p, mate_ayuda());
        soma_str_put(out_buf, max_out, &p, "\nOpciones: calc --vars (variables de la sesion) | calc --borra | calc --grados | calc --radianes\n");
        return 1;
    }
    if (str_eq(args, "--vars")) {
        char *t = (char *)kmalloc(8192); if (!t) return 1;
        mate_sesion_lista(shell_mate_ses, t, 8192);
        soma_str_put(out_buf, max_out, &p, t[0] ? t : "(sin variables)");
        soma_str_put(out_buf, max_out, &p, shell_mate_ses->grados ? "\n(angulos en grados)\n" : "\n(angulos en radianes)\n");
        kfree(t); return 1;
    }
    if (str_eq(args, "--borra")) { mate_sesion_limpia(shell_mate_ses); soma_str_put(out_buf, max_out, &p, "Variables borradas.\n"); return 1; }
    if (str_eq(args, "--grados")) { shell_mate_ses->grados = 1; soma_str_put(out_buf, max_out, &p, "Trigonometria en grados.\n"); return 1; }
    if (str_eq(args, "--radianes")) { shell_mate_ses->grados = 0; soma_str_put(out_buf, max_out, &p, "Trigonometria en radianes.\n"); return 1; }
    uint32_t n = 0; while (args[n]) n++;
    char *ex = (char *)kmalloc(n + 16);
    struct mate_res *r = (struct mate_res *)kmalloc(sizeof *r);
    char *o = (char *)kmalloc(MATE_TXT + 1200);
    if (!ex || !r || !o) { if (ex) kfree(ex); if (r) kfree(r); if (o) kfree(o); soma_str_put(out_buf, max_out, &p, "calc: sin memoria\n"); return 1; }
    mate_coma_decimal(args, ex, n + 16);
    mate_evalua(shell_mate_ses, ex, r);
    mate_formatea(r, o, MATE_TXT + 1200);
    soma_str_put(out_buf, max_out, &p, r->ok ? "= " : "");
    soma_str_put(out_buf, max_out, &p, o);
    soma_str_put(out_buf, max_out, &p, "\n");
    kfree(ex); kfree(r); kfree(o);
    return 1;
}
