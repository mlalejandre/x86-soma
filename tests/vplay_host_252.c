/* SOMA_252_VIDEO_NATIVO: el reproductor nativo (src/user/vplay) corriendo en el anfitrion contra un nucleo simulado.
 * El reproductor es el mismo codigo que va en ring 3; aqui el "nucleo" es esta prueba: alimenta el anillo con el archivo
 * a la velocidad que se pida, hace de tarjeta de sonido (una cola que se vacia en tiempo real simulado) y mira cada
 * fotograma publicado. El tiempo es simulado (solo avanza cuando el reproductor duerme): la prueba es determinista.
 *
 *   vplay_host_252 <archivo.mp4> <guion> [KiB/s]
 * guiones:  normal   reproduce entero: todos los fotogramas, en orden y a su hora respecto al audio; termina en ENDED
 *           lento    red mas lenta que el video: hay esperas ("buffering") pero no se pierde ni se desordena nada
 *           saltos   salta adelante, atras y casi al final; pausa y reanuda; cada salto continua desde donde debe
 *           flujos   SOMA_1118_SALTOS: otros flujos con el reproductor en marcha (argumentos: los otros dos archivos)
 *           corte    la descarga falla a la mitad: el reproductor acaba (no se cuelga)
 *           audio    SOMA_253: modo "solo audio": entrega PCM 16 kHz mono por el anillo de salida (opcional: archivo .pcm donde guardarlo)
 *           audio5   igual pero parando a los 5 s de audio
 *           fotogramas  SOMA_622_MONTAJE_DECOD: modo fotogramas (el editor): 20 desde el principio, salto a 3 s, atras a 0,5 s y
 *                    casi al final hasta ENDED; en orden, sin huecos, del tamano pedido. Aqui el tercer argumento es el ancho
 *                    maximo (0 = el del video) y el cuarto, un archivo donde dejar el primer fotograma tras el salto a 3 s (XRGB) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/user/vplay/vp_abi.h"
#include "../src/user/vplay/mp4.h"

static uint8_t *file; static uint64_t fsize;
static uint8_t *sh; static struct vp_ctrl *C;
static uint64_t now; static uint64_t rate_bps = 0;                 /* 0 = sin limite */
static const char *guion;
static int fallos;
#define CHECK(c, ...) do { if (!(c)) { fallos++; if (fallos < 12) { printf("  FALLO: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* --- tarjeta de sonido simulada */
#define FIFO_CAP 32768u
static int a_open; static uint32_t a_rate; static uint64_t a_fifo, a_played_bytes, a_total_written; static int a_opens;
/* --- descarga simulada */
static uint32_t feed_seq_local; static uint64_t feed_budget; static uint64_t cut_at;
/* --- observador */
static uint32_t seen_seq; static int shown; static uint64_t last_pos; static int buffering_seen;
static uint64_t frame_sum; static int step;
static uint8_t *pcm_out; static uint64_t pcm_n;
/* SOMA_863_VIDEO_SIMD: SOMA_VP_SIMD=0|2|3 fuerza el nivel de las rutinas de video (vp_simd.h); SOMA_VP_HUELLA=1 calcula una huella
 * de TODOS los pixeles de todos los fotogramas (para comparar niveles bit a bit) */
extern int vp_simd_forzado;
const char *vp_vpx_mascara(void);                           /* SOMA_866_VP9_SIMD: vp_vp9.c */
extern int vp_nucleos_video;          /* SOMA_864_VIDEO_HILOS: SOMA_VP_NUCLEOS=N decodifica con N nucleos (con hilos de verdad) */
static int con_huella; static uint64_t huella = 1469598103934665603ULL;                   /* modo audio: lo que el "nucleo" ha recogido */

/* ---- SOMA_622_MONTAJE_DECOD: el "nucleo" del modo fotogramas */
static uint32_t fr_ancho; static const char *fr_volcado; static uint32_t fr_want = 1;   /* el primer salto (al 0) lo pide main */
static int fr_paso, fr_n, fr_total; static uint32_t fr_ult, fr_desde, fr_paso_ms = 41;   /* hasta 25 fps: un hueco de un fotograma a 30 fps (66 ms) se nota igual */
static void fr_pide(uint32_t ms) { C->cmd = VP_CMD_SEEK; C->cmd_arg = ms; C->cmd_seq++; fr_want = C->cmd_seq; fr_n = 0; fr_desde = ms; fr_paso++; }
/* SOMA_948_VIDEO_REBOBINA: el guion "lista": saltos seguidos con el mismo decodificador (ms separados por comas); de cada uno, el primer
 * fotograma se vuelca en <volcado>.<n>. Es lo que hace el editor de video al mover el cabezal y con la tira de miniaturas */
static const char *fr_lista; static int fr_li;
static int fr_lista_sig(uint32_t *ms) { if (!fr_lista || !*fr_lista) return 0; *ms = (uint32_t)strtoul(fr_lista, (char **)&fr_lista, 10); if (*fr_lista == ',') fr_lista++; return 1; }
static void fr_lista_tick(void)
{
    static int pedido; uint32_t ms;
    if (!pedido) { if (!fr_lista_sig(&ms)) { C->quit = 1; return; } C->cmd = VP_CMD_SEEK; C->cmd_arg = ms; C->cmd_seq++; fr_desde = ms; pedido = 1; return; }
    if (C->cmd_ack != C->cmd_seq || C->frame_seq == C->frame_ack) { if (C->state == VP_ST_ERROR) C->quit = 1; return; }
    if (C->frame_gen == C->cmd_seq) {
        const uint32_t *px = (const uint32_t *)(sh + VP_FR_OFF + (size_t)C->frame_buf * VP_FR_BYTES); uint32_t w = C->w, h = C->h; char n[256];
        CHECK(C->frame_pts_ms >= fr_desde && C->frame_pts_ms <= fr_desde + 45, "salto %d: tras pedir %u ms sale el de %u ms", fr_li, fr_desde, C->frame_pts_ms);
        snprintf(n, sizeof n, "%s.%d", fr_volcado, fr_li++); FILE *o = fopen(n, "wb"); if (o) { fwrite(&w, 4, 1, o); fwrite(&h, 4, 1, o); fwrite(px, 4, (size_t)w * h, o); fclose(o); }
        shown++; pedido = 0;
    }
    C->frame_ack = C->frame_seq;
}
static void fr_tick(void)
{
    if (fr_lista) { fr_lista_tick(); return; }
    if (C->state == VP_ST_ERROR) { C->quit = 1; return; }
    if (C->cmd_ack != fr_want) return;
    if (C->frame_seq != C->frame_ack) {
        uint32_t pts = C->frame_pts_ms, w = C->w, h = C->h;
        if (C->frame_gen != fr_want) { C->frame_ack = C->frame_seq; return; }
        const uint32_t *px = (const uint32_t *)(sh + VP_FR_OFF + (size_t)(C->frame_buf & 1u) * VP_FR_BYTES);
        if (fr_ancho) CHECK(w == (fr_ancho & ~1u), "ancho %u, pedido %u", w, fr_ancho);
        CHECK(w >= 16 && h >= 16 && w <= VP_MAX_W && h <= VP_MAX_H, "fotograma de %ux%u", w, h);
        if (fr_n == 0) {
            CHECK(pts >= fr_desde && pts <= fr_desde + fr_paso_ms + 1, "tras pedir %u ms el primero es el de %u ms", fr_desde, pts);
            if (fr_paso == 2 && fr_volcado) { FILE *o = fopen(fr_volcado, "wb"); if (o) { fwrite(&w, 4, 1, o); fwrite(&h, 4, 1, o); fwrite(px, 4, (size_t)w * h, o); fclose(o); } }
        } else CHECK(pts > fr_ult && pts <= fr_ult + fr_paso_ms + 1, "de %u ms se pasa a %u ms (hueco o desorden)", fr_ult, pts);
        uint64_t sm = 0; for (uint32_t i = 0; i < w * h; i += 97) sm += px[i] & 0xFFFFFF;
        frame_sum += sm;
        fr_ult = pts; fr_n++; fr_total++; shown++;
        C->frame_ack = C->frame_seq;
        if (fr_paso == 1 && fr_n == 20) fr_pide(3000);
        else if (fr_paso == 2 && fr_n == 15) fr_pide(500);
        else if (fr_paso == 3 && fr_n == 10) fr_pide(C->dur_ms > 700 ? C->dur_ms - 600 : 0);
        return;
    }
    if (C->state == VP_ST_ENDED && fr_paso == 4) {
        CHECK(fr_n >= 10 && fr_n <= 25, "del final salen %d fotogramas", fr_n);
        C->quit = 1;
    }
}
/* SOMA_1118_SALTOS: guion "flujos": el nucleo cambia de flujo con el reproductor en marcha (vplay_sys.c, vps_flujo). fl_f: los archivos; el segundo empieza en el segundo 20 */
static struct { uint8_t *d; uint64_t n; } fl_f[4]; static int fl_n, fl_cola[4], fl_nc, fl_en; static uint32_t fl_ms[4]; static uint64_t fl_t0; static uint32_t fl_seq0;
static void fl_pide(int f, uint32_t ms) { fl_cola[fl_nc] = f; fl_ms[fl_nc++] = ms; }
static void fl_tick(void)
{
    static int foto; static uint32_t antes;
    if (fl_en) {
        if (C->flujo_visto != C->cmd_seq) return;
        CHECK(!a_open, "al cambiar de flujo el sonido de antes sigue abierto");
        file = fl_f[fl_en - 1].d; fsize = fl_f[fl_en - 1].n; feed_seq_local = C->want_seq; C->feed_seq = feed_seq_local; C->in_base = C->in_end = 0; C->feed_error = 0; C->file_size = VP_VIVO; C->flujo_ok = C->cmd_seq; fl_en = 0;
        return;
    }
    if (fl_nc) { fl_en = fl_cola[0] + 1; C->cmd = VP_CMD_FLUJO; C->cmd_arg = fl_ms[0]; C->cmd_seq++; antes = fl_ms[0]; fl_nc--; for (int i = 0; i < fl_nc; ++i) { fl_cola[i] = fl_cola[i + 1]; fl_ms[i] = fl_ms[i + 1]; } fl_t0 = now; fl_seq0 = C->frame_seq; foto = 0; return; }
    if (C->state != VP_ST_PLAYING) return;
    if (step && !foto && C->frame_seq != fl_seq0) { foto = 1; CHECK(now - fl_t0 < 120, "del cambio %d a la primera imagen pasan %llu ms", step, (unsigned long long)(now - fl_t0)); CHECK(C->pos_ms >= antes - 60 && C->pos_ms < antes + 200, "tras el cambio %d esta en %u y se pidio %u", step, C->pos_ms, antes); }
    if (step == 0 && C->pos_ms > 5000) { step = 1; fl_pide(1, 21030); }                      /* otro sitio: el flujo empieza en el segundo 20 */
    else if (step == 1 && foto && C->pos_ms > 22000 && C->pos_ms < 23000) { step = 2; fl_pide(2, 1500); fl_pide(1, 25000); fl_pide(0, 2500); }      /* arrastrar: solo vale el ultimo */
    else if (step == 2 && foto && C->pos_ms > 3300 && C->pos_ms < 4000) { step = 3; fl_pide(2, 6000); }      /* uno sin sonido, hasta el final */
}
static void kernel_tick(uint32_t ms)
{
    now += ms; if (!strcmp(guion, "flujos")) fl_tick();
    if (a_open) {                                                  /* suena lo que haya en la cola */
        uint64_t b = (uint64_t)a_rate * 4u * ms / 1000u; if (b > a_fifo) b = a_fifo;
        a_fifo -= b; a_played_bytes += b;
    }
    if (C->want_seq != feed_seq_local) { feed_seq_local = C->want_seq; C->in_base = C->in_end = C->want_off; C->feed_seq = feed_seq_local; }
    feed_budget += rate_bps ? rate_bps * ms / 1000u : (4u << 20);
    while (feed_budget && C->in_end < fsize && !C->feed_error) {
        if (cut_at && C->in_end >= cut_at) { C->feed_error = 1; break; }
        uint64_t room = C->in_keep + VP_IN_CAP > C->in_end ? C->in_keep + VP_IN_CAP - C->in_end : 0;
        uint64_t n = fsize - C->in_end; if (n > room) n = room; if (n > feed_budget) n = feed_budget; if (n > 65536) n = 65536;
        if (!n) break;
        for (uint64_t i = 0; i < n; ++i) sh[VP_IN_OFF + (C->in_end + i) % VP_IN_CAP] = file[C->in_end + i];
        C->in_end += n; feed_budget -= n;
    }
    if (feed_budget > (8u << 20)) feed_budget = 8u << 20;
    if (C->mode == VP_MODE_AUDIO) {                                /* recoge la salida */
        uint64_t w = C->out_w, r = C->out_r;
        CHECK(w >= r && w - r <= VP_OUT_CAP, "anillo de salida incoherente: out_w %llu out_r %llu", (unsigned long long)w, (unsigned long long)r);
        while (r < w) { pcm_out[pcm_n++] = sh[VP_FR_OFF + r % VP_OUT_CAP]; r++; }
        C->out_r = r;
    }
    if (C->buffering) buffering_seen++;
    if (C->mode == VP_MODE_FRAMES) { fr_tick(); return; }          /* SOMA_622 */
    if (C->frame_seq != seen_seq) {                                /* fotograma nuevo: a que hora del audio ha salido */
        seen_seq = C->frame_seq; shown++;
        const uint32_t *px = (const uint32_t *)(sh + VP_FR_OFF + (size_t)C->frame_buf * VP_FR_BYTES);
        uint64_t s = 0; for (uint32_t i = 0; i < C->w * C->h; i += 97) s += px[i] & 0xFFFFFF;
        frame_sum += s;
        if (con_huella) for (uint32_t i = 0; i < C->w * C->h; ++i) huella = (huella ^ (px[i] & 0xFFFFFF)) * 1099511628211ULL;   /* SOMA_863 */
        CHECK(C->w >= 16 && C->w <= VP_MAX_W && C->h >= 16 && C->h <= VP_MAX_H, "fotograma de %ux%u", C->w, C->h);
    }
    /* --- guion */
    if ((!strcmp(guion, "vivo") || (!strcmp(guion, "flujos") && !fl_en)) && C->in_end >= fsize) C->feed_error = 1;      /* SOMA_1032_VIDEO: un flujo: no se sabe lo que ocupa y se acaba cuando se acaba */
    if (!strcmp(guion, "vivo") && step == 0 && now > 3000) {                   /* empieza en pausa y en 4,3 s: tiene que ensenar esa imagen, solo esa, y no andar */
        CHECK(shown == 1 && C->state == VP_ST_PLAYING, "en pausa ha ensenado %d fotogramas (estado %u)", shown, C->state);
        CHECK(C->pos_ms >= 4280 && C->pos_ms <= 4360, "empieza en %u y no en 4300", C->pos_ms); C->paused = 0; step = 1;
    }
    if (!strcmp(guion, "saltos") && C->state == VP_ST_PLAYING) {
        uint32_t dur = C->dur_ms;
        if (step == 0 && C->pos_ms > 1500) { C->cmd = VP_CMD_SEEK; C->cmd_arg = dur * 6 / 10; C->cmd_seq++; step = 1; }
        else if (step == 1 && C->cmd_ack == C->cmd_seq && C->pos_ms > dur * 6 / 10 + 1200) {
            CHECK(C->pos_ms < dur * 6 / 10 + 2500, "tras saltar al 60%% la posicion es %u de %u", C->pos_ms, dur);
            C->cmd = VP_CMD_SEEK; C->cmd_arg = dur / 10; C->cmd_seq++; step = 2;
        } else if (step == 2 && C->cmd_ack == C->cmd_seq && C->pos_ms > dur / 10 + 800 && C->pos_ms < dur / 2) {
            C->paused = 1; step = 3; last_pos = now;
        } else if (step == 3 && now - last_pos > 3000) {
            static uint32_t p0; static int in; if (!in) { in = 1; p0 = C->pos_ms; last_pos = now; return; }
            CHECK(C->pos_ms <= p0 + 20, "en pausa la posicion avanza: %u -> %u", p0, C->pos_ms);
            C->paused = 0; step = 4; last_pos = C->pos_ms;
        } else if (step == 4 && C->pos_ms > last_pos + 1000) {
            C->cmd = VP_CMD_SEEK; C->cmd_arg = dur > 1500 ? dur - 1500 : 0; C->cmd_seq++; step = 5;
        }
    }
}

static uint64_t e_now(void) { return now; }
static void e_sleep(uint32_t ms) { if (C->state == VP_ST_ENDED && step != 0 && step != 5 && strcmp(guion, "saltos") == 0) { } kernel_tick(ms ? ms : 1); if (now > 4000000u) { printf("  FALLO: la prueba no termina (estado %u, pos %u)\n", C->state, C->pos_ms); exit(1); }
    if (C->mode != VP_MODE_FRAMES && (C->state == VP_ST_ENDED || C->state == VP_ST_ERROR) && (strcmp(guion, "saltos") || step >= 5 || C->state == VP_ST_ERROR) && (strcmp(guion, "flujos") || (step == 3 && !fl_en && !fl_nc) || now > 60000)) C->quit = 1; }   /* SOMA_622: el modo fotogramas sale por su guion */
static int e_aopen(uint32_t rate) { if (rate != 44100 && rate != 48000 && rate != 32000 && rate != 24000 && rate != 22050) return -22; a_open = 1; a_rate = rate; a_fifo = 0; a_played_bytes = 0; a_opens++; return 0; }
static int64_t e_awrite(const void *p, uint32_t n) { (void)p; if (!a_open) return -9; n &= ~3u; uint64_t room = FIFO_CAP - a_fifo; if (n > room) n = (uint32_t)room; a_fifo += n; a_total_written += n; return n; }
static int e_astatus(uint64_t *fr, uint64_t *us) { if (!a_open) return -9; *fr = FIFO_CAP - a_fifo; *us = a_played_bytes * 1000000u / ((uint64_t)a_rate * 4u); return 0; }
static void e_aclose(void) { a_open = 0; }

int main(int argc, char **argv)
{
    if (argc < 3) { printf("uso: %s archivo.mp4 normal|lento|saltos|corte [KiB/s]\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb"); if (!f) { printf("no se puede abrir %s\n", argv[1]); return 2; }
    fseek(f, 0, SEEK_END); fsize = (uint64_t)ftell(f); fseek(f, 0, SEEK_SET);
    file = (uint8_t *)malloc(fsize); if (fread(file, 1, fsize, f) != fsize) return 2;
    fclose(f);
    { const char *e = getenv("SOMA_VP_SIMD"); if (e) vp_simd_forzado = atoi(e); e = getenv("SOMA_VP_NUCLEOS"); if (e) vp_nucleos_video = atoi(e); con_huella = getenv("SOMA_VP_HUELLA") != 0; }   /* SOMA_863 */
    { const char *m = vp_vpx_mascara(); if (m) setenv("VPX_SIMD_CAPS_MASK", m, 1); }   /* SOMA_866_VP9_SIMD: la misma cota que en ring 3 */
    guion = argv[2]; int audio_mode = !strncmp(guion, "audio", 5);
    if (argc > 3 && !strcmp(guion, "flujos")) for (int i = 3; i < argc && fl_n < 3; ++i) {
        if (i == 3) { fl_f[0].d = file; fl_f[0].n = fsize; fl_n = 1; }
        FILE *g = fopen(argv[i], "rb"); if (!g) { printf("no se puede abrir %s\n", argv[i]); return 2; }
        fseek(g, 0, SEEK_END); uint64_t n = (uint64_t)ftell(g); fseek(g, 0, SEEK_SET); uint8_t *d = (uint8_t *)malloc(n); if (fread(d, 1, n, g) != n) return 2;
        fclose(g); fl_f[fl_n].d = d; fl_f[fl_n++].n = n;
    }
    else if (argc > 3 && strcmp(guion, "fotogramas")) rate_bps = (uint64_t)atoi(argv[3]) * 1024u;
    if (!strcmp(guion, "corte")) cut_at = fsize / 2;
    sh = (uint8_t *)calloc(1, VP_SH_BYTES); C = (struct vp_ctrl *)sh;
    pcm_out = (uint8_t *)malloc(64u << 20);
    if (audio_mode) { C->mode = VP_MODE_AUDIO; C->out_max_ms = !strcmp(guion, "audio5") ? 5000 : 0; }
    int fr_mode = !strcmp(guion, "fotogramas");                    /* SOMA_622 */
    if (fr_mode) {
        C->mode = VP_MODE_FRAMES; fr_ancho = argc > 3 ? (uint32_t)atoi(argv[3]) : 0; C->max_w = fr_ancho; rate_bps = 0;
        fr_volcado = argc > 4 ? argv[4] : 0; C->cmd = VP_CMD_SEEK; C->cmd_arg = 0; C->cmd_seq = 1; fr_paso = 1;
        if (argc > 5) { fr_lista = argv[5]; C->cmd_seq = 0; }          /* SOMA_948 */
    }
    C->magic = VP_MAGIC; C->version = VP_VERSION; C->file_size = fsize;
    if (!strcmp(guion, "vivo")) { C->file_size = VP_VIVO; C->paused = 1; C->cmd = VP_CMD_SEEK; C->cmd_arg = 4300; C->cmd_seq = 1; }      /* SOMA_1032_VIDEO */
    if (!strcmp(guion, "flujos")) { C->file_size = VP_VIVO; C->cmd = VP_CMD_SEEK; C->cmd_arg = 4300; C->cmd_seq = 1; }      /* SOMA_1118 */
    struct vp_env env = { e_now, e_sleep, e_aopen, e_awrite, e_astatus, e_aclose };
    int r = vp_run(&env, sh);
    /* cuantos fotogramas y cuanto audio tiene el archivo, segun su indice */
    uint64_t mo = 0, ms = 0, at = 0; struct mp4_info in; memset(&in, 0, sizeof in);
    for (int k = 0; k < 16 && strcmp(guion, "vivo") && strcmp(guion, "flujos"); ++k) { int q = mp4_find_moov(file + at, fsize - at, at, fsize, &mo, &ms); if (q == 1) { mp4_parse_moov(file + mo, ms, &in); break; } if (q < 0) break; at = mo; }
    printf("[%s] estado %u, pos %u de %u ms, fotogramas %d de %u (tarde %u), errores %u, esperas %d, audio %llu bytes, t=%llu ms%s%s\n", guion, C->state, C->pos_ms, C->dur_ms, shown, in.v.nsamples,
           C->frames_late, C->errors, buffering_seen, (unsigned long long)a_total_written, (unsigned long long)now, C->err[0] ? " | " : "", C->err);
    CHECK(r == 0 || !strcmp(guion, "corte"), "vp_run devuelve %d", r);
    if (audio_mode) {
        if (argc > 4) { FILE *o = fopen(argv[4], "wb"); if (o) { fwrite(pcm_out, 1, pcm_n, o); fclose(o); } }
        printf("[%s] PCM 16 kHz mono: %llu bytes (%llu ms) de %u ms\n", guion, (unsigned long long)pcm_n, (unsigned long long)(pcm_n / 32), C->dur_ms);
        CHECK(C->state == VP_ST_ENDED, "el modo audio no termina en ENDED (estado %u)", C->state);
        CHECK(C->errors == 0, "errores de decodificacion de audio: %u", C->errors);
        CHECK(C->frames_shown == 0 && !a_open && a_total_written == 0, "el modo audio no debe reproducir ni abrir el audio del sistema");
        if (!strcmp(guion, "audio5")) CHECK(pcm_n >= 5u * 32000u && pcm_n <= 5u * 32000u + 2u * 32000u / 10u * 3u, "con limite de 5 s salen %llu bytes", (unsigned long long)pcm_n);
        else CHECK(pcm_n / 32 + 150 >= C->dur_ms && pcm_n / 32 <= (uint64_t)C->dur_ms + 150, "audio %llu ms para %u ms", (unsigned long long)(pcm_n / 32), C->dur_ms);
        printf("[vplay_host_252 %s] %s\n", guion, fallos ? "FALLOS" : "OK");
        return fallos ? 1 : 0;
    }
    if (fr_mode) {                                                 /* SOMA_622 */
        if (!fr_volcado || argc < 6) CHECK(fr_paso == 4, "el guion de fotogramas se quedo en el paso %d (%d fotogramas)", fr_paso, fr_total);
        CHECK(C->errors == 0, "errores de decodificacion: %u", C->errors);
        CHECK(!a_open && a_total_written == 0, "el modo fotogramas no debe abrir el audio del sistema");
        printf("[vplay_host_252 fotogramas %u] %d fotogramas, %s (suma de imagen %llu)\n", fr_ancho, fr_total, fallos ? "FALLOS" : "OK", (unsigned long long)frame_sum);
        return fallos ? 1 : 0;
    }
    if (!strcmp(guion, "normal") || !strcmp(guion, "lento")) {
        CHECK(C->state == VP_ST_ENDED, "no termina en ENDED");
        CHECK(!in.v.nsamples || (C->frames_shown + C->frames_late == in.v.nsamples && C->frames_late <= in.v.nsamples / 50), "fotogramas publicados %u + tarde %u != %u", C->frames_shown, C->frames_late, in.v.nsamples);   /* SOMA_865: WebM/MKV no tienen indice MP4 */
        CHECK((uint32_t)shown * 100 >= C->frames_shown * 95, "el nucleo solo ha visto %d de %u fotogramas", shown, C->frames_shown);
        CHECK(C->errors == 0, "errores de decodificacion: %u", C->errors);
        uint64_t esperado = in.a.present ? (uint64_t)in.a.nsamples * 1024u * 4u : 0;
        CHECK(!in.a.present || (a_total_written > esperado * 97 / 100 && a_total_written <= esperado * 2 + 8192), "audio escrito %llu, esperado ~%llu", (unsigned long long)a_total_written, (unsigned long long)esperado);
        CHECK(now + 400 >= C->dur_ms && (rate_bps || now < (uint64_t)C->dur_ms + 1500), "duracion simulada %llu ms para un video de %u ms", (unsigned long long)now, C->dur_ms);
        if (!strcmp(guion, "lento")) CHECK(buffering_seen > 0 || now > (uint64_t)C->dur_ms + 2000, "con la red lenta deberia haber esperas (o tardar mas que el video)");
        else CHECK(buffering_seen < 40, "esperas sin motivo: %d", buffering_seen);
    } else if (!strcmp(guion, "saltos")) {
        CHECK(step == 5, "el guion se quedo en el paso %d", step);
        CHECK(C->state == VP_ST_ENDED, "no termina tras saltar cerca del final");
        CHECK(shown > 60 && C->errors == 0, "fotogramas %d, errores %u", shown, C->errors);
        CHECK(!in.a.present || a_opens >= 4, "el audio se abre %d veces (una por salto)", a_opens);
    } else if (!strcmp(guion, "vivo")) {                           /* 8 s a 25 por segundo, desde 4,3: 92 o 93 fotogramas */
        CHECK(step == 1 && C->state == VP_ST_ENDED, "el flujo no termina (paso %d, estado %u)", step, C->state);
        CHECK(C->errors == 0 && C->frames_shown + C->frames_late >= 91 && C->frames_shown + C->frames_late <= 94 && C->frames_late < 4, "fotogramas %u + tarde %u, errores %u", C->frames_shown, C->frames_late, C->errors);
        CHECK(C->pos_ms >= 7700 && C->pos_ms <= 8200 && now > 3000 + 3400, "acaba en %u ms, a los %llu", C->pos_ms, (unsigned long long)now);
    } else if (!strcmp(guion, "flujos")) {                         /* SOMA_1118_SALTOS */
        CHECK(step == 3 && C->state == VP_ST_ENDED, "los cambios de flujo no acaban (paso %d, estado %u, pos %u)", step, C->state, C->pos_ms);
        CHECK(C->errors == 0 && C->pos_ms >= 7700 && C->pos_ms <= 8200, "errores %u, acaba en %u", C->errors, C->pos_ms);
    } else if (!strcmp(guion, "corte")) {
        CHECK(C->state == VP_ST_ENDED || C->state == VP_ST_ERROR, "con la descarga cortada el estado es %u", C->state);
        CHECK(mo > cut_at || shown > 10, "con el indice al principio, antes del corte se vieron %d fotogramas", shown);
    }
    if (con_huella) printf("[vplay_host_252 %s] huella %016llx de %d fotogramas\n", guion, (unsigned long long)huella, shown);   /* SOMA_863 */
    printf("[vplay_host_252 %s] %s (suma de imagen %llu)\n", guion, fallos ? "FALLOS" : "OK", (unsigned long long)frame_sum);
    return fallos ? 1 : 0;
}
