/* gui_medidas.c: SOMA_489_HZ_UNICO: lo que queda de los antiguos gui_orbe_fx.c y gui_cosmos.c (el orbe clasico: particulas, halo,
 * cintas y la rosquilla de acrecion se han quitado). NO se compila por separado: lo incluye src/ui/gui.c en su sitio.
 *   - minimizar (apartar) sin animacion,
 *   - la medida del coste de cada parte del fotograma ('orbe'),
 *   - escribir en el texto de SOMA (agent_global_cmd).
 * SOMA_491_LIMPIEZA: fuera la zona tapada por la ventana de arriba y el radio del orbe (eran de la capa del fondo, ya quitada). */
/* Minimizar con la animacion (la X de la ventana y el cierre por teclado); her_minimize_window sigue sin animacion. */
static void her_minimize_window_fx(int idx)
{
    if (idx < 0 || idx >= her_num_windows) return;
    hz_genio_apartar(idx);                                  /* SOMA_505_GENIO: se escurre hacia su ficha de la barra (489: sin el vuelo hacia la orbita) */
}

/* SOMA_164B_T480S: lo que cuesta cada parte de un fotograma del escritorio (ciclos del TSC), media de 60 fotogramas; 'orbe' */
static uint64_t tmp_pf[8], tmp_rd[8]; static uint32_t tmp_pfn;
uint64_t orb_perf_last[16]; uint32_t orb_perf_period, orb_perf_windows;
#ifdef __x86_64__
static inline uint64_t tmp_tsc(void) { uint32_t lo, hi; __asm__ volatile ("rdtsc" : "=a"(lo), "=d"(hi)); return (uint64_t)hi << 32 | lo; }
#else
static inline uint64_t tmp_tsc(void) { uint64_t v; __asm__ volatile ("isb; mrs %0, cntvct_el0" : "=r"(v)); return v; }
#endif

static void agent_global_insert_str(const char *s)
{
    uint32_t slen = 0; while (s[slen]) slen++;
    if (slen == 0 || agent_global_len + slen >= sizeof(agent_global_cmd) - 2) return;
    for (uint32_t i = agent_global_len + slen; i >= agent_global_cursor + slen; --i)
        agent_global_cmd[i] = agent_global_cmd[i - slen];
    for (uint32_t i = 0; i < slen; ++i)
        agent_global_cmd[agent_global_cursor + i] = s[i];
    agent_global_cursor += slen;
    agent_global_len += slen;
    agent_global_cmd[agent_global_len] = '\0';
    agent_global_scroll = 0;
}
