# Parche 574 — Rendimiento: el antes y el después, y cómo medirlo en el T480s

<!-- SOMA_574_RENDIMIENTO -->

Cierre de la hoja de ruta (fase 5), en lo que se puede hacer sin el equipo real.

- **`docs/RENDIMIENTO.md`** (nuevo): tabla de antes y después en QEMU, lo que sigue despertando con el escritorio vacío y por qué,
  el procedimiento para medir el consumo en mW en el T480s con la orden `bateria` (seis escenarios, con una tabla para rellenar y
  comparar con el sistema de referencia que elija el autor) y lo que queda de la hoja de ruta.
- **`make perf-check`** con umbrales nuevos: 8 % de CPU activa con el escritorio vacío (antes 10), 25 % con una ventana quieta
  (antes 45) y 250 despertares por segundo (antes 1.500). Medido hoy: 3 %, 5-7 % y ~90.

Medición con la que se fijaron (`tools/perfil_reposo.py --escenarios vacio,dibujar,terminal`):

| Escenario | En HLT | Despertares por segundo |
|---|---|---|
| Escritorio vacío | 97 % | 88 |
| Dibujar quieto | 95 % | 199 |
| Terminal quieta | 93 % | 218 |

No cambia el sistema: solo documentación y los umbrales de la prueba. No necesita `make`.
