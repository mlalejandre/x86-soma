# SOMA_1080_OBS_ARREGLOS - lo que salio de las pruebas en el T480s

Arreglos del Observatorio tras un recorrido real (30 routers Wi-Fi y 54 aparatos Bluetooth oidos).

## La segunda antena fuera de su canal

La Intel 8265, barriendo un canal que no es el suyo, da en la antena B siempre el mismo numero (-79 en 5 GHz, -83 en 2,4):
su suelo de ruido. El nucleo se queda con la antena que mas oye, asi que las senales mas flojas quedaban clavadas en el.
`src/apps/obs_suelo.h` da por suelo un valor de B debil (-75 o menos) que se repite exacto 12 balizas seguidas mientras la
antena A cambia 4 dB o mas, y desde entonces no lo cuenta en ese canal. En la grabacion real descarta esas lecturas en los
canales ajenos y ninguna de las 5096 del canal propio. Las primeras balizas de cada canal aun pasan.

## El paron al terminar el recorrido

Situar a todos se hacia con el cerrojo cogido (627 ms medidos). Ahora lo hace el hilo del servicio sobre una copia
(`paso_fin_recorrido`), como el resto de cuentas largas. La ventana dice "Calculando posiciones" y despues el resultado.

## Decir la verdad sobre los routers

Si el recorrido no situa ningun router no hay anclas. La ventana lo dice y aconseja medir a 5 m o mas, y el informe
distingue entre no haber hecho el recorrido y haberlo hecho sin resultado.

## Foco

Con foco, 15 de cada 16 barridos miran solo lo enfocado (antes 3 de cada 4) y se empieza sin esperar la pausa. El barrido
que este en curso se deja acabar.

## Lo que no arregla

En un recorrido de unos 3 m la senal de los routers cambia muy poco y de forma irregular: el calculo no llega a situarlos
y prefiere no inventar. Hacen falta puntos mas separados. El efecto de estos arreglos en el equipo real esta por medir.
