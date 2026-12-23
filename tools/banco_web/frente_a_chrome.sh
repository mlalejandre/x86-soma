#!/bin/sh
# SOMA_1020: la misma pagina en el motor de SOMA y en Chrome (para encontrar que falla en una web). Necesita Chrome y puppeteer-core:
#   mkdir -p /tmp/pw && cd /tmp/pw && npm i puppeteer-core      (o SOMA_PUPPETEER=carpeta con node_modules)
#   sh tools/banco_web/frente_a_chrome.sh foto URL [ms] [alto]        las dos capturas juntas (SOMA a la izquierda) y los errores
#   sh tools/banco_web/frente_a_chrome.sh js URL "expresion" [ms]     lo que da la expresion en cada uno: un texto, o cualquier cosa en JSON
#   sh tools/banco_web/frente_a_chrome.sh estilo URL "elemento" [ms] [padres]    medidas y estilos calculados que difieren, y los de sus padres
# Nada de clics automaticos ni reintentos en webs que piden demostrar que se es una persona: esas las prueba el autor.
set -e; R=$(cd "$(dirname "$0")/../.." && pwd); D=${SOMA_FRENTE:-/tmp/frente}; mkdir -p "$D"; M=$R/build/banco/motor; [ -x "$M" ] || sh "$R/tools/banco_web/motor.sh"
export NODE_PATH="${SOMA_PUPPETEER:-/tmp/pw}/node_modules"; Q=$1; U=$2; export U W=1280 E O
chrome() { timeout 120 node "$R/tools/banco_web/frente_a_chrome.js" || true; }
dos() { timeout 120 "$M" "$U" -t "$T" -e "$1" 2>&1 | grep -av '^[012]	\|^carga' > "$D/soma.txt" || true; E=$1 H=800 chrome 2>&1 | grep -v '^ERR' > "$D/chrome.txt" || true; }
case $Q in
foto) T=${3:-8000}; H=${4:-800}; export T H; timeout 120 "$M" "$U" -t "$T" -h "$H" -o "$D/soma.ppm" > "$D/soma.txt" 2>&1 || echo "el motor ha salido con error"
      grep -a '^2\|^carga' "$D/soma.txt" | cut -c1-230 | sort | uniq -c | sort -rn | head -12; O=$D/chrome.png E=1 chrome | cut -c1-200
      python3 -c "
from PIL import Image
import sys
a=Image.open('$D/soma.ppm'); b=Image.open('$D/chrome.png').convert('RGB'); r=Image.new('RGB',(a.width+b.width+10,max(a.height,b.height)),'red'); r.paste(a,(0,0)); r.paste(b,(a.width+10,0)); r.save('$D/foto.png'); print('$D/foto.png')";;
js) T=${4:-3000}; export T; X="(function(){var v=($3);return typeof v==='string'?v:JSON.stringify(v)})()"; dos "$X"; echo "SOMA:"; cat "$D/soma.txt"; echo "CHROME:"; cat "$D/chrome.txt"; cmp -s "$D/soma.txt" "$D/chrome.txt" && echo IGUAL || true;;
estilo) T=${4:-8000}; export T
      dos "(function(){var e=$3,o=[],n=${5:-4};if(!e)return 'no esta';for(;e&&n--;e=e.parentElement||(e.parentNode&&e.parentNode.host)){var c=getComputedStyle(e),r=e.getBoundingClientRect(),t=e.tagName+'.'+String(e.className).slice(0,30);o.push(t+' CAJA '+[r.x,r.y,r.width,r.height].map(Math.round));'display position flex-grow flex-shrink flex-basis width height min-width max-width min-height max-height margin padding border-top-width box-sizing font-family font-size font-weight line-height white-space overflow-x align-items justify-content gap float text-align color background-color visibility opacity grid-template-columns grid-template-rows grid-column grid-row flex-direction flex-wrap transform top left z-index aspect-ratio object-fit'.split(' ').forEach(function(k){o.push(t+' '+k+': '+c.getPropertyValue(k))})}return o.join('\n')})()"
      diff "$D/soma.txt" "$D/chrome.txt" | grep '^[<>]' || echo IGUAL;;
*) sed -n 2,8p "$0"; exit 2;;
esac
