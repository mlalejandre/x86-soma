#!/usr/bin/env python3
"""SOMA_523_NAVEGADOR: paginas largas del banco: largo.html (400 parrafos y 40 fotos), pesado.html (y un script de 4 s al cargar) y
pesado2.html (cabecera pegajosa y 2 s de script cada 2,3 s, como una portada llena de anuncios)."""
import os, random
from PIL import Image, ImageDraw
W = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'www')
os.makedirs(os.path.join(W, 'img'), exist_ok=True)
random.seed(3)
for i in range(40):
    w, h = random.choice([(1200, 800), (800, 600), (1600, 900), (640, 480)])
    im = Image.new('RGB', (w, h), (random.randint(0, 255), random.randint(0, 255), random.randint(0, 255)))
    d = ImageDraw.Draw(im)
    for k in range(60):
        x = random.randint(0, w); y = random.randint(0, h); r = random.randint(10, 200)
        d.ellipse((x - r, y - r, x + r, y + r), fill=(random.randint(0, 255), random.randint(0, 255), random.randint(0, 255)))
    im.save(os.path.join(W, 'img', 'f%02d.jpg' % i), quality=85)
words = ('el la de que y en un ser se no haber por con su para como estar tener le lo todo pero mas hacer o poder decir este ir otro ese si me ya '
         'ver porque dar cuando muy sin vez mucho saber sobre mi alguno mismo yo tambien hasta ano dos querer entre asi primero desde grande eso ni '
         'nos llegar pasar tiempo ella dia uno bien poco deber entonces poner cosa tanto hombre parecer nuestro tan donde ahora parte despues vida').split()
html = ['<!DOCTYPE html><html><head><meta charset="utf-8"><title>Diario largo</title><link rel="stylesheet" href="lib/bootstrap.css"><style>article p{font-size:18px;line-height:1.6} .tarjeta{display:flex;gap:16px;margin:20px 0} .tarjeta img{width:320px;height:auto;border-radius:8px}</style><script src="_inf.js"></script></head><body><div class="container">',
        '<nav class="navbar bg-body-tertiary"><span class="navbar-brand">Diario de prueba</span></nav><article>']
for i in range(400):
    if i % 10 == 0: html.append('<h2>Seccion %d</h2>' % (i // 10))
    if i % 10 == 5: html.append('<div class="tarjeta"><img src="img/f%02d.jpg" width="320" height="213" alt=""><div><h3>Titular %d</h3><p>%s</p></div></div>' % ((i // 10) % 40, i, ' '.join(random.choice(words) for _ in range(30))))
    html.append('<p>%s.</p>' % ' '.join(random.choice(words) for _ in range(random.randint(40, 90))).capitalize())
fin = '</article></div><script>window.addEventListener("load",function(){informa("load",true,"h="+document.body.scrollHeight)}); var t=0; for(var i=0;i<200000;i++)t+=i%7; document.title="Diario "+t;</script></body></html>'
base = '\n'.join(html) + '\n' + fin
open(os.path.join(W, 'largo.html'), 'w').write(base)
s = base.replace('<script>window.addEventListener("load"', '<script>setTimeout(function(){var t0=Date.now(),x=0;while(Date.now()-t0<4000){x+=Math.sqrt(x+1)} document.title="fin "+Math.round(x)},300);</script><script>window.addEventListener("load"')
open(os.path.join(W, 'pesado.html'), 'w').write(s)
s = base.replace('</style>', 'nav.navbar{position:sticky;top:0;z-index:5}</style>').replace('<script>window.addEventListener("load"', '<script>setInterval(function(){var t0=Date.now(),x=0;while(Date.now()-t0<2000){x+=Math.sqrt(x+1)} document.title="x "+Math.round(x)},2300);</script><script>window.addEventListener("load"')
open(os.path.join(W, 'pesado2.html'), 'w').write(s)
