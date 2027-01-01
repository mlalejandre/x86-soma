# El escritorio y la gráfica: plan de actuación

<!-- SOMA_1600_GPU_SONDA --> <!-- SOMA_1601_BANCO -->

Línea de trabajo abierta el 31 de diciembre de 2026. Sus parches empiezan en el 1600, para dejar sitio a los del navegador y a los de la suite de videojuegos, que van en paralelo.

**Qué se busca:** un escritorio a 60 fotogramas por segundo, ligero y fiable, que gaste poca energía y poca memoria, que aproveche el hardware de la gráfica cuando lo hay y que deje la puerta abierta a otras gráficas. Sin perder nunca el camino por CPU, que es el que hoy funciona en todos los equipos.

**La decisión principal es el orden.** Primero se reordena cómo dibuja SOMA, que sirve a cualquier equipo. Después se enchufa el hardware de la gráfica por piezas, de la más segura a la más arriesgada. El motor 3D queda al final y es opcional.

## De dónde se parte

SOMA dibuja todo con el procesador, en un único hilo del núcleo 0.

1. Cada aplicación pinta con `fb_*` en un búfer común, recortada a su ventana. Las de ring 3 (navegador, consolas, vídeo) dejan su imagen en una región compartida y el escritorio la copia.
2. El bucle de `src/ui/gui.c` decide cuándo recomponer: un latido con periodo mínimo de 33 ms y, con ventanas abiertas y varios núcleos, `max(33 ms, 2 × coste)`.
3. `fb_present` copia las zonas cambiadas, hasta 48, a la memoria de vídeo que dejó el firmware.

Lo que ya está bien resuelto: el reposo del procesador (reloj sin tic, MWAIT, HWP), los atajos para no recomponer (545, 801, 803, 807, 808), los juegos a 60 atados al retrazado (743, 885, 904, 905), el puntero de rescate (816) y las herramientas de medida (`escritorio medir`, `rendimiento`, `megadrive medir`, `tools/perfil_reposo.py`, `make pixeles-check`).

Lo que limita:

- **Ritmo fijo.** El escritorio no pasa de 30 fotogramas por segundo fuera de sus rutas rápidas.
- **Recomponer es repintar.** Una recomposición completa cuesta 13-20 ms (681) porque vuelve a pintar el contenido de las ventanas.
- **Un hilo para todo.** Una ventana lenta frena a las demás.
- **Casos especiales acumulados.** Navegador, juego, arrastre, barra, zona y transparencia tienen cada uno su ruta. El punto 169 de [PLAN_T480S.md](PLAN_T480S.md), ventanas por capas en caché, sigue pendiente y es la solución general.
- **Retrazado solo para juegos**, y por sondeo.
- **La CPU hace lo que el hardware haría solo**: puntero, escalas, conversión de color del vídeo, mezcla de transparencias.
- **La gráfica no se gestiona.** No se sabe si su ahorro está activo.
- **Sin interfaz de salida.** `fb.c` mezcla dibujo y salida con `#ifdef` por arquitectura.

## Reglas para todas las fases

1. **La CPU dibuja siempre.** El camino actual se conserva entero, es el que se usa por defecto y es al que se vuelve ante cualquier duda.
2. **El hardware solo se usa en modelos probados.** El primero, la UHD 620 del T480s.
3. **Cada capacidad tiene su interruptor** (`soma.<algo>=off`), y el modo seguro las apaga todas.
4. **Una fase se acepta midiendo**, con el banco de la fase A: no puede empeorar CPU, vatios ni memoria.
5. **La pantalla sale idéntica punto a punto** (`make pixeles-check`), salvo donde la fase diga que cambia algo visible.
6. **Vuelta atrás sola.** Desde la fase E, un cambio en la forma de llegar a la pantalla se deshace si no se confirma en 15 segundos, y cada paso se apunta en disco antes de darlo.
7. **Las dos arquitecturas compilan** y la Raspberry Pi 5 no pierde nada.
8. **Código propio.** De fuera, solo piezas pequeñas con licencia compatible.

Y dos condiciones del proyecto: los archivos de `protected.txt` no se tocan (por eso las órdenes nuevas cuelgan de `pantalla` y de `escritorio`, que están en `shell_apps.c`, y no hay una orden `gpu`), y el planificador es cooperativo (una interrupción solo avisa a un hilo que duerme).

## Las fases

| Fase | Qué hace | Se prueba en |
|---|---|---|
| A. Medir | Sonda de la gráfica y banco de escenas. No cambia el dibujo | Portátil |
| B. Interfaz de pantalla | Separa dibujar de llegar a la pantalla: controladores que declaran lo que saben hacer | QEMU |
| C. Escritorio por eventos | Dibuja solo lo que cambia, al ritmo del panel. Una superficie por ventana | QEMU, luego portátil |
| D. Controladores de QEMU | Cambio de búfer (Bochs) y puntero por hardware (virtio-gpu), para probar la interfaz en la CI | QEMU |
| E. Intel, solo pantalla | Retrazado por interrupción, puntero, cambio de búfer, escala de salida y ahorro | Portátil |
| F. Planos | Vídeo y juegos en un plano que la gráfica escala y convierte sola | Portátil |
| G. Motor 3D | Filtro CRT, Modelado 3D, componer, vídeo y WebGL, por pasos y solo si las medidas lo piden | Portátil |

### A. Medir

- **Sonda** (`pantalla grafica`, parche 1600): cómo deja el firmware la gráfica. Solo lectura.
- **Banco** (`escritorio banco`, parche 1601): siete escenas fijas (escritorio vacío, ventanas quietas, el puntero, arrastrar, transparencias) y, de cada una, fotogramas por segundo, tiempo por fotograma, reparto entre pintar, componer y volcar, vatios y memoria de dibujo. Vídeo, juegos y Modelado 3D entrarán con la fase F.
- El resultado del T480s se guarda en `docs/` y es la línea base.

### B. Una sola interfaz de pantalla

`fb.c` se parte en dibujo y salida. La salida es un controlador con capacidades: volcar zonas (la única obligatoria), puntero, cambio de búfer en el retrazado, aviso de retrazado, planos con escala, escala de salida, ahorro y componer superficies. El camino de hoy pasa, tal cual, a tres controladores: firmware (x86), Bochs (QEMU) y buzón del VideoCore (Raspberry). Sin efecto visible.

### C. Escritorio por eventos y superficies

1. Un solo reloj de fotogramas: se dibuja cuando hay algo cambiado y toca refresco. Sustituye al mínimo de 33 ms y a las esperas del bucle.
2. Cambios declarados: quien cambia algo dice qué rectángulo toca.
3. Una superficie por ventana visible, generalizando las copias de hoy con `fb_target_begin` (que hoy no se anida: se empieza por ahí). Mover, tapar o destapar una ventana es componer, no repintar.
4. La transparencia se mezcla al componer.
5. Todas las aplicaciones avisan de sus cambios.
6. Las animaciones avanzan por tiempo, no por fotograma.
7. Las rutas antiguas se retiran una a una.

Memoria: solo las ventanas visibles guardan superficie, con un tope global. Se acepta cuando, en el T480s, con cinco ventanas abiertas, mover una va a 50 fotogramas por segundo o más (el criterio del punto 169).

### D. Controladores de QEMU

Bochs (`-vga std`): cambio de búfer con pantalla virtual del doble de alto. virtio-gpu en 2D: puntero por su cola, envío por zonas y cambio de la imagen de salida. Sirven para probar en la CI las capacidades que luego usa Intel.

### E. Intel, solo pantalla

Por orden de riesgo: retrazado por interrupción, puntero por hardware, cambio de búfer en el retrazado, escala de salida y ahorro. Lo que dice el manual de Intel de Kaby Lake: cada tubería tiene tres planos y un puntero, y el puntero comparte sitio con el plano superior; los registros de un plano surten efecto en el retrazado siguiente a escribir su superficie; los estados DC5 y DC6 necesitan un firmware binario.

### F. Planos de hardware

Juego y vídeo a pantalla completa en un plano, luego en ventana cuando nada la tapa. Límites: un solo plano de este tipo a la vez, dos escaladores en las tuberías A y B, y un filtro de escala fijo (el modo Nítida necesita que la CPU lleve antes la imagen a un múltiplo entero).

### G. Motor 3D

Por este orden, y parando cuando deje de compensar: base (un triángulo), filtro CRT, Modelado 3D, componer el escritorio, descodificar vídeo y WebGL. Programas de sombreado fijos y precompilados hasta WebGL, que necesita un generador de código de Intel a partir de lo que ya produce `src/user/gl/sl.c` y aislar la memoria de la gráfica por proceso.

## Qué se espera ganar

Son estimaciones; la fase A las confirma o las corrige.

| Medida | Hoy | Objetivo | Fase |
|---|---|---|---|
| Ritmo del escritorio | 25-30 fps | 60 fps en casi todo | C |
| Fotograma completo | 13-20 ms | 4-8 ms | C y E |
| Puntero con el escritorio ocupado | Rescate a los 30 ms | A cada refresco, siempre | E |
| Cortes en la imagen | Solo se evitan jugando | Ninguno | E |
| Juego: trabajo por cuadro | 2-30 ms | 2-5 ms | F |
| Vídeo 1080p: mostrarlo | Conversión, escala y copia por CPU | 8-12 ms menos por fotograma | F |
| Consumo de la gráfica en reposo | Sin gestionar | De 0 a 1,5 W menos | E |
| Memoria de dibujo a 1080p | 8,3 MB, más 16,6 MB con transparencia, más copias | Parecida, con tope | C |

## Fuera del plan

El acelerador de copias 2D de la gráfica, traer Mesa o ANGLE enteros, otras gráficas (la interfaz de la fase B las admite; cada una sería un controlador nuevo), varios monitores y la suspensión S3.

## Estado

| Paso | Parche | Estado |
|---|---|---|
| A. Sonda de la gráfica | [1600](PARCHE_1600_GPU_SONDA.md) | Hecho y pasado en el T480s: [medidas](GRAFICA_T480S.md) |
| A. Banco del escritorio | [1601](PARCHE_1601_BANCO.md) | Hecho y pasado en el T480s: [medidas](GRAFICA_T480S.md) |
| B. Interfaz de pantalla: controlador con capacidades | [1602](PARCHE_1602_CAMBIO_BUFER.md) | Empezado: la capacidad de cambio de búfer. Las demás entran con el parche que las use |
| D. QEMU, tarjeta Bochs: cambio de búfer | [1602](PARCHE_1602_CAMBIO_BUFER.md) | Hecho y probado en QEMU |
| B y D. Salida propia con envío por zonas; controlador virtio-gpu | [1603](PARCHE_1603_VIRTIO_GPU.md) | Hecho y probado en QEMU |
| B y D. Puntero por hardware; el de virtio-gpu | [1604](PARCHE_1604_PUNTERO.md) | Hecho y probado en QEMU. La fase D queda completa; de la B faltan las capacidades de la Intel (fase E) |
| C. Con transparencia, el latido del orbe recompone solo su botón | [1605](PARCHE_1605_LATIDO_TRANSLUCIDO.md) | Hecho y probado en QEMU. Sigue el reloj de fotogramas |
| C. Arrastrar y estirar: lo de detrás, guardado | [1606](PARCHE_1606_CAPA_ARRASTRE.md) | Hecho y probado en QEMU |
| C. Ritmo del latido y barra por franjas | [1607](PARCHE_1607_RITMO.md) | Hecho y probado en QEMU |
| A. Los informes llegan al pendrive; `escritorio banco compara` | [1608](PARCHE_1608_INFORMES.md) | Hecho y pasado en el T480s |
| Del primer informe del T480s: la red sin cable paraba el escritorio | [1609](PARCHE_1609_SIN_CABLE.md) | Hecho, con pruebas en el PC. Falta verlo en el T480s |
| C. Arrastrar sin escalones, hasta que llegue el cambio de búfer de la Intel | [1610](PARCHE_1610_ARRASTRE_LISO.md) | Hecho y probado con un barrido simulado. Falta verlo en el T480s |
| A. El banco y la sonda, corregidos; las medidas del T480s | [1611](PARCHE_1611_BANCO_PORTATIL.md) | Hecho y probado en QEMU. Hay que repetir en el T480s las escenas de arrastre |
| C. Las aplicaciones avisan solo de los cambios de verdad: el ratón | [1613](PARCHE_1613_RATON_QUIETO.md) | Hecho y probado en QEMU |
| E. Intel: cambio de búfer en el retrazado, con tres memorias | [1614](PARCHE_1614_INTEL_CAMBIO.md) | Hecho y pasado en el T480s: [medidas](GRAFICA_T480S.md). De serie desde el 1622 |
| C. La Terminal y Dibujar también avisan solo de los cambios de verdad | [1615](PARCHE_1615_TERMINAL_QUIETA.md) | Hecho y probado en QEMU |
| E. Intel: puntero por hardware | [1616](PARCHE_1616_INTEL_PUNTERO.md) | Hecho y pasado en el T480s. De serie desde el 1622 |
| F. Intel: un plano escalado para el vídeo y los juegos a pantalla completa | [1617](PARCHE_1617_INTEL_PLANO.md) | Hecho y pasado en el T480s. De serie desde el 1622 |
| E y F. La espera al refresco, durmiendo | [1618](PARCHE_1618_SIN_GIRAR.md) | Hecho y probado con el panel simulado |
| E y F. Una orden que lo prueba todo en el portátil | [1619](PARCHE_1619_BANCO_INTEL.md) | Hecho y pasado en el T480s |
| G. Primer contacto con el motor de copias y el 3D | [1620](PARCHE_1620_INTEL_MOTOR.md) | Hecho y pasado en el T480s: contestan los dos |
| E. Cambio de búfer: copiar solo lo que cambia con tres memorias | [1621](PARCHE_1621_TRES_MEMORIAS.md) | Hecho y probado en QEMU. Falta medir el consumo en el T480s |
| E y F. Lo visto bien en el T480s, encendido de serie | [1622](PARCHE_1622_INTEL_DE_SERIE.md) | Hecho |
| G. Programas propios en los núcleos de la gráfica, por el camino de cálculo | [1623](PARCHE_1623_INTEL_CALCULO.md) | Hecho y probado con un intérprete de los núcleos. Falta pasarlo en el T480s |
| G. El filtro CRT y los demás modos de imagen de Consolas, por la gráfica | [1624](PARCHE_1624_FILTRO_GRAFICA.md) | Hecho y probado en QEMU. Apagado hasta pasarlo en el T480s |
| G. Los colores del vídeo a pantalla completa, por la gráfica | [1625](PARCHE_1625_VIDEO_GRAFICA.md) | Hecho y probado en QEMU. Apagado hasta pasarlo en el T480s |
| G. Modelado 3D | [1626](PARCHE_1626_MODELADO_RAPIDO.md) | Hecho en el procesador, en varios núcleos: la gráfica no compensaba |
| E. Ahorro de pantalla: preguntar al panel si sabe refrescarse solo | [1627](PARCHE_1627_INTEL_PANEL.md) | Hecho y probado con un panel simulado. Falta la respuesta del T480s |

## Lo que falta

Todo esto depende de lo que conteste el T480s a los parches 1621 a 1627.

- **Encender de serie** los filtros y los colores del vídeo (1624 y 1625), cuando se hayan visto bien.
- **Autorrefresco del panel** (fase E), si el panel sabe (1627). Es lo que más puede bajar el consumo con el escritorio quieto.
- **Componer el escritorio con la gráfica**: solo ayuda a las ventanas translúcidas. Hay que ver antes cuánto tarda de verdad un programa de la gráfica (1623) y cuánto gasta.
- **Descodificar vídeo con la gráfica**: es otro motor, con sus propias órdenes, y hay que empezar por preguntarle como en el 1620. Quitaría al procesador casi todo el trabajo de un vídeo.
- **WebGL**: el camino ya está (programas propios, con memoria aislada). Falta un traductor de los programas de las páginas a los núcleos de la gráfica, que es tan grande como todo lo anterior junto. Hasta entonces, WebGL sigue en el procesador.
