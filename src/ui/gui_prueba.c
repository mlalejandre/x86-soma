/* gui_prueba.c: SOMA_489_HZ_UNICO: la prueba de ventanas ('escritorio prueba [n]'), antes al final de gui_orbe_frente.c (el orbe al
 * frente, que se ha quitado con el escritorio clasico). NO se compila por separado: lo incluye src/ui/gui.c. */
/* SOMA_220_PRUEBA: 'escritorio prueba [n]' abre, pinta, minimiza y cierra n veces cada aplicacion y compara la memoria del
 * nucleo antes y despues. Se ejecuta en el hilo del escritorio (la orden solo deja la peticion y espera el resultado). */
static volatile int gui_stress_n, gui_stress_done;
static char *gui_stress_out; static uint32_t gui_stress_max;
static void her_stress_put(uint32_t *p, const char *t) { while (*t && *p + 1 < gui_stress_max) gui_stress_out[(*p)++] = *t++; gui_stress_out[*p] = 0; }
static void her_stress_num(uint32_t *p, int64_t v)
{
    char b[24]; int n = 0; int neg = v < 0; uint64_t u = neg ? (uint64_t)(-v) : (uint64_t)v;
    do { b[n++] = (char)('0' + u % 10u); u /= 10u; } while (u && n < 22);
    if (neg) b[n++] = '-';
    char o[24]; int m = 0; while (n) o[m++] = b[--n]; o[m] = 0; her_stress_put(p, o);
}
/* SOMA_542_PRUEBA_DUENOS: la prueba compara el monticulo entero antes y despues, y lo que reservaba otra aplicacion en segundo plano
 * mientras tanto (el navegador al terminar de cargar despues de cerrar su ventana: 3,9 MiB) se le apuntaba a la que se estaba
 * probando. Ahora se descuenta lo que cambia la memoria de las OTRAS aplicaciones y de las descargas del navegador (cada bloque
 * lleva su dueno, mem.c); lo del sistema y del escritorio se sigue contando, porque una aplicacion puede reservar a su nombre. */
static uint64_t her_dueno_a[256], her_dueno_b[256];
static void her_duenos_antes(void) { kheap_owner_usage(her_dueno_a, 0); }
static int64_t her_duenos_ajeno(enum app_mode app)                /* bytes netos de las demas aplicaciones desde her_duenos_antes */
{
    kheap_owner_usage(her_dueno_b, 0);
    int64_t s = 0;
    for (int o = 0; o < 255; ++o) {
        if (o == ACCT_APP0 + (int)app || (o < ACCT_APP0 && o != ACCT_WEB)) continue;
        s += (int64_t)her_dueno_b[o] - (int64_t)her_dueno_a[o];
    }
    return s;
}
static void her_stress_ajeno(uint32_t *p, int64_t aj);           /* abajo */
static int64_t her_stress_open_d;                               /* memoria con la ventana abierta respecto a antes de abrirla */
static int her_stress_cycle(enum app_mode app, uint32_t cw, uint32_t ch)
{
    int before = her_num_windows;
    size_t u0 = 0, f0 = 0, u1 = 0, f1 = 0; kheap_stats(&u0, &f0);
    her_open_app(app, cw, ch);
    if (her_num_windows != before + 1) return 0;
    int idx = her_num_windows - 1;
    her_refresh_all();                                          /* que la aplicacion se dibuje (algunas reservan al pintar) */
    kheap_stats(&u1, &f1); her_stress_open_d = (int64_t)u1 - (int64_t)u0;
    her_minimize_window(idx);
    for (int i = her_min_count - 1; i >= 0; --i)
        if (her_minimized[i].app == app) { her_kill_minimized(i); return 1; }
    return 0;
}
/* SOMA_542_PRUEBA_DUENOS: si otras aplicaciones han cambiado su memoria mas de 64 KiB durante la medida, se dice (no cuenta) */
static void her_stress_ajeno(uint32_t *p, int64_t aj)
{
    if (aj <= 65536 && aj >= -65536) return;
    her_stress_put(p, " (otras aplicaciones "); her_stress_put(p, aj >= 0 ? "+" : ""); her_stress_num(p, aj / 1024); her_stress_put(p, " KiB, no cuenta)");
}
static void her_stress_run(int n, uint32_t cw, uint32_t ch)
{
    static const enum app_mode apps[] = { APP_NOTEPAD, APP_IMAGE_VIEWER, APP_PDF, APP_FILE_MANAGER, APP_PAINT, APP_CODER_APP,
                                          APP_TERMINAL_SHELL, APP_SYSMON, APP_SETTINGS, APP_WEB_BROWSER };
    uint32_t p = 0; int bad = 0;
    her_stress_put(&p, "Prueba de ventanas: "); her_stress_num(&p, n); her_stress_put(&p, " aperturas y cierres por aplicacion\n");
    for (unsigned a = 0; a < sizeof apps / sizeof apps[0]; ++a) {
        if (her_num_windows >= HER_MAX_WINDOWS - 1) { her_stress_put(&p, "  (no quedan ventanas libres: cierra alguna)\n"); break; }
        int pin = 0;                                            /* con una ventana ya abierta, las demas usan las instancias 2+ */
        if (her_multi_app(apps[a])) { int b = her_num_windows; her_open_app(apps[a], cw, ch); pin = her_num_windows == b + 1; }
        her_stress_cycle(apps[a], cw, ch);                      /* calentamiento: cajones que se reservan una sola vez */
        size_t u0 = 0, f0 = 0, u1 = 0, f1 = 0; kheap_stats(&u0, &f0);
        her_duenos_antes();                                     /* SOMA_542_PRUEBA_DUENOS */
        int ok = 0;
        for (int k = 0; k < n; ++k) ok += her_stress_cycle(apps[a], cw, ch);
        kheap_stats(&u1, &f1);
        int64_t aj = her_duenos_ajeno(apps[a]);
        if (pin) {
            int w = her_find_window(apps[a]);
            if (w >= 0) { her_minimize_window(w); for (int i = her_min_count - 1; i >= 0; --i) if (her_minimized[i].app == apps[a]) { her_kill_minimized(i); break; } }
        }
        int64_t d = (int64_t)u1 - (int64_t)u0 - aj;             /* SOMA_542_PRUEBA_DUENOS: sin lo de otras aplicaciones */
        int leak = d > 4096;
        bad |= leak || ok != n;
        her_stress_put(&p, "  "); her_stress_put(&p, gui_app_title((int)apps[a]));
        her_stress_put(&p, ": "); her_stress_num(&p, ok); her_stress_put(&p, "/"); her_stress_num(&p, n);
        her_stress_put(&p, " ciclos | abierta +"); her_stress_num(&p, her_stress_open_d / 1024); her_stress_put(&p, " KiB | al final ");
        her_stress_put(&p, d >= 0 ? "+" : ""); her_stress_num(&p, d); her_stress_put(&p, " B");
        her_stress_ajeno(&p, aj);
        her_stress_put(&p, leak ? "  <- NO VUELVE\n" : ok != n ? "  <- NO SE ABRIO\n" : "  ok\n");
    }
    int hc = kheap_check();
    her_stress_put(&p, "  integridad del heap: "); her_stress_put(&p, hc == 0 ? "correcta\n" : "DANADA\n");
    her_stress_put(&p, (bad || hc) ? "RESULTADO: revisar las lineas marcadas\n" : "RESULTADO: correcto (la memoria vuelve a su valor)\n");
}
