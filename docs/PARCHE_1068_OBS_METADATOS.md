# Parche 1068: observatorio: lo que cada emisor dice de sí mismo

<!-- SOMA_1068_OBS_METADATOS -->

Va encima del 1067. El Observatorio entero está explicado en `docs/OBSERVATORIO.md`.

## Qué hace

`src/core/obs_meta.h` lee, sin memoria propia, los campos públicos de balizas y anuncios:

- **Wi-Fi**: carga de la celda (clientes y ocupación del canal), HT/VHT/HE/EHT, país, nombre del aparato (WPS, Cisco, Aruba), el
  fabricante del chip, y el reloj de la baliza: de él salen el tiempo encendido y los reinicios.
- **Bluetooth**: las marcas del anuncio, los servicios, la clase de aparato (Apple, Microsoft, Fast Pair), las balizas iBeacon y
  Eddystone, el intervalo entre anuncios, y los sensores abiertos: BTHome v2 y Ruuvi.

La ficha del emisor lo enseña, la lista lo resume y el diario apunta los reinicios de un router.

Lo que se deja fuera a propósito: el contenido de los anuncios de proximidad de Apple (dicen qué está haciendo el teléfono) y el
identificador permanente de WPS.

## Pruebas

`tests/test_obs_meta.c`: cada campo con tramas de ejemplo y con tramas rotas o al azar.
