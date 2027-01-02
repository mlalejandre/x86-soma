/* SOMA_1650_MICRO_SIN_HUECOS: con el anillo de captura de 1 MiB, que el sistema se atasque hasta 4 segundos no pierde ni una muestra, y al parar se
 * recoge lo que quedaba en el anillo. Con el de 128 KiB, el mismo atasco perdia el trozo (y lo cuenta). Usa el banco del parche 177. */
#ifndef ANILLO
#define ANILLO (1024 * 1024)
#endif
#define main main_177
#include "test_micrec_177.c"
#undef main

static uint32_t graba(uint32_t atasco_ms, uint32_t *perdidas)          /* muestras guardadas de 3 s + atasco + 3 s + una cola sin recoger */
{
    micrec_clear(); cur_mode = want_mode = MR_IDLE; fpos = 0; memset(ring, 0, sizeof ring);
    want_mode = MR_REC; want_rate = 16000; eng_apply();
    for (int t = 0; t < 150; ++t) { now_ms += 20; feed(960, 8000, 0, 0, 48000); pump(16000, 1); }
    now_ms += atasco_ms; feed(atasco_ms * 48, 8000, 0, 0, 48000); pump(16000, 1);
    for (int t = 0; t < 150; ++t) { now_ms += 20; feed(960, 8000, 0, 0, 48000); pump(16000, 1); }
    now_ms += 200; feed(200 * 48, 8000, 0, 0, 48000);                   /* se suelta Alt justo cuando el hilo iba con retraso */
    want_mode = MR_IDLE; eng_apply();
    *perdidas = g_over; return (uint32_t)(rec_bytes / 2);
}
int main(void)
{
    started = 1; micrec_set_sw(10);
    static const uint32_t A[] = { 20, 500, 900, 2000, 4000 };
    for (unsigned i = 0; i < sizeof A / sizeof A[0]; ++i) {
        uint32_t p = 0, n = graba(A[i], &p), total = (6000 + A[i] + 200) * 16;
        CHECK(p == 0, "se ha perdido audio"); CHECK(n + 200 >= total && n <= total, "faltan muestras");
        if (n + 200 < total) printf("  atasco de %u ms: %u de %u\n", A[i], n, total);
    }
    { uint32_t p = 0; (void)graba(6000, &p); CHECK(p == 1, "un atasco mayor que el anillo se tiene que contar"); }
    if (fails) { printf("micrec 1650: %d fallos\n", fails); return 1; }
    printf("micrec 1650: atascos de hasta 4 s sin perder audio, y la cola al parar: bien\n"); return 0;
}
