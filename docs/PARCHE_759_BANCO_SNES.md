# Parche 759: medir antes de arreglar (Super Nintendo, sonido y modos de imagen)

Marcador: `SOMA_759_BANCO_SNES`.

Primer paso del plan para que la Super Nintendo vaya fina: medir dónde se va el tiempo antes de tocar nada. El autor nota tirones
en la Super Nintendo que mejoran mucho al quitar el sonido, y que el modo CRT (y los demás modos de imagen) los empeora. Este
parche no cambia cómo se juega: añade las herramientas para medirlo y deja aquí lo que dicen.

## Lo que se añade

- **`tests/snes_banco_759.py`**: una ROM de Super Nintendo «pesada», parecida en carga a un juego de verdad. Tiene tres planos
  llenos que se desplazan, 128 sprites de 16×16 que se mueven (la OAM por DMA en cada NMI), suma de colores y una HDMA. La CPU no
  duerme nunca, y el SPC700 toca las 8 voces a la vez con eco y filtro FIR mientras da vueltas como un controlador de música. La
  ROM de la prueba 380 apenas pinta un bloque y la CPU duerme con `WAI`, así que no sirve para medir.
- **`tests/banco_emu_759.c`** y **`make banco-emu`**: milisegundos por cuadro de la Super Nintendo (con y sin sacar el sonido) y
  de cada modo de imagen a 768×672, 1024×896 y 1280×960. Usa el código de verdad, compilado como en el proceso de la partida
  (`emusvc`: `-O2 -march=x86-64 -mgeneral-regs-only`, sin SSE). `BANCO_ROM=juego.sfc` mide un juego. Con
  `valgrind --tool=callgrind build/banco/banco_emu_759 perfil ROM 120` se obtiene el reparto por función.
  En `make test` solo se comprueba que la ROM hace lo que debe (`banco_emu_759 comprueba`).
- **`megadrive medir`** (`src/apps/emu_medida.c`, puro, con su prueba `tests/test_emu_medida_759.c`). Mide mientras se juega en
  SOMA, sin pausa y con la ventana delante. La primera vez empieza a medir; la segunda da el informe y lo guarda en
  `/usuario/medida_consolas.txt`. El informe dice:
  - los cuadros emulados, dibujados y sin dibujar, y cuántas veces el bucle decidió «vamos tarde»;
  - cada cuánto llega un cuadro a la ventana, que es lo que se ve: mediana, p95, peor, **tirones** (más de 25 ms: en una
    pantalla de 60 Hz, un cuadro repetido) y **seguidos** (menos de 8 ms: uno que no llegó a verse), también por minuto;
  - lo que tarda emular un cuadro y aplicarle el modo de imagen, medido con el contador del procesador dentro del proceso
    (`emu_ctl.t_emu` y `t_fil`, `EMU_VERSION` 7), y el viaje entero (pedirlo y tenerlo copiado);
  - con sonido: el sonido por delante de lo que suena (la cola más lo ya colocado en la tarjeta,
    `audio_sys_por_delante_ms()`), las esperas a la tarjeta y los cortes.
- `tests/prueba_consolas_577.py` juega la ROM del banco en QEMU con la imagen CRT y comprueba el informe.

## Lo que dicen los números

Medido en el anfitrión de desarrollo (Xeon a 2,1 GHz, más lento que el T480s) con la ROM del banco:

| | ms por cuadro (media) |
|---|---:|
| Emular un cuadro de Super Nintendo, sacando el sonido | 3,9 |
| Lo mismo sin sacar el sonido | 4,0 |
| Nítida / Líneas / LCD / Píxel art a 1280×960 | 0,5 / 1,0 / 1,5 / 1,1 |
| Suave a 1280×960 | 3,0 |
| **CRT** a 768×672 / 1024×896 / 1280×960 | **4,9 / 8,5 / 12,1** |

Reparto de un cuadro (callgrind, instrucciones):

| | % |
|---|---:|
| La imagen (`pinta_bg` 53 %, `pinta_fila` 31 %) | 85 |
| El sonido entero (SPC700, DSP, BRR, temporizadores) | 6 |
| La CPU 65816 y el bus | 6 |

Conclusiones:

1. **Emular la Super Nintendo cabe con holgura**: unos 4 ms de los 16,7 de cada cuadro, aun con la ROM pesada y en un procesador
   más lento que el T480s. **El sonido no cuesta casi nada de emular** (6 %), y quitarlo no ahorra emulación: el chip de sonido
   se emula igual y solo se tiran sus muestras.
2. Así que, si con sonido va peor, no es por el coste del sonido, sino **por cómo se marca el ritmo**. Sin sonido, cada cuadro
   sale cuando toca por el reloj. Con sonido, el bucle de la partida (`emu_hilo` en `md_app.c`) emula un cuadro cada vez que la
   cola de la partida baja de 60 ms. Pero esa cola la vacía el hilo `audiod` a saltos de 4 ms hacia los ~170 ms ya colocados en
   la tarjeta, así que los cuadros salen a intervalos de 16 o 20 ms y no cuadran con los refrescos de la pantalla. Un modelo
   sencillo de ese bucle da unas dos veces más cuadros repetidos o perdidos en pantalla con sonido que sin él, aunque el contador
   siga marcando 60. Además, el sonido va con unos 230 ms de retraso. **Esto es lo que tiene que confirmar `megadrive medir` en
   el T480s.**
3. **El CRT es el problema de los modos de imagen**: 12 ms a 1280×960, unas 8 veces lo que cuestan los demás. Sumado a emular,
   pasa de los 16,7 ms en un procesador lento, y el proceso los hace uno detrás de otro en el mismo núcleo. Suave le sigue, a 3 ms.
4. Lo que más cuesta de emular es la imagen de la consola, no el sonido ni la CPU: si hiciera falta ganar más, por ahí (como el
   VDP de la Mega Drive en el 718).

## Cómo medir en el T480s

```
megadrive medir
```

Juega al menos 30 segundos (la ventana de Consolas delante) y vuelve a escribir `megadrive medir`. Lo útil es comparar el mismo
juego cuatro veces: con sonido y sin él, y con imagen Nítida y CRT. El informe queda en `/usuario/medida_consolas.txt`.

## El plan que sigue

- **761 — el ritmo con sonido.** Que el reloj marque siempre el ritmo, como sin sonido, y que la cola se mantenga estable
  ajustando unas décimas por ciento la frecuencia del remuestreo según lo llena que esté (lo que hacen bsnes y RetroArch: no se
  oye). Solo se saltaría el dibujo si la emulación de verdad no llega, la partida no esperaría nunca a la tarjeta, y el retraso
  del sonido bajaría de ~230 ms a unos 60.
- **762 — los modos de imagen.** El CRT con todo lo que no depende del juego precalculado por tamaño y sin ramas. El filtro,
  fuera del tiempo del cuadro: en otro núcleo, mientras se emula el siguiente. Sin la copia de la imagen sin filtrar cuando hay
  filtro. Una prueba que compare el resultado nuevo con el actual punto a punto, idéntico, en todos los modos y tamaños.
- **763 — la imagen de la Super Nintendo** (`pinta_bg`, `pinta_fila`), solo si `megadrive medir` dice que hace falta.

## Pruebas

- `tests/test_emu_medida_759.c` (en `make test`): cuadros, huecos, tirones por minuto, costes, sonido y cortes. Una pausa no
  cuenta como tirón, el contador de la tarjeta no resta al reabrir, el informe es correcto y se corta sin salirse.
- `banco_emu_759 comprueba` (en `make test`): la ROM del banco no deja de dar NMI, las 8 voces suenan todo el rato con eco, sale
  sonido a 48 kHz y la imagen tiene muchos colores y se mueve.
- `tests/prueba_consolas_577.py` (QEMU): la ROM del banco se juega en ring 3 y `megadrive medir` da el informe con el CRT.
- `test_mdapp_372`, `test_snes_380`, `test_nes_379`, `test_filtro_695`, `test_coder_md_723` y `fuzz_consolas_571` siguen igual.
