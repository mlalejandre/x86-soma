# SOMA_1135_RADAR - usar el 5 GHz del router aunque vaya por un canal con radar

Sale del informe del T480s del 26-12 (12:15). SOMA iba por 2,4 GHz, a 65 Mbit/s, y el router tenía su 5 GHz en el canal 116, que se oía mejor (-62 dBm) y del que se pueden esperar 234. El 1115 dejaba esos canales
siempre los últimos.

Los canales 52 a 144 los comparte la WiFi con radares. Si el router oye uno, tiene que irse a otro canal en el momento. Los demás sistemas los usan con normalidad, y el equipo solo tiene que seguir al router.

- Un canal con radar cuenta ahora **la mitad de lo que promete**. Se elige si da más del doble que lo demás: con ese router, 117 contra 32.
- **SOMA atiende al aviso de cambio de canal** que el router pone en sus balizas: suelta la conexión en cuanto lo lee y busca de nuevo. Antes tardaba unos 4 segundos en notar que faltaban balizas.
- Si el punto elegido falla, o se pierde antes de un minuto, se prueba otro, como desde el 1115.
- `wifi banda senal` sigue siendo lo de antes, con los canales con radar los últimos. `wifi banda 2` se queda en 2,4 GHz.

## Pruebas

`tests/test_iwl_rx_447.c`, con el controlador de verdad: el orden con la red de ese informe, sin tanta ventaja, y con un fallo; el aviso corto y el largo, cortado, para el mismo canal y de otro router. 213 comprobaciones.
**Sin comprobar en el T480s**: QEMU no emula la tarjeta. En `navegador diagnostico`, el renglón `WiFi` tiene que decir `5 GHz` y `canal 116`.

Si vuelve de 5 a 2,4 GHz porque el router oyó un radar, se queda en 2,4 hasta la siguiente conexión.

Archivos: `src/arch/x86_64/iwl.c`. No toca archivos protegidos.
