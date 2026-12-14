# Parche 795 — seguridad de red: lo que llega de fuera, comprobado

Siete agujeros de la frontera de red, todos pequeños y localizados, más una prueba que impide que vuelvan. El parche **no añade
nada visible**: lo que cambia es que SOMA deja de aceptar como buenas respuestas que no lo son.

> **Nota de esta sesión:** los siete arreglos están en archivos de `protected.txt` (`tls13`/`x509`, `web_net`, `httpd`, `fs.c`),
> así que se entregan como parche para que los apliques tú; no se han tocado en el árbol de trabajo. **No se ha compilado ni
> ejecutado aquí** (la máquina de la sesión no tiene compilador ni QEMU): la última palabra la tiene `github_check` y la CI.

## Lo que arregla

| # | Qué pasaba | Dónde | Qué hace ahora |
|---|---|---|---|
| 1 | Una descarga HTTPS cortada a medias se daba por completa: el cierre de TCP sin `close_notify` es un fin normal para `tls13_recv`, y con `Content-Length` el cliente solo lo usaba para decidir cuándo parar, sin comprobar lo recibido | `src/apps/web_net.c` | Si hay `Content-Length` o `chunked` y la respuesta no llegó entera, se marca `WN_CORTE_RED`. El gestor de descargas ya lo enseña como «cortada»; el cliente del modelo, como respuesta incompleta |
| 2 | Un `netsvc` comprometido podía hacer que el núcleo leyera hasta ~8 KB más allá de la página de respuesta (y devolverlos a la ventana): los cuatro campos se copiaban con `avail` entero desde punteros ya desplazados | `src/apps/web_net_sbx.c` | Cada campo se copia desde su puntero y con lo que queda por delante. Es la frontera de ring 3, lo más grave del parche |
| 3 | `x509` aceptaba como emisor a un certificado con `basicConstraints CA:TRUE` pero sin `keyCertSign`, y no miraba `pathLenConstraint` ni `extendedKeyUsage` | `src/core/x509.c`, `src/core/x509.h` | Exige `keyCertSign` a los emisores, respeta `pathLen`, y pide `serverAuth` a la hoja si trae EKU |
| 4 | Sin fecha de equipo no se comprobaban las fechas de los certificados, pero el candado salía verde: un certificado caducado se presentaba como verificado | `src/core/x509.c`, `src/core/x509.h` | **Falla cerrado** sin hora (`X509_E_NOHORA`) con un mensaje que lo dice; `soma.tlsverificar=off` sigue siendo la salida de emergencia |
| 5 | El panel HTTP servía `/agent/blackboard.txt` (la última respuesta del agente, con lo que has preguntado) a cualquier equipo de la WiFi, sin escapar: XSS y fuga de conversación | `src/net/httpd.c` | La pizarra solo se sirve con la misma condición que `/api/blackboard` (máquina virtual) y se escapa. Los nombres de archivo del explorador, también |
| 6 | SOMAFS cargaba y usaba un archivo aunque su CRC no cuadrara: solo lo avisaba por la consola, y `/etc/init.sh` se ejecuta al arrancar | `src/fs/fs.c` | Un archivo que no cuadra con su CRC no se carga (queda fuera del VFS de esa sesión; en disco no se toca) |
| 7 | `dhcp_build` escribía hasta 305 bytes en un búfer de 300 con nombre de 32 + `req_ip` + `server`: 5 bytes detrás del búfer del llamante, en su pila | `src/net/dhcp_proto.c` | Cada opción comprueba el hueco y el fin de opciones (255) va siempre en el último byte |

## Por qué

La promesa del proyecto es que lo que llega de fuera se analiza con límites y, si es complejo, en ring 3. Estas siete cosas estaban
justo en esa frontera: el cliente HTTP, el validador de certificados, el panel que publica la conversación, el disco y el DHCP. El
caso 2 es el único que rompe el confinamiento (memoria del núcleo hacia fuera); el 1 y el 3 son los que un atacante en la misma red
puede usar sin tocar SOMA.

## Cómo funciona

- **1. Respuesta completa.** `fin_ok` se pone al recibir `Content-Length` bytes (antes se exigía igualdad exacta, y con bytes de
  más se quedaba en 0). Al salir del bucle, si no hubo corte previo, no se encontraron cabeceras, no se completó el cuerpo y había
  `Content-Length` o `chunked`, se marca `WN_CORTE_RED`. No se cambia el valor de retorno: el navegador sigue pudiendo pintar HTML
  parcial (con el corte puesto) y el gestor de descargas lo rechaza.
- **2. Campos de la respuesta aislada.** `fld[f]` apunta dentro de `c->out.inline_data`; se copia con
  `avail - (fld[f] - s)` en vez de `avail`. Si el servicio no cierra un campo, la copia se queda en el final del búfer.
- **3. x509.** Se leen `keyUsage` (bit 5, `keyCertSign`), `pathLenConstraint` de `basicConstraints` y `extendedKeyUsage`
  (`1.3.6.1.5.5.7.3.1`). En la cadena: el emisor con `keyUsage` tiene que poder firmar certificados, la profundidad no puede pasar
  de su `pathLen`, y la hoja con EKU tiene que valer para servidor.
- **4. Fecha.** Sin hora (`now == 0`) se devuelve `X509_E_NOHORA`: el error dice «la fecha del equipo no está puesta». La salida de
  emergencia sigue siendo `soma.tlsverificar=off`.
- **5. Panel.** `put_html()` escapa `& < > " '` en la pizarra y en los nombres del explorador (texto y `href`). La pizarra usa
  `httpd_default_mode()`, la misma condición que ya tenía `/api/blackboard` desde el 340.
- **6. CRC.** En `load_file_from_disk`, si el CRC no cuadra: se libera el contenido, la ranura queda libre y se avisa por consola. La
  cabecera en disco no se toca, así que un `fsck` futuro o el Minero pueden recuperarla.
- **7. DHCP.** `DHCP_END` = 299 reserva el último byte para el 255; cada opción opcional comprueba `p + n <= DHCP_END`. El tamaño
  del mensaje sigue siendo 300 (lo que esperan el cliente y `tests/test_brcm.c`).

## Pruebas

- `tests/test_dhcp_795.c` (nueva, en `make test`): el caso peor (nombre de 32 + `req_ip` + `server`) no se sale del búfer de 300,
  el fin de opciones está en el byte 299 y toda la cadena de opciones está bien formada. Compilada con ASan, un byte de más aborta.
- `tests/test_seg_red_795.py` (nueva, en `make test`): comprueba en el código que las siete condiciones siguen puestas (corte de
  respuesta, copia acotada, escape y condición de la pizarra, CRC que no carga, `keyCertSign`/`pathLen`/EKU/`NOHORA`, DHCP acotado).
  No sustituye a las pruebas de verdad, pero un refactor no puede quitarlas sin que la CI lo diga.
- `tests/test_x509_194.c` sigue pasando: todas sus cadenas usan `V_NOW` (fecha fija), así que el fallo cerrado sin hora no les afecta.
- `tests/test_brcm.c` sigue pasando: el mensaje sigue midiendo 300 y las opciones conservan sus desplazamientos.

**Lo que hay que probar a mano** (no se puede en la CI):

1. `make ARCH=x86_64 WERROR=1`, `make ARCH=aarch64 WERROR=1`, `make test-rapido`, `python3 tools/github_check.py`,
   `python3 tools/mac_check.py` y, si toca el núcleo, `make ci-nucleo`.
2. En QEMU, con el reloj del equipo sin poner (año < 2025): una página HTTPS tiene que dar el error de fecha, no un candado verde;
   con la hora bien (RTC o `hora`/NTP), tiene que navegar igual que antes.
3. Una descarga grande, cortada a mano (`kill` del servidor a mitad, o `iptables -j DROP`): el gestor de descargas tiene que decir
   «cortada», no «completada».
4. Un archivo con el CRC estropeado (se puede editar un byte del disco de prueba) no se lee; `/etc/init.sh` con el CRC malo no se
   ejecuta.
5. Con `httpd on` en un equipo real, el panel ya no enseña la pizarra (y en QEMU sí la enseña, escapada).

## Lo que este parche no hace (a propósito)

- **Extensiones críticas desconocidas.** Rechazarlas es lo que manda la RFC 5280, pero hay certificados reales con
  `nameConstraints` y `policyConstraints` críticas que SOMA no aplica; aceptarlas sin aplicarlas es peor que rechazarlas, y
  rechazarlas puede romper sitios corporativos. Es una decisión de producto: dejarlo para un parche con lista de extensiones
  soportadas y un aviso claro.
- **Revocación (CRL/OCSP).** No había antes y no entra aquí: es un parche propio (descarga de CRL, fechas, caché).
- **`web_r3`: lectura de archivos locales por una página `file://`.** Sigue pendiente (era sospecha en la revisión): limitar
  `SYS_WEB_FS` a la ruta del documento de nivel superior y sus recursos hermanos.
- **`close_notify` como error global.** Convertir todo EOF sin `close_notify` en error rompería servidores reales que cierran así;
  por eso el arreglo es en el cliente HTTP (comprobando lo que prometió el servidor), no en `tls13_recv`.

## Riesgos del parche

- **Sin hora no hay HTTPS.** Es el comportamiento buscado (fallar cerrado), pero en un equipo sin pila de la CMOS y sin NTP todavía,
  todas las páginas HTTPS fallan con un mensaje claro. `soma.tlsverificar=off` sigue permitiendo navegar sin verificar.
- **`chunked` con *trailers*.** La comprobación de fin es el `0\r\n\r\n` al final; una respuesta `chunked` con cabeceras de trailer
  después del último bloque se marcaría como cortada. Es raro (los trailers casi no se usan) y el efecto es un aviso, no una página
  en blanco.
- **CRC.** Un archivo dañado deja de estar disponible en vez de usarse «a medias»; si el pendrive tiene un sector malo en
  `/etc/init.sh`, SOMA arranca sin ejecutarlo (y lo dice por la consola).
