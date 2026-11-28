/* SOMA_368_DOCUMENTOS: la orden `textos` (procesador de textos; `documento` es el maquetador con IA). Se incluye desde shell.c. La logica esta en src/apps/doc.c.
 * `textos ventana [archivo]` abre la ventana (con ese archivo). Las demas ordenes, con el turno de la GUI: los documentos los
 * toca tambien la ventana. */
#include "doc.h"
#include "gui.h"

static int cmd_textos(const char *args, char *out_buf, uint32_t max_out)
{
    const char *a = args ? args : "";
    while (*a == ' ') ++a;
    if (a[0] == 'v' && a[1] == 'e' && a[2] == 'n' && a[3] == 't' && a[4] == 'a' && a[5] == 'n' && a[6] == 'a' && (a[7] == 0 || a[7] == ' ')) {
        const char *r = a + 7; while (*r == ' ') ++r;
        uint32_t p = 0;
        if (*r) { char m[200]; int tk = gui_turn_begin(); int k = doc_abre(r, m, sizeof m); if (k >= 0) doc_pon_actual(k); gui_turn_end(tk); if (k < 0) { soma_str_put(out_buf, max_out, &p, m); return 1; } }
        gui_open_documento(0); soma_str_put(out_buf, max_out, &p, "Procesador de textos abierto."); return 1;
    }
    int tok = gui_turn_begin();
    int r = doc_cmd(a, out_buf, max_out);
    gui_turn_end(tok);
    return r;
}
