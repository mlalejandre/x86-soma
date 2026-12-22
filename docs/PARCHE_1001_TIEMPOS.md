# Parche 1001: el aviso de «página cargada» llega cuando de verdad ha cargado, y las webs pueden medir su velocidad

<!-- SOMA_1001_TIEMPOS -->

## Qué falta

- `layout-shift`, `longtask` y `event` no se miden. No figuran entre los tipos admitidos, que es lo que miran las webs.
- El `load` no espera a los marcos (`<iframe>`).
- Descifrar HTTPS va a unos 14-25 MB/s porque se hace por software. Con las instrucciones del procesador (AES-NI) sería decenas de veces más rápido; hace falta tocar un archivo protegido.
