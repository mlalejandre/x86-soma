/* gui_latido.c: SOMA_545_LATIDO_QUIETO. NO se compila por separado: lo incluye src/ui/gui.c (comparte su estado).
 *
 * El latido del escritorio (gui.c) recompone la pantalla entera a su ritmo: fondo, sombras, marcos, el cuerpo de cada ventana (de
 * su copia guardada si la aplicacion tiene version y no ha cambiado, SOMA_519) y la barra. Con las ventanas quietas lo unico que
 * cambia de un latido a otro es la barra (el orbe pequeno, la hora). Este archivo calcula una firma de todo lo demas que decide el
 * dibujo; si es la misma que la del ultimo latido completo, el latido solo vuelve a pintar la barra, que ya guarda su propia copia
 * (SOMA_480) y se dibuja encima de todo. El resultado en pantalla es el mismo.
 *
 * No hay firma (y el latido es completo, como antes) si alguna ventana es de una aplicacion sin version (su contenido puede cambiar
 * sin avisar), mientras se arrastra o se cambia el tamano, con un aviso en pantalla que caduca, con el panel de
 * SOMA abierto, con la pantalla de bloqueo o el asistente, o si la copia de las ventanas esta apagada ('escritorio eco off'). Cada
 * segundo hay ademas un latido completo de seguridad (cada 4 s con todo quieto mas de 10 s, SOMA_681). 'escritorio latido on|off' lo enciende o lo apaga y dice cuantos latidos
 * fueron solo de la barra. */
int hz_lq_on = 1;
static uint64_t hz_lq_clave_ant;
static int hz_lq_valida;
static uint64_t hz_lq_completo_ms;
uint32_t hz_lq_stat[2];                                      /* latidos solo de la barra, latidos completos */
static int hz_lq_quieto;                                     /* SOMA_560_ESCRITORIO_ESPERA: 1 si el ultimo latido fue solo de la barra */
static uint32_t hz_lq_arriba_wid, hz_lq_arriba_ver; static int hz_lq_arriba_ok;   /* SOMA_801_LATIDO_JUSTO */
uint32_t hz_lq_stat_dir;
const char *hz_lq_porque, *hz_lq_dir_porque;
uint32_t hz_lq_fallo[7];                                      /* SOMA_801: por que la ventana de arriba no estaba al dia (las veces) */
/* 0 sin firma del ultimo latido, 1 otra ventana arriba, 2 el dock, 3 sin firma ahora, 4 cambio algo mas, 5 la firma con la version de
 * ahora no sale */                                     /* SOMA_801: por que el ultimo latido no pudo tener firma (0 = la tuvo) */                                     /* SOMA_801: veces que la ventana de arriba se pinto sola y no hizo falta recomponer */

/* SOMA_807_RECOMPONER_ZONA: la version de cada ventana en el ultimo latido completo (o recompuesto por zona) */
static uint32_t hz_lq_vwid[HER_MAX_WINDOWS], hz_lq_vver[HER_MAX_WINDOWS]; static int hz_lq_vn;
static int hz_lq_zona_ok; static uint64_t hz_lq_zona_clave;     /* la firma del ultimo latido completo, antes de que este la cambie */
static int hz_lq_vver_de(uint32_t wid, uint32_t *v) { for (int i = 0; i < hz_lq_vn; ++i) if (hz_lq_vwid[i] == wid) { *v = hz_lq_vver[i]; return 1; } return 0; }
/* SOMA_1029_JUEGO_FLUIDO: la version con la que cuenta la ventana i en el latido.
 * - Tapada del todo por otra opaca, lo que cambie dentro no se ve: siempre la misma (antes, un navegador trabajando detras de un juego
 *   maximizado hacia recomponer el escritorio en cada latido, y no hay copia de su ventana: se dibujaba entera para nada).
 * - El navegador a la vista pero detras (SOMA lo maneja, una pagina con animacion): como mucho 10 veces por segundo, y 2 con un juego delante.
 *   Su reloj es suyo: nadie lo mira, y cada dibujo entero le costaba un cuadro o mas al juego, que se pinta en este mismo hilo. */
static int hz_lq_cubierta(int i)
{
    const struct her_win_node *w = &her_windows[i];
    if (hz_tapada_en_pila(i)) return 1;
    for (int j = i + 1; j < her_num_windows; ++j) {
        const struct her_win_node *q = &her_windows[j];
        if (q->cajon || hz_tapada_en_pila(j) || (settings_opacity() < 100 && !(j == her_num_windows - 1 && settings_active_opaque()))) continue;
        if (q->x <= w->x && q->y <= w->y && q->x + q->w >= w->x + w->w && q->y + q->h >= w->y + w->h) return 1;
    }
    return 0;
}
static uint32_t hz_lq_web_wid, hz_lq_web_ver; static uint64_t hz_lq_web_ms;
static int hz_lq_ver(int i, uint32_t *v)
{
    const struct her_win_node *w = &her_windows[i];
    if (i == her_num_windows - 1) return her_app_version(w->app, v);
    if (hz_lq_cubierta(i)) { *v = 0; return 1; }
    if (w->app != APP_WEB_BROWSER) return her_app_version(w->app, v);
    uint64_t now = timer_get_uptime_ms(); uint32_t cada = current_app == APP_MEGADRIVE && md_app_sincro() ? 500u : 100u;
    if (hz_lq_web_wid != w->wid || now - hz_lq_web_ms >= cada) { if (!her_app_version(w->app, &hz_lq_web_ver)) return 0; hz_lq_web_wid = w->wid; hz_lq_web_ms = now; }
    *v = hz_lq_web_ver; return 1;
}
static void hz_lq_vguarda(void)
{
    hz_lq_vn = 0;
    for (int i = 0; i < her_num_windows && hz_lq_vn < HER_MAX_WINDOWS; ++i) { uint32_t v; if (hz_lq_ver(i, &v)) { hz_lq_vwid[hz_lq_vn] = her_windows[i].wid; hz_lq_vver[hz_lq_vn] = v; hz_lq_vn++; } }
}
static uint64_t hz_lq_mezcla(uint64_t h, uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h * 0x100000001B3ull;
}

/* SOMA_801_LATIDO_JUSTO: el raton en la firma. Lo que el escritorio dibuja segun donde esta el raton (los botones del titulo, las
 * pestanas de una pila, la barra, el aviso de Deshacer) cae fuera del cuerpo de las ventanas; dentro, cada aplicacion se repinta ella
 * sola cuando cambia algo bajo el raton. Asi que, con el raton dentro del cuerpo de la ventana de arriba en ese punto, la firma dice
 * "dentro de tal ventana" y no el punto exacto: moverlo por dentro ya no recompone el escritorio entero cada 33 ms */
static uint64_t hz_lq_raton(void)
{
    int32_t mx = g_mouse_x_s, my = g_mouse_y_s;
    /* SOMA_1607_RITMO: dentro de la barra que va encima de las ventanas, tampoco: lo que cambia alli con el raton (el resaltado, el rotulo)
     * va en la firma de la barra y lo repinta ella (hz_barra_late); el rotulo que se va, lo borra su tic */
    if (!hz_dh_vivo() && hz_barra_sobre() && !hz_pv_abierta && hz_raton_barra(mx, my, 0)) return 0xBA44000000000000ull;
    if (!hz_dh_vivo()) for (int i = her_num_windows - 1; i >= 0; --i) {
        const struct her_win_node *w = &her_windows[i];
        if (hz_tapada_en_pila(i)) continue;
        if (mx < (int32_t)w->x || my < (int32_t)w->y || mx >= (int32_t)(w->x + w->w) || my >= (int32_t)(w->y + w->h)) continue;
        int32_t cx = (int32_t)HER_CLI_X(w->x), cy = (int32_t)HER_CLI_Y(w->y);
        if (mx >= cx && my >= cy && mx < cx + (int32_t)HER_CLI_W(w->w) && my < cy + (int32_t)HER_CLI_H(w->h))
            return 0xC0E7000000000000ull | (uint64_t)w->wid;
        break;                                               /* en su marco: el punto exacto */
    }
    return (uint64_t)(uint32_t)mouse_x << 32 | (uint32_t)mouse_y;
}
/* 1 y la firma en *k si el escritorio se puede describir con ella; 0 si el latido tiene que ser completo. SOMA_801: con sust, la
 * ventana sust_wid cuenta con la version sust_ver (la que tenia en el ultimo latido completo) */
static int hz_lq_firma_(uint64_t *k, uint64_t now, int sust, uint32_t sust_wid, uint32_t sust_ver);
/* SOMA_801: para escritorio latido: donde esta el raton y como lo cuenta la firma (0 = el punto exacto; si no, la ventana) */
uint32_t hz_lq_raton_info(int32_t *x, int32_t *y) { *x = g_mouse_x_s; *y = g_mouse_y_s; uint64_t r = hz_lq_raton(); return (r >> 48) == 0xC0E7u ? (uint32_t)r : 0; }
static int hz_lq_firma(uint64_t *k, uint64_t now) { return hz_lq_firma_(k, now, 0, 0, 0); }
static int hz_lq_firma_(uint64_t *k, uint64_t now, int sust, uint32_t sust_wid, uint32_t sust_ver)
{
    if (!hz_lq_on || !her_eco_on || !her_bc_on || her_eco_verify) { hz_lq_porque = "apagado"; return 0; }
    /* SOMA_949_MONTAJE_AGIL: mover el cabezal o un clip dentro de Montaje lo pinta el sola en cada movimiento: con el boton apretado
     * ahi, el latido tampoco tiene que recomponer el escritorio 10 veces por segundo */
    if (her_dragging || her_resizing || (mouse_left_held() && !(current_app == APP_MONTAJE && montaje_gui_arrastrando()))) { hz_lq_porque = "arrastrando"; return 0; }
    if (gui_bloqueo_activo || gui_pp_activo || hzp_abierto || hz_mov_ocultando) { hz_lq_porque = gui_bloqueo_activo ? "bloqueo" : gui_pp_activo ? "primeros pasos" : hzp_abierto ? "panel de SOMA" : "apartando"; return 0; }
    /* SOMA_803_LATIDO_TRANSPARENTE: con transparencia tambien hay firma (antes no: cada latido recomponia todas las ventanas, aunque
     * nada cambiara). La ventana activa se mezcla al volcar con el fondo guardado en la ultima recomposicion (fb_tr), que no cambia si
     * no cambia nada de la firma; las de detras se mezclan al recomponer. La opacidad y "la activa opaca" van en la firma (her_bc_gen) */
    if (her_hint_msg && now < her_hint_until) { hz_lq_porque = "aviso en pantalla"; return 0; }
    if (her_ans && her_ans_reveal < her_ans_len) { hz_lq_porque = "respuesta de SOMA"; return 0; }  /* la respuesta de SOMA aun se esta mostrando */
    hz_lq_porque = 0;
    uint64_t h = 0x5EED5A1Cull;
    h = hz_lq_mezcla(h, (uint64_t)her_num_windows);
    h = hz_lq_mezcla(h, (uint64_t)her_min_count);
    h = hz_lq_mezcla(h, (uint64_t)current_app);
    h = hz_lq_mezcla(h, hz_lq_raton());                     /* SOMA_801_LATIDO_JUSTO (antes, el punto exacto siempre) */
    h = hz_lq_mezcla(h, (uint64_t)console_kbd_events());
    h = hz_lq_mezcla(h, (uint64_t)her_bc_gen() | (uint64_t)clip_toast_firma() << 32);   /* SOMA_951: al irse un aviso, lo de debajo en el acto */
    h = hz_lq_mezcla(h, (uint64_t)fb_get_width() << 32 | fb_get_height());
    h = hz_lq_mezcla(h, (uint64_t)(uintptr_t)hz_fondo_buf);
    h = hz_lq_mezcla(h, (uint64_t)(hz_tema_claro | hz_barra_arriba << 1 | settings_active_opaque() << 2));
    for (int i = 0; i < her_num_windows; ++i) {
        const struct her_win_node *w = &her_windows[i];
        uint32_t v;
        /* SOMA_552_NAVEGADOR_QUIETO: el navegador tiene version pero no copia de su ventana (seria de varios MiB): en los latidos
         * completos se sigue dibujando entero, y en los de solo la barra no hace falta */
        if (w->cajon || (!her_bc_app_ok(w->app) && w->app != APP_WEB_BROWSER && !(i < her_num_windows - 1 && hz_lq_cubierta(i))) || !hz_lq_ver(i, &v)) { hz_lq_porque = w->cajon ? "un cajon de la barra" : gui_app_title((int)w->app); return 0; }   /* SOMA_801: el motivo, para escritorio latido */
        if (sust == 1 && w->wid == sust_wid) v = sust_ver;  /* SOMA_801_LATIDO_JUSTO */
        if (sust == 2 && !hz_lq_vver_de(w->wid, &v)) { hz_lq_porque = "ventana nueva"; return 0; }   /* SOMA_807: todas con su version de entonces */
        h = hz_lq_mezcla(h, (uint64_t)w->app << 32 | w->wid);
        h = hz_lq_mezcla(h, (uint64_t)w->term_slot << 32 | v);
        h = hz_lq_mezcla(h, (uint64_t)w->x << 32 | w->y);
        h = hz_lq_mezcla(h, (uint64_t)w->w << 32 | w->h);
        h = hz_lq_mezcla(h, (uint64_t)(w->max | w->col << 4 | hz_tapada_en_pila(i) << 12));
    }
    *k = h;
    return 1;
}

/* Lo llama el latido (gui.c). 1 = basta con la barra; 0 = latido completo (y se recuerda la firma con la que se dibuja). */
static int hz_lq_basta_barra(uint64_t now)
{
    uint64_t k = 0;
    int ok = hz_lq_firma(&k, now);
    /* SOMA_681_QUIETA: el latido completo de seguridad, cada segundo mientras algo cambia; con todo quieto mas de 10 s, cada 4 s
     * (cada uno recompone el escritorio entero, ~20 ms: en reposo era un 2 % de CPU) */
    static uint64_t ult_cambio;
    if (!(ok && hz_lq_valida && k == hz_lq_clave_ant)) ult_cambio = now;
    uint64_t seguro = now - ult_cambio > 10000u ? 4000u : 1000u;
    if (ok && hz_lq_valida && k == hz_lq_clave_ant && now - hz_lq_completo_ms < seguro) { hz_lq_stat[0]++; hz_lq_quieto = 1; return 1; }
    /* SOMA_561_HILOS_AVISADOS: el latido completo de seguridad de cada segundo (con la misma firma) no es que algo cambie */
    hz_lq_quieto = ok && hz_lq_valida && k == hz_lq_clave_ant;
    hz_lq_zona_ok = hz_lq_valida; hz_lq_zona_clave = hz_lq_clave_ant;   /* SOMA_807: para hz_lq_zona (las versiones, tras recomponer) */
    hz_lq_clave_ant = k; hz_lq_valida = ok; hz_lq_completo_ms = now;
    hz_lq_stat[1]++;
    hz_lq_arriba_ok = 0;                                    /* SOMA_801: la ventana de arriba y su version en este latido completo */
    if (ok && her_num_windows > 0) { const struct her_win_node *t = &her_windows[her_num_windows - 1]; uint32_t v;
                                     if (her_app_version(t->app, &v)) { hz_lq_arriba_wid = t->wid; hz_lq_arriba_ver = v; hz_lq_arriba_ok = 1; } }
    return 0;
}
/* SOMA_801_LATIDO_JUSTO: la ventana de arriba se acaba de pintar entera ella sola (un clic, la rueda, su tic, un cuadro del juego):
 * su contenido ya esta en pantalla. Antes, como su version habia cambiado, el latido siguiente recomponia el escritorio entero y la
 * volvia a pintar: cada cambio de la Juegoteca o cada cuadro de un juego costaba dos pintados de su ventana y una recomposicion.
 * Ahora, si eso es lo unico que cambio desde el ultimo latido completo (la firma con su version de entonces es la misma) y el dock no
 * cae encima de ella (es lo unico que el latido pinta sobre las ventanas despues de ellas, fuera de la barra), la firma se pone al
 * dia: el latido siguiente pinta solo la barra, y lo que hay en pantalla es lo mismo que si hubiera recompuesto. */
static void hz_lq_arriba_pintada(uint64_t now)
{
    if (!hz_lq_valida || !hz_lq_arriba_ok || her_num_windows <= 0) { hz_lq_dir_porque = "sin firma del ultimo latido"; hz_lq_fallo[0]++; return; }
    const struct her_win_node *t = &her_windows[her_num_windows - 1];
    uint32_t v; uint64_t ka, kn;
    if (t->wid != hz_lq_arriba_wid || !her_app_version(t->app, &v)) { hz_lq_dir_porque = "otra ventana arriba"; hz_lq_fallo[1]++; return; }
    if (dock_pisa(t)) { hz_lq_dir_porque = "el dock cae encima"; hz_lq_fallo[2]++; return; }
    if (hz_barra_pisa(t)) { hz_lq_dir_porque = "la barra cae encima"; hz_lq_fallo[2]++; return; }   /* SOMA_938_BARRA_ESCONDIDA */
    /* SOMA_803_LATIDO_TRANSPARENTE: translucida, la ventana que se pinta sola deja en el bufer la mezcla a medias (fb_tr la rehace solo
     * donde cambia el valor, y con las esquinas redondeadas; diferencias de 1 o 2 tonos): el latido siguiente la recompone entera, como
     * antes. Con transparencia, solo se ahorra el latido cuando de verdad no cambio nada */
    /* SOMA_808_MEZCLA_JUSTA: ahora lo que se pinta sola se mezcla siempre al volcar (fb_tr_fuerza) y las esquinas van antes que la
     * mezcla (SOMA_807): queda igual que recomponiendo. Solo si no cupo en la lista de lo recien pintado, el latido siguiente entero */
    if (settings_opacity() < 100 && !settings_active_opaque() && !fb_tr_fuerza_ok()) { hz_lq_dir_porque = "transparencia"; hz_lq_fallo[6]++; return; }
    if (!hz_lq_firma_(&ka, now, 1, t->wid, hz_lq_arriba_ver)) { hz_lq_dir_porque = hz_lq_porque ? hz_lq_porque : "sin firma"; hz_lq_fallo[3]++; return; }
    if (ka != hz_lq_clave_ant) { hz_lq_dir_porque = "cambio algo mas"; hz_lq_fallo[4]++; return; }   /* cambio algo mas: latido completo */
    if (!hz_lq_firma(&kn, now)) { hz_lq_fallo[5]++; return; }
    hz_lq_dir_porque = 0;
    hz_lq_clave_ant = kn; hz_lq_arriba_ver = v; hz_lq_stat_dir++;
    for (int i = 0; i < hz_lq_vn; ++i) if (hz_lq_vwid[i] == t->wid) hz_lq_vver[i] = v;   /* SOMA_807 */
}

/* SOMA_807_RECOMPONER_ZONA: el latido no basta con la barra. Si lo unico que cambio desde el ultimo latido completo son las versiones de
 * algunas ventanas (su contenido: un radar que gira, el Monitor, una descarga), basta con recomponer lo que ocupan esas ventanas: la
 * firma con las versiones de entonces es la de entonces. 1 y la zona (la union de esas ventanas) si se puede; 0 si hay que recomponer
 * entero (algo mas cambio, o la zona seria casi toda la pantalla). La llama el latido justo despues de hz_lq_basta_barra */
static int hz_lq_zona(uint64_t now, int32_t *zx, int32_t *zy, int32_t *zw, int32_t *zh)
{
    uint64_t k0 = 0;
    if (!hz_lq_zona_ok || !hz_lq_valida) return 0;
    if (!hz_lq_firma_(&k0, now, 2, 0, 0) || k0 != hz_lq_zona_clave) return 0;   /* algo mas que las versiones */
    int32_t x0 = 1 << 30, y0 = 1 << 30, x1 = -1, y1 = -1; int n = 0;
    for (int i = 0; i < her_num_windows; ++i) {
        const struct her_win_node *w = &her_windows[i]; uint32_t v, va;
        if (hz_tapada_en_pila(i) || !hz_lq_ver(i, &v) || !hz_lq_vver_de(w->wid, &va) || v == va) continue;
        if ((int32_t)w->x < x0) x0 = (int32_t)w->x;
        if ((int32_t)w->y < y0) y0 = (int32_t)w->y;
        if ((int32_t)(w->x + w->w) > x1) x1 = (int32_t)(w->x + w->w);
        if ((int32_t)(w->y + w->h) > y1) y1 = (int32_t)(w->y + w->h);
        n++;
    }
    if (!n) return 0;
    int64_t a = (int64_t)(x1 - x0) * (y1 - y0), pant = (int64_t)fb_get_width() * fb_get_height();
    if (a * 10 > pant * 6) return 0;                             /* mas de un 60 % de la pantalla: entera */
    *zx = x0; *zy = y0; *zw = x1 - x0; *zh = y1 - y0;
    return 1;
}
/* SOMA_807: la ventana wid se acaba de recomponer en su zona (el Monitor tapado, cada segundo): para el latido, al dia */
static void hz_lq_ventana_al_dia(uint32_t wid)
{
    uint64_t k = 0; int i, j = -1;
    for (i = 0; i < her_num_windows; ++i) if (her_windows[i].wid == wid) break;
    if (i >= her_num_windows || !hz_lq_valida) return;
    for (int q = 0; q < hz_lq_vn; ++q) if (hz_lq_vwid[q] == wid) j = q;
    uint32_t v; if (j < 0 || !hz_lq_ver(i, &v)) return;
    uint32_t va = hz_lq_vver[j];
    if (!hz_lq_firma_(&k, timer_get_uptime_ms(), 2, 0, 0) || k != hz_lq_clave_ant) return;   /* antes estaba al dia con las de entonces */
    hz_lq_vver[j] = v;
    if (!hz_lq_firma_(&k, timer_get_uptime_ms(), 2, 0, 0)) { hz_lq_vver[j] = va; return; }
    hz_lq_clave_ant = k;
}
