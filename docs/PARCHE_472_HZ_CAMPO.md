# Parche 472 · Horizonte (H04): el campo «¿Qué quieres hacer?» e Inicio

Con Horizonte encendido (`escritorio horizonte on`), la **tecla Windows** (u Option en el Mac) y el **campo de la barra**
abren Inicio. Al arrancar con Horizonte encendido y sin ventanas, Inicio se abre solo, una vez. Con Horizonte apagado, la tecla
Windows hace lo de siempre.

```
              (orbe)
       Hola. ¿Qué quieres hacer?
 [ Escríbelo con tus palabras, o elige abajo ]
 [Escribir] [Internet] [Correo y contactos] [Mis cosas]
 [Música y vídeo] [Crear] [Aprender] [El equipo]
 Ver todas las aplicaciones   ¿Primera vez? Te lo enseño en 2 minutos
```

## Escribir

Lo escrito se busca en el **catálogo** (`horizonte_catalogo.h`): una entrada por icono del escritorio con su nombre en
castellano, alias (el nombre de antes, nombres en inglés y los de otros sistemas: «word», «excel», «chrome», «finder»...) y
verbos («escribir», «calcular», «jugar»). Sin IA, sin memoria dinámica y siempre en el mismo orden. Tolera mayúsculas, acentos,
signos y una errata en palabras de cinco letras o más; las palabras de una o dos letras no cuentan.

Las filas, en este orden:

1. Las aplicaciones que coinciden **claramente** (su nombre, o el principio de su nombre o de un alias; con una frase, solo su
   nombre o un alias exacto).
2. **Preguntárselo a SOMA**: la misión del orbe de siempre (`submit_global_agent_prompt`). Si nada coincide claramente, es la
   primera fila: un texto que no es una aplicación va a SOMA con Intro, igual que al escribir en el orbe.
3. Las coincidencias débiles.
4. **Abrir Mis archivos** (en `/usuario`, para buscarlo uno mismo: el gestor no busca solo y no se promete lo contrario).
5. **Buscar en Internet** (la misma búsqueda que usa el navegador con el texto libre).

Con `>` delante, la única fila es **Ejecutar en el Terminal** (`gui_terminal_run`: la misma vía que usa el programador, con
sus mismas autorizaciones). Cada aplicación muestra a la derecha su **orden de consola** cuando existe (la prueba comprueba que
existe de verdad).

Lo que ya estaba escrito en el orbe pasa al campo. El **dictado** (mantener Alt) escribe en el campo.

## Sin texto

Ocho categorías con palabras corrientes; cada una lista sus aplicaciones (una aplicación puede estar en varias). «Ver todas las
aplicaciones» abre la órbita de iconos de siempre (o el orbe al frente, con ventanas). «¿Primera vez?» abre un **recorrido de
cinco tarjetas** (la barra, lo abierto, apartar, SOMA, si te pierdes) que se puede saltar.

## Teclado y ratón

Flechas o Tab para elegir, Intro para abrir, Retroceso para borrar, Esc borra el texto, luego sale de la categoría y luego
cierra. Clic en una fila o categoría; clic fuera, cerrar. El Esc que cierra Inicio no llega a la ventana de debajo (se ignoran
los Esc durante 250 ms). Inicio se cierra solo si otro hilo pide algo al escritorio (una orden, la prueba, un cambio de
resolución, el Terminal).

## Para la consola

```
escritorio buscar TEXTO    lo que propondría el campo, con la puntuación y la orden de cada aplicación
```

En la consola, `>` es una redirección de la shell; en el campo, es «al Terminal».

## Archivos

| Archivo | Cambio |
|---|---|
| `src/ui/horizonte_catalogo.h` (nuevo) | Catálogo, normalización, puntuación, búsqueda y detección de `>`. |
| `src/ui/gui_horizonte.c` | Inicio (filas, categorías, acciones), recorrido, el dictado y las peticiones de otros hilos en las superficies, el Esc que no se cuela. |
| `src/ui/gui.c` | Con Horizonte, la tecla Windows y el campo abren Inicio; Inicio al arrancar; el Esc tras cerrar una superficie. |
| `src/agent/shell_apps.c` | `escritorio buscar`. |
| `tests/test_hz_catalogo_472.c`, `tests/test_hz_catalogo_472.py` (nuevos) | Búsqueda (anfitrión) y catálogo frente a la tabla del escritorio y a las órdenes de la shell. |
| `tools/hz_recorrido.py` | Escenario `campo`. |
| `Makefile`, `README.md` | Las pruebas y la sección de Horizonte. |

## Pruebas

| Prueba | Resultado |
|---|---|
| `test_hz_catalogo_472` (ASan/UBSan): normalización, 36 nombres propios, 33 consultas típicas con erratas, preguntas que no son aplicaciones, vacíos, solo signos, una letra, 20 repeticiones estables, 20 000 consultas al azar y una de 4000 bytes | PASS |
| `test_hz_catalogo_472.py`: mismas claves y orden que `her_dock_items`; cada orden mostrada existe en la shell | PASS |
| Escenario `campo` y el resto de `make hz-check` (ventanas, rendimiento, orbe, todas, barra) | PASS |
| En QEMU con teclado y ratón: tecla Windows → Inicio; «calcu» → Calculadora la primera e Intro la abre; una pregunta → SOMA la primera; categoría «Escribir»; recorrido; clic fuera cierra; Inicio solo al arrancar (mismo disco, dos arranques) | PASS |
| `make WERROR=1` y `make ARCH=aarch64 WERROR=1` | sin avisos |

Lo que no se ha podido probar en QEMU: escribir `>` (la tecla `<>` del teclado español no llega desde el monitor de QEMU). La
detección de `>` está probada en el anfitrión y la acción usa la vía que ya existía.

## Cómo se quita

`python3 parche_472_hz_campo.py --revertir` y `make`.
