# Parche 1346: cierre de la tanda del navegador y punto de partida de la siguiente

<!-- SOMA_1346_CIERRE -->

Va encima del 1345. La línea de trabajo está en [NAVEGADOR_RESPONDE.md](NAVEGADOR_RESPONDE.md).

Cierra la línea «que el navegador responda siempre» (1333 a 1345). No cambia SOMA: solo documentación y herramientas del banco.

## Para la siguiente conversación

- **`CLAUDE.md`** tiene un apartado nuevo, «Por dónde va el trabajo», con lo último y dónde empezar. Ya no pide leerse el archivo entero: las mil líneas de reglas por parche se consultan por tema.
- **`docs/NAVEGADOR_RESPONDE.md`**: los seis pasos cerrados, una lista de lo que queda con su porqué y su coste, y cómo se compara un antes y un después.
- **`docs/EMPEZAR_SESION.md`**: la frase para seguir con el navegador.
- Corregida en `CLAUDE.md` la regla de los procesos con núcleo propio, que decía que nunca se les quitan páginas.

## Herramientas

Se usaban en estas sesiones desde fuera del repositorio y se habrían perdido:

- `tools/banco_web/dos_motores.py`: compara dos motores en las mismas webs grabadas.
- `tools/banco_web/webs_97.txt`: las direcciones de esas webs. Son solo direcciones; las grabaciones no van en el repositorio.
- `alta_tema` en `tools/entrega.py`: apunta un parche en todos los sitios donde hay que apuntarlo. Este documento está hecho con ella.

## Lo encontrado al cerrar

Una página no puede leer las variables ni el `document` de un `<iframe>` del mismo sitio a través de `frames[0]`. En Chrome sí. Queda el segundo de la lista.

## Pruebas

`audit.py --strict` y una pasada de `dos_motores.py` con tres webs.

## Archivos protegidos

Ninguno.
