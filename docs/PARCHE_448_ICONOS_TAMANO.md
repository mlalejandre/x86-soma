# Parche 448: tamaño de los iconos del escritorio

Los iconos de las aplicaciones del escritorio se pueden poner más grandes o más pequeños, en cinco tamaños:

| Tamaño | Escala | Lado del icono (pantallas de 650 px de alto o más) |
|--------|--------|------------------------------------------------------|
| Muy pequeños | 60 % | 52 px |
| Pequeños | 80 % | 70 px |
| **Normales** | 100 % | 88 px (como siempre) |
| Grandes | 125 % | 110 px |
| Muy grandes | 150 % | 132 px |

## Cómo se cambia

- **Ctrl + rueda del ratón** sobre el escritorio (donde no haya una ventana): hacia arriba, más grandes; hacia abajo, más pequeños.
  Un aviso dice el tamaño elegido.
- **Ajustes > Pantalla y ratón > Iconos del escritorio**: los cinco tamaños. *Restablecer* vuelve a los normales.
- En el terminal: `escritorio iconos grandes` (o `muy grandes`, `normales`, `pequenos`, `muy pequenos`, `mas`, `menos`);
  `escritorio iconos` dice el tamaño actual.

Se guarda en `/etc/escritorio.conf` (una línea `TAMANO 125`, junto a las posiciones de los iconos que se hayan movido).

## Cómo se colocan

- La rejilla del escritorio (columnas, filas y márgenes) crece o mengua con los iconos, así que no se pisan; los iconos que el
  usuario colocó a mano siguen en su sitio (se guardan en milésimas de pantalla) y se ajustan a la rejilla nueva.
- Con los iconos **normales** todo queda exactamente como antes.
- **Grandes**: las filas que no caben por encima de los botones de apagar y reiniciar pasan a una columna más hacia el centro (la
  de la izquierda hacia la derecha y la de la derecha hacia la izquierda), y la fila de arriba baja lo justo para que los rótulos
  de los grupos no queden debajo del recuadro de estado.
- **Pequeños**: las columnas no se juntan tanto como para que se pisen los rótulos («ASISTENTES», «SISTEMA»…).
- Si la pantalla no da para el tamaño elegido (sin que los iconos se monten, sin juntarse los grupos de los dos lados y sin tapar
  el orbe), se usa el mayor que quepa, y si no cabe ninguno mayor, el normal con su disposición de siempre: a 1366 x 768 caben los
  pequeños y los normales; a 1920 x 1080, todos. Al volver a una resolución mayor se recupera el elegido.
- Los dibujos de los iconos son vectoriales: se dibujan a su tamaño, nítidos (la caché de dibujos solo reserva sitio para 144 px
  si se eligen los grandes).

## Cómo se ha probado

En QEMU a 1920 x 1080 y 960 x 540: los cinco tamaños desde Ajustes y desde el terminal, que se guarda y se lee al arrancar, y
que a 960 x 540 «muy grandes» vuelve a la disposición normal. Núcleo x86_64 y aarch64 con `-Werror`. Ctrl + rueda no se puede
probar en QEMU (no deja mantener Ctrl pulsado mientras se mueve la rueda): pruébalo en el portátil.

## Archivos

`src/ui/gui_iconos.c`, `src/ui/gui_ventanas.c`, `src/ui/gui.c`, `src/ui/gui.h`, `src/apps/settings.c`, `src/agent/shell_apps.c`.
