/* SOMA_759_BANCO_SNES: ver emu_medida.h */
#include "ng_medida.h"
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
void em_pinta(struct emu_med *m, uint32_t us, int img_w, int img_h, int fil_w, int fil_h)   /* SOMA_903_MEDIR_VOLCADO */
{
    em_coste_pon(&m->pinta, us);
    m->img_w = img_w; m->img_h = img_h; m->fil_w = fil_w; m->fil_h = fil_h;
}
void em_pantalla(struct emu_med *m, int pant_w, int pant_h, int log_w, int log_h) { m->pant_w = pant_w; m->pant_h = pant_h; m->log_w = log_w; m->log_h = log_h; }
void em_barrido(struct emu_med *m, const struct barrido_medida *b)
{
    if (b) m->bar = *b;
    else { uint8_t *p = (uint8_t *)&m->bar; for (uint32_t i = 0; i < sizeof m->bar; i++) p[i] = 0; }
}
void em_atado(struct emu_med *m, uint32_t espera_us) { m->atados++; em_coste_pon(&m->cruce, espera_us); }   /* SOMA_905_ATAR_RETRAZADO */
void em_vuelta(struct emu_med *m, uint32_t us) { em_coste_pon(&m->vuelta, us); if (us > 25000u) m->vuelta_largas++; }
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
static void pcen(char *o, uint32_t cap, uint32_t *p, uint64_t v, uint32_t dec)   /* v en milesimas -> "1,125" (dec cifras) */
{
    uint32_t div = dec == 1 ? 100u : dec == 2 ? 10u : 1u;
    uint64_t r = (v + div / 2u) / div, esc = dec == 1 ? 10u : dec == 2 ? 100u : 1000u;
    pn(o, cap, p, r / esc); if (dec) { ps(o, cap, p, ","); uint64_t f = r % esc; for (uint64_t q = esc / 10u; q > 1 && f < q; q /= 10u) ps(o, cap, p, "0"); pn(o, cap, p, f); }
}
static void pmss(char *o, uint32_t cap, uint32_t *p, int64_t us)       /* con signo: "-1,23 ms" */
{
    if (us < 0) { ps(o, cap, p, "-"); us = -us; }
    pms(o, cap, p, (uint64_t)us);
}
static void ppct(char *o, uint32_t cap, uint32_t *p, uint64_t a, uint64_t b)   /* a de b: "2,5 %" */
{
    if (!b) { ps(o, cap, p, "0 %"); return; }
    pcen(o, cap, p, a * 100000u / b, 1); ps(o, cap, p, " %");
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

/* SOMA_903_MEDIR_VOLCADO: la parte del informe que dice por que se ve a tirones o con desgarro: la imagen, el panel, cada copia a la
 * pantalla y como cayeron los cuadros del juego respecto al retrazado */
static void em_informe_volcado(const struct emu_med *m, char *o, uint32_t cap, uint32_t *p)
{
    const struct barrido_medida *b = &m->bar;
    int doble = 0;
    if (m->pant_w > 0) {
        ps(o, cap, p, "  pantalla: "); pn(o, cap, p, (uint64_t)m->pant_w); ps(o, cap, p, "x"); pn(o, cap, p, (uint64_t)m->pant_h);
        if (m->log_w > 0 && (m->log_w != m->pant_w || m->log_h != m->pant_h)) {
            ps(o, cap, p, ", el escritorio a "); pn(o, cap, p, (uint64_t)m->log_w); ps(o, cap, p, "x"); pn(o, cap, p, (uint64_t)m->log_h); ps(o, cap, p, " y estirado");
        }
        ps(o, cap, p, "\n");
    }
    if (m->img_w > 0 && m->fil_w > 0) {
        ps(o, cap, p, "  imagen en la ventana: "); pn(o, cap, p, (uint64_t)m->img_w); ps(o, cap, p, "x"); pn(o, cap, p, (uint64_t)m->img_h);
        ps(o, cap, p, " desde "); pn(o, cap, p, (uint64_t)m->fil_w); ps(o, cap, p, "x"); pn(o, cap, p, (uint64_t)m->fil_h);
        if (m->img_w == m->fil_w && m->img_h == m->fil_h) ps(o, cap, p, " (un solo escalado)\n");
        else {
            ps(o, cap, p, " (se estira otra vez, x"); pcen(o, cap, p, (uint64_t)m->img_w * 1000u / (uint64_t)m->fil_w, 3);
            if (m->img_w % m->fil_w || m->img_h % m->fil_h) { ps(o, cap, p, ": no es entera, unas filas y columnas salen dobladas y otras no)\n"); doble = 1; }
            else ps(o, cap, p, ": entera)\n");
        }
    }
    coste(o, cap, p, "  pintar la imagen en la ventana: ", &m->pinta);
    if (m->vuelta.n) {                                                       /* SOMA_905_ATAR_RETRAZADO */
        coste(o, cap, p, "  vueltas del escritorio (jugando): ", &m->vuelta);
        ps(o, cap, p, "  vueltas del escritorio de m\303\241s de 25 ms: "); pn(o, cap, p, m->vuelta_largas);
        if (m->jugado_ms >= 10000u) { ps(o, cap, p, " ("); pn(o, cap, p, (uint64_t)m->vuelta_largas * 60000u / m->jugado_ms); ps(o, cap, p, " por minuto)"); }
        ps(o, cap, p, "\n");
    }
    if (m->cuadros) {
        ps(o, cap, p, "  consola atada al retrazado: "); pn(o, cap, p, m->atados); ps(o, cap, p, " de "); pn(o, cap, p, m->cuadros); ps(o, cap, p, " cuadros");
        if (m->atados) { ps(o, cap, p, "; esperando al barrido: media "); pms(o, cap, p, m->cruce.suma / m->cruce.n); ps(o, cap, p, ", peor "); pms(o, cap, p, m->cruce.max); }
        else ps(o, cap, p, " (va por su reloj: sin barrido, megadrive atar off o una frecuencia lejos de la del panel)");
        ps(o, cap, p, "\n");
    }
    if (!b->hay) {
        ps(o, cap, p, "  panel: no se puede leer el barrido ("); ps(o, cap, p, b->why ? b->why : "?");
        ps(o, cap, p, "): no hay datos de desgarro ni de retrazado\n");
        return;
    }
    ps(o, cap, p, "  panel: "); pcen(o, cap, p, b->cuadro_us ? 1000000000ull / b->cuadro_us : 0, 2);
    ps(o, cap, p, " Hz ("); pn(o, cap, p, b->cuadro_us); ps(o, cap, p, " us por cuadro, "); pn(o, cap, p, b->activas); ps(o, cap, p, " l\303\255neas visibles de ");
    pn(o, cap, p, b->totales); ps(o, cap, p, ")\n");
    if (!b->copias) { ps(o, cap, p, "  volcados del juego: ninguno (la ventana de Consolas no estaba delante)\n"); return; }
    ps(o, cap, p, "  volcados del juego: "); pn(o, cap, p, b->copias);
    if (m->jugado_ms >= 1000u) { ps(o, cap, p, " ("); pn(o, cap, p, (uint64_t)b->copias * 1000u / m->jugado_ms); ps(o, cap, p, " por segundo)"); }
    ps(o, cap, p, ", copia a la pantalla: media "); pms(o, cap, p, b->copia_us_suma / b->copias); ps(o, cap, p, ", peor "); pms(o, cap, p, b->copia_us_max);
    ps(o, cap, p, ", "); pn(o, cap, p, b->filas_suma / b->copias); ps(o, cap, p, " filas\n");
    ps(o, cap, p, "  l\303\255nea del barrido al empezar la copia, en octavos del cuadro:");
    for (int i = 0; i < MB_CUBOS; i++) { ps(o, cap, p, " "); pn(o, cap, p, b->ini_hist[i]); }
    ps(o, cap, p, "\n  desgarros posibles: "); pn(o, cap, p, b->desgarros); ps(o, cap, p, " de "); pn(o, cap, p, b->copias); ps(o, cap, p, " ("); ppct(o, cap, p, b->desgarros, b->copias);
    ps(o, cap, p, "); con el barrido ya dentro al empezar: "); pn(o, cap, p, b->dentro_ini); ps(o, cap, p, "; margen de la copia: medio ");
    pmss(o, cap, p, b->margen_suma_us / (int64_t)b->copias); ps(o, cap, p, ", el peor "); pmss(o, cap, p, b->margen_min_us); ps(o, cap, p, "\n");
    if (b->cuadros) {
        ps(o, cap, p, "  cuadros nuevos del juego en pantalla: "); pn(o, cap, p, b->cuadros); ps(o, cap, p, "; a un retrazado cada uno (bien): "); pn(o, cap, p, b->retr1);
        ps(o, cap, p, " ("); ppct(o, cap, p, b->retr1, b->cuadros); ps(o, cap, p, "); repetidos: "); pn(o, cap, p, b->retr2); ps(o, cap, p, " (");
        pn(o, cap, p, b->rep_extra); ps(o, cap, p, " retrazados de m\303\241s, el peor "); pn(o, cap, p, b->rep_max); ps(o, cap, p, "); perdidos (dos cuadros en un retrazado): ");
        pn(o, cap, p, b->retr0); ps(o, cap, p, " ("); ppct(o, cap, p, b->retr0, b->cuadros); ps(o, cap, p, ")\n");
        if (m->jugado_ms >= 10000u) {
            ps(o, cap, p, "  por minuto: "); pn(o, cap, p, (uint64_t)(b->retr2 + b->retr0) * 60000u / m->jugado_ms); ps(o, cap, p, " cuadros fuera de ritmo, ");
            pn(o, cap, p, (uint64_t)b->desgarros * 60000u / m->jugado_ms); ps(o, cap, p, " posibles desgarros\n");
        }
    }
    /* lo que sugiere (hipotesis, no veredicto) */
    int ritmo = b->cuadros && (uint64_t)(b->retr2 + b->retr0) * 50u > b->cuadros;       /* mas de un 2 % */
    int desg = b->copias && (uint64_t)b->desgarros * 50u > b->copias;
    if (ritmo || desg || doble) {
        int n = 0;
        ps(o, cap, p, "  pistas: ");
        if (desg) { ps(o, cap, p, "la copia a la pantalla se deja alcanzar por el barrido (volcado sin hueco)"); n++; }
        if (doble) { ps(o, cap, p, n++ ? "; la imagen se escala dos veces y la segunda no es entera" : "la imagen se escala dos veces y la segunda no es entera"); }
        if (ritmo) { ps(o, cap, p, n++ ? "; los cuadros del juego no van al paso del retrazado del panel" : "los cuadros del juego no van al paso del retrazado del panel"); }
        ps(o, cap, p, ".");
        ps(o, cap, p, "\n");
    }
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
    if (m->bar.hay && m->bar.cuadros && m->vistos.n) {
        /* SOMA_914_MEDIR_VISTOS: con el barrido leido, el escritorio espera al retrazado para ensenar cada cuadro (796, 905): la hora a
         * la que el escritorio recoge un cuadro nuevo no es la hora a la que se ve, y contar ahi «tirones» de mas de 25 ms marcaba
         * cientos que no se veian. Lo que se ve de verdad es la linea de los retrazados («cuadros nuevos del juego en pantalla») */
        ps(o, cap, &p, "  entre cuadros que recoge el escritorio: mediana "); pn(o, cap, &p, med_percentil(&m->vistos, 50));
        ps(o, cap, &p, " ms, p95 "); pn(o, cap, &p, med_percentil(&m->vistos, 95)); ps(o, cap, &p, " ms, peor "); pn(o, cap, &p, m->vistos.max);
        ps(o, cap, &p, " ms (no es lo que se ve: lo que se ve son los retrazados, en \"cuadros nuevos del juego en pantalla\")\n");
    } else hist(o, cap, &p, "  entre cuadros que llegan a la ventana (lo que se ve): ", &m->vistos, m->jugado_ms);
    coste(o, cap, &p, "  emular un cuadro: ", &m->emu);
    coste(o, cap, &p, "  modo de imagen: ", &m->fil);
    if (m->fil.n) { ps(o, cap, &p, "  modo de imagen en dos n\303\272cleos: "); pn(o, cap, &p, m->fil_dos); ps(o, cap, &p, " de "); pn(o, cap, &p, m->fil.n); ps(o, cap, &p, " cuadros\n"); }   /* SOMA_797_CRT */
    coste(o, cap, &p, "  pedir el cuadro y tenerlo (todo): ", &m->ida);
    if (m->retrazo.n) coste(o, cap, &p, "  el escritorio esperando al retrazado: ", &m->retrazo);   /* SOMA_796_CAMINO */
    em_informe_volcado(m, o, cap, &p);                                         /* SOMA_903_MEDIR_VOLCADO */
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

/* ================================================================ SOMA_1401_NEOGEO_INSPECTOR: el informe del inspector (ng_medida.h) */
struct ngi { char *o; uint32_t p, cap; };
static void ngt(struct ngi *s, const char *x) { while (*x && s->p + 1 < s->cap) s->o[s->p++] = *x++; if (s->p < s->cap) s->o[s->p] = 0; }
static void ngn(struct ngi *s, uint64_t v) { char b[24]; int k = 23; b[k] = 0; do { b[--k] = (char)('0' + v % 10); v /= 10; } while (v); ngt(s, &b[k]); }
static uint32_t ng_pct(uint64_t v) { return (uint32_t)((v * 100u + NGM_CUADRO / 2) / NGM_CUADRO); }

uint32_t ng_informe(const struct ng_medida *m, char *o, uint32_t cap)
{
    struct ngi s = { o, 0, cap };
    if (!cap) return 0;
    o[0] = 0;
    if (!m->cuadros) { ngt(&s, "Todav\303\255a no hay ning\303\272n cuadro medido: juega un poco y vuelve a pedirlo.\n"); return s.p; }
    ngt(&s, "Inspector de Neo Geo: "); ngn(&s, m->cuadros); ngt(&s, " cuadros ("); ngn(&s, (uint64_t)m->cuadros * 100u / 5919u); ngt(&s, " s de juego)\n");

    ngt(&s, "  Sprites por l\303\255nea: "); ngn(&s, m->peor_n); ngt(&s, " de 96 en la l\303\255nea "); ngn(&s, m->peor_linea); ngt(&s, " (cuadro "); ngn(&s, m->peor_cuadro); ngt(&s, "). ");
    if (m->peor_n > NGM_TOPE) {
        ngt(&s, "PASA del l\303\255mite: ah\303\255 la consola deja "); ngn(&s, m->peor_n - NGM_TOPE); ngt(&s, " sin dibujar.\n    Ocurre en "); ngn(&s, m->cuadros_mal); ngt(&s, " cuadros, en las l\303\255neas ");
        int k = 0;
        for (int a = 0; a < NGM_LINEAS; a++) {
            if (m->lineas[a] <= NGM_TOPE) continue;
            int b = a; while (b + 1 < NGM_LINEAS && m->lineas[b + 1] > NGM_TOPE) b++;
            if (k == 6) { ngt(&s, " y otras"); break; }
            if (k++) ngt(&s, ", ");
            ngn(&s, (uint64_t)a); if (b > a) { ngt(&s, "-"); ngn(&s, (uint64_t)b); }
            a = b;
        }
        ngt(&s, ". Para bajarlo: menos planos de fondo ah\303\255, o menos objetos a la misma altura.\n");
    } else { ngt(&s, "Quedan "); ngn(&s, NGM_TOPE - m->peor_n); ngt(&s, " libres.\n"); }

    ngt(&s, "  Sprites en pantalla: "); ngn(&s, m->sprites_max); ngt(&s, " de 381 como mucho.\n");
    ngt(&s, "  Procesador: "); ngn(&s, ng_pct(m->cpu_suma / m->cuadros)); ngt(&s, " % de cada cuadro de media y "); ngn(&s, ng_pct(m->cpu_max)); ngt(&s, " % en el peor. ");
    if (m->cuadros_llenos) { ngn(&s, m->cuadros_llenos); ngt(&s, " cuadros sin tiempo libre: ah\303\255 el juego puede ir m\303\241s lento.\n"); }
    else ngt(&s, "Siempre sobra tiempo.\n");
    ngt(&s, "  Paletas: "); ngn(&s, m->paletas_max); ngt(&s, " de 256 a la vez.\n");
    ngt(&s, "  Perro guardi\303\241n: ");
    if (m->perro_max > NGM_PERRO) { ngt(&s, "ATENCI\303\223N, "); ngn(&s, m->perro_max); ngt(&s, " cuadros sin escribir en $300001. La consola se reinicia sola a los 8 (unos 135 ms).\n"); }
    else { ngt(&s, "bien (como mucho "); ngn(&s, m->perro_max); ngt(&s, m->perro_max == 1 ? " cuadro seguido sin tocarlo).\n" : " cuadros seguidos sin tocarlo).\n"); }
    return s.p;
}
