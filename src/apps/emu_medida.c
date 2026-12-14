/* SOMA_759_BANCO_SNES: ver emu_medida.h */
#include "emu_medida.h"

void em_reinicia(struct emu_med *m)
{
    uint8_t *b = (uint8_t *)m;
    int activa = m->activa;
    for (uint32_t i = 0; i < sizeof *m; i++) b[i] = 0;
    m->activa = activa;
    m->cola_min = 0xFFFFFFFFu;
}

void em_coste_pon(struct em_coste *c, uint32_t us)
{
    c->suma += us; c->n++;
    if (us > c->max) c->max = us;
}

static uint32_t ms_de(uint64_t d_us) { uint64_t ms = (d_us + 500u) / 1000u; return ms > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)ms; }

void em_cuadro(struct emu_med *m, int dibujado, uint64_t ahora_us, uint32_t emu_us, uint32_t fil_us, uint32_t ida_us)
{
    m->cuadros++;
    if (emu_us) em_coste_pon(&m->emu, emu_us);
    if (fil_us) em_coste_pon(&m->fil, fil_us);
    if (ida_us) em_coste_pon(&m->ida, ida_us);
    if (!dibujado) { m->saltados++; return; }
    m->pintados++;
    if (m->t_hecho_us && ahora_us > m->t_hecho_us) med_pon(&m->hechos, ms_de(ahora_us - m->t_hecho_us));
    m->t_hecho_us = ahora_us;
}

void em_visto(struct emu_med *m, uint64_t ahora_us)
{
    if (m->t_visto_us && ahora_us > m->t_visto_us) med_pon(&m->vistos, ms_de(ahora_us - m->t_visto_us));
    m->t_visto_us = ahora_us;
}

void em_sonido(struct emu_med *m, int abierto, uint32_t cola_ms, uint32_t escribir_us, uint32_t huecos_total)
{
    if (!abierto) return;
    m->con_sonido++;
    if (cola_ms < m->cola_min) m->cola_min = cola_ms;
    if (cola_ms > m->cola_max) m->cola_max = cola_ms;
    m->cola_suma += cola_ms;                                                 /* SOMA_795_RITMO */
    em_coste_pon(&m->son, escribir_us);
    if (m->huecos_hay && huecos_total > m->huecos_ult) m->huecos += huecos_total - m->huecos_ult;
    m->huecos_ult = huecos_total; m->huecos_hay = 1;
}

void em_espera(struct emu_med *m, uint32_t ms) { m->esperas++; m->espera_ms += ms; }
void em_ajuste(struct emu_med *m, int32_t ppm)                         /* SOMA_795_RITMO */
{
    if (!m->aj_n || ppm < m->aj_min) m->aj_min = ppm;
    if (!m->aj_n || ppm > m->aj_max) m->aj_max = ppm;
    m->aj_suma += ppm; m->aj_n++;
}
void em_retrazo(struct emu_med *m, uint32_t us) { em_coste_pon(&m->retrazo, us); }   /* SOMA_796_CAMINO */
void em_pausa(struct emu_med *m) { m->t_hecho_us = 0; m->t_visto_us = 0; m->huecos_hay = 0; }

/* ---------------------------------------------------------------- el informe */
static void ps(char *o, uint32_t cap, uint32_t *p, const char *s) { while (*s && *p + 1u < cap) o[(*p)++] = *s++; if (cap) o[*p < cap ? *p : cap - 1u] = 0; }
static void pn(char *o, uint32_t cap, uint32_t *p, uint64_t v)
{
    char t[24]; int n = 0; do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n && *p + 1u < cap) o[(*p)++] = t[--n];
    if (cap) o[*p < cap ? *p : cap - 1u] = 0;
}
static void pms(char *o, uint32_t cap, uint32_t *p, uint64_t us)   /* 1234 us -> "1,23 ms" */
{
    uint64_t c = (us + 5u) / 10u;
    pn(o, cap, p, c / 100u); ps(o, cap, p, ",");
    if (c % 100u < 10u) ps(o, cap, p, "0");
    pn(o, cap, p, c % 100u); ps(o, cap, p, " ms");
}
static void ppc(char *o, uint32_t cap, uint32_t *p, int64_t ppm)   /* SOMA_795_RITMO: -1234 ppm -> "-0,12 %" */
{
    ps(o, cap, p, ppm < 0 ? "-" : "+");
    uint64_t c = (uint64_t)((ppm < 0 ? -ppm : ppm) + 50) / 100u;
    pn(o, cap, p, c / 100u); ps(o, cap, p, ",");
    if (c % 100u < 10u) ps(o, cap, p, "0");
    pn(o, cap, p, c % 100u); ps(o, cap, p, " %");
}
static void coste(char *o, uint32_t cap, uint32_t *p, const char *que, const struct em_coste *c)
{
    ps(o, cap, p, que);
    if (!c->n) { ps(o, cap, p, "sin datos\n"); return; }
    ps(o, cap, p, "media "); pms(o, cap, p, c->suma / c->n); ps(o, cap, p, ", peor "); pms(o, cap, p, c->max); ps(o, cap, p, "\n");
}
static void hist(char *o, uint32_t cap, uint32_t *p, const char *que, const struct med_hist *h, uint64_t jugado_ms)
{
    ps(o, cap, p, que);
    if (!h->n) { ps(o, cap, p, "sin datos\n"); return; }
    ps(o, cap, p, "mediana "); pn(o, cap, p, med_percentil(h, 50)); ps(o, cap, p, " ms, p95 "); pn(o, cap, p, med_percentil(h, 95));
    ps(o, cap, p, " ms, peor "); pn(o, cap, p, h->max); ps(o, cap, p, " ms; ");
    uint32_t largos = med_mas_de(h, 25), cortos = 0;
    for (uint32_t i = 0; i < 8u && i < MED_CUBOS; i++) cortos += h->c[i];
    uint64_t s = jugado_ms / 1000u;
    pn(o, cap, p, largos); ps(o, cap, p, " tirones (>25 ms) y "); pn(o, cap, p, cortos); ps(o, cap, p, " seguidos (<8 ms)");
    if (s >= 10u) { ps(o, cap, p, ": "); pn(o, cap, p, (uint64_t)largos * 60u / s); ps(o, cap, p, " y "); pn(o, cap, p, (uint64_t)cortos * 60u / s); ps(o, cap, p, " por minuto"); }
    ps(o, cap, p, "\n");
}

uint32_t em_informe(const struct emu_med *m, char *o, uint32_t cap)
{
    uint32_t p = 0;
    if (!cap) return 0;
    o[0] = 0;
    ps(o, cap, &p, "Medida de la partida: "); ps(o, cap, &p, m->titulo[0] ? m->titulo : "(sin titulo)");
    if (m->sistema[0]) { ps(o, cap, &p, " ("); ps(o, cap, &p, m->sistema); ps(o, cap, &p, ")"); }
    ps(o, cap, &p, "\n  jugado "); pn(o, cap, &p, m->jugado_ms / 1000u); ps(o, cap, &p, " s, imagen ");
    ps(o, cap, &p, m->filtro_txt[0] ? m->filtro_txt : "?");
    if (m->dest_w > 0) { ps(o, cap, &p, " a "); pn(o, cap, &p, (uint64_t)m->dest_w); ps(o, cap, &p, "x"); pn(o, cap, &p, (uint64_t)m->dest_h); }
    if (m->sis_w > 0) { ps(o, cap, &p, " (la consola da "); pn(o, cap, &p, (uint64_t)m->sis_w); ps(o, cap, &p, "x"); pn(o, cap, &p, (uint64_t)m->sis_h); ps(o, cap, &p, ")"); }
    ps(o, cap, &p, m->con_sonido ? (m->con_sonido * 2u >= m->cuadros ? ", con sonido\n" : ", con sonido parte del tiempo\n") : ", sin sonido\n");
    if (!m->cuadros) { ps(o, cap, &p, "  no se ha jugado mientras se media (la ventana de Consolas tiene que estar delante y sin pausa)\n"); return p; }
    ps(o, cap, &p, "  cuadros: "); pn(o, cap, &p, m->cuadros); ps(o, cap, &p, " emulados, "); pn(o, cap, &p, m->pintados); ps(o, cap, &p, " dibujados, ");
    pn(o, cap, &p, m->saltados); ps(o, cap, &p, " sin dibujar ("); pn(o, cap, &p, m->atras); ps(o, cap, &p, " veces \"vamos tarde\")");
    if (m->jugado_ms >= 1000u) { ps(o, cap, &p, "; "); pn(o, cap, &p, (uint64_t)m->pintados * 1000u / m->jugado_ms); ps(o, cap, &p, " dibujados por segundo"); }
    ps(o, cap, &p, "\n");
    hist(o, cap, &p, "  entre cuadros dibujados: ", &m->hechos, m->jugado_ms);
    hist(o, cap, &p, "  entre cuadros que llegan a la ventana (lo que se ve): ", &m->vistos, m->jugado_ms);
    coste(o, cap, &p, "  emular un cuadro: ", &m->emu);
    coste(o, cap, &p, "  modo de imagen: ", &m->fil);
    if (m->fil.n) { ps(o, cap, &p, "  modo de imagen en dos n\303\272cleos: "); pn(o, cap, &p, m->fil_dos); ps(o, cap, &p, " de "); pn(o, cap, &p, m->fil.n); ps(o, cap, &p, " cuadros\n"); }   /* SOMA_797_CRT */
    coste(o, cap, &p, "  pedir el cuadro y tenerlo (todo): ", &m->ida);
    if (m->retrazo.n) coste(o, cap, &p, "  el escritorio esperando al retrazado: ", &m->retrazo);   /* SOMA_796_CAMINO */
    if (m->con_sonido) {
        coste(o, cap, &p, "  escribir el sonido: ", &m->son);
        ps(o, cap, &p, "  sonido por delante: media "); pn(o, cap, &p, m->cola_suma / m->con_sonido);   /* SOMA_795_RITMO: y la media */
        ps(o, cap, &p, " ms, entre "); pn(o, cap, &p, m->cola_min == 0xFFFFFFFFu ? 0 : m->cola_min); ps(o, cap, &p, " y ");
        pn(o, cap, &p, m->cola_max); ps(o, cap, &p, " ms; "); pn(o, cap, &p, m->esperas); ps(o, cap, &p, " esperas a la tarjeta (");
        pn(o, cap, &p, m->espera_ms); ps(o, cap, &p, " ms); "); pn(o, cap, &p, m->huecos); ps(o, cap, &p, " cortes del sonido\n");
        if (m->aj_n) {                                                       /* SOMA_795_RITMO: cuanto se ha ajustado el sonido */
            ps(o, cap, &p, "  ajuste fino del sonido: media "); ppc(o, cap, &p, m->aj_suma / (int64_t)m->aj_n);
            ps(o, cap, &p, ", entre "); ppc(o, cap, &p, m->aj_min); ps(o, cap, &p, " y "); ppc(o, cap, &p, m->aj_max); ps(o, cap, &p, "\n");
        }
    }
    return p;
}
