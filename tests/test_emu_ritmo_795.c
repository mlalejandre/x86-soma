/* SOMA_795_RITMO: el ritmo de las partidas con sonido (src/apps/emu_ritmo.h).
 * Ademas de las piezas sueltas, simula el bucle de la partida contra una tarjeta de sonido de mentira cuyo reloj va un poco
 * distinto del procesador, con el bombeo de audiod a saltos de 4 ms y una pausa larga del nucleo 0: lo que hay por delante de lo
 * que suena se queda cerca del objetivo, el sonido no se corta y ningun cuadro espera al sonido. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../src/apps/emu_ritmo.h"

static int fails, checks;
#define CK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALLO %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* el bucle contra la tarjeta de mentira: devuelve los cortes; deja en dmin y dmax lo que hubo por delante pasado el arranque */
static int simula(uint32_t frec_consola_x1000, int32_t deriva_ppm, int segundos, int pausa_ms, uint32_t *dmin, uint32_t *dmax, int32_t *ppm_fin)
{
    static struct er_ritmo R; er_reinicia(&R); er_sonido_empieza(&R);
    /* tiempo en us; la tarjeta consume 48000 * (1 + deriva) pares por segundo; lo escrito y no sonado, en pares */
    int64_t t = 0, siguiente = 0, escrito = (int64_t)48000 * ER_OBJETIVO_MS / 1000, sonado = 0, ult_bombeo = 0;   /* el silencio del principio */
    int cortes = 0; *dmin = 1u << 30; *dmax = 0;
    uint64_t acum = 0; int16_t in[2 * 2048], out[2 * 2200];
    memset(in, 0, sizeof in);
    int cuadros = 0;
    while (t < (int64_t)segundos * 1000000) {
        /* la consola: pares de este cuadro (con su fraccion: 48000 / 60,0988 = 798,68...) */
        acum += (uint64_t)48000 * 1000000u * 1000u / frec_consola_x1000;   /* pares * 1e6 */
        int n = (int)(acum / 1000000u); acum %= 1000000u;
        er_apunta(&R, n);
        /* lo que ve el bucle: lo escrito menos lo que la tarjeta ha consumido hasta el ultimo bombeo (audiod, cada 4 ms) */
        int64_t son = ult_bombeo * (1000000 + deriva_ppm) / 1000000 * 48 / 1000;
        int64_t suena = t * (1000000 + deriva_ppm) / 1000000 * 48 / 1000;       /* lo que de verdad ha sonado ya */
        if (suena > escrito) { cortes++; escrito = suena; }
        uint32_t d = (uint32_t)((escrito - son) * 1000 / 48000);
        int32_t ppm = er_ajusta(&R, d);
        if (t > 3000000) { if (d < *dmin) *dmin = d; if (d > *dmax) *dmax = d; }
        if (d < ER_HUECO_MS) escrito += (int64_t)48 * (ER_OBJETIVO_MS - d);
        uint32_t m = er_remuestrea(&R, in, (uint32_t)n, out, er_cabe((uint32_t)n));
        if (d <= ER_SOBRA_MS) escrito += m;
        (void)ppm; *ppm_fin = R.ppm;
        /* el reloj: el siguiente cuadro cuando toca (con +-1 ms de error de thread_sleep) y, una vez, una pausa larga */
        uint32_t per = er_periodo_us(&R, 48000, 16683);
        siguiente += per;                                                /* como emu_hilo: cada cuadro, a su hora */
        if (pausa_ms && cuadros == 600) siguiente += pausa_ms * 1000;  /* el nucleo 0, parado: el reloj sigue y luego se recupera */
        t = siguiente + (cuadros % 3 == 0 ? 900 : cuadros % 3 == 1 ? -700 : 0);   /* +-1 ms de thread_sleep */
        while (ult_bombeo + 4000 <= t) ult_bombeo += 4000;
        sonado = son; cuadros++;
    }
    (void)sonado;
    return cortes;
}

int main(void)
{
    static struct er_ritmo R;
    /* la duracion del cuadro sale de las muestras */
    er_reinicia(&R);
    CK(er_periodo_us(&R, 48000, 16683) == 16683, "sin datos, la de siempre");
    for (int i = 0; i < 200; i++) er_apunta(&R, (i % 3) ? 799 : 798);   /* NES: 798,67 por cuadro */
    uint32_t p = er_periodo_us(&R, 48000, 16683);
    CK(p >= 16635 && p <= 16645, "NES a 60,1 Hz: %u us", p);
    er_reinicia(&R); for (int i = 0; i < 100; i++) er_apunta(&R, 960);
    CK(er_periodo_us(&R, 48000, 16683) == 20000, "PAL: 20 ms");
    er_reinicia(&R); for (int i = 0; i < 100; i++) er_apunta(&R, 636);
    p = er_periodo_us(&R, 48000, 16683);
    CK(p >= 13240 && p <= 13260, "WonderSwan a 75,5 Hz: %u us", p);
    er_reinicia(&R); er_apunta(&R, 0); er_apunta(&R, -5);
    CK(er_periodo_us(&R, 48000, 16683) == 16683, "cuadros sin sonido no cuentan");
    er_reinicia(&R); for (int i = 0; i < 10; i++) er_apunta(&R, 100);
    CK(er_periodo_us(&R, 48000, 16683) == 16683, "una duracion imposible (2 ms): la de siempre");

    /* el ajuste: hacia el objetivo, con tope */
    er_reinicia(&R); er_sonido_empieza(&R);
    CK(er_ajusta(&R, ER_OBJETIVO_MS) == 0, "en el objetivo, nada");
    er_sonido_empieza(&R); CK(er_ajusta(&R, 0) == ER_MAX_PPM, "vacio: mas muestras, con tope");
    er_sonido_empieza(&R); CK(er_ajusta(&R, 900) == -ER_MAX_PPM, "lleno: menos muestras, con tope");
    er_sonido_empieza(&R); int32_t a = er_ajusta(&R, ER_OBJETIVO_MS + 10);
    CK(a == -10 * ER_GANANCIA, "10 ms de mas: %d ppm", a);

    /* el remuestreo: con 0 sale igual (un par mas tarde); con ajuste, los pares justos y sin escalones */
    {
        int16_t in[2 * 800], out[2 * 900];
        for (int i = 0; i < 800; i++) { in[2 * i] = (int16_t)(i * 20); in[2 * i + 1] = (int16_t)(-i * 20); }
        er_reinicia(&R); er_sonido_empieza(&R);
        uint32_t m = er_remuestrea(&R, in, 800, out, er_cabe(800));
        CK(m == 800 && out[0] == 0 && out[2] == 0 && out[4] == 20 && out[2 * 799] == 798 * 20 && out[2 * 799 + 1] == -798 * 20, "con 0 ppm, lo mismo un par despues (%u)", m);
        m = er_remuestrea(&R, in, 800, out, er_cabe(800));
        CK(m == 800 && out[0] == 799 * 20 && out[2] == 0, "y el siguiente cuadro empieza por el ultimo del anterior");
        /* +5000 ppm durante 1000 cuadros: un 0,5 % mas de pares, sin saltos de mas de un paso */
        er_reinicia(&R); er_sonido_empieza(&R); R.ppm = 5000;
        uint64_t tot = 0; int salto = 0, ant = 1000;                    /* un triangulo: de un par al siguiente cambia 1 */
        for (int k = 0; k < 1000; k++) {
            for (int i = 0; i < 800; i++) { int v = abs(((k * 800 + i) % 2000) - 1000); in[2 * i] = in[2 * i + 1] = (int16_t)v; }
            m = er_remuestrea(&R, in, 800, out, er_cabe(800)); tot += m;
            for (uint32_t i = 0; i < m; i++) { int d = out[2 * i] - ant; if (d > 1 || d < -1) salto++; ant = out[2 * i]; }
            CK(m <= er_cabe(800), "cabe");
        }
        CK(tot >= 803990 && tot <= 804010, "0,5 %% mas: %llu de 800000", (unsigned long long)tot);
        CK(salto == 0, "sin escalones: %d", salto);
        er_reinicia(&R); er_sonido_empieza(&R); R.ppm = -5000; tot = 0;
        for (int k = 0; k < 1000; k++) tot += er_remuestrea(&R, in, 800, out, er_cabe(800));
        CK(tot >= 795990 && tot <= 796010, "0,5 %% menos: %llu", (unsigned long long)tot);
        er_reinicia(&R); er_sonido_empieza(&R); R.ppm = 5000;
        m = er_remuestrea(&R, in, 800, out, 100);
        CK(m == 100 && R.pos == 0, "sin sitio, no se sale y no acumula");
    }

    /* el bucle entero contra la tarjeta de mentira */
    struct { const char *q; uint32_t hz; int32_t der; int pausa; } C[] = {
        { "NES, tarjeta 300 ppm mas rapida", 60099, 300, 0 }, { "Mega Drive, tarjeta 300 ppm mas lenta", 59922, -300, 0 },
        { "PAL, deriva 2000 ppm", 50000, 2000, 0 }, { "WonderSwan, deriva -2000 ppm", 75472, -2000, 0 },
        { "NES con el nucleo 0 parado 60 ms", 60099, 300, 60 },
    };
    for (unsigned i = 0; i < sizeof C / sizeof C[0]; i++) {
        uint32_t dmin, dmax; int32_t ppm;
        int cortes = simula(C[i].hz, C[i].der, 60, C[i].pausa, &dmin, &dmax, &ppm);
        printf("  %-40s por delante %3u-%3u ms, ajuste %+5d ppm, %d cortes\n", C[i].q, dmin, dmax, ppm, cortes);
        CK(cortes == 0, "%s: sin cortes (%d)", C[i].q, cortes);
        CK(dmin >= (C[i].pausa ? 10u : ER_OBJETIVO_MS - 20u) && dmax <= ER_OBJETIVO_MS + 20, "%s: por delante entre %u y %u ms", C[i].q, dmin, dmax);
    }
    printf("test_emu_ritmo_795: %d comprobaciones, %d fallos\n", checks, fails);
    return fails != 0;
}
