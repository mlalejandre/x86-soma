/* SOMA_1609_SIN_CABLE: sin cable, enviar no se queda dando vueltas. Usa la tarjeta de mentira de test_e1000e_443.c, donde el reloj avanza
 * 1 ms cada vez que se mira: lo que tarda una llamada es lo que ha mirado el reloj.
 *   cc ... tests/test_sin_cable_1609.c */
#define main main_443
#include "test_e1000e_443.c"
#undef main
int main(void)
{
    uint8_t fr[60]; memset(fr, 0xFF, sizeof fr);
    fails = checks = 0;
    arranca(); W(R_STATUS, 0x00080481u);                          /* sin enlace */
    for (int k = 0; k < NTX - 1; k++) CK(e_send(fr, sizeof fr) == 0, "sin enlace, las primeras esperan en la cola, como siempre");
    uint64_t t0 = timer_get_uptime_ms(); int r = e_send(fr, sizeof fr); uint64_t d = timer_get_uptime_ms() - t0;
    CK(r == -1, "con la cola llena y sin enlace, no se envia");
    CK(d <= 5, "y lo dice en el acto (antes, a los 50 ms de dar vueltas)");
    CK(!tx_lock, "y suelta la llave");
    t0 = timer_get_uptime_ms(); for (int k = 0; k < 20; k++) (void)e_send(fr, sizeof fr);
    CK(timer_get_uptime_ms() - t0 <= 100, "veinte seguidas, tampoco");
    /* al volver el cable, lo que esperaba sale y se vuelve a enviar */
    W(R_STATUS, 0x00080483u); for (int k = 0; k < NTX - 1; k++) tx[k].status = 1;
    CK(e_send(fr, sizeof fr) == 0 && tx_sucio == NTX - 1, "al volver el cable la cola se vacia y se envia");
    /* con cable y la cola llena se sigue esperando (se vacia en microsegundos) */
    arranca(); for (int k = 0; k < NTX - 1; k++) (void)e_send(fr, sizeof fr);
    t0 = timer_get_uptime_ms(); r = e_send(fr, sizeof fr); d = timer_get_uptime_ms() - t0;
    CK(d > 5, "con cable y la cola llena se espera, como antes");
    printf("test_sin_cable_1609: %d comprobaciones, %d fallos\n", checks, fails);
    (void)main_443;
    return fails != 0;
}
