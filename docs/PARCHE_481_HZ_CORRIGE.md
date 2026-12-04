# Parche 481 · Horizonte: corrección de una prueba del anfitrión (necesario)

**Qué fallaba.** `make ci` (y `make test`) se paraba en `test_ayuda_maquina_294` con los parches 473 a 480 aplicados:

```
tests/../src/ui/gui_ayuda.c: error: 'her_hz_on' undeclared
```

Esa prueba compila `src/ui/gui_ayuda.c` en el anfitrión con sustitutos de lo que pone `gui.c`. Desde el 473 la ayuda adapta
sus textos cuando Horizonte está encendido (lee `her_hz_on`), y la prueba no tenía ese sustituto. **SOMA funcionaba bien** (en
la compilación de verdad `her_hz_on` existe): solo la prueba no compilaba. Las comprobaciones de cada parche compilaban las dos
arquitecturas con `WERROR=1` y las pruebas de Horizonte, pero no la batería completa; el `make ci` completo con 468–479 lo
encontró.

**Corrección.** El sustituto `her_hz_on` en `tests/test_ayuda_maquina_294.c` y cinco comprobaciones nuevas: sin Horizonte, el
saludo y los consejos de siempre; con Horizonte, el saludo habla de «¿Qué quieres hacer?» (no de la órbita) y la tecla Windows
abre Inicio.

| Prueba | Resultado |
|---|---|
| `test_ayuda_maquina_294` | PASS, 47/47 (antes no compilaba) |
| `make ci` completo con 468–481 | ver `docs/HORIZONTE_FINAL.md` |

Solo cambia la prueba: ningún archivo de SOMA. Aplícalo detrás del 480.

## Cómo se quita

`python3 parche_481_hz_corrige.py --revertir`.
