/* SOMA_903_MEDIR_VOLCADO: prueba de anfitrion de lo que cuenta megadrive medir sobre el volcado de la pantalla.
 * barrido.c (compilado con BARRIDO_PRUEBA) lee un panel simulado con RELOJ VIRTUAL: el tiempo solo avanza cuando la prueba lo
 * dice (o 100 ns en cada lectura del contador), asi que el resultado no depende de como reparta la CPU el anfitrion.
 * Panel: 1080 lineas activas de 1125, 60 Hz. Se comprueba:
 *   - el desgarro posible (barrido dentro de la zona al empezar; barrido que alcanza la fila de abajo antes de acabar la copia),
 *     y que una copia con margen no cuenta;
 *   - los retrazados entre cuadros del juego: uno (bien), dos o mas (repetido), cero (perdido), tambien al dar la vuelta la linea;
 *   - que una pausa larga no cuenta, y el cero de la medida;
 *   - el informe de megadrive medir (emu_medida.c) con esos datos y sin barrido. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "barrido.h"
#include "emu_medida.h"

static int fallos, total;
#define CK(c, ...) do { total++; if (!(c)) { fallos++; printf("FALLO %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* lo que barrido.c usa del nucleo */
uint64_t tsc_freq_mhz = 1000;                           /* 1 tick = 1 ns */
static uint32_t r60[0x3000 / 4], r70[0x3000 / 4];
void *acpi_sys_map_mmio(uint64_t phys, uint64_t len) { (void)len; return (phys & 0xFFFFF) == 0x60000 ? (void *)r60 : (phys & 0xFFFFF) == 0x70000 ? (void *)r70 : 0; }
int bootinfo_disabled(const char *f) { (void)f; return 0; }
uint16_t pci_vendor_id(uint8_t b, uint8_t s, uint8_t f) { (void)b; (void)s; (void)f; return 0x8086; }
uint32_t pci_config_read32(uint8_t b, uint8_t s, uint8_t f, uint8_t off)
{
    (void)b; (void)s; (void)f;
    if (off == 0x08) return 0x03000000u;
    if (off == 0x04) return 7u;
    if (off == 0x10) return 0xE0000004u;
    return 0;
}
void kprint(const char *s) { (void)s; }
void kputc(char c) { (void)c; }
void kprint_dec(uint32_t v) { (void)v; }

static uint64_t vt;                                     /* ns virtuales */
#define T 1125
#define ACT 1080
#define CUADRO_NS 16666667ull
void thread_sleep(uint32_t ms) { vt += (uint64_t)ms * 1000000ull; }
uint64_t barrido_prueba_tsc(void); uint64_t barrido_prueba_tsc(void) { vt += 100; return vt; }
uint32_t barrido_prueba_linea(void); uint32_t barrido_prueba_linea(void) { return (uint32_t)((vt % CUADRO_NS) * T / CUADRO_NS); }
uint32_t barrido_prueba_linea_p(int p); uint32_t barrido_prueba_linea_p(int p) { (void)p; return barrido_prueba_linea(); }   /* SOMA_904 */

static void avanza_us(uint64_t us) { vt += us * 1000ull; }
/* avanza el reloj hasta que el barrido este en la linea l (la siguiente vez que pase) */
static void hasta_linea(uint32_t l)
{
    uint32_t a = barrido_prueba_linea();
    uint64_t lineas = l >= a ? l - a : T - a + l;
    vt += lineas * (CUADRO_NS / T) + 1000;
}
/* un volcado del juego: la copia de la zona [y0,y1) tarda d us; nuevo = cuadro nuevo del juego */
static void volcado(int32_t y0, int32_t y1, uint64_t d_us, int nuevo)
{
    barrido_copia_empieza(y0, y1);
    avanza_us(d_us);
    barrido_copia_acaba();
    if (nuevo) barrido_cuadro_visto();
}
static struct barrido_medida lee(void) { struct barrido_medida m; barrido_medida_lee(&m); return m; }

int main(void)
{
    setvbuf(stdout, 0, _IONBF, 0);
    r70[2] = 0x80000000u;
    r60[7] = (1919u << 16) | (ACT - 1u);
    const struct barrido_info *b = barrido_estado();
    int ok = barrido_init(ACT) == 0 && b->totales == T && b->cuadro_us > 16500 && b->cuadro_us < 16800;
    CK(ok, "se calibra con el reloj virtual: %s (%u lineas, %u us)", b->why, b->totales, b->cuadro_us);
    if (!ok) { printf("MAL  medir el volcado (903): %d comprobaciones, %d fallos\n", total, fallos); return 1; }
    CK(barrido_med_ops.ini && barrido_med_ops.fin && barrido_med_ops.cuadro && barrido_med_ops.cero && barrido_med_ops.lee, "las operaciones estan");

    /* ---- 1. lo ideal: 120 cuadros, cada uno copiado con el barrido en el borde de abajo (linea 1100), un retrazado entre uno y otro */
    barrido_medida_cero();
    for (int i = 0; i < 120; i++) { hasta_linea(1100); volcado(0, ACT, 3000, 1); }
    struct barrido_medida m = lee();
    CK(m.hay && m.cuadro_us == b->cuadro_us && m.totales == T && m.activas == ACT, "el panel sale en la medida");
    CK(m.copias == 120 && m.desgarros == 0 && m.dentro_ini == 0, "copias %u, desgarros %u, dentro %u", m.copias, m.desgarros, m.dentro_ini);
    CK(m.cuadros == 119 && m.retr1 == 119 && m.retr0 == 0 && m.retr2 == 0, "a un retrazado cada uno: %u cuadros, %u/%u/%u", m.cuadros, m.retr0, m.retr1, m.retr2);
    CK(m.copia_us_suma / m.copias >= 2990 && m.copia_us_suma / m.copias <= 3100 && m.copia_us_max < 3200, "la copia dura 3 ms: media %llu, peor %u", (unsigned long long)(m.copia_us_suma / m.copias), m.copia_us_max);
    CK(m.filas_suma == 120u * ACT, "filas copiadas");
    CK(m.margen_min_us > 12000 && m.margen_min_us < 14000, "el margen de una copia en el borde de abajo: %d us", m.margen_min_us);
    CK(m.ini_hist[7] == 120, "las copias empiezan en el ultimo octavo (%u)", m.ini_hist[7]);

    /* ---- 2. el barrido dentro de la zona al empezar: desgarro seguro, aunque la copia sea rapida */
    barrido_medida_cero();
    hasta_linea(500); volcado(0, ACT, 500, 0);
    m = lee();
    CK(m.copias == 1 && m.dentro_ini == 1 && m.desgarros == 1 && m.margen_min_us < 0, "dentro: %u/%u/%u margen %d", m.copias, m.dentro_ini, m.desgarros, m.margen_min_us);

    /* ---- 3. el barrido por encima de la zona: con margen no cuenta; una copia lenta que el barrido alcanza, si */
    barrido_medida_cero();
    hasta_linea(100); volcado(600, ACT, 3000, 0);                                  /* 980 lineas hasta la fila 1080: 14,5 ms de margen */
    m = lee();
    CK(m.desgarros == 0 && m.dentro_ini == 0 && m.margen_min_us > 11000, "copia rapida con el barrido por encima: %u desgarros, margen %d", m.desgarros, m.margen_min_us);
    hasta_linea(100); volcado(600, ACT, 20000, 0);                                 /* 20 ms: el barrido llega a la fila 1080 antes */
    m = lee();
    CK(m.desgarros == 1 && m.dentro_ini == 0 && m.margen_min_us < -4000, "copia lenta: %u desgarros, margen %d", m.desgarros, m.margen_min_us);
    CK(m.copia_us_max >= 19990 && m.copia_us_max < 20200, "la peor copia: %u", m.copia_us_max);

    /* ---- 4. el barrido por debajo (en el borrado): la copia tiene casi un cuadro entero */
    barrido_medida_cero();
    hasta_linea(1090); volcado(0, ACT, 12000, 0);
    m = lee();
    CK(m.desgarros == 0, "copia de 12 ms en el borrado: %u desgarros", m.desgarros);
    hasta_linea(1090); volcado(0, ACT, 17000, 0);                                  /* mas de un cuadro: el barrido da la vuelta y la alcanza */
    m = lee();
    CK(m.desgarros == 1, "copia de 17 ms: %u desgarros", m.desgarros);

    /* ---- 5. retrazados: repetido (cada dos retrazados), perdido (dos cuadros en uno), y con la linea dando la vuelta */
    barrido_medida_cero();
    for (int i = 0; i < 10; i++) { volcado(0, ACT, 1000, 1); avanza_us(33333 - 1000); }        /* un cuadro cada 2 retrazados */
    m = lee();
    CK(m.cuadros == 9 && m.retr2 == 9 && m.rep_extra == 9 && m.rep_max == 1 && m.retr1 == 0 && m.retr0 == 0, "cada dos retrazados: %u cuadros, %u repetidos, %u extra", m.cuadros, m.retr2, m.rep_extra);
    barrido_medida_cero();
    for (int i = 0; i < 10; i++) { volcado(0, ACT, 1000, 1); avanza_us(6000 - 1000); }        /* uno cada 6 ms: casi tres cuadros por retrazado */
    m = lee();
    CK(m.cuadros == 9 && m.retr0 + m.retr1 == 9 && m.retr0 >= 5, "cuadros demasiado seguidos: %u perdidos, %u bien", m.retr0, m.retr1);
    barrido_medida_cero();
    hasta_linea(1100); volcado(0, ACT, 100, 1);
    avanza_us(16667 + 400); volcado(0, ACT, 100, 1);                                   /* la linea 1100 pasa a la 10 del cuadro siguiente: un retrazado */
    avanza_us(16667 + 16667 - 400); volcado(0, ACT, 100, 1);                           /* y ahora, dos retrazados */
    m = lee();
    CK(m.cuadros == 2 && m.retr1 == 1 && m.retr2 == 1 && m.retr0 == 0 && m.rep_max == 1, "la vuelta de la linea: %u cuadros, %u/%u/%u", m.cuadros, m.retr0, m.retr1, m.retr2);
    barrido_medida_cero();
    volcado(0, ACT, 1000, 1); avanza_us(900000); volcado(0, ACT, 1000, 1); volcado(0, ACT, 1000, 1);
    m = lee();
    CK(m.cuadros <= 1, "una pausa de casi un segundo no cuenta como tiron (%u cuadros)", m.cuadros);

    /* ---- 6. sin cuadro nuevo (el escritorio vuelca otra cosa) no se cuenta como cuadro del juego */
    barrido_medida_cero();
    for (int i = 0; i < 5; i++) { hasta_linea(1100); volcado(0, ACT, 2000, 0); }
    m = lee();
    CK(m.copias == 5 && m.cuadros == 0, "cinco volcados sin cuadro nuevo: %u copias, %u cuadros", m.copias, m.cuadros);

    /* ---- 7. zona vacia o fuera de la pantalla: nada */
    barrido_medida_cero();
    barrido_copia_empieza(300, 300); barrido_copia_acaba(); barrido_copia_acaba();
    m = lee();
    CK(m.copias == 0, "zona vacia: %u copias", m.copias);

    /* ---- 8. el informe */
    {
        static struct emu_med e; static char o[6000];
        em_reinicia(&e); e.activa = 1; e.jugado_ms = 60000; e.cuadros = 3600; e.pintados = 3600;
        strcpy(e.titulo, "Prueba"); strcpy(e.sistema, "Mega Drive"); strcpy(e.filtro_txt, "N\303\255tida");
        e.filtro = 1; e.dest_w = 1280; e.dest_h = 960;
        em_pantalla(&e, 1920, 1080, 1920, 1080);
        em_pinta(&e, 4200, 1440, 1080, 1280, 960); em_pinta(&e, 5800, 1440, 1080, 1280, 960);
        memset(&m, 0, sizeof m);
        m.hay = 1; m.cuadro_us = 16662; m.linea_ns = 14811; m.activas = 1080; m.totales = 1125; m.copias = 3000; m.copia_us_suma = 3000ull * 2400; m.copia_us_max = 9100;
        m.filas_suma = 3000ull * 1080; m.desgarros = 90; m.dentro_ini = 40; m.margen_suma_us = 3000ll * 8000; m.margen_min_us = -2500;
        m.ini_hist[0] = 100; m.ini_hist[7] = 2900; m.cuadros = 2999; m.retr1 = 2900; m.retr2 = 60; m.rep_extra = 70; m.rep_max = 2; m.retr0 = 39;
        em_barrido(&e, &m);
        uint32_t n = em_informe(&e, o, sizeof o);
        if (getenv("VER")) printf("%s", o);
        CK(n > 0 && strstr(o, "pantalla: 1920x1080\n"), "pantalla");
        CK(strstr(o, "imagen en la ventana: 1440x1080 desde 1280x960 (se estira otra vez, x1,125: no es entera"), "segundo escalado no entero");
        CK(strstr(o, "pintar la imagen en la ventana: media 5,00 ms, peor 5,80 ms"), "pintar");
        CK(strstr(o, "panel: 60,02 Hz (16662 us por cuadro, 1080 l\303\255neas visibles de 1125)"), "panel (%s)", strstr(o, "panel: ") ? strstr(o, "panel: ") : "?");
        CK(strstr(o, "volcados del juego: 3000 (50 por segundo), copia a la pantalla: media 2,40 ms, peor 9,10 ms, 1080 filas"), "volcados");
        CK(strstr(o, "desgarros posibles: 90 de 3000 (3,0 %); con el barrido ya dentro al empezar: 40; margen de la copia: medio 8,00 ms, el peor -2,50 ms"), "desgarros");
        CK(strstr(o, "a un retrazado cada uno (bien): 2900 (96,7 %); repetidos: 60 (70 retrazados de m\303\241s, el peor 2); perdidos (dos cuadros en un retrazado): 39 (1,3 %)"), "retrazados");
        CK(strstr(o, "por minuto: 99 cuadros fuera de ritmo, 90 posibles desgarros"), "por minuto");
        CK(strstr(o, "consola atada al retrazado: 0 de 3600 cuadros (va por su reloj"), "SOMA_905: por su reloj");
        em_atado(&e, 1200); em_atado(&e, 3000); em_vuelta(&e, 17000); em_vuelta(&e, 40000);
        em_informe(&e, o, sizeof o);
        CK(strstr(o, "consola atada al retrazado: 2 de 3600 cuadros; esperando al barrido: media 2,10 ms, peor 3,00 ms"), "SOMA_905: atada");
        CK(strstr(o, "vueltas del escritorio (jugando): media 28,50 ms, peor 40,00 ms") && strstr(o, "de m\303\241s de 25 ms: 1 (1 por minuto)"), "SOMA_905: vueltas del escritorio");
        CK(strstr(o, "pistas: la copia a la pantalla se deja alcanzar") && strstr(o, "panel.\n") && strstr(o, "la imagen se escala dos veces") && strstr(o, "no van al paso del retrazado"), "pistas");
        /* una escala entera y todo bien: sin pistas */
        em_reinicia(&e); e.activa = 1; e.jugado_ms = 60000; e.cuadros = 3600; e.pintados = 3600;
        em_pantalla(&e, 1920, 1080, 1280, 720); em_pinta(&e, 900, 1280, 960, 640, 480);
        m.desgarros = 0; m.retr2 = 0; m.retr0 = 0; m.retr1 = 2999; m.rep_extra = 0; m.margen_min_us = 9000;
        em_barrido(&e, &m);
        em_informe(&e, o, sizeof o);
        CK(strstr(o, "(se estira otra vez, x2,000: entera)"), "escala entera");
        CK(strstr(o, "el escritorio a 1280x720 y estirado"), "pantalla estirada");
        CK(!strstr(o, "pistas:"), "sin pistas si todo va bien");
        /* sin barrido */
        memset(&m, 0, sizeof m); m.why = "no hay una grafica Intel en 00:02.0";
        em_barrido(&e, &m);
        em_informe(&e, o, sizeof o);
        CK(strstr(o, "panel: no se puede leer el barrido (no hay una grafica Intel en 00:02.0): no hay datos de desgarro ni de retrazado"), "sin barrido");
        em_barrido(&e, 0);
        em_informe(&e, o, sizeof o);
        CK(strstr(o, "panel: no se puede leer el barrido (?)"), "sin nada");
    }
    printf("%s  medir el volcado (903): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", total, fallos);
    return fallos ? 1 : 0;
}
