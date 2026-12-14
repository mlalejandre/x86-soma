/* SOMA_400_PRIMEROS_PASOS: el asistente de primeros pasos. Se incluye en gui.c despues de gui_bloqueo.c (usa blq_guarda_nueva y
 * el mismo fondo que la pantalla de bloqueo). La logica pura esta en primeros_logica.h.
 *
 * - Se abre solo en el primer arranque de un SOMA sin configurar (ningun archivo de pp_ya_configurado), salvo en un arranque de
 *   prueba (QEMU con opt/soma/cmds, openurl, selftest, url o sin_asistente). Despues, con la orden `primeros_pasos`.
 * - Pasos: bienvenida, teclado (se guarda en /etc/teclado.conf y se aplica al arrancar), contrasena de la sesion (activa el
 *   llavero) y resumen. Todos se pueden saltar ("Ahora no" o Esc) y se puede volver atras.
 * - Teclado: Intro sigue, Esc sale, flechas izquierda/derecha o Tab cambian la opcion, RePag vuelve atras. Raton: clic en todo. */
#include "primeros_logica.h"
#if defined(__x86_64__)
#include "fwcfg.h"
#include "iwl.h"      /* SOMA_401_PRIMEROS_RED */
#include "wpa.h"
#endif
#include "netif.h"
#include "llm_proto.h"  /* SOMA_402_PRIMEROS_IA */
#include "memoria.h"    /* SOMA_403_PRIMEROS_MEMORIA */
#include "hora.h"
#include "zona.h"
#if defined(__x86_64__)
#include "voz_sys.h"
#endif

volatile int gui_pp_req;                       /* 1 = abrir (la orden primeros_pasos); lo atiende el bucle del escritorio */
volatile int gui_pp_activo;                    /* SOMA_406_ASISTENTE: en pantalla (la ayuda no se pinta encima) */
static int pp_mirado;                          /* ya se decidio si se abre solo en este encendido */

static int pp_existe(const char *ruta) { return vfs_size(ruta) >= 0; }
static int pp_automatico(void)
{
#if defined(__x86_64__)
    /* SOMA_540_FWCFG_UNA_VEZ: la respuesta se guarda la primera vez. El bucle del escritorio la pregunta en cada vuelta mientras no
     * se ha abierto Inicio (gui.c) y en QEMU con una entrada de prueba eso era recorrer el directorio de fw_cfg por E/S de puertos
     * unas mil veces por segundo. Lo que trae fw_cfg no cambia mientras la maquina esta encendida. */
    static int visto = -1;
    if (visto >= 0) return visto;
    static const char *const n[] = { "opt/soma/sin_asistente", "opt/soma/cmds", "opt/soma/openurl", "opt/soma/selftest", "opt/soma/url", 0 };
    visto = 0;
    for (int i = 0; n[i]; i++) if (fwcfg_open(n[i])) { visto = 1; break; }
    return visto;
#else
    return 1;                                  /* aarch64: sin fw_cfg no se distingue una prueba: solo con la orden */
#endif
}

/* ---------------------------------------------------------------- dibujo */
#define PP_ACC   0x0038BDF8u
#define PP_OK    0x0086EFACu
#define PP_TXT   0x00F8FAFCu
#define PP_DIM   0x0094A3B8u

struct pp_estado { int paso, sel, hay_clave, clave_nueva, teclado_tocado; char prueba[64]; uint32_t np; int32_t mx, my;
                  /* SOMA_401_PRIMEROS_RED */
                  struct pp_red redes[PP_RED_FILAS]; int nredes, rsel, rpw; char clave[65]; uint32_t nclave; char rmsg[96]; uint64_t rbusca;
                  /* SOMA_402_PRIMEROS_IA */
                  int ia_fase, ia_tipo, ia_nube, ia_ok, ia_msel, ia_nmod; char ia_txt[LLM_KEY_MAX]; uint32_t ia_ntxt; char ia_msg[220];
                  /* SOMA_403_PRIMEROS_MEMORIA */
                  int me_cargada, me_activa, me_ingesta, me_motor, me_foco; char me_url[80]; uint32_t me_nurl;
                  int de_cargada, de_zona, de_zona0, de_reloj, de_leer, de_foco;
};

/* ---------------------------------------------------------------- SOMA_401_PRIMEROS_RED: estado de la conexion y WiFi */
static void pp_centro(int32_t cx, int32_t y, const char *s, int px, uint32_t col, int bold, int maxw);
static void pp_ip_txt(char *o, uint32_t cap)
{
    uint32_t p = 0;
    for (int i = 0; i < 4; i++) {
        uint32_t v = net_ip[i]; char d[4]; int n = 0;
        do { d[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 3);
        while (n && p + 1 < cap) o[p++] = d[--n];
        if (i < 3 && p + 1 < cap) o[p++] = '.';
    }
    o[p < cap ? p : cap - 1] = 0;
}
static int pp_igual(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static void pp_cat(char *o, uint32_t cap, const char *s) { uint32_t p = 0; while (o[p]) p++; while (*s && p + 1 < cap) o[p++] = *s++; o[p] = 0; }
/* SOMA_487_HZ_PRIMEROS: los nombres de las zonas (src/core/zona.c, protegido) van sin tildes; en pantalla se ponen. Solo palabras enteras. */
static void pp_tildes(char *s, uint32_t cap)
{
    static const char *const par[][2] = {
        { "Espana", "Espa\303\261a" }, { "Dublin", "Dubl\303\255n" }, { "Paris", "Par\303\255s" }, { "Berlin", "Berl\303\255n" }, { "Turquia", "Turqu\303\255a" },
        { "Moscu", "Mosc\303\272" }, { "Africa", "\303\201frica" }, { "Sudafrica", "Sud\303\241frica" }, { "montana", "monta\303\261a" }, { "pacifico", "pac\303\255fico" },
        { "Angeles", "\303\201ngeles" }, { "Mexico", "M\303\251xico" }, { "Cancun", "Canc\303\272n" }, { "Centroamerica", "Centroam\303\251rica" }, { "Panama", "Panam\303\241" },
        { "Republica", "Rep\303\272blica" }, { "Bogota", "Bogot\303\241" }, { "Peru", "Per\303\272" }, { "Hawai", "Haw\303\241i" },
        { "Asuncion", "Asunci\303\263n" }, { "Japon", "Jap\303\263n" }, { "Pekin", "Pek\303\255n" }, { "Teheran", "Teher\303\241n" }, { "Paquistan", "Pakist\303\241n" },
    };
    char t[160]; uint32_t n = 0, i = 0;
    while (s[i] && n + 1 < sizeof t) {
        int hecho = 0;
        if (i == 0 || !((s[i - 1] >= 'a' && s[i - 1] <= 'z') || (s[i - 1] >= 'A' && s[i - 1] <= 'Z'))) {
            for (uint32_t k = 0; k < sizeof par / sizeof par[0] && !hecho; ++k) {
                uint32_t l = 0; while (par[k][0][l] && s[i + l] == par[k][0][l]) ++l;
                char d = s[i + l];
                if (!par[k][0][l] && !((d >= 'a' && d <= 'z') || (d >= 'A' && d <= 'Z'))) {
                    for (const char *r = par[k][1]; *r && n + 1 < sizeof t; ++r) t[n++] = *r;
                    i += l; hecho = 1;
                }
            }
        }
        if (!hecho) t[n++] = s[i++];
    }
    t[n] = 0;
    for (uint32_t k = 0; k + 1 < cap && k <= n; ++k) { s[k] = t[k]; if (!t[k]) break; }
    if (cap) s[cap - 1] = 0;
}
/* 2 = con internet (enlace e IP), 1 = conectando, 0 = sin conexion. `txt` dice cual. */
static int pp_red_estado(char *txt, uint32_t cap)
{
    const struct netif_ops *a = netif_active();
    int link = a && a->link ? a->link() : 0, ip = net_ip[0] | net_ip[1] | net_ip[2] | net_ip[3];
    txt[0] = 0;
#if defined(__x86_64__)
    struct iwl_wifi_status w; iwl_wifi_status(&w);
    if (w.present && w.connecting) { pp_cat(txt, cap, "Conectando a "); pp_cat(txt, cap, w.ssid); pp_cat(txt, cap, "..."); return 1; }
#endif
    if (!a || !link || !ip) { pp_cat(txt, cap, "Sin conexi\303\263n"); return 0; }
    const char *n = a->name ? a->name : "";
    if (n[0] == 'w') {
        pp_cat(txt, cap, "WiFi");
#if defined(__x86_64__)
        if (w.ssid[0]) { pp_cat(txt, cap, " \302\267 "); pp_cat(txt, cap, w.ssid); }
#endif
    } else pp_cat(txt, cap, n[0] == 'u' ? "M\303\263vil por USB" : "Cable");
    char ipt[20]; pp_ip_txt(ipt, sizeof ipt);
    pp_cat(txt, cap, " \302\267 conectado ("); pp_cat(txt, cap, ipt); pp_cat(txt, cap, ")");   /* SOMA_487_HZ_PRIMEROS: sin «IP» suelto */
    return 2;
}
/* refresca la lista de redes (x86_64 con tarjeta) */
static void pp_red_lista(struct pp_estado *e)
{
    e->nredes = 0;
#if defined(__x86_64__)
    struct iwl_wifi_status w; iwl_wifi_status(&w);
    if (!w.present || !w.enabled) return;
    int n = 0; const struct iwl_bss *bl = iwl_bss_list(&n);
    static struct pp_red in[IWL_MAX_BSS];
    if (n > IWL_MAX_BSS) n = IWL_MAX_BSS;
    for (int i = 0; i < n; i++) {
        int k = 0; while (k < 32 && bl[i].ssid[k]) { in[i].ssid[k] = bl[i].ssid[k]; k++; } in[i].ssid[k] = 0;
        in[i].rssi = bl[i].rssi; in[i].sec = bl[i].sec; in[i].guardada = in[i].ssid[0] ? iwl_wifi_is_saved(in[i].ssid) : 0;
    }
    e->nredes = pp_redes_ordena(in, n, e->redes, PP_RED_FILAS);
#endif
    if (e->rsel >= e->nredes) e->rsel = e->nredes ? e->nredes - 1 : 0;
}
static void pp_red_busca(struct pp_estado *e)
{
    e->rbusca = timer_get_uptime_ms();
#if defined(__x86_64__)
    struct iwl_wifi_status w; iwl_wifi_status(&w);
    if (w.present && w.enabled && w.ready && !w.scanning && !w.connecting) (void)iwl_wifi_request_scan();
#endif
    (void)e;
}
/* Conectar a la red elegida (con la clave escrita si hace falta). */
static void pp_red_conecta(struct pp_estado *e)
{
    if (e->rsel < 0 || e->rsel >= e->nredes) return;
#if defined(__x86_64__)
    const struct pp_red *r = &e->redes[e->rsel];
    int abierta = r->sec == SEC_OPEN;
    if (!abierta && !r->guardada && !e->rpw) { e->rpw = 1; e->nclave = 0; e->clave[0] = 0; e->rmsg[0] = 0; return; }
    if (iwl_wifi_request_connect(r->ssid, e->rpw && e->nclave ? e->clave : 0, 1) == 0) { e->rmsg[0] = 0; pp_cat(e->rmsg, sizeof e->rmsg, "Conectando..."); }
    else { e->rmsg[0] = 0; pp_cat(e->rmsg, sizeof e->rmsg, "No se pudo pedir la conexi\303\263n: la tarjeta est\303\241 ocupada."); }
    kprint("[PRIMEROS PASOS] conectar a la WiFi\n");
#endif
    for (uint32_t i = 0; i < sizeof e->clave; i++) e->clave[i] = 0;
    e->nclave = 0; e->rpw = 0;
}
static int pp_red_filas_visibles(uint32_t w, uint32_t h)
{
    struct pp_rect b = pp_boton(w, h, 0); int n = 0;
    while (n < PP_RED_FILAS && pp_fila_red(w, h, n).y + 40 <= b.y - 8) n++;
    return n;
}
static void pp_red_dibuja(uint32_t w, uint32_t h, const struct pp_estado *e, struct pp_rect t, int32_t cx, int32_t ty)
{
    pp_centro(cx, ty, "Conexi\303\263n a internet", 26, PP_TXT, 1, t.w - 60);
    char st[120]; int s = pp_red_estado(st, sizeof st);
    int32_t sy = ty + 44;                                                  /* la tarjeta del estado */
    fb_fill_rrect_aa(t.x + 32, sy, t.w - 64, 42, 10, 0xFF0F172Au);
    fb_fill_rrect_aa(t.x + 48, sy + 15, 12, 12, 6, s == 2 ? 0xFF22C55Eu : s == 1 ? 0xFFF59E0Bu : 0xFF64748Bu);
    her_ay_txt(t.x + 72, sy + 4, 34, st, t.w - 120, 15, s == 2 ? PP_OK : PP_TXT, 1);
    int vis = pp_red_filas_visibles(w, h);
#if defined(__x86_64__)
    struct iwl_wifi_status wi; iwl_wifi_status(&wi);
    if (!wi.present || !wi.enabled) {
        pp_centro(cx, pp_fila_red(w, h, 0).y + 8, wi.present ? "La WiFi est\303\241 desactivada (Ajustes > Redes)." : "Este equipo no tiene WiFi: con cable o m\303\263vil por USB funciona igual.", 14, PP_DIM, 0, t.w - 60);
        return;
    }
    if (e->rpw && e->rsel < e->nredes) {                                   /* la clave de la red elegida */
        struct pp_rect f0 = pp_fila_red(w, h, 0), f1 = pp_fila_red(w, h, 1);
        char l[80]; l[0] = 0; pp_cat(l, sizeof l, "Clave de "); pp_cat(l, sizeof l, e->redes[e->rsel].ssid);
        her_ay_txt(f0.x, f0.y + 4, 32, l, f0.w, 15, PP_TXT, 1);
        fb_fill_rrect_aa(f1.x, f1.y, f1.w, 44, 10, 0xFF0B1220u);
        fb_stroke_rrect_aa(f1.x, f1.y, f1.w, 44, 10, 0xFF38BDF8u);
        uint32_t np = e->nclave > 40u ? 40u : e->nclave;
        for (uint32_t i = 0; i < np; i++) fb_fill_rrect_aa(f1.x + 16 + (int32_t)i * 14, f1.y + 17, 10, 10, 5, 0xFFE2E8F0u);
        fb_fill_rect((uint32_t)(f1.x + 16 + (int32_t)np * 14), (uint32_t)(f1.y + 12), 2, 20, PP_ACC);
        pp_centro(cx, f1.y + 56, "Intro: conectar  \302\267  Esc: volver a la lista", 13, PP_DIM, 0, t.w - 60);
        return;
    }
    if (!e->nredes) {
        pp_centro(cx, pp_fila_red(w, h, 0).y + 8, wi.scanning || !wi.ready ? "Buscando redes WiFi..." : "No se ve ninguna red WiFi.", 14, PP_DIM, 0, t.w - 60);
        return;
    }
    for (int i = 0; i < e->nredes && i < vis; i++) {
        struct pp_rect f = pp_fila_red(w, h, i);
        const struct pp_red *r = &e->redes[i];
        int conectada = wi.state == IWL_W_UP && pp_igual(wi.ssid, r->ssid), sel = i == e->rsel;
        fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 10, sel ? 0xFF0C2A3Fu : (pp_dentro(f, e->mx, e->my) ? 0xFF172033u : 0xFF0F172Au));
        if (sel) fb_stroke_rrect_aa(f.x, f.y, f.w, f.h, 10, 0xFF38BDF8u);
        int b = pp_barras(r->rssi);
        for (int k = 0; k < 4; k++)
            fb_fill_rect((uint32_t)(f.x + 16 + k * 6), (uint32_t)(f.y + 26 - k * 4), 4, (uint32_t)(6 + k * 4), k < b ? (conectada ? 0x0022C55Eu : PP_ACC) : 0x00334155u);
        her_ay_txt(f.x + 52, f.y + 3, 34, r->ssid, f.w - 260, 15, PP_TXT, sel || conectada);
        const char *et = conectada ? "conectada" : r->guardada ? "guardada" : r->sec == SEC_OPEN ? "abierta" : wpa_sec_name(r->sec);
        her_ay_txt(f.x + f.w - 190, f.y + 3, 34, et, 180, 13, conectada ? PP_OK : PP_DIM, 0);
    }
#else
    (void)vis; (void)e;
    pp_centro(cx, pp_fila_red(w, h, 0).y + 8, "En la Raspberry Pi la WiFi se configura con la orden wifi.", 14, PP_DIM, 0, t.w - 60);
#endif
    if (e->rmsg[0]) pp_centro(cx, pp_boton(w, h, 0).y - 26, e->rmsg, 13, PP_DIM, 0, t.w - 60);
}

static void pp_fondo(uint32_t w, uint32_t h)
{
    fb_reset_clip();
    for (uint32_t y = 0; y < h; y += 4u) {                               /* el degradado de la pantalla de bloqueo */
        uint32_t t = y * 24u / (h ? h : 1u);
        fb_fill_rect(0, y, w, y + 4u <= h ? 4u : h - y, (0x0Bu + t / 3u) << 16 | (0x12u + t / 2u) << 8 | (0x20u + t));
    }
}
static void pp_centro(int32_t cx, int32_t y, const char *s, int px, uint32_t col, int bold, int maxw)
{
    int tw = her_ay_w(s, px, bold); if (maxw > 0 && tw > maxw) tw = maxw;
    her_ay_txt(cx - tw / 2, y, px + 12, s, maxw, px, col, bold);
}
static void pp_pinta_boton(struct pp_rect r, const char *s, int primario, int encima)
{
    uint32_t fondo = primario ? (encima ? 0xFF0EA5E9u : 0xFF0284C7u) : (encima ? 0xFF1E293Bu : 0xFF0F172Au);
    fb_fill_rrect_aa(r.x, r.y, r.w, r.h, r.h / 2, fondo);
    if (!primario) fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, r.h / 2, 0xFF334155u);
    pp_centro(r.x + r.w / 2, r.y + (r.h - 26) / 2, s, 15, PP_TXT, 1, r.w - 16);
}
static void pp_opcion_dibuja(struct pp_rect r, const char *grande, const char *titulo, const char *sub, int elegida, int encima)
{
    fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 14, elegida ? 0xFF0C2A3Fu : (encima ? 0xFF172033u : 0xFF0F172Au));
    fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, 14, elegida ? 0xFF38BDF8u : 0xFF334155u);
    if (elegida) fb_stroke_rrect_aa(r.x + 1, r.y + 1, r.w - 2, r.h - 2, 13, 0xFF38BDF8u);
    pp_centro(r.x + r.w / 2, r.y + 14, grande, 40, elegida ? PP_ACC : PP_TXT, 1, r.w - 20);
    pp_centro(r.x + r.w / 2, r.y + 78, titulo, 17, PP_TXT, 1, r.w - 20);
    pp_centro(r.x + r.w / 2, r.y + 106, sub, 13, PP_DIM, 0, r.w - 20);
}
static void pp_cursor(int32_t x, int32_t y)
{
    for (int32_t i = 0; i < 16; i++) {                                    /* flecha: borde oscuro y relleno blanco */
        int32_t ancho = i < 11 ? i + 1 : 16 - i;
        fb_fill_rect((uint32_t)x, (uint32_t)(y + i), (uint32_t)(ancho + 1), 1, 0x00000000u);
        if (ancho > 1) fb_fill_rect((uint32_t)(x + 1), (uint32_t)(y + i), (uint32_t)(ancho - 1), 1, 0x00FFFFFFu);
    }
}
static void pp_progreso(struct pp_rect t, int paso)
{
    int n = pp_npasos(), ip = pp_indice(paso);
    int32_t ancho = t.w - 250, x0 = t.x + 60, y = t.y + 34;
    for (int i = 0; i < n; i++) {
        const char *nom = pp_nombre(pp_orden[i]);
        int32_t x = x0 + i * ancho / (n - 1);
        if (i < n - 1) fb_fill_rect((uint32_t)x, (uint32_t)y, (uint32_t)(ancho / (n - 1)), 2, i < ip ? 0x0038BDF8u : 0x00334155u);
        fb_fill_rrect_aa(x - 7, y - 6, 14, 14, 7, i <= ip ? 0xFF38BDF8u : 0xFF334155u);
        if (i == ip) fb_stroke_rrect_aa(x - 11, y - 10, 22, 22, 11, 0xFF38BDF8u);
        her_ay_txt(x - her_ay_w(nom, 11, 0) / 2, y + 12, 20, nom, 0, 11, i == ip ? PP_TXT : PP_DIM, 0);
    }
}
static void pp_lineas(int32_t cx, int32_t y, const char *const *l, int maxw)
{
    for (int i = 0; l[i]; i++) pp_centro(cx, y + i * 26, l[i], 15, PP_DIM, 0, maxw);
}

/* ---------------------------------------------------------------- SOMA_402_PRIMEROS_IA: donde esta el modelo de IA */
static const int pp_nubes[3] = { LLM_CLAUDE, LLM_OPENAI, LLM_GEMINI };
static struct llm_conf pp_ia_c;                        /* copia de trabajo (se guarda en /etc/llm.conf en cada paso) */
static char pp_ia_buf[4096]; static const char *pp_ia_mod[PP_MODELOS_MAX];
static volatile int pp_ia_ocupado, pp_ia_hecho, pp_ia_trabajo, pp_ia_n, pp_ia_bien; static uint32_t pp_ia_ms;
static char pp_ia_resp[200], pp_ia_err[200];
static void pp_ia_hilo(void *arg)
{
    (void)arg;
    if (pp_ia_trabajo == 1) {                                             /* los modelos del proveedor elegido */
        int n = llm_list_models(pp_ia_buf, sizeof pp_ia_buf);
        pp_ia_n = n; pp_ia_bien = n >= 0;
    } else {                                                              /* la prueba de siempre (la de Ajustes > IA) */
        uint64_t t0 = timer_get_uptime_ms();
        pp_ia_bien = llm_chat("Responde unicamente con estas tres palabras: SOMA TEST OK", pp_ia_resp, sizeof pp_ia_resp, 60000);
        pp_ia_ms = (uint32_t)(timer_get_uptime_ms() - t0);
    }
    if (!pp_ia_bien) { uint32_t i = 0; while (llm_last_error[i] && i + 1 < sizeof pp_ia_err) { pp_ia_err[i] = llm_last_error[i]; i++; } pp_ia_err[i] = 0; }
    pp_ia_hecho = 1; pp_ia_ocupado = 0;
    thread_exit();
}
static void pp_ia_lanza(struct pp_estado *e, int trabajo)
{
    if (pp_ia_ocupado) return;
    if (llm_conf_save(&pp_ia_c) != 0) { e->ia_msg[0] = 0; pp_cat(e->ia_msg, sizeof e->ia_msg, "(no se pudo guardar /etc/llm.conf) "); }
    pp_ia_trabajo = trabajo; pp_ia_hecho = 0; pp_ia_ocupado = 1; pp_ia_err[0] = 0;
    if (!thread_create("primeros_ia", pp_ia_hilo, 0)) { pp_ia_ocupado = 0; e->ia_msg[0] = 0; pp_cat(e->ia_msg, sizeof e->ia_msg, "No se pudo crear el hilo de la prueba."); }
}
static void pp_ia_entra(struct pp_estado *e)
{
    pp_ia_c = *llm_conf_get();
    e->ia_fase = PPF_TIPO; e->ia_msg[0] = 0;
    e->ia_tipo = pp_ia_c.prov == LLM_SOMA ? PPI_EQUIPO : pp_ia_c.prov == LLM_LOCAL ? PPI_RED : PPI_NUBE;
    e->ia_nube = 0; for (int i = 0; i < 3; i++) if (pp_nubes[i] == pp_ia_c.prov) e->ia_nube = i;
}
static void pp_ia_txt(struct pp_estado *e, const char *s) { e->ia_ntxt = 0; while (s && s[e->ia_ntxt] && e->ia_ntxt + 1 < sizeof e->ia_txt) { e->ia_txt[e->ia_ntxt] = s[e->ia_ntxt]; e->ia_ntxt++; } e->ia_txt[e->ia_ntxt] = 0; }
static void pp_ia_borra_txt(struct pp_estado *e) { for (uint32_t i = 0; i < sizeof e->ia_txt; i++) e->ia_txt[i] = 0; e->ia_ntxt = 0; }
/* Intro en la fase de elegir donde */
static void pp_ia_tipo_ok(struct pp_estado *e)
{
    e->ia_msg[0] = 0; e->ia_ok = -1;
    if (e->ia_tipo == PPI_EQUIPO) { pp_ia_c.prov = LLM_SOMA; e->ia_fase = PPF_MODELO; e->ia_nmod = 0; pp_ia_lanza(e, 1); }
    else if (e->ia_tipo == PPI_RED) { e->ia_fase = PPF_DATOS; pp_ia_txt(e, pp_ia_c.base[LLM_LOCAL]); }
    else { e->ia_fase = PPF_DATOS; pp_ia_txt(e, pp_ia_c.key[pp_nubes[e->ia_nube]]); }
}
/* Intro con el servidor o la clave escritos */
static void pp_ia_datos_ok(struct pp_estado *e)
{
    e->ia_msg[0] = 0;
    int prov = e->ia_tipo == PPI_RED ? LLM_LOCAL : pp_nubes[e->ia_nube];
    const char *campo = e->ia_tipo == PPI_RED ? "servidor" : "clave";
    if (!e->ia_ntxt || llm_conf_set(&pp_ia_c, prov, campo, e->ia_txt) != 0) {
        /* SOMA_797_IA_API: el mismo paso vale para un servidor de la red o para una API compatible con OpenAI (Groq, DeepSeek...). */
        pp_cat(e->ia_msg, sizeof e->ia_msg, e->ia_tipo == PPI_RED ? "Escribe la direcci\303\263n del servidor o de la API (por ejemplo 192.168.1.200:8087 o https://api.groq.com/openai)." : "Escribe la clave de la API de ese proveedor.");
        return;
    }
    pp_ia_c.prov = prov; e->ia_fase = PPF_MODELO; e->ia_nmod = 0;
    if (e->ia_tipo == PPI_NUBE) pp_ia_borra_txt(e);                     /* la clave ya esta en la configuracion (y en el llavero) */
    pp_ia_lanza(e, 1);
}
static void pp_ia_modelo_ok(struct pp_estado *e)
{
    if (e->ia_msel >= 0 && e->ia_msel < e->ia_nmod) (void)llm_conf_set(&pp_ia_c, pp_ia_c.prov, "modelo", pp_ia_mod[e->ia_msel]);
    e->ia_fase = PPF_PRUEBA; e->ia_ok = -1; e->ia_msg[0] = 0;
    pp_ia_lanza(e, 2);
}
/* lo que ha terminado el hilo */
static void pp_ia_recoge(struct pp_estado *e)
{
    if (!pp_ia_hecho) return;
    pp_ia_hecho = 0; e->ia_msg[0] = 0;
    if (pp_ia_trabajo == 1) {
        if (!pp_ia_bien) { pp_cat(e->ia_msg, sizeof e->ia_msg, "No se pudo pedir la lista de modelos: "); pp_cat(e->ia_msg, sizeof e->ia_msg, pp_ia_err); e->ia_fase = e->ia_tipo == PPI_EQUIPO ? PPF_TIPO : PPF_DATOS; return; }
        e->ia_nmod = pp_parte_lineas(pp_ia_buf, pp_ia_mod, PP_MODELOS_MAX); e->ia_msel = 0;
        for (int i = 0; i < e->ia_nmod; i++) if (pp_igual(pp_ia_mod[i], pp_ia_c.model[pp_ia_c.prov])) e->ia_msel = i;
        if (!e->ia_nmod && e->ia_tipo == PPI_EQUIPO) {
            pp_cat(e->ia_msg, sizeof e->ia_msg, "No hay modelos .gguf en /modelos. C\303\263pialos al disco o elige otra opci\303\263n.");
            e->ia_fase = PPF_TIPO; return;
        }
        if (!e->ia_nmod) pp_ia_modelo_ok(e);                             /* no da la lista: se prueba con el modelo que haya puesto */
        return;
    }
    e->ia_ok = pp_ia_bien;
    if (pp_ia_bien) {
        char n[12]; uint32_t v = pp_ia_ms; int k = 0; char d[12]; do { d[k++] = (char)('0' + v % 10u); v /= 10u; } while (v && k < 10); int j = 0; while (k) n[j++] = d[--k]; n[j] = 0;
        pp_cat(e->ia_msg, sizeof e->ia_msg, "Responde en "); pp_cat(e->ia_msg, sizeof e->ia_msg, n); pp_cat(e->ia_msg, sizeof e->ia_msg, " ms.");
        llm_conf_recarga();
        kprint("[PRIMEROS PASOS] IA probada: funciona\n");
    } else { pp_cat(e->ia_msg, sizeof e->ia_msg, "No funciona: "); pp_cat(e->ia_msg, sizeof e->ia_msg, pp_ia_err); kprint("[PRIMEROS PASOS] IA probada: no funciona\n"); }
    for (int i = 0; e->ia_msg[i]; i++) if (e->ia_msg[i] == '\n' || e->ia_msg[i] == '\r') e->ia_msg[i] = ' ';
}
static void pp_campo(int32_t x, int32_t y, int32_t w, const char *txt, uint32_t n, int oculto, const char *pista)
{
    fb_fill_rrect_aa(x, y, w, 44, 10, 0xFF0B1220u);
    fb_stroke_rrect_aa(x, y, w, 44, 10, 0xFF38BDF8u);
    int32_t fin;
    if (!n) { her_ay_txt(x + 16, y + 4, 36, pista, w - 30, 15, 0x00475569u, 0); fin = x + 14; }
    else if (oculto) { uint32_t np = n > 40u ? 40u : n; for (uint32_t i = 0; i < np; i++) fb_fill_rrect_aa(x + 16 + (int32_t)i * 12, y + 17, 9, 9, 4, 0xFFE2E8F0u); fin = x + 16 + (int32_t)np * 12; }
    else { her_ay_txt(x + 16, y + 4, 36, txt, w - 30, 16, PP_TXT, 0); fin = x + 18 + her_ay_w(txt, 16, 0); }
    if (fin < x + w - 10) fb_fill_rect((uint32_t)fin, (uint32_t)(y + 12), 2, 20, PP_ACC);
}
static int pp_ia_filas_visibles(uint32_t w, uint32_t h) { struct pp_rect b = pp_boton(w, h, 0); int n = 0; while (n < 6 && pp_fila_red(w, h, n).y + 40 <= b.y - 30) n++; return n; }
static void pp_ia_dibuja(uint32_t w, uint32_t h, const struct pp_estado *e, struct pp_rect t, int32_t cx, int32_t ty)
{
    pp_centro(cx, ty, "Tu inteligencia artificial", 26, PP_TXT, 1, t.w - 60);
    if (e->ia_fase == PPF_TIPO) {
        pp_centro(cx, ty + 40, "\302\277D\303\263nde est\303\241 el modelo con el que vas a hablar?", 15, PP_DIM, 0, t.w - 60);
        static const char *const g[3] = { "PC", "Red", "Nube" };                     /* SOMA_487_HZ_PRIMEROS: sin «LAN» ni «llama.cpp» */
        static const char *const ti[3] = { "En este equipo", "En otro ordenador", "Un proveedor" };
        static const char *const su[3] = { "Privado y sin internet", "De tu casa u oficina", "Claude, OpenAI o Gemini" };
        for (int i = 0; i < 3; i++) { struct pp_rect o = pp_opcion3(w, h, i); pp_opcion_dibuja(o, g[i], ti[i], su[i], e->ia_tipo == i, pp_dentro(o, e->mx, e->my)); }
    } else if (e->ia_fase == PPF_DATOS) {
        struct pp_rect f0 = pp_fila_red(w, h, 0), f1 = pp_fila_red(w, h, 1);
        if (e->ia_tipo == PPI_NUBE) {
            pp_centro(cx, ty + 40, "Elige el proveedor (Tab) y pega o escribe tu clave de la API.", 15, PP_DIM, 0, t.w - 60);
            int32_t cw = (f0.w - 24) / 3;
            for (int i = 0; i < 3; i++) {
                struct pp_rect c = { f0.x + i * (cw + 12), f0.y - 40, cw, 44 };
                int on = i == e->ia_nube;
                fb_fill_rrect_aa(c.x, c.y, c.w, c.h, 22, on ? 0xFF0C2A3Fu : 0xFF0F172Au);
                fb_stroke_rrect_aa(c.x, c.y, c.w, c.h, 22, on ? 0xFF38BDF8u : 0xFF334155u);
                pp_centro(c.x + c.w / 2, c.y + 9, llm_prov_label(pp_nubes[i]), 15, on ? PP_ACC : PP_TXT, 1, c.w - 10);
            }
            pp_campo(f1.x, f1.y, f1.w, e->ia_txt, e->ia_ntxt, 1, "Clave de la API (se guarda cifrada si hay contrase\303\261a)");
            pp_centro(cx, f1.y + 56, "Lo que preguntes viajar\303\241 a los servidores de ese proveedor.", 13, PP_DIM, 0, t.w - 60);
        } else {
            pp_centro(cx, ty + 40, "La direcci\303\263n del servidor con el modelo o de una API compatible.", 15, PP_DIM, 0, t.w - 60);
            pp_campo(f1.x, f1.y - 30, f1.w, e->ia_txt, e->ia_ntxt, 0, "Por ejemplo 192.168.1.200:8087");
        }
    } else if (e->ia_fase == PPF_MODELO) {
        pp_centro(cx, ty + 40, pp_ia_ocupado ? "Preguntando qu\303\251 modelos hay..." : "Elige el modelo (flechas e Intro).", 15, PP_DIM, 0, t.w - 60);
        int vis = pp_ia_filas_visibles(w, h), d = pp_desde(e->ia_msel, vis, e->ia_nmod);
        for (int i = 0; i < vis && d + i < e->ia_nmod; i++) {
            struct pp_rect f = pp_fila_red(w, h, i); int k = d + i, sel = k == e->ia_msel;
            fb_fill_rrect_aa(f.x, f.y, f.w, f.h, 10, sel ? 0xFF0C2A3Fu : (pp_dentro(f, e->mx, e->my) ? 0xFF172033u : 0xFF0F172Au));
            if (sel) fb_stroke_rrect_aa(f.x, f.y, f.w, f.h, 10, 0xFF38BDF8u);
            her_ay_txt(f.x + 18, f.y + 3, 34, pp_ia_mod[k], f.w - 36, 15, PP_TXT, sel);
        }
    } else {
        pp_centro(cx, ty + 40, llm_prov_label(pp_ia_c.prov), 17, PP_TXT, 1, t.w - 60);
        pp_centro(cx, ty + 70, pp_ia_c.model[pp_ia_c.prov], 15, PP_DIM, 0, t.w - 60);
        int32_t y = pp_fila_red(w, h, 1).y;
        if (pp_ia_ocupado) pp_centro(cx, y, "Probando: le pido que conteste...", 17, PP_TXT, 0, t.w - 60);
        else if (e->ia_ok == 1) pp_centro(cx, y, "\302\241Funciona!", 22, PP_OK, 1, t.w - 60);   /* SOMA_487_HZ_PRIMEROS: el tiempo de respuesta va debajo (no se repite) */
        else pp_centro(cx, y, "No ha funcionado. Esc para cambiar algo.", 17, 0x00FCA5A5u, 1, t.w - 60);
    }
    if (e->ia_msg[0]) pp_centro(cx, pp_boton(w, h, 0).y - 30, e->ia_msg, 13, e->ia_ok == 1 ? PP_OK : PP_DIM, 0, t.w - 60);
}
/* una tecla en el paso de la IA. 1 = la ha usado. */
static int pp_ia_tecla(struct pp_estado *e, char c, int *accion)
{
    if (c == 27) {                                                       /* Esc: una fase atras (en la primera, sale como siempre) */
        if (e->ia_fase == PPF_TIPO) return 0;
        if (pp_ia_ocupado) return 1;
        e->ia_fase = e->ia_fase == PPF_PRUEBA ? (e->ia_nmod ? PPF_MODELO : (e->ia_tipo == PPI_EQUIPO ? PPF_TIPO : PPF_DATOS))
                   : e->ia_fase == PPF_MODELO ? (e->ia_tipo == PPI_EQUIPO ? PPF_TIPO : PPF_DATOS) : PPF_TIPO;
        if (e->ia_fase == PPF_DATOS && e->ia_tipo == PPI_RED) pp_ia_txt(e, pp_ia_c.base[LLM_LOCAL]);
        e->ia_msg[0] = 0; return 1;
    }
    if (pp_ia_ocupado) return 1;
    if (e->ia_fase == PPF_TIPO) {
        if (c == 2) { if (e->ia_tipo > 0) e->ia_tipo--; return 1; }
        if (c == 6 || c == '\t') { e->ia_tipo = (e->ia_tipo + 1) % 3; return 1; }
        if (c == '\r' || c == '\n') { pp_ia_tipo_ok(e); return 1; }
        return 0;
    }
    if (e->ia_fase == PPF_DATOS) {
        if (c == '\r' || c == '\n') { pp_ia_datos_ok(e); return 1; }
        if (e->ia_tipo == PPI_NUBE && (c == '\t' || c == 6 || c == 2)) {
            e->ia_nube = (e->ia_nube + (c == 2 ? 2 : 1)) % 3; pp_ia_txt(e, pp_ia_c.key[pp_nubes[e->ia_nube]]); return 1;
        }
        if (c == 8 || c == 127) { if (e->ia_ntxt) e->ia_txt[--e->ia_ntxt] = 0; return 1; }
        if ((unsigned char)c >= 32 && e->ia_ntxt + 1u < sizeof e->ia_txt) { e->ia_txt[e->ia_ntxt++] = c; e->ia_txt[e->ia_ntxt] = 0; return 1; }
        return 1;
    }
    if (e->ia_fase == PPF_MODELO) {
        if (c == 16 && e->ia_msel > 0) e->ia_msel--;
        else if (c == 14 && e->ia_msel + 1 < e->ia_nmod) e->ia_msel++;
        else if (c == '\r' || c == '\n') pp_ia_modelo_ok(e);
        return 1;
    }
    if (c == '\r' || c == '\n') { if (e->ia_ok == 1) *accion = PPA_SIGUE; return 1; }
    return 1;
}
/* el pegado (Ctrl+V) llega como teclas normales: nada especial */
static void pp_ia_clic(uint32_t w, uint32_t h, struct pp_estado *e)
{
    if (pp_ia_ocupado) return;
    if (e->ia_fase == PPF_TIPO) { for (int i = 0; i < 3; i++) if (pp_dentro(pp_opcion3(w, h, i), e->mx, e->my)) { e->ia_tipo = i; pp_ia_tipo_ok(e); } }
    else if (e->ia_fase == PPF_DATOS && e->ia_tipo == PPI_NUBE) {
        struct pp_rect f0 = pp_fila_red(w, h, 0); int32_t cw = (f0.w - 24) / 3;
        for (int i = 0; i < 3; i++) { struct pp_rect c = { f0.x + i * (cw + 12), f0.y - 40, cw, 44 }; if (pp_dentro(c, e->mx, e->my)) { e->ia_nube = i; pp_ia_txt(e, pp_ia_c.key[pp_nubes[i]]); } }
    } else if (e->ia_fase == PPF_MODELO) {
        int vis = pp_ia_filas_visibles(w, h), d = pp_desde(e->ia_msel, vis, e->ia_nmod);
        for (int i = 0; i < vis && d + i < e->ia_nmod; i++) if (pp_dentro(pp_fila_red(w, h, i), e->mx, e->my)) { e->ia_msel = d + i; pp_ia_modelo_ok(e); break; }
    }
}

/* ---------------------------------------------------------------- SOMA_403_PRIMEROS_MEMORIA: memoria y detalles */
static void pp_fila_ajuste(struct pp_rect r, const char *titulo, const char *sub, int tipo, int on, const char *txt, int foco, int encima)
{
    fb_fill_rrect_aa(r.x, r.y, r.w, r.h, 12, foco ? 0xFF0C2A3Fu : (encima ? 0xFF172033u : 0xFF0F172Au));
    if (foco) fb_stroke_rrect_aa(r.x, r.y, r.w, r.h, 12, 0xFF38BDF8u);
    her_ay_txt(r.x + 18, r.y + 4, 24, titulo, r.w / 2, 15, PP_TXT, 1);
    if (sub && sub[0]) her_ay_txt(r.x + 18, r.y + 26, 20, sub, r.w / 2, 12, PP_DIM, 0);
    int32_t dx = r.x + r.w - 18;
    if (tipo == PPT_INTERRUPTOR) {
        fb_fill_rrect_aa(dx - 52, r.y + 13, 52, 24, 12, on ? 0xFF0284C7u : 0xFF334155u);
        fb_fill_rrect_aa(dx - 52 + (on ? 30 : 2), r.y + 15, 20, 20, 10, 0xFFFFFFFFu);
    } else if (tipo == PPT_SELECTOR) {
        int32_t aw = r.w / 2 - 40, ax = dx - aw;
        her_ay_txt(ax, r.y + 8, 34, "<", 20, 16, foco ? PP_ACC : PP_DIM, 1);
        pp_centro(ax + aw / 2, r.y + 8, txt, 15, PP_TXT, 1, aw - 50);
        her_ay_txt(dx - 12, r.y + 8, 34, ">", 20, 16, foco ? PP_ACC : PP_DIM, 1);
    } else {
        int32_t fw = r.w / 2 - 20, fx = dx - fw;
        fb_fill_rrect_aa(fx, r.y + 7, fw, 36, 8, 0xFF0B1220u);
        fb_stroke_rrect_aa(fx, r.y + 7, fw, 36, 8, foco ? 0xFF38BDF8u : 0xFF334155u);
        if (txt && txt[0]) her_ay_txt(fx + 12, r.y + 10, 30, txt, fw - 24, 14, PP_TXT, 0);
        else her_ay_txt(fx + 12, r.y + 10, 30, "http://192.168.1.200:8089", fw - 24, 14, 0x00475569u, 0);
        if (foco) { int32_t cxp = fx + 14 + (txt && txt[0] ? her_ay_w(txt, 14, 0) : 0); if (cxp < fx + fw - 6) fb_fill_rect((uint32_t)cxp, (uint32_t)(r.y + 15), 2, 20, PP_ACC); }
    }
}
static const char *const pp_motores[3] = { "Autom\303\241tico", "En este equipo", "Un servidor" };
static void pp_me_carga(struct pp_estado *e)
{
    static char t[600]; char v[96];
    t[0] = 0; (void)memoria_cmd("config", t, sizeof t);
    e->me_activa = pp_conf_valor(t, "activa", v, sizeof v) ? v[0] == '1' : 1;
    e->me_ingesta = pp_conf_valor(t, "ingesta", v, sizeof v) ? v[0] == '1' : 1;
    e->me_motor = pp_conf_valor(t, "emb_motor", v, sizeof v) ? (v[0] == 'l' ? 1 : v[0] == 's' ? 2 : 0) : 0;
    pp_conf_valor(t, "emb_url", e->me_url, sizeof e->me_url);
    e->me_nurl = 0; while (e->me_url[e->me_nurl]) e->me_nurl++;
    e->me_cargada = 1; e->me_foco = 0;
}
static void pp_me_guarda(const struct pp_estado *e)
{
    static char o[400]; char a[120];
    a[0] = 0; pp_cat(a, sizeof a, e->me_activa ? "config activa 1" : "config activa 0"); (void)memoria_cmd(a, o, sizeof o);
    a[0] = 0; pp_cat(a, sizeof a, e->me_ingesta ? "config ingesta 1" : "config ingesta 0"); (void)memoria_cmd(a, o, sizeof o);
    a[0] = 0; pp_cat(a, sizeof a, "config emb_motor "); pp_cat(a, sizeof a, e->me_motor == 1 ? "local" : e->me_motor == 2 ? "servidor" : "auto"); (void)memoria_cmd(a, o, sizeof o);
    if (e->me_motor == 2 && e->me_url[0]) { a[0] = 0; pp_cat(a, sizeof a, "config emb_url "); pp_cat(a, sizeof a, e->me_url); (void)memoria_cmd(a, o, sizeof o); }
    kprint(e->me_activa ? "[PRIMEROS PASOS] memoria activa\n" : "[PRIMEROS PASOS] memoria desactivada\n");
}
static int pp_me_filas(const struct pp_estado *e) { return e->me_motor == 2 ? 4 : 3; }
static void pp_de_carga(struct pp_estado *e)
{
    hora_carga();
    e->de_zona = hora_zona(); e->de_zona0 = e->de_zona;
    e->de_reloj = hora_reloj_local();
#if defined(__x86_64__)
    struct voz_tts_conf vc; voz_tts_get(&vc); e->de_leer = vc.leer_orbe;
#else
    e->de_leer = 0;
#endif
    e->de_cargada = 1; e->de_foco = 0;
}
static void pp_de_guarda(const struct pp_estado *e)
{
    if (e->de_zona != e->de_zona0 && e->de_zona >= 0) (void)hora_pon_zona_i(e->de_zona);
    if (e->de_reloj != hora_reloj_local()) hora_pon_reloj_local(e->de_reloj);
#if defined(__x86_64__)
    struct voz_tts_conf vc; voz_tts_get(&vc);
    if (vc.leer_orbe != e->de_leer) { vc.leer_orbe = e->de_leer; voz_tts_set(&vc); }
#endif
}
static int pp_de_filas(void)
{
#if defined(__x86_64__)
    return 3;
#else
    return 2;
#endif
}
static void pp_me_dibuja(uint32_t w, uint32_t h, const struct pp_estado *e, struct pp_rect t, int32_t cx, int32_t ty)
{
    pp_centro(cx, ty, "La memoria de SOMA", 26, PP_TXT, 1, t.w - 60);
    pp_centro(cx, ty + 40, "SOMA puede recordar vuestras conversaciones y lo que le cuentas. Todo se queda en este equipo.", 14, PP_DIM, 0, t.w - 60);
    struct pp_rect r;
    r = pp_fila_aj(w, h, 0); pp_fila_ajuste(r, "Recordar lo que hablamos", "Para seguir donde lo dejaste", PPT_INTERRUPTOR, e->me_activa, 0, e->me_foco == 0, pp_dentro(r, e->mx, e->my));
    r = pp_fila_aj(w, h, 1); pp_fila_ajuste(r, "Aprender de lo que me cuentas", "Datos como tu nombre o tus gustos", PPT_INTERRUPTOR, e->me_ingesta, 0, e->me_foco == 1, pp_dentro(r, e->mx, e->my));
    r = pp_fila_aj(w, h, 2); pp_fila_ajuste(r, "B\303\272squeda por significado", "Para buscar por el sentido, no solo por palabras", PPT_SELECTOR, 0, pp_motores[e->me_motor], e->me_foco == 2, pp_dentro(r, e->mx, e->my));
    if (e->me_motor == 2) { r = pp_fila_aj(w, h, 3); pp_fila_ajuste(r, "Servidor de esa b\303\272squeda", "Su direcci\303\263n (compatible con OpenAI)", PPT_TEXTO, 0, e->me_url, e->me_foco == 3, pp_dentro(r, e->mx, e->my)); }
    pp_centro(cx, pp_boton(w, h, 0).y - 26, "Flechas: moverse y cambiar \302\267 Espacio: activar o desactivar", 13, 0x0064748Bu, 0, t.w - 60);
}
static void pp_de_dibuja(uint32_t w, uint32_t h, const struct pp_estado *e, struct pp_rect t, int32_t cx, int32_t ty)
{
    pp_centro(cx, ty, "\303\232ltimos detalles", 26, PP_TXT, 1, t.w - 60);
    pp_centro(cx, ty + 40, "La hora y la voz. Todo se puede cambiar despu\303\251s en Ajustes.", 14, PP_DIM, 0, t.w - 60);
    char zn[96]; zn[0] = 0;
    const struct zona *z = e->de_zona >= 0 ? zona_i(e->de_zona) : 0;
    if (z) pp_cat(zn, sizeof zn, z->nombre); else hora_nombre_zona(zn, sizeof zn);
    pp_tildes(zn, sizeof zn);                                              /* SOMA_487_HZ_PRIMEROS */
    struct pp_rect r;
    r = pp_fila_aj(w, h, 0); pp_fila_ajuste(r, "Zona horaria", "Para el reloj y la agenda", PPT_SELECTOR, 0, zn, e->de_foco == 0, pp_dentro(r, e->mx, e->my));
    r = pp_fila_aj(w, h, 1); pp_fila_ajuste(r, "El reloj del equipo guarda", "Hora local si compartes disco con Windows", PPT_SELECTOR, 0, e->de_reloj ? "Hora local (Windows)" : "Hora universal (UTC)", e->de_foco == 1, pp_dentro(r, e->mx, e->my));
#if defined(__x86_64__)
    r = pp_fila_aj(w, h, 2); pp_fila_ajuste(r, "Leer en voz alta las respuestas", "SOMA lee lo que contesta (si hay voces instaladas)", PPT_INTERRUPTOR, e->de_leer, 0, e->de_foco == 2, pp_dentro(r, e->mx, e->my));
#endif
    pp_centro(cx, pp_boton(w, h, 0).y - 26, "Flechas: moverse y cambiar \302\267 Espacio: activar o desactivar", 13, 0x0064748Bu, 0, t.w - 60);
}
/* cambiar el valor de la fila con el foco: d = -1 / +1 (flechas o clic en < >), 0 = Espacio o clic */
static void pp_me_cambia(struct pp_estado *e, int d)
{
    if (e->me_foco == 0) e->me_activa = !e->me_activa;
    else if (e->me_foco == 1) e->me_ingesta = !e->me_ingesta;
    else if (e->me_foco == 2) e->me_motor = pp_ciclo(e->me_motor, d ? d : 1, 3);
    if (e->me_foco >= pp_me_filas(e)) e->me_foco = pp_me_filas(e) - 1;
}
static void pp_de_cambia(struct pp_estado *e, int d)
{
    if (e->de_foco == 0) e->de_zona = pp_ciclo(e->de_zona < 0 ? 0 : e->de_zona, d ? d : 1, zona_n());
    else if (e->de_foco == 1) e->de_reloj = !e->de_reloj;
    else if (e->de_foco == 2) e->de_leer = !e->de_leer;
}
static int pp_aj_tecla(struct pp_estado *e, char c)
{
    int me = e->paso == PP_MEMORIA, *foco = me ? &e->me_foco : &e->de_foco, n = me ? pp_me_filas(e) : pp_de_filas();
    if (c == 16) { if (*foco > 0) (*foco)--; return 1; }
    if (c == 14 || c == '\t') { if (*foco + 1 < n) (*foco)++; else if (c == '\t') *foco = 0; return 1; }
    if (me && e->me_foco == 3) {                                         /* escribiendo la direccion del servidor */
        if (c == 8 || c == 127) { if (e->me_nurl) e->me_url[--e->me_nurl] = 0; return 1; }
        if ((unsigned char)c > 32 && e->me_nurl + 1u < sizeof e->me_url) { e->me_url[e->me_nurl++] = c; e->me_url[e->me_nurl] = 0; return 1; }
        return c == ' ';
    }
    if (c == 2 || c == 6) { if (me) pp_me_cambia(e, c == 2 ? -1 : 1); else pp_de_cambia(e, c == 2 ? -1 : 1); return 1; }
    if (c == ' ') { if (me) pp_me_cambia(e, 0); else pp_de_cambia(e, 0); return 1; }
    return 0;
}
static void pp_aj_clic(uint32_t w, uint32_t h, struct pp_estado *e)
{
    int me = e->paso == PP_MEMORIA, n = me ? pp_me_filas(e) : pp_de_filas();
    for (int i = 0; i < n; i++) {
        struct pp_rect r = pp_fila_aj(w, h, i);
        if (!pp_dentro(r, e->mx, e->my)) continue;
        int d = e->mx < r.x + r.w - r.w / 4 ? -1 : 1;                    /* en un selector: mitad izquierda atras, derecha adelante */
        if (me) { e->me_foco = i; if (i < 3) pp_me_cambia(e, d); }
        else { e->de_foco = i; pp_de_cambia(e, d); }
    }
}

static void pp_dibuja(uint32_t w, uint32_t h, const struct pp_estado *e)
{
    pp_fondo(w, h);
    struct pp_rect t = pp_tarjeta(w, h);
    int32_t cx = t.x + t.w / 2;
    fb_fill_rrect_aa(t.x, t.y, t.w, t.h, 20, 0xE6111827u);
    fb_stroke_rrect_aa(t.x, t.y, t.w, t.h, 20, 0xFF334155u);
    pp_progreso(t, e->paso);
    struct pp_rect sal = pp_boton(w, h, 2), sig = pp_boton(w, h, 0), atr = pp_boton(w, h, 1);
    if (e->paso != PP_RESUMEN) pp_pinta_boton(sal, "Ahora no", 0, pp_dentro(sal, e->mx, e->my));
    int32_t ty = t.y + 82;
    if (e->paso == PP_BIENVENIDA) {
        for (int k = 0; k < 4; k++)                                       /* un anillo que recuerda al orbe */
            fb_stroke_rrect_aa(cx - 46 - k * 9, ty + 20 - k * 3, 92 + k * 18, 92 + k * 6, (92 + k * 6) / 2, k == 0 ? 0xFF38BDF8u : (0x80u - (uint32_t)k * 0x18u) << 24 | 0x6366F1u);
        fb_fill_rrect_aa(cx - 22, ty + 44, 44, 44, 22, 0xFF000000u);
        pp_centro(cx, ty + 140, "Bienvenido a SOMA", 30, PP_TXT, 1, t.w - 60);
        static const char *const l[] = { "Vamos a dejarlo a tu gusto en un par de minutos.",
                                         "Puedes saltar cualquier paso y volver aqu\303\255 cuando quieras",
                                         "con la tecla Windows: escribe \302\253primeros pasos\302\273.", 0 };   /* SOMA_487_HZ_PRIMEROS */
        pp_lineas(cx, ty + 196, l, t.w - 80);
        pp_pinta_boton(sig, "Empezar", 1, pp_dentro(sig, e->mx, e->my));
    } else if (e->paso == PP_TECLADO) {
        pp_centro(cx, ty, "Tu teclado", 26, PP_TXT, 1, t.w - 60);
        pp_centro(cx, ty + 40, "Elige la distribuci\303\263n y prueba a escribir \303\261, \303\247 o acentos.", 15, PP_DIM, 0, t.w - 60);
        int es = keyboard_get_layout();
        struct pp_rect o0 = pp_opcion(w, h, 0), o1 = pp_opcion(w, h, 1);
        pp_opcion_dibuja(o0, "\303\221", "Espa\303\261ol (Espa\303\261a)", "AltGr, \303\261, \303\247 y tildes", es, pp_dentro(o0, e->mx, e->my));
        pp_opcion_dibuja(o1, "US", "Ingl\303\251s (EE. UU.)", "La distribuci\303\263n internacional", !es, pp_dentro(o1, e->mx, e->my));
        int32_t fy = o0.y + o0.h + 20, fw = t.w - 64;
        fb_fill_rrect_aa(t.x + 32, fy, fw, 44, 10, 0xFF0B1220u);
        fb_stroke_rrect_aa(t.x + 32, fy, fw, 44, 10, 0xFF38BDF8u);
        if (e->np) her_ay_txt(t.x + 48, fy + 4, 36, e->prueba, fw - 40, 17, PP_TXT, 0);
        else her_ay_txt(t.x + 48, fy + 4, 36, "Escribe aqu\303\255 para probar...", fw - 40, 15, 0x00475569u, 0);
        int32_t cxp = t.x + 48 + (e->np ? her_ay_w(e->prueba, 17, 0) : 0);
        if (cxp < t.x + 32 + fw - 8) fb_fill_rect((uint32_t)cxp + 2u, (uint32_t)(fy + 12), 2, 20, PP_ACC);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        pp_pinta_boton(sig, "Siguiente", 1, pp_dentro(sig, e->mx, e->my));
    } else if (e->paso == PP_MEMORIA || e->paso == PP_DETALLES) {         /* SOMA_403_PRIMEROS_MEMORIA */
        if (e->paso == PP_MEMORIA) pp_me_dibuja(w, h, e, t, cx, ty); else pp_de_dibuja(w, h, e, t, cx, ty);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        pp_pinta_boton(sig, "Siguiente", 1, pp_dentro(sig, e->mx, e->my));
    } else if (e->paso == PP_IA) {                                        /* SOMA_402_PRIMEROS_IA */
        pp_ia_dibuja(w, h, e, t, cx, ty);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        {   /* SOMA_487_HZ_PRIMEROS: el boton principal hace lo que toca en cada fase (antes, con una direccion escrita, «Saltar» se saltaba la IA) */
            const char *bt = e->ia_fase == PPF_TIPO ? "Siguiente" : e->ia_fase == PPF_DATOS ? "Probar" : e->ia_fase == PPF_MODELO ? "Elegir" : (e->ia_ok == 1 ? "Siguiente" : "Saltar");
            pp_pinta_boton(sig, bt, 1, pp_dentro(sig, e->mx, e->my)); }
    } else if (e->paso == PP_RED) {                                       /* SOMA_401_PRIMEROS_RED */
        pp_red_dibuja(w, h, e, t, cx, ty);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        pp_pinta_boton(sig, "Siguiente", 1, pp_dentro(sig, e->mx, e->my));
    } else if (e->paso == PP_CLAVE) {
        pp_centro(cx, ty, "Contrase\303\261a de la sesi\303\263n", 26, PP_TXT, 1, t.w - 60);
        static const char *const l[] = { "Protege SOMA al encenderlo y tras unos minutos sin usarlo.",
                                         "Adem\303\241s cifra en el disco las claves de la IA, del correo, de SSH y de la VPN.", 0 };
        pp_lineas(cx, ty + 38, l, t.w - 60);
        struct pp_rect o0 = pp_opcion(w, h, 0), o1 = pp_opcion(w, h, 1);
        o0.y += 20; o1.y += 20;
        pp_opcion_dibuja(o0, e->hay_clave ? "OK" : "* * *", e->hay_clave ? "Cambiarla" : "Poner contrase\303\261a",
                         "De 4 a 64 caracteres", e->sel == 0, pp_dentro(o0, e->mx, e->my));
        pp_opcion_dibuja(o1, e->hay_clave ? "=" : "Luego", e->hay_clave ? "Dejarla as\303\255" : "Ahora no",
                         e->hay_clave ? "Ya tienes contrase\303\261a" : "Puedes ponerla m\303\241s tarde desde aqu\303\255 mismo", e->sel == 1, pp_dentro(o1, e->mx, e->my));
        if (e->clave_nueva) pp_centro(cx, o0.y + o0.h + 18, "Contrase\303\261a guardada: el llavero est\303\241 activo.", 15, PP_OK, 1, t.w - 60);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        pp_pinta_boton(sig, "Siguiente", 1, pp_dentro(sig, e->mx, e->my));
    } else {
        pp_centro(cx, ty, "\302\241Listo!", 30, PP_TXT, 1, t.w - 60);
        int32_t x = t.x + 80, y = ty + 66, ancho = t.w - 160;
        const char *fil[8][2]; int aviso[8], nf = 0;                    /* una fila por linea: los parches siguientes anaden las suyas */
        char rtxt[120]; int rs = pp_red_estado(rtxt, sizeof rtxt);       /* SOMA_401_PRIMEROS_RED */
        fil[nf][0] = "Red"; aviso[nf] = rs != 2; fil[nf++][1] = rtxt;
        char itxt[140]; itxt[0] = 0;                                     /* SOMA_402_PRIMEROS_IA */
        { const struct llm_conf *lc = llm_conf_get(); pp_cat(itxt, sizeof itxt, llm_prov_label(lc->prov)); if (lc->model[lc->prov][0]) { pp_cat(itxt, sizeof itxt, " \302\267 "); pp_cat(itxt, sizeof itxt, lc->model[lc->prov]); } if (e->ia_ok != 1) pp_cat(itxt, sizeof itxt, " (sin probar)"); }
        fil[nf][0] = "IA"; aviso[nf] = e->ia_ok != 1; fil[nf++][1] = itxt;
        char mtxt[80]; mtxt[0] = 0;                                        /* SOMA_403_PRIMEROS_MEMORIA */
        if (e->me_cargada) { pp_cat(mtxt, sizeof mtxt, e->me_activa ? "Activa" : "Desactivada"); if (e->me_activa) { pp_cat(mtxt, sizeof mtxt, " \302\267 b\303\272squeda: "); pp_cat(mtxt, sizeof mtxt, pp_motores[e->me_motor]); } }
        else pp_cat(mtxt, sizeof mtxt, "Como estaba");
        fil[nf][0] = "Memoria"; aviso[nf] = 0; fil[nf++][1] = mtxt;
        char ztxt[96]; ztxt[0] = 0; hora_nombre_zona(ztxt, sizeof ztxt); pp_tildes(ztxt, sizeof ztxt);
        fil[nf][0] = "Zona horaria"; aviso[nf] = 0; fil[nf++][1] = ztxt;
        fil[nf][0] = "Teclado"; aviso[nf] = 0; fil[nf++][1] = keyboard_get_layout() ? "Espa\303\261ol (Espa\303\261a)" : "Ingl\303\251s (EE. UU.)";
        fil[nf][0] = "Contrase\303\261a"; aviso[nf] = !e->hay_clave; fil[nf++][1] = e->hay_clave ? "Puesta \302\267 llavero activo" : "Sin poner";
        fil[nf][0] = "Ayuda"; aviso[nf] = 0; fil[nf++][1] = "F1 en cualquier momento";
        int32_t libre = pp_boton(w, h, 0).y - 40 - y, paso_f = nf ? libre / nf : 52;   /* las filas se juntan si son muchas */
        if (paso_f > 52) paso_f = 52;
        if (paso_f < 30) paso_f = 30;
        for (int i = 0; i < nf; i++) {
            fb_fill_rrect_aa(x, y + i * paso_f, ancho, paso_f - 6, 10, 0xFF0F172Au);
            her_ay_txt(x + 18, y + i * paso_f + 2, paso_f - 10, fil[i][0], 160, 15, PP_DIM, 0);
            her_ay_txt(x + 190, y + i * paso_f + 2, paso_f - 10, fil[i][1], ancho - 210, 15, aviso[i] ? 0x00FCD34Du : PP_TXT, 1);
        }
        static const char *const l[] = { "Lo dem\303\241s se cambia en Ajustes (tecla Windows > Ajustes).", 0 };
        if (y + nf * paso_f + 30 < pp_boton(w, h, 0).y) pp_lineas(cx, y + nf * paso_f + 6, l, t.w - 60);
        pp_pinta_boton(atr, "Atr\303\241s", 0, pp_dentro(atr, e->mx, e->my));
        pp_pinta_boton(sig, "Empezar a usar SOMA", 1, pp_dentro(sig, e->mx, e->my));
    }
    pp_centro(cx, t.y + t.h + 14, "Intro: seguir  \302\267  AvPag: saltar paso  \302\267  RePag: atr\303\241s  \302\267  Esc: salir", 13, 0x0064748Bu, 0, (int)w - 40);
    pp_cursor(e->mx, e->my);
    fb_damage(0, 0, w, h);
    fb_present();
}

/* ---------------------------------------------------------------- acciones */
static void pp_pon_teclado(struct pp_estado *e, int es)
{
    keyboard_set_layout(es);
    e->teclado_tocado = 1;
}
static void pp_guarda_teclado(void)
{
    (void)vfs_write(PP_TECLADO_CONF, keyboard_get_layout() ? "es\n" : "us\n", 3);
    kprint(keyboard_get_layout() ? "[PRIMEROS PASOS] teclado espanol\n" : "[PRIMEROS PASOS] teclado EE. UU.\n");
}
/* la opcion 0 del paso de la contrasena: las pantallas de siempre (pedir la actual si hay, la nueva dos veces) */
static void pp_contrasena(uint32_t w, uint32_t h, struct pp_estado *e)
{
    if (!gui_bloqueo_hay_clave() || blq_comprueba(w, h, "Cambiar la contrase\303\261a", "Primero, la contrase\303\261a actual. Esc para cancelar", 1))
        if (blq_guarda_nueva(w, h)) e->clave_nueva = 1;
    e->hay_clave = gui_bloqueo_hay_clave();
    while (kgetc_ready()) (void)kgetc();
}
/* PPA_* o 0 si no se mueve de paso */
static int pp_elige(uint32_t w, uint32_t h, struct pp_estado *e, int cual)
{
    if (e->paso == PP_TECLADO) { pp_pon_teclado(e, cual == 0); return 0; }
    if (e->paso == PP_CLAVE) {
        e->sel = cual;
        if (cual == 0) { pp_contrasena(w, h, e); return e->clave_nueva ? PPA_SIGUE : 0; }
        return PPA_SIGUE;
    }
    return 0;
}
static int pp_intro(uint32_t w, uint32_t h, struct pp_estado *e)
{
    if (e->paso == PP_IA) {                                               /* SOMA_487_HZ_PRIMEROS: el boton principal del paso de la IA */
        if (pp_ia_ocupado) return 0;
        if (e->ia_fase == PPF_TIPO) { pp_ia_tipo_ok(e); return 0; }
        if (e->ia_fase == PPF_DATOS) { pp_ia_datos_ok(e); return 0; }
        if (e->ia_fase == PPF_MODELO) { pp_ia_modelo_ok(e); return 0; }
        return PPA_SIGUE;
    }
    if (e->paso == PP_CLAVE && e->sel == 0 && !e->clave_nueva) return pp_elige(w, h, e, 0);
    return PPA_SIGUE;
}

/* SOMA_401_PRIMEROS_RED: una tecla en el paso de la red. 1 = la ha usado (si cambia de paso, deja la accion en *accion). */
static int pp_red_tecla(uint32_t w, uint32_t h, struct pp_estado *e, char c, int *accion)
{
    (void)w; (void)h;
    if (e->rpw) {                                                          /* escribiendo la clave */
        if (c == '\r' || c == '\n') pp_red_conecta(e);
        else if (c == 27) { for (uint32_t i = 0; i < sizeof e->clave; i++) e->clave[i] = 0; e->nclave = 0; e->rpw = 0; }
        else if (c == 8 || c == 127) { while (e->nclave > 0 && ((unsigned char)e->clave[e->nclave - 1] & 0xC0) == 0x80) e->nclave--; if (e->nclave) e->nclave--; e->clave[e->nclave] = 0; }
        else if ((unsigned char)c >= 32 && e->nclave + 1u < sizeof e->clave) { e->clave[e->nclave++] = c; e->clave[e->nclave] = 0; }
        return 1;
    }
    if (c == 16 && e->rsel > 0) { e->rsel--; return 1; }                    /* arriba */
    if (c == 14 && e->rsel + 1 < e->nredes) { e->rsel++; return 1; }        /* abajo */
    if (c == '\r' || c == '\n') {
        char st[120];
        if (pp_red_estado(st, sizeof st) == 2 || !e->nredes) *accion = PPA_SIGUE; else pp_red_conecta(e);
        return 1;
    }
    return 0;
}

static void pp_run(uint32_t w, uint32_t h)
{
    struct pp_estado e;
    for (uint32_t i = 0; i < sizeof e; i++) ((uint8_t *)&e)[i] = 0;
    e.paso = PP_BIENVENIDA; e.hay_clave = gui_bloqueo_hay_clave(); e.sel = e.hay_clave ? 1 : 0;
    e.ia_ok = -1;                                                          /* SOMA_402_PRIMEROS_IA: sin probar */
    e.mx = mouse_x; e.my = mouse_y;                                        /* SOMA_406_ASISTENTE: donde estaba el puntero */
    if (e.mx <= 0 && e.my <= 0) { e.mx = (int32_t)w - 60; e.my = (int32_t)h - 60; }
    mouse_erase_cursor();
    kprint("[PRIMEROS PASOS] abierto\n");
    while (kgetc_ready()) (void)kgetc();
    int pinta = 1;
    while (e.paso != PP_FIN) {
        int accion = 0;
        int32_t dx, dy; int clk = 0, guard = 0, c1;
        while (guard++ < 64 && mouse_poll(&dx, &dy, &c1)) {
            e.mx += dx; e.my -= dy; if (c1) clk = 1; pinta = 1;          /* SOMA_406_ASISTENTE: el PS/2 y el trackpad dan "arriba" en positivo (como el escritorio) */
            if (e.mx < 0) e.mx = 0;
            if (e.my < 0) e.my = 0;
            if (e.mx >= (int32_t)w) e.mx = (int32_t)w - 1;
            if (e.my >= (int32_t)h) e.my = (int32_t)h - 1;
        }
        if (clk) {
            if (e.paso != PP_RESUMEN && pp_dentro(pp_boton(w, h, 2), e.mx, e.my)) accion = PPA_SALIR;
            else if (pp_dentro(pp_boton(w, h, 0), e.mx, e.my)) accion = pp_intro(w, h, &e);
            else if (e.paso > PP_BIENVENIDA && pp_dentro(pp_boton(w, h, 1), e.mx, e.my)) accion = PPA_ATRAS;
            else if (e.paso == PP_IA) pp_ia_clic(w, h, &e);              /* SOMA_402_PRIMEROS_IA */
            else if (e.paso == PP_MEMORIA || e.paso == PP_DETALLES) pp_aj_clic(w, h, &e);   /* SOMA_403_PRIMEROS_MEMORIA */
            else if (e.paso == PP_RED && !e.rpw) {                       /* SOMA_401_PRIMEROS_RED: clic en una red */
                for (int k = 0; k < e.nredes && k < pp_red_filas_visibles(w, h); k++)
                    if (pp_dentro(pp_fila_red(w, h, k), e.mx, e.my)) { e.rsel = k; pp_red_conecta(&e); }
            }
            else if (e.paso == PP_TECLADO || e.paso == PP_CLAVE) {
                for (int k = 0; k < 2; k++) {
                    struct pp_rect o = pp_opcion(w, h, k);
                    if (e.paso == PP_CLAVE) o.y += 20;
                    if (pp_dentro(o, e.mx, e.my)) accion = pp_elige(w, h, &e, k);
                }
            }
        }
        while (!accion && kgetc_ready()) {
            char c = kgetc(); pinta = 1;
            if (c == 29 && !pp_ia_ocupado) { accion = PPA_SIGUE; continue; }   /* AvPag: saltar este paso (en todos) */
            if (e.paso == PP_RED && pp_red_tecla(w, h, &e, c, &accion)) continue;   /* SOMA_401_PRIMEROS_RED */
            if (e.paso == PP_IA && pp_ia_tecla(&e, c, &accion)) continue;             /* SOMA_402_PRIMEROS_IA */
            if ((e.paso == PP_MEMORIA || e.paso == PP_DETALLES) && pp_aj_tecla(&e, c)) continue;   /* SOMA_403_PRIMEROS_MEMORIA */
            if (c == '\r' || c == '\n') accion = pp_intro(w, h, &e);
            else if (c == 27) accion = PPA_SALIR;
            else if (c == 28) accion = e.paso > PP_BIENVENIDA ? PPA_ATRAS : 0;              /* RePag */
            else if (c == 2 || c == 6 || c == '\t') {                                       /* izquierda, derecha, Tab */
                if (e.paso == PP_TECLADO) pp_pon_teclado(&e, !keyboard_get_layout());
                else if (e.paso == PP_CLAVE) e.sel = !e.sel;
            } else if (e.paso == PP_TECLADO) {
                if (c == 8 || c == 127) { while (e.np > 0 && ((unsigned char)e.prueba[e.np - 1] & 0xC0) == 0x80) e.np--; if (e.np) e.np--; }
                else if ((unsigned char)c >= 32 && e.np + 1u < sizeof e.prueba) e.prueba[e.np++] = c;
                e.prueba[e.np] = 0;
            }
        }
        (void)console_take_super(); (void)console_take_help();
        if (accion) {
            int antes = e.paso;
            e.paso = pp_mueve(e.paso, accion);
            if (antes == PP_TECLADO && accion == PPA_SIGUE) { pp_guarda_teclado(); e.teclado_tocado = 0; }
            if (e.paso == PP_CLAVE) { e.hay_clave = gui_bloqueo_hay_clave(); if (!e.clave_nueva) e.sel = e.hay_clave ? 1 : 0; }
            if (e.paso == PP_RED && antes != PP_RED) { pp_red_lista(&e); pp_red_busca(&e); }   /* SOMA_401_PRIMEROS_RED */
            if (e.paso == PP_IA && antes != PP_IA) pp_ia_entra(&e);     /* SOMA_402_PRIMEROS_IA */
            if (e.paso == PP_MEMORIA && !e.me_cargada) pp_me_carga(&e);  /* SOMA_403_PRIMEROS_MEMORIA: se guarda al seguir */
            if (e.paso == PP_DETALLES && !e.de_cargada) pp_de_carga(&e);
            if (antes == PP_MEMORIA && accion == PPA_SIGUE) pp_me_guarda(&e);
            if (antes == PP_DETALLES && accion == PPA_SIGUE) pp_de_guarda(&e);
            if (antes == PP_RED && e.paso != PP_RED) { for (uint32_t i = 0; i < sizeof e.clave; i++) e.clave[i] = 0; e.nclave = 0; e.rpw = 0; }
            pinta = 1;
        }
        if (e.paso == PP_IA && pp_ia_hecho) { pp_ia_recoge(&e); pinta = 1; }   /* SOMA_402_PRIMEROS_IA */
        if (e.paso == PP_IA && pp_ia_ocupado) { static uint64_t ui; uint64_t a2 = timer_get_uptime_ms(); if (a2 - ui >= 500u) { ui = a2; pinta = 1; } }
        if (e.paso == PP_RED) {                                            /* SOMA_401_PRIMEROS_RED: el estado cambia solo */
            static uint64_t ult;
            uint64_t ahora = timer_get_uptime_ms();
            if (ahora - ult >= 700u) {
                ult = ahora; pp_red_lista(&e); pinta = 1;
                char st[120];
                if (!e.rpw && pp_red_estado(st, sizeof st) != 2 && ahora - e.rbusca >= 15000u) pp_red_busca(&e);
            }
        }
        if (pinta && e.paso != PP_FIN) { pp_dibuja(w, h, &e); pinta = 0; }
        thread_sleep(16);
    }
    if (e.teclado_tocado) pp_guarda_teclado();                             /* lo elegido vale aunque se salga antes */
    (void)vfs_write(PP_CONF, "hecho=1\n", 8);
    for (uint32_t i = 0; i < sizeof e.prueba; i++) e.prueba[i] = 0;
    for (uint32_t i = 0; i < sizeof e.clave; i++) e.clave[i] = 0;   /* SOMA_401_PRIMEROS_RED */
    pp_ia_borra_txt(&e);                                                /* SOMA_402_PRIMEROS_IA */
    mouse_x = e.mx; mouse_y = e.my;
    kprint("[PRIMEROS PASOS] cerrado\n");
}

/* Cada vuelta del bucle del escritorio (despues de la pantalla de bloqueo). 1 = se ha mostrado (hay que repintar todo). */
static int her_pp_tick(uint32_t w, uint32_t h)
{
    if (!pp_mirado) {
        pp_mirado = 1;
        if (pp_abrir_al_arrancar(pp_existe, pp_automatico())) gui_pp_req = 1;
    }
    if (!gui_pp_req || gui_bloqueo_activo) return 0;
    gui_pp_req = 0;
    gui_pp_activo = 1;
    pp_run(w, h);
    gui_pp_activo = 0;
    return 1;
}
