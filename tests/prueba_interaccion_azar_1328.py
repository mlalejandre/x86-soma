#!/usr/bin/env python3
"""SOMA_1328_INTERACCION: en QEMU, pestanas al azar: abrir, cerrar, cambiar (con el raton, con Control y un numero, varias seguidas), clics, escribir, rueda, paginas que se desplazan solas mientras se
mueve el raton. Despues de cada paso se mira que se ve la que toca, por donde iba y con lo que tenia escrito, y que cada clic cae donde se ha pulsado.
    make ARCH=x86_64 && python3 tests/prueba_interaccion_azar_1328.py [semilla [pasos [x: tambien paginas ocupadas y lentas]]]"""
import random, sys, time
import nav_qemu as q, prueba_interaccion_1328 as T
sem=int(sys.argv[1]) if len(sys.argv)>1 else 1; random.seed(sem); N=int(sys.argv[2]) if len(sys.argv)>2 else 70
ck=T.ck; n=q.Nav(lambda r,b:pag(r,b),ordenes=["@9000","navegador BASE/A"]); P=lambda x,y:(621+x,250+y)
ab=['A']; cur=0; sc={'A':0}; tx={'A':''}; num=0; mal=0
OCUPA='<script>setInterval(function(){var t=Date.now();while(Date.now()-t<70);},90)</script>'
def pag(r,b):
    z=T.pag(r,b); return (z[0],z[1]+OCUPA) if z and r.startswith('/Oc') else z
def pest(i): k=len(ab); w=min(206,1130//k); return 631+int(w*(i+0.35))
def visible(pg,s=12): return n.hasta(lambda:n.js(pg,'document.visibilityState',4)=='visible',s)
def falla(*a):
    global mal; mal+=1; print('  FALLO',*a,flush=True); n.foto('/tmp/azar_%d_%d.ppm'%(sem,mal))
def comprueba(que):
    pg=ab[cur]
    if not visible(pg,30): falla(que,pg,'no se ve',ab,cur); return
    e=n.js(pg,'[Math.round(scrollY),campo.value]')
    if e=='SIN RESPUESTA': falla(que,pg,'no responde'); return
    if e[0]!=sc[pg]: falla(que,pg,'desplazamiento',e[0],'era',sc[pg]); sc[pg]=e[0]
    if e[1]!=tx[pg]: falla(que,pg,'texto',e[1],'era',tx[pg]); tx[pg]=e[1]
try:
    n.espera('A','lista',s=120); time.sleep(3)
    for it in range(N):
        pg=ab[cur]; op=random.choices(['nueva','cambia','cierra','clic','escribe','rueda','salta','mueve','rapido'],[2 if len(ab)<5 else 0,5,1 if len(ab)>2 else 0,6,4,4,4,3,2])[0]
        if op=='nueva':
            num+=1; r=random.choice(['N%d','Oc%d','Lenta%d'] if len(sys.argv)>3 else ['N%d'])%num; d=len(n.ev); n.tecla('ctrl-t'); time.sleep(random.choice([.1,.5,1.5])); n.tecla('ctrl-l'); n.escribe('10.0.2.2:%d/%s'%(n.puerto,r)); n.tecla('ret'); ab.append(r); cur=len(ab)-1; sc[r]=0; tx[r]=''
            
            if r.startswith('Lenta') and random.random()<.7:
                time.sleep(random.choice([.3,1.5])); cur=random.randrange(len(ab)-1); n.tecla('ctrl-%d'%(cur+1)); visible(ab[cur])
            elif not n.espera(r,'lista',d,25): falla('nueva',r,'no carga')
        elif op=='cambia':
            i=random.randrange(len(ab))
            if random.random()<.5: n.clic(pest(i),191)
            else: n.tecla('ctrl-%d'%(i+1))
            cur=i
            if random.random()<.6: n.ir(*P(random.randrange(50,1200),random.randrange(60,700)))
        elif op=='rapido':
            for _ in range(random.randrange(2,6)): n.mando('sendkey ctrl-tab 30'); time.sleep(.06); cur=(cur+1)%len(ab)
            time.sleep(.5)
        elif op=='cierra':
            i=random.randrange(len(ab)); 
            if i!=cur: n.tecla('ctrl-%d'%(i+1)); time.sleep(random.choice([.05,.6]))
            n.tecla('ctrl-w'); v=ab.pop(i); cur=min(i,len(ab)-1); time.sleep(.3)
        elif op=='clic':
            x,y=random.randrange(20,1240),random.randrange(60,760); d=len(n.ev); n.clic(*P(x,y)); e=n.espera(pg,'click',d,6)
            if not e: falla('clic',pg,(x,y),'no llega',[(z['n'],z['t'],z.get('id')) for z in n.ev[d:]][:6])
            else:
                if abs(e['x']-x)>1 or abs(e['y']-y)>1: falla('clic',pg,(x,y),'llega a',(e['x'],e['y'])); n.raton=None
                w=n.js(pg,'(document.elementFromPoint(%d,%d)||{}).id'%(e['x'],e['y']))
                if w!=e['id']: falla('clic',pg,e['id'],'y ahi esta',w)
        elif op=='escribe':
            if sc[pg]: n.js(pg,'scrollTo(0,0)'); sc[pg]=0; time.sleep(random.choice([.05,.5]))
            n.clic(*P(160,15)); n.tecla('end'); t=random.choice(['ab','xyz','q']); n.escribe(t); tx[pg]+=t; time.sleep(.4)
            if n.js(pg,'campo.value')!=tx[pg]: falla('escribe',pg,n.js(pg,'campo.value'),'tenia que ser',tx[pg]); tx[pg]=n.js(pg,'campo.value')
        elif op=='rueda': n.ir(*P(900,random.randrange(100,600))); n.rueda(random.choice([-1,-1,1]),random.randrange(1,5)); time.sleep(1); sc[pg]=n.js(pg,'Math.round(scrollY)')
        elif op=='salta':
            y=random.randrange(0,2000); n.cola.setdefault(pg,[]).append({'js':'setTimeout(function(){scrollTo(0,%d)},%d)'%(y,random.choice([0,150])),'num':-1}); sc[pg]=y
            for _ in range(random.randrange(0,12)): n.mando('mouse_move %d 0'%random.choice([-9,9])); time.sleep(.03)
            n.raton=None; time.sleep(.5)
        elif op=='mueve': n.ir(*P(random.randrange(50,1200),random.randrange(60,700)))
        comprueba('%d %s'%(it,op))
        if mal>12: break
    if 'PANIC' in n.consola() or 'ha terminado' in n.consola(): falla('caida',n.consola()[-600:])
finally: n.fin()
print('semilla',sem,'fallos',mal)
sys.exit(1 if mal else 0)
