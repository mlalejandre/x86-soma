/* gui_capa.c: SOMA_1606_CAPA_ARRASTRE. NO se compila por separado: lo incluye src/ui/gui.c (comparte su estado).
 *
 * Mientras se arrastra (o se cambia de tamano) una ventana, lo que hay detras no cambia: el fondo, los iconos del escritorio y las
 * demas ventanas con sus sombras. Antes se volvia a pintar todo en cada movimiento. Ahora se pinta una vez, se guarda (la capa, en
 * fb.c: fb_capa_guarda) y cada fotograma siguiente repone de ella solo lo que se pinto encima en el anterior (la ventana donde
 * estaba, la barra, el dock) y pinta encima la ventana donde esta. Con ventanas translucidas la capa las lleva ya mezcladas.
 *
 * El interior de la ventana que se arrastra tampoco cambia: se guarda al pintarlo y en los fotogramas siguientes se pone en el sitio
 * nuevo. Las aplicaciones apuntan al pintarse donde caen sus botones, asi que al soltar se pinta de verdad (gui_capa_suelta).
 *
 * La capa se rehace si cambia algo de detras (la firma: que ventanas, donde, con que version), cada segundo por seguridad, y cada
 * HER_BC_MS si alguna ventana de detras es de una aplicacion que no avisa de sus cambios. No hay capa (y todo va como antes) con un
 * cajon, el panel de SOMA, un aviso del escritorio, la barra con un rotulo... ni si no hay memoria. Al acabar se suelta.
 * 'escritorio capa [on|off|comprueba [off]|reinicia]' */
int her_capa_on = 1, her_capa_comprueba;
uint32_t her_capa_stat[8];   /* fotogramas con la capa, capas pintadas, interiores reutilizados, comprobados, distintos, puntos, sin comparar, sin memoria */
int32_t her_capa_dmal[8];                                        /* la caja de la primera diferencia, y donde estaba la ventana */
static int her_capa_hay; static uint64_t her_capa_clave, her_capa_ms; static int her_capa_sinver;
static struct { uint32_t *px; size_t cap; int ok; uint32_t wid, slot, w, h, ver, gen; int conver; uint64_t t; enum app_mode app; } her_cap;   /* el interior */
static int her_capa_aparte; static uint32_t her_capa_vh;         /* comprobando: pintarlo todo; y las versiones de antes de pintar el fotograma */
static int her_capa_puesto;                                      /* 1: en pantalla hay un interior puesto de la copia, sin pintar */

static void her_capa_deja(void)
{
    if (her_capa_hay || her_cap.px) { fb_capa_suelta(); if (her_cap.px) kfree(her_cap.px); her_cap.px = 0; her_cap.cap = 0; }
    her_capa_hay = 0; her_cap.ok = 0;
}
/* 1 y la firma de todo lo que se ve detras de la ventana de arriba; 0 si ahora no puede haber capa */
static int her_capa_firma(uint64_t *k, uint64_t now)
{
    her_capa_sinver = 0;
    if (!her_capa_on || !(her_dragging || her_resizing) || her_num_windows <= 0 || her_zona_on || !her_eco_on || !her_bc_on || her_eco_verify) return 0;
    if (gui_bloqueo_activo || gui_pp_activo || hzp_abierto || hz_mov_ocultando || acc_lee_pendiente() || arr_activo()) return 0;
    if (hz_tip_on || hz_tip_borra || hz_pv_abierta || hz_dh.tipo || esc_ocupado()) return 0;
    if (her_hint_msg && now < her_hint_until) return 0;
    if (her_ans && her_ans_reveal < her_ans_len) return 0;
    uint64_t h = 0xCA9A1606ull;
    const int n = her_num_windows - 1;                           /* la de arriba no cuenta */
    h = hz_lq_mezcla(h, (uint64_t)her_num_windows << 32 | (uint64_t)her_min_count);
    h = hz_lq_mezcla(h, (uint64_t)current_app << 32 | her_windows[n].wid);
    h = hz_lq_mezcla(h, (uint64_t)fb_get_width() << 32 | fb_get_height());
    h = hz_lq_mezcla(h, (uint64_t)her_bc_gen() << 32 | (uint64_t)hz_col_previa);
    h = hz_lq_mezcla(h, (uint64_t)(uintptr_t)hz_fondo_buf);
    h = hz_lq_mezcla(h, (uint64_t)(hz_tema_claro | hz_barra_arriba << 1 | settings_active_opaque() << 2 | hz_barra_sobre() << 3 | hz_tapadas_on << 4));
    h = hz_lq_mezcla(h, (uint64_t)(uint32_t)esc_sel << 32 | (uint32_t)esc_hover);
    for (int i = 0; i <= n; ++i) {
        const struct her_win_node *w = &her_windows[i];
        uint32_t v = 0;
        if (w->cajon) return 0;
        if (i == n) break;
        const int tapada = hz_tapada_en_pila(i);
        h = hz_lq_mezcla(h, (uint64_t)w->app << 32 | w->wid);
        h = hz_lq_mezcla(h, (uint64_t)(w->max | w->col << 4 | tapada << 12) << 32 | (uint32_t)w->term_slot);
        if (tapada) continue;                                    /* no se dibuja */
        if (!hz_lq_ver(i, &v)) her_capa_sinver = 1;
        h = hz_lq_mezcla(h, (uint64_t)w->x << 32 | w->y);
        h = hz_lq_mezcla(h, (uint64_t)w->w << 32 | w->h);
        h = hz_lq_mezcla(h, v);
    }
    *k = h;
    return 1;
}
/* Lo llama la recomposicion al empezar. 0 = sin capa; 1 = hay que pintar lo de detras y guardarlo; 2 = ya repuesto de la capa */
static int her_capa_empieza(uint64_t now)
{
    uint64_t k = 0;
    if (her_capa_aparte) return 0;                               /* comprobando: se pinta todo, y la capa sigue ahi */
    if (!her_capa_firma(&k, now)) { if (!her_zona_on) her_capa_deja(); return 0; }
    if (her_capa_comprueba) her_capa_vh = her_zona_versiones();   /* antes de pintar: un aviso que caduca por reloj a mitad no es una diferencia */
    if (esc_relee(0)) her_capa_hay = 0;                          /* los archivos del escritorio cambiaron */
    if (her_capa_hay && k == her_capa_clave && now - her_capa_ms < (her_capa_sinver ? (uint64_t)HER_BC_MS : 1000u) && fb_capa_repone()) { her_capa_stat[0]++; return 2; }
    her_capa_hay = 0; her_capa_clave = k; her_capa_ms = now;
    return 1;
}
/* lo de detras ya esta pintado, sin la ventana de arriba */
static void her_capa_lista(void)
{
    her_capa_hay = fb_capa_guarda();
    if (her_capa_hay) her_capa_stat[1]++; else her_capa_stat[7]++;
}
static size_t her_cap_total(void) { return her_cap.px ? her_cap.cap : 0; }
/* el interior de la ventana de arriba, puesto de su copia donde este ahora. 1 = puesto */
static int her_capa_cuerpo_pon(const struct her_win_node *win, uint64_t now)
{
    int32_t x, y, w, h; uint32_t v = 0; const int conver = her_app_version(win->app, &v);
    if (!her_cap.ok || her_cap.wid != win->wid || her_cap.app != win->app || her_cap.slot != (uint32_t)win->term_slot || her_cap.gen != her_bc_gen() ||
        her_cap.conver != conver || her_cap.ver != v || (!conver && now - her_cap.t >= HER_BC_MS)) return 0;
    if (!her_bc_rect(win, &x, &y, &w, &h) || (uint32_t)w != her_cap.w || (uint32_t)h != her_cap.h) return 0;
    fb_blit(x, y, her_cap.px, w, h, w);
    fb_damage(x, y, w, h);
    her_capa_stat[2]++; her_capa_puesto = 1;
    return 1;
}
/* recien pintado entero (antes de redondear las esquinas): se guarda. Cambiando de tamano no serviria de nada */
static void her_capa_cuerpo_guarda(const struct her_win_node *win, uint64_t now)
{
    int32_t x, y, w, h; uint32_t v = 0; const int conver = her_app_version(win->app, &v);
    her_cap.ok = 0; her_capa_puesto = 0;
    if (her_resizing || !her_bc_app_ok(win->app) || !her_bc_rect(win, &x, &y, &w, &h)) return;
    const size_t cabe = (size_t)w * (size_t)h * 4u;
    if (cabe > her_cap.cap || !her_cap.px) {
        if (her_cap.px) kfree(her_cap.px);
        her_cap.px = (uint32_t *)kmalloc(cabe); her_cap.cap = her_cap.px ? cabe : 0;
        if (!her_cap.px) { her_capa_stat[7]++; return; }
    }
    if (!fb_read_rect(x, y, w, h, her_cap.px)) return;
    her_cap.wid = win->wid; her_cap.app = win->app; her_cap.slot = (uint32_t)win->term_slot; her_cap.w = (uint32_t)w; her_cap.h = (uint32_t)h;
    her_cap.ver = v; her_cap.conver = conver; her_cap.gen = her_bc_gen(); her_cap.t = now; her_cap.ok = 1;
}
/* al soltar la ventana: 1 si hay que recomponer ya, porque su interior estaba puesto de la copia */
static int gui_capa_suelta(void) { const int r = her_capa_puesto; her_capa_puesto = 0; return r; }

/* 'escritorio capa comprueba': el fotograma que se acaba de hacer con la capa, igual que pintandolo todo? */
static void her_capa_compara(void)
{
    const uint32_t vh = her_capa_vh;
    const struct hz_rect u = hz_area_barra(fb_get_width(), fb_get_height());   /* sin la barra: el orbe y el reloj cambian solos */
    int marcha = 0; for (int p = 0; p < HZB_N; p++) marcha |= hzb_anim[p] != 0;   /* saliendo o metiendose: va por el reloj, y entre los dos pintados corre */
    fb_present();
    uint32_t *a = fb_rect_save(u.x, u.y, u.w, u.h);
    const int puesto = her_capa_puesto;
    if (!fb_capa_aparta()) { her_capa_stat[6]++; if (a) kfree(a); return; }
    her_capa_aparte = 1; her_refresh_all_real(); her_capa_aparte = 0;
    fb_present();
    uint32_t *b = fb_rect_save(u.x, u.y, u.w, u.h);
    fb_capa_vuelve();                                            /* el siguiente parte de lo que dejo la capa, no de esto */
    her_capa_puesto = puesto;
    for (int p = 0; p < HZB_N; p++) marcha |= hzb_anim[p] != 0;
    const int32_t franja = marcha ? HZ_SOLAPA_F + 2 : 0;         /* sus curvas asoman fuera de la barra: solo entonces, esa franja no se compara */
    if (!a || !b || her_zona_versiones() != vh) her_capa_stat[6]++;
    else {
        uint32_t d = 0; int32_t c[4] = { 1 << 30, 1 << 30, -1, -1 };
        for (int32_t j = hz_barra_arriba ? franja : 0; j < u.h - (hz_barra_arriba ? 0 : franja); j++) for (int32_t i = 0; i < u.w; i++) {
            if (a[j * u.w + i] == b[j * u.w + i]) continue;
            d++; if (i < c[0]) c[0] = i;
            if (j < c[1]) c[1] = j;
            if (i > c[2]) c[2] = i;
            if (j > c[3]) c[3] = j;
        }
        her_capa_stat[3]++;
        if (d) { if (!her_capa_stat[4]) { her_capa_dmal[0] = u.x + c[0]; her_capa_dmal[1] = u.y + c[1]; her_capa_dmal[2] = c[2] - c[0] + 1; her_capa_dmal[3] = c[3] - c[1] + 1;
                                       const struct her_win_node *t = &her_windows[her_num_windows - 1]; her_capa_dmal[4] = (int32_t)t->x; her_capa_dmal[5] = (int32_t)t->y; her_capa_dmal[6] = (int32_t)t->w; her_capa_dmal[7] = (int32_t)t->h; } her_capa_stat[4]++; her_capa_stat[5] += d; }
    }
    if (a) kfree(a);
    if (b) kfree(b);
}
/* SOMA_1610_ARRASTRE_LISO: un barrido de mentira para las pruebas en QEMU (escritorio liso simula): 1112 lineas en 16670 us, como el panel
 * del T480s, y la misma espera que src/arch/x86_64/barrido.c */
static uint64_t cpu_tsc_us(void) { return tsc_ticks_per_ms ? tmp_tsc() * 1000u / tsc_ticks_per_ms : timer_get_uptime_ms() * 1000u; }
static uint32_t liso_linea(void) { return (uint32_t)((cpu_tsc_us() % 16670u) * 1112u / 16670u); }
static uint32_t liso_simulado(int32_t y0, int32_t y1)
{
    const uint64_t t0 = cpu_tsc_us();
    for (;;) {
        const int32_t l = (int32_t)liso_linea();
        if (l < y0 || l >= y1 || cpu_tsc_us() - t0 > 25000u) break;
        const uint32_t falta = (uint32_t)(y1 - l) * 15u;
        if (falta > 2500u) thread_sleep(falta / 1000u - 1u); else __asm__ volatile ("" ::: "memory");
    }
    return (uint32_t)(cpu_tsc_us() - t0);
}
static uint32_t (*liso_de_verdad)(int32_t, int32_t); static int liso_sim;
void gui_liso_simula(int on)
{
    if (on && !liso_sim) { liso_de_verdad = fb_barrido_espera; fb_barrido_espera = liso_simulado; liso_sim = 1; }
    else if (!on && liso_sim) { fb_barrido_espera = liso_de_verdad; liso_sim = 0; }
}
/* para 'escritorio banco' y 'escritorio capa': lo que ocupan ahora la capa y el interior guardado */
size_t gui_capa_memoria(void) { return fb_capa_bytes() + her_cap_total(); }
