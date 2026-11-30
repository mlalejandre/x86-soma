# Parche 392 · Seguridad: sin nadie delante, la IA solo parchea aplicaciones, interfaz y lenguaje

**No hace falta `make`** (cambia `ejecutar.py`, que corre en tu ordenador). Requiere el 391.

```
python3 parche_392_parches_ia.py
python3 parche_392_parches_ia.py --comprobar
```

Para quitarlo: `python3 parche_392_parches_ia.py --revertir`.

## El problema

Punto 8 de la auditoría. El agente de SOMA puede proponer parches de su propio código (el bucle de `ejecutar.py`: parche → canario →
validar o revertir). Lo que no puede tocar lo decide `protected.txt`, que es una **lista negra**: los 114 archivos de la frontera de
seguridad. Todo lo demás de `src/` se podía cambiar, y casi todo es núcleo en ring 0 (`core/`, `arch/`, `fs/`, `net/`, `drivers/`)
o servicios aislados (`user/`). Un cambio en cualquiera de ellos equivale a darle el sistema entero.

Por defecto (desde el 191) cada parche se enseña y espera tu `y`, así que decide una persona. Pero con `--sin-aprobar`, el modo
desatendido, bastaba con que el modelo eligiera bien el archivo. Y el modelo lee páginas web, correos y noticias que pueden traer
instrucciones.

## Qué cambia

* En **modo desatendido** (`--sin-aprobar`) un parche de la IA solo se aplica si **todos** sus archivos están en `src/apps/`,
  `src/ui/` o `src/lang/`. Si no, se rechaza (`[RECHAZADO] modo desatendido: …`) y el agente recibe el motivo en su buzón.
* **Con confirmación** (lo normal) nada cambia: tú ves el diff y decides.
* La lista negra de `protected.txt` se sigue aplicando en los dos modos, también dentro de `src/apps` (`web_page.c`, `web_net.c`…).
* Las rutas con `..` o `.` se rechazan antes de mirar la carpeta.

## Pruebas

* `tests/test_parches_ia_392.py` (en `make test`): ejecuta las funciones reales de `ejecutar.py` con rutas permitidas, rutas del
  núcleo, `apps/../core/mem.c`, `ui/./../arch/x86_64/idt.c`, `appsx/`, `core/apps/`…, y mira que `handle_mailbox` las aplica antes
  de `apply_changes`.
* `make ci`.
