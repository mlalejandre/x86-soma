# Parche 500 · Dictado con orbe vivo y tarjetas de volumen y brillo

Petición del propietario: «mejora visual de la interfaz que permite al usuario hablar con SOMA mediante el grabado de su voz al
pulsar Alt, quizá con la aparición de un orbe rodante que indique que se está grabando o algo similar. Mejora visual además del
ajuste de volumen desde el teclado o el brillo de la pantalla».

## Dictado (mantener Alt)

Antes: una pastilla de texto («Escuchando (suelta Alt al terminar) 3 s») con un punto que parpadeaba y unas barras.
Ahora, una tarjeta encima de todo:

- **Escuchando**: un orbe rojo cuyo núcleo late con el volumen de la voz, con un halo que crece al hablar más fuerte y **dos arcos
  que ruedan** a su alrededor en sentidos contrarios; «Te escucho», «Suelta Alt para terminar · Esc cancela», el tiempo, y a la
  derecha **la onda de lo que se va oyendo** (pasa de izquierda a derecha).
- **Transcribiendo**: el orbe se vuelve azul y respira, **tres puntos giran** a su alrededor y una barra indica que trabaja
  («Lo escribo donde esté el cursor»). La primera vez con otro modelo dice «Instalando el modelo de voz NN %».
- Se dibuja a ~30 imágenes por segundo (antes se refrescaba cada 120 ms). Los avisos («Dictado cancelado»…) siguen siendo una
  pastilla, ahora con letra vectorial.
- `escritorio dictado prueba` la enseña sin grabar (4 s escuchando con una voz de mentira y 2,5 s transcribiendo).

## Volumen y brillo (teclas del teclado)

Antes: un aviso de texto «Volumen 50 %  [##########----------]». Ahora una tarjeta con su icono (altavoz, altavoz tachado en
silencio, o un sol para el brillo), el nombre, el porcentaje y una **barra en diez tramos que corre con suavidad** hasta el valor
nuevo; aparece y se desvanece (1,6 s). Pulsar varias veces seguidas mueve la misma tarjeta. `escritorio osd volumen|brillo N` la
enseña. Con el panel de SOMA abierto, al irse no deja restos.

## Pruebas hechas

| Prueba | Resultado |
|---|---|
| QEMU, `escritorio dictado prueba`, capturas cada ~0,4 s | orbe rojo con los arcos en distintas posiciones, onda que avanza, 0 s → 3 s; después orbe azul con los tres puntos y la barra |
| QEMU, `escritorio osd volumen 60` y enseguida `80` | la misma tarjeta pasa de 60 % a 80 % con la barra corriendo |
| `make hz-check`, todas las pruebas del anfitrión, `make WERROR=1` en las dos arquitecturas | `hz_recorrido`: todo bien (15 recorridos); pruebas del anfitrión relacionadas (rutas, pantalla, cola, ayuda, agentes, noticias, docgen, wiki, zim, paint: 14 grupos) bien, ninguna falla; x86_64 y AArch64 compilan sin avisos. La batería completa del anfitrión se pasa sobre todo junto en el 504 |

En QEMU no hay AVX2 ni micrófono de verdad: el dictado real se ha probado con la prueba de arriba (la misma tarjeta, con nivel de
mentira); en el T480s usa el nivel del micrófono.

Archivos: `src/ui/gui_voz.c`, `src/ui/clipboard.c`, `src/ui/clipboard.h`, `src/arch/x86_64/backlight.c`, `src/agent/shell_apps.c`.
Marcas: `SOMA_500_VOZ_ORBE`, `SOMA_500_OSD`.
