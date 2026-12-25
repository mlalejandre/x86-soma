# SOMA_1104_CIFRADO_RAPIDO - conexiones cifradas mas baratas y antes, y un medidor de la carga

## Cifrado

Abrir una conexion cifrada costaba unos 13 ms de procesador (con el resto del navegador esperando), y una portada abre entre 15 y 25. Cambian las cuentas, no lo que se
comprueba:

| | Antes | Ahora |
|---|---|---|
| X25519 (dos por conexion) | 1,75 ms | 0,05 ms |
| Cadena con P-256, P-384 y RSA de 4096 (Let's Encrypt) y su saludo | 10,6 ms | 1,9 ms |
| Lo mismo con todo RSA | 5,3 ms | 0,5 ms |
| Otro servidor con la misma autoridad | igual | 0,4 ms |

- `tlscrypto.c`: X25519 con cinco palabras de 51 bits (antes, TweetNaCl).
- `x509.c`: multiplicaciones de Montgomery con palabras de 64 bits, y las firmas de certificados ya comprobadas se recuerdan por la huella de todo lo que entra en la
  cuenta (certificado, algoritmo, firma y clave). Nombre, fechas y cadena se miran siempre.
- Lo aprovechan tambien el correo, SSH, WireGuard y las llamadas a la IA.

## Conexiones por adelantado

`<link rel=preconnect>` y `dns-prefetch` hacen lo que dicen, y los servidores de las imagenes que se ven venir en el HTML se van conectando: cuando se pide la imagen, el DNS,
el TCP y el saludo ya estan hechos. Como mucho 12 por pagina, y nunca si eso quita sitio a lo que hace falta ya.

## Medidor

`navegador diagnostico https://www.ejemplo.es` (varias webs separadas por espacios; sin ninguna, 16 conocidas) dice ahora de cada una, en `Descargas/diagnostico_web.txt`:
cuanto tarda en llegar, en verse, en estar lista y en cargar del todo; cuantas conexiones abre y lo que cuestan el DNS, el TCP y el cifrado; cuanto trabaja el motor; y las
cinco descargas mas lentas. Sirve para ver en un equipo de verdad en que se va el tiempo.

## Pruebas

- `tests/test_cifrado_1104.py` (en `make test`): 784 comprobaciones contra OpenSSL y la RFC 7748, con firmas buenas, estropeadas y de otra autoridad con el mismo nombre, y los
  puntos raros de X25519; con ASan y UBSan.
- Las de antes: `test_x509_194`, `test_tls_176`, `test_tls12_1018`, `test_bt_590` y 20 000 vueltas de `fuzz_tls_201`.
- Dos webs grabadas por HTTPS dentro de SOMA.
