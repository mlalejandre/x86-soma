# SOMA Horizonte: informe final de la serie (parches 468–482)

Horizonte es una capa nueva sobre el escritorio de siempre, pensada a la vez para quien nunca ha usado un ordenador, para quien
viene de Windows o Mac y para quien quiere ir rápido con el teclado. **No sustituye nada**: el escritorio clásico sigue entero
(`escritorio horizonte off`, o «Escritorio de siempre» en la ayuda F1) y ninguna aplicación ha cambiado por dentro. Sin tocar
el núcleo, los archivos protegidos (`console.c`, `shell.c`, `agent.c`, `lcm_*.inc`...), el agente, sus permisos ni el LCM.

## Qué se ha hecho

| Parche | Fase | Qué trae |
|---|---|---|
| 468 | H00 | Red de seguridad: inventario de las 36 aplicaciones, `tools/hz_recorrido.py` y `make hz-check` |
| 469 | H01 | Orbe mínimo (disco, aro y tres órbitas finas), 28 % menos CPU que el clásico en QEMU |
| 470 | H02 | Número fijo de ventana (wid) y registro de uso reciente |
| 471 | H03 | La barra: campo, fichas, SOMA, red, hora, ayuda, apagar; el área útil |
| 472 | H04 | «¿Qué quieres hacer?» e Inicio: catálogo sin IA, categorías, `>` al Terminal, recorrido |
| 473 | H05 | – □ × en cada ventana, Deshacer, cerrar con confirmación, clic derecho |
| 474 | H06 | Todo lo abierto: filtro, estado real, cerrar, Parar a SOMA |
| 475 | H07 | Tecla SOMA con tarjeta de rescate, Alt+Tab, la ayuda de Horizonte |
| 476 | H08a | Columnas (arrastrar al borde, separador, sin ratón) |
| 477 | H08b | Pilas con pestañas |
| 478 | H09 | El estado de SOMA en la barra, sin interrumpir |
| 479 | H10a | `escritorio prueba horizonte` (la matriz), escenarios `matriz` y `estabilidad`, corrección del saludo |
| 480 | — | Pulido visual: iconos de cada aplicación, teclas dibujadas, etiquetas; la barra guardada (mismo rendimiento que el clásico) |
| 481 | — | Corrección: `test_ayuda_maquina_294` no compilaba desde el 473 (solo la prueba; SOMA funcionaba) |
| 482 | H10c | **Opcional.** Activación: por defecto en instalaciones nuevas; tarjeta única para las demás; «Escritorio de siempre» en F1 |

## La matriz (parche 479, QEMU x86_64, 1920×1080)

`escritorio prueba horizonte`: abrir, maximizar, restaurar al sitio exacto, columna y sacarla, pila y sacarla, apartar,
Deshacer, traer y cerrar, tres veces por aplicación.

| Aplicaciones | Resultado |
|---|---|
| SOMA (agente), Terminal, Navegador, Archivos, Imágenes, Bloc de notas, Memoria de agentes, Maquetador, Coder, Paint, Agentes, Media, Lector PDF, Grabadora, Cámara, Captura, Ajustes, YouTube, Calendario, Discos, Noticias, Contactos, SSH, VPN, Consolas, Calculadora, El Minero, Wikipedia, Partituras, Compresor | **PASS** |
| Correo, Hoja de cálculo, Procesador de textos, Red local | **PASS** (no caben en una columna a 1920 px por su ancho mínimo: se avisa y no cambian) |
| Monitor del sistema | PASS como ventana de ayuda de las pilas (y en los demás escenarios) |
| Primeros pasos | no es una ventana normal (asistente a pantalla completa): NO EJECUTADA en la matriz; probado al arrancar (482) |

Además, con Horizonte apagado, `escritorio prueba todas` (470) sigue: 35 de 35 bien.

## Cifras

| Medida (QEMU TCG, `rendimiento`, 12 s) | Clásico | Horizonte |
|---|---|---|
| Reposo, p50 / p95 / p99 | 26 / 40 / 45 ms | 26 / 40 / 46 ms |
| 4 ventanas | 64 / 128 / 142 ms | 64 / 128 / 142 ms |
| 10 ventanas | 36 / 152–155 / 159–164 ms | 36 / 153 / 165–167 ms |
| 10 ventanas en dos pilas | — | 31 / 64 / 70 ms (28 fotogramas/s frente a 18) |
| Orbe mínimo frente al clásico (469) | CPU 40 %, p99 51 ms | CPU 28 %, p99 41 ms |
| Memoria añadida | — | iconos pequeños ≤ 100 KiB (al usarse), la barra guardada (ancho × alto de la barra × 4 B: 300 KiB a 1920×1080), las copias de pantalla de las superficies solo mientras están abiertas |

## Pruebas automáticas

- `make hz-check`: 14 escenarios en QEMU (ventanas, rendimiento, orbe, todas, barra, campo, botones, abierto, teclas, columnas,
  pilas, soma, matriz, estabilidad). Todos PASS.
- Pruebas del anfitrión con ASan/UBSan: `test_hz_inventario_468`, `test_hz_orbe_469`, `test_hz_mru_470`, `test_hz_geom_471`,
  `test_hz_catalogo_472` (C y Python), `test_hz_columnas_476`. Todas PASS.
- `make WERROR=1` y `make ARCH=aarch64 WERROR=1`, sin avisos, en cada parche.
- `make ci` completo (Linux) con 468–472: PASS. Con 468–479 se paró en `test_ayuda_maquina_294` (corregido en el 481).
  Con 468–481: **PASS** (158 pruebas, `rc=0`).
- Cada parche: aplicar, `--comprobar`, aplicar dos veces, árbol idéntico al de referencia, `--revertir` byte a byte, y no se
  puede revertir con cambios dentro de lo suyo.

## NO EJECUTADO

- `make ci` en macOS; `boot-smoke`, `size-check`, `cpu-matrix`, `sbx-check`, `idle-check`, `fault-check`, `soak-check` y
  `tools/prueba_aarch64.py` en hardware real.
- Un modelo de IA real (se usó `tools/hz_llm_falso.py`); sin red a mitad de una misión; error del modelo; bloqueo con una misión.
- 100 Alt+Tab con Alt mantenida (el monitor de QEMU suelta Alt en cada `sendkey`; sí 20 Alt+Tab con escritura entre medias).
- YouTube sonando debajo de una pila (sin red en la prueba).
- Teclado US (el código no depende de la distribución).
- **Pruebas con personas** (abajo): las tiene que hacer el propietario. **El LLM no rellena estos resultados.**

## Límites conocidos

- No hay lector de pantalla.
- Algunos iconos pierden detalle a 14–16 px (Wikipedia se ve como un disco blanco).
- Los programas de usuario con la pantalla en exclusiva no reciben la tarjeta de rescate (el escritorio no dibuja mientras).
- «SOMA: sin configurar» no se muestra (no hay una fuente fiable sin preguntar a la red).
- Las combinaciones con la tecla Windows (Windows+flechas, Windows+número...) necesitan tocar `console.c`: fuera.
- En AArch64 (como el asistente de primeros pasos) la activación por defecto no se hace sola: `escritorio horizonte on`.
- Movimiento reducido (sin animación de órbitas) no se ha hecho.

## Guion de pruebas con personas (para el propietario)

Para cada persona: anotar el tiempo de cada tarea, los errores y dónde pidió ayuda. Sin explicar nada antes.

**1. Sin experiencia con ordenadores**
1. Encender. 2. Escribir una nota, guardarla, cerrarla y volver a abrirla. 3. Abrir Internet. 4. Recuperar una ventana tapada
por otra. 5. Abrir un juego y salir de él. 6. Apagar.

**2. Usuario de Windows o Mac**
1. Dos ventanas lado a lado. 2. Cambiar entre ellas con Alt+Tab. 3. Cerrar una con ×. 4. Encontrar un archivo. 5. Cambiar el
tamaño de los iconos.

**3. Ingeniero**
1. Abrir tres terminales. 2. Lanzar una orden desde el campo con `>`. 3. Una sesión SSH. 4. Una pila con la documentación.
5. El Monitor del sistema. 6. Todo lo posible sin ratón.

| Persona | Tarea | Tiempo | Errores | Pidió ayuda en |
|---|---|---|---|---|
| | | | | |

## Lo que se dejó fuera

Miniaturas de las ventanas (ni en la barra ni en la lista: no se copia el contenido de ninguna ventana), filas (solo columnas),
escritorios virtuales, búsqueda dentro de los archivos desde el campo, combinaciones con la tecla Windows, temas claros.
