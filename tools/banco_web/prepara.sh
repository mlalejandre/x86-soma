#!/bin/sh
# SOMA_523_NAVEGADOR: banco de pruebas del navegador. Baja de npm las bibliotecas que usan las paginas (no van en el repositorio)
# y genera las paginas largas con imagenes. Necesita npm y python3 con Pillow.
#   sh tools/banco_web/prepara.sh && python3 tools/banco_web/servidor.py 8000
# En SOMA (QEMU):  navegador http://10.0.2.2:8000/sondas.html?n=soma   ->  tools/banco_web/informes.log
# En Chrome:       google-chrome --headless=new --dump-dom "http://127.0.0.1:8000/sondas.html?n=chrome"
set -e
cd "$(dirname "$0")"
T=$(mktemp -d); L=www/lib; mkdir -p $L
( cd $T && for p in react@18.3.1 react-dom@18.3.1 vue@3.4.38 preact@10.23.2 jquery@3.7.1 bootstrap@5.3.3 lodash@4.17.21 chart.js@4.4.4 htm@3.1.1 alpinejs@3.14.1 marked@14.1.2 dayjs@1.11.13 bulma@1.0.2; do npm pack $p --silent >/dev/null; done
  for t in *.tgz; do d=${t%.tgz}; mkdir -p x/$d && tar xzf $t -C x/$d; done )
X=$T/x
cp $X/react-18.3.1/package/umd/react.production.min.js $L/react.js
cp $X/react-dom-18.3.1/package/umd/react-dom.production.min.js $L/react-dom.js
cp $X/vue-3.4.38/package/dist/vue.global.prod.js $L/vue.js
cp $X/preact-10.23.2/package/dist/preact.umd.js $L/preact.js
cp $X/preact-10.23.2/package/hooks/dist/hooks.umd.js $L/preact-hooks.js
cp $X/jquery-3.7.1/package/dist/jquery.min.js $L/jquery.js
cp $X/bootstrap-5.3.3/package/dist/css/bootstrap.min.css $L/bootstrap.css
cp $X/bootstrap-5.3.3/package/dist/js/bootstrap.bundle.min.js $L/bootstrap.js
cp $X/lodash-4.17.21/package/lodash.min.js $L/lodash.js
cp $X/chart.js-4.4.4/package/dist/chart.umd.js $L/chart.js
cp $X/htm-3.1.1/package/dist/htm.umd.js $L/htm.js
cp $X/alpinejs-3.14.1/package/dist/cdn.min.js $L/alpine.js
cp $X/marked-14.1.2/package/marked.min.js $L/marked.js
cp $X/dayjs-1.11.13/package/dayjs.min.js $L/dayjs.js
cp $X/bulma-1.0.2/package/css/bulma.min.css $L/bulma.css
rm -rf $T
python3 genera_largas.py
echo "banco listo en $(pwd)/www"
