# Parche 397 · Seguridad: las claves de SSH y de la VPN, fuera del alcance del agente

**Hace falta `make`.** Requiere el 396.

```
python3 parche_397_claves_red.py
python3 parche_397_claves_red.py --comprobar
```

Para quitarlo: `python3 parche_397_claves_red.py --revertir`.

## Por qué

El cliente SSH (370) guarda en `/etc/ssh_clave_soma` la semilla Ed25519 con la que SOMA entra en tus equipos, y la VPN
(371) guarda en `/etc/vpn_perfiles.conf` los `.conf` de WireGuard, con su `PrivateKey`. Las dos llegaron después de la lista
de secretos del agente (387) y del llavero (395), así que:

- un agente podía hacer `cat /etc/ssh_clave_soma` (`cat` es una orden segura) y meter la clave en su respuesta;
- con contraseña de sesión, el resto de claves iban cifradas en el disco y estas dos no.

## Qué cambia

| Archivo | El agente lo lee | El agente lo cambia (VFS) | En el llavero |
|---|---|---|---|
| `/etc/ssh_clave_soma` | no (nuevo) | no (nuevo) | sí (nuevo) |
| `/etc/vpn_perfiles.conf` | no (nuevo) | no (nuevo) | sí (nuevo) |
| `/etc/tls_confianza.pem` | sí | no (nuevo) | no |
| `/etc/ssh_conocidos` | sí | no (nuevo) | no |
| `/etc/agente_red.conf` | sí | no (nuevo) | no |

Las órdenes del terminal ya no dejaban a un agente escribir en `/etc` (`agent_path_protected`, con la ruta normalizada). Lo
nuevo es la segunda barrera en el VFS (`agent_no_modifica`), por si una orden futura olvida esa comprobación. Esos tres
archivos son los que más daño harían: una autoridad TLS propia permite leer todo el HTTPS (la clave de la IA incluida), una
huella SSH cambiada permite suplantar un equipo y `agente_red.conf` decide a dónde puede conectarse el propio agente.

Con el llavero cerrado (antes del primer desbloqueo tras arrancar):

- SSH no genera una identidad nueva. `ssh clave` dice que la clave está en el llavero, e instalarla en un equipo avisa.
- La VPN no da por leídos los perfiles: los vuelve a leer al desbloquear, y guardar uno avisa en vez de perderlo.

Si ya tenías llavero, los dos archivos se cifran solos la próxima vez que desbloqueas (`llavero_abre` cifra todo lo que le
toca y aún está sin cifrar). Las copias de seguridad (`tools/datos.py exportar`) ya los dejaban fuera: el nombre contiene
`clave` o termina en `.conf`.

## Pruebas

- `tests/test_claves_red_397.c` (en `make test` y `make ci`): rutas con `//`, `/./`, `..` y sin barra inicial; lo que
  sigue libre (`/etc/ssh_equipos.conf`, `/usuario/ssh_clave_soma`, nombres parecidos).
