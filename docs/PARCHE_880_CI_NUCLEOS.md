# Parche 880 — La CI prueba el núcleo propio, con 4 núcleos

<!-- SOMA_880_CI_NUCLEOS -->

Un proceso solo tiene **núcleo propio** (871: su hilo principal en un núcleo secundario y sus llamadas al sistema hechas por el
núcleo 0) cuando hay al menos 4 núcleos. La CI arranca `sbx test` con `-smp 2`, así que ninguna prueba de la CI pasaba por ese
camino. La única prueba que lo cubría (`prueba_nucleo_propio_871.py`) necesita el banco web descargado y no corre en la CI.

## Lo nuevo

- **`sbx test`, con 4 núcleos o más**, repite con el hilo principal en un núcleo propio (`sbx_np_override`, solo pruebas):
  - el proceso lanza hilos de cálculo que llenan memoria nueva (fallos de página del hilo principal y de los hilos, servidos por
    el núcleo 0);
  - quitar una página (878) vacía la TLB del núcleo propio **y** la del hilo de cálculo: dos vaciados, y ninguno lee el marco viejo;
  - una llamada prohibida lo mata (DENIED), el plazo lo para (bucle infinito) y leer memoria del núcleo lo mata (#PF). Las tres
    las tiene que resolver el núcleo 0 desde fuera;
  - los cinco arrancaron de verdad en su núcleo (`usermode_np_lanzados`), lo dejaron libre y la memoria vuelve.
- **Con menos de 4 núcleos** se omite, con un aviso.
- **`make sbx-check-np`** (`sbx_check.py --smp 4 --tests sbx`, unos 25 s) y un paso nuevo en la CI (`.github/workflows/ci.yml`).

## Pruebas

- `make sbx-check-np`: todo bien.
- `sbx_check.py --tests sbx` con 2 núcleos: se omite y lo demás, bien.
- `make ci-nucleo`, `github_check.py` y `make test-rapido`.
