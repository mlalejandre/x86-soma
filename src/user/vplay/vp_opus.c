/* SOMA_583_MEDIA_WEBM: Opus en el reproductor aislado, con libopus (third_party/opus, BSD). Lo usan casi todos los WebM. Siempre
 * a 48 kHz; uno o dos canales con el decodificador simple y mas con el multicanal (OpusHead con familia de canales 1). Se
 * descartan las muestras de "pre-skip" del principio. */
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include "vp_abi.h"
#include "opus.h"
#include "opus_multistream.h"

static OpusDecoder *od1; static OpusMSDecoder *odm; static uint32_t od_ch, od_skip;
static int16_t *od_pcm;

void od_close(void)
{
    if (od1) { opus_decoder_destroy(od1); od1 = 0; }
    if (odm) { opus_multistream_decoder_destroy(odm); odm = 0; }
    free(od_pcm); od_pcm = 0;
}
int od_open(const uint8_t *h, uint32_t n, uint32_t *rate, uint32_t *ch)
{
    od_close();
    if (n < 19 || memcmp(h, "OpusHead", 8)) return 0;
    uint32_t c = h[9], fam = h[18]; int e = 0;
    od_skip = (uint32_t)h[10] | ((uint32_t)h[11] << 8);
    if (!c) return 0;
    if (fam == 0 && c <= 2) od1 = opus_decoder_create(48000, (int)c, &e);
    else {
        if (n < 21u + c) return 0;
        odm = opus_multistream_decoder_create(48000, (int)c, h[19], h[20], h + 21, &e);
    }
    if ((!od1 && !odm) || e != OPUS_OK) { od_close(); return 0; }
    od_ch = c;
    od_pcm = (int16_t *)malloc(sizeof(int16_t) * 5760u * c);
    if (!od_pcm) { od_close(); return 0; }
    *rate = 48000; *ch = c;
    return 1;
}
void od_reset(void) { if (od1) opus_decoder_ctl(od1, OPUS_RESET_STATE); if (odm) opus_multistream_decoder_ctl(odm, OPUS_RESET_STATE); od_skip = 0; }
/* un paquete -> PCM de 16 bits entrelazado; devuelve los BYTES (0 = nada) */
uint32_t od_decode(const uint8_t *p, uint32_t n, const int16_t **pcm)
{
    int r = od1 ? opus_decode(od1, p, (opus_int32)n, od_pcm, 5760, 0) : odm ? opus_multistream_decode(odm, p, (opus_int32)n, od_pcm, 5760, 0) : -1;
    if (r <= 0) return 0;
    uint32_t f = (uint32_t)r, desde = 0;
    if (od_skip) { desde = od_skip < f ? od_skip : f; od_skip -= desde; }
    if (desde >= f) return 0;
    *pcm = od_pcm + (size_t)desde * od_ch;
    return (f - desde) * od_ch * 2u;
}
