# NeoScript

<!-- SOMA_1409_NEOSCRIPT -->

El lenguaje para hacer juegos de Neo Geo en SOMA. Se escribe como Python y se compila a código del 68000. En el cartucho no va ningún
intérprete: solo lo que escribes y lo que uses del motor. En `salida/generado.asm` queda el ensamblador que ha salido de cada línea.

```
import motor

vidas: u8 = 3

def principal():
    while True:
        espera_cuadro()
        if mando & BOTON_A:
            vidas -= 1
```

El juego empieza en `principal()`. Lo de dentro de un bloque va con espacios delante, y `#` empieza un comentario.

## Los tipos

| Tipo | Qué guarda |
|---|---|
| `u8`, `u16`, `u32` | Enteros sin signo de 8, 16 y 32 bits |
| `i8`, `i16`, `i32` | Enteros con signo |
| `fix` | Un número con decimales, de -32768 a 32767, con 16 bits de fracción |
| `bool` | `True` o `False` |
| `ptr[T]` | La dirección de un `T` |
| `T[n]`, `T[n][m]` | Una tabla |
| `func(T, T) -> T` | Una función, para guardarla y llamarla luego |

Una variable de dentro de una función toma el tipo de lo primero que se le da: `x = 5` es `i16`, `x = 1.5` es `fix`. Para otro tipo,
`x: u8 = 5`.

En las cuentas:

- Los bytes se suman y se restan en 16 bits; los números de 16 bits, en 16. Si el resultado no cabe, da la vuelta.
- Multiplicar dos números de 16 bits da uno de 32, así que no se pierde nada.
- Al mezclar 16 bits con signo y sin él, se calcula en 32.
- `//` y `%` redondean hacia abajo, como en Python. Dividir o multiplicar por 2, 4, 8... cuesta muy poco; por lo demás, dividir es lo más
  lento que hay.
- `/` es para `fix`. Pasar un entero a `fix` se hace solo; al revés, con `int(x)`.
- Guardar un número en un tipo más pequeño se queda con sus bits bajos. `u8(x)`, `i16(x)` y los demás lo hacen a mano.

## Los textos

`"Puñetazo"` se escribe tal cual, con sus tildes y su eñe: el compilador las pasa a las letras de la consola (las de la página 437: las minúsculas con tilde,
`ñ`, `Ñ`, `É`, `ü`, `¿` y `¡`; las mayúsculas que no tiene salen sin tilde). `"\xDB"` es la letra número 219, y `"\n"` un salto.

## Variables, tablas y constantes

```
vidas: u8 = 3                       # en la memoria del juego
VELOCIDAD = 2                       # todo en mayúsculas: una constante, no ocupa
balas: Bala[32]
salto: const i8[4] = [-8, -6, -3, -1]           # const: en el cartucho
onda: const i16[64] = [int(sen(i * 4) * 30) for i in range(64)]   # calculada al compilar
mapa: const u8[] = archivo("niveles/mapa.bin")
heroe = imagen("graficos/heroe.png")            # el número de su primera casilla
colores: const u16[16] = paleta("graficos/heroe.png")
VRAM_DIR: u16 at 0x3C0000                       # una dirección de la consola, como variable
```

Dentro de una función, dar valor a un nombre que ya existe fuera cambia el de fuera. El motor no ve tus nombres: puedes llamar `fila` o `marca` a una
variable tuya aunque él use esos nombres por dentro.

```
struct Bala:
    x: fix, y: fix
    viva: u8

enum Estado: QUIETO, ANDA, SALTA

def dispara(x: i16, y: i16):
    for b in balas:
        if not b.viva:
            b.viva = 1
            b.x = x
            b.y = y
            return
```

Una estructura se pasa siempre por su dirección: cambiar `b.x` cambia la bala de la tabla. `balas[1] = balas[0]` copia la bala entera.
`b.mueve(3)` es lo mismo que `mueve(b, 3)`.

## Órdenes

`if`, `elif`, `else`, `while`, `break`, `continue`, `return` y `pass`, como en Python. Además:

- `for i in range(10)`, `for b in balas`, `for i, b in enumerate(balas)`.
- `match estado:` con `case ANDA:`, `case 1 | 2:` y `case _:`.
- `a if condición else b`, `and`, `or`, `not`, y comparaciones seguidas: `0 <= x < 320`.

Recorrer una tabla con `for b in balas` es la forma más rápida.

## Lo que trae el lenguaje

| Función | Da |
|---|---|
| `abs(x)`, `min(a, b)`, `max(a, b)` | Lo de siempre |
| `len(tabla)`, `sizeof(Tipo)` | Cuántos elementos; cuántos bytes |
| `int(f)` | Un `fix` sin decimales |
| `bits(f)`, `de_bits(n)` | Los 32 bits de un `fix`, y al revés |
| `alto(x)`, `bajo(x)` | Los 16 bits altos o bajos |
| `ord("A")` | El número de una letra |
| `color(r, g, b)` | Un color de la consola, con cada uno de 0 a 31 |
| `sen(a)`, `cos(a)`, `raiz(x)` | Solo con números fijos, para hacer tablas. La vuelta entera son 256 |
| `imagen("x.png")`, `letras("x.png")` | La primera casilla de un gráfico de sprites o de la capa fija |
| `paleta("x.png")`, `archivo("x.bin")` | La dirección de sus colores o de sus bytes |
| `voz("x.bin")`, `voz_b("x.bin")` | La primera página de una voz ya convertida |
| `ancho`, `altura`, `casillas`, `tamano`, `existe` | Lo que mide un archivo |
| `banco(tabla)` | En qué banco está |

## Hasta el fondo

```
@inline                             # se copia donde se llama: sin el coste de llamar
def suma(a: i16, b: i16) -> i16:
    return a + b

@interrupcion                       # guarda todos los registros y acaba en rte
def linea():
    COLOR_FONDO = 0

@banco(2)                           # en el banco 2 del programa
textos: const u8[] = archivo("textos.bin")

def suma_rapida(a: i16, b: i16) -> i16:
    r = 0
    asm:
        move.w  {a},d0              ; {x} es donde esté x: un registro o la pila
        add.w   {b},d0
        move.w  d0,{r}
    return r

extern def pinta(dir: u16, datos: ptr[u16])     # una rutina escrita en ensamblador
include "codigo/pinta.asm"
```

En `asm` se pueden usar `d0`, `d1`, `d2`, `a0` y `a1` sin más. Si aparece otro registro, la función lo guarda y lo devuelve como estaba.

Una función recibe los tres primeros números en `d0`, `d1` y `d2`, los dos primeros punteros en `a0` y `a1`, y el resto en la pila, de cuatro en
cuatro bytes. Devuelve en `d0`, o en `a0` si es un puntero. Conserva `d3` a `d7` y `a2` a `a6`.

Lo que no se usa no va al cartucho. Con `depura: si` en `proyecto.txt`, la constante `DEPURA` vale `True`.
