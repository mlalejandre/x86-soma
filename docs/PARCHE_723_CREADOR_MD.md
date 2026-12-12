# Parche 723 — Crear juegos de Mega Drive en Python, con la IA

Marcador: `SOMA_723_CREADOR_MD`

Desde la Juegoteca se puede crear un juego de Mega Drive y pedírselo a la IA del Programador. El juego no se escribe en
ensamblador: es un archivo `.py` con un Python sencillo (`from megadrive import *`). Consolas lo compila al abrirlo y lo juega
como cualquier ROM, en su proceso de ring 3.

## Para el usuario

- **Crear juego** (icono de varita, abajo en la barra lateral de la Juegoteca) crea `/usuario/roms/megadrive/mi_juego.py`, con un
  juego de ejemplo que ya funciona (ESTRELLAS: una nave recoge estrellas). Si ya existe, crea `mi_juego_2.py` y así. Después lo
  abre en el Programador.
- En el Programador se le pide a la IA el juego que se quiera («un juego de naves con enemigos que bajan»), o se edita a mano.
  **Ejecutar** lo abre en Consolas, no en Python.
- Los juegos `.py` aparecen en la Juegoteca como los demás. Su ficha tiene además el botón **Editar**, que lo vuelve a abrir en el
  Programador.
- Si el juego no compila, Consolas no arranca y dice la línea y el motivo: «Tu juego en Python tiene un fallo, en la línea 3:
  no conozco 'z'».
- Órdenes:
  - `megadrive crea [nombre]`: crea el juego y lo abre en el Programador;
  - `megadrive crea ayuda`: muestra el lenguaje;
  - `megadrive comprueba <ruta.py>`: lo compila sin jugar.

## El lenguaje

La referencia completa está en `src/apps/mdpy_ref.c` (`MDPY_REFERENCIA`). Es lo que lee la IA y lo que enseña
`megadrive crea ayuda`. En resumen:

- **Es un subconjunto de Python:**
  - enteros de 32 bits, variables globales y de función, `global`;
  - `if`/`elif`/`else`, `while`, `for` sobre `range` o sobre una lista, `break`/`continue`;
  - `def` con hasta 8 datos y `return` (también recursión);
  - `and`/`or`/`not`, comparaciones encadenadas, todos los operadores enteros y `a, b = b, a`.
- **Listas fijas de enteros**, creadas fuera de las funciones: `[0] * 10` o `[1, 2, 3]`.
- **Se preparan al compilar:** `titulo("…")`, `paleta(p, [...])` e imágenes dibujadas con caracteres
  (`NAVE = imagen("""…""")`, donde `.` es transparente y `1`–`F` son colores).
- **Funciones de la consola:**

  | Para qué | Funciones |
  |---|---|
  | Cuadros y tiempo | `espera`, `cuadro` |
  | Sprites | `sprite`, `oculta` |
  | Fondo | `fondo`, `rellena`, `desplaza`, `fondo_color`, `color` |
  | Texto | `texto`, `numero`, `limpia` |
  | Mando | `mando` (con `ARRIBA`, …, `START`) |
  | Azar y choques | `azar`, `choca` |
  | Sonido | `sonido`, `ruido` |
  | Números | `abs`, `min`, `max`, `len` |

No hay decimales, `print`, clases ni diccionarios. Si se usan, el compilador lo dice con su línea y qué usar en su lugar.

## Cómo funciona

```
juego.py ──mdpy.c (compilador)──► bytecode + imágenes + paletas ──► ROM de Mega Drive (motor 68000 de 3 KB + datos)
```

### El compilador (`src/apps/mdpy.c`)

Lee el archivo en una pasada:
- **Léxico** con sangría (INDENT/DEDENT).
- **Expresiones** por precedencia.
- **Bytecode** de pila con 35 operaciones. Las llamadas a funciones definidas más abajo se resuelven al final.

Lo que se hace al compilar (`titulo`, `paleta`, `imagen`, las listas) va a tablas de la ROM. Las imágenes se convierten en
casillas de 8 × 8, en el orden de columnas que usan los sprites de la Mega Drive.

La ROM sale con la cabecera de Sega, el título, la suma de comprobación y un tamaño múltiplo de 64 KB. Un fallo devuelve la línea
y un mensaje en español. Nunca se escribe fuera de los búferes: lo comprueba la prueba de fuzz con ASan.

### El motor (`src/apps/mdpy_motor.s`)

Es ensamblador 68000. `tools/mdpy_motor_hace.py` lo ensambla con binutils y lo genera en `mdpy_motor.h`, que va dentro del
compilador, así que el núcleo no necesita ensamblador.

El motor hace lo siguiente:
- **Arranque:** prepara el VDP, la fuente (la de SOMA), las paletas, las casillas y los valores iniciales de las listas.
- **Bytecode:** lo ejecuta con una máquina de pila.
- **En cada interrupción V:** envía los sprites por DMA desde la RAM, el desplazamiento y los sonidos del PSG.
- **Errores:** si el programa falla (división por cero o pila llena), pinta un aviso en la pantalla en lugar de colgarse.

**Mapa de la RAM:**

| Desde | Qué guarda |
|---|---|
| `0xFF0000` | Variables |
| `0xFF4000` | Listas |
| `0xFFD000` | Pila de la máquina (crece hacia abajo) |
| `0xFFD000` | Tabla de sprites (crece hacia arriba) |
| `0xFFD400` | Estado del motor |

### Dónde se ejecuta

- **x86:** el núcleo no compila nada.
  - **Jugar:** `emusvc` (ring 3) recibe el `.py`, lo compila en `md_e_carga` y lo juega con el emulador de siempre. Si falla,
    `md_no_juega` da el texto con la línea.
  - **Comprobar** (`megadrive comprueba` y el Programador): se lanza un `emusvc` aparte, «consolas-py», que solo compila y
    devuelve el fallo por su región compartida.
- **AArch64:** el emulador va en el núcleo, como antes, y el compilador con él.

### El Programador

Hay un lenguaje nuevo, `CC_LANG_MD`. Un `.py` dentro de una carpeta `megadrive`, o que importa `megadrive`, se trabaja con él:

- **Lo que recibe la IA:** la referencia y el ejemplo de la Mega Drive, en lugar de los de `soma.win`.
- **La verificación** rechaza `print`, `pygame` y `win`, y exige el `import` y la llamada a `espera()`.
- **Compilar** usa `md_py_comprueba`. El fallo sale con el formato de Python (`File "juego.py", line N`) para que la reparación
  reciba la línea con su contexto.
- **Pistas propias:** nombre desconocido, solo enteros, sangría, listas e imágenes.

## Pruebas

- **`test_mdpy_723`** (58 comprobaciones). Compila programas y los ejecuta en la Mega Drive de SOMA:
  - la aritmética, con negativos y 32 bits, y las comparaciones;
  - los bucles, las funciones (también recursión), `global`, las listas y el intercambio de variables;
  - el ejemplo: escribe, la nave se mueve con el mando y el motor no se detiene en 600 cuadros;
  - diez fallos de compilación, con su línea y su motivo;
  - 3000 programas estropeados con ASan.
- **`test_coder_md_723`** (11). El Programador, con una IA falsa y el compilador de verdad:
  - la IA recibe la referencia de la Mega Drive;
  - un fallo llega a la reparación con su línea y su pista, y se guarda el juego arreglado, que es una ROM;
  - un juego con `pygame` no se da por bueno.
- **`test_mdapp_372`** (+13):
  - «Crear juego» crea el archivo y lo abre en el Programador; otro no pisa al primero;
  - el `.py` se juega y escribe sus PUNTOS;
  - un `.py` roto dice la línea;
  - `megadrive comprueba` y `megadrive crea`.
  - Captura: `06q_juego_python`.
- **`prueba_consolas_577`** (QEMU, x86): el ejemplo `.py` se compila y se juega en el proceso de ring 3, en el núcleo
  secundario. Guardar, cargar y parar funcionan, y `megadrive comprueba` contesta «compila».
