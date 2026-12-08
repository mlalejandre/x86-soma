# Parche 640 — Listo para publicar en GitHub (parches 622 a 639)

<!-- SOMA_640_GITHUB -->

Lo publicado en GitHub llega hasta el 621. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después, y arregla todo lo que hacía fallar las comprobaciones de GitHub Actions (`.github/workflows/ci.yml`). Varias ya
fallaban en lo publicado. **Necesita `make`.**

Lo que ha entrado desde la última publicación:

- **Montaje**, el editor de vídeo (622-631);
- **Presentaciones** (632-636 y 639);
- la **pantalla táctil** de verdad del T480s (637-638).

## Lo que fallaba en las comprobaciones y se arregla

| Comprobación | Qué pasaba | Arreglo |
|---|---|---|
| `make ci` (`test_h264_616`) | El 625 añadió los campos del AAC a `struct mp4w_cfg`, y la prueba no compilaba con `-Werror` (faltaban inicializadores). | Inicializa los campos nuevos (`tests/test_h264_616.c`). |
| `make ci` (`test_vplay_252`) | Desde el 631, `vp_core.c` llama a `vp_codifica` (el codificador en ring 3), pero la prueba no lo enlazaba. | La prueba compila también `vp_cod.c`, `h264_enc.c` y `aac_enc.c`. |
| `make ci` en macOS (clang) | Una comparación mal escrita en `test_pres_639.c` (`!strcmp(...) == 0`) era un error con clang y `-Werror`. | Se compara lo que se quería. |
| Compilar aarch64 | Desde el 637 se definía dos veces `xhci_tactil_diag`: `xhci2.c` compila `xhci.c` otra vez para el segundo controlador de la Pi 5. | Se renombra en `xhci2.c` como las demás funciones. |
| Compilar aarch64 | Con Montaje y Presentaciones, la imagen del núcleo de QEMU virt pasaba de 31,5 MiB y llegaba al montón: el enlazador lo para. | El mapa sube 32 MiB: el núcleo puede llegar hasta `0x44000000`, el montón empieza ahí, las pilas van en `0x48000000` y la reserva de marcos en `0x4A000000` (`platform.h`, `linker_aarch64.ld`). |
| `size-check` (falla desde el 90 %) | La imagen x86_64 ocupaba el 94,3 % de sus 46 MiB. | Ahora ocupa el 89,1 %. Cinco búferes grandes se piden al montón cuando hacen falta, en lugar de estar fijos en la imagen (ver la lista de abajo). |
| `sbx-check` | Con una clave equivocada, el error no decía «clave»: en las respuestas por partes del 598 se perdía el aviso de 401/403. Ya fallaba en lo publicado. | `llm.c` dice «el proveedor rechaza la clave» también en ese camino. |
| `sbx-check` | «Sin fuga de memoria física» fallaba por 9 o 10 marcos. Eran tablas de páginas del núcleo: las pilas de los hilos van en ranuras al azar (606) y a veces hace falta una tabla nueva, que se queda para reutilizarla. Ya fallaba en lo publicado. | `vmm.c` cuenta las tablas que pide (`vmm_tablas_nucleo`) y las pruebas de fugas las descuentan, como ya hacían con el montón. |
| `fault-check` («pantalla con la GUI activa») | Cuando un programa de ring 3 tiene la pantalla, otro hilo del núcleo podía dibujar y presentar encima. Ya fallaba en lo publicado. | Mientras un programa tiene la pantalla, solo presenta su propio hilo (`fb.c`). |

Los cinco búferes que pasan de la imagen al montón:

- la tabla de filas del Bloc de notas (512 KiB);
- la respuesta de «mirar la pantalla» (384 KiB);
- el texto del panel de SOMA (384 KiB);
- los fotogramas de Montaje para medir y puntuar vídeos (1,1 MiB);
- la envolvente de la música del montaje automático (59 KiB).

## Documentación

- **`README.md`**:
  - arriba, el aviso de esta publicación (622-639);
  - el aviso del 621 pasa a «Publicación anterior», resumido;
  - el del 538 pasa a «Antes»;
  - el del 508 sale de la cabecera.
- **`CLAUDE.md`**: el estado hasta el 640 y lo que queda de Presentaciones y de Montaje.
- **`CHANGELOG.md`** y **`docs/INDICE.md`**: al día.

## Exportadores

| Exportador | Cambios |
|---|---|
| `exportar_txt.py` y `tools/exporta_para_claude.py` | Temas nuevos `montaje` (622-631) y `presentaciones` (632-636, 639). El tema `equipo` añade la pantalla táctil de 637 y 638. |

Comprobado: no llevan claves ni archivos `.conf`. `vpn importa <archivo.conf>` solo aparece como texto de ayuda.

## La imagen del pendrive (`imagen/`)

El parche no lleva la imagen (es binaria). Después de aplicarlo, antes de subir:

    python3 construyeimagen.py --carpeta

## Lo que se ha comprobado (lo mismo que hace GitHub Actions)

| Paso | Resultado |
|---|---|
| `make ci`: las 194 pruebas de anfitrión con `STRICT=1` y `tools/audit.py --strict` | bien |
| Las pruebas nuevas (622-639) con clang y `-Werror` (como en macOS) | compilan sin avisos |
| `make ARCH=x86_64 WERROR=1` y `make ARCH=aarch64 WERROR=1`, desde cero | bien (aarch64: solo el aviso RWX de siempre) |
| `size-check SIZE_FALLAR=90` | 89,1 % (aviso, no fallo) |
| `boot-smoke` en x86_64 y aarch64 | arrancan (4,5 s y 0,5 s) |
| `tools/prueba_aarch64.py --sin-compilar` | 22 de 22 órdenes |
| `cpu-matrix` | qemu64, Nehalem y max: bien |
| `sbx-check` | todo bien |
| `idle-check` | 11,9 % de un núcleo en reposo |
| `fault-check` | todo bien, dos veces seguidas |
| `soak-check` | 11 rondas, integridad bien |
| Montaje en QEMU (623 y 629) | 13 de 13 y 10 de 10 |

**No se ha podido probar aquí** el trabajo `docker-build` (compilar en el contenedor de Debian): no hay servicio de Docker en
este entorno. Compila con el mismo código con el que compila Ubuntu, pero con gcc 12.

**Margen:** la imagen x86_64 queda cerca del límite que vigila la CI (89,1 % de 46 MiB). Lo próximo que entre en el núcleo debería
llevar sus datos al disco o a ring 3.
