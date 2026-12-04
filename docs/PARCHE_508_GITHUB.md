# Parche 508 · Listo para publicar en GitHub (parches 468 a 507)

Lo publicado en GitHub llega hasta el 467. Este parche pone al día la documentación y los exportadores con lo que ha entrado
después —el escritorio Horizonte entero (468-492), las noticias por DuckDuckGo (493), la Wikipedia del pendrive (494) y los
parches 495 a 507 pedidos tras usarlo— y repite en local los pasos de la CI. (Se preparó como 504; los arreglos y mejoras
pedidos antes de publicarlo entraron como 504 a 507 y esta puesta al día pasó a ser la 508.)

## Documentación

- **README**: el título ya no habla de la «Cosmic GUI» (el escritorio cósmico se quitó en el 489: ahora es Horizonte); el aviso
  de esta publicación arriba (el del 467 pasa a «Publicación anterior» y el del 430 a «Antes»); en *Entorno de Escritorio
  Gráfico*, las respuestas de SOMA en su panel (antes decía «bajo el orbe»); en *SOMA Horizonte*, la cola (496), mirar la
  pantalla (497), el movimiento (498), la apariencia: fondo y tema (501-502), los menús que brotan de la barra (503), las ventanas
  fluidas (505) y los cajones de la red, el reloj y la ayuda (507), además del renglón de cada parche (hasta el 507).
- **`CLAUDE.md`**: el estado hasta el 508 con los archivos nuevos (`cola.c`, `gui_pantalla.c`, `gui_fondo.c`, el tema en `fb.c`,
  `gui_gelatina.c`, `gui_cajon.c`) y dos reglas de diseño nuevas: el tema claro lo pone `fb.c` (y cómo excluir una aplicación de contenido) y el agente atiende una
  misión a la vez (dónde se puede pausar).
- **`docs/INDICE.md`**: regenerado (`python3 tools/indice_docs.py`).
- **`CHANGELOG.md`**: el apartado de este parche.

## Exportadores

| Exportador | Temas nuevos |
|---|---|
| `exportar_txt.py` | `horizonte`, `cola` |
| `tools/exporta_para_claude.py` | `horizonte`, `cola` |

## Lo que comprueba GitHub, repetido aquí

| Paso | Resultado en local |
|---|---|
| `make ARCH=x86_64 WERROR=1` | sin avisos |
| `make boot-smoke` (x86_64, `BOOT_MAX_S=30` como en GitHub) | arranca bien |
| `make size-check` | bien |
| `make ARCH=aarch64 WERROR=1` | sin avisos |
| `make ARCH=aarch64 boot-smoke` | arranca bien |
| `make ci` (`make test STRICT=1`, con `pruebas-lcm`, y `tools/audit.py --strict`) | bien: 165 grupos de pruebas, ninguno falla (las líneas con «falla» del registro son casos de prueba que esperan un fallo) |
| `hz_recorrido` | todo bien |

Archivos: `README.md`, `CLAUDE.md`, `CHANGELOG.md`, `docs/INDICE.md`, `exportar_txt.py`, `tools/exporta_para_claude.py`.
Marcas: `SOMA_508_GITHUB`.
