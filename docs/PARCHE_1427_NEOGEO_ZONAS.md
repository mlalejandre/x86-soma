# Parche 1427: zonas, «al pasar por aquí ocurre esto»

<!-- SOMA_1427_NEOGEO_ZONAS -->

Va encima del 1426. Hasta ahora, para que al llegar a un sitio apareciera el jefe o cambiara la música había que programarlo. Ahora se marca en el mapa.

## En el editor de niveles

La herramienta **Zonas** (Z): se arrastra en el mapa para marcar un sitio y se elige de una lista qué pasa cuando el jugador entra:

| Lo que pasa | En el archivo |
|---|---|
| Contar una escena (el nivel se para detrás) | `escena aviso` |
| Cambiar la música, o callarla | `musica jefe`, `musica no` |
| Que suene algo | `sonido puerta` |
| Que aparezca alguien, donde se pulse | `aparece jefe 900 120` |
| Dejar quieta la cámara, o soltarla | `camara quieta`, `camara libre` |
| Ir a otro nivel | `nivel cueva` |
| Llevarlo a otro sitio | `lleva 64 100` |
| Punto de control | `guarda` |
| Hacerle daño, o matarlo | `dano 1`, `mata` |
| Avisar a tu código | `avisa 3` |

Varias cosas en la misma zona, una vez o cada vez que se entra. La zona se mueve, se estira por la esquina y se quita con Supr o el botón derecho.

## En el archivo del nivel

```
zona 640 96 32 96: escena aviso
zona 800 0 16 224: aparece jefe 900 120; musica jefe; camara quieta
zona 1200 208 64 16 siempre: lleva 64 100
```

Lo que se escribe mal se dice con su línea: una escena que no existe, un `aparece` sin sitio, una acción que no hay.

## Para quien programa

`avisa N` llama a `al_zona(n)`, si se ha puesto: `al_zona = mi_funcion`, con `def mi_funcion(n: u8)`. Así una zona puede abrir una puerta, empezar una
cuenta atrás o lo que haga falta, sin tener que mirar en cada cuadro dónde está el jugador.

## Por dentro

- `struct Zona` y `Nivel.zonas`; `_zonas()` se llama en cada cuadro y no cuesta nada en los niveles que no tienen.
- Con la cámara quieta, los jugadores no salen de la pantalla.
- `nivel N` acaba el nivel sin el cartel de «superado»; también al probar un nivel suelto desde el estudio.
- Caben 64 cosas que pasan por nivel, y el editor deja marcar 32 zonas.

## Pruebas

`tests/test_ng_1427.c`: andando por un nivel, el aviso al código, alguien que aparece con la cámara quieta, la zona que devuelve al principio cada vez
y las de una sola vez que no se repiten; punto de control con daño; ir a otro nivel; la escena que para el nivel hasta que se lee; seis maneras de
escribirlo mal; y el editor: marcar, elegir, colocar, cambiar, mover, estirar, deshacer y quitar, sin perder las líneas que no entiende.

## Sin verificar

No está probado en una consola real.
