# Parche 1000: HTTP/2: todo lo de una web se pide a la vez por una sola conexión

<!-- SOMA_1000_HTTP2 -->

## Qué falta

- Prioridades: se pide todo a la vez y el servidor decide el orden. Los navegadores dicen qué corre más prisa.
- HTTP/3 (sobre UDP).
- Dos servidores con el mismo certificado y la misma dirección podrían compartir conexión. Cada nombre abre la suya.
- `text-wrap: pretty` se acepta y no cambia nada. El reparto de `balance` no siempre coincide palabra por palabra con el de Chrome.
