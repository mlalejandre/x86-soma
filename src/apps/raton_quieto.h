/* SOMA_1613_RATON_QUIETO: cuando un movimiento del raton cambia de verdad lo que pinta una aplicacion.
 *
 * Las aplicaciones avisan de sus cambios subiendo su version, y el escritorio solo las pinta entonces. Pero su funcion del raton la subia
 * SIEMPRE, por si acaso: con el puntero paseando por Archivos se pintaba la ventana entera en cada movimiento (en el T480s, 822 veces en
 * seis segundos y un 15 % de un nucleo). Ahora la suben solo si la funcion dice que hay que repintar, o si hay algo mas que un paseo:
 * un boton pulsado o recien soltado, la rueda o el boton derecho. */
#ifndef SOMA_RATON_QUIETO_H
#define SOMA_RATON_QUIETO_H
static inline int raton_cambia(int repinta, int pulsado, int otros, int *antes)
{
    const int era = *antes;
    *antes = pulsado;
    return repinta || pulsado || era || otros;
}
#endif
