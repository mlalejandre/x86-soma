# SOMA_1108_RAFAGAS - lo que frenaba la carga en el T480s: esperas al nucleo 0 y paquetes tirados

El informe de `navegador diagnostico` hecho en el T480s decia dos cosas que en el banco no se veian: el motor web iba 2,5 veces mas lento, y en casi cada web habia un nombre que
tardaba 0,7 s y una conexion que tardaba 1 s (justo lo que se tarda en repetir algo que se ha perdido).

## El motor esperaba al escritorio

El navegador corre en un nucleo propio, pero la memoria nueva se la da el nucleo 0, que es el del escritorio y no se interrumpe: cada peticion espera a que termine lo que este haciendo.
Se servian 16 paginas hacia delante en cada una, y el monton del navegador no crece asi (pilas hacia atras, bloques que se estrenan por la segunda pagina). La portada de El Mundo hacia
**8016 esperas**. Ahora se sirve el tramo entero de 512 KiB (1 MiB si va seguido): **329**.

En QEMU con 4 nucleos, la misma portada grabada, a 30 ms de distancia:

| | antes | ahora |
|---|---|---|
| espera por memoria | 21 s | 0,9 s |
| se empieza a ver | 3,4 s | 1,3 s |
| carga completa | mas de 29 s | 13,6 s |

(QEMU va unas quince veces mas lento que el equipo; lo que cuenta es la proporcion.)

## La WiFi tiraba tramas

El controlador solo admitia 28 tramas a la vez en la tarjeta y **tiraba las demas**. Al abrir una web salen de golpe decenas de saludos, nombres y peticiones. Ahora caben 124 y, si se llena,
se espera a que la tarjeta suelte sitio (20 ms como mucho).

Y cuando algo se pierde de verdad se nota menos:

- Conexiones: el saludo se repite a los 0,3 s, 1,3 s y 3,3 s (antes 1, 3 y 6). Chrome abre otra de reserva a los 0,25 s.
- Nombres: a los 0,25, 0,75, 1,75 y 3,25 s (antes 0,7 y 2,1).
- La primera respuesta perdida de una conexion ya no espera 1 s: el tiempo se calcula con lo que tardo el saludo.

## El informe dice mas

`navegador diagnostico` anade por cada web: lo que hubo que repetir (saludos, datos y nombres), las tramas que no cupieron en la WiFi, cuanto ha esperado el motor al nucleo 0 (por paginas y
por llamadas) y a que velocidad real iba su nucleo.

## Pruebas

- `tests/test_red_1101.c`: 247 comprobaciones; un saludo perdido cuesta menos de 0,4 s y un nombre perdido tambien.
- `sbx test` dentro de SOMA, con 4 nucleos: bien (los hilos que llenan memoria nueva piden 25 veces en vez de 192).
- El Mundo, Marca e Idealo grabadas, dentro de SOMA.

## Limites

- La cola de la WiFi solo se puede comprobar en el equipo: QEMU no emula esa tarjeta.
