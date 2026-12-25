# SOMA_1103_MAC_ENLAZA - la prueba del DNS enlaza en el Mac y el comprobador ve lo que veia el Mac

- `tests/test_dns_ip_411.c` compila `dns.c` de verdad, y desde el 1101 `dns.c` mira la hora: a la prueba le faltaba el reloj de mentira.
- `tools/mac_check.py` daba por buena esa prueba. Enlaza con zig, que tira las funciones que nadie usa **antes** de mirar si les falta algo; el enlazador del Mac exige
  todos los nombres. Ahora zig enlaza sin tirar nada (`--no-gc-sections`), como en el Mac.

## Pruebas

Las 465 ordenes del compilador de las pruebas, repetidas desde cero con el comprobador nuevo: bien. Antes del arreglo, el comprobador nuevo da el mismo error que el Mac.
