# Parche 1332: las pestañas que no se ven también se cargan

<!-- SOMA_1332_FONDO -->

Va encima del 1331. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

## Qué pasaba

- **Abrir un enlace con Ctrl+clic** creaba la pestaña, pero no se cargaba hasta ir a ella. Con cinco resultados abiertos había que esperar cinco veces.
- **Dejar una pestaña cargando** esperaba hasta segundo y medio, cortaba la carga y al volver empezaba de nuevo. En una web lenta se podía ir y venir sin que acabase nunca.
- Una ventana de fondo que cambiaba de página sola paraba a la que se estaba usando hasta que el servidor contestaba.

## Qué hace ahora

- **Las de Ctrl+clic se cargan por detrás**: el documento, sus estilos y sus fotos. Al ir a ellas ya están.
- **Una que se deja esperando al servidor sigue por detrás.** Se cambia de pestaña a los dos décimos en vez de al segundo y medio, y al volver está cargada, o se sigue esperando a la misma petición.
- **La que se ve no se para**: lo demás baja a ratos, como los marcos de una página.
- **Los scripts de las cargadas así esperan a que se miren.** Todas las pestañas comparten proceso y arrancar una web pesada por detrás se notaría en la de delante. Chrome sí los ejecuta; aquí, lo que se ve al llegar es la página puesta y en un momento empieza a funcionar.
- Las pestañas de la sesión anterior siguen sin cargarse hasta verlas, y si falta memoria las de fondo tampoco. Si el proceso se cae con ellas, no se reintenta solo.

De paso, en el informe del banco los contadores de visitas (piden una foto y el servidor contesta vacío) ya no cuentan como fotos que faltan.

## Medidas

En QEMU sin aceleración, con un servidor que tarda nueve segundos:

| | antes | ahora |
|---|---|---|
| Volver a la pestaña lenta cuando su servidor ya ha contestado | más de 7 s: otra vez a esperar | 0,2 s |
| Peticiones de esa página | 2 | 1 más la que se corta al irse |
| Cuadros por segundo de la que se ve mientras la otra carga | — | 52 a 56 |

En el T480s no se ha medido.

## Pruebas

- `python3 tests/prueba_fondo_1332.py` (QEMU, teclado y ratón): veinte comprobaciones, con volver a medias, ir a otra dirección mientras se espera, y atrás.
- En el banco, `BANCO_FONDO=1` carga la página por detrás y luego la enseña: todas las páginas con referencia de Chrome dan lo mismo que cargadas a la vista (ASan, limpio) y las dieciséis webs grabadas, también, salvo las piezas que se mueven solas.

## Archivos protegidos

`src/core/web_r3_abi.h` (orden nueva para cargar por detrás), `src/user/websvc.c` (atenderla) y `src/apps/web_page.c` (la carga y los scripts que esperan). El autor dio permiso el 30 de diciembre de 2026.
