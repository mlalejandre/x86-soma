# Parche 1321: cada marco arranca su JavaScript en una cuarta parte menos de tiempo

<!-- SOMA_1321_ARRANQUE -->

Va encima del 1320. El plan está en [NAVEGADOR_JAVASCRIPT.md](NAVEGADOR_JAVASCRIPT.md).

Cada página y cada `<iframe>` ejecuta al nacer los scripts del navegador (830 KB de JavaScript: `web_js_*.js` y el preludio). Es el paso B3 del guion. En una web con muchos anuncios hay diez o veinte marcos.

## Qué cambia

- **Dónde cierra cada función de esos scripts** se busca una vez y se apunta (`pz_casa`): su texto es una constante del programa. El segundo documento ya no lo recorre.
- **Al traducir una función larga de esos scripts** no se leen las de dentro para saber qué variables usan: se da por hecho que todas (`bc_dentro`), que es lo que acababa saliendo.
- No se buscan retornos de carro ni `import` en ellos, ni se cuenta su longitud cada vez.

## Medido

En la máquina de la sesión, tiempo de procesador:

| | Antes | Ahora |
|---|---|---|
| Una página vacía, entera | 35 ms | 30 ms |
| Cada marco, abriendo y cerrando 250 seguidos | 28 ms | 21 ms |

El objetivo del guion eran 15 ms: **no se ha llegado**. Lo que queda está repartido (analizar 7 %, nombres 11 %, ejecutar el preludio), sin nada que pese por sí solo. Lo siguiente sería no ejecutar cada módulo hasta que se use, con el riesgo de cambiar el orden en que unos corrigen a otros.

## Pruebas

Las de siempre: `test_motor_web_959` y las de JavaScript pasan por aquí en cada página.

## Archivos protegidos

Ninguno.
