# Parche 904 — Leer el barrido de la pantalla en el ThinkPad

<!-- SOMA_904_LEER_BARRIDO -->

El 903 midió en el T480s y dijo, en las dos pruebas: `panel: no se puede leer el barrido (ninguna tuberia activa)`. Es decir, **el
volcado sin desgarro del 885 nunca se ha usado en ese portátil**: al arrancar, `barrido_init` miraba el bit de activa de `PIPECONF`
(registros de la gráfica Intel) en las tres tuberías, no veía ninguna activa y se rendía. Por eso el 885 «no se logró». También explica
que «el escritorio esperando al retrazado» saliera siempre a 0 ms: tampoco hay otra sincronización.

Lo que falta en este portátil no se puede adivinar desde aquí (QEMU no tiene barrido), así que el parche hace tres cosas:

1. **Detección que no depende de `PIPECONF`.** Si ninguna tuberia marca activa, se leen las tres lineas `PIPEDSL` durante 25 ms y
   se elige la que avanza (un rango de más de 200 líneas: una tubería encendida barre sola). La altura activa es la de la pantalla
   (`PIPESRC` tampoco es de fiar si `PIPECONF` miente). Después se calibra como siempre: si no da vueltas como un panel, no se usa.
2. **Reintento al empezar a jugar.** Al arrancar el sistema la gráfica puede no estar aún como luego; `fb_sincro` vuelve a probar al
   empezar una partida (tres veces como mucho; cada una mira unos 60 ms). También con `pantalla barrido reintenta`.
3. **`pantalla barrido`: los registros tal como están.** Gráfica y BAR0, estado de energía de la pantalla (`DC_STATE_EN` y los pozos
   de energía, que si están apagados hacen que los registros lean 0), y por tuberia `CONF`, `SRC`, `HTOTAL`, `VTOTAL`, el control del
   plano 1, `DSL` y entre qué lineas se movió en 25 ms. Si el barrido sigue sin poder leerse, el motivo del informe de
   `megadrive medir` trae las lineas que se vieron y la orden para ver más.

## Qué hacer en el portátil

1. `pantalla barrido` con un juego en marcha y sin él: pasarme las dos salidas.
2. `megadrive medir` otra vez (jugando un minuto): ya debería traer el panel y los desgarros.

## Comprobado

`tests/test_barrido_904.c` (32 comprobaciones; panel simulado con reloj virtual y registros simulados): sin Intel, sin memoria, BAR0
de puertos o a cero, `soma.barrido=off` y sin poder proyectar (cada uno dice su motivo); `PIPECONF` activa como en el 885; con
`PIPECONF` a cero y una línea que se mueve (tuberias A, B y C, con las demás paradas o con valores raros); todo parado (el motivo
trae `A 0...0`); un temblor de tres líneas no vale; reintento (falla parado, acierta al moverse, ya en uso no recalibra); y el volcado
de registros en hexadecimal. Sin la detección por movimiento fallan 6; sin el reintento, 2; con una altura mala, 1.
