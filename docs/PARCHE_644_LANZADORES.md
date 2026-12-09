# Parche 644 — Todas las aplicaciones en el menú

<!-- SOMA_644_LANZADORES -->

Faltaban aplicaciones en el menú de SOMA (el panel de la izquierda). Por ejemplo, Presentaciones. **Necesita `make`.**

## Qué pasaba

Las aplicaciones sí estaban en el catálogo, pero cada lista de una categoría de Inicio tenía sitio para **10 filas**, contando
«Volver». Una categoría con más de nueve aplicaciones se cortaba sin avisar:

| Categoría | Aplicaciones | No salían |
|---|---|---|
| Crear | 11 | Montaje, Presentaciones |
| El equipo | 13 | SSH, VPN, Primeros pasos, El Minero, Red local |

Las demás categorías tienen menos de nueve y salían enteras. En «Todas» estaban todas.

## Arreglo

- `HZ_INI_FILAS` pasa de 10 a 48 y se mueve a `horizonte_catalogo.h`. La lista ya se desplazaba con la rueda, las flechas o
  arrastrando, así que no hay que cambiar nada más.
- El compilador comprueba que cabe el catálogo entero más «Volver» (`_Static_assert`). También comprueba que el panel, que copia
  esas filas, tiene sitio para todas. Así, una aplicación nueva no puede volver a quedarse fuera sin que nadie se entere.

## Pruebas

- `tests/test_hz_catalogo_472.c` (en `make ci`): cada aplicación está en alguna categoría, cada categoría cabe entera, y
  Presentaciones y Montaje están en «Crear».
- `escritorio lateral prueba` (y el escenario `lateral` de `tools/hz_recorrido.py`, en QEMU): rellena de verdad las filas del
  panel para «Todas» y para cada categoría, y comprueba que no falta ninguna aplicación. El resultado es
  «LANZADORES: correcto», con Todas 38, Escribir 5, Internet 5, Correo y contactos 4, Mis cosas 5, Música y vídeo 8, Crear 11,
  Aprender 4 y El equipo 13.
