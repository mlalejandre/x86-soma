# Parche 961: las sesiones de las webs caben y la hora es la buena

<!-- SOMA_961_GALLETAS -->

`web_galletas.inc` (dentro de `web_net.c`) sustituye al tarro anterior: cada cookie ocupa lo que mide. Límites: 180 por sitio, 2000 en total y
768 KB; al llenarse sale la que lleva más tiempo sin usarse. La copia que el núcleo guarda por si el proceso se cae tiene formato nuevo y se
comprueba entera antes de aceptarla.

Desde otra web solo viajan las cookies marcadas `SameSite=None`. El "sitio" se calcula sin la lista completa de sufijos públicos: se
conocen los de los países (`co.uk`, `com.es`) y los alojamientos más usados.

`localStorage`: además de los límites, `length` y `clear()` comparaban con lo que hubiera en la pila (faltaba un 0 final).

La hora: el proceso del navegador no definía `web_epoch_ms` y usaba la de repuesto (1 de enero de 2026 más lo que llevara encendido). Ahora
recibe la hora y la zona al arrancar y en cada página. `web_js_zona.c` aplica las reglas de `zona.c` a `Date` e `Intl`, y admite `timeZone`.
