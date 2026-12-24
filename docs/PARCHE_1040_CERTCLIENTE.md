# Parche 1040: entra en las webs que preguntan por un certificado de cliente, como alsa.es

<!-- SOMA_1040_CERTCLIENTE -->

## Qué pasaba

alsa.es no abría en el equipo del autor. El motivo salió en la propia página de error: «el servidor pide certificado de cliente».

Al conectar, el servidor manda un mensaje `CertificateRequest`: pregunta si el visitante tiene un certificado instalado. En la mayoría de las webs es una pregunta opcional, para quien quiera identificarse con él. El cliente TLS de SOMA (parches 176 y 1018) no la sabía contestar y cortaba.

## Cómo va

Se contesta con un `Certificate` vacío, que es lo que piden las normas cuando no hay ninguno:

- **TLS 1.3** (`src/core/tls13.c`): se manda justo antes del `Finished` del cliente, y entra en la huella que ese `Finished` firma (RFC 8446, 4.4.2). Las claves de la sesión no cambian.
- **TLS 1.2** (`src/core/tls12.inc`): se manda antes de `ClientKeyExchange` y entra en la huella (RFC 5246, 7.4.6). La pregunta solo se admite en su sitio, entre `ServerKeyExchange` y `ServerHelloDone`, y una sola vez.

No cambia nada de lo que SOMA comprueba del servidor: su certificado, su nombre, las fechas y la firma del saludo se miran igual que antes.

## Comprobado

`tests/test_tls12_1018.py`, contra `openssl s_server`:

- Diez servidores que preguntan y siguen: TLS 1.2 y 1.3, con y sin lista de autoridades, con certificado RSA y ECDSA, y con HTTP/2.
- Uno que lo exige: no conecta, y en 1.2 lo dice.
- Un intermediario que mete una pregunta que el servidor no ha hecho: la conexión se corta.

## Falta

Desde la sesión en la que se ha hecho no se puede llegar a alsa.es: falta que el autor confirme en su equipo que la web entra y se ve bien.

SOMA sigue sin poder presentar un certificado: las gestiones que obligan a identificarse con el DNI electrónico no funcionan.
