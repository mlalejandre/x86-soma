/* SOMA_954_LLAVE: el pendrive del que vive SOMA (Mi unidad y el disco del sistema) se ha soltado o ha vuelto (incluido en gui.c). Antes
 * no se decia nada: Archivos seguia ensenando las carpetas y uno se enteraba al fallar un guardado. Se mira cuando el USB se ha vuelto a
 * explorar (barato: un numero) y la comprobacion, que lee del pendrive, va en un hilo: el escritorio no espera. */
#ifdef __x86_64__
#include "usbdisk.h"
#include "xhci.h"
void fm_refresh(void);
static volatile int llave_ocupada, llave_esta = 1;       /* lo que dijo la ultima comprobacion */
static void llave_hilo(void *arg) { (void)arg; llave_esta = xhci_msc_ready() && usbdisk_disco_sistema() >= 0; llave_ocupada = 0; gui_despierta(); }
/* 1 = recomponer */
static int llave_tick(void)
{
    static uint32_t gen; static int vista = 1, iniciada, hay = -1; static uint64_t ult;
    uint64_t now = timer_get_uptime_ms();
    if (now - ult < 500u || llave_ocupada) return 0;
    ult = now;
    if (hay < 0) hay = usbdisk_info()->active;           /* arrancado de otro sitio (un disco interno): nada que vigilar */
    if (!hay || xhci_rescanning()) return 0;
    uint32_t g = xhci_msc_generation() * 2u + (xhci_msc_ready() ? 1u : 0u);
    if (!iniciada) { iniciada = 1; gen = g; return 0; }
    if (g != gen) {
        llave_ocupada = 1;
        struct tcb *t = thread_create("llave", llave_hilo, 0);
        if (t) gen = g; else llave_ocupada = 0;           /* sin memoria: a la proxima */
        return 0;
    }
    if (llave_esta == vista) return 0;
    vista = llave_esta;
    if (!vista) clip_aviso_urgente("El pendrive de SOMA se ha desconectado. Vuelve a conectarlo: lo que tienes abierto sigue aqu\303\255", 15000u);
    else clip_toast_ms("El pendrive de SOMA ha vuelto: ya se puede guardar", 5000u);
    int alguna = 0;
    for (int i = 0; i < her_num_windows; ++i) if (her_windows[i].app == APP_FILE_MANAGER) { fm_select(her_windows[i].term_slot); fm_refresh(); alguna = 1; }
    if (alguna && her_num_windows > 0) her_win_focus(her_windows[her_num_windows - 1].app, her_windows[her_num_windows - 1].term_slot);
    return 1;
}
#else
static int llave_tick(void) { return 0; }
#endif
