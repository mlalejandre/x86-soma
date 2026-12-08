/* SOMA_581_MEDIA_AUDIO: Ogg Vorbis (stb_vorbis, third_party/audio) en su propio archivo: sus macros y nombres internos chocan con
 * los de minimp3. Ver vp_aud.c. */
#include <stdint.h>
#include <stddef.h>
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"

static stb_vorbis *v;
int vp_ogg_abre(const uint8_t *buf, uint32_t n, uint32_t *rate, uint32_t *ch, uint64_t *total)
{
    int e = 0;
    v = stb_vorbis_open_memory(buf, (int)n, &e, 0);
    if (!v) return 0;
    stb_vorbis_info vi = stb_vorbis_get_info(v);
    *rate = vi.sample_rate; *ch = (uint32_t)vi.channels; *total = (uint64_t)stb_vorbis_stream_length_in_samples(v);
    return 1;
}
uint32_t vp_ogg_saca(int16_t *o, uint32_t tramas, uint32_t ch) { return (uint32_t)stb_vorbis_get_samples_short_interleaved(v, (int)ch, o, (int)(tramas * ch)); }
void vp_ogg_salta(uint64_t trama) { (void)stb_vorbis_seek(v, (unsigned int)trama); }
