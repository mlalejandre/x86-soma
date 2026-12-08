# Parche 573 — La IA de la red local, cifrada

<!-- SOMA_573_IA_CIFRADA -->

Hallazgo S7 del informe: el modelo de IA por defecto se consulta por HTTP sin cifrar (`http://192.168.1.200:8087`), así que todo
lo que se pregunta a SOMA (y lo que contesta) viaja en claro por la red local.

## Lo que ya había

El cliente TLS 1.3 de SOMA ya acepta `https://` para el servidor local y confía en los certificados que el usuario pone en
`/etc/tls_confianza.pem` (parche 194), con comprobación de la IP en el certificado. Faltaba el otro lado: los servidores de IA
(llama-server, Strata, Seppia) se arrancan sin TLS, y no había forma cómoda de fijar el certificado.

## El cambio

- **`tools/ia_tls.py`** (nuevo, en el equipo de la IA): un puerto con TLS 1.2/1.3 que descifra y reenvía al puerto HTTP de siempre.
  Crea la primera vez un certificado propio (ECDSA P-256, 10 años, válido para el nombre del equipo y sus IP; `SOMA_IA_TLS_IPS`
  añade más) en `~/.config/soma/ia_tls.{crt,key}` (la clave, solo legible por el usuario). Solo atiende a la red local. Una conexión
  por hilo, sin leer y escribir el mismo socket TLS desde dos hilos. `--certificado` imprime el PEM y su huella SHA-256.
- **`tools/soma_lanzador.py`**: al arrancar, abre ese puerto (8443; `SOMA_IA_TLS_PORT`, o `SOMA_IA_TLS=0` para no abrirlo) delante
  de `SERVER_PORT`, y responde `GET /v1/certificado` (con su clave, como el resto) con el PEM, la huella y el puerto. Si falta
  `ia_tls.py` u openssl, lo dice y sigue solo con HTTP.
- **`tools/ia_equipo.py`**: al instalar el lanzador por SSH (`ejecutar.py --preparar-ia`, pendrive del T480s) sube también `ia_tls.py`.
- **SOMA, `llm-config tls`**: pide el certificado al lanzador, lo añade a `/etc/tls_confianza.pem` (si no estaba), cambia el
  servidor local a `https://<misma IP>:<puerto TLS>` y lo guarda. Muestra la huella para compararla con la del servidor.
  Para volver a HTTP: `llm-config servidor <ip>:8087`.

## Comprobado

- Lanzador en el anfitrión con un servidor de IA falso detrás; SOMA en QEMU: `llm-config lanzador clave …`, `llm-config tls`
  (fija el certificado, huella igual a la del lanzador, servidor `https://10.0.2.100:18443`) y después `partitura ia …` compone por
  https: «Prueba: 8 compases en 4/4». La prueba de arranque de la red («HTTP & LLM layer OK») también pasa por https.
- `ia_tls.py` con `curl --cacert` (verificando el certificado y el nombre): tres peticiones de 40 KB, 200 cada una.
- `tests/test_ia_equipo_410.py`: TODO BIEN; `test_llm_proto_195`, `test_llm_proto_278` (ajustada: la última petición al lanzador es ahora la del certificado), `test_llm_vision_248`, `test_llm_hostil_320`. `make ci`.
- Necesita `make` (la orden nueva) y, en el servidor, volver a instalar el lanzador (`ejecutar.py --preparar-ia`).
