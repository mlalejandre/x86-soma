# Parche 1639: cifrar cuesta menos

<!-- SOMA_1639_CIFRADO_AGIL -->

Va encima del 1638.

- **VPN (WireGuard).** ChaCha20 va de 8 en 8 bloques con AVX2, o de 4 en 4 con SSE2. Un paquete normal se cifra 1,9 veces más rápido (de 300 a 560 MB/s en un servidor), así que una descarga por VPN ocupa casi la mitad de procesador en el cifrado. Sigue la regla del 1635: solo fuera de las llamadas de un proceso. Al acabar, los registros quedan a cero, porque llevaban la clave.
- **Túneles TLS y SSH** (correo, YouTube nativo, `ssh`). Cifraban AES por programa, a unos 20 MB/s. Ahora usan las instrucciones del procesador, como el navegador desde el 1002.
- **Discos ext4.** La suma CRC32C usa la instrucción del procesador, en lugar de una tabla y octeto a octeto.

Quien no tenga esas instrucciones sigue con lo de antes. `soma.simd=off` quita lo de la VPN. aarch64 no cambia.

La WiFi no entra aquí: esas tramas ya las descifra la tarjeta (175).

## Pruebas

- `tests/test_cifra_simd_1639.c`: todas las longitudes de 0 a 1600, desde cualquier posición, sobre sí mismo y con el contador dando la vuelta, contra los bucles de siempre; el ejemplo de la RFC 8439; y la suma de ext4, bit a bit. Con `banco`, los tiempos.
- `tests/test_gcm_hw_1002.c` y `tests/test_ext4*`: las de siempre.
