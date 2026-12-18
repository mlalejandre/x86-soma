# Parche 885 — Los emuladores sin desgarro: el volcado espera al barrido de la pantalla

<!-- SOMA_885_SIN_DESGARRO -->

En un desplazamiento (scroll), en cualquier juego y consola, había una franja horizontal que no se refrescaba a la vez que el
resto. Es un **desgarro**: el escritorio copiaba el cuadro nuevo a la memoria de vídeo mientras el panel la estaba mostrando. Lo
que el panel ya había barrido salía del cuadro anterior y lo que le faltaba, del nuevo. El framebuffer de la GOP no avisa del
retrazado vertical, así que SOMA no tenía forma de esperar a él.

## El arreglo

- **`barrido.c`** (x86_64, nuevo) lee de la gráfica Intel la línea que está barriendo el panel: `PIPEDSL`, en la BAR0 de 00:02.0
  (Gen9 en adelante, como la UHD 620 del T480s).
  - **Tubería:** busca la activa con la altura de la pantalla (`PIPECONF` y `PIPESRC`).
  - **Calibración al arrancar:** dos vueltas del barrido medidas con el TSC dan las líneas totales y el tiempo por línea.
  - **Si algo no cuadra**, no se usa y se dice en el arranque: «Pantalla: sin la línea del barrido (…)».
  - **Opción:** `soma.barrido=off` lo desactiva.
- **`fb_present`**, con `fb_sincro` activo, mira qué líneas va a copiar (las de los rectángulos sucios, también con la pantalla
  escalada) y espera a que el barrido no esté dentro (`barrido_espera_fuera`).
  - **Por qué basta:** copiar 1080 líneas cuesta unos pocos ms y el panel tarda ~16 ms en barrerlas, así que la copia va siempre
    por delante del barrido y el panel enseña el cuadro entero.
  - **La espera:** como mucho, lo que tarda el barrido en salir de esas líneas. Duerme la parte larga y da vueltas solo la última.
  - **Panel parado:** si el barrido no se mueve (la gráfica se apagó), a los 1,5 cuadros copia igual y lo cuenta.
- **Consolas** (`md_app.c`) activa `fb_sincro` mientras se juega y lo quita al pausar, salir al menú o cerrar. El resto del
  escritorio vuelca como siempre.
- **Sin gráfica Intel** (QEMU, máquinas virtuales, otros equipos) no cambia nada.

## Lo que queda

- Esto quita el desgarro, pero no sincroniza el **ritmo** de la consola con el del panel. La consola va a su frecuencia (59,92 Hz
  la Mega Drive, 60,10 la NES…) y el panel a la suya: de vez en cuando un cuadro se verá dos veces o se saltará.
- Atarlo al retrazado (con el ajuste fino del sonido del 795 compensando la diferencia) es el siguiente paso, y hay que medirlo en
  el portátil.

## Pruebas

- **`tests/test_barrido_885.c`** (en `make test`; solo x86_64, se omite en el Mac). Un panel simulado: con `BARRIDO_PRUEBA`,
  `barrido.c` lee la línea de una función de la prueba que la calcula con el reloj (1080 líneas activas de 1125 a 60 Hz). No hay
  hilo aparte, así que el resultado no depende de cómo reparta la CPU el anfitrión: las pruebas rápidas corren varias a la vez, y
  una primera versión con un hilo de panel fallaba así. Se comprueba que:
  - la calibración da 1125 líneas y ~16,7 ms por cuadro;
  - en 300 esperas con zonas al azar, ninguna **decide** salir con el barrido dentro. Se mira `ultima_linea`, la línea que vio
    al decidir;
  - casi ninguna dura más de un cuadro;
  - la pantalla entera espera al retrazado;
  - con el panel parado vuelve en ~1,5 cuadros.
- **La prueba caza el fallo:** con la espera rota a propósito (que vuelve sin mirar), da ~57 de 300 «decidió salir con el barrido
  dentro». Con la de verdad, 0, también con la máquina cargada.
- **En QEMU** (sin gráfica Intel) arranca, lo dice y no espera: `prueba_nucleos_862.py` (la consola en marcha) bien.
- **En el portátil** hay que mirarlo: el arranque debe decir «Pantalla: barrido de la tubería A, 1080 de … líneas, … us por cuadro».
- **`tools/fault_check.py`, escenario exec-elf.** Exigía que los dos `ticker` dijeran «tick 1» antes del primer «tick 2», que es
  a los 100 ms. Si arrancar el segundo por la consola serie tardaba más (QEMU cargado), fallaba aunque se turnaran bien: pasó dos
  veces en la cadena de este parche. Solo, 16 de 16 bien, con este parche y sin él. Ahora se pide que el segundo empiece antes de
  que acabe el primero («tick 5»): uno detrás de otro seguiría fallando.
  - **Sigue siendo intermitente.** Con el criterio nuevo falló una vez más en 7 pasadas completas de `fault_check` con este
    parche; sobre el 883, 0 de 3 (pocas para comparar). Siempre por lo mismo: el segundo `ticker` arranca más de 400 ms después
    de pedirlo por la consola serie.
  - **Por qué no parece de este parche:** en QEMU el barrido no se activa (no hay gráfica Intel; el arranque lo dice y
    `fb_present` no espera), y el 884 solo toca cómo se reconocen las ROM.
  - **Pendiente:** si vuelve a salir, mirar la lectura de la consola serie mientras hay procesos en segundo plano.
- `make ci-nucleo`, `github_check.py` y `make test-rapido`.
