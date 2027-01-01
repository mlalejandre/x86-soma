/* SOMA_1601_BANCO: el banco del escritorio (orden `escritorio banco`).
 *
 * Para saber si un cambio en el escritorio lo mejora o lo empeora hay que medir SIEMPRE LO MISMO, y en el equipo de verdad (en QEMU todo
 * va mas lento y no hay vatios). `make banco-escritorio` lo hace desde fuera, por la consola serie de QEMU; en el portatil no hay consola
 * serie. Este banco lo hace SOMA solo, sin tocar nada: pasa unas escenas fijas (src/core/banco_guion.h), mide cada una con lo que ya hay
 * (`escritorio medir`, `rendimiento`, el consumo de cpupower y la bateria) y deja el informe en un archivo.
 *
 *   - Pide el escritorio vacio: no cierra ventanas que no ha abierto el (podrian tener algo sin guardar). Al acabar cierra las suyas.
 *   - El puntero y el arrastre van por el camino de siempre (mouse_inject, como un raton USB), un paso cada 16 ms.
 *   - La opacidad de las ventanas se cambia solo mientras dura la escena, sin guardarla, y se deja como estaba.
 *   - El informe es lo que el banco ha ido escribiendo en el registro del nucleo: se recorta desde su primera linea y se guarda en
 *     BANCO.TXT del pendrive (x86_64) y en /banco.txt.
 * Es la linea base del plan docs/GRAFICA_PLAN.md: una fase se acepta comparando este informe antes y despues. */
#include <stdint.h>
#include <stddef.h>
#include "console.h"
#include "thread.h"
#include "mem.h"
#include "fs.h"
#include "fb.h"
#include "idt.h"
#include "shell.h"
#include "medidas.h"
#include "settings.h"
#include "banco_guion.h"
#include "mouse.h"                                              /* SOMA_1611 */
#include "banco_esc.h"
#ifdef __x86_64__
#include "cpupower.h"
#include "acpi_sys.h"
#include "usbdisk.h"
#include "gpu_sonda.h"                                          /* SOMA_1608_INFORMES */
#include "pc_intel_panel.h"                                     /* SOMA_1627_INTEL_PANEL */
#include "pc_intel_calculo.h"                                   /* SOMA_1620_INTEL_MOTOR, SOMA_1623_INTEL_CALCULO */
#include "pc_intel.h"                                           /* SOMA_1619_BANCO_INTEL */
#endif

/* gui.c y gui_banco.c */
extern uint32_t gui_escritorio_medir(char *out, uint32_t max);
extern void gui_despierta(void);
extern void gui_bc_memoria(size_t *usado, size_t *tope, uint32_t *sin_sitio);
extern int  gui_banco_listo(void);
extern int  gui_banco_abiertas(void);
extern int  gui_banco_frente(int32_t r[5]);
extern int  gui_banco_ajenas(void);                              /* SOMA_1608_INFORMES: ventanas que no son la Terminal */
extern int  her_capa_on, hz_late_tr_on;                          /* los dos cambios que `escritorio banco compara` quita y pone (1606 y 1605) */
extern void clip_toast_ms(const char *msg, uint32_t ms);
extern void gui_banco_raton(int32_t x, int32_t y, int boton, int rueda);
extern int  gui_banco_titulo_alto(void);

static volatile int g_busy;
static const char *g_estado = "no se ha pasado desde que arranco";
static char g_inf[4096], g_sal[2048];

static void orden(const char *o) { g_sal[0] = 0; (void)dispatch_command(o, g_sal, sizeof g_sal); }
static void num(const char *antes, uint64_t v, const char *despues)
{
    char t[24]; int n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 23);
    char b[26]; int k = 0;
    while (n) b[k++] = t[--n];
    b[k] = 0;
    kprint(antes); kprint(b); kprint(despues);
}

/* `escritorio medir` empieza la primera vez y cuenta la segunda. Si alguien habia dejado una medida a medias, se cierra y se empieza otra */
static void medir_empieza(void)
{
    if (gui_escritorio_medir(g_inf, sizeof g_inf)) (void)gui_escritorio_medir(g_inf, sizeof g_inf);
    thread_sleep(120);                                              /* el escritorio la pone en marcha en su vuelta siguiente */
}
static void medir_acaba(void)
{
    if (gui_escritorio_medir(g_inf, sizeof g_inf)) { kprint(g_inf); return; }
    kprint("[BANCO] la medida del escritorio no llego a empezar en esta escena\n");
    thread_sleep(300); (void)gui_escritorio_medir(g_inf, sizeof g_inf);   /* la que acaba de pedirse, cerrada */
}

#ifdef __x86_64__
static struct { struct cpupower_sample s; uint32_t ms; volatile int hecho; int ok; } g_en;
static void en_hilo(void *a) { (void)a; g_en.ok = cpupower_measure(&g_en.s, g_en.ms) == 0; g_en.hecho = 1; }
static int energia_empieza(uint32_t ms)
{
    g_en.ms = ms; g_en.hecho = 0; g_en.ok = 0;
    if (!thread_create("banco_w", en_hilo, 0)) { g_en.hecho = 1; return -1; }
    return 0;
}
static void energia_cuenta(void)
{
    for (int i = 0; i < 40 && !g_en.hecho; i++) thread_sleep(50);
    const struct cpupower_info *ci = cpupower_info();
    if (!g_en.hecho || !g_en.ok) { kprint("[BANCO] consumo: no se pudo medir\n"); }
    else {
        kprint("[BANCO] consumo:");
        if (ci && ci->rapl) num(" paquete ", g_en.s.pkg_mw, " mW,"); else kprint(" sin contador de energia;");
        if (ci && ci->rapl_pp0) num(" nucleos ", g_en.s.cores_mw, " mW,");
        if (ci && ci->rapl_pp1) num(" grafica ", g_en.s.gfx_mw, " mW,");
        kprint(" ocupacion por nucleo (por mil):");
        for (int i = 0; i < g_en.s.ncores && i < CP_MAXCORE; i++) num(" ", g_en.s.busy_pm[i], "");
        kprint("\n");
    }
    struct acpi_battery b;
    if (acpi_battery_read(0, &b) == 1 && b.have_state) {
        kprint("[BANCO] bateria: "); kprint(b.discharging ? "descargando" : b.charging ? "cargando" : "sin carga ni descarga");
        num(", ritmo ", b.rate, b.unit_ma ? " mA" : " mW"); num(", ", b.voltage, " mV"); num(", ", b.percent, " %\n");
        if (!b.discharging) kprint("[BANCO] aviso: con el cargador puesto, el consumo de la bateria no vale; el del paquete si\n");
    }
}
#else
static int energia_empieza(uint32_t ms) { (void)ms; return -1; }
static void energia_cuenta(void) { }
#endif

static void memoria_cuenta(void)
{
    struct fb_info fi; size_t usado = 0, tope = 0; uint32_t sin_sitio = 0;
    fb_get_info(&fi); gui_bc_memoria(&usado, &tope, &sin_sitio);
    num("[BANCO] memoria de dibujo: bufer de pantalla ", fi.backbuffer_bytes / 1024u, " KiB,"); num(" capas de transparencia ", fi.tr_bytes / 1024u, " KiB,");
    num(" copias de ventanas ", (uint64_t)usado / 1024u, " KiB"); num(" (tope ", (uint64_t)tope / 1024u, " KiB,"); num(" sin sitio ", sin_sitio, " veces)\n");
}

/* lo que dura la escena: nada, el puntero dando vueltas sobre la ventana de delante, o esa ventana arrastrada en circulo */
static void accion(const struct bq_escena *e, uint32_t alto_pantalla)
{
    const uint32_t pasos = e->ms / BQ_PASO_MS;
    int32_t r[5] = { 0, 0, 0, 0, 0 }, x, y;
    int hay = gui_banco_frente(r);
    if (e->accion == BQ_QUIETO || !hay) {
        if (e->accion != BQ_QUIETO) kprint("[BANCO] aviso: no hay ninguna ventana delante: la escena se mide quieta\n");
        thread_sleep(e->ms);
        return;
    }
    if (e->accion == BQ_RATON) {
        const int32_t cx = r[0] + r[2] / 2, cy = r[1] + r[3] / 2, rad = (r[2] < r[3] ? r[2] : r[3]) / 4;
        for (uint32_t k = 0; k < pasos; k++) {
            bq_circulo(k, cx + rad, cy, rad, &x, &y);
            gui_banco_raton(x, y, 0, k % 16u == 8u ? ((k / 64u) & 1u ? 1 : -1) : 0);    /* la rueda, cuatro muescas por segundo, cambiando de sentido */
            gui_despierta(); thread_sleep(BQ_PASO_MS);
        }
        return;
    }
    if (r[4]) kprint("[BANCO] aviso: la ventana de delante esta maximizada: al arrastrarla deja de estarlo\n");
    const int32_t x0 = r[0] + r[2] / 2, y0 = r[1] + gui_banco_titulo_alto() / 2, rad = bq_radio(alto_pantalla);
    gui_banco_raton(x0, y0, 0, 0); gui_despierta(); thread_sleep(60);
    gui_banco_raton(x0, y0, 1, 0); gui_despierta(); thread_sleep(60);            /* se coge por la barra del titulo */
    int32_t lejos = 0, q[5];
    for (uint32_t k = 1; k <= pasos; k++) {
        bq_circulo(k, x0, y0, rad, &x, &y);
        gui_banco_raton(x, y, 1, 0);
        gui_despierta(); thread_sleep(BQ_PASO_MS);
        if (k % 8u == 0 && gui_banco_frente(q)) {                              /* que la ventana se mueve de verdad */
            int32_t dx = q[0] - r[0], dy = q[1] - r[1];
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            if (dx > lejos) lejos = dx;
            if (dy > lejos) lejos = dy;
        }
    }
    gui_banco_raton(x0, y0, 1, 0); gui_despierta(); thread_sleep(60);            /* de vuelta a donde estaba, y se suelta */
    gui_banco_raton(x0, y0, 0, 0); gui_despierta(); thread_sleep(200);
    int32_t queda = 0;
    if (gui_banco_frente(q)) { int32_t dx = q[0] - r[0], dy = q[1] - r[1]; queda = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy); }
    num("[BANCO] arrastre: la ventana se alejo hasta ", (uint32_t)lejos, " puntos de su sitio"); num(" y ha acabado a ", (uint32_t)queda, " de donde estaba\n");
    if (lejos < rad / 2 || queda > 40) kprint("[BANCO] AVISO: la ventana no ha seguido al puntero: las cifras de esta escena no valen\n");   /* SOMA_1611 */
}

/* la opacidad de las ventanas, sin guardarla en los ajustes (lo mismo que `escritorio opacidad N`) */
extern void settings_pon_opacidad(int v);
static void pon_opacidad(int v) { settings_pon_opacidad(v); gui_despierta(); num("[BANCO] opacidad de las ventanas: ", (uint32_t)settings_opacity(), " %\n"); }

static void guarda(void)
{
    const uint32_t cap = 320u * 1024u;
    char *b = (char *)kmalloc(cap);
    if (!b) { g_estado = "sin memoria para guardar el informe (esta en el registro: registro)"; return; }
    uint32_t n = klog_snapshot(b, cap);
    int32_t i = bq_ultimo(b, n);
    if (i < 0) i = 0;
    char *t = b + i;
    uint32_t m = bq_sin_color(t, n - (uint32_t)i);
    int v = vfs_write("/banco.txt", t, m);
    if (v < 0) { vfs_create("/banco.txt", ""); v = vfs_write("/banco.txt", t, m); }
#ifdef __x86_64__
    const char *why = "";
    int usb = usbdisk_bootfile_write("BANCO.TXT", t, m, &why);
    /* SOMA_1608_INFORMES: tambien en la unidad USUARIO, que se ve desde cualquier ordenador (y si la particion de arranque es de una
     * version que no trae el archivo, es la unica copia del pendrive) */
    int us = vfs_write("/usuario/BANCO.TXT", t, m);
    if (us < 0) { vfs_create("/usuario/BANCO.TXT", ""); us = vfs_write("/usuario/BANCO.TXT", t, m); }
    if (usb != 0 && us >= 0) { kprint("[BANCO] unidad SOMA: "); kprint(why); kprint("\n"); kfree(b); g_estado = "guardado en BANCO.TXT de la unidad USUARIO del pendrive"; return; }
    g_estado = usb == 0 ? (v >= 0 ? "guardado en BANCO.TXT del pendrive y en /banco.txt" : "guardado en BANCO.TXT del pendrive")
                        : v >= 0 ? "guardado solo en /banco.txt (no en el pendrive)" : "no se pudo guardar (esta en el registro)";
    if (usb != 0) { kprint("[BANCO] pendrive: "); kprint(why); kprint("\n"); }
#else
    g_estado = v >= 0 ? "guardado en /banco.txt" : "no se pudo guardar (esta en el registro)";
#endif
    kfree(b);
}

/* las siete escenas, una vez */
static void pasada(void)
{
    struct fb_info fi; fb_get_info(&fi);
    const int opacidad0 = settings_opacity();
    int opacidad = opacidad0;
    num("[BANCO] pantalla ", fi.w, "x"); num("", fi.h, ", "); kprint(fi.driver ? fi.driver : "?"); num(", opacidad de las ventanas ", (uint32_t)opacidad0, " %"); num(", velocidad del puntero ", (uint32_t)mouse_get_speed(), " %\n");
    for (int k = 0; k < BQ_N; k++) {
        const struct bq_escena *e = &bq_escenas[k];
        for (int j = 0; j < 5 && e->abre[j]; j++) { orden(e->abre[j]); thread_sleep(2500); }
        const int quiere = e->opacidad ? e->opacidad : opacidad0;
        if (quiere != opacidad) { pon_opacidad(quiere); opacidad = quiere; thread_sleep(1500); }
        thread_sleep(2000);                                           /* que todo se asiente antes de medir */
        num("[BANCO] escena ", (uint32_t)k + 1u, " de "); num("", (uint32_t)BQ_N, ": "); kprint(e->nombre); num(" (", e->ms, " ms"); num(", ", (uint32_t)gui_banco_abiertas(), " ventanas abiertas)\n");
        med_reinicia();
        medir_empieza();
        (void)energia_empieza(e->ms);
        accion(e, fi.h);
        energia_cuenta();
        medir_acaba();
        med_informe(g_inf, sizeof g_inf); kprint(g_inf);
        memoria_cuenta();
    }
    if (opacidad != opacidad0) pon_opacidad(opacidad0);
    orden("cerrar todo");
    thread_sleep(1500);
    num("[BANCO] fin: ", (uint32_t)BQ_N, " escenas"); num(", quedan ", (uint32_t)gui_banco_abiertas(), " ventanas abiertas\n");
}
/* SOMA_1619_BANCO_INTEL: escritorio banco intel. Lo que puede hacer la grafica esta apagado hasta probarlo en el portatil: aqui se enciende
 * todo por orden, cada pieza con su autoprueba, se mide el escritorio sin ella y con ella y se deja como estaba. Lo que no se pueda, se
 * dice por que y se sigue. Sirve para cualquier pantalla: en QEMU prueba lo que tenga su tarjeta */
static void guarda(void);
/* antes de cada paso que toca la grafica por primera vez: si el equipo se colgara, el informe del pendrive dice en cual */
static void intel_paso(const char *t) { kprint("[BANCO] intel: se enciende "); kprint(t); kprint("\n"); guarda(); }
static void intel_estado(void)
{
    const uint32_t cap = 3000u; char *b = (char *)kmalloc(cap);
    if (!b) return;
    uint32_t n = fb_ctl_texto(b, cap);
#ifdef __x86_64__
    if (n < cap) (void)pc_intel_texto(b + n, cap - n);
#else
    (void)n;
#endif
    kprint(b); kfree(b);
}
static void intel_plano(int crt)                                      /* una imagen pequena que se mueve, estirada a toda la pantalla, cuatro segundos */
{
    enum { PW = 640, PH = 360 };
    struct fb_info fi; fb_get_info(&fi);
    uint32_t *px = (uint32_t *)kmalloc((size_t)PW * PH * 4u), hechos = 0, no = 0;
    if (!px) { kprint("[BANCO] intel: sin memoria para la imagen del plano\n"); return; }
    const int32_t dh = fi.w * PH / PW <= fi.h ? (int32_t)(fi.w * PH / PW) : (int32_t)fi.h, dw = dh * PW / PH;
    const uint64_t t0 = timer_get_uptime_ms();
    while (timer_get_uptime_ms() - t0 < 4000u && no < 3u) {
        const uint32_t t = (uint32_t)(timer_get_uptime_ms() - t0) / 8u;
        for (uint32_t y = 0; y < PH; y++) for (uint32_t x = 0; x < PW; x++) {
            uint32_t c = ((x + t) / 32u + y / 32u) & 1u ? 0x00203A5Cu : 0x00101C2Cu;   /* un tablero que se desliza: si hay cortes se ven */
            if ((x + PW - t % PW) % PW < 6u) c = 0x00F8FAFCu;         /* y una raya vertical */
            if (x < 4u || y < 4u || x >= PW - 4u || y >= PH - 4u) c = 0x0022C55Eu;     /* el marco, para ver que llega a los bordes */
            px[y * PW + x] = c;
        }
        if (crt ? fb_plano_filtro(3, px, PW, PH, PW, ((int32_t)fi.w - dw) / 2, ((int32_t)fi.h - dh) / 2, dw, dh)   /* SOMA_1624_FILTRO_GRAFICA: el 3 es CRT (emu_filtro.h) */
                : fb_plano_imagen(px, PW, PH, PW, ((int32_t)fi.w - dw) / 2, ((int32_t)fi.h - dh) / 2, dw, dh)) hechos++; else no++;
        thread_sleep(12);
    }
    fb_plano_quita(); kfree(px);
    num(crt ? "[BANCO] intel: CRT por la grafica: " : "[BANCO] intel: plano escalado: ", hechos, crt ? " cuadros de 640x360 a " : " cuadros de 640x360 estirados a "); num("", (uint32_t)dw, "x"); num("", (uint32_t)dh, no ? "; HA FALLADO\n" : "\n");
}
static void intel(void)
{
    const int cam0 = fb_cambio_orden(-1), pun0 = fb_puntero_orden(-1), pla0 = fb_plano_orden(-1);
    kprint("[BANCO] intel: pasada 1 de 2, SIN la grafica (todo lo pinta y lo copia SOMA)\n");
    (void)fb_cambio_orden(0); (void)fb_puntero_orden(0); (void)fb_plano_orden(0); fb_present_full();
    pasada();
    intel_paso("el cambio de bufer");
    (void)fb_cambio_orden(1); fb_present_full(); thread_sleep(500);
    kprint(fb_cambio_orden(-1) ? "[BANCO] intel: cambio de bufer: BIEN, en uso\n" : "[BANCO] intel: cambio de bufer: NO (el motivo, abajo)\n");
    intel_paso("el puntero por hardware");
    (void)fb_puntero_orden(1); fb_present_full(); thread_sleep(500);
    kprint(fb_puntero_orden(-1) ? "[BANCO] intel: puntero por hardware: BIEN, en uso\n" : "[BANCO] intel: puntero por hardware: NO (el motivo, abajo)\n");
    intel_estado();
    kprint("[BANCO] intel: pasada 2 de 2, CON lo que se haya podido encender\n");
    thread_sleep(2000); pasada();
    num("[BANCO] intel: puntos de la pantalla distintos del dibujo: ", fb_cambio_comprueba(), " (tiene que ser 0)\n");
    intel_paso("el plano escalado");
    if (fb_plano_orden(1)) intel_plano(0); else kprint("[BANCO] intel: plano escalado: esta pantalla no lo tiene\n");
    intel_estado();
    (void)fb_plano_orden(pla0); (void)fb_puntero_orden(pun0); (void)fb_cambio_orden(cam0); fb_present_full();
#ifdef __x86_64__
    if (pc_intel_acceso()) {                                          /* SOMA_1620_INTEL_MOTOR: lo ultimo, y con el informe ya guardado */
        static char d[1700];
        intel_paso("preguntar al panel"); (void)pn_texto(pc_intel_acceso(), d, sizeof d); kprint(d);
        intel_paso("los motores, para una orden de prueba"); (void)pc_intel_motor_prueba(d, sizeof d); kprint(d);
        intel_paso("un programa de la grafica"); (void)pc_intel_calculo_prueba(d, sizeof d); kprint(d);
        if (pc_intel_calculo_bien()) {                                /* SOMA_1624_FILTRO_GRAFICA: y el mismo tablero, con el CRT hecho por ella, cuatro segundos */
            const int fil0 = fb_filtro_orden(-1);
            intel_paso("el filtro CRT por la grafica"); (void)fb_plano_orden(1); (void)fb_filtro_orden(1); intel_plano(1); intel_estado();
            (void)fb_filtro_orden(fil0); (void)fb_plano_orden(pla0); fb_present_full();
        }
    }
#endif
    kprint("[BANCO] intel: todo como estaba\n");
}
/* arg: 0 = una pasada; 1 = compara: una con los cambios del escritorio quitados y otra con ellos, y la sonda de la grafica */
static void corre(void *arg)
{
    const int modo = (int)(uintptr_t)arg, compara = modo == 1;
    thread_sleep(1200);                                              /* que acabe la orden que lo ha pedido */
    if (gui_banco_abiertas() > 0) { orden("cerrar todo"); thread_sleep(1500); }   /* solo puede ser la Terminal (gui_banco_ajenas) */
    clip_toast_ms(modo == 2 ? "Probando la gr\303\241fica: unos cuatro minutos. No toques nada" : compara ? "Midiendo el escritorio: unos cuatro minutos. No toques nada" : "Midiendo el escritorio: minuto y medio. No toques nada", 4000);
    thread_sleep(5000);                                              /* y que el aviso se vaya antes de medir */
    kprint(BQ_MARCA " el banco del escritorio (SOMA_1601_BANCO). No toques el raton ni el teclado hasta que acabe (minuto y medio).\n");
    if (compara) {
        const int capa0 = her_capa_on, tr0 = hz_late_tr_on;
        kprint("[BANCO] compara: pasada 1 de 2, SIN los cambios del 1605 y el 1606\n");
        her_capa_on = 0; hz_late_tr_on = 0; pasada();
        her_capa_on = 1; hz_late_tr_on = 1;
        kprint("[BANCO] compara: pasada 2 de 2, CON los cambios del 1605 y el 1606\n");
        thread_sleep(3000); pasada();
        her_capa_on = capa0; hz_late_tr_on = tr0;
    } else if (modo == 2) intel();                                   /* SOMA_1619_BANCO_INTEL */
    else pasada();
    guarda();
    kprint("[BANCO] informe "); kprint(g_estado); kprint("\n");
#ifdef __x86_64__
    {                                                                /* la sonda, despues del informe: escribe en el mismo pendrive (SOMA_1613: tambien con una sola pasada) */
        gpu_sonda_guarda_async();
        for (int k = 0; k < 200 && gpu_sonda_ocupada(); k++) thread_sleep(100);
        kprint("[BANCO] sonda de la grafica: "); kprint(gpu_sonda_estado()); kprint("\n");
    }
#endif
    kprint("[BANCO] acabado\n");
    clip_toast_ms("Medida acabada y guardada en el pendrive: BANCO.TXT. Ya puedes apagar", 120000);
    g_busy = 0;
}

/* la orden: 0 = en marcha; si no, por que no. El texto va a out (y a la consola) */
/* SOMA_1605_LATIDO_TRANSLUCIDO: escritorio banco lleva X Y. Coge la ventana de delante por la barra del titulo y la lleva, como con
 * el raton, hasta que su esquina este en (X, Y) (o hasta donde el escritorio la deje). Para las pruebas que necesitan una ventana en
 * un sitio (debajo de la barra, encima de otra): no hay otra orden que mueva una ventana. Dice donde ha quedado. */
static const char *tras_palabra(const char *q) { while (*q && *q != ' ') q++; return q; }
static int lleva(const char *q, char *o, uint32_t cap)
{
    int32_t v[2] = { 0, 0 }, r[5] = { 0, 0, 0, 0, 0 }, f[5];
    for (int i = 0; i < 2; i++) { while (*q == ' ') q++; while (*q >= '0' && *q <= '9' && v[i] < 100000) v[i] = v[i] * 10 + (*q++ - '0'); }
    if (!gui_banco_listo() || !gui_banco_frente(r)) return -1;
    const int32_t x0 = r[0] + r[2] / 2, y0 = r[1] + gui_banco_titulo_alto() / 2, dx = v[0] - r[0], dy = v[1] - r[1];
    gui_banco_raton(x0, y0, 0, 0); gui_despierta(); thread_sleep(60);
    gui_banco_raton(x0, y0, 1, 0); gui_despierta(); thread_sleep(60);
    for (int k = 1; k <= 30; k++) { gui_banco_raton(x0 + dx * k / 30, y0 + dy * k / 30, 1, 0); gui_despierta(); thread_sleep(BQ_PASO_MS); }
    thread_sleep(80);
    gui_banco_raton(x0 + dx, y0 + dy, 0, 0); gui_despierta(); thread_sleep(250);
    for (int i = 0; i < 5; i++) f[i] = r[i];
    (void)gui_banco_frente(f);
    uint32_t p = 0; char *e = o;
    const char *t = "escritorio banco lleva: la ventana de delante queda en ";
    while (*t && p + 1u < cap) e[p++] = *t++;
    for (int i = 0; i < 4; i++) {
        char b[12]; int n = 0; uint32_t u = (uint32_t)(f[i] < 0 ? 0 : f[i]);
        do { b[n++] = (char)('0' + u % 10u); u /= 10u; } while (u);
        while (n && p + 1u < cap) e[p++] = b[--n];
        if (i < 3 && p + 1u < cap) e[p++] = i == 1 ? ' ' : i == 0 ? ',' : 'x';
    }
    if (p + 1u < cap) e[p++] = '\n';
    e[p] = 0;
    return 0;
}
/* SOMA_1606_CAPA_ARRASTRE: escritorio banco estira W H (coge la esquina de abajo a la derecha de la ventana de delante y la lleva hasta
 * que mida eso) y escritorio banco clic X Y (un clic en ese punto de la ventana de delante, contado desde su esquina) */
static int estira_o_clic(const char *q, int clic)
{
    int32_t v[2] = { 0, 0 }, r[5] = { 0, 0, 0, 0, 0 };
    for (int i = 0; i < 2; i++) { while (*q == ' ') q++; while (*q >= '0' && *q <= '9' && v[i] < 100000) v[i] = v[i] * 10 + (*q++ - '0'); }
    if (!gui_banco_listo() || !gui_banco_frente(r)) return -1;
    if (clic) {
        for (int k = 0; k < 3; k++) { gui_banco_raton(r[0] + v[0], r[1] + v[1], k == 1, 0); gui_despierta(); thread_sleep(70); }
        thread_sleep(150);
        return 0;
    }
    const int32_t x0 = r[0] + r[2] - 2, y0 = r[1] + r[3] - 2, dx = v[0] - r[2], dy = v[1] - r[3];
    gui_banco_raton(x0, y0, 0, 0); gui_despierta(); thread_sleep(60);
    gui_banco_raton(x0, y0, 1, 0); gui_despierta(); thread_sleep(60);
    for (int k = 1; k <= 30; k++) { gui_banco_raton(x0 + dx * k / 30, y0 + dy * k / 30, 1, 0); gui_despierta(); thread_sleep(BQ_PASO_MS); }
    thread_sleep(80);
    gui_banco_raton(x0 + dx, y0 + dy, 0, 0); gui_despierta(); thread_sleep(250);
    return 0;
}
int banco_esc_orden(const char *args, char *out, uint32_t max)
{
    const char *t;
    int r = -1;
    while (args && *args == ' ') args++;
    if (args && !g_busy && ((args[0] == 'e' && args[1] == 's' && args[2] == 't' && args[3] == 'i') || (args[0] == 'c' && args[1] == 'l'))) {   /* escritorio banco estira W H | clic X Y */
        const int clic = args[0] == 'c'; int32_t f[5] = { 0, 0, 0, 0, 0 };
        const int mal = estira_o_clic(tras_palabra(args), clic) != 0;
        (void)gui_banco_frente(f);
        kprint(mal ? "escritorio banco: no hay ninguna ventana abierta\n" : clic ? "escritorio banco clic: hecho\n" : "escritorio banco estira: la ventana de delante mide ");
        if (!mal && !clic) { kprint_dec((uint32_t)f[2]); kprint("x"); kprint_dec((uint32_t)f[3]); kprint("\n"); }
        if (out && max) out[0] = 0;
        return mal ? -1 : 0;
    }
    if (args && args[0] == 'l' && args[1] == 'l' && !g_busy) {     /* escritorio banco lleva X Y */
        static char d[96];
        if (lleva(tras_palabra(args), d, sizeof d) != 0) { const char *m = "escritorio banco lleva: no hay ninguna ventana abierta\n"; uint32_t i = 0; while (m[i] && i + 1u < sizeof d) { d[i] = m[i]; i++; } d[i] = 0; }
        kprint(d);
        uint32_t i = 0;
        if (out && max) { while (d[i] && i + 1u < max) { out[i] = d[i]; i++; } out[i] = 0; }
        return 0;
    }
    if (args && args[0] == 'e' && args[1] == 's') t = g_busy ? "escritorio banco: en marcha\n" : g_estado;   /* escritorio banco estado */
    else if (g_busy) t = "escritorio banco: ya esta en marcha; espera a que acabe\n";
    else if (!gui_banco_listo()) t = "escritorio banco: el escritorio no esta en marcha\n";
    else if (gui_banco_ajenas() > 0) t = "escritorio banco: cierra antes las ventanas abiertas (el banco no las cierra por si tienen algo sin guardar) y vuelve a pedirlo\n";
    else {
        g_busy = 1; g_estado = "en marcha";
        const int compara = args && args[0] == 'c' && args[1] == 'o', gr = args && args[0] == 'i' && args[1] == 'n';  /* escritorio banco compara | intel */
        if (thread_create("banco", corre, (void *)(uintptr_t)(gr ? 2 : compara ? 1 : 0))) { r = 0; t = gr ? "escritorio banco intel: en marcha. Unos cuatro minutos sin tocar el raton ni el teclado; prueba lo que sabe hacer la grafica, mide el escritorio sin ella y con ella y lo deja todo como estaba\n" : compara ? "escritorio banco compara: en marcha. Unos cuatro minutos sin tocar el raton ni el teclado; al acabar sale un aviso\n" : "escritorio banco: en marcha. Minuto y medio sin tocar el raton ni el teclado; al acabar dice donde ha guardado el informe\n"; }
        else { g_busy = 0; g_estado = "no se pudo lanzar"; t = "escritorio banco: no se pudo lanzar\n"; }
    }
    kprint(t); if (t[0] && t == g_estado) kprint("\n");
    uint32_t i = 0;
    if (out && max) { while (t[i] && i + 1u < max) { out[i] = t[i]; i++; } out[i] = 0; }
    return r;
}
