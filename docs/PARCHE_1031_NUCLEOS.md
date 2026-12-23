# Parche 1031: el navegador usa varios núcleos para decodificar fotos y recoger memoria, y pregunta menos al árbol de la página

<!-- SOMA_1031_NUCLEOS -->

Tercer parche de la tanda de velocidad. El motor web tiene un núcleo para él solo desde el 871, pero era uno: con cuatro núcleos libres, tres miraban.

## Qué se reparte y qué no

Primero se midió en qué se va el tiempo de las diez webs grabadas. El JavaScript es entre un tercio y el 85 %, y ese no se puede repartir: un script va detrás de otro y todos tocan la misma página. Lo que sí es independiente:

| Trabajo | Parte del tiempo |
|---|---|
| Decodificar fotos | 1–6 %, 13 % en una tienda al desplazar |
| Recoger memoria | 5–13 %, en pausas de hasta 150 ms |

Las fuentes web y la descompresión no llegan al 1 % cada una: se quedan donde estaban.

## Cómo

**Ayudantes.** `wh_lanza` pide un núcleo al sistema (la llamada 32, la misma que usan la voz, la IA y el reproductor de vídeo) y ejecuta allí una función. Pedirlo cuesta una ida y vuelta al núcleo 0, así que el que acaba espera unos 3 ms por si hay más trabajo antes de irse. Mientras hay alguno, `kmalloc` lleva un cerrojo. Si un ayudante se muere, su cerrojo se suelta, el trabajo se hace en el hilo principal y no se piden más.

**Fotos.** `dl_collect` manda la foto recién bajada a un ayudante y la recoge cuando está. SVG y animaciones siguen en el hilo principal.

**Recogida de memoria.** Con más de 32 MB vivos y trabajo por delante, el marcado pasa a ser entre varios. Cada uno lleva su pila; el que va sobrado deja parte en un fondo común y el que se queda sin nada coge de ahí. Las marcas se ponen con operaciones atómicas. El barrido se reparte por trozos y cada uno hace sus listas de huecos, que al final se juntan. Si algo no cabe o un ayudante falla, el repaso que ya existía vuelve a mirar todo lo marcado.

**Árbol.** Cada elemento lleva un resumen de 32 bits de los nombres de sus atributos (`atm`), y hay un mapa de bits de los `id` que alguna vez se han puesto. Los scripts preguntan sin parar por cosas que no están.

## Medidas

En una máquina con dos núcleos, o sea con un solo ayudante. Tiempo total recogiendo memoria al cargar:

| Web | Un núcleo | Dos |
|---|---:|---:|
| bbc.com | 390 ms | 210 ms |
| elcorteingles.es | 540 ms | 280 ms |
| aemet.es | 115 ms | 64 ms |
| youtube.com | 100 ms | 50 ms |

El T480s tiene cuatro núcleos y llegará a tres ayudantes; ahí no está medido. En la carga completa se nota poco (un 5–8 % en bbc.com): lo que cambia es que las pausas son más cortas.

## Comprobado

- `HL_GC_COMPRUEBA=1` repite en serie cada marcado repartido y compara las marcas bit a bit: cero diferencias en más de 600 recogidas de bbc.com y marca.com, forzadas y con ASan.
- `test_motor_web_959.py` (1031): ocho fotos con y sin ayudantes, iguales píxel a píxel; y una página que crea y suelta árboles, mapas y nodos mientras se recoge con 0, 1 y 3 ayudantes.
- En QEMU con 4 núcleos: elcorteingles.es y bbc.com, con los ayudantes trabajando.
