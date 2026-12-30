# Parche 1417: SOMA prueba el juego solo

<!-- SOMA_1417_NEOGEO_PRUEBAS -->

Va encima del 1416.

## Qué trae

- `src/apps/neo_prue.c`: el explorador. Monta el juego con un modo de prueba, lo juega sin pantalla en el emulador (en el proceso aislado, ring 3), guarda
  hasta 72 sitios a los que volver y prueba jugadas desde los que más prometen. No aprende nada: busca. En este ordenador va a unas 25 veces la
  velocidad de la consola.
- La pestaña «Pruebas» del estudio (`neo_est_pru.inc`), con el mapa de por dónde ha pasado y dónde ha muerto.
- Partidas grabadas en `pruebas/NOMBRE.txt`: las del explorador y las tuyas. Se repiten en cada prueba.
- `demos:` en `proyecto.txt`: partidas que salen en el título si nadie juega. En `motor/mandos.ns` y `juego.ns`.
- `megadrive neogeo prueba <nombre>` hace lo mismo desde la Terminal.

Las plantillas de plataformas y naves se pasan enteras: los cinco niveles.

## Arreglado de paso

- Al empezar un nivel con la cámara lejos del principio (un punto de control o «Desde aquí»), algunas columnas del mapa se quedaban con el dibujo
  de otro sitio.
- El azar del motor empieza igual en cada nivel, para que una partida repetida salga siempre lo mismo.

## Pruebas

`tests/test_ng_1417.c`: un nivel fácil, uno imposible y un jefe; ver la partida; arreglar el foso y probar solo ese; la demostración en el título; grabar
una partida y que deje de valer al cambiar la velocidad; y un juego sin `juego_completo()`.
