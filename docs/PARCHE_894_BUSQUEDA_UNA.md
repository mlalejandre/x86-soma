# Parche 894 — La búsqueda de ROM la publica un solo hilo, y la Juegoteca no se rehace cada segundo

<!-- SOMA_894_BUSQUEDA_UNA -->

Cuarto de la serie de la búsqueda de ROM. Al probar el 893 con una colección como la del autor (15.000 ROM en 25 carpetas, con
la ventana de Consolas abierta y buscando con `megadrive roms buscar`), **el sistema cayó**. Primero la lista salió con
«-268377405 juegos» y después vino un fallo de página en `lib_tick`.

**Importante si ya aplicaste el 893:** mientras no tengas este parche, no busques desde la Terminal con Consolas abierta. Con el
botón «Buscar ROM» de la ventana no pasa.

## Qué pasaba

Al acabar la búsqueda, `lib_tick` publica la lista (la pasa a la biblioteca y libera la de la búsqueda). Lo llaman dos hilos:

- el de la ventana de Consolas, en cada tick;
- la orden de la Terminal, que espera a que acabe la búsqueda.

Si los dos llegaban a la vez, los dos publicaban la misma lista y uno la liberaba mientras el otro la leía. Era así desde el 732,
pero la búsqueda tardaba minutos y casi nunca coincidían. Con el 893 tarda segundos, y coincidían.

## El arreglo

- **`lib_tick` lo hace un solo hilo cada vez.** Si otro ya está dentro, vuelve sin hacer nada.
- **Empezar una búsqueda (`lib_busca`), también.**
- **La orden de la Terminal**, si la ventana está publicando, espera a que acabe antes de decir cuántos juegos hay.

Además, mientras se busca, **las fichas de la Juegoteca** (el catálogo y todas tus ROM, ordenadas) se rehacen **como mucho cada
4 s**. Antes era cada segundo, cada vez que llegaban ROM nuevas, y con 15.000 ROM eso eran hasta 160 ms del escritorio en QEMU.
Las primeras 300 se ven llegar como antes, y al acabar se rehace todo.

## Medido (QEMU, `tests/prueba_buscar_roms_894.py`)

15.000 ROM de Mega Drive en 25 carpetas, una carátula de cada diez, con Consolas abierta:

| | 893 | **894** |
|---|---|---|
| resultado | el sistema cae | **15.000 juegos** |
| la búsqueda | — | **16,5 s** |
| el escritorio mientras busca: la vuelta más larga | — | 230 ms (6 de 1.025 vueltas de 100 ms o más) |

Las vueltas lentas que quedan, bajo emulación (en el portátil serán bastante menos), son las de pintar Consolas y rehacer las
fichas cuando llega la lista. Ningún hilo interactivo esperó el cerrojo de las unidades más de 1,4 ms.

## Pruebas

`tests/prueba_buscar_roms_894.py [imagen] [ROM]` (nueva, QEMU, unos 6 minutos) comprueba que:

- el sistema no cae;
- la lista tiene las 15.000 ROM;
- la búsqueda tarda menos de 120 s;
- el escritorio no se para más de 1 s;
- ningún hilo interactivo espera el cerrojo de las unidades más de 100 ms.

Con el 893 sin este parche, la prueba falla: la lista sale con -268377405 juegos.
