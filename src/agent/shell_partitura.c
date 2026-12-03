/* SOMA_451_PARTITURAS: la orden `partitura`. Se incluye desde shell.c. La logica esta en src/apps/partitura_gui.c. */
#include "partitura_gui.h"

static int cmd_partitura(const char *args, char *out_buf, uint32_t max_out)
{
    extern void gui_open_partitura(const char *ruta);
    extern int gui_is_running(void);
    const char *a = args ? args : ""; while (*a == ' ') a++;
    int ventana = !*a || (a[0] == 'v' && a[1] == 'e' && a[2] == 'n') || (a[0] == 'a' && a[1] == 'b' && a[2] == 'r' && a[3] == 'e') || (a[0] == 'n' && a[1] == 'u' && a[2] == 'e');
    if (ventana && gui_is_running()) gui_open_partitura(0);
    if (a[0] == 'v' && a[1] == 'e' && a[2] == 'n') a = "";
    return partitura_cmd(a, out_buf, max_out);
}
