/* SOMA_1435_NEOGEO_TECLAS: una tecla de funcion apretada y soltada entre dos vueltas de la ventana del estudio (un equipo lento, un nivel grande a medio pintar) no se
 * pierde; mantenida cuenta una vez; y lo que se pulsa con otra ventana delante no cuenta al volver */
#include "ng_est_1411.h"
int main(void)
{
    prepara(); CK(nuevo_proy("vacio"), "nuevo"); pasa(5); CK(!g_monta && !J.jugando, "parado");
    t_veces[0x43]++; pasa(1); CK(g_monta == M_JUGAR, "F9 corta: a jugar"); (void)espera_monta(); pasa(60); CK(J.jugando, "se juega"); uint32_t ab = t_abiertas; pasa(60); CK(t_abiertas == ab && !g_monta, "una vez");
    /* mantenida: baja, sigue y sube */
    t_veces[0x43]++; t_teclas[0x43] = 1; pasa(1); CK(g_monta == M_JUGAR, "F9 mantenida"); (void)espera_monta(); pasa(30); t_teclas[0x43] = 0; pasa(30); CK(t_abiertas == ab + 1 && !g_monta, "una vez: %u", t_abiertas - ab);
    /* F6, dos veces seguidas entre dos vueltas no: una; y en la siguiente, otra */
    t_veces[0x40]++; pasa(1); CK(J.pausa, "F6 para"); t_veces[0x40]++; pasa(1); CK(!J.pausa, "y sigue");
    /* con otra ventana delante */
    t_ms += 5000; t_veces[0x43]++; t_veces[0x40]++; pasa(3); CK(!g_monta && !J.pausa && t_abiertas == ab + 1, "lo pulsado en otra ventana no cuenta"); t_veces[0x40]++; pasa(1); CK(J.pausa, "y despues, si");
    for (int i = 0; i < 300; i++) { t_veces[0x40]++; pasa(1); } CK(J.pausa, "da la vuelta en 256 sin perder ninguna");
    printf("%s Neo Geo, las teclas de funcion (1435): %d comprobaciones, %d fallos\n", fallos ? "MAL" : "ok ", n_ck, fallos); return fallos != 0;
}
