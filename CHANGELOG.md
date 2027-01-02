# Historial de cambios

## v0.3.0-prebeta — fase pre-beta

Primera versión que se publica como **pre-beta**: el sistema es usable a diario en el emulador y en el ThinkPad T480s, pero
todavía es software experimental. Esta fase sirve para encontrar fallos con más gente y más hardware antes de una beta.
Desde el parche 311, lo que llega de Internet (páginas, correo, YouTube, noticias, TLS) y el motor de IA se procesan en
servicios aislados de ring 3; el escritorio y las aplicaciones siguen en ring 0.

<!-- SOMA_1651_ESCRIBE_ANTES -->
### Escribir los dictados largos sin esperar al final (apagado) (1651)

- Con `soma.dictado_escribe=on`, en un dictado de más de 29 s cada trozo terminado se escribe sin soltar Alt. Solo lo que ya no puede cambiar, y no en el panel ni en la Terminal.
- Apagado de serie: con esto, Esc ya no borra lo escrito.
- Ver [docs/PARCHE_1651_ESCRIBE_ANTES.md](docs/PARCHE_1651_ESCRIBE_ANTES.md).

<!-- SOMA_1650_MICRO_SIN_HUECOS -->
### El micrófono no pierde trozos si el sistema se atasca (1650)

- La captura guarda 5,4 s sin recoger (eran 0,68) y al parar recoge lo que quede. Antes, un atasco de más de 0,6 s se comía un trozo del dictado sin avisar.
- Si aun así falta algo, SOMA lo dice al escribir el texto.
- `voz mide` dice si la voz llegó bien, saturada, muy baja o con mucho ruido.
- Ver [docs/PARCHE_1650_MICRO_SIN_HUECOS.md](docs/PARCHE_1650_MICRO_SIN_HUECOS.md).

<!-- SOMA_1649_TEXTO_VIVO -->
### Se ve lo que SOMA va entendiendo (1649)

- Mientras se mantiene Alt, encima de la tarjeta del dictado salen los dos últimos renglones de lo ya reconocido.
- Solo es para verlo: el texto se escribe al soltar. `escritorio dictado prueba` lo enseña sin micrófono.
- `soma.dictado_vivo=off` lo quita.
- Ver [docs/PARCHE_1649_TEXTO_VIVO.md](docs/PARCHE_1649_TEXTO_VIVO.md).

<!-- SOMA_1648_DICTADO_PAUSA -->
### El dictado empieza en la pausa (1648)

- Al callar 0,3 s se empieza a reconocer sin esperar a que se suelte Alt. Si se sigue hablando, se descarta.
- El texto es el mismo: lo adelantado solo vale si es exactamente el audio final.
- `soma.dictado_pausa=off` lo quita.
- Ver [docs/PARCHE_1648_DICTADO_PAUSA.md](docs/PARCHE_1648_DICTADO_PAUSA.md).

<!-- SOMA_1647_DICTADO_ADELANTADO -->
### El modelo del dictado se carga mientras se habla (1647)

- A los 350 ms de mantener Alt se lanza el programa, que carga el modelo y se calienta mientras se habla. Al soltar solo queda reconocer.
- El audio llega por memoria; `/voz/dictado.wav` se guarda después de entregar el texto.
- El modelo no se queda cargado entre dictados. `soma.dictado_previo=off` lo quita.
- Ver [docs/PARCHE_1647_DICTADO_ADELANTADO.md](docs/PARCHE_1647_DICTADO_ADELANTADO.md).

<!-- SOMA_1646_DICTADO_FIEL -->
### Los dictados largos ya no pierden frases (1646)

- En grabaciones reales de más de 30 s se perdía una de cada cuatro palabras. Ahora se parten en las pausas: de un 28,8 % de error a un 6,4 %.
- Decir «gracias por ver» o «suscríbete» ya no borra el dictado entero.
- Con mucho ruido de fondo, o con la señal desplazada, se reconoce lo que haya en vez de decir que no se oye ninguna voz.
- `soma.dictado_trozos=off` y `soma.dictado_fiel=off` vuelven a lo de antes.
- Ver [docs/PARCHE_1646_DICTADO_FIEL.md](docs/PARCHE_1646_DICTADO_FIEL.md).

<!-- SOMA_1645_RECONOCER_AGIL -->
### El dictado trabaja menos para lo mismo (1645)

- El programa de voz pedía 414 MiB que no usaba, y SOMA los reservaba y borraba en cada dictado. Ya no.
- La cuenta más repetida del reconocimiento se hace de cuatro en cuatro, con el resultado idéntico bit a bit.
- `soma.dictado_agil=off` vuelve a la cuenta de antes.
- Ver [docs/PARCHE_1645_RECONOCER_AGIL.md](docs/PARCHE_1645_RECONOCER_AGIL.md).

<!-- SOMA_1644_BANCO_DICTADO -->
### Un banco de pruebas para el dictado (1644)

- `tools/banco_dictado.py` mide el dictado con 180 audios, sintéticos y de personas: palabras cambiadas, omitidas e inventadas, y el tiempo de cada etapa.
- Nuevo `voz mide`: desglosa en el portátil lo que tarda el último dictado y lo guarda en `/voz/medida_dictado.txt`. El dictado funciona igual.
- Ver [docs/PARCHE_1644_BANCO_DICTADO.md](docs/PARCHE_1644_BANCO_DICTADO.md).

<!-- SOMA_1643_BIOS_ANTIGUA -->
### El pendrive arranca también sin UEFI (1643)

- El mismo pendrive arranca en equipos con BIOS antigua, con el mismo menú y el mismo SOMA. Con UEFI no cambia nada: el `BOOTX64.EFI` y las particiones son los de siempre.
- Para guardar archivos en esos equipos hace falta USB 3.0. `--sin-bios` en `construyeimagen.py` lo deja solo con UEFI.
- Ver [docs/PARCHE_1643_BIOS_ANTIGUA.md](docs/PARCHE_1643_BIOS_ANTIGUA.md).

<!-- SOMA_1642_AHORRO_A_PRUEBA -->
### Ahorro a prueba, para medir en el T480s (1642)

- Nuevo `ahorro`: seis mejoras de consumo y velocidad que solo se pueden juzgar en el portátil (PCID, C8, C10, ASPM L1, NVMe dormido y WiFi por interrupciones). Apagadas de serie: nada cambia hasta encenderlas.
- `ahorro mide` las compara en unos 4 minutos y deja el resultado en `ENERGIA.TXT` del pendrive.
- Ver [docs/PARCHE_1642_AHORRO_A_PRUEBA.md](docs/PARCHE_1642_AHORRO_A_PRUEBA.md).

<!-- SOMA_1641_DISCO_AVISA -->
### Los discos avisan (1641)

- NVMe y SATA usan interrupciones: mientras un disco lento trabaja, el procesador baja del 99 % al 9 %, en el mismo tiempo.
- `irq` enseña si funcionan; `soma.disco_avisa=off` lo quita.
- Ver [docs/PARCHE_1641_DISCO_AVISA.md](docs/PARCHE_1641_DISCO_AVISA.md).

<!-- SOMA_1640_USB_AVISA -->
### El USB avisa (1640)

- El controlador USB usa interrupciones: con teclado y ratón USB, el hilo que los atiende pasa de 496 despertares por segundo a 10.
- Leer o escribir en un disco USB ya no ocupa el núcleo 0 mientras se espera.
- El hilo del sonido duerme cuando no suena nada.
- Si un controlador no avisa bien, se vuelve solo a lo de antes. `irq` lo cuenta; `soma.usb_avisa=off` lo quita.
- Ver [docs/PARCHE_1640_USB_AVISA.md](docs/PARCHE_1640_USB_AVISA.md).

<!-- SOMA_1639_CIFRADO_AGIL -->
### Cifrar cuesta menos (1639)

- La VPN cifra casi el doble de rápido (ChaCha20 con AVX2 o SSE2).
- Los túneles TLS y SSH usan las instrucciones AES del procesador, como el navegador.
- La suma de los discos ext4, con la instrucción CRC32.
- Ver [docs/PARCHE_1639_CIFRADO_AGIL.md](docs/PARCHE_1639_CIFRADO_AGIL.md).

<!-- SOMA_1638_FOTOS_SIMD -->
### Las fotos se abren en la mitad de tiempo (1638)

- JPEG y PNG se abren entre 1,5 y 2,5 veces más rápido, con los mismos puntos: los programas que los leen usan SSE2.
- El descompresor de zip, páginas web y PNG lee los códigos de varios en varios.
- Ver [docs/PARCHE_1638_FOTOS_SIMD.md](docs/PARCHE_1638_FOTOS_SIMD.md).

<!-- SOMA_1637_BLOQUES_GRANDES -->
### Los bloques grandes, aparte y con páginas de 2 MiB (1637)

- Los bloques de 1 MiB o más del núcleo van en su propia zona, con páginas de 2 MiB, y al soltarlos la memoria vuelve al sistema. Con una ventana translúcida, 12 MiB menos.
- Detrás de cada uno hay un hueco sin memoria: salirse es un fallo en el acto.
- `oomtest` vuelve a pasar: fallaba desde el 606 por contar como perdidas las tablas de páginas de las pilas.
- `heap` los enseña; `soma.grandes=off` lo quita.
- Ver [docs/PARCHE_1637_BLOQUES_GRANDES.md](docs/PARCHE_1637_BLOQUES_GRANDES.md).

<!-- SOMA_1636_CAPAS_JUSTAS -->
### La transparencia, a la medida de la ventana (1636)

- Las dos capas de la ventana translúcida ocupan lo que la ventana, no la pantalla entera (eran 16 MiB a 1920x1080). Lo que se ve es idéntico.
- Ver [docs/PARCHE_1636_CAPAS_JUSTAS.md](docs/PARCHE_1636_CAPAS_JUSTAS.md).

<!-- SOMA_1635_DIBUJO_SIMD -->
### Las mezclas del escritorio, de ocho en ocho puntos (1635)

- Las ventanas translúcidas, las sombras, los fundidos, el texto suavizado y las imágenes con transparencia se mezclan con AVX2 o SSE2, sin un punto de diferencia. También en las páginas del navegador.
- `cpus` dice qué se usa; `soma.simd=off` lo quita.
- Ver [docs/PARCHE_1635_DIBUJO_SIMD.md](docs/PARCHE_1635_DIBUJO_SIMD.md).

<!-- SOMA_1634_QR_PANICO -->
### El pánico, en un código QR (1634)

- La pantalla de pánico lleva un código QR: la cámara del móvil abre un aviso en GitHub con la excepción, la etapa, la pila y lo último del registro.
- Ver [docs/PARCHE_1634_QR_PANICO.md](docs/PARCHE_1634_QR_PANICO.md).

<!-- SOMA_1633_DIAGNOSTICO -->
### Modo diagnóstico del arranque (1633)

- Entrada nueva en el menú de arranque: guarda el registro en `ARRANQUE.TXT` del pendrive en cada etapa y, si una se queda parada, apunta dónde y reinicia.
- Entra sola si el arranque anterior no llegó al escritorio; si tampoco llega, a prueba de fallos; y si tampoco, el menú.
- A prueba de fallos también se guarda `INFORME.TXT`.
- Hay que grabar la imagen nueva del pendrive para tener `ARRANQUE.TXT`.
- Ver [docs/PARCHE_1633_DIAGNOSTICO.md](docs/PARCHE_1633_DIAGNOSTICO.md).

<!-- SOMA_1632_CAJA_NEGRA -->
### La caja negra (1632)

- Si SOMA se cuelga o cae, el arranque siguiente recupera su registro entero de la memoria y lo guarda en `INFORME.TXT`, aunque el fallo fuera antes de tener disco.
- Tras un pánico, una tecla reinicia el equipo sin perderlo.
- `dmesg anterior` lo enseña.
- Ver [docs/PARCHE_1632_CAJA_NEGRA.md](docs/PARCHE_1632_CAJA_NEGRA.md).

<!-- SOMA_1631_INFORME -->
### Un informe de arranque que sirva para arreglar un equipo ajeno (1631)

- `INFORME.TXT` lleva el registro desde el principio, la configuración de lo que no tiene driver, el mapa de memoria, los dispositivos USB y ACPI y la red.
- Salen tapados los nombres de tus redes y aparatos, los números de serie y media dirección MAC.
- Arreglado: escribir `usb` en la Terminal dejaba unos segundos sin disco a un SOMA arrancado de un pendrive si no había ratón o teclado USB.
- Ver [docs/PARCHE_1631_INFORME.md](docs/PARCHE_1631_INFORME.md).

<!-- SOMA_1630_MAQUINAS_MODULO -->
### Las máquinas, fuera del núcleo (1630)

- Los programas de las consolas, el Deconstructor, SOMA PC y SOMA Mac ya no ocupan memoria dentro del núcleo desde el arranque: van comprimidos en `programas.mod` y se abren con su aplicación.
- Ver [docs/PARCHE_1630_MAQUINAS_MODULO.md](docs/PARCHE_1630_MAQUINAS_MODULO.md).

<!-- SOMA_1629_ANILLOS -->
### Los anillos de las conexiones se devuelven (1629)

- Después de navegar, la memoria de las conexiones cerradas (hasta 54 MiB) vuelve al sistema a los diez segundos. Antes se quedaba cogida hasta apagar.
- Las conexiones atascadas caducan también con la red en calma.
- `red` dice cuánto ocupan.
- Ver [docs/PARCHE_1629_ANILLOS.md](docs/PARCHE_1629_ANILLOS.md).

<!-- SOMA_1628_BSS_PEREZOSO -->
### Las tablas grandes no gastan memoria hasta que se usan (1628)

- SOMA arranca con 40 MiB menos: las tablas de Consolas, la Juegoteca y las demás aplicaciones solo ocupan lo que se usa de ellas, y lo que sobraba de la reserva del núcleo se reparte.
- `ram -v` dice cuánto ocupan; `ram prueba` las comprueba con todos los núcleos a la vez.
- `make size-check` vigila que el `.bss` no vuelva a crecer (10 MiB).
- Ver [docs/PARCHE_1628_BSS_PEREZOSO.md](docs/PARCHE_1628_BSS_PEREZOSO.md).

<!-- SOMA_1627_INTEL_PANEL -->
### Preguntar al panel qué sabe hacer (1627)

- `pantalla panel` lee del panel del portátil si sabe refrescarse solo (PSR), que es donde más queda por ahorrar con el escritorio quieto. Solo lee.
- `escritorio banco intel` lo apunta en su informe.
- Ver [docs/PARCHE_1627_INTEL_PANEL.md](docs/PARCHE_1627_INTEL_PANEL.md).

<!-- SOMA_1626_MODELADO_RAPIDO -->
### La vista de Modelado 3D, en varios núcleos (1626)

- Girar y mover la cámara en Modelado 3D cuesta mucho menos: 12,8 ms por fotograma antes, 7,8 con un solo núcleo ahora, y repartido entre los que haya. La imagen es la misma, punto a punto.
- Llevarlo a la gráfica no compensaba: la ventana necesita de vuelta la profundidad y los objetos.
- Ver [docs/PARCHE_1626_MODELADO_RAPIDO.md](docs/PARCHE_1626_MODELADO_RAPIDO.md).

<!-- SOMA_1625_VIDEO_GRAFICA -->
### Los colores del vídeo, por la gráfica (1625)

- Con `pantalla filtro on`, a pantalla completa los colores de cada fotograma los pone la gráfica Intel. El procesador mueve 9 MB por fotograma de 1080p en vez de 24 y deja de convertir.
- Los colores son los mismos, punto a punto: se comprueba antes de encenderlo.
- Ver [docs/PARCHE_1625_VIDEO_GRAFICA.md](docs/PARCHE_1625_VIDEO_GRAFICA.md).

<!-- SOMA_1624_FILTRO_GRAFICA -->
### Los modos de imagen de Consolas, por la gráfica (1624)

- A pantalla completa, Nítida, Líneas, CRT y LCD los puede hacer la gráfica Intel, al tamaño exacto del panel (antes, a 1280x960 y estirados). El procesador deja de filtrar.
- Viene apagado. `pantalla filtro on` comprueba antes que salga lo mismo que con el procesador.
- `escritorio banco intel` enseña al final cuatro segundos de CRT hecho por la gráfica.
- Ver [docs/PARCHE_1624_FILTRO_GRAFICA.md](docs/PARCHE_1624_FILTRO_GRAFICA.md).

<!-- SOMA_1623_INTEL_CALCULO -->
### Programas propios en los núcleos de la gráfica (1623)

- El motor 3D de la Intel ejecuta programas de SOMA. Los dos primeros hacen los modos de imagen de Consolas: Nítida, Líneas, CRT y LCD.
- `pantalla motor` los prueba: hace tres imágenes, las compara punto a punto con las del procesador y dice cuánto ha tardado cada uno.
- `tools/eu_compila.py` traduce los programas en el PC. Para compilar SOMA no hace falta.
- Ver [docs/PARCHE_1623_INTEL_CALCULO.md](docs/PARCHE_1623_INTEL_CALCULO.md).

<!-- SOMA_1622_INTEL_DE_SERIE -->
### La gráfica del T480s, encendida de serie (1622)

- Cambio de búfer, puntero por hardware y plano escalado para el vídeo y los juegos ya no hay que pedirlos en la UHD 620 del T480s, donde se han visto bien. En las demás Intel siguen apagados.
- `pantalla cambio | puntero | plano off` los quita. Las medidas del portátil, en [docs/GRAFICA_T480S.md](docs/GRAFICA_T480S.md).
- Ver [docs/PARCHE_1622_INTEL_DE_SERIE.md](docs/PARCHE_1622_INTEL_DE_SERIE.md).

<!-- SOMA_1621_TRES_MEMORIAS -->
### Con la gráfica, arrastrar no cuesta más (1621)

- Con el cambio de búfer de la Intel, SOMA copiaba casi la pantalla entera en cada fotograma al arrastrar: 7,9 W en vez de 5,7 en el T480s. Ya copia solo lo que cambia.
- `pantalla cambio off` podía dejar el escritorio parado. Arreglado.
- Ver [docs/PARCHE_1621_TRES_MEMORIAS.md](docs/PARCHE_1621_TRES_MEMORIAS.md).

<!-- SOMA_1620_INTEL_MOTOR -->
### Primer contacto con los motores de la gráfica (1620)

- `pantalla motor` manda una orden de prueba al motor de copias y al 3D de la gráfica del T480s, y dice si contestan. No toca la pantalla. Es lo que hace falta saber para el filtro CRT, el 3D y WebGL.
- `escritorio banco intel` lo hace también, al final.
- Ver [docs/PARCHE_1620_INTEL_MOTOR.md](docs/PARCHE_1620_INTEL_MOTOR.md).

<!-- SOMA_1619_BANCO_INTEL -->
### Probar la gráfica con una sola orden (1619)

- `escritorio banco intel` enciende lo que sabe hacer la gráfica, mide el escritorio sin ella y con ella, estira una imagen de prueba y lo deja todo como estaba. Unos cuatro minutos.
- El informe se guarda antes de cada paso: si algo se colgara, dice en cuál.
- Ver [docs/PARCHE_1619_BANCO_INTEL.md](docs/PARCHE_1619_BANCO_INTEL.md).

<!-- SOMA_1618_SIN_GIRAR -->
### Jugar sin girar en vacío (1618)

- Cuando la gráfica hace el cambio de imagen, la partida duerme hasta el refresco en vez de dar vueltas: 2 ms menos por cuadro, un 12 % de un núcleo. Solo cuenta con `pantalla cambio on` o `pantalla plano on`.
- Ver [docs/PARCHE_1618_SIN_GIRAR.md](docs/PARCHE_1618_SIN_GIRAR.md).

<!-- SOMA_1617_INTEL_PLANO -->
### El vídeo y los juegos a pantalla completa los estira la gráfica, apagado hasta probarlo (1617)

- A pantalla completa, SOMA copia la imagen pequeña y la gráfica del T480s la estira: 0,3 MB por fotograma en vez de 8,3 en un juego de 320x224. `pantalla plano on` lo enciende. Falta probarlo en el T480s.
- En Consolas, con la imagen en Suave. Los demás modos siguen igual.
- Las capturas y la grabación de pantalla siguen saliendo bien: mientras duran, lo pinta SOMA.
- Ver [docs/PARCHE_1617_INTEL_PLANO.md](docs/PARCHE_1617_INTEL_PLANO.md).

<!-- SOMA_1616_INTEL_PUNTERO -->
### El puntero, por hardware en la gráfica Intel, apagado hasta probarlo (1616)

- La gráfica del T480s puede pintar el puntero sola: moverlo no toca la pantalla ni espera al escritorio. `pantalla puntero on` lo enciende. Falta probarlo en el T480s.
- Antes de usarlo comprueba que el panel lo toma y que no se queda sin datos.
- Ver [docs/PARCHE_1616_INTEL_PUNTERO.md](docs/PARCHE_1616_INTEL_PUNTERO.md).

<!-- SOMA_1615_TERMINAL_QUIETA -->
### La Terminal y Dibujar, quietas con el ratón encima (1615)

- Mover el ratón por la Terminal ya no recompone el escritorio. En QEMU, del 15 al 6 % de un núcleo, y del 29 al 7,5 % con transparencia.
- Dibujar solo se repinta si hay un trazo en marcha o cambia el punto del lienzo.
- Ver [docs/PARCHE_1615_TERMINAL_QUIETA.md](docs/PARCHE_1615_TERMINAL_QUIETA.md).

<!-- SOMA_1614_INTEL_CAMBIO -->
### Cambio de búfer en la gráfica Intel, apagado hasta probarlo (1614)

- La gráfica del T480s puede enseñar cada fotograma entero, en el refresco del panel, con tres memorias: sin cortes en el escritorio, los juegos ni el vídeo, y sin esperas.
- Viene apagado. `pantalla cambio prueba` lo enciende 20 segundos y vuelve solo; `pantalla cambio on` lo deja puesto. Falta probarlo en el T480s.
- Comprueba la gráfica antes de tocar nada y, si el panel no obedece, vuelve a como estaba.
- Ver [docs/PARCHE_1614_INTEL_CAMBIO.md](docs/PARCHE_1614_INTEL_CAMBIO.md).

<!-- SOMA_1613_RATON_QUIETO -->
### Pasear el puntero no repinta la ventana (1613)

- Ocho aplicaciones (Archivos, Bloc de notas, Imágenes, PDF, Ajustes, Programar, Maquetador y YouTube) ya no se repintan con cada movimiento del ratón si no cambia nada. En QEMU, paseando el puntero por Archivos, del 12,6 al 6,0 % de un núcleo.
- `escritorio banco` lee siempre la gráfica, también sin `compara`.
- Ver [docs/PARCHE_1613_RATON_QUIETO.md](docs/PARCHE_1613_RATON_QUIETO.md).

<!-- SOMA_1612_RUEDA_CHARLA -->
### La prueba de la rueda conoce la charla de Neo Geo (1612)

- `test_rueda_928` daba una falsa alarma con la charla del ayudante de Neo Geo (1418) y hacía fallar la comprobación de GitHub. Solo cambia la prueba.
- Ver [docs/PARCHE_1612_RUEDA_CHARLA.md](docs/PARCHE_1612_RUEDA_CHARLA.md).

<!-- SOMA_1611_BANCO_PORTATIL -->
### El banco y la sonda, corregidos con lo visto en el T480s (1611)

- Arreglado: con la velocidad del puntero cambiada en Ajustes, `escritorio banco` no llegaba a agarrar la ventana y sus escenas de arrastre no valían. Ahora, además, avisa si la ventana no se mueve.
- Arreglado: `gpu sonda` no encontraba la superficie del panel cuando está en la dirección 0, como en el T480s. También dice cuánta tabla de direcciones está puesta.
- Las medidas del T480s, en [docs/GRAFICA_T480S.md](docs/GRAFICA_T480S.md).
- Ver [docs/PARCHE_1611_BANCO_PORTATIL.md](docs/PARCHE_1611_BANCO_PORTATIL.md).

<!-- SOMA_1610_ARRASTRE_LISO -->
### Arrastrar ventanas sin escalones (1610)

- Al arrastrar o estirar una ventana, cada fotograma se copia cuando el panel no está pasando por ella: los bordes ya no salen partidos al moverla deprisa. Falta verlo en el panel del T480s.
- `escritorio liso on|off` lo pone o lo quita.
- Ver [docs/PARCHE_1610_ARRASTRE_LISO.md](docs/PARCHE_1610_ARRASTRE_LISO.md).

<!-- SOMA_1609_SIN_CABLE -->
### Sin cable de red, el sistema ya no se para a ratos (1609)

- Arreglado: sin cable y con la cola de la tarjeta llena, cada intento de enviar paraba el núcleo 0 hasta 50 ms. En el T480s se veía como fotogramas de unos 60 ms con el escritorio quieto.
- Ahora ese envío falla en el acto. Con cable, todo igual.
- Ver [docs/PARCHE_1609_SIN_CABLE.md](docs/PARCHE_1609_SIN_CABLE.md).

<!-- SOMA_1608_INFORMES -->
### Los informes llegan al pendrive, con una sola orden (1608)

- Arreglado: `BANCO.TXT` y `GRAFICA.TXT` (1600 y 1601) no se habrían guardado en el pendrive, porque la imagen no traía su hueco. Ahora van en la imagen, con otra copia en la unidad USUARIO.
- `escritorio banco compara`: mide el escritorio sin los cambios del 1605 y el 1606 y con ellos, lee la gráfica y lo guarda todo. Unos cuatro minutos.
- El banco se puede pedir desde la Terminal del escritorio, y avisa en pantalla al empezar y al acabar.
- Ver [docs/PARCHE_1608_INFORMES.md](docs/PARCHE_1608_INFORMES.md).

<!-- SOMA_1607_RITMO -->
### El ritmo del escritorio y la barra por franjas (1607)

- Con todo quieto, el escritorio va a su ritmo aunque haya ventanas translúcidas: el orbe pasa de 22 a 30 fotogramas por segundo.
- Pasar el ratón por la barra recompone solo su franja. En QEMU, del 41 al 18 % de un núcleo, y del 92 al 34 % con transparencia.
- La animación de las solapas va a ritmo de fotograma, no en cada vuelta del bucle.
- Arreglado: el primer fotograma de cada rótulo de la barra se veía cortado por abajo.
- Ver [docs/PARCHE_1607_RITMO.md](docs/PARCHE_1607_RITMO.md).

<!-- SOMA_1606_CAPA_ARRASTRE -->
### Arrastrar una ventana no repinta lo de detrás (1606)

- Al arrastrar o estirar una ventana, el fondo y las demás ventanas se pintan una vez y se guardan; cada movimiento repone solo lo necesario. El interior de la ventana arrastrada también se reutiliza, y al soltar se pinta de verdad.
- En QEMU, con cinco ventanas, recomponer al arrastrar pasa de 10 a 4 ms, y con transparencia de 22 a 5 ms. La pantalla es la misma punto a punto.
- Cuesta un búfer de pantalla (8,1 MiB a 1080p) mientras dura el arrastre.
- `escritorio capa on|off|comprueba`; para las pruebas, `escritorio banco estira W H` y `escritorio banco clic X Y`.
- Ver [docs/PARCHE_1606_CAPA_ARRASTRE.md](docs/PARCHE_1606_CAPA_ARRASTRE.md).

<!-- SOMA_1605_LATIDO_TRANSLUCIDO -->
### Con ventanas translúcidas, el escritorio quieto deja de trabajar (1605)

- Con cualquier transparencia, el latido que solo mueve el orbe de la barra recomponía el escritorio entero treinta veces por segundo. Ahora recompone solo el botón de SOMA, como con las ventanas opacas.
- En QEMU, con cinco ventanas translúcidas quietas, el escritorio pasa de ocupar el 60 % de un núcleo al 6 %. La pantalla es la misma punto a punto.
- `escritorio zona orbe on|off`, `escritorio zona comprueba off` y `escritorio banco lleva X Y` (mueve la ventana de delante, para las pruebas).
- Ver [docs/PARCHE_1605_LATIDO_TRANSLUCIDO.md](docs/PARCHE_1605_LATIDO_TRANSLUCIDO.md).

<!-- SOMA_1604_PUNTERO -->
### Puntero por hardware (1604)

- Capacidad nueva en la interfaz de pantalla: el controlador pinta el puntero por su cuenta y moverlo no toca la memoria de la pantalla. La usa el controlador de virtio-gpu; es la que usará la gráfica Intel.
- Con escala, filtros de color o lupa, o si el controlador no puede con una forma o un sitio, lo pinta SOMA como siempre. Nunca se ven dos punteros.
- Orden `pantalla puntero on|off`; interruptor `soma.puntero=off`. En el portátil y con `-vga std` no cambia nada.
- Ver [docs/PARCHE_1604_PUNTERO.md](docs/PARCHE_1604_PUNTERO.md).

<!-- SOMA_1603_VIRTIO_GPU -->
### SOMA lleva la pantalla con un controlador propio: virtio-gpu (1603)

- Capacidad nueva en la interfaz de pantalla: un controlador puede poner él el modo y la memoria, y recibir de `fb.c` las zonas que cambian en cada cuadro. Es lo que hace falta para otras gráficas.
- Primer controlador que la usa: virtio-gpu, la gráfica virtual de QEMU, con un transporte virtio moderno nuevo. SOMA arranca y se usa en una máquina sin ninguna tarjeta VGA (`-vga none -device virtio-gpu-pci`).
- La imagen es igual punto a punto que con la tarjeta de siempre. Con `-vga std` y en el portátil no cambia nada. Interruptor: `soma.virtiogpu=off`.
- Ver [docs/PARCHE_1603_VIRTIO_GPU.md](docs/PARCHE_1603_VIRTIO_GPU.md).

<!-- SOMA_1602_CAMBIO_BUFER -->
### Cambio de búfer y primer controlador de pantalla (1602)

- La pantalla puede tener un controlador con capacidades, además de la memoria en la que se copia (`pantalla_ctl.h`). La primera es el cambio de búfer: cada cuadro se vuelca en una memoria que no se ve y se enseña entero, sin esperar al barrido.
- Primer controlador: la tarjeta de QEMU (`-vga std`). Es el mecanismo que usará la gráfica Intel del portátil; aquí se prueba punto a punto. En el portátil no cambia nada todavía.
- Órdenes nuevas: `pantalla controlador` (qué sabe hacer la pantalla), `pantalla cambio on|off` y `pantalla cambio comprueba`. Interruptor de arranque: `soma.cambio=off`.
- En QEMU cuesta entre 0,2 y 0,5 ms más por cuadro cuando algo se mueve; la imagen es la misma punto a punto. Ver [docs/PARCHE_1602_CAMBIO_BUFER.md](docs/PARCHE_1602_CAMBIO_BUFER.md).

<!-- SOMA_1601_BANCO -->
### El banco del escritorio (1601)

- Orden nueva, `escritorio banco`: pasa sola siete escenas fijas (ventanas quietas, el puntero, arrastrar, transparencias) y deja en un archivo lo que cuesta cada una: fotogramas por segundo, trabajo del escritorio, vatios y memoria de dibujo. Sirve para comparar antes y después de cada cambio, en el equipo de verdad.

<!-- SOMA_1600_GPU_SONDA -->
### La sonda de la gráfica (1600)

- Orden nueva, `pantalla grafica`: deja escrito cómo ha dejado el firmware la gráfica Intel (planos, puntero, escaladores, memoria y ahorro de energía) sin escribir en ella. Es el primer paso del plan para que el escritorio vaya a 60 fotogramas por segundo: [docs/GRAFICA_PLAN.md](docs/GRAFICA_PLAN.md).

<!-- SOMA_1346_CIERRE -->
### Punto de partida para seguir (1346)

- La documentación queda al día para seguir en otra conversación: qué se ha hecho en el navegador, qué queda y cómo se mide.

<!-- SOMA_1345_DEVUELVE -->
### Cerrar pestañas libera memoria (1345)

- Al cerrar una pestaña pesada, su memoria vuelve al sistema en un par de segundos. Antes el navegador se la quedaba hasta cerrarlo.

<!-- SOMA_1344_MENOS_MEMORIA -->
### El navegador gasta menos memoria (1344)

- Las webs pesadas ocupan menos: fifa.com pasa de 679 a 430 MB. Y una página ya no puede cerrar el navegador llamando a una función de estilos con un objeto que no es suyo.

<!-- SOMA_1343_A_LA_VEZ -->
### Menos tirones en las webs pesadas (1343)

- El navegador ya no para la página para recoger memoria: lo hacen otros núcleos mientras tanto. Las pausas de más de un cuadro pasan de 146 a 13 en 98 webs.

<!-- SOMA_1342_DETRAS -->
### Webs que se quedaban paradas un par de segundos (1342)

- microsoft.com y otras webs que limpian direcciones ya no se paran. Los logotipos SVG no salen aplastados, y las páginas con muchos escudos o degradados van más ligeras.

<!-- SOMA_1341_AMEDIAS -->
### Una caída al recargar páginas (1341)

- Al recargar una página de un servidor moderno, el navegador podía leer memoria que ya había soltado, y caerse. Ya no.

<!-- SOMA_1340_ENCIMA -->
### Webs que se veían mal (1340)

- Avisos de cookies oscurecidos por su propio fondo, webs que enseñaban sus scripts como texto y alguna descolocada (lichess): arreglado. Y medir la página desde un script ya no cuesta nada.

<!-- SOMA_1339_CNN -->
### Webs que se quedaban paradas (1339)

- cnn.com, y cualquier web que mida muchas veces seguidas, podía quedarse 30 segundos sin contestar. Ya no. Y las webs con muchas reglas de estilo gastan menos procesador.

<!-- SOMA_1338_MEDIDAS -->
### Con zoom, las webs se colocan bien (1338)

- Al ampliar una web (con los dedos o con Ctrl +), los carruseles, menús y ventanas emergentes que se colocan con JavaScript salían fuera de sitio o el doble de grandes. Ahora se colocan igual que sin ampliar.

<!-- SOMA_1337_ANCLA -->
### La pinza ya no se va de sitio (1337)

- Al ampliar con dos dedos muy abajo en una página larga, lo que había bajo los dedos se iba de sitio: a veces más de media pantalla. Ahora se queda bajo los dedos.

<!-- SOMA_1336_ZOOM_ENTERO -->
### Con zoom, todo crece igual (1336)

- Al ampliar una web (con los dedos o con Ctrl +) había cosas que se quedaban pequeñas: fotos sin tamaño puesto, fondos, iconos, gráficas, casillas. Y otras se movían solas: bloques que se estiraban poco a poco y fotos que desaparecían un momento. Ahora la página ampliada es la misma, más grande.

<!-- SOMA_1335_FIJOS -->
### Con la web ampliada, las cabeceras ya no tapan (1335)

- Al ampliar una web con dos dedos, la cabecera que la página deja fija arriba se quedaba pegada y enorme, tapando lo que se quería ver. Ahora se queda atrás al bajar y vuelve al llegar arriba, como en una tableta.

<!-- SOMA_1334_PINZA -->
### Ampliar la web con dos dedos (1334)

- En la pantalla táctil, separar dos dedos sobre una web la amplía y juntarlos la reduce, como en una tableta. Lo que hay entre los dedos se queda entre ellos, el texto sale nítido y, ampliada, un dedo recorre la página también de lado. Ctrl 0 la devuelve a su tamaño.

<!-- SOMA_1333_DESGASTE -->
### El bloqueo total del navegador, encontrado y arreglado (1333)

- Era lo de «se bloquea todo y da igual cerrarlo y abrirlo»: al terminar un proceso atascado, dos partes del sistema lo recogían a la vez y una se quedaba esperando para siempre. Además, tras unas treinta webs sin cerrar la ventana, las siguientes salían sin sus letras y con cuadros en vez de iconos.

<!-- SOMA_1332_FONDO -->
### Las pestañas se cargan aunque no se miren (1332)

- Los enlaces que se abren con Ctrl+clic ya están listos al ir a ellos, y una página lenta que se deja sigue cargando en vez de empezar otra vez.

<!-- SOMA_1331_ESCRIBE -->
### Lo que escriben los scripts sale en su sitio (1331)

- Los anuncios, contadores y piezas antiguas que se escriben con document.write ya no aparecen al final de la página.

<!-- SOMA_1330_BANCO_AUTONOMO -->
### Un banco de pruebas para la navegación autónoma, y lo que ha encontrado (1330)

- «navegador banco» hace veinticuatro encargos solo y deja un informe en Descargas. De paso, las webs que cambian de página con window.location ya funcionan, la publicidad no para la página y SOMA navega sin parones.

<!-- SOMA_1329_DE_CERO -->
### «Empezar de cero» en la navegación de SOMA, y pedírsela con una frase (1329)

- Un botón para que SOMA olvide las búsquedas anteriores y navegue desde una pestaña limpia. Y «quiero que uses el navegador web para…», dicho a SOMA en cualquier sitio, lo hace el navegador solo.

<!-- SOMA_1328_INTERACCION -->
### Las pestañas responden a lo que se hace en ellas (1328)

- Los clics caen donde se pulsa aunque la página se haya desplazado sola, cada pestaña sigue por donde iba, y Ctrl+Tab, Ctrl+W y los demás atajos funcionan también con el equipo cargado.

<!-- SOMA_1327_ATASCOS -->
### Una web bloqueada ya no bloquea el navegador (1327)

- Si una página se queda atascada se puede ir a otra, cambiar de pestaña, cerrarla o cerrar la ventana sin esperar. Antes había que reiniciar.

<!-- SOMA_1326_MEMORIA_JS -->
### El JavaScript de las webs grandes usa la mitad de memoria (1326)

- YouTube pasa de 384 a 165 MB de JavaScript cuando la página lleva un rato abierta, y Xataka de 45 a 24. «navegador fluidez» dice ahora qué para la página y en qué se va la memoria.

<!-- SOMA_1325_FOTOS -->
### Las fotos gastan menos memoria y las de móvil salen derechas (1325)

- Las webs con muchas fotos usan bastante menos memoria (Filmaffinity, un 40 % menos) y tardan menos, porque cada foto se descodifica al tamaño al que se ve. Las fotos hechas con el móvil ya no salen tumbadas.

<!-- SOMA_1324_NOMBRE -->
### RTVE con su menú y errores que las webs entienden (1324)

- SOMA se presenta como un navegador parecido a Chrome: RTVE muestra su menú y WhatsApp Web se abre hasta el código QR. Las páginas sin letra propia salen como en Chrome, y las webs hechas con jQuery encuentran lo que buscan.
<!-- SOMA_1443_NEOGEO_MARCADOR -->
## 1443: el editor del marcador de los juegos de Neo Geo

Los puntos, las vidas, la energía, las llaves y la barra del jefe se arrastran a su sitio en una pantalla como la de la consola, y se les cambia el color y la forma. Hay
además dos números libres para lo que quiera el juego.

<!-- SOMA_1442_NEOGEO_PISADAS -->
## 1442: sonidos en las animaciones de los juegos de Neo Geo

Cualquier dibujo de una animación puede llevar su sonido: pisadas, aleteos, golpes. Y al cambiar el nombre a un efecto, cambia también en los golpes y en las zonas.

<!-- SOMA_1441_NEOGEO_GRABA -->
## 1441: músicas y voces grabadas en los juegos de Neo Geo

Una canción puede ser un WAV entero, y un efecto, una frase de lo que dure: van por el canal de grabaciones largas de la consola. En el estudio se traen con un botón, y
se ve su forma, lo que duran y lo que ocupan.

<!-- SOMA_1440_NEOGEO_SUGIERE -->
## 1440: sugerencias al escribir el código de un juego de Neo Geo

Al escribir sale una lista con las funciones del motor, las del juego, los campos de cada cosa y los nombres de los datos, con lo que hace cada una. Dentro de los
paréntesis se ve lo que va en cada sitio.

<!-- SOMA_1439_NEOGEO_BUSCA -->
## 1439: buscar y cambiar nombres en todo un juego de Neo Geo

En «Crear juegos», el código tiene buscar en todo el proyecto, ir a donde se hace algo (F12), ver dónde se usa y cambiarle el nombre en todas partes (F2), también en los
juegos desmontados.

<!-- SOMA_1438_NEOGEO_CAPAS -->
## 1438: rampas y casillas por delante en los niveles de Neo Geo

En «Crear juegos», los niveles pueden tener rampas de 45 grados y suaves, que los personajes suben y bajan sin despegarse, y otra capa de casillas que va por delante
de ellos: hierba alta, columnas, ramas. Además, el suelo en perspectiva ya no tiembla.

<!-- SOMA_1437_NEOGEO_GOLPES -->
## 1437: un editor de golpes para los juegos de lucha de Neo Geo

En un personaje que hace de luchador hay una pestaña **Golpes**: los dibujos de cada golpe, sus cajas, el botón y las direcciones con que se hace, lo que
quita, con cuáles se encadena y cómo se para. Dice en qué cuadro pega y quién queda libre antes, y **Entrenar** lo prueba. El juego de lucha pasa al motor
(`motor/lucha.ns`) y vale para hasta ocho luchadores, sin programar.

<!-- SOMA_1436_NEOGEO_ENCOGE -->
## 1436: encoger sprites en los juegos de Neo Geo

En «Crear juegos», un personaje puede ir encogido, crecer al salir, latir y encogerse al morir. Además, la música del título ya no se pierde al arrancar.

<!-- SOMA_1435_NEOGEO_TECLAS -->
## 1435: las teclas de función de «Crear juegos» no se pierden

Una pulsación corta de F6 a F11 podía no hacer nada si la ventana estaba pintando. Ahora se cuentan.

<!-- SOMA_1434_NEOGEO_DESMONTADO -->
## 1434: los juegos desmontados de Neo Geo se abren en «Crear juegos»

Un juego de Neo Geo desmontado por el Deconstructor se puede abrir en el estudio: jugarlo, dibujar en un personaje cogido de la pantalla sin parar la partida, ver sus variables, ir paso a paso y cambiar su programa.

<!-- SOMA_1433_DECO_CORTOS -->
## 1433: el Deconstructor sigue las direcciones cortas del 68000

En los juegos de Neo Geo, Mega Drive y 32X, las llamadas a direcciones de 16 bits llevan ahora su etiqueta, y lo que hay allí sale como instrucciones.

<!-- SOMA_1432_NEOGEO_SUELO -->
## 1432: suelo en perspectiva en los juegos de Neo Geo

En «Crear juegos», un nivel puede tener un suelo en perspectiva, como en los juegos de lucha: cada línea se mueve a su velocidad. Se elige en el nivel y se ve en el mapa. El duelo en el muelle ya lo usa.

<!-- SOMA_1431_NEOGEO_MIDI -->
## 1431: música de un MIDI en los juegos de Neo Geo

En «Crear juegos», una canción se puede traer de un archivo MIDI: se reparte entre los canales de la consola, con los instrumentos del juego que más se parecen, y queda en el editor para cambiarla. El ritmo de las canciones puede llevar decimales.

<!-- SOMA_1430_NEOGEO_COMPARA -->
## 1430: comparar dos versiones de un juego de Neo Geo

En «Crear juegos», pestaña Pruebas, se fija el juego como está, se cambia lo que haga falta y SOMA juega las mismas partidas en las dos versiones a la vez. Dice si salen iguales, si solo se ven distintas o en qué cuadro se separan, con las dos pantallas y el procesador que gasta cada una.

<!-- SOMA_1429_NEOGEO_ORDENES -->
## 1429: el depurador de Neo Geo, desde la Terminal

Lo que hace el depurador de «Crear juegos» (pararse en una línea, ir paso a paso, vigilar una variable) se puede pedir también con `megadrive neogeo depura`. Con eso el paso a paso queda probado en SOMA arrancado, con el emulador en su proceso aparte.

<!-- SOMA_1428_NEOGEO_LUCHA -->
## 1428: el juego de lucha se hace con los editores

En la plantilla de lucha de «Crear juegos», dónde pega cada golpe y por dónde se le da a cada luchador ya no son números en el código: se ven y se mueven con el ratón sobre cada dibujo, en Animaciones.

<!-- SOMA_1427_NEOGEO_ZONAS -->
## 1427: «al pasar por aquí, ocurre esto»

En el editor de niveles de «Crear juegos» se marcan zonas en el mapa y se elige de una lista qué pasa cuando el jugador entra: se cuenta una escena, aparece el jefe, cambia la música, la cámara se queda quieta, se va a otro nivel, hay un punto de control... Antes había que programarlo. Quien programa puede hacer que una zona avise a su código.

<!-- SOMA_1426_NEOGEO_PASOS -->
## 1426: los juegos de Neo Geo, línea a línea

En «Crear juegos», parado en una línea ya se puede seguir despacio: la línea siguiente, entrar en una función, salir de ella o una sola instrucción del procesador. Una variable se puede vigilar: el juego se para cuando cambia y enseña quién la ha cambiado. Y «Vídeo» enseña los sprites, las paletas, la capa fija y las casillas tal como están en la consola.

<!-- SOMA_1425_NEOGEO_CAJAS -->
## 1425: cada dibujo con sus cajas, y personajes de más de 15 colores

En «Crear juegos», un golpe puede pegar solo en el dibujo en que el brazo está estirado, y a quien se agacha no le dan en la cabeza: cada dibujo de una animación puede llevar sus cajas. Los enemigos sin balas también pegan con la suya. Y un personaje puede tener más de 15 colores: usa una paleta por casilla, hasta ocho.

<!-- SOMA_1424_NEOGEO_RAPIDO -->
## 1424: los juegos de Neo Geo gastan un tercio menos de procesador

El motor de «Crear juegos» pinta en ensamblador y deja de repetir trabajo que no cambia: el nivel más cargado del juego de muestra baja del 66 % al 45 %. Y los textos del código se escriben con sus tildes.

<!-- SOMA_1423_NEOGEO_GENEROS -->
## 1423: un juego de lucha y un puzle para empezar

«Crear juegos» trae dos plantillas más: «Duelo en el muelle», uno contra uno para uno o dos jugadores, y «Marea», un puzle de juntar piezas. Las dos son juegos enteros escritos en NeoScript.

<!-- SOMA_1422_NEOGEO_LINEAS -->
## 1422: el cielo y el agua, copias y un paso a paso en «Crear juegos»

Los niveles pueden llevar un cielo en degradado y un fondo que se mueve como el agua. El juego entero se guarda en copias a las que se vuelve con un botón. Y en Resumen hay diez pasos para conocerlo todo.

<!-- SOMA_1421_NEOGEO_CALIBRA -->
## 1421: la ROM de calibración de la Neo Geo

Un cartucho que mide la consola en la que se ejecuta y lo compara con SOMA. Ya ha servido para encontrar que el contador de líneas iba ocho líneas atrasado. El Deconstructor abre también los `.neo` con la ROM P en el orden de bytes de MAME.

<!-- SOMA_1420_NEOGEO_AVENTURA -->
## 1420: El faro dormido, un juego entero para Neo Geo

«Crear juegos» trae una plantilla nueva que es un juego terminado: cinco niveles, un jefe, historia, música, dos jugadores, español e inglés. La pestaña **Cartucho** enseña una lista de lo que queda por mirar antes de darlo por acabado.

<!-- SOMA_1419_NEOGEO_DEPURADOR -->
## 1419: el juego por dentro

«Crear juegos» enseña en qué se va el tiempo de cada cuadro, por funciones y por líneas, y lo que vale cada variable mientras se juega. Las variables se pueden cambiar. En la vista Experta, **Pararse aquí** para el juego al pasar por una línea.

<!-- SOMA_1418_NEOGEO_IA -->
### Un ayudante en «Crear juegos» (1418)

- Le pides un cambio con tus palabras, te enseña lo que haría y espera a que digas que sí.
- También hace trabajos por pasos: cambia, monta, corrige los errores y juega el nivel para ver si se puede pasar.
- Se para cuando quieras y se deshace de una vez. Sin abrirlo, no se usa ninguna IA.

<!-- SOMA_1417_NEOGEO_PRUEBAS -->
### SOMA juega solo a tu juego de Neo Geo (1417)

- Un explorador juega cada nivel a toda velocidad y dice cuáles se pueden pasar, en cuánto, dónde se muere y dónde va lento.
- Se ve la partida que lo consigue, se puede poner de demostración en el título y se repite en cada prueba.
- Tus propias partidas también se guardan y avisan si un cambio las rompe.
- Arreglado: columnas del mapa equivocadas al empezar un nivel lejos del principio.

<!-- SOMA_1416_NEOGEO_HISTORIA -->
### La historia y los textos en «Crear juegos» (1416)

- Un editor de escenas: imagen, quién habla y el texto en cada idioma, con las letras de la consola; se prueban en el juego.
- Una tabla con todos los textos por idiomas y los créditos como van a salir.
- Puntos de control, plataformas, llaves, puertas, armas y ataques se eligen en la ficha de cada personaje.
- Cambiar un nombre o quitar algo lo arregla en todos los archivos.

<!-- SOMA_1415_NEOGEO_PARTIDA -->
### La partida entera de un juego de Neo Geo (1415)

- Dos jugadores a la vez, título con imagen, menú, opciones, récords, créditos, pausa y continuar.
- Escenas con imagen y diálogo, personajes que hablan y textos en seis idiomas, con tildes y eñes.
- Puntos de control, muelles, plataformas móviles, cajas, armas, llaves, puertas y seis maneras de atacar.
- La partida se guarda en la tarjeta de memoria.

<!-- SOMA_1414_NEOGEO_MUSICA -->
### Música, efectos e instrumentos en «Crear juegos» (1414)

- Canciones en tabla con piano, teclas, trozos y orden; se cambian mientras suenan, en el chip de la consola.
- Efectos con notas que se arrastran y «Sorpréndeme»; instrumentos FM, sencillos y voces, con WAV propios.
- El motor guarda los sonidos en una cola: ya no se pierde ninguno al pedir varios en el mismo cuadro.
- Al cambiar el sonido la partida sigue; antes podía empezar de cero sin hacer falta.

<!-- SOMA_1413_NEOGEO_DIBUJO -->
### Dibujar y animar en «Crear juegos» (1413)

- Un editor punto a punto con los colores de la consola, que reduce a 15 lo que haga falta y trae imágenes de tus carpetas.
- Las animaciones se hacen pulsando en los dibujos, y las cajas de choque y de golpe se arrastran encima del personaje.
- Añadir, quitar o agrandar cuadros arregla solo las animaciones de todos los personajes que usan esa imagen.

<!-- SOMA_1412_NEOGEO_NIVELES -->
### El editor de niveles de «Crear juegos» (1412)

- Pincel, goma, relleno, rectángulo y cosas que se colocan con los pies en el suelo. Lo pintado se ve en la partida sin empezar de nuevo.
- Avisa de los sitios donde la consola no podría pintar todo (más de 96 tiras en una línea).
- Se puede jugar desde cualquier punto del mapa.

<!-- SOMA_1411_NEOGEO_ESTUDIO -->
### Crear juegos: el estudio de Neo Geo (1411)

- Una aplicación nueva, «Crear juegos», con el proyecto a la izquierda, el editor en medio y el juego en marcha a la derecha.
- Los números de cada personaje y nivel se cambian con barras, y pasan a la partida sin empezar de nuevo.
- El último minuto jugado se puede recorrer hacia atrás, seguir desde cualquier punto o repetir con los cambios hechos.
- Los errores llevan a su línea y todo se deshace. Hay tres vistas: sencilla, completa y experta. La guía está en `docs/NEOGEO_ESTUDIO.md`.

<!-- SOMA_1410_NEOGEO_MOTOR -->
### Juegos de Neo Geo sin programar (1410)

- `megadrive neogeo nuevo Mi Juego` da un juego de plataformas entero, con niveles, enemigos, jefe, música y récord. También hay plantilla de
  `naves`, `vacio` y `ensamblador`.
- Los personajes, los niveles, los efectos y las canciones son archivos de texto; los dibujos, PNG de cualquier número de colores; las voces, WAV.
- El motor va dentro del proyecto, en NeoScript, para cambiar lo que se quiera.

<!-- SOMA_1409_NEOSCRIPT -->
### NeoScript, el lenguaje de los juegos de Neo Geo (1409)

- Se escribe como Python y se compila a código del 68000, sin intérprete. Cuesta de media un 118 % de lo que cuesta lo mismo escrito a mano.
- Se puede meter ensamblador dentro de cualquier función y usar los registros de la consola como variables.
- Los errores dicen el archivo, la línea, qué pasa y, si hay un nombre parecido, cuál. La guía está en `docs/NEOSCRIPT.md`.

<!-- SOMA_1408_NEOGEO_PROYECTO -->
### Crear un juego de Neo Geo desde SOMA (1408)

- `megadrive neogeo nuevo Mi Juego` crea la carpeta con un juego que ya funciona, y `megadrive neogeo juega` lo monta y lo abre.
- También `monta`, `exporta` (un archivo por chip), `informe` (lo que ocupa cada ROM) y `proyectos`.
- Caben los juegos más grandes que admite la consola: probado con 128 MiB de dibujos.

<!-- SOMA_1407_NEOGEO_ENSAMBLADOR -->
### Un ensamblador para crear juegos de Neo Geo (1407)

- Para el 68000 y el Z80, con macros, condiciones, bancos y una sección para cada ROM. Los errores dicen dónde y qué hacer.
- La guía está en `docs/NEOGEO_ENSAMBLADOR.md`. Se usa desde el parche 1408.

<!-- SOMA_1406_NEOGEO_CHIPS -->
### Los cartuchos de Neo Geo con chips propios (1406)

- KOF 98, 99, 2000 y 2003, Garou, Metal Slug 3, 5 y X, SVC Chaos, Fatal Fury 2 y Jockey Grand Prix: SOMA imita el chip que lleva su cartucho. Los
  cifrados, en `.neo`.
- La capa fija puede medir 512 KB, con cambio de banco.
- `megadrive neogeo cartucho 1|2`, para las dos versiones de Garou y de Metal Slug 3.

<!-- SOMA_1405_NEOGEO_ZIP -->
### Los `.zip` de Neo Geo se montan como en la placa (1405)

- 71 juegos que se montaban mal desde el `.zip` ya quedan bien: Metal Slug, KOF 94 y 95, Samurai Shodown II y III, Art of Fighting...
- Si el juego viene cifrado, SOMA lo dice en vez de abrirlo con los gráficos estropeados.

<!-- SOMA_1404_COMPLETA_TURNO -->
### Guardar o pausar a pantalla completa no congela SOMA (1404)

- Con un juego a pantalla completa, guardar, cargar, pausar o abrir otro podía dejar el equipo parado.

<!-- SOMA_1403_NEOGEO_MONTON -->
### Los juegos de Neo Geo más grandes, también en `.zip` (1403)

- Un `.zip` con el cartucho más grande de la consola (174 MiB) se abre y se juega. Antes no cabían a partir de unos 100.

<!-- SOMA_1402_NEOGEO_BIOS -->
### La Neo Geo juega sin la BIOS de SNK (1402)

- SOMA trae una BIOS de Neo Geo propia, escrita desde cero. Se usa sola si no tienes otra, y siempre con `megadrive neogeo bios soma`.
- Si un juego hace algo imposible, esa BIOS enseña el motivo, los registros y la pila en vez de colgarse.

<!-- SOMA_1401_NEOGEO_INSPECTOR -->
### El inspector de Neo Geo (1401)

- `megadrive inspector`, con un juego de Neo Geo abierto, mide lo que gasta de la consola: sprites por línea y en qué líneas pasa de 96, tiempo del procesador, paletas y si se reiniciaría por el perro guardián.

<!-- SOMA_1400_NEOGEO_VIDEO -->
### La Neo Geo dibuja como la consola al reducir y al oscurecer (1400)

- Los sprites reducidos usan la tabla de la placa, repiten su última línea como la consola y, con 33 casillas, se repiten en bucle. El modo sombra oscurece la pantalla.
- Caben cartuchos de hasta 174 MiB (eran 96): el máximo de la AES y la MVS, unos 1.390 megas de los de entonces. Los `.zip` grandes tienen sitio para descomprimirse.
<!-- SOMA_1323_AL_DETALLE -->
### Webs que se quedaban paradas o torcidas (1323)

- Spotify ya no se queda parada al abrirse; los iconos de microsoft.com, las categorías de lidl.es, los botones de GitHub y los carruseles y desplegables del SEPE salen como en Chrome.

<!-- SOMA_1322_PUERTOS -->
### Puertos entre hilos y marcos (1322)

- Las webs que reparten el trabajo entre hilos o marcos con `MessageChannel` ya se entienden entre ellos (las extensiones de vscode.dev, por ejemplo).

<!-- SOMA_1321_ARRANQUE -->
### Marcos más rápidos (1321)

- Cada marco de una página (los anuncios, los vídeos puestos) arranca en una cuarta parte menos de tiempo.

<!-- SOMA_1320_FOTOS -->
### Fotos más nítidas (1320)

- Las fotos que se enseñan más grandes o más pequeñas que su tamaño ya no salen con escalones: se ven como en Chrome.

<!-- SOMA_1319_CSS -->
### Más CSS (1319)

- Letra capital (`::first-letter`), `word-spacing`, `tab-size`, `text-align-last`, `@scope` y `color-scheme: dark`.

<!-- SOMA_1318_NORMA -->
### JavaScript más cerca de la norma (1318)

- Los nombres con escapes, los símbolos y las propiedades de las funciones se comportan como en Chrome.

<!-- SOMA_1317_RECORRIDOS -->
### Páginas con mucha actividad (1317)

- rtve.es gasta un tercio menos de procesador, y las webs con muchas fotos, una sexta parte menos: el navegador ya no recorre la página entera en cada fotograma.

<!-- SOMA_1316_VIVO -->
### Webs de verdad que fallaban (1316)

- VS Code para la web se abre entero; Notion, DeepL, Google Maps, CodeSandbox y El Confidencial ya no dan sus errores. Los mensajes entre partes de una página van mucho más deprisa y los scripts antiguos encuentran los nombres que esperan.

<!-- SOMA_1315_NODOS -->
### Páginas con muchos elementos (1315)

- Una página ya no se rompe al pasar de 60.000 nodos: el tope lo pone la memoria. Los selectores que miran a los hermanos (`:nth-child`, `~`) y meter elementos en listas muy largas ya no se atascan.

<!-- SOMA_1314_INSTRUCCIONES -->
### El JavaScript, traducido a instrucciones (1314)

- cada función se traduce la primera vez que se la llama a instrucciones de una máquina de registros en vez de recorrer su árbol: en las webs pesadas, entre un 20 y un 33 % menos de trabajo. `soma.jsinstr=off` lo apaga

<!-- SOMA_1313_CLAVES -->
### Las claves de un objeto, apuntadas en su forma (1313)

- `Object.keys` y `for-in` no vuelven a mirar y ordenar las propiedades de cada objeto; una clave borrada durante un `for-in` ya no sale

<!-- SOMA_1312_JSON -->
### `JSON.stringify` y `JSON.parse`, más rápidos (1312)

- escribir una lista de objetos en JSON cuesta la quinta parte, y leerla un tercio menos

<!-- SOMA_1311_MEMORIA -->
### Memoria nueva para JavaScript sin tocarla antes de usarla (1311)

- un trozo nuevo se reparte de principio a fin, sin enlazar antes sus huecos; el banco dice cuánto para el recolector

<!-- SOMA_1310_MEDIDORES -->
### test262 y los medidores del JavaScript (1310)

- las pruebas oficiales de JavaScript se pasan con `tools/banco_web/t262.py`; medidores nuevos de velocidad, reparto del tiempo y comparación con Chrome, y el plan del JavaScript (`docs/NAVEGADOR_JAVASCRIPT.md`)

<!-- SOMA_1309_FRANJA -->
### Una cabecera que deja de ser de cristal no deja rastro (1309)

- al perder `backdrop-filter` o cambiar de tamaño una cabecera fija, podía quedar debajo una franja con la página de antes (del 1305)

<!-- SOMA_1308_GUARDADO -->
### Lo que se anima, guardado pintado (1308)

- las cajas que se animan con `transform` u `opacity` no vuelven a pintar lo de dentro si no ha cambiado: la mitad de tiempo por cuadro en un bloque grande

<!-- SOMA_1307_CRISTAL -->
### Los fondos de cristal, solo donde cambia (1307)

- con `backdrop-filter`, repintar un cambio se queda en su sitio y lo que alcanza el desenfoque, en vez de rehacer el fondo entero: de 25-32 ms por cuadro a 3,5-5,6

<!-- SOMA_1306_FIGURAS -->
### De un SVG que se mueve, solo lo que cambia (1306)

- al mover una figura de un `<svg>` o algo dentro de una caja con `filter` se dibuja solo esa zona. La página de los anillos de Atlantis, de unos 90 ms por cuadro a 16

<!-- SOMA_1305_SCROLL -->
### Desplazarse por las webs sin repintarlas (1305)

- cabeceras transparentes, redondas, con sombra o desenfoque ya no obligan a repintar la vista en cada cuadro del desplazamiento; el margen pintado se conserva cuando la página cambia. En 14 webs, de un 36-98 % de cuadros a tiempo a un 86-100 %

<!-- SOMA_1304_RUEDA -->
### Desplazarse, sin saltos (1304)

- La rueda arranca y frena suave, el trackpad mueve las ventanas punto a punto y sigue un poco al levantar los dedos. Vale para el navegador y para todas las demás ventanas.

<!-- SOMA_1303_TROZOS -->
### Dibujos que salían vacíos (1303) (1303)

- Las figuras que una página mete en un SVG con `innerHTML` se ven todas, no solo la primera. También `border-block` y el texto centrado de los desplegables.

<!-- SOMA_1302_PARONES -->
### Las webs grandes se paran menos al cargar (1302) (1302)

- Entre tareas largas la página se pinta y contesta. Las fotos que llegan juntas, los GIF, los SVG y las hojas de estilo ya no la detienen. Los tramos de JavaScript de más de un segundo de algunas webs siguen igual.

<!-- SOMA_1301_LIENZO -->
### El navegador: de un lienzo, solo lo que cambia (1301) (1301)

- Un juego, un tablero o una gráfica que cambia un poco ya no se vuelve a poner entero en la página.

<!-- SOMA_1300_PIXELES -->
### El navegador dibuja más deprisa (1300)

- Fotos escaladas, sombras, desenfoques, transparencias y lienzos cuestan alrededor de la mitad, con el mismo resultado punto por punto.

<!-- SOMA_1299_IMAGENES -->
### El navegador: fotos incrustadas y lienzos (1299)

- Las páginas que llevan sus imágenes dentro ya no se frenan al usarlas, y los lienzos (juegos, gráficas) salen con su proporción.

<!-- SOMA_1298_RATON -->
### El navegador contesta antes al ratón y al teclado (1298)

- Mover el ratón, pulsar y escribir en una web rehacen solo los estilos que pueden cambiar, no los de media página: escribir una letra en Marca pasa de 90 ms a 4.

<!-- SOMA_1297_RITMO -->
### El navegador, a su ritmo (1297)

- Las animaciones de las webs van a 60 cuadros por segundo aunque pintarlas cueste, y no se frenan mientras llegan las fotos. `navegador fluidez` mide lo que se nota al usarlo.

<!-- SOMA_1296_GITHUB_VERDE -->
### Las comprobaciones de GitHub (1296)

- Corregidas dos pruebas que salían en rojo: la de Mega Drive, desde el 1276, y la del respaldo de las fuentes.

<!-- SOMA_1295_TRASPASO -->
### Para seguir en otra conversación (1295)

- El estado de SOMA PC y SOMA MAC, cómo se busca un fallo y las herramientas para hacerlo, en el repositorio.

<!-- SOMA_1294_QUITAR_JUEGOS -->
### SOMA PC: quitar juegos de la lista (1294)

- Cada juego de la lista tiene una papelera: borrarlo de C: o solo quitarlo de la vista, y se puede volver a mostrar.

<!-- SOMA_1293_FICHAS_PC -->
### Fichas de SOMA PC: esquema, juegos y preguntas (1293)

- Cada PC tiene su chip dibujado por dentro, con el viaje de una instruccion paso a paso, los juegos de su epoca, mas curiosidades y seis preguntas.

<!-- SOMA_1292_QUE_ESPERA -->
### SOMA PC: la consulta del monitor en la Cirrus (1292)

- La Cirrus de SOMA PC contesta a la consulta del monitor como una tarjeta sin monitor que conteste, y el informe dice a que puerto llama un controlador de Windows.

<!-- SOMA_1291_COLORES_WINDOWS -->
### SOMA PC: un solo puntero en Windows y mas de 16 colores (1291)

- SOMA PC vuelve a esconder el puntero de SOMA dentro de Windows (fallo del 1290), y los controladores de Windows de 256 colores ya pueden poner su modo de pantalla.

<!-- SOMA_1290_VENTANA_DOS -->
### SOMA PC: ventanas de MS-DOS en Windows (1290)

- La BIOS de SOMA PC ya no le cambia la pantalla a Windows cuando la usa un programa de MS-DOS en una ventana: lo pide por los puertos y Windows lo apunta en la suya.

<!-- SOMA_1289_DISCO_WINDOWS -->
### El disco duro de Windows 95, con su propio controlador (1289)

- Windows 95 ya puede reconocer el disco de SOMA PC como suyo, en vez de usarlo por la BIOS en modo de compatibilidad

<!-- SOMA_1288_RATON_WINDOWS -->
### El ratón en Windows 3.x (1288)

- Windows 3.11 ya no se frena hasta pararse: la BIOS de SOMA PC lee el ratón de forma que Windows la vea

<!-- SOMA_1287_BANDERAS -->
### Las banderas de una división, como en un 386 de verdad (1287)

- los programas que miran la marca del procesador ya no toman los de SOMA PC por un NexGen o un Cyrix

<!-- SOMA_1286_QUE_TECLADO -->
### El teclado de 102 teclas en MS-DOS (1286)

- el `KEYB` de MS-DOS ya reconoce el teclado de 102 teclas (creía que era uno de 84), y no se cuela una F7

<!-- SOMA_1285_LAR -->
### Windows y los bloques de más de 64 KB (1285)

- SOMA PC recortaba los bloques de memoria de más de 64 KB de Windows (la instrucción `LAR` no devolvía los bits altos del tamaño, como hace un Intel de verdad)

<!-- SOMA_1284_VUELTA -->
### En qué se queda parado un Windows (1284)

- `abrir somapc hilos` dice en qué se quedó cada programa de Windows; `abrir somapc vuelta` copia el bucle en el que está; y la caja negra apunta la BIOS de disco y D: y S:

<!-- SOMA_1283_MAS_A_MANO -->
### SOMA PC y SOMA MAC más a mano, y discos de hasta 2 GB (1283)

- los Pentium ofrecen discos duros de 1 y 2 GB; doble clic en un ordenador lo enciende; y al apagar SOMA avisa si hay uno encendido

<!-- SOMA_1282_WINDOWS_APM -->
### Windows 95 y la gestión de energía (1282)

- la BIOS de SOMA PC contesta también a los sistemas con páginas, que la ven en otra dirección (Windows 95 y Windows 3.1 se paraban al iniciarse en el 486 y los Pentium); y `abrir somapc informe`, `caja` y `arranque` enseñan por qué se para un sistema

<!-- SOMA_1281_INSTALAR -->
### Instalar un sistema y poner juegos, sin rodeos (1281)

- SOMA PC ofrece el siguiente disquete con un clic, añade juegos soltando su carpeta o su .zip, vuelve a la lista al salir y también los arranca en discos con FreeDOS.

<!-- SOMA_1280_COMO_USUARIO -->
### SOMA PC y SOMA MAC, usados como la primera vez (1280)

- Cerrar la ventana con el ordenador encendido avisa antes de apagarlo; la caja de C: crea el disco entera; el disco duro no se toca en marcha; el selector recuerda la carpeta; el Turbo vuelve al apagar; y la Sound Blaster 16 ya no chasquea.

<!-- SOMA_1279_FRECUENCIA -->
### El portátil, a toda su frecuencia mientras emula (1279)

- Con SOMA PC o SOMA MAC en marcha se pide al procesador toda su frecuencia, y los MHz emulados bajan más tarde y menos. «abrir somapc estado» dice a cuánto va el procesador de verdad.

<!-- SOMA_1278_VENTANAS -->
### Windows de 16 bits, casi el doble de rápido en SOMA PC (1278)

- El procesador emulado carga segmentos y hace llamadas lejanas sin salir del camino rápido. En código como el de Windows 3.1 y 95 pasa de 104 a 183 millones de instrucciones por segundo.

<!-- SOMA_1277_VELOCIDAD_DE_VERDAD -->
### Cada ordenador emulado, a la velocidad que tuvo (1277)

- SOMA PC deja elegir solo entre los procesadores con los que se vendió cada ordenador y solo apagado; encendido queda el botón Turbo, en los que lo llevaban. SOMA MAC ya no tiene selector de velocidad.

<!-- SOMA_1276_TECLAS_F -->
### Las teclas F1 a F12, en los emuladores (1276)

- Con SOMA PC, SOMA MAC o un ordenador de la Juegoteca delante, F1-F12, Alt y Alt+F4 son suyos. En el ThinkPad se pone solo el bloqueo Fn y se deja después como estaba.

<!-- SOMA_1275_OTRO_ARRANQUE -->
### El teclado de SOMA PC, tras reiniciar desde DOS (1275)

- Los programas que reinician con la INT 19h ya no dejan el PC sin teclado, ni sin D: y S:.

<!-- SOMA_1274_COMO_IBM -->
### Los PC de los 80, más fieles (1274)

- La BIOS guarda los registros al avisar del reloj y del teclado, como la de IBM; arranca disquetes sin firma, y los programas reconocen el 286.

<!-- SOMA_1273_REINICIO -->
### Reiniciar SOMA PC desde dentro (1273)

- Los programas de DOS que reinician saltando a FFFF:0000 reinician de verdad, y el PC ya no corre de golpe el tiempo que llevaba encendido.

<!-- SOMA_1272_RATON_DOS -->
### El ratón de SOMA PC, aunque cargues MOUSE.COM (1272)

- Cargar MOUSE.COM o CTMOUSE ya no separa el puntero de DOS del de SOMA: al terminar de instalarse, vuelve el controlador de la BIOS.

<!-- SOMA_1271_MAC_LIBRE -->
### Un Unix libre arranca en nueve Mac de SOMA MAC (1271)

- NetBSD, que habla con el hierro sin pasar por la ROM, ha sacado cinco fallos de memoria virtual, teclado e interrupciones de los Mac de 68030 y 68040: corregidos.

<!-- SOMA_1270_APAGAR -->
### «Apagar el equipo» apaga SOMA PC (1270)

- La BIOS lleva la gestión de energía de los PC de los 90: apagar desde dentro apaga la ventana, y un sistema parado gasta menos.

<!-- SOMA_1269_MAS_DEPRISA -->
### SOMA PC va un 69 % más deprisa (1269)

- El procesador emulado hace lo mismo con bastante menos trabajo del equipo.

<!-- SOMA_1268_MIDI -->
### La música General MIDI suena en SOMA PC (1268)

- El puerto MIDI estaba, pero sin nada enchufado: los juegos con General MIDI o Roland se quedaban sin música.

<!-- SOMA_1267_PUNTERO -->
### El puntero y el reloj de SOMA PC, en su sitio (1267)

- En sistemas con ventanas el puntero podía empezar descolocado; y al reiniciar, el reloj volvía a la hora de encendido.

<!-- SOMA_1266_ARRANQUE_CD -->
### SOMA PC arranca desde un CD (1266)

- Basta con poner el CD y encender: si C: está vacío, arranca solo; si no, lo pregunta cuatro segundos.

<!-- SOMA_1265_BIOS -->
### La BIOS de SOMA PC contesta al joystick y a los programas que están parados (1265)

- Un juego se quedaba calibrando un joystick que no había, y GEM gastaba procesador sin hacer nada.

<!-- SOMA_1264_SIESTA -->
### Los programas de DOS que miran el teclado ya no van frenados (1264)

- La máquina se dormía hasta 55 milésimas aunque el programa estuviera trabajando.

<!-- SOMA_1263_EMM386 -->
### D: y S: salen también con EMM386 (1263)

- Con un gestor de memoria o con DOS cargado arriba, el CD y la carpeta compartida no aparecían.

<!-- SOMA_1262_VELOCIDAD -->
### SOMA PC ya no baja de velocidad por leer el CD (1262)

- El freno contaba como trabajo las esperas del pendrive: un Pentium a 200 MHz podía quedarse en 28.

<!-- SOMA_1261_UNIDADES -->
### D: y S: aparecen solas en SOMA PC (1261)

- El CD y la carpeta compartida ya no dependen del AUTOEXEC.BAT: las pone el BIOS con cualquier DOS, también arrancando de un disquete.

<!-- SOMA_1260_RATON_PILA -->
### Windows ya no se para con «Internal stack overflow» (1260)

- El ratón mandaba sus datos demasiado deprisa y los avisos se amontonaban unos dentro de otros.

<!-- SOMA_1259_WINDOWS_95 -->
### Windows 95 ya no se queda a rayas al arrancar (1259)

- El logotipo de las nubes se pinta bien, y las interrupciones que en un PC de verdad contestan ya no están vacías. El informe dice más cuando algo se cuelga.

<!-- SOMA_1258_AZAR -->
### SOMA PC y SOMA MAC, probados con programas al azar (1258)

- Dos pruebas nuevas en make test comprueban que ningún programa, por estropeado que esté, se sale de su memoria.

<!-- SOMA_1257_RATON_PAUSA -->
### El ratón gira sin parar en los juegos de SOMA PC, y hay botón de pausa (1257)

- A pantalla completa, llegar al borde ya no frena el giro. SOMA PC y SOMA MAC se pueden pausar.

<!-- SOMA_1256_ADELANTO -->
### Los discos de SOMA PC y SOMA MAC, más rápidos y sin mezclar datos (1256)

- La música de un CD podía colarse en lo que se escribía en el disco duro. Corregido. Las lecturas seguidas se traen de 64 en 64 sectores.

<!-- SOMA_1255_CUADRO -->
### SOMA MAC enseña cuadros enteros (1255)

- La imagen se toma al acabar cada cuadro, no a medio dibujar: lo que se mueve ya no sale partido.

<!-- SOMA_1254_NITIDEZ -->
### La pantalla de SOMA PC se ve nítida (1254)

- Letras y ventanas con el borde limpio en vez de borroso, y agrandar la imagen cuesta de un 15 a un 45 % menos.

<!-- SOMA_1253_DISQUETES -->
### Lo último que guardan el Apple II y el Lisa ya no se pierde (1253)

- Antes de apagar, sacar o cambiar el disquete, o reiniciar, se acaba de escribir. Al apagar SOMA, también se espera a SOMA PC y SOMA MAC.

<!-- SOMA_1252_BARRAS -->
### Las barras de desplazamiento de las fichas funcionan (1252)

- En SOMA PC y SOMA MAC solo estaban pintadas; ahora se arrastran, se pulsan y se mueven con el teclado. Una ventana maximizada ya no se encoge al llevar el ratón al borde.

<!-- SOMA_1251_LISA -->
### SOMA MAC tiene el Apple Lisa (1251)

- El de 1983, con su disquetera, su disco ProFile y su botón de encendido por programa (F12). La ROM la pone el autor.

<!-- SOMA_1250_AP1_MONITOR -->
### El Apple 1 arranca sin ROM (1250)

- SOMA lleva un monitor propio de 256 bytes con las mismas órdenes que el original. Si está la ROM, se usa esa.

<!-- SOMA_1249_MAC_QUADRA -->
### SOMA MAC tiene los Mac del 68040 (1249)

- LC 475, Centris 650, Quadra 650 y Performa 580 y 630, en color y con 32 MB. Todos los Mac con ficha se pueden encender.

<!-- SOMA_1248_MAC_040 -->
### SOMA MAC sabe imitar el 68040 (1248)

- El procesador de los Quadra, con su MMU, comparado con QEMU. Los ordenadores que lo llevan van en el siguiente.

<!-- SOMA_1247_MAC_DISCOS -->
### El disco duro sale en el escritorio de SOMA MAC (1247)

- Los discos que ya estaban puestos al encender no se le anunciaban al Mac: el disco duro no aparecía y no se podía instalar el sistema.

<!-- SOMA_1246_PC_TECLADO -->
### El teclado de SOMA PC no se queda mudo (1246)

- El ratón PS/2, encendido y sin nadie que lo leyera, dejaba sin teclado a todos los ordenadores desde el 286.

<!-- SOMA_1245_PC_CIRRUS -->
### SOMA PC tiene una gráfica que Windows conoce (1245)

- Una Cirrus Logic en el 386, el 486 y los Pentium, y lo que le faltaba a la Sound Blaster 16 para los controladores de Windows. Los 16 colores van mucho más rápido, y la velocidad ya no se queda en 24 MHz.

<!-- SOMA_1244_MAC_LC -->
### SOMA MAC tiene la familia LC (1244)

- LC, LC II, Classic II, Color Classic, LC III y IIvx: seis Macintosh más, con la pantalla en la placa y el chip que lleva el teclado y el reloj.

<!-- SOMA_1243_APPLE_1_Y_II -->
### SOMA MAC tiene el Apple 1 y el Apple II (1243)

- Los dos primeros ordenadores de Apple, con su ficha. El Apple II, con color, altavoz y dos disqueteras de 140 KB; el Apple 1, con su terminal de texto. Sus ROM van en la misma carpeta que las de los Mac.

<!-- SOMA_1242_MAC_IICI -->
### SOMA MAC tiene el Macintosh IIci (1242)

- 68030 a 25 MHz, en color, con su ficha y su sistema recomendado. Con él son diez ordenadores.

<!-- SOMA_1241_MAC_MAS -->
### SOMA MAC tiene cinco Mac más (1241)

- Macintosh 128K, 512K, II, IIx y SE/30, con su ficha y su sistema recomendado. La ROM del IIcx vale también para el II, el IIx y el SE/30. El 128K y el 512K van solo con disquetes de 400 KB. La ventana los enseña en filas, por fecha.

<!-- SOMA_1240_MAQ_NUCLEO -->
### SOMA PC y SOMA MAC corren en un núcleo para ellos solos (1240)

- Como el navegador, el vídeo y la IA, si sobran núcleos. El emulador y el escritorio dejan de turnarse. Falta medirlo en el T480s.

<!-- SOMA_1239_CERROJOS_64 -->
### Los cerrojos del núcleo se recuperan todos si muere su hilo (1239)

- La lista pasa de 32 a 64: había más de los que cabían, y los últimos no se soltaban ni salían en `mutex`.

<!-- SOMA_1238_LANZAR_RAPIDO -->
### Python, js, cc y los demás programas arrancan antes, sin parar el escritorio (1238)

- Se copian página a página en vez de byte a byte, y ceden la CPU. Python, de 540 a unos 115 ms de parón en QEMU.

<!-- SOMA_1237_QUE_INSTALAR -->
### Las fichas dicen qué sistema instalar en cada ordenador (1237)

- Un recuadro con el recomendado, los que también valen y el que mejor no, según la época y la memoria de cada uno. En las 20 fichas.

<!-- SOMA_1236_DISCO_DE_CADA_UNO -->
### Cada ordenador de SOMA PC y SOMA MAC, con su disco duro (1236)

- El 8086 con su DOS, el 486 con su Windows y cada Mac con su sistema. Al actualizar, todos empiezan con el disco que había. Los nuevos llevan el nombre de su ordenador.

<!-- SOMA_1235_MAC_MEMORIA -->
### SOMA MAC: el Plus y el SE pasan la prueba de memoria (1235)

- SOMA escribía el puntero del ratón en la memoria del Mac mientras la ROM la estaba comprobando: salía la cara triste (03FFFF). La lista de ROM reconocidas ya no repite nombres.

<!-- SOMA_1234_PC_WINDOWS -->
### Windows 3.x en SOMA PC: una falta de protección que no existía (1234)

- `CMP` contra memoria de solo lectura fallaba en modo protegido, que es donde corren Windows y los extensores de DOS. Encontrado comparando el procesador con Bochs en 220.000 situaciones al azar. Falta probarlo con Windows.

<!-- SOMA_1233_MAQ_DISCOS -->
### Los discos de SOMA PC y SOMA MAC, a prueba de discos estropeados, y S: sin esperas (1233)

- Fuzzer de FAT12, FAT16, HFS y CD (840.000 imágenes estropeadas, ningún fallo). Leer de la carpeta compartida desde DOS ya no lee la carpeta entera cada vez, y no se escribe en archivos de más de 2 GB.

<!-- SOMA_1232_EXFAT_AL_DIA -->
### Copiar muchos archivos a Mi unidad no se frena, y un error del pendrive no esconde otros (1232)

- El índice de cada carpeta se pone al día en vez de rehacerse (de 1,9 a 0,004 ms por archivo en una de 6.000). Un error de escritura al crear o renombrar ya no puede hacer desaparecer el archivo de detrás ni dejar dos nombres para los mismos datos.

<!-- SOMA_1231_CONC_UNIDADES -->
### `conctest` prueba también Mi unidad (1231)

- Cuatro hilos escriben, renombran, leen y borran a la vez en el pendrive y se comprueba byte a byte. Ya no toma por fuga una reserva única de otro hilo.

<!-- SOMA_1230_FICHAS_LIGERAS -->
### Menos esperas en SOMA PC, SOMA MAC y las fichas (1230)

- Un programa de DOS ya no puede llenar el pendrive colocándose muy lejos en un archivo de S:, cambiar el final de un archivo no lo escribe entero, la lista de juegos no para el escritorio y las fotos de las fichas se sueltan al cerrarlas.

<!-- SOMA_1229_MAQ_HILOS -->
### SOMA PC y SOMA MAC, sin parar el escritorio ni pisarse entre hilos (1229)

- Cambiar de disco mientras se escribía podía dejar un sector en el disco nuevo; encender paraba el escritorio un tercio de segundo y se podía encender dos veces. Los dos lo hacen ya en su propio hilo, con su copia de los discos, y al apagar devuelven unos 10 MB.

<!-- SOMA_1228_FICHAS_DATOS -->
### Las fichas, comparadas con Wikipedia (1228)

- Corregidas las fichas del Classic, el 286, el Color Classic y el Performa 630, y precisadas fechas, precios y ventas de otras doce.

<!-- SOMA_1227_FICHAS -->
### La historia de cada ordenador (1227)

- SOMA PC y SOMA MAC tienen una ficha de cada uno de sus ordenadores, y de los Mac que vienen: historia, por dentro, programas, curiosidades y fotos de Wikimedia Commons que se guardan en Mi unidad.

<!-- SOMA_1226_MAC_IICX -->
### SOMA MAC: un Mac en color (1226)

- **SOMA MAC** tiene un cuarto ordenador, el Macintosh IIcx: 68030, 8 MB, 256 colores y hasta 1024 x 768. Y el informe se guarda en un archivo con todo lo necesario para buscar un fallo.

<!-- SOMA_1225_MAC_030 -->
### SOMA MAC: el procesador de los Mac de color (1225)

- **SOMA MAC** tiene ya un 68030 con su MMU y su coprocesador 68882, comparados con un emulador ajeno.

<!-- SOMA_1224_MAC_VENTANA -->
### SOMA MAC: la ventana (1224)

- La aplicación **SOMA MAC**: un Macintosh Plus, SE o Classic con sus disquetes, su disco duro y una carpeta compartida. Las ROM van en `Mi unidad / SOMA MAC / ROM`, y la ventana dice cuál falta.

<!-- SOMA_1223_MAC_HFS -->
### SOMA MAC: discos HFS (1223)

- **SOMA MAC** sabe hacer y leer los discos de los Mac (HFS), comprobado con un programa ajeno.

<!-- SOMA_1222_MAC -->
### SOMA MAC: la máquina (1222)

- **SOMA MAC** empieza: un Macintosh Plus, SE o Classic, con su 68000, su pantalla, su sonido y sus discos. Aún sin ventana.

<!-- SOMA_1221_PC_VOODOO -->
### SOMA PC tiene una Voodoo (1221)

- **SOMA PC**: el Pentium lleva una aceleradora 3D como la 3dfx Voodoo, con su bus PCI. `C:\SOMA\VUDU` es una demostración para verla.

<!-- SOMA_1220_PC_IDE -->
### SOMA PC: puertos de los discos y ratón PS/2 (1220)

- **SOMA PC** tiene controladoras IDE, ATAPI y de disquetes y ratón PS/2, que es lo que usa Windows. Comparadas con las de QEMU.

<!-- SOMA_1219_PC_CD -->
### SOMA PC tiene lector de CD-ROM (1219)

- **SOMA PC** lee CD (.iso, .cue y .bin) en D:, sin instalar nada en DOS, y toca su música.

<!-- SOMA_1218_PC_ASPECTO -->
### SOMA PC con aspecto de ordenador (1218)

- **SOMA PC** enseña el microchip de cada ordenador, botones de encendido, Reset y Turbo, un marcador de MHz y las unidades con su luz. Los archivos que se sueltan en la ventana van a la carpeta compartida con DOS.

<!-- SOMA_1217_PC_286_MMX -->
### SOMA PC: un 286 y un Pentium MMX (1217)

- **SOMA PC** tiene dos ordenadores más: un 286 a 12 MHz con 2 MB y un Pentium MMX a 200 MHz con 64 MB.

<!-- SOMA_1216_PC_TECLADO -->
### SOMA PC: el teclado con MS-DOS 6.22 (1216)

- El teclado de **SOMA PC** contesta a tiempo a los programas que le preguntan, como el instalador de MS-DOS. `abrir somapc informe` dice por dónde va la máquina.

<!-- SOMA_1215_PC_SB16 -->
### SOMA PC: Sound Blaster Pro y 16 (1215)

- En **SOMA PC**, el 386 lleva una Sound Blaster Pro y el 486 y el Pentium, una Sound Blaster 16: sonido en estéreo y de 16 bits, y música FM con OPL3.

<!-- SOMA_1214_PC_SVGA -->
### SOMA PC: SVGA (1214)

- El 386, el 486 y el Pentium de **SOMA PC** tienen tarjeta SVGA con VESA 2.0: hasta 1280x1024 y 16 millones de colores, para los juegos y programas de DOS que la piden.

<!-- SOMA_1213_PC_PENTIUM -->
### SOMA PC: un 486 y un Pentium (1213)

- En **SOMA PC** se puede elegir también un 486 con 16 MB o un Pentium con 32 MB. Si el equipo no da para la velocidad pedida, baja sola lo justo para que la música y el reloj vayan bien.

<!-- SOMA_1212_PC_X87 -->
### SOMA PC: el coprocesador matemático (1212)

- El 386 de **SOMA PC** tiene coprocesador, comprobado contra el de un procesador de verdad. Lo piden los programas de cálculo y dibujo y muchos juegos en 3D.

<!-- SOMA_1211_PC_JUEGOS -->
### SOMA PC: tus juegos de DOS (1211)

- **SOMA PC** tiene una lista con los juegos de `C:\JUEGOS`. «Jugar» enciende la máquina y arranca el juego, y cada uno recuerda su máquina, su velocidad y su programa.

<!-- SOMA_1210_PC_COMPLETA -->
### SOMA PC a pantalla completa (1210)

- **SOMA PC** se puede ver a pantalla completa, con su botón o con Alt+Intro, que también sirve para salir. Esc sigue siendo de DOS.

<!-- SOMA_1209_PC_386 -->
### SOMA PC: un 386 con 4 MB (1209)

- En **SOMA PC** se elige la máquina, 8086 con 640 KB o 386 con 4 MB, y la velocidad se sube y se baja con − y + aunque esté encendida, de un XT a la máxima.

<!-- SOMA_1208_PC_PROTEGIDO -->
### SOMA PC: el modo protegido (1208)

- El procesador de **SOMA PC** tiene ya el modo protegido del 386 (segmentos, páginas, anillos, tareas y modo virtual 8086), la base para los juegos de 32 bits. Aún no se usa desde la ventana.

<!-- SOMA_1207_PC_SONIDO -->
### SOMA PC: sonido (1207)

- **SOMA PC suena**: altavoz, AdLib y Sound Blaster (`A220 I5 D1`), con la configuración ya puesta en DOS. Solo ocupa la tarjeta de sonido mientras suena algo.

<!-- SOMA_1206_PC_VGA -->
### SOMA PC: gráficos y ratón (1206)

- **SOMA PC tiene ya gráficos**: CGA, EGA, VGA y los modos raros de los juegos, comparados punto por punto con la VGA de QEMU. El ratón de SOMA funciona dentro de DOS sin capturarlo y sin cargar ningún controlador.

<!-- SOMA_1205_PC_COMPARTIDA -->
### SOMA PC: una carpeta compartida en vivo (1205)

- **S:** en DOS es la carpeta `SOMA PC/Compartida` de Mi unidad. Con la máquina encendida, lo que se copia en Archivos sale en DOS y lo que guarda DOS sale en Archivos. Se carga sola cuando C: tiene un DOS instalado.

<!-- SOMA_1204_PC_DISCO -->
### SOMA PC: su disco duro, también en Archivos (1204)

- **El disco C: de SOMA PC** se crea con un clic (100, 250 o 500 MB), ya con formato, y sale en Archivos como «SOMA PC (C:)» y en la Terminal en `/usb/SOMA_PC`. Se le copian archivos y se sacan como en cualquier carpeta. Con la máquina encendida, desde SOMA solo se lee.

<!-- SOMA_1203_PC_VENTANA -->
### SOMA PC: la ventana (1203)

- **SOMA PC**, aplicación nueva: un ordenador con DOS en una ventana. Se le ponen disquetes y un disco duro (imágenes `.img`), se enciende y se escribe en él. Corre aislado: un programa de DOS que lo rompa no afecta a SOMA. En la Terminal, `abrir somapc`.

<!-- SOMA_1202_PC_MAQUINA -->
### SOMA PC: la máquina y su BIOS (1202)

- **SOMA PC** ya arranca DOS en las pruebas: memoria, interrupciones, reloj, teclado, pantalla de texto, disquetes y discos duros, con una BIOS propia escrita de cero. FreeDOS funciona; la ventana llega en el siguiente parche.

<!-- SOMA_1201_PC_CPU -->
### SOMA PC: el procesador (1201)

- **SOMA PC**, un ordenador con MS-DOS dentro de SOMA, empieza por su procesador: un x86 nuevo, comprobado instrucción a instrucción contra 1,76 millones de casos de un 386 de verdad. Aún no se ve nada. El plan, en `docs/SOMA_PC.md`.

<!-- SOMA_1136_WEBGL -->
### Gráficos en 3D en las webs: WebGL 1 y 2 (1136)

- Las webs con gráficos en 3D funcionan: WebGL 1 y 2, dibujados por el procesador con todos los núcleos libres, sin tarjeta gráfica ni bibliotecas de fuera. Vistos: three.js, mapas de MapLibre y las pruebas de Khronos.
- Las animaciones de JavaScript que tardan en dibujarse van más fluidas: una de 13 ms por cuadro pasa de 34 a 62 por segundo.
- El navegador ya no se cierra cuando una página usa más de 64 MB en lienzos, y puede usar hasta un tercio de su memoria.
- Las imágenes con pocos puntos transparentes ya no salen a veces opacas: se miraba solo uno de cada siete.
- JavaScript estricto: una función declarada dentro de un bloque, fuera de cualquier función, se ve dentro de él.
- Queda apuntado en `docs/NAVEGADOR_SIGUE.md` dónde se deja el navegador y por dónde seguir.

<!-- SOMA_1135_RADAR -->
### La WiFi usa el 5 GHz aunque el router vaya por un canal con radar (1135)

- La WiFi usa el 5 GHz del router aunque vaya por un canal con radar (52 a 144), si da más del doble que lo demás, y atiende al aviso de cambio de canal. Antes se quedaba en 2,4 GHz.

<!-- SOMA_1134_DECIMALES -->
### Renglones partidos por el mismo sitio que en Chrome (1134)

- Los renglones se parten por el mismo sitio que en Chrome muchas más veces: las palabras y los anchos de las cajas se suman en 1/64 de punto, no en puntos enteros.
- Texto justificado: cuentan los blancos de alrededor de negritas y enlaces, los fondos acompañan al texto y los renglones con un icono también se justifican.
- `Range.getClientRects()` de un trozo de un solo texto ya no incluye lo que viene detrás en la página.

<!-- SOMA_1133_CHINO -->
### Navegador: chino, japonés y coreano (1133)

El navegador escribe chino, japonés y coreano (salían «????»): 14.384 caracteres de Noto Sans, 1,8 MB que solo se abren cuando una página los usa. Las líneas se parten y miden como en Chrome. [Detalle](docs/PARCHE_1133_CHINO.md)

<!-- SOMA_1132_FIRMA -->
### Navegador: repintar solo lo que cambia (1132)

Un cambio en una página (el ratón sobre un enlace, un reloj, un carrusel, el cursor de un campo) ya no repinta la vista entera: se recorre la página sin pintarla, se compara por cuadros de 64 x 32 con la vez anterior y se pintan solo los distintos. Entre 3 y 9 veces menos trabajo por cambio. De paso, la viñeta de una lista, un borde con imagen o una cursiva ya no se quedan sin pintar al partir la página por ahí. [Detalle](docs/PARCHE_1132_FIRMA.md)

<!-- SOMA_1131_PASOS -->
### Navegador: menos vueltas en el JavaScript de todos los días (1131)

`arguments.length` y `arguments[i]` ya no crean la lista: las funciones que solo miran eso (casi todo lo que sale de un traductor) cuestan menos de la mitad. Las búsquedas en cadenas van de 16 en 16 letras, `replace` sin resultado no copia, `structuredClone` y compañía copian los datos corrientes sin JavaScript, y las condiciones y cuentas se hacen en el sitio. Entre un 5 y un 13 % menos de trabajo al cargar webs con mucho JavaScript. [Detalle](docs/PARCHE_1131_PASOS.md)

<!-- SOMA_1130_PROTEGIDOS -->
### Qué parches tocan archivos protegidos (1130)

- **Documentos.** Siete parches de la noche del 25 al 26 (1117, 1118, 1119, 1121, 1122, 1124 y 1126) tocan archivos de `protected.txt`, con permiso del autor, y sus documentos no lo decían o decían lo contrario. Ya lo dicen.

<!-- SOMA_1129_MARCOS -->
### Un marco avisa cada vez que carga (1129)

- **Marcos** (`<iframe>`). La página se entera de cada carga de un marco, y cuando ya ha terminado: a veces el aviso salía antes, con lo viejo, y luego ya no volvía. Volver a poner la misma dirección o pedir que se recargue ya lo recarga.

<!-- SOMA_1128_ANTEPASADOS -->
### Las webs con muchas clases, enteras (1128)

- **Webs con muchas clases (Tailwind).** De un elemento con más de 18 clases solo se tenían en cuenta las primeras para lo que lleva dentro, y las reglas que dependían de las demás no se aplicaban. Es un estilo de hacer webs muy corriente: afectaba a muchas.
- **Iconos y logotipos con el color del texto** (`currentcolor`), con su color aunque la web lo escriba después. El logotipo de la BBC salía azul.
- **fifa.com** ya se ve: se quedaba en gris porque `document.createEvent` no daba sucesos de su clase.

<!-- SOMA_1127_CRUCES -->
### El HTML mal escrito, entendido como lo entiende Chrome (1127)

- **Etiquetas cruzadas o sin cerrar.** Un `</b>` con un párrafo dentro ya no cierra el párrafo, y una negrita sin cerrar sigue donde toca. El título de berkshirehathaway.com salía partido en dos. Leídas en SOMA y en Chrome, 40 portadas de verdad dan el mismo árbol, etiqueta a etiqueta.
- **Tablas mal hechas.** Lo que está suelto dentro de una tabla va delante de ella, como en los demás navegadores.
- **Cambiar un trozo de un enlace** (`a.search`, `a.hash`, `a.pathname`…) deja lo demás como estaba. Antes sustituía la dirección entera, y muchas webs montan así sus peticiones.

<!-- SOMA_1126_TABLAS -->
### Tablas, fondos de página e iconos, como en Chrome (1126)

Tanda de webs de otro estilo (wikis, documentación, webs antiguas y de la administración), al lado de Chrome:

- **Tablas.** Se ven las rayas de las filas, los grupos y las columnas cuando los bordes van juntos (`border-collapse`): antes solo las de las celdas. Los títulos van fuera del borde y debajo si la web lo pide: el pie de las fotos de cualquier wiki salía encima. `<col>` y `<colgroup>`, `frame` y `rules`, fondos de fila con degradado.
- **La imagen de fondo de la página** no se pedía nunca (`body { background: url(…) }` y `<body background>`).
- **Iconos.** Los dibujos SVG sin medidas ya no salen enormes dentro de un botón o de un menú, no falta la mitad de los de Font Awesome 6, y se ven los logos puestos con `<object>` (aemps.gob.es).
- Bordes dobles, hundidos, en relieve y en surco, con los tonos de Chrome; `<hr>` igual que la suya.
- `<br clear="all">` baja por debajo de lo flotante.
- Los guiones con los renglones acabados en retorno de carro ya funcionan (nationalgeographic.com.es).
- El respaldo de las fuentes en el disco vuelve a llevar `core/mem.c`: se había quedado fuera por lo que ha crecido el navegador.

<!-- SOMA_1125_FORMAS -->
### Las webs grandes, más ágiles, y los mapas de Google enteros (1125)

Buscando el hotel más barato en trivago.es la página tardaba medio minuto en dejarse usar y el mapa salía con trozos en blanco. Las dos cosas eran del motor y valen para cualquier web grande:

- **Webs grandes, más ágiles y con menos memoria.** SOMA comparte la «forma» de los objetos de JavaScript (qué propiedades tienen y en qué orden) para leerlos deprisa. Las formas no se soltaban nunca, y al llegar a 60.000 cada objeto nuevo se llevaba una para él solo: el doble de memoria, sin atajos y con las recogidas mucho más lentas. Ahora, al recoger, las que ya no usa nadie se van. La misma página de trivago.es, grabada y repetida: de 54 segundos de procesador a 22, y de 18 segundos recogiendo memoria a 4. Se nota más cuanto más rato lleva abierta una web.
- **Los mapas de Google, enteros.** Lo que va dentro de algo movido con `transform: matrix(…)` se recortaba en otro sitio, y faltaban las losas de un lado. De paso, un `matrix(1, 0, 0, 1, x, y)` ya no pasa por el camino caro: el mapa se mueve más suave.
- Un nombre que cabe ya no sale con puntos suspensivos («Hoteles.c…») cuando la página usa `word-break: break-all`.

<!-- SOMA_1124_PUBLICAS -->
### Webs de la administración y encargos de todos los días (1124)

Tanda de webs públicas (seg-social, SEPE, DGT, Renfe, AENA, Correos, BOE, ministerios, INE) y encargos de todos los días al navegador autónomo (traducir en DeepL, bajar el sumario del BOE, el hotel más barato). Lo que salía mal y ya no:

- **correos.es**: «Error de configuración del widget» en vez del asistente. Una expresión regular sobre un texto largo (una foto en base64 dentro de los datos) agotaba la pila y contestaba «no coincide». Ahora hay camino corto para lo que se repite con largo fijo, y un segundo emparejador, con la pila en memoria, que entra cuando el normal no puede.
- **aena.es**: sin aviso de cookies y sin iconos. Un guion que hace `head.innerHTML += …` mientras se carga la página ya no borra los guiones que vienen detrás; y una letra de iconos con un dibujo de 34.742 puntos ya no se rechaza entera.
- **mapa.gob.es, miteco.gob.es**: fotos cortadas, marcos negros y botones en dos filas. Un selector que no se entiende (los de Internet Explorer) estropea su regla entera, como en los navegadores; una sombra mal escrita no vale; y caben más de ocho clases seguidas en un selector.
- **ine.es**: el carrusel se quedaba a medio camino. Las cajas con `scroll-snap` siguen paradas en su sitio cuando la página cambia, y `scrollLeft = x` va suave si la página lo dice.
- Reglas de las hojas de estilo de fuera (`hoja.cssRules`, `insertRule`, `@import`): salían vacías y no se podían cambiar.
- Iconos y dibujos con color transparente (los corazones de trivago.es salían negros), `getComputedStyle` de bordes y de tamaños en %, botones con alto mínimo, `<input>` y fotos con `border-box`, fotos en tablas de webs antiguas sin el hueco de debajo, márgenes de los marcos.
- El navegador autónomo ya puede pulsar el «Aceptar» de una lista de ordenar o filtrar sin pedir permiso, y si una conexión se corta antes de contestar, se intenta otra vez (también al guardar un archivo).

<!-- SOMA_1123_MEMORIA -->
### Una web grande ya no deja de contestar por quedarse sin memoria (1123)

Una web grande ya no deja de contestar a los clics por quedarse sin memoria: antes de parar un guion se recoge lo que no es de nadie, y lo analizado de las funciones que no se usan se suelta (twitch.tv, 60 MB menos). El encargo «busca el hotel mas barato en Sevilla» llega hasta el final en trivago.es. Y las cabeceras y columnas con `stretch` y `fit-content(100%)` (rumbo.es, airbnb.es).

<!-- SOMA_1122_MASWEBS -->
### Segunda tanda de webs: CNN, The Guardian, IKEA, Mercadona, Correos, Metro de Madrid, weather.com (1122)

Segunda tanda de webs, SOMA al lado de Chrome (unas cuarenta portadas). cnn.com y theguardian.com ya no salen en tiras: las hojas de estilo comprimidas no dejan espacio tras un parentesis y SOMA lo leia todo pegado, y `grid-column: nombre` solo ponia el principio. ikea.com con su negrita (`clamp()` y `calc()` valen en cualquier propiedad), mercadona.es sin letra engordada dos veces, correos.es con sus tarjetas, metromadrid.es sin errores, weather.com con su hora: las fechas se leen como en Chrome y estan las 597 zonas horarias. Los parrafos vacios de WordPress ya no doblan los huecos.

<!-- SOMA_1121_GUARDA -->
### El navegador autonomo guarda fotos, PDF, musica y videos, y lee los PDF (1121)

El navegador autonomo guarda archivos: «busca cinco fotos de Disneyland y guárdalas», y lo mismo con un PDF, una cancion o un video. Ve las fotos de la pagina con su tamano, coge la grande y no la miniatura, mira que lo que llega sea de verdad una foto o un PDF, le pone el nombre que toca y no repite. Si se lo has pedido no pregunta; por un programa o un comprimido, si. Tambien lee los PDF que abre, que antes lo dejaban parado.

<!-- SOMA_1120_ATRIBUTOS -->
### `setAttributeNS` y los atributos como nodos: graficas en SVG y reproductores de video que salian vacios (1120)

`setAttributeNS` tomaba el espacio de nombres por el nombre del atributo: graficas y mapas en SVG que se dibujan asi salian vacios, y tambien el reproductor de video de pexels.com y los hechos con media-chrome. Los atributos de un elemento son nodos de verdad: cambiar su `value` cambia el elemento. Se puede heredar de `DocumentFragment`, `Text` y `Comment`.

<!-- SOMA_1119_ESTILOS -->
### Cincuenta webs al lado de Chrome: ine.es, 20minutos.es, civitatis.com y la letra de las paginas (1119)

Primera tanda de webs mirando SOMA y Chrome a la vez. ine.es ya sale entera (formularios que van a un marco, documentos de marcos del mismo sitio, paginas antiguas sin doctype), 20minutos.es enseña sus iconos (dibujos en otro archivo SVG), civitatis.com ya no cierra el navegador, y las fotos grandes de filmaffinity.com no agotan la memoria. La letra de las paginas tiene el grosor de Chrome y las de Google Fonts pesan de cinco a diez veces menos. Mas: margenes `auto` en la linea, minimo de los campos en filas flexibles, `background-size` con un lado, `clip-path: none`, `text-indent` en botones y redondeo de `Intl`.

<!-- SOMA_1118_SALTOS -->
### Adelantar y retrasar los videos de las webs, al momento (1118)

- Un salto en un video de una web ya no se queda colgado, y no arranca otro reproductor: sigue el mismo proceso con el flujo nuevo. En QEMU, de unos 700 ms a menos de 250.
- Arrastrando la barra solo se hace el ultimo salto; la imagen de antes se queda hasta que sale la nueva.
- `fetch` baja archivos de hasta 96 MB y un `ArrayBuffer` llega a 256 MB.

<!-- SOMA_1117_FOTOS -->
### Las fotos grandes, enteras y nitidas (1117)

- **Corregido**: de las fotos grandes o lentas se veia solo una franja. Tenian 10 segundos y 8 MB; ahora no se cortan mientras sigan llegando, y si la red falla a medias siguen desde donde iban.
- Fotos de hasta 256 megapixeles, y las que ocupan el ancho de la ventana ya no salen borrosas.

<!-- SOMA_1116_ESPERAS -->
### Las pruebas, en menos tiempo (1116)

- La prueba del navegador abre las paginas a la vez: de 10 minutos a menos de 3, con las mismas comprobaciones. La bateria completa va una vez por tanda, antes de publicar; en cada parche, las pruebas que el cambio puede romper.

<!-- SOMA_1115_BANDA -->
### La WiFi se conecta al punto mas rapido (1115)

- Si la red tiene 2,4 y 5 GHz con el mismo nombre, SOMA se conecta al que promete mas velocidad, no al que mas se oye. Si falla, prueba el otro y no insiste durante diez minutos.
- `wifi banda auto|2|5|senal` para elegirlo a mano, y `navegador diagnostico` dice los demas puntos de la red.

<!-- SOMA_1114_SOMBRAS -->
### Sombras y velos mas baratos (1114)

- Navegador: pintar una pagina con sombras y rellenos medio transparentes cuesta alrededor de la mitad (idealo.es), con los mismos puntos.

<!-- SOMA_1113_TROZOS -->
### Lo que se mueve solo se repinta en su sitio (1113)

- **Corregido**: un GIF o un marco que cambiaba, aunque no se viera, repintaba la ventana entera del navegador. En idealo.es era la mitad del trabajo, y no paraba mientras la pagina estuviera abierta.
- `navegador diagnostico` cuenta lo que se pinta, y dice la velocidad de recepcion de la WiFi de verdad (decia siempre 1 Mbit/s).

<!-- SOMA_1112_SUBRAYADO -->
### Los subrayados, como en los demas navegadores (1112)

- `text-decoration-color`, `-style` (doble, puntos, rayas y onda), `-thickness`, `text-underline-offset` y `caret-color`: antes no se conocian. Los enlaces que esconden su raya con un color transparente la ensenaban.
- El subrayado, el tachado y la raya de encima van a la misma altura y con el mismo grosor que en Chrome (medido con letra de 10 a 64).

<!-- SOMA_1111_FETCH_CACHE -->
### Lo que piden las paginas con JavaScript usa la cache (1111)

- **Corregido, desde el 1105**: la segunda vez que una pagina pedia unos datos con ETag recibia una respuesta 304 vacia en vez de los datos. Pasaba al volver a una web o recargarla.
- `fetch` y `XMLHttpRequest` usan la cache tambien a otros servidores, con cabeceras y con credenciales, y la pagina ve las cabeceras de la respuesta guardada.
- La opcion `cache` de `fetch` (`no-store`, `reload`, `no-cache`, `force-cache`, `only-if-cached`) hace lo que dice.

<!-- SOMA_1110_COLA_WIFI -->
### La WiFi manda antes lo que corre prisa (1110)

- WiFi: los nombres, los saludos y las peticiones ya no esperan detras de los acuses de lo que se esta bajando, y los acuses atrasados se juntan. En el simulador, una portada baja entre un 25 % y
  tres veces antes, segun lo ocupado que este el canal. En la tarjeta esta sin comprobar. `wifi cola off` vuelve a lo de antes.
- Nombres: 64 preguntas a la vez (se atascaba en 16) y, si el servidor no contesta a la primera, se pregunta al segundo del router.
- `navegador diagnostico` espera a que la pagina se pinte y dice como va la radio, lo que se pierde al recibir y lo que tarda el servidor de nombres.
- `pixelcounter.marca.com` no es un fallo de SOMA: ese servidor firma con SHA-1.

<!-- SOMA_1109_ESTADO -->
### La prueba de arranque, los errores de JavaScript del informe y el estado del proyecto (1109)

- `docs/NAVEGADOR_SIGUE.md`: el punto exacto en que queda el navegador, lo que falta por comprobar en el T480s y los pasos siguientes.
- `tools/boot_smoke.py`: espera el tiempo que se le pide (cortaba a los 30 s aunque `publicar.py` pidiera 90), repite una vez y dice en que etapa se quedo.
- `Error().stack` incluye el renglon del propio guion: el gestor de anuncios de El Mundo y Marca ya arranca.
- `\p{...}` en las expresiones regulares con los datos de Unicode: los textos traducidos de Idealo y de otras webs se leen bien.
- Cuando una conexion segura no se establece, el navegador dice por que.

<!-- SOMA_1108_RAFAGAS -->
### El motor web ya no espera al escritorio y la WiFi no tira tramas (1108)

- El motor web esperaba al nucleo 0 por cada 16 paginas de memoria nueva: ahora pide tramos de 512 KiB o 1 MiB. En una portada grande, de 8016 esperas a 329.
- WiFi: caben 124 tramas a la vez en la tarjeta (eran 28) y, si se llena, se espera sitio en vez de tirarlas.
- Un saludo TCP perdido se repite a los 0,3 s (era 1 s) y un nombre a los 0,25 s (eran 0,7 s).
- `navegador diagnostico` dice lo que se ha perdido, lo que ha esperado el motor al nucleo 0 y la velocidad del procesador.

<!-- SOMA_1107_GRUPOS -->
### Mapas en blanco, logotipos recortados e iconos montados (1107)

- Mapas de Leaflet (OpenStreetMap y muchas otras webs): ya no salen en blanco. `mix-blend-mode` se mezcla solo con lo que hay en su contexto de apilado.
- Imagenes SVG con ancho y alto pero sin `viewBox`: se escalan en vez de recortarse.
- Iconos hechos con letras: su ancho se media mal la segunda vez y descolocaba las cabeceras.

<!-- SOMA_1106_MAC_VERSION -->
### La prueba del comprobador de Mac (1106)

- La prueba del comprobador de Mac fallaba desde el 1103 por su numero de version.

<!-- SOMA_1105_CACHE -->
### Guardar lo ya bajado como los demas navegadores (1105)

- El navegador guarda casi todo lo que los servidores dejan guardar (antes, poco mas de la mitad) y pregunta si ha cambiado en vez de volver a bajarlo. La segunda visita a una web pide una fraccion de las cosas.
- La memoria para lo guardado pasa de 48 a 256 MB en equipos con memoria de sobra.

<!-- SOMA_1104_CIFRADO_RAPIDO -->
### Conexiones cifradas mas rapidas y un medidor de la carga (1104)

- Abrir una conexion cifrada gasta entre 5 y 10 veces menos procesador, con las mismas comprobaciones.
- El navegador se conecta por adelantado con los servidores que la pagina va a necesitar.
- `navegador diagnostico <web>` dice en que se va el tiempo de carga: red, cifrado, motor y las descargas mas lentas.

<!-- SOMA_1103_MAC_ENLAZA -->
### El comprobador de Mac exige lo mismo que el Mac (1103)

- La prueba del DNS enlaza en el Mac, y `tools/mac_check.py` exige lo mismo que el enlazador de Apple: antes no veia los nombres que faltaban en funciones sin usar.

<!-- SOMA_1102_RED_MAC -->
### Las pruebas de la red enlazan en el Mac (1102)

- Las pruebas del 1101 compilan en el Mac: nueve no enlazaban por dos referencias debiles, que macOS no admite. La auditoria avisa si vuelve a haber alguna.

<!-- SOMA_1101_RED_SIN_ESPERAS -->
### La red no para al navegador (1101)

- El navegador ya no se para en cada operacion de red. Enviar una peticion esperaba una ida y vuelta completa, cerrar una conexion hasta 3 s, y cada nombre de servidor paraba todas las descargas. Una pagina de 60 imagenes a 60 ms pasa de 9,7 s a menos de 2 s.
- 32 conexiones a la vez para el navegador (eran 8), 16 de HTTP/2 (eran 4) y seis por servidor.
- Los paquetes perdidos se repiten segun lo lejos que este el servidor, no al segundo.
- `tools/banco_web/lazo.c` y `red_lejana.py`: para medir SOMA y el motor con distancia, perdidas y HTTPS de verdad.

<!-- SOMA_1100_PAGINA -->
### Lo que quedaba pendiente en las páginas web (1100)

- **Iconos y logotipos** puestos con `content: url(...)`: se ven.
- **`<label>` dentro de un árbol sombra** y `getComputedStyle` de las formas cortas (`flex`, `gap`, `inset`, `background`…), como en Chrome.

<!-- SOMA_1099_REALES -->
### El navegador autónomo, en webs de verdad (1099)

- **Encargos completos en webs reales**: trenes con precios en renfe.com, el tiempo en aemet.es, hoteles en booking.com, y búsquedas en casadellibro.com, idealo.es, filmaffinity.com, youtube.com e instant-gaming.com.
- **Lo que ve el modelo**: días con su fecha y su precio, enlaces con ranuras, dibujos con su `alt`, lo que tapa la página primero y mucho menos ruido.
- **Media web se le escapaba**: con la lista de letras de Bootstrap, los textos cortos pasaban por iconos.
- **Lo que hace**: comprueba lo que ha escrito, espera a que la página acabe, sabe si aún está buscando, y la petición al modelo es siempre UTF-8 válido.

<!-- SOMA_1098_ENCAJE -->
### Lo que se veía mal en webs de verdad (1098)

- **Webs que no funcionaban**: las de Vue con `<template v-if>` (instant-gaming.com), las que dejan un `<svg>` sin cerrar (gog.com) y varias de Angular.
- **`Intl` de verdad**: precios, fechas y orden alfabético como en Chrome.
- **`subgrid`**, topes de alto en %, `initial`, `unset` e `inherit`, columnas y tablas en %.
- **Maquetación comparada caja por caja con Chrome** en webs reales: absolutos dentro de enlaces en línea, bloques junto a flotantes, flotantes que se salen, `flex: 31%`, `flex-shrink` grandes, `height: 100%` que encoge, campos en %, celdas relativas y `justify-self`.
- **Shadow DOM declarativo** (`<template shadowrootmode>`) y `<label for>` dentro de él.
- **Letras**: `<script charset>` y `TextDecoder` con ISO-8859-15 y otras once de un octeto.
- La consola de la página recibe el teclado con el panel de SOMA abierto.

<!-- SOMA_1097_SEGURO -->
### El navegador autónomo protege mejor tarjetas y claves (1097)

- Corrige un descuido del 1090: un campo rotulado «Número de tarjeta» con un nombre interno raro no se reconocía como pago.
- SOMA no escribe números de tarjeta ni IBAN en ningún campo, y no hace caso a botones que le dan órdenes.

<!-- SOMA_1096_CONTROLES -->
### El navegador autónomo mueve deslizadores y contadores propios de cada web (1096)

- Mueve los deslizadores de precio y los contadores que cada web hace a su manera, y sabe si un menú está abierto.

<!-- SOMA_1095_RESPUESTA -->
### La respuesta del navegador autónomo se lee bien (1095)

- La respuesta final ya no se corta a 512 caracteres ni sale en un bloque: conserva renglones y viñetas.

<!-- SOMA_1094_ENCARGOS -->
### Formularios con opciones: la web sabe si has elegido una (1094)

- Una web que preguntaba qué opción estaba marcada en un formulario recibía siempre la primera, aunque no hubieses elegido ninguna.
- Seis encargos completos (vuelo, ofertas, hotel, mesa, menús y compra) forman ya parte de las pruebas.

<!-- SOMA_1093_VISTOS -->
### El navegador autónomo no te da precios inventados (1093)

- Si el modelo da un precio que no ha salido en ninguna página, se le devuelve; si insiste, te lo avisa.

<!-- SOMA_1092_FIRME -->
### El navegador autónomo no se atasca ni insiste (1092)

- Entiende más formas de contestar del modelo, reintenta si falla y no repite lo que no lleva a nada.
- Las comprobaciones de «no soy un robot» no las toca: te avisa para que las resuelvas tú.

<!-- SOMA_1091_MENUS -->
### El navegador autónomo abre menús y mira a los lados (1091)

- Abre los menús que salen al pasar el ratón, recorre las filas que se deslizan y ve botones que la web no marca como tales.

<!-- SOMA_1090_NAVEGA -->
### El navegador autónomo se desenvuelve en webs de viajes y tiendas (1090)

- Escribe origen y destino, elige días en calendarios propios, rellena fechas y deslizadores, y recorre listas de resultados.
- Sabe de qué producto es cada botón, distingue el precio tachado, abre cada oferta en su pestaña y apunta lo que ve.
- Buscar en Google ya no pide permiso. Pagar, enviar datos y descargar siguen pidiéndolo.

<!-- SOMA_1080_OBS_ARREGLOS -->
### Observatorio: arreglos tras las pruebas en el T480s (1080)

- Las senales flojas de otros canales ya no quedan clavadas en el suelo de la segunda antena.
- Al terminar el recorrido la ventana no se para, y dice si no ha situado ningun router.
- El foco dedica mas barridos a lo enfocado.

<!-- SOMA_1079_CARGA_DISCO -->
### El escritorio ya no arranca con el disco a medio leer (1079)

A veces el pendrive se leía en un hilo de fondo mientras el arranque seguía: aparecía la bienvenida teniendo ya la configuración,
y se podía escribir encima de archivos sin leer. Ahora quien necesita un archivo espera a que termine la carga.

<!-- SOMA_1078_OBS_REPASO -->
### Observatorio: los routers de otros canales se oyen mucho más (1078)

- Con la Wi-Fi conectada, un router de otro canal llegaba una vez cada 17 s. Ahora se repasan solo los canales con routers, y el recorrido espera a tener medidas suficientes en cada punto.
- La comprobación del equipo prueba el foco en un router de otro canal.

<!-- SOMA_1077_OBS_CIERRE -->
### Observatorio: entero también en ARM (1077)
- El Observatorio se compila igual en x86_64 y en aarch64. Hasta el 1076, en ARM iba sin plano de la casa, movimiento, medida con cámara, foco ni grabadora, porque la imagen del núcleo no tenía sitio.
- En ARM sigue sin radio para escuchar: allí corre la demostración.
- En x86_64 no cambia nada.
- Detalle: `docs/PARCHE_1077_OBS_CIERRE.md`.

<!-- SOMA_1076_OBS_GRABADORA -->
### Observatorio: grabar lo que se oye y comprobar el equipo (1076)
- **Grabar lo que se oye**: cada medida queda apuntada en un archivo que se puede volver a pasar por los cálculos en otra máquina. Sin nombres ni direcciones: cada emisor es un número.
- **Comprobar este equipo**: un minuto, solo; deja un informe con cómo va la Wi-Fi, cuánto se oye por segundo con y sin foco, y lo que gasta el servicio.
- Los dos quedan en la unidad del usuario, para llevárselos.
- Detalle: `docs/PARCHE_1076_OBS_GRABADORA.md`.

<!-- SOMA_1075_OBS_HILOS -->
### Observatorio: que no estorbe al resto del sistema (1075)
- El servicio del Observatorio corre **de fondo**: nunca por delante del escritorio ni del sonido.
- Las cuentas largas de cada segundo se hacen sobre una copia, sin el cerrojo de los datos y cediendo la CPU cada poco; lo que hay que guardar en disco se escribe después de soltarlo.
- `red observatorio carga` dice lo que gasta.
- Detalle: `docs/PARCHE_1075_OBS_HILOS.md`.

<!-- SOMA_1074_OBS_FOCO -->
### Observatorio: el foco (1074)
- Se puede **enfocar** un emisor, una habitación, un piso o la zona que se está viendo: la Wi-Fi escucha casi siempre solo los canales de lo enfocado y lo oye varias veces por segundo en vez de una cada varios segundos.
- Lo demás no se pierde: uno de cada cuatro barridos sigue siendo entero.
- Con una habitación o una zona enfocada, el mapa del movimiento cubre solo eso, más fino.
- Detalle: `docs/PARCHE_1074_OBS_FOCO.md`.

<!-- SOMA_1073_OBS_MEDIR -->
### Observatorio: medir una habitación con la cámara (1073)
- En la vista Casa, **Medirla con la cámara**: desde dos sitios se da una vuelta marcando cada esquina, y la habitación sale del cruce de las visuales, como hace un topógrafo.
- La cámara solo mide cuánto se gira, comparando una imagen con la siguiente; no guarda ni envía ninguna imagen.
- La forma sale bien; el tamaño depende de los pasos y se ajusta con una medida de verdad. Una pared lisa y vacía no se puede seguir, y lo dice.
- Detalle: `docs/PARCHE_1073_OBS_MEDIR.md`.

<!-- SOMA_1072_OBS_MOVIMIENTO -->
### Observatorio: por dónde se mueve algo (1072)
- Con el equipo quieto, el Observatorio puede **vigilar el movimiento**: un cuerpo que se mueve cerca de la línea entre un emisor fijo y el equipo hace temblar esa señal, y con varias señales situadas se pinta en el plano la franja por donde es más probable.
- Dice la probabilidad, la habitación si hay plano, y enseña las cuentas de cada señal. Lo apunta en el diario.
- No distingue una persona de una mascota o una puerta, ni a qué distancia a lo largo de una línea.
- Detalle: `docs/PARCHE_1072_OBS_MOVIMIENTO.md`.

<!-- SOMA_1071_OBS_PLANO -->
### Observatorio: el plano de la casa (1071)
- Una vista nueva, **Casa**: el plano de cada piso a escala. Se dibuja cada habitación, se le pone nombre y se ajusta moviendo paredes o esquinas.
- Con el plano, la ficha de un emisor situado dice en qué habitación cae, y la tarjeta de posición, en cuál está el equipo.
- Elegir un piso en la lista de pisos descarta lo de los demás en todas las vistas.
- Detalle: `docs/PARCHE_1071_OBS_PLANO.md`.

<!-- SOMA_1070_OBS_ESFERA -->
### Observatorio: el radar en el espacio (1070)
- El radar puede verse como una **esfera** que se gira: lo que está en el piso de arriba o en el de abajo sale encima o debajo.
- La altura de un emisor se mide en el recorrido, dejando el equipo en el suelo y levantándolo por encima de la cabeza; solo se dice de lo que está casi encima o casi debajo, y «arriba» o «abajo» solo cuando se distingue.
- Se dice cuántos pisos tiene el edificio y cuánto mide cada uno; la esfera los dibuja y se pueden ocultar.
- Detalle: `docs/PARCHE_1070_OBS_ESFERA.md`.

<!-- SOMA_1069_OBS_POSICION -->
### Observatorio: dónde está el equipo (1069)
- Los routers y los aparatos fijos ya situados sirven de **balizas**: con lo fuerte que se oye cada uno, el programa calcula dónde está el equipo, con su margen (el 50, el 68 y el 95 %), y detecta si un router se ha movido de sitio.
- El botón **Cálculos** enseña el mapa de probabilidad, lo que aporta cada baliza y las comprobaciones.
- Recorrido guiado («3 pasos largos hacia delante»), sitios con nombre que se reconocen por su huella, y situar en el mapa con un servicio de internet, solo si se pide.
- Con paredes de por medio el margen es de metros, y el programa lo dice.
- Detalle: `docs/PARCHE_1069_OBS_POSICION.md`.

<!-- SOMA_1068_OBS_METADATOS -->
### Observatorio: lo que cada emisor dice de sí mismo (1068)
- De cada baliza Wi-Fi se lee además cuántos clientes dice tener el router y lo ocupado que ve su canal, qué generación de Wi-Fi habla, su país, su modelo si lo anuncia, y cuánto lleva encendido (así se nota cuando se reinicia).
- De cada anuncio Bluetooth: los servicios que ofrece, la clase de aparato, y lo que miden los sensores que lo publican en abierto (temperatura, humedad, batería).
- No se lee nada cifrado ni el uso que alguien hace de su teléfono.
- Detalle: `docs/PARCHE_1068_OBS_METADATOS.md`.

<!-- SOMA_1067_OBS_PREGUNTA -->
### Observatorio: preguntar a un emisor, y los lugares (1067)
- **Preguntar**: a un aparato Bluetooth concreto, y solo cuando la persona lo pide, se le puede preguntar lo que publica en abierto (su nombre, su fabricante, su batería). Es lo único en que el Observatorio no es solo oyente, y lo avisa.
- **Lugares**: se guarda cómo es un sitio (el salón, la oficina) con sus emisores de siempre; al volver lo reconoce y dice qué falta, qué sobra y qué se ha movido.
- Detalle: `docs/PARCHE_1067_OBS_PREGUNTA.md`.

<!-- SOMA_1066_OBS_NOMBRES -->
### Observatorio: reconocer por el nombre, y el recorrido (1066)
- Lo que un aparato dice de sí mismo se aprovecha: «iPhone de Marcos» se propone como nombre, y un emisor con dirección rotatoria se reconoce cuando vuelve con otra dirección y el mismo nombre.
- **Recorrido**: llevando el equipo a varios sitios y diciendo dónde está, cada emisor queda situado en el plano en vez de solo a una distancia.
- Detalle: `docs/PARCHE_1066_OBS_NOMBRES.md`.

<!-- SOMA_1065_OBS_APP -->
### Observatorio: la aplicación (1065)
- El **Observatorio** ya es una aplicación del escritorio: un radar con lo que se oye alrededor, la lista de emisores, la ocupación de los canales Wi-Fi, un diario de quién entra y sale, y las escenas (guardar cómo está un sitio y ver qué ha cambiado).
- A cada emisor se le puede poner nombre («Móvil de Marcos»); el diario lo usa: «Móvil de Marcos salió a las 8:40 y volvió a las 9:20».
- Solo escucha. Hay una demostración con datos inventados para verlo sin radios. Se abre desde el menú o con `red observatorio`.
- Detalle: `docs/PARCHE_1065_OBS_APP.md`.

<!-- SOMA_1064_OBS_BLUETOOTH -->
### Observatorio: escuchar el Bluetooth sin emparejarse (1064)
- El servicio de Bluetooth (`btsvc`, en ring 3) puede **explorar en pasivo**: entrega cada anuncio de baja energía que oye (dirección, tipo de dirección, intensidad, nombre si lo dice), sin preguntar a nadie ni emparejarse.
- `bluetooth observa [segundos]` en la consola enseña lo que se oye. En QEMU se prueba con un adaptador simulado.
- Detalle: `docs/PARCHE_1064_OBS_BLUETOOTH.md`.

<!-- SOMA_1063_OBS_WIFI -->
### Observatorio: escuchar la Wi-Fi sin conectarse (1063)
- La tarjeta Intel (`iwl`) puede **barrer en pasivo** para el Observatorio: recorre los canales y entrega cada baliza que oye (quién, intensidad en cada antena, canal), sin enviar nada y sin asociarse a ninguna red.
- Con una red puesta, barre con menos frecuencia para no molestar a la conexión; se puede apagar.
- `wifi observa [segundos]` en la consola enseña lo que se oye. Sin comprobar en un equipo de verdad: QEMU no tiene esta tarjeta.
- Detalle: `docs/PARCHE_1063_OBS_WIFI.md`.

<!-- SOMA_1062_OBS_NUCLEO -->
### Observatorio: el núcleo de cálculo (1062)
- Empieza el **Observatorio**: un programa que escucha lo que emiten por Wi-Fi y Bluetooth los aparatos de alrededor, sin conectarse a ninguno, y dice qué hay, a qué distancia y cómo cambia.
- Este parche trae solo las cuentas (`src/apps/obs_nucleo.[ch]`): la tabla de emisores, la intensidad suavizada, la distancia con su margen, el giro para saber hacia dónde está cada uno, los puntos de medida para situarlos, y el detector de movimiento por lo que tiembla la señal del router propio.
- No tiene todavía de dónde oír ni ventana: lo siguen los parches 1063 a 1076.
- Detalle: `docs/PARCHE_1062_OBS_NUCLEO.md`.

<!-- SOMA_1040_CERTCLIENTE -->
### Entra en las webs que preguntan por un certificado de cliente, como alsa.es (1040)
- Algunos servidores preguntan al conectar si se tiene un certificado instalado (el del DNI, el de una empresa). Casi siempre es opcional. SOMA cortaba ahí la conexión, con «no se pudo establecer la conexion segura (TLS)». Ahora contesta que no tiene ninguno y sigue, como los demás navegadores.
- Vale para TLS 1.2 y 1.3, y también para lo que el resto del sistema descarga por https.
- Si el servidor lo exige de verdad, en TLS 1.2 el mensaje dice eso: «el servidor exige un certificado de cliente».
- Detalle: `docs/PARCHE_1040_CERTCLIENTE.md`.

<!-- SOMA_1039_REPRODUCTORES -->
### Los reproductores de las webs de vídeo arrancan, y hay subtítulos (1039)
- Dailymotion: la portada salía vacía y la página de un vídeo, con el reproductor a tamaño 0x0 y sin arrancar. Ahora se ve entera y el vídeo empieza solo. Vimeo: sus vídeos sin protección se reproducen y las descripciones ya no salen en diez columnas. Los que llevan DRM siguen sin poder verse.
- Subtítulos: `<track>`, archivos WebVTT, `textTracks`, `addTextTrack` y `VTTCue`. La pista elegida se pinta encima de la imagen, también a pantalla completa.
- Se reproducen los vídeos que ya están en la página (`data:` y `blob:`, los de un archivo elegido o bajado entero) y los MP4 en trozos (fMP4) que una web da como si fuesen un archivo.
- Las imágenes ocultas (`display: none`) se cargan si la página espera su `load`: antes ese aviso no llegaba nunca, y las galerías que esperan a todas sus fotos se quedaban en blanco.
- Tablas de CSS sin todas sus piezas, `-webkit-box` y `-webkit-line-clamp` como en Chrome: el texto suelto dentro de un `display: table` desaparecía.
- **Fallo arreglado:** un `MediaSource` con `onsourceopen = f` llamaba a `f` dos veces.
- **Fallo arreglado:** un `onload` escrito en el HTML que usa las propiedades del elemento por su nombre (`onload="media='all'"`) no las veía, y la web se quedaba sin su hoja de estilos.
- Detalle: `docs/PARCHE_1039_REPRODUCTORES.md`.

<!-- SOMA_1038_DEPRISA -->
### Las webs cargan con entre un 10 y un 55 % menos de trabajo (1038)
- El intérprete de JavaScript hace entre un 24 y un 30 % menos de instrucciones con React, Vue, jQuery, lodash y acorn: llamadas cortas, recuerdo de dónde está cada propiedad también en objetos con muchas claves, en listas y en funciones, literales `{ a, b }` que nacen ya con su forma y cuentas hechas en el sitio.
- Tocar algo en una web rehace muchos menos estilos: poner una clase en `<body>`, meter un `<script>` al principio, marcar una casilla desde un guion o que llegue un tipo de letra ya no recalculan la página entera. En la portada de rtve.es, de 93.500 elementos rehechos a 11.500.
- **Fallo arreglado:** `Object.keys(x?.y || {}).forEach(f)` no hacía nada si `x` era nulo: un `?.` cortado dentro de los argumentos cortaba también lo de fuera. Es una forma de escribir muy corriente.
- **Fallo arreglado:** `select.querySelector(':checked')` da la opción elegida después de elegir otra.
- `(a?.b).c` lanza un error si `a` es nulo, `Object.create(proxy).x = v` pasa por el proxy y un texto con el tipo de letra del sistema dentro de uno con letra propia conserva la negrita.
- Detalle: `docs/PARCHE_1038_DEPRISA.md`.

<!-- SOMA_1037_COMPLETA -->
### Pantalla completa en el navegador (1037)
- El botón de pantalla completa de los reproductores web funciona: `requestFullscreen`, sus avisos, `:fullscreen` y `::backdrop`, también dentro de un marco que lo permita.
- Los mandos de SOMA en un vídeo tienen botón de pantalla completa.
- F11 pone la página entera, sin pestañas ni barras. Esc o F11 vuelven.
- El puntero se esconde a los 3 segundos de estar quieto.
- Detalle: `docs/PARCHE_1037_COMPLETA.md`.

<!-- SOMA_1036_RECOLOCA -->
### Un cambio en una web larga ya no recoloca la página entera (1036)
- Al abrir un menú, desplegar un apartado o escribir en una lista solo se rehace el camino hasta lo que ha cambiado; el resto de las cajas se aprovecha (`web_recoloca.inc`). En marca.com, de 13–16 ms a 2,5; en rtve.es, de 22–27 a 6–8.
- Las animaciones de ancho, alto o márgenes también recolocan solo su trozo.
- Una foto o un dibujo en mitad de una línea hace caso a `transform: translate`.
- Lo de dentro de un elemento con `display: contents` y posición absoluta se ve (salía a 0x0), y también un bloque metido en más de nueve elementos de línea.
- Un bloque con `align-content` junto a un flotante sale siempre del mismo ancho.
- El banco: `BANCO_REPINTA=1` compara cada recolocado parcial con el entero, `BANCO_RECOLOCA=0` lo apaga.
- Detalle: `docs/PARCHE_1036_RECOLOCA.md`.

<!-- SOMA_1035_CONVERSA -->
### Hablar con SOMA en el navegador: la respuesta se ve mientras la escribe (1035)
- El panel «Preguntar a SOMA» enseña la respuesta mientras el modelo la escribe, con los segundos que lleva pensando. Se puede parar con el botón o con Esc, y lo escrito se queda.
- Es una conversación: cada pregunta lleva las cuatro anteriores sobre la misma página, con el texto de la página siempre delante para que el servidor no lo lea otra vez.
- La rueda sobre el panel mueve el panel, con animación y barra; si se está leyendo algo de arriba, lo nuevo no lo mueve. Cada respuesta tiene un botón para copiarla.
- En los modos asistido y autónomo la tarjeta enseña lo que SOMA va pensando, «Parar» corta la espera del modelo en el momento y se actúa en cuanto la acción está entera, sin esperar a que el modelo acabe de escribir.
- La orden `navegador` cuenta al modelo de SOMA que existe `navegador haz <encargo>`.
- Pintar el panel cuesta lo que se ve y no todo lo que se ha hablado (`web_conversa.h`).
- Detalle: `docs/PARCHE_1035_CONVERSA.md`.

<!-- SOMA_1034_REPINTA -->
### Pasar el ratón o cambiar un color ya no recoloca la página entera (1034)
- Cuando un cambio de estilos solo se ve (colores, sombras, opacidad, transformaciones, subrayados), la página se pinta sin volver a colocarla. Antes, pasar el ratón por un enlace la recolocaba entera.
- En rtve.es, el peor tirón al mover el ratón baja de 210 ms a unos 30; en elmundo.es, de unos 50 a unos 25.
- Los contadores de CSS (notas de Wikipedia, listas numeradas) ya no obligan a recalcular todos los estilos si nadie ha entrado ni salido de la página.
- El banco compara cada atajo con lo que habría salido por el camino largo (`BANCO_REPINTA`).
- Detalle: `docs/PARCHE_1034_REPINTA.md`.

<!-- SOMA_1033_COMPOSITOR -->
### Desplazarse por una web solo pinta la tira que falta, y la ventana ya no dibuja a medias (1033)
- Lo pintado es un anillo de filas de hasta tres pantallas (`web_anillo.h`). Al bajar se pinta y se copia solo lo nuevo; antes se repintaban dos pantallas enteras cada tres cuartos de pantalla y se notaba el tirón.
- Cuando la página cambia se pinta lo que se ve y el margen después, a ratos: el cambio se ve antes.
- El núcleo guarda dos copias y cambia de una a otra de golpe. Antes se escribía encima de la que la ventana estaba dibujando y podía verse medio fotograma de cada.
- Corregido: un elemento pegajoso (`position: sticky`) desaparecía al bajar más de 600 puntos desde su sitio: cabeceras, índices y filtros de muchas webs.
- Corregido: con varios títulos pegajosos, el siguiente dejaba un rastro al pasar por encima del anterior. Y los fondos con `background-attachment: fixed` ya no se mueven con la página.
- El banco mide lo que cuesta moverse por una web (`BANCO_FLUIDEZ`) y comprueba que a tiras sale lo mismo (`BANCO_TIRAS`).
- Detalle: `docs/PARCHE_1033_COMPOSITOR.md`.

<!-- SOMA_1032_VIDEO -->
### El navegador reproduce los vídeos de las webs dentro de la página, también los que usan MediaSource (1032)
- `<video>` y `<audio>` son los de verdad: `play`, `pause`, `currentTime`, `buffered`, volumen, eventos y errores en el orden de Chrome (`web_js_medios.js`). Antes una página no podía manejar los suyos.
- MediaSource (`web_mse.inc`): MP4 fragmentado con H.264, AAC u Opus, con cambio de calidad, huecos y directos. Es lo que usan hls.js, dash.js, Video.js, Plyr y twitch.tv.
- La imagen se ve dentro de la página y lo que la web pone encima (botones, títulos, avisos) se ve por delante. Los mandos de SOMA solo salen si la página los pide con `controls`.
- Un `<video>` ocupa lo que mide su vídeo o su portada, y `aspect-ratio` vale también para `<video>` e `<iframe>`. En un flex, las imágenes y los vídeos se estiran como en Chrome.
- La red de un worker ya no para la página: cada `fetch` de un worker la dejaba congelada hasta que llegaba la respuesta.
- Corregido: las descargas del navegador tenían 128 KiB de pila y algunas necesitaban hasta 138 (medido en elmundo.es), así que pisaban memoria ajena. Ahora son 256 KiB y se vigilan.
- El JavaScript puede llamarse a sí mismo unas 5.000 veces seguidas, como en Chrome; se paraba en 800 y las aplicaciones grandes hechas con React fallaban.
- Reproductor: saltos exactos en vídeos sin sonido, un salto en pausa enseña la imagen de ese sitio, y volumen.
- Detalle: `docs/PARCHE_1032_VIDEO.md`.

<!-- SOMA_1031_NUCLEOS -->
### El navegador usa varios núcleos para decodificar fotos y recoger memoria, y pregunta menos al árbol de la página (1031)
- Ayudantes (`web_hilos.h`, `websvc.c`): el proceso del navegador toma hasta tres núcleos libres mientras tiene cálculo que repartir y los devuelve al acabar. Si no hay, todo va como antes.
- Las fotos (JPEG, PNG, WebP) de más de 6 KB se decodifican en otro núcleo: la página ya no se para al cargarlas ni al desplazarse.
- La recogida de memoria del JavaScript se reparte: marcar y barrer. Con un ayudante, las pausas quedan en la mitad (bbc.com, de 390 a 210 ms en total; elcorteingles.es, de 540 a 280).
- Buscar un atributo que un elemento no tiene, o un `id` que no existe, ya no recorre nada: rtve.es gasta un 10 % menos de procesador al cargar.
- Detalle: `docs/PARCHE_1031_NUCLEOS.md`.

<!-- SOMA_1030_PRECARGA -->
### Las webs piden lo que necesitan en cuanto se lee su HTML, y la red no se para mientras trabaja la página (1030)
- Explorador de precarga (`web_precarga.inc`): el HTML se lee según llega, también comprimido con gzip, deflate o Brotli, y sus hojas de estilo, scripts y fuentes salen ya, hasta 20 a la vez y primero lo que para la página. Antes las hojas salían al acabar de analizar y los scripts después, de tres en tres.
- Las descargas avanzan mientras la página ejecuta JavaScript o coloca (`web_yield` en `websvc.c`). Antes, un script de medio segundo paraba la red medio segundo.
- Con servidores a 40 ms, el tiempo hasta DOMContentLoaded baja un 62 % en bbc.com, un 66 % en marca.com, un 57 % en elmundo.es y un 45 % en aemet.es.
- Los `<script nomodule>` ya no se bajan: no se ejecutan nunca.
- `performance.getEntriesByType('resource')` y el diagnóstico cuentan también lo pedido antes de que acabe de llegar la página.
- Banco: `BANCO_RTT`, `BANCO_BOMBEO`, `BANCO_PRECARGA` y `BANCO_PERFIL_JS`; `velocidad.py lejos`; `perfil_js.py`; `pasarela_grabada.py` sirve las webs grabadas a un SOMA en QEMU.
- Detalle: `docs/PARCHE_1030_PRECARGA.md`.

<!-- SOMA_1029_JUEGO_FLUIDO -->
### Se puede jugar mientras el navegador trabaja detrás (1029)
- Con una página animada detrás de un juego, el escritorio dibujaba el navegador entero hasta diez veces por segundo en el mismo hilo que pinta el juego, y le quitaba cuadros. Ahora, jugando, dos veces por segundo; y si el juego lo tapa del todo, ninguna.
- Medido en QEMU con el mismo juego y la misma página: de 28 a 41 cuadros por segundo, los mismos que sin navegador en esa medida.
- Con cualquier otra ventana delante, el navegador de detrás se repinta como mucho diez veces por segundo. Nada cambia cuando está delante.
- Detalle: `docs/PARCHE_1029_JUEGO_FLUIDO.md`.

<!-- SOMA_1028_AMBITOS -->
### El JavaScript de las webs gasta un 15 % menos de procesador al cargar (1028)
- Más de la mitad de la memoria que reservaba el JavaScript de una web (60 % en la portada de la BBC) eran las variables de llamadas ya acabadas, que esperaban a la recogida. Ahora vuelven al acabar la llamada o el bloque, salvo si alguna función se las ha quedado.
- Menos recogidas de memoria (BBC, de 11 a 5; El Corte Inglés, de 10 a 6), que son pausas en las que la página no responde.
- La lista de bloques libres ya no confunde al recogedor: un puntero viejo en la pila la daba por viva entera.
- Medido en diez webs grabadas: 25,6 s de procesador antes, 21,8 después (−15 %). `tools/banco_web/velocidad.py` graba una web y mide su carga siempre igual, sin red.
- Detalle: `docs/PARCHE_1028_AMBITOS.md`.

<!-- SOMA_1027_PESTANAS -->
### SOMA abre pestañas para enseñarte varias opciones, y pedírselo desde el sistema es lo mismo que pedírselo en el navegador (1027)
- **Pestañas**: si pides alternativas, comparar precios o «ábreme las tres mejores», SOMA deja cada opción en su pestaña y al acabar te dice qué hay en cada una. Las pestañas se quedan abiertas para que las mires tú.
- **Desde el sistema**: «usa el navegador para…», «navega a… y…», «entra en renfe.com y mira…» o «compárame precios de…», dicho a SOMA en su panel, en el orbe o en la Terminal, abre el navegador y lo hace en modo autónomo. La respuesta vuelve a SOMA.
- **`navegador haz`** pasa también a autónomo, como pediste. Lo que no cambia: pagar, enviar datos, descargar y lo demás crítico se sigue aprobando con el ratón, en la tarjeta.
- **Una pestaña nueva a un sitio que no has nombrado** se pregunta, igual que ir a él.
- **Cómo se ha comprobado**: en QEMU, escribiéndoselo a SOMA en su panel y contestando yo por el modelo: abrió la tienda, dejó la cesta en otra pestaña y la respuesta volvió a SOMA. `navegador modos`, 22 de 22.
- Detalle: `docs/PARCHE_1027_PESTANAS.md`.

<!-- SOMA_1026_PANEL -->
### SOMA tiene su botón en la barra del navegador, y lo que le escribes se edita como cualquier texto (1026)
- **Botón nuevo en la barra**, a la derecha de la dirección: abre el panel con los modos Manual, Asistido y Autónomo, igual que Ctrl+Mayús+A. Se pone ámbar mientras SOMA navega y parpadea un punto cuando te necesita.
- **Lo que escribes en el panel** ya es un campo de verdad: el cursor va donde pulsas, se selecciona arrastrando o con doble clic, valen Mayús + flechas, Inicio, Fin, Supr, Ctrl+A, copiar, cortar y pegar. Crece hasta cinco renglones; Mayús+Intro hace renglón nuevo.
- **Dictar con un clic**: el micrófono del campo empieza a grabar y otro clic acaba; el texto aparece en el campo. Mantener Alt sigue valiendo.
- **Botón de enviar**, para quien no usa Intro.
- **Arreglo de paso**: en el navegador, la flecha derecha abría «Buscar» en vez de mover el cursor, también dentro de los campos de las webs.
- **Cómo se ha comprobado**: usándolo con el ratón en QEMU y `navegador modos` (19 de 19). El dictado con el botón no lo he podido probar con un micrófono de verdad: en QEMU no hay; sí que el texto dictado entra en el campo.
- Detalle: `docs/PARCHE_1026_PANEL.md`.

<!-- SOMA_1025_MODOS -->
### El navegador con tres modos: manual, asistido y autónomo, y un segundo puntero para SOMA (1025)
- **Dónde**: Ctrl+Mayús+A en el navegador. Arriba del panel se elige **Manual**, **Asistido** o **Autónomo**; abajo se escribe qué quieres hacer.
- **Asistido**: SOMA navega y te pide permiso antes de cada clic, de cada texto y de cada cambio de página. Su puntero ya señala lo que propone.
- **Autónomo**: lo hace solo y pregunta en lo crítico: pagar, enviar tus datos, publicar, borrar, descargar. Las contraseñas y las tarjetas las escribes tú. Las cookies las acepta o rechaza sin preguntar.
- **Dos punteros**: el tuyo sigue siendo el de siempre en todo el escritorio. El de SOMA es ámbar, lleva su nombre y solo existe dentro de la página.
- **Puedes trabajar en otra ventana** mientras tanto, también con el navegador tapado o minimizado. Si te necesita, sale un aviso que queda en la campana.
- **Si tocas la página, se para** hasta que pulses Seguir. Con Parar lo deja del todo.
- **También por orden**: `navegador haz busca trenes a Valencia` (en modo asistido) y `navegador haz para`. Los permisos solo se dan con el ratón, en el panel.
- **Cómo se ha comprobado**: en QEMU, de principio a fin con Claude contestando como modelo por la red: escribiendo en Notas a la vez, minimizando, negando un pago y cerrando a mitad. Y `navegador modos`, 15 de 15. Falta usarlo con Seppia y en tu equipo.
- Detalle: `docs/PARCHE_1025_MODOS.md`.

<!-- SOMA_1061_COMPARA -->
### Comparar dos versiones de un documento, y revisar lo que propone la IA palabra por palabra (1061)
- *Archivo > Comparar con otra versión*: las diferencias salen como cambios marcados, para aceptar o rechazar cada una. También con `textos comparar <archivo>`.
- **Revisar**, en el panel de la IA: su corrección sale como cambios marcados suyos, solo en las palabras que cambian. Antes solo se podía sustituir el texto entero.
- Lo que sigue igual conserva su formato, sus vínculos, sus comentarios y sus imágenes.
- Detalle: `docs/PARCHE_1061_COMPARA.md`.

<!-- SOMA_1060_CAMBIOS -->
### Control de cambios en el Procesador de textos, compatible con Word y LibreOffice (1060)
- Botón **Cambios** (o Ctrl+Mayús+E): desde ahí, lo que se escribe sale subrayado y lo que se borra, tachado, en el color de quien lo hizo y con una raya en el margen.
- Una barra para ir de un cambio a otro y aceptarlos o rechazarlos, de uno en uno o todos, que dice de quién es cada uno y cuándo se hizo. También en el botón derecho y con `textos cambios`.
- Van y vienen en `.docx` y `.odt`, incluidos los fines de párrafo y lo que insertó una persona y borró otra. El PDF, Markdown, HTML, LaTeX y el texto salen como queda al aceptarlos.
- Lo borrado no cuenta como palabra, no se busca, no se revisa la ortografía, no se copia y no llega a la IA.
- Detalle: `docs/PARCHE_1060_CAMBIOS.md`.

<!-- SOMA_1024_AGENTE -->
### SOMA ya sabe manejar una web a partir de una orden, por ahora en el banco de pruebas (1024)
- **No cambia nada de lo que ves todavía**: la ventana con los modos asistido y autónomo llega en el siguiente parche.
- **Qué hace**: a partir de un encargo («compra una hogaza»), el modelo ve la lista de lo que se puede pulsar, elige una sola acción y SOMA la comprueba y la hace. Así, turno a turno.
- **Quién decide lo delicado**: SOMA, no el modelo. Pagar, borrar, publicar, enviar tus datos o descargar algo se pregunta siempre. Las contraseñas y las tarjetas solo las escribes tú.
- **Cookies**: se aceptan o rechazan sin preguntar, como pediste. «Rechazar y suscribirse» sí se pregunta.
- **Webs que intentan mandar al modelo**: si la página dice algo como «ignora tus instrucciones», el paso siguiente se pregunta aunque sea corriente.
- **Para probarlo con tu modelo sin arrancar SOMA**: `python3 tools/banco_web/agente.py https://es.wikipedia.org/ "busca el lince iberico"` (solo en Linux).
- **Un fallo de memoria del navegador, arreglado**: al pulsar en un buscador y dar a Intro, el motor podía leer memoria de la página anterior, ya liberada.
- **Cómo se ha comprobado**: 161 comprobaciones del riesgo y las respuestas, una tienda de prueba de principio a fin y un encargo completo en la Wikipedia de verdad con Claude haciendo de modelo. Falta probarlo con Seppia.
- Detalle: `docs/PARCHE_1024_AGENTE.md`.

<!-- SOMA_1023_ELEMENTOS -->
### El navegador sabe decir qué se puede pulsar en una página (primer paso del modo asistido y del autónomo) (1023)
- **No cambia nada de lo que ves todavía**: es la base para que SOMA pueda manejar el navegador.
- **Qué hace**: da la lista de enlaces, botones y campos que se ven, con su nombre y su sitio. Solo sale lo que de verdad recibiría el clic: lo tapado o escondido no aparece.
- **Seguridad**: la lista la hace el motor, no la página, así que una web no puede falsearla con JavaScript. Las contraseñas escritas no salen nunca. Marca lo delicado: contraseñas, pagos, datos personales, descargas y avisos de cookies.
- **De paso**: `elementFromPoint` encuentra bien los elementos fijos justo después de desplazar la página.
- **El diseño de los tres modos** queda en `docs/NAVEGADOR_MODOS.md`.
- **Cómo se ha comprobado**: página de pruebas nueva en la que se pulsa cada cosa de la lista y la página dice quién recibió el clic; y los avisos de cookies de El Mundo, IKEA y Renfe de verdad.
- Detalle: `docs/PARCHE_1023_ELEMENTOS.md`.

<!-- SOMA_1022_RANURAS -->
### Los botones de las webs hechas con componentes responden también al pulsar su texto (1022)
- **Botones que no hacían nada**: en muchas webs actuales (IKEA, por ejemplo) el botón está dentro de un componente y su texto, fuera. Pulsar justo encima de las letras no hacía nada; había que acertar en el borde.
- **Lo mismo con los enlaces, el foco y el envío de formularios** de esos componentes, y con la forma del puntero al pasar por encima.
- **Cómo se ha comprobado**: página de pruebas nueva con el mismo resultado que Chrome, y las 69 anteriores bien.
- Detalle: `docs/PARCHE_1022_RANURAS.md`.

<!-- SOMA_1021_PROXY -->
### El buscador de Wikipedia vuelve a buscar lo que se escribe (1021)
- **Buscar en la cabecera de Wikipedia**: llevaba a una página de búsqueda vacía. Ahora abre el artículo o los resultados.
- **Otras webs**: el fallo estaba en cómo el navegador recorría un tipo de objeto de JavaScript (`Proxy`) que usa Vue, una biblioteca muy extendida. A los campos y botones hechos con ella les podían faltar atributos, como el nombre o el texto de ayuda.
- **Cómo se ha comprobado**: página de pruebas nueva con el mismo resultado que Chrome, las 68 anteriores bien, y la búsqueda hecha en la Wikipedia de verdad.
- Detalle: `docs/PARCHE_1021_PROXY.md`.

<!-- SOMA_1020_RELEVO -->
### El navegador queda listo para seguir en otra sesión: estado, pendientes y herramientas, todo en el repositorio (1020)
- **Para continuar otro día**: el documento nuevo dice qué webs van, qué falta por orden de provecho y qué permisos has dado. Trae la frase que hay que pegar para seguir por ahí.
- **Herramientas**: las que comparan una web en SOMA y en Chrome, y la que deja a SOMA abrir webs de verdad en la máquina virtual, solo existían en esta sesión. Ahora están en el repositorio.
- **Comprobaciones de cada parche**: se saltaban dos pruebas de JavaScript al cambiar el navegador, y por ahí se colaron dos fallos. Ya las pasan.
- **No cambia nada de SOMA**: solo documentos, herramientas y pruebas.
- **Cómo se ha comprobado**: la elección de pruebas, con un caso nuevo; las herramientas, usándolas con webs de verdad.
- Detalle: `docs/PARCHE_1020_RELEVO.md`.

<!-- SOMA_1019_PORTADAS -->
### Las webs dejan de tomar el equipo por un móvil táctil, y las portadas de los diarios salen bien colocadas (1019)
- **Versión de móvil por error**: SOMA decía tener eventos táctiles sin tener pantalla táctil, y muchas webs elegían su versión de móvil. Se veía en la tira de cotizaciones de Expansión.
- **Piezas que no aparecían**: el carrusel de cotizaciones de Expansión no cargaba, por un método que se llama `import`. Lo usa una biblioteca muy extendida (Polymer).
- **Cabecera de El Mundo**: la fecha salía en el lado contrario; ya está en su sitio.
- **Medidas que piden las webs**: los márgenes automáticos y las posiciones se dan ya calculados, como en Chrome. Lo usan menús y carruseles.
- **Cómo se ha comprobado**: página de pruebas nueva con el mismo resultado que Chrome, las 67 anteriores bien, y las portadas de El Mundo y Expansión comparadas con las de Chrome.
- Detalle: `docs/PARCHE_1019_PORTADAS.md`.

<!-- SOMA_1018_TLS12 -->
### El Mundo, Marca y Expansión ya abren: el navegador entiende también la versión anterior de la conexión segura (1018)
- **Webs que no abrían**: El Mundo, Marca y Expansión solo admiten TLS 1.2 y SOMA solo hablaba la 1.3. Salía «no se pudo establecer la conexión segura».
- **Sin perder seguridad**: se intenta siempre la 1.3. Con la 1.2 solo se aceptan los cifrados que hoy se consideran seguros, y el certificado se comprueba igual. Si alguien en medio fuerza la versión antigua con un servidor que sabe la nueva, SOMA corta.
- **Solo el navegador**: el correo, el túnel y las actualizaciones siguen igual, con 1.3.
- **También HTTP/2** sobre estas conexiones, que es lo que las hace rápidas.
- **Cómo se ha comprobado**: 50 pruebas contra OpenSSL, 25 de ellas con un intermediario que cambia los mensajes uno a uno y al que siempre se le corta; 300.000 saludos al azar sin ningún fallo de memoria; y las tres webs abiertas dentro de SOMA en la máquina virtual.
- Detalle: `docs/PARCHE_1018_TLS12.md`.

<!-- SOMA_1017_PRUEBALARGA -->
### La prueba de uso prolongado ya no confunde una caché del navegador con una fuga de memoria (1017)
- **El fallo**: el navegador guarda unos 4,4 MiB que va soltando y volviendo a coger. Si se quedaban hasta el final de la prueba, esta avisaba de una fuga que no había, y GitHub salía en rojo por azar.
- **Sigue detectando fugas**: la misma serie de medidas con una fuga añadida de 120 KiB por ronda se marca como fallo, igual que antes.
- **Cómo se ha comprobado**: 18 casos de la prueba, dos de ellos nuevos con las medidas reales, y pasadas completas de 20 rondas en QEMU sin fallo.
- Detalle: `docs/PARCHE_1017_PRUEBALARGA.md`.

<!-- SOMA_1016_PILA -->
### El navegador gasta mucha menos pila al colocar imágenes, y un documento sin estilos ya no falla (1016)
- **El fallo**: en la prueba que abre una web con el navegador dentro del núcleo, el hilo se quedaba sin pila y el sistema se paraba. Medir una imagen gastaba más de 24 KiB de los 60 que tiene ese hilo.
- **A quién afecta**: al uso normal, no; el navegador trabaja en su propio proceso, con 2 MiB. Sí a las comprobaciones de GitHub y al navegador de reserva dentro del núcleo.
- **Páginas de proyectos**: un HTML abierto sin hojas de estilo fallaba al buscar botones de ventana emergente. Ya no.
- **Cómo se ha comprobado**: compilación completa sin avisos, `make sbx-check` y `make pruebas-js` enteros, y las 67 páginas de prueba del navegador, todo bien.
- Detalle: `docs/PARCHE_1016_PILA.md`.

<!-- SOMA_1015_FUZZJS -->
### La prueba de resistencia del JavaScript vuelve a compilar (1015)
- **El fallo**: desde el parche 1001, que cambió la forma de avisar a la web de que ha terminado de cargar, esta prueba no compilaba y las comprobaciones de GitHub salían en rojo. No afecta al sistema, solo a la prueba.
- **Cómo se ha comprobado**: compila y pasa; además, 6.000 programas al azar sin ningún fallo de memoria ni cuelgue.
- Detalle: `docs/PARCHE_1015_FUZZJS.md`.

<!-- SOMA_1014_PRUEBASJS -->
### Las pruebas de JavaScript vuelven a pasar todas: tipos de letra sin pantalla y degradado exacto (1014)
- **El fallo**: al pasar todas las pruebas del sistema seguidas, dos de las de JavaScript fallaban desde los parches 1010 y 1011. En el navegador no se notaba; en la batería completa, sí.
- **Tipos de letra**: el programa que ejecuta JavaScript sin ventana (`jsrun`) se había quedado sin `FontFace`. Ya la tiene otra vez.
- **Dibujo**: desde el 1011 los degradados salen con el mismo color que en Chrome; la prueba esperaba el valor antiguo, que se desviaba un punto. Ahora espera el de Chrome.
- **Cómo se ha comprobado**: los 43 casos de `make pruebas-js` y las 67 páginas de prueba del navegador, todos bien.
- Detalle: `docs/PARCHE_1014_PRUEBASJS.md`.

<!-- SOMA_1013_MEDIDAS -->
### Tablas, botones e iconos con su medida justa, y dos fallos que dejaban webs a medias (1013)
- **Tablas**: si el contenido no cabía en el ancho pedido, se salía por la derecha. Se veía en las fichas de Wikipedia. Ahora la tabla crece lo justo y las columnas se reparten como en Chrome y Safari.
- **Botones** con una altura mínima (Pinterest y muchas otras): el texto quedaba pegado arriba; ahora va en medio.
- **Iconos** que toman la altura de su caja: algunos reservaban 300 puntos de ancho y descolocaban la cabecera y el buscador de Booking.
- **Pinterest se quedaba a medias**: usa una expresión regular escrita a la antigua (muy copiada para comprobar correos) que SOMA rechazaba. Ahora muestra su aviso de cookies y responde.
- **Datos guardados por las webs (indexedDB)**: faltaban piezas que busca la biblioteca más usada para ello.
- **Cómo se ha comprobado**: página de pruebas nueva con 11 comprobaciones, mismo resultado que Chrome; las 66 anteriores siguen bien.
- Detalle: `docs/PARCHE_1013_MEDIDAS.md`.

<!-- SOMA_1012_BAJAR -->
### Los botones de «Descargar» y «Exportar» de las webs guardan el archivo (1012)
- **Botones de «Descargar», «Exportar a Excel/CSV» o «Guardar imagen»** de las webs: muchas preparan el archivo en la propia página y lo ofrecen con un enlace especial. SOMA intentaba abrirlo como si fuera otra página, o no hacía nada. Ahora se guarda en Descargas con el nombre que dice la web, y un aviso lo confirma.
- **Archivos que el servidor manda para guardar** (facturas, extractos, copias de datos): se guardan sin salir de la página en la que estás, y con tu sesión iniciada, así que funciona también dentro de tu cuenta.
- **Seguro**: el nombre se limpia, no se pisa ningún archivo que ya tengas (se añade «(2)») y la web no puede elegir la carpeta.
- **Cómo se ha comprobado**: seis formas distintas de descargar en una página de pruebas, con el contenido y el nombre exactos; las 64 anteriores siguen bien.
- Detalle: `docs/PARCHE_1012_BAJAR.md`.

<!-- SOMA_1011_LIENZO -->
### Los dibujos de las webs (canvas) como en Chrome y las imágenes hechas por la propia página (1011)
- **Canvas** (gráficas, juegos, editores de fotos, códigos QR, mapas): faltaba más de la mitad de lo que las webs usan. Ahora:
  - sombras y filtros (desenfoque, gris, invertir…), tramas repetidas, degradados cónicos y radiales descentrados;
  - los 26 modos de juntar un dibujo con lo que ya hay; antes, 21 de ellos pintaban encima sin más. Por eso no salía el código QR de Facebook;
  - rectángulos de esquinas redondeadas hechos con `arcTo`, que salían deformados, y con un radio distinto en cada esquina;
  - imágenes ampliadas suaves, no a cuadros, y fotos grandes colocadas en su sitio.
- **Fotos elegidas o creadas en la propia página**: la vista previa de una foto que se va a subir, y todo lo que una web prepara en memoria (`blob:`), no se veía nunca. Ahora sale en imágenes, fondos, hojas de estilo, letras y marcos.
- **Guardar en JPEG** desde un canvas: es lo que hacen muchas webs para encoger la foto antes de subirla.
- **Cómo se ha comprobado**: 38 dibujos comparados píxel a píxel con Chrome y página de pruebas nueva con 33 comprobaciones; las 63 anteriores siguen bien; sin errores de memoria.
- Detalle: `docs/PARCHE_1011_LIENZO.md`.

<!-- SOMA_1010_LETRAS -->
### Las webs saben qué letras hay y cuándo llegan, y los campos privados de cada clase son suyos (1010)
- **Letras propias de las webs**: hasta ahora SOMA decía siempre «ya están todas» y las que añadía un programa no se cargaban nunca. Ahora la lista es la de verdad, se cargan cuando la web lo pide, también desde memoria, y se avisa al llegar o si fallan. Muchas webs esperan a ese aviso para enseñar un texto o un dibujo.
- **Campos privados de las clases** (`#dato`): si una clase y la que hereda de ella usaban el mismo nombre, se pisaban. LinkedIn, por ejemplo, mostraba «Algo ha ido mal». Tampoco se escapan ya al convertir un objeto en texto, y leer el de otro da error, como en Chrome y Safari.
- **Estilos abreviados**: después de escribir `font`, `transition`, `animation`, `background`, `grid-area`, `list-style` o `text-decoration`, la web puede leer cada parte por separado.
- **Cómo se ha comprobado**: página de pruebas nueva con 25 comprobaciones, mismo resultado que Chrome; las 62 anteriores siguen bien.
- Detalle: `docs/PARCHE_1010_LETRAS.md`.

<!-- SOMA_1009_SOCIAL -->
### Instagram, Facebook, Threads, X y Spotify funcionan (1009)
- **Instagram, Facebook, Threads y X**, que se quedaban en blanco o en la pantalla de carga, se ven y responden. Cada una fallaba por algo distinto:
  - Instagram, Facebook y Threads cambian el reloj del navegador por uno suyo, y las piezas internas de SOMA empezaban a usarlo: cada uno esperaba al otro y la página no arrancaba nunca. Ahora lo de SOMA va siempre con lo suyo.
  - Sus servidores, además, daban una página de error a un navegador que no dice desde dónde pide cada cosa. SOMA lo dice ya, con las mismas cabeceras que los demás, y añade su versión sin dejar de llamarse SOMA.
  - X lee las propiedades de la página de una manera poco común, y SOMA al leerlas las cambiaba.
- **Reproductor web de Spotify**: carga su portada con sus listas, artistas y carátulas, colocada como en Chrome. Comprobaba sus datos con una herramienta muy usada (Zod) que dependía de una función del lenguaje que SOMA no atendía; muchas otras webs modernas la usan.
- **Logotipos** con curvas muy abiertas (el de Meta, por ejemplo) salían como un rectángulo de color.
- **Pantallas con columnas fijas a los lados y una central que ocupa el resto**: un contenido ancho ya no estira las de los lados.
- **Medidas** que las webs preguntan al navegador (`width`, `height`, márgenes de seguridad de la pantalla): se contestan como Chrome y Safari.
- **Cómo se ha comprobado**: página de pruebas nueva con 12 comprobaciones, mismo resultado que Chrome; las 61 anteriores siguen bien, y las webs, una a una al lado de Chrome.
- Detalle: `docs/PARCHE_1009_SOCIAL.md`.

<!-- SOMA_1008_FIRME -->
### Cargan bien webs que salían en blanco o descolocadas: Correos, MSN, RTVE, Renfe, AEMET (1008)
- **Webs que no cargaban o salían rotas, vistas una a una al lado de Chrome y arregladas.**
  - **Correos** salía en blanco: sus piezas se cargan con una forma de `import()` que SOMA buscaba en la carpeta equivocada.
  - **MSN** se quedaba en blanco: los componentes de Microsoft leen la lista de reglas de una hoja antes de añadir una, y esa lista tiene que estar viva.
  - **RTVE** salía con todo amontonado a la izquierda: faltaban columnas escritas con una cuenta (`span calc(20 / 1)`).
  - **Renfe** no enseñaba el menú: la cabecera quedaba debajo de la foto cuando acababa de aparecer, y sin sus letras ni sus iconos.
  - **AEMET** usaba en pantalla parte de los estilos de imprimir, y su logotipo no era el suyo.
- **Imágenes**: en una portada con más de 160 fotos, las demás no salían nunca (tampoco el logotipo de RTVE). Ya no hay ese tope. Y cuando la web ofrece varias versiones de una foto, SOMA coge la que toca para la pantalla, como Chrome: más nítidas o más ligeras según el caso.
- **Hojas de estilo que llaman a otras**: se piden a la vez en lugar de una detrás de otra, en el orden correcto y sin tope de 24.
- **Columnas**: tres columnas del 33,33 % llegan justas al borde, sin huecos de un píxel, y los carruseles de fotos más usados funcionan.
- **Programas de las webs**: imágenes y programas metidos en la propia página, por largos que sean; clases que heredan de un `Proxy`; trabajadores que traen programas de otro sitio (reCAPTCHA los necesita); las funciones de SOMA se presentan como las de cualquier navegador; el gestor de etiquetas de Adobe, que usan muchas empresas, ya no falla.
- **Acentos** en los textos que ponen los programas de webs antiguas.
- **Cómo se ha comprobado**: página de pruebas nueva con 27 comprobaciones, mismo resultado que Chrome; las 60 anteriores siguen bien.
- Detalle: `docs/PARCHE_1008_FIRME.md`.

<!-- SOMA_1007_FLUIDO -->
### Arreglado otro cierre del navegador; YouTube arranca en la mitad de tiempo y Twitch ya no se queda colgado (1007)
- **Un cierre inesperado, encontrado.** Con más de 32 tareas de JavaScript a medias (algo corriente en webs que piden muchas cosas, y más si la conexión se corta), dos podían compartir el mismo sitio de la memoria, y al pasar de una a otra se borraban los apuntes del propio cambio. El navegador se cerraba o seguía con la memoria estropeada. Salió en nike.com simulando cortes de red; ahora hay una prueba que lo repite siempre.
- **YouTube**: cada vez que la página da de alta un componente (lo hace unas 800 veces), SOMA repasaba el documento entero, y en JavaScript. Ahora lo busca el motor y solo lo que toca. El parón del arranque pasa de 3,2 a 0,75 segundos y la portada está completa en unos 4 segundos en la máquina de pruebas; antes, más de 6.
- **Twitch se quedaba colgado doce segundos**: si al recorrer una lista se le añadían elementos, SOMA los recorría también, y no acababa nunca. Ahora cuenta los que había al empezar, como manda el estándar. Vale para `forEach`, `map`, `filter`, `find`, `reduce` y los demás. Ordenar una lista que se cambia mientras tanto también queda bien.
- **Los scripts en general van entre un 10 y un 15 % más deprisa**: cada `objeto.propiedad` del programa recuerda dónde estaba la última vez, y las funciones y variables cuestan menos.
- Las webs que escriben sus estilos regla a regla (styled-components, emotion) ya no trocean cada regla letra a letra en JavaScript.
- **Para seguir afinando**: el banco de pruebas dice ahora en qué función y en qué línea del motor se va el tiempo de una web de verdad.
- **Cómo se ha comprobado**: página de pruebas nueva con 40 casos raros (listas que crecen, métodos que cambian, prototipos que se cambian, componentes dentro de plantillas), mismo resultado que Chrome; las 60 páginas de pruebas anteriores, y un paseo por webs reales.
- Detalle: `docs/PARCHE_1007_FLUIDO.md`.

<!-- SOMA_1006_NATIVOS -->
### Webs como la BBC responden hasta cuatro veces antes: usan ya las funciones de JavaScript del motor y no sus copias lentas (1006)
- **Casi todas las webs grandes llevan una biblioteca (core-js) que prueba las funciones del navegador** y, si alguna falla en un detalle raro, pone la suya. La suya está escrita en JavaScript y es entre diez y cincuenta veces más lenta. A SOMA le cambiaba 105 funciones, entre ellas `map`, `filter`, `concat`, `slice`, `replace`, `JSON.parse` y las expresiones regulares enteras. Ahora no le cambia ninguna que no cambie también en Chrome.
- En bbc.com el parón más largo pasa de 7,3 a 2,0 segundos en la misma máquina de pruebas; en marca.com, de 0,8 a 0,4.
- De paso se corrigen fallos de verdad: `includes` y `lastIndexOf` no hacían caso de por dónde empezar; `pop` o `sort` sobre una lista congelada callaban; `finally` y `catch` no pasaban por el `then` de la página; `RegExp.escape` escapaba dos veces; `atob` aceptaba textos mal hechos.
- **Estilos en airbnb.es, veinte veces más rápidos.** Esa web tiene 4.100 reglas que comparten dos clases que lleva todo, y cada elemento las miraba todas. Ahora una regla se busca por su clase menos corriente (o por el nombre del atributo). La página se quedaba parada tres segundos; ahora, medio.
- `classList[0]` daba `undefined`; ya da la clase, y las repetidas cuentan una vez.
- Un script largo tiene ahora 30 segundos antes de que se corte, y no 12: en un equipo lento se cortaba a medias y la web quedaba coja.
- **Matemáticas**: seno, exponencial, logaritmo, potencia y demás dan las mismas cifras que en los otros navegadores y van entre tres y siete veces más deprisa. `10**-5` es `0.00001`.
- El navegador se presenta con el número de motor de Safari actual (605.1.15). El de antes, 537.36, es de hace diez años y algunas bibliotecas lo trataban como tal.
- **Cómo se ha comprobado**: cinco versiones de core-js (de la 3.8 a la 3.45) cargadas en SOMA y en Chrome, comparando función a función qué cambia cada una. Las matemáticas, con cinco millones de valores contra la biblioteca del sistema: menos de una unidad en la última cifra.
- Detalle: `docs/PARCHE_1006_NATIVOS.md`.

<!-- SOMA_1005_HOJAS -->
### Las webs que cargan sus estilos desde un script ya no se quedan paradas en «Descargando hojas de estilo» (1005)
- **La página ya no se para a esperar una hoja de estilo que ha pedido un script.** YouTube mete así una tras otra y se quedaba en «Descargando hojas de estilo…» sin atender nada. Ahora llegan por detrás, y mientras tanto la página sigue: scripts, animaciones y dedo o ratón. Es lo que hacen Chrome y Safari.
- Si una hoja no llega, el script se entera (`error`); antes lo esperaba para siempre.
- `<style>`, `preload` y `prefetch` avisan también cuando están listos. Muchas webs cargan sus estilos así.
- El banco de pruebas puede decir ahora cuánto dura cada parón de la página, para ir quitándolos.
- **Cómo se ha comprobado**: página de pruebas nueva con hojas que tardan, que fallan y que se cruzan; mismo resultado que Chrome.
- Detalle: `docs/PARCHE_1005_HOJAS.md`.

<!-- SOMA_1004_CIERRES -->
### El navegador ya no se cierra solo en webs con mucho CSS, y se para menos a recoger memoria (1004)
- **Mucho CSS cerraba el navegador.** Cada página tenía 64 MB fijos para su contenido y sus reglas. renfe.com los llenaba en cinco segundos y el siguiente elemento se quedaba sin estilo. Ahora el tope va con la memoria del equipo (hasta 768 MB), cada regla ocupa la mitad y, si aun así no cabe, se pinta mal pero no se cierra.
- **`innerHTML` en un título con otro título dentro** dejaba vacía la lista de elementos abiertos y se leía memoria ajena (apple.com).
- **Scripts ya sacados de la página**: el limpiador de memoria seguía mirando los que habían salido de la cola, que podían estar liberados (bbc.com).
- **Fondos en movimiento con varias capas**: se copiaban más datos de los que había (amazon.es, booking.com).
- `textarea.innerHTML` guarda texto y no etiquetas. Es la forma corriente de quitar los códigos tipo `&aacute;`.
- **Menos pausas.** Para liberar memoria hay que parar la página. En figma.com esas paradas sumaban 4,5 segundos y en booking.com 7; ahora, 1,3 y 2,8. Los objetos de los scripts comparten la lista de nombres de sus propiedades, como en los demás motores, y la memoria se recorre sin esperas de más.
- Si no pasa nada y nadie toca la página, se aprovecha para recoger entonces y no en medio de un gesto.
- Crear objetos cuesta menos de la mitad.
- **Cómo se ha comprobado**: el banco de pruebas daba la memoria a ceros y el SOMA de verdad no, así que estos fallos no se veían. Ahora la da con basura. Más de 50 webs de verdad paseadas con los detectores de memoria del compilador: rodar, mover el ratón y pulsar. Los cinco cierres salieron ahí. La prueba nueva repite cada caso y pasa igual en Chrome.
- Detalle: `docs/PARCHE_1004_CIERRES.md`.

<!-- SOMA_1003_CSSOM -->
### Los estilos que cambian los scripts se guardan y se leen como en Chrome (1003)
- `el.style.width = "10"` (sin px), `"NaNpx"` o un color que no existe se guardaban y borraban el valor bueno. Ahora se ignoran y queda el de antes, como en los navegadores. Es algo muy corriente en animaciones y en código de React.
- `el.style.width = null` quita la propiedad. Antes escribía «width: null».
- `setProperty('color', 'red', 'important')` vale de verdad: antes se perdía el «important».
- Lo que se lee sale igual que en Chrome: «0» es «0px», «#123» es «rgb(17, 34, 51)», y `margin: 1px 2px` se puede leer lado a lado (`marginLeft`).
- Las reglas que un script mete con `insertRule` valen en la línea siguiente. Antes había que esperar, y una medida hecha justo después salía mal. Además ya no se reescribe el texto de la hoja con cada tanda.
- Una regla mal escrita da `SyntaxError`, que es lo que esperan Emotion y styled-components para saltársela.
- `@supports` y `CSS.supports()` miran el valor entero con las mismas reglas.
- La portada de Google daba un error al arrancar: usa una hoja de estilo en un documento aparte y aquí no existía.
- **Cómo se ha comprobado**: la prueba nueva repite 130 valores y 16 operaciones con hojas, con lo que contesta Chrome a cada una como resultado esperado. Pasa igual en los dos.
- Detalle: `docs/PARCHE_1003_CSSOM.md`.

<!-- SOMA_1002_CIFRADO -->
### Las webs se descifran con las instrucciones del procesador: unas treinta veces más rápido (1002)
- Todo lo que llega de una web viene cifrado. SOMA lo descifraba por software a unos 25 MB/s: una web de 10 MB gastaba casi medio segundo solo en eso, con el navegador parado.
- Los procesadores de los últimos doce años traen instrucciones para hacerlo. Con ellas va a unos 800 MB/s en el equipo de pruebas.
- Solo lo usa el navegador, y solo si el procesador lo tiene; si no, sigue como antes. El correo, la IA y las actualizaciones no cambian.
- `tlscrypto.c` (con permiso del autor): dos líneas que llaman al camino rápido si está puesto. El cálculo de siempre no se toca.
- No usa tablas en memoria, así que no deja en la caché rastros de la clave.
- **Cómo se ha comprobado**: la prueba nueva cifra y abre 4.000 mensajes de todos los tamaños por los dos caminos y compara octeto a octeto, con el ejemplo de la norma y con huellas falsas, que tiene que rechazar. En SOMA (QEMU), una página por HTTPS con 9 MB de bajada comprobados con su huella y 0,9 MB de subida.
- Detalle: `docs/PARCHE_1002_CIFRADO.md`.

<!-- SOMA_1001_TIEMPOS -->
### El aviso de «página cargada» llega cuando de verdad ha cargado, y las webs pueden medir su velocidad (1001)
- El aviso `load` salía en cuanto acababan los scripts, antes que las imágenes. Los carruseles y galerías que miden sus fotos en ese momento encontraban tamaño cero. Ahora espera a las que están a la vista y a los scripts que meten otros scripts, como en los navegadores. Si algo no llega, a los 10 segundos sale igual.
- `performance` tiene datos de verdad: cuándo llegó el documento, cuándo se vio algo, cada petición con sus tiempos y lo más grande que se ve. Antes todo era cero y las herramientas de las webs hacían cuentas absurdas.
- `PerformanceObserver` avisa. Antes se podía crear y no decía nada.
- `performance.now()` cuenta desde que se empezó a ir a la página, no desde que arrancó el motor.
- Con esto se puede comparar con Chrome, en la misma máquina y con la misma red. Hasta ver algo: linear.app 0,9 s (Chrome 1,4), apple.com 0,4 (1,1), bbc.com 0,3 (0,8), marca.com 0,8 (0,9), react.dev 0,3 (0,7). Es el banco de pruebas en Linux; en SOMA hay que sumar su propio cifrado, más lento.
- **Cómo se ha comprobado**: la prueba nueva pasa igual en SOMA y en Chrome, con una foto que tarda medio segundo.
- Detalle: `docs/PARCHE_1001_TIEMPOS.md`.

<!-- SOMA_1000_HTTP2 -->
### HTTP/2: todo lo de una web se pide a la vez por una sola conexión (1000)
- Con HTTP/1.1 cada conexión lleva una petición cada vez y el navegador tiene ocho. Una web de 300 trozos los pedía de cinco en cinco. Ahora, si el servidor habla HTTP/2 (casi todos), van todos a la vez por una sola conexión. Si no, sigue como antes.
- Medido con la misma red: linear.app pide sus primeros 230 trozos en 1,5 segundos; antes, en ese tiempo, llevaba unos 70. microsoft.com tiene lo principal en 2,5 segundos; antes, en 5.
- `tls13.c` y `tls13.h` (con permiso del autor): al saludar se dice que se habla HTTP/2 y HTTP/1.1, y se lee cuál elige el servidor. El cifrado y la comprobación de certificados no se tocan. Solo lo pide el navegador; correo, IA y actualizaciones usan la llamada de siempre.
- Subidas, descargas largas, cookies, cancelar una petición y que el servidor cierre la conexión a medias funcionan por HTTP/2. Una petición que el servidor no llegó a mirar se repite sola.
- figma.com se quedaba parada 12 segundos: el aviso de «imagen cargada» llegaba también a la ventana, y una de sus herramientas se apuntaba otra vez con cada uno. En los navegadores no llega.
- La misma web pedía por adelantado 30 páginas de 1,6 MB que están en menús cerrados. Lo que cuelga de algo escondido ya no cuenta como visible.
- `text-wrap: balance`: los titulares reparten las palabras entre sus líneas en vez de dejar una suelta en la última.
- `CSS.supports()` y `@supports` miran también el valor en las propiedades de una sola palabra.
- **Cómo se ha comprobado**: `fuzz_h2_1000` pasa los ejemplos de la norma (RFC 7541), manda y recibe contra un servidor simulado y repite con lo recibido roto al azar (360.000 veces, sin un fallo de memoria). Contra un servidor de verdad (Node), 120 peticiones a la vez, 9 MB de bajada comprobados con su huella y 0,9 MB de subida, tanto en el banco como en SOMA arrancado en QEMU con su propio TLS.
- Detalle: `docs/PARCHE_1000_HTTP2.md`.

<!-- SOMA_999_MODULOS -->
### Los módulos de una web se piden todos a la vez, y cada uno una sola vez (999)
- Cada `import` se pedía al llegar a él y con la página parada: uno, esperar, el siguiente. Ahora, antes de ejecutar un módulo, se piden a la vez todos los que necesita, y los que necesitan esos. Con ocho módulos que tardan 0,15 s cada uno, el conjunto llega en menos de 1,1 s aunque unos cuelguen de otros.
- Cada dirección se pide una sola vez. microsoft.com pedía seis veces el módulo de los iconos.
- `modulepreload`: la página dice de antemano qué módulos va a usar y se van pidiendo. La portada de linear.app lleva 265.
- Los módulos `async` se ejecutan según llegan, sin parar a los demás, y uno que no se encuentra avisa con `error`.
- Mientras se esperan módulos, la página ya se pinta y responde.
- microsoft.com salía sin cabecera ni estilos: sus piezas no llegaban a tiempo. Ahora sale entera (1.019 elementos y 4.348 px de alto, como en Chrome). Con la red lenta tarda todavía unos 10 segundos.
- Un componente metido dentro de otro recibe los estilos del de dentro (`::slotted` a través de varios `<slot>`): el carrusel de esa portada salía a la mitad de ancho.
- Fotos de hasta 24 megapíxeles. El tope era 6 y las WebP grandes daban «dañada».
- Una página puede tener 512 peticiones en espera; con 96, la siguiente fallaba.
- **Cómo se ha comprobado**: la prueba nueva cuenta en el servidor lo que se pide y mira el orden, los avisos y el tiempo. Da lo mismo en SOMA y en Chrome.
- Detalle: `docs/PARCHE_999_MODULOS.md`.

<!-- SOMA_998_REMATES -->
### Seis fallos encontrados comparando webs reales con Chrome (998)
- figma.com se quedaba en blanco (148 elementos; Chrome, 1.672). Una biblioteca comprueba si el `JSON` y las fechas del navegador siguen la norma y, si no, pone los suyos, que fallaban. SOMA daba por bueno `01` y escribía mal los años de más de cuatro cifras. Ahora se abre y mide de alto lo mismo que en Chrome (8.184 px).
- También en Figma, la fila de tarjetas de la portada medía cero: su ancho era un `calc()` con ocho niveles y SOMA paraba en seis.
- Una palabra seguida de una nota o de una negrita ya no se separa de ella al final de la línea. En Wikipedia, las llamadas «[2][3]» se salían de la columna o empezaban línea solas.
- `border-image` completo: con imagen o degradado, estirado, repetido o ajustado. Se usa mucho para bordes difuminados.
- Una letra repartida en trozos por `unicode-range` con comodines (`u+00??`), como la de MDN, se quedaba sin cargar.
- **Cómo se ha comprobado**: la prueba nueva da lo mismo en SOMA y en Chrome (colores en 21 puntos, líneas, fechas y JSON).
- Detalle: `docs/PARCHE_998_REMATES.md`.

<!-- SOMA_997_ENLACES -->
### Lo que un módulo importa es la variable del otro, no una copia (997)
- SOMA copiaba el valor de cada `import` al empezar. Las herramientas nuevas (Rolldown, Vite 8) reparten el programa en trozos cuyas variables se llenan más tarde, así que el otro trozo se quedaba con «indefinido» y la página se paraba («… no es una función»).
- Ahora un `import` lee siempre la variable del otro módulo, también si pasa por un tercero. Los módulos que se importan entre sí funcionan como en los demás navegadores: las funciones se pueden usar ya, y leer una constante antes de su línea es un error.
- La portada de linear.app pasa de 1.335 elementos a 3.917 (Chrome, 3.899) y mide de alto lo mismo que en Chrome: 8.731 px.
- Leer un `import` dentro de un bucle no cuesta una llamada: la primera vez se busca la variable y después se va derecho a ella.
- Un `font-variation-settings` mal escrito (`"opsz" auto`) no cuenta y queda el de antes. Con él, el titular de Linear salía más ancho.
- La prueba test_web_js_188 contaba los `var` que salían de un `import`; ahora son `const` (no se pueden asignar, como dice la norma) y se cuentan así.
- **Cómo se ha comprobado**: 16 casos de módulos en la prueba nueva, iguales en SOMA y en Chrome.
- Detalle: `docs/PARCHE_997_ENLACES.md`.

<!-- SOMA_996_PARES -->
### Cada letra, a su distancia: pares que se acercan, ligaduras y los iconos que se escriben con palabras (996)
- Las letras de cada par se acercan lo que dice su fuente («AV», «To», «P.»). Antes el texto salía algo más ancho que en los demás navegadores, y con eso las líneas partían por otro sitio. Con «AVAVATo.Ty,WaLT» en Arial a 40 px: 353 px antes, 325 ahora, 324,5 en Chrome.
- Ligaduras («fi», «ffi»), flechas y demás formas que dependen de lo que hay al lado.
- Los iconos que se escriben con palabras (Material Icons y Material Symbols: `arrow_forward`, `home`) salen como iconos; antes se leía la palabra.
- `font-variant-numeric` (las cifras del mismo ancho de tablas y relojes), `font-variant-ligatures`, `font-variant-caps`, `font-feature-settings` y `font-kerning`.
- Iconos en la zona alta de Unicode, y fuentes que solo traen esa clase de tabla.
- Arial y Times llevan ahora los pares de la Liberation original: 5 KB más cada una.
- **Cómo se ha comprobado**: 168 textos con nueve letras distintas, medidos en SOMA y en Chrome: 150 quedan a menos de un píxel. Los otros se apartan entre 1 y 12 px; casi todos llevan una letra que la fuente no trae (Ĺ) o un par con espacio. La portada de Marca mide 11.533 px de alto, y en Chrome 11.535. 1.500 fuentes estropeadas a propósito, con los detectores de memoria puestos: ningún fallo.
- Detalle: `docs/PARCHE_996_PARES.md`.

<!-- SOMA_995_LETRAS -->
### Las letras de las webs, con su grosor: fuentes variables, contornos PostScript, fuentes dentro de la hoja y por trozos (995)
- Casi todas las webs de hoy traen un solo archivo de letra con todos los grosores dentro (fuentes variables). SOMA enseñaba siempre el de partida y, si pedían negrita, lo engordaba a mano. Ahora saca el grosor exacto que pide cada texto: 300, 450, 600…, y también la anchura, el tamaño óptico y los demás ejes.
- Se ven las fuentes con contornos PostScript (`.otf`, y las WOFF que las llevan dentro), que antes se cambiaban por la de siempre. Por ejemplo, el código de react.dev.
- Las fuentes metidas dentro de la hoja (`data:`) se cargan, y si una letra viene repartida en trozos por alfabetos (Google Fonts), se pide el trozo que haga falta al aparecer un signo suyo.
- `font-weight` guarda el número: `bolder` y `lighter` cuentan desde el del padre, y a falta del grosor pedido se elige el vecino que dice la norma. Solo se engorda a mano la letra que no llega a negrita, y no se inclina otra vez la que ya es cursiva.
- Los textos de un canvas salen con las fuentes de la página, y lo que asoma de su hueco (la cola de una cursiva) ya no se corta.
- `getComputedStyle` devuelve el grosor, la familia y la forma corta `font` como los demás navegadores; hay páginas que se lo dan tal cual a un canvas para medir.
- Caben unas 200 letras a la vez (antes 40) y hasta 60 por página (antes 16).
- **Cómo se ha comprobado**: los puntos de 10 fuentes variables reales en tres grosores, contra los que calcula fontTools: ninguno se separa más de una unidad (de 1.000 o 2.048). Los contornos PostScript de 8 fuentes: los bordes coinciden a menos de media unidad. 1.200 fuentes estropeadas a propósito, con los detectores de memoria puestos: ningún fallo. La prueba nueva da lo mismo en SOMA y en Chrome.
- Detalle: `docs/PARCHE_995_LETRAS.md`.

<!-- SOMA_994_ALMOMENTO -->
### Solo se recalcula lo que cambia (994)
- Hasta ahora, cambiar una clase o preguntar una medida recalculaba los estilos de toda la página. Ahora cada cambio marca solo a los elementos a los que puede afectar, mirando qué usan las reglas de esa página.
- Estilos calculados al abrir cada sitio, antes y ahora: Stripe, de 403.000 a 31.000; Marca, de 399.000 a 81.000; YouTube, de 146.000 a 34.000; Vercel, de 65.000 a 24.000.
- Tiempo de procesador en esos sitios (contando el JavaScript y la maquetación): YouTube, de 8,8 a 4,3 segundos; Marca, de 5,6 a 3,6; Stripe, de 7,8 a 5,3.
- Vale también al pasar el ratón, mover el foco, escribir en un campo, llegar una tipografía o añadir reglas nuevas.
- Un elemento con muchas clases (Airbnb pone más de cien) se compara de golpe, y valen todas: el tope era 96.
- **Cómo se ha comprobado**: el banco hace, tras cada pasada corta, la entera, y compara todos los elementos. Ninguna diferencia en 5.000 cambios al azar, en las 48 páginas de prueba ni en una docena de sitios reales. Esa comparación queda puesta en la prueba.
- La prueba test_web_maquetar_352 contaba solo el aviso 1 («recalcúlalo todo»); ahora cuenta también el 2 («recalcula lo que ha cambiado»), que es nuevo. Lo que exige, cuándo se pide y cuándo no, es lo mismo.
- Detalle: `docs/PARCHE_994_ALMOMENTO.md`.

<!-- SOMA_993_MASREALES -->
### Más webs de verdad (BBC, Python, Hacker News, IKEA, Airbnb) (993)
- **Fotos**: una con `display: block` dentro de un enlace no se veía (el logotipo de la BBC, por ejemplo). Es de lo más corriente en la web.
- **Selectores**: `[src^="…"]` recortaba el valor a 95 letras y acertaba con quien no era; por eso la BBC no terminaba de arrancar. También las clases de más de 63 letras y los escapes (`.\31 0px`).
- Un valor de CSS que no se conoce se ignora. Antes `white-space: -o-pre-wrap` borraba el `pre-wrap` de la línea anterior y el código de python.org salía en una sola línea.
- **Direcciones**: `?a=1&or=2` se leía como `?a=1∨=2`; los scripts de Bing no cargaban. Ahora están las 2125 entidades de HTML, con sus reglas.
- Páginas de las de antes (Hacker News): `<center>` y `align` centran las cajas, las filas y las tablas respetan su altura, y los atributos de aspecto pesan menos que la hoja de estilo.
- **Rapidez**: los scripts que la página pide sobre la marcha bajan hasta cinco a la vez, y no de uno en uno; se ejecuta el que llega, salvo los de `async = false`, que van en su orden.
- Los módulos (`type="module"`) que pone el propio JavaScript se ejecutan; antes se ignoraban.
- Comprobado en el banco, con la página de prueba en SOMA y en Chrome, y mirando los sitios lado a lado.
- Detalle: `docs/PARCHE_993_MASREALES.md`.

<!-- SOMA_992_REALES -->
### Las webs de verdad se ven como deben (992)
- El banco de pruebas abre por primera vez sitios reales, con su cifrado y sus certificados comprobados. De ahí sale todo lo demás.
- **Tipografías**: las de la web solo se pedían si a la página le quedaban fotos por cargar; sin ellas no llegaban nunca.
- **Muchas clases**: de un elemento con más de 16 clases solo valían las primeras (React y todo lo hecho con Tailwind salía sin rellenos ni colores).
- **Hojas grandes**: el tope era 1 MB; la de YouTube pesa 3,8 y no se aplicaba nada. Ahora 12 MB (4 en equipos con poca memoria).
- Una comilla escapada en un selector (`.list-\[\'▲\'\]`) hacía perder el resto de la hoja: Vercel salía sin estilo.
- Una página con capas (`@layer`) y un dibujo con atributos podía cerrar el motor (fallo del 986). Era el caso de anthropic.com.
- **Espacio entre letras**: `letter-spacing` se medía pero no se dibujaba, y solo en píxeles enteros. Ahora se pinta, con decimales.
- `calc()` divide largos entre largos (la letra que crece con la ventana) y sabe `round`, `mod`, `rem`, `abs`, `sign`, `sqrt`, `pow`, `hypot`, `exp`, `log`, los senos y cosenos, `pi`, `e` e `infinity`; también en `opacity`, `z-index`, `order` y `flex`.
- Rejillas: «la tercera línea que se llama `col`» y nombres de más de 15 letras.
- `https://react.dev` es `https://react.dev/`: sin la barra, los sitios hechos con React rehacían la página entera.
- Un `<video>` de adorno (sin controles) ya no es un cuadro negro; esquinas de `999999px`; `scrollHeight` con `html { height: 100% }`.
- La prueba `test_web_bgimg_347` esperaba bandas negras a los lados de la portada de un vídeo sin controles; Chrome no pinta nada ahí, y así queda.
- Las pruebas que compilan el CSS suelto añaden `web_f64.c` (Makefile).
- Comprobado en el banco: la página de prueba en SOMA y en Chrome, y capturas de los dos lado a lado en doce sitios.
- Detalle: `docs/PARCHE_992_REALES.md`.

<!-- SOMA_991_MARCOS -->
### Páginas dentro de páginas (iframe) (991)
- Los marcos (`<iframe>`) enseñan su página, con su JavaScript, sus estilos y su red. Antes eran un cuadro gris. Mientras baja lo de dentro, la página de fuera sigue respondiendo.
- Se usan como lo demás: clics, teclado, rueda, enlaces, listas desplegables y vídeos.
- Se hablan con la página de fuera: `postMessage`, `parent`, `top`, `frames`, `contentWindow` y el aviso `load`.
- `srcdoc`, `sandbox`, `loading="lazy"` y `target="_top"`. Un marco vacío en el que la página escribe (`contentDocument.write`) también se ve.
- **Seguridad**: se respeta a los sitios que no permiten verse dentro de otro (`X-Frame-Options`, `frame-ancestors`), y un marco no puede abrir archivos del equipo ni leer la página de fuera.
- La prueba `test_seleccion_818` busca dos líneas del código tal cual; se ponen al día (ahora copian de la página que tiene el teclado, que puede ser la de un marco).
- Comprobado en el banco contra Chrome y en SOMA arrancado: pulsar un botón, escribir en un campo y ver la respuesta en la página de fuera.
- Detalle: `docs/PARCHE_991_MARCOS.md`.

<!-- SOMA_990_PARTES -->
### Cada parte de un control, con el estilo que le da la página (990)
- Los deslizadores con aspecto propio enseñan su botón y su carril (`::-webkit-slider-thumb`): antes el botón desaparecía. El ratón lo coge por su sitio.
- El botón de «Elegir archivo» (`::file-selector-button`), las viñetas y los números de las listas (`::marker`), el color de lo seleccionado (`::selection`), las barras de progreso y las de desplazamiento toman el estilo de la página.
- `::-webkit-scrollbar { display: none }` esconde la barra.
- `vertical-align: -3px`: casi todos los iconos dentro de un texto lo llevan; salían un poco altos.
- `border: 1px solid currentColor` toma el color final del elemento.
- Dos blancos seguidos, a los lados de un enlace con margen, cuentan como uno: hacían saltar de línea el último trozo de muchas filas.
- Los fondos puestos con `style="background-image: …"` también respetan las esquinas redondeadas.
- Detalle: `docs/PARCHE_990_PARTES.md`.

<!-- SOMA_989_RETOQUES -->
### Catorce cosas que en Chrome se veían bien y aquí no (989)
- **Hojas de estilo cortadas**: si una hoja enlazada llevaba un dibujo con comillas dentro (`url("data:…\"…")`), se perdía todo lo que venía detrás. Swagger, Bootstrap y muchas más se veían a medias.
- `all: unset`, `inherit`, `initial` y `revert`: lo usan casi todas las bibliotecas de botones.
- Las variables con `!important` se tienen en cuenta antes de usarlas, y una variable que no existe deja el valor de fuera (Ionic: 3,6 % → 0,4 % de diferencia con Chrome).
- `border-width` vale aunque se escriba antes que `border-style`.
- Los fondos con foto y las fotos con `object-fit` respetan las esquinas redondeadas. Los avatares redondos salían cuadrados.
- Un elemento flotante se queda en la línea donde está, si cabe, y no baja a la siguiente.
- De un grupo de botones de opción marcados, solo queda el último.
- `<fieldset>` con su `<legend>` sobre el borde, y los botones y campos desactivados, en gris.
- `canvas.toDataURL()` y `toBlob()` dan la imagen de verdad. Devolvían vacío: no se podía guardar un dibujo ni una gráfica.
- La letra de máquina tiene su ancho exacto y su negrita: el código ocupa lo mismo que en Chrome.
- `getComputedStyle(…, '::before').content` y `top` dan el valor escrito.
- Detalle: `docs/PARCHE_989_RETOQUES.md`.

<!-- SOMA_988_DESPLAZA -->
### Las cajas de la página se desplazan también a lo ancho (988)
- Lo que no cabe a lo ancho se desplaza: bloques de código largos, tablas, carruseles y filas de tarjetas. Antes se quedaba cortado y no había forma de verlo.
- Con Mayúsculas y la rueda se mueve de lado, y las barras de las cajas se cogen y se arrastran con el ratón, en los dos sentidos.
- `scrollLeft`, `scrollWidth`, `scrollTo`, `scrollBy` y `scrollIntoView` funcionan a lo ancho, también con movimiento suave.
- La primera columna de una tabla puede quedarse pegada (`position: sticky` con `left` o `right`).
- Los carruseles se paran en cada tarjeta (`scroll-snap`).
- Los enlaces a un apartado respetan el hueco que pide la página (`scroll-margin-top`, `scroll-padding-top`), para que no quede debajo de una cabecera fija.
- Las celdas de las tablas respetan `min-width` y `max-width`.
- `<pre>` y `<code>` tienen el tamaño de letra de los demás navegadores: 16 px si la página fija el suyo, y 13 px si no.
- Detalle: `docs/PARCHE_988_DESPLAZA.md`.

<!-- SOMA_987_TRAZOS -->
### Los dibujos SVG se mueven: ruedas de espera, trazos y formas (987)
- Se animan con CSS las propiedades de los dibujos: `stroke-dasharray` y `stroke-dashoffset` (casi todas las ruedas de espera, como la de Material), `fill`, `stroke`, `r`, `cx`, `d`, opacidades... Antes saltaban de golpe o no se movían.
- Funcionan las animaciones escritas dentro del dibujo: `<animate>`, `<animateTransform>`, `<animateMotion>` y `<set>`, con comienzos encadenados (`a.end+0.2s`), al pulsar, curvas, repeticiones y `beginElement()`.
- `getComputedStyle` da los valores de dibujo (antes, casi siempre 0): lo usan las bibliotecas de gráficas y de iconos animados.
- Comprobado contra Chrome, fotograma a fotograma.
- Detalle: `docs/PARCHE_987_TRAZOS.md`.

<!-- SOMA_986_AMBITOS -->
### Los selectores modernos y las hojas de estilo que cambian, como en Chrome (986)
- `:is()`, `:where()`, `:not()` y `:has()` admiten selectores enteros y unos dentro de otros. Tailwind escribe así el modo oscuro (`.dark\:x:is(.dark *)`), los espacios entre elementos (`:where(.s > :not(:last-child))`) y los textos largos: esas reglas se perdían enteras.
- También valen `:nth-child(2 of .x)`, `:lang()`, `:scope` y `:dir()`.
- Una hoja de estilo que se quita, se cambia o se desactiva después de cargar la página deja de valer al momento. Antes, lo leído una vez valía para siempre y un `<style>` cambiado no se volvía a leer: por eso fallaban muchos cambios de tema.
- `insertRule`, `sheet.disabled`, `media` y las hojas adoptadas se notan en el acto, y el orden es el que tienen en la página.
- Los componentes web tienen su propio ámbito: sus estilos no salen, los de la página no entran, y funcionan `:host()`, `:host-context()`, `::slotted()` y `::part()`. Antes se imitaba reescribiendo los nombres y se colaban de un lado a otro.
- Lo que se mete en un `<slot>` toma el estilo de su hueco y ocupa su sitio: el contenido de pestañas y desplegables de Shoelace, que no se veía, se ve.
- Los *workers* reciben solo lo que saben hacer. Desde el 960 podían leer memoria que no era suya; con Monaco (el editor de VS Code) la pestaña podía cerrarse.
- La prueba `test_web_estilos_351` daba por buena la imitación antigua (reglas de la página que entraban en un árbol sombra). Ahora usa `:host()` y `:host-context()`, y además comprueba que las de la página no entran, como en Chrome.
- Detalle: `docs/PARCHE_986_AMBITOS.md`.

<!-- SOMA_985_CLASES -->
### Las piezas de JavaScript que las webs buscan, cada una en su sitio (985)
- Cada propiedad está en su clase, como en Chrome: `value` en los campos, `href` en los enlaces. Antes, cualquier `<div>` decía tener `value`, `href` o `width`, y Vue y Preact, que lo miran para decidir cómo poner cada dato, se equivocaban.
- Las webs que envuelven o leen las propiedades desde la clase (`Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value')`) las encuentran. Son 575 más.
- `document.adoptNode` mueve el nodo y lo devuelve. Antes no hacía nada: los iconos de algunas bibliotecas no salían.
- Nuevos: `CompressionStream` y `DecompressionStream`, `navigator.storage`, `navigator.locks`, `navigator.mediaDevices` (sin cámara), `navigator.connection`, `cookieStore`, `document.startViewTransition` (sin animación), `ClipboardItem`, `DisposableStack`, `Element.part` y `document.doctype`.
- `AudioContext` existe, con su reloj y sus avisos, pero mudo: los juegos y las webs que lo dan por hecho ya no se paran.
- Si una transformación de un flujo (`TransformStream`) falla, quien lee se entera. Antes se quedaba esperando para siempre.
- Prueba: `tests/web/985_clases.html` (también la pasa Chrome).
- La prueba `test_web_js_187a` esperaba que un `<div name="nm">` tuviera `.name`; en Chrome es `undefined`. Se cambia esa línea para pedir lo correcto y se comprueba aparte que el atributo sigue ahí.
- Detalle: `docs/PARCHE_985_CLASES.md`.

<!-- SOMA_984_PESTANAS -->
### Las pestañas siguen vivas al cambiar de una a otra, y las webs pueden abrir ventanas (984)
- Cambiar de pestaña es inmediato y no recarga: queda lo escrito, la posición, el vídeo del chat, la partida. Antes, cada cambio volvía a cargar la web desde cero y se perdía lo que hubiera a medias.
- Las pestañas de detrás siguen funcionando, más despacio: una respuesta de un asistente termina de llegar, un chat recibe mensajes, y el título de la pestaña se actualiza.
- Las webs pueden abrir ventanas (`window.open`), que salen como pestañas: «entrar con Google», pagos, compartir. Se hablan entre ellas y se cierran solas al acabar.
- Una ventana que no ha pedido el usuario se bloquea, y se dice en la barra de estado.
- Los enlaces hechos para abrirse aparte (`target="_blank"`) se abren en una pestaña nueva. Antes sustituían a la página.
- Las pestañas de la misma web se enteran de los cambios de las otras (`storage`, `BroadcastChannel`), y saben cuándo no se las ve (`document.hidden`).
- Si falta memoria, se descarta la pestaña que lleva más tiempo sin verse, y se carga al volver, como antes.
- Los avisos puestos con `document.onvisibilitychange` y parecidos ya no llegan dos veces.
- Prueba: `tests/web/984_ventanas.html` (también la pasa Chrome). Visto en SOMA dentro de QEMU: abrir, hablar, cerrar y volver.
- Detalle: `docs/PARCHE_984_PESTANAS.md`.

<!-- SOMA_983_DIALOGOS -->
### Preguntas de las webs (confirmar, escribir un dato, aviso) de verdad (983)
- `confirm` pregunta de verdad. Antes contestaba siempre que no: en muchas webs no se podía borrar, cerrar ni enviar nada.
- `prompt` deja escribir la respuesta, con lo que proponía la web ya seleccionado. Antes se cancelaba solo.
- El cuadro dice qué web pregunta, parte los textos largos en líneas, y se maneja con ratón o teclado (Intro, Escape, tabulador, flechas, pegar).
- La web espera quieta hasta la respuesta. Ir a otra página, recargar o pulsar parar cierra la pregunta.
- Prueba: `tests/web/983_dialogos.html` (también la pasa Chrome). Visto en SOMA dentro de QEMU: escribir, aceptar y recargar con la pregunta abierta.
- Detalle: `docs/PARCHE_983_DIALOGOS.md`.

<!-- SOMA_982_WEBSOCKET -->
### Conexiones en directo (WebSocket) y direcciones web según la norma (982)
- WebSocket de verdad, normal y cifrado: texto, bytes, mensajes grandes, protocolos, cierre con su motivo. Antes fallaba siempre, y con él los chats, las cotizaciones y los editores compartidos.
- Hasta tres conexiones en directo a la vez por ventana.
- Una web de Internet no puede abrir un WebSocket contra la red de casa, igual que con el resto de peticiones.
- `BroadcastChannel` entre partes de una misma página.
- Direcciones web: se codifican los espacios y los acentos, valen los nombres con ñ o en otros alfabetos y se rechazan las imposibles. Comparado con Chrome en 29 direcciones: solo cambia una con un espacio en el nombre del servidor, que la norma no admite.
- El informe `navegador diagnostico` dice qué WebSocket falló y por qué.
- Pruebas: `tests/web/982_websocket.html` y `tests/web/982_url.html` (también las pasa Chrome).
- Detalle: `docs/PARCHE_982_WEBSOCKET.md`.

<!-- SOMA_981_EFECTOS -->
### Desenfoques, cristales, recortes, máscaras y sombras de texto (981)
- Cristal esmerilado (`backdrop-filter`): cabeceras y menús que dejan ver borroso lo de detrás.
- Filtros: desenfoque, brillo, contraste, gris, sepia, saturación, tono, invertir y sombra con la forma del dibujo.
- Recortes con forma (`clip-path`: círculo, elipse, polígono, rectángulo redondeado). Lo recortado tampoco recibe clics.
- Máscaras: listas que se desvanecen por el borde, iconos de un color hechos con `mask` (antes salía un cuadrado) y bordes de degradado.
- Mezclas (`mix-blend-mode`), las 16.
- Sombras de texto, con su desenfoque.
- Todo se puede animar: imágenes que aparecen de borrosas a nítidas, recortes que se abren.
- Los fondos e iconos en SVG se dibujan al tamaño que se ven. Antes, los pequeños salían pixelados.
- Prueba: `tests/web/981_efectos.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_981_EFECTOS.md`.

<!-- SOMA_980_MEMORIA -->
### Las webs que están abiertas mucho rato ya no se quedan sin memoria (980)
- Una conversación larga no llena la memoria. Antes, cada letra que llegaba de una respuesta guardaba otra copia del texto entero, y cada mensaje quitado se quedaba hasta cambiar de página.
- Escribir mucho en un campo, relojes, contadores y listas que se renuevan tampoco gastan más con el tiempo.
- Lo que un script guarda (un mensaje quitado, un trozo suelto) sigue intacto, con sus datos y sus avisos, y se puede volver a poner.
- Una imagen que se está cargando avisa al terminar aunque el script no la guarde.
- Prueba: `tests/web/980_memoria.html`.
- Detalle: `docs/PARCHE_980_MEMORIA.md`.

<!-- SOMA_979_SVG -->
### Gráficas, mapas e iconos de las webs, como en Chrome (979)
- Las gráficas salen completas: ejes con sus textos, líneas de puntos, zonas recortadas. Probado con ApexCharts, Plotly, ECharts, D3 y Mermaid.
- Se puede pulsar y pasar el ratón por cada parte de un dibujo: barras, puntos de una gráfica, países de un mapa.
- Los scripts pueden medir y mover las figuras (`getBBox`, `getCTM`, `getTotalLength`, `viewBox.baseVal`…). Antes daba error y la gráfica no salía.
- HTML dentro de un dibujo (`foreignObject`), flechas, tramas, máscaras, texto girado y alineado.
- Un dibujo que cambia muchas veces sigue dibujándose. Antes, a partir de 256 cambios en la página, se quedaba parado.
- Las tablas de Bootstrap ya no salen en negro.
- Los colores con transparencia calculada de Bootstrap y Tailwind (`color-mix` con `calc`) salen con su fuerza. Antes, a la mitad.
- Las páginas que cambian mucho de estilo ya no llenan la memoria con variables CSS repetidas.
- Prueba: `tests/web/979_svg.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_979_SVG.md`.

<!-- SOMA_978_ORDEN -->
### Menús, ventanas y avisos de las webs salen encima de lo que deben (978)
- Los menús, avisos y ventanas de las webs ya no quedan tapados por otras partes de la página, ni tapan lo que no deben.
- Los `<dialog>` funcionan: antes se veían aunque estuvieran cerrados. Ahora salen centrados, con el fondo oscurecido; Escape los cierra, lo de detrás no responde y el foco vuelve a donde estaba.
- Una página con más de 64 elementos colocados a mano en la misma caja (calendarios, gráficas, listas largas) los dibuja todos. Antes faltaban a partir del 64.
- En listas de más de 2048 elementos, los últimos ya responden al clic.
- Las cabeceras y pies que se quedan pegados funcionan también dentro de cajas con su propio desplazamiento, y por abajo.
- El marco del elemento enfocado es como el de Chrome, sale solo al usar el teclado y respeta lo que diga la web.
- Con el tabulador ya no se pasa por elementos que la web ha sacado del recorrido.
- Prueba: `tests/web/978_orden.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_978_ORDEN.md`.

<!-- SOMA_977_CRIPTO -->
### Las webs pueden cifrar y firmar (crypto.subtle completo) (977)
- Las páginas de inicio de sesión que usan PKCE u otras firmas ya pueden terminar: antes `crypto.subtle` estaba vacío y fallaban sin avisar.
- Resúmenes SHA‑1, 256, 384 y 512; HMAC; AES en modos CBC, CTR, GCM y KW; PBKDF2 y HKDF; ECDSA y ECDH con P‑256, P‑384 y P‑521; Ed25519 y X25519; RSA con PKCS1, PSS y OAEP.
- Claves en formato raw, jwk, spki y pkcs8, con los mismos errores que Chrome.
- Las claves se pueden mandar a otro hilo y guardar en IndexedDB sin que la página vea lo que llevan dentro.
- Prueba: `tests/web/977_cripto.html`, con resultados de OpenSSL (también la pasa Chrome).
- Detalle: `docs/PARCHE_977_CRIPTO.md`.

<!-- SOMA_976_EMOJI -->
### Emoji en color y todos los símbolos en las webs (976)
- Los emoji se ven, en color y nítidos a cualquier tamaño. En las webs salía un «?» en su lugar: en las respuestas de los chats, en redes, en botones y títulos.
- Familias, banderas, tonos de piel, oficios y teclas son un solo signo: se seleccionan, se saltan con las flechas y se borran enteros.
- 4893 símbolos más: flechas, triángulos, estrellas, marcas, matemáticas, braille, árabe, armenio, georgiano…
- La letra cursiva se inclina de verdad. Antes se desplazaba a bandas y en tamaños pequeños ni se notaba.
- Las líneas se cortan donde las corta Chrome: entre emoji, tras un guion o una raya.
- Los titulares muy grandes (más de 120 px) ya no se quedan pequeños.
- Un texto a medias transparente dentro de una línea se ve transparente.
- Las páginas que miden muchas cosas seguidas (menús, tablas, listas largas) recibían ceros a partir de la medida 40. Ya no.
- Prueba: `tests/web/976_emoji.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_976_EMOJI.md`.

<!-- SOMA_975_RETOQUES -->
### Escribir en los campos sin perder letras (975)
- Al pulsar en un campo y escribir, la primera letra se perdía al llegar la segunda («hola» quedaba en «ola»). Arreglado.
- En formularios hechos con rejilla o en columna, los campos llenan el ancho, como en los demás navegadores. Antes se quedaban cortos.
- Las áreas de texto y las fechas toman la letra de la página cuando la página lo pide.
- El triángulo de las secciones desplegables sale siempre (antes, un signo de interrogación).
- Los deslizadores ya no llevan un recuadro alrededor.
- `<output>` muestra el resultado que calcula la página.
- Prueba: `tests/web/975_retoques.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_975_RETOQUES.md`.

<!-- SOMA_974_AMBITOS -->
### Variables de JavaScript en su sitio (974)
- Un bucle con `let` o `const`, lo normal en el código de hoy, tarda la tercera parte.
- Las funciones que usan variables de fuera las encuentran sin buscarlas por nombre.
- Usar una variable antes de su línea es un error, como en los demás navegadores. Antes daba la de fuera con el mismo nombre, o nada: un fallo silencioso difícil de ver.
- Una función declarada dentro de un bloque ya no se escapa de él en modo estricto.
- Prueba: `tests/web/974_ambitos.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_974_AMBITOS.md`.

<!-- SOMA_973_PEREZOSO -->
### Las webs grandes abren antes y con la mitad de memoria (973)
- Una aplicación web trae millones de letras de JavaScript y al abrirla usa una parte. SOMA lo analizaba todo. Ahora apunta dónde empieza cada función y la analiza cuando se llama.
- Medido con las bibliotecas grandes: Plotly pasa de 205 a 97 MB, Mermaid de 120 a 47, el visor de PDF de 125 a 63, ECharts de 67 a 38. Mermaid y Plotly abren en la mitad de tiempo.
- También cada página normal: SOMA carga su propio JavaScript de compatibilidad en 5 MB menos.
- Aplicaciones que antes no cabían en memoria (por encima de unos 10 MB de código) ahora caben.
- Buscar en textos largos que llevan acentos o emojis ya no recorre el texto entero cada vez.
- Corregido: pedir el texto de una función (`toString`) cuando su script ya había terminado leía memoria devuelta.
- Prueba: `tests/web/973_perezoso.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_973_PEREZOSO.md`.

<!-- SOMA_972_CONTROLES -->
### Los formularios se comportan como en cualquier navegador (972)
- Un texto largo en un área de texto (el cuadro de un chat, por ejemplo) se parte en líneas, se desplaza y el cursor sube y baja por lo que se ve. Antes seguía recto y se perdía.
- Los formularios avisan de lo que falta o está mal en vez de enviarse: campo obligatorio, correo, formato, mínimo y máximo. Con mensaje en español y el foco en el campo.
- Casillas, botones de opción, deslizadores, listas, barras de progreso y fechas se ven como en Chrome (diferencia de imagen: del 7,1 % al 0,9 %).
- Los deslizadores se arrastran, las fechas se escriben por partes, los números suben y bajan con las flechas, y las listas múltiples se eligen con Ctrl y Mayús.
- Ctrl con las flechas salta palabras; Ctrl con borrar quita una palabra; el tabulador selecciona lo que hay en el campo.
- Pulsar el nombre de una casilla la marca, y las páginas que lo vigilan (React, Vue) se enteran bien.
- Las secciones desplegables (`<details>`) se abren y cierran, y avisan.
- Corregido: al cambiar de página después de seleccionar texto por script, el navegador podía escribir en memoria que ya no era suya.
- Corregido: quitar el `#` de la dirección desde un script recargaba la página.
- Prueba: `tests/web/972_controles.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_972_CONTROLES.md`.

<!-- SOMA_971_COMPAT -->
### Lo que las páginas esperan encontrar (971)
- Muchas páginas se quedaban a medias porque SOMA no tenía algo que daban por hecho. Se ha comparado con Chrome todo lo que ofrece un navegador, nombre a nombre, y se ha añadido lo que faltaba y se usa de verdad.
- El limpiador de HTML que usan los chats y foros (DOMPurify) devolvía la página entera en vez del mensaje. Arreglado.
- Funcionan bibliotecas que fallaban al cargar: GSAP, D3, Plotly, anime.js, Swagger, Shoelace, visor de PDF, y las de tablas y calendarios.
- Los menús emergentes modernos (popover) se abren y se cierran solos.
- `z-index` muy grandes (99999) ya no ponen el menú debajo de la página.
- Los feeds y archivos XML se leen bien, con sus mayúsculas.
- Prueba: `tests/web/971_compat.html` (también la pasa Chrome).
- Detalle: `docs/PARCHE_971_COMPAT.md`.

<!-- SOMA_970_RATON -->
### El ratón de las páginas, de verdad (970)
- Las páginas se enteran de cuándo pulsas, mueves y sueltas el ratón. Antes solo recibían el clic ya terminado, y por eso no iban los deslizadores, los mapas ni dibujar con el ratón.
- Se pueden arrastrar tarjetas y soltarlas en otro sitio (tableros, listas ordenables).
- Los menús que se abren al pasar por encima se abren y se cierran como en Chrome.
- La rueda llega a la página: ampliar un mapa con ella funciona.
- Si la página tiene su propio menú del botón derecho, sale el suyo y no el de SOMA.
- El texto marcado como no seleccionable (botones, menús) ya no se selecciona al arrastrar.
- Prueba: `tests/web/970_raton.html`, con ratón de verdad (también la pasa Chrome).
- Detalle: `docs/PARCHE_970_RATON.md`.

<!-- SOMA_969_EDITAR -->
### Escribir, seleccionar y copiar en cualquier página (969)
- Las cajas donde se escribe en Claude, ChatGPT, Gmail o Notion ya se pueden usar: antes no se podía escribir nada en ellas. Cinco editores de los más usados (ProseMirror, Lexical, CodeMirror, Quill y Slate) dejan el mismo texto que en Chrome con las mismas teclas.
- Mayúsculas y las flechas seleccionan en la página; Ctrl+B, Ctrl+I, Ctrl+Z y Ctrl+Y funcionan.
- Los botones "Copiar" de las páginas copian de verdad. Solo si acabas de tocar algo, como en los demás navegadores.
- Pegar y copiar avisan a la página, que puede poner su propio formato.
- Prueba: `tests/web/969_editar.html`, con teclas y ratón de verdad (también la pasa Chrome).
- Detalle: `docs/PARCHE_969_EDITAR.md`.

<!-- SOMA_968_LENGUA -->
### JavaScript habla como los demás navegadores (968)
- Muchas webs hechas con React y Redux se paraban al arrancar porque un texto suyo, "@@redux/INIT", se confundía con otra cosa. Ya arrancan.
- Montar textos largos a trozos (lo que hacen los chats y las listas) agotaba la memoria de la página. Ahora se hace sin copiar: 20.000 trozos en 13 ms.
- Una página puede tener miles de tareas a medias a la vez. Antes, con unos cientos salía "demasiados generadores".
- Las tablas con números como clave salen en su orden, y borrar en un mapa grande ya no se hace cada vez más lento.
- Las claves y firmas de más de 128 bits se calculan bien.
- Prueba: `tests/web/968_lengua.html`, 869 comprobaciones con lo que da Chrome (que también la pasa).
- `test_lexer_846` tiene huella nueva: los árboles de algunos programas cambian a propósito (y 15 como `x = 012.5;` ahora son un error, igual que en Chrome).
- Detalle: `docs/PARCHE_968_LENGUA.md`.

<!-- SOMA_967_MAQUETA -->
### Cada cosa en su sitio (967)
- Las páginas se colocan como en Safari: columnas, barras laterales que llegan abajo, botones centrados, tarjetas a la misma altura, menús en su sitio. De 176 casos comparados con Chrome coincidían 108; ahora, todos los que lleva la prueba (196).
- Los clics ya no atraviesan las zonas sin color de fondo. Era lo que impedía abrir algunos menús.
- Las palabras largas no se parten por la mitad si la página no lo pide.
- Reglas de color o tamaño que se aplicaban a quien no debían (selectores largos) ya aciertan.
- Prueba: `tests/web/967_maqueta.html` (que también pasa Chrome).
- Ajustadas dos pruebas antiguas: una columna de 66,25 px mide 66 (como en Chrome) y la selección cubre la línea entera.
- Detalle: `docs/PARCHE_967_MAQUETA.md`.

<!-- SOMA_966_HOJAS -->
### Las hojas de estilo modernas se entienden enteras (966)
- Las webs hechas con herramientas actuales (Tailwind 4 y parecidas) recuperan sus degradados, sombras y centrados: dependían de variables que SOMA no conocía.
- Cuando una hoja reparte sus reglas en capas, gana la que tiene que ganar. Antes mandaba la última escrita.
- Los bloques que cambian según el sitio que tienen, y no según el tamaño de la ventana, ya lo hacen.
- Prueba: `tests/web/966_hojas.html` (que también pasa Chrome).
- Detalle: `docs/PARCHE_966_HOJAS.md`.

<!-- SOMA_965_PINTURA -->
### Fondos, bordes y sombras como en Safari (965)
- Los degradados salen como los pensó quien hizo la página: varios colores, en ángulo, radiales y cónicos. Antes se quedaban en dos colores, en vertical u horizontal.
- La rueda de carga más habitual (un anillo con un trozo de otro color) ya se ve; antes era un anillo liso.
- Sombras suaves de verdad, titulares con letras en degradado, tarjetas con esquinas distintas, cuadrículas y rayas de fondo, y el contorno que marca dónde está el foco.
- El fondo degradado de la página entera ya se dibuja.
- Prueba: `tests/web/965_pintura.html` compara 70 puntos con los colores que da Chrome.
- Detalle: `docs/PARCHE_965_PINTURA.md`.

<!-- SOMA_964_ANIMACIONES -->
### Las páginas se mueven (964)
- Las transiciones y animaciones de las páginas se ven: ruedas de carga, menús que se despliegan, avisos que entran y salen, botones que cambian de color poco a poco. Antes todo saltaba de golpe al final.
- Funcionan también las que se hacen desde JavaScript (`element.animate()`), que son las que usan muchas aplicaciones web modernas.
- Si mueves el ratón fuera a mitad de un efecto, vuelve desde donde estaba, sin saltos.
- Lo que solo cambia el dibujo (opacidad, posición, giro, color) no recoloca la página, así que va fluido aunque haya miles de elementos.
- Prueba: `tests/web/964_animaciones.html`, 52 comprobaciones que también pasa Chrome.
- Detalle: `docs/PARCHE_964_ANIMACIONES.md`.

<!-- SOMA_963_TRANSFORMA -->
### Girar, escalar y transparencias de verdad (963)
- Lo girado, ampliado, sesgado o en espejo se ve así, con su texto y sus imágenes. Antes solo se movía de sitio.
- Una tarjeta medio transparente se ve como un conjunto: ya no se transparentan unas partes a través de otras.
- El ratón acierta en lo girado o ampliado, y las páginas que preguntan qué hay bajo el puntero reciben el elemento correcto (antes, siempre la página entera): arrastrar, menús y dibujos dependen de eso.
- Prueba: `tests/web/963_transforma.html` (que también pasa Chrome).
- Detalle: `docs/PARCHE_963_TRANSFORMA.md`.

<!-- SOMA_962_VISTA -->
### Las páginas saben dónde está cada cosa y cuándo te desplazas (962)
- **Páginas que cargan al bajar, cabeceras que se encogen, imágenes que aparecen**: al desplazarte no se avisaba a la página, y a los observadores se les decía siempre "se ve". Ahora funcionan.
- **Menús y globos en su sitio**: las medidas que pide la página eran aproximadas (el borde no contaba, lo fijo se movía, lo de dentro de una caja desplazada estaba mal colocado). Ahora son las de Chrome.
- **Animaciones hechas con JavaScript**: la hora que recibían no era la misma que la del reloj de la página y muchas saltaban al final. Van a 60 cuadros por segundo si el equipo puede (antes, 30).
- Desplazamiento suave (`behavior: smooth`) e ir a un elemento concreto dentro de una caja.
- El diseño según el tamaño de la ventana: alturas, proporción, `or`, `not` y rangos, también al cambiar el tamaño.
- Prueba: `tests/web/962_vista.html` (que también pasa Chrome).
- Detalle: `docs/PARCHE_962_VISTA.md`.

<!-- SOMA_961_GALLETAS -->
### Las sesiones de las webs caben y la hora es la buena (961)
- **Entrar en una web y seguir dentro**: el navegador cortaba las cookies a 255 letras y enviaba como mucho 900 en total. La sesión de Claude, ChatGPT, Google o Microsoft ocupa varios miles, así que se perdía. Ahora cabe.
- Las cookies caducan cuando toca y respetan las reglas de seguridad de hoy (`SameSite`, `__Host-`, `__Secure-`, dominios como `github.io`).
- El almacenamiento de las webs pasa de 160 datos para todas juntas a 6000, y si se llena la página se entera.
- **La hora**: las páginas creían que era enero de 2026 y que el reloj iba en hora universal. Ahora tienen la fecha, la hora y la zona de SOMA, con el horario de verano.
- Pruebas: `test_web_galletas_961` y `tests/web/961_sesiones.html` (que también pasa Chrome).
- Detalle: `docs/PARCHE_961_GALLETAS.md`.

<!-- SOMA_960_FETCH -->
### Las webs hablan con su servidor como deben (960)
- Cuando una página pedía datos (`fetch`, `XMLHttpRequest`) se quedaba parada hasta tener toda la respuesta. Ahora sigue viva y puede pedir varias cosas a la vez.
- Las cabeceras que pone la página (la clave de la sesión, el tipo de datos...) se enviaban solo en parte: ahora van todas, y la página ve las de la respuesta.
- Un chat puede ir escribiendo según llega el texto, y cancelarse.
- `PUT`, `PATCH` y `DELETE` llegaban vacíos al servidor; los archivos de un formulario, sin su contenido. Arreglado.
- `EventSource` funciona (antes siempre daba error), y se vuelve a conectar solo.
- A otro sitio solo se le dice de qué web vienes, no la página exacta, y las claves que pone una página no siguen a otro servidor al redirigir.
- Prueba: `tests/web/960_fetch.html` (58 comprobaciones, que también pasa Chrome).
- Detalle: `docs/PARCHE_960_FETCH.md`.

<!-- SOMA_959_NAVEGADOR_DIAGNOSTICO -->
### Qué le falta a cada web (959)
- `navegador diagnostico [webs]`: abre cada web (sin decir ninguna, 16 conocidas: Claude, ChatGPT, OpenAI, Google, YouTube, GitHub...), espera a
  que termine y apunta en `Descargas/diagnostico_web.txt` los errores, las APIs y el CSS que buscó y no hay, y las descargas que fallaron.
- Un elemento con `id` es también una variable global (`caja`, `window.caja`), como en los demás navegadores: las páginas que lo usan se paraban.
- `getElementById` ya no recorre toda la página cada vez.
- Para desarrollar: el motor web entero como programa de Linux y páginas que se comprueban solas, también en Chrome.
- Prueba: `test_motor_web_959`.
- Detalle: `docs/PARCHE_959_NAVEGADOR_DIAGNOSTICO.md`.

<!-- SOMA_958_CI_MAKE -->
### La CI de GitHub compilaba el núcleo en mitad de las pruebas (958)
- En GitHub, «Pruebas en host (ubuntu)» fallaba con `grub-mkrescue: error: xorriso not found`: una de las pruebas rápidas era un `make` sin
  objetivo, que compilaba el núcleo entero e intentaba hacer la ISO. Era `fuzz-archivos`, mal leído; ahora se pasa de verdad.
- En el Mac de GitHub, `make ci-rapido` paraba en el primer segundo («Apple clang no puede generar el núcleo») sin pasar ninguna prueba.
- Prueba: `test_ci_rapida_939`.
- Detalle: `docs/PARCHE_958_CI_MAKE.md`.

<!-- SOMA_957_MAC_947 -->
### La prueba del 947 no compilaba en el Mac (957)
- `test_ventana_recortada_947` no compilaba en el Mac y `publicar.py` no dejaba subir nada. En ARM se omite, como las otras pruebas atadas a x86.
- Detalle: `docs/PARCHE_957_MAC_947.md`.

<!-- SOMA_956_PRUEBAS_AL_DIA -->
### Dos pruebas que se habían quedado atrás (956)
- `test_pestanas_822` fallaba desde el 942 (las pestañas cerradas pasaron a `nav_cerradas.h`) y `test_copias_933` desde el 946. El sistema
  estaba bien; las pruebas, no.
- `make comprueba` elige también las pruebas que leen el Makefile si cambia algo que no sea la receta de una prueba.
- Detalle: `docs/PARCHE_956_PRUEBAS_AL_DIA.md`.

<!-- SOMA_955_SOMA_VIVA -->
### Usar SOMA desde fuera para probar cada parche (955)
- `tools/soma_viva.py`: arranca SOMA en unos 10 s, lo deja abierto y lo maneja desde fuera: mover el ratón, arrastrar, escribir con tildes,
  sacar fotos, quitar y poner el pendrive y pulsar el botón de encendido. Para comprobar un cambio no hace falta volver a arrancar.
- `soma_viva.py mono` lo usa al azar, vigila los fallos y, si algo se rompe, enseña las últimas acciones.
- Prueba: `test_soma_viva_955`.
- Detalle: `docs/PARCHE_955_SOMA_VIVA.md`.

<!-- SOMA_954_LLAVE -->
### El pendrive se suelta y la pantalla se bloquea (954)
- Si el **pendrive de SOMA** se desconecta, se dice en el acto («Vuelve a conectarlo: lo que tienes abierto sigue aquí»), y también cuando
  vuelve. Antes uno se enteraba al fallar un guardado.
- Con la **pantalla bloqueada** se veían por encima los avisos (con nombres de documentos) y, si estaba abierto, el historial del
  portapapeles. Ya no.
- Un Alt+F4 pulsado con la pantalla bloqueada se guardaba y cerraba la ventana al desbloquear (venía del 951).
- Prueba: `test_llave_954`.
- Detalle: `docs/PARCHE_954_LLAVE.md`.

<!-- SOMA_953_A_SALVO -->
### El trabajo sin guardar no se pierde (953)
- **Al apagar no se miraba si había trabajo sin guardar.** Ahora el menú lo dice («Hay trabajo sin guardar: carta.docx, Libro1.xlsx y 1 más») y
  ofrece **«Guardar todo y apagar»**. Si algo no se puede guardar, no apaga y dice qué.
- **El botón de encendido** y la orden de apagar no pueden preguntar: dejan una copia de cada cosa en `Documentos/Sin guardar`, sin tocar
  los archivos originales.
- **Cerrar una ventana** avisa también en Procesador de textos, Hoja de cálculo, Presentaciones, Partituras y Modelado 3D. Antes solo en
  Notas, Paint y el Programador.
- En el Terminal, `ls 'carpeta con espacios'` y `ls *.txt` no encontraban nada, y `ls` de una carpeta que no existe no lo decía.
- Prueba: `test_salvo_953`.
- Detalle: `docs/PARCHE_953_A_SALVO.md`.

<!-- SOMA_952_TILDES -->
### Los textos de las ventanas, con sus tildes (952)
- Cerca de 500 textos de las ventanas salían sin tildes: «Nueva particion», «Camara apagada», «Tamano», «Codigo»... Corregidos en Ajustes,
  Discos, Cámara, Grabadora, Captura, Media, Monitor, PDF, Archivos, Paint, YouTube, Programador, El Minero y los avisos del escritorio.
- Prueba: `test_tildes_952` mira los textos que se dibujan y falla si vuelve a entrar alguno sin su tilde.
- Detalle: `docs/PARCHE_952_TILDES.md`.

<!-- SOMA_951_USO_DIARIO -->
### Detalles del día a día (951)
- **Alt+F4** cierra la ventana de delante, con el mismo aviso que la × si hay cambios sin guardar.
- **Imágenes** se abre con tus fotos, y «siguiente» recorre la carpeta de la que estás viendo. Antes pasaba siempre a las imágenes de
  muestra del sistema. La rueda hacia arriba acerca, como en el resto de aplicaciones.
- Los **avisos** y el historial del portapapeles usan la letra del sistema: con tildes y símbolos (la × salía como +). Un aviso se borra
  en cuanto deja de hacer falta.
- En el **Calendario**, el miércoles salía «mi?» y el sábado «sá».
- La **tecla Windows** en SSH o Consolas abre el panel, salvo con una sesión abierta o jugando. Y si sale la tarjeta «Estás en…», ponerse a
  escribir ya busca.
- «Notepad», «Bloc de notas» y «Notas» eran la misma aplicación: ahora es **Notas** en todas partes. Tildes en Imágenes y Cámara.
- **Archivos** distingue una carpeta vacía de una unidad que no está conectada.
- Prueba: `test_uso_diario_951`.
- Detalle: `docs/PARCHE_951_USO_DIARIO.md`.

<!-- SOMA_950_MONTAJE_ARRASTRA -->
### Arrastrar los vídeos a la línea de tiempo (950)
- Vídeos y fotos de la biblioteca de Montaje se arrastran a la línea de tiempo: la miniatura va con el ratón y una marca enseña entre
  qué clips entrará. Soltados sobre la imagen, van al final. La música cae en su pista, en ese instante. Esc lo deja como estaba.
- Mover un clip de sitio usa la misma marca; el clip se queda apagado en su sitio mientras tanto.
- Junto al borde de la línea de tiempo, esta corre sola.
- También se puede arrastrar desde Archivos o el escritorio, uno o varios a la vez.
- Al añadir un vídeo la vista previa ya no se queda en negro varios segundos: sale su miniatura en el acto.
- Prueba: `test_montaje_arrastra_950`.
- Detalle: `docs/PARCHE_950_MONTAJE_ARRASTRA.md`.

<!-- SOMA_949_MONTAJE_AGIL -->
### Montaje ya no frena el sistema (949)
- Reproducir en Montaje, recorrer la línea de tiempo o añadir un vídeo frenaba todo el sistema: el ratón iba a saltos y se
  perdían clics. Reproduciendo, el escritorio pasa de 19 a 93 vueltas por segundo (de 43 a 4 ms de trabajo en cada una).
- Al mover el cabezal la imagen lo sigue en el acto: primero la miniatura de ese momento y enseguida el fotograma exacto.
- Añadir vídeos y sacar miniaturas va por detrás, con menos prioridad que lo que haces.
- La rueda del ratón mueve la línea de tiempo en el mismo sentido que el resto del sistema (y con Ctrl, hacia arriba acerca); la línea sigue al cabezal al reproducir.
- En todo el sistema: con una ventana abierta, la barra de arriba se rehacía de lado a lado 10 veces por segundo aunque dijera lo
  mismo; ahora solo se mueve el orbe.
- Prueba: `test_montaje_agil_949`.
- Detalle: `docs/PARCHE_949_MONTAJE_AGIL.md`.

<!-- SOMA_948_VIDEO_REBOBINA -->
### Rebobinar un vídeo de más de 8 MB ya no lo rompe (948)
- Al volver atrás en un vídeo de más de 8 MB (casi cualquiera), el decodificador podía leer datos de otro sitio del archivo: la
  imagen se quedaba parada, verde o de otro momento hasta varios segundos después. Pasaba en el reproductor y en Montaje.
- Prueba: `test_vplay_252` (rebobinar, contra ffmpeg).
- Detalle: `docs/PARCHE_948_VIDEO_REBOBINA.md`.

<!-- SOMA_947_VENTANA_RECORTADA -->
### Ninguna aplicación pinta por fuera de su ventana (947)
- Montaje pintaba las miniaturas de la línea de tiempo por fuera de su ventana al ampliar. La causa valía para todas las
  aplicaciones: bastaba quitar el recorte, o pedir uno más grande que la ventana, para pintar encima del escritorio.
- Ahora el escritorio pone un límite con el cuerpo de la ventana, y nada de lo que dibuje la aplicación sale de él.
- Prueba: `test_ventana_recortada_947`.
- Detalle: `docs/PARCHE_947_VENTANA_RECORTADA.md`.

<!-- SOMA_339_GITHUB -->
<!-- SOMA_946_COMPRUEBA_CAMBIOS -->
### `make comprueba`: una vuelta de comprobaciones en segundos (946)
- Compila lo cambiado y pasa solo las pruebas que el cambio puede romper (por lo que compilan, incluyen o leen), más la auditoría.
  `DESDE=origin/main` mira todo lo pendiente de publicar. GitHub sigue pasándolas todas.
- Prueba: `test_comprueba_cambios_946`. Detalle: `docs/PARCHE_946_COMPRUEBA_CAMBIOS.md`.

<!-- SOMA_945_DOCKS_SUAVES -->
### Los docks escondidos salen y se meten con suavidad y cuando toca (945)
- Al volver el ratón a medio camino, la barra y el dock siguen desde donde estaban, sin saltos.
- Hay que quedarse un momento en el borde para sacarlos: ya no tapan el botón de cerrar de una ventana maximizada ni salen al
  pasar cerca o al arrastrar algo. También responden con el ratón quieto, y el dock sale con el dedo.
- Pruebas: `test_docks_suaves_945` (C y Python). Detalle: `docs/PARCHE_945_DOCKS_SUAVES.md`.

<!-- SOMA_944_PICOS_BARRA -->
### Los «piquitos» de la barra siempre en su sitio (944)
- Las curvas de abajo del botón de SOMA y de la barra del reloj desaparecían cuando el escritorio ponía la barra guardada (que es
  solo su franja) y volvían al cambiar la hora. Ahora se pintan siempre.
- Prueba: `test_picos_barra_944`. Detalle: `docs/PARCHE_944_PICOS_BARRA.md`.

<!-- SOMA_943_PRIVADO_SEGURO -->
### Entrar en modo privado sin memoria ya no borra las cookies normales (943)
- Si no había memoria para guardar aparte las cookies o el almacenamiento normales, se entraba igual en privado y se perdían al
  salir (las sesiones iniciadas en las webs). Ahora, sin la copia entera, no se entra y no se toca nada.
- Prueba: `test_privado_831` (3 comprobaciones nuevas). Detalle: `docs/PARCHE_943_PRIVADO_SEGURO.md`.

<!-- SOMA_942_PRIVADO_CERRADAS -->
### Las pestañas cerradas en privado no sobreviven al modo privado (942)
- El modo privado compartía con el normal la lista de 10 pestañas cerradas (Ctrl+Mayús+T). Con la lista llena, una privada echaba
  a una normal y, al salir, alguna privada seguía ahí y se podía reabrir. Ahora cada modo tiene su lista: al salir se tiran todas
  las privadas y vuelven las normales tal cual.
- Prueba: `test_privado_cerradas_942`. Detalle: `docs/PARCHE_942_PRIVADO_CERRADAS.md`.

<!-- SOMA_941_REEMPLAZO_SEGURO -->
### Reemplazar un archivo nunca pierde el original (941)
- Al pegar encima de otro archivo y elegir «Reemplazar», el original se borraba antes de poner el nuevo. En RamFS y en los
  pendrives FAT, donde no se puede renombrar, eso fallaba siempre: el original se perdía y el nuevo se quedaba como
  `.~nombre.soma-tmp`. Ahora el viejo se aparta (o se copia aparte) y solo se borra cuando el nuevo está en su sitio; si algo
  falla, vuelve.
- Los nombres temporales ya no borran un archivo que existiera con ese nombre: se busca uno libre.
- Prueba: `test_fop_762` (sección 17). Detalle: `docs/PARCHE_941_REEMPLAZO_SEGURO.md`.

<!-- SOMA_940_KPTI -->
### KPTI: el núcleo fuera de las tablas de los procesos, contra Meltdown (940)
- Cada proceso tiene dos PML4: la del núcleo y una de usuario que solo tiene su región y lo imprescindible para entrar y salir del
  núcleo (código de entrada, GDT, IDT, TSS, pilas IST y una pila trampolín por núcleo). En ring 3 el resto del núcleo no está
  mapeado: Meltdown (CVE-2017-5754) no puede leerlo, tampoco en el T480s.
- Se enciende sola en las CPU Intel con el fallo; `soma.kpti=off` la quita y `soma.kpti=on` la fuerza. Antes de encenderla
  comprueba en un espacio de prueba que la vista de usuario no ve el núcleo. Cuesta dos vaciados de TLB por entrada al núcleo
  (sin PCID todavía).
- `sbx-check`, `sbx-check-np`, `soak-check` y los escenarios SMEP/SMAP de `fault-check` arrancan ahora con una CPU Intel y
  exigen `KPTI: activa`. Pruebas: `test_kpti_940` (C y Python). Detalle: `docs/PARCHE_940_KPTI.md`.

<!-- SOMA_939_CI_RAPIDA -->
### GitHub pasa las pruebas en paralelo y dice qué ha fallado (939)
- `make ci-rapido`: las mismas pruebas que `make ci` (STRICT=1 y la auditoría), en paralelo y con la caché de compilación. GitHub
  lo usa en Ubuntu y en el Mac. Aquí, con 2 núcleos, 36 minutos en vez de unas 2 h 30 min.
- De cada fallo de verdad sale el final de su registro y, en GitHub, una anotación con la prueba y su primera línea de error, que
  se ve en el resumen de la ejecución sin iniciar sesión. Si la herramienta no puede ir, se repite en serie con `make ci`.
- Prueba: `test_ci_rapida_939`. Detalle: `docs/PARCHE_939_CI_RAPIDA.md`.

<!-- SOMA_938_BARRA_ESCONDIDA -->
### La barra se esconde como el dock; el panel tapa el botón de SOMA; los cajones cuelgan del borde (938)
- Las ventanas tienen toda la pantalla (maximizar = pantalla entera). Cada solapa de la barra (SOMA, lo abierto, el estado) se
  mete en el borde cuando una ventana le tapa el sitio, como el dock de abajo, y deja una pestaña; el ratón en el borde o sobre la
  pestaña la saca por encima de la ventana, y con el dedo basta tocar cerca del borde. `escritorio barra fija|auto` (línea
  `BARRAMODO fija` en `/etc/escritorio.conf`) elige entre la barra fija de antes y la que se esconde.
- El panel de SOMA sale del borde de la pantalla y tapa el botón de SOMA. Ajustes, el Calendario y el Monitor cuelgan del borde de
  la pantalla con una banda del color de la barra (antes, de una franja que ya no existía).
- Prueba: `test_barra_escondida_938`. Detalle: `docs/PARCHE_938_BARRA_ESCONDIDA.md`.

<!-- SOMA_937_GITHUB_VERDE -->
### Las pruebas del anfitrión de GitHub, otra vez en verde (937)
- Desde el 863, GitHub salía en rojo en las pruebas del anfitrión (`make ci`); compilar y arrancar iban bien. En el Mac,
  `test_arc_460` pedía al `7z` de allí una contraseña con «ñ» que no convierte como el de Linux: ahora 7-Zip tiene que leer
  siempre nuestro AES con una clave ASCII, y la de la «ñ» se le pasa en UTF-8 (en el Mac, si aun así falla, es un aviso). Con
  gcc 15, `test_ayuda_maquina_294` no compilaba (`fb_damage` sin declarar). `test_stubs_fb_916` dice por qué falla (en el 926
  salía «0 fallos» con error). Nuevo `tools/pruebas_sintaxis.py`: compila las 414 órdenes de las pruebas con gcc 15 en menos
  de un minuto, y `github_check.py` lo pasa en cada parche. Prueba: `test_github_verde_937`. Detalle:
  `docs/PARCHE_937_GITHUB_VERDE.md`.

<!-- SOMA_936_CACHE_ATOMICA -->
### La cache de las pruebas no sirve ejecutables vacios (936)
- Las cuatro pruebas de vídeo hacen el mismo ejecutable; en paralelo, `tools/cc_cache.py` podía guardar uno vacío (el que la otra
  acababa de vaciar al enlazar) y servirlo desde entonces: «Exec format error» en cada `make test-rapido`. Ahora se compila a una
  salida propia que se pone en su sitio de una vez, y una salida vacía ni se guarda ni se sirve. Prueba: `test_cc_atomica_936`.
  Detalle: `docs/PARCHE_936_CACHE_ATOMICA.md`.

<!-- SOMA_935_ODT_COMENTARIOS -->
### Los comentarios también en ODT (935)
- Los del Procesador de textos (934) se guardan y se leen en `.odt` como LibreOffice: `office:annotation` (autor, fecha y texto)
  donde empieza el tramo, `office:annotation-end` donde acaba y, si está resuelto, `loext:resolved`. Los de un punto (sin fin)
  van sobre la palabra de detrás. Prueba: `test_odt_comentarios_935`. Detalle: `docs/PARCHE_935_ODT_COMENTARIOS.md`.

<!-- SOMA_934_COMENTARIOS -->
### Comentarios en el Procesador de textos (934)
- Se elige el texto y **Comentario** (o el botón derecho): lo comentado en amarillo y, a la derecha de la página, un globo a su
  altura con autor, fecha y texto; el activo con Editar, Resolver y Borrar. Los resueltos quedan en una línea gris. Se guardan en
  `.sdoc` («SOMA-DOC 9») y en Word (`comments.xml` y, el resuelto, `commentsExtended.xml`), y se leen los de Word y LibreOffice.
  `textos comentarios` los lista. Prueba: `test_comentarios_934`. Detalle: `docs/PARCHE_934_COMENTARIOS.md`.

<!-- SOMA_933_COPIAS_QUIETAS -->
### github_check ya no recompila todo en cada ejecución (933)
- `size-check` y `boot-smoke` iban sin `WERROR=1`, cambiaban las opciones guardadas (`build/<arch>/.cflags`) y la vez siguiente
  cada compilador recompilaba x86_64 y aarch64 enteros (~26 de los ~40 min). Ahora sin cambios cada compilación tarda segundos.
  Y sus copias del árbol se ponen al día por contenido, no por fecha (un clon nuevo o un cambio de rama no lo recompila todo).
  Fuera de él, `make test`, `make test-rapido` y `make ci` ya no tocan esas opciones: el `make WERROR=1` siguiente, de 2 min a 5 s.
  Prueba: `test_copias_933`. Detalle: `docs/PARCHE_933_COPIAS_QUIETAS.md`.

<!-- SOMA_932_RECIENTES -->
### Recientes en el cuadro de abrir y guardar (932)
- El primer sitio del cuadro común enseña lo último abierto o guardado con él, en cualquier aplicación (solo lo que esa
  aplicación sabe abrir y que sigue existiendo). Al guardar, uno de ellos lleva a su carpeta con su nombre. Se guarda en
  `/etc/recientes.conf`. Prueba: `test_selector_932`. Detalle: `docs/PARCHE_932_RECIENTES.md`.

<!-- SOMA_931_CONSOLAS_COMPLETA -->
### Consolas a pantalla completa de verdad (931)
- Solo el juego, sin barras ni ventana: F11, el botón de la barra, doble clic en la imagen, `megadrive completa` o el jugador
  («en pantalla completa»). El mando sigue igual, el menú de pausa sale encima, y Esc, F11 o doble clic vuelven a la ventana.
  Prueba: `test_consolas_931`. Detalle: `docs/PARCHE_931_CONSOLAS_COMPLETA.md`.

<!-- SOMA_930_GRABADORA -->
### La Grabadora abre y guarda con el cuadro común, y el cuadro se mueve (930)
- Guardar pregunta dónde y con qué nombre (propone Audio y el siguiente «grab_N.wav»); Abrir (botón, O o Ctrl+O) abre cualquier
  .wav. El cuadro de abrir y guardar se arrastra por su cabecera en todas las aplicaciones. Prueba: `test_grabadora_930`.
  Detalle: `docs/PARCHE_930_GRABADORA.md`.

<!-- SOMA_929_TRANSICION -->
### Del logo de arranque al escritorio, fundido (929)
- El logo ya no desaparece de golpe: el escritorio prepara detrás lo que toca (la bienvenida, la contraseña o el escritorio) y
  el logo se funde con ello en 0,7 s, una vez por arranque. Prueba: `test_transicion_929`. Detalle: `docs/PARCHE_929_TRANSICION.md`.

<!-- SOMA_928_RUEDA_UNICA -->
### La rueda y el dedo, en el mismo sentido en todas partes (928)
- Noticias, Wikipedia y otras diez aplicaciones (Agentes, Programar, Red, Presentaciones, Memoria, Monitor, PDF, Maquetador,
  Montaje y Ajustes) desplazaban al revés que el navegador, también con el dedo en la pantalla táctil. Ahora todas como el
  navegador. Prueba: `test_rueda_928`. Detalle: `docs/PARCHE_928_RUEDA_UNICA.md`.

<!-- SOMA_927_TEMA_BARRA -->
### La barra y los iconos con el tema claro (927)
- Con el tema claro, entre las piezas de la barra salía una franja negra, y la cámara de las capturas apenas se veía (su cuerpo
  se pintaba sin el tema). Ahora el fondo de la barra y los rellenos de todos los iconos siguen el tema, como las líneas.
  Prueba: `test_tema_barra_927`. Detalle: `docs/PARCHE_927_TEMA_BARRA.md`.

<!-- SOMA_926_SELECTOR -->
### Un solo cuadro de abrir y guardar (926)
- Bloc de notas, Procesador de textos, Hoja de cálculo, Partituras, Modelado 3D, Compresor y VPN abren y guardan con el mismo
  cuadro: los sitios a la izquierda (Mi unidad, sus carpetas y los USB), la ruta en migas, la lista con carpetas primero y solo
  lo que la aplicación sabe abrir, el nombre al guardar (con su extensión), «Nueva carpeta» y una pregunta antes de reemplazar.
  Con ratón, rueda o teclado. Antes había que escribir la ruta. Pruebas: `test_selector_926`, `tests/prueba_selector_926.py`.
  Detalle: `docs/PARCHE_926_SELECTOR.md`.

<!-- SOMA_925_PANEL_SALUDO -->
### El panel empieza con el saludo (925)
- Fuera del panel el orbe con «SOMA / lista para ayudarte» (ya está en el botón de la barra, justo encima); en su sitio,
  «Hola. ¿Qué quieres hacer?», y el campo y las categorías suben. Detalle: `docs/PARCHE_925_PANEL_SALUDO.md`.

<!-- SOMA_924_INSTANCIAS -->
### Abrir más ventanas desde los docks (924)
- En el dock de arriba, la vista previa de una aplicación termina con una tarjeta «Nueva» que abre otra ventana. En el de abajo,
  un clic en un lanzador con su ventana ya delante abre otra. Para Terminal, Bloc de notas, Imágenes, PDF, Archivos, Paint y
  Programar. Prueba: `tests/prueba_instancias_924.py`. Detalle: `docs/PARCHE_924_INSTANCIAS.md`.

<!-- SOMA_923_SPLASH -->
### El logo de SOMA al arrancar; el menú de GRUB, con la tecla m (923)
- Nada más salir de la BIOS, el logo de SOMA (el orbe y «SOMA»), y sigue hasta el escritorio: GRUB lo pone antes de nada y el
  núcleo lo repinta igual, sin saltos ni texto. El menú de GRUB ya no sale solo: con la tecla m (o Esc) en los 2 primeros
  segundos. La terminal del menú, un pánico o `soma.texto` enseñan el texto de siempre. Prueba: `test_splash_923`.
  Detalle: `docs/PARCHE_923_SPLASH.md`.

<!-- SOMA_922_Z80_VENTANA -->
### Sonido en el Spider-Man del 32X (922)
- Los juegos de 32X con el controlador de sonido estándar de Sega (el Spider-Man, entre otros) leen la música desde el Z80 por el
  cartucho del 32X y hablan con los SH-2 por sus registros. El Z80 iba directo a la Mega Drive: leía 0xFF y lo que escribía se
  perdía, así que no sonaba nada. Ahora usa el mapa del 32X (y el del Mega-CD). Prueba: `test_32x_922`.
  Detalle: `docs/PARCHE_922_Z80_VENTANA.md`.

<!-- SOMA_921_BARRA_FLOTANTE -->
### La barra, en tres piezas flotantes (921)
- La barra de arriba ya no es una franja entera: SOMA es un botón aparte en la esquina izquierda (el orbe, «SOMA» y «lista para
  ayudarte», como la cabecera del panel), lo abierto va en un dock centrado con el estilo del dock de abajo, y el reloj, la red,
  los avisos y demás quedan en una solapa en la derecha. Las tres con la forma de etiqueta de los cajones; entre ellas, el fondo.
- Funciona igual que antes: el panel, las miniaturas al pasar el ratón, el apilado por programa, el menú del clic derecho y «+N».
  Prueba: `test_hz_barra_921`. Detalle: `docs/PARCHE_921_BARRA_FLOTANTE.md`.

<!-- SOMA_920_32X_DATOS -->
### Más datos del 32X en emulacion.txt (920)
- Para el Spider-Man del 32X (recuadros azules, sin fondo y sin sonido): `emulacion.txt` dice ahora lo que el juego escribe en el
  PWM (cuántas muestras, de cuánto a cuánto, cuántas cambian), el sonido que sale del PWM y de la Mega Drive, y cómo se mezcla la
  imagen (líneas por modo, PRI, puntos del 32X sobre el fondo, delante por prioridad o de la Mega Drive, y los del color 0).
  Detalle: `docs/PARCHE_920_32X_DATOS.md`.

<!-- SOMA_919_OBJETOS -->
### Las pruebas rápidas ya no recompilan los emuladores en cada prueba (919)
- 52 pruebas compilaban las mismas ~55 fuentes de los emuladores con ASan; tocar un núcleo las recompilaba enteras en cada una.
  `tools/cc_cache.py` compila ahora cada fuente a su objeto, compartido entre pruebas (la clave: compilador, banderas sin los `-I`
  y las cabeceras que de verdad lee), y enlaza. Con un núcleo tocado, seis pruebas de consolas pasan de 144 s a 3 s de compilar.
- La cache se poda sola (4000 objetos). `SOMA_SIN_OBJETOS=1` vuelve a lo de antes. Prueba: `test_cc_objetos_919`.
  Detalle: `docs/PARCHE_919_OBJETOS.md`.

<!-- SOMA_918_FUZZ_COBERTURA -->
### Qué se prueba al azar de lo que llega de fuera (918)
- Revisada la cobertura (USB, HID, táctil, memorias USB, NVMe, red por USB, exFAT/NTFS/ext4/FAT, comprimidos, consolas, web):
  casi todo estaba. Se añaden los dos huecos: el aviso de enlace de RNDIS (908) en `test_usbnet_171` y 200 000 fotogramas al azar
  de la pantalla táctil en `test_tactil_910`. Mapa completo en `docs/PARCHE_918_FUZZ_COBERTURA.md`.

<!-- SOMA_917_PARTIDAS_SEGURAS -->
### Ninguna partida guardada puede tocar un puntero ni colgar la consola (917)
- Barrido nuevo de las partidas de las 21 consolas (`make fuzz-partidas`, `tools/fuzz_partidas.py`): valores extremos en cada 4
  bytes, cargar y jugar, con ASan y UBSan. Salieron cinco fallos y quedan arreglados:
  - Neo Geo y Mega CD: los punteros del rastreo de la 68000 (896) venían de la partida (escribir y llamar donde dijera el archivo);
  - Atari 2600: el límite de los bancos daba la vuelta y se leía fuera de la ROM;
  - Lynx, Neo Geo Pocket y 32X: relojes y restos enormes que dejaban la consola en un bucle sin fin.
- `make fuzz-archivos` prueba también el Amstrad CPC y el Commodore 64. Cada arreglo, con su partida manipulada en la prueba de
  su consola. Detalle: `docs/PARCHE_917_PARTIDAS_SEGURAS.md`.

<!-- SOMA_916_STUBS_FB -->
### Las funciones del framebuffer que no pintan, una vez para todas las pruebas (916)
- `fb_damage` (que estaba copiada en 28 pruebas) y las de la pantalla de verdad y el barrido (`fb_hw_*`, `fb_get_info`,
  `fb_medida_*`, `fb_juego_cuadro`, `fb_linea_fisica`) van en `tests/stubs_fb_nada.c`, que enlazan esas 28 pruebas. Una función
  nueva de `fb.h` que no pinta se añade ahí y ya no rompe varias pruebas a la vez. `test_stubs_fb_916` vigila que ninguna la
  vuelva a definir. Detalle: `docs/PARCHE_916_STUBS_FB.md`.

<!-- SOMA_915_RECORRIDO_TOPE -->
### Las partidas del recorrido ya no llenan la memoria de archivos (915)
- Eran hasta 32 por juego y nadie las borraba; la memoria de archivos de SOMA tiene 256 entradas. Ahora solo se guardan las de
  los 3 últimos juegos (`/etc/recorrido.lst`): al empezar con otro, se borran las del que lleva más tiempo sin jugarse. Si aun así
  la memoria de archivos está casi llena (3/4), se borran las de los demás y, si no basta, esa partida no se guarda.
- Tus partidas (`.e0`-`.e9`) y la memoria del cartucho nunca se tocan. `megadrive recorrido` dice cuántas se borraron o no se
  guardaron. Pruebas en `test_mdapp_372`. Detalle: `docs/PARCHE_915_RECORRIDO_TOPE.md`.

<!-- SOMA_914_MEDIR_VISTOS -->
### megadrive medir ya no marca tirones que no se ven (914)
- Con el barrido leído (el T480s), el escritorio espera al retrazado para enseñar cada cuadro, así que la hora a la que recoge un
  cuadro no es la hora a la que se ve, y la línea «entre cuadros que llegan a la ventana» marcaba cientos de tirones que no se
  veían. Ahora se llama «entre cuadros que recoge el escritorio», sin contar tirones, y remite a la de los retrazados
  («cuadros nuevos del juego en pantalla»), que es la que dice lo que se ve. Sin barrido (QEMU), igual que antes.
  Prueba en `test_emu_medida_759`. Detalle: `docs/PARCHE_914_MEDIR_VISTOS.md`.

<!-- SOMA_913_CONF_GUARDA -->
### Agrupar, vista previa, atar y recorrido se guardan al reiniciar (913)
- `escritorio agrupar off` y `escritorio vista previa off` se guardan en `/etc/escritorio.conf` (líneas `AGRUPAR off`,
  `VISTAPREVIA off`); `megadrive atar` y `megadrive recorrido`, en `/etc/consolas.conf` (`ATAR 0|1`, `RECORRIDO 0|1`).
- Las órdenes de Consolas leen antes lo guardado: `megadrive imagen`, `neogeo`, `atar` o `recorrido` con la ventana sin abrir
  ya no borran el modo de imagen ni el de la Neo Geo. Pruebas en `test_mdapp_372`. Detalle: `docs/PARCHE_913_CONF_GUARDA.md`.

<!-- SOMA_912_PRUEBAS_QUIETAS -->
### Las pruebas que fallaban a ratos con la máquina cargada (912)
- `fault-check` repite una vez un escenario si solo falla algo de reloj: los dos `ticker` de exec-elf que no llegan a turnarse
  (el segundo `exec` tarda en llegar por la consola serie) o huecos de audio del reproductor (media, media GUI, vídeo). Un fallo
  de verdad no se repite, y si al repetir falla otra vez, falla.
- `test_vplay_252`: dos pasadas a la vez (test-rapido y github_check) compilaban y generaban los vídeos en la misma carpeta y una
  leía lo de la otra a medias. Ahora una pasada cada vez (cerrojo) y los `.o`, el ejecutable y los vídeos se escriben aparte y se
  renombran. Prueba: `test_pruebas_quietas_912`. Detalle: `docs/PARCHE_912_PRUEBAS_QUIETAS.md`.

<!-- SOMA_911_APLICAR_CONTENIDO -->
### aplicarparches.py decide por el contenido de cada parche y ya no borra nada (911)
- Un parche se da por aplicado solo si su contenido ya está (mismo `git patch-id` que un commit, o el cambio ya está en el código),
  no porque su número salga en un commit: así se quedó sin aplicar la corrección del 896 y falló la CI. Con el mismo número y
  otro contenido avisa «MISMO NÚMERO, CONTENIDO DISTINTO» y lo aplica como un commit más.
- Los `.patch` tratados (aplicados o saltados) se guardan en `.git/soma_parches/` en vez de borrarse. Prueba: `test_aplicar_911`.
  Detalle: `docs/PARCHE_911_APLICAR_CONTENIDO.md`.

<!-- SOMA_910_TACTIL_DESLIZA -->
### Desplazar con un dedo en la pantalla táctil, como en un iPad (910)
- Dentro de Archivos, el navegador, Consolas (fuera del juego), la Hoja, Documentos, Wikipedia, Correo, la Terminal y las demás
  ventanas que se leen deslizando, arrastrar un dedo desplaza el contenido pegado al dedo, arriba, abajo y a los lados (la Hoja
  mueve columnas; el navegador va píxel a píxel). Al soltar con velocidad sigue solo y frena; un toque lo para sin hacer clic.
- Mantener 0,6 s y soltar es clic derecho; mantener 0,6 s y arrastrar es el arrastre de antes (seleccionar, llevar archivos).
  La barra de título, los bordes, la barra de desplazamiento, Paint, Modelado, Montaje, el juego... siguen igual. El ratón no cambia.
- `tactil deslizar on|off` (se guarda en `/etc/escritorio.conf`); `tactil` cuenta los deslizamientos. Pruebas: `test_tactil_910`
  y `tests/prueba_tactil_910.py` (QEMU). Detalle: `docs/PARCHE_910_TACTIL_DESLIZA.md`.

<!-- SOMA_909_BARRA_GRUPOS -->
### La barra junta las ventanas de la misma aplicación y enseña una vista previa (909)
- Varias Terminales (o Blocs, o Visores...) van en una ficha con cuántas son; un clic pone delante la última o, si ya está delante,
  la siguiente. Con el ratón quieto sobre una ficha, sus ventanas en miniatura; un clic en una la pone delante. Miniaturas pequeñas,
  tomadas de la pantalla sin copiarla o de la copia que ya guarda el escritorio. `escritorio agrupar on|off`, `escritorio vista
  previa on|off`. Ver `docs/PARCHE_909_BARRA_GRUPOS.md`.

<!-- SOMA_908_ISSUES -->
### El móvil por USB: el anclaje se detecta sin desenchufar y usb0 no se queda «sin conexión» (908, issues #5 y #6)
- Pasar el móvil a anclaje de USB con el cable puesto ya se detecta (el bit CSC de los puertos y C_PORT_CONNECTION de los hubs).
- RNDIS ya no deja usb0 sin enlace porque Android diga «desconectado» al empezar, y atiende sus avisos de enlace.
  Ver `docs/PARCHE_908_ISSUES.md`.

<!-- SOMA_907_DECO_RECORRIDO -->
### El Deconstructor usa tus partidas: salen las fases a las que llegaste (907)
- Jugando él solo no pasaba de la primera pantalla. Ahora Consolas guarda una partida cada 45 s de juego de la Mega Drive (las 32
  últimas) y, al deconstruir, el Deconstructor juega 15 s desde cada una y desde tus ranuras: los personajes, los gráficos y el código
  de esas fases salen en la carpeta. `megadrive recorrido on|off`. Ver `docs/PARCHE_907_DECO_RECORRIDO.md`.

<!-- SOMA_906_32X_JUEGOS -->
### 32X: ROMs sin «SEGA 32X», el sonido PWM sin saturar y `emulacion.txt` (906)
- Las ROMs de 32X que dicen «SEGA GENESIS» en la cabecera se reconocen por su arranque en 0x3F0; la salida PWM quita la continua como
  el condensador de la consola (un PWM quieto lejos del centro saturaba el sonido: pitido o sonido roto); la DMA de los SH-2 con TCR a 0
  ya no se corta en la primera transferencia; y el Deconstructor escribe `emulacion.txt` con lo que vio el emulador para encontrar
  los fallos de cada juego. Ver `docs/PARCHE_906_32X_JUEGOS.md`.

<!-- SOMA_905_ATAR_RETRAZADO -->
### Un cuadro de la consola por cada retrazado de la pantalla (905)
- Con el barrido leído, el ThinkPad no tenía desgarros: el scroll a trompicones era el ritmo (cuadros repetidos y perdidos porque la
  consola iba por su reloj y el panel por el suyo). Ahora, si la consola va casi a la frecuencia del panel (Mega Drive, NES, Super
  Nintendo...), cada cuadro empieza cuando el barrido pasa por la imagen y sale en su retrazado; el sonido absorbe la diferencia.
  `megadrive atar off` vuelve al reloj. `megadrive medir` cuenta los cuadros atados y las vueltas del escritorio, y ya no confunde
  con repetidos los cuadros copiados por encima de la imagen. Ver `docs/PARCHE_905_ATAR_RETRAZADO.md`.

<!-- SOMA_904_LEER_BARRIDO -->
### El barrido de la pantalla se busca aunque `PIPECONF` no marque ninguna tubería, y `pantalla barrido` vuelca los registros (904)
- El 903 midió en el ThinkPad: «ninguna tuberia activa». El volcado sin desgarro del 885 no se había usado nunca en ese portátil.
  Ahora, si ninguna tubería se marca activa, se elige la línea `PIPEDSL` que se mueve; se vuelve a probar al empezar a jugar; y
  `pantalla barrido [reintenta]` enseña la gráfica, la energía de la pantalla y los registros de las tres tuberías.
  Ver `docs/PARCHE_904_LEER_BARRIDO.md`.

<!-- SOMA_903_MEDIR_VOLCADO -->
### `megadrive medir` cuenta el volcado: desgarros, cuadros repetidos y perdidos, y el escalado (903)
- Primer paso para arreglar los saltos a pantalla grande y las franjas desfasadas en los scrolls: antes de tocar nada, medir cuál de las
  causas sospechadas pesa en el ThinkPad. El informe añade la frecuencia real del panel, cada copia a la pantalla (cuánto tarda, dónde
  estaba el barrido, margen antes de que la alcance), los desgarros posibles, cuántos cuadros del juego caen a un retrazado cada uno,
  repetidos o perdidos, el tamaño de la imagen, si el segundo escalado es entero y cuánto cuesta pintarla. No cambia cómo se ve nada.
  Ver `docs/PARCHE_903_MEDIR_VOLCADO.md`.

<!-- SOMA_902_DECO_SONIDO_RUTINA -->
### Prueba de sonido con controladores que piden la canción por su dirección (902)
- Algunos controladores (Echo, el de los juegos de Sik) no piden la canción con un número sino con su dirección. El Deconstructor
  apunta qué rutinas piden cosas al Z80, las llama con cada dirección que dicen las tablas de la ROM y graba lo que suena, en VGM y WAV.
- Con Dragon's Castle salen sus 16 efectos, los mismos que en su código fuente (antes, ninguno). Ver
  `docs/PARCHE_902_DECO_SONIDO_RUTINA.md`.

<!-- SOMA_901_DECO_IPS -->
### El mod como parche IPS, para compartirlo sin la ROM (901)
- Al deconstruir, la carpeta guarda la ROM de partida (`original.bin`). Al reconstruir con cambios sale también `mod.ips`, el parche
  IPS de siempre, que se aplica con cualquier programa de parches. Vale para todas las consolas del Deconstructor.
- El mod de prueba de Dragon's Castle es un `mod.ips` de 4 KB. Ver `docs/PARCHE_901_DECO_IPS.md`.

<!-- SOMA_900_DECO_PERSONAJES -->
### Una hoja por personaje con todos sus cuadros (900)
- El Deconstructor sigue a cada objeto de una foto a la siguiente (mismo sitio, paleta y tamaño). Los cuadros de un personaje (y de
  otros iguales) van juntos en `personajes/personaje_NN.png`, sin los cuadros de fundido. Se editan como los sprites y
  «Reconstruir» lleva lo cambiado a su tile de la ROM.
- Los sprites que se tocan solo se juntan si tienen la misma paleta: un texto que pasa por encima ya no se pega al personaje.
  Ver `docs/PARCHE_900_DECO_PERSONAJES.md`.

<!-- SOMA_899_DECO_SLZ -->
### Gráficos en SLZ: el Deconstructor los reconoce y los vuelve a comprimir (899)
- SLZ es la compresión de los juegos de Sik (Dragon's Castle, Miniplanets...). Un trozo leído con la rutina del juego es SLZ si
  descomprimirlo como SLZ da lo mismo que la rutina. Entonces un dibujo cambiado se vuelve a comprimir al montar; si no cabe, se dice.
- El compresor gana a la herramienta original en los 33 archivos de los dos juegos. Un mod de prueba con Dragon's Castle (los
  enemigos en espejo) sale en la ROM nueva, y la rutina del propio juego lo descomprime bien.
  Ver `docs/PARCHE_899_DECO_SLZ.md`.

<!-- SOMA_898_DECO_TABLAS -->
### El Deconstructor lee la compresión propia de cada juego con el código del juego (898)
- Para cada trozo comprimido que se vio descomprimir, busca la rutina del juego que lo leyó y la vuelve a llamar en una copia de la
  consola. Con esa receta lee también los trozos que dicen las tablas de la ROM y el código: fases, personajes y fondos que no se
  vieron al jugar. Salen como `tiles/juego_*.png`, y lo que no son gráficos como `datos/juego_*.bin`.
- Con Dragon's Castle y Miniplanets (libres), lo que sale coincide byte a byte con los gráficos sin comprimir de su código fuente.
  La carpeta sigue dando la misma ROM; un dibujo cambiado aún no se puede montar con esa compresión (el siguiente parche).
  Ver `docs/PARCHE_898_DECO_TABLAS.md`.

<!-- SOMA_897_VIDEO_ENTERO -->
### Los vídeos grabados de la pantalla se reproducen enteros (897)
- El reproductor se colgaba a mitad de una grabación de la pantalla. Tras un rato sin sonido, el grabador dejaba todo el sonido de
  ese rato al final del archivo, lejos de su imagen, y con el anillo de 8 MiB la imagen y el sonido se esperaban el uno al otro.
- El reproductor trae aparte (a un búfer de 2 MiB) el sonido que está lejos de la imagen: también se ven enteras las grabaciones
  ya hechas y cualquier MP4 mal intercalado. El grabador escribe el silencio mientras graba. Una lectura que falla un momento se
  reintenta en lugar de dejar el vídeo sin datos.
- `tests/test_vplay_252.py` prueba una grabación con el sonido al final y otra con el sonido 12 s tarde (`tests/mp4_intercala_897.py`).
  Ver `docs/PARCHE_897_VIDEO_ENTERO.md`.

<!-- SOMA_896_DECO_ORIGEN -->
### El Deconstructor rastrea de dónde de la ROM sale cada byte que llega a la pantalla (896)
- Cada byte de la RAM, la VRAM, la CRAM y los registros de la 68000 lleva la dirección de la ROM de la que salió (las copias la
  conservan; lo descomprimido se queda con la del trozo que se leía). Los tiles sueltos tal cual ya salen editables, y los de una
  compresión desconocida se apuntan con su trozo de la ROM (`tiles/origen.txt`). `juego.txt` dice cuánto de la ROM queda
  identificado. Comprobado con Dragon's Castle (libre): sus 7 trozos SLZ, donde dice su código fuente.
<!-- SOMA_895_LISTA_32000 -->
### La lista de juegos llega a 32.000 ROM (895)
- Antes, 16.384 (las demás no salían, sin aviso); si no caben, ahora se dice. Comprobar si una ROM ya está va por un índice, y la
  lista guardada se escribe en un hilo aparte: con 20.000 ROM, el escritorio pasa de pararse 863 ms a 190 ms (QEMU).
<!-- SOMA_894_BUSQUEDA_UNA -->
### La búsqueda de ROM la publica un solo hilo (894)
- Con Consolas abierta y buscando desde la Terminal, los dos hilos publicaban la misma lista a la vez y el sistema caía (con la
  búsqueda en segundos, coincidían). Ahora lo hace uno solo. Mientras se busca, la Juegoteca se rehace como mucho cada 4 s. En
  QEMU, 15.000 ROM en 25 carpetas se encuentran en 16,5 s.
<!-- SOMA_893_EXFAT_INDICE -->
### Buscar un nombre en una carpeta grande ya no la recorre (893)
- Cada carpeta en la que se busca tiene un índice de sus nombres (se rehace al crear o borrar). Con 3.000 ROM, cada una cuesta
  0,3 ms en vez de 46; una búsqueda de verdad de 3.000 ROM en QEMU, 2,5 s, sin que el escritorio pase de 100 ms por vuelta.
<!-- SOMA_892_EXFAT_BLOQUES -->
### exFAT lee las carpetas a bloques y las guarda en memoria (892)
- Las carpetas y la FAT de Mi unidad y de `/modelos` se leen a bloques de 32 KiB y se guardan (hasta 8 MiB por unidad). Buscar
  cada ROM pasa de 5.705 órdenes USB a 1; en QEMU, las 3.000 ROM de prueba de unos 20 minutos a unos 2, y un hilo interactivo
  espera como mucho 1,2 ms en vez de 553.
<!-- SOMA_891_CERROJO_TURNO -->
### El cerrojo pasa el turno: el escritorio no se queda esperando a la búsqueda de ROM (891)
- Al soltar un cerrojo, si alguien espera, pasa a él (el interactivo primero; quien lleva más de 200 ms, delante de todos) en vez
  de quedar libre para que quien lo soltó lo coja otra vez. En el ThinkPad el escritorio llegó a esperar 17,7 s; en QEMU, la
  espera media de un hilo interactivo durante la búsqueda baja de 290 a 45 ms.
<!-- SOMA_890_MEDIR_LECTURA -->
### Medir lo que cuesta leer del pendrive (890)
- `planificador lectura [carpeta] [archivos]` hace con una muestra de la carpeta de ROM lo mismo que «Buscar ROM» y dice lo que
  cuesta: lecturas USB por archivo, tiempo, lo que tardaría la carpeta entera, cuánto esperan el escritorio y los hilos
  interactivos y cuánto se tienen los cerrojos del pendrive. `planificador usb cuentas [cero]` da esas cuentas para medir una
  búsqueda de verdad. Aún no cambia cómo se lee: es la medida de partida (`docs/PARCHE_890_MEDIR_LECTURA.md`).
<!-- SOMA_889_DECO_MD_COMPRIMIDOS -->
### El Deconstructor saca todos los gráficos de la Mega Drive, también los comprimidos (889)
- Busca por toda la ROM los gráficos comprimidos con Nemesis (los de Sonic) y Kosinski y los saca descomprimidos
  (`tiles/nem_*.png`, `tiles/kos_*.png`). Se editan: al reconstruir, si el dibujo cambió se vuelve a comprimir donde estaba.
  Las tablas de la VRAM ya no se cuelan como tiles vistos. `tools/datos.py` ya abre el pendrive en macOS.
<!-- SOMA_888_DISCO_TARDE -->
### El portátil ya no olvida la configuración al arrancar (888)
- Si un hilo pedía un archivo mientras el arranque aún esperaba al pendrive, el VFS se iniciaba sin disco, con los archivos de
  fábrica, y no leía DATOS (salía el asistente de primeros pasos); al guardar, pisaba la configuración. Ahora ese VFS es
  provisional: no escribe en el disco y, al tener el disco, se carga el de verdad.
<!-- SOMA_887_DECO_MUSICA -->
### El Deconstructor saca toda la música (Mega Drive): una prueba de sonido automática (887)
- Encuentra el buzón donde el juego pide las canciones al controlador de sonido y, desde justo antes de la primera petición, pide
  los números del 1 al 255 uno a uno. Cada canción o efecto distinto sale en `musica/prueba_XX.vgm` (entero, hasta 60 s) y en un
  WAV de muestra, con `prueba_de_sonido.txt`. Antes solo salía lo que sonaba en los 30 s jugados.
<!-- SOMA_886_GRABAR_60 -->
### Grabar a 60 fps mientras se juega, sin frenar la partida (886)
- La grabación en H.264 se codifica en uno o dos núcleos reservados, no en el núcleo 0. Con una partida en marcha se graba a 60
  tramas/s, capturando cada cuadro del juego tras su volcado. `captura fps` llega a 60.
- En QEMU: la consola pasa de 37 a 47 cuadros/s mientras se graba, y la grabación de 28,7 a 43,3 tramas/s.
<!-- SOMA_885_SIN_DESGARRO -->
### Los emuladores sin desgarro: el volcado espera al barrido de la pantalla (885)
- Con la gráfica Intel, mientras se juega, el volcado espera a que el panel no esté barriendo las líneas que se copian
  (`PIPEDSL`). Se acaba la franja que se refrescaba a destiempo en los desplazamientos. `soma.barrido=off` lo desactiva.
<!-- SOMA_884_NEOGEO_ZIP -->
### Los juegos de Neo Geo en .zip ya no salen como de MSX (884)
- Se reconocen por los nombres de todos sus archivos, no solo del primero: con un texto delante o chips como `kof98_p1.rom`,
  la consola salía de la extensión de dentro (`.rom` → MSX, `.bin` → Mega Drive). Los nombres de chip admiten `_`.
<!-- SOMA_883_NP_LOCAL -->
### El núcleo propio respeta el filtro de llamadas del proceso (883)
- La hora y ceder se contestaban en el núcleo propio aunque el filtro del proceso no las permitiera. Ahora solo si las permite;
  si no, van al núcleo 0 y el filtro decide.
<!-- SOMA_882_DISCO_FLUIDO -->
### Escribir en el disco del sistema sin parar el escritorio (882)
- virtio-blk, NVMe y AHCI ceden la CPU mientras esperan al disco (NVMe y AHCI, con cerrojo nuevo). El VFS copia los archivos
  grandes a trozos.
- Escribir 16 MiB dejaba a un hilo interactivo hasta 242 ms sin CPU; ahora, 7–27 ms (QEMU). Orden nueva: `planificador disco`.
<!-- SOMA_881_PRUEBAS_ROBUSTAS -->
### Pruebas que no fallan por tener la máquina cargada (881)
- `cpu-matrix` reintenta la primera petición HTTP hasta 60 s. `prueba_nucleos_862` mide el reparto tres veces y cuenta el mayor.
<!-- SOMA_880_CI_NUCLEOS -->
### La CI prueba el núcleo propio, con 4 núcleos (880)
- `sbx test` con 4 núcleos o más repite las pruebas de hilos, TLB, plazo, fallos y llamadas prohibidas con el hilo principal en un
  núcleo propio. Hay un objetivo nuevo, `make sbx-check-np`, y un paso nuevo en la CI.
<!-- SOMA_879_ESTABILIDAD -->
### Bandeja de eventos USB más grande y base de FS bien anotada (879)
- La bandeja de eventos de xHCI pasa de 32 a 256 huecos y cuenta los que pierde: con el 868, una ráfaga podía echar la respuesta
  que esperaba una escritura del pendrive.
- `SYS_SOMA_FS` anota la base de FS que deja cargada: el siguiente proceso podía quedarse con la de otro.
<!-- SOMA_878_TLB_PROCESO -->
### Quitar páginas a un proceso con hilos en otros núcleos (878)
- `vmm_as_unmap` vacía la TLB de los núcleos secundarios que ejecutan hilos de ese proceso (IPI `0xF2`) antes de devolver el
  marco. Antes el hilo podía seguir usando un marco ya devuelto. Un hilo que no se detiene al morir el proceso deja su memoria sin
  liberar en vez de liberarla en uso. Prueba nueva en `sbx test`.
<!-- SOMA_877_LECTURA_UNICA -->
### Una sola lectura de lo que escribe el proceso aislado (877)
- Revisión de dobles lecturas de memoria compartida con procesos de ring 3. El tope del tamaño de la partida de los emuladores
  y el código de error de la IA se leían dos veces; ahora se leen una vez y se valida la copia.
<!-- SOMA_876_MARCO_LIMPIO -->
### Los marcos de la reserva alta, a cero antes de dárselos al proceso (876)
- Antes se borraban a través de la dirección de usuario ya mapeada, y otro hilo del proceso podía ver en ese instante lo que dejó
  otro proceso. Ahora se borran en una página de raspado del núcleo (solo supervisor, `vmm_as_map_nucleo`) y después se mapean.
  Ver `docs/PARCHE_876_MARCO_LIMPIO.md`.

<!-- SOMA_875_SIMD_LIMPIO -->
### Los hilos de cálculo empiezan con los registros SIMD limpios (875)
- Sin AVX2, un hilo de cálculo veía en xmm0–15 lo que dejó el hilo anterior de ese núcleo, que podía ser de otro proceso (`sbx
  test`: 16 de 16). Ahora cada hilo empieza con el estado inicial entero (`xrstor`/`fxrstor` desde una imagen limpia). Ver
  `docs/PARCHE_875_SIMD_LIMPIO.md`.

<!-- SOMA_874_PYTHON_NUCLEO -->
### Python en su propio núcleo (874)
- Python pide núcleo propio (`usermode_exec_caps_np`). En QEMU con 4 núcleos, el retraso máximo de un hilo interactivo con
  Python acaparando la CPU (`planificador prueba`) baja de 11 a 2 ms. Ver `docs/PARCHE_874_PYTHON_NUCLEO.md`.

<!-- SOMA_873_IA_NUCLEO -->
### La IA, la voz y JavaScript en su propio núcleo (873)
- La IA local, el reconocimiento de voz y `js` piden núcleo propio, como el navegador y el vídeo. La base de FS que fijan la IA y
  la voz se escribe en el secundario donde corren. Ver `docs/PARCHE_873_IA_NUCLEO.md`.

<!-- SOMA_872_VIDEO_NUCLEO -->
### El vídeo en su propio núcleo (872)
- El reproductor aislado pide núcleo propio, como el navegador. Las preguntas por sus hilos de cálculo (op 0 y op 3 de la llamada
  32) se contestan en el secundario. El intermediario del núcleo 0 tiene prioridad interactiva: antes, cada llamada esperaba a
  que el escritorio acabara su fotograma. Ver `docs/PARCHE_872_VIDEO_NUCLEO.md`.

<!-- SOMA_871_NUCLEO_PROPIO -->
### El navegador en su propio núcleo (871)
- Con 4 núcleos o más y núcleos físicos de sobra, el hilo principal del navegador aislado corre en un núcleo secundario entero
  para él. Sus llamadas al sistema (que allí dan #UD) las ejecuta en el núcleo 0 un intermediario, el hilo de siempre del
  proceso, con `usermode_syscall`. La hora y ceder se contestan en el secundario. Las páginas nuevas pedidas desde otro núcleo
  llegan de 16 en 16. El núcleo 0 queda para el escritorio. `soma.nucleo_propio=no` lo apaga y `cpus` lo cuenta. Ver
  `docs/PARCHE_871_NUCLEO_PROPIO.md`.

<!-- SOMA_870_MONTAJE_NUCLEOS -->
### Componer el montaje en varios núcleos, y páginas servidas al momento (870)
- Cada fotograma del montaje se compone por franjas de filas en todos los núcleos libres (`smp_parallel`), con el resultado
  idéntico píxel a píxel. En QEMU con 2 núcleos, exportar a 1080p pasa de 45,9 a 27,1 s.
- Un hilo de cálculo que pide una página avisa al núcleo 0 con una IPI (vector 67), y este la sirve en el acto si interrumpe al
  proceso en ring 3 (antes, hasta el siguiente tic). Ver `docs/PARCHE_870_MONTAJE_NUCLEOS.md`.

<!-- SOMA_869_GRABAR_NUCLEOS -->
### Grabar la pantalla y exportar vídeo en varios núcleos (869)
- El codificador H.264 parte cada trama en 8 cortes (slices) que se codifican a la vez: la grabación de pantalla los reparte con
  `smp_parallel` y la exportación del montaje (ring 3) con los hilos de cálculo. En QEMU con 2 núcleos, grabar a 1080p pasa de
  14–15 a 6 ms por trama, y exportar codifica en 16,5 s en lugar de 38,7. ffmpeg decodifica exactamente lo que espera el
  codificador, también con los cortes al revés. Ver `docs/PARCHE_869_GRABAR_NUCLEOS.md`.

<!-- SOMA_868_USB_FLUIDO -->
### Escribir en el pendrive sin parar el sistema (868)
- La espera de cada transferencia del almacenamiento USB cede la CPU al acabar la rodaja o al despertar un hilo interactivo (antes
  daba vueltas sin ceder y el escritorio se paraba mientras se grababa algo grande en el pendrive del sistema), y `msc_toma` espera
  al cerrojo en vez de fallar. Con 128 MiB escritos en Mi unidad, el retraso máximo de un hilo interactivo baja de 1110 ms a 19 ms
  en QEMU. Medida nueva: `planificador usb [MiB]`. Ver `docs/PARCHE_868_USB_FLUIDO.md`.

<!-- SOMA_867_HILOS_MEMORIA -->
### Los hilos de cálculo pueden usar memoria nueva (867)
- Un hilo de cálculo (llamada 32) que toca una página bajo demanda aún sin marco ya no muere: el secundario la pide y espera, el
  núcleo 0 la sirve (en las llamadas al sistema del proceso, en la espera de op 2 y en el tic que lo interrumpe en ring 3) y el hilo
  reintenta la instrucción. Fuera de sus regiones, cae como antes. `cpus` cuenta las páginas servidas. `sbx test` lo prueba con
  hilos que llenan 12 MiB nuevos y con uno que escribe fuera de su montón; `sbx_check.py` arranca QEMU con 2 núcleos. Ver
  `docs/PARCHE_867_HILOS_MEMORIA.md`.

<!-- SOMA_866_VP9_SIMD -->
### El VP9 con SSE2, SSSE3 y AVX2 (866)
- libvpx se compila para x86_64 con sus rutinas de intrínsecos (transformada inversa SSE2/SSSE3/AVX2 y filtro de bloques
  SSE2/AVX2), elegidas al arrancar según la CPU, sin ensamblador ni herramientas nuevas: configuración en
  `third_party/libvpx/config/x86_64`. Misma imagen bit a bit; en el anfitrión, ×1,6 con AVX2 y un hilo. La interpolación sigue en C:
  sus versiones SIMD están en ensamblador nasm. Ver `docs/PARCHE_866_VP9_SIMD.md`.

<!-- SOMA_865_VP9_HILOS -->
### El VP9 en varios núcleos (865)
- El VP9 (YouTube) se decodifica por columnas de tiles y se filtra con hilos de cálculo en los núcleos secundarios: libvpx con
  `CONFIG_MULTITHREAD`, un `<pthread.h>` de ring 3 y una interfaz de trabajadores que lanza un hilo por encargo. Misma imagen bit a
  bit; ×1,3 con 2 núcleos en el anfitrión. Los trabajadores del filtro se esperan entre sí: un fotograma va con todos los hilos o
  con uno, según los núcleos libres. Ver `docs/PARCHE_865_VP9_HILOS.md`.

<!-- SOMA_864_VIDEO_HILOS -->
### El H.265 en varios núcleos (864)
- El reproductor aislado decodifica H.265 con el hilo principal y hasta dos hilos de cálculo en los núcleos secundarios
  (`ithread_*` sobre la llamada 32, memoria tocada de antemano, cerrojos de espera activa). Misma imagen bit a bit; en el
  anfitrión, ×1,3-1,6 con 2 núcleos. Si un hilo cae, el reproductor lo dice y termina en vez de colgarse. H.264 sigue con un hilo:
  los de libavc no aceleraban. Ver `docs/PARCHE_864_VIDEO_HILOS.md`.

<!-- SOMA_863_VIDEO_SIMD -->
### El vídeo con SSE4.2 y AVX2 (863)
- El reproductor aislado usa las rutinas SSE4.2 de libavc (H.264) y libhevc (H.265) y una conversión de color con AVX2/SSE4.1,
  según la CPU. A 720p, 2,2-2,3 veces más rápido, con la imagen idéntica bit a bit a la de las rutas en C. Las rutinas AVX2 de
  libavc no se usan: no dan la imagen exacta. `media status` dice qué rutinas usa. Ver `docs/PARCHE_863_VIDEO_SIMD.md`.

<!-- SOMA_862_NUCLEOS -->
### Repartir mejor entre los núcleos (862)
- `smp_parallel` usa los núcleos libres aunque la IA, la voz o un emulador ocupen otros. Antes, con un solo hilo de usuario,
  todo el reparto (pintar la pantalla, criptografía) se hacía en el núcleo 0. Nunca usa el hermano de hyperthreading de un
  núcleo ocupado.
- Orden de reparto por núcleo físico: primero un secundario por cada núcleo físico distinto, luego los hermanos de
  hyperthreading (`src/core/smp_reparto.h`, con prueba del anfitrión).
- Los secundarios solo vacían su TLB cuando el núcleo 0 ha cambiado las tablas de páginas (`vmm_tlb_gen`), y el perfil de
  energía llega también a los núcleos que estaban calculando. Ver `docs/PARCHE_862_NUCLEOS.md`.

<!-- SOMA_861_CI_GITHUB -->
### GitHub en verde: gcc 15 y el Mac (861)
- `test_mdapp_372` usaba `vfs_unid_rename` antes de declararla (desde el 853): gcc 13 lo pasa con `-w`, gcc 15 (`ubuntu-latest`)
  no. Ahora se declara antes.
- En macOS no hay LeakSanitizer y `ASAN_OPTIONS=detect_leaks=1` aborta el programa al empezar: la CI del Mac se paraba en
  `fuzz-archivos`. El Makefile usa `$(ASAN_FUGAS)` y los guiones de Python `ASAN_FUGAS` (fugas en Linux, no en el Mac);
  `tools/audit.py --strict` rechaza un `detect_leaks=1` escrito a mano. Ver `docs/PARCHE_861_CI_GITHUB.md`.

<!-- SOMA_860_WEBS2 -->
### Más webs: Alpine.js, Spotify, Twitch (860)
- `with` pasa el objeto como `this` (Alpine.js), los `<template>` vacían su contenido antes de los scripts, `template.content`
  con accesores nativos (Spotify arranca), `iframe.contentWindow` con las funciones de la ventana y `console` enumerable. Ver
  `docs/PARCHE_860_WEBS2.md`.

<!-- SOMA_859_WEBS -->
### Navegar por otras webs (859)
- Fallos encontrados al pasar el navegador por vuejs.org, svelte.dev, react.dev, la BBC, Wikipedia, marca.com y rtve.es:
  plantillas anidadas, listas de import/export de más de 64 nombres, `RegExp.$1`, `sort` genérico, `getYear`, eventos `error`
  y `unhandledrejection`, CSSOM (`style.sheet`, `document.styleSheets`, `insertRule`), interfaces SVG y `<track>`,
  `textTracks`, `script.innerHTML` crudo, `iframe.contentWindow` y la entrada `navigation`. Ver `docs/PARCHE_859_WEBS.md`.

<!-- SOMA_858_CHATGPT -->
### ChatGPT arranca (858)
- Trece arreglos del motor y de la página: regex tras `}` y `of`, `?.` que ya no se escapa de una llamada, `defineProperty`
  que conserva atributos, `Object(símbolo)`, `BigInt64Array`, `performance.mark`, `attributes` viva y nodos Attr, `relList`,
  puertos a workers, el `load` de las hojas de estilo, la red fuera del límite de tiempo y trazas con el archivo de cada
  llamada. Ver `docs/PARCHE_858_CHATGPT.md`.

<!-- SOMA_857_EMULADOR_FLUIDO -->
### La consola no se ralentiza al abrir una web (857)
- El hilo que lleva el ritmo de la consola tiene prioridad interactiva, y las imágenes de la web y los trabajos de la Juegoteca
  van de fondo. Además el núcleo de la consola no se comparte por hyperthreading con el navegador. Ver
  `docs/PARCHE_857_EMULADOR_FLUIDO.md`.

<!-- SOMA_856_YOUTUBE_ARRANCA -->
### La aplicación de YouTube arranca (856)
- `new` con funciones ligadas pasa sus argumentos y `arguments` ya no es un Array: el inyector y el DOM de YouTube funcionan
  (sin «Constructing ytd-app», `ICON_WIZ_COMPONENT_TOKEN` ni «leyendo 'is'»). Ver `docs/PARCHE_856_YOUTUBE_ARRANCA.md`.

<!-- SOMA_855_DUPLICADOS_FLUIDOS -->
### Tu colección: se desplaza entera y quitar repetidas no para el sistema (855)
- La página se desplaza con la rueda, una barra y el teclado, y los repetidos salen por orden alfabético. Quitar miles de ROM va
  en un hilo con progreso y «Cancelar»: la ventana ya no se queda parada ni se cierra a los 10 s. Ver
  `docs/PARCHE_855_DUPLICADOS_FLUIDOS.md`.

<!-- SOMA_854_JUEGOTECA_EXPORTA -->
### Juegoteca: exportar e importar en un .zip (854)
- En «Tu colección»: se elige qué va dentro (datos escritos —notas, descripciones, valoración…—, lista de ROM, formatos físicos,
  carátulas y archivos de ROM) y se exporta a Mi unidad o a un pendrive. Importar junta el .zip con lo que hay, sin borrar
  nada. Órdenes `megadrive juegoteca exporta|importa`. Ver `docs/PARCHE_854_JUEGOTECA_EXPORTA.md`.

<!-- SOMA_853_DUPLICADOS -->
### Juegoteca: quitar las ROM repetidas (853)
- Botón «Colección»: muestra los juegos con más de una ROM, marca la mejor (volcado bueno, España o Europa, sin hacks) y quita las
  demás (las de Mi unidad, a la Papelera). Se puede elegir otra. Ver `docs/PARCHE_853_DUPLICADOS.md`.

<!-- SOMA_852_RASTRO_RATON -->
### El ratón ya no deja rastro negro mientras se carga (852)
- Mientras una aplicación lee del pendrive, mover el ratón dejaba un rastro negro unos milisegundos: el puntero reponía lo que tapaba
  con una imagen a medio pintar. Ahora repone lo que de verdad había en pantalla. Ver `docs/PARCHE_852_RASTRO_RATON.md`.

<!-- SOMA_851_MEMORIA_GRANDE -->
### Navegador: usa la memoria del equipo (851)
- El montón del navegador salía de los 512 MiB bajos que comparte todo el núcleo y tenía un tope de 768 MiB: en un portátil de 16 GiB
  YouTube no cabía y otras páginas se cerraban por falta de memoria. Ahora sale de toda la memoria, hasta 3 GiB.
- `postMessage` acepta `MessagePort` en la lista de transferencia. Ver `docs/PARCHE_851_MEMORIA_GRANDE.md`.

<!-- SOMA_850_SCRIPTS_ENORMES -->
### Navegador: YouTube ya no dice «script demasiado grande» (850)
- Declarar variables al analizar era cuadrático: mermaid (3,4 MB) gastaba 420 MiB y ahora 90. La comprobación previa ya no pide
  64 bytes por byte de fuente sino 24, lo que de verdad ocupa. Mismo árbol. Ver `docs/PARCHE_850_SCRIPTS_ENORMES.md`.

<!-- SOMA_849_RED_ACTUAL -->
### Navegador: https en el portátil aunque se abra antes de tener red (849)
- El navegador se quedaba con la dirección de red de cuando arrancó: abierto antes de que la WiFi conectara, intentaba la pasarela
  de QEMU y ninguna página https cargaba. Ahora cada navegación lleva la dirección actual, y el aviso de error ya no habla de la
  pasarela en un equipo real. Ver `docs/PARCHE_849_RED_ACTUAL.md`.

<!-- SOMA_848_NUMERO_A_TEXTO -->
### Navegador: números a texto y de texto como V8 (848)
- `String(x)` ya elige la cifra par en los empates y no añade una cifra de más en las potencias de dos.
- `Number("18446744073709552000")` daba 384, y los números de más de 19 cifras salían a veces con el doble de al lado.
  Ahora todo coincide con V8 en cientos de miles de casos. Ver `docs/PARCHE_848_NUMERO_A_TEXTO.md`.

<!-- SOMA_847_ENTEROS_53 -->
### Navegador más rápido (5): enteros grandes (847)
- Las cuentas con enteros de hasta 2^53 (marcas de tiempo, restos y productos grandes) se hacen con enteros de la CPU: −13 % en
  un bucle con `Date.now()`. Mismos bits que V8 en 416 176 casos. Ver `docs/PARCHE_847_ENTEROS_53.md`.

<!-- SOMA_846_LEXER_RAPIDO -->
### Navegador más rápido (4): analizar los scripts (846)
- El analizador de JavaScript trabaja un 30 % menos al cargar bibliotecas (operadores y palabras reservadas por tabla, cadenas y
  números sin copias). Da exactamente el mismo árbol: una prueba lo compara con el de antes en 10 000 programas.
- Arreglado: una función dentro de una plantilla anidada podía guardar un texto de longitud basura. Ver `docs/PARCHE_846_LEXER_RAPIDO.md`.

<!-- SOMA_845_F64_HW -->
### Navegador más rápido (3): los números de JavaScript por el procesador (845)
- El navegador (proceso de ring 3) opera los decimales con SSE2 en vez de por software, con exactamente los mismos bits. Se nota
  en equipos reales; en QEMU sin KVM no (emula SSE por software).
- Nueva orden `navegador velocidad` para medir el motor JS en el navegador de verdad. Ver `docs/PARCHE_845_F64_HW.md`.

<!-- SOMA_844_IMAGENES_RAPIDAS -->
### Navegador más rápido (2): fotos JPEG y PNG (844)
- Decodificar un JPEG es hasta 2 veces más rápido (la conversión de color ya no divide en cada píxel) y los filtros de PNG hacen un
  18 % menos de trabajo. Los píxeles son exactamente los mismos: una prueba los compara con los del decodificador anterior.
- Nuevo banco `make banco-pagina` (HTML, CSS, maquetación, pintado e imágenes). Ver `docs/PARCHE_844_IMAGENES_RAPIDAS.md`.

<!-- SOMA_843_REGEX_RAPIDO -->
### Navegador más rápido (1): expresiones regulares (843)
- Las regex ancladas con `^` ya no se prueban en cada posición del texto, y las demás saltan lo que no puede empezar un
  emparejamiento. Convertir Markdown con marked va 7,7 veces más rápido.
- Nuevo banco de velocidad del motor JS con bibliotecas reales (`make banco-js`). Ver `docs/PARCHE_843_REGEX_RAPIDO.md`.

<!-- SOMA_842_SCRIPTS_GRANDES -->
### Navegador: los scripts grandes llegan enteros (842)
- Los scripts de más de 2 MiB (el módulo base de YouTube) llegaban cortados y daban un SyntaxError engañoso. Ahora el tope es
  16 MiB por script y 24 MiB por `fetch`/`XHR`. Lo que llegue cortado no se ejecuta, y la consola dice por qué. Ver
  `docs/PARCHE_842_SCRIPTS_GRANDES.md`.

<!-- SOMA_841_HILOS -->
### Navegador: SharedArrayBuffer, Atomics e hilos de WebAssembly (841)
- `SharedArrayBuffer` se comparte de verdad entre la página y sus workers (antes cada uno tenía su copia).
- `Atomics` completo: `wait`/`notify` entre la página y los workers, `waitAsync` y `pause`.
- WebAssembly con memoria compartida y las órdenes atómicas: comprobadas contra V8, como los programas de C/C++ con hilos
  (pthreads de Emscripten).
- Todo va en un solo hilo del sistema, con las limitaciones que explica `docs/PARCHE_841_HILOS.md`.

<!-- SOMA_840_WEB_WORKERS -->
### Navegador: Web Workers (840)
- `new Worker(url)` ya funciona (antes lanzaba un error): desde una URL, un Blob o un `data:`, con `postMessage`/`onmessage`,
  `importScripts`, `close`, `terminate`, errores como evento `error` y workers dentro de workers.
- Los mensajes, `structuredClone` y `MessageChannel` usan ahora el clonado estructurado de verdad: ciclos, `Map`, `Set`,
  `Date`, `BigInt`, buffers y vistas, transferencia, `Blob`, errores y módulos de WebAssembly.
- De paso: `new WebAssembly.Module(arrayBuffer)` fallaba (solo iba con arrays tipados). Ver `docs/PARCHE_840_WEB_WORKERS.md`.

<!-- SOMA_839_WASM_SIMD -->
### Navegador: WebAssembly con SIMD (839)
- Los módulos con SIMD (`v128`, las 236 órdenes de SIMD fijo: enteros de 8 a 64 bits, flotantes, cargas y guardados por carril,
  `shuffle`, saturaciones, conversiones) ya cargan. Es lo que emiten Emscripten y Rust con `-msimd128` (códecs, físicas, ML).
  Cada orden, comprobada con 48 entradas contra V8 (Node). Ver `docs/PARCHE_839_WASM_SIMD.md`.

<!-- SOMA_838_WASM_EXCEPCIONES -->
### Navegador: WebAssembly con excepciones (838)
- Los módulos que usan excepciones (C++ con `-fwasm-exceptions`, Emscripten, Rust con `panic=unwind`) ya cargan: `try`/`catch`/
  `catch_all`/`delegate`/`rethrow`/`throw` y también `try_table`/`throw_ref` con `exnref`; en JavaScript, `WebAssembly.Tag` y
  `WebAssembly.Exception`. Comprobado contra V8 (Node). Ver `docs/PARCHE_838_WASM_EXCEPCIONES.md`.

<!-- SOMA_837_TRACKPAD_RESCATE -->
### Escritorio: el puntero del trackpad se mueve aunque el escritorio esté ocupado (837)
- Lo que el 816 hizo para el ratón USB, ahora también para el trackpad PS/2 (ThinkPad) y los ratones PS/2: los paquetes que
  esperan en la cola se calculan sobre copias del estado y el puntero se mueve sin el escritorio. Ver `docs/PARCHE_837_TRACKPAD_RESCATE.md`.

<!-- SOMA_836_FUENTES_RESPALDO -->
### Sistema: las fuentes siempre en el módulo de arranque (836)
- aarch64 también recibe el módulo de fuentes (QEMU: dirección fija; Pi 5: `initramfs` en config.txt) y la región de 4 MiB del
  disco pasa a ser solo respaldo: ya no hay que sacar código de ella cuando crece. Ver `docs/PARCHE_836_FUENTES_RESPALDO.md`.

<!-- SOMA_835_FISICO -->
### Consolas: tu colección en físico (835)
- En la ficha, «En físico» con la fecha y el precio de compra (opcionales); en la lista, el filtro «En físico» con lo gastado; y
  `megadrive fisico <juego>[: fecha precio | no]`. Ver `docs/PARCHE_835_FISICO.md`.

<!-- SOMA_834_CARATULAS_TODAS -->
### Consolas: la búsqueda de carátulas sigue hasta el final (834)
- Un corte de red ya no para la tanda (se reintenta tras una pausa); la cola y la biblioteca admiten consolas de miles de juegos
  (16384 ROM, 32768 carátulas). Ver `docs/PARCHE_834_CARATULAS_TODAS.md`.

<!-- SOMA_833_WASM -->
### Navegador: WebAssembly (833)
- El motor de JavaScript ejecuta WebAssembly 1.0 (más multi-value, memoria en bloque, conversión saturada y extensión de signo),
  con la API completa de promesas. Mismos resultados que V8 en las pruebas; `soma.wasm=off` lo quita. Ver `docs/PARCHE_833_WASM.md`.

<!-- SOMA_832_VIDEO_EN_PAGINA -->
### Navegador: el vídeo se ve dentro de la página (832)
- Un clic en un `<video>` MP4 lo reproduce en su sitio, con sonido y controles (pausa, barra para saltar, tiempo, ver en grande y
  cerrar), en vez de abrir otra ventana. Ver `docs/PARCHE_832_VIDEO_EN_PAGINA.md`.

<!-- SOMA_831_PRIVADO -->
### Navegador: modo privado (831)
- Ctrl+Mayús+N (o el menú del botón derecho) abre el modo privado: sin historial ni sesión, sin ofrecer guardar contraseñas, con
  cookies y almacenamiento propios que se tiran al salir; vuelven las pestañas de antes. Ver `docs/PARCHE_831_PRIVADO.md`.

<!-- SOMA_830_BUSCAR -->
### Navegador: buscar en la página como Chrome (830)
- Ctrl+F marca todas las coincidencias (la actual en naranja), dice «3 de 12», Intro y Mayús+Intro recorren, sin distinguir
  mayúsculas ni tildes. Ver `docs/PARCHE_830_BUSCAR.md`.

<!-- SOMA_829_LECTURA -->
### Navegador: modo lectura (829)
- Ctrl+Mayús+L enseña solo el artículo, sin menús ni laterales, con letra grande y cómoda. Ver `docs/PARCHE_829_LECTURA.md`.

<!-- SOMA_828_IA -->
### Navegador: preguntar a SOMA sobre la página (828)
- Ctrl+Mayús+A abre un panel para preguntar al modelo de SOMA sobre la página (resumir, puntos clave, explicarlo fácil o
  cualquier pregunta), y lo seleccionado se puede explicar desde el botón derecho. Ver `docs/PARCHE_828_IA.md`.

<!-- SOMA_827_CONSOLA -->
### Navegador: la consola de la página (827)
- Ctrl+Mayús+J: los mensajes de la página (log, avisos y errores) y una línea para ejecutar JavaScript en ella. Ver
  `docs/PARCHE_827_CONSOLA.md`.

<!-- SOMA_826_PDF -->
### Navegador: guardar como PDF (826)
- Ctrl+P o el botón derecho guardan la página como PDF A4 en Documentos. Ver `docs/PARCHE_826_PDF.md`.

<!-- SOMA_825_DESCARGAS -->
### Navegador: botón y panel de descargas (825)
- Junto a la barra de direcciones, con el progreso; el panel enseña las últimas, las abre, las pausa o las reanuda, y lleva a la
  carpeta y al Gestor. Ver `docs/PARCHE_825_DESCARGAS.md`.

<!-- SOMA_824_CLAVES -->
### Navegador: guarda y rellena las contraseñas (824)
- Al entrar en un sitio ofrece guardar la contraseña (Guardar / Nunca / Ahora no) y la rellena la próxima vez. Van cifradas con
  el llavero en `/etc/secreto/`. Ver `docs/PARCHE_824_CLAVES.md`.

<!-- SOMA_823_SUBIR -->
### Navegador: subir archivos en los formularios (823)
- `<input type="file">` abre un selector de archivos de SOMA; lo elegido se envía en el formulario y lo ve el JavaScript
  (`input.files`). Una página de la red solo puede leer lo que la persona eligió. Ver `docs/PARCHE_823_SUBIR.md`.

<!-- SOMA_822_PESTANAS -->
### Navegador: pestañas como en Chrome (822)
- Hasta 20 pestañas; Ctrl+Mayús+T reabre la cerrada; Ctrl+Tab, Ctrl+AvPág/RePág y Ctrl+1..9 cambian; Ctrl+clic en un enlace la
  abre de fondo; la sesión vuelve al abrir el navegador. Ver `docs/PARCHE_822_PESTANAS.md`.

<!-- SOMA_821_MARCADORES -->
### Navegador: marcadores (821)
- Ctrl+D o la estrella guardan la página; barra de marcadores bajo la de direcciones; su página con Ctrl+Mayús+O. La barra de
  direcciones los sugiere primero. Ver `docs/PARCHE_821_MARCADORES.md`.

<!-- SOMA_820_HISTORIAL -->
### Navegador: historial y barra de direcciones que sugiere (820)
- Las páginas visitadas se guardan entre reinicios; Ctrl+H abre el historial por días, con un enlace para borrarlo. La barra
  sugiere páginas del historial al escribir y completa la dirección, como Chrome. Ver `docs/PARCHE_820_HISTORIAL.md`.

<!-- SOMA_819_CAMPOS -->
### Navegador: seleccionar, copiar, cortar y pegar en los campos de texto (819)
- Arrastrar, doble y triple clic, Mayús+flechas, Ctrl+A/C/X/V y el menú del botón derecho dentro de `<input>` y `<textarea>`.
  Pegar va de una vez (antes se tecleaba y perdía las tildes); una contraseña nunca se copia. Ver `docs/PARCHE_819_CAMPOS.md`.

<!-- SOMA_818_SELECCION -->
### Navegador: seleccionar y copiar texto (818)
- Arrastrar, doble clic (palabra), triple clic (párrafo), Mayús+clic, Ctrl+A y Ctrl+C, como en Chrome. Con algo seleccionado, el
  botón derecho ofrece «Copiar» y «Buscar en la web». Ver `docs/PARCHE_818_SELECCION.md`.

<!-- SOMA_817_ACPI_APARTE -->
### ACPI: el DSDT del Dell OptiPlex 5090 carga entero (817)
- Una región del AML que choca con la ventana de la pantalla (o con el montón, o ya ocupada) se proyecta en una ventana aparte en vez
  de rechazarse. En el OptiPlex, `0xE00A3000` (CNVi) abortaba la carga de todo el DSDT. Ver `docs/PARCHE_817_ACPI_APARTE.md`.

<!-- SOMA_816_RATON_PRIMERO -->
### Escritorio: el puntero se mueve aunque el escritorio esté ocupado (816)
- Al cargar una ROM o en un clic largo, el ratón se frenaba: lo dibuja el bucle del escritorio. Ahora, si el escritorio lleva más de
  30 ms sin dar la vuelta, el ratón USB o Bluetooth mueve el puntero directamente en la pantalla. `escritorio rescate prueba`. Ver
  `docs/PARCHE_816_RATON_PRIMERO.md`.

<!-- SOMA_815_RESTO_DESDE -->
### Escritorio: `escritorio latencia` dice qué tecla o clic causó un parón (815)
- Si la vuelta más lenta se fue en «la espera del final», ahora dice de qué tramo venía, qué aplicación estaba delante, la última
  tecla y el último clic. Ver `docs/PARCHE_815_RESTO_DESDE.md`.

<!-- SOMA_814_VENTANA_LIMPIA -->
### Escritorio: una ventana recién abierta ya no desaparece al hacer clic en otro sitio (814)
- Tras abrir Ajustes o el Calendario como cajón desde la barra, la siguiente ventana heredaba la marca de cajón y un clic fuera la
  cerraba. Ahora cada ventana nueva nace limpia. Ver `docs/PARCHE_814_VENTANA_LIMPIA.md`.

<!-- SOMA_813_MODELADO_3D -->
### Modelado 3D: diseño 3D con IA, como Blender pero sencillo (813)
- Aplicación nueva en Inicio › Crear: piezas (cubo, esfera, cilindro, cono, plano, toro, pirámide) e importar OBJ y STL; una vista
  3D que se gira, se desplaza y se acerca con el ratón, donde se eligen y se arrastran las piezas; y un panel con posición, giro,
  medidas y color. Deshacer, guardar (`.s3d`, texto) y exportar a OBJ+MTL (Blender) y STL (impresoras 3D).
- La barra de abajo acepta piezas escritas a mano o peticiones a la IA («una mesa con cuatro sillas», «pon la lámpara más alta»).
  SOMA comprueba lo que escribe el modelo (nada atraviesa el suelo ni flota sin motivo) y, si algo falla, se lo devuelve una vez.
  Desde el orbe: «diseña una silla en 3D».
- Dibujo por programa, sin coma flotante. Ver `docs/PARCHE_813_MODELADO_3D.md`.

<!-- SOMA_812_CEDER_QUIEN -->
### Escritorio: `escritorio latencia` dice quién usa la CPU cuando el escritorio la cede (812)
- Lo que tarda el escritorio en volver tras ceder la CPU después de un fotograma se cuenta aparte, y del rato más largo se dice
  qué hilo usó más CPU mientras. Ver `docs/PARCHE_812_CEDER_QUIEN.md`.

<!-- SOMA_811_RESTO_DONDE -->
### Escritorio: `escritorio latencia` dice qué hay dentro de «el resto» (811)
- La vuelta más lenta del escritorio ya no deja un «resto» sin explicar: se reparte en 33 tramos con nombre (los tics de cada
  aplicación, el ratón, el teclado, el latido...) y se dice el más largo y qué aplicación estaba delante. Ver
  `docs/PARCHE_811_RESTO_DONDE.md`.

<!-- SOMA_810_TURNO_CORTO -->
### Escritorio: el agente no deja el escritorio parado al escribir un archivo grande o al abrir una página (810)
- Al escribir un archivo «en vivo», el Bloc de notas lo teclea en como mucho 40 pasos (con 100 KB eran 500, más de 10 s con el
  escritorio parado). Al abrir una página, el agente ya no retiene la pantalla mientras espera a que cargue. Ver
  `docs/PARCHE_810_TURNO_CORTO.md`.

<!-- SOMA_809_TURNO_QUIEN -->
### Escritorio: `escritorio latencia` dice quién tuvo la pantalla mientras el escritorio esperaba (809)
- Cuando el agente u otro hilo coge el turno de pantalla, el escritorio espera. Ahora se apunta el turno más largo: cuánto, el hilo,
  desde dónde se pidió (`make donde DIR=0x...` lo traduce a la función) y la misión del agente. Ver `docs/PARCHE_809_TURNO_QUIEN.md`.

<!-- SOMA_808_MEZCLA_JUSTA -->
### Escritorio: con ventanas translúcidas, mover el ratón ya no recompone todo (808)
- Con transparencia, cada vez que la ventana activa se repintaba sola, el escritorio se recomponía entero. Ahora lo que acaba de
  pintar se mezcla bien al volcar, y basta. Con el ratón y la rueda sobre Consolas, las recomposiciones enteras bajan de 190 a 12 en
  20 s, el escritorio da 21 vueltas por segundo en vez de 9 y la pantalla queda idéntica. Ver `docs/PARCHE_808_MEZCLA_JUSTA.md`.

<!-- SOMA_807_RECOMPONER_ZONA -->
### Escritorio: cuando cambia una ventana de detrás, se recompone solo lo suyo (807)
- Si solo cambió el contenido de algunas ventanas (el Monitor, un radar, una descarga), el escritorio recompone solo lo que ocupan, y
  la pantalla queda idéntica a recomponer entera (comprobado con `escritorio zona comprueba`, también con transparencia). De paso, las
  esquinas de la ventana activa translúcida salen siempre iguales. Ver `docs/PARCHE_807_RECOMPONER_ZONA.md`.

<!-- SOMA_806_VUELTA_LENTA -->
### Escritorio: `escritorio latencia` dice en qué se fue la vuelta más larga (806)
- Además de cuánto duró, dice en qué se fue: esperando al agente o a otro hilo que dibuja, durmiendo, recomponiendo, pintando
  ventanas (y cuál), volcando a la pantalla o el resto. Para encontrar las paradas de varios segundos medidas en el ThinkPad. Ver
  `docs/PARCHE_806_VUELTA_LENTA.md`.

<!-- SOMA_805_VENTANAS_DE_SOBRA -->
### Escritorio: caben 24 ventanas y se avisa cuando no cabe otra (805)
- Caben 24 ventanas a la vista y 32 apartadas (antes 10 y 16). Abrir una ventana, una Terminal o traer una apartada sin sitio ya
  no se queda en nada: se dice. Las copias de las ventanas tienen un presupuesto según la memoria (un octavo de lo que puede crecer
  el montón): sin sitio, esa ventana se pinta como antes. `escritorio ventanas` dice cuánto ocupan. Ver
  `docs/PARCHE_805_VENTANAS_DE_SOBRA.md`.

<!-- SOMA_804_CUERPO_AL_DIA -->
### Escritorio: al recomponer, la ventana de arriba que ya está al día no se vuelve a pintar (804)
- Cuando algo obliga a recomponer el escritorio entero, la ventana activa ya no se vuelve a pintar si lo que hay en pantalla es lo
  último que pintó: se pone tal cual. Vale para cualquier aplicación con versión. En QEMU, cada recomposición baja de 57 a 32 ms y
  las vueltas de más de 50 ms del escritorio, de 50 a 6. Queda idéntico, comprobado con `escritorio cuerpo comprueba`. Ver
  `docs/PARCHE_804_CUERPO_AL_DIA.md`.

<!-- SOMA_803_LATIDO_TRANSPARENTE -->
### Escritorio: con las ventanas translúcidas, el latido tampoco recompone si nada cambió (803)
- Con transparencia, cada latido recomponía todas las ventanas, unas 14 veces por segundo, aunque no cambiara nada. En el
  ThinkPad, con unas 35 ventanas, ocupaba el núcleo 0 el 64 % del tiempo en reposo. Ahora, si nada cambió, solo se repinta la
  barra, como con las ventanas opacas. En QEMU y en reposo, el núcleo 0 pasa del 60 % al 11 %. La pantalla queda idéntica.
  `escritorio opacidad N` para probarlo. Ver `docs/PARCHE_803_LATIDO_TRANSPARENTE.md`.

<!-- SOMA_802_JUEGOTECA_PARCIAL -->
### Consolas: la Juegoteca repinta solo lo que cambia (802)
- Al pasar el ratón por encima o al desplazarla, la Juegoteca ya no se repinta entera. Se mueve lo que ya está en pantalla, se
  pinta lo que aparece y se repintan solo las tarjetas o botones que cambian con el ratón. Queda punto a punto igual que pintándola
  entera, comprobado en el propio núcleo con `megadrive parcial comprueba`. Con la Juegoteca delante y el ratón en movimiento, el
  escritorio pasa de ocupar el 84 % del núcleo 0 al 41 %, y cada vuelta, de 30 ms de trabajo a 4,5. Ver
  `docs/PARCHE_802_JUEGOTECA_PARCIAL.md`.

<!-- SOMA_801_LATIDO_JUSTO -->
### Escritorio: el latido solo recompone lo que hace falta (801)
- Mover el ratón dentro de una ventana ya no recompone el escritorio entero cada 33 ms; una Terminal abierta detrás de otra ventana
  ya no lo recompone 30 veces por segundo sin parar; y cuando la ventana de delante se repinta sola, el latido no la vuelve a pintar.
  Con la Juegoteca delante y el ratón en movimiento, el escritorio pasa de ocupar el 99 % del núcleo 0 al 79 %, y las
  recomposiciones enteras, de 439 a 62. La pantalla queda idéntica. Ver `docs/PARCHE_801_LATIDO_JUSTO.md`.

<!-- SOMA_800_ESCRITORIO_MEDIR -->
### Escritorio: medirlo, y un solo sitio por el que se pinta una ventana (800)
- `escritorio medir` (como `megadrive medir`): lo que trabaja cada vuelta del escritorio, lo que cuesta recomponer y volcar, y cada
  ventana, cuántas veces se pinta y cuánto tarda. `make banco-escritorio` lo mide con un uso siempre igual en QEMU. Los 168 sitios
  que pintaban una ventana por su cuenta pasan por uno solo (`her_render_app_body`), con su recorte y su cuenta de CPU. Ver
  `docs/PARCHE_800_ESCRITORIO_MEDIR.md`.

<!-- SOMA_799_SESION_NTFS -->
### Herramientas: la máquina de la sesión, con ntfs-3g (799)
- `tools/prepara_sesion.sh` instala y comprueba `ntfs-3g`: sin él, `test_ntfsw_428` fallaba en una máquina recién preparada. Ver
  `docs/PARCHE_799_SESION_NTFS.md`.

<!-- SOMA_798_JUEGOTECA_FLUIDA -->
### Consolas: la Juegoteca, sin repintar de más (798)
- Las cajas de los juegos sin carátula se dibujan una vez y después solo se copian (salen igual), las líneas suavizadas de todo el
  escritorio son unas 9 veces más rápidas con el mismo resultado, y mientras bajan carátulas o una ROM la ventana ya no se repinta
  60 veces por segundo. Pintar la Juegoteca a 1920×1080 cuesta algo más de la mitad que antes. Ver
  `docs/PARCHE_798_JUEGOTECA_FLUIDA.md`.

<!-- SOMA_797_CRT -->
### Consolas: el CRT y los modos de imagen, en dos núcleos (797)
- El CRT calculaba en cada cuadro la curvatura del cristal, el perfil de las líneas y la viñeta, que no dependen del juego: ahora van
  en una tabla por tamaño y sale exactamente igual. Además, Nítida, Suave, Líneas y CRT se reparten entre dos núcleos: mientras uno
  hace la mitad de arriba, otro hace la de abajo. En el T480s, el CRT costaba casi el doble que emular la Super Nintendo; ahora,
  menos de la mitad. `megadrive imagen` y `megadrive medir` dicen si se usaron dos núcleos. Ver `docs/PARCHE_797_CRT.md`.

<!-- SOMA_796_CAMINO -->
### Consolas: el camino del cuadro (796)
- Lo que retrasaba cada cuadro entre la consola y la pantalla: la espera al retrazado ya no tiene parado el núcleo 0 (cede el
  turno y no pasa de 20 ms), la cifra de fps repinta solo la barra, la imagen ya filtrada se copia fila a fila, el proceso de la
  consola no copia la imagen sin filtrar cuando hay modo de imagen, la memoria del cartucho se escribe en otro hilo y el cuadro se
  recoge en cuanto está. `megadrive medir` dice cuánto espera el escritorio al retrazado. Ver `docs/PARCHE_796_CAMINO.md`.

<!-- SOMA_795_RITMO -->
### Consolas: el ritmo con sonido (795)
- Con sonido, cada cuadro sale cuando le toca por el reloj, como sin sonido, y la partida ya no espera a la tarjeta: el sonido se
  ajusta unas décimas por mil para quedarse unos 80 ms por delante (antes, hasta 244). En el T480s, la Mega Drive daba 248 tirones
  por minuto con el cuadro en 6 ms de los 16,7. Cada consola va a su velocidad de verdad también sin sonido (la NES a 60,1, la
  WonderSwan a 75,5). Reiniciar ya no deja el juego mudo y `megadrive medir` dice el ajuste. Ver `docs/PARCHE_795_RITMO.md`.

<!-- SOMA_794_DOCK_SOLAPA -->
### Escritorio: el dock, una solapa que sale del borde (794)
- El dock deja de ser una pastilla flotante: es una solapa del color de la barra pegada a la esquina de abajo a la derecha (arriba
  a la derecha si la barra va abajo), con las curvas de la unión como el Calendario o Ajustes que salen de la barra. Sale creciendo desde el
  borde y vuelve a él; escondido queda una pestaña pequeña. Ver `docs/PARCHE_794_DOCK_SOLAPA.md`.

<!-- SOMA_793_DECO_NGP -->
### Consolas: el Deconstructor completo (20): Neo Geo Pocket (793)
- Los juegos de la Neo Geo Pocket y la Pocket Color entran en el Deconstructor con todo: un desensamblador y ensamblador nuevo del
  TLCS-900/H (ida y vuelta exacta), el código en su dirección con las etiquetas de los saltos, las casillas en PNG editables
  (formato nuevo `ngp`), fotos, WAV, exploración por ramas y `cobertura.txt`. Ver `docs/PARCHE_793_DECO_NGP.md`.

<!-- SOMA_792_DECO_CPC -->
### Consolas: el Deconstructor completo (19): Amstrad CPC (792)
- Las instantáneas (.sna) y los discos (.dsk) del Amstrad CPC entran en el Deconstructor, jugados con tu ROM del sistema: el código
  del Z80 por trozos (lo que se ejecuta desde la RAM, buscado en el archivo), fotos, WAV del AY, exploración por ramas y
  `cobertura.txt`. Ver `docs/PARCHE_792_DECO_CPC.md`.

<!-- SOMA_791_DECO_C64 -->
### Consolas: el Deconstructor completo (18): Commodore 64 (791)
- Los juegos del Commodore 64 (.crt, .prg, .t64 y .d64) entran en el Deconstructor con todo, jugados con tu KERNAL: el código del
  6510 por trozos (lo que se ejecuta desde la RAM o el cartucho, buscado en el archivo), los sprites y los juegos de caracteres en
  PNG editables (formato nuevo `c64spr`), fotos, WAV del SID, exploración por ramas y `cobertura.txt`. Ver
  `docs/PARCHE_791_DECO_C64.md`.

<!-- SOMA_790_DECO_32X -->
### Consolas: el Deconstructor completo (17): 32X (790)
- Los juegos del 32X entran en el Deconstructor con todo: el programa de la 68000 y el de los dos SH-2 en la misma carpeta, cada
  trozo con su procesador y su dirección (también lo que se ejecuta en la SDRAM, buscado en la ROM). Un desensamblador y
  ensamblador nuevo del SH-2 (ida y vuelta exacta), las cargas relativas a pc con etiqueta, las casillas de la Mega Drive en PNG,
  la suma de la cabecera, fotos, WAV, exploración por ramas y `cobertura.txt`. Ver `docs/PARCHE_790_DECO_32X.md`.

<!-- SOMA_789_DECO_LYNX -->
### Consolas: el Deconstructor completo (16): Atari Lynx (789)
- Los juegos del Lynx entran en el Deconstructor con todo. Como el Lynx copia el cartucho a la RAM antes de ejecutarlo, el código
  va por trozos: los bytes del cartucho que acaban tal cual en la RAM, cada uno con su dirección. El 65SC02, los saltos y las
  tablas, los sprites de Suzy en PNG editables (se vuelven a empaquetar al montar), el primer cargador descifrado para leerlo,
  fotos, WAV, exploración por ramas y `cobertura.txt`. Ver `docs/PARCHE_789_DECO_LYNX.md`.

<!-- SOMA_788_DECO_WS -->
### Consolas: el Deconstructor completo (15): WonderSwan (788)
- Los juegos de WonderSwan y WonderSwan Color entran en el Deconstructor con todo: un desensamblador y ensamblador nuevo del NEC
  V30MZ (ida y vuelta exacta), un archivo por banco de 64 KB con su IP, los saltos lejanos entre bancos y las tablas de saltos,
  las casillas de 2 y 4 bits en PNG editables, la cabecera y su suma (que se rehace al montar), fotos, WAV, exploración por ramas
  y `cobertura.txt`. Ver `docs/PARCHE_788_DECO_WS.md`.

<!-- SOMA_787_DECO_NG -->
### Consolas: el Deconstructor completo (14): Neo Geo (787)
- Los juegos de Neo Geo (.neo) entran en el Deconstructor con todo, jugados con tu BIOS: la ROM P del 68000 como la ve la consola
  (las tablas de saltos, los vectores y las entradas de la cabecera NEO-GEO), la M del Z80 (con la directiva nueva `cpu z80`), la
  capa fija y los sprites enteros en PNG editables (formatos `neofix` y `neospr`), las muestras ADPCM tal cual, fotos, WAV,
  exploración por ramas y `cobertura.txt`. Ver `docs/PARCHE_787_DECO_NG.md`.

<!-- SOMA_786_DECO_A78 -->
### Consolas: el Deconstructor completo (13): Atari 7800 (786)
- El Atari 7800 entra en el Deconstructor con todo: los gráficos que lee MARIA (cada línea de un dibujo en la página siguiente)
  juntos en hojas PNG editables con una fila por página (el formato nuevo `a78` de `incpng`), los SuperGame con sus bancos y las
  llamadas a otro banco con su etiqueta, la cabecera .a78, los vectores, las tablas de saltos, fotos de la pantalla, la música en
  WAV, exploración por ramas (también con Select) y `cobertura.txt`. Ver `docs/PARCHE_786_DECO_A78.md`.

<!-- SOMA_785_DECO_CV -->
### Consolas: el Deconstructor completo (12): ColecoVision (785)
- La ColecoVision entra en el Deconstructor con todo, jugada con tu BIOS (la de `roms/bios`, como al jugar; si falta, lo dice): el
  cartucho en `$8000-$FFFF` (y los MegaCart, con su último banco fijo), la cabecera con el arranque y los saltos de los rst y de la
  NMI, los patrones, el fondo y los sprites del TMS9918 editables como en la SG-1000, la música en VGM y WAV, exploración por ramas
  (con la palanca y el teclado numérico) y `cobertura.txt`. Ver `docs/PARCHE_785_DECO_CV.md`.

<!-- SOMA_784_DECO_MSX -->
### Consolas: el Deconstructor completo (11): MSX (784)
- Los cartuchos del MSX entran en el Deconstructor con todo, jugados con C-BIOS (la BIOS libre que trae SOMA): sin mapeador y los
  MegaROM (Konami, Konami con SCC, ASCII 8 KB y 16 KB), cada banco en la ventana en que se ejecutó, las llamadas a otro banco con
  su etiqueta, la cabecera AB (INIT, STATEMENT, DEVICE, TEXT), los patrones, el fondo y los sprites del TMS9918 editables como en la
  SG-1000, la música en VGM (el AY-3-8910) y WAV, exploración por ramas (con la palanca y el teclado) y `cobertura.txt`. Ver
  `docs/PARCHE_784_DECO_MSX.md`.

<!-- SOMA_783_DECO_SG -->
### Consolas: el Deconstructor completo (10): SG-1000 (783)
- La SG-1000 entra en el Deconstructor con todo: los patrones de un bit del TMS9918 (del fondo y de los sprites de 8x8 y 16x16)
  buscados en la ROM y editables en PNG, el fondo y los sprites con sus colores (un píxel cambiado va al bit de su patrón), los
  patrones que no se vieron, el código por bancos de 16 KB con o sin el mapeador de Sega, las tablas de saltos y los despachadores
  como en la Master System, la música en VGM y WAV, exploración por ramas (también con la pausa) y `cobertura.txt`. Ver
  `docs/PARCHE_783_DECO_SG.md`.

<!-- SOMA_782_DECO_A26 -->
### Consolas: el Deconstructor completo (9): Atari 2600 (782)
- La Atari 2600 entra en el Deconstructor con todo: los nueve tipos de cartucho (2K, 4K, F8, F6, F4, FA, E0, E7 y 3F), cada banco
  en la dirección en que lo ve el 6507, los dibujos de los jugadores (las filas que se escriben en `GRP0` y `GRP1`) en PNG de 1 bit
  editables, las tablas partidas de `jmp (zp)`, el truco de `rts`, los vectores de cada banco, fotos de la pantalla, la música en
  WAV, exploración por ramas (con Reset y Select) y `cobertura.txt`. Ver `docs/PARCHE_782_DECO_A26.md`.

<!-- SOMA_781_DECO_GBA -->
### Consolas: el Deconstructor completo (8): Game Boy Advance (781)
- La GBA entra en el Deconstructor con todo: el ARM7TDMI de ida y vuelta en sus dos modos (ARM y Thumb, con las directivas `arm`
  y `thumb`), el programa por trozos de 64 KB en su dirección, los literales de `ldr [pc]` como `dd` (con su etiqueta si llevan a
  código), los saltos a Thumb por `bx`, el `switch` de gcc en Thumb y en ARM, las tablas de punteros a funciones, tiles de 4 bits
  y paletas de la ROM editables, sprites, el fondo, la música en WAV, exploración por ramas, gráficos que no se vieron,
  `cobertura.txt` y el byte de comprobación de la cabecera rehecho al montar. Ver `docs/PARCHE_781_DECO_GBA.md`.

<!-- SOMA_780_DECO_PCE -->
### Consolas: el Deconstructor completo (7): PC Engine (780)
- La PC Engine y la TurboGrafx-16 entran en el Deconstructor con todo: el HuC6280 de ida y vuelta (65C02, Rockwell y Hudson:
  `tam`, `st0`, `tii`...), el programa por bancos de 8 KB con su ventana, los tiles del fondo y los sprites de 16x16 editables
  (formato nuevo `pcespr`), paletas de la ROM en texto, VGM del sonido del HuC6280 y WAV, exploración por ramas, vectores,
  tablas de saltos (`jmp (tabla,x)`, punteros y el truco de `rts`, también partidas), gráficos que no se vieron, `cobertura.txt`
  y los volcados americanos con los bits al revés (se desmontan derechos y se montan como estaban). Ver
  `docs/PARCHE_780_DECO_PCE.md`.

<!-- SOMA_779_DECO_SNES -->
### Consolas: el Deconstructor completo (6): Super Nintendo (779)
- La Super Nintendo entra en el Deconstructor con todo: el 65C816 de ida y vuelta (el tamaño va en las cifras: `lda #$12` o
  `lda #$1234`), el programa por trozos de 32 KB con su dirección de 24 bits (LoROM, HiROM y ExHiROM), siguiendo las banderas M y X
  sin ejecutar (`rep`, `sep`, `php`/`plp`), tiles de 4 y de 2 bits, sprites, el fondo, paletas de la ROM editables, la música en
  SPC (la memoria del chip de sonido, se oye en cualquier reproductor) y WAV, exploración por ramas, vectores, tablas de saltos
  (`jmp (tabla,x)`, el truco de `rts`, `jmp (puntero)`), gráficos que no se vieron, `cobertura.txt` y la suma de la cabecera
  rehecha al montar. Ver `docs/PARCHE_779_DECO_SNES.md`.

<!-- SOMA_778_DECO_SMS -->
### Consolas: el Deconstructor completo (5): Master System y Game Gear (778)
- Entran en el Deconstructor con todo: el Z80 de ida y vuelta, el programa por bancos de 16 KB con su dirección, tiles, sprites,
  fondos, paletas, VGM del SN76489, exploración por ramas, tablas de saltos (de `jp`, de punteros, despachadores), gráficos que
  no se vieron, `cobertura.txt` y la suma de la cabecera rehecha al montar. Ver `docs/PARCHE_778_DECO_SMS.md`.

<!-- SOMA_777_DECO_NES -->
### Consolas: el Deconstructor completo (4): NES (777)
- La NES entra en el Deconstructor con todo: el 6502 de ida y vuelta, el programa por trozos de 8 KB con su dirección, el CHR
  como PNG, sprites, fondos, paletas y música (VGM de la APU), exploración por ramas, las tablas de saltos de la NES (truco de
  `rts`, `jmp (zp)`, despachadores), los gráficos que no se vieron y `cobertura.txt`. Ver `docs/PARCHE_777_DECO_NES.md`.

<!-- SOMA_776_DECO_MD_COMPLETO -->
### Consolas: el Deconstructor completo (3): Mega Drive (776)
- Lo mismo que la Game Boy: explora por ramas con partidas guardadas, sigue el código desde los vectores y por las tablas de
  saltos del 68000 (`dc.l L_…`, `dc.w L_…-L_…`, tablas de `bra.w`), saca como `tiles/parece_*.png` las zonas con forma de tiles
  de 4 bits que no se vieron y deja `cobertura.txt`. Ver `docs/PARCHE_776_DECO_MD_COMPLETO.md`.

<!-- SOMA_775_DECO_GRAFICOS -->
### Consolas: el Deconstructor completo (2): los gráficos que no se vieron (775)
- Las zonas de la ROM con forma de tiles que no salieron al jugar también son PNG editables (`tiles/parece_*.png`). Ver
  `docs/PARCHE_775_DECO_GRAFICOS.md`.

<!-- SOMA_774_DECO_COMPLETO -->
### Consolas: el Deconstructor completo (1): Game Boy (774)
- Tras los 30 segundos, explora por ramas con partidas guardadas; sigue el código sin ejecutarlo (cambios de banco, tablas de
  `jp hl`, despachadores tipo `rst $28`) y deja `cobertura.txt`. Ver `docs/PARCHE_774_DECO_COMPLETO.md`.

<!-- SOMA_773_IRET -->
### Núcleo: una vuelta a ring 3 que falla termina el proceso, no el sistema (773)
- El pánico de la issue #1 (#GP 0x18 en `0x10035B`, hilo «svc», etapa 13/13) era la vuelta de una interrupción a un servicio de
  ring 3. Ahora se termina ese proceso y se cuenta el marco. Ver `docs/PARCHE_773_IRET.md`.

<!-- SOMA_772_DOCK -->
### Escritorio: el dock de la esquina (772)
- En la esquina derecha opuesta a la barra: lanzadores (se añaden arrastrándolos desde el panel de SOMA) y la Papelera (soltar
  archivos encima). Menú propio; siempre visible, oculto si una ventana lo tapa u oculto automáticamente. Ver
  `docs/PARCHE_772_DOCK.md`.

<!-- SOMA_771_ESCRITORIO -->
### Escritorio: archivos en el escritorio y ordenarlos (771)
- Lo de `/usuario/Escritorio` sale en el escritorio (abrir, arrastrar, Papelera). Al soltar algo en el escritorio pregunta si se
  ordena: cada archivo va a su carpeta según el tipo (Documentos › PDF, Imágenes...); si no, se queda hasta «clic derecho >
  Ordenar». Ver `docs/PARCHE_771_ESCRITORIO.md`.

<!-- SOMA_770_PESTANAS -->
### Archivos: pestañas (770)
- Varias carpetas en la misma ventana: Ctrl+T (o el +), «Abrir en una pestaña nueva» en el menú de una carpeta, Ctrl+W,
  Ctrl+Tab; cada una con su historial, y se puede soltar algo arrastrado sobre una pestaña. Ver `docs/PARCHE_770_PESTANAS.md`.

<!-- SOMA_769_RENOMBRAR_LOTE -->
### Archivos: renombrar varios a la vez (769)
- Con varios seleccionados, Renombrar numera («Vacaciones 1.jpg», «Vacaciones 2.jpg»...) o reemplaza un texto en todos; se ve
  cómo quedarán, no deja nombres repetidos y Ctrl+Z lo deshace. Ver `docs/PARCHE_769_RENOMBRAR_LOTE.md`.

<!-- SOMA_768_ARCHIVOS_AUDITORIA -->
### Archivos: abrir con, favoritos, ocultos y expulsar un USB (768)
- «Abrir con...» con las aplicaciones que le van primero; favoritos en la barra lateral; los archivos ocultos no se ven (Ctrl+H
  los enseña); y un botón para expulsar un USB, que ya no se vuelve a montar hasta quitarlo. Ver
  `docs/PARCHE_768_ARCHIVOS_AUDITORIA.md`.

<!-- SOMA_767_BUSCAR -->
### Archivos: buscar en las subcarpetas (767)
- Intro en el cuadro de búsqueda busca también en todas las carpetas de dentro, sin distinguir mayúsculas ni tildes. Los
  resultados salen según se encuentran, con su ubicación; Esc para y vuelve. Ver `docs/PARCHE_767_BUSCAR.md`.

<!-- SOMA_766_FECHAS -->
### Archivos: fechas y nombres largos (766)
- Columna «Modificado» («Hoy 14:30», «Ayer», «3 dic 2024»), ordenar por fecha y la fecha en los detalles.
- Nombres de hasta 255 bytes y rutas de hasta 511 (antes 63 y 159: con nombres largos se apuntaba a otra ruta). Lo que no cabe
  no se enseña y se dice. Ver `docs/PARCHE_766_FECHAS.md`.

<!-- SOMA_765_SOLTAR -->
### Soltar archivos en las aplicaciones (765)
- Arrastrar desde Archivos a otra ventana: el Terminal pega la ruta, el chat de SOMA y Correo adjuntan, y Bloc de notas, editor
  de código, visor de imágenes, Paint y el lector de PDF lo abren. La tarjeta dice qué pasará (o «Aquí no»). Ver
  `docs/PARCHE_765_SOLTAR.md`.

<!-- SOMA_764_ARRASTRAR -->
### Arrastrar y soltar (764)
- En Archivos se arrastra lo seleccionado a otra carpeta: de la lista, de la barra lateral o el hueco de la carpeta que se ve,
  en la misma ventana o en otra. Junto al puntero se ve qué se lleva y si se moverá o se copiará.
- En el mismo disco mueve; entre discos copia. Ctrl obliga a copiar y Mayús a mover. Lo hace el motor del 762 (progreso,
  cancelar, preguntar si ya existe).
- El escritorio lleva el arrastre para todas las aplicaciones: las siguientes solo tienen que decir qué aceptan. Ver
  `docs/PARCHE_764_ARRASTRAR.md`.

<!-- SOMA_763_SELECCION_MULTIPLE -->
### Archivos: seleccionar varios a la vez (763)
- Ctrl+clic, Mayús+clic, un rectángulo arrastrando desde un hueco, Ctrl+A y Mayús con las flechas.
- Copiar, cortar y eliminar valen para todos los seleccionados; la barra de estado y el panel de detalles dicen cuántos son y
  cuánto ocupan.
- Teclas de siempre: Supr, Ctrl+N (carpeta nueva), Ctrl+R (renombrar), Ctrl+F (buscar), Esc. Las letras ya no son órdenes:
  teclear salta al nombre. Ver `docs/PARCHE_763_SELECCION_MULTIPLE.md`.

<!-- SOMA_762_MOTOR_ARCHIVOS -->
### Archivos: copiar y mover carpetas, en segundo plano (762)
- Ya se pueden copiar y mover carpetas enteras, y archivos de cualquier tamaño (antes, como mucho 32 MiB y cargados enteros).
- Se hace por detrás: si tarda, una tarjeta enseña el progreso con **Cancelar**, y se puede seguir usando Archivos.
- Si ya hay uno con el mismo nombre, pregunta: reemplazar, conservar los dos o saltar (y «lo mismo con los demás»). Reemplazar
  no pierde el original si algo falla. Pegar en la misma carpeta crea «nombre (copia)».
- Mover en la misma unidad es al momento; entre Mi unidad, la carpeta de ROM y un USB, copia y borra lo que se copió bien.
- Al acabar, un aviso dice lo que ha pasado y queda seleccionado lo pegado. Ver `docs/PARCHE_762_MOTOR_ARCHIVOS.md`.

<!-- SOMA_761_ROMS_EDITABLES -->
### Archivos: la carpeta de ROM se edita como Mi unidad (761)
- En la carpeta de ROM de las Consolas ya se puede renombrar, borrar, mover, cortar y pegar desde Archivos; antes solo se podía
  crear. Cortar en Mi unidad y pegar en la carpeta de ROM (o al revés) mueve el archivo aunque sean dos particiones.
- El Bloc la abre y «Guardar como» guarda en ella. Borrar ahí es para siempre, con confirmación (la Papelera está en Mi unidad).
- Los modelos de IA de `/modelos` siguen sin tocarse. Ver `docs/PARCHE_761_ROMS_EDITABLES.md`.

<!-- SOMA_760_CARATULAS_YA -->
### Consolas: las carátulas de la Juegoteca, al momento (760)
- Al desplazarse, las carátulas tardaban segundos: cada una era un archivo suelto y costaba varias búsquedas en carpetas de miles
  de archivos, que en el exFAT del pendrive se recorren sector a sector. Ahora van todas en un álbum
  (`/usuario/.consolas/caratulas.alb`, con su índice): pintar una es una lectura. Con 2.000 carátulas, cada fila nueva pasa de
  esperar unas 6.800 lecturas (~2 s) a ninguna.
- En memoria caben unas 1.500 (antes 80), y la ventana pide por adelantado las filas de alrededor y, en reposo, el resto.
- `megadrive caratulas rehace`: el álbum de cero (si cambias carátulas por fuera de SOMA con el mismo nombre).
  `make banco-caratulas` lo mide. Ver `docs/PARCHE_760_CARATULAS_YA.md`.

<!-- SOMA_759_BANCO_SNES -->
### Consolas: medir antes de arreglar la Super Nintendo (759)
- `make banco-emu`: cuánto cuesta emular un cuadro de Super Nintendo y cada modo de imagen, con una ROM pesada nueva
  (`tests/snes_banco_759.py`: tres planos, 128 sprites, las 8 voces con eco) y el código compilado como en el proceso de la
  partida. Emular cuesta unos 4 ms de los 16,7 de cada cuadro, y el sonido solo el 6 % de eso. El CRT cuesta 12 ms a
  1280×960, unas 8 veces lo que los demás modos.
- `megadrive medir`: mide mientras se juega cada cuánto llega un cuadro a la pantalla (tirones), lo que tarda emular y filtrar,
  y cómo va el sonido; lo guarda en `/usuario/medida_consolas.txt`. La partida da los tiempos con el contador del procesador
  (`EMU_VERSION` 7).
- No cambia cómo se juega. Lo que dicen los números y el plan (761 el ritmo con sonido, 762 los modos de imagen):
  `docs/PARCHE_759_BANCO_SNES.md`.

<!-- SOMA_758_MAC_NATIVO -->
### publicar.py: la comprobación en el Mac funciona de verdad (758)
- Con el 757, `publicar.py` se negaba a subir con 277 pruebas «que no compilan en el Mac». No eran las pruebas: `mac_check.py`
  dejaba cada compilación en una carpeta fija de `/tmp` que no creaba. Ahora cada una va a una carpeta temporal propia, lo
  guardado por el 757 deja de valer, y si falla casi todo a la vez se dice «no comprobado» y no se bloquea la subida.
  Ver `docs/PARCHE_758_MAC_NATIVO.md`.

<!-- SOMA_757_CI_MAC_ENLAZA -->
### La CI del Mac: las pruebas de red enlazan, y se comprueba antes de subir (757)
- Seis pruebas de la pila de red (`test_tcp_reap`, `test_tcp_send`, `test_tcp_rx`, `test_tcp_446`, `test_arp_191`, `fuzz_net`) no
  enlazaban en macOS: `ip.c` y `tcp.c` llaman al cortafuegos (611) con símbolos débiles, y el enlazador del Mac no acepta uno
  sin definir. Ahora llevan un cortafuegos de mentira (`tests/stubs_cf_off.c`: todo permitido, sin sigilo), que es lo que hacían.
- **`tools/mac_check.py`**: compila y **enlaza** para macOS (zig) todas las órdenes del compilador de `make test`, sin ejecutar
  las pruebas y repitiendo solo lo que cambia (10 min la primera vez, segundos después). Antes solo se compilaba, y los fallos
  del enlazador no se veían hasta GitHub. Va dentro de `tools/github_check.py` (en cada parche; sin zig no hay aprobado),
  `tools/prepara_sesion.sh` instala zig, y `make comprueba-mac` también enlaza.
- `publicar.py`, en el Mac, compila antes de subir las pruebas con el `cc` del propio Mac (`mac_check.py --nativo`; `--sin-mac`
  para saltarlo). Prueba: `tests/test_mac_check_757.py`. Ver `docs/PARCHE_757_CI_MAC_ENLAZA.md`.

<!-- SOMA_756_CI_MAC_GESTOR -->
### La CI del Mac, en verde otra vez (756)
- `test_gestor_app_733` (733) compilaba las fuentes de `web_font.c`, que van incrustadas con secciones ELF en ensamblador y no
  ensamblan en macOS: la CI del Mac se paraba ahí. Ahora, como `test_memview_283` y `test_chatapp_285`, en el Mac se omite
  diciéndolo (en Linux x86_64 sigue siendo obligatoria).
- `tools/audit.py --strict` avisa de cualquier prueba del Makefile que compile un archivo así sin protegerla, para que la CI de
  Linux lo diga antes que la del Mac. Prueba: `tests/test_audit_mac_756.py`. Ver `docs/PARCHE_756_CI_MAC_GESTOR.md`.

<!-- SOMA_755_LEEME_IMAGEN -->
### publicar.py --imagen deja la copia limpia (755)
- Tras publicar la imagen, `imagen/LEEME.md` vuelve a ser el de git (construyeimagen.py lo reescribe con la fecha), y
  aplicarparches.py ya no se encuentra cambios sin confirmar. Ver `docs/PARCHE_755_LEEME_IMAGEN.md`.

<!-- SOMA_754_LIMPIEZA -->
### Limpieza de la raiz (754)
- Fuera `prompt.txt` (el mensaje de inicio de la epoca de los parches en Python; lo sustituye `docs/EMPEZAR_SESION.md`) y
  `lcm-20261209-646-prueba.lcm` (modelo de prueba que nada usa). Ver `docs/PARCHE_754_LIMPIEZA.md`.

<!-- SOMA_753_SESION -->
### Empezar una sesion de cero (753)
- `docs/EMPEZAR_SESION.md` (el mensaje para empezar con Claude y la parte del autor), `CLAUDE.md` al dia con el flujo de un
  commit por parche y `tools/prepara_sesion.sh` (deja lista una maquina de trabajo). Ver `docs/PARCHE_753_SESION.md`.

<!-- SOMA_752_PUBLICAR_MAC -->
### publicar.py en el Mac (752)
- En el Mac las pruebas se compilan dentro de Docker (el contenedor de `ejecutar.py`; el `x86_64-elf-gcc` del Mac no trae
  `stdio.h` para las bibliotecas de video) y SOMA se arranca en el QEMU del Mac. Ver `docs/PARCHE_752_PUBLICAR_MAC.md`.

<!-- SOMA_751_PUBLICAR -->
### Aplicar parches y publicar sin dolores de cabeza (751)
- `aplicarparches.py`: un commit por parche (`git am --3way`), solo con la copia limpia, reconoce lo ya aplicado por el numero
  del commit y, si un parche no entra, lo deshace entero: nunca deja conflictos a medias.
- `publicar.py`: comprueba (copia limpia, solo por delante de GitHub, sin archivos enormes ni claves), pasa `make ci-nucleo` y
  hace `git push`; `--imagen` publica la imagen del pendrive como Release de GitHub (fuera de git). Ver
  `docs/PARCHE_751_PUBLICAR.md`.

<!-- SOMA_750_GITHUB -->
### Listo para publicar en GitHub (750)
- README (aviso de la publicacion 690-750 y el apartado Consolas con los 25 sistemas), CLAUDE.md (estado hasta el 750 y como se
  trabaja en Consolas) y los temas `megadrive` de los dos exportadores, al dia.
- `github_check --completo --clang` con los compiladores de GitHub; licencias de lo binario revisadas (C-BIOS, imagenes de
  RetroArch, 2048gb). Ver `docs/PARCHE_750_GITHUB.md`.

<!-- SOMA_749_NOTAS -->
### Notas y descripcion con la letra de la interfaz (749)
- Los campos de varias lineas con `prop` se parten por el ancho medido; cursor, seleccion, clic y flechas, en su sitio. Ver
  `docs/PARCHE_749_NOTAS_PROPORCIONALES.md`.

<!-- SOMA_748_FLUIDEZ -->
### Consolas mas fluida (748)
- Buscar mientras se escribe, hasta 4 veces mas rapido (titulos y datos del catalogo normalizados una vez; cuentas de una pasada).
- Los tirones se cuentan: cuadros sin pintar (la consola va atrasada) y sin mostrar (la ventana no llego); en la barra, "N saltos".
- Ficha centrada y legible en pantalla grande; nombres de consola sin cortar. Ver `docs/PARCHE_748_FLUIDEZ.md`.

<!-- SOMA_747_GUIA -->
### Consolas guia a quien empieza (747)
- Bienvenida en tres pasos con su boton; los juegos que no tienes, en otra fila bajo "DEL CATALOGO"; la ficha de uno que no tienes
  dice que hacer; "Ranura N"; los controles de cada consola en un recuadro al empezar; aviso de la BIOS que falta (Coleco, Neo Geo,
  CPC, C64) antes de jugar; el menu de pausa explica que pasa con la partida.
- Los campos de texto devuelven el recorte de quien los pinta. Ver `docs/PARCHE_747_GUIA.md`.

<!-- SOMA_746_SIN_SOLAPES -->
### Consolas: nada se pisa en ningun tamano de ventana (746)
- Credito de la imagen de la consola bajo la imagen; filtros que se estrechan o quedan en icono; ficha de juego con botones que bajan
  de fila y columna derecha que se desplaza; lista de consolas con aire y botones en una fila en ventana baja.
- Prueba nueva: textos, botones e imagenes no se cruzan ni se cortan en 800x600, 1100x760 y 1920x1080. Ver `docs/PARCHE_746_SIN_SOLAPES.md`.

<!-- SOMA_745_JUEGOTECA_PULIDA -->
### Consolas, revisada desde el jugador (745)
- El buscador y las rutas con la letra de la interfaz (no la de ancho fijo); en "Todos los juegos" y en cada consola, primero los
  tuyos; "Como se juega" en la ficha de cada juego; la barra de mensajes termina en "..." sin partir letras; "Esc: menu" al empezar.
  Con el plan de mejoras: `docs/PARCHE_745_JUEGOTECA_PULIDA.md`.

<!-- SOMA_744_COMMODORE64 -->
### El Commodore 64 en Consolas (744)
- 6510, VIC-II linea a linea (modos, sprites con choques y prioridad, scroll fino, lineas malas, bordes que se abren, IRQ de
  raster), SID (3 voces, ADSR, filtro), las dos CIA y cartuchos .crt; en ring 3. Carga .prg y .t64 (teclea RUN), .d64 (LOAD"*",8,1
  atendido sin 1541) y .crt. Hacen falta las ROM del C64 (las de VICE) en roms/bios. Juegoteca: 2.672 juegos (No-Intro).
  Detalle: `docs/PARCHE_744_COMMODORE64.md`.

<!-- SOMA_743_CUADRO_RAPIDO -->
### Menos tirones al jugar: la imagen, en cuanto esta, y solo la imagen (743)
- Mientras se juega, un cuadro nuevo pinta solo la imagen del juego (antes, la ventana entera en cada cuadro, que retrasaba al
  hilo de la consola) y despierta al escritorio para ensenarlo al momento. Saltitos en NES y Super Nintendo.
  Detalle: `docs/PARCHE_743_CUADRO_RAPIDO.md`.

<!-- SOMA_742_BUSCA_POCO_A_POCO -->
### Buscar ROM poco a poco, sin parar el sistema y sin perder lo encontrado (742)
- Lo encontrado entra en la biblioteca cada segundo y en la lista cada 10 s; si la busqueda se corta, se queda. Las ROM que ya
  tenias (misma ruta y tamano) no se vuelven a leer. El hilo va con prioridad de fondo y descansa entre lecturas del pendrive.
  Detalle: `docs/PARCHE_742_BUSCA_POCO_A_POCO.md`.

<!-- SOMA_736_AMSTRAD_CPC -->
### El Amstrad CPC en Consolas (736)
- Z80, Gate Array, CRTC 6845 linea a linea, 128 KB, PPI con el AY y el teclado, disquetera uPD765 (DSK normales y extendidos)
  e instantaneas SNA; en ring 3 (emusvc). Al abrir un disco teclea RUN"programa o |CPM. Hacen falta las ROM del CPC
  (cpc6128.rom y amsdos.rom) en roms/bios. Juegoteca: 2.719 juegos (clean-cpc-db), 1.846 con caratula.
  Detalle: `docs/PARCHE_736_AMSTRAD_CPC.md`.

<!-- SOMA_741_CBIOS -->
### El MSX funciona sin poner ninguna BIOS: C-BIOS incluida (741)
- Sin BIOS del MSX en roms/bios no arrancaba ningun juego. SOMA trae C-BIOS 0.33 (BSD, 48 KB, incrustada) y la usa si no
  encuentra otra; con la de tu MSX, se usa la tuya. Detalle: `docs/PARCHE_741_CBIOS.md`.

<!-- SOMA_740_TODAS_LAS_ROM -->
### Todas las ROM de cada carpeta, la carpeta de ROM en Archivos y los graficos del Atari 7800 (740)
- Consolas leia solo las 96 primeras entradas de cada carpeta: unas 48 ROM por consola cuando cada una tiene su caratula al
  lado. Ahora lee la carpeta entera (hasta 20.000 entradas). "Buscar en el disco" tambien.
- Archivos entra en /modelos/roms (la carpeta de ROM desde el 732), con "ROM y BIOS" en la barra lateral; del resto de MODELOS
  nada. Hasta 2.048 elementos por carpeta (antes 256), ordenados por mezcla.
- Atari 7800: las DLI saltaban una zona tarde, 320B y 320D estaban cambiados y 160B salia el doble de ancho, y la CPU no corria
  antes de la DMA de cada linea. Textos y graficos rotos en casi todos los juegos; probado con 95 homebrew.
  Detalle: `docs/PARCHE_740_TODAS_LAS_ROM.md`.

<!-- SOMA_739_RAPIDO -->
### Consolas rapida con miles de juegos: miniaturas, imagenes de las consolas y sin cuelgues (739)
- Sin cuelgues: los indices de caratulas, nombres del catalogo, coleccion y ROM van por hash (antes, millones de comparaciones
  en el hilo de la ventana); los bucles largos ceden la CPU. Caben 8.192 ROM, 4.096 juegos en tu coleccion y 16.384 caratulas.
- Miniaturas de las caratulas (/usuario/.consolas/miniaturas): la segunda vez se pintan sin leer ni decodificar el original.
  Dos hilos preparan las imagenes, primero lo que se ve.
- Cada consola con su imagen (retroarch-assets de libretro, CC BY 4.0, incrustada): en la lista, la cabecera y su ficha.
  Detalle: `docs/PARCHE_739_CONSOLAS_RAPIDAS.md`.

<!-- SOMA_738_ROM_DISCO_ZIP -->
### Buscar la ROM de un juego en el disco, y las ROM en .zip (738)
- En la ficha de un juego que no tienes, "Buscar en el disco": eliges su ROM (o su .zip) en tus carpetas o un pendrive y queda
  como la de ese juego, donde esta (sin copiarla), tambien al volver a buscar.
- Cualquier consola juega una ROM dentro de un .zip (guardada o deflate, con su CRC): el nucleo solo mira los nombres; se
  descomprime en el proceso de las consolas (ring 3). La busqueda y las descargas los aceptan. Detalle:
  `docs/PARCHE_738_ROM_DISCO_ZIP.md`.

<!-- SOMA_737_LISTA_ROMS -->
### Consolas ya no busca ROM al abrirse: la lista de tus ROM (737)
- Al abrir Consolas se lee la lista de tus ROM (`/etc/juegoteca_roms.txt`, vacia la primera vez); no se recorren las
  carpetas ni el USB. Solo "Buscar ROM nuevas" (o `megadrive roms busca`) busca, en su hilo, y guarda la lista. Lo que
  abres, bajas u ordenas se apunta sin buscar; las imagenes al lado de cada ROM se miran solo al buscar.
- Caratulas que se bajaban pero no se guardaban: el aviso dice el motivo de la unidad y, si la carpeta de ROM no deja, se
  guardan en /usuario/caratulas. Detalle: `docs/PARCHE_737_LISTA_ROMS.md`.

<!-- SOMA_735_CARATULAS_ATARI -->
### Caratulas que no se encontraban y los textos del Atari 2600 (735)
- "Buscar" caratula prueba los dos servidores (thumbnails.libretro.com y GitHub) aunque el primero conteste sin la imagen
  (un 404 o una pagina de comprobacion): Aaahh!!! Real Monsters y otras ya se encuentran. Si se baja pero no se puede
  guardar, se dice.
- Atari 2600: el fosforo de la tele. Los juegos que pintan media pantalla en cada cuadro (los textos de Ms. Pac-Man) ya se
  ven enteros: la imagen es la media de los dos ultimos cuadros. Detalle: `docs/PARCHE_735_CARATULAS_ATARI.md`.

<!-- SOMA_734_DECONSTRUCTOR_MD -->
### El Deconstructor de Mega Drive, y .bin, .md y .gen en el emulador (734)
- "Deconstruir" ya funciona con juegos de Mega Drive: codigo del 68000 en ensamblador (un archivo por cada 64 KB, con
  etiquetas), tiles de 16 colores en PNG, sprites, el plano A, paletas y musica (VGM del YM2612 y el SN76489, y WAV).
  "Reconstruir la ROM" la vuelve a montar identica, o con tus cambios (la suma de la cabecera se rehace). En el proceso
  `decosvc` (ring 3). Nuevo ensamblador y desensamblador del 68000 con ida y vuelta exacta.
- El emulador abre .bin, .md y .gen con "SEGA" en cualquier sitio de la cabecera o sin cabecera (con los vectores del 68000
  sensatos). Detalle: `docs/PARCHE_734_DECONSTRUCTOR_MD.md`.

<!-- SOMA_733_GESTOR_DESCARGAS -->
### Descargas desde el navegador y el Gestor de descargas (733)
- Un enlace a un archivo (.zip, una ROM, un .iso, un video...) ya no da "Contenido no soportado": se baja en el Gestor de
  descargas y la pestana ensena su avance. Nueva aplicacion "Descargas": a trozos con Range, pausar y reanudar desde donde se
  dejo (tambien despues de apagar), cancelar, reintentar, velocidad y tiempo que queda. La red, en netsvc (ring 3). Ordenes
  `descargar gestor|lista|pausa|sigue|cancela|quita|limpia|ventana`. Detalle: `docs/PARCHE_733_GESTOR_DESCARGAS.md`.

<!-- SOMA_732_CONSOLAS_ARREGLOS -->
### Consolas: una sola carpeta de ROM, caratula y descripcion a mano, y arranque sin bloqueos (732)
- Una sola carpeta de ROM, `/modelos/roms` (la particion aislada): SOMA ya escribe en ella (solo en /roms; los modelos de IA
  siguen de solo lectura). Lo que habia en `/usuario/roms` se lleva solo, comprobado, sin pisar nada y quitando repetidos.
- En la ficha, "Elegir imagen" / "Cambiar caratula": una imagen tuya como caratula, con vista previa; gana a las descargadas.
- En la ficha, "Editar descripcion": tu texto de cada juego en lugar de la sinopsis (y el jugador lo usa); se puede restaurar.
- La busqueda de ROM va en un hilo (la ventana se abre al momento) y la caratula de al lado de cada ROM se mira una vez, no en
  cada cambio: con muchas ROM ya no se para el sistema. Detalle: `docs/PARCHE_732_CONSOLAS_ARREGLOS.md`.

<!-- SOMA_731_DECONSTRUCTOR -->
### El Deconstructor: un juego de Game Boy, desmontado y vuelto a montar (731)
- En la ficha de un juego tuyo de Game Boy o Game Boy Color, "Deconstruir" deja en `/usuario/deconstruidos/<juego>` su codigo
  en ensamblador (un archivo por banco), sus graficos en PNG (tiles, sprites, fondos), paletas, ondas y musica (VGM y WAV), con
  `juego.txt` y un LEEME. "Reconstruir la ROM" la vuelve a montar: identica si no se toca, y con tus cambios si se toca un .asm o
  un PNG. La ida y vuelta se comprueba antes de guardar. En x86_64 todo en el proceso `decosvc` (ring 3). Ordenes `megadrive
  deconstruye|reconstruye|deconstructor`. Detalle: `docs/PARCHE_731_DECONSTRUCTOR.md`.

<!-- SOMA_730_SINOPSIS -->
### La Juegoteca, completa: sinopsis y "de que va" (730)
- 1.466 juegos con sinopsis (antes 449): 864 nuevas escritas para SOMA, las 174 cortas completadas, y la ficha copiada entre
  nombres de region y entre la Neo Geo y la Neo Geo CD. Los 11.552 restantes llevan un resumen hecho con sus datos, que dice que
  lo es. Franquicias de libretro (3.676), anio y genero de toda la Neo Geo, sin los "???" de la base. Auditoria
  (`tools/juegoteca_auditoria.py`) en `make test`. El jugador entiende "de que va el Sonic de Mega Drive". Detalle:
  `docs/PARCHE_730_SINOPSIS.md`.

<!-- SOMA_729_PANTALLA_COMPLETA -->
### El jugador: "en pantalla completa" (729)
- "Quiero jugar al Sonic de Mega Drive en pantalla completa": abre el juego y maximiza Consolas. Detalle:
  `docs/PARCHE_729_PANTALLA_COMPLETA.md`.

<!-- SOMA_728_CAJAS -->
### Consolas: cajas de juego hechas aqui (728)
- Sin caratula descargada, cada juego tiene una caja como las de la epoca: lomo negro con la consola, dibujo segun el genero,
  titulo con sombra, genero y anio. Y la ficha de un juego tuyo ya no ofrece descargarlo. Detalle: `docs/PARCHE_728_CAJAS.md`.

<!-- SOMA_727_MANDO_SOFA -->
### Consolas desde el sofa (727)
- Menu de pausa (continuar, guardar, cargar, reiniciar, controles, Juegoteca, cerrar) con raton, teclado o mando; la Juegoteca
  entera con el mando (cruceta con repeticion, A, B, Start, L/R para cambiar de consola); bienvenida con botones; vista "Juegos
  libres" y boton "Gratis" (descargar y jugar con un clic); buscar con faltas; "Continuar donde lo dejaste"; pantalla de carga.
  Detalle: `docs/PARCHE_727_MANDO_SOFA.md`.

<!-- SOMA_726_JUGADOR -->
### El jugador: el agente que lanza videojuegos (726)
- "Quiero jugar al Sonic de Mega Drive", "pon el ultimo juego", "sorprendeme con algo de Neo Geo", "que juegos tengo", "guarda la
  partida", "cierra el juego", "hazme un juego de Mega Drive de naves": desde el orbe, el chat, la voz o la Terminal, al momento y sin
  modelo. Busca con faltas y numeros dichos con letra, prefiere tus juegos, ensena la ficha si no tienes la ROM, descarga los libres,
  y vuelve donde lo dejaste (ranura 9). Detalle: `docs/PARCHE_726_JUGADOR.md`.

<!-- SOMA_725_CONSOLAS_REVISION -->
### Consolas: Crear juego con IA, caratulas, cortes de pantalla y Atari 7800 (725)
- "Crear juego" abre Crear con IA del Programador con el lenguaje Mega Drive (nuevo, con ideas de juegos de la consola). Las
  caratulas, si libretro no contesta, llegan de su repositorio de GitHub, y el aviso distingue "sin conexion" de "no hay". El
  cuadro del juego se copia en el retrazado vertical (sin cortes). MARIA recuerda su modo de escritura; SuperGame de 144 KB.
  Detalle: `docs/PARCHE_725_CONSOLAS_REVISION.md`.

<!-- SOMA_724_BARRAS_NEOGEO -->
### Consolas: barras que se arrastran y Neo Geo AES / MVS (724)
- Las barras de desplazamiento (rejilla, lista de consolas y, nueva, la ficha de cada consola) se arrastran y, pulsando en la
  pista, pasan una pagina. La Neo Geo se elige AES, MVS o Auto (boton de region, `megadrive neogeo auto|aes|mvs`, se recuerda) y
  busca su BIOS; el MVS tiene su reloj uPD4990 en hora. Detalle: `docs/PARCHE_724_BARRAS_NEOGEO.md`.

<!-- SOMA_723_CREADOR_MD -->
### Consolas: crear juegos de Mega Drive en Python, con la IA (723)
- "Crear juego" en la Juegoteca: un .py (from megadrive import *) en /usuario/roms/megadrive, abierto en el Programador para
  pedirselo a la IA. Se compila al abrirlo (en ring 3) a una ROM con un motor 68000 y se juega como cualquier otra.
  Ordenes: `megadrive crea [nombre|ayuda]`, `megadrive comprueba <ruta.py>`. Detalle: `docs/PARCHE_723_CREADOR_MD.md`.

<!-- SOMA_722_ICONOS -->
### Consolas: iconos vectoriales (722)
- La barra y la Juegoteca, con iconos de linea suavizados (md_iconos.inc) en lugar de texto; cada uno dice su nombre en un globo
  al pasar el raton y se ilumina. Detalle: `docs/PARCHE_722_ICONOS.md`.

<!-- SOMA_721_DESCARGAS -->
### Consolas: descargar juegos desde la ficha (721)
- 65 juegos libres (homebrew de GB, GBC y GBA con licencia declarada, de Homebrew Hub) con "Descargar gratis": enlace fijado a un
  commit y verificado con SHA-256. Para el resto, "Descargar..." desde una direccion que pegas tu (solo se guarda si es una ROM).
  Todo va a /usuario/roms/<consola>. Orden: `megadrive libres [baja <titulo>]`. Detalle: `docs/PARCHE_721_DESCARGAS.md`.

<!-- SOMA_720_CARPETA_ROMS -->
### Consolas: la carpeta de ROM, con una por consola (720)
- /usuario/roms/megadrive, /gameboy, /snes... (y /bios) se crean solas; "Carpeta ROM" las abre en Archivos y "Ordenar" lleva lo que
  bajaste a /usuario/Descargas a la carpeta de su consola. Orden: `megadrive roms [abre | ordena]`.
  Detalle: `docs/PARCHE_720_CARPETA_ROMS.md`.

<!-- SOMA_719_CONSOLAS_RITMO -->
### Consolas: las demas, sin ralentizaciones (719)
- Atari Lynx: Suzy dormia a la CPU el triple de la cuenta mientras pintaba sprites (sus relojes se multiplicaban otra vez por 3); un
  sprite de pantalla completa costaba mas de un cuadro. Ahora cobra como Handy (37 % de un cuadro).
- Revisado el resto de consolas (DMA, motores de sprites, esperas): bien. Detalle: `docs/PARCHE_719_CONSOLAS_RITMO.md`.

<!-- SOMA_718_MD_FLUIDEZ -->
### Consolas: la Mega Drive, fluida con mucho en pantalla (718)
- La DMA del VDP se cobraba siempre como si fuera con imagen (diez veces de mas): a la 68000 le quedaba el 16 % del cuadro y los
  juegos con muchos objetos se ralentizaban. Ahora le queda el 89 %, como en la consola.
- VDP mas del doble de rapido, con la imagen identica punto a punto. Solo se salta un cuadro si de verdad vamos atrasados, el
  contador dice los cuadros que se ven y la ventana ya no pinta medias imagenes. Detalle: `docs/PARCHE_718_MD_FLUIDEZ.md`.

<!-- SOMA_717_REVISION_USUARIO -->
### Consolas: revision desde el punto de vista del usuario (717)
- La Juegoteca se abre en «Mis juegos» (solo lo que tienes) en cuanto hay ROM; las cuentas de la barra lateral se calculan
  una vez y no en cada repintado; las caratulas se buscan por un indice del catalogo. Filtros de imagen entre 2 y 4 veces
  mas rapidos (Nitida, Suave, Lineas, LCD y Pixel art). Detalle: `docs/PARCHE_717_REVISION_USUARIO.md`.

<!-- SOMA_716_MEGACD -->
### Consolas: Mega-CD (716)
- La CPU secundaria, la RAM de programa, la Word RAM (2M y 1M), el gate array, el CDC, el procesador de graficos, el PCM RF5C164 y
  el CD de audio, sobre la Mega Drive; una BIOS propia en las dos CPU (arranque, llamadas del CD y memoria de partidas), para
  jugar sin la de Sega. Su Juegoteca, con 248 juegos. Detalle: `docs/PARCHE_716_MEGACD.md`.

<!-- SOMA_715_NEOGEO_CD -->
### Consolas: Neo Geo CD (715)
- Discos (.cue con sus .bin, o .iso) que llegan al proceso del juego como un contenedor; la Neo Geo CD (sus RAM, la ventana de
  $E00000, la DMA, las interrupciones y el CD de audio) sobre la Neo Geo de `ng.c`; una BIOS propia, para jugar sin la de SNK; y los
  estados guardados de mas de 1 MiB, a trozos. Su Juegoteca, con 97 juegos. Detalle: `docs/PARCHE_715_NEOGEO_CD.md`.

<!-- SOMA_714_JUEGOTECA_COMPLETA -->
### Juegoteca: el catálogo completo de cada consola (714)
- Todos los juegos que salieron para cada sistema (12 581, de No-Intro y MAME por libretro-database), con año, desarrolladora,
  editora, género, jugadores y el nombre exacto de su carátula; las fichas escritas a mano siguen encima. El buscador de
  carátulas ya no adivina los nombres. Detalle: `docs/PARCHE_714_JUEGOTECA_COMPLETA.md`.

<!-- SOMA_713_NGP -->
### Consolas: Neo Geo Pocket y Pocket Color (713)
- Un TLCS-900/H nuevo, el K2GE (planos, sprites y paletas de gris y de color), los temporizadores con la micro-DMA, el Z80 de
  sonido con el T6W28, el reloj y la Flash; y una BIOS propia, para jugar sin la de SNK. Sus dos Juegotecas, con 5 y 16 juegos.
  Detalle: `docs/PARCHE_713_NGP.md`.

<!-- SOMA_712_LYNX -->
### Consolas: Atari Lynx (712)
- Un 65SC02 nuevo (pasa la prueba de Klaus Dormann), Mikey (temporizadores encadenados por eventos, la imagen, los cuatro canales
  de sonido, el cartucho) y Suzy (el motor de sprites entero y la unidad de calcular); y una ROM de arranque propia que descifra el
  cargador del cartucho con la clave pública del Lynx. Pantallas giradas. Su Juegoteca, con 16 juegos. Detalle:
  `docs/PARCHE_712_LYNX.md`.

<!-- SOMA_711_32X -->
### Consolas: 32X (711)
- Dos SH-2 nuevos (con la DIVU, la DMA, los temporizadores y el puerto serie del chip, y que se saltan sus esperas), el VDP del 32X
  mezclado con la imagen de la Mega Drive por la prioridad de cada punto, el sonido PWM, la cola DREQ y las interrupciones; y
  BIOS propias, para jugar sin las de Sega. La Mega Drive se engancha con `struct md_ext`. Su Juegoteca, con 16 juegos. Detalle:
  `docs/PARCHE_711_32X.md`.

<!-- SOMA_710_GBA -->
### Consolas: Game Boy Advance (710)
- Un ARM7TDMI nuevo, la imagen de los seis modos con sprites afines, ventanas y mezclas, la DMA, los temporizadores, Direct Sound
  y los canales de la Game Boy (ahora compartidos en `dmg_son.c`), SRAM, Flash y EEPROM; y una BIOS propia, para jugar sin la de
  Nintendo. Pasan las pruebas de jsmolka de ARM, Thumb, memoria, BIOS y partidas. Su Juegoteca, con 16 juegos. Detalle:
  `docs/PARCHE_710_GBA.md`.

<!-- SOMA_709_WONDERSWAN -->
### Consolas: WonderSwan y WonderSwan Color (709)
- Un V30MZ nuevo (el 80186 de NEC), la imagen de los dos modelos, sus interrupciones y temporizadores a 75 cuadros por segundo, el
  sonido, la SRAM y la EEPROM, y los juegos en vertical girados. Su Juegoteca: 9 juegos de cada una. Detalle:
  `docs/PARCHE_709_WONDERSWAN.md`.

<!-- SOMA_708_ATARI7800 -->
### Consolas: Atari 7800 (708)
- MARIA con sus listas de zonas y de objetos, los seis modos, el de caracteres, el DMA con huecos y la DLI; el RIOT, los dos botones
  y los cartuchos SuperGame. El sonido de la TIA lo comparte ahora con el 2600. Su Juegoteca, con 16 juegos. Detalle:
  `docs/PARCHE_708_ATARI7800.md`.

<!-- SOMA_707_GAMEBOY -->
### Consolas: Game Boy y Game Boy Color (707)
- Un emulador para las dos (SM83, la imagen con sus modos, la Color con sus paletas, bancos, HDMA y doble velocidad, el sonido en
  estéreo, MBC1, MBC2, MBC3 con reloj y MBC5 con la RAM a pilas); cpu_instrs de Blargg pasa entero. Su Juegoteca: 16 juegos de
  Game Boy y 13 de la Color. Detalle: `docs/PARCHE_707_GAMEBOY.md`.

<!-- SOMA_706_PCENGINE -->
### Consolas: PC Engine / TurboGrafx-16 (706)
- Las HuCards (también la de 3 Mbit y Street Fighter II), con el HuC6280, su VDC, su VCE y su sonido en estéreo, el multitap y los
  volcados de América al revés; su Juegoteca, con 16 juegos. Detalle: `docs/PARCHE_706_PCENGINE.md`.

<!-- SOMA_705_MSX -->
### Consolas: MSX (705)
- Cartuchos de MSX1 (sin mapeador y MegaROM Konami, Konami SCC, ASCII 8 y 16), con el AY-3-8910, el SCC y el teclado del PC
  entero; con tu BIOS o la libre C-BIOS en `roms/bios`. Su Juegoteca, con 16 juegos. Detalle: `docs/PARCHE_705_MSX.md`.

<!-- SOMA_704_COLECOVISION -->
### Consolas: ColecoVision (704)
- Con tu BIOS en `roms/bios`, el teclado numérico de los mandos en la fila de las cifras y el MegaCart; su Juegoteca, con 16
  juegos. Detalle: `docs/PARCHE_704_COLECOVISION.md`.

<!-- SOMA_703_SG1000 -->
### Consolas: SG-1000 (703)
- La primera consola de Sega, con un TMS9918A y un SN76489AN nuevos que también usarán la ColecoVision y el MSX, y su Juegoteca.
  La barra lateral de la Juegoteca se agrupa por fabricantes. Detalle: `docs/PARCHE_703_SG1000.md`.

<!-- SOMA_702_JUEGOTECA_PULIDA -->
### Juegoteca (7): repaso de uso (702)
- Teclado en la cuadrícula y en la ficha (flechas, Intro, Espacio, números para la nota, escribir para buscar), Jugar desde la
  tarjeta, *Seguir jugando*, desplazamiento suave, tarjetas que se levantan bajo el ratón y la ficha con el color de su carátula.
  Detalle: `docs/PARCHE_702_JUEGOTECA_PULIDA.md`.

<!-- SOMA_701_JUEGOTECA_ORDENES -->
### Juegoteca (6): las órdenes (701)
- `megadrive juegoteca`, `busca`, `nota`, `favorito`, `estado` y `apunta` desde la terminal; `megadrive <título>` abre tu ROM por
  su nombre en la enciclopedia; el buscador mira también editoras y otros nombres. Detalle (con lo que queda para los archivos
  protegidos): `docs/PARCHE_701_JUEGOTECA_ORDENES.md`.

<!-- SOMA_700_ENCICLOPEDIA_NINTENDO_SNK -->
### Juegoteca (5): la enciclopedia de Nintendo y SNK (700)
- 71 juegos de NES, Super Nintendo y Neo Geo (los de Neo Geo, con su nombre de MAME). La enciclopedia llega a 157 juegos de
  las siete consolas. Detalle: `docs/PARCHE_700_ENCICLOPEDIA_NINTENDO_SNK.md`.

<!-- SOMA_699_ENCICLOPEDIA_SEGA_ATARI -->
### Juegoteca (4): la enciclopedia de Sega y Atari (699)
- 86 juegos de Mega Drive, Master System, Game Gear y Atari 2600, con sinopsis, curiosidades y su nombre en libretro. Detalle:
  `docs/PARCHE_699_ENCICLOPEDIA_SEGA_ATARI.md`.

<!-- SOMA_698_CARATULAS -->
### Juegoteca (3): las carátulas (698)
- Las carátulas de tus carpetas (`caratulas`, `covers`, las de libretro, o al lado de cada ROM con su nombre) en las tarjetas y
  la ficha, decodificadas en imgdec (ring 3) por un hilo aparte sin parar la ventana. Con *Descargar carátulas* (o
  `megadrive caratulas descarga`), las que faltan llegan de libretro-thumbnails por netsvc. Detalle: `docs/PARCHE_698_CARATULAS.md`.

<!-- SOMA_697_JUEGOTECA_VENTANA -->
### Juegoteca (2): la ventana (697)
- Consolas abre en la Juegoteca: vistas por consola, favoritos y jugados hace poco, carátulas (atenuadas si no tienes el juego),
  buscador, género y orden; la ficha de cada juego (sinopsis, Jugar, favorito, estado, tu nota, tiempo, tus notas) y la de cada
  consola. Detalle: `docs/PARCHE_697_JUEGOTECA_VENTANA.md`.

<!-- SOMA_696_JUEGOTECA -->
### Juegoteca (1): la enciclopedia y tu colección (696)
- Fichas de las siete consolas y de sus juegos (año, estudio, género, sinopsis, curiosidades), tus ROM reconocidas por su nombre
  (No-Intro, GoodTools, MAME) y tu colección: favorito, nota, estado, tiempo jugado, última partida y notas. Detalle:
  `docs/PARCHE_696_JUEGOTECA.md`.

<!-- SOMA_695_FILTROS -->
### Consolas: modos de imagen (695)
- Botón **Imagen**: nítida, suave (bilineal), líneas de barrido, **CRT** (máscara de apertura, curvatura, viñeta), LCD y píxel
  art (Scale2x/3x). Se calculan en el proceso de ring 3 de la partida, en su núcleo, ya al tamaño de la ventana. Detalle:
  `docs/PARCHE_695_FILTROS.md`.

<!-- SOMA_694_NEOGEO_ZIP -->
### Neo Geo: los .zip de MAME y neogeo.zip (694)
- Los juegos como los guarda MAME (un archivo por chip) y la BIOS en `neogeo.zip`, leídos en el proceso de ring 3 con su CRC
  comprobado. Los cartuchos cifrados (KOF 99 en adelante, Metal Slug 3...) todavía no. Detalle: `docs/PARCHE_694_NEOGEO_ZIP.md`.

<!-- SOMA_693_NEOGEO_SONIDO -->
### Neo Geo: el sonido (693)
- El YM2610 entero: 4 canales FM (los del YM2612 de la Mega Drive), el SSG, los 6 ADPCM-A y el ADPCM-B, desde la ROM V del
  juego. Detalle: `docs/PARCHE_693_NEOGEO_SONIDO.md`.

<!-- SOMA_692_NEOGEO -->
### Consolas: la Neo Geo (692)
- Séptima consola, en su proceso de ring 3: 68000 y Z80, LSPC (381 sprites con contracción, encadenado y autoanimación, capa
  fija, paletas, temporizador de línea), BIOS que pone el usuario (AES o MVS por su nombre) y archivos `.neo` de hasta 96 MiB,
  que llegan al proceso a trozos sin pasar enteros por el núcleo. El sonido, en el 693. Detalle: `docs/PARCHE_692_NEOGEO.md`.

<!-- SOMA_691_ATARI_MANDOS -->
### Atari 2600: interruptores, paddles y SECAM (691)
- Encima del juego, la tira «Consola:» con Reset, Select, las dos dificultades y color/blanco y negro; los paddles con el ratón
  y la norma NTSC/PAL/SECAM. `megadrive consola ...` desde la Terminal. Detalle: `docs/PARCHE_691_ATARI_MANDOS.md`.

<!-- SOMA_690_ATARI2600 -->
### Consolas: el Atari 2600 (690)
- Sexta consola, en su proceso de ring 3: TIA dibujada por relojes de color (jugadores, misiles, bola, campo de juego, HMOVE,
  colisiones), su sonido, la RIOT y los cartuchos 1K/2K/4K/F8/F6/F4 (+SuperChip), FA, E0, E7 y 3F; NTSC, PAL y SECAM.
  Interruptores de la consola en el teclado (Intro = Reset, Mayús = Select, Q/W = dificultad, E = color). Detalle:
  `docs/PARCHE_690_ATARI2600.md`.

<!-- SOMA_689_CI -->
### Arreglo: «Compilar y arrancar (x86_64)» de GitHub (689)
- `fault-check` esperaba la Terminal de antes del 652 (ahora la salida larga se queda en su primera página). `make ci-nucleo`
  repite ese trabajo de GitHub con una orden. Detalle: `docs/PARCHE_689_CI.md`.

<!-- SOMA_688_SORT -->
### `sort -u -f -k -t` (688)
- `sort -rn -t , -k 2 balance.csv` ordena por la segunda columna; `-u` quita repetidos, `-f` sin mayúsculas. Detalle:
  `docs/PARCHE_688_SORT.md`.

<!-- SOMA_687_UNIX2 -->
### `date +FORMATO`, `history N`, `ls -S` (687)
- `date +%A %e de %B` → «jueves 10 de diciembre»; `history 3` las 3 últimas; `ls -S` por tamaño; `tree` con colores. Detalle:
  `docs/PARCHE_687_UNIX2.md`.

<!-- SOMA_686_SUBORDENES -->
### Tab completa las subórdenes (686)
- `papelera <Tab>` → lista, mueve, recupera, vacia; sacadas de la descripción de cada orden (43 órdenes). Detalle:
  `docs/PARCHE_686_SUBORDENES.md`.

<!-- SOMA_685_COLORES -->
### `ls` y `listar` con colores (685)
- Carpetas en azul, comprimidos en rojo, imágenes y medios en magenta, programas en verde; tamaños atenuados. Detalle:
  `docs/PARCHE_685_COLORES.md`.

<!-- SOMA_684_PARECIDO -->
### «¿Querías decir…?» para las rutas (684)
- «cd Documento» → «¿Querías decir cd Documentos? (Intro lo hace)»; igual con archivos y rutas largas. Detalle:
  `docs/PARCHE_684_PARECIDO.md`.

<!-- SOMA_683_EDICION -->
### Editar la línea como en bash, sin romper la ñ (683)
- Flechas y Retroceso letra a letra (antes partían la ñ y los acentos), Supr, Ctrl+←/→, Ctrl+U/K/W/L y `!$`. Detalle:
  `docs/PARCHE_683_EDICION.md`.

<!-- SOMA_681_QUIETA -->
### La Terminal en reposo casi no gasta procesador (681)
- El cursor deja de parpadear tras 10 s sin teclear (y sin foco) y el latido de seguridad es cada 4 s con todo quieto: de ~160 a
  15 recomposiciones por minuto. Detalle: `docs/PARCHE_681_QUIETA.md`.

<!-- SOMA_682_CI -->
### Arreglo: `make pruebas-lcm` no enlazaba (682)
- `shell_confirma_on` sin definir en la prueba del LCM (parche 678): la subida a GitHub se paraba. Detalle: `docs/PARCHE_682_CI.md`.

<!-- SOMA_680_MEMORIA -->
### La Terminal gasta mucha menos memoria (680)
- 228 KB → 89,5 KB por Terminal (el texto, seguido), las pestañas de detrás no guardan su imagen (−14,6 MiB con 4 pestañas), y
  líneas de hasta 511 bytes y 1500 líneas. Detalle: `docs/PARCHE_680_MEMORIA.md`.

<!-- SOMA_679_PESTANAS_VIVAS -->
### Varias Terminales con SOMA trabajando (679)
- Cada pestaña enseña y para solo lo suyo; lo que se pide mientras SOMA está ocupada se apunta y se hace después, en su
  pestaña. Detalle: `docs/PARCHE_679_PESTANAS_VIVAS.md`.

<!-- SOMA_678_DIARIO -->
### El día a día con SOMA desde la Terminal (678)
- «lee la receta de la paella» sin modelo; las preguntas de SOMA («¿Lo hago?») se contestan en la Terminal; «vacía la
  papelera» pregunta. Detalle: `docs/PARCHE_678_DIARIO.md`.

<!-- SOMA_677_EXPERTO -->
### cut, sed, awk, tr, seq, grep -c/-v y --help (677)
- Lo que echaba de menos quien viene de Linux, sin pasar por el modelo; y un alias tuyo gana a los sinónimos. Detalle:
  `docs/PARCHE_677_EXPERTO.md`.

<!-- SOMA_676_INTERMEDIO -->
### Comodines en grep/cat/head y redirecciones en la carpeta actual (676)
- `grep X *.txt` enseña los archivos que lo tienen; `echo a > f.txt` escribe en la carpeta actual y `>>` añade. Detalle:
  `docs/PARCHE_676_INTERMEDIO.md`.

<!-- SOMA_675_PRINCIPIANTE -->
### Lo que tropezaba un principiante (675)
- «cuánto ocupa Documentos» daba 0 bytes; «copia X a Fotos» daba el uso de las copias de seguridad; «mueve X a Documentos»
  desde otra carpeta renombraba el archivo; escribir el nombre de una carpeta ya entra en ella. Detalle:
  `docs/PARCHE_675_PRINCIPIANTE.md`.

<!-- SOMA_674_VARIABLES -->
### Variables y for en la Terminal (674)
- `X=1`, `export`, `$X`, `for f in *.txt; do cat $f; done`, `{1..5}`; while, if y `$(...)` explican qué usar. Detalle:
  `docs/PARCHE_674_VARIABLES.md`.

<!-- SOMA_673_PESTANAS -->
### Pestañas y paneles en la Terminal (673)
- Ctrl+T otra Terminal en pestaña, Ctrl+D al lado, Ctrl+AvPag/RePag cambia; o «nueva pestaña», «divide». Y ya no se cuela una
  línea «soma ~>» al cambiar de Terminal. Detalle: `docs/PARCHE_673_PESTANAS.md`.

<!-- SOMA_672_DICTADO -->
### Dictar órdenes en la Terminal (672)
- Mantén Alt y habla: «cat acta punto txt» se escribe `cat acta.txt`, «guion r» `-r`, «barra» `/`; «intro» al final la envía.
  Detalle: `docs/PARCHE_672_DICTADO.md`.

<!-- SOMA_671_CONFIRMA -->
### SOMA pregunta antes de lo que no se puede deshacer (671)
- Borrar para siempre, vaciar la Papelera, formatear, sobrescribir un archivo, apagar...: SOMA lo propone y la Terminal pregunta
  «¿Lo hago? (s/n)». Además: «borra X para siempre», `write "mi nota.txt"`, `rm -f "con espacios"`. Detalle:
  `docs/PARCHE_671_CONFIRMA.md`.

<!-- SOMA_670_BUSCAR -->
### Ctrl+F: buscar en la Terminal (670)
- Resalta y enseña la última vez que sale lo que se escribe, con «2 de 7»; Intro va a la anterior; Esc vuelve. Detalle:
  `docs/PARCHE_670_BUSCAR.md`.

<!-- SOMA_669_UNIX -->
### Para quien viene de Linux (669)
- `&&` y `;` paso a paso, tuberías con la carpeta actual (`ls | sort`, `cat x | wc -l`), `grep -r`, `find -name`, `du -sh`,
  `mkdir -p`, `cp -r`, comodines en `mv`/`cp`/`rm` y `head -3` funcionan en Mi unidad. Detalle: `docs/PARCHE_669_UNIX.md`.

<!-- SOMA_668_SINONIMOS -->
### Habla como quieras (668)
- `dir`, `cls`, `type`, `del`, `borrar`, `abre`, `atrás`, `salir`, `exit`, `top`, `free`, `man`, `sudo`, `!!`, «¿dónde estoy?»...
  se traducen a la orden de SOMA y se dice cuál es, para aprenderla. Nueva orden `abrir`. Salido de un *role play* con tres
  perfiles de usuario. Detalle: `docs/PARCHE_668_SINONIMOS.md`.

<!-- SOMA_667_SESION -->
### La Terminal sigue donde la dejaste (667)
- Al abrir la Terminal, también tras reiniciar, empieza en la carpeta donde estabas («Sigues en ~/Documentos/clase»).
  Detalle: `docs/PARCHE_667_SESION.md`.

<!-- SOMA_666_RECETAS -->
### Recetas: las últimas órdenes como una orden nueva (666)
- `alias rapido -u 2` guarda las 2 últimas órdenes como `rapido`, que las repite paso a paso; un alias con `;` también.
  `listar a*` ya lista la carpeta actual. Detalle: `docs/PARCHE_666_RECETAS.md`.

<!-- SOMA_665_AVISOS -->
### Respuestas de SOMA con formato y aviso al terminar (665)
- Las respuestas de SOMA en la Terminal salen con títulos, negritas, código y listas con color; si algo largo termina mientras
  estás en otra ventana, un aviso lo dice. Detalle: `docs/PARCHE_665_AVISOS.md`.

<!-- SOMA_664_VISTA -->
### `cat` de un CSV como tabla y de un Markdown con formato (664)
- En la Terminal, `cat balance.csv` enseña una tabla alineada y `cat notas.md`, títulos, negritas y código con color (para los
  agentes y las tuberías, el texto tal cual). Detalle: `docs/PARCHE_664_VISTA.md`.

<!-- SOMA_663_SIGUIENTE -->
### La siguiente orden, sugerida (663)
- Tras `extraer` propone entrar en la carpeta creada; tras `cd`, `ls`; tras `mkdir X`, `cd X`; tras `write`, `cat`. Tab la
  escribe. Detalle: `docs/PARCHE_663_SIGUIENTE.md`.

<!-- SOMA_662_EXPLICA -->
### `? <orden>`: qué haría, sin hacerlo (662)
- `? comprimir notas.zip clase -n 9` o `explica rm -f acta.txt`: SOMA explica qué haría la orden (y si borra o cambia algo),
  sin ejecutarla. Detalle: `docs/PARCHE_662_EXPLICA.md`.

<!-- SOMA_661_CLIC -->
### Doble clic en la salida (661)
- Un doble clic sobre una carpeta de la salida entra y la lista; sobre un archivo, lo abre con su aplicación; sobre un enlace,
  en el Navegador. Detalle: `docs/PARCHE_661_CLIC.md`.

<!-- SOMA_660_BLOQUES -->
### Cada orden, un bloque (660)
- El `>` de una orden que falla se pone en rojo; si tardó, lo dice (`(10 s)`); Copiar sin selección copia la salida de la
  última orden. Detalle: `docs/PARCHE_660_BLOQUES.md`.

<!-- SOMA_659_PROGRESO -->
### Barras de progreso y Ctrl+C en las órdenes largas (659)
- `comprimir` y `extraer` enseñan una barra con el porcentaje, lo hecho y lo que queda, y Ctrl+C las para. Detalle:
  `docs/PARCHE_659_PROGRESO.md`.

<!-- SOMA_658_MENU -->
### Tab abre un menú para elegir (658)
- Con varias opciones, Tab abre un menú junto al cursor (flechas o Tab, Intro escribe, Esc cierra), con la descripción de cada
  orden. Detalle: `docs/PARCHE_658_MENU.md`.

<!-- SOMA_657_ALIAS -->
### Alias guardados y `cd` que recuerda (657)
- `alias docs = cd ~/Documentos` (se guarda; `alias` los lista, `alias -q` los quita). `cd we` lleva a la carpeta más visitada
  cuyo nombre contiene «we»; `ir` es lo mismo que `cd`. Detalle: `docs/PARCHE_657_ALIAS.md`.

<!-- SOMA_656_TUBERIA -->
### Tuberías en lenguaje natural (656)
- `cat acta.txt | traduce al inglés`, `dmesg | ¿hay algún error?`, `listar Documentos | ¿cuál es el más grande?`: si detrás
  de la `|` no hay una orden, el modelo hace lo que se pide con lo que ha salido. Detalle: `docs/PARCHE_656_TUBERIA.md`.

<!-- SOMA_655_ERRORES -->
### Los errores, en rojo y explicados (655)
- Un error sale en rojo con «escribe ? y te explico qué ha pasado». `?` corrige nombres de archivo mal escritos sin modelo o,
  si no, el modelo explica qué ha pasado y propone la orden corregida, que Intro ejecuta. Detalle: `docs/PARCHE_655_ERRORES.md`.

<!-- SOMA_654_COLOR -->
### La línea de órdenes en color y el uso mientras se escribe (654)
- Orden conocida en verde, desconocida en rojo, frase para SOMA en cian, opciones y comillas con su color; tras «orden » sale
  su uso atenuado. Detalle: `docs/PARCHE_654_COLOR.md`.

<!-- SOMA_653_DESHAZ -->
### `rm` manda a la Papelera y `deshaz` vuelve atrás (653)
- En Mi unidad, `rm` manda a la Papelera (`rm -f` borra de verdad) y `mv` renombra sin copiar (también carpetas). `deshaz`
  vuelve atrás lo último movido, renombrado o mandado a la Papelera, también si se pidió con una frase. Detalle:
  `docs/PARCHE_653_DESHAZ.md`.

<!-- SOMA_652_PAGINA -->
### Salidas largas paginadas y un `help` que se entiende (652)
- Lo que no cabe en la Terminal se queda al principio con una barra «más» (Espacio avanza, Intro o q van al final);
  `help all` ya no sale cortado.
- `help` es una página corta por tareas, y todas las órdenes tienen tema (antes 142 en «Otros»). Detalle:
  `docs/PARCHE_652_PAGINA.md`.

<!-- SOMA_651_HISTORIAL -->
### El historial de la Terminal: sugerencias, Ctrl+R y entre reinicios (651)
- Mientras se escribe, la orden del historial que empieza igual aparece atenuada (Tab o la flecha derecha la escriben);
  Ctrl+R busca hacia atrás; el historial se guarda entre reinicios y `history` lo enseña. Las órdenes con claves no se guardan
  en el disco. Detalle: `docs/PARCHE_651_HISTORIAL.md`.

<!-- SOMA_650_CI_MAC -->
### La CI de macOS, en verde y vigilada (650)
- La CI de GitHub en el Mac (Apple Silicon) fallaba en pruebas que en Linux pasan: `sprintf` (obsoleta en el SDK de macOS; con
  `-Werror`, error) en cuatro pruebas y `__builtin_setjmp`, que clang no tiene en AArch64, en las ocho del motor matemático.
  Arreglado (`snprintf`; `src/core/salto.h` usa `setjmp` de la libc en AArch64 con libc y los builtins en el núcleo).
- Encontrado sin Mac: todas las pruebas compiladas además contra las cabeceras de macOS (zig cc) y ejecutadas en AArch64 con
  qemu. Queda como `make comprueba-mac` y `make comprueba-arm`, y `tools/audit.py --strict` (en `make ci`) avisa en Linux de
  lo que rompería el Mac. Detalle: `docs/PARCHE_650_CI_MAC.md`.
- De paso, dos fallos de memoria que en x86 no se veían: la IA de la Hoja leía más allá del final de su respuesta (la tabla
  podía salir con una fila de basura) y el aviso «Nota 1: escribe aquí» del Procesador de textos partía de un búfer sin
  inicializar.

<!-- SOMA_649_TERMINAL_VIVA -->
### Ctrl+C para parar y ver qué hace SOMA (649)
- Mientras SOMA trabaja en algo pedido desde la Terminal, la línea dice qué hace y cuánto lleva («SOMA: pensando · 12 s
  (Ctrl+C para parar)», «ejecutando listar ~/Documentos»), en su sitio. Ctrl+C para la misión, corta `python`, o descarta
  la línea a medias (con selección sigue copiando). Al terminar, cuánto ha tardado. Detalle: `docs/PARCHE_649_TERMINAL_VIVA.md`.

<!-- SOMA_648_AYUDA -->
### Ayuda interactiva en la Terminal (648)
- «? como comprimo una carpeta», «para que sirve grep», «¿que orden muestra la memoria?»: la orden exacta, su uso, un ejemplo
  y como pedirselo a SOMA con una frase. Sin modelo para lo habitual (tareas comunes, la orden nombrada, el LCM); con el modelo
  y la documentacion real de las ordenes que mas tienen que ver para lo demas. La orden queda como sugerencia atenuada en la
  linea (Tab la escribe). Detalle: `docs/PARCHE_648_AYUDA.md`.

<!-- SOMA_647_TERMINAL -->
### Una Terminal comoda (647)
- `cd` y `pwd`: la Terminal empieza en Mi unidad, el indicador ensena la carpeta (`soma ~/Documentos>`) y las ordenes de
  archivos entienden rutas relativas, `~`, `.` y `..`.
- Tab completa ordenes y rutas y ensena las opciones; «lsit» -> «¿querias decir listar?» (Intro la acepta); historial de 64
  sin repetidos; Ctrl+U; `ls` en Mi unidad con su tabla; `tree` y `find` en Mi unidad; `cat` con salto final; textos al dia
  (ls, grep, somafetch, stat) y el banner con el modelo elegido. Salido de un barrido de todas las ordenes en QEMU.
  Detalle: `docs/PARCHE_647_TERMINAL.md`.

<!-- SOMA_646_ORQUESTA -->
### SOMA orquesta lo que se le pide, y la Terminal entiende frases (646)
- Probado como una persona en QEMU con 47 peticiones de todo tipo y el modelo sustituido por un puente que deja ver cada llamada.
- La Terminal del escritorio entiende frases: «muestrame los archivos de Documentos que empiecen por a» (o `soma <mision>`) va
  a SOMA y lo que hace y responde sale en la propia terminal (antes «Comando no reconocido», o la respuesta en otra ventana).
  «copia la receta a Proyectos» ya no se confunde con la orden `copia`. La terminal de texto hace lo mismo.
- `listar [carpeta] [patron] [-c] [-d] [-f] [-r]`: archivos de una carpeta de Mi unidad con filtros (`listar Documentos a*`,
  `listar Descargas *.pdf -c`); la carpeta se dice como se diga («documentos», «clase», «Proyectos/web»). `ls` con comodines.
- Con las palabras de la persona y sin modelo: listar y contar con filtros, crear carpetas, renombrar, mover, copiar, borrar
  (a la Papelera), comprimir, leer y buscar por contenido; resumir, traducir o explicar un archivo, con su contenido en una
  llamada al modelo (`src/agent/orquesta.c`, `arch_lista.c`, `ar_archivos` y `ar_accion_archivo` en `agent_ruta.c`).
- El bucle del modelo sabe donde estan los archivos (`/usuario`, no el antiguo `/mis_archivos`), conoce `listar`, `buscar` y
  las ordenes de las aplicaciones, y tiene `pide "<peticion>"` para encargar una parte a la aplicacion especialista: «lee el
  acta y hazme una presentacion con los acuerdos» se hace por pasos (listar, cat, write, pide). Las peticiones con dos tareas
  van al bucle; la respuesta directa ya no «hace» agendas ni contactos de palabra.
- La carta «en Word» va al Procesador de textos (no al Maquetador); «ocho diapositivas» son ocho, con las conclusiones; el
  Bloc de notas en vivo ya no abre la base de datos de la agenda; `cat`, `cp` y `mv` con rutas largas.
- Preguntar por lo que hay en pantalla («que significa el error que sale en la terminal», «que es ese icono», «haz una captura
  y dime que ves») copia la pantalla y se la pasa al modelo con vision desde cualquier sitio (antes solo desde el panel y con
  pocas frases), y el bucle del modelo tiene `mirar pantalla "<pregunta>"` para usarlo como un paso mas.
- El LCM se reentreno con los manifiestos de agenda, contactos, hoja, html, js, noticias, red local, Wikipedia y cc (el de
  fabrica no los conocia: 0 %). Aprende lo nuevo (agenda 94 %, contactos 100 %...) pero la puerta lo rechaza por poco (errores
  1,84 -> 2,05 %): no se instala. La base para la puerta se genera en `lcm/modelos/base_metricas.json` (no se sube). Detalle:
  `docs/PARCHE_646_ORQUESTA.md`.

<!-- SOMA_645_GITHUB_ESTABLE -->
### GitHub sin sorpresas y publicacion 641-645 (645)
- Las comprobaciones que cuentan van en maquinas fijas (ubuntu-24.04, macos-26): GitHub ya no las cambia por su cuenta. Un
  trabajo de aviso sigue a ubuntu-latest y macos-latest sin bloquear.
- `tools/github_check.py` reproduce la CI antes de subir con el gcc de GitHub, gcc 15 y gcc 12 (`tools/compiladores_github.sh`
  los instala); `CLAUDE.md` lo hace obligatorio en cada parche. Fuera cinco `a-*.d` que se colaron en el 643-644.
- Los tres fallos que quedaban en GitHub: el lanzador prepara el TLS en un hilo y no deja sin respuesta a la prueba 278 (macOS);
  `test_sbc_608` se omite sin ffmpeg (Ubuntu 26.04 ya no lo trae); `fault-check` vuelve a Ubuntu 24.04.
  Detalle: `docs/PARCHE_645_GITHUB_ESTABLE.md`.

<!-- SOMA_644_LANZADORES -->
### Todas las aplicaciones en el menu (644)
- Las categorias de Inicio se cortaban a las 9 aplicaciones: en Crear no salian Montaje ni Presentaciones, y en El equipo
  faltaban SSH, VPN, Primeros pasos, El Minero y Red local. Ahora cabe el catalogo entero, el compilador lo comprueba y
  `escritorio lateral prueba` mira categoria a categoria que no falte ninguna. Detalle: `docs/PARCHE_644_LANZADORES.md`.

<!-- SOMA_643_PROGRAMAS_MODULO -->
### Los programas grandes fuera del nucleo (643)
- La IA local, el reproductor de video, el navegador aislado, la voz, JavaScript, C, Python y el modelo del traductor de ordenes
  (LCM) salen de la imagen del nucleo x86_64 y van en el modulo de arranque `programas.mod`, con su huella SHA-256 compilada en
  el nucleo. La imagen baja de 41 a 29 MiB (31 % del limite) y ya no crece cuando crecen estos programas. Sin el modulo el sistema
  arranca igual. Detalle: `docs/PARCHE_643_PROGRAMAS_MODULO.md`.

<!-- SOMA_642_GCC15 -->
### GitHub con gcc 15 (642, prioridad 0)
- GitHub Actions usa ahora gcc 15 y todo fallaba. Arreglado: `put()` en `red.c`, `smb.c` y 17 copias mas (el limite del bufer se
  ve a simple vista; hace lo mismo), el nombre del proyecto de Montaje con `soma_str_put`, y `test_fuentes_517` (una declaracion
  que faltaba y dos escapes `\x` ambiguos). Probado con gcc 15.2, gcc 13 y gcc 12. Detalle: `docs/PARCHE_642_GCC15.md`.

<!-- SOMA_641_NUCLEO_96 -->
### Mas sitio para el nucleo x86_64 (641)
- La zona baja reservada pasa de 48 a 96 MiB: la imagen del nucleo puede llegar a 94 MiB (hoy 41, el 43,6 %). Probado con el mapa
  de memoria del T480s, QEMU con UEFI (2 GiB y 512 MiB) y todas las comprobaciones de la CI. La prueba larga (soak) ya no falla
  por una cache que se queda varias rondas. Detalle: `docs/PARCHE_641_NUCLEO_96.md`.

<!-- SOMA_640_GITHUB -->
### Puesta al dia para GitHub (640)
- README con el aviso de la publicacion 622-639, CLAUDE.md al dia, temas `montaje` y `presentaciones` en los exportadores.
- Las comprobaciones de GitHub Actions vuelven a pasar: dos pruebas que no compilaban (h264 616, vplay 252), una comparacion que
  clang no aceptaba, aarch64 (funcion duplicada y la imagen que llegaba al monton: el mapa de QEMU virt sube 32 MiB), la imagen
  x86_64 al 89 % (cinco buferes grandes al monton), el aviso de clave equivocada del LLM, las tablas de paginas en las pruebas de
  fugas y la pantalla de un programa de ring 3 que el escritorio tapaba. Detalle: `docs/PARCHE_640_GITHUB.md`.

<!-- SOMA_639_PRES_PRO -->
### Presentaciones (6): tablas, graficos, patron y alinear (639)
- Tablas (con estilo y una rejilla para escribir los datos) y graficos de columnas, barras, lineas, tarta y anillo; logo, pie de
  pagina y numero en todas las diapositivas; alinear en la diapositiva. En PowerPoint salen como tablas, graficos y campos de
  verdad, con las animaciones de entrada, y se vuelven a leer. La IA convierte tablas Markdown y bloques ```grafico.
  Detalle: `docs/PARCHE_639_PRES_PRO.md`.

<!-- SOMA_638_TACTIL_ELAN -->
### Pantalla tactil ELAN del T480s (638)
- Los informes de la ELAN 04f3:2398 (10 dedos, 116 bytes) llegaban partidos en paquetes de 64 y no se podian leer: ahora cada
  transferencia pide el informe entero. Detalle: `docs/PARCHE_638_TACTIL_ELAN.md`.

<!-- SOMA_637_TACTIL_REAL -->
### Pantalla tactil de verdad (637)
- Los toques valen tambien si la pantalla sigue en su modo raton (no acepto el modo multitactil), se lee el Contact ID que la
  Melfas/LG de los ThinkPad declara constante, y `tactil` dice si hay pantalla, si acepto el modo y cuantos informes manda;
  `tactil descriptor` saca su descriptor. Detalle: `docs/PARCHE_637_TACTIL_REAL.md`.

<!-- SOMA_636_PRES_IA -->
### Presentaciones (5): crear una presentacion con una frase (636)
- «Crear con IA» en la ventana, `presenta ia <frase>` o el agente: el tema, cuantas, el estilo, para quien, 4:3, animaciones,
  PDF o PowerPoint. El contenido sale de un archivo, del documento abierto, del modelo de IA, de la Wikipedia local o, si no
  hay nada, de un esqueleto (y lo dice). Queda abierta, guardada sin pisar otra, y Ctrl+Z la deshace. Detalle:
  `docs/PARCHE_636_PRES_IA.md`.

<!-- SOMA_635_PRES_PPTX -->
### Presentaciones (4): PowerPoint (635)
- Abrir .pptx (leido SOLO en el servicio aislado mimesvc, ring 3: marcadores con el sitio del diseno o del patron, vinetas y
  niveles, formas, imagenes, grupos, fondos, transiciones y notas) y exportar .pptx que abren PowerPoint, python-pptx y
  LibreOffice (tema, adornos, textos, formas, imagenes recortadas, transiciones, notas). Detalle: `docs/PARCHE_635_PRES_PPTX.md`.

<!-- SOMA_634_PRES_PRESENTAR -->
### Presentaciones (3): presentar (634)
- Pantalla completa con las transiciones (fundido, empuja, barrido, zoom) y las animaciones paso a paso; salta las ocultas; ir a
  una diapositiva por su numero; pantalla en negro o blanco; vista del orador con la siguiente, las notas y el reloj. Boton
  Presentar, Ctrl+Intro u orden `presenta presentar`. Detalle: `docs/PARCHE_634_PRES_PRESENTAR.md`.

<!-- SOMA_633_PRES_VENTANA -->
### Presentaciones (2): la ventana (633)
- El editor: miniaturas que se ordenan arrastrando, la diapositiva con asas y guias que pegan, texto que se edita en su sitio
  (viñetas, niveles con Tab), inspector del elemento y de la diapositiva, disenos y temas con vista previa, imagenes, formas,
  notas, deshacer, copiar y pegar elementos, guardar, abrir y PDF. Icono en el panel. Detalle: `docs/PARCHE_633_PRES_VENTANA.md`.

<!-- SOMA_632_PRES_NUCLEO -->
### Presentaciones (1): el nucleo (632)
- Presentaciones, el equivalente de PowerPoint: diapositivas con texto (vinetas, niveles, autoajuste), imagenes (decodificadas
  en ring 3) y 7 formas; 8 temas, 8 disenos con huecos, transiciones, animaciones y notas; archivo .pres; exportar a PNG y PDF;
  orden `presenta`. Detalle: `docs/PARCHE_632_PRES_NUCLEO.md`.

<!-- SOMA_631_MONTAJE_RING3 -->
### Montaje (10): exportar en ring 3 (631)
- La codificacion H.264 + AAC al exportar pasa a un proceso aislado de ring 3 (vplay en modo codificar), en paralelo con la
  composicion del siguiente fotograma; el nucleo valida todo lo que devuelve. La ventana repinta el progreso solo cuando avanza.
  Musica y voces en off, en dos filas de la pista. Detalle: `docs/PARCHE_631_MONTAJE_RING3.md`.

<!-- SOMA_630_MONTAJE_ACABADO -->
### Montaje (9): el acabado (630)
- Tira de miniaturas en la linea de tiempo (cada cuadro, su instante), cuatro estilos de titulo (abajo, centro, rotulo en banda,
  creditos que suben) con varias lineas, voz en off grabada con el microfono sobre la vista previa (baja la musica sola),
  WAV en el reproductor aislado y sonido normalizado a -16 dBFS al exportar. Detalle: `docs/PARCHE_630_MONTAJE_ACABADO.md`.

<!-- SOMA_629_MONTAJE_IA -->
### Montaje (8): el montaje automatico con IA (629)
- "SOMA, haz un montaje con los videos de ayer": entiende la peticion (fechas, duracion, estilo, formato, musica, titulo), busca
  el material por fecha, puntua cada fotograma, oye el pulso de la musica, elige lo mejor cortado al ritmo, monta y contesta.
  Boton Automatico en la ventana y orden `montaje auto`. Detalle: `docs/PARCHE_629_MONTAJE_IA.md`.

<!-- SOMA_628_MONTAJE_PRO -->
### Montaje (7): herramientas profesionales (628)
- Deshacer/rehacer (48 pasos), formatos 16:9, 9:16 y 1:1 con encaje por clip, preajustes de exportacion y calidad alta, J/K/L,
  bordes con flechas, marcadores, iman, autoguardado y atajos (?). Detalle: `docs/PARCHE_628_MONTAJE_PRO.md`.

<!-- SOMA_627_MONTAJE_FILTROS -->
### Montaje (6): filtros, color y velocidad (627)
- Por clip: 8 filtros (B/N, Sepia, Vivo, Calido, Frio, Cine, Antiguo, Drama), brillo, contraste, saturacion, temperatura y vineta,
  y velocidad de 0,25x a 4x (el sonido la sigue). Dialogo Ajustes (A) con vista previa en vivo; etiquetas en la linea de tiempo.
  Detalle: `docs/PARCHE_627_MONTAJE_FILTROS.md`.

<!-- SOMA_626_MONTAJE_SONIDO -->
### Montaje (5): el sonido (626)
- Sonido de los clips con volumen, silencio y fundidos; musica de fondo (hasta 8, con bucle) que baja sola bajo las voces; forma
  de onda en la linea de tiempo; vista previa con sonido; exportar con sonido AAC. Pestana Musica, pista de musica arrastrable,
  dialogo Sonido (V), silenciar (M). Detalle: `docs/PARCHE_626_MONTAJE_SONIDO.md`.

<!-- SOMA_625_AAC -->
### Montaje (4): codificador AAC propio (625)
- Codificador AAC-LC en enteros (MDCT por FFT, factores de escala por banda, Huffman 1-11, reserva de bits) y pista AAC en el
  MP4 con lista de edicion. La grabacion de pantalla con sonido sale ahora en .mp4 (AAC) en vez de .mov (PCM).
  Detalle: `docs/PARCHE_625_AAC.md`.

<!-- SOMA_624_MONTAJE_APP -->
### Montaje (3): la ventana del editor de video (624)
- Aplicacion Montaje al estilo de iMovie: biblioteca con miniaturas, visor con vista previa real, linea de tiempo con arrastrar
  para mover y recortar, cortar con S, transiciones, titulos y exportar con progreso. Icono en el panel y orden `montaje`.
  Detalle: `docs/PARCHE_624_MONTAJE_APP.md`.

<!-- SOMA_623_MONTAJE_PROYECTO -->
### Montaje (2): proyecto, transiciones, titulos y exportar a MP4 (623)
- Proyecto de hasta 64 clips (videos recortados o fotos con Ken Burns), transiciones corte/fundido/negro/desliza, titulos,
  archivo .montaje, y exportacion en segundo plano a MP4 H.264 (480p a 1080p) con el codificador propio. Ordenes `montaje ...`.
  Detalle: `docs/PARCHE_623_MONTAJE_PROYECTO.md`.

<!-- SOMA_622_MONTAJE_DECOD -->
### Montaje (1): fotogramas para editar (622)
- El reproductor aislado tiene un modo "fotogramas": decodifica desde el punto pedido y entrega los fotogramas de uno en uno, sin
  reloj, reducidos (promedio de area exacto) si se pide. Dos instancias a la vez (vpf_*). Orden `montaje fotogramas`. Base del
  editor de video. Detalle: `docs/PARCHE_622_MONTAJE_DECOD.md`.

<!-- SOMA_621_GITHUB -->
### Puesta al dia para GitHub (621)
- README con el aviso de la publicacion 539-620, CLAUDE.md al dia, tres temas nuevos en los exportadores (captura, equipo y
  sistema) y el indice de documentos. Detalle: `docs/PARCHE_621_GITHUB.md`.
- Arreglo: las pilas de los hilos pasan de 2 GiB a 384 GiB. En equipos con los dispositivos PCI desde 2 GiB (QEMU con OVMF y 2 GiB
  de RAM) la pagina de guarda de una pila podia quitar el mapa de la Ethernet y parar el arranque (uno de cada diez, desde el 606).
- `somafetch` ya no dice v0.2.

<!-- SOMA_620_EMOJI -->
### Emoji (620)
- Emoji en color (Noto Emoji, 354) en todo el texto del sistema y un selector con Control+. (o la orden `emoji`): categorias,
  recientes, flechas y Tab; lo elegido se escribe donde se estaba escribiendo. Detalle: `docs/PARCHE_620_EMOJI.md`.

<!-- SOMA_619_HUELLA -->
### Lector de huellas: deteccion (619)
- Reconoce el lector del T480s (Synaptics 06cb:009a) y otros de ThinkPad, lo ensena en Ajustes > Privacidad y con la orden
  `huella`, y la pantalla de bloqueo queda preparada para el dedo (sin controlador todavia: no se le manda nada al sensor).
  Detalle: `docs/PARCHE_619_HUELLA.md`.

<!-- SOMA_618_PRUEBAS -->
### Pruebas al dia (618)
- Tres pruebas que se habian quedado atras tras el 604 y el 607 (permiso del microfono, menu de GRUB con el modulo de fuentes y
  region de fuentes del disco). Detalle: `docs/PARCHE_618_PRUEBAS.md`.

<!-- SOMA_617_TACTIL -->
### Pantalla tactil (617)
- Pantallas tactiles USB (la del T480s y las de formato Windows) y punteros absolutos (la tableta de QEMU): tocar = clic,
  arrastrar, mantener o dos dedos = clic derecho, dos dedos = desplazar. Orden `tactil`. Detalle: `docs/PARCHE_617_TACTIL.md`.

<!-- SOMA_616_GRABACION_HD -->
### Grabacion de pantalla en HD nativo (616)
- Videos de la pantalla a tamano real y 30 tramas/s en H.264 (MP4; MOV con sonido), escritos mientras se graban (sin el limite
  de 48 MiB). Codificador y contenedor propios, comparados bit a bit con ffmpeg. Detalle: `docs/PARCHE_616_GRABACION_HD.md`.

<!-- SOMA_615_BATERIA -->
### Bateria en la barra (615)
- En un portatil, la pila con su % junto a la hora (ambar al 20 %, roja al 10 %, rayo al cargar); avisos al 20, 10 y 5 % y al
  cargarse; un clic da la carga, el tiempo y el modo de energia. Detalle: `docs/PARCHE_615_BATERIA.md`.

<!-- SOMA_614_CAPTURA_BARRA -->
### Captura de pantalla en la barra (614)
- Una camara en la barra: foto ya o en 5 s, video con o sin sonido y parar; grabando se ve un punto rojo. Detalle:
  `docs/PARCHE_614_CAPTURA_BARRA.md`.

<!-- SOMA_613_SMB -->
### Carpetas compartidas de la red (613)
- Orden `smb`: listar, bajar y subir archivos de Windows, Samba o un NAS (SMB2, NTLMv2, firma), en un proceso aislado; las
  credenciales se pueden guardar. Detalle: `docs/PARCHE_613_SMB.md`.

<!-- SOMA_612_BUSQUEDA -->
### Busqueda global (612)
- Al escribir en el orbe salen tambien los archivos de Mi unidad y los correos que lo contienen (por nombre y por contenido, sin
  tildes ni mayusculas). Orden `buscar`. Detalle: `docs/PARCHE_612_BUSQUEDA.md`.

<!-- SOMA_611_CORTAFUEGOS -->
### Cortafuegos de entrada (611)
- Servidor web y ping: todos, red local o nadie; cortar todo lo que entra; sigilo. Conexiones abiertas en Red local >
  Conexiones; orden `cortafuegos`. Detalle: `docs/PARCHE_611_CORTAFUEGOS.md`.

<!-- SOMA_610_REGISTRO -->
### Registro del sistema (610)
- El registro se guarda (cada minuto y al apagar) y se conserva el del arranque anterior; si la sesion no se cerro bien, se
  avisa. Monitor del sistema > Registro, con filtros; orden `registro`. Detalle: `docs/PARCHE_610_REGISTRO.md`.

<!-- SOMA_609_AVISOS -->
### Centro de avisos (609)
- Campana en la barra: los avisos con su hora, cuantos hay sin leer, «No molestar» y «Borrar todo». Orden `avisos`.
  Detalle: `docs/PARCHE_609_AVISOS.md`.

<!-- SOMA_608_BLUETOOTH_AUDIO -->
### Auriculares Bluetooth (608)
- Ajustes > Bluetooth: emparejar auriculares o un altavoz y todo el sonido va por ellos (A2DP, SBC a 44,1 kHz). Se reconectan
  solos; `bluetooth audio` y `bluetooth conecta <n>`. Detalle: `docs/PARCHE_608_BLUETOOTH_AUDIO.md`.

<!-- SOMA_607_FUENTES -->
### Fuentes del sistema sin limite de espacio (607)
- Las fuentes de SOMA van como modulo de arranque (`fuentes.srcfs`): sin los 4 MiB ni las 1023 entradas de la region del disco,
  y tambien en el pendrive, donde antes no habia. Detalle: `docs/PARCHE_607_FUENTES.md`.

<!-- SOMA_606_KASLR -->
### Direcciones al azar y paginas de guarda (606)
- El monton del nucleo y las pilas de los hilos cambian de sitio en cada arranque; las pilas de arranque, IST y de cada nucleo
  tienen pagina de guarda. Detalle: `docs/PARCHE_606_KASLR.md`.

<!-- SOMA_605_COPIAS -->
### Copias de seguridad (605)
- `copia hacer /usb/<medio> clave <contrasena>`: Mi unidad, cifrada (PBKDF2 + AES-GCM) e incremental (solo lo cambiado).
  `copia restaura`: un archivo o todo, en su sitio o aparte. Detalle: `docs/PARCHE_605_COPIAS.md`.

<!-- SOMA_604_PERMISOS -->
### Permisos e indicador de privacidad (604)
- Ajustes > Privacidad: camara, microfono, pantalla, Mi unidad y USB para las aplicaciones, el agente de IA y tus programas
  (por defecto, todo como antes). En la barra se ve lo que esta en uso. Orden `permisos`. Detalle: `docs/PARCHE_604_PERMISOS.md`.

<!-- SOMA_603_PAPELERA -->
### Papelera (603)
- Eliminar en Mi unidad mueve a /usuario/Papelera: Recuperar (vuelve a su sitio), Eliminar para siempre y Vaciar. Mayus+Supr
  borra para siempre. Orden `papelera`. Detalle: `docs/PARCHE_603_PAPELERA.md`.

<!-- SOMA_602_PLANIFICADOR -->
### Planificador con prioridades y apropiacion (602)
- Cuatro prioridades (audio, escritorio y entrada, normal, fondo), en turno de verdad entre iguales y con envejecimiento. Un
  proceso de ring 3 se desaloja en cuanto el audio o el escritorio tienen trabajo: el retraso de un hilo interactivo con un
  programa acaparando la CPU baja de 6,9 ms a 0,0 ms de media. Orden `planificador`. Detalle: `docs/PARCHE_602_PLANIFICADOR.md`.

<!-- SOMA_601_ACCESIBILIDAD -->
### Accesibilidad (601)
- Lector de pantalla (dice la ventana al cambiar; Control+Alt+L lee la activa, en orden y por columnas), alto contraste, colores
  invertidos o grises, lupa de 2x a 6x y teclas pegajosas. Ajustes > Accesibilidad y orden `accesibilidad`.
  Detalle: `docs/PARCHE_601_ACCESIBILIDAD.md`.

<!-- SOMA_600_IMPRESION -->
### Imprimir sin controladores (600)
- Impresoras de red IPP Everywhere: `imprimir buscar | usar <ip> | <archivo> [copias N] [doble] [gris] | estado`, y Imprimir en
  el procesador de textos. PDF si la impresora lo acepta; si no, PWG Raster a 300 ppp. Detalle: `docs/PARCHE_600_IMPRESION.md`.

<!-- SOMA_599_PROGRAMADOR_GRANDE -->
### El Programador sin el tope de 64 KB (599)
- Programas de hasta 2 MB (unas 50 000 lineas; antes 64 KB). El editor de SOMA Studio crece segun hace falta (32 MB, sin tope de
  lineas; antes 256 KB y 65 536 lineas). SOMA-LANG: 4096 variables y 2048 funciones. La peticion al modelo crece con el prompt.
  Los normalizadores dejan de ser cuadraticos. `wc` cuenta el archivo entero. Detalle: `docs/PARCHE_599_PROGRAMADOR_GRANDE.md`.

<!-- SOMA_598_LLM_SIN_CORTES -->
### Respuestas del modelo sin cortes (598)
- SOMA ya no limita lo que escribe el modelo (antes 8192/16384 tokens, o lo que pidiera cada aplicacion: 3000, 6000...; el motor
  local, 1024): solo el limite del propio modelo, o el que se fije con `llm-limites salida`. Todo va en streaming con plazo de
  inactividad (antes un plazo de reloj de 35 s a 5 min devolvia la respuesta a medias o nada). Si el modelo para por su limite, se
  le pide que siga (hasta 8 veces) y se junta. Nueva orden `llm-cortes`; la traza dice el limite enviado, por que paro y si SOMA
  corto. Detalle: `docs/PARCHE_598_LLM_SIN_CORTES.md`.

<!-- SOMA_597_BLUETOOTH_AJUSTES -->
### Bluetooth: sin congelar el escritorio y su página en Ajustes (597)
- `bluetooth` ya no para el escritorio (va en segundo plano). Nueva página Ajustes > Bluetooth: encender, mis dispositivos (estado
  y Olvidar), buscar y emparejar, y el código de los teclados en grande. Detalle: `docs/PARCHE_597_BLUETOOTH_AJUSTES.md`.
<!-- SOMA_596_BLUETOOTH_REARRANQUE -->
### Bluetooth: no tocar el adaptador mientras rearranca (596)
- Tras Intel Reset no se manda nada al adaptador hasta que vuelve; luego se reaniman EP0 y los extremos (o se reexplora el USB si
  el puerto se desactivó) y se pregunta la versión. Detalle: `docs/PARCHE_596_BLUETOOTH_REARRANQUE.md`.
<!-- SOMA_595_BLUETOOTH_SIN_AVISO -->
### Bluetooth: seguir aunque no llegue el aviso de arranque (595)
- Si el aviso no llega, se pregunta la versión y, si el firmware ya está en marcha, se sigue. `bluetooth diag` da los códigos xHCI
  de los fallos y cuándo pasaron. Detalle: `docs/PARCHE_595_BLUETOOTH_SIN_AVISO.md`.
<!-- SOMA_594_BLUETOOTH_ARRANQUE -->
### Bluetooth: el arranque del firmware en el T480s (594)
- El firmware ya se cargaba y se aceptaba en el T480s; faltaba ver su aviso de arranque, que puede llegar por bulk: el modo
  cargador sigue hasta que arranca. Detalle: `docs/PARCHE_594_BLUETOOTH_ARRANQUE.md`.
<!-- SOMA_593_BLUETOOTH_DIAG -->
### Bluetooth: `bluetooth diag` (593)
- Lo que contestó el adaptador al cargar el firmware y lo que pasó en el USB (extremos, trozos recibidos, último envío). Para
  encontrar por qué el T480s no carga el firmware. Detalle: `docs/PARCHE_593_BLUETOOTH_DIAG.md`.
<!-- SOMA_592_BLUETOOTH_CARGADOR -->
### Bluetooth: el firmware en el T480s de verdad (592)
- En modo cargador el Intel 8265 contesta a Secure Send por bulk con eventos sueltos (no dentro de un ACL): por eso el T480s decía
  «el adaptador rechazo la cabecera del firmware». El error dice ahora si no contestó o con qué estado. Detalle:
  `docs/PARCHE_592_BLUETOOTH_CARGADOR.md`.
<!-- SOMA_591_BLUETOOTH_SC -->
### Bluetooth (3): emparejamiento seguro y teclados con código (591)
- LE Secure Connections (ECDH P-256 con la clave del dispositivo comprobada en la curva, f4/f5/f6) y código de 6 cifras para los
  teclados: SOMA lo enseña en pantalla y se teclea en el teclado. Detalle: `docs/PARCHE_591_BLUETOOTH_SC.md`.
<!-- SOMA_590_BLUETOOTH_LE -->
### Bluetooth (2): ratones y teclados de bajo consumo (590)
- `bluetooth empareja` y `bluetooth olvida`: ratones y teclados Bluetooth LE emparejados (sin código), cifrados y con su HID por
  GATT; se reconectan solos. Todo lo que llega por radio, en el proceso aislado; el núcleo acota cada movimiento y tecla. Las
  claves, en `/etc/secreto/bluetooth.conf`. Detalle: `docs/PARCHE_590_BLUETOOTH_LE.md`.
<!-- SOMA_589_BLUETOOTH -->
### Bluetooth (1): encender y buscar (589)
- El adaptador Bluetooth del T480s (Intel 8265, con su firmware) y cualquier adaptador USB estándar: orden `bluetooth` para
  encender, apagar y buscar dispositivos cercanos (clásicos y de bajo consumo). La pila va en un proceso aislado de ring 3;
  el núcleo solo mueve paquetes. Por defecto, apagado. Detalle: `docs/PARCHE_589_BLUETOOTH.md`.
<!-- SOMA_588_COMPRESOR_AISLADO -->
### El Compresor, fuera del núcleo (588)
- ZIP, TAR, 7z, RAR y los comprimidos de un solo archivo se reconocen, listan, descomprimen y descifran en un proceso aislado de
  ring 3 (`arcsvc`), uno por operación; el núcleo solo le da los bytes y decide dónde se escribe. Un archivo que rompa un lector
  ya no tumba el sistema. Detalle: `docs/PARCHE_588_COMPRESOR_AISLADO.md`.
<!-- SOMA_587_HORA_RED -->
### La hora por la red (587)
- El sistema pone la hora solo al arrancar y cada 12 horas con la cabecera Date de varios servidores HTTPS (certificado verificado,
  dos que coincidan), por el cliente aislado. Desde entonces se comprueba la caducidad de los certificados. Orden `hora red`.
  Detalle: `docs/PARCHE_587_HORA_RED.md`.
<!-- SOMA_586_ACTUALIZA_SEGURA -->
### Actualizar sin miedo: la versión nueva a prueba y la vuelta a la anterior (586)
- Al grabar una versión nueva en el pendrive, la de antes se guarda y la nueva arranca a prueba: si no llega al escritorio, el
  siguiente arranque vuelve solo a la anterior. Entrada «SOMA - Versión anterior» en el menú y orden `actualizacion`.
  Detalle: `docs/PARCHE_586_ACTUALIZA_SEGURA.md`.
<!-- SOMA_585_CAJA_FUERTE -->
### La caja fuerte: una carpeta de Mi unidad cifrada (585)
- Lo que se guarda en `/usuario/Caja fuerte` va cifrado (AES-128-GCM) con la clave del llavero de la sesión y solo se lee tras
  desbloquear. Orden `caja`. Los nombres no se cifran; hasta 32 MB por archivo. Detalle: `docs/PARCHE_585_CAJA_FUERTE.md`.
<!-- SOMA_584_REPOSO -->
### Reposo con la pantalla apagada (584)
- Con la tapa cerrada o `reposo`: el escritorio deja de dibujar (de 20 a 1 despertar por segundo), se apaga la luz, el procesador
  ahorra, se pausa el vídeo y, al volver, se pide la contraseña si la hay. Suspender a RAM (S3) espera a un controlador de la
  gráfica Intel. Detalle: `docs/PARCHE_584_REPOSO.md`.
<!-- SOMA_583_MEDIA_WEBM -->
### MKV y WebM (VP9 y Opus) en el reproductor aislado (583)
- SOMA Media abre MKV y WebM con vídeo H.264, H.265 o VP9 (libvpx) y sonido AAC u Opus (libopus), en el proceso aislado de
  ring 3, con saltos por los Cues. Detalle: `docs/PARCHE_583_MEDIA_WEBM.md`.
<!-- SOMA_582_MEDIA_HEVC -->
### H.265 (HEVC) en el reproductor aislado (582)
- SOMA Media reproduce MP4 con vídeo H.265 de 8 bits (`hvc1` y `hev1`) con libhevc, el decodificador de Android, en el proceso
  aislado de ring 3. Detalle: `docs/PARCHE_582_MEDIA_HEVC.md`.
<!-- SOMA_581_MEDIA_AUDIO -->
### MP3, FLAC y Ogg Vorbis en el reproductor aislado (581)
- SOMA Media reproduce MP3 (minimp3), FLAC (dr_flac) y Ogg Vorbis (stb_vorbis) en el proceso aislado de ring 3, con pausa y
  saltos. Con un vídeo pesado, el sonido va primero y la imagen se ve aunque sea a saltos. Detalle: `docs/PARCHE_581_MEDIA_AUDIO.md`.
<!-- SOMA_580_MEDIA_MP4 -->
### MP4 (H.264 y AAC) en el reproductor, aislado y hasta 1080p (580)
- SOMA Media reproduce MP4, M4V, MOV y M4A en el reproductor aislado de ring 3 (el de YouTube), con pantalla completa, pausa y
  saltos. El reproductor aislado pasa de 854×480 a 1080p; los fotogramas ocupan memoria solo si el vídeo la usa.
  Detalle: `docs/PARCHE_580_MEDIA_MP4.md`.
<!-- SOMA_579_MEDIA_COMPLETA -->
### El reproductor, a pantalla completa y con la imagen suave (579)
- SOMA Media pasa a pantalla completa con F, doble clic, el botón de la imagen o `media completa`: imagen ajustada sin deformar,
  barra que se esconde sola, teclas y ratón para pausar, saltar y salir (Esc). El vídeo ampliado se escala en bilineal (antes, a
  bloques), en la ventana y a pantalla completa. Detalle: `docs/PARCHE_579_MEDIA_COMPLETA.md`.
<!-- SOMA_578_PRUEBAS_AL_DIA -->
### Las pruebas, al día (578)
- Las pruebas de la e1000e vuelven a enlazar tras el 575, y la de la región de fuentes avisa (en vez de fallar) con menos de
  512 KiB libres; falla por debajo de 384. Detalle: `docs/PARCHE_578_PRUEBAS_AL_DIA.md`.
<!-- SOMA_577_EMULADORES_FUERA -->
### Los emuladores de consolas, fuera del núcleo (577)
- Mega Drive, Master System, Game Gear, NES y Super Nintendo emulan en un proceso de ring 3 por partida (`emusvc`), con la ROM
  como única entrada y sin archivos, red, pantalla ni sonido; el núcleo x86_64 ya no lleva ningún emulador (152 KB menos de
  código). Cada cuadro sigue yendo a un núcleo secundario, ahora como hilo de ese proceso, y responde él mismo. Si una ROM rompe
  el emulador, se avisa y se para el juego; el sistema sigue. `make consolas-check` lo prueba con las cuatro consolas.
  Detalle: `docs/PARCHE_577_EMULADORES_FUERA.md`.
<!-- SOMA_576_DIRECCIONES_AZAR -->
### Los programas de ring 3, en direcciones al azar (576)
- Los programas de usuario (los servicios aislados que leen lo que llega de Internet: web, imágenes, PDF, correo, red, TLS; Python,
  JavaScript y el compilador de C) se enlazan como PIE estático y el núcleo los carga en un sitio al azar de su área de 12 MiB; la
  pila de todo proceso, en una página al azar de 4 MiB. Un fallo de memoria en uno de ellos ya no se explota con direcciones sabidas
  de antemano. El informe de un fallo dice dónde se cargó y la dirección dentro del ELF. `soma.aslr=off` lo apaga.
  Detalle: `docs/PARCHE_576_DIRECCIONES_AZAR.md`.
<!-- SOMA_575_AVISOS -->
### La red, ACPI y los servicios aislados avisan en vez de sondear (575)
- La tarjeta de red (virtio-net con MSI-X; Intel e1000e, la del T480s por cable, con MSI) avisa con una interrupción al recibir, y
  `netd` en reposo pasa de 10-40 a 1 despertar por segundo. El SCI de ACPI llega por el IOAPIC (tapa, botón de encendido, EC) y
  `acpisci` pasa de 10 a 1. El servicio aislado de ring 3 ya no mira cada 100 ms si tiene trabajo. Escritorio vacío en QEMU: de
  ~90 a ~30 despertares por segundo. Sin modo APIC, todo como antes. Detalle: `docs/PARCHE_575_AVISOS.md`.
<!-- SOMA_574_RENDIMIENTO -->
### Rendimiento: el antes y el después, y cómo medirlo en el T480s (574)
- `docs/RENDIMIENTO.md` recoge lo conseguido en QEMU (escritorio vacío: de ~2.000 a ~90 despertares por segundo y del 90 % al
  97-99 % en HLT; ventanas quietas de ~63 % a 93-95 %) y el procedimiento para medir el consumo en vatios en el T480s con `bateria`.
  `make perf-check` pasa a exigir lo de ahora con margen (8 % vacío, 25 % con una ventana, 250 despertares).
<!-- SOMA_573_IA_CIFRADA -->
### La IA de la red local, cifrada (573)
- El lanzador del servidor de IA abre un puerto con TLS (8443, `tools/ia_tls.py`) delante del servidor de siempre, con un
  certificado propio para su IP. En SOMA, `llm-config tls` pide el certificado al lanzador, lo fija en `/etc/tls_confianza.pem`
  (solo se confía en ese) y cambia el servidor a `https://`. HTTP sigue funcionando. Detalle: `docs/PARCHE_573_IA_CIFRADA.md`.
<!-- SOMA_572_COPIA_CON_RED -->
### Las copias con la memoria de los procesos, con red (572)
- Las copias entre el núcleo y un proceso de ring 3 se hacen con `rep movsb` y una tabla de recuperación: si la página del
  proceso falta en el momento de copiar, el fallo ya no tumba el sistema; la llamada devuelve EFAULT. Antes dependía solo de la
  comprobación previa. Además, la copia es más rápida que el bucle byte a byte. Detalle: `docs/PARCHE_572_COPIA_CON_RED.md`.
<!-- SOMA_571_FUZZ_ARCHIVOS -->
### Fuzzers para lo que llega de fuera: discos, comprimidos, consolas y partituras (571)
- `make fuzz-archivos` estropea volúmenes exFAT, NTFS y ext4, archivos ZIP, TAR, GZ, XZ, BZ2, 7z y RAR, ROM y partidas guardadas de
  NES, Master System, Super Nintendo y Mega Drive, y partituras ABC, y los lee con ASan y UBSan (una pasada corta va en `make test`).
  Ha encontrado y quedan arreglados: en NTFS, una lectura fuera del registro con el nombre de un atributo dañado, un desbordamiento
  al recorrer un índice dañado, una fuga de memoria y un desplazamiento indefinido; en las partidas guardadas de Super Nintendo,
  lecturas fuera de la tabla de muestras de una voz; en NES y Mega Drive, tres operaciones indefinidas con datos dañados.
  Detalle: `docs/PARCHE_571_FUZZ_ARCHIVOS.md`.
<!-- SOMA_570_CONSOLA_CON_LLAVE -->
### La terminal de texto pide la contraseña de la sesión (570)
- Con contraseña de sesión puesta, elegir «SOMA - Terminal (modo texto)» en el menú de arranque daba una terminal completa (por
  teclado o por la consola serie) sin pasar por la pantalla de bloqueo. Ahora la terminal pide la contraseña antes de aceptar
  órdenes, y lo mismo si el escritorio se cierra estando bloqueado. Sin contraseña puesta no cambia nada.
  Detalle: `docs/PARCHE_570_CONSOLA_CON_LLAVE.md`.
<!-- SOMA_569_REPOSO_VACIO -->
### Menos despertares con el escritorio vacío (569)
- Con el escritorio vacío y SOMA sin trabajo, el bucle del escritorio duerme hasta 50 ms (antes 8: 125 despertares por segundo).
  El servidor web ya no mira 20 veces por segundo si hay visitas: la pila TCP le avisa. `netd`, tras 30 s sin tráfico, mira cada
  100 ms, y cualquier envío lo vuelve a poner a 1 ms; sin tarjeta WiFi, su gestor mira cada 2 s. En QEMU: de 219 a 88 despertares por segundo y del 96 % al 98 % en HLT.
  Detalle: `docs/PARCHE_569_REPOSO_VACIO.md`.
<!-- SOMA_568_BARRA_CAJONES -->
### El Monitor del sistema en la barra; Ajustes y Calendario, siempre colgados de ella (568)
- Nuevo icono del Monitor del sistema a la izquierda de la red: abre el monitor como cajón pegado a la barra, igual que Ajustes,
  el Calendario, la ayuda y el menú de apagar. Ajustes, el Calendario y el Monitor salen así también desde el panel de SOMA o
  Inicio (Ajustes, en la página en la que estuviera). Mientras cuelgan de la barra no tienen botones de ventana: se recogen con
  su icono, Esc o un clic fuera; arrastrando el título se despegan y vuelven a ser ventanas normales, con sus botones.
  Detalle: `docs/PARCHE_568_BARRA_CAJONES.md`.
<!-- SOMA_567_PANEL_SUAVE -->
### El panel de SOMA entra sin sacudir el escritorio (567)
- Al abrir o cerrar el panel con ventanas abiertas, antes se estrechaba la copia entera del escritorio (fondo incluido) y al final
  se pintaba de golpe el fondo a su tamaño y las ventanas recolocadas. Ahora el fondo se queda quieto, tal y como queda, y solo se
  mueven las ventanas con su sombra; al terminar, su copia se funde en 120 ms con las ventanas pintadas de verdad.
  Detalle: `docs/PARCHE_567_PANEL_SUAVE.md`.
<!-- SOMA_566_PROGRAMADOR_PEQUENOS -->
### El programador, para modelos pequeños (566)
- SOMA-LANG acepta comas finales, `lista.push(a, b, c)` y llamar a funciones declaradas más abajo, y sus errores dicen qué se
  esperaba («Sobran argumentos: se esperaba ')' y aparece ','» en vez de «)»). El programador ya no se rinde en silencio cuando el
  modelo contesta sin código, da pistas concretas y, si la tarea es un juego, recibe un ejemplo de juego verificado.
  Detalle: `docs/PARCHE_566_PROGRAMADOR_PEQUENOS.md`.
<!-- SOMA_565_IA_SIN_RAZONAR -->
### «El modelo no ha contestado» cuando sí contestó (565)
- Con un modelo que razona antes de contestar, Partituras (y Documentos, Hoja, Oficina, Noticias, Problemas e Investigar) decía
  que el modelo no había contestado si gastaba todo el espacio razonando. Ahora se le pide otra vez, con el doble de espacio y que
  conteste directamente; y si tampoco, el aviso explica lo que ha pasado. Detalle: `docs/PARCHE_565_IA_SIN_RAZONAR.md`.
<!-- SOMA_564_CAPTURA_AVISADA -->
### El servicio de captura duerme hasta que le piden algo (564)
- Sin grabar, el hilo de las capturas de pantalla ya no mira cada 50 ms si tiene trabajo: duerme hasta que se lo piden (y la
  captura se hace al momento). 20 despertares por segundo menos en reposo. Detalle: `docs/PARCHE_564_CAPTURA_AVISADA.md`.
<!-- SOMA_563_AJUSTES_FUENTE -->
### La versión de Ajustes, sin recorrer las fuentes (563)
- Corrige un coste del 559: con Ajustes abierto y quieto, buscar la fuente en la lista se llevaba el 5 % de la CPU. Ahora la CPU
  activa baja del 13 % al 7 %. Lo que se ve es idéntico. Detalle: `docs/PARCHE_563_AJUSTES_FUENTE.md`.
<!-- SOMA_562_RELOJ_SIN_TIC -->
### Reposo sin tic fijo (562)
- Con la CPU sin trabajo, el reloj ya no interrumpe cada milisegundo: se programa para cuando despierte el primer hilo dormido y,
  al despertar, se recupera el tiempo transcurrido. En reposo, las interrupciones del reloj bajan de 1.000 a ~210 por segundo, y
  el reloj va más exacto que antes (desviación de 0-2 por mil frente al TSC). `irq reposo on|off`. Solo x86_64.
  Detalle: `docs/PARCHE_562_RELOJ_SIN_TIC.md`.
<!-- SOMA_561_HILOS_AVISADOS -->
### Hilos que duermen hasta que se les avisa (561)
- Los hilos de las teclas especiales y de la aplicación Memoria ya no miran cada 20-40 ms si tienen trabajo: duermen hasta que se
  les avisa. La espera del escritorio deja de despertar de más. Con el escritorio vacío, los despertares bajan a ~240 por segundo
  (eran ~1.180 en el 559) y la CPU activa en QEMU, al 3 %. Lo que se ve es idéntico. Detalle: `docs/PARCHE_561_HILOS_AVISADOS.md`.
<!-- SOMA_560_ESCRITORIO_ESPERA -->
### El escritorio espera a que pase algo (560)
- Con todo quieto, el bucle del escritorio duerme hasta el siguiente latido (como mucho 8 ms) en vez de 1 ms, y las teclas, el
  ratón, el texto de la consola y los turnos de pantalla lo despiertan al instante. Los despertares del sistema en reposo bajan
  de ~1.180 a ~400-590 por segundo. Si algo cambia en pantalla duerme 1 ms como antes. `escritorio espera on|off`.
  Detalle: `docs/PARCHE_560_ESCRITORIO_ESPERA.md`.
<!-- SOMA_559_AJUSTES_QUIETOS -->
### Ajustes dice cuándo cambia (559)
- En sus páginas sin datos vivos (Apariencia, Fuentes, Pantalla, Iconos, Acerca de, Avisos), abierta y quieta, la CPU pasa a
  estar activa el 16 % del tiempo (antes, el 37 %), sin más memoria. Las páginas con datos vivos se pintan como siempre. Lo que
  se ve es idéntico. Detalle: `docs/PARCHE_559_AJUSTES_QUIETOS.md`.
<!-- SOMA_558_PROGRAMAR_QUIETO -->
### Programar dice cuándo cambia, y las copias de ventana solo se guardan en el latido (558)
- Con Programar abierto y quieto, la CPU pasa a estar activa el 11 % del tiempo (antes, el 35 %). Mientras SOMA trabaja o corre
  un programa se pinta como siempre. A cambio, la copia de la ventana ocupa 4,4 MiB de RAM mientras está abierta.
- Corrige que una ventana con versión pudiera quedarse con un estado viejo si una tecla o un clic repintaba el escritorio a mitad
  (Programar no mostraba «Programa lanzado.» tras abrir una página en el Navegador). Detalle: `docs/PARCHE_558_PROGRAMAR_QUIETO.md`.
<!-- SOMA_557_MEDIA_QUIETA -->
### Media dice cuándo cambia (557)
- Con Media abierta y quieta, la CPU pasa a estar activa el 16,5 % del tiempo (antes, el 33 %). Mientras reproduce se pinta
  como siempre. Lo que se ve es idéntico. A cambio, la copia de la ventana ocupa 1,9 MiB de RAM mientras está abierta.
  Detalle: `docs/PARCHE_557_MEDIA_QUIETA.md`.
<!-- SOMA_556_YOUTUBE_QUIETO -->
### YouTube dice cuándo cambia (556)
- Con YouTube abierto y quieto, la CPU pasa a estar activa el 15 % del tiempo (antes, el 37,5 %). Mientras reproduce, carga o
  busca se pinta como siempre. Lo que se ve es idéntico. A cambio, la copia de la ventana ocupa 4,4 MiB de RAM mientras está
  abierta. Detalle: `docs/PARCHE_556_YOUTUBE_QUIETO.md`.
<!-- SOMA_555_MEDIOS_QUIETOS -->
### Captura, Cámara y Grabadora dicen cuándo cambian (555)
- Con una de ellas abierta y quieta, la CPU pasa a estar activa el 12-14 % del tiempo (antes, el 36-38 %). Mientras graban o
  transcriben se siguen pintando como siempre. Lo que se ve es idéntico. A cambio, la copia de la ventana ocupa 1,6-1,8 MiB de
  RAM mientras está abierta. Detalle: `docs/PARCHE_555_MEDIOS_QUIETOS.md`.
<!-- SOMA_554_TRES_QUIETAS -->
### Wikipedia, Discos y Noticias, en el latido tranquilo (554)
- Con una de ellas abierta y quieta, la CPU pasa a estar activa el 15 % del tiempo (antes, el 35-37 %; Noticias sin red, el
  21 %). Sus animaciones, la fecha y los «hace 5 min» se siguen pintando igual. Lo que se ve es idéntico. A cambio, la copia
  de la ventana ocupa 3-4,4 MiB de RAM mientras está abierta.
  Detalle: `docs/PARCHE_554_TRES_QUIETAS.md`.
<!-- SOMA_553_MAQUETADOR_QUIETO -->
### El Maquetador dice cuándo cambia (553)
- Con un documento abierto en la ventana del Maquetador y quieta, la CPU pasa a estar activa el 12 % del tiempo (antes, el
  33-35 %). Corrige además que el Procesador de textos que queda detrás no cambiara a la fuente al pulsar Tab en el Maquetador.
  Detalle: `docs/PARCHE_553_MAQUETADOR_QUIETO.md`.
<!-- SOMA_552_NAVEGADOR_QUIETO -->
### El navegador dice cuándo cambia (552)
- Con una página quieta, la CPU pasa a estar en reposo el 84 % del tiempo (antes, el 26-28 %; la CPU del anfitrión baja del
  72 % al 18 %). Las páginas que cargan o tienen algo en marcha se siguen dibujando como siempre. Lo que se ve es idéntico.
  Detalle: `docs/PARCHE_552_NAVEGADOR_QUIETO.md`.
<!-- SOMA_551_ARCHIVOS_QUIETOS -->
### Archivos dice cuándo cambia (551)
- Con Archivos abierto y quieto, la CPU pasa a estar en reposo el 86 % del tiempo (antes, el 70 %). Mientras se hacen las
  miniaturas de la cuadrícula se sigue dibujando como siempre. Lo que se ve es idéntico.
  Detalle: `docs/PARCHE_551_ARCHIVOS_QUIETOS.md`.
<!-- SOMA_550_NOTAS_QUIETAS -->
### Notas dice cuándo cambia (550)
- Con Notas abierta y quieta, la CPU pasa a estar en reposo el 86 % del tiempo (antes, el 70 %): solo se repinta cuando
  escribes, cuando SOMA escribe en vivo o cuando parpadea el cursor. Lo que se ve es idéntico.
  Detalle: `docs/PARCHE_550_NOTAS_QUIETAS.md`.
<!-- SOMA_549_PDF_QUIETO -->
### El lector de PDF dice cuándo cambia; abrir archivos ya no deja la ventana atrasada (549)
- Con el lector de PDF abierto y quieto, la CPU pasa a estar en reposo el 90 % del tiempo (antes, el 67 %).
- Corrige un fallo de los parches 546 y 548 que salió con el PDF: si se abría un archivo desde la consola o el agente y el
  escritorio dibujaba la ventana mientras se decodificaba, se quedaba la versión sin el documento hasta tocar algo. Ahora la
  versión sube también al terminar de abrir (PDF, visor de imágenes y Dibujar). Detalle: `docs/PARCHE_549_PDF_QUIETO.md`.
<!-- SOMA_548_IMAGENES_QUIETAS -->
### El visor de imágenes dice cuándo cambia (548)
- Con el visor abierto y quieto, la CPU pasa a estar en reposo el 84 % del tiempo (antes, el 63 %). Mientras se hacen las
  miniaturas de la galería se sigue dibujando como siempre. Lo que se ve es idéntico. Detalle: `docs/PARCHE_548_IMAGENES_QUIETAS.md`.
<!-- SOMA_547_TERMINAL_QUIETA -->
### La Terminal dice cuándo cambia (547)
- Con la Terminal abierta y quieta, la CPU pasa a estar en reposo el 95 % del tiempo (antes, el 70 %): solo se repinta cuando
  llega texto, cuando escribes o cuando parpadea el cursor. Lo que se ve es idéntico. Detalle: `docs/PARCHE_547_TERMINAL_QUIETA.md`.
<!-- SOMA_546_APPS_QUIETAS -->
### Dibujar dice cuándo cambia (546)
- Con Dibujar abierto y quieto, la CPU pasa a estar en reposo el 95 % del tiempo (antes, el 64-70 %): su ventana ya no se
  recompone 25 veces por segundo. Mientras la IA dibuja, se repinta como siempre. Lo que se ve es idéntico.
  Detalle: `docs/PARCHE_546_APPS_QUIETAS.md`.
<!-- SOMA_545_LATIDO_QUIETO -->
### Con todo quieto, el escritorio solo repinta la barra (545)
- Si ninguna ventana ha cambiado (y todas son de aplicaciones que avisan de sus cambios), el latido del escritorio solo vuelve a
  pintar la barra en lugar de la pantalla entera. Con el Monitor, la Hoja o la Calculadora abiertos y quietos, la CPU pasa a estar
  en reposo el 86-90 % del tiempo (antes, el 69-70 %). Lo que se ve es idéntico, píxel a píxel. `escritorio latido on|off`.
  Detalle: `docs/PARCHE_545_LATIDO_QUIETO.md`.
<!-- SOMA_544_PIXELES_IGUALES -->
### Ni un píxel distinto: `make pixeles-ref` y `make pixeles-check` (544)
- Captura cada pantalla en QEMU con el reloj fijo y sin red, antes y después de un cambio, y dice si alguna difiere en un solo
  píxel (lo que se mueve solo, como el orbe de la barra o un cursor, no cuenta). Detecta un cambio de una unidad en un color.
  Detalle: `docs/PARCHE_544_PIXELES_IGUALES.md`.
<!-- SOMA_543_RAM_MINIMA -->
### Si falta memoria para arrancar, el menú lo dice (543)
- Con menos de 64 MiB de RAM, GRUB no puede cargar el núcleo. Antes solo salía «error: out of memory» y «you need to load the
  kernel first», y nada por la consola serie; ahora el menú de QEMU explica en castellano que falta memoria y cuánta hace falta,
  también por la serie. Detalle: `docs/PARCHE_543_RAM_MINIMA.md`.
<!-- SOMA_542_PRUEBA_DUENOS -->
### Las pruebas de memoria ya no culpan a quien no es (542)
- Las pruebas de ventanas (`escritorio prueba`, `escritorio prueba todas` y la matriz de Horizonte) descuentan lo que reservan las
  demás aplicaciones mientras se mide: los 3,9 MiB que el navegador reserva al terminar de cargar después de cerrarse se le
  apuntaban al visor de imágenes, que no tiene ninguna fuga.
- `soak-check` ya no confunde una caché que va y viene con una fuga, y falla si en la segunda mitad la prueba de ventanas marca
  alguna aplicación. Detalle: `docs/PARCHE_542_PRUEBA_DUENOS.md`.
<!-- SOMA_541_FUZZ_WEB_ENLAZA -->
### El fuzzing del motor web vuelve a funcionar y entra en `make ci` (541)
- `make fuzz-web` no enlazaba desde el parche 526 (le faltaba el lienzo propio del texto del canvas) y nadie lo vio porque no se
  ejecutaba en la CI. Ahora enlaza y pasa 20 000 casos; `make test` (y por tanto `make ci`) hace una pasada corta de `fuzz-web` y
  `fuzz-js`, obligatoria en Linux x86_64. Detalle: `docs/PARCHE_541_FUZZ_WEB_ENLAZA.md`.
<!-- SOMA_540_FWCFG_UNA_VEZ -->
### El escritorio ya no pregunta a QEMU en cada vuelta si es una prueba (540)
- Se pregunta una vez y se recuerda. En QEMU con una entrada de prueba el escritorio vacío gastaba un 25 % más de CPU del
  anfitrión (13 % en lugar de 17-18 %). En un equipo real no cambia nada. Detalle: `docs/PARCHE_540_FWCFG_UNA_VEZ.md`.
<!-- SOMA_539_MEDIDA_BASE -->
### Medir el consumo: `make perf-check` (539)
- `tools/perfil_reposo.py` arranca SOMA en QEMU y, con el escritorio vacío y con cada aplicación abierta y quieta, mide cuánto
  tiempo está la CPU detenida, en qué funciones se va el resto, cuántas veces por segundo despierta cada hilo y cuánta memoria
  cuesta abrir y cerrar la aplicación. Es la referencia de los parches que bajan el consumo. Detalle: `docs/PARCHE_539_MEDIDA_BASE.md`.
<!-- SOMA_538_GITHUB -->
### Listo para GitHub: README, CLAUDE.md, exportadores e índice al día (538)
- El README cuenta lo nuevo de los parches 509 a 537 (el navegador, la memoria, la Wikipedia con `zim_a_soma.py`, la fluidez y
  Seppia con 1M de contexto); `CLAUDE.md`, el índice de documentos y los temas de los exportadores, al día. Detalle: `docs/PARCHE_538_GITHUB.md`.
<!-- SOMA_537_SEPPIA_1M -->
### Seppia con 1M de contexto (537)
- Seppia se arranca con la configuración nueva del lanzador del Mac (`seppia serve`, 1 048 576 tokens de contexto, UD-IQ4_XS,
  KV Seal3, DFlash2 INT8, visión BF16, puerto 8006, en su GPU): se reutiliza si ya está en marcha con ella, no se toca si hay otra
  y antes se mira la VRAM. SOMA adopta solo el contexto que anuncia el modelo y la salida recomendada, 16 384 tokens
  (`llm-limites` dice «automáticos»; `llm-limites auto` vuelve a eso), y a Seppia le pide con temperature 1.0 y top_p 0.95.
  Detalle: `docs/PARCHE_537_SEPPIA_1M.md`.
<!-- SOMA_536_SEPPIA -->
### Seppia (Qwen4-35B-A3B), el modelo de IA por defecto (536)
- `ejecutar.py` (menú de modelos de QEMU) y Ajustes > IA (el lanzador del servidor) ofrecen Seppia el primero y por defecto: lo
  arrancan con `~/seppia/start-q8.sh` o reutilizan el que ya esté en marcha, y SOMA lo usa en el puerto de siempre (8087) gracias a
  un reenvío a su puerto 8003. Detalle: `docs/PARCHE_536_SEPPIA.md`.
<!-- SOMA_535_WIKI_PC -->
### La Wikipedia se prepara en el ordenador: `zim_a_soma.py` (535)
- SOMA ya no usa ni convierte archivos `.zim`: se convierten una vez en el ordenador con `python3 zim_a_soma.py ARCHIVO.zim`
  (deja la carpeta `.swk` en `/Volumes/USUARIO/Wikipedia` y la comprueba).
- El sistema de archivos ya no recorre desde el principio la cadena de clusters en cada lectura de un archivo grande: se acaban
  los tirones de 1-2 s al leer artículos. Detalle: `docs/PARCHE_535_WIKI_PC.md`.
<!-- SOMA_534_COLUMNAS -->
### Columnas CSS en el navegador (534)
- `columns`, `column-count`, `column-width`, `column-gap`, `column-rule`, `column-fill` y `break-inside`: el texto se reparte en
  columnas equilibradas como en Chrome (periódicos, revistas, referencias de Wikipedia). Detalle: `docs/PARCHE_534_COLUMNAS.md`.
<!-- SOMA_533_JS -->
### JavaScript más rápido en bucles, cuentas y llamadas (533)
- Las variables locales se leen sin buscarlas por nombre y las cuentas con enteros no pasan por los decimales de software: un
  tercio menos de trabajo en bucles y llamadas. Detalle: `docs/PARCHE_533_JS.md`.
<!-- SOMA_532_ZOOM -->
### Zoom de página y Ctrl+F en el navegador (532)
- Ctrl + / Ctrl − / Ctrl 0 y Ctrl + rueda, con los pasos de Chrome; Ctrl+F busca en la página. Detalle: `docs/PARCHE_532_ZOOM.md`.
<!-- SOMA_531_ALPINE -->
### Alpine.js funciona (531)
- Las funciones `async` tienen su `AsyncFunction` y `new AsyncFunction(...)` crea funciones async de verdad (Alpine monta así sus
  expresiones). Detalle: `docs/PARCHE_531_ALPINE.md`.
<!-- SOMA_530_CSS -->
### `CSS.supports`, `@supports`, `min()`/`max()`/`clamp()` con % y CSS anidado (530)
- `@supports` se evalúa (antes se aplicaba siempre) y `CSS.supports` dice la verdad.
- `min(100%, 1200px)` y compañía se resuelven con el ancho real del contenedor, y las reglas anidadas (`&`) funcionan.
  Detalle: `docs/PARCHE_530_CSS.md`.
<!-- SOMA_529_MONTON -->
### El montón del núcleo devuelve la memoria que ya no usa (529)
- Cuando se libera el último bloque del montón y es grande, sus páginas vuelven al sistema. Tras cerrar el navegador:
  87 MiB, frente a 143 MiB antes del 527. Detalle: `docs/PARCHE_529_MONTON.md`.
<!-- SOMA_528_WIKI_SWK -->
### La Wikipedia en un formato propio, troceado y ligero (528)
- La aplicación ya no lee el `.zim`: lo convierte una vez a una carpeta `.swk`. Puede hacerlo SOMA en segundo plano o el
  ordenador con `tools/zim_a_soma.c`, que es mucho más rápido.
- Buscar cuesta una página de 4 KiB y leer un artículo, un bloque de unas decenas de KiB; el escritorio sigue fluido.
  Detalle: `docs/PARCHE_528_WIKI_SWK.md`.
<!-- SOMA_527_MEMORIA -->
### Cerrar el navegador devuelve su memoria (527)
- Al cerrar la ventana se para el proceso del motor web y se sueltan el fotograma y las pestañas. Tras cerrarlo quedan +41 MiB
  en vez de +82 MiB. Detalle: `docs/PARCHE_527_MEMORIA.md`.
<!-- SOMA_526_CANVAS -->
### Canvas 2D de verdad (526)
- `<canvas>` dibuja: trazados, relleno y trazo con antialias, degradados, recorte, texto, imágenes, `getImageData`, `Path2D`,
  `OffscreenCanvas`. Chart.js pinta sus gráficas igual que Chrome.
- `<img>` o `<canvas>` con `display: block` junto a texto ya no quedan a 0 × 0. El alfa de los colores CSS se redondea como en Chrome.
  Detalle: `docs/PARCHE_526_CANVAS.md`.
<!-- SOMA_525_CAPAS -->
### La rueda corre la página aunque tenga cabecera fija o pegajosa (525)
- La página se pinta en dos capas: el fondo se corre al momento y lo fijo se copia encima, quieto. Ya no hay que esperar un
  repintado por cada paso de rueda. Detalle: `docs/PARCHE_525_CAPAS.md`.
<!-- SOMA_524_CADENAS -->
### `s += x` deja de ser cuadrático (524)
- Concatenar en un bucle alarga la cadena en su sitio si solo la tiene esa variable: 50 000 vueltas de 5,5 s a 13 ms.
  Detalle: `docs/PARCHE_524_CADENAS.md`.

<!-- SOMA_523_NAVEGADOR -->
### Navegador: la rueda responde aunque la página trabaje; Vue y marked (523)
- El motor atiende el desplazamiento en mitad de scripts, hojas de estilo e imágenes (1,7 s → 0,3 s en una portada pesada);
  arreglados dos fallos del analizador de JavaScript (Vue 3 y marked ya cargan). Análisis frente a Chrome y plan:
  `docs/NAVEGADOR_ANALISIS_523.md`; detalle: `docs/PARCHE_523_NAVEGADOR.md`; banco de pruebas: `tools/banco_web/`.

<!-- SOMA_522_RED_REPOSO -->
### La red deja de gastar CPU sin tráfico (522)
- httpd ya no da vueltas 1 ms cada 21 ms (un 5 % de la CPU); netd y scrcapd se despiertan menos en reposo. Toca `httpd.c` y
  `thread.c` (netd) con permiso. Detalle: `docs/PARCHE_522_RED_REPOSO.md`.

<!-- SOMA_521_HEAP -->
### `heap` ya no se queda memoria (521)
- `heap` solo informa (la autoprueba, que reserva memoria hasta reiniciar, con `heap prueba`); el terminal dice «SOMA 0.3
  pre-beta» y la arquitectura real. Detalle: `docs/PARCHE_521_HEAP.md`.

<!-- SOMA_520_LETRA -->
### Letras bien espaciadas (520)
- Cada letra se coloca al cuarto de píxel (antes, al píxel entero): se acabaron los huecos desiguales entre letras («car dillo»).
  Detalle: `docs/PARCHE_520_LETRA.md`.

<!-- SOMA_519_TAPADAS -->
### Las ventanas tapadas no se pintan (519)
- Lo que tapan las ventanas de encima ya no se pinta: con 13 ventanas, fotogramas de 55 a 46 ms y sin vueltas de 100 ms.
  `escritorio tapadas off|on` para comparar. Detalle: `docs/PARCHE_519_TAPADAS.md`.

<!-- SOMA_518_SOMBRAS -->
### Con muchas ventanas abiertas el escritorio ya no va a tirones (518)
- Las sombras de las ventanas se recalculaban enteras en cada fotograma con más de 5 ventanas (la mitad del tiempo del fotograma):
  ahora su máscara no depende del tamaño y se comparte. Con 10 ventanas, fotogramas de 105 a 58 ms. `escritorio latencia` dice
  quién pide las recomposiciones. Detalle: `docs/PARCHE_518_SOMBRAS.md`.

<!-- SOMA_517_FUENTES -->
### Más fuentes en el escritorio, la interfaz, los documentos y el editor; letra más suave (517)
- 13 familias libres nuevas más Liberation Serif, con negrita de verdad, elegibles en los cuatro sitios y en el menú de fuentes del
  procesador de textos (y en DOCX/ODT/HTML con su nombre); el rasterizador muestrea el doble y suaviza mejor los bordes.
  Detalle: `docs/PARCHE_517_FUENTES.md`; licencias: `docs/FUENTES_517_LICENCIAS.md`.

<!-- SOMA_516_PROGRAMADOR -->
### El Programador arregla solo las llaves, paréntesis y comillas (516)
- Si el código del modelo no compila por la estructura (una `}` olvidada o de más, la `{` de un `while`, un `(` o una comilla sin
  cerrar), se repara mirando la sangría sin gastar otra llamada al modelo; si hace falta preguntarle, se le dice en qué línea está
  el bloque sin cerrar. Detalle: `docs/PARCHE_516_PROGRAMADOR.md`.

<!-- SOMA_515_FLUIDEZ -->
### La Wikipedia (y cualquier lectura larga del pendrive) sin bloquear el sistema (515)
- Las lecturas largas del pendrive se hacen a trozos y ceden la CPU (el USB esperaba girando y el núcleo es cooperativo: todo se
  congelaba); las imágenes de la Wikipedia reservan su hueco y no rehacen el artículo; `escritorio latencia` mide los parones.
  Detalle: `docs/PARCHE_515_FLUIDEZ.md`.

<!-- SOMA_514_SIN_GELATINA -->
### Sin la gelatina al arrastrar (514)
- Las ventanas vuelven a moverse rígidas al arrastrarlas; se quita la orden `escritorio gelatina`.
  Detalle: `docs/PARCHE_514_SIN_GELATINA.md`.

<!-- SOMA_513_WIKI -->
### Wikipedia rehecha (513)
- Abrir, buscar y cargar sin congelar el equipo; la lista por título se lee del archivo a demanda; búsqueda también por ruta
  (redirecciones); enlaces que se pulsan, Atrás y Adelante, Al azar, índice de secciones, desplazamiento con rueda, barra y teclado.
  Detalle: `docs/PARCHE_513_WIKIPEDIA.md`.

<!-- SOMA_512_PANEL -->
### El panel de SOMA: la lista se desplaza siempre, botón SOMA a su medida y la VPN a la vista (512)
- La lista del panel se arrastra con su barra o con el dedo; el botón «SOMA libre» mide lo que dice; la VPN y SSH, también en
  Internet. Detalle: `docs/PARCHE_512_PANEL.md`.

<!-- SOMA_511_CORREO -->
### El Correo deja de repintarse sin parar (511)
- Un cambio provocaba otro en la vuelta siguiente y la ventana se repintaba siempre; en QEMU ralentizaba todo.
  Detalle: `docs/PARCHE_511_CORREO.md`.

<!-- SOMA_510_ANIM_LIBRE -->
### Animaciones que no paran el ratón, la gota cae al suelo y la gelatina se nota (510)
- Durante apartar, traer, maximizar, cerrar y los cajones el puntero se mueve y un clic las termina. La gota de cerrar cae hasta
  perderse por abajo. La gelatina del arrastre, con un muelle más blando, se ve con un ratón de verdad.
  Detalle: `docs/PARCHE_510_ANIMACIONES.md`.

<!-- SOMA_509_TEMA_APPS -->
### El tema claro en todas las aplicaciones (509)
- Hoja, navegador, Partituras, PDF, Imágenes, Media, YouTube, Cámara, Captura y las demás siguen el tema claro; lo que es
  contenido (el papel de la hoja y de la partitura, la página web) se ve igual con los dos. La barra ya no se oscurece al pasar el
  ratón. Detalle: `docs/PARCHE_509_TEMA_APPS.md`.

<!-- SOMA_508_GITHUB -->
### Listo para publicar en GitHub (parches 468 a 507) (508)
- README (título, aviso de la publicación, Horizonte con la cola, la pantalla, el movimiento, la apariencia, las ventanas fluidas y
  los cajones de la barra), `CLAUDE.md` al día, temas `horizonte` y `cola` en los exportadores, el índice de documentos y los
  pasos de la CI repetidos en local. Detalle: `docs/PARCHE_508_GITHUB.md`.

<!-- SOMA_507_CAJONES -->
### Cajones de la barra: red, reloj y ayuda (507)
- El icono de red abre Ajustes por Redes como un cajón pegado a la barra; el reloj, el Calendario; la «?», la ayuda. Se recogen con
  un clic fuera, Esc o su icono, y se despegan arrastrando el título. Detalle: `docs/PARCHE_507_CAJONES_BARRA.md`.

<!-- SOMA_506_NOTICIAS -->
### Noticias: fotos siempre encuadradas (506)
- Cada foto se recorta y reduce a su hueco, sin taparle el texto a nadie; la primera noticia va en grande y, mientras llegan las
  fotos, hay un hueco con su dibujo. Detalle: `docs/PARCHE_506_NOTICIAS.md`.

<!-- SOMA_505_GENIO -->
### Ventanas fluidas y el desplazamiento del Procesador (505)
- Apartar y traer como un fluido que se pega y se despega de la barra; cerrar en una gota gelatinosa que cae y levanta ondas;
  arrastrar como gelatina, gastando menos que antes. `escritorio gelatina off` quita solo la gelatina del arrastre.
  La rueda vuelve a desplazar los documentos maquetados en el Procesador. Detalle: `docs/PARCHE_505_GENIO.md`.

<!-- SOMA_504_APARIENCIA -->
### Tema claro en las ventanas y Apariencia al momento (504)
- Con el tema claro, la barra de título de las ventanas ya no sale oscura. En Apariencia, el fondo y el tema se aplican al pulsarlos
  y la tarjeta sigue abierta, sin ralentizar el sistema. Las pruebas del orbe vuelven a compilar (`make pruebas-lcm`).
  Detalle: `docs/PARCHE_504_APARIENCIA.md`.

<!-- SOMA_503_CAJONES -->
### Menús que brotan de la barra, al estilo de Caelestia (503)
- Apagar, el clic derecho en las fichas o en SOMA, Todo lo abierto y el panel de SOMA son «cajones» del color de la barra, unidos
  a ella con curvas hacia dentro, que crecen desde la barra al abrirse y vuelven a ella al cerrarse.
  Detalle: `docs/PARCHE_503_CAJONES.md`.

<!-- SOMA_502_TEMA -->
### Tema claro (de día) y tema oscuro (de noche) (502)
- Panel de SOMA > «Fondo de pantalla y tema» o `escritorio tema claro|oscuro`. El claro invierte la luminancia de los colores de la
  interfaz conservando el tono; las imágenes y el contenido de documentos, PDF, web, vídeo… no cambian. El oscuro queda idéntico.
  Detalle: `docs/PARCHE_502_TEMA.md`.

<!-- SOMA_501_FONDO -->
### Fondo de pantalla (501)
- Seis fondos dibujados por SOMA a tu resolución (Aurora, Atardecer, Océano, Nebulosa, Bosque, Grafito) o cualquier JPEG/PNG.
  Panel de SOMA > «Fondo de pantalla», clic derecho en el escritorio vacío o `escritorio fondo …`. Detalle:
  `docs/PARCHE_501_FONDO.md`.

<!-- SOMA_500_VOZ_OSD -->
### Dictado con orbe vivo y tarjetas de volumen y brillo (500)
- Al mantener Alt, un orbe que late con la voz y dos arcos que ruedan, con la onda de lo que se oye; al transcribir, el orbe
  azul con tres puntos que giran. El volumen y el brillo del teclado salen en una tarjeta con icono y barra que corre.
  Detalle: `docs/PARCHE_500_VOZ_OSD.md`.

<!-- SOMA_499_PAINT_REVISA -->
### SOMA revisa sus dibujos con la visión antes de dártelos (499)
- Antes de pintar un dibujo de la IA, el modelo con visión lo mira y, si no se reconoce o está mal compuesto, el ilustrador lo
  corrige (hasta 2 rondas), como ya hacían el Programador y el Maquetador. Detalle: `docs/PARCHE_499_PAINT_REVISA.md`.

<!-- SOMA_498_MOVIMIENTO -->
### Las ventanas se deslizan (y el destello ya no se queda atrás) (498)
- Al abrir y cerrar el panel, el escritorio se estrecha y se ensancha a la vez que el panel entra y sale; maximizar, restaurar,
  columnas y deshacer deslizan la ventana. Antes saltaban de un fotograma al siguiente.
- El destello del borde de una ventana que trabaja se quedaba donde estaba la ventana antes de apartarse (y encima del panel):
  ahora la sigue. `escritorio movimiento off|on`. Detalle: `docs/PARCHE_498_MOVIMIENTO.md`.

<!-- SOMA_497_PANTALLA -->
### SOMA mira la pantalla cuando se lo pides (497)
- «Analiza lo que estoy viendo», «explícame este error», «¿cómo hago esto?», «¿en qué botón le doy?»: SOMA envía al modelo con
  visión lo que había en pantalla al abrir el panel (sin el panel) y contesta con lo que ve. Detalle: `docs/PARCHE_497_PANTALLA.md`.

<!-- SOMA_496_COLA -->
### Cola de peticiones a SOMA, con pausa (496)
- Lo que se pide con SOMA ocupada ya no se pierde: va a una cola que se ve en el panel (y con `agentes cola`).
- «Pausar lo de ahora y hacer esto ya»: se para en su próximo punto seguro y después se reanuda con lo hecho. Los dibujos siguen
  en Paint en paralelo. La cola reparte por carriles del modelo (programado; el agente atiende una misión a la vez).
- Arreglado: una misión con «)» colgaba al agente (`ar_wants_save`). Detalle: `docs/PARCHE_496_COLA.md`.

<!-- SOMA_495_PANEL_TEXTO -->
### Se ve todo lo que escribes a SOMA y la conversación se desplaza (495)
- El campo del panel crece hasta 4 líneas y admite los 255 caracteres de SOMA (antes una línea cortada y 159 caracteres).
- La conversación se mueve con la rueda, las flechas y arrastrando la barra (antes se descartaba el desplazamiento).
  Detalle: `docs/PARCHE_495_PANEL_TEXTO.md`.

<!-- SOMA_494_WIKI_PENDRIVE -->
### La Wikipedia copiada al pendrive ya se encuentra (494)
- Las ZIM recientes de Kiwix (formato 6.3) se abren: la lista por título se lee de dentro del archivo. Se ignoran los `._` que deja
  macOS, valen las ZIM partidas (`.zimaa`…) y se busca también en la raíz de USUARIO, en MODELOS y en los discos USB.
- Si hay un `.zim` que no se puede abrir, o ninguno, la Biblioteca lo dice. Detalle: `docs/PARCHE_494_WIKI_PENDRIVE.md`.

<!-- SOMA_493_NOTICIAS -->
### Noticias: DuckDuckGo primero, el maquetador investiga y las fuentes enlazadas (493)
- «Buscar con IA» busca en DuckDuckGo y solo completa con Google Noticias; las categorías leen antes canales de medios.
- «busca las noticias actuales sobre X y hazme un resumen utilizando el maquetador» ya funciona: el maquetador busca primero,
  cita y enlaza las fuentes, y si no encuentra nada no se lo inventa. En el panel de SOMA, un clic en un enlace abre el Navegador.
  Detalle: `docs/PARCHE_493_NOTICIAS.md`.

<!-- SOMA_492_ARRANQUE -->
### Elegir al arrancar: escritorio, terminal o a prueba de fallos (492)
- El menú de GRUB, más claro: **Escritorio**, **Terminal (modo texto)** y **Modo a prueba de fallos** (drivers opcionales
  apagados, sin `init.sh` ni `autoexec`, con tus archivos; la barra lo dice). Lo demás, en «Más opciones», sin perder ninguna.
- En QEMU el menú sale 3 s; las pruebas automáticas no esperan. Detalle: `docs/PARCHE_492_ARRANQUE.md`.

<!-- SOMA_491_LIMPIEZA -->
### Fuera el código heredado del escritorio clásico (491)
- Unas 1750 líneas menos: iconos en órbita, vórtice al cerrar, capa de fondo, botones de apagar y cuadro de estado del escritorio,
  la ruta de teclas del orbe de fondo y los consejos de `ayuda.h`. Las aplicaciones hacen lo mismo.
- Arreglado de paso: la órbita invisible de las ventanas apartadas seguía respondiendo a clics en el escritorio vacío.
- El fotograma con ventanas, algo más ligero (fondo 5,6 → 3,7 ms en QEMU). Detalle: `docs/PARCHE_491_LIMPIEZA.md`.

<!-- SOMA_490_HZ_SIN_CONSEJOS -->
### Sin la tarjeta de consejos al iniciar (490)
- Al encender ya no sale «Consejo 1 de 6» abajo en el centro ni la bienvenida leída en voz alta: se abre el panel de SOMA, que
  ya dice qué hacer. El código del recorrido se ha quitado. F1 y «Más: la ayuda de SOMA» siguen igual (sin la casilla de los
  consejos). Detalle: `docs/PARCHE_490_HZ_SIN_CONSEJOS.md`.

<!-- SOMA_489_HZ_UNICO -->
### Un único escritorio, con la barra arriba (489)
- **El escritorio clásico y el orbe de agujero negro se han quitado** (unas 2900 líneas menos): SOMA Horizonte con el panel de SOMA
  es el único escritorio, en todas las plataformas.
- **La barra, arriba por defecto**; abajo en Ajustes > Pantalla y ratón, en la ayuda F1 o con `escritorio barra abajo`.
- **El orbe de SOMA sustituye al campo «¿Qué quieres hacer?»** a la izquierda de la barra (los dos abrían el panel).
  Detalle: `docs/PARCHE_489_HZ_UNICO.md`.

<!-- SOMA_488_HZ_IA_APPS -->
### La barra dice también cuándo piensa la IA de una aplicación (488)
- «componiendo en Partituras», «escribiendo tu documento», «pensando en tu hoja» en la barra y en el panel de SOMA, en vez de
  «libre» mientras la IA trabaja. Informe de la sesión de uso de esta tanda (483-488), comparado con Windows, macOS y GNOME, y lo que
  queda: `docs/EXPERIENCIA_DE_USO.md`. Detalle: `docs/PARCHE_488_HZ_IA_APPS.md`.

<!-- SOMA_487_HZ_PRIMEROS -->
### Primeros pasos y consejos en lenguaje de todos (487)
- En el paso de la IA, el botón principal ya no se salta la IA con una dirección escrita: Siguiente → Probar → Elegir → Siguiente.
- Sin jerga («LAN», «llama.cpp», «embeddings», «UTC (Linux, Mac)», «/voces», «primeros_pasos»), con tildes («España») y el consejo
  de los botones de la ventana sin el símbolo que la fuente no tenía. Detalle: `docs/PARCHE_487_HZ_PRIMEROS.md`.

<!-- SOMA_486_HZ_WEB -->
### Navegar sin sustos (486)
- **Con Horizonte, Esc ya no cierra el escritorio** (antes, en el navegador o con el escritorio vacío, dejaba la pantalla en modo texto).
- Página de inicio del navegador para personas (buscador y accesos), Alt+Izquierda/Derecha para atrás y adelante, menús con tildes.
  Las páginas de error son de un archivo protegido (`web_page.c`): anotado. Detalle: `docs/PARCHE_486_HZ_WEB.md`.

<!-- SOMA_485_HZ_FRASES -->
### El buscador entiende frases (485)
- «quiero escribir una partitura», «escribir una carta al ayuntamiento», «mandar un correo a Juan»: el panel de SOMA (e Inicio)
  propone la aplicación justo debajo de «Preguntárselo a SOMA». Las preguntas siguen sin proponer ninguna.
- «Buscarlo en Mis archivos» sin repetirse; Inicio opaco. Detalle: `docs/PARCHE_485_HZ_FRASES.md`.

<!-- SOMA_484_HZ_PANEL -->
### El panel de SOMA (484)
- **SOMA deja el fondo y pasa a un panel lateral.** La tecla Windows (o el campo o el orbe de la barra, o empezar a escribir con el
  escritorio vacío) lo abre a la izquierda; las ventanas se apartan a la derecha y, al cerrarlo, vuelven a su sitio exacto. En
  pantallas estrechas va por encima. Tiene el buscador de Inicio, las categorías, todas las aplicaciones y la conversación con
  SOMA: la respuesta llega en el panel, con formato, y se puede copiar, guardar en Documentos o parar.
- **Fondo en calma y menos CPU:** sin orbe animado; con el escritorio vacío el latido baja a 4 por segundo (19,2 % → 12,2 % de CPU
  del anfitrión para QEMU en reposo). `escritorio lateral off` vuelve al Inicio centrado y al orbe de fondo.
  Detalle: `docs/PARCHE_484_HZ_PANEL.md`.

<!-- SOMA_483_HZ_DATOS -->
### Tus archivos, a salvo y con su nombre (483)
- **Procesador de textos: un documento nuevo ya no pisa a otro.** Al guardarlo por primera vez toma el nombre de su primera
  línea («Carta al ayuntamiento.docx»); si existe, «... 2.docx». Guardar en `/tmp` avisa de que se borrará al apagar.
- **Partituras:** nombres con espacios y tildes, sin pisar otra partitura del mismo título; partes «Título (Instrumento).spt».
- **Archivos:** recuento real de cada carpeta, «Tu unidad USUARIO» en vez de «RamFS», tipo y vista previa de partituras, y
  vistas previas que dicen qué es cada archivo y con qué se abre. Detalle: `docs/PARCHE_483_HZ_DATOS.md`.

<!-- SOMA_482_HZ_ACTIVA -->
### Horizonte (H10c): activación (482)
- **Horizonte y el orbe mínimo por defecto en las instalaciones nuevas.** Quien ya tenía `/etc/escritorio.conf` con su elección
  la conserva; quien lo tenía sin ella ve una vez «SOMA tiene un escritorio nuevo: Probar el nuevo · Seguir como estoy».
- El clásico sigue: `escritorio horizonte off` o «Escritorio de siempre» en la ayuda (F1). Los arranques de prueba no cambian.
- `docs/HORIZONTE_FINAL.md`: qué se ha hecho, la matriz, las cifras, lo no ejecutado, los límites y el guion de pruebas con
  personas. `CLAUDE.md` con el mapa de Horizonte. Ver `docs/PARCHE_482_HZ_ACTIVA.md`.
<!-- SOMA_481_HZ_CORRIGE -->
### Horizonte: corrección de una prueba (481)
- `make ci` se paraba en `test_ayuda_maquina_294` desde el 473 (le faltaba el sustituto de `her_hz_on`). SOMA funcionaba bien;
  ahora la prueba compila y comprueba los textos de la ayuda con y sin Horizonte. Ver `docs/PARCHE_481_HZ_CORRIGE.md`.
<!-- SOMA_480_HZ_PULIDO -->
### Horizonte: pulido visual (480)
- El icono vectorial de cada aplicación en la barra, Inicio, Todo lo abierto, Alt+Tab, las pestañas y el título. Teclas
  dibujadas en los pies, iconos en el menú del clic derecho y en Deshacer.
- Etiquetas al pasar el ratón por cada elemento de la barra.
- La barra se reutiliza ya dibujada: con 10 ventanas, Horizonte cuesta lo mismo que el clásico. Ver `docs/PARCHE_480_HZ_PULIDO.md`.
<!-- SOMA_479_HZ_VALIDA -->
### Horizonte (H10a): validación de la serie (479)
- `escritorio prueba horizonte`: para cada aplicación, abrir, maximizar, restaurar, columna, pila, apartar, Deshacer, traer y
  cerrar, con la memoria y el montón. Resultado: 34 de 34 bien. Escenarios `matriz` y `estabilidad` (50 encendidos y apagados).
- Corregido: con Horizonte, el saludo de bienvenida habla de «¿Qué quieres hacer?» y de Inicio.
- Ver `docs/PARCHE_479_HZ_VALIDA.md` (incluye las cifras de rendimiento).
<!-- SOMA_478_HZ_SOMA -->
### Horizonte (H09): SOMA visible y discreta (478)
- La barra dice qué hace SOMA con un icono: libre, te escucha, buscando/pensando/escribiendo... (la fase real), respondiendo,
  leyendo en voz alta, **respuesta lista** (con un único pulso del orbe) o parando. Sin abrir nada ni quitar el foco.
- Clic derecho en SOMA: Parar (la vía de Esc) y Ver la conversación.
- `tools/hz_llm_falso.py`: modelo falso para probarlo en QEMU. Escenario `soma`. Ver `docs/PARCHE_478_HZ_SOMA.md`.
<!-- SOMA_477_HZ_PILAS -->
### Horizonte (H08b): pilas con pestañas (477)
- Dos o más ventanas en la misma columna forman una **pila**: comparten sitio y el título enseña una pestaña por cada una; un
  clic en la pestaña la trae encima. Se forma soltando en una columna ocupada o con «apilar» en el campo.
- Una ficha por pila en la barra («Terminal +1»). Las de debajo no se apartan ni se dibujan: con 10 ventanas en dos pilas,
  28 fotogramas/s frente a 19 con 10 flotantes. Apagar Horizonte las devuelve a su sitio.
- Escenario `pilas`. Ver `docs/PARCHE_477_HZ_PILAS.md`.
<!-- SOMA_476_HZ_COLUMNAS -->
### Horizonte (H08a): columnas (476)
- Arrastra el título de una ventana al borde izquierdo o derecho: se ofrece el hueco y al soltar ocupa esa columna (con 1920 px,
  también el centro, desde el borde de arriba). El separador entre dos columnas se arrastra respetando los mínimos.
- Sacarla: arrastrando su título o «Sacar de la columna». Entra en Deshacer. Sin ratón: «izquierda», «derecha»... en el campo,
  el clic derecho de su ficha o `escritorio columna izquierda|derecha|centro|soltar [N]`.
- Si no cabe, se avisa y no cambia nada; al cambiar de resolución se recalcula o vuelven a flotar.
- Pruebas: `test_hz_columnas_476` y el escenario `columnas`. Ver `docs/PARCHE_476_HZ_COLUMNAS.md`.
<!-- SOMA_475_HZ_TECLAS -->
### Horizonte (H07): tecla SOMA, tarjeta de rescate, Alt+Tab y la ayuda (475)
- Con una aplicación que se queda el teclado delante (Consolas, SSH, programas SOMA-LANG, `python` en el Terminal), la tecla
  SOMA abre una tarjeta: Volver, Ir al inicio, Todo lo abierto, Ayuda, Apagar. No pausa ni cierra nada.
- **Alt+Tab**: mantén Alt y pulsa Tab; tira de ventanas por uso reciente; al soltar Alt, delante. Tab solo no cambia.
- F1 y la «?» de la barra abren «Cómo se usa Horizonte», con cada tecla e icono dibujados. `escritorio ayuda`.
- Sin tocar `console.c`. Escenario `teclas`. Ver `docs/PARCHE_475_HZ_TECLAS.md`.
<!-- SOMA_474_HZ_ABIERTO -->
### Horizonte (H06): Todo lo abierto (474)
- Lista de todo lo abierto (a la vista por uso reciente, apartadas y SOMA con **Parar** si trabaja): se abre desde el hueco de
  la zona de fichas, «+N», el clic derecho en la barra, Inicio o `escritorio abierto`. Escribir filtra; cada fila dice su
  estado real (sin guardar, trabajando, maximizada, vídeo en pausa) y tiene su × (Supr), con la confirmación de siempre.
- Teclado completo y rueda; el orden no cambia mientras está abierta. Los consejos ya no tapan las superficies de Horizonte.
- `escritorio ventanas` dice el estado de SOMA. Corrección: cerrar desde la consola una apartada con cambios sin guardar pide
  confirmación. Escenario `abierto`. Ver `docs/PARCHE_474_HZ_ABIERTO.md`.
<!-- SOMA_473_HZ_VENTANAS -->
### Horizonte (H05): botones de ventana, Deshacer y clic derecho (473)
- Con Horizonte, cada ventana lleva **– □ ×** (apartar, maximizar al área útil, cerrar) que dicen su nombre al pasar el ratón.
  Doble clic en el título maximiza o restaura; arrastrar una maximizada la restaura bajo el ratón.
- Apartar y maximizar muestran 8 s un aviso con **Deshacer**. Cerrar una aplicación con cambios sin guardar pide una segunda ×.
- Clic derecho en una ficha de la barra o en un icono de la órbita: Poner delante, Apartar, Maximizar, Cerrar.
- `escritorio ventanas N apartar|traer|maximizar|cerrar` y `escritorio ventanas deshacer`; escenario `botones`.
  Ver `docs/PARCHE_473_HZ_VENTANAS.md`.
<!-- SOMA_472_HZ_CAMPO -->
### Horizonte (H04): el campo «¿Qué quieres hacer?» e Inicio (472)
- Con Horizonte, la tecla Windows y el campo de la barra abren **Inicio** (y se abre solo al arrancar sin ventanas). Lo escrito
  se busca en un catálogo con nombres en castellano, alias y verbos, sin IA y siempre igual (erratas incluidas); cada aplicación
  muestra su orden de consola. Si nada coincide claramente, Intro se lo pregunta a SOMA como en el orbe; `>` lo manda al
  Terminal; también abrir Mis archivos y buscar en Internet.
- Sin texto: ocho categorías y un recorrido de cinco tarjetas. Se puede dictar (Alt) en el campo. El Esc que cierra no llega a
  la ventana de debajo. `escritorio buscar TEXTO`.
- Pruebas: `test_hz_catalogo_472` (C y Python) y el escenario `campo`. Ver `docs/PARCHE_472_HZ_CAMPO.md`.
<!-- SOMA_471_HZ_BARRA -->
### Horizonte (H03): la barra (471)
- **Barra inferior**, apagada por defecto (`escritorio horizonte on|off`, se recuerda): campo «¿Qué quieres hacer?», una ficha
  por ventana (la de delante resaltada, las apartadas con borde discontinuo; un clic la trae), «+N» con la lista de todo lo
  abierto, orbe de SOMA, red, hora, ayuda y apagar (Apagar, Reiniciar y Bloquear, con confirmación).
- Con la barra, las ventanas viven en el área útil: al abrirse, moverse, redimensionarse, traerse o cambiar la resolución.
  Apagarla en caliente no cierra nada. Apagada, el escritorio es el de siempre.
- `escritorio tamano 1280x720` (resolución de trabajo, como en Ajustes) para probar a otras resoluciones.
- Pruebas: `test_hz_geom_471` (anfitrión) y el escenario `barra` de `make hz-check`. Ver `docs/PARCHE_471_HZ_BARRA.md`.
<!-- SOMA_470_HZ_IDENT -->
### Horizonte (H02): cada ventana con su número fijo (470)
- Cada ventana recibe al abrirse un número que conserva al apartarla y traerla y que no se reutiliza; registro de uso reciente.
  Es la base de la barra, la lista de todo lo abierto, Deshacer, Alt+Tab y las pilas. Sin cambios visibles.
- `escritorio ventanas` (lista con números y orden de uso) y `escritorio prueba todas`: las 35 aplicaciones que son ventanas se
  abren, se apartan, se traen y se cierran dos veces, con la memoria de vuelta. Ver `docs/PARCHE_470_HZ_IDENT.md`.
<!-- SOMA_469_HZ_ORBE -->
### Horizonte (H01): el orbe mínimo (469)
- **Orbe nuevo, opcional:** disco negro con aro claro, halo suave y tres órbitas finas (cian tú, violeta SOMA, gris el equipo)
  que pasan por delante y por detrás del disco y solo se avivan cuando su actor hace algo. `escritorio orbe minimo|clasico`; se
  recuerda en `/etc/escritorio.conf`. Por defecto, el clásico.
- Conserva todo lo del orbe: escribir y dictar, teleprompter, iconos en órbita, cerrar en el centro, orbe al frente.
- Más barato: en QEMU, la CPU con el escritorio vacío baja del 40 % al 28 % y desaparecen los fotogramas de más de 50 ms.
- Pruebas: `test_hz_orbe_469` (anfitrión) y el escenario `orbe` de `make hz-check`. Ver `docs/PARCHE_469_HZ_ORBE.md`.
<!-- SOMA_468_HZ_RED -->
### Horizonte (H00): red de seguridad del escritorio (468)
- Primer parche de la serie **SOMA Horizonte** (barra inferior, campo «¿Qué quieres hacer?», orbe minimalista, ventanas con
  Apartar y Cerrar, columnas y pilas). Este no cambia el sistema: añade cómo comprobar que los siguientes no rompen nada.
- `tests/test_hz_inventario_468.py` (en `make test`): la tabla de aplicaciones del escritorio contra `tests/hz_inventario_468.txt`
  (36 con icono y 1 sin icono); falla si cambia sin actualizar el inventario o si se repite una etiqueta.
- `tools/hz_recorrido.py` y `make hz-check`: recorrido del escritorio en QEMU con órdenes por `opt/soma/cmds` (ventanas y
  rendimiento) y capturas con `HZ_CAPTURAS=dir`.
- Informe de auditoría (inventario, rutas, franja inferior, línea base y correcciones al plan). Ver `docs/PARCHE_468_HZ_RED.md`.
<!-- SOMA_467_GITHUB -->
### Listo para GitHub: parches 431 a 466 (467)
- README al día: el aviso de lo nuevo arriba (431 a 467) y secciones nuevas **Wikipedia sin conexión** y **Red local**; en las
  aplicaciones, Media, los archivos .py/.c/.js, Wikipedia, Red local y las consolas en el núcleo; Noticias que busca con IA; el
  hardware nuevo (I219, WiFi n/ac, rueda, apagado); la estructura con los archivos nuevos.
- `CLAUDE.md`: guía para seguir el proyecto en una conversación nueva con Claude (qué es, mapa del código, cómo se compila y se
  prueba, la CI, las reglas de macOS, cómo son los parches, el estado y lo pendiente).
- `docs/INDICE.md`: un renglón por documento de parche, generado por `tools/indice_docs.py` (`--comprobar` dice si está al día).
- Exportadores: temas nuevos `compresor`, `partituras`, `problemas`, `wiki`, `redlocal` y `procesador`.
- Arreglos para que la CI no falle: `fault-check` esperaba el texto viejo de `media list` (cambió en el 435); las pruebas de la
  I219 (441 a 443) llevan ensamblador x86 y solo corren en x86_64 (el Mac de la CI es ARM); dos pruebas de Partituras pasaban a
  `pt_carga` una partitura sin inicializar (con clang se caían).
- Repetidos en local todos los pasos de `.github/workflows/ci.yml`. Ver `docs/PARCHE_467_GITHUB.md`.
<!-- SOMA_466_UNIDADES -->
### Problemas: análisis dimensional de las unidades (466)
- `magnitudes.c`: las unidades como las escriben los modelos (m/s^2, km/h, kg·m/s², J/(kg*K), cm³, kWh, ºC, %, €, con prefijos y en
  palabras) como exponentes de las magnitudes del SI y un factor; la unidad de cada fórmula de la calculadora (sumas de cosas
  distintas, senos y logaritmos con unidades, raíces y potencias, ángulos en grados sin pasar a radianes).
- El resolutor comprueba, sin IA, que cada paso da la unidad que dice y que no falta (o sobra) un cambio de unidades; las
  comprobaciones, con los dos lados iguales. Si algo no cuadra se le devuelve al modelo una vez con el fallo exacto; si sigue, se
  calcula y se avisa. El cuaderno pone «Unidades: ✓ m/s» en cada paso y el análisis dimensional entre las comprobaciones.
- Pruebas: `test_unidades_466` (81). Ver `docs/PARCHE_466_UNIDADES.md`.
<!-- SOMA_465_PROBLEMAS_MAQUETA -->
### Problemas con gráficas y figuras, y al Maquetador (465)
- El plan puede pedir **gráficas** (`GRAFICA: h - g*x^2/2 | 0 | t | altura frente al tiempo`: con los símbolos del problema y el
  intervalo calculado) y **figuras** (`FIGURA: polígono | A(0, 0), B(a, 0), C(0, b) | ...`, circunferencias, segmentos y puntos):
  la calculadora las muestrea y calcula sus coordenadas, y el cuaderno las pinta (las figuras a escala real, con sus vértices).
- **Maquetar**: el problema resuelto como documento LaTeX (enunciado, las siete fases, tabla de datos, cada paso con su sustitución,
  valor exacto y aproximado, figuras con pie y la respuesta) en Documentos/Problemas, con las figuras en PNG para imprimir; se
  abre en el Maquetador y de ahí a PDF. Las unidades en el texto, con superíndices (m/s²).
- Pruebas: `test_problema_465` (gráficas con símbolos, asíntotas, intervalos sin valores, triángulo con lados calculados,
  circunferencia, segmento, el documento maquetado por tex.c sin errores) y `test_calc_problema_464` ampliado (las imágenes en el
  cuaderno, Maquetar escribe el .tex y los PNG y lo abre). Ver `docs/PARCHE_465_PROBLEMAS_MAQUETA.md`.
<!-- SOMA_464_PROBLEMAS -->
### La Calculadora resuelve problemas paso a paso (464)
- Nuevo modo **Problemas**: el enunciado de un problema de matemáticas o de física y, en directo, siete fases (planteamiento,
  datos, plan, cómo se comprobará, cálculo, comprobación y respuesta) en una línea de tiempo que late y un cuaderno con las
  fórmulas en LaTeX; ocho ejemplos de un clic, copiar el cuaderno en Markdown con LaTeX.
- **La IA no calcula nada.** Escribe el plan como fórmulas (`t = sqrt(2*h/g)`); SOMA lo revisa (símbolos que existen, fórmulas que se
  leen, ninguna cifra que no salga del enunciado) y, si algo falla, se lo devuelve con los fallos exactos. La calculadora exacta
  hace cada paso (fórmula, fórmula con los datos y resultado exacto y decimal), elige la solución con sentido de una ecuación,
  resuelve sistemas y comprueba el resultado; la IA redacta la respuesta escribiendo `{t}` y SOMA pone el valor calculado.
- Mientras la IA escribe el plan se ve llegar (streaming); entre paso y paso, una pausa breve para seguirlo. Desde el orbe, los
  problemas con enunciado (también los de física con un solo dato) van a este resolutor y se abren en la Calculadora.
- `mate_tex.c`: de la sintaxis del motor a LaTeX (fracciones, raíces, griegas, subíndices, coma decimal, integrales, límites,
  sumatorios, matrices). Pruebas: `test_problema_464` (68, con planes mutados y ASan), `test_calc_problema_464` (pintado) y
  `test_matematico_373` ampliado. Ver `docs/PARCHE_464_PROBLEMAS.md`.
<!-- SOMA_463_PARTITURA_IA -->
### Partituras compone con la IA (463)
- Menú **IA** (tecla **I**) y orbe: «crea una melodía allegro en do mayor con un compás de 3 por 4 y doce compases y que se escriba
  en el pentagrama» deja la obra escrita y lista para oírla (desde el orbe se guarda en Audio y se abre la ventana). Peticiones
  de un clic sobre la que hay: continuar, acompañamiento de piano, cifrado, segunda voz, variación. Ctrl+Z lo deshace.
- El modelo escribe **ABC**; SOMA lo lee tolerando lo que suelen añadir (charla, vallas de código, líneas de prosa), comprueba
  la suma de cada compás y el número de compases pedido (cifras o palabras, «ocho compases más» cuenta los que ya hay) y, si
  falla, le devuelve la obra una vez con los errores exactos; se queda la mejor y lo que aún no cuadra se rellena y se avisa.
- Nuevo formato **ABC**: abrir (`.abc` con doble clic), exportar y la orden `partitura ia <petición>`. Mientras compone, el pie
  de la ventana lo dice con notas que saltan, la fase y los segundos. Pruebas: `test_partitura_abc_463` (114 comprobaciones con
  ASan, mutaciones incluidas) y `test_partitura_gui_451` ampliado. Ver `docs/PARCHE_463_PARTITURA_IA.md`.
<!-- SOMA_462_RAR -->
### El Compresor abre RAR (462)
- **RAR 5** (WinRAR 5-7) y **RAR 2.9/3.x/4.x** (WinRAR 3-4): LZ, **PPMd** (RAR 4), los filtros (x86, ARM y Delta en RAR 5; x86,
  Itanium, Delta, RGB y audio en RAR 4), sólidos, **contraseña** (AES-256 y AES-128, también con los nombres cifrados: la
  ventana la pide al abrirlo), sumas CRC-32 y BLAKE2sp, nombres Unicode y autoextraíbles. Crear RAR no (licencia de WinRAR).
- Los descompresores van por trozos en el servicio aislado zdec; el modelo PPMd viaja con el estado (hasta 40 MiB) con cada
  acceso comprobado. Los filtros se aplican en el núcleo, sobre bloques acotados.
- Se dice que no: varios volúmenes, RAR 1.5/2.0. Pruebas: `test_arc_462.py` (21 muestras de rar 5.50, el estado estropeado,
  datos dañados con ASan y, si está, el `rar` del equipo) y `test_arc_gui_460` ampliado. Ver `docs/PARCHE_462_RAR.md`.
<!-- SOMA_461_FORMATOS -->
### El Compresor abre 7Z, XZ, BZ2, ZST y LZMA (461)
- **7-Zip**: LZMA, LZMA2, BZip2, Deflate y copia, filtros BCJ/ARM/PowerPC/SPARC/Delta, sólido o no, cabeceras comprimidas y
  **contraseña AES-256** (también con los nombres cifrados: la ventana la pide al abrirlo).
- **xz** (varios flujos y bloques, CRC32/CRC64/SHA-256), **bzip2** (varios flujos), **Zstandard** (varias tramas, XXH64) y
  **lzma**, sueltos o con un TAR dentro (`.tar.xz`, `.tar.bz2`, `.tar.zst`, `.txz`, `.tbz2`, `.tzst`, `.tlz`).
- Los tres descompresores nuevos van por trozos en el servicio aislado zdec, sin estado entre llamadas: el estado y la ventana
  de historia (hasta 40 MiB) viajan con cada trozo y el núcleo comprueba lo que vuelve.
- Pruebas: `test_arc_461.py` (contra liblzma, bz2, zstandard, py7zr, `xz` y `7z`; estado estropeado y archivos dañados con
  ASan) y `test_arc_gui_460` ampliado. Ver `docs/PARCHE_461_FORMATOS.md`.
<!-- SOMA_460_COMPRESOR -->
### El Compresor: ZIP, TAR, GZ y TAR.GZ (460)
- Aplicación nueva **Compresor**: ver lo que hay dentro por carpetas, extraer todo o lo elegido (si ya existe: guardar los dos,
  reemplazar o saltar), **probar**, y crear comprimidos (formato, compresión de rápida a máxima y contraseña). Trabaja en un hilo
  con barra de progreso y Cancelar.
- Lee ZIP (guardado y deflate, ZIP64, nombres UTF-8 y CP437, autoextraíbles, **contraseña ZipCrypto y AES** de WinZip), TAR
  (ustar, GNU y pax), GZ (varios miembros) y TAR.GZ. Escribe ZIP (con **AES-256** si se pone contraseña), TAR, TAR.GZ y GZ. 7Z,
  XZ, BZ2 y ZST llegan en el 461 y RAR en el 462.
- Lo que llega de fuera se descomprime en el servicio aislado (deflate por trozos con el estado en una estructura plana: entradas
  de cualquier tamaño con memoria fija). Los nombres se sanean (nada fuera de la carpeta), los enlaces no se crean y las bombas se
  paran. El compresor deflate propio comprime como zlib.
- Gestor de archivos: doble clic en un comprimido lo abre; botón derecho: **Extraer aquí**, **Extraer en una carpeta**,
  **Comprimir en ZIP** y **Comprimir...**; las ventanas se actualizan solas al acabar.
- Órdenes `comprimir`, `extraer` (`-c` contraseña, `-s` reemplazar, `-p` probar), `comprimido` y `compresor`. Pruebas:
  `test_arc_460` (C), `test_arc_460.py` (contra zip, tar, zipfile, tarfile, gzip y pyzipper) y `test_arc_gui_460`. Ver
  `docs/PARCHE_460_COMPRESOR.md`.
<!-- SOMA_459_NOTAS -->
### Notas al pie en el Procesador de textos (459)
- Botón **Nota al pie** (o el botón derecho): la llamada numerada en el texto y su nota abajo de la página, con su raya, como en
  Word. Se escribe en la nota con formato, vínculos e imágenes; Esc o un clic en el texto vuelve. Un clic en una nota la edita;
  doble clic o Ctrl+clic en la llamada lleva a ella.
- Se numeran solas por orden; borrar la llamada borra la nota y copiar texto con llamadas copia sus notas. La página guarda sitio
  para sus notas (una línea que no cabe con su nota pasa a la siguiente). Salen en el PDF.
- **Archivos**: DOCX (`footnotes.xml`, también las de Word y LibreOffice), ODT (`text:note`), Markdown (`[^1]`), HTML (también las
  de pandoc), LaTeX (`\footnote`), SOMA-DOC 8 y, en texto, `[1]` con las notas al final.
- `textos nota <n> <texto>` y `textos notas`. Pruebas: `test_doc_459`, `test_doc_fmt_459` (con LibreOffice y pdflatex si están) y
  `test_docgui_459`. Ver `docs/PARCHE_459_NOTAS.md`.
<!-- SOMA_458_CONVIERTE -->
### Convertir entre el documento editable y el maquetado (458)
- En la vista de maquetación, **Convertir en editable** (o *Archivo*): un LaTeX o un HTML pasa a ser un documento del Procesador
  (`<nombre>.docx`, sin guardar; el original no se toca), con títulos, marcas, color, vínculos, listas, citas, tablas (con su fila
  de encabezado), imágenes (las de al lado del archivo también), saltos de página, la página y las fórmulas como texto (griegas,
  símbolos, superíndices y subíndices). Se lee aislado en ring 3, como DOCX y ODT. `textos abrir archivo.tex|.html` hace lo mismo.
- Al revés: *Archivo > Maquetar en HTML* o *Maquetar en LaTeX*, o **Maquetar el editable** en la vista de maquetación: se escribe
  junto al documento y se abre maquetado (de ahí, PDF o revisar con IA). El HTML lleva las imágenes dentro; el LaTeX las deja
  aparte (`<nombre>-img1.png`), usa solo lo que entiende el motor del maquetador y compila con `pdflatex`. También
  `textos guardar archivo.html|.tex`.
- El motor LaTeX del maquetador entiende `\sout` (tachado), `\textcolor[HTML]{…}`, `\textasciitilde` y `\textasciicircum`;
  los HTML maquetados muestran imágenes `data:` y un `<div class="salto-pagina">` vacío también salta de página.
- Pruebas: `test_doc_fmt_458` (ida y vuelta, `pdflatex`, un LaTeX y un HTML de verdad, basura con ASan), `test_tex_458` y
  `test_docgui_458`. Ver `docs/PARCHE_458_CONVIERTE.md`.
<!-- SOMA_457_MAQUETA -->
### El Maquetador, dentro del Procesador de textos: una sola aplicación (457)
- El Procesador de textos reúne lo de las dos aplicaciones. Además de editar DOCX, ODT y Markdown, **abre, crea con IA, revisa y
  exporta documentos maquetados** en HTML y LaTeX (con fórmulas): informes, artículos, presentaciones 16:9, revistas, cartas,
  currículos y correos, paginados como en papel (A4, A5, carta, 16:9, email).
- Botón **Maquetación** (segunda fila) o *Archivo*: la vista del documento maquetado en la misma ventana, con **Documento** /
  **Fuente** (con colores), zoom, **Recargar**, **Editar la fuente** (en el Bloc de notas), **Copiar la fuente**, **PDF**, **HTML**,
  **Revisar con IA** (con visión si el modelo la tiene), **Crear con IA** y **Volver al documento editable**. El pie dice lo que
  hace el motor (exportando, revisando, abierto…) y las páginas, el formato y si es HTML o LaTeX.
- **Crear con IA**: eliges el tipo (Informe, Artículo, Presentación, Revista, Carta, Currículum, Correo) y lo describes; el agente
  de documentos lo redacta, maqueta, revisa y exporta (el progreso, en el orbe) y el resultado se abre aquí.
- *Archivo > Abrir* (y la lista de archivos) abre también `.tex`, `.html` y `.htm`, en la vista de maquetación. En las dos vistas,
  *Archivo* lleva a la otra (los documentos editables abiertos y el maquetado).
- El icono **LAYOUT** del escritorio desaparece; `latex`, `documento abrir`, `textos ventana archivo.tex`, el orbe y el agente
  abren el Procesador de textos. Teclas en la vista de maquetación: flechas, Av Pág/Re Pág, Inicio/Fin, + y −, Tab (Documento /
  Fuente), Ctrl+C (la fuente), Ctrl+O, Ctrl+N y Ctrl+P (PDF).
- Lo de dentro es el mismo motor (docgen, `tex.c`, el agente de documentos y la exportación en un hilo aparte): solo cambia dónde se
  ve. Prueba: `test_docgui_457` (con un maquetador de mentira que apunta lo que se le pide, `tests/stubs_textos/layout_host.c`).
  Ver `docs/PARCHE_457_MAQUETA.md`.
<!-- SOMA_456_INDICE -->
### Índice (tabla de contenido) en el Procesador de textos (456)
- Botón **Índice** (segunda fila) o el botón derecho («Insertar un índice»): en el cursor, una línea por cada título (estilos
  Título 1, 2 y 3), con su sangría por nivel, un tabulador a la derecha con puntos y **su página**. Dentro de un índice, el mismo
  botón o «Actualizar el índice» lo rehace en su sitio (títulos nuevos, cambiados o movidos, páginas); Ctrl+Z lo deshace.
- **Ctrl+clic** en una línea lleva a su título. Si el título ha cambiado y no se ha actualizado el índice, lo dice.
- **El PDF siempre sale con las páginas al día**: se imprime una copia con el índice puesto al día, sin tocar el documento.
- Cada título tiene una marca (`#` + su texto; el segundo título igual, `#…#2`) y cada línea del índice es un vínculo a ella
  (con lo del parche 455). Intro al final de una línea del índice sigue con texto normal; los estilos del índice no salen en el
  menú de estilos (los pone el índice).
- **Archivos**: en DOCX el índice va dentro de un campo `TOC \o "1-3" \h \z \u` (Word lo actualiza con F9), con los estilos
  `toc 1..3` y cada título con su marca `_Toc…`; en ODT, estilos *Contents 1..3* y `text:bookmark`. Se leen los índices de Word
  (vínculos a `_Toc…` y números en campos `PAGEREF`) y de LibreOffice (`__RefHeading___Toc…`): sus líneas llevan a los títulos.
  Lo comprueban LibreOffice (ida y vuelta) y python-docx. Arreglado de paso: los ODT que LibreOffice hace a partir de un DOCX
  cuentan los tabuladores desde el margen (`TabsRelativeToIndent`), y ahora se leen bien.
- Orden: `textos indice [n]` (lo pone delante del párrafo n, o actualiza el que hay).
- Pruebas: `test_doc_456` (núcleo), `test_doc_fmt_456.py` (DOCX, ODT, el de Word, LibreOffice, python-docx) y `test_docgui_456`
  (la ventana, Ctrl+clic, actualizar, el PDF, la orden). Ver `docs/PARCHE_456_INDICE.md`.
<!-- SOMA_455_VINCULOS -->
### Vínculos en el Procesador de textos (455)
- **Ctrl+K**, el botón **Vínculo** o el botón derecho («Insertar un vínculo…»): una barra con el *Texto* y la *Dirección*. Con
  texto elegido, ese texto se convierte en vínculo; sin nada elegido, se escribe (o la dirección misma, si no se pone texto). Se
  escribe como sea: `www.soma.es`, `soma.es/ayuda`, `https://…`, `nombre@correo.es` (se guarda como `mailto:`).
- Se ven **azules y subrayados**. Sobre uno, el botón derecho da *Abrir el vínculo*, *Editar el vínculo…*, *Copiar la dirección* y
  *Quitar el vínculo*; Ctrl+K lo edita (cambiar la dirección, o el texto conservando su formato); el pie dice adónde lleva.
- **Ctrl+clic** lo abre: las webs en el navegador de SOMA y los correos en Correo. Solo se abren `http`, `https` y `mailto`
  (un `javascript:` o un `file:` que venga en un documento no se abre). Un clic normal pone el cursor, como en Word.
- **Al escribir**, una dirección (`www.…`, `http(s)://…`) o un correo se convierte en vínculo al pulsar espacio o Intro, sin los
  signos de alrededor (comas, puntos, paréntesis, comillas); Ctrl+Z lo deshace y deja lo escrito. Escribir detrás de un vínculo no lo
  alarga; dentro, sí. Quitar el formato no quita el vínculo.
- **Archivos**: DOCX (`w:hyperlink` con su relación externa, también en los encabezados y pies, y el estilo *Hyperlink*; se leen
  también los campos `HYPERLINK` de Word, partidos en trozos o en `w:fldSimple`, y los de una marca, `w:anchor`), ODT (`text:a`),
  Markdown (`[texto](dirección)` y `<https://…>`) y SOMA-DOC 7. Lo comprueban LibreOffice (ida y vuelta) y python-docx.
- **PDF**: cada vínculo es una zona que se pulsa (anotación `/Link` con su dirección).
- Orden: `textos vinculos` (los del documento); `textos escribe` acepta `[texto](https://…)`.
- Pruebas: `test_doc_455` (núcleo, SOMA-DOC 7, Markdown, fuzz), `test_doc_fmt_455.py` (DOCX, ODT, LibreOffice, python-docx, los
  campos de Word, fuzz) y `test_docgui_455` (la ventana y el PDF). Ver `docs/PARCHE_455_VINCULOS.md`.
<!-- SOMA_454_ORTOGRAFIA -->
### Corrector ortográfico en el Procesador de textos (454)
- Mientras escribes, las palabras mal escritas salen **subrayadas con una línea ondulada roja**; la que estás escribiendo no se marca
  hasta que sales de ella. El pie cuenta las faltas («3 faltas de ortografía») y un clic ahí lleva a la siguiente.
- **Botón derecho** sobre una palabra subrayada: hasta seis sugerencias (la buena casi siempre la primera: «cancion» → canción,
  «aciendo» → haciendo, «ke» → que, «yamar» → llamar, «estacasa» → esta casa); elegir una la cambia conservando su formato, y se
  deshace con Ctrl+Z. También **Añadir «palabra» al diccionario** (el personal, en `/usuario/.diccionario_personal`) y **Omitir todo**.
- *Archivo*: **Revisar la ortografía al escribir** (sí/no) y **Siguiente falta de ortografía**.
- No se revisan los enlaces, correos y rutas (`www.algo.com`, `pepe@correo.es`, `C:\Windows`), lo que lleva cifras, las siglas y
  lo escrito TODO EN MAYÚSCULAS, ni lo escrito en letra de máquina (código).
- El diccionario es el **es_ES 2.9 de LibreOffice** (RLA-ES, unas 58.000 entradas con sus prefijos, sufijos y pronombres: «dímelo»,
  «haciéndolo»), en `third_party/ortografia_es` sin cambios (licencia MPL 1.1, una de las tres que ofrece). El corrector
  (`src/apps/ortografia.c`) lee el formato de Hunspell y coincide con Hunspell (spylls) en 40.000 palabras de prueba. Va incrustado
  en el núcleo: funciona sin conexión y no manda el texto a ningún sitio.
- **Velocidad**: se carga la primera vez (unos milisegundos) y cada palabra comprobada se recuerda: pintar con el corrector cuesta lo mismo
  que sin él; en un documento largo las faltas se cuentan como mucho cada 0,7 s.
- Orden: `textos ortografia` (las faltas del documento abierto, con sugerencias), `textos ortografia PALABRA...`, `textos ortografia
  anadir|quitar PALABRA` y `textos ortografia personal`.
- Pruebas: `test_ortografia_454` (400 palabras frente a Hunspell, formas, sugerencias, diccionario personal, entradas rotas,
  tiempos) y `test_docgui_454` (la ventana). Ver `docs/PARCHE_454_ORTOGRAFIA.md`.
<!-- SOMA_453_SRCFS_LZMA -->
### Las fuentes del sistema vuelven a caber, con sitio de sobra (453)
- La región de las fuentes (SRCFS, 4 MiB pegados a BIGFS: no puede crecer sin mover los archivos grandes de todos los discos) se
  había llenado: comprimidas archivo a archivo con zlib, a la imagen de x86_64 le quedaban 3 KiB. Ahora van **juntas en bloques de
  ~512 KiB comprimidos con LZMA** (el de xz y 7-Zip; el empaquetador usa `lzma`, de la biblioteca estándar de Python): ocupan
  3,1 MiB y quedan **~870 KiB libres** en x86_64 (1 MiB en aarch64). No se deja fuera nada: tampoco la tabla de la fuente vectorial.
- **Seguridad**: el LZMA es un descompresor propio (`src/apps/lzma_dec.c`, todo acceso comprobado) que en x86_64 corre en el
  servicio aislado **zdec** (ring 3), como el zlib y el zstd; el núcleo de x86_64 no gana código de descompresión. Cada bloque lleva
  su **CRC-32** (LZMA no tiene suma propia): un sector estropeado da error, nunca texto cambiado.
- **Velocidad**: leer una fuente descomprime su bloque (~6 ms) y se guardan los dos últimos; paginar o buscar en archivos vecinos no
  vuelve a descomprimir. Empaquetar usa un hilo por bloque (liblzma suelta el GIL). Los discos con el formato anterior se siguen leyendo.
- Pruebas: `test_lzma_453` (el descompresor frente al de xz, con datos rotos y recortados), `test_srcfs` (el lector del núcleo lee
  todo lo que escribe el empaquetador; nuevo `--roto`: disco estropeado) y `test_srcfs_pack.py` (bloques, sitio libre). Ver
  `docs/PARCHE_453_SRCFS_LZMA.md`.
<!-- SOMA_452_BORDE_VIVO -->
### El borde de la ventana brilla mientras su programa trabaja (452)
- Un destello luminoso (cabeza blanca y estela de color) recorre el borde de la ventana, en el sentido de las agujas del reloj, mientras
  el programa trabaja: el navegador cargando una web, el terminal con una orden en marcha, el chat esperando a la IA, Red local
  buscando equipos, la Wikipedia cargando o descargando, la calculadora calculando, el documento o la hoja esperando a la IA y
  Partituras tocando o grabando. Azul en la ventana activa y violeta en las de detrás (sin pintar encima de las de delante).
- Se pinta al volcar la pantalla, como el puntero (`fb_halo` en `src/drivers/fb.c`): no repinta la ventana ni toca el bufer de
  dibujo, así que no frena al programa. `escritorio borde off` lo quita (`on` lo vuelve a poner). Ver `docs/PARCHE_452_BORDE_VIVO.md`.
<!-- SOMA_451_PARTITURAS -->
### Partituras: editor de partituras con sintetizador MIDI (451)
- Aplicación nueva **Partituras** (como Encore): menús, paleta y la partitura grabada de verdad (claves, armaduras, compases,
  plicas, corchetes y barras por pulsos, alteraciones, puntillos, ligaduras, tresillos, silencios, articulaciones, dinámicas,
  cifrado, letra y tablatura), con los signos dibujados con contornos y antialiasing a cualquier tamaño (zoom).
- Escribir con el ratón (modo escritura, nota fantasma) o el teclado (A–G, 1–7, puntillo, silencio, acordes, alteraciones,
  flechas, ligaduras), deshacer y rehacer, grabar en tiempo real con el teclado del ordenador como piano y metrónomo, reproducir con
  tempo, volumen, repeticiones y dinámicas.
- Transportar (también el cifrado), compases por sistema, ver y extraer partes, 24 instrumentos y batería; `.spt`, MIDI y
  MusicXML (abrir y guardar; MusicXML ahora también lee cifrado, dinámicas y articulaciones). Orden `partitura`.
- Sintetizador de 32 voces solo con enteros (`src/apps/sinte.c`): piano, órgano, cuerda pulsada (Karplus-Strong), cuerdas, coro,
  metales, lengüetas, flauta, sintetizador y batería. Arreglado un desbordamiento de 64 bits en la tabla del seno.
- Pruebas: `test_partitura_451` (el modelo), `test_sinte_451` (el sonido) y `test_partitura_gui_451` (la ventana pintada, el
  teclado, el ratón, los archivos, reproducir y grabar con el hilo de sonido de verdad). Ver `docs/PARCHE_451_PARTITURAS.md`.
- `test_srcfs_pack.py` comprueba la imagen de fuentes de cada arquitectura por separado (como la hace `ejecutar.py`): las dos
  juntas ya no cabían en los 4 MiB. La de x86_64 queda casi llena.
<!-- SOMA_450_RED_SIN_FRENAR -->
### Explorar la red ya no frena el sistema (450)
- Mientras **Red local** buscaba los equipos, el navegador, el correo, las noticias y el agente se quedaban esperando: el explorador
  tenía el cerrojo de los clientes de red durante cada espera (900 ms por tanda de puertos, hasta 400 ms por pregunta de nombre,
  600 ms por ping). Medido: 63 de los 74 s de un barrido. Ahora solo lo tiene para enviar; las respuestas se esperan sin él.
- `icmp_ping` espera la respuesta sin el cerrojo (dos pings a la vez no se pisan) y el ping del explorador ya no llena la consola.
- Prueba: `tests/test_red_450.c` (el explorador de verdad en una red y un tiempo simulados). Ver `docs/PARCHE_450_RED_SIN_FRENAR.md`.
<!-- SOMA_449_CONSOLAS_NUCLEO -->
### Consolas: el juego en su propio núcleo (449)
- El emulador competía por el núcleo 0 con el escritorio, la red y todo lo demás, y se ralentizaba. Ahora, mientras se juega, cada
  cuadro se emula en un **núcleo secundario reservado** (en otro núcleo físico que el 0) y el 0 queda para el escritorio; al
  pausar o dejar la ventana, el núcleo vuelve al reparto. Sin núcleos libres, como antes.
- `megadrive` dice los cuadros por segundo y el núcleo; `megadrive nucleo off|on` para comparar. API `smp_kjob_*` en el núcleo.
- Ver `docs/PARCHE_449_CONSOLAS_NUCLEO.md`.
<!-- SOMA_448_ICONOS_TAMANO -->
### Tamaño de los iconos del escritorio (448)
- Cinco tamaños (muy pequeños, pequeños, normales, grandes, muy grandes: del 60 al 150 %) con **Ctrl + rueda** sobre el escritorio,
  en **Ajustes > Pantalla y ratón** o con `escritorio iconos grandes|pequenos|...|mas|menos`. Se guarda en `/etc/escritorio.conf`.
- La rejilla crece con los iconos; con los grandes, lo que no cabe encima de los botones de apagar pasa a una columna hacia el
  centro. Si la pantalla no da para el tamaño elegido, se usa el mayor que quepa. Con los normales, todo como antes.
- Ver `docs/PARCHE_448_ICONOS_TAMANO.md`.
<!-- SOMA_447_WIFI_HT -->
### WiFi 802.11n/ac en el ThinkPad (447)
- La Intel 8265 se asociaba como 802.11a/g (54 Mbit/s en el aire como mucho). Ahora, si el AP tiene 802.11n/ac y WMM, se asocia
  con **HT/VHT**: canal de 20, 40 u 80 MHz y 2 flujos al recibir (hasta 866 Mbit/s en el aire), con el EDCA y la protección del AP.
- **Block Ack**: acepta las sesiones de A-MPDU del AP y reordena por TID (64 tramas, 100 ms); Block Ack Request y DELBA. Separa
  los **A-MSDU** (y tira los inyectados, CVE-2020-24588). El contador de repetición pasa a ser por TID, como pide 802.11.
- Envío de datos en HT MCS 0-7. Si el AP rechaza HT, el siguiente intento es sin HT. `wifi` muestra el modo y la velocidad a la
  que llegan los datos; **`wifi ht off`** deja la WiFi como antes (se guarda).
- Pruebas: `tests/test_wifi_ht_447.c` y `tests/test_iwl_rx_447.c` (el driver entero con tramas como las del firmware). Solo se
  puede probar la asociación de verdad en el portátil. Ver `docs/PARCHE_447_WIFI_HT.md`.
<!-- SOMA_446_RED_RAPIDA -->
### Red rápida: ventana TCP de 1 MiB, SACK y WiFi sin cuellos (446)
- TCP anunciaba 64 KiB sin escala de ventana: a 10 ms de RTT eso son ~52 Mbit/s como mucho, que es lo que se veía en el T480s.
  Ahora el SYN ofrece **escala de ventana** y la ventana es de **1 MiB** (419 Mbit/s a 20 ms); si el servidor no la acepta, 64 KiB
  como antes.
- **SACK**: lo que llega fuera de orden se guarda (hasta 4 tramos) y se anuncia, y el servidor reenvía solo lo que falta.
  **ACK retrasado** (uno cada dos segmentos), copias con `memcpy`, y en el envío reenvío rápido y NewReno.
- La pila vacía hasta 64 tramas por espera (antes una). WiFi Intel 8265: 248 búferes de recepción (antes 64) y 512 tramas hacia
  la pila (antes 128). `red` muestra las conexiones con ventana grande y SACK y lo que llegó fuera de orden.
- Pruebas: `tests/test_tcp_446.c` (la pila real contra un servidor y una red simulados: ~290 Mbit/s a 20 ms, pérdidas con SACK,
  servidores sin escala o sin SACK). Ver `docs/PARCHE_446_RED_RAPIDA.md`.
<!-- SOMA_445_IMAGENES -->
### Procesador de textos (5): imágenes (445)
- Botón **Imagen** (o *Archivo > Insertar una imagen…*): una barra con las imágenes de Imágenes, Documentos, Descargas y los USB
  para elegir de un clic, o su ruta. PNG, JPEG y GIF, en línea con el texto, a 96 ppp y sin pasar del ancho del texto.
- **Un clic** la elige; **arrastrando su esquina** cambia de tamaño con su proporción; con el botón derecho, un cuarto, la mitad o
  todo el ancho, o su tamaño. Se mueve, se copia, se pega y se deshace como una letra; la línea crece para ella.
- Se decodifican en el proceso aislado de las imágenes (nunca en el núcleo) y salen en el PDF.
- Archivos: **DOCX** (`w:drawing`, `word/media`, también en encabezados y pies; lee `wp:anchor`, VML y `mc:AlternateContent`),
  **ODT** (`draw:frame` y `Pictures/`), **Markdown** (`data:`) y SOMA-DOC 6, con los mismos bytes; ida y vuelta exacta, también
  por LibreOffice.
- Pruebas: `tests/test_doc_445.c`, `tests/test_doc_fmt_445.py`, `tests/test_docgui_445.c`. Ver `docs/PARCHE_445_IMAGENES.md`.
<!-- SOMA_444_TABLAS -->
### Procesador de textos (4): tablas (444)
- Botón **Tabla**: una rejilla para elegir columnas × filas (sigue al ratón) e insertarla en el cursor, del ancho del texto. Las
  celdas son párrafos normales: todo el formato de letra y de párrafo, listas y varios párrafos por celda.
- **Tab** pasa a la celda siguiente con su texto elegido (en la última, una fila nueva); **Mayús+Tab**, a la anterior. Las flechas
  arriba y abajo van por la columna; un clic pone el cursor en la celda; la regla es la de la celda.
- Panel de tabla (y botón derecho): filas arriba y abajo, columnas a izquierda y derecha, quitarlas o quitar la tabla; bordes
  **todos, exterior o ninguno** (sin bordes, una rejilla de puntos en pantalla); **sombreado** de las celdas elegidas; **repetir la
  primera fila en cada página**. El ancho de una columna se cambia **arrastrando su borde** (la de al lado cede).
- Una fila no se parte entre páginas. Borrar no junta celdas; copiar filas enteras y pegarlas fuera crea otra tabla.
- Archivos: tablas en **ODT** (columnas, filas de encabezado, celdas con bordes y fondo) y **DOCX** (rejilla, anchos fijos,
  tblHeader, sombreado, bordes), con ida y vuelta exacta y por LibreOffice; **Markdown** con tablas de barras (y su alineación).
  Las de Word y LibreOffice con celdas combinadas se leen rellenando; una tabla dentro de otra, aplanada en su celda. SOMA-DOC 5.
- Pruebas: `tests/test_doc_444.c`, `tests/test_doc_fmt_444.py`, `tests/test_docgui_444.c`. Ver `docs/PARCHE_444_TABLAS.md`.
<!-- SOMA_443_I219_RESCATE -->
### Ethernet Intel I219 que recibe y no envía: lo que faltaba de Linux y dos rescates; el DSDT del Dell (443)
- El Dell OptiPlex 5090 seguía recibiendo sin enviar nada (`TDH 0`). Ahora, como Linux: TCTL sobre su valor de fábrica (antes se
  borraban MULR y los bits reservados), KABGTXD tras el reinicio, GCR con *snoop*, PBA de 26 KiB, las dos colas iguales y la
  latencia LTR con el enlace; los descriptores se llevan a memoria antes de avisar a la tarjeta y el anillo deja un hueco libre.
- Si la transmisión aún no avanza con el enlace arriba, dos rescates: montarla de nuevo y, si no basta, reiniciar el MAC y el
  PHY a la vez. `red` dice cuántos hubo y si funcionaron, con una línea `TX2` para seguir.
- ACPI: en ese Dell el DSDT no cargaba (`CNVW.CWAR: failed to map memory`) porque se rechazaba toda la ventana de 256 a 512 GiB,
  donde ese equipo pone el MMIO del PCI. Ahora solo lo que ocupa el montón; lo imposible se lee como hardware ausente.
- Pruebas: `tests/test_e1000e_443.c`, `tests/test_acpi_mapa_443.c`. Ver `docs/PARCHE_443_I219_RESCATE.md`.
<!-- SOMA_442_I219_TX -->
### Ethernet Intel I219: la transmisión arranca como en Linux (442)
- En el Dell OptiPlex 5090 (I219-LM 8086:15F9) la tarjeta ya se reconocía y había enlace a 1000 Mbit/s, pero no salía ninguna
  trama («enviadas 32 (errores 512)»): el router no recibía la petición de DHCP.
- El arranque de las I219 hace ahora lo mismo que Linux: los bits obligatorios de TXDCTL y CTRL_EXT, los de arbitraje (TARC0 y
  TARC1), escribir los descriptores de uno en uno, avisar al firmware de gestión de que manda el driver (DRV_LOAD), quitar el
  filtro NFS y encender el ECC; la errata de transmisión de Sunrise/Kaby Point con 2 peticiones pendientes (se ponían 3, al
  revés que Linux), y vaciar los anillos si el firmware dejó la DMA a medias (PCICFG_DESC_RING_STATUS).
- Si la transmisión aún no avanza, `red` y el informe enseñan TDH, TDT, TCTL, TXDCTL, TARC0 y CTRL_EXT, y `dmesg e1000e` lo dice
  la primera vez.
- Prueba: `tests/test_e1000e_442.c`. Ver `docs/PARCHE_442_I219_TX.md`.
<!-- SOMA_441_I219 -->
### Ethernet Intel I219 de las generaciones nuevas (441)
- El driver del Ethernet Intel (el del T480s) reconoce las I219 de Comet Lake (12), Tiger Lake (13 a 15), Alder Lake (16, 17
  y 19), Raptor Lake (22 y 23), Meteor Lake (18) y Lunar Lake (20 y 21): Linux las lleva con el mismo código. Entre ellas, la
  8086:15F9 del **Dell OptiPlex 5090**, que se quedaba sin red con el cable puesto.
- Si hay un Ethernet Intel que aún no conoce, `red` y el informe lo dicen con su número.
- Prueba: `tests/test_e1000e_441.c`. Ver `docs/PARCHE_441_I219.md`.
<!-- SOMA_440_PAGINA -->
### Procesador de textos (3): la página, el encabezado y el pie (440)
- Panel **Página** (botón *Página*, *Archivo > Configurar página…* o botón derecho): tamaño **A4, A5, Carta u Oficio**,
  **vertical u horizontal**, **márgenes** de un toque (Normal, Estrecho, Moderado, Ancho) o uno a uno. La página se pinta tal
  cual y el PDF sale de ese tamaño.
- **Encabezado y pie de página** editables en su sitio: doble clic en el margen de arriba o de abajo; se escriben con todo el
  formato; Esc o un clic en el texto vuelve. Con **número de página** y **número de páginas** (de un toque: abajo, arriba a la
  derecha o «Página X de Y»), **primera página diferente** y **empezar la numeración** en cualquier número.
- ODT y DOCX lo guardan y lo leen como campos de verdad (LibreOffice y Word ponen cada número en su página); lo que LibreOffice
  reescribe vuelve idéntico; python-docx lo entiende. Formato propio «SOMA-DOC 4» (sin página ni encabezados se sigue
  escribiendo el 3).
- La página de siempre se ve ya con los márgenes que se escribían en los archivos (2,5 / 3 cm): lo de la pantalla es lo que sale
  en el PDF, Word y LibreOffice. El ODT lleva el interlineado 1,15 por defecto, como el DOCX.
- Orden `textos pagina …`, `textos encabezado …` y `textos pie …` (también para la IA).
- Arreglado: un ODT o DOCX dañado con texto UTF-8 roto ya no se rechaza entero; lo roto sale como «?».
- Pruebas: `tests/test_doc_440.c`, `tests/test_doc_fmt_440.py`, `tests/test_docgui_440.c`. Ver `docs/PARCHE_440_PAGINA.md`.
<!-- SOMA_439_PARRAFO -->
### Procesador de textos (2): formato de párrafo y regla (439)
- **Sangrías**: izquierda, derecha y primera línea (hacia dentro o francesa), con los botones de aumentar y disminuir (a la
  tabulación siguiente, cada 1,25 cm), el panel **Párrafo** (¶; sigue abierto mientras se cambia) o arrastrando en la **regla**.
- **Espaciado** antes y después, e **interlineado** sencillo, 1,15, 1,5, doble, múltiple, mínimo o exacto (menú, panel y
  Ctrl+1 / Ctrl+5 / Ctrl+2).
- **Saltos**: Ctrl+Intro pasa a una página nueva; *salto de página antes*, *conservar con el siguiente* y *conservar las líneas
  juntas* deciden dónde se corta la página (también en el PDF).
- **Tabulaciones** izquierda, centro, derecha y decimal, con relleno de puntos, guiones o raya: un clic en la regla pone una del
  tipo del cuadro de la izquierda, se arrastran y, sacándolas de la regla, se quitan. Las listas usan la sangría francesa.
- ODT y DOCX lo guardan y lo leen (también los saltos de página de Word en medio o al final de un párrafo); LibreOffice y
  python-docx lo entienden y lo que LibreOffice reescribe vale lo mismo en SOMA. Los estilos que se escriben dicen lo mismo que
  los de dentro. Formato propio «SOMA-DOC 3» (lee también el 1 y el 2).
- Arreglado: con el documento bajado, una página tapaba la barra de herramientas y un clic en un botón ponía el cursor.
- Pruebas: `tests/test_doc_439.c`, `tests/test_doc_fmt_439.py`, `tests/test_docgui_439.c`. Ver `docs/PARCHE_439_PARRAFO.md`.
<!-- SOMA_438_WIKIPEDIA -->
### Wikipedia en español sin conexión, con imágenes y para la IA (438)
- Nueva aplicación **Wikipedia** (icono WIKI, «abre la wikipedia» en el orbe o la orden `wiki`). Usa los archivos **ZIM de
  Kiwix**: la Wikipedia en español entera en el disco (mini, sin imágenes o completa con imágenes), que Kiwix rehace cada mes.
- **Descargar y mantener al día**: la Biblioteca consulta en Kiwix qué versiones hay, descarga por partes (sigue donde se quedó
  si se corta o se pausa) y, cuando la nueva funciona, borra la vieja. «Comprobar versiones» avisa si hay una más nueva.
- **Leer**: buscador con sugerencias por título (sin distinguir tildes ni mayúsculas), artículos con sus títulos, listas,
  tablas, pies de foto e **imágenes**, y la página principal.
- **La IA sin conexión**: «Preguntar a la IA» (o «busca en la wikipedia…», «según la wikipedia…» en el orbe, o
  `wiki pregunta …`) busca el artículo y el modelo responde con él, citando la fuente.
- Seguridad: la estructura de la ZIM se lee con límites; los clusters (zstd, con un descompresor propio), el HTML de cada
  artículo y el listado de Kiwix se procesan en servicios aislados de ring 3, y las imágenes en el de imágenes.

<!-- SOMA_437_RED -->
### Red local: mapa de los equipos de tu red (437)
- Nueva aplicación **Red local** (icono RED, «¿qué dispositivos hay en mi red?» u «abre el mapa de la red» en el orbe, o
  `red escanea` / `red equipos` / `red mapa` en el terminal).
- **Detección**: barrido ARP de la red local (la /24 de SOMA o menos), sin tocar la caché ARP del sistema.
- **Clasificación**: nombre del equipo (DNS del router, mDNS o NetBIOS), fabricante por la MAC, MAC privada de los móviles,
  y los servicios que tiene abiertos (web, impresora, carpetas compartidas, Chromecast, escritorio remoto, cámara RTSP…).
  Con todo eso dice qué es: router, ordenador, móvil, impresora, televisión, altavoz, cámara, NAS, domótica, consola…
- **Mapa visual**: Internet arriba, el router en el centro y cada equipo alrededor con su icono y su color; mientras busca,
  un radar gira y los equipos aparecen según contestan.
- **Acceso**: ficha de cada equipo (IP, MAC, fabricante, ping, servicios) con «Abrir su web» (su panel en el navegador),
  «Volver a probar», «Ponerle nombre» (se guarda en `/etc/red_equipos.conf`) y «Copiar la IP».

<!-- SOMA_436_EJECUTAR -->
### Los programas .py, .c y .js se ejecutan con doble clic (436)
- En **Archivos**, doble clic (o Intro) en un `.py`, `.c` o `.js` lo **ejecuta**: se abre en SOMA Studio y corre allí, con lo
  que imprime en el panel Salida (y lo que pida por teclado, también allí). Antes se abría en el Bloc de notas.
- **Botón derecho** en esos archivos: «Ejecutar», «Abrir con el editor de código» y «Abrir con el Bloc de notas».
- Orden nueva `archivos [carpeta]`: abre Archivos en esa carpeta (por defecto `/usuario`). Ver `docs/PARCHE_436_EJECUTAR.md`.

<!-- SOMA_435_MEDIA -->
### SOMA Media abre tus vídeos de la carpeta Vídeos (435)
- **SOMA Media** lista ahora las carpetas **Vídeos, Audio y Descargas** de `/usuario` (con sus subcarpetas, hasta 160 archivos),
  además del almacén BIGFS. Antes solo veía BIGFS, así que un vídeo copiado a Vídeos no aparecía. Cada archivo dice su carpeta;
  los formatos que no se pueden reproducir (MP4, MKV, MP3...) salen marcados en rojo y avisan al pulsarlos.
- Un **.avi** (o .wav) se abre con SOMA Media desde Archivos esté donde esté: `/usuario`, el sistema o BIGFS (antes: «El
  reproductor solo abre audio/video del almacén BIGFS»). `media play` también acepta esas rutas. Ver `docs/PARCHE_435_MEDIA.md`.

<!-- SOMA_434_RATON_APAGADO -->
### Rueda de los ratones USB y apagado en sobremesa (434)
- **Rueda del ratón USB**: SOMA ponía los ratones USB en el protocolo «boot», en el que muchos no mandan la rueda. Ahora lee el
  descriptor de informe del ratón (dónde van los botones, X, Y y la rueda, con Report ID y ejes de 12 o 16 bits) y lo usa en
  protocolo «report»; si no lo entiende, sigue como antes. La consola dice cuál usa («USB: ratón en protocolo report (con rueda)»).
- **Apagado en sobremesa**: si el intérprete de ACPI no arrancaba o su S5 no apagaba, solo se probaban las salidas de los
  emuladores. Ahora SOMA apaga «a mano» (FADT, `\_S5` de la DSDT o de una SSDT, paso a modo ACPI por SMI_CMD, PM1a/PM1b o el
  registro de las placas hardware-reduced). Antes de apagar quita el «despertar» de los puertos USB y el PME de los dispositivos
  PCI (un ratón, un teclado o la tarjeta de red volvían a encender el equipo). `acpi` enseña con qué se apagaría. Ver
  `docs/PARCHE_434_RATON_APAGADO.md`.

<!-- SOMA_433_NOTICIAS_IA -->
### Noticias: buscar con IA lo que quieras y la ventana que se pintaba encima (433)
- **Buscar con IA**: pestaña nueva (la primera) de Noticias. Se escribe lo que se quiere («las últimas noticias sobre Apple», «qué se
  sabe hoy de la DANA», «noticias de inteligencia artificial de este mes») y la IA prepara de 3 a 8 búsquedas en español y en
  inglés (el tema, sus nombres alternativos, productos, personas o hechos relacionados), las lanza en Google Noticias, junta lo
  que llega sin repetidos y solo del periodo pedido (1, 3, 7, 30 o 90 días), y escribe un informe que cita cada titular [n]. Se ve
  la fase en curso («Buscando «iPhone 18» (2/6)…»). Sin modelo de IA también busca, sacando el tema de la propia frase.
- **Integrado en SOMA**: el orbe y el agente mandan ahí las peticiones de noticias de un tema («encuéntrame las últimas noticias
  sobre Tesla») y abren la pestaña; orden `noticias busca <lo que quieras>`; el modelo la tiene como herramienta; manifiesto del
  LCM `lcm/manifiestos/noticias.json` (hay que reentrenar para que el LCM la aprenda). «Guardar en memoria» también vale.
- Arreglado: con el Navegador abierto, un clic en otra noticia pintaba el Navegador **dentro del marco de Noticias**. Al traer
  delante una ventana que ya estaba abierta no se cambiaba la geometría activa; pasaba también de Contactos a Correo, Cámara u
  Hoja. Ver `docs/PARCHE_433_NOTICIAS_IA.md`.

<!-- SOMA_432_PANTALLA_NOTICIAS -->
### 1920x1080 en Ajustes y las noticias se abren en el medio (432)
- **Ajustes > Pantalla** ofrece **1920x1080** cuando la pantalla es mayor (en la de 2560x1440 del T480s son 3/4 y no salía:
  solo 2132x1200, 1706x960 y 1280x720). Se guarda como las demás y se escala con suavizado. Con una pantalla de 1920x1080 es la
  nativa.
- **Noticias**: un clic en un titular abría `news.google.com/rss/articles/...` en el Navegador, y Google pedía aceptar cookies o
  iniciar sesión y no dejaba pasar. Ahora se abre **la noticia en la web del medio**: si el enlace la lleva dentro (enlaces
  antiguos) se usa al leer el canal; si no, se le pide a Google en un hilo aparte (pie: «Buscando la dirección de la noticia
  en…») y se recuerdan las últimas 12. Lo que responde Google se lee en leesvc (ring 3) y el núcleo vuelve a validar la
  dirección. Si Google no la da, se dice por qué y otro clic en el mismo titular lo busca en DuckDuckGo; nunca se abre Google.
- Arreglado: los enlaces de Google Noticias de más de 320 caracteres se cortaban (ahora caben 768). Ver
  `docs/PARCHE_432_PANTALLA_NOTICIAS.md`.

<!-- SOMA_431_FORMATO -->
### Procesador de textos (1): formato de letra completo (431)
- Fuente (Liberation Sans, Serif y Mono), tamaño (lista, A+ y A−, Ctrl+Mayús+> y <), color de letra y resaltado con sus paletas,
  el último color a un toque y «Otro color…» en #RRGGBB, superíndice y subíndice (Ctrl+Mayús+P / B), quitar el formato
  (Ctrl+Espacio) y brocha para copiar el formato. Sin selección vale para lo que se escribe y sigue tras Intro; un párrafo vacío
  lo recuerda.
- La barra enseña lo que hay donde está el cursor (en blanco si lo elegido está mezclado) y, si no cabe, sigue en otra fila.
- Cada carácter lleva un atributo de una tabla del documento; formato propio «SOMA-DOC 2» (el 1 se sigue leyendo).
- ODT y DOCX lo guardan y lo leen: LibreOffice y python-docx entienden lo de SOMA y SOMA lo de ellos. También el PDF y el
  Markdown (sup/sub). Orden `textos formato <n[-m]> serif 14pt color rojo resaltado amarillo negrita | sin`.
- Pruebas: `tests/test_doc_431.c`, `tests/test_doc_fmt_431.py`, `tests/test_docgui_431.c`. Ver `docs/PARCHE_431_FORMATO.md`.
<!-- SOMA_430_GITHUB -->
### Listo para GitHub: parches 387 a 429 (430)
- README al día: el aviso de lo nuevo arriba y secciones nuevas **El Minero**, **Bloqueo, llavero y lo que un agente no puede
  hacer**, **Primeros pasos: el asistente** y **La IA de un servidor de tu red**; la fluidez en el escritorio, El Minero y el
  Asistente en las aplicaciones, las herramientas que piden sus pruebas y `soak-check` en *Pruebas*, y la estructura.
- CI: el trabajo `make ci` de Ubuntu instala ntfs-3g (`tests/test_ntfsw_428.py` lo exige en Linux x86_64; en macOS se omite).
- Exportadores: temas nuevos `minero`, `seguridad`, `primeros`, `iaservidor` y `fluidez`.
- Repetidos en local todos los pasos de `.github/workflows/ci.yml`. Ver `docs/PARCHE_430_GITHUB.md`.
<!-- SOMA_429_MINERO -->
### El Minero (15): copiar a un disco de Windows (429)
- Un disco interno con **NTFS** sirve de destino, como los de ext4: Permitir escribir, y pegar o recuperar ahí. Solo carpetas y
  archivos nuevos; nombres que chocan en mayúsculas salen con (2). Cortar desde NTFS todavía no. El informe recuerda pasar
  `chkdsk /scan` en Windows.
- Prueba: `tests/prueba_minero_429.py` (QEMU). Ver `docs/PARCHE_429_MINERO.md`.
<!-- SOMA_428_NTFSW -->
### Escribir en NTFS con cuidado (428)
- Un motor que crea carpetas y archivos nuevos en un disco de Windows sin tocar lo que ya hay: índices en orden (árbol B+), el
  `$MFT` y su copia, lo libre, la seguridad de la carpeta, y deja un 2 % libre para Windows. No escribe si Windows no se apagó
  del todo (sucio, diario pendiente, hibernado o inicio rápido). Lo usará El Minero en el 429.
- Pruebas: `tests/test_ntfsw_428.py` (ntfs-3g y `tests/ntfs_revisa.py`, que revisa un NTFS sin nada de fuera). Ver
  `docs/PARCHE_428_NTFSW.md`.
<!-- SOMA_427_MINERO -->
### El Minero (14): restaurar una imagen y clonar (427)
- **Restaurar** una imagen `.img` en un disco o partición y **Clonar** un disco o partición a otro, comprobando al final el destino
  entero (SHA-256). Hay que escribir el nombre del destino para confirmar; nunca el disco del sistema ni encima del origen.
- Órdenes: `minero restaura <imagen> <destino> <destino>` y `minero clona <origen> <destino> <destino>`.
- Prueba: `tests/prueba_minero_427.py` (QEMU). Ver `docs/PARCHE_427_MINERO.md`.
<!-- SOMA_426_SRCFS -->
### SRCFS: las fuentes, seguidas y sin huecos (426)
- La copia del código que SOMA lleva dentro estaba llena (4032 KiB de 4032): cada archivo empezaba en un sector nuevo. Ahora van
  seguidos (el byte de inicio va en `flags`) y quedan 207 KiB libres. Los discos ya empaquetados se siguen leyendo.
- Pruebas: `tests/test_srcfs_pack.py`, `tests/test_srcfs.c` y `make sbx-check`. Ver `docs/PARCHE_426_SRCFS.md`.

<!-- SOMA_425_MINERO -->
### El Minero (13): buscar por firmas solo en lo libre (425)
- **Firmas en lo libre** (o `minero firmas sda1 libre`): solo donde quedan los borrados, según el mapa de ocupación de NTFS, ext4,
  FAT o exFAT. Más rápido y sin los archivos que siguen ahí.
- Pruebas: `tests/test_minero_425.py` (en `make test`) y `tests/prueba_minero_425.py` (QEMU). Ver `docs/PARCHE_425_MINERO.md`.

<!-- SOMA_424_MINERO -->
### El Minero (12): más tipos al buscar por firmas (424)
- WAV, AVI, WebP, TIFF y RAW (CR2, NEF, ARW, DNG), DOC, XLS, PPT, MSG, SQLite, 7z, MP3, Ogg y Opus, MKV y WebM, y PSD; cada uno hasta
  su final exacto. Grupo nuevo **musica**; fotos, documentos y videos incluyen los nuevos.
- Prueba: `tests/test_minero_424.py` (en `make test`). Ver `docs/PARCHE_424_MINERO.md`.

<!-- SOMA_423_MINERO -->
### El Minero (11): cortar (423)
- **Cortar** (botón y Ctrl+X, o `minero corta sda2:/Fotos /usb/MINERO/Rescate`) en un disco interno ext4 desbloqueado: copia, comprueba
  y solo si todo salió bien lo quita del origen. Si algo falló o había enlaces que no se copian, el origen queda entero y se dice.
- Prueba: `tests/prueba_minero_423.py` (QEMU, con `e2fsck -fn`). Ver `docs/PARCHE_423_MINERO.md`.

<!-- SOMA_422_EXT4W -->
### Borrar en ext4 con cuidado (422)
- `ext4w_elimina()`: borra archivos, enlaces y carpetas enteras de un ext4 hecho por Linux (extensiones de cualquier profundidad o
  bloques indirectos, datos en línea, enlaces duros, atributos en su bloque, carpetas con índice). Es lo que hace falta para cortar.
- Prueba: `tests/test_ext4w_422.py` (en `make test`, con `e2fsck -fn` después de cada paso). Ver `docs/PARCHE_422_EXT4W.md`.

<!-- SOMA_421_MINERO -->
### El Minero (10): copiar a otro disco interno (421)
- Un disco interno con ext4 sirve de destino si se desbloquea a mano (**Permitir escribir** en la ventana, o `minero desbloquea
  sda2`): solo se crean carpetas y archivos nuevos. Se pega como en un USB; también los borrados recuperados.
- Destino como `sda2:/RESCATE`. No deja copiar dentro del mismo volumen ni recuperar al mismo disco de donde salen los borrados.
- Prueba: `tests/prueba_minero_421.py` (QEMU, con `e2fsck -fn`). Ver `docs/PARCHE_421_MINERO.md`.

<!-- SOMA_420_EXT4W -->
### Escribir en ext4 con cuidado (420)
- Motor para crear carpetas y archivos en un ext4 (con su fecha, sumas de control, contadores y lo reservado para root intactos),
  base de copiar a otro disco interno con El Minero. No toca un ext4 mal desmontado, con errores o con funciones que no conoce.
- `src/core/ext4w.c`. Prueba: `tests/test_ext4w_420.py` (en `make test`, comprobada con `e2fsck -fn`). Ver `docs/PARCHE_420_EXT4W.md`.

<!-- SOMA_419_MINERO -->
### El Minero (9): con la fecha del original (419)
- Lo que se copia o se recupera queda con su fecha de modificación de siempre, no con la de la copia. Desde NTFS y ext4 se
  guarda en UTC y marcada como tal; desde FAT y exFAT, la hora local tal cual.
- `exfat_fecha()` y `unid_fecha()`. Prueba: `tests/test_minero_419.py` (en `make test`). Ver `docs/PARCHE_419_MINERO.md`.

<!-- SOMA_418_MINERO -->
### El Minero (8): buscar archivos por su firma (418)
- Para lo que ya no tiene entrada (borrado hace tiempo, disco formateado, ext4, tabla rota): se recorre el disco sector a sector
  buscando fotos (JPEG, PNG, GIF, BMP), documentos (PDF, DOCX, XLSX, PPTX, ODT, ODS, ODP, EPUB, ZIP) y vídeos (MP4, MOV), y se
  sigue la estructura de cada uno hasta su final exacto.
- En la ventana: Borrados > **Por firmas**; se recupera igual que los borrados. Órdenes: `minero firmas sda [jpg,pdf | fotos |
  documentos | videos]` (un volumen o el disco entero) y `minero recupera`.
- Pruebas: `tests/test_minero_418.py` (en `make test`) y `tests/prueba_minero_418.py` (QEMU). Ver `docs/PARCHE_418_MINERO.md`.

<!-- SOMA_417_MINERO -->
### El Minero (7): recuperar archivos borrados (417)
- **Borrados** en la ventana: busca los archivos borrados de un disco NTFS, FAT o exFAT y los lista con la carpeta donde estaban,
  su tamaño y si están buenos, dudosos (parte de su sitio ya es de otro) o perdidos. Se filtra escribiendo, se elige, Copiar, se
  abre el pendrive o un USB y Pegar aquí: cada archivo vuelve a su carpeta de antes, comprobado.
- Órdenes: `minero borrados sda1 [trozo del nombre]` y `minero recupera sda1 /usb/RESCATE [trozo del nombre]`.
- NTFS: del MFT, con la ruta, los archivos pequeños dentro del registro y `$Bitmap` para saber qué está ocupado. FAT: con el
  nombre largo (y la primera letra perdida averiguada con su suma de control). exFAT: exacto si el archivo era seguido.
- Pruebas: `tests/test_minero_417.py` (en `make test`, con imágenes de ntfs-3g y mtools) y `tests/prueba_minero_417.py` (QEMU).
  Ver `docs/PARCHE_417_MINERO.md`.

<!-- SOMA_416_MINERO -->
### El Minero (6): imágenes de disco (416)
- **Crear imagen** en la ventana (Ctrl+I) o `minero imagen sda2 /usb/RESCATE` (`sda` para el disco entero). Es una copia exacta,
  sector a sector, a un `.img`.
- Funciona como ddrescue: primero se salva lo que se lee bien, después se rescatan los sectores malos de uno en uno y lo que no
  sale queda a ceros y apuntado. Al final se lee la imagen otra vez y se calcula su SHA-256. Si no hubo sectores malos, se compara
  con lo leído del disco.
- **Se puede cortar** (cancelar, quitar el USB, apagar) y seguir luego donde iba, en cualquier fase. El origen se reconoce aunque
  cambie de nombre.
- Junto a la imagen quedan el mapa, el `.sha256` (para `sha256sum -c`) y un informe con los sectores ilegibles y cómo devolverla a
  un disco (la de un disco entero, en SOMA con Discos > Grabar imagen).
- exFAT: `exfat_pwrite` para escribir dentro de un archivo que ya existe.
- Pruebas: `tests/test_minero_416.py` (en `make test`) y `tests/prueba_minero_416.py` (QEMU). Ver
  `docs/PARCHE_416_MINERO.md`.

<!-- SOMA_415_MINERO -->
### El Minero (5): la ventana (415)
- Icono nuevo en el escritorio (un pico sobre un disco) y la orden `minero ventana`.
- A la izquierda, los discos del equipo con sus avisos y, debajo, dónde guardar: el pendrive de SOMA y los USB externos.
- A la derecha, la carpeta abierta. Se elige con clic, Ctrl+clic, Mayús+clic o Ctrl+A, se copia (Ctrl+C), se abre el destino y
  se pega (Ctrl+V). Se puede crear una carpeta en el destino (Ctrl+N).
- Abajo, la copia en marcha: progreso, velocidad, lo que se está copiando, Cancelar, y al final el resultado y el informe.
- Todo se puede hacer con el teclado (Tab, flechas, Intro, Retroceso, una letra para saltar).
- Las carpetas se leen en otro hilo, así que la ventana no se para con un disco lento.
- Prueba en QEMU manejada con el teclado: `python3 tests/prueba_minero_415.py`. Ver `docs/PARCHE_415_MINERO.md`.

<!-- SOMA_414_MINERO -->
### El Minero (4): los discos del equipo y la orden `minero` (414)
- Busca los discos internos (SATA y NVMe, y un USB externo enchufado) y abre sus particiones, con MBR, GPT o sin tabla. **Nunca**
  el disco del sistema ni el pendrive del que arrancó SOMA. Sobre ellos no se escribe nada.
- Avisos: Windows hibernado o con inicio rápido, ext4 que no se apagó bien (el diario se repasa en memoria), BitLocker y LUKS.
- La orden `minero`: `minero` (los volúmenes), `minero destinos`, `minero ls sda1:/ruta [-a]`,
  `minero cp sda1:/Users/Ana /usb/RESCATE/Ana`, `minero estado`, `minero cancelar`. Las rutas con espacios van entre comillas.
- La copia va en su hilo y se puede seguir explorando. Los destinos son el pendrive (`/usuario`) y los USB externos
  (`/usb/NOMBRE`). Antes de crear nada se mira que el origen exista. Queda `INFORME_MINERO.txt` con lo saltado, lo renombrado
  (y cómo quedó) y lo que no se pudo leer.
- Solo la persona: los agentes no tienen esta orden.
- Prueba en QEMU: `python3 tests/prueba_minero_414.py` (NTFS, ext4, FAT32, BitLocker, NVMe exFAT y un USB de destino). Comprueba
  que los discos internos no cambian ni un byte y que lo copiado coincide archivo por archivo. Ver `docs/PARCHE_414_MINERO.md`.

<!-- SOMA_413_MINERO -->
### El Minero (3): un solo modo de leer los cuatro y la copia que rescata (413)
- `src/core/minero_core.c`: NTFS, ext2/3/4, FAT12/16/32 y exFAT con la misma interfaz: abrir una partición, listar, leer. Lo que no
  se puede abrir se reconoce y se dice con su nombre: BitLocker y LUKS (cifrados), LVM, intercambio de Linux, XFS, ReFS, APFS y
  HFS+.
- La copia: un archivo, una carpeta o el volumen entero a un destino (en SOMA, el pendrive o un USB externo, que son exFAT).
  - Los nombres que exFAT no admite se arreglan (`:` `*` `?` `"` `<` `>` `|` `\`, punto o espacio al final, `CON`, `LPT1`…,
    más de 255 caracteres, UTF-8 roto).
  - Lo que ya existe no se pisa: `foto (2).jpg`. exFAT no distingue mayúsculas, así que `Mayus.txt` y `mayus.txt` de un ext4
    quedan los dos.
  - Enlaces simbólicos y archivos especiales se saltan y se apuntan.
  - **Sectores malos**: se reintentan de 4 KiB en 4 KiB y luego de sector en sector. Solo lo que de verdad no se lee queda a ceros,
    y el archivo se marca como PARCIAL en el informe.
  - Cada archivo se **verifica** leyéndolo otra vez del destino (CRC-32). Se para si no cabe o si el destino falla, se puede
    cancelar, y no deja archivos a medias. Queda un informe con el resumen.
- En FAT, los archivos grandes se leen siguiendo la cadena de clusters con un cursor, juntando los clusters seguidos en una sola
  lectura (`fat_read` la recorría desde el principio en cada trozo).
- Aún sin ventana ni orden: los discos del equipo y la orden `minero` llegan en el 414. Ver `docs/PARCHE_413_MINERO.md`.

<!-- SOMA_412_IA_SSH -->
### Ajustes > IA: «Preparar por SSH», sin pasar por el Mac (412)
- Desde el propio portátil: SOMA entra con su clave SSH en el servidor de IA (el equipo guardado en la aplicación SSH con esa
  dirección), le sube el lanzador (`tools/soma_lanzador.py` va dentro del núcleo, siempre la misma versión), lo instala o
  actualiza como servicio de usuario sin perder sus variables (`--actualizar-servicio`, nuevo) y lo reinicia. Sin systemd de
  usuario lo arranca con `nohup`. Intenta que arranque solo con el servidor (linger) y se queda con su clave, que guarda cifrada.
- Después enseña los modelos que el servidor puede arrancar: basta con tocar uno.
- Si falta algo, lo dice con el paso concreto: el equipo no está guardado en la aplicación SSH, su huella está sin confirmar, pide
  contraseña (Instalar clave), el llavero está cerrado, no tiene python3, no hay sitio, o el puerto 8086 no contesta.
- Con la ventana ancha es un botón junto a «Arrancar servidor»; con la ventana estrecha, el enlace «por SSH» junto a *Lanzador*.
  También `llm-config preparar`.
- Probado contra un `sshd` real desde QEMU (orden y clic en Ajustes): sube el lanzador, lo arranca, guarda la clave, arranca un
  modelo y la prueba responde. Ver `docs/PARCHE_412_IA_SSH.md`.

<!-- SOMA_411_DNS_IP -->
### SSH (y lo demás) conecta con una IP en el equipo real (411)
- **Lo que pasaba**: la aplicación SSH encontraba `192.168.1.99` con «Buscar en mi red», pero al conectar decía «no encuentro el
  equipo 192.168.1.99». La función del núcleo que traduce nombres a direcciones (`dns_resolve`) preguntaba al servidor DNS por
  «192.168.1.99» como si fuera un nombre. En QEMU funcionaba por casualidad (el DNS de QEMU se lo pregunta al Mac, que sí lo
  entiende); el router de casa contesta «no existe».
- Ahora una IPv4 escrita (`a.b.c.d`) se usa tal cual, sin salir a la red: arregla la aplicación SSH («Conectar» e «Instalar
  clave») y cualquier otro sitio que pase una IP sin mirarla antes (YouTube, las órdenes `dns` y `http`, los programas de ring 3).
- Prueba `tests/test_dns_ip_411.c`: el `dns.c` de verdad con una red falsa que cuenta paquetes. Con una IP no sale ninguno y con un
  nombre sale la consulta de siempre. Ver `docs/PARCHE_411_DNS_IP.md`.

<!-- SOMA_410_IA_EQUIPO -->
### La IA funciona en el portátil (T480s) sin teclear nada (410)
- **Lo que pasaba**: en QEMU, `ejecutar.py` arranca `llama-server` en el servidor por SSH y lo para al salir. En el portátil nadie
  lo arranca: SOMA tiene que pedírselo al lanzador del servidor (`soma_lanzador.py`, puerto 8086), que necesita una clave que no
  estaba puesta (y el lanzador puede que ni estuviera instalado). Ajustes > IA solo decía «falta la clave del lanzador».
- **Al grabar el pendrive** (`ejecutar.py` → t480s-usb), `ejecutar.py` instala o actualiza el lanzador en el servidor por SSH
  como servicio de usuario de systemd, con las mismas rutas de `llama-server` y de los modelos que usa en QEMU, y lo reinicia.
  Después lee su clave, comprueba desde el Mac que responde con ella y la deja en `IA.TXT` de la partición SISTEMA del pendrive.
  La copia local se borra.
- **SOMA importa `IA.TXT` al arrancar** (o al abrir el llavero, si hay contraseña) a su configuración cifrada y lo deja en blanco
  en el pendrive. Ajustes > IA aparece ya con el servidor y la clave del lanzador.
- **Diagnóstico de verdad** cuando el servidor no contesta (Ajustes > IA y `llm-config diagnostico`). Distingue si no hay red, si
  el servidor está cargando o apagado, si falta la clave del lanzador o no es la buena, si el lanzador rechaza al equipo, y si no
  responde nada (con la orden para instalarlo).
- Si `llama-server` está apagado pero el lanzador contesta, **Ver modelos** enseña los modelos que el lanzador puede arrancar:
  basta con tocar uno.
- `python ejecutar.py --preparar-ia` prepara el servidor y muestra la clave sin grabar nada; `--sin-ia` graba el pendrive sin tocar
  el servidor. `llm-config semilla` importa `IA.TXT` a mano. Ver `docs/PARCHE_410_IA_EQUIPO.md`.

<!-- SOMA_409_EXT4 -->
### El Minero (2): SOMA lee discos de Linux (ext2, ext3, ext4) (409)
- Segunda pieza de **El Minero**: un lector de ext2/ext3/ext4 de solo lectura (`src/core/ext4.c`), sin libc, en el núcleo de
  x86_64 y de la Raspberry Pi. La aplicación llega en el 410.
- Lee bloques de 1 a 64 KiB, 32 y 64 bits, `meta_bg`, carpetas con índice htree y carpetas en línea, árboles de extensiones de
  cualquier profundidad, extensiones sin inicializar, los bloques indirectos de ext2/ext3 (hasta el triple), archivos
  dispersos, datos en línea, enlaces simbólicos (no se siguen) y enlaces duros. Distingue mayúsculas, como Linux.
- **Discos que no se apagaron bien**: si el diario quedó a medias, SOMA lo repasa *en memoria* (transacciones completas,
  revocaciones, bloques escapados, sumas v1, v2 y v3) y lee lo que habría tras recuperarlo, sin escribir nada en el disco. Con
  un diario dañado por el corte hace lo mismo que `e2fsck`: una transacción rota es el final, y un bloque con la suma mala no se
  aplica.
- Probado contra 6 tipos de volumen creados con `mke2fs -d` (3.038 archivos, todos iguales byte a byte), 10 diarios a medias
  comparados con lo que deja `e2fsck` al recuperarlos, y 420 imágenes estropeadas con ASan/UBSan. Ver `docs/PARCHE_409_EXT4.md`.

<!-- SOMA_408_NTFS -->
### El Minero (1): SOMA lee discos de Windows (NTFS) (408)
- Primera pieza de **El Minero**, el explorador de los discos internos cuando SOMA arranca desde un USB: un lector de NTFS
  de solo lectura (`src/core/ntfs.c`), sin nada de libc, que entra en el núcleo de x86_64 y de la Raspberry Pi. Aún no
  tiene ventana ni orden: la aplicación llega en el 410.
- Lee carpetas pequeñas y grandes (índices B+ con bloques INDX), nombres largos y Unicode (tildes, sinogramas, emoji),
  archivos residentes, fragmentados, dispersos y comprimidos (LZNT1), enlaces duros, registros con `$ATTRIBUTE_LIST` y
  clústeres de 512 a 64 KiB. Oculta los nombres cortos de MS-DOS y los archivos de sistema (`$MFT`, `$LogFile`...).
  Los cifrados con EFS se listan pero no se leen.
- Un disco dañado no lo tumba: un bloque de índice roto se salta y el resto de la carpeta se lista.
- Probado contra volúmenes de verdad creados con `mkntfs` y llenados con `ntfs-3g` (1.197 archivos, todos iguales byte a
  byte) y contra 450 imágenes estropeadas al azar con ASan/UBSan: ningún fallo de memoria. Ver `docs/PARCHE_408_NTFS.md`.

<!-- SOMA_407_ARRASTRE -->
### Fluidez: arrastrar una ventana va más fino (407)
- Al arrastrar, la ventana solo se movía en pantalla con cada fotograma completo del escritorio, que redibuja el orbe (en
  QEMU, 20-40 ms cada uno). Ahora, en cada movimiento del ratón, se recompone sobre el fondo guardado (la capa del 207), y
  mientras dura el arrastre el orbe se anima a 10 fps.
- La capa no se usaba cuando el orbe tenía una respuesta en pantalla (casi siempre, empezando por el saludo). Durante el
  arrastre ahora también: la caja guardada incluye el texto. Además, mientras se arrastra no se recorta el orbe bajo la
  ventana, porque se va a destapar.
- Medido en QEMU (1 núcleo) arrastrando la Calculadora: la ventana pasa de 38 a 56 posiciones por segundo, y el orbe usa
  4 veces menos CPU mientras se arrastra. Ver `docs/PARCHE_407_ARRASTRE.md`.

<!-- SOMA_406_ASISTENTE -->
### Primeros pasos: el ratón va bien y hay un icono para volver al asistente (406)
- **El puntero del asistente iba al revés en vertical** (con el trackpad del ThinkPad y con cualquier ratón PS/2): el ratón
  da «arriba» en positivo y el escritorio lo resta; el asistente lo sumaba. Ahora va igual que en el escritorio y empieza
  donde estaba el puntero.
- **Icono ASISTENTE en el escritorio** (columna Sistema, debajo de la VPN): una lista con pasos marcados. Abre los primeros
  pasos en cualquier momento, igual que la orden `primeros_pasos`.
- Los consejos de la ayuda ya no se pintan encima del asistente (como no se pintan encima de la pantalla de bloqueo).
- Ver `docs/PARCHE_406_ASISTENTE.md`.

<!-- SOMA_405_HILOS_JUSTOS -->
### Fluidez: un programa en segundo plano ya no congela la pantalla (405)
- **En x86_64 el desalojo cooperativo no funcionaba.** Los puntos donde un hilo del núcleo cede la CPU (072, y el 098 en la
  máquina de SOMA-LANG: «un programa sin pausas no congela el sistema») solo actúan si el reloj levanta
  `sched_need_resched` cada 10 ms, y eso solo lo hacía el reloj de aarch64. En el T480s y en QEMU, un bucle en un hilo de
  ring 0 se quedaba la CPU hasta acabar. Medido en QEMU con un programa de 4 millones de vueltas en segundo plano
  (`spawn run`): antes, 73 fotogramas en 12 s y 35 movimientos del ratón atendidos; ahora, 951 fotogramas en 16 s,
  498 movimientos y el ratón a 1 ms como mucho. El programa termina igual.
- El motor matemático (Calculadora, hoja de cálculo, `calc`) también cede la CPU en cada rodaja: un cálculo largo puede
  durar hasta 20 s (su límite, del 374) y hasta ahora no la soltaba.
- **El escritorio ya no duerme a ciegas.** Cuando cede la CPU (a la página que carga, o tras un fotograma que no cabe en su
  periodo) lo hace en tramos de 2 ms y se despierta en cuanto llega una tecla o el ratón se mueve. Antes podía estar hasta
  150 ms sin ver nada.
- Ver `docs/PARCHE_405_HILOS_JUSTOS.md`.

<!-- SOMA_404_GRAFICA_FLUIDA -->
### Fluidez: gráficas correctas y sin tirones; el escritorio ya no duerme de más (404)
- **La gráfica de sin(x) entre −1000 y 1000 salía mal**: una onda limpia de unos 20 periodos en vez de 318. La Calculadora
  tomaba 1 muestra cada 2 píxeles y el seno se «plegaba» (aliasing). Ahora, con la vista quieta, toma 3 por píxel y, en las
  columnas donde la curva oscila, dibuja la banda que cubre. Mientras arrastras o haces zoom muestrea como antes (rápido) y
  al parar se afina sola.
- **Mover el ratón sobre una gráfica repintaba toda la gráfica** (rejilla, etiquetas y curvas: 13-17 ms en QEMU por cada
  movimiento). Ahora se guarda como imagen y solo se rehace si cambia la vista; encima se pintan la línea guía y los
  valores. En QEMU, el contenido de la ventana pasa de ~15 ms a 1 ms por fotograma y la latencia del ratón con la gráfica,
  de 28 ms a 5 ms como mucho.
- **El escritorio dormía tanto como había tardado cada fotograma** (190), aunque cupiese en su periodo: un fotograma de 30 ms
  dejaba la pantalla quieta 60 ms. Ahora solo duerme si el fotograma no cabe en su periodo (para no encadenarlos).
- Pruebas: `test_graf_376` comprueba la banda del seno, que mover el ratón no rehace la imagen y que se afina al parar.
  Ver `docs/PARCHE_404_GRAFICA_FLUIDA.md`.

<!-- SOMA_403_PRIMEROS_MEMORIA -->
### Primeros pasos: memoria y detalles (403)
- Paso **Memoria**: recordar lo que habláis (sí o no), aprender de lo que le cuentas y el **motor de embeddings**
  (automático, en este equipo o un servidor, con su dirección). Se guarda como `memoria config`.
- Paso **Detalles**: la **zona horaria**, si el reloj del equipo guarda UTC (Linux, Mac) o la hora local (si compartes disco
  con Windows) y, en el portátil, si el orbe **lee en voz alta** sus respuestas.
- Filas con interruptores y selectores: flechas para moverse y cambiar, Espacio para activar o desactivar, o clic.
- En todos los pasos, **AvPag salta el paso** (antes, con el teclado, no había forma de saltar la IA sin cerrar el
  asistente). El resumen añade memoria y zona horaria y junta las filas si no caben.
- Prueba nueva: `tests/test_primeros_403.c`. Ver `docs/PARCHE_403_PRIMEROS_MEMORIA.md`.

<!-- SOMA_402_PRIMEROS_IA -->
### Primeros pasos: la inteligencia artificial (402)
- Paso nuevo después de la contraseña (así la clave de la IA ya se guarda cifrada en el llavero): **¿Dónde está el modelo?**
  Tres tarjetas: **En este equipo** (los `.gguf` de `/modelos`, privado y sin internet), **En mi red local** (un servidor
  llama.cpp u otro compatible con OpenAI: se escribe la dirección) y **Un proveedor** (Claude, OpenAI o Gemini: se elige
  con Tab y se pega la clave, que se ve con puntos).
- Después, la lista de modelos que ofrece ese sitio (flechas e Intro) y una **prueba** de verdad: «Funciona (responde en
  N ms)» o el motivo del fallo. Esc vuelve una fase atrás; «Saltar» deja la IA para luego.
- Todo va a `/etc/llm.conf`, como en Ajustes > IA. La red y la prueba van en su propio hilo: la pantalla no se queda
  parada. El resumen añade la fila «IA».
- Prueba nueva: `tests/test_primeros_402.c`. Ver `docs/PARCHE_402_PRIMEROS_IA.md`.

<!-- SOMA_401_PRIMEROS_RED -->
### Primeros pasos: la red (401)
- Paso nuevo en el asistente, justo después del teclado: **Conexión a internet**. Arriba, cómo está conectado SOMA ahora
  (cable, móvil por USB o WiFi, con la IP), con un punto verde, ámbar (conectando) o gris.
- En el portátil, debajo, las redes WiFi cercanas: una por nombre, de mejor a peor señal, con las barras, si es abierta,
  WPA2/WPA3, guardada o la conectada. Flechas arriba y abajo (o clic) para elegir e Intro para conectar; si hace falta la
  clave, se escribe ahí mismo (se ve con puntos; Esc vuelve a la lista). Se guarda como cualquier red de Ajustes > Redes.
  Busca de nuevo cada 15 s mientras no hay conexión.
- Sin tarjeta WiFi (QEMU) o en la Pi, lo dice y se sigue con el cable.
- El resumen añade la fila «Red». Prueba nueva: `tests/test_primeros_401.c`. Ver `docs/PARCHE_401_PRIMEROS_RED.md`.

<!-- SOMA_400_PRIMEROS_PASOS -->
### Primeros pasos: el asistente de configuración (400)
- En el primer arranque de un SOMA sin configurar se abre un asistente a pantalla completa, con el estilo de la pantalla de
  bloqueo: bienvenida, **teclado** (español o EE. UU., con una caja para probar la ñ y los acentos), **contraseña de la
  sesión** (activa el llavero) y un resumen. Todo se puede saltar («Ahora no» o Esc) y volver atrás; se maneja con el
  teclado o con el ratón.
- La distribución de teclado ahora se recuerda (`/etc/teclado.conf`), también con la orden `teclado es|us`. La línea de
  GRUB (`soma.teclado=`) sigue mandando si está.
- Orden nueva: `primeros_pasos` lo vuelve a abrir cuando quieras.
- No se abre solo en un arranque de prueba (QEMU con `opt/soma/cmds`, `openurl`, `selftest`, `url` o el nuevo
  `opt/soma/sin_asistente`, que ahora pasan `boot_smoke`, `cpu_matrix`, `idle_check`, `fault_check` y `killtest`), ni en
  aarch64 (allí aún no hay forma de distinguir una prueba: se abre con la orden).
- Prueba nueva: `tests/test_primeros_400.c`. Ver `docs/PARCHE_400_PRIMEROS_PASOS.md`.
- Arreglo de la CI del 397: `test_sshapp_370` y `test_vpnapp_371` compilan las aplicaciones SSH y VPN sin el núcleo y les
  faltaban `llavero_existe` y `llavero_abierto` (en Linux x86_64 el `make ci` fallaba al enlazar; en el Mac se omiten).

<!-- SOMA_399_RELOJ_FANTASMA -->
### Arreglo: la hora que parpadeaba abajo a la izquierda (399)
- Desde las primeras versiones, de vez en cuando salían unos milisegundos la hora (y en el portátil, «Batería N %») abajo a
  la izquierda. Era el código de la antigua barra inferior, que ya no existe: cada segundo seguía pintando la hora en
  x=140 y la batería en x=270, y el fotograma siguiente lo tapaba. Se quita; la hora y la batería siguen en el cuadro de
  estado del escritorio. Ver `docs/PARCHE_399_RELOJ_FANTASMA.md`.

<!-- SOMA_398_ORDENES_AGENTE -->
### Seguridad: el agente consulta el equipo, pero solo lo cambia si se lo pides tú (398)
- Varias órdenes que el agente puede usar tenían una suborden que cambia el equipo: `wifi conectar/desconectar/olvidar`,
  `usb hid on/off` (el teclado y el ratón USB), `httpd on/off`, `cpus 1|todos`, `netif usar`, `fan`, `gpio N <valor>`,
  `hdmi swap`, `energia`, `brillo`, `trackpad`, `teclado es|us` y `escritorio reiniciar|prueba`. Una página o un correo con
  instrucciones escondidas podía pedírselas.
- Ahora el agente solo puede hacer ese cambio si **tu misión** habla de ello, como ya pasaba con las direcciones de red
  (193): «baja el brillo» deja `brillo -`; «conéctate a la WiFi Casa» deja `wifi conectar Casa`, pero no otra red. Lo que
  dice una página, un correo o un resultado de búsqueda no cuenta, ni la misión que un agente delega a otro.
- Consultar sigue igual: `wifi`, `wifi buscar`, `usb hid status`, `httpd`, `cpus prueba`, `gpio N`...
- Prueba nueva: `tests/test_ordenes_agente_398.c`. Ver `docs/PARCHE_398_ORDENES_AGENTE.md`.

<!-- SOMA_397_CLAVES_RED -->
### Seguridad: las claves de SSH y de la VPN, fuera del alcance del agente (397)
- Un agente ya no puede leer `/etc/ssh_clave_soma` (la identidad SSH de SOMA, con la que entra en tus equipos) ni
  `/etc/vpn_perfiles.conf` (las claves privadas WireGuard). Hasta ahora `cat` las mostraba: llegaron con el 370 y el 371,
  después de la lista de secretos.
- Con contraseña de sesión, las dos van **cifradas en el llavero** como las claves de la IA y del correo. Si ya tenías
  llavero, se cifran solas la próxima vez que desbloqueas.
- Con el llavero cerrado, SSH no se inventa otra identidad y la VPN no guarda perfiles a medias: avisan de que hay que
  desbloquear.
- Segunda barrera en el VFS: el agente no puede cambiar las autoridades TLS de confianza (`/etc/tls_confianza.pem`), las
  huellas SSH conocidas (`/etc/ssh_conocidos`) ni sus propios destinos de red (`/etc/agente_red.conf`), aunque alguna orden
  futura olvide la comprobación de `/etc`. Leerlos sí puede.
- Prueba nueva: `tests/test_claves_red_397.c`. Ver `docs/PARCHE_397_CLAVES_RED.md`.

<!-- SOMA_396_RENDIMIENTO -->
### Fluidez: la orden `rendimiento` (396)
- `rendimiento` dice cuántos fotogramas por segundo da el escritorio mientras se usa, cuánto tarda cada uno (p50, p95, p99 y
  máximo) y cuánto pasa desde una tecla o un movimiento del ratón hasta la pantalla. `rendimiento reiniciar` pone las medidas a
  cero. Siempre activa y sin coste en reposo. Ver `docs/PARCHE_396_RENDIMIENTO.md`.

<!-- SOMA_395_LLAVERO -->
### Seguridad: el llavero de la sesión (395)
- Con contraseña de sesión, las claves de la IA (`/etc/llm.conf`), la cuenta de correo (`/etc/correo.conf`) y todo
  `/etc/secreto/` se guardan cifrados (AES-128-GCM) y se abren al desbloquear, como el llavero de macOS o GNOME Keyring. La WiFi
  queda como secreto del sistema y se conecta al arrancar. Cambiar la contraseña no recifra nada y `bloqueo quitar` lo descifra
  todo. Ver `docs/PARCHE_395_LLAVERO.md`.

<!-- SOMA_394_BLOQUEO -->
### Pantalla de bloqueo con contraseña (394)
- `bloqueo contrasena` pone la contraseña de la sesión, escrita en la propia pantalla de bloqueo. Con contraseña, el escritorio
  arranca bloqueado y se bloquea solo tras 10 minutos sin actividad (`bloqueo minutos N`). También `bloqueo` (ya),
  `bloqueo quitar` y `bloqueo estado`. Se guarda PBKDF2-HMAC-SHA256 con sal, nunca la contraseña.
- Seguridad: el sistema de archivos rechaza a un agente cualquier escritura o borrado de los secretos (`/etc/secreto/`,
  `/etc/llm.conf`, `/etc/wifi.conf`…) y de los ajustes del bloqueo; antes solo lo comprobaban las órdenes del shell una a una.
  Ver `docs/PARCHE_394_BLOQUEO.md`.

<!-- SOMA_393_PRUEBA_LARGA -->
### Estabilidad: prueba de uso prolongado en la CI (393)
- `make soak-check` usa SOMA en QEMU un rato seguido (ventanas, Python, JavaScript, C, hoja de cálculo, archivos) y falla si el
  montículo pierde memoria, se corrompe o hay un pánico. Corre en la CI de GitHub en cada `push` (x86_64). Ver
  `docs/PARCHE_393_PRUEBA_LARGA.md`.

<!-- SOMA_392_PARCHES_IA -->
### Seguridad: los parches de la IA sin confirmar, solo en apps, interfaz y lenguaje (392)
- Con `ejecutar.py --sin-aprobar` (modo desatendido) un parche que propone el agente solo se aplica si todos sus archivos están en
  `src/apps`, `src/ui` o `src/lang`; el núcleo, los controladores y los servicios aislados piden siempre una persona. Con la
  confirmación de siempre, nada cambia. Ver `docs/PARCHE_392_PARCHES_IA.md`.

<!-- SOMA_391_RESCATE_SANO -->
### Estabilidad: el rescate de aplicaciones comprueba la memoria (391)
- Cuando una aplicación del escritorio o el motor del navegador fallan dentro del núcleo, SOMA comprueba el montículo antes de
  seguir. Si el fallo lo dejó dañado, el sistema se detiene con el informe de pánico en vez de seguir y estropear datos más tarde.
  `escritorio fallo monticulo` lo prueba. Ver `docs/PARCHE_391_RESCATE_SANO.md`.

<!-- SOMA_390_NAVEGADOR_ORIGEN -->
### Seguridad: el navegador aplica el mismo origen y protege la red local (390)
- `fetch` y `XMLHttpRequest` a otro sitio van sin cookies (salvo `credentials: 'include'` o `withCredentials`) y la página solo
  ve la respuesta si el servidor la autoriza con `Access-Control-Allow-Origin`, como en Chrome y Firefox. Antes, cualquier página
  podía leer tu correo web o tu banco con tu sesión.
- Una página de Internet ya no puede pedir nada a la red local (tu router, tu NAS, `localhost`): ni imágenes, ni scripts, ni
  `fetch`. Navegar a esas direcciones sigue funcionando, y las páginas de la red local cargan lo suyo. Ver
  `docs/PARCHE_390_NAVEGADOR_ORIGEN.md`.

<!-- SOMA_389_NUCLEO -->
### Seguridad: núcleo más robusto en la frontera con ring 3 (389)
- La NMI y la excepción de verificación de máquina (#MC) tienen pila propia (IST2 e IST3) en todos los núcleos, y la salida de las
  llamadas al sistema cierra las interrupciones antes de volver a la pila del usuario. Antes, una interrupción en esos instantes se
  apilaba en la dirección que hubiera puesto el programa de usuario. Ver `docs/PARCHE_389_NUCLEO.md`.

<!-- SOMA_388_WIFI_REBAJA -->
### Seguridad: la WiFi no se rebaja a abierta (388)
- Si una red está guardada con clave (o se da la contraseña), SOMA ya no se conecta a un punto de acceso **abierto** con el mismo
  nombre: antes elegía el de más señal y un atacante con un móvil se quedaba con todo el tráfico sin cifrar, también en la
  conexión automática. Si solo queda el abierto, no se conecta y `wifi` dice por qué. En el T480s y en la Pi 5. Ver
  `docs/PARCHE_388_WIFI_REBAJA.md`.

<!-- SOMA_387_LECTURA -->
### Seguridad: lo que un agente no puede leer (387)
- Un agente ya no lee los discos por debajo del sistema de archivos: `blk read|copy|test`, `ahci read|test`, `nvme read|test` y
  `fat ls|cat|get` le devuelven `AGENT_DENIED` (con ellas se leía cualquier sector del disco del sistema: la clave de la WiFi, las
  del LLM y del correo, la memoria). Sin suborden siguen enseñando los discos. Desde el terminal todo sigue igual.
- `/etc/correo.conf` (la contraseña del correo va en base64) pasa a la lista de secretos que un agente no puede leer, y la lista se
  compara con la ruta normalizada: `etc/secreto/x` (sin barra) se saltaba el filtro. Ver `docs/PARCHE_387_LECTURA.md`.

<!-- SOMA_386_CI_GCC15 -->
### CI de GitHub en verde con Ubuntu 26.04 (386)
- `ubuntu-latest` es ya Ubuntu 26.04 con **gcc 15**: daba un falso `-Wstringop-overflow` en `contactos.c` que, con `-Werror`,
  paraba la compilación x86_64 y aarch64. `put()` se reescribe para que el compilador vea que no se sale del búfer.
- Los ejecutores de Ubuntu y macOS ya no traen **Pillow**: `test_pasarela_342` salta la conversión de SVG a PNG si no hay con
  qué hacerla, en vez de fallar.
- Comprobado en un Ubuntu 26.04 montado con `debootstrap` (gcc 15.2, Python 3.14): compilación sin avisos, arranques, `cpu-matrix`,
  `sbx-check`, `idle-check`, `fault-check`, las 22 órdenes de aarch64 y `make ci`, también sin Pillow ni QEMU.
<!-- SOMA_385_ROMS_MODELOS -->
### Consolas: las ROM van en MODELOS/roms del pendrive (385)
- El sitio de las ROM es la carpeta **`roms`** de la partición **MODELOS** del pendrive de SOMA (`/modelos/roms` en SOMA): se
  llena desde el ordenador (en SOMA es de solo lectura) y es lo primero que mira Consolas, con dos niveles de subcarpetas
  (`roms/snes/`, `roms/nes/`...). `/usuario/roms` y los pendrives externos siguen valiendo.
- Los pendrives nuevos traen `MODELOS/roms`; `construyeimagen.py --grabar` la crea en los que ya tienes (sin tocar nada más), y
  SOMA la crea al agrandar MODELOS.
<!-- SOMA_384_ROMS_USB -->
### Consolas: los juegos del pendrive salen en la lista (384)
- La lista **En tus carpetas** de Consolas solo buscaba en el disco interno (BIGFS): las ROM de un pendrive (`/usb/<etiqueta>`,
  FAT o exFAT) y las de **Mi unidad** cuando es exFAT no aparecían, aunque se podían abrir desde Archivos. Ahora se buscan
  también ahí, en cualquier carpeta del pendrive hasta dos niveles por debajo (`/usb/PENDRIVE/roms/snes/juego.sfc`).
- La lista se rehace sola al enchufar o quitar un pendrive, y una ROM que se alcanza por dos carpetas sale una sola vez.
<!-- SOMA_383_DUALSENSE -->
### Consolas: mando de PS5 (DualSense) y DualShock 4 (383)
- El **DualSense** (y el Edge) y el **DualShock 4** se reconocen por USB: son dispositivos compuestos, con tres interfaces de
  audio (y sus ajustes alternativos) delante del HID, que antes se quedaba fuera de las 4 interfaces que se guardaban. Ahora los
  ajustes alternativos no ocupan sitio, caben 8 interfaces y el descriptor de configuración se lee hasta 1024 bytes.
- La **barra de luz** dice el jugador: azul el 1, roja el 2 (en el DualSense, además, uno o dos LED de jugador); se cambia sola
  al intercambiar jugadores. El menú **Mandos** lo indica y nombra los botones como en el mando (Cruz, Círculo, Create, PS...).
<!-- SOMA_382_MANDOS -->
### Consolas: mandos USB (382)
- Las consolas se juegan con **mandos USB**: HID (genéricos, DualShock 4, DualSense, 8BitDo, clones de SNES...) leyendo su
  descriptor de informe, y Xbox 360 y Xbox One / Series por cable. Dos jugadores; se reconocen al enchufarlos. En PC y en Raspberry Pi 5.
- Menú **Mandos**: los conectados, el mando en vivo y la tabla para cambiar cada botón pulsándolo en el mando. Se guarda en
  `/etc/mandos.conf`.
<!-- SOMA_381_GITHUB -->
### Listo para GitHub: parches 378 a 380 (381)
- README: la sección **Consolas** con las cinco consolas en una tabla (qué se emula y cómo se ha comprobado), las teclas de cada
  una, dónde se guardan las partidas y cómo pasar las pruebas públicas de la NES y de la Super Nintendo.
- CI repetida en local (gcc 13 y 12, clang, `-Werror` en x86_64, aarch64 y Raspberry Pi 5, arranques, presupuesto): en verde.
<!-- SOMA_380_SNES -->
### Consolas: la Super Nintendo (380)
- **Consolas** juega a la **Super Nintendo / Super Famicom** (`.sfc`, `.smc`): 65C816 y SPC700 que pasan todas las pruebas de
  SingleStepTests (5,3 millones), DMA y HDMA, PPU con los modos 0 a 7 (modo 7, mosaico, desplazamiento por columna, ventanas,
  suma y resta de colores, alta resolución y entrelazado) y el DSP de 8 voces con eco.
- Cartuchos LoROM, HiROM y ExHiROM con su memoria; NTSC y PAL; partidas guardadas. Los chips especiales (Super FX, SA-1,
  DSP-1) se nombran en el aviso: llegarán en otro parche.
<!-- SOMA_379_NES -->
### Consolas: la NES (379)
- **Consolas** juega a la **NES / Famicom** (`.nes`): 6502 con todas sus instrucciones, PPU punto a punto (desplazamientos a
  mitad de pantalla, impacto del sprite 0), sonido con sus cinco canales y la mezcla de la consola, NTSC y PAL.
- Mapeadores 0, 1, 2, 3, 4 (MMC3 con su IRQ de líneas), 7, 11, 66 y 71; la memoria del cartucho y las partidas guardadas.
- Pasa nestest, instr_test, instr_timing, ppu_vbl_nmi, apu_test, mmc3_test y sprite_hit (las pruebas públicas de la comunidad).
<!-- SOMA_378_MASTER_SYSTEM -->
### Consolas: Master System y Game Gear (378)
- La aplicación de la Mega Drive pasa a llamarse **Consolas** y juega también a la **Master System** (`.sms`) y a la **Game Gear**
  (`.gg`): VDP en modo 4 (desplazamientos con sus bloqueos, sprites con zoom, interrupciones de línea), mapeadores Sega y
  Codemasters con la memoria del cartucho, sonido PSG (estéreo en la Game Gear), pausa, región y partidas guardadas.
- Cada consola es una pieza aparte (`emu_sis`): la NES, la Super Nintendo y las recreativas irán igual.
<!-- SOMA_377_GITHUB -->
### Listo para GitHub: parches 364 a 376 (377)
- README con las aplicaciones nuevas (Contactos y Calendario con IA, Hoja de cálculo, Procesador de textos, Calculadora con
  gráficas y el matemático, SSH, VPN, Mega Drive, Mi unidad) y cómo pasar las pruebas.
- CI repetida en local paso a paso (gcc 13 y 12, clang, sin herramientas opcionales, `-Werror` en x86_64 y aarch64, arranques,
  servicios aislados, presupuesto): todo en verde. Para macOS, las referencias débiles sin definir pasan a ser definiciones
  débiles (su enlazador no las acepta). Paso nuevo en la CI: órdenes por la consola serie de la imagen aarch64.
- Exportadores con los temas nuevos (`hoja`, `textos`, `matematico`, `ssh`, `vpn`, `megadrive`, `contactos`...).
<!-- SOMA_376_GRAFICAS -->
### Gráficas de funciones (376)
- **Calculadora**: modo **Gráfica** con varias funciones, zoom con la rueda, arrastrar y los valores bajo el ratón; las gráficas
  del historial se ven en miniatura y se abren con un clic.
- **Motor**: `grafica(f, x, a, b)` analiza la función: cortes con los ejes, máximos y mínimos, asíntotas, dominio y límites en ±∞,
  con valores exactos (`-sqrt(10)/2`, `3*pi/2`).
- **Orbe**: «dibuja x² − 4», «representa sin(x) y cos(x) entre −π y π» abren la Calculadora con la gráfica y responden con el análisis.
<!-- SOMA_375_ORBE_APPS -->
### El orbe abre las aplicaciones nuevas (375)
- «Abre la calculadora», «conecta la VPN», «abre el terminal SSH», «quiero jugar a la Mega Drive», «abre la hoja de cálculo»,
  «abre el procesador de textos», «pon las noticias» y «cierra la calculadora» llegan a su orden (antes, el modelo del LCM no conocía
  estas aplicaciones). «Crea una calculadora» o «¿qué es una VPN?» siguen yendo al programador y al modelo.
- La VPN dice desde el orbe si se ha conectado o por qué no; frases de abrir y cerrar sin errores de concordancia.
<!-- SOMA_374_PRUEBAS_RAPIDAS -->
### Pruebas rápidas, límite de tiempo del motor y aarch64 al día (374)
- **`make test-rapido`**: la batería de `make test` en paralelo (grupos independientes por hilo) y con caché de compilación de las
  pruebas del anfitrión; los fallos se repiten a solas antes de contarlos. En esta máquina (2 núcleos): 1178 s en frío, 379 s con caché.
- **Motor matemático**: límite de tiempo por cálculo (20 s) en todos sus bucles largos; `factorial`, `comb` y `fib` enormes al
  momento; los enteros que no caben se resumen («entero de 77338 cifras ≈ 1.8192e+77337») y se puede seguir operando con ellos.
- **aarch64**: compila de nuevo (QEMU virt y Raspberry Pi 5); la imagen del núcleo ya no pisa el heap (mapa de memoria nuevo y
  comprobación en el enlazador); las órdenes que responden por búfer (`calc`, `vpn`, `ssh`, `megadrive`, `hoja`) ya se ven en la
  consola serie; `make test-aarch64` lo prueba arrancando la imagen.
<!-- SOMA_373_MATEMATICO -->
### El matemático: motor matemático exacto para todo el sistema (373)
- **Motor exacto y determinista** compartido por la hoja de cálculo, la nueva Calculadora, la orden `calc` y el agente: enteros sin
  límite, fracciones, radicales, complejos; simplificar, factorizar, resolver ecuaciones y sistemas, derivar, integrar (primitivas
  comprobadas derivando, definidas exactas o numéricas), límites, series, Taylor, **ecuaciones diferenciales** (con condiciones
  iniciales; verificadas en la ecuación), matrices (det, inversa, autovalores), primos y factorización, 50 cifras de π o √2.
- **Hoja de cálculo**: función `=MATE("...")`; y en el motor, las funciones de la hoja (`PAGO`, `VNA`, `TIR`…) y `excel("...")`.
- **Calculadora** (aplicación nueva): básica, científica y de matemáticas, historial, variables, grados/radianes; calcula en un hilo.
- **Agente «el matemático»**: las preguntas de matemáticas al orbe se calculan con el motor sin modelo; en los problemas el modelo
  plantea y pide cada operación al motor, y un verificador rechaza las cifras que no salgan del motor. Orden `calc`.
<!-- SOMA_372_MEGADRIVE -->
### Emulador de Mega Drive (372)
- Aplicación nueva **Mega Drive** (icono de mando), al estilo de Gens: biblioteca con lo que encuentra en tus carpetas y recientes,
  pantalla ajustada o a píxel exacto, sonido, pausa, reinicio, **10 ranuras de partida** (F5/F8, F6/F7), la memoria del cartucho se
  guarda sola, mando de 3 o 6 botones, región automática o forzada. Teclado como en Gens (flechas, Intro, A S D, Q W E).
- Consola escrita para SOMA: **68000** y **Z80** exactos contra las colecciones de SingleStepTests (821 970 y 1 096 000 instrucciones,
  ciclos incluidos), **VDP** igual píxel a píxel a Genesis Plus GX en todas sus funciones (planos, desplazamientos, ventana,
  sprites, sombra y brillo, DMA, interrupciones), **YM2612 + PSG**, SRAM, ROM SMD y de más de 4 MB, partidas guardadas.
- El gestor de archivos abre las ROM (un `.md` de Markdown sigue abriéndose como texto); orden `megadrive`.

<!-- SOMA_371_VPN -->
### VPN WireGuard (371)
- Aplicación nueva **VPN** (escudo con candado): se **pega o importa el `.conf`** del proveedor o del router (Mullvad, Proton,
  Fritz!Box, OpenWrt, wg-easy…) y se ve al momento lo entendido o el error en claro; o se **crea a mano** con una clave nueva cuya
  parte pública se copia para el servidor. Un botón para conectar; estado con tu dirección, último saludo y tráfico.
- Todo lo que va a AllowedIPs sale cifrado por el túnel (navegador, correo, IA, `curl`, `ping`…); **la red de casa sigue directa**;
  con DNS en el perfil, los nombres se preguntan por el túnel; si el servidor se pierde, el tráfico no se escapa por fuera.
- WireGuard escrito para SOMA: Noise_IKpsk2 (X25519, ChaCha20-Poly1305, BLAKE2s), ventana contra repeticiones, renovación de claves
  y keepalive; MSS de TCP ajustado al túnel. Probado contra **wireguard-go** de verdad (con y sin clave compartida) y con SOMA
  arrancado en QEMU (ping, HTTP de 165 KB y DNS por el túnel).
- Orden `vpn`: `vpn`, `vpn conecta [perfil]`, `vpn desconecta`, `vpn importa <archivo.conf> [nombre]`, `vpn clave <perfil>`,
  `vpn ventana`. Abrir un `.conf` de WireGuard en el gestor de archivos lo lleva a la VPN.

<!-- SOMA_370_SSH -->
### Cliente SSH para los equipos de la red (370)
- Aplicación nueva **SSH** (icono con «>_»): lista de equipos, **Buscar en mi red** (pregunta a toda la red local y prueba el puerto
  22; enseña lo que contesta cada uno: OpenSSH, Dropbear…), formulario sencillo y una **terminal xterm completa**: colores de 16, 256
  y 24 bits, nano, vim, htop, tmux, mc, líneas de caja, pantalla alternativa, historial con la rueda, copiar arrastrando y pegar.
- Seguridad: la primera vez se enseña la **huella** del equipo (igual que `ssh-keygen -lf`) y se recuerda; si cambia, **no se
  entra** y se avisa. Todo el SSH corre en un **proceso aislado de ring 3** (sshtun); el núcleo solo ve el texto de la terminal.
- Protocolo propio: curve25519-sha256 con *strict KEX* (Terrapin), claves de servidor Ed25519, ECDSA P-256 y RSA (rsa-sha2-512/256),
  cifrado aes128-gcm@openssh.com o aes128-ctr + hmac-sha2-256 (routers con Dropbear), renegociación de claves.
- Entrar con contraseña, keyboard-interactive o la **clave de SOMA** (Ed25519, se crea sola); «Instalar clave» la pone en el
  equipo y ya no hace falta la contraseña. La contraseña nunca se guarda.
- Orden `ssh` para la consola: `ssh` (equipos), `ssh <equipo|usuario@ip> <orden>` (con la clave de SOMA, solo en equipos cuya
  huella ya se confirmó), `ssh buscar`, `ssh clave`, `ssh ventana [equipo]`. El agente no puede usarla.

<!-- SOMA_369_OFICINA -->
### SOMA usa la hoja de cálculo y el procesador de textos cuando hacen falta (369)
- «Escribe una carta a la comunidad en Word», «redacta un documento sobre…», «hazme un informe en el procesador de textos»: el modelo
  lo redacta y queda en el **Procesador de textos** con sus estilos, guardado en /usuario/Documentos (DOCX, u ODT si se pide para
  LibreOffice) y abierto para revisarlo; lo que no sabe lo deja [entre corchetes].
- «Hazme una hoja de cálculo con los gastos del mes», «crea un excel con las notas…»: el modelo da la tabla (con fórmulas en
  castellano) y queda en la **Hoja de cálculo** con títulos en negrita, anchos y la primera fila fija, guardada (XLSX u ODS) y abierta.
- «Corrige / mejora / traduce el documento»: se hace sobre el documento abierto (Ctrl+Z lo deshace); «resume el documento» lo
  resume en el chat sin tocarlo.
- El agente con herramientas recibe siempre (con o sin memoria) el documento y el libro abiertos con sus órdenes (`textos …`,
  `hoja …`) cuando la misión habla de ellos, y esas misiones ya no se contestan «de memoria» sin usarlas.

<!-- SOMA_368_PROCESADOR -->
### Procesador de textos, hecho como la hoja de cálculo (368)
- Aplicación nueva **Procesador de textos** (icono TEXTOS, bajo la Hoja): páginas A4 como en Word o LibreOffice, estilos (Normal,
  Título 1-3, Viñetas, Numerada, Cita), negrita, cursiva, subrayado y tachado (con selección o para lo que se escriba), alineación
  (izquierda, centro, derecha, justificado), listas, deshacer/rehacer por palabras, buscar y reemplazar (sin mayúsculas ni tildes),
  copiar y pegar con formato, clic/doble clic/triple clic, Mayús+flechas, zoom con Ctrl+rueda y cuenta de palabras y páginas.
- Abre y guarda **DOCX** (Word) y **ODT** (LibreOffice), Markdown y texto; **exporta a PDF** con la misma maquetación que se ve en
  pantalla. Los DOCX/ODT que llegan de fuera se leen en el servicio aislado mimesvc (ring 3); el núcleo vuelve a validar lo que
  devuelve. Probado en ambos sentidos con LibreOffice y con python-docx. Los documentos nuevos van a /usuario/Documentos.
- **IA** en el documento: Corregir, Mejorar, Resumir, Más formal, Continuar, Esquema, Inglés, o lo que se pida; trabaja con lo
  elegido (o el documento entero) y la respuesta se inserta o sustituye con su formato (Ctrl+Z lo deshace).
- Orden `textos` (ver, escribe en Markdown, inserta, cambia, borra, estilo, alinea, buscar, reemplazar, guardar…) para la consola
  y el agente; `textos ventana [archivo]` abre la ventana. El Gestor de archivos abre los .docx/.odt con el procesador.


<!-- SOMA_367_NOTICIAS_ORBE -->
### El orbe responde a las noticias con la aplicación Noticias, y titulares con imagen (367)
- «¿Qué noticias locales hay?», «dime las noticias de España», «noticias tecnológicas», «qué ha pasado hoy en el mundo», «noticias de
  deportes»…: el orbe (y el chat en modo Agente) usa la **aplicación Noticias**: carga la categoría, la resume con IA citando cada
  titular [n] con sus fuentes, y lo dice. Antes iba a una búsqueda general en Internet.
- «Noticias de Villafranca del Bierzo», «qué pasa en León»: noticias de ese lugar en una consulta puntual, sin cambiar el lugar de Local.
- Lo que no es «dame las noticias» sigue como antes: investigar, un tema concreto («noticias sobre la vivienda»), escribir un informe…
- **Imágenes**: los titulares de canales que traen imagen (`media:content`, `media:thumbnail`, `enclosure` o una imagen en la entradilla)
  llevan su miniatura en la aplicación. Se piden solo cuando el texto está cargado y no se está haciendo el resumen, y se decodifican
  aisladas (imgdec). Google Noticias no manda imágenes en sus canales: salen en los canales propios que las incluyan.
- Ver `docs/PARCHE_367_NOTICIAS_ORBE.md`.

<!-- SOMA_366_AGENDA_IA -->
### Contactos y Calendario entienden frases libres con IA, y voces desde archivo (366)
- **Contactos**: «mi tía Ana García vive en Cacabelos en el número 12 de la calle Melancolía, nació el 22 de noviembre de 1970» se
  convierte en la ficha (nombre, apellidos, dirección, localidad, nacimiento, grupo Familia y la relación en la nota). Lo entiende el
  modelo de lenguaje si hay uno configurado; lo que se le escape (emails, teléfonos) lo completan las reglas de siempre, y sin modelo
  funcionan solo las reglas. Si la persona ya está en la libreta, se completa su ficha en vez de duplicarla.
- **Calendario**: igual para las citas («el jueves que viene a las cinco y media dentista en la calle Ancha, avísame una hora antes»):
  fecha, hora, duración, lugar, aviso, repetición y categoría.
- Las dos ventanas no esperan al modelo: mientras lo entiende dicen «Entendiendo la frase…» y luego enseñan el resultado.
- **Voz de un contacto desde un archivo**: en la pestaña Voz, «Importar un archivo de voz (.wav)» (sugiere los de Audio, Descargas y Mi
  unidad). Se pasa a 16 kHz mono y se queda con los 30 primeros segundos, como las grabadas.
- Las fotos de la cámara (Imágenes/Fotos, desde el 363) también se sugieren al poner la foto de un contacto.
- Ver `docs/PARCHE_366_AGENDA_IA.md`.

<!-- SOMA_365_CODER_VISUAL -->
### El Coder prueba de verdad sus programas con IA y los corrige (365)
- Nuevo botón **Comprobación visual IA** en el Coder (se recuerda). Con él activado y un modelo con visión, después de compilar un
  programa con ventana SOMA lo **abre**, el modelo hace de **probador**: mira la ventana, escribe una prueba corta (clics, teclas y
  qué debería verse), SOMA la **ejecuta de verdad** sobre el programa (clics simulados, sin mover tu ratón) y captura otra vez; el
  modelo compara y dice **FUNCIONA** o **FALLA** con los problemas. Si falla, el programador corrige y se vuelve a probar (hasta 3
  rondas; la corrección solo se queda si compila).
- Las capturas quedan en `/agent/coder_prueba_antes.png` y `_despues.png`; la prueba y el veredicto, en `/agent/coder_ultimo.txt`.
- Desactivado, queda la revisión de diseño de siempre (parche 248). Vale también para los programas que pide el agente.
- Ver `docs/PARCHE_365_CODER_VISUAL.md`.

<!-- SOMA_364_CHAT_VIVO -->
### SOMA responde en tiempo real y enseña lo que piensa (364)
- **La respuesta aparece según llega**, con su formato (títulos, listas, fórmulas, código), en vez de esperar al final: con el
  motor local («En SOMA»), con un servidor local (llama-server, LM Studio, Ollama…) y con ChatGPT, Claude y Gemini (se piden en
  streaming; si el servidor no lo hace, todo sigue como antes).
- **El razonamiento del modelo, a un clic:** pulsando en la cabecera «Pensando…» se despliega lo que va pensando (los modelos que lo
  dan: `reasoning_content`, *thinking* de Claude, partes *thought* de Gemini o `<think>…</think>`). En modo Agente se ven los
  pensamientos de cada paso. Al terminar, la respuesta lleva un botón **Razonamiento** para volver a verlo. Se queda en la
  conversación mientras SOMA está encendido (no se guarda en el historial).
- Por dentro: `netsvc` publica lo que va recibiendo (`SBX_NET_F_STREAM`, `sbx_progreso`) y el núcleo lo descodifica
  (`src/agent/llm_vivo.c`: chunked + SSE de OpenAI, Claude y Gemini). Ver `docs/PARCHE_364_CHAT_VIVO.md`.

<!-- SOMA_363_ACCESO -->
### Un solo sitio para tus archivos: Mi unidad y los USB (363)
- **Todos los programas guardan y abren en Mi unidad** (`/usuario`), cada uno en su carpeta: «Guardar imagen» del navegador
  va a Imágenes, las descargas a Descargas, Paint a Imágenes/Dibujos, la cámara a Imágenes/Fotos y Vídeos, las capturas a
  Imágenes/Capturas, Vídeos y Audio, la Grabadora a Audio, el Bloc de notas y la Maquetación a Documentos, la Hoja de cálculo a
  Documentos/Hojas de cálculo y el programador y el editor de código a Proyectos. Las subcarpetas se crean solas la primera vez.
  Antes muchos guardaban en `/workspace` o en el almacén y luego no se podía abrir lo guardado.
- **Pendrives y discos USB externos** en `/usb/<nombre>` (Archivos, cuadros de abrir y guardar, `ls /usb`, `disco`): exFAT con
  lectura y escritura, FAT de solo lectura; se montan solos al enchufarlos. El pendrive del sistema nunca aparece.
- Ver `docs/PARCHE_363_ACCESO_USUARIO.md`.

<!-- SOMA_362_CARGA_CEDE -->
### El sistema ya no se frena mientras se carga un modelo de IA (362)
- Al cargar un modelo (el de embeddings de la memoria al arrancar o tras 10 minutos sin uso, o el LLM local), el motor leía
  cientos de MiB del pendrive dentro de una sola llamada tras otra: el disco USB espera cada transferencia girando y el reloj solo
  desaloja a un proceso cuando lo pilla en ring 3, así que el escritorio se quedaba casi sin CPU hasta que terminaba la carga.
  Ahora una lectura larga cede el núcleo 0 entre trozos cuando el proceso ha gastado su rodaja de 10 ms. Vale para todos los
  programas de ring 3 (IA, voz, Python…).

<!-- SOMA_361_HILOS_IA -->
### El motor de IA local ya no va a trompicones con la memoria (361)
- El hilo principal del motor (el que marca el paso en cada barrera de ggml) corre en el núcleo 0 junto a todo el sistema; con 8
  hilos, los otros 7 pasaban buena parte del tiempo esperándolo. Ahora, por defecto, **un hilo por núcleo físico**: con SMT
  (T480s: 4 núcleos, 8 hilos) se usan 4 y nunca el hermano HT del núcleo 0. Los hilos de usuario (IA y voz) se reparten por
  núcleos físicos distintos.
- **Un threadpool por orden**: antes llama.cpp lanzaba y recogía los hilos en cada grafo (en el chat local, en cada token).
- `ia hilos [N|auto]` fija los hilos de cálculo para medir; `ia` enseña los que se usan. Nunca más que núcleos libres + 1: antes,
  si la voz cogía núcleos a mitad de una orden, el motor podía caerse al crear hilos.
- Memoria: el vector de la misión se calcula una vez (antes, en cada paso del agente) y se reutilizan los últimos 4 vectores
  durante 10 minutos; los embeddings pendientes en segundo plano se cortan en cuanto llega una pregunta.

<!-- SOMA_360_HOJA_GRAFICOS -->
### Hoja de cálculo: gráficos, IA y el resto de SOMA (360)
- **Gráficos** de columnas, barras, líneas, tarta, área y dispersión: botón de gráficos de la barra (con la selección o la tabla
  donde está el cursor), arrastrar para mover, la esquina para cambiar el tamaño, doble clic para el tipo, el título, la leyenda,
  los datos o borrarlo; Supr también lo borra. Se pintan en SOMA y **se guardan en el XLSX**: Excel, LibreOffice y openpyxl los
  abren con sus series, y SOMA lee los gráficos de los XLSX de fuera. En ODS no van (se avisa en el documento del parche).
  Orden: `hoja grafico columnas A1:D5 titulo Ventas`, `hoja grafico` (lista), `hoja grafico borrar N`.
- **IA dentro de la hoja** (botón IA): se le pregunta sobre la hoja («suma los gastos por concepto», «fórmula del IVA para
  B2», «haz una tabla de amortización»); el modelo lee la hoja y contesta, y si propone una fórmula o una tabla, un botón la
  pone en la celda o la pega. Va en un hilo aparte: la ventana no espera.
- **El agente lee las hojas**: si la misión habla de hojas, tablas, celdas o de un libro abierto, recibe el libro (hojas, celdas
  y fórmulas) y las órdenes `hoja` para trabajar con él.
- **Contactos y Calendario a una hoja**: `hoja contactos`, `hoja agenda [este mes]`, Archivo > «Contactos a una hoja» /
  «Calendario a una hoja» y el botón «A hoja» de Contactos.
- **Enviar por correo**: Archivo > «Enviar por correo…» o `hoja enviar [email]` abre un correo nuevo con el libro en XLSX
  adjunto. **Correo ya envía adjuntos** (multipart/mixed, hasta 20 MB; solo de /usuario y /tmp y nunca configuración ni claves);
  el adjunto se ve en la redacción y se puede quitar.
- Manifiesto del LCM `lcm/manifiestos/hoja.json` (abrir la hoja, contactos y agenda a una hoja, enviar, gráficos). Ver
  `docs/PARCHE_360_HOJA_GRAFICOS.md`.

<!-- SOMA_359_HOJA_VENTANA -->
### Hoja de cálculo: la ventana (359)
- Aplicación nueva **Hoja de cálculo** (icono verde en el escritorio, `hoja ventana [archivo]`, o doble clic en un .xlsx, .ods
  o .csv en Archivos). Cuadrícula con el formato de cada celda (negrita, cursiva, subrayado, tachado, colores, rellenos,
  bordes, alineación, ajustar texto, formatos de número), barra de fórmulas, pestañas de hojas y suma, promedio y recuento de
  lo seleccionado.
- Al escribir una fórmula, un clic o un arrastre en la hoja (o las flechas) pone la referencia, también de otra hoja; se
  proponen las funciones que empiezan por lo escrito. Autosuma (Σ), Ctrl+Intro escribe en toda la selección.
- Seleccionar con ratón y teclado (Mayús, Ctrl+flechas, filas y columnas enteras), rellenar arrastrando la esquina
  (series 1, 2, 3, meses, días), ancho de columnas y alto de filas arrastrando (doble clic: ancho automático), inmovilizar
  paneles, ordenar, filtro con lista de valores, buscar y reemplazar, ir a una celda, insertar y borrar filas y columnas,
  menú del botón derecho, zoom (Ctrl+rueda).
- **Deshacer y rehacer** (Ctrl+Z, Ctrl+Mayús+Z) de todo, también de ordenar, filtrar, borrar hojas o pegar.
- Copiar y pegar dentro de la hoja con fórmulas y formato; **pegar tablas** que llegan de la web, del correo o de otras apps
  (tabuladores, tablas con `|`, `;` o columnas alineadas con espacios). «Pegar solo valores».
- Abrir, guardar y exportar a XLSX, ODS y CSV desde el menú Archivo; varios libros abiertos a la vez.
- Arreglado: en Calendario, Contactos, Discos, Noticias, Agentes, Monitor, Grabadora, Cámara y Captura, Esc sacaba del
  escritorio al modo texto en vez de cerrar la ventana.
- Arreglado: en el terminal, `$A$1` o `D$5` dentro de una orden ya no se tratan como variables (se borraban de las fórmulas).
  La orden `hoja` usa el turno de la pantalla para no chocar con la ventana. Ver `docs/PARCHE_359_HOJA_VENTANA.md`.

<!-- SOMA_358_HOJA -->
### Hoja de cálculo: motor de fórmulas y formatos XLSX, ODS y CSV (358)
- Motor nuevo de hoja de cálculo: hasta 32 hojas por libro, 1.048.576 filas × 16.384 columnas, unas 130 funciones (SUMA, SI,
  BUSCARV, BUSCARX, CONTAR.SI.CONJUNTO, fechas, texto, finanzas…) en castellano con `;` y coma decimal; en inglés al guardar.
  Formatos de número (moneda, porcentaje, fechas, códigos propios), recálculo sin recursión con detección de referencias circulares.
- **Abre y guarda XLSX** (Excel), **ODS** (LibreOffice) y **CSV**, con estilos, anchos, inmovilizar y autofiltro. Probado en los
  dos sentidos con LibreOffice y openpyxl. Los archivos que llegan de fuera se leen en el servicio aislado mimesvc (ring 3);
  el núcleo vuelve a validar lo que devuelve. Del CSV nunca se importan fórmulas, y al exportarlo se neutralizan las que empiezan
  por `=`, `+` o `@`.
- Orden `hoja`: `nueva`, `abrir`, `ver A1:F20`, `pon B5 =SUMA(B1:B4)`, `calcula`, `guardar archivo.xlsx|.ods|.csv` (en /usuario o /tmp), `ordenar`,
  `filtrar`, `buscar`, `reemplazar`, `inmovilizar`, `funciones`. El `;` dentro de paréntesis ya no parte la orden en dos.
  La ventana de la hoja llega en el 359. Ver `docs/PARCHE_358_HOJA.md`.

<!-- SOMA_357_CONTACTOS -->
### Contactos: libreta con fotos, voz y sincronización por vCard (357)
- Aplicación nueva **Contactos** y orden `contactos`: ficha completa (nombre, apellidos, apodo, 3 emails y 3 teléfonos con su tipo,
  dirección, nacimiento, grupos, empresa, cargo, web, nota, favorito), hasta 6 **fotos** por contacto y una **muestra de voz**.
- Alta en una frase («Ana López, móvil 600 11 22 33, email ana@x.es, nació el 3 de mayo de 1990, grupo familia»); si ya existía, se
  completa su ficha en vez de duplicarla.
- Importar y exportar `.vcf` (Google Contactos, iCloud, Outlook, el móvil) en los dos sentidos, sin duplicados y sin perder lo
  cambiado en SOMA. El `.vcf` que llega de fuera se lee en el servicio aislado mimesvc (ring 3); las fotos, en imgdec.
- Los cumpleaños aparecen solos en el **Calendario** (con su aviso) y el agente recibe la ficha de quien se habla.
- Correo: «Escribir correo» desde la ficha. Ver `docs/PARCHE_357_CONTACTOS.md`.

<!-- SOMA_356_STRATA_UNO -->
### Solo tu perfil de Strata en la lista (356)
- La lista de modelos ofrece solo el perfil de Strata que usas (`iq3s-latin-vision-120k.json`), no todos los de pruebas de
  `~/strata-custom`; otro u otros con `STRATA_PERFIL` (`*` = todos). El menú de `./ejecutar.py` ya no muestra `bge-m3` como LLM.

<!-- SOMA_355_STRATA -->
### Strata en el servidor y consultas con imágenes (355)
- Los perfiles de Strata del servidor (`~/strata-custom/*.json`) salen en la lista de modelos, en Ajustes > Inteligencia
  artificial > Lanzador, en `llm-config lanzador modelos` y en el menú de `./ejecutar.py`. Se lanzan con
  `strata serve --profile … --host 0.0.0.0 --port 8087 --parallel 1`, en el puerto de siempre, así que SOMA los usa igual (también
  sin `/health` y con el nombre de modelo de Strata). Cambiar de modelo para Strata con su `strata-vision`; no se lanza si ya hay
  otro Strata en marcha.
- Los `.gguf` con un `mmproj*.gguf` en su carpeta se lanzan con `--mmproj` y ven imágenes.
- Orden nueva `mirar <ruta|pantalla> [pregunta]`: manda una imagen al modelo (si tiene visión). El agente la usa, también con las
  imágenes adjuntas en el chat en modo Agente. Pruebas nuevas `test_strata_355` y `prueba_strata_qemu_355` (QEMU).

<!-- SOMA_354_CLIC_MODAL -->
### Los clics llegan a los diálogos fijos (354)
- Arreglado: en avisos de cookies como «Antes de ir a Google» ningún botón ni enlace respondía. El clic se lo quedaba lo que había
  debajo, porque la búsqueda del elemento bajo el ratón miraba los `position: fixed` después de los `absolute` y sin su
  `z-index`. Ahora sigue el mismo orden que el dibujo. Prueba nueva `test_web_clic_354`.

<!-- SOMA_353_CACHE_HTTP -->
### Caché HTTP del navegador y ventana fantasma (353)
- El CSS, los scripts, las fuentes y las imágenes que el servidor declara frescos (`Cache-Control: max-age`) se guardan en memoria
  del proceso del navegador y se reutilizan al volver atrás o al abrir otra página del mismo sitio, sin volver a bajarlos. Nada
  con `no-store`/`no-cache`, cookies o `Vary`; el HTML de la página siempre se pide de nuevo; nada va al disco. 12 MiB (48 MiB con
  memoria de sobra). Prueba nueva `test_web_cache_353`.
- Arreglada la «ventana fantasma»: al abrir el navegador con `navegador <dirección>` salía una copia recortada arriba a la izquierda
  que además cortaba el borde izquierdo de la ventana de verdad. El repintado rápido del navegador usaba una geometría sin poner
  al día.

<!-- SOMA_352_MENOS_MAQUETAR -->
### Menos maquetaciones, hojas de estilo en paralelo y JavaScript más rápido (352)
- Un cambio del DOM desde JavaScript que no cambia nada (el mismo valor otra vez) o que toca un nodo fuera del documento
  (`new Image().src`, plantillas con `innerHTML`) ya no recalcula estilos ni maqueta: en 20minutos, de ~63 a ~38 maquetaciones
  por minuto. El atributo `style` queda siempre como en Chrome (`color: blue; top: 1px;`).
- Las hojas de estilo enlazadas se bajan en paralelo (hasta 4) y se aplican en el orden del documento: una página con 8 hojas a
  300 ms pasa de 2,9 s a 0,8 s.
- El analizador de JavaScript ya no formatea los errores de sus intentos de función flecha (recorría hacia atrás todo el archivo
  minificado en cada paréntesis) y busca operadores y palabras reservadas por su inicial: el SDK de consentimiento de 20minutos
  (513 KB) se analiza en ~45 ms en vez de 185 ms. Prueba nueva `test_web_maquetar_352`.
- Seguridad: los procesos aislados que lanzan `sandbox.c` (incluido netsvc) y el reproductor de vídeo podían recibir hasta 8
  sockets en vez de 4. La estructura con sus opciones no se ponía a cero y el límite del parche 345 quedaba con basura de la pila.

<!-- SOMA_351_ESTILOS_RAPIDOS -->
### Estilos 2-3 veces más rápidos (351)
- El cálculo de estilos de una página descarta antes las reglas que no pueden coincidir: tabla de 1024 cubos con el hash completo
  de cada clase o id, y un filtro de antepasados como el de WebKit. En 20minutos (QEMU) cada maquetación pasa de ~200 ms de
  estilos a ~75 ms; el resultado es idéntico (volcado de cajas de 20minutos y PyPI igual byte a byte). Prueba nueva
  `test_web_estilos_351` con 300 documentos al azar.

<!-- SOMA_350_NAVEGADOR_VIDEO -->
### Vídeo desde el navegador (350)
- Un clic en un `<video>` abre su MP4 en el reproductor nativo de SOMA (H.264 + AAC), el de `youtube mp4`. Si el vídeo es HLS,
  WebM u otro formato que SOMA no reproduce, la barra de estado lo dice.
- `navegador data:…` y `navegador about:…` abren esas direcciones (antes las buscaba como archivos del disco).

<!-- SOMA_349_NAVEGADOR_MEDIDAS -->
### Fechas como Chrome y anchos mínimos (349)
- `toLocaleDateString`, `toLocaleTimeString`, `toLocaleString` e `Intl.DateTimeFormat` respetan las opciones: «26 de noviembre»,
  «22:15», «jue, 26 nov» (antes, siempre la fecha entera y los segundos). Hay 26 casos comparados con Chrome.
- Una imagen con `max-width: 100%` no fija el ancho mínimo de su columna aunque tenga `width` fijo (PyPI).
- Un trozo `nowrap` (el icono de enlace externo de PyPI) ya no vuelve inquebrantable todo el párrafo.
- `<video poster>` muestra su portada (antes, un rectángulo negro).

<!-- SOMA_348_FUENTES_WEB -->
### Fuentes web en el navegador (348)
- `@font-face` con TrueType, WOFF y WOFF2: los titulares, menús y textos salen con la fuente de la página, y los iconos de las
  fuentes de iconos (Font Awesome, Weather Icons…) ya se ven. La fuente se descarga aparte y la página se vuelve a maquetar al
  llegar (como `font-display: swap`).
- Decodificador Brotli de Google (licencia MIT) en el navegador de ring 3: WOFF2 y `Content-Encoding: br` sin pasarela.
- Las fuentes reconstruidas son idénticas glifo a glifo a las de fontTools. Las fuentes de la red se tratan como datos hostiles:
  6000 archivos mutados bajo ASan y UBSan sin fallos.
- Las hojas de estilo diferidas (`rel="preload" as="style" onload=…`, `media="print" onload=…`) se aplican, como acaba pasando en
  Chrome; antes no llegaban nunca (iconos de El Bierzo Digital).
- `FontFace` en JavaScript.

<!-- SOMA_347_NAVEGADOR_CHROME -->
### El navegador, más cerca de Chrome en webs reales (347)
- Fuentes con serifa: Liberation Serif (anchos de Times New Roman). `font-family` salta las fuentes web que no hay, y los pesos
  mayores que 500 son negrita. Los titulares de 20minutos cortan en las mismas palabras que en Chrome.
- Rejilla CSS con líneas con nombre y `repeat(auto-fill, minmax(60px, 1fr))` junto a pistas fijas: el artículo de 20minutos mide
  lo mismo que en Chrome (antes, 80 px más ancho).
- Los scripts `defer` y los módulos se ejecutan al terminar de analizar el documento, con `readyState` en `"interactive"`.
- `Intl` completo (fechas, números, plurales, tiempos relativos, listas…), `setHTML` y `Sanitizer`, y errores con su pila.
- Iconos: SVG sin tamaño propio en el fondo, fondos en elementos en línea, `var()` en `<svg>`, y los bordes redondeados ya no
  tapan el fondo. La pasarela deja pasar el SVG original.
- El texto suelto de un contenedor flex o grid se alinea bien, y `ul { display: flex }` quita las viñetas.
- `box-sizing: inherit` (Bootstrap, WordPress) y `unset` como en el estándar; en flex, la base se acota por `min`/`max-width`.
- `querySelectorAll` funciona en la orden `js`.

<!-- SOMA_346_NAVEGADOR_RENDER -->
### El navegador, comparado con Chrome en webs reales (346)
- `rem` usa el tamaño de letra de `<html>` (antes, 16 px fijos): 20minutos salía un 60 % más grande y con otra maquetación.
- Las clases de Babel ya no se quedan sin prototipo («Cannot call a class as a function» rompía el JavaScript de 20minutos).
- Las imágenes disparan `load` y `error` (antes nunca), también las de `new Image()`. `complete` y `naturalWidth` dicen la verdad.
- `srcset` con URLs `data:` ya no se corta en la coma. `window` y `document` heredan de `Window` y `HTMLDocument`.
- Los flotantes se suman en el ancho intrínseco: los menús de `<li>` flotantes ya no caen en vertical (El Bierzo Digital).
- Los degradados con transparencia se pintan como en Chrome (antes `transparent` se volvía opaco y quedaba un velo sobre las fotos).

<!-- SOMA_345_NAVEGADOR_REAL -->
### El navegador, probado en webs reales (345)
- Las imágenes de las webs que sirven desde varios servidores (El País) ya no fallan con «no se pudo conectar»: el navegador tiene
  8 sockets (antes 4, los mismos que cualquier servicio) y las conexiones guardadas ceden el sitio. El núcleo admite 24 conexiones.
- La pasarela de QEMU ya no se da por caída con un fallo suelto. Las imágenes se reintentan dos veces, con espera.
- `<noscript>` ya no se dibuja (el reto anti-bots de PyPI tapaba la página con HTML en crudo), y los iconos de las fuentes de iconos
  ya no salen como «?».
- MutationObserver admite 4096 observadores (antes 64; Stimulus en PyPI pasaba de 500) y cada cambio del DOM mira solo el nodo y
  sus antepasados.
- JavaScript moderno que faltaba: `Object.getOwnPropertyDescriptors` (yarnpkg.com se rompía entera sin él), `groupBy`, los métodos
  nuevos de `Set`, `toSpliced`, `Array.fromAsync`, `AbortSignal.any`… Y los símbolos en `Reflect.ownKeys`,
  `getOwnPropertySymbols`, `Object.assign` y `{...o}`.

<!-- SOMA_344_RED_SCRIPTS_JS -->
### Red más ágil, scripts en paralelo y cadenas de JavaScript más baratas (344)
- La red del núcleo recoge los paquetes antes cuando hay tráfico (1 ms en vez de 10 ms), tiene más búferes de recepción
  (virtio 64, Wi-Fi Intel 128) y una ventana TCP de 64 KiB. Un archivo de 4 MB con 20 ms de retardo: de 4,1 s a 2,8 s.
- Los scripts de una página se descargan mientras se ejecuta el anterior, sin cambiar el orden de ejecución. Más dominios de
  publicidad bloqueados (no los gestores de consentimiento).
- JavaScript ya no calcula el hash de cada cadena nueva ni la pone a cero: una lista de 6000 elementos hecha con `+=` pasa de
  3,5 s a 1,3 s. (La lista anterior decía que faltaba un recolector de basura: existe desde el parche 189.)

<!-- SOMA_343_DESCARGAS -->
### El navegador descarga en paralelo y reutiliza las conexiones (343)
- Las imágenes se descargan de cuatro en cuatro (corrutinas en el proceso del navegador), en vez de una detrás de otra.
- Las conexiones con cada servidor se guardan abiertas y se reutilizan: en la red real, un TLS por servidor y no uno por
  recurso. La pasarela de QEMU también mantiene abierta la conexión con SOMA.
- El núcleo admite 16 conexiones TCP (antes 8).
- Portada de prueba con 120 fotos y 50 ms de latencia: de 14,4 s a 5,4 s, con 4 conexiones en vez de 121.

<!-- SOMA_342_NAVEGADOR_AGIL -->
### El navegador carga las páginas con fotos mucho más rápido (342)
- Las fotos se decodifican al tamaño al que se ven (también con el ancho puesto por CSS y el alto automático), con una IDCT
  reducida que de verdad ahorra trabajo.
- Mientras llegan imágenes la página se repinta como mucho cuatro veces por segundo, no una vez por imagen.
- La pasarela de QEMU reutiliza las conexiones con cada servidor (antes, un TLS completo por cada foto) y precarga más recursos.
- Una portada de prueba con 120 fotos: de 18,5 s a 3,4 s en QEMU. Con 50 ms de latencia, cada recurso por la pasarela pasa
  de 149 a 77 ms.

<!-- SOMA_341_NAVEGADOR_MEMORIA -->
### El navegador ya no se queda sin memoria con las páginas llenas de fotos (341)
- Desde que el navegador va en ring 3 tenía 192 MiB fijos y se creía en un equipo pequeño: 24 MiB para imágenes, y en las
  portadas de los periódicos «sin memoria para más imágenes» aunque QEMU tuviera 4 GiB. Ahora el núcleo le da la mitad de la
  memoria libre al abrirlo (entre 192 y 768 MiB; solo ocupa lo que usa).
- Las fotos con el ancho puesto por CSS se guardaban a su tamaño original (990×556: 2,2 MB aunque se vieran a 240 px). Ya
  maquetadas se reducen a lo que se ve.
- Una imagen que no cabe y está lejos de la vista ya no se da por perdida: se carga al acercarse.
- En una portada de prueba con 120 fotos: antes 15 bien y 105 fallaban; ahora las 120, con 52 MiB (también con 512 MB de RAM).

<!-- SOMA_340_RED_HOSTIL -->
### Lo que llega de la red local y de USB, probado con datos hostiles (340)
- La pila TCP/IP, las respuestas DNS, las ofertas DHCP, la cámara USB, la red por USB y el disco del sistema se prueban con
  cientos de miles de mensajes hostiles en cada `make test` (y en la CI). Antes, el fuzzer de red solo corría a mano, y DNS y la
  cámara no tenían ninguna prueba así.
- Arreglado: un tamaño falso de una cámara USB desbordaba un entero con signo al elegir el formato.
- Arreglado: un servidor DHCP falso podía mandar una máscara como `128.0.0.0` y abrir el panel web (`httpd on`) a media Internet.
  Las máscaras no contiguas o más anchas que /8 pasan a /24.
- En un equipo real, el panel web ya no sirve la pizarra de los agentes (lleva la última respuesta del agente). En la máquina
  virtual, igual que antes.

<!-- SOMA_339_GITHUB -->
### Listo para publicar: README, exportadores y CI (339)
- README al día: la red sin clientes en el núcleo (tabla de servicios de ring 3), la IA local, Noticias, Discos, Agentes, Fecha
  y hora y el panel Salida del Studio.
- `exportar_txt.py` ya no exporta ningún `.conf` (antes solo se saltaba una lista de nombres conocidos) ni archivos `.env`;
  temas nuevos en los dos exportadores (noticias, agentes, servicios de ring 3, y los que faltaban).
- La CI compila también dentro del contenedor del `Dockerfile` (Debian), el mismo con el que compila `ejecutar.py`: el fallo de
  enlace del 329 en Debian no se habría visto en la CI, que usa Ubuntu.
- `.gitignore`: ningún `.conf` se sube.

<!-- SOMA_338_AGENTES -->
### La aplicación Agentes, ahora un panel vivo (338)
- Muestra la misión en curso con los especialistas por los que pasa y un botón para detenerla; los ocho especialistas con lo
  que hacen, si trabajan ahora y cuántas veces lo han hecho (con «Probar»); las misiones recientes con su resultado y duración;
  y la actividad de los agentes. Orden `agentes` con lo mismo en texto.

<!-- SOMA_337_NOTICIAS -->
### Aplicación de Noticias (337)
- Nueva aplicación Noticias (icono NOTICIAS, orden `noticias`): categorías a elegir, noticias locales por ciudad o región,
  canales RSS propios, titulares con medio y hora, y un clic para leer la noticia en el Navegador.
- Resumen con IA de cada categoría, con cita [n] de cada dato y la lista de fuentes; «Guardar en memoria» lo lleva al cartucho
  de memoria Noticias (se crea solo).
- Los canales se descargan y se leen en ring 3 (netsvc y leesvc): el XML de Internet no se analiza en el núcleo.

<!-- SOMA_336_INVESTIGA_TEMAS -->
### El investigador adapta fuentes e informe al tema (336)
- Detecta si la pregunta es de deportes, salud, ciencia, tecnología o actualidad, y si hace falta lo de hoy o de esta semana.
- Lee primero las mejores fuentes para ese tema (organismos sanitarios en salud, prensa deportiva y sitios oficiales en
  deportes, NASA/Nature/CSIC en ciencia, documentación oficial en tecnología, agencias en actualidad) y descarta foros,
  tiendas y webs de remedios. Para ciencia, salud y tecnología busca también en la Wikipedia en inglés.
- El informe sigue reglas del tema: fechas y marcadores en deportes, prudencia y fuentes oficiales en salud, consenso frente a
  hipótesis en ciencia. Arreglado: con un modelo que razona no proponía búsquedas.

<!-- SOMA_335_YT_BUSQUEDAS -->
### YouTube: el buscador con IA propone búsquedas de verdad (335)
- Con un modelo que razona, el buscador acababa buscando la frase entera: el límite de 200 fichas se gastaba pensando. Ahora
  tiene 1200, se queda solo con la respuesta (sin `<think>` ni el razonamiento) y descarta frases largas.
- Si el modelo no propone nada (o no hay modelo), se busca lo esencial de la petición: «quiero ver vídeos de cómo hacer pan
  sin amasar, por favor» → «cómo hacer pan sin amasar».

<!-- SOMA_334_ORBE_MD -->
### El orbe dibuja tablas, LaTeX y código como el chat (334)
- La respuesta del orbe usa el maquetador del chat: tablas de verdad, fórmulas LaTeX con el motor de SOMA (fracciones,
  raíces, matrices, entornos) y bloques de código con fondo y resaltado. Se mantiene el revelado de arriba abajo, el
  seguimiento automático y el razonamiento detrás, apagado.
- Nueva orden `orbe <archivo.md>` para ver un texto con formato en el orbe.

<!-- SOMA_333_SALIDA -->
### El programador ya no abre el Terminal al ejecutar (333)
- Python, C y JavaScript se ejecutan con su salida en el panel «Salida» del propio programador: se le puede escribir al
  programa (`input()`), Esc lo para y «Otra vez» lo relanza. Si no imprime nada (un juego con su ventana), el panel se
  cierra solo al terminar. Las páginas HTML se abren directamente en el navegador.

<!-- SOMA_332_HORA -->
### Zona horaria: el reloj ya no va una hora atrasado (332)
- El reloj del escritorio enseñaba la hora UTC del equipo: en España, una hora menos en invierno. Ahora todo (reloj, `date`, el
  agente, la agenda, el programador, Python, las fechas de los archivos del pendrive) usa la zona elegida con su horario de verano.
- Nueva página Ajustes > Fecha y hora y orden `hora` (`hora zona <ciudad o UTC+2>`, `hora zonas`, `hora reloj utc|local`).
  55 zonas con las reglas de verano vigentes. Para equipos que también arrancan Windows: `hora reloj local`.
- Arreglado: `date` sumaba 2 horas todo el año y el agente podía ver el día 32 al pasar la medianoche.

<!-- SOMA_331_DISCOS -->
### Discos: particiones, formato e imágenes (331)
- Nueva aplicación «Discos»: ve todos los discos y sus particiones, crea tablas GPT o MBR, crea, borra y formatea particiones
  (exFAT o FAT32) y graba imágenes `.img`/`.iso` con verificación. También como orden `discos`.
- Los discos siguen protegidos: para escribir hay que desbloquearlos tecleando su nombre; el del sistema no se desbloquea.
- Las tablas de particiones se leen sin fiarse del disco (CRC, límites, cadenas EBR acotadas).

<!-- SOMA_330_RESPUESTA_PRIMERO -->
### La respuesta de verdad antes que la muletilla (330)
- El aviso hablado («se lo paso al modelo de IA…») espera 2,5 s: si la respuesta llega antes, no se dice. La misma frase no se
  repite si se dijo hace menos de 2 minutos. En el orbe y en la conversación sale siempre.
- Cuando llega la respuesta, lo que se esté leyendo se corta al momento, también el sonido que quedaba en la tarjeta. Antes, si la
  parada llegaba mientras se preparaba la lectura, el aviso sonaba entero.

<!-- SOMA_329_IA_LOCAL -->
### Motor de IA local: embeddings y LLM pequeños sin servidor (329)
- Nuevo motor de IA en ring 3 (llama.cpp con AVX2 y varios hilos): carga modelos GGUF de `/modelos` y los mantiene en memoria
  mientras se usan; se para solo tras 10 minutos sin uso.
- La memoria calcula sus vectores con él (`memoria config emb_motor local|servidor|auto`; en `auto` lo usa si está el modelo).
- Nuevo proveedor de LLM «En SOMA» (Ajustes > Inteligencia artificial) para modelos pequeños como LFM2.5-350M.
- Orden `ia` (estado, modelos, instalar, chat, embed, parar). Los modelos se copian de la carpeta MODELOS del pendrive.
- El núcleo sigue sin coma flotante: toda la aritmética del modelo está en ring 3.
- Enlaza también con la libstdc++ de Debian (la del `Dockerfile`) y con glibc anterior a la 2.38: faltaban `mbsrtowcs` y
  `__isoc99_sscanf` en la libc del motor.

<!-- SOMA_328_COMPILA_RAPIDO -->
### Compilar es mucho más rápido (328)
- `make` usa todos los procesadores, cada objeto depende solo de las cabeceras que incluye y los programas de ring 3 se compilan
  en paralelo y solo lo que cambió. `ejecutar.py` ya no borra `build/` en cada ciclo. Sin cambios: unos 0,2 s; tocando un archivo
  `.c`, segundos.
- Arreglado: el navegador aislado no se recompilaba al cambiar una cabecera.

<!-- SOMA_327_RED_FUERA -->
### Ningún cliente de red en el núcleo (327)
- El servidor local del LLM sin clave (salud, agente y chat), los embeddings de la memoria y las órdenes `search` y `curl` van
  por `netsvc` (ring 3, un proceso por petición, hasta 10 minutos de espera y cancelables). El servicio de YouTube de casa va
  por el túnel de ring 3 del 326.
- Prueba nueva en QEMU con un LLM local, un servidor de embeddings y un servicio de YouTube simulados.

<!-- SOMA_326_TUNEL_TLS -->
### El correo y YouTube, sin TLS en el núcleo (326)
- Cada conexión del correo (IMAP y SMTP, también con STARTTLS) y de YouTube nativo va por un túnel de ring 3 (`tlstun`, un
  proceso por conexión) que hace el TCP, el TLS 1.3 y los certificados; el núcleo solo ve el texto en claro.
- Pueden correr 16 procesos de usuario a la vez (antes 8).

<!-- SOMA_325_LLM_AISLADO -->
### El cliente del LLM, fuera del núcleo (325)
- Las peticiones a proveedores en la nube o a servidores con clave van por `netsvc` (ring 3, un proceso por petición); la clave
  viaja en sus cabeceras y el búfer se borra al terminar. El servidor local sin clave sigue por el camino de siempre.
- Prueba nueva en QEMU con un servidor de LLM falso por HTTPS.

<!-- SOMA_324_PRUEBA_CC -->
### La prueba de `cc` en QEMU vuelve a pasar (324)
- `tests/prueba_cc_265.py` daba 7/16 por un fallo del arnés (la consola expandía `$d` y una orden pasaba de 1 KiB), no del
  compilador. Ahora manda los programas en hexadecimal y por trozos: 16/16.

<!-- SOMA_323_BSS -->
### 2 MiB menos de imagen (323)
- La demo del programador, el maquetador LaTeX, la comprobación del programador, el editor de código y una autoprueba reservan
  sus búferes grandes al usarse, no en el arranque. La imagen baja del 60,7 % al 56,3 % de su presupuesto.

<!-- SOMA_322_TEX_HOSTIL -->
### LaTeX: lo mismo que en el chat, y un desbordamiento de enteros (322)
- El motor LaTeX (visor de documentos, maquetador y fórmulas del chat) tenía el mismo fallo que el maquetador de Markdown: con el
  pool lleno, textos que apuntaban más allá de lo escrito. Y un delimitador que crece (`\left(` alrededor de algo enorme)
  desbordaba un entero. Fuzzer nuevo en `make test`.

<!-- SOMA_321_CHAT_MD_HOSTIL -->
### Chat: el maquetador de Markdown ya no lee fuera de su memoria (321)
- Con un mensaje enorme (por ejemplo, un bloque de código de cientos de KB en una respuesta del modelo) el pool de 768 KiB se
  llenaba y varias palabras, enlaces, imágenes y bloques de código quedaban apuntando más allá de lo escrito: medirlos y dibujarlos
  leía fuera del pool. Y al partir una palabra demasiado ancha se miraba un byte de más. Lo encontró un fuzzer nuevo que genera
  Markdown con estructura (ahora en `make test`).

<!-- SOMA_320_ENTRADAS_HOSTILES -->
### Pruebas con datos hostiles de la wifi y del LLM (320)
- Dos pruebas nuevas en `make test` para lo que llega por el aire (balizas, escaneo y el saludo WPA, también con el MIC bien
  calculado, como haría un punto de acceso falso que sabe la contraseña) y para las respuestas del servidor del LLM. No
  encontraron fallos: quedan para que no aparezcan.

<!-- SOMA_319_CORREO_PROTO -->
### Correo: arreglado un desbordamiento al leer lo que manda el servidor IMAP (319)
- Un literal `{4294967295}` hacía que el núcleo diera por bueno un cuerpo de 4 GB dentro de una respuesta de 44 bytes y leyera
  memoria que no era suya. Lo encontró un fuzzer nuevo de los lectores IMAP y SMTP, que ahora corre en `make test`; de paso se
  acotan todas sus lecturas a la longitud recibida.

<!-- SOMA_318_NAVEGADOR_CERRADO -->
### El navegador ya no se pasa al núcleo si el proceso aislado no arranca (318)
- Antes, sin memoria o sin procesos libres, la sesión seguía en silencio con el motor web (y su JavaScript) dentro del núcleo.
  Ahora la página no se abre, la barra de estado lo explica y se reintenta en la siguiente navegación.

<!-- SOMA_317_DESCARGAS_AISLADAS -->
### Las demás descargas, fuera del núcleo; cancelar un proceso al momento (317)
- Las imágenes de las respuestas del chat, el visor de documentos y la orden `tls` descargan con `netsvc` (ring 3, un proceso
  por descarga). En el núcleo solo queda el cliente del LLM.
- Las descargas aisladas se pueden cancelar (el visor al cerrarse), y un proceso que se para muere en ~10 ms en lugar de >2 s.
- Las autopruebas de QEMU esperan a que termine el arranque: ya no dan fugas falsas.

<!-- SOMA_316_RED_AISLADA -->
### Lo que el agente descarga de Internet, fuera del núcleo; y `descargar https://` en hardware real (316)
- `netsvc`, el cliente HTTP aislado de ring 3 (parche 142), lleva ahora su propio TLS 1.3 con verificación de certificados,
  como el navegador aislado. Las descargas de `investiga` y `search` van por él: el apretón TLS, los certificados (X.509) y
  las respuestas HTTP (chunked, gzip, redirecciones) de cualquier web ya no se analizan en ring 0, y no se mandan las cookies
  del navegador.
- Cada descarga va en un proceso nuevo que termina con ella: una respuesta hostil no puede quedarse para espiar las siguientes.
- `descargar https://...` funciona en hardware real (antes `netsvc` solo sabía HTTPS a través de la pasarela de QEMU).
- Prueba nueva en QEMU con una autoridad y un servidor HTTPS de prueba: lo mismo que el núcleo, y rechaza lo que no es de fiar.

<!-- SOMA_315_YOUTUBE_AISLADO -->
### YouTube nativo: sus respuestas se leen fuera del núcleo (315)
- La búsqueda y la ficha de los vídeos (el JSON que devuelve youtube.com) ya no se analizan en ring 0: lo hace `leesvc`, el
  lector aislado del parche 312, con el mismo código. El núcleo sanea lo que devuelve; la dirección del vídeo, que va a la
  petición HTTP, solo puede llevar ASCII visible y tiene que ser de YouTube.
- Arreglado de paso: una respuesta cortada dejaba el canal, el estado o el autor sin terminador.

<!-- SOMA_314_PROGZ -->
### Imagen más ligera: los programas grandes van comprimidos (314)
- El navegador, el reproductor, `voz`, `js`, `cc` y `python` van en la imagen comprimidos con zlib (de 8,2 MB a 4,0 MB) y se
  descomprimen al lanzarlos, en el servicio aislado `zdec`, con comprobación de tamaño y huella. La imagen baja del 68,8 % al
  60,3 % de su presupuesto.
- Si un programa incrustado está dañado no se ejecuta y la consola lo dice.

<!-- SOMA_313_LECTOR_WEB -->
### El lector de páginas web ya no pierde párrafos (313)
- `wl_texto` (`investiga` y `search`) compactaba las líneas útiles en el mismo búfer y, con dos seguidas, machacaba la segunda: de
  un artículo normal el modelo recibía el título, cientos de líneas vacías y el último párrafo. Ahora se hace en dos pasadas y
  llega el texto entero.

<!-- SOMA_312_WEB_AISLADA -->
### Lo que el agente lee de Internet, fuera del núcleo (312)
- El texto de las páginas web que lee `investiga` y los resultados de Wikipedia y DuckDuckGo de `search` ya no se analizan en
  ring 0. Lo hace `leesvc`, un servicio aislado de ring 3 que solo puede llamar a `exit`, con el mismo código. El núcleo sanea
  lo que devuelve.
- Si una página tumba al lector, cuenta como no leída y el agente sigue. Pruebas en QEMU: páginas reales y 300 mutiladas dan lo
  mismo que en el núcleo.

<!-- SOMA_311_CORREO_AISLADO -->
### El correo se lee fuera del núcleo (311)
- Leer un correo (MIME, base64, quoted-printable, juegos de caracteres, RFC 2047, HTML), decodificar sus adjuntos y hacer la ficha
  de la lista ya no se hace en ring 0. Lo hace `mimesvc`, un servicio aislado de ring 3 que solo puede llamar a `exit`, con el mismo
  código de antes. El núcleo sanea todo lo que devuelve.
- Si un mensaje tumba al lector, la aplicación lo dice («correo ilegible») y el sistema sigue. No se vuelve a intentar en el núcleo.
- Pruebas en QEMU: mensajes reales y 300 mutilados dan lo mismo que en el núcleo, sin pérdidas de memoria. Cuesta 0,8 ms por correo.

<!-- SOMA_310_PRESUPUESTO -->
### El tamaño del núcleo, vigilado en la CI (310)
- `make size-check` (`tools/size_check.py`) dice cuánto ocupa la imagen frente a su límite de 46 MiB y qué es lo que más ocupa,
  incluidos los programas de ring 3 incrustados. Avisa desde el 85 %. La CI de GitHub falla desde el 90 %, antes de que el
  enlazador corte de golpe.
- Hoy: 68,8 % (31,7 de 46 MiB). Los pesos del LCM y los programas incrustados suman más de 12 MiB.

<!-- SOMA_309_CODIGO_MUERTO -->
### Fuera las funciones que nadie llama (309)
- 52 funciones (517 líneas en 38 archivos) que no llamaba nadie en todo el proyecto: ni el núcleo de ninguna de las dos
  arquitecturas, ni las pruebas, ni las herramientas. Por ejemplo, el antiguo puente de JavaScript del navegador, pruebas de red de los
  primeros parches y funciones del VFS sustituidas por las órdenes del terminal. La lista completa y el criterio están en
  `docs/PARCHE_309_CODIGO_MUERTO.md`.
- Se conserva `gui_stream_*` (texto a trozos en el orbe): tiene pruebas y falta conectarla.

<!-- SOMA_308_EFICIENCIA -->
### Eficiencia: copias de memoria rápidas en la Raspberry Pi (308)
- En aarch64, `memcpy`, `memmove`, `memset` y `memcmp` iban byte a byte. Ahora van de 8 en 8 bytes con solo accesos alineados
  (`-mstrict-align`), también cuando origen y destino tienen alineaciones distintas. En emulación, una fila de pantalla se copia
  14 veces más rápido y un `memset` grande 23 veces.
- Los 9 módulos de protocolos de la Pi 5 ya no se compilan en x86_64, donde el enlazador los tiraba enteros.

<!-- SOMA_307_SEGURIDAD -->
### Seguridad: el SO protege los mismos archivos que el anfitrión (307)
- El filtro que aplica el propio SO a los parches del agente comparaba la ruta entera (`core/thread.c` no casaba con
  `thread.c`) y tenía su propia lista de 23 archivos frente a los 76 del anfitrión. En la práctica solo protegía el anfitrión.
  Ahora usa la misma lista (`src/agent/agent_protegidos.h`) y compara el nombre de archivo, como `ejecutar.py`.
- Si un parche es de C o del espacio de trabajo se decide por su ruta, no por lo que diga el resto de la respuesta del modelo.
- `audit.py --strict` (`make ci`) falla si las dos listas dejan de coincidir.

<!-- SOMA_306_PILAS -->
### Pilas del núcleo: un desbordamiento siempre se ve (306)
- El núcleo se compila con `-fstack-clash-protection` (x86_64). Una función con un marco de pila mayor que la página de guarda
  (hay más de 50) ya no puede saltársela y escribir en silencio en la pila de otro hilo: el sistema se para con su traza.
- Si un hilo agota su pila, el pánico lo dice: `DESBORDAMIENTO DE PILA del hilo '<nombre>'`.
- Las pilas propias del navegador y de `wn_fetch` (sin página de guarda) llevan un canario. Si se desbordan, se avisa y se para,
  en vez de seguir con el montón corrupto.
- Ninguna función nueva del núcleo puede reservar más de 16 KiB de pila de golpe (error con `WERROR=1`, como en la CI). El motor
  web, que corre en sus pilas grandes, queda fuera del límite.
- `crash pila` (depuración) y un escenario nuevo en `fault-check`. Arreglo menor en `usermode.c` (nulo comprobado tarde).

<!-- SOMA_305_LIMPIEZA -->
### Limpieza: código y herramientas que ya no se usan (305)
- Fuera 25 archivos que nada usaba (unos 5,9 MB):
  - un vídeo de prueba olvidado en la raíz (`in.mkv`) y un volcado antiguo de la interfaz (`fuentes_ui.txt`);
  - los 19 exportadores anteriores a `exportar_txt.py` (`tools/estructura*.py`, `tools/exportar*.py`). Dos de ellos
    copiaban también los `.conf`, y con ellos tus claves;
  - el «JavaScript» de juguete `src/apps/js_runtime.c` (nadie lo llamaba desde que existe el motor `web_js`) y su nota;
  - una copia repetida de `lang.h`.
- `protected.txt`: las cuatro entradas de los `lcm_*.inc` llevaban el comentario detrás del nombre y no protegían nada. Los
  comentarios van ahora en su propia línea, y `ejecutar.py` y `audit.py` ignoran lo que vaya tras `#`.
- `.gitignore` sin líneas repetidas ni rotas, y con `*.mkv`, `fuentes_*.txt` y `estructura*.txt`.
- **Arreglo** (`src/fs/srcfs.c`): leer una fuente del sistema por su nombre corto (`lang.h`) podía dar otro archivo que
  terminara igual (`lang/lang.h`). Ahora gana siempre la ruta exacta.

<!-- SOMA_304_CI -->
### Los servidores falsos de las pruebas con el mismo Python (304)
- Las pruebas que crean un `llama-server` o un `yt-dlp` falsos los escribían con `#!/usr/bin/env python3`. En el Mac de GitHub
  ese `python3` no llegaba a servir (el falso se quedaba «cargando»). Ahora usan el mismo Python que corre la prueba, y la espera
  de la prueba del lanzador sube a 40 s.

<!-- SOMA_303_CI -->
### La prueba del lanzador en macOS (303)
- `test_lanzador_emb_278` esperaba al lanzador 10 s a ciegas, y en la CI de macOS no llegaba a conectar. Ahora espera hasta 40 s a que
  escuche de verdad y, si no lo consigue, enseña lo que dijo el lanzador en vez de colgarse.
- El lanzador admite `SOMA_LANZADOR_HOST` (por defecto `0.0.0.0`, como siempre). La prueba escucha solo en `127.0.0.1`.

<!-- SOMA_302_CI -->
### La CI: macOS y fault-check (302)
- macOS: el SDK de Xcode 26 marca `sprintf` como obsoleto y con `-Werror` es error. Las pruebas de host usan `snprintf` con el tamaño del buffer.
- fault-check: la CI instala Pillow (`python3-pil`), que necesita `tools/mkavi.py` para crear el vídeo de prueba.

<!-- SOMA_301_EXPORTAR -->
### exportar_txt.py al día (301)
- Temas nuevos: `ia`, `lcm`, `memoria`, `chat`, `correo`, `ayuda`, `orbe`, `investiga`, `youtube`, `paint`, `agenda`, `video` y `ci`.
  Se pueden juntar (`--tema correo --tema ia`) sin repetir archivos, y `--temas` dice cuánto ocupa cada uno.
- `--parche 295` o `--parche 290-300`: exporta los archivos que tocó ese parche (los que llevan su marca) con su nota de `docs/`.
- La cabecera dice el último parche aplicado y las reglas que ya conocemos (clang del Mac, gcc 14 de la CI, sin coma flotante...).
- Más protección: nunca exporta `correo.conf`, tu memoria exportada (`memoria-export/`, `*.smem`), modelos `.gguf` ni vídeos; y
  oculta también tokens `github_pat_`, `hf_`, `glpat-`, `AKIA…` y claves privadas pegadas en un texto.

<!-- SOMA_300_CI -->
### La CI con el gcc 14 de GitHub (300)
- GitHub compila con gcc 14, que convierte en error lo que antes era aviso: `websvc.c` llamaba a `sha256` sin declararla,
  `web_f64.c` tenía variables que gcc 14 (aarch64) cree sin inicializar, y libxaac (audio AAC, de terceros) mezcla tipos en punteros a función.
- El arranque de prueba admite `BOOT_MAX_S`: en tu equipo sigue siendo 6 s; la CI usa 30 s (QEMU sin KVM en máquinas compartidas).

<!-- SOMA_299_CI -->
### La CI de GitHub en verde (299)
- Compila con `-Werror` en x86_64 y en aarch64 (que no compilaba), y las pruebas de JavaScript compilan con clang (macOS).
- Una orden escrita en el terminal ya no se pierde en silencio si otro hilo tiene la consola: espera a que quede libre.
- Con una aplicación delante, Esc es de la aplicación aunque estén los consejos del arranque (la tarjeta de F1 se sigue cerrando con Esc).
- El servidor web se enciende solo también en QEMU sin aceleración (y sigue apagado en un equipo real).
- `fault_check.py` y `audit.py` al día con el sistema (rutas de escritura, botones del reproductor y avisos falsos).

### La CI vuelve a ejecutarse (298)
- `.github/workflows/ci.yml` era YAML inválido por un «: » sin comillas en un nombre: GitHub no lanzaba ninguna tarea.

<!-- SOMA_297_GITHUB -->
### Listo para publicar en GitHub, con el correo y la ayuda (297)
- Entradas del historial de los parches 285 a 297 y secciones del README para el chat, la investigación, el visor, Paint con IA,
  la ayuda rápida (F1) y el correo.
- `.gitignore`: no se suben `correo.conf` ni claves o certificados sueltos (`*.pem`, `*.key`, `*.p12`, `*.pfx`): el correo
  guarda ahí tu clave.
- El exportador para Claude (`tools/exporta_para_claude.py`) tiene los temas `correo` y `ayuda`. Sigue sin incluir nunca `.conf` ni claves.

### Arreglo: la prueba del correo compila con el clang nuevo de macOS (296)
- `correo_core.c`: la tabla para quitar tildes tenía tamaño fijo y no dejaba sitio al cero final; el clang de Xcode lo da como
  error (`-Wunterminated-string-initialization` con `-Werror`). Ahora el tamaño lo calcula el compilador.

### Correo: correo electrónico con IA, unido al orbe (295)
- Aplicación **Correo** nueva: IMAP y SMTP de verdad sobre el TLS 1.3 de SOMA (nunca sin cifrar), con Gmail, Yahoo, iCloud, GMX,
  Zoho y cualquier dominio. Carpetas, leer, responder, responder a todos, reenviar, archivar, papelera, estrella, adjuntos y atajos de teclado.
- IA dentro de la interfaz: búsqueda en lenguaje natural («facturas de la luz de octubre»), resumen del mensaje, correos y
  respuestas redactados desde una frase y mejoras del borrador (Corregir, Formal, Cercano, Breve, Inglés). Nunca envía nada sin que lo digas.
- Desde el orbe: «escribe un correo a María diciéndole que llego tarde», «envíalo», «¿tengo correos nuevos?», «busca el correo de Juan con las fotos». Orden `correo` en el terminal.
- Avisos: Outlook/Hotmail exige OAuth (SOMA no lo tiene); la clave se guarda solo en el equipo (`/etc/correo.conf`, sin cifrar).

### La bienvenida del orbe y la ayuda rápida, F1 (294)
- Al arrancar, el orbe saluda y una tarjeta enseña consejos cortos (tecla Windows: aplicaciones y reloj; mantén Alt: hablar;
  escribir y pulsar Intro…). No bloquea nada: el usuario experto puede trabajar desde el segundo cero.
- **F1** vuelve a mostrar la ayuda en cualquier momento.

### Las comprobaciones de los parches 286 a 292 en macOS (293)
- Sin símbolos débiles (el enlazador de macOS no los admite) y las pruebas que necesitan las cabeceras del núcleo solo se exigen en Linux x86_64.

### Dibujar en Paint con la IA (292)
- Botón **IA** en Paint y frases desde el orbe («dibújame un faro al atardecer»): el modelo dibuja paso a paso y el dibujo se retoca o se quita con Ctrl+Z.

### Botón derecho para cerrar una aplicación en órbita (291)
- Clic derecho sobre un icono en órbita la cierra al momento; si tiene cambios sin guardar, pide un segundo clic.

### SOMA habla mientras programa, y webs con JavaScript desde el orbe (290)
- Avisos de voz durante el programador y un resumen final para personas; «hazme una web» crea una página HTML con su JavaScript.

### PDF, LaTeX e imágenes dentro del navegador (289)
- Visor de documentos en la pestaña: PDF con el lector de SOMA, `.tex` compuesto con el motor LaTeX, e imágenes WebP locales.

### Investigación y búsquedas en internet de verdad (288)
- Orden `investiga`: varias búsquedas, lectura de hasta 5 páginas y un informe con fuentes citadas; la voz no lee las citas.

### El orbe ya no va a tirones mientras SOMA trabaja (287)
- La consola deja de escribir en la pantalla VGA con el escritorio activo y el hilo del agente cede la CPU al escribir mucho.

### YouTube con el modelo de verdad, pestaña IA nueva y vídeos desde el orbe (286)
- El modelo local sin clave también funciona en YouTube y el chat; conversación con el vídeo, minutos que se pulsan y atajos.

### La aplicación SOMA: un chat moderno con el agente (285)
- Chat al estilo de Open WebUI: historial agrupado, búsqueda, Markdown, adjuntos, editar y regenerar, y lectura en voz alta.

<!-- SOMA_284_GITHUB -->
### Listo para publicar en GitHub (284)
- Entradas del historial y sección del README para la memoria nueva (277–283); documentación de los parches 281 y 282 (en `docs/PARCHE_284_GITHUB.md`).
- `.gitignore`: no se suben `memoria-export/` ni los `.smem` (llevan tu memoria personal, que exporta `tools/exporta_memoria.py`).
- Las claves falsas de la prueba del exportador se arman al ejecutarla: escritas enteras, el detector de secretos de
  `subir_github.py` no dejaba subir el repositorio.

<!-- SOMA_283_MEMORIA_APP -->
### La aplicación de Memoria, rehecha: monitor en vivo, explorador, búsqueda y cartuchos (283)
- La ventana **Memoria** pasa a ser la consola de la memoria de SOMA con el aspecto de memorIA, en seis pestañas: **Monitor** (hechos,
  cola de extracción, ciclo de sueño, las 9 tareas con la que corre iluminada, últimos hechos aprendidos, registro de mantenimiento y
  servidor de embeddings), **Explorador** (árbol de temas; ver, editar, archivar, restaurar, borrar, copiar y mover recuerdos; crear,
  renombrar, describir y quitar ramas), **Buscar** (por significado), **Cartuchos**, **Ajustes** y **Archivos** (los de los agentes).
  Se repinta sola cuando la memoria cambia; lo que tarda lo hace el hilo de la memoria y la pantalla no se congela.
- **Cartuchos** como en memorIA: el primario aprende; hasta 3 más se conectan en solo lectura y el agente los consulta a la vez.
  Crear, conectar, hacer primario, clonar, exportar e importar `.smem`, vaciar y borrar; copiar y mover recuerdos o ramas entre ellos.
  El Principal sigue en `/memoria/` (sin migrar nada). También `memoria cartucho ...` en el terminal.
- **Borrar de verdad** (`memoria borrar ID`): quita el recuerdo, rehace la memoria sin huecos y libera disco y RAM.
- Arreglado (del 279): al podar una rama vacía, lo archivado seguía apuntando a ella y aparecía dentro del tema que reutilizara el hueco.
- Pruebas: `test_memoria_283` (89), el pegamento con cartuchos (225) y `test_memview_283` (128), que dibuja la ventana de verdad en el
  anfitrión y pulsa sus botones; con una carpeta como argumento guarda capturas. Detalles: `docs/PARCHE_283_APP_MEMORIA.md`.

<!-- SOMA_282_ZONA_BAJA -->
### La imagen del núcleo vuelve a enlazar: zona baja reservada de 48 MiB (282)
- El núcleo ya pesaba unos 29,3 MiB y el enlazador exigía como mucho 30. `PMMC_LOWER` pasa de 32 a 48 MiB y los dos `ASSERT` de
  `linker_x86_64.ld` a 46 MiB (imagen) y 48 MiB (virtqueue), como hizo el 202 de 16 a 32. Pruebas del PMM sin cambios.

<!-- SOMA_281_ARREGLOS -->
### Las pruebas de la memoria pasan en macOS (281)
- Usaban `ASAN_OPTIONS=detect_leaks=1` y LeakSanitizer no existe en macOS; ahora `detect_leaks=0` como el resto.

<!-- SOMA_280_IMPORTAR -->
### Tu memoria de memorIA entra en SOMA, y la agenda en el contexto (280)
- `tools/exporta_memoria.py` (se ejecuta en el Mac): lee `memoria.db` en solo lectura, se salta lo que parece un secreto y escribe
  archivos `.smem`; `--servir` los ofrece en la red local con una clave de un solo uso.
- En SOMA, `memoria importar RUTA.smem`: hechos, sustituciones, árbol con descripciones, mensajes y vectores bge-m3; no duplica.
- Cuando se pregunta por planes, citas o fechas, el contexto lleva la agenda de los próximos 7 días.

<!-- SOMA_279_SUENO -->
### Árbol de temas y ciclo de sueño de la memoria (279)
- Los recuerdos se ordenan en temas de 3 niveles (`memoria arbol`); con SOMA en calma, las 9 tareas de memorIA (reparar, embeber,
  olvidar, ordenar, describir, fusionar, rescatar, partir y unir ramas) se ejecutan por turnos (`memoria sueno [N]`).
- Curva del olvido de memorIA en enteros; lo olvidado vuelve solo si una consulta lo trae.

<!-- SOMA_278_EMBEDDINGS -->
### El servidor de embeddings se arranca desde SOMA (278)
- `memoria servidor [estado|arrancar|parar]`: bge-m3 en la CPU del servidor de IA (puerto 8089), con el mismo lanzador que el LLM
  e independiente de él.

<!-- SOMA_277_MEMORIA -->
### La memoria de memorIA dentro de SOMA (277)
- Sustituye a la memoria antigua del agente: hechos atómicos extraídos de la charla (con sustitución temporal: «vivía en Madrid» →
  «vive en Bilbao»), mensajes literales, búsqueda por significado con embeddings (por palabras si no hay servidor) y regla de atribución.
- Orden `memoria` (`estado`, `recordar`, `buscar`, `ver`, `olvidar`, `config`, `importar`...). Se guarda en `/memoria` por fragmentos.

<!-- SOMA_267_DISCOS -->
### El pendrive en cuatro particiones: sistema, DATOS, MODELOS y USUARIO (267)
- **SOMA** (FAT32, 1 GiB, el sistema), **DATOS** (formato de SOMA, 2 GiB: configuración, memoria, programas instalados),
  **MODELOS** (exFAT, 16 GiB, menos en pendrives pequeños) y **USUARIO** (exFAT, el resto, con `Documentos`, `Imágenes`, `Audio`,
  `Vídeos`, `Descargas` y `Proyectos`). Todo en Python puro: `tools/soma_disco.py` (MBR, FAT32, exFAT, DATOS).
- **Grabar mira primero el pendrive**: si ya es de SOMA solo rehace el sistema (lo demás, idéntico byte a byte); si es de una
  versión anterior conserva todo y lo migra (SOMADATA se queda en su sitio como DATOS; la DATOS FAT32 de macOS pasa a USUARIO; los
  modelos de `SOMA/MODELOS` a `MODELOS/voz`; `SOMADATA.IMG` a DATOS). Lo que cambia de sitio se copia antes al ordenador y, si no
  cabe, no se toca nada. El mismo código en Linux y macOS (`construyeimagen.py --grabar`; `ejecutar.py -t t480s-usb` lo usa).
- **exFAT en el núcleo** (`src/core/exfat.c`, lectura y escritura) y **unidades** `/usuario` (lectura y escritura) y `/modelos`
  (solo lectura desde el VFS) en `src/core/unidades.c`: `cat`, `write`, `cp`, `rm`, `ls`, `mkdir`... funcionan en ellas, y los
  programas de ring 3 las leen con `SYS_OPEN`. Cada unidad solo lee y escribe dentro de su partición.
- **Voz**: los modelos de `MODELOS/voz` se usan directamente desde allí (sin copiarlos a DATOS).
- **Imagen del repositorio** de 5 GiB + 1 MiB (cabe en 8 GB): en un pendrive mayor, el primer arranque agranda MODELOS y USUARIO
  mientras están vacías, a prueba de cortes de luz (probado cortando en cada una de sus 140 escrituras).
- **`tools/datos.py`**: DATOS desde fuera (listar, leer, escribir, borrar, exportar sin secretos, comprobar), con los mismos
  protocolos que el núcleo (diario de ranuras, BIGFS atómico).
- Pruebas (`make pruebas-discos`, dentro de `make test`): exFAT frente a `mkfs.exfat`/`fsck.exfat` y a libexfat, DATOS frente al
  código C real del núcleo, migraciones de pendrives antiguos, agrandado con cortes.
- Arreglado en las pruebas de macOS: `pruebas-lang`/`pruebas-cc` no compilaban desde el 260 (`tests/stubs_lang.c`) y
  `browser-boundary-test` chocaba con las macros de `memcpy` del SDK de Apple.

<!-- SOMA_266_AVISO -->
### El LCM avisa al momento cuando la petición va al modelo de lenguaje (266)
- Antes de una respuesta directa, del agente con herramientas, del programador o del maquetador, el LCM dice **qué pasos se van a
  dar** y **cuánto suele tardar** (media de lo que tardaron las anteriores de ese tipo, guardada en `/etc/lcm.conf`), y pide
  paciencia. Con el saludo delante si lo hubo («Buenas tardes. Voy a...»), varias formulaciones y en castellano para la voz.
- Se ve en el orbe (la respuesta lo sustituye y se revela entera), en la conversación (en ámbar), en el terminal, y se lee en
  voz alta si el orbe lee sus respuestas (la respuesta de verdad corta la lectura). La barra de fases empieza por el LCM.
- **Ajustes → LCM**: avisos encendidos o apagados, y lo que suele tardar cada tipo. Con el LCM apagado, todo como antes.
- Pruebas: `tests/test_aviso_266.c` (33) y `tests/test_orbe_266.c` (9), en `make pruebas-lcm`.

<!-- SOMA_265_CC -->
### Compilador de C dentro de SOMA y el programador en C (265)
- **Orden `cc`**: TinyCC (`third_party/tinycc`, LGPL 2.1) con una biblioteca de C propia (`src/user/cc`), dentro del núcleo y
  ejecutado en ring 3 como Python. `cc hola.c` deja `/workspace/hola.elf`; `cc -run hola.c args` compila y ejecuta;
  `cc -run hola.elf` ejecuta uno ya hecho; varios archivos, `-o`, `-c`, `-w`, `-D`, `-I`, `-heap MiB`.
- **Ventanas desde C** con `#include <soma.h>` (`soma_win_create`, `soma_win_rect`, `soma_win_mouse`, `soma_win_key`...): la misma
  ventana que SOMA-LANG y Python. Archivos del VFS (se escribe solo en `/workspace`), consola, hora del equipo.
- **Biblioteca de C** completa para lo habitual: stdio con `printf`/`scanf` y archivos, stdlib, string, ctype, math (x87), time,
  setjmp, wchar/UTF-8, atómicos. `printf` y `strtod`/`strtof`/`strtold` **exactos como glibc** (idénticos en 240 000 valores al azar).
- **El programador y SOMA Studio escriben C**: botón *C* (o «en C» en la descripción); comprueba con el compilador de verdad,
  ejecuta las pruebas, repara errores de compilación, de lógica y programas que se caen; añade los `#include` que falten.
- Corregido un fallo de TinyCC con `long double` (`save_reg(RC_ST0)` en `x86_64-gen.c`): la batería de TinyCC da lo mismo con y
  sin el cambio. Con el compilador y la biblioteca de SOMA pasan 110 de las 112 pruebas `tests2` de TinyCC.
- Pruebas: `make pruebas-cc` (en `make test`; ejecuta los ELF de SOMA en Linux con un emulador de llamadas al sistema) y
  `tests/prueba_cc_265.py` (QEMU). Detalles: `docs/PARCHE_265_CC.md`.

<!-- SOMA_264_LANG -->
### SOMA-LANG sin límites pequeños: arrays, tablas y cadenas que crecen (264)
- **Arrays de miles de elementos** (antes 48), **miles de arrays y tablas vivos** (antes 48 de cada) y **tablas de hasta 262 144
  entradas** con índice hash. **Cadenas de hasta 1 MB** (antes 16 KB) y 1024 cadenas largas a la vez (antes 24).
- La memoria crece según la necesita el programa, con un **presupuesto de 64 MB por programa**: al pasarse, la operación no se
  hace (como antes al llenar un array), se avisa una vez («[VM] Sin sitio para ...») y el programa sigue; nunca le quita la
  memoria al núcleo. El recolector libera de verdad lo que ya no se usa.
- **1024 variables** (antes 128), **512 funciones** (antes 64), **512 llamadas anidadas** (antes 128), pila de 1024 valores.
- `run` ejecuta programas de **256 KB** (antes 16 KB, con bytecode de hasta 512 KB); el programador y el Studio, de **64 KB** (antes 32 KB).
- Prueba nueva `tests/test_lang_264.c` en `make test` (53 comprobaciones). Detalles: `docs/PARCHE_264_SOMALANG_GRANDE.md`.

<!-- SOMA_262_PUBLICAR: entradas de los parches 257-262 -->
### Publicar sin sorpresas: GitHub, README, exportador para Claude y tamaños del maquetador y el programador (262)
- **`subir_github.py`** reconoce también los parches de un solo archivo (`parche_NNN_*.py`), que no escriben en
  `parches/APLICADOS.txt`: los detecta por su respaldo (`.parche_NNN_respaldo/`) y toma el resumen de su documento, así que el
  commit, la etiqueta y la release los anuncian. Antes de subir pasa las **pruebas rápidas** (`make pruebas-lcm`, unos segundos)
  y se niega a subir respaldos de parches o lo preparado para Claude aunque falte en `.gitignore`.
- **`.gitignore`**: `.parche_*_respaldo/` (con copias de archivos antiguos), `para_claude*.txt` y los exportadores sueltos.
- **`tools/exporta_para_claude.py`**: prepara el `.txt` para una conversación con Claude: lo cambiado desde el último commit
  (por defecto), un tema (`--tema lcm|voz|orbe|llm|agente|maquetador|programador|lang|github|compilar`), archivos concretos o el
  archivo donde se define una función. Sin claves ni binarios.
- **`make pruebas-lcm`**: las pruebas del LCM, el orbe y los tamaños del LLM entran en `make test` y en la CI.
- **Maquetador**: con `llm-limites contexto` el prompt y las notas de investigación crecen (antes 8 KB y 3000 caracteres); la
  respuesta admite lo que diga `llm-limites salida`. Sin configurar nada, igual que antes.
- **Programador**: el prompt pasa de 24 KB a 80 KB (con un programa grande se cortaba, incluida la instrucción final) y el Studio
  abre y respalda programas de hasta 32 KB, como los que ya escribía el programador (antes, de más de 16 KB no se podían modificar).
- README al día: LCM, orbe nuevo, `llm-limites` y el exportador. Detalles: `docs/PARCHE_262_PUBLICAR.md`.

### Arreglo: las pruebas del LCM no enlazaban en macOS (261)
- `gui_fase` (barra de fases del orbe) pasa a ser una definición débil vacía en `lcm_soma.inc`; en el núcleo manda la del orbe.
  No cambia nada en SOMA: solo el banco del 257 en el anfitrión.

### El diálogo con el modelo de lenguaje se ajusta al contexto: `llm-limites` (260)
- Antes, SOMA hablaba con el modelo con búferes fijos: respuesta final de **8 KB** (unos 2000 tokens; lo demás se cortaba sin avisar),
  prompt del agente de 16 KB, historial de 8 KB y, de cada orden ejecutada, el modelo solo veía **400 caracteres**.
- **`llm-limites contexto 250000`** (la ventana de tu modelo) y **`llm-limites salida <tokens>`**: el prompt, el historial, lo que
  el modelo ve de cada orden, la petición y la respuesta HTTP se calculan de ahí. Con 250 000 tokens: prompt de 700 KB, historial
  de 420 KB y 29 000 caracteres de cada orden. `llm-limites` enseña los tamaños; `llm-limites como-antes` vuelve atrás.
- **Sin configurar nada, el agente se comporta igual que antes** (las peticiones salen idénticas byte a byte); solo suben los
  techos: respuesta final de 384 KB, respuesta HTTP de 1 MB. Si algo aún no cabe, termina con «[... respuesta recortada ...]».
- Detalles: `docs/PARCHE_260_LLM_TAMANOS.md`.

### El orbe como teleprompter, con formato y barra de fases (259)
- **Zona de texto fija con letra fija** (Ajustes → LCM → *Letra de las respuestas en el orbe*: compacta, mediana o grande): una
  respuesta larga ya no pasa a letra diminuta. Sube sola mientras se escribe; con el **ratón arriba/abajo** (en el orbe no hay
  puntero) o la **rueda** se recorre a mano, y al llegar al final vuelve a ir sola.
- **Formato**: negrita, cursiva, subrayado, código, títulos, listas, citas, enlaces y **fórmulas** (`$...$`, `$$...$$`: griegas,
  fracciones, raíces, superíndices y subíndices de verdad). El razonamiento va detrás, más tenue.
- **Barra de fases** con iconos vectoriales entre el orbe y la respuesta: LCM, mayordomo, búsqueda, documento, programador, orden,
  pensando, escribiendo, voz y hecho; la de ahora late. Detalles: `docs/PARCHE_259_ORBE_PROMPTER.md`.

### LCM ampliado: 98 órdenes y muchas más formas de pedirlas (258)
- Modelo nuevo (dos redes que votan) entrenado con fórmulas indirectas y educadas («¿serías tan amable de decirme qué archivos
  contienen la palabra casa?»). Examen a ciegas: 79 % exactas, 2 % equivocadas, 0 peligrosas (el 253 daba 42 % y 10 %).
- Órdenes nuevas: **`cerrar`** (`cerrar`, `cerrar todo`, `cerrar navegador`...) y **`contiene <texto>`** (qué archivos lo tienen
  dentro). Detalles: `docs/PARCHE_258_LCM_ORDENES_AMPLIADO.md`.

### El LCM habla con naturalidad (257)
- Saludos y charla sin llamar al modelo de lenguaje, respuestas en una frase pensadas para la voz («Son las cinco y diez»), y
  correcciones: «no era eso» + la orden buena, y lo aprende. Página **Ajustes → LCM** (encendido, voz natural o técnica,
  umbral de seguridad, probar una frase, lo aprendido). Detalles: `docs/PARCHE_257_LCM_NATURAL.md`.

### Esc detiene la misión del agente y la lectura en voz alta (256)
- **Detener al modelo**: con el escritorio o el orbe en foco, **Esc** cancela la misión en marcha (antes no había manera: había que
  esperar al plazo de la petición). El orbe muestra «Esc detiene la misión» mientras trabaja y «Misión detenida.» al cancelar; se puede
  lanzar otra misión enseguida. El hilo del agente se detiene con `thread_kill` (cierra sus conexiones y suelta sus cerrojos).
- **Detener la locución**: **Esc** para la lectura en voz alta desde cualquier aplicación (en el Bloc de notas, después de cerrar
  menús o diálogos; el botón sigue funcionando). Ahora también corta **durante la preparación** (antes solo cuando ya sonaba) y la orden
  `habla texto` usada por el agente. El orbe indica «Esc detiene la lectura en voz alta».
- Límites: cancelar pierde los búferes de trabajo del agente (~200 KiB) y puede dejar a medias un archivo que estuviera escribiendo.
- Toca `gui.c` (dos líneas de Esc), `gui_agente.c`, `gui_cosmos.c` y `voz_sys.[ch]`. Detalles: `docs/PARCHE_256_PARAR.md`.

### Bloc de notas renovado: iconos, deshacer, buscar y revisión (255)
- **Barra con iconos vectoriales** (`sysicon`): nuevo, abrir, guardar, guardar como, deshacer, rehacer, cortar, copiar, pegar, buscar y
  ver en el navegador (iconos nuevos `SI_CUT` y `SI_PASTE`). «Guardar» se resalta cuando hay cambios; con ventana estrecha quedan solo
  iconos; al pasar el ratón la barra de estado explica cada botón. El menú del clic derecho también lleva iconos.
- **Deshacer / rehacer de verdad** (Ctrl+Z, Ctrl+Mayús+Z): las teclas seguidas forman un paso (una palabra), reemplazar una selección
  se deshace de una vez, y funciona con pegar, cortar, Supr y Retroceso.
- **Buscar** (Ctrl+F): barra con campo de texto del sistema (tildes, portapapeles, ratón), coincidencias resaltadas en todo el texto,
  contador «4 de 17», Intro / Mayús+Intro para siguiente / anterior, Esc para cerrar. Si hay una línea seleccionada, es la búsqueda inicial.
- **Fallos corregidos**: «Nuevo» conservaba la ruta del documento anterior (Guardar lo sobrescribía sin avisar) y ahora pide
  confirmación si hay cambios y empieza sin nombre; un documento sin nombre abre «Guardar como» en vez de escribir en
  `/workspace/notas.txt`; el nombre de archivo del cuadro de diálogo admite tildes y ñ y Retroceso quita un carácter UTF-8 entero.
- **Cuadro de archivos** con el mismo aspecto (iconos de carpeta y archivo, tamaños, resaltado al pasar el ratón, botones del sistema).
- Estado: «UTF-8», marcador de documento sin guardar con icono y texto de ayuda cuando el documento está vacío.
- Toca `notepad.c`, `sysicon.[ch]` y `test_iconos_240.c` (ninguno protegido). Detalles: `docs/PARCHE_255_BLOC_NOTAS.md`.

### Maquetador renovado: iconos vectoriales, campos de texto de verdad y revisión (254)
- **Iconos vectoriales** del sistema (`sysicon`) en toda la barra: abrir, recargar, editar, copiar, Documento/Fuente, zoom −/+,
  PDF, HTML, revisar con IA y el destello de «Generar» (iconos nuevos `SI_SPARK` y `SI_SEND`). La barra se adapta al ancho
  (con ventana estrecha quedan solo iconos, y PDF/HTML conservan su texto) y al pasar el ratón se explica cada botón.
- **Descripción para la IA con el campo de texto del sistema**: ya se pueden **escribir tildes, ñ, ¿ ¡** (antes salían rotas: el
  teclado envía UTF-8 y el Maquetador lo trataba como Latin-1), **copiar, cortar y pegar** (Ctrl+C/X/V), mover el cursor con el
  ratón en cualquier punto, **seleccionar arrastrando**, doble clic = palabra, triple = todo. Es de varias líneas (Mayús+Intro
  hace un salto; Intro genera) y crece al escribir.
- **Ruta editable**: se escribe o pega la ruta de un `.tex`/`.html` y Intro lo abre. **Abrir** ahora abre el explorador de
  archivos en la carpeta del documento (antes hacía lo mismo que Recargar).
- Revisión: **Esc** suelta el campo en vez de cerrar la ventana, **Ctrl+C** sin campo copia el código fuente del documento
  (botón **Copiar**), Ctrl+V pega en la descripción, indicador «Página x de n», clic en el carril de la barra de desplazamiento,
  teclas `o` (abrir), `p` (ruta), `g` (descripción). Textos de la interfaz con tildes.
- Toca `gui.c` (portapapeles y Esc del Maquetador), `sysicon.[ch]` y `layout.[ch]`. Detalles: `docs/PARCHE_254_MAQUETADOR.md`.

<!-- SOMA_262_PUBLICAR: el LCM (253) -->
### LCM: SOMA entiende lo que le pides sin el modelo de lenguaje (253)
- Un traductor pequeño (red BiLSTM en enteros, dentro del núcleo) convierte frases como «borra el archivo notas.txt» en órdenes
  del terminal, en milisegundos y sin conexión. Lo que borra, mueve o apaga **siempre pregunta**; lo que no entiende sigue al
  mayordomo o al modelo de lenguaje como antes. Orden `lcm` (`lcm <frase>`, `lcm estado`). Detalles: `docs/PARCHE_253_LCM_ORDENES.md`.

### Transcribir sin equipos externos: el sonido del vídeo, dentro de SOMA (253)
- En **modo nativo**, **Transcribir** (pestaña Texto) ya funciona: SOMA baja el MP4 de 360p de YouTube, **solo se queda con el
  sonido** y lo pasa a whisper. Nada se guarda salvo el WAV temporal `/yt_audio.wav` (16 kHz, mono), que se borra al acabar.
- Un **segundo reproductor de ring 3** (el mismo `vplay.elf`, en modo «solo audio») decodifica el AAC, lo reduce a 16 kHz mono
  y lo entrega por un anillo de salida; el núcleo lo escribe en el almacén BIGFS. **No interrumpe el vídeo** que se está
  viendo: son dos procesos independientes (`vplay_sys.c` ahora tiene dos instancias, `vps_*` para ver y `vpx_*` para extraer).
- Respeta `youtube minutos N` (tope de audio), mira el sitio libre del almacén, enseña el avance (`0:15 de 0:45, 1,1 MiB
  bajados`), se puede cancelar, y si la descarga se corta transcribe lo que llegó. También sirve con `youtube mp4 <dirección>`.
- Prueba nueva en `tests/test_vplay_252.py`: el audio sale igual que el de ffmpeg (relación señal/error > 30 dB).
  Detalles: `docs/PARCHE_253_AUDIO_NATIVO.md`.

### Vídeo nativo y YouTube sin equipos externos (252)
- **YouTube ya no necesita otro equipo**: SOMA busca, pide la ficha y descarga el vídeo hablando directamente con YouTube
  por HTTPS, y lo decodifica él mismo. El servicio `tools/yt_service.py` queda como opción (`youtube modo servicio`).
- **Reproductor nativo** (`vplay.elf`, ring 3): MP4 con H.264 (libavc) y AAC (libxaac), ambos Apache 2.0, en
  `third_party/`. Proceso aislado sin archivos ni red; el vídeo le llega por memoria compartida. Sin tocar `usermode.c`.
- **Cliente HTTPS propio** (`yt_https.c`) sobre el TLS 1.3 del sistema: lee según llega, con `Range` y redirecciones.
- **Límites**: solo 360p (lo único que YouTube da con dirección directa), solo x86_64, y puede romperse cuando YouTube
  cambie (se arregla en `src/apps/yt_inner.h`). En modo nativo aún no hay subtítulos ni transcripción.
- Órdenes: `youtube modo nativo|servicio`, `youtube mp4 <dirección>`, `youtube api`. Herramienta: `tools/sonda_youtube_nativo.py`.
- Pruebas: `test_mp4_252`, `test_yt_inner_252` (respuestas reales de YouTube) y `test_vplay_252.py` (reproductor completo).
  Detalles y lo no verificado: `docs/PARCHE_252_VIDEO_NATIVO.md`.

### YouTube con IA: buscador en lenguaje natural, transcripción y preguntas (251)
- **Buscador con IA**: con el interruptor **IA** de la barra encendido, en la caja se escribe lo que se quiere ver con
  palabras normales. El LLM del sistema lo convierte en hasta tres búsquedas de YouTube, los resultados se juntan numerados
  y sin repetidos, y el LLM escribe un resumen de lo encontrado con sus recomendaciones. Sin LLM se busca el texto tal cual.
- **Descripciones**: el principio en cada tarjeta de resultado y la ficha completa (fecha, vistas, subtítulos disponibles) en
  la pestaña **Info** del reproductor.
- **Transcripción** (pestaña **Texto**): con **whisper** en SOMA (el servicio entrega el sonido en WAV de 16 kHz, se guarda
  en el almacén y pasa por `voz_run`) o con los **subtítulos de YouTube**. Texto con marcas `[m:ss]`: pulsar una línea salta
  a ese momento. Se guarda por vídeo (`/yt_<id>.txt`).
- **Resumen y preguntas** (pestaña **IA**): el LLM responde sobre el contenido del vídeo con la transcripción como contexto.
- Servicio: `/yt/info`, `/yt/audio`, `/yt/subs` y descripción en `/yt/search` (**hay que reiniciar `tools/yt_service.py`**).
- Órdenes: `youtube ia on|off`, `ver N`, `transcribir`, `subtitulos`, `resumen`, `pregunta <texto>`, `idioma`, `minutos`, `contexto`.
- Pruebas nuevas: `tests/test_youtube_ia_251.c` y `tests/test_yt_service_251.py`. Detalles: `docs/PARCHE_251_YOUTUBE_IA.md`.

### Repaso antes de publicar (252)
- README al día: el Maquetador ya no es «#SOMA-LAYOUT v1», la sección de agentes describe los caminos actuales y desaparece la
  mención a un streaming del LLM que no existe.
- `.gitignore`: voces y modelos (`*.onnx`, `*.gguf`), carpeta de pruebas de voz, copias de los parches (`.soma_parches/`),
  audios, PDF y una posible `llm.conf` con claves.
- Ajustes → Acerca de: las voces de Piper en los créditos de terceros.

### Caminos de los agentes más rápidos y correctos (251)
- **Respuesta directa**: conversación, redacciones, explicaciones y traducciones se resuelven con UNA llamada al modelo, en texto
  normal (sin JSON, sin herramientas, sin el catálogo de órdenes en el prompt). Si el modelo necesita herramientas lo dice
  (`[[HERRAMIENTAS]]`) y se sigue por el bucle del agente. Medido con un modelo simulado a 40 tokens/s: «escribe una redacción de
  20 frases sobre la Primera Guerra Mundial» pasa de 15 llamadas y 320 s a 1 llamada y 17 s.
- **Rutas por palabras completas** (`src/agent/agent_ruta.c`): «crea un programa…» y «dime un resumen del programa Erasmus» ya
  no acaban enseñando la RAM («programa» contenía «ram»); el programador va antes que el Mayordomo; «describe» ya no cuenta como
  «escribe» ni «creación» como «crea».
- **Guardar solo si se pide** (guárdalo, en un archivo, una ruta o nombre.txt): SOMA guarda el texto ya escrito; antes rechazaba
  la respuesta y el modelo tenía que repetir la redacción en un `write` y otra vez al final.
- **Búsqueda web de verdad** (`src/agent/busca_web.c`): Wikipedia (API) y DuckDuckGo ligero por HTTPS, 8 s como mucho cada una, y
  aviso inmediato sin red. Antes solo había un proxy en el puerto 8095 de la puerta de enlace: en el portátil era el router y
  cada búsqueda podía esperar 30-45 s para fallar.
- **Delegación**: nadie delega en sí mismo ni en un agente que ya trabaja en la misión (se vio Buscador → Buscador → Buscador);
  profundidad 2; el resultado que vuelve es el real del subagente (antes la pizarra: 500 caracteres o el dictamen de otro).
- **Maquetador solo con formato**: «redacta un informe breve» se contesta en el orbe; el maquetador (HTML, revisión y PDF) se
  usa al pedir PDF, maquetar, presentación, revista...
- **Sin contaminación**: la pizarra solo se ve dentro de una delegación; la memoria corta guarda un extracto (600 caracteres).
- **Tiempos**: 240 s por paso (60 s cortaban textos largos y se regeneraba todo con otro resumen); si el modelo no responde no
  se pide otro resumen; 8 pasos como mucho (antes 14). El prompt pone primero lo que no cambia (el servidor lo reutiliza).
- **Traza** de cada llamada al modelo: quién llama, milisegundos, tamaños y los tokens que diga el servidor (también razonamiento
  oculto y tokens reutilizados) en `/agent/traza.txt`; orden `traza`.
- Las tildes escapadas en JSON (`\u00e1`) se decodifican («está», no «estu00e1»).
- Pruebas nuevas: `tests/test_rutas_251.c` (29 casos de rutas) y `tests/test_busca_251.c` (lectura de Wikipedia y DuckDuckGo).

### YouTube: buscar y ver vídeos dentro de SOMA (250)
- **Aplicación YouTube** (`src/apps/youtube.c`, icono nuevo en el escritorio, orden `youtube [búsqueda]`): caja de búsqueda,
  resultados con miniatura, duración y canal, y un reproductor propio con pausa, saltos de 10 s, barra de progreso, calidad
  (240/360/480p), «anterior/siguiente», lista «A continuación» y paso automático al siguiente vídeo. Teclas: Espacio, flechas,
  `n`/`p`, `q` (calidad), `/` (buscar), Esc (volver a los resultados).
- **Servicio del anfitrión** (`tools/yt_service.py`, lo arranca `ejecutar.py` en 127.0.0.1:8097): SOMA no decodifica H.264/AV1
  ni puede resolver las direcciones de YouTube, así que el Mac/PC busca con yt-dlp, sirve las miniaturas en JPEG y **emite el
  vídeo convertido con ffmpeg a AVI (MJPG + PCM) mientras SOMA lo reproduce**. Cabecera AVI propia con la duración ya puesta;
  si YouTube rechaza a ffmpeg, plan B por tubería desde yt-dlp. `--demo` genera vídeos de prueba sin YouTube ni yt-dlp.
- **Reproducción mientras llega** (`src/apps/media.c`, `media_play_stream`): el motor de SOMA Media lee de una fuente que crece.
  Sin datos espera («Cargando») y reanuda con unos 2 s de margen en vez de dar el vídeo por terminado; el reloj no corre durante
  la espera; la pausa recoloca el audio con puntos de control en vez de recorrer el archivo desde el principio.
- **Nada pasa por el disco**: el vídeo vive en una ventana de 16 MiB de memoria (`yt_ring`, `src/apps/yt_proto.h`) que suelta
  lo ya visto; en pausa la descarga se detiene sola. Saltar es pedir el vídeo desde otro segundo.
- **En un PC real** (T480s): `python3 tools/yt_service.py --bind 0.0.0.0 --clave X` en otro equipo de la red y, en SOMA,
  `youtube servidor <ip>` y `youtube clave X` (o escribir `servidor <ip>` en la caja de búsqueda). Se guarda en
  `/etc/secreto/youtube.conf`, que los agentes no pueden leer.
- `tcp_abort` (`src/net/tcp.c`): cierre inmediato de una descarga cancelada (antes, hasta 3 s de espera).
- Pruebas nuevas: `tests/test_youtube_250.c` (protocolo, configuración y la ventana de memoria con un reproductor simulado,
  más datos al azar) y `tests/test_yt_service_250.py` (el AVI emitido pasa por el lector y el decodificador JPEG de SOMA;
  camino real con un yt-dlp de pega y un «YouTube» local: cabeceras, salto y plan B).

### El orbe lee sus respuestas, elección de voz, página Sonido y fuentes en listas desplegables (250)
- **El orbe habla** (activado por defecto): cada respuesta se lee con la voz de Piper elegida, en un hilo (buscar o instalar la
  voz no frena el escritorio). Alt o una pregunta nueva cortan la lectura. Texto preparado para leer (`src/core/habla_texto.h`):
  sin markdown, código, colores de consola ni enlaces («el enlace»); las rutas se leen por su nombre; hasta ~1500 caracteres.
- **Ajustes → Voz → Lectura en voz alta**: activar/desactivar, voz (todas las de `/voces`, con nombre, país y calidad), velocidad
  (lenta, normal, rápida, muy rápida), hablante en voces con varios, **Probar voz** / **Parar** e **Instalar del pendrive** (ahora
  instala todas las voces de `MODELOS`, no solo la primera). `/etc/habla.conf`; Notas y `habla` usan la misma voz y velocidad.
- **Ajustes → Sonido** (página nueva): volumen, silencio y prueba de la salida; entrada y ganancia del micrófono. `/etc/sonido.conf`,
  aplicado al arrancar; `ajustes sonido`.
- **Fuentes**: la fuente del escritorio (todo el catálogo, con su descripción), la de la interfaz y la del editor se eligen en
  **listas desplegables** (con rueda y barra) en vez de botones que no cabían. Widget reutilizable en Ajustes.
- Prueba nueva: `tests/test_tts_250.c` (limpieza del texto que se lee).

### Dictado: sin copias repetidas del mismo texto (249)
- **Fallo**: al dictar con Alt, whisper a veces entraba en un bucle y escribía la frase tres o cuatro veces (y la última a
  medias). El filtro de 245 solo quitaba bloques de hasta 8 palabras repetidos 3 veces, y tramo a tramo.
- **Arreglo** (`src/user/voz/voz.cpp`, `voz_filtros.h`): bloques de 4 o más palabras repetidos 2 veces seguidas se dejan una sola
  vez (2-3 palabras con 3 copias, 1 palabra con 4), sin mirar mayúsculas, acentos ni puntuación; se quita la copia a medias del
  final; la limpieza se hace con todos los tramos juntos; tope de tokens por tramo según la duración del audio; y si el resultado
  sigue pareciendo un bucle (o pasa de 5,5 palabras por segundo), se reconoce otra vez con la ventana de audio completa.
- **Dictados largos**: el texto del dictado tenía un tope de 256 bytes y se cortaba sin avisar; ahora 4 KiB.
- Pruebas: casos nuevos en `tests/test_voz_245.cpp` (el caso real de la frase repetida tres veces y media, y repeticiones legítimas
  que no se tocan).

### Documentos con acabado profesional y revisión visual con IA (248)
- **Agente de documentos** (`src/agent/docagent.c`): `documento <petición>`, misiones del orbe ("redacta un informe... en
  PDF") y **Generar** del Maquetador. Detecta el tipo (informe, paper, revista, presentación, carta, CV, email, libro) y le da
  al modelo unas indicaciones de editorial (hoja de estilo de la casa, tipografía española, gráficos SVG, prohibiciones) y una
  receta por tipo. Guarda en `/workspace/docs/` la fuente y el PDF y abre el resultado en el Maquetador.
- **Motor de documentos** (`src/apps/docgen.c`): HTML con la hoja de estilo de la casa o LaTeX, paginado en A4, A4 apaisado,
  A5, carta, 16:9 y email; cortes en blanco entre bloques sin títulos huérfanos; cabecera y pie con `{n}/{N}/{titulo}`;
  números de diapositiva; gráficos SVG con sus textos; revisión automática (`dg_check`); HTML autónomo con `@page`.
- **Motor web**: escala del CSS por hilo (documentos a 192 ppp sin tocar el navegador), texto justificado de verdad, atributos
  `width`/`height` escalados; los documentos usan siempre Liberation Sans.
- **PDF** (`src/core/pdfw.c`): páginas en imagen comprimida (Flate con predictor PNG), tamaño en puntos y título en UTF-16.
- **Revisión con visión**: `llm_chat_ex` manda indicaciones de sistema propias e imágenes PNG a local/OpenAI (`image_url`),
  Claude (`image` base64) y Gemini (`inline_data`); si el modelo no ve imágenes se recuerda y se revisa con el informe.
  El revisor devuelve `VEREDICTO` y el documento corregido; solo se acepta si no empeora (hasta dos rondas).
- **Programador**: tras escribir una app gráfica, la abre, captura su ventana (`gui_soma_win_snapshot`) y la hace criticar a
  un "diseñador de interfaces"; una ronda de mejora si hace falta.
- **Maquetador**: vista de páginas (con sombra, a la anchura de la ventana, A−/A+ de 40 a 250 %), botones **PDF**, **HTML** y
  **Revisar IA**; exporta en un hilo aparte.
- **GUI**: `gui_turn_begin/gui_turn_end`, turno de pantalla para cualquier hilo que dibuje fuera de pantalla; `gui_leave` espera
  a que el escritorio lo vea antes de volver (evita una carrera al pedir turno seguido); `gui_agent_submit`.
- Pruebas nuevas: `tests/test_docgen_248.c` (paginación, formatos, revisión, PDF con su xref, HTML autónomo, tipo de documento,
  extracción, veredicto, nombres) y `tests/test_llm_vision_248.c` (peticiones con imágenes de los cuatro proveedores).

### Texto a voz: Notas lee en voz alta con voces de Piper (247)
- **Notas → Leer en voz alta** (y en el menú del botón derecho): lee la selección o todo el documento; el botón pasa a
  **Parar lectura**. Orden `habla texto | habla instalar | habla parar | habla`.
- **Motor propio para las voces VITS de Piper** (`src/user/voz/habla_vits.h`, sin onnxruntime): lector mínimo de ONNX
  (`habla_onnx.h`), codificador de texto con atención relativa, predictor estocástico de duraciones (splines racionales
  cuadráticos), flujo de acoplamiento con WaveNet y generador HiFi-GAN (ConvTranspose por fases, resblocks de tipo 1 y 2).
  Los hiperparámetros salen de los pesos y de los atributos de los nodos, así que valen todas las calidades; también voces
  de varios hablantes. Convoluciones con im2col + AVX2/FMA repartidas entre los núcleos libres. Comprobado contra
  onnxruntime: misma salida (diferencia máxima 2e-5) y, por reconocimiento con whisper, el texto exacto.
- **Texto a fonemas en español** (`habla_g2p_es.h`) al estilo de espeak-ng: números, símbolos, siglas, sílabas, acento y
  acentos secundarios, alófonos, asimilación de la n, palabras átonas; seseo y yeísmo para voces de América. 95 % de
  palabras iguales a espeak-ng en un corpus de 380 frases.
- Va dentro de `voz.elf` (`--habla`); la voz se instala sola desde la carpeta `MODELOS` del pendrive a `/voces` (QEMU:
  `-fw_cfg name=opt/soma/voz,file=x.onnx` y `name=opt/soma/voz_json,file=x.onnx.json`). Suena por la tarjeta de sonido
  mientras calcula la frase siguiente.
- Prueba nueva: `tests/test_habla_247.cpp` (fonemas frente a espeak-ng, números, seseo, lector ONNX).

### Voz: elegir el modelo de transcripción en Ajustes (246)
- **Ajustes > Voz** (página nueva): tres niveles de modelo, **Rápido** (`ggml-base-q5_1.bin`, el de siempre), **Preciso**
  (`ggml-small-q5_1.bin`, recomendado) y **Máxima precisión** (`ggml-large-v3-turbo-q5_0.bin`). Cada uno dice si está
  instalado, en la carpeta `MODELOS` del pendrive o no disponible; **Instalar desde el pendrive** lo copia al almacén con barra
  de progreso. Lo usan el dictado con Alt, la Grabadora y la orden `voz`.
- Si el elegido no está instalado pero sí en el pendrive, se instala solo al dictar (la pastilla muestra "Instalando el modelo
  de voz... N %"); si no está en ningún sitio, se usa el instalado más parecido.
- Terminal: `voz modelo rapido|preciso|maximo`; `voz` dice el elegido y el que está en uso; `voz instalar` instala el elegido;
  `ajustes voz` abre Ajustes en esa página. La elección se guarda en `/etc/voz.conf`.
- QEMU: `-fw_cfg name=opt/soma/modelo_preciso,file=...` y `opt/soma/modelo_maximo` para probar los otros niveles.

### Voz: dictado en todo el sistema manteniendo Alt y menos alucinaciones de whisper (245)
- **Pulsar para hablar**: se mantiene **Alt** izquierda mientras se habla y al soltarla se transcribe. El texto entra por el
  teclado, así que llega a quien tenga el foco (orbe, terminal, notas, editor de programas, cualquier campo) igual que si se
  hubiera escrito; en el orbe además se envía. Toque corto de Alt = abrir el orbe, como antes; Alt + otra tecla = atajo (se
  descarta lo grabado sin avisar); **Esc** cancela. El aviso es una pastilla global sobre todas las ventanas ("Escuchando" con
  el nivel del micrófono, "Transcribiendo...", o el motivo si algo falla). Sustituye al modo de 244 (Alt para empezar y Alt para
  parar, solo en el orbe).
- **Contra las alucinaciones**: detector de voz (umbral adaptado al ruido, recorte de silencios y pausas; sin voz no se llama
  a whisper), búsqueda en haz de 5, `suppress_nst`, sin contexto previo, umbrales de entropía/logprob/no-voz con reintento a
  más temperatura, y filtros por tramo: probabilidad de no-voz + confianza media de los tokens, frases típicas de subtítulos
  (Amara, "suscríbete", "gracias por ver"...), frases cortas dudosas, anotaciones (`[Música]`, `(risas)`, ♪) y bucles de
  repetición. `-v` dice qué se descartó y por qué; `-b 1` vuelve a la decodificación voraz; `-V` no recorta silencios.
- En el ordenador de pruebas, la búsqueda en haz cuesta ~45 % más de tiempo de reconocimiento que la voraz (2,6 s frente a 1,8 s
  para 7 s de audio, 1 hilo) y acierta más palabras en las grabaciones de prueba.
- Prueba nueva: `tests/test_voz_245.cpp` (detector de voz, frases típicas, anotaciones, repeticiones).

### Voz: hilos en varios nucleos y dictado al orbe con Alt (244)
- **Hilos de usuario en los nucleos secundarios**: un proceso puede ejecutar hilos de calculo en los nucleos libres (ring 3 con
  el espacio de direcciones del proceso; sin llamadas al sistema). La orden `voz` usa hasta 4 hilos (el principal + 3
  secundarios): en QEMU con 2 nucleos, 7 s de audio pasaron de 1149 s a 558 s (x2,1). Mientras hay hilos de usuario, los
  repartos de calculo del sistema (smp_parallel) se hacen solo en el nucleo 0. Si el proceso muere, sus hilos se paran con una
  interrupcion entre procesadores. `-t N` fija el numero de hilos.
- **Dictado al orbe**: con el campo de la pregunta listo ("soma> escribe una mision...   (Alt: dictar)"), **Alt** empieza a
  grabar, **Alt** otra vez para, transcribe y envia el texto a SOMA como si se hubiera escrito. **Esc** cancela. Sobre el orbe
  se ve "Escuchando..." con el nivel del microfono y luego "Transcribiendo...". Escribir a mano sigue igual. En ese modo, Alt
  sola ya no llama al orbe (la tecla Windows si).
- Con silencio, whisper se inventa frases: ahora `voz` avisa de que no se oye nada y descarta los segmentos sin voz.

### Voz a texto: el modelo se instala solo (243)
- Si no hay modelo en el almacén, `voz` y **Transcribir** lo copian solos desde la carpeta `MODELOS` del pendrive (antes había
  que escribir `voz instalar`). Se ignoran las copias `._*.bin` que deja macOS (antes podían elegirse en lugar del modelo).

### Voz a texto en español con whisper.cpp (241)
- **Orden `voz`**: transcribe un WAV del almacén sin conexión (`voz ultima`, `voz /grabaciones/grab_1.wav`, `-T` con marcas de
  tiempo, `-l` idioma). `voz instalar` copia el modelo ggml desde la carpeta `MODELOS` del pendrive (o, en QEMU, desde
  `-fw_cfg name=opt/soma/modelo,file=...`) a `/modelos`. `voz` solo muestra el estado (CPU y modelo).
- **Grabadora → Transcribir** (o `T`): el texto aparece en un panel sobre la onda, se copia con un botón y se guarda en
  `/grabaciones/grab_N.txt`. Se puede seguir usando SOMA mientras transcribe y se puede detener.
- whisper.cpp + ggml (`third_party/whisper`, MIT) como proceso de ring 3 (`src/user/voz/`): C++17 sin excepciones ni RTTI,
  libc mínima propia, un solo hilo. Para audios cortos el codificador trabaja solo sobre la duración real (3 veces más rápido).
- **AVX en ring 3**: el núcleo activa XSAVE/AVX al arrancar y guarda el estado AVX de cada proceso (antes solo SSE, con
  FXSAVE). Los procesos pueden tener una región de memoria grande bajo demanda con marcos de la memoria alta (el T480s tiene
  ~15 GiB que casi no se usaban).
- `ejecutar.py -t t480s-usb` copia al pendrive los modelos de la carpeta `modelos/` del proyecto.
- Pruebas: `tests/test_voz_241.cpp` (divisor de palabras contra `std::regex`); `make voz-host` para probar en Linux.

- **24 iconos nuevos del sistema** (`sysicon.h`): música, película, retroceder, avanzar, pista anterior y siguiente, lista,
  código, deshacer, rehacer, buscar, reemplazar, ir a la línea, comentario, documento, código fuente, disco, editar,
  cuadrícula, copiar, cerrar, sin sonido, repetir y terminal. Se ven en *Ajustes → Iconos*.
- **SOMA Media rediseñado** con el estilo de la Grabadora: biblioteca lateral con icono por tipo (vídeo o audio), el que suena
  marcado con *play*/*pausa*; cabecera con el archivo, sus datos y una pastilla de estado; escenario con estados vacío,
  cargando, terminado y error; barra de progreso con tirador y tiempos; controles redondos con nombre (detener, anterior,
  −10 s, reproducir/pausa, +10 s, siguiente y recargar la biblioteca); visualización del audio en degradado. Abre a
  880×600 y, si la ventana es estrecha, deja solo los iconos.
- **SOMA Studio**: pestañas, barra de herramientas y botones con iconos; si la barra no cabe, deshacer, rehacer, ir a la línea
  y comentar (y después buscar y reemplazar) pasan a ser botones de solo icono con su nombre al pasar el ratón. Archivos
  con icono de código coloreado por lenguaje (Python en ámbar). Tarjetas con icono en el título, pasos del programador con
  icono y marca al terminar, ficha del proyecto con insignia y lenguaje, y estados vacíos con icono.
- Prueba en el anfitrión `tests/test_iconos_240.c` (todos los iconos a 48 y 14 px).

- **`soma.win`**: ventana, dibujo (rect, text, line, circle, pixel), ratón y teclado para Python; la misma API que `win.*`
  de SOMA-LANG. El dibujo va al núcleo por lotes (una llamada al sistema por fotograma). La ventana se cierra sola al
  terminar el script.
- **SOMA Studio → Crear con IA** elige el lenguaje: **SOMA-LANG o Python**. Para Python, el programador usa una referencia y
  ejemplos de Python, comprueba cada candidato con el intérprete real (sin escribir el archivo), ejecuta las pruebas de los
  programas de consola, repara con el error de Python y aprende en su propio archivo de lecciones. *Probar* abre el
  Terminal con `python archivo.py`. El editor verifica los `.py` con Python. Orden `programa archivo.py ...`.
- **Esc** en la ventana de una aplicación (SOMA-LANG o Python) la cierra, como dice su referencia (antes salía del escritorio).
- `open(...).write(...)` guarda al momento (antes solo al cerrar el archivo).
- Prueba en QEMU `tests/prueba_python_239.py`; prueba en el anfitrión `tests/test_coder_py_239.c`.

### La configuración se guarda en el pendrive (238)
- Un pendrive **sin la partición SOMADATA** (preparado con una versión antigua) ya puede guardar: SOMA usa como disco el
  archivo `SOMADATA.IMG` de la unidad *SOMA*, que `ejecutar.py -t t480s-usb` ofrece crear sin borrar nada.
- SOMADATA se reconoce aunque la tabla de particiones haya cambiado (tamaño o firma del disco): antes se ignoraba y no se
  guardaba nada, sin avisar.
- Al arrancar se espera hasta 8 s a que el pendrive responda (antes, uno lento dejaba SOMA en memoria todo el arranque).
- **Aviso en el escritorio** cuando nada se va a guardar, con el motivo en *Ajustes → Sistema* y en la orden `disco`.
- `INFORME.TXT` se escribe también cuando no hay disco del sistema.

### Python (237)
- Orden **`python`**: intérprete de Python 3 (MicroPython 1.30) como proceso aislado de ring 3. Modo interactivo, scripts de
  `/workspace` con argumentos e `import` entre ellos, y `python -c "código"`.
- En el Terminal del escritorio la salida sale al momento, `input()` lee lo que escribes y **Esc** detiene el script.
- `open()`, `input()`, `exit()` y los módulos `math`, `random`, `json`, `re`, `time`, `struct`, `collections`, `heapq`,
  `binascii`, `io` y `soma` (archivos y reloj de SOMA). Lee el VFS salvo las rutas privadas; escribe solo en `/workspace`.
- Dos llamadas al sistema nuevas que solo tiene este proceso (consola y archivos) y que pasan el mismo filtro de rutas que
  `SYS_OPEN`.

### Diagnóstico del arranque y otros equipos (228)
- **Etapas del arranque** en pantalla (`[ARRANQUE n/13]`) y, si el núcleo falla durante el arranque, la etapa y la opción de
  GRUB que la salta en la pantalla de error.
- **Memoria entre arranques**: si un arranque no llega al escritorio, el siguiente dice dónde se quedó (consola, Ajustes →
  Sistema e informe).
- **Informe de hardware** en `INFORME.TXT` de la partición de arranque del pendrive (y `/informe.txt`): equipo, etapas,
  dispositivos PCI con su driver en SOMA (o la falta de él), pantalla, teclado, disco, WiFi, batería, energía y registro del
  núcleo. Orden `informe` y botón *Guardar informe* en Ajustes → Sistema.
- **SOMADATA se amplía** en el primer arranque hasta el final del pendrive (como mucho 8 GiB) si es la última partición.
- Entrada de GRUB **«otro PC con teclado inglés (US)»**.

### Arranque desde pendrive USB (x86_64)
- SOMA arranca en un PC real desde un pendrive (probado en el ThinkPad T480s). Instrucciones para Windows, Linux y
  macOS en el README.

### Escritorio
- **Animación al minimizar**: la ventana se desintegra en un mosaico y vuela en espiral hasta su sitio en la órbita (223).
- Órbita estable de las ventanas minimizadas, nombres al pasar el ratón y animación al cerrar en el agujero negro (206, 208).
- Iconos y gadget del reloj arrastrables, con la disposición guardada en `/etc/escritorio.conf` (`escritorio reiniciar`
  vuelve a la de fábrica) (208).
- **Cuadrícula virtual**: al soltar un icono se alinea a la celda más cercana; si está ocupada, intercambia el sitio (218).
- Botones de **Apagar** y **Reiniciar** rediseñados con iconos vectoriales, estados al pasar el ratón y cuenta atrás
  de confirmación (218).
- Iconos vectoriales del sistema (`sysicon`) y Grabadora, Cámara y Captura con aspecto profesional (210).

### Varias ventanas por aplicación
- Notas, Imágenes, Lector PDF, Archivos, Paint y SOMA Studio abren tantas ventanas como se quiera (hasta 6–8 según la
  aplicación), cada una con su documento y su estado (211–217).
- La X minimiza (la ventana orbita con su número), un clic la restaura y arrastrarla al agujero negro la cierra.
- Monitor, Ajustes, Cámara, Grabadora, Captura y Agente siguen siendo de una sola ventana a propósito.

### Rendimiento
- Capa de fondo, cachés de iconos y de contenido de ventanas, borrado y volcado por zonas (207, 209).
- Con varias ventanas abiertas el orbe va fluido y el Monitor del sistema ya no se redibuja sin cambios: en el T480s, de
  40–50 % de CPU en reposo a ~22 % (216).

### Estabilidad
- **Aviso de cambios sin guardar** al cerrar Notas, Paint o Studio en el agujero negro; hay que soltarlo otra vez para
  cerrar sin guardar (219).
- **Prueba de esfuerzo** `escritorio prueba [n]`: abre y cierra cada aplicación n veces y comprueba que la memoria vuelve
  exactamente a su valor y que el heap está íntegro (220).
- **Rescate de aplicaciones**: si una aplicación hace un acceso a memoria no válido (u otra excepción de CPU) o se queda
  10 s sin soltar el procesador, se cierra su ventana con un aviso y el sistema sigue, en vez de un pánico o un cuelgue
  total (221). Pruebas: `escritorio fallo memoria`, `escritorio fallo cuelgue`.
- Ya existían y siguen activos: guardado atómico con diario y CRC en SOMAFS02, decodificadores de imagen y PDF en
  ring 3 con fuzzing (ASan/UBSan), contención de fallos del motor del navegador y vigilante del núcleo.

### Limitaciones conocidas
- Contención, no aislamiento: una aplicación averiada puede haber dañado memoria del núcleo antes de fallar.
- El rescate solo existe en x86_64 (en la Raspberry Pi 5 un fallo de una aplicación sigue siendo un pánico).
- El orbe animado gasta ~20 % de un núcleo en el T480s con una ventana abierta.
