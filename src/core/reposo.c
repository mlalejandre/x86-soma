/* SOMA_584_REPOSO: reposo con la pantalla apagada.
 *
 * Suspender a RAM (S3) necesita que SOMA sepa volver a encender la pantalla al despertar: en el T480s eso es la grafica Intel
 * (i915), que hoy no tiene controlador (la imagen la deja el firmware). Mientras tanto, esto es lo que se puede hacer sin perder
 * nada: con la tapa cerrada (o la orden `reposo`) el escritorio deja de dibujar y espera sin despertar mas de una vez por
 * segundo, la luz del panel se apaga, el procesador pasa al perfil de ahorro, el video que se estuviera viendo se pausa (la musica
 * sigue) y, al volver, si hay contrasena, la pantalla pide la contrasena. Vuelve con la tapa, una tecla o el raton.
 * La logica del escritorio esta en src/ui/gui_reposo.c. */
#include "reposo.h"
#include "gui.h"
#include "idt.h"

static volatile int r_pedido, r_activo, r_por;
static uint32_t r_veces; static uint64_t r_ms;

void reposo_entra(int por) { r_por = por; r_pedido = 1; gui_despierta(); }
void reposo_sale(void) { r_pedido = 0; r_activo = 0; gui_despierta(); }
int  reposo_activo(void) { return r_activo ? r_por : 0; }
int  reposo_pedido(void) { if (!r_pedido) return 0; r_pedido = 0; r_activo = 1; r_veces++; return 1; }
uint32_t reposo_veces(void) { return r_veces; }
uint64_t reposo_ms_total(void) { return r_ms; }
void reposo_cuenta(uint64_t ms) { r_ms += ms; }

static void put(char *o, uint32_t max, uint32_t *p, const char *s) { while (s && *s && *p + 1 < max) o[(*p)++] = *s++; if (max) o[*p < max ? *p : max - 1] = 0; }
static void num(char *o, uint32_t max, uint32_t *p, uint64_t v) { char b[24]; int k = 0; do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v); while (k) { char c[2] = { b[--k], 0 }; put(o, max, p, c); } }

int reposo_cmd(const char *args, char *out, uint32_t max)
{
    uint32_t p = 0; if (max) out[0] = 0;
    while (args && *args == ' ') args++;
    if (args && args[0] == 'f' && args[1] == 'i' && args[2] == 'n') { reposo_sale(); put(out, max, &p, "Reposo: fin.\n"); return 1; }
    if (args && (args[0] == 'e' || args[0] == '?')) {           /* estado */
        put(out, max, &p, reposo_activo() ? "Reposo: activo (" : "Reposo: no. ");
        if (reposo_activo()) put(out, max, &p, reposo_activo() == REPOSO_TAPA ? "tapa cerrada). " : "orden). ");
        put(out, max, &p, "Veces: "); num(out, max, &p, r_veces); put(out, max, &p, ", en total "); num(out, max, &p, r_ms / 1000u); put(out, max, &p, " s.\n");
        return 1;
    }
    reposo_entra(REPOSO_ORDEN);
    put(out, max, &p, "Reposo: pantalla apagada. Vuelve con una tecla, el raton o abriendo la tapa (o `reposo fin`).\n");
    return 1;
}
