/* SOMA_1063_OBS_WIFI: la fuente Wi-Fi del Observatorio (lo incluye iwl.c, comparte su estado). Ver obs_radio.h.
 *
 * El gestor (mgr_thread) lanza un barrido pasivo tras otro y no espera a que acabe con el cerrojo cogido: el fin llega como un aviso
 * mas, asi que con la red puesta los datos siguen saliendo entre canal y canal. Cada baliza que entra por rx_mpdu, de un barrido o
 * del router al que se esta conectado, va a un anillo que vacia el Observatorio. Cualquier otra cosa que pida la persona (buscar,
 * conectar, desconectar) corta antes el barrido. */
#define OBS_RN 512u
static struct obs_wifi_ev obs_r[OBS_RN];
static volatile uint32_t obs_cab, obs_cola;                              /* escribe la cabeza quien tiene io_lock; la cola, el lector */
static volatile int obs_on, obs_red;
static uint8_t obs_sc_foco; static uint32_t obs_barridos_foco;          /* SOMA_1074_OBS_FOCO: ese barrido es de los cortos; cuantos van */
static int obs_sc, obs_malos; static uint8_t obs_sc_red;                 /* barrido en curso; fallos seguidos; ese barrido va con la red puesta */
static uint64_t obs_t0, obs_sig; static uint32_t obs_barridos, obs_fallos, obs_balizas, obs_perdidas, obs_dura;
static const char *obs_porque = "";
/* SOMA_1078_OBS_REPASO: un barrido entero con la red puesta tarda 10 s y deja oir cada router de otro canal una vez cada 17 s: poco para
 * situarlo. Tras uno entero, tres de cada cuatro miran solo los canales con routers; midiendo un punto del recorrido, todos, y seguidos */
static uint8_t obs_medir, obs_entero;
static void obs_canal_oido(uint8_t c)
{
    for (uint32_t i = 0; i < obs_oc_n; i++) if (obs_oc[i] == c) return;
    for (uint32_t j = 0; j < sizeof scan_chans; j++) if (scan_chans[j] == c) { if (obs_oc_n < sizeof obs_oc) obs_oc[obs_oc_n++] = c; return; }
}

static void obs_baliza(const uint8_t *bssid, const char *ssid, uint8_t canal, uint8_t seg, int a, int b, int tx, const uint8_t *f, uint32_t n)
{
    if (!obs_on || (a <= -128 && b <= -128)) return;
    obs_balizas++;
    obs_canal_oido(canal);                                               /* SOMA_1078_OBS_REPASO */
    if (obs_cab - obs_cola >= OBS_RN) { obs_perdidas++; return; }
    struct obs_wifi_ev *e = &obs_r[obs_cab % OBS_RN];
    e->t_ms = timer_get_uptime_ms(); mcpy(e->bssid, bssid, 6); e->canal = canal; e->seg = seg;
    e->a = (int8_t)a; e->b = (int8_t)b; e->tx = (int8_t)tx;
    int i = 0; for (; i < 32 && ssid[i]; i++) e->ssid[i] = ssid[i];
    e->ssid[i] = 0;
    /* SOMA_1068_OBS_METADATOS: lo demas que dice de si misma (f: la trama entera; los elementos empiezan en el byte 36) */
    obs_wmeta_lee(f + 36, n - 36, &e->m);
    e->m.intervalo = (uint16_t)(f[32] | f[33] << 8); e->m.gp2 = last_phy_gp2;
    for (int k = 7; k >= 0; k--) e->m.tsf = e->m.tsf << 8 | f[24 + k];
    __asm__ volatile ("" ::: "memory");
    obs_cab++;
}
int iwl_obs_lee(struct obs_wifi_ev *e)
{
    if (obs_cola == obs_cab) return 0;
    __asm__ volatile ("" ::: "memory");
    *e = obs_r[obs_cola % OBS_RN];
    __asm__ volatile ("" ::: "memory");
    obs_cola++;
    return 1;
}

/* cortar el barrido en curso (con io_lock cogido): SCAN_ABORT_UMAC y esperar su aviso de fin */
static void obs_corta(void)
{
    if (!obs_sc) return;
    obs_sc = 0; obs_sig = timer_get_uptime_ms() + 1000;
    if (!st.up || scan_done) return;
    uint8_t c[8]; mzero(c, sizeof c);                                    /* uid 0, sin mas */
    if (send_cmd(0x0E, 1, c, sizeof c, 500)) return;
    uint64_t fin = timer_get_uptime_ms() + 1500;
    while (!scan_done && timer_get_uptime_ms() < fin) { rx_handle(); if (r32(CSR_INT) & (INT_SW_ERR | INT_HW_ERR)) return; thread_sleep(5); }
}
/* el firmware se paro: si fue barriendo con la red puesta, no se vuelve a intentar asi */
static void obs_firmware_parado(void)
{
    if (!obs_sc) return;
    obs_sc = 0; obs_fallos++; obs_sig = timer_get_uptime_ms() + 15000;
    if (obs_sc_red) { obs_red = 0; obs_porque = "Se par\303\263 al barrer: solo oye tu router"; }
}
/* el barrido que toca: 0 entero, 1 solo lo enfocado (SOMA_1074_OBS_FOCO: tres de estos y uno entero), 2 solo los canales con routers */
static int obs_toca_corto(void)
{
    int repaso = obs_entero && obs_oc_n;                                  /* SOMA_1078_OBS_REPASO: antes hace falta uno entero */
    if (obs_medir && repaso) return 2;
    if (obs_foco_n) return (obs_barridos & 15) == 15 ? 0 : 1;             /* SOMA_1080_OBS_ARREGLOS: con foco, casi siempre lo enfocado */
    return (obs_barridos & 3) != 3 && repaso ? 2 : 0;
}
/* en cada vuelta del gestor */
static void obs_paso(uint64_t now)
{
    if (obs_sc) {
        if (scan_done) {
            obs_sc = 0; obs_malos = 0; obs_barridos++; obs_dura = (uint32_t)(now - obs_t0); obs_sig = now + (obs_sc_red ? 4000 : 500);
            if (!obs_sc_foco) obs_entero = 1;                             /* SOMA_1078_OBS_REPASO */
            if (obs_sc_foco) { if (obs_sc_foco == 1) obs_barridos_foco++; obs_sig = now + (obs_medir ? 500 : obs_sc_red ? 1000 : 100); }   /* SOMA_1074_OBS_FOCO: el corto molesta poco: se repite enseguida */
        }
        else if (!obs_on) { lock(); obs_corta(); unlock(); }
        else if (now - obs_t0 > 25000) {
            lock(); obs_corta(); unlock();
            obs_fallos++; obs_sig = now + 10000;
            if (++obs_malos >= 2 && obs_sc_red) { obs_red = 0; obs_porque = "No acaba de barrer: solo oye tu router"; }
        }
        return;
    }
    if (!obs_on || !st.up || wifi_off || connecting || need_restart || scanning || req_scan || now < obs_sig) return;
    int red = cn.state == W_UP;
    if (red && !obs_red) return;                                         /* conectada: bastan las balizas de su router */
    lock();
    obs_foco_ya = (uint8_t)obs_toca_corto();
    int r = !red && fresh_fw() ? -10 : scan_manda(red);
    obs_sc_foco = obs_foco_ya; obs_foco_ya = 0;                           /* las busquedas de siempre (para conectarse) siguen siendo enteras */
    unlock();
    if (r) {
        obs_fallos++; obs_malos++; obs_sig = now + 10000;
        if (red && obs_malos >= 2) { obs_red = 0; obs_porque = "No deja barrer conectada: solo oye tu router"; }
        return;
    }
    obs_sc = 1; obs_sc_red = (uint8_t)red; obs_t0 = now;
}

void iwl_obs_canales(const uint8_t *c, int n)
{
    uint8_t l[8]; int k = 0;
    for (int i = 0; c && i < n && k < 8; i++) for (uint32_t j = 0; j < sizeof scan_chans; j++) if (scan_chans[j] == c[i]) { int ya = 0; for (int q = 0; q < k; q++) ya |= l[q] == c[i]; if (!ya) l[k++] = c[i]; break; }
    for (int i = 0; i < k; i++) obs_foco[i] = l[i];
    obs_foco_n = (uint8_t)k;
    if (k && !obs_sc) obs_sig = 0;                                        /* SOMA_1080_OBS_ARREGLOS: sin esperar la pausa que quedaba */
}
void iwl_obs_pon(int on, int con_red)
{
    if (on && !obs_on) { obs_cola = obs_cab; obs_malos = 0; obs_sig = 0; obs_entero = 0; obs_oc_n = 0; obs_medir = 0; }
    if (con_red && !obs_red) { obs_porque = ""; obs_malos = 0; }
    obs_red = con_red; obs_on = on;
}
void iwl_obs_medir(int on) { obs_medir = (uint8_t)(on != 0); }          /* SOMA_1078_OBS_REPASO */
void iwl_obs_estado(struct obs_wifi_estado *o)
{
    mzero(o, sizeof *o);
    o->presente = st.dev_id != 0; o->lista = st.up; o->activo = obs_on; o->barriendo = obs_sc;
    o->asociada = cn.state == W_UP; o->con_red = obs_red;
    o->foco = obs_foco_n; o->barridos_foco = obs_barridos_foco; o->canales = obs_oc_n;
    o->barridos = obs_barridos; o->fallos = obs_fallos; o->balizas = obs_balizas; o->perdidas = obs_perdidas; o->dura_ms = obs_dura;
    if (o->asociada) mcpy(o->bssid, cn.bssid, 6);
    o->porque = obs_porque;
    if (!o->presente) o->porque = "No hay tarjeta Wi-Fi compatible";
    else if (wifi_off) o->porque = "Desactivado en Ajustes";
    else if (!st.up) o->porque = "Poni\303\251ndose en marcha\342\200\246";
}
/* "wifi observa [segundos]": prueba de la fuente sin abrir el Observatorio */
static void obs_orden(const char *seg)
{
    uint32_t s = 0; while (*seg >= '0' && *seg <= '9' && s < 1000) s = s * 10 + (uint32_t)(*seg++ - '0');
    if (s < 5) s = 20;
    if (s > 120) s = 120;
    if (obs_on) { kprint("wifi: el Observatorio ya esta escuchando\n"); return; }
    if (!st.dev_id) { kprint("wifi: no hay tarjeta\n"); return; }
    kprint("wifi: escuchando "); kprint_dec(s); kprint(" s (solo escucha: no se envia nada)\n");
    uint32_t b0 = obs_balizas, n0 = obs_barridos, f0 = obs_fallos;
    static struct { uint8_t id[6]; char ssid[33]; uint8_t canal; int8_t a, b; uint32_t n; struct obs_wmeta m; } v[48]; int nv = 0;
    iwl_obs_pon(1, 1);
    uint64_t fin = timer_get_uptime_ms() + s * 1000u;
    while (timer_get_uptime_ms() < fin) {
        struct obs_wifi_ev e;
        while (iwl_obs_lee(&e)) {
            int k = 0; while (k < nv) { int ig = 1; for (int i = 0; i < 6; i++) if (v[k].id[i] != e.bssid[i]) ig = 0; if (ig) break; k++; }
            if (k == nv) { if (nv >= 48) continue; nv++; mcpy(v[k].id, e.bssid, 6); v[k].n = 0; v[k].ssid[0] = 0; }
            if (e.ssid[0]) mcpy((uint8_t *)v[k].ssid, (const uint8_t *)e.ssid, 33);
            v[k].canal = e.canal; v[k].a = e.a; v[k].b = e.b; v[k].n++; v[k].m = e.m;
        }
        thread_sleep(100);
    }
    iwl_obs_pon(0, 0);
    for (int k = 0; k < nv; k++) {
        kprint("  "); for (int i = 0; i < 6; i++) { kprint_hex8(v[k].id[i]); if (i < 5) kprint(":"); }
        kprint("  canal "); kprint_dec(v[k].canal); kprint("  antenas ");
        if (v[k].a == -128) kprint("--"); else { kprint("-"); kprint_dec((uint32_t)-v[k].a); }
        kprint(" / "); if (v[k].b == -128) kprint("--"); else { kprint("-"); kprint_dec((uint32_t)-v[k].b); }
        kprint(" dBm  balizas "); kprint_dec(v[k].n); kprint("  "); kprint(v[k].ssid[0] ? v[k].ssid : "(nombre oculto)"); kprint("\n");
        const struct obs_wmeta *m = &v[k].m;                            /* SOMA_1068_OBS_METADATOS: lo que dice de si misma */
        kprint("      "); if (m->gen) { kprint("Wi-Fi "); kprint_dec(m->gen); } else kprint("Wi-Fi antiguo");
        kprint(", "); kprint_dec(m->ancho); kprint(" MHz"); if (m->flujos) { kprint(", "); kprint_dec(m->flujos); kprint(" flujos"); }
        if (m->clientes != 0xFFFF) { kprint("; "); kprint_dec(m->clientes); kprint(" clientes"); }
        if (m->hay_carga) { kprint("; canal ocupado "); kprint_dec(m->ocup * 100u / 255u); kprint(" %"); }
        { uint64_t s2 = m->tsf / 1000000u; kprint("; encendido "); kprint_dec((uint32_t)(s2 / 86400)); kprint(" d "); kprint_dec((uint32_t)(s2 % 86400 / 3600)); kprint(" h "); kprint_dec((uint32_t)(s2 % 3600 / 60)); kprint(" min"); }
        if (m->pais[0]) { kprint("; "); kprint(m->pais); }
        if (m->hay_chip && obs_chip_nombre(m->chip)[0]) { kprint("; radio "); kprint(obs_chip_nombre(m->chip)); }
        if (m->fab[0]) { kprint("; "); kprint(m->fab); } if (m->modelo[0]) { kprint(" "); kprint(m->modelo); } if (m->aparato[0]) { kprint(" \""); kprint(m->aparato); kprint("\""); }
        kprint("\n");
    }
    if (obs_foco_n || obs_barridos_foco) { kprint("wifi: foco en "); kprint_dec(obs_foco_n); kprint(" canales; barridos cortos hasta ahora: "); kprint_dec(obs_barridos_foco); kprint("\n"); }   /* SOMA_1074_OBS_FOCO */
    kprint("wifi: "); kprint_dec((uint32_t)nv); kprint(" emisores, "); kprint_dec(obs_balizas - b0); kprint(" balizas, "); kprint_dec(obs_barridos - n0); kprint(" barridos (el ultimo, ");
    kprint_dec(obs_dura); kprint(" ms), "); kprint_dec(obs_fallos - f0); kprint(" fallos"); if (obs_porque[0]) { kprint("; "); kprint(obs_porque); } kprint("\n");
}
