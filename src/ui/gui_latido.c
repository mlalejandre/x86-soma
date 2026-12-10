/* gui_latido.c: SOMA_545_LATIDO_QUIETO. NO se compila por separado: lo incluye src/ui/gui.c (comparte su estado).
 *
 * El latido del escritorio (gui.c) recompone la pantalla entera a su ritmo: fondo, sombras, marcos, el cuerpo de cada ventana (de
 * su copia guardada si la aplicacion tiene version y no ha cambiado, SOMA_519) y la barra. Con las ventanas quietas lo unico que
 * cambia de un latido a otro es la barra (el orbe pequeno, la hora). Este archivo calcula una firma de todo lo demas que decide el
 * dibujo; si es la misma que la del ultimo latido completo, el latido solo vuelve a pintar la barra, que ya guarda su propia copia
 * (SOMA_480) y se dibuja encima de todo. El resultado en pantalla es el mismo.
 *
 * No hay firma (y el latido es completo, como antes) si alguna ventana es de una aplicacion sin version (su contenido puede cambiar
 * sin avisar), con transparencia, mientras se arrastra o se cambia el tamano, con un aviso en pantalla que caduca, con el panel de
 * SOMA abierto, con la pantalla de bloqueo o el asistente, o si la copia de las ventanas esta apagada ('escritorio eco off'). Cada
 * segundo hay ademas un latido completo de seguridad (cada 4 s con todo quieto mas de 10 s, SOMA_681). 'escritorio latido on|off' lo enciende o lo apaga y dice cuantos latidos
 * fueron solo de la barra. */
int hz_lq_on = 1;
static uint64_t hz_lq_clave_ant;
static int hz_lq_valida;
static uint64_t hz_lq_completo_ms;
uint32_t hz_lq_stat[2];                                      /* latidos solo de la barra, latidos completos */
static int hz_lq_quieto;                                     /* SOMA_560_ESCRITORIO_ESPERA: 1 si el ultimo latido fue solo de la barra */

static uint64_t hz_lq_mezcla(uint64_t h, uint64_t v)
{
    h ^= v + 0x9E3779B97F4A7C15ull + (h << 6) + (h >> 2);
    return h * 0x100000001B3ull;
}

/* 1 y la firma en *k si el escritorio se puede describir con ella; 0 si el latido tiene que ser completo */
static int hz_lq_firma(uint64_t *k, uint64_t now)
{
    if (!hz_lq_on || !her_eco_on || !her_bc_on || her_eco_verify) return 0;
    if (her_dragging || her_resizing || mouse_left_held()) return 0;
    if (gui_bloqueo_activo || gui_pp_activo || hzp_abierto || hz_mov_ocultando) return 0;
    if (settings_opacity() < 100) return 0;
    if (her_hint_msg && now < her_hint_until) return 0;
    if (her_ans && her_ans_reveal < her_ans_len) return 0;  /* la respuesta de SOMA aun se esta mostrando */
    uint64_t h = 0x5EED5A1Cull;
    h = hz_lq_mezcla(h, (uint64_t)her_num_windows);
    h = hz_lq_mezcla(h, (uint64_t)her_min_count);
    h = hz_lq_mezcla(h, (uint64_t)current_app);
    h = hz_lq_mezcla(h, (uint64_t)(uint32_t)mouse_x << 32 | (uint32_t)mouse_y);
    h = hz_lq_mezcla(h, (uint64_t)console_kbd_events());
    h = hz_lq_mezcla(h, (uint64_t)her_bc_gen());
    h = hz_lq_mezcla(h, (uint64_t)fb_get_width() << 32 | fb_get_height());
    h = hz_lq_mezcla(h, (uint64_t)(uintptr_t)hz_fondo_buf);
    h = hz_lq_mezcla(h, (uint64_t)(hz_tema_claro | hz_barra_arriba << 1 | settings_active_opaque() << 2));
    for (int i = 0; i < her_num_windows; ++i) {
        const struct her_win_node *w = &her_windows[i];
        uint32_t v;
        /* SOMA_552_NAVEGADOR_QUIETO: el navegador tiene version pero no copia de su ventana (seria de varios MiB): en los latidos
         * completos se sigue dibujando entero, y en los de solo la barra no hace falta */
        if (w->cajon || (!her_bc_app_ok(w->app) && w->app != APP_WEB_BROWSER) || !her_app_version(w->app, &v)) return 0;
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
    hz_lq_clave_ant = k; hz_lq_valida = ok; hz_lq_completo_ms = now;
    hz_lq_stat[1]++;
    return 0;
}
