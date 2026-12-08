# Parche 613 — Carpetas compartidas de la red (cliente SMB)

<!-- SOMA_613_SMB -->

Sugerencia 19 de la valoración. SOMA abre las carpetas compartidas de Windows, de Samba y de un NAS: lista lo que hay, baja
archivos a Mi unidad o a un USB y sube archivos al servidor.

## Cómo se usa

- `smb lista //equipo[:puerto]/recurso[/carpeta] [usuario clave]`: lo que hay en la carpeta, con carpetas y tamaños. El equipo
  puede ser un nombre (se busca por DNS) o una IP.
- `smb baja //equipo/recurso/archivo /usuario/destino [usuario clave]`: lo baja a Mi unidad o a un USB, del tamaño que sea
  (en trozos de 16 MiB).
- `smb sube /usuario/origen //equipo/recurso/destino [usuario clave]`: lo sube; si ya existe se sustituye.
- `smb guarda //equipo usuario clave`: recuerda las credenciales de ese equipo y ya no hace falta escribirlas.
- Sin usuario ni credenciales guardadas se entra como invitado, si el servidor lo deja.

## Cómo funciona

- **Protocolo**: SMB2, dialectos 2.0.2 y 2.1, que entienden Windows desde Vista, Samba y los NAS actuales. SMB1 no se usa:
  es inseguro y los sistemas actuales lo traen apagado.
- **Autenticación**: NTLMv2 (MD4, MD5 y HMAC-MD5 en `src/net/smb_md.c`). La contraseña nunca viaja: solo la respuesta al reto.
- **Firma**: si el servidor la exige, cada mensaje se firma con HMAC-SHA256 y se comprueba la firma de cada respuesta.
- **Aislamiento**: la conexión y todo lo que manda el servidor se tratan en `smbsvc`, un proceso de ring 3 con permisos de red
  y nada más, uno por operación y por trozo. En el núcleo solo se escriben o se leen los datos del archivo.
- **Credenciales**: en `/etc/secreto/smb.conf`. Los agentes no leen `/etc/secreto` y los exportadores no lo incluyen. Las copias
  en memoria con la contraseña se borran al terminar.
- **Límites para el agente**: solo puede listar. Bajar, subir y guardar credenciales los hace la persona.
- **Qué no se sube**: nada de `/etc` ni archivos `.conf`, porque pueden llevar claves.

## Qué falta

- Explorador gráfico: de momento es una orden de terminal y del agente.
- Cifrado SMB3: los servidores que lo exigen (no es lo normal en casa) no se pueden abrir.
- Búsqueda de equipos en la red (NetBIOS o WS-Discovery): hay que escribir el nombre o la IP.

## Pruebas

- `tests/test_smb_613.py` (en `make test`): el cliente contra un servidor de impacket, con los vectores de MD4, MD5 y NTLMv2,
  lista con tildes, bajada de 300 KiB, subida de 150 KiB, contraseña mala, recurso y archivo inexistentes. Sin impacket se omite.
- `tests/prueba_smb_613.py` (QEMU): lista, contraseña mala, bajada de 20 MiB en dos trozos que llega igual, credenciales
  guardadas, subida que llega igual, un `.conf` que no se sube.
