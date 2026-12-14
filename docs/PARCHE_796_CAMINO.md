# Parche 796: el camino del cuadro

Marcador: `SOMA_796_CAMINO`. Segundo de la tanda contra los tirones de Consolas (después del ritmo, 795).

## Qué pasaba

En el T480s, `megadrive medir` decía que pedir un cuadro y tenerlo tardaba bastante más que emularlo y filtrarlo:

| | emular + modo de imagen | pedir el cuadro y tenerlo | se pierde por el camino | peor |
|---|---:|---:|---:|---:|
| Mega Drive, Suave | 3,8 ms | 6,4 ms | 2,5 ms | 35 ms |
| Super Nintendo, CRT | 8,7 ms | 13,0 ms | 4,3 ms | 65 ms |

El núcleo 0 es cooperativo: el hilo de la partida y el escritorio se turnan, y uno no avanza hasta que el otro cede. Lo que
retrasaba cada cuadro:

- **La espera al retrazado.** Para no enseñar medio cuadro, el escritorio espera al retrazado vertical leyendo el puerto de la VGA
  hasta 40.000 veces seguidas. En un equipo real cada lectura cuesta alrededor de un microsegundo: hasta 40 ms con el núcleo 0
  ocupado, sin que el hilo de la partida pudiera pedir el cuadro siguiente.
- **La ventana entera una vez por segundo.** Cuando cambiaba la cifra de fps de la barra, se pintaba la ventana entera (fondo,
  barra, textos e imagen) en lugar de solo la imagen.
- **La imagen ya filtrada se copiaba punto a punto.** Sale del proceso de la consola al tamaño exacto de la ventana, pero se
  pintaba con el escalado general, que calcula de qué punto sale cada uno.
- **Una copia que nadie leía.** Con modo de imagen, el proceso de la consola copiaba además la imagen sin filtrar.
- **La memoria del cartucho, en medio del ritmo.** Cada 3 s, si el juego la había cambiado, se escribía en el disco (en el
  T480s, el pendrive) desde el hilo de la partida, entre dos cuadros.
- **Esperas de 1 ms.** El hilo de la partida miraba cada milisegundo si el proceso había acabado el cuadro: lo veía hasta 1-2 ms
  después.

## Lo que cambia

- `fb_espera_retrazo` (fb.c) cede el turno cada 32 lecturas y no espera más de 20 ms, medidos con el contador del procesador.
- `megadrive medir` dice cuánto espera el escritorio al retrazado («el escritorio esperando al retrazado: media, peor»): así se
  sabe en el T480s si esa espera existe y cuánto cuesta.
- `md_app_render_rapido`: si solo cambió la cifra de fps o de saltos, se repinta la barra y la imagen. Sale igual punto a punto que
  pintando la ventana entera.
- `fb_blit_scale` (fb.c): a tamaño 1:1, fila a fila con `memcpy`. Es el caso de la imagen filtrada. Mismo resultado.
- `emusvc.c`: con modo de imagen ya no se copia la imagen sin filtrar a la región compartida.
- La memoria del cartucho: mientras se juega, el hilo de la partida solo la copia (y la marca limpia en la consola) y la escribe el
  hilo `consolas-sram`. Si falla, se reintenta la misma copia la vez siguiente. Las demás veces que se guarda (al parar, al
  reiniciar, al salir) sigue siendo en el momento, y siempre después de la que esté en curso, así que una copia vieja nunca pisa a
  una nueva.
- `r_orden`: un cuadro tarda casi lo mismo que el anterior. Hasta poco antes de eso, el hilo de la partida duerme a trozos de 1 ms.
  Desde ahí, y como mucho 2 ms de más, mira cediendo el turno, sin dormirse.

Lo que se espera ver en el T480s: «pedir el cuadro y tenerlo» casi igual a emular más el modo de imagen, y sin picos de 35 o 65 ms.

## Pruebas

- `test_mdapp_372` (+3): con otros fps no se pide la ventana entera; se repintan la barra y la imagen; y sale igual que pintando
  la ventana entera.
- `test_emu_medida_759` (+1): la espera al retrazado en el informe.
- `prueba_consolas_577` (QEMU): las consolas en ring 3 con y sin modo de imagen y `megadrive medir` con CRT.
