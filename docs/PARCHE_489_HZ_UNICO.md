# Parche 489 · Un único escritorio, con la barra arriba

Petición del propietario, después de probar el panel de SOMA (484): «elimina definitivamente el orbe clásico» y «el campo
¿Qué quieres hacer? y el orbe de SOMA de la barra hacen lo mismo: quita el campo y deja el orbe». Y: «el escritorio único tiene la
barra, que por defecto estará arriba, pudiendo elegir en configuración que esté abajo».

## Qué cambia

- **Un solo escritorio: SOMA Horizonte con el panel de SOMA**, en todas las plataformas (también AArch64) y en todos los
  arranques. Ya no hay escritorio clásico, ni orbe de agujero negro (partículas, rosquilla de acreción, halo, cintas), ni iconos
  en órbita, ni el orbe al frente, ni el orbe mínimo de fondo, ni el Inicio centrado, ni la tarjeta «SOMA tiene un escritorio
  nuevo» (482). El código se ha **quitado**, no solo apagado: unas 2900 líneas menos; `gui_cosmos.c`, `gui_orbe_fx.c` y
  `gui_orbe_frente.c` desaparecen (lo poco que seguía en uso pasa a `gui_medidas.c` y la prueba de ventanas a `gui_prueba.c`).
  El orbe pequeño (`hzo_mini`) sigue: es el de la barra y el del panel.
- **La barra, arriba por defecto.** Se puede bajar en **Ajustes > Pantalla y ratón > Barra del escritorio (Arriba · Abajo)**,
  en la ayuda (F1) con «Poner la barra abajo/arriba», o con `escritorio barra abajo|arriba`. Se recuerda (línea `BARRA` de
  `/etc/escritorio.conf`). Al cambiarla, las ventanas se desplazan con el área útil y se encajan; nada queda debajo de la barra.
  Todo lo que cuelga de la barra se coloca del lado del escritorio: la etiqueta al pasar el ratón, el menú de apagar,
  «Deshacer», los avisos, el panel de SOMA.
- **El orbe de SOMA ocupa el sitio del campo «¿Qué quieres hacer?»**, a la izquierda de la barra, como botón (con su estado al
  lado: libre, pensando, respuesta lista...). Un clic, o la tecla Windows, abre el panel; si hay una respuesta pendiente, en la
  conversación. Clic derecho: Parar / la conversación. Con el panel abierto, el botón se ve pulsado.
- El saludo, el recorrido de 2 minutos, los consejos y la ayuda F1 hablan del panel y de la barra donde esté.
- Las órdenes antiguas no fallan: `escritorio horizonte`, `escritorio orbe`, `escritorio iconos`, `escritorio lateral` y
  `orbe prueba` dicen que eso ya no existe y qué usar. `escritorio reiniciar` (y «Restablecer todo» en Ajustes > Sistema) deja la
  barra arriba. El tamaño de los iconos del escritorio desaparece de Ajustes (ya no hay iconos en el escritorio).
- Los avisos del escritorio (una aplicación rescatada tras un fallo, no caben más ventanas...) salen junto a la barra, con textos
  sin «agujero negro» ni «órbita».

## Pruebas

| Prueba | Resultado |
|---|---|
| `tests/test_hz_geom_471.c` (ahora con la barra arriba y abajo: 82 762 comprobaciones) y `test_hz_columnas_476` | PASS |
| `tests/test_ayuda_maquina_294.c` (el saludo dice «arriba a la izquierda» o «abajo a la izquierda» según la barra) y `test_ayuda_294` | PASS |
| `make pruebas-lcm` (el texto de la respuesta: `test_orbe_259` y el núcleo sin la función que dibujaba en el fondo) | PASS |
| QEMU, arranque normal desde el pendrive: barra arriba, el panel se abre al arrancar; Ajustes > Pantalla > «Abajo» baja la barra y sube la ventana; el panel con la barra abajo; «Arriba» la devuelve | PASS |
| `make hz-check`: los 15 escenarios, rehechos para el escritorio único (barra arriba y abajo con una ventana maximizada, 25 idas y vueltas de la barra con columnas y pilas, el panel a 1920×1080 y 1280×720) | PASS |
| `make boot-smoke` en x86_64 y en AArch64 (llega a `[SOMA ready]` sin pánicos; en AArch64 no se ha probado el escritorio a mano) | PASS |
| Todas las pruebas del anfitrión (160) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

## Cómo se quita

`python3 parche_489_hz_unico.py --revertir` y `make`: vuelven los archivos borrados y el escritorio clásico.
