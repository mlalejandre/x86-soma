# SOMA_1093_VISTOS - los precios que dice el navegador autonomo tienen que haberse visto

SOMA guarda los precios (con su moneda) que salen en cada pagina que mira el modelo: texto, marcos, botones y sus fichas. Cuando el
modelo acaba con `FIN`:

1. si da un precio que no ha salido, se le devuelve una vez con la lista de los que faltan;
2. si insiste, la respuesta llega a la persona con "Ojo: SOMA no ha visto en ninguna pagina: ...".

Se entienden 20,90 EUR, 20.9 euros, 1.234,56 EUR, 1 299 EUR y $80. Valen los que diga el encargo y, con 40 precios vistos o menos, la suma de dos
(precio mas envio). Con mas de 600 distintos no se comprueba. Solo mira precios: un horario o un nombre inventados no los nota, y un
precio visto pero atribuido a otro producto, tampoco.

Ademas, el numero de paso va despues de la historia: el principio de la peticion es igual de un turno a otro y un servidor que guarde lo ya
leido no tiene que releerlo.
