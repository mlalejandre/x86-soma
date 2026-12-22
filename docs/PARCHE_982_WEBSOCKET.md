# Parche 982: conexiones en directo (WebSocket) y direcciones web según la norma

<!-- SOMA_982_WEBSOCKET -->

## Qué falta

- Compresión de los mensajes (`permessage-deflate`): se habla sin comprimir, que todos los servidores admiten.
- `BroadcastChannel` entre ventanas: cada una es un proceso.
