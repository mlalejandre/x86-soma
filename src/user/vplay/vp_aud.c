/* SOMA_581_MEDIA_AUDIO: archivos de solo sonido en el reproductor aislado (vplay, ring 3): MP3 (minimp3, CC0), FLAC (dr_flac,
 * dominio publico o MIT-0) y Ogg Vorbis (stb_vorbis, dominio publico o MIT), en third_party/audio.
 *
 * El archivo llega por el anillo de la memoria compartida (vp_lee). MP3 y FLAC se leen a trozos segun hacen falta (con saltos);
 * Ogg Vorbis se lee entero en el monton (stb_vorbis no sabe leer de otra manera sin stdio), hasta 96 MiB.
 * El reloj es el del audio, como con los MP4: posicion = instante del ultimo salto + lo que ya ha sonado. Se decodifica con unos
 * 300 ms de adelanto. Si la tarjeta no acepta la frecuencia del archivo, se pasa a 48 kHz (interpolacion lineal). */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"

#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_STDIO
#include "minimp3_ex.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_WCHAR
#define DR_FLAC_NO_OGG
#include "dr_flac.h"
int vp_ogg_abre(const uint8_t *buf, uint32_t n, uint32_t *rate, uint32_t *ch, uint64_t *total);   /* vp_ogg.c */
uint32_t vp_ogg_saca(int16_t *o, uint32_t tramas, uint32_t ch);
void vp_ogg_salta(uint64_t trama);

#define AHEAD_US  300000u
#define OGG_MAX   (96u << 20)
#define TROZO     2048u                                   /* tramas por vuelta */

static struct vp_ctrl *C; static struct vp_env *E;
static int tipo_;
static uint64_t cur;                                      /* cursor del archivo para los decodificadores */
static uint32_t rate, ch; static uint64_t total;          /* total de tramas (0 = no se sabe) */
static mp3dec_ex_t *mp3; static mp3dec_io_t mp3io;
static drflac *flac;
static uint8_t *ogg_buf;

/* SOMA_630_MONTAJE_ACABADO: WAV PCM de 16 bits (las voces en off que graba Montaje, y cualquier otro) */
static uint64_t wav_ini, wav_fin;
int vp_aud_tipo(const uint8_t *h, uint32_t n)
{
    if (n >= 12 && h[0] == 'R' && h[1] == 'I' && h[2] == 'F' && h[3] == 'F' && h[8] == 'W' && h[9] == 'A' && h[10] == 'V' && h[11] == 'E') return 4;
    if (n >= 12 && h[4] == 'f' && h[5] == 't' && h[6] == 'y' && h[7] == 'p') return 0;          /* MP4 */
    if (n >= 4 && h[0] == 'f' && h[1] == 'L' && h[2] == 'a' && h[3] == 'C') return 2;
    if (n >= 4 && h[0] == 'O' && h[1] == 'g' && h[2] == 'g' && h[3] == 'S') {
        for (uint32_t i = 0; i + 6 <= n; i++) if (h[i] == 1 && !memcmp(h + i + 1, "vorbis", 6)) return 3;
        for (uint32_t i = 0; i + 8 <= n; i++) if (!memcmp(h + i, "OpusHead", 8)) return -1;
        return 3;
    }
    if (n >= 3 && h[0] == 'I' && h[1] == 'D' && h[2] == '3') {                                  /* ID3 delante: FLAC o MP3 */
        return 1;
    }
    if (n >= 2 && h[0] == 0xFF && (h[1] & 0xE0) == 0xE0 && (h[1] & 0x06) != 0) return 1;      /* sincronia MPEG, capa 1, 2 o 3 */
    return 0;
}

/* ---- lectura del archivo (desde el anillo, esperando lo que falte) */
static size_t lee(void *buf, size_t n)
{
    uint64_t fs = C->file_size;
    if (cur >= fs) return 0;
    if (n > fs - cur) n = (size_t)(fs - cur);
    size_t hecho = 0;
    while (hecho < n) {
        uint32_t k = n - hecho > 65536u ? 65536u : (uint32_t)(n - hecho);
        if (vp_lee(cur, k, (uint8_t *)buf + hecho) < 0) break;
        cur += k; hecho += k;
    }
    return hecho;
}
static size_t mp3_lee(void *buf, size_t n, void *u) { (void)u; return lee(buf, n); }
static int mp3_salta(uint64_t pos, void *u) { (void)u; if (pos > C->file_size) return -1; cur = pos; return 0; }
static size_t flac_lee(void *u, void *buf, size_t n) { (void)u; return lee(buf, n); }
static drflac_bool32 flac_salta(void *u, int off, drflac_seek_origin o)
{
    (void)u;
    int64_t base = o == DRFLAC_SEEK_SET ? 0 : o == DRFLAC_SEEK_CUR ? (int64_t)cur : (int64_t)C->file_size;
    int64_t p = base + off;
    if (p < 0) return DRFLAC_FALSE;                                    /* mas alla del final: las lecturas dan 0 */
    cur = (uint64_t)p; return DRFLAC_TRUE;
}
static drflac_bool32 flac_donde(void *u, drflac_int64 *p) { (void)u; *p = (drflac_int64)cur; return DRFLAC_TRUE; }

static int abre(void)
{
    cur = 0;
    if (tipo_ == 1) {
        mp3 = (mp3dec_ex_t *)calloc(1, sizeof *mp3);
        if (!mp3) return 0;
        mp3io.read = mp3_lee; mp3io.read_data = 0; mp3io.seek = mp3_salta; mp3io.seek_data = 0;
        if (mp3dec_ex_open_cb(mp3, &mp3io, MP3D_SEEK_TO_SAMPLE)) return 0;
        rate = (uint32_t)mp3->info.hz; ch = (uint32_t)mp3->info.channels;
        total = ch ? mp3->samples / ch : 0;
        if (!total && mp3->info.bitrate_kbps) {                                   /* sin indice: por el tamano y la tasa */
            uint64_t bytes = C->file_size > mp3->start_offset ? C->file_size - mp3->start_offset : C->file_size;
            total = bytes * 8u / ((uint64_t)mp3->info.bitrate_kbps * 1000u) * rate;
        }
    } else if (tipo_ == 4) {                                     /* SOMA_630: WAV: los trozos "fmt " y "data" */
        uint8_t c[8]; uint64_t off = 12, fs = C->file_size; int fmt = 0;
        while (off + 8 <= fs) {
            cur = off; if (lee(c, 8) != 8) return 0;
            uint32_t tam = (uint32_t)c[4] | (uint32_t)c[5] << 8 | (uint32_t)c[6] << 16 | (uint32_t)c[7] << 24;
            if (c[0] == 'f' && c[1] == 'm' && c[2] == 't' && c[3] == ' ') {
                uint8_t f[16]; if (tam < 16 || lee(f, 16) != 16) return 0;
                uint32_t form = f[0] | f[1] << 8, bits = f[14] | f[15] << 8;
                ch = f[2] | f[3] << 8; rate = (uint32_t)f[4] | (uint32_t)f[5] << 8 | (uint32_t)f[6] << 16 | (uint32_t)f[7] << 24;
                if ((form != 1 && form != 0xFFFE) || bits != 16) { vp_falla("WAV que no es PCM de 16 bits"); return -1; }
                fmt = 1;
            } else if (c[0] == 'd' && c[1] == 'a' && c[2] == 't' && c[3] == 'a') {
                if (!fmt) return 0;
                wav_ini = off + 8; wav_fin = wav_ini + tam; if (wav_fin > fs) wav_fin = fs;
                total = ch ? (wav_fin - wav_ini) / (2u * ch) : 0; cur = wav_ini;
                break;
            }
            off += 8u + tam + (tam & 1u);
        }
        if (!wav_ini) return 0;
    } else if (tipo_ == 2) {
        flac = drflac_open(flac_lee, flac_salta, flac_donde, 0, 0);
        if (!flac) return 0;
        rate = flac->sampleRate; ch = flac->channels; total = flac->totalPCMFrameCount;
    } else {
        uint64_t fs = C->file_size;
        if (fs > OGG_MAX) { vp_falla("Archivo Ogg demasiado grande (mas de 96 MB)"); return -1; }
        ogg_buf = (uint8_t *)malloc((size_t)fs);
        if (!ogg_buf || lee(ogg_buf, (size_t)fs) != (size_t)fs) return 0;
        if (!vp_ogg_abre(ogg_buf, (uint32_t)fs, &rate, &ch, &total)) return 0;
    }
    return rate >= 8000 && rate <= 192000 && ch >= 1 && ch <= 8;
}
/* hasta n tramas de 16 bits entrelazadas (ch canales) */
static uint32_t saca(int16_t *o, uint32_t n)
{
    if (tipo_ == 4) {                                             /* SOMA_630 */
        uint64_t queda = cur < wav_fin ? (wav_fin - cur) / (2u * ch) : 0; if (n > queda) n = (uint32_t)queda;
        return (uint32_t)(lee(o, (size_t)n * 2u * ch) / (2u * ch));
    }
    if (tipo_ == 1) return (uint32_t)(mp3dec_ex_read(mp3, o, (size_t)n * ch) / ch);
    if (tipo_ == 2) return (uint32_t)drflac_read_pcm_frames_s16(flac, n, o);
    return vp_ogg_saca(o, n, ch);
}
static void salta(uint64_t trama)
{
    if (total && trama >= total) trama = total ? total - 1 : 0;
    if (tipo_ == 4) cur = wav_ini + trama * 2u * ch;           /* SOMA_630 */
    else if (tipo_ == 1) (void)mp3dec_ex_seek(mp3, trama * ch);
    else if (tipo_ == 2) (void)drflac_seek_to_pcm_frame(flac, trama);
    else vp_ogg_salta(trama);
}

/* ---- salida: estereo de 16 bits a la frecuencia de la tarjeta */
static uint32_t out_rate; static uint64_t rs_pos;        /* remuestreo: posicion en 1/65536 de trama de entrada */
static int16_t rs_prev[2]; static int rs_hay;
static int16_t *pcm_in, *pcm_out; static uint32_t pend_n, pend_i;   /* lo convertido que aun no ha cabido */
static uint32_t a_estereo(const int16_t *in, uint32_t n, int16_t *o)
{
    for (uint32_t i = 0; i < n; i++) {
        int16_t l = in[(size_t)i * ch], r = ch > 1 ? in[(size_t)i * ch + 1] : l;
        o[2 * i] = l; o[2 * i + 1] = r;
    }
    return n;
}
static uint32_t remuestrea(int16_t *est, uint32_t n, int16_t *o, uint32_t cap)   /* est: estereo a "rate" -> o a out_rate */
{
    if (out_rate == rate) { memcpy(o, est, (size_t)n * 4u); return n; }
    uint64_t paso = ((uint64_t)rate << 16) / out_rate; uint32_t k = 0;
    if (!rs_hay && n) { rs_prev[0] = est[0]; rs_prev[1] = est[1]; rs_hay = 1; }
    while (k < cap) {
        uint64_t i = rs_pos >> 16; uint32_t f = (uint32_t)(rs_pos & 0xFFFF);
        if (i >= n) break;
        const int16_t *a = i == 0 ? rs_prev : est + (i - 1) * 2, *b = est + i * 2;
        o[2 * k] = (int16_t)(a[0] + (((int32_t)b[0] - a[0]) * (int32_t)f >> 16));
        o[2 * k + 1] = (int16_t)(a[1] + (((int32_t)b[1] - a[1]) * (int32_t)f >> 16));
        k++; rs_pos += paso;
    }
    if (n) { rs_prev[0] = est[(n - 1) * 2]; rs_prev[1] = est[(n - 1) * 2 + 1]; }
    rs_pos -= (uint64_t)n << 16;
    return k;
}

int vp_aud_run(int tipo)
{
    C = vp_ctrl(); E = vp_env(); tipo_ = tipo;
    if (tipo < 0) { vp_falla("Ogg Opus: SOMA aun no tiene su decodificador"); while (!C->quit) E->sleep_ms(20); return 1; }
    int r = abre();
    if (r <= 0) {
        if (!r) vp_falla(tipo == 1 ? "No es un MP3 que SOMA sepa leer" : tipo == 2 ? "No es un FLAC que SOMA sepa leer" : tipo == 4 ? "No es un WAV que SOMA sepa leer" : "No es un Ogg Vorbis que SOMA sepa leer");
        while (!C->quit) E->sleep_ms(20); return 1;
    }
    out_rate = rate;
    if (E->audio_open(rate) != 0) { out_rate = 48000; if (E->audio_open(48000) != 0) { vp_falla("No hay salida de sonido"); while (!C->quit) E->sleep_ms(20); return 1; } }
    pcm_in = (int16_t *)malloc((size_t)TROZO * ch * 2u);
    int16_t *est = (int16_t *)malloc((size_t)TROZO * 4u);
    pcm_out = (int16_t *)malloc((size_t)(TROZO * 4u + 16u) * 4u);      /* hasta 4 veces mas tramas (8 kHz -> 48 kHz) */
    if (!pcm_in || !est || !pcm_out) { vp_falla("Sin memoria"); while (!C->quit) E->sleep_ms(20); return 1; }
    C->has_audio = 1; C->has_video = 0; C->w = C->h = 0; C->audio_rate = out_rate;
    C->dur_ms = total ? (uint32_t)(total * 1000u / rate) : 0;
    uint64_t base_us = 0, fed_us = 0; int fin = 0, pausa = 0; uint64_t pausa_us = 0;
    C->state = VP_ST_PLAYING;
    while (!C->quit) {
        if (C->cmd_seq != C->cmd_ack) {                               /* salto */
            uint32_t s = C->cmd_seq;
            if (C->cmd == VP_CMD_SEEK) {
                uint64_t ms = C->cmd_arg; if (C->dur_ms && ms >= C->dur_ms) ms = C->dur_ms > 500u ? C->dur_ms - 500u : 0;
                salta(ms * rate / 1000u);
                E->audio_close(); (void)E->audio_open(out_rate);
                base_us = ms * 1000u; fed_us = 0; pend_n = pend_i = 0; rs_pos = 0; rs_hay = 0; fin = 0;
                C->state = VP_ST_PLAYING;
            }
            C->cmd_ack = s;
        }
        uint64_t libre = 0, sonado = 0;
        if (E->audio_status(&libre, &sonado) != 0) { libre = 0; sonado = 0; }
        if (C->paused) {                                              /* lo que ya esta en la cola suena; despues, silencio */
            if (!pausa) { pausa = 1; pausa_us = sonado; }
            E->sleep_ms(12); continue;
        }
        pausa = 0; (void)pausa_us;
        uint64_t pos = base_us + sonado;
        C->pos_ms = (uint32_t)(pos / 1000u);
        if (C->dur_ms && C->pos_ms > C->dur_ms) C->pos_ms = C->dur_ms;
        int hizo = 0;
        if (pend_n) {                                                 /* lo que no cupo antes */
            uint32_t bytes = pend_n * 4u; if (bytes > libre) bytes = (uint32_t)(libre & ~3ULL);
            if (bytes) { int64_t w = E->audio_write(pcm_out + (size_t)pend_i * 2u, bytes); if (w > 0) { pend_i += (uint32_t)w / 4u; pend_n -= (uint32_t)w / 4u; hizo = 1; } }
        } else if (!fin && fed_us < sonado + AHEAD_US) {
            uint32_t n = saca(pcm_in, TROZO);
            if (!n) fin = 1;
            else {
                a_estereo(pcm_in, n, est);
                pend_n = remuestrea(est, n, pcm_out, TROZO * 4u + 16u); pend_i = 0;
                fed_us += (uint64_t)n * 1000000u / rate;
                hizo = 1;
            }
        }
        if (fin && !pend_n && sonado + 30000u >= fed_us) {
            C->state = VP_ST_ENDED; if (C->dur_ms) C->pos_ms = C->dur_ms;
            E->sleep_ms(15); continue;
        }
        if (!hizo) E->sleep_ms(8);
    }
    E->audio_close();
    return 0;
}

/* SOMA_626_MONTAJE_SONIDO: modo audio (el editor de video): todo el archivo (desde out_from_ms) a PCM estereo a out_rate, al anillo
 * de salida, sin abrir la tarjeta de sonido */
int vp_aud_extrae(int tipo)
{
    C = vp_ctrl(); E = vp_env(); tipo_ = tipo;
    int r = abre();
    if (r <= 0) {
        if (!r) vp_falla(tipo == 1 ? "No es un MP3 que SOMA sepa leer" : tipo == 2 ? "No es un FLAC que SOMA sepa leer" : tipo == 4 ? "No es un WAV que SOMA sepa leer" : "No es un Ogg Vorbis que SOMA sepa leer");
        while (!C->quit) E->sleep_ms(20); return 1;
    }
    out_rate = C->out_rate ? C->out_rate : 48000u;
    pcm_in = (int16_t *)malloc((size_t)TROZO * ch * 2u);
    int16_t *est = (int16_t *)malloc((size_t)TROZO * 4u);
    pcm_out = (int16_t *)malloc((size_t)(TROZO * 4u + 16u) * 4u);
    if (!pcm_in || !est || !pcm_out) { vp_falla("Sin memoria"); while (!C->quit) E->sleep_ms(20); return 1; }
    C->has_audio = 1; C->dur_ms = total ? (uint32_t)(total * 1000u / rate) : 0;
    uint64_t desde = (uint64_t)C->out_from_ms * rate / 1000u, hecho = desde, lim = C->out_max_ms ? desde + (uint64_t)C->out_max_ms * rate / 1000u : 0;
    if (desde) salta(desde);
    rs_pos = 0; rs_hay = 0;
    C->state = VP_ST_PLAYING;
    uint32_t vueltas = 0;
    while (!C->quit) {
        uint32_t n = saca(pcm_in, TROZO);
        if (!n) break;
        if (lim && hecho + n > lim) n = hecho < lim ? (uint32_t)(lim - hecho) : 0;
        if (!n) break;
        a_estereo(pcm_in, n, est);
        uint32_t k = remuestrea(est, n, pcm_out, TROZO * 4u + 16u);
        if (k && !vp_out_put(pcm_out, k * 2u)) break;
        hecho += n;
        C->out_ms = (uint32_t)((hecho - desde) * 1000u / rate); C->pos_ms = (uint32_t)(hecho * 1000u / rate);
        if ((++vueltas & 15u) == 0) E->sleep_ms(1);
    }
    if (C->quit) return 0;
    C->state = VP_ST_ENDED;
    while (!C->quit) E->sleep_ms(15);
    return 0;
}
