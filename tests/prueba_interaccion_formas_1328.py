#!/usr/bin/env python3
"""SOMA_1328_INTERACCION: en QEMU, lo que se hace con una pagina (casillas, barra deslizante, texto editable, formularios, seleccionar, copiar y pegar, marcos, menus, ventanas de dentro de la
pagina, avisos, arrastrar, anclas, botones escalados), con la pagina sola y con otra pestana que no para de trabajar; escribir deprisa en una pagina lenta y cambiar de pestana con un aviso abierto.
    make ARCH=x86_64 && python3 tests/prueba_interaccion_formas_1328.py [carpeta de capturas]"""
import sys, time
import nav_qemu as q, prueba_interaccion_1328 as T
FOTOS = sys.argv[1] if len(sys.argv) > 1 else "/tmp"
CAB='<!doctype html><meta charset=utf-8><title>%s</title><style>body{margin:0;font:16px sans-serif}.a{position:absolute}</style>'
PAG={
'Formas':CAB%'Formas'+'''<div style="height:3000px;position:relative"><div id=fija style="position:fixed;left:0;top:0;width:100%;height:40px;background:#ddd"><button id=bf style="position:absolute;left:10px;top:8px;width:80px;height:24px">fijo</button></div>
<label class=a style="left:10px;top:60px" id=lab><input type=checkbox id=chk> marcar</label><input class=a type=range id=ran min=0 max=100 value=0 style="left:200px;top:60px;width:200px;margin:0">
<div class=a contenteditable id=edi style="left:450px;top:55px;width:200px;height:40px;border:1px solid">uno dos tres</div>
<form class=a style="left:700px;top:60px" onsubmit="di({t:'envio',v:cual.value});return false"><input id=cual name=cual style="width:120px;margin:0"></form>
<p class=a id=par style="left:10px;top:100px;margin:0">palabra1 palabra2 palabra3 palabra4</p>
<iframe class=a id=marco src=/Marco style="left:10px;top:150px;width:300px;height:120px;border:0"></iframe>
<div class=a id=menu style="left:350px;top:150px;width:100px;height:30px;background:#cde"><style>#sub{display:none}#menu:hover #sub{display:block}</style>menu<div id=sub style="position:absolute;left:0;top:30px;width:100px;height:30px;background:#fc9">opcion</div></div>
<button class=a id=bmod style="left:500px;top:150px;width:80px;height:24px" onclick="modal.style.display='block'">modal</button><input class=a type=number id=num value=5 style="left:600px;top:150px;width:80px;margin:0"><details class=a id=det style="left:720px;top:150px"><summary id=sum>mas</summary>dentro</details>
<button class=a id=bale style="left:850px;top:150px;width:80px;height:24px" onclick="di({t:'dicho',r:confirm('seguro')})">aviso</button><div class=a id=arr draggable=true style="left:10px;top:300px;width:80px;height:40px;background:#aaf">arrastra</div><div class=a id=des ondragover="event.preventDefault()" ondrop="event.preventDefault();di({t:'soltado'})" style="left:200px;top:300px;width:120px;height:60px;background:#afa">aqui</div>
<div class=a style="left:400px;top:300px;width:200px;height:100px;transform:scale(1.5) rotate(0deg);transform-origin:0 0;background:#eee"><button id=btr style="position:absolute;left:20px;top:20px;width:80px;height:24px">girado</button></div>
<a class=a id=anc href="#abajo" style="left:800px;top:300px">al fondo</a><div class=a id=abajo style="left:0;top:2000px">fondo</div>
<div id=modal style="display:none;position:fixed;inset:0;background:rgba(0,0,0,.5);z-index:9"><div class=a style="left:300px;top:200px;width:300px;height:200px;background:#fff"><input id=mcam style="position:absolute;left:20px;top:20px;width:150px;margin:0"><button id=mcie style="position:absolute;left:20px;top:80px;width:80px;height:24px" onclick="modal.style.display='none'">cerrar</button></div></div></div>'''+q.MANDO,
'Marco':CAB%'Marco'+'<input id=mi style="position:absolute;left:10px;top:10px;width:150px;margin:0"><button id=mb style="position:absolute;left:10px;top:50px;width:80px;height:24px">dentro</button>'+q.MANDO,
'Ocupada':CAB%'Ocupada'+'<p>ocupada</p><canvas id=c width=800 height=400></canvas><script>var x=c.getContext("2d");function f(){for(var i=0;i<200;i++){x.fillStyle="hsl("+Math.random()*360+",50%,50%)";x.fillRect(Math.random()*800,Math.random()*400,40,40)}requestAnimationFrame(f)}f();setInterval(function(){var t=Date.now();while(Date.now()-t<60);},80);setInterval(function(){for(var i=0;i<50;i++){var d=document.createElement("p");d.textContent="mas "+i;document.body.appendChild(d)}if(document.body.children.length>2000)document.body.innerHTML=""},500)</script>'+q.MANDO,
'Pesada':CAB%'Pesada'+'<input id=campo style="position:absolute;left:5px;top:5px;width:400px;margin:0"><button id=bot style="position:absolute;left:450px;top:5px;width:80px;height:24px">boton</button><div id=l style="margin-top:50px"></div><script>campo.addEventListener("input",function(){var t=Date.now();while(Date.now()-t<120);l.innerHTML="";for(var i=0;i<300;i++){var d=document.createElement("div");d.textContent=campo.value+i;l.appendChild(d)}})</script>'+q.MANDO,
}
def pag(r,b):
    n=r.strip('/').split('?')[0]; return ('text/html',PAG[n]) if n in PAG else T.pag(r,b)
ck=T.ck
n=q.Nav(pag,ordenes=["@9000","navegador BASE/Formas"]); P=lambda x,y:(621+x,250+y); F='Formas'
pest=lambda i,k: 631+int(min(206,1130//k)*(i+0.4))
def clic(pg,x,y,quien,que,b=1,t='click'):
    for _ in range(2):
        d=len(n.ev); n.clic(*P(x,y),b); e=n.espera(pg,t,d,6)
        if not e or abs(e['x']-x)<=30: break
        n.raton=None
    return ck(e and e['id']==quien,que,e,[(z['n'],z['t'],z.get('id'),z.get('x'),z.get('y')) for z in n.ev[d:]][:8])
def visible(pg,s=12): return n.hasta(lambda:n.js(pg,'document.visibilityState',4)=='visible',s)
def abre(r):
    d=len(n.ev); n.tecla('ctrl-t'); time.sleep(1.5); n.tecla('ctrl-l'); n.escribe('10.0.2.2:%d/%s'%(n.puerto,r)); n.tecla('ret'); return ck(n.espera(r,'lista',d,25),'abre '+r)
def foto(x): n.foto('%s/formas_%s.ppm'%(FOTOS,x))
def formas(et):
    global n
    n.js(F,"modal.style.display='none';chk.checked=false;ran.value=0;edi.textContent='uno dos tres';cual.value='';num.value=5;det.open=false;getSelection().removeAllRanges();scrollTo(0,0)")
    time.sleep(.5)
    clic(F,50,20,'bf',et+'boton fijo'); clic(F,60,70,'lab',et+'etiqueta') ; ck(n.js(F,'chk.checked') is True,et+'la etiqueta marca la casilla')
    n.ir(*P(210,68)); n.boton(1); n.ir(*P(300,68)); n.ir(*P(330,68)); n.boton(0); time.sleep(.5); v=int(n.js(F,'ran.value')); ck(50<v<80,et+'barra deslizante arrastrada',v)
    clic(F,640,85,'edi',et+'clic en editable'); n.tecla('end'); n.escribe(' ab'); time.sleep(.8); ck(n.js(F,'edi.textContent')=='uno dos tres ab',et+'escribir en editable',n.js(F,'edi.textContent'))
    clic(F,750,70,'cual',et+'campo del formulario'); n.escribe('zz'); d=len(n.ev); n.tecla('ret'); e=n.espera(F,'envio',d,5); ck(e and e['v']=='zz',et+'Intro envia',e)
    x=n.js(F,"(function(){var r=document.createRange();r.setStart(par.firstChild,9);r.setEnd(par.firstChild,17);var b=r.getBoundingClientRect();return Math.round(b.left+b.width/2)})()")
    n.ir(*P(x,110)); n.boton(1);n.boton(0);n.boton(1);n.boton(0); time.sleep(.6); ck(str(n.js(F,'getSelection().toString()')).strip()=='palabra2',et+'doble clic selecciona la palabra',n.js(F,'getSelection().toString()'))
    n.ir(*P(12,110)); n.boton(1); n.ir(*P(150,110)); n.ir(*P(400,112)); n.boton(0); time.sleep(.6); ck(n.js(F,'getSelection().toString()')=='palabra1 palabra2 palabra3 palabra4',et+'arrastrar selecciona',n.js(F,'getSelection().toString()'))
    n.tecla('ctrl-c'); time.sleep(.5); clic(F,750,70,'cual',et+'campo otra vez'); n.tecla('ctrl-a'); n.tecla('ctrl-v'); time.sleep(.7); ck('palabra4' in str(n.js(F,'cual.value')),et+'copiar y pegar',n.js(F,'cual.value'))
    d=len(n.ev); n.clic(*P(60,170)); e=n.espera('Marco','click',d,6); ck(e and e['id']=='mi' and e['x']==50,et+'clic en el marco',e); v=n.js('Marco','mi.value'); n.escribe('ma'); time.sleep(.6); ck(n.js('Marco','mi.value')==v+'ma',et+'escribir en el marco',n.js('Marco','mi.value'))
    d=len(n.ev); n.clic(*P(60,212)); e=n.espera('Marco','click',d,6); ck(e and e['id']=='mb',et+'boton del marco',e)
    n.ir(*P(400,165)); time.sleep(.6); ck(n.js(F,"getComputedStyle(sub).display")=='block',et+'menu al pasar'); clic(F,400,195,'sub',et+'opcion del menu')
    n.ir(*P(700,250)); time.sleep(.6); ck(n.js(F,"getComputedStyle(sub).display")=='none',et+'y se cierra')
    clic(F,540,162,'bmod',et+'abrir modal'); time.sleep(.4); clic(F,380,232,'mcam',et+'campo del modal'); n.js(F,'mcam.value=""'); n.escribe('mm'); time.sleep(.6); ck(n.js(F,'mcam.value')=='mm',et+'escribir en el modal',n.js(F,'mcam.value')); clic(F,360,292,'mcie',et+'cerrar modal'); 
    clic(F,620,160,'num',et+'campo numero'); n.tecla('up'); time.sleep(.5); ck(n.js(F,'num.value')=='6',et+'flecha arriba',n.js(F,'num.value'))
    clic(F,740,160,'sum',et+'details'); ck(n.js(F,'det.open') is True,et+'se abre')
    d=len(n.ev); n.clic(*P(890,162)); time.sleep(1.5); foto(et.strip()+'aviso'); n.tecla('ret'); e=n.espera(F,'dicho',d,6); ck(e and e['r'] is True,et+'aviso aceptado con Intro',e)
    d=len(n.ev); n.ir(*P(50,320)); n.boton(1); n.ir(*P(100,330)); n.ir(*P(250,330)); time.sleep(.3); n.boton(0); ck(n.espera(F,'soltado',d,5),et+'arrastrar y soltar',[(z['t'],z.get('id')) for z in n.ev[d:]][:10])
    clic(F,480,350,'btr',et+'boton escalado')
    n.clic(*P(820,308)); time.sleep(1.2); sy=n.js(F,'scrollY'); ck(sy>1500,et+'ancla',sy); clic(F,50,20,'bf',et+'boton fijo, desplazada'); n.js(F,'scrollTo(0,0)')
try:
    n.espera(F,'lista',s=120); time.sleep(3)
    formas('sola: ')
    abre('A'); abre('Ocupada'); time.sleep(3)
    n.tecla('ctrl-1'); t=time.time(); ck(visible(F),'de vuelta con una ocupada detras (%.1f s)'%(time.time()-t)); formas('con otra ocupada: ')
    # rapidez de escritura
    abre('Pesada'); time.sleep(1); clic('Pesada',50,15,'campo','campo'); t='elveloz murcielago hindu comia'; [n.mando('sendkey %s 30'%('spc' if c==' ' else c)) or time.sleep(.05) for c in t]; r=n.hasta(lambda:n.js('Pesada','campo.value',5)==t,20); ck(r,'escribir deprisa en una pagina lenta',n.js('Pesada','campo.value'))
    # dialogo abierto y cambiar de pestana
    n.tecla('ctrl-1'); visible(F); n.clic(*P(890,162)); time.sleep(1.5); n.tecla('ctrl-2'); t=time.time(); ck(visible('A'),'irse con un aviso abierto (%.1f s)'%(time.time()-t)); foto('sin_aviso'); clic('A',340,17,'bot','A: clic'); n.tecla('ctrl-1'); ck(visible(F),'volver'); foto('con_aviso'); clic(F,50,20,'bf','boton fijo')
    # zoom
    n.mando('sendkey ctrl-kp_add'); time.sleep(1.5); z=n.js(F,'[innerWidth,devicePixelRatio]'); foto('zoom')
    r=n.js(F,"(function(){var b=bmod.getBoundingClientRect();return[b.left+b.width/2,b.top+b.height/2]})()"); k=1266/z[0]; d=len(n.ev); n.clic(*P(int(r[0]*k),int(r[1]*k))); e=n.espera(F,'click',d,5); ck(e and e['id']=='bmod','clic con zoom',e,r,k); n.tecla('ctrl-0'); time.sleep(1)
    ck('PANIC' not in n.consola() and 'ha terminado' not in n.consola(),'sin caidas',n.consola()[-500:])
finally: n.fin()
print('prueba_interaccion_formas_1328: %s' % ('TODO BIEN' if not T.malos else '%d mal' % T.malos)); sys.exit(1 if T.malos else 0)
