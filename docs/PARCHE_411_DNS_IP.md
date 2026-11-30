# Parche 411 · SSH conecta con una IP en el equipo real

**Hace falta `make`** y volver a grabar el pendrive. Requiere el 410.

```
python3 parche_411_dns_ip.py
python3 parche_411_dns_ip.py --comprobar
```

## Lo que pasaba

En el T480s, la aplicación SSH veía el servidor con «Buscar en mi red» (`192.168.1.99`, OpenSSH 10.0), pero «Conectar» decía
«no encuentro el equipo 192.168.1.99».

- «Buscar en mi red» prueba el puerto 22 de cada dirección: no pasa por el DNS.
- «Conectar» va por el túnel SSH de ring 3 (`src/user/sshtun.c`), que llama a `dns_resolve(host)` (la llamada `SYS_NET_DNS`).
- `dns_resolve` (`src/net/dns.c`) **siempre** mandaba una consulta DNS, también con «192.168.1.99».
  - En QEMU el DNS es el de QEMU (10.0.2.3), que se lo pasa al Mac, y el Mac contesta con la propia IP: funcionaba.
  - El router de casa contesta «no existe»: fallaba.
- El navegador, el correo y la VPN no fallaban porque miraban antes si era una IP. El túnel SSH, YouTube y las órdenes `dns` y
  `http` del terminal no lo miraban.

## Qué cambia

- `src/net/dns_ip.h`: `dns_ip_literal(s, ip)`, función pura. Acepta exactamente `a.b.c.d`, con partes de 1 a 3 cifras hasta 255,
  y nada más: ni espacios, ni una quinta parte, ni nombres que empiezan por cifra como `3com.com`.
- `dns_resolve` la usa al principio: si es una IP, la devuelve sin tocar la red. Así se arregla para todos los que la llaman.

## Prueba

`tests/test_dns_ip_411.c` (`make test`) compila el `src/net/dns.c` real con una red falsa (`tests/stubs_dns_411/`) que cuenta los
paquetes que salen y hace de servidor DNS:

- 16 textos que **no** son una IP, y que la salida no se toca;
- `dns_resolve("192.168.1.99")` da la IP sin enviar nada. Sin el parche enviaba una consulta: la prueba lo detecta;
- `dns_resolve("ejemplo.com")` sigue enviando la consulta y lee la respuesta.
