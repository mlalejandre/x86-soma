# Parche 1237: las fichas dicen qué sistema instalar en cada ordenador

<!-- SOMA_1237_QUE_INSTALAR -->

Va encima del 1236. El plan está en [SOMA_MAC.md](SOMA_MAC.md).

Va de la mano del [1236](PARCHE_1236_DISCO_DE_CADA_UNO.md): ahora que cada ordenador tiene su disco, falta saber qué meterle.

## Qué cambia

- La portada de las 20 fichas, y su hoja «Programas», llevan un recuadro, **«Qué instalarle»**: el sistema **recomendado**, otros que **también** valen y, si lo hay, el que **mejor no**. Cada uno con su año y su porqué.
- Al elegir un ordenador que aún no tiene disco duro, el aviso dice cuál le va.
- En la Terminal, `abrir somapc ficha 486` y `abrir somamac ficha plus` también lo dicen.

| | Recomendado |
|---|---|
| 8086, 286 | MS-DOS 5.0 |
| 386 | MS-DOS 6.22 y Windows 3.1 |
| 486 | MS-DOS 6.22 y Windows 3.11 |
| Pentium | Windows 95 |
| Pentium MMX | Windows 95 OSR2 |
| Plus, SE | Sistema 6.0.8 |
| Classic | Sistema 6.0.7 o 6.0.8 |
| IIcx | Sistema 7.1 |

## De dónde sale

De los requisitos de cada sistema y de la memoria que llevan los ordenadores de SOMA. Los de Windows 3.1, 3.11 y 95 están en sus artículos de la Wikipedia; hasta qué versión llega cada Mac, en EveryMac. Cuál es «el mejor» entre los que valen es una opinión, con el criterio de la época: el que llevaba la gente cuando ese ordenador estaba en su mejor momento. Se corrige en `src/apps/maq_fichas.txt` (las líneas que empiezan por `o:`).

**Es una recomendación histórica, no una lista de lo probado en SOMA.** En el equipo del autor han arrancado MS-DOS 6.22 (en todos los PC) y System 6 (en el IIcx). Windows y los demás están por probar.

## Pruebas

`test_fichas_1227`: todas las fichas tienen de dos a cuatro sistemas con su porqué, y caben en todos los tamaños de ventana.

## Archivos protegidos

No toca ninguno.
