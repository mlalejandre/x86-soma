# Parche 610 — Registro del sistema persistente, con visor

<!-- SOMA_610_REGISTRO -->

Sugerencia 20 de la valoración. Lo que contaba el sistema (`dmesg`) se perdía al apagar. Tras un fallo no quedaba nada que mirar.

## Qué hace

- **Se guarda**:
  - en `/etc/registro.log`, cada minuto si ha cambiado y al apagar o reiniciar;
  - al arrancar, el del arranque anterior pasa a `/etc/registro.anterior.log`.
- **Sesión que no se cerró bien**:
  - Al arrancar se deja la marca «en marcha» en `/etc/registro.estado`, y al apagar o reiniciar bien se cambia a «apagado».
  - Si al arrancar sigue en «en marcha», la sesión anterior terminó de golpe: un fallo del núcleo, un corte de luz o un cuelgue.
  - Entonces sale un aviso, que queda en el centro de avisos: «La sesión anterior no se cerró bien… Monitor del sistema >
    Registro > Anterior».
  - En el registro anterior está lo último que contó, como mucho un minuto antes del final.
- **Monitor del sistema > Registro** (tecla 9), una sección nueva:
  - «Este arranque» (se actualiza solo) o «Anterior»;
  - filtros «Todo», «Avisos» y «Errores»;
  - lo que se escribe busca (Esc borra);
  - la rueda va hacia atrás;
  - errores en rojo y avisos en ámbar, con su marca a la izquierda.
- **Orden `registro`** con las opciones `[anterior] [errores|avisos] [N | todo] [texto]`. Por defecto da las últimas 40 líneas,
  con «E» delante de los errores y «A» delante de los avisos. El agente puede usarla, porque es de solo lectura.

La clasificación es por palabras (error, fallo, failed, panic, aviso, falta, no se pudo…). Es orientativa: alguna línea normal
puede salir marcada.

## Comprobado

`tests/prueba_registro_610.py` (QEMU con un disco de verdad, tres arranques seguidos):
1. Primer arranque: se escribe una marca y se reinicia.
2. Segundo arranque:
   - `registro anterior` tiene la marca del primero, que se cerró bien;
   - el filtro de errores solo trae errores;
   - se provoca un fallo del núcleo (`crash`).
3. Tercer arranque:
   - el anterior «no se cerró bien», se dice y sale el aviso, con lo que había contado antes del fallo;
   - el Monitor enseña la sección Registro con errores y avisos marcados (captura).

x86_64 y aarch64 compilan. Necesita `make`.
