# Parche 1422: el cielo y el agua, copias y un paso a paso

<!-- SOMA_1422_NEOGEO_LINEAS -->

Va encima del 1421. Tres cosas de «Crear juegos» que estaban en el plan y faltaban.

## Efectos por línea

`motor/lineas.ns`. El temporizador de la consola avisa cada cuatro líneas. En cada aviso cambia el color de detrás (`cielo:`) o mueve las 21 tiras del fondo
(`ondas:`). Está en ensamblador: unos 100 ciclos por aviso, y unos 700 si hay ondas. Sin ellos, el temporizador ni se enciende.

El contador se carga solo en el fin de cuadro y al llegar a cero, así que los avisos caen siempre en la misma línea aunque el programa esté ocupado. Lo que escribe
en el vídeo desde el programa principal (las letras) cierra las interrupciones mientras tanto; para lo tuyo están `guarda_interrupciones()` y
`deja_interrupciones()`.

## Copias del proyecto

`src/apps/neo_est_cop.inc`. Una copia es un archivo con todo lo que se escribe a mano. Volver a una guarda antes otra. Una copia estropeada, o con nombres de fuera
del proyecto, se rechaza entera antes de tocar nada.

## Paso a paso

Diez pasos en Resumen, que se marcan al hacerlos.

## Pruebas

`tests/test_ng_1422.c`: el degradado y las ondas en la consola, que no tiemblan, que no se pierden cuadros ni letras; guardar, volver y borrar copias; seis copias
estropeadas; y el paso a paso.
