# El navegador: que responda siempre

<!-- SOMA_1333_DESGASTE -->

Línea de trabajo abierta el 30 de diciembre de 2026, tras los parches 1297 a 1332 (fluidez, JavaScript por instrucciones, atascos, pestañas, banco de la navegación autónoma). Hasta aquí el objetivo era que las webs cargasen y se vieran bien. Desde aquí, **que el navegador conteste siempre**: sin bloqueos, sin tramos sordos y sin ir a peor con las horas.

## De dónde se parte

Las 16 webs grabadas, con todo hasta el 1332, 1900x940, seis segundos, en la máquina de la sesión (`BANCO_MIDE=1`):

| Web | Tarea de JavaScript más larga | Peor pausa por recoger memoria | Colocar, la vez más larga | JavaScript |
|---|---|---|---|---|
| bbc.com | 638 ms | 46 ms | 71 ms | 288 MB |
| idealo.es | 604 ms | 48 ms | 55 ms | 74 MB |
| elcorteingles.es | 569 ms | 77 ms | 96 ms | 309 MB |
| aemet.es | 484 ms | 54 ms | 10 ms | 320 MB |
| youtube.com | 444 ms | 40 ms | 44 ms | 327 MB |
| correos.es | 348 ms | 62 ms | 74 ms | 151 MB |
| filmaffinity.com | 244 ms | 9 ms | 105 ms | 23 MB |
| marca.com | 213 ms | 33 ms | 68 ms | 68 MB |

Mientras dura una tarea la página no atiende al ratón ni al teclado. Un cuadro son 16 ms.

## Los pasos, del más rentable al más caro

| Paso | Qué | Estado |
|---|---|---|
| 1 | **Desgaste**: uso al azar durante horas, buscando caídas, cuelgues y memoria que no vuelve | empezado: [1333](PARCHE_1333_DESGASTE.md) y [1341](PARCHE_1341_AMEDIAS.md) |
| 2 | **Cien webs nuevas por el banco**, contando qué errores se repiten más | hecho: [1339](PARCHE_1339_CNN.md) y [1340](PARCHE_1340_ENCIMA.md). Ningún error de JavaScript del motor se repite; miradas una por una, los fallos que tenían están arreglados |
| 3 | **El ratón y el teclado primero**: quitar los tramos largos en que la página no atiende | empezado: [1342](PARCHE_1342_DETRAS.md). Entre script y script ya se atendía cada 25 ms; analizar los scripts en otro núcleo quitaría un 3 % y se aplaza |
| 4 | **Recoger memoria por partes**: ninguna pausa de más de un cuadro | hecho: [1343](PARCHE_1343_A_LA_VEZ.md). Se recoge en otros núcleos con la página en marcha; de 146 pausas de 16 ms o más en 98 webs quedan 13, la peor de 29 ms |
| 5 | **Menos memoria en JavaScript** | hecho: [1344](PARCHE_1344_MENOS_MEMORIA.md). Medido antes de empezar, lo que sobraba estaba en los objetos y no en los valores: un 21 % menos de JavaScript vivo en 98 webs. Los valores de 8 bytes (paso D1 de [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md)) darían cerca de un 10 % más y tocan 2.700 sitios: se aplazan |
| 6 | **Que una pestaña no moleste a las demás** (era: un proceso por pestaña) | hecho: [1345](PARCHE_1345_DEVUELVE.md). Cerrar una devuelve su memoria; lo demás ya estaba (984, 1327, 1332). Un proceso por pestaña no compensa: en un equipo de cuatro núcleos caben dos |

Aparte, a petición del autor: pinza de dos dedos en la pantalla táctil para ampliar y reducir: hecha en el [1334](PARCHE_1334_PINZA.md). Las cabeceras fijas, que se ampliaban pegadas a la esquina, se quedan atrás desde el [1335](PARCHE_1335_FIJOS.md). Con zoom todo crece igual desde el [1336](PARCHE_1336_ZOOM_ENTERO.md), y en las páginas largas la pinza ya no se va de sitio desde el [1337](PARCHE_1337_ANCLA.md). Los scripts miden y colocan bien con la página ampliada desde el [1338](PARCHE_1338_MEDIDAS.md).

## Cómo se busca un fallo de «a veces»

1. `python3 tools/banco_web/desgaste.py sitios.txt --san --semillas 1,2,3,4`: el motor suelto con ASan. Si falla, la semilla lo repite.
2. `python3 tests/prueba_desgaste_1333.py semilla pasos`: el navegador de verdad en QEMU (procesos, hilos, ventana). Aquí salió el bloqueo total del 1333, que en el motor suelto no existe.
3. `--queda` en el primero dice de quién es la memoria que no se devuelve.

Para el paso 1 queda: tandas más largas (300 pasos o más), con webs pesadas en QEMU, y con poca memoria (`BANCO_MB=600`, y QEMU con 1 GB), que es donde se desalojan pestañas.
