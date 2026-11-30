# Parche 407 · Fluidez: arrastrar una ventana va más fino

**Hace falta `make`.** Requiere el 406.

```
python3 parche_407_arrastre.py
python3 parche_407_arrastre.py --comprobar
```

## Lo que pasaba

Medido en QEMU (1 núcleo) con puntos de control temporales en el bucle del escritorio:

- Arrastrando una ventana, cada movimiento del ratón solo cambiaba la posición guardada de la ventana y repintaba el puntero.
  La ventana se movía de verdad en el siguiente **fotograma completo**, que redibuja el orbe (halo y cintas) y la ventana:
  38-46 ms cada uno mientras se arrastra.
- Para que el arrastre respondiese, el 164D ponía el orbe a 50 fps durante el arrastre. Con un núcleo eso se comía la CPU,
  y la ventana iba a ~38 posiciones por segundo.
- La capa del 207, que guarda el fondo una vez por latido para no recalcular el orbe en cada repintado, **no se usaba**
  mientras el orbe tenía una respuesta en pantalla (el saludo «¡Hola! Soy SOMA…» se queda ahí). `orbe capa` decía
  «reutilizados 0», con el motivo «resp».

## Qué cambia (solo mientras se arrastra o se cambia el tamaño de una ventana)

1. **En cada movimiento**, como mucho cada 16 ms, se recompone el escritorio sobre la capa guardada (`her_refresh_all`): la
   ventana sigue a la mano sin esperar al orbe.
2. **El orbe late a 10 fps** (como mucho 250 ms, el doble de lo que cuesta un fotograma). Cada latido renueva la capa.
3. **La capa vale aunque haya respuesta**: la caja guardada se amplía al texto (980 px centrados, hasta abajo). Si el texto
   se está animando, se ve a 10 fps durante el arrastre.
4. **El orbe no se recorta bajo la ventana**: el recorte (`ofx_occ`, 153) ahorraba dibujar lo que tapaba la ventana, pero esa
   parte se destapa al moverla. Además, el recorte cambiaba la firma de la capa en cada latido y la invalidaba.

Fuera del arrastre todo sigue igual.

## Medida

QEMU, 1 núcleo, arrastrando la Calculadora con movimientos cada 8 ms durante ~6 s:

| | antes | después |
|---|---|---|
| fotogramas completos (orbe) | 223 | 56 |
| recomposiciones sobre la capa | 0 | 270 |
| posiciones de la ventana por segundo | 38 | 56 |

`orbe capa` durante el arrastre: 212 repintados reutilizados (antes 0).
