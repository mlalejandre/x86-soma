# Parche 1018: El Mundo, Marca y Expansión ya abren: el navegador entiende también la versión anterior de la conexión segura

<!-- SOMA_1018_TLS12 -->

## Qué falta

- No se admiten servidores que solo ofrezcan AES-256 o cifrados antiguos con TLS 1.2.
- Un certificado con clave P-384 funciona con TLS 1.3; con 1.2, algunos servidores no lo aceptan.
