# El escritorio y la gráfica del T480s, medidos

<!-- SOMA_1611_BANCO_PORTATIL -->

Primer informe del ThinkPad T480s (`escritorio banco compara`, parche 1608), el 31 de diciembre de 2026: pantalla 1920x1080, con batería y sin cable de red. Son la referencia para los parches siguientes de [GRAFICA_PLAN.md](GRAFICA_PLAN.md).

## El escritorio

| Escena | Núcleo 0, antes | Núcleo 0, 1605 y 1606 | Consumo del procesador, antes | Después |
|---|---|---|---|---|
| Escritorio vacío | 0,2 % | 0,2 % | 3,3 W | 3,4 W |
| Una ventana quieta | 1,0 % | 1,0 % | 3,4 W | 3,4 W |
| Cinco ventanas quietas | 1,3 % | 1,2 % | 3,9 W | 4,6 W (1) |
| Puntero sobre la ventana de delante | 16,6 % | 16,2 % | 5,5 W | 6,2 W (1) |
| **Cinco ventanas translúcidas quietas** | **32,8 %** | **2,0 %** | **8,2 W** | **3,6 W** |
| Arrastrar una ventana | No vale (2) | No vale (2) | | |
| Arrastrar con transparencia | No vale (2) | No vale (2) | | |

(1) La red sin cable paraba el núcleo a ratos y ensució la medida: ver el [1609](PARCHE_1609_SIN_CABLE.md).
(2) El banco no llegó a arrastrar la ventana: ver el [1611](PARCHE_1611_BANCO_PORTATIL.md). Hay que repetirlas.

Lo que se saca de ahí:

- Con el escritorio opaco y quieto no queda casi nada que ganar: menos del 1,5 % de un núcleo.
- Recomponer la pantalla entera con cinco ventanas cuesta de 3,7 a 4,4 ms si son opacas, y de 10 a 11 si son translúcidas.
- Lo más caro que queda es **mover el puntero sobre ventanas translúcidas**: entre 9 y 11 W y del 39 al 50 % del núcleo 0 en la escena 7. Con más fotogramas pintados en la segunda pasada (431 contra 224), las dos no se pueden comparar.
- El ritmo de la batería no cambia de una escena a otra. Es una media lenta y no sirve para comparar.

## El escritorio, segunda medida

El 31 de diciembre de 2026 por la noche, con los 1609 a 1612, sin cable de red y con el puntero al 240 %. Ya valen las escenas de arrastre.

| Escena | Núcleo 0 trabajando | Consumo del procesador | Del ratón a la pantalla |
|---|---|---|---|
| Escritorio vacío | 1,6 % | 3,4 W | |
| Una ventana quieta | 3,3 % | 3,5 W | |
| Cinco ventanas quietas | 3,8 % | 3,6 W | |
| Puntero sobre la ventana de delante | 22,8 % | 6,1 W | Menos de 1 ms |
| Arrastrar una ventana | 20,6 % | 5,8 W | 13 ms |
| Cinco ventanas translúcidas quietas | 6,2 % | 4,0 W | |
| Arrastrar con transparencia | 27,3 % | 7,6 W | 10 ms |

Aquí el trabajo del núcleo 0 es el de todo el sistema, medido por el procesador. En la tabla de arriba era el del escritorio, que al arrastrar cuenta también el tiempo que pasa dormido esperando al panel (68 % en vez de 21).

- **El [1609](PARCHE_1609_SIN_CABLE.md) funciona**: con cinco ventanas quietas y la red sin cable, ningún fotograma de más de 50 ms. Antes, 6 en una pasada y 17 en la otra.
- El autor nota mejor el arrastre con `escritorio liso on` ([1610](PARCHE_1610_ARRASTRE_LISO.md)). A cambio se espera al panel, y de ahí los 13 ms. Con el cambio de búfer de la Intel no hace falta esperar.
- Archivos se pintó 822 veces en seis segundos de puntero: ver el [1613](PARCHE_1613_RATON_QUIETO.md).

## El escritorio con la gráfica

El 1 de enero de 2027, con los parches 1613 a 1620 y `escritorio banco intel`: batería al 88 %, pantalla 1920x1080, puntero al 240 %. La misma serie sin la gráfica y con ella (cambio de búfer y puntero).

| Escena | Consumo sin la gráfica | Con ella | Del ratón a la pantalla, sin y con |
|---|---|---|---|
| Escritorio vacío | 3,6 W | 3,3 W | |
| Una ventana quieta | 3,4 W | 3,4 W | |
| Cinco ventanas quietas | 3,4 W | 3,4 W | |
| Puntero sobre la ventana de delante | 5,0 W | 5,4 W | Menos de 1 ms las dos |
| Arrastrar una ventana | 5,7 W | **7,9 W** | 5 ms y **1 ms** |
| Cinco ventanas translúcidas quietas | 3,55 W | 3,5 W | |
| Arrastrar con transparencia | 7,0 W | **9,4 W** | 6 ms y **1 ms** |

- **Cambio de búfer**: en uso, 5115 fotogramas, ninguna espera y ningún punto distinto del dibujo. Ningún fotograma de más de 16 ms.
- **Puntero por hardware**: en uso. Al panel no le han faltado datos en ningún momento.
- **Plano escalado**: 322 fotogramas de 640x360 estirados a 1920x1080. El autor ve el tablero sin cortes, la raya entera y el marco en los bordes.
- **Motor de copias**: contesta en menos de 40 µs y pinta bien los 4096 puntos. **Motor 3D**: contesta en menos de 30 µs.
- **Lo que salió mal**: arrastrar gastaba más. SOMA copiaba 320 millones de puntos por segundo en vez de 65. Arreglado en el [1621](PARCHE_1621_TRES_MEMORIAS.md); falta volver a medirlo.

Con esto, lo que se ha visto bien se enciende de serie en esta gráfica desde el [1622](PARCHE_1622_INTEL_DE_SERIE.md).

## La gráfica

Intel UHD 620 (`0x5917`, revisión 07), generación 9. Panel eDP de 1920x1080 a 59,98 Hz en la tubería A.

| Qué | Cómo lo deja el firmware | Qué supone para la fase E |
|---|---|---|
| Memoria reservada | 32 MiB en `0x9a800000` | Caben dos pantallas de 8,3 MB y los punteros |
| Tabla de direcciones | 8 MiB, con la imagen en la dirección 0 | Falta saber si la segunda pantalla ya está en la tabla: lo dice la sonda desde el 1611 |
| Plano 1 | Encendido, BGRX lineal, 7680 bytes por línea | Se puede cambiar de búfer |
| Planos 2 y 3 | Apagados | Libres para la fase F |
| Puntero | Apagado y sin reparto del búfer de pantalla | Hay que darle bloques, quitándoselos al plano 1 |
| Escalador 2 de la tubería A | Libre | Libre para la fase F |
| Aviso de refresco | Interrupciones de pantalla apagadas, MSI apagada | Hay que encenderlos |
| Ahorro de pantalla (FBC, PSR, estados DC) | Todo apagado | Margen de ahorro sin tocar |
| Motor 3D | En reposo (RC6 249 de cada 250 ms) | No gasta mientras no se use |
