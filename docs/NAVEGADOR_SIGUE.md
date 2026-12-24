# El navegador: dónde está y cómo seguir

<!-- SOMA_1020_RELEVO -->

Estado a 24 de diciembre de 2026, tras los parches 959 a 1039. Para continuar, pega el mensaje de
[`EMPEZAR_SESION.md`](EMPEZAR_SESION.md) con esta última línea:

```
Lo que quiero ahora: sigue con el navegador por docs/NAVEGADOR_SIGUE.md, por donde el coste-beneficio sea mejor.
```

`NAVEGADOR.md` cuenta los primeros parches y está anticuado en lo que admite; lo vigente es este archivo y el `CHANGELOG.md`.

## Qué va

- **Comparadas con Chrome y sin diferencias grandes:** El Mundo, Marca, Expansión, RTVE, MSN, Correos, Renfe, AEMET, Booking,
  Pinterest, Wikipedia, IKEA, y las pantallas de entrada de Instagram, Facebook, Threads, X, LinkedIn, Spotify y Netflix.
- **YouTube:** la portada carga y arranca en unos 0,75 s en el banco.
- **Vídeo:** mandos propios, varias calidades (MediaSource), pantalla completa y subtítulos (1032, 1037 y 1039).
- **Por dentro:** HTTP/2, TLS 1.3 con cifrado por hardware y TLS 1.2 para quien no tenga más, módulos, WebAssembly, workers,
  WebSocket, canvas 2D, tipos de letra de la web, descargas, animaciones.

## Qué falta, por orden de provecho

1. **Pintar solo lo que cambia.** Recolocar ya va por trozos (1036) y los estilos también (994 y 1038), pero un cambio repinta las tiras
   enteras que toca. Entrada: `wl_retocada` en `web_repinta.inc` y las tiras del compositor (1033).
2. **JavaScript**: es lo que manda en las webs pesadas, aunque el 1038 lo bajó entre un 24 y un 30 %. Medir con `tools/banco_web/perfil.py`.
3. **Medidas con fracciones.** La colocación trabaja en puntos enteros y Chrome en fracciones: textos y columnas bailan un punto.
4. **TikTok**: la barra lateral se queda a medias (`a.init is not a function`).
5. **Zalando** responde que el navegador no es compatible: lo decide su servidor por el nombre. Falta decidir si se cambia el nombre.
6. **Rejillas**: un elemento absoluto con `grid-column` se coloca respecto a toda la rejilla y no a su celda.
7. **Datos de las webs** (`indexedDB`): se pierden al cerrar el navegador.
8. **Formatos y piezas grandes**: AVIF, JPEG XL, WebGL y las páginas con juegos de caracteres antiguos no latinos.
9. **TLS 1.2 con AES-256** y certificados P-384 en servidores que no aceptan otra cosa.

**Fuera de alcance:** música y vídeo con protección de copia (DRM): necesita un componente cerrado con licencia.

**Sin comprobar:** la página de un vídeo de YouTube, Google, Reddit, AliExpress, El País, Idealista, Media Markt y PcComponentes. Piden
demostrar que se es una persona, así que no se prueban con herramientas automáticas: hay que abrirlas a mano en el equipo.

## Los modos asistido y autónomo

Hechos en los parches 1021 a 1025. El diseño, lo que protege y lo que falta están en [`NAVEGADOR_MODOS.md`](NAVEGADOR_MODOS.md).

Vistos al probarlos y sin arreglar:

- **Tabla con barras de Wikipedia** (Lynx pardinus, «Número total de linces»): se pinta encima de la foto que flota a su derecha, y sus números, que van en cajas colocadas, no salen al copiar ni en el texto que lee SOMA.
- **`document.activeElement`** con el foco dentro de un componente: Chrome da el componente.

## Cómo se trabaja

| Para | Orden |
|---|---|
| Compilar el motor para Linux (con `SAN=1`, vigilando la memoria) | `sh tools/banco_web/motor.sh` |
| Todas las páginas de prueba (con `--chrome`, también en Chrome) | `python3 tests/test_motor_web_959.py [filtro]` |
| Ver una web en SOMA y en Chrome, lado a lado | `sh tools/banco_web/frente_a_chrome.sh foto URL` |
| Comparar lo que da una expresión de JavaScript | `sh tools/banco_web/frente_a_chrome.sh js URL "expresión"` |
| Saber qué estilos difieren en un elemento | `sh tools/banco_web/frente_a_chrome.sh estilo URL "elemento"` |
| Abrir webs de verdad en QEMU desde una sesión | `tools/banco_web/red_sesion.py` (lo explica al principio) |
| Ver cómo maneja una web tu modelo (o tú, contestando por él) | `python3 tools/banco_web/agente.py URL "encargo"` · `tools/banco_web/modelo_a_mano.py` |
| Pruebas que puede romper lo cambiado | `python3 tools/pruebas_rapidas.py --cambios HEAD` |

El método que mejor ha ido: abrir una web, mirar la foto doble, buscar el primer elemento que difiere, reducirlo a una página de diez
líneas, arreglarlo y guardar esas líneas en `tests/web/NNN_*.html`.

## Antes de entregar una tanda

Además de lo que dice `CLAUDE.md` para cada parche, una vez por tanda, sobre una copia limpia con todos aplicados:

```sh
make ci-rapido
make ARCH=x86_64 WERROR=1
make ARCH=x86_64 sbx-check
make ARCH=x86_64 sbx-check-np
make ARCH=x86_64 soak-check
```

En la tanda del 1002 al 1017 esto sacó fallos que las comprobaciones de cada parche no vieron: el FontFace de `jsrun` (1014), una prueba
que no compilaba (1015) y la pila de un hilo del núcleo (1016). Desde el 1020, `--cambios` elige también las pruebas que se lanzan con
`make objetivo`, que era el hueco por el que se colaron los dos primeros.

## Permisos del autor en archivos protegidos

Dados el 22 y el 23 de diciembre de 2026 para el navegador: `web_net.c`, `web_page.c`, `websvc.c`, `web_r3.c`, `web_r3.h`,
`web_r3_abi.h`; `tls13.c` y `tls13.h` para HTTP/2 y TLS 1.2; `tlscrypto.c` para el cifrado por hardware. Los demás archivos protegidos
siguen necesitando preguntar antes.
