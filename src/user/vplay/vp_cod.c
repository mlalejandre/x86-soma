/* SOMA_631_MONTAJE_RING3: el codificador del editor de video en ring 3 (ver VP_MODE_CODIFICA en vp_abi.h). Los codificadores son
 * los de siempre (src/core/h264_enc.c y aac_enc.c, enteros); aqui solo se reparten los trabajos y se sacan los registros. El nucleo
 * ya no codifica: compone el siguiente fotograma mientras este proceso codifica el anterior (y el reloj lo puede expulsar). */
#include <stdint.h>
#include <stddef.h>
#include "vp_abi.h"
#include "h264_enc.h"
#include "aac_enc.h"
void *malloc(size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);

static struct vp_ctrl *C; static struct vp_env *E; static uint8_t *anillo;

/* SOMA_869_GRABAR_NUCLEOS: los cortes de cada trama tambien en los hilos de calculo de los nucleos libres (vp_libc.c, los del 864:
 * hasta 3 hilos). Si un hilo no se puede lanzar (ningun nucleo libre en ese momento), su parte la hace este hilo: cada corte es
 * independiente, asi que no hay que esperar a nadie para hacerla. */
int  vp_nucleos_libres(void);
int  ithread_create(void *h, void *attr, void *fn, void *arg);
int  ithread_join(void *h, void **v);
struct vc_parte { void (*fn)(int, int, void *); void *arg; int idx, n; long h; int lanzado; };
static void vc_corre(void *a) { struct vc_parte *p = (struct vc_parte *)a; p->fn(p->idx, p->n, p->arg); }
static void vc_reparte(void (*fn)(int, int, void *), void *arg, void *ctx)
{
    (void)ctx;
    int l = vp_nucleos_libres(), n = 1 + (l > 3 ? 3 : l < 0 ? 0 : l);
    if (n < 2) { fn(0, 1, arg); return; }
    static struct vc_parte P[4];
    for (int i = 1; i < n; i++) {
        P[i].fn = fn; P[i].arg = arg; P[i].idx = i; P[i].n = n;
        P[i].lanzado = ithread_create(&P[i].h, 0, (void *)vc_corre, &P[i]) == 0;
    }
    fn(0, n, arg);
    for (int i = 1; i < n; i++) { if (P[i].lanzado) ithread_join(&P[i].h, 0); else fn(i, n, arg); }
}
/* un registro al anillo de salida; espera sitio. 0 = hay que salir */
static int pon(uint32_t tipo, const uint8_t *d, uint32_t n, uint32_t clave)
{
    uint64_t total = 16u + (((uint64_t)n + 15u) & ~15ull);
    if (total > VP_IN_CAP) return 0;
    while (C->out_w + total - C->out_r > VP_IN_CAP) { if (C->quit) return 0; E->sleep_ms(1); }
    struct vpc_reg r = { VPC_MAGIC, tipo, n, clave };
    uint64_t w = C->out_w;
    const uint8_t *src[2] = { (const uint8_t *)&r, d }; uint64_t len[2] = { 16u, n };
    for (int k = 0; k < 2; k++) {                                   /* el anillo da la vuelta */
        uint64_t hecho = 0;
        while (hecho < len[k]) {
            uint64_t p = w % VP_IN_CAP, c = VP_IN_CAP - p; if (c > len[k] - hecho) c = len[k] - hecho;
            memcpy(anillo + p, src[k] + hecho, (size_t)c); w += c; hecho += c;
        }
    }
    C->out_w += total;                                              /* el relleno no se lee */
    return 1;
}
static void falla(const char *m) { uint32_t i = 0; for (; m[i] && i + 1 < sizeof C->err; i++) C->err[i] = m[i]; C->err[i] = 0; C->state = VP_ST_ERROR; }

int vp_codifica(void)
{
    C = vp_ctrl(); E = vp_env(); anillo = (uint8_t *)C + VP_IN_OFF;
    uint8_t *zona = (uint8_t *)C + VP_FR_OFF;
    uint32_t w = C->enc_w, h = C->enc_h, ach = C->enc_ach;
    C->state = VP_ST_LOADING;
    if (w < 16 || h < 16 || w > VP_MAX_W || h > VP_MAX_W || (w & 1) || (h & 1) || ach > 2 ||
        (uint64_t)w * h * 4u + (uint64_t)VPC_AU_MAX * 1024u * 2u * 2u > VP_FR_BYTES) { falla("Formato de codificacion no valido"); goto espera; }
    void *mem = malloc((size_t)h264e_tam(w, h));
    struct h264e *he = mem ? h264e_init(mem, w, h, (int)C->enc_qp, C->enc_gop ? C->enc_gop : 60u) : 0;
    uint32_t cap = h264e_max_trama(w, h); uint8_t *sal = (uint8_t *)malloc(cap);
    struct aac_enc *ae = ach ? (struct aac_enc *)malloc(sizeof *ae) : 0; uint8_t *asal = ach ? (uint8_t *)malloc(AAC_MAX_BYTES) : 0;
    if (!he || !sal || (ach && (!ae || !asal))) { falla("Sin memoria para codificar"); goto espera; }
    h264e_cortes(he, 8, vc_reparte, 0);                         /* SOMA_869_GRABAR_NUCLEOS */
    if (ach && aac_enc_abre(ae, 48000, ach, C->enc_kbps ? C->enc_kbps : 160u) != 0) { falla("No se pudo preparar el codificador de sonido"); goto espera; }
    C->enc_sps_n = h264e_sps(he, C->enc_sps, sizeof C->enc_sps);
    C->enc_pps_n = h264e_pps(he, C->enc_pps, sizeof C->enc_pps);
    if (ach) (void)aac_enc_asc(ae, C->enc_asc);
    C->enc_listo = 1; C->state = VP_ST_PLAYING;
    while (!C->quit) {
        uint32_t sig = C->job_ack + 1u;
        if ((int32_t)(C->job_seq - sig) < 0) { uint64_t t0 = E->now_ms(); E->sleep_ms(1); C->enc_ms_espera += (uint32_t)(E->now_ms() - t0); continue; }
        uint64_t t0 = E->now_ms();
        uint32_t b = sig & 1u; const uint8_t *base = zona + (uint64_t)b * VP_FR_BYTES;
        uint32_t nau = C->job_nau[b]; if (nau > VPC_AU_MAX || (nau && !ach)) { falla("Trabajo no valido"); break; }
        if (C->job_vid[b]) {
            int clave = 0;
            int32_t n = h264e_trama(he, (const uint32_t *)base, w, C->job_clave[b] ? 1 : 0, 0, sal, cap, &clave);
            if (n < 0) { falla("El codificador se ha quedado sin sitio"); break; }
            if (!pon(VPC_VIDEO, sal, (uint32_t)n, (uint32_t)clave)) break;
        }
        const int16_t *pcm = (const int16_t *)(base + (uint64_t)w * h * 4u);
        for (uint32_t k = 0; k < nau; k++) {
            uint32_t n = aac_enc_trama(ae, pcm + (uint64_t)k * AAC_TRAMA * ach, asal, AAC_MAX_BYTES);
            if (!n) { falla("El codificador de sonido ha fallado"); goto espera; }
            if (!pon(VPC_AUDIO, asal, n, 0)) goto espera;
        }
        C->enc_ms_cod += (uint32_t)(E->now_ms() - t0);
        C->job_ack = sig;
    }
espera:
    while (!C->quit) E->sleep_ms(20);
    return 0;
}
