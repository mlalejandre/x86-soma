# Parche 689 — Arreglo: «Compilar y arrancar (x86_64)» fallaba en GitHub desde el 652

<!-- SOMA_689_CI -->

El trabajo de GitHub que arranca el sistema en QEMU fallaba en `make fault-check`, en el escenario «terminal GUI»:

```
FAULT terminal GUI: FALLO
   - tras ejecutar una orden la vista debe estar al final
   - RePag desplazo 28 filas (esperado 21) ...
```

No era un fallo del sistema sino de la prueba: escribe `help` y esperaba que la vista quedara al final. Desde el parche 652, una
salida más larga que la ventana se queda **en su primera página** (y `q` la suelta). La prueba ahora comprueba eso (que se queda
en la primera página y que `q` lleva al final) y sigue con el resto como antes (RePag, AvPag, rueda, barra).

Por qué no se vio antes: `make test` (lo que se pasaba con cada parche) no arranca el sistema; `fault-check` solo lo ejecuta
GitHub. Para que no se repita:

- **`make ci-nucleo`**: los ocho pasos del trabajo «Compilar y arrancar (x86_64)» con una orden (compilar con `-Werror`,
  tamaño, arranque, varias CPU, ring 3, reposo, `fault-check`, `soak-check`). Unos 15 minutos.
- Comprobado con todo aplicado hasta el 688: los ocho pasos pasan.
