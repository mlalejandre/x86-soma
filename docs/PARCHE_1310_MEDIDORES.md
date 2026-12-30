# Parche 1310: test262 y los medidores del JavaScript

<!-- SOMA_1310_MEDIDORES -->

Va encima del 1309. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Etapa A del plan: la red de seguridad antes de tocar el motor de JavaScript. No cambia nada de SOMA.

## Qué trae

- **`tools/banco_web/t262.py`**: las pruebas oficiales de JavaScript (test262) contra el motor. La primera vez baja test262 (300 MB, fuera del repositorio) y compila el programa de la orden `js` para
  Linux. Pasa una de cada veinte en medio minuto, o todas en diez minutos (`--de 1`), y sale con error si falla alguna que no esté en `tests/t262_fallan.txt`. Hoy pasan 28.753 de 43.229 (66,5 %).
- **`ritmos.py`**: la tabla de velocidad de 47 pruebas pequeñas, en SOMA y, si se pide, en Chrome sin compilador y con él. Compara con una medida guardada.
- **`reparto.py`**: en qué se va el tiempo en las webs grabadas: intérprete, recolector, análisis, puente con la página, estilos, pintar.
- **`en_vivo.py`**: una web en SOMA y en Chrome, con errores, elementos, tiempo y una foto doble.
- **`sonda.py`**: qué tiene Chrome y SOMA no.
- **`docs/NAVEGADOR_JAVASCRIPT.md`**: el informe y el plan, con el estado de cada paso.

## Comprobado

Cada herramienta, ejecutada. `t262.py` da «TODO BIEN» con la lista recién hecha; `audit.py --strict` y `mac_check.py`.

## Archivos protegidos

Ninguno.
