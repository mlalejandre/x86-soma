/* gui_voz.c: SOMA_245_PTT: dictado por voz para todo el sistema, "pulsar para hablar" con la tecla Alt izquierda.
 * SOMA_234_GUI_PARTIDO: NO se compila por separado; lo incluye src/ui/gui.c (comparte el estado del escritorio).
 *
 *   Mantener Alt pulsada   -> se graba el microfono (16 kHz, lo que usa whisper) mientras se habla
 *   Soltar Alt             -> se transcribe en segundo plano (voz_run, whisper.cpp) y el texto ENTRA POR EL TECLADO:
 *                             llega a quien tenga el foco (orbe, terminal, notas, el editor de programas, cualquier campo)
 *                             exactamente como si se hubiera escrito a mano. En el orbe ademas se envia (Intro), como en 244.
 *   Alt + otra tecla       -> era un atajo: la grabacion se descarta sin decir nada y la tecla funciona como siempre
 *   Toque corto de Alt     -> sigue abriendo el orbe (como la tecla Windows), igual que antes del dictado
 *   Esc mientras se graba  -> cancela
 * El aviso ("Escuchando...", "Transcribiendo...") es una pastilla global que fb_present dibuja encima de todo
 * (voz_ptt_overlay_draw). El audio queda en /voz/dictado.wav del almacen (se sobrescribe cada vez). Solo x86_64 (AVX2). */
#include "bigfs.h"
#include "bigfs_glue.h"
#define HER_VOZ_PATH "/voz/dictado.wav"
#if defined(__x86_64__)
#include "bootfb.h"                  /* SOMA_1649: bootinfo_has_option */
#endif
#define HER_VOZ_TAP_MS   350u        /* soltar antes de esto (sin otra tecla) = toque: abre el orbe */
#define HER_VOZ_MAX_MS   120000u     /* 2 min como maximo por dictado */
static volatile int her_voz_state;               /* 0 nada, 1 grabando, 2 transcribiendo, 3 texto listo para escribir */
static uint64_t her_voz_t0;
static char her_voz_msg[120];
static int her_voz_boton;                        /* SOMA_1026_PANEL: este dictado se empezo con un boton (acaba con otro clic, no al soltar Alt) */
static int her_voz_shown_kind;                   /* que se dibujo la ultima vez (si cambia, se repinta todo) */

#if defined(__x86_64__)
static uint64_t her_voz_msg_at, her_voz_last_present;
static void her_voz_say(const char *m)
{
    uint32_t i = 0; while (m && m[i] && i + 1 < sizeof her_voz_msg) { her_voz_msg[i] = m[i]; i++; } her_voz_msg[i] = 0;
    her_voz_msg_at = timer_get_uptime_ms();
}
static char her_voz_out[8192], her_voz_text[4096];   /* SOMA_249_REPES: antes 256 bytes (el dictado largo se cortaba) */
static int her_voz_press_live;                   /* esta pulsacion de Alt sigue en curso (grabando o esperando a ver) */
static uint32_t her_voz_seq_seen;
static uint64_t her_voz_press_at;
static const char *her_voz_block;                /* por que no se puede grabar en esta pulsacion (se dice si se mantiene) */

/* de la salida del programa al texto del dictado (estado 3) o al aviso de por que no lo hay */
static void her_voz_acaba(int r, const char *salida)
{
    uint32_t tp = 0; her_voz_text[0] = 0;
    char info[120]; info[0] = 0;
    for (const char *l = salida; *l;) {                  /* "[voz] ..." es informacion; el resto, el texto */
        const char *e = l; while (*e && *e != '\n') e++;
        int inf = (e - l) >= 5 && l[0] == '[' && l[1] == 'v' && l[2] == 'o' && l[3] == 'z' && l[4] == ']';
        if (inf) {
            const char *q = l + 5; while (*q == ' ') q++;
            /* la linea de tiempos ("7.0 s de audio en ...") no es un motivo de error: se guarda la primera otra */
            int stat = 0; for (const char *z = q; z + 5 < e; z++) if (z[0] == 'a' && z[1] == 'u' && z[2] == 'd' && z[3] == 'i' && z[4] == 'o' && z[5] == ' ') { stat = 1; break; }
            if (!stat && !info[0]) { uint32_t k = 0; while (q < e && k + 1 < sizeof info) info[k++] = *q++; info[k] = 0; }
        } else if (e > l) {
            if (tp && tp + 1 < sizeof her_voz_text) her_voz_text[tp++] = ' ';
            while (l < e && tp + 1 < sizeof her_voz_text) her_voz_text[tp++] = *l++;
            her_voz_text[tp] = 0;
        }
        l = *e ? e + 1 : e;
    }
    while (tp && her_voz_text[tp - 1] == ' ') her_voz_text[--tp] = 0;
    kprint("[dictado] "); kprint(r == 0 && her_voz_text[0] ? "texto listo" : info[0] ? info : "sin texto"); kprint("\n");
    if (r == 0 && her_voz_text[0]) her_voz_state = 3;
    else { her_voz_say(info[0] ? info : "No se entendio nada: mantén Alt mientras hablas"); her_voz_state = 0; }
}
static void her_voz_thread(void *arg)
{
    (void)arg;
    int64_t code = 0;
    int r = voz_run(HER_VOZ_PATH, her_voz_out, sizeof her_voz_out, &code);
    her_voz_acaba(r, her_voz_out);
}

/* SOMA_1647_DICTADO_ADELANTADO: el dictado en curso. A los 350 ms de mantener Alt (ya no es un toque) un hilo lanza el programa de voz, que carga el
 * modelo mientras se habla y va recibiendo el audio. Cada dictado lleva lo suyo en un bloque propio, que libera su hilo: si se cancela y se empieza
 * otro enseguida, no se pisan (el segundo espera al cerrojo de la voz). */
struct her_voz_ses { struct voz_dictado d; char out[8192]; };
static struct her_voz_ses *her_voz_ses;          /* el que se esta grabando (0 = ninguno, o sin adelantar) */
static int her_voz_huecos;                       /* SOMA_1650: al microfono se le ha perdido un trozo en este dictado: se avisa al escribirlo */
static int her_voz_ses_visto;                    /* ya se ha intentado en esta grabacion */
static int her_voz_guarda(void);
static void her_voz_ses_thread(void *arg)
{
    struct her_voz_ses *s = (struct her_voz_ses *)arg;
    int r = voz_dicta(&s->d);
    while (!s->d.fin && !s->d.para) thread_sleep(5);          /* no se pudo adelantar: se espera a que suelte Alt y se hace como siempre */
    if (s->d.para) { if (r >= 0) (void)voz_dicta_cierra(0); kfree(s); return; }
    if (r >= 0 && s->d.entregado && s->d.code >= 0) {
        her_voz_acaba(r, s->out);                             /* primero el texto; el audio se guarda despues */
        (void)voz_dicta_cierra(HER_VOZ_PATH);
    } else {
        int g = 0;
        if (r >= 0) g = voz_dicta_cierra(s->d.entregado ? HER_VOZ_PATH : 0);
        if (r < 0 || !s->d.entregado) { g = her_voz_guarda(); micrec_clear(); }
        if (g == 0) { kprint("[dictado] sin adelantar: como siempre\n"); her_voz_thread(0); }
        else { her_voz_say(g == -19 ? "No hay almac\303\251n BIGFS para el audio (big format yes)" : "No se pudo guardar el audio del dictado"); her_voz_state = 0; }
    }
    kfree(s);
}
static void her_voz_adelanta(void)
{
    if (her_voz_ses || her_voz_ses_visto) return;
    her_voz_ses_visto = 1;
    struct her_voz_ses *s = (struct her_voz_ses *)kmalloc(sizeof *s);
    if (!s) return;
    uint8_t *z = (uint8_t *)s; for (uint32_t i = 0; i < sizeof *s; ++i) z[i] = 0;
    s->d.leer = micrec_read; s->d.suelta = micrec_clear; s->d.out = s->out; s->d.cap = sizeof s->out;
    if (!thread_create("voz_dictado", her_voz_ses_thread, s)) { kfree(s); return; }
    her_voz_ses = s;
}

/* Puede grabarse ahora? 0 = si; si no, el motivo. */
static const char *her_voz_why_not(void)
{
    struct micrec_info in; micrec_info(&in);
    if (her_voz_state == 2 || her_voz_state == 3) return "Espera: todav\303\255a estoy transcribiendo el dictado anterior";
    if (in.mode != MR_IDLE) return "El micr\303\263fono est\303\241 ocupado (Grabadora)";
    if (in.unsaved) return "La Grabadora tiene una grabaci\303\263n sin guardar: gu\303\241rdala o desc\303\241rtala antes de dictar";
    return 0;
}
static void her_voz_wait_idle(void)
{
    for (int i = 0; i < 200; i++) { struct micrec_info in; micrec_info(&in); if (in.mode == MR_IDLE) break; thread_sleep(1); }
}
static void her_voz_discard(void)
{
    if (her_voz_ses) { her_voz_ses->d.para = 1; her_voz_ses = 0; }   /* SOMA_1647: el programa se para y su hilo lo libera todo */
    micrec_stop(); her_voz_wait_idle(); micrec_clear();
    her_voz_state = 0;
}
static int her_voz_guarda(void)                  /* lo grabado, a /voz/dictado.wav: 0 = bien, -19 = no hay almacen */
{
    int e = 0; struct bigfs *fs = bigfs_sys(&e);
    if (!fs) return -19;
    uint32_t ino;
    if (bigfs_lookup(fs, "/voz", &ino) != (int)BIGFS_T_DIR) (void)bigfs_mkdir(fs, "/voz");
    if (bigfs_lookup(fs, HER_VOZ_PATH, &ino) >= 0) (void)bigfs_unlink(fs, HER_VOZ_PATH);
    char used[96];
    return micrec_save(HER_VOZ_PATH, used, sizeof used) != 0 ? -5 : 0;
}
static void her_voz_stop_and_transcribe(void)
{
    micrec_stop(); her_voz_wait_idle();
    struct micrec_info in; micrec_info(&in);
    voz_mic_nota(in.ms, in.overruns, in.clipped); her_voz_huecos = in.overruns != 0;   /* SOMA_1650_MICRO_SIN_HUECOS */
    if (in.ms < 400) {
        if (her_voz_ses) { her_voz_ses->d.para = 1; her_voz_ses = 0; }
        micrec_clear(); her_voz_state = 0; her_voz_say("Demasiado corto: mantén Alt pulsada mientras hablas"); return;
    }
    if (her_voz_ses) {                           /* SOMA_1647: el programa ya esta en marcha: solo falta decirle que no hay mas */
        her_voz_state = 2; her_voz_t0 = timer_get_uptime_ms();
        her_voz_ses->d.fin = 1; her_voz_ses = 0;
        return;
    }
    int r = her_voz_guarda();
    micrec_clear();
    if (r == -19) { her_voz_state = 0; her_voz_say("No hay almac\303\251n BIGFS para el audio (big format yes)"); return; }
    if (r != 0) { her_voz_state = 0; her_voz_say("No se pudo guardar el audio del dictado"); return; }
    her_voz_state = 2; her_voz_t0 = timer_get_uptime_ms();
    if (!thread_create("voz_dictado", her_voz_thread, 0)) { her_voz_state = 0; her_voz_say("No se pudo transcribir (sin hilos)"); }
}

/* SOMA_1651_ESCRIBE_ANTES (apagado; soma.dictado_escribe=on lo enciende): en un dictado de mas de 29 s, cada trozo cerrado se escribe en la aplicacion
 * sin esperar a que se suelte Alt. Solo lo que ya no puede cambiar, y solo mientras el foco siga donde se empezo. Al orbe y a la Terminal no: alli el
 * dictado entero es UNA peticion o UNA orden. Lo malo, y por eso va apagado: Esc ya no lo borra. */
static int hz_modal_abierta; extern volatile int gui_bloqueo_activo;   /* se definen mas abajo en gui.c */
static uint32_t her_voz_escrito;                 /* octetos del texto de este dictado que ya estan escritos */
static enum app_mode her_voz_escribe_app;
static void her_voz_escribe_seguro(void)
{
    static int on = -1; static uint64_t u;
    if (on < 0) on = bootinfo_has_option("soma.dictado_escribe=on");
    uint64_t now = timer_get_uptime_ms();
    if (!on || (her_voz_state != 1 && her_voz_state != 2) || now - u < 120u) return;
    u = now;
    if (current_app == APP_DESKTOP || current_app == APP_TERMINAL_SHELL || agent_global_focus || hzp_abierto || hz_modal_abierta || gui_bloqueo_activo || gui_emulador_delante()) return;
    if (her_voz_escrito && current_app != her_voz_escribe_app) return;
    static char t[2048];
    if (!voz_dicta_seguro(her_voz_escrito, t, sizeof t)) return;
    her_voz_escribe_app = current_app;
    her_voz_escrito += console_inject_text(t);
}

/* El texto entra por el teclado: lo recibe quien tenga el foco, como si se hubiera escrito. */
static void her_voz_type_text(void)
{
    int orb = current_app == APP_DESKTOP && agent_global_focus;
    if (current_app == APP_TERMINAL_SHELL && !tbg_live) {                     /* SOMA_672_DICTADO: en la Terminal, como orden */
        static char t[4096]; static int veces;
        int envia = tc_dictado(her_voz_text, t, sizeof t);
        if (t[0]) (void)console_inject_text(t);
        if (envia) (void)console_inject_text("\n");
        else if (t[0] && veces < 3) { veces++; her_voz_say("Intro lo env\303\255a (o di \"intro\" al final del dictado)"); }
        return;
    }
    if (her_voz_escrito) {                                                    /* SOMA_1651: lo que falta */
        uint32_t k = 0; while (k < her_voz_escrito && her_voz_text[k]) k++;
        uint32_t i = 0; while ((her_voz_text[i] = her_voz_text[k + i]) != 0) i++;
        her_voz_escrito = 0;
        if (!her_voz_text[0]) return;
    }
    uint32_t n = 0; while (her_voz_text[n]) n++;
    if (orb) while (n && her_voz_text[n - 1] == '.') her_voz_text[--n] = 0;     /* al orbe, sin el punto final (como 244) */
    uint32_t put = console_inject_text(her_voz_text);
    if (put < n) her_voz_say("El dictado era demasiado largo: se escribio solo una parte");
    else if (orb && n) (void)console_inject_text("\n");                         /* el orbe lo envia a SOMA */
}
#endif

/* SOMA_672_DICTADO: 'escritorio dictado texto <frase>' hace como si se hubiera dictado la frase (para probar sin microfono) */
void her_voz_simula(const char *t)
{
#if defined(__x86_64__)
    uint32_t i = 0; while (t && t[i] && i + 1 < sizeof her_voz_text) { her_voz_text[i] = t[i]; i++; } her_voz_text[i] = 0;
    her_voz_escrito = 0;
    if (i) her_voz_state = 3;
#else
    (void)t;
#endif
}

/* SOMA_1649_TEXTO_VIVO: lo que ya se ha reconocido, encima de la tarjeta del dictado: dos renglones, los ultimos. Solo es para verlo: lo que se
 * escribe en la aplicacion sigue siendo el texto final, al soltar Alt. Se apaga con soma.dictado_vivo=off. */
#define VZV_ANCHO 470
static char vzv_txt[2][160]; static int vzv_hay;
#if defined(__x86_64__)
static int vzv_parte(const char *t, int32_t ancho)           /* el final de t en dos renglones como mucho, sin partir palabras */
{
    uint32_t n = 0; while (t[n]) n++;
    vzv_txt[0][0] = vzv_txt[1][0] = 0;
    uint32_t fin = n;
    for (int r = 1; r >= 0 && fin; --r) {
        uint32_t ini = fin; char b[160];
        for (uint32_t p = fin; p-- > 0;) {                    /* palabra a palabra hacia atras, mientras quepa */
            if (p && t[p - 1] != ' ') continue;
            uint32_t l = fin - p; if (l + 5 >= sizeof b) break;
            uint32_t k = 0; if (p && r == 0) { b[k++] = '\342'; b[k++] = '\200'; b[k++] = '\246'; b[k++] = ' '; }   /* puntos suspensivos: hay mas antes */
            for (uint32_t i = 0; i < l; ++i) b[k++] = t[p + i];
            b[k] = 0;
            if (si_text_w(b, 14, 0) > ancho) break;
            for (uint32_t i = 0; i <= k; ++i) vzv_txt[r][i] = b[i];
            ini = p;
        }
        if (ini == fin) break;
        fin = ini; while (fin && t[fin - 1] == ' ') fin--;
    }
    if (!vzv_txt[0][0]) { for (uint32_t i = 0; i < sizeof vzv_txt[0]; ++i) vzv_txt[0][i] = vzv_txt[1][i]; vzv_txt[1][0] = 0; }   /* uno solo: arriba */
    return vzv_txt[0][0] != 0;
}
static int vzv_mira(int kind)                                 /* 1 = ha aparecido o cambiado: volver a pintar la tarjeta */
{
    static int on = -1; static uint64_t u;
    if (on < 0) on = !bootinfo_has_option("soma.dictado_vivo=off");
    if (!on || (kind != 1 && kind != 2)) { vzv_hay = 0; return 0; }
    uint64_t now = timer_get_uptime_ms();
    if (now - u < 120u) return 0;
    u = now;
    static char t[400];
    if (!voz_dicta_parcial(t, sizeof t)) return 0;
    vzv_hay = vzv_parte(t, VZV_ANCHO - 44);
    return 1;
}
#endif

/* En cada vuelta del bucle del escritorio. 0 = nada; 1 = la pastilla cambio (basta fb_present); 2 = hay que repintar todo. */
static int her_voz_tick_ptt(void)
{
#if defined(__x86_64__)
    uint64_t now = timer_get_uptime_ms();
    if (gui_emulador_delante() && her_voz_state != 1 && !her_voz_press_live) {   /* SOMA_1276_TECLAS_F: Alt es del ordenador emulado (los menus de Windows): ni dictado ni panel */
        int a, b; uint32_t s; console_set_alt_voice(1); console_ptt_state(&a, &b, &s); her_voz_seq_seen = s; return 0;
    }
    struct micrec_info mi; micrec_info(&mi);
    int avail = usermode_avx2_ok() && mi.available;
    console_set_alt_voice(avail);                 /* sin dictado posible, Alt vuelve a ser solo "abrir el orbe" */
    int down = 0, other = 0; uint32_t seq = 0;
    console_ptt_state(&down, &other, &seq);
    if (avail && seq != her_voz_seq_seen) {       /* nueva pulsacion de Alt */
        her_voz_seq_seen = seq;
        her_voz_press_live = 1; her_voz_press_at = now;
        her_voz_block = her_voz_state == 1 ? 0 : her_voz_why_not();   /* SOMA_1026: grabando ya por el boton, Alt lo acaba al soltar */
        if (voz_speak_state()) voz_speak_stop();       /* SOMA_250_TTS: Alt calla al orbe (y el microfono no se oye a si mismo) */
        if (!her_voz_block && her_voz_state != 1) {
            if (micrec_record(16000) == 0) { her_voz_state = 1; her_voz_t0 = now; her_voz_msg[0] = 0; her_voz_ses = 0; her_voz_ses_visto = 0; her_voz_escrito = 0; }
            else her_voz_block = "No se pudo empezar a grabar";
        }
    }
    if (!her_voz_press_live && her_voz_boton && her_voz_state == 1 && now - her_voz_t0 > HER_VOZ_MAX_MS) {   /* SOMA_1026 */
        her_voz_boton = 0; her_voz_stop_and_transcribe(); her_voz_say("M\303\241ximo 2 minutos por dictado: lo grabado se est\303\241 transcribiendo");
    }
    if (her_voz_state != 1) her_voz_boton = 0;
    if (her_voz_press_live) {
        uint64_t held = now - her_voz_press_at;
        if (other) {                              /* Alt + tecla: era un atajo, no un dictado */
            her_voz_press_live = 0;
            if (her_voz_state == 1) her_voz_discard();
        } else if (!down) {                       /* Alt soltada */
            her_voz_press_live = 0;
            if (held < HER_VOZ_TAP_MS) {          /* toque corto: el gesto de siempre (abrir el orbe) */
                if (her_voz_state == 1) her_voz_discard();
                console_post_super();
            } else if (her_voz_state == 1) her_voz_stop_and_transcribe();
        } else if (her_voz_block && held >= 400u) {   /* se mantiene pero no se puede grabar: decirlo una vez */
            her_voz_say(her_voz_block); her_voz_block = 0;
        } else if (her_voz_state == 1 && now - her_voz_t0 > HER_VOZ_MAX_MS) {
            her_voz_press_live = 0; her_voz_stop_and_transcribe();
            her_voz_say("M\303\241ximo 2 minutos por dictado: lo grabado se est\303\241 transcribiendo");
        }
    }
    if (her_voz_state == 1 && (!her_voz_press_live || now - her_voz_press_at >= HER_VOZ_TAP_MS)) her_voz_adelanta();   /* SOMA_1647: ya es un dictado */
    if (her_voz_state == 3) {
        her_voz_state = 0; her_voz_type_text();
        if (her_voz_huecos) { her_voz_huecos = 0; her_voz_say("El micr\303\263fono perdi\303\263 un trozo de audio: repasa el texto"); }
    }
    {   /* SOMA_247_HABLA: la lectura en voz alta empezo o termino: repintar (el boton de Notas cambia) y avisar si fallo */
        static uint32_t sp_seen;
        uint32_t v = voz_speak_ver();
        if (v != sp_seen) {
            sp_seen = v;
            if (!voz_speak_state() && voz_speak_msg()[0]) clip_toast_ms(voz_speak_msg(), 7000);
            return 2;
        }
    }
    now = timer_get_uptime_ms();                  /* lo de arriba puede haber tardado (guardar el audio) y fijado un aviso */
    if (her_voz_msg[0] && now - her_voz_msg_at > 5000u) her_voz_msg[0] = 0;

    /* que se ve: 1 grabando (solo pasado el toque, para no parpadear al abrir el orbe), 2 transcribiendo, 3 aviso */
    int kind = (her_voz_state == 1 && (!her_voz_press_live || now - her_voz_press_at >= HER_VOZ_TAP_MS)) ? 1
             : her_voz_state == 2 ? 2 : her_voz_msg[0] ? 3 : 0;
    her_voz_escribe_seguro();                     /* SOMA_1651 */
    (void)vzv_mira(kind);                         /* SOMA_1649 */
    if (kind != her_voz_shown_kind) {
        int was = her_voz_shown_kind; her_voz_shown_kind = kind; her_voz_last_present = now;
        return was ? 2 : 1;                       /* cambia el tamano o desaparece: repintar lo que hay debajo */
    }
    if ((kind == 1 || kind == 2) && now - her_voz_last_present >= 33u) { her_voz_last_present = now; return 1; }   /* SOMA_500_VOZ_ORBE: el orbe rueda (antes 120 ms) */
    return 0;
#else
    return 0;
#endif
}
/* SOMA_500_OSD: la tarjeta del volumen y del brillo (clipboard.c) anima la barra y se desvanece: necesita volcados mientras dura */
static int her_osd_tick(void)
{
    static int ant; static uint64_t u;
    if (clip_osd_animando()) { uint64_t now = timer_get_uptime_ms(); ant = 1; if (now - u >= 25u) { u = now; return 1; } return 0; }
    if (ant) { ant = 0; return 2; }
    return 0;
}
/* SOMA_500_VOZ_ORBE: 'escritorio dictado prueba' ensena la tarjeta del dictado sin grabar (4 s escuchando, 2,5 s transcribiendo) */
volatile int her_voz_demo_pedida;
static uint64_t her_voz_demo_t0;
static int her_voz_tick(void)
{
    uint64_t now = timer_get_uptime_ms();
    if (her_voz_demo_pedida) { her_voz_demo_pedida = 0; her_voz_demo_t0 = now; her_voz_t0 = now; }
    if (her_voz_demo_t0) {
        uint64_t t = now - her_voz_demo_t0;
        int kind = t < 4000u ? 1 : t < 6500u ? 2 : 0, was = her_voz_shown_kind;
        her_voz_shown_kind = kind;
        if (!kind) { her_voz_demo_t0 = 0; return was ? 2 : 0; }
#if defined(__x86_64__)
        vzv_hay = t > 1500u && !bootinfo_has_option("soma.dictado_vivo=off") && vzv_parte(t < 3000u ? "Esto es una prueba." : "Esto es una prueba. Mientras hablas, aqu\303\255 se ve lo que SOMA va entendiendo; al soltar Alt, lo escribe donde est\303\251 el cursor.", VZV_ANCHO - 44);   /* SOMA_1649 */
#endif
        if (was != kind) return was ? 2 : 1;
        static uint64_t u; if (now - u >= 33u) { u = now; return 1; }
        return 0;
    }
    int r = her_voz_tick_ptt(), o = her_osd_tick();
    return r > o ? r : o;
}
/* Esc mientras graba: cancela. 1 = consumido. */
static int her_voz_escape(void)
{
#if defined(__x86_64__)
    if (her_voz_state == 1) { her_voz_press_live = 0; her_voz_discard(); her_voz_say(her_voz_escrito ? "Dictado cancelado: se queda lo que ya estaba escrito" : "Dictado cancelado"); her_voz_escrito = 0; return 1; }
#endif
    return 0;
}

/* Pastilla global (la llama fb_present en cada volcado, encima de cualquier ventana).
 * SOMA_500_VOZ_ORBE: mientras se graba sale una tarjeta con un orbe vivo: el nucleo late con el volumen de la voz, dos arcos ruedan
 * a su alrededor (en sentidos contrarios) y a la derecha pasa la onda de lo que se va oyendo; al transcribir, el orbe se vuelve azul
 * y tres puntos giran. Antes era una pastilla de texto con un punto que parpadeaba. Los avisos siguen siendo una pastilla. */
static void her_ayuda_draw(void);                /* SOMA_294_AYUDA: src/ui/gui_ayuda.c (debajo de la pastilla) */
#define VZ_ONDA 28
static uint8_t vz_onda[VZ_ONDA]; static int vz_onda_i; static uint64_t vz_onda_t; static int vz_nivel_suave;
static void vz_arco(int32_t cx, int32_t cy, int32_t r, uint32_t a0, uint32_t largo, int32_t grosor16, uint32_t rgb)
{
    const int pasos = 10;
    for (int k = 0; k < pasos; ++k) {                         /* la cola del arco se desvanece */
        uint32_t a = a0 + largo * (uint32_t)k / pasos, b = a0 + largo * (uint32_t)(k + 1) / pasos;
        uint32_t al = 40u + 215u * (uint32_t)(k + 1) / pasos;
        fb_line_aa(cx * 16 + her_cs(a) * r / 64, cy * 16 + her_sn(a) * r / 64, cx * 16 + her_cs(b) * r / 64, cy * 16 + her_sn(b) * r / 64, grosor16, (al << 24) | (rgb & 0xFFFFFFu));
    }
}
static void vz_orbe(int32_t cx, int32_t cy, int32_t R, int kind, int nivel, uint64_t now)
{
    uint32_t base = kind == 1 ? 0xFB7185u : 0x60A5FAu, hondo = kind == 1 ? 0x7F1D1Du : 0x1E3A8Au;
    uint32_t lat = (uint32_t)(her_sn((uint32_t)((now % 1400u) * 1024u / 1400u)) + 1024) * 128u / 2048u;   /* respiracion 0..128 */
    int32_t rc = R * (70 + (kind == 1 ? nivel * 30 / 100 : (int)lat * 10 / 128)) / 100;
    for (int k = 3; k >= 1; --k) {                            /* halo: mas grande cuanto mas fuerte se habla */
        int32_t rr = rc + k * (2 + (kind == 1 ? nivel / 25 : 1));  /* como mucho 40 px: cabe en la tarjeta */
        uint32_t al = (uint32_t)(18 + (kind == 1 ? nivel : 30) / 4) / (uint32_t)k;
        fb_fill_rrect_aa(cx - rr, cy - rr, rr * 2, rr * 2, rr, (al << 24) | base);
    }
    fb_fill_rrect_aa(cx - rc, cy - rc, rc * 2, rc * 2, rc, 0xFF000000u | her_mix256(hondo, base, 150u + lat / 2u));
    int32_t rb = rc * 55 / 100;                               /* brillo de arriba a la izquierda */
    fb_fill_rrect_aa(cx - rc / 3 - rb / 2, cy - rc / 3 - rb / 2, rb, rb, rb / 2, 0x50FFFFFFu);
    if (kind == 1) {                                          /* dos arcos que ruedan en sentidos contrarios */
        uint32_t a1 = (uint32_t)(now % 1000u) * 1024u / 1000u, a2 = 1024u - (uint32_t)(now % 1450u) * 1024u / 1450u;
        vz_arco(cx, cy, R + 5, a1, 300u, 40, 0xFFE4E6u);
        vz_arco(cx, cy, R + 10, a2 + 512u, 220u, 28, base);
    } else {                                                  /* transcribiendo: tres puntos que giran */
        uint32_t a = (uint32_t)(now % 900u) * 1024u / 900u;
        for (int k = 0; k < 3; ++k) {
            uint32_t b = a + (uint32_t)k * 341u;
            int32_t x = cx + her_cs(b) * (R + 7) / 1024, y = cy + her_sn(b) * (R + 7) / 1024, d = 7 - k;
            fb_fill_rrect_aa(x - d / 2, y - d / 2, d, d, d / 2, 0xF0000000u | 0xBFDBFEu);
        }
    }
}
void voz_ptt_overlay_draw(void)
{
    her_ayuda_draw();                            /* SOMA_294_AYUDA */
    int kind = her_voz_shown_kind;
    if (!kind) return;
    uint32_t sw = fb_get_width(), sh = fb_get_height();
    if (sw < 200u || sh < 200u) return;
    uint64_t now = timer_get_uptime_ms();
    if (kind == 3) {                                          /* un aviso: pastilla */
        int32_t tw = si_text_w(her_voz_msg, 14, 0), pw = tw + 48, ph = 40;
        if (pw > (int32_t)sw - 20) pw = (int32_t)sw - 20;
        int32_t px = ((int32_t)sw - pw) / 2, py = (int32_t)sh - 170;
        fb_fill_rrect_aa(px, py, pw, ph, 20, 0xF0111827u);
        fb_stroke_rrect_aa(px, py, pw, ph, 20, 0xFFFBBF24u);
        si_text(px + 24, py, ph, her_voz_msg, 14, 0x00FDE68Au, 0);
        fb_damage(px - 2, py - 2, pw + 4, ph + 4);
        return;
    }
    int inst = -1, nivel = 0;
#if defined(__x86_64__)
    if (kind == 2) inst = voz_install_progress();             /* SOMA_246: 1a vez con otro modelo */
    if (kind == 1) { struct micrec_info in; micrec_info(&in); nivel = in.level > 100 ? 100 : in.level; }
#endif
    if (her_voz_demo_t0 && kind == 1) nivel = 50 + her_sn((uint32_t)(now % 700u) * 1024u / 700u) * 45 / 1024;   /* la prueba: una voz de mentira */
    vz_nivel_suave += (nivel - vz_nivel_suave) / 2;           /* sin saltos */
    if (kind == 1 && now - vz_onda_t >= 50u) { vz_onda_t = now; vz_onda[vz_onda_i] = (uint8_t)vz_nivel_suave; vz_onda_i = (vz_onda_i + 1) % VZ_ONDA; }
    int32_t pw = 470, ph = 78;
    if (pw > (int32_t)sw - 20) pw = (int32_t)sw - 20;
    int32_t px = ((int32_t)sw - pw) / 2, py = (int32_t)sh - 190;
    uint32_t borde = kind == 1 ? 0xFFFB7185u : 0xFF60A5FAu;
    fb_fill_rrect_aa(px, py, pw, ph, 24, 0xF00F1624u);
    fb_stroke_rrect_aa(px, py, pw, ph, 24, (0x90u << 24) | (borde & 0xFFFFFFu));
    vz_orbe(px + 44, py + ph / 2, 22, kind, vz_nivel_suave, now);
    char t[64]; uint32_t p = 0;
    const char *tit = kind == 1 ? "Te escucho" : inst >= 0 ? "Instalando el modelo de voz" : "Transcribiendo";
    while (*tit && p + 8 < sizeof t) t[p++] = *tit++;
    if (inst >= 0) { t[p++] = ' '; if (inst >= 10) t[p++] = (char)('0' + inst / 10 % 10); t[p++] = (char)('0' + inst % 10); t[p++] = ' '; t[p++] = '%'; }
    else { int k = (int)(now / 350u % 4u); for (int i = 0; i < k && kind == 2; ++i) t[p++] = '.'; }
    t[p] = 0;
    si_text(px + 86, py + 12, 28, t, 17, 0x00FFFFFFu, 1);
    char d[48]; p = 0;
    {   uint32_t s = (uint32_t)((now - her_voz_t0) / 1000u);
        if (s >= 60) { d[p++] = (char)('0' + s / 60 % 10); d[p++] = ':'; s %= 60; d[p++] = (char)('0' + s / 10); }
        else if (s >= 10) d[p++] = (char)('0' + s / 10);
        d[p++] = (char)('0' + s % 10); d[p++] = ' '; d[p++] = 's'; d[p] = 0; }
    si_text(px + 86, py + 42, 22, kind == 1 ? (her_voz_boton ? "Pulsa otra vez el micr\303\263fono para terminar \302\267 Esc cancela" : "Suelta Alt para terminar \302\267 Esc cancela") : "Lo escribo donde est\303\251 el cursor", 12, 0x0094A3B8u, 0);
    int32_t ox = px + pw - 126, ow = 104, oy = py + ph / 2;
    si_text(ox + ow - si_text_w(d, 12, 0), py + 8, 18, d, 12, kind == 1 ? 0x00FECDD3u : 0x00BFDBFEu, 0);
    if (kind == 1) {                                          /* la onda de lo que se va oyendo (de izquierda a derecha, la ultima a la derecha) */
        int32_t bw = ow / VZ_ONDA;
        for (int k = 0; k < VZ_ONDA; ++k) {
            int v = vz_onda[(vz_onda_i + k) % VZ_ONDA];
            int32_t h = 3 + v * 26 / 100;
            uint32_t c = her_mix256(0x475569u, 0xFB7185u, (uint32_t)(40 + k * 216 / VZ_ONDA));
            fb_fill_rrect_aa(ox + k * bw, oy + 4 - h / 2, bw - 1 > 1 ? bw - 1 : 1, h, 1, 0xFF000000u | c);
        }
    } else {                                                  /* barra indeterminada */
        int32_t bx = ox, by = oy + 2, bwid = ow;
        fb_fill_rrect_aa(bx, by, bwid, 6, 3, 0xFF1E293Bu);
        int32_t seg = bwid / 3, pos = (int32_t)((now % 1200u) * (uint32_t)(bwid + seg) / 1200u) - seg;
        int32_t a0 = pos < 0 ? 0 : pos, a1 = pos + seg > bwid ? bwid : pos + seg;
        if (a1 > a0) fb_fill_rrect_aa(bx + a0, by, a1 - a0, 6, 3, 0xFF60A5FAu);
    }
    fb_damage(px - 4, py - 4, pw + 8, ph + 8);
    if (vzv_hay) {                                            /* SOMA_1649_TEXTO_VIVO */
        int32_t h = 56, y = py - h - 8;
        fb_fill_rrect_aa(px, y, pw, h, 16, 0xF00F1624u);
        fb_stroke_rrect_aa(px, y, pw, h, 16, (0x50u << 24) | (borde & 0xFFFFFFu));
        if (vzv_txt[1][0]) { si_text(px + 22, y + 6, 22, vzv_txt[0], 14, 0x00CBD5E1u, 0); si_text(px + 22, y + 28, 22, vzv_txt[1], 14, 0x00FFFFFFu, 0); }
        else si_text(px + 22, y, h, vzv_txt[0], 14, 0x00FFFFFFu, 0);
        fb_damage(px - 2, y - 2, pw + 4, h + 4);
    }
}

/* SOMA_1026_PANEL: el dictado con un boton, para quien no sabe lo de mantener Alt: un clic empieza a grabar y otro acaba; el texto entra por el
 * teclado, a quien tenga el foco. gui_dictado_estado: -1 no hay (sin microfono o sin AVX2), 0 listo, 1 grabando, 2 transcribiendo */
int gui_dictado_estado(void)
{
#if defined(__x86_64__)
    struct micrec_info mi; micrec_info(&mi);
    if (!usermode_avx2_ok() || !mi.available) return -1;
    return her_voz_state == 1 ? 1 : her_voz_state >= 2 ? 2 : 0;
#else
    return -1;
#endif
}
int gui_dictado_alterna(void)                                    /* 1 = grabando, 2 = transcribiendo, 0 = no se pudo (y se dice por que) */
{
#if defined(__x86_64__)
    if (her_voz_state == 1) { her_voz_press_live = 0; her_voz_boton = 0; her_voz_stop_and_transcribe(); return 2; }
    if (gui_dictado_estado() < 0) { clip_toast_ms("El dictado necesita un micr\303\263fono (y un procesador con AVX2)", 4000); return 0; }
    const char *w = her_voz_why_not(); if (w) { her_voz_say(w); return 0; }
    if (voz_speak_state()) voz_speak_stop();
    if (micrec_record(16000) != 0) { her_voz_say("No se pudo empezar a grabar"); return 0; }
    her_voz_state = 1; her_voz_t0 = timer_get_uptime_ms(); her_voz_msg[0] = 0; her_voz_press_live = 0; her_voz_boton = 1; her_voz_ses = 0; her_voz_ses_visto = 0; her_voz_escrito = 0;
    return 1;
#else
    clip_toast_ms("El dictado solo est\303\241 en los equipos x86_64", 4000); return 0;
#endif
}
