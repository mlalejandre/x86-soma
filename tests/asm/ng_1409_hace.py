#!/usr/bin/env python3
"""SOMA_1409_NEOSCRIPT: hace tests/ng_ns_1409.h. Programas de NeoScript al azar con lo que tiene que salir, calculado aqui con las reglas del lenguaje
(sin mirar el compilador), y tests/asm/ng_1409.ns, que pasa por todo.   python3 tests/asm/ng_1409_hace.py [cuantos [desde]]
Con  --busca EJECUTABLE desde hasta  prueba otros muchos: EJECUTABLE lee un .ns y escribe lo que sale, una cifra por linea."""
import os, random, subprocess, sys
W={'u8':(8,0),'i8':(8,1),'u16':(16,0),'i16':(16,1),'u32':(32,0),'i32':(32,1),'fix':(32,1),'bool':(8,0)}
def aj(v,t):
    if t=='lit': return v
    if t=='bool': return int(v!=0)
    b,s=W[t]; v&=(1<<b)-1
    return v-(1<<b) if s and v>>(b-1) else v
def tam(t): return 2 if t=='lit' else W[t][0]//8
def sig(t): return t=='lit' or W[t][1]==1
def cabe(v,t): return aj(v,t)==v
def tlit(v): return 'i16' if -32768<=v<32768 else 'u16' if 0<=v<65536 else 'i32' if v<2**31 else 'u32'
def it(n,s): return {1:('u8','i8'),2:('u16','i16'),4:('u32','i32')}[n][int(bool(s))]
def comun(a,b):
    if a=='fix' or b=='fix': return 'fix'
    ta,tb=max(2,tam(a)),max(2,tam(b)); sa=sig(a) or tam(a)<2; sb=sig(b) or tam(b)<2
    if ta==tb:
        if sa==sb: return it(ta,sa)
        if (tam(a)<2 and a!='i8') or (tam(b)<2 and b!='i8'): return it(ta, sb if tam(a)<2 else sa)
        return 'i32'
    return it(4, sig(a) or sig(b))
def conv(v,s,t):
    if t=='fix' and s=='lit' and not cabe(v,'i16'): raise Bad
    if t==s: return v
    if t=='bool': return int(v!=0)
    if t=='fix':
        if s=='lit': return aj(v*65536,'fix')
        if tam(s)==4: v=aj(v,'i16')
        return aj(v*65536,'fix')
    return aj(v,t)
class E:
    def __init__(s,x,t,f,lit=None): s.x,s.t,s.f,s.lit=x,t,f,lit
def flit(a,b):
    if a.t=='lit' and b.t!='lit': b2=b; a=E(a.x,a.t,a.f,a.lit); t=b.t if b.t!='bool' else 'u8'; a.t=t if b.t!='fix' and cabe(a.lit,t) else tlit(a.lit) if b.t!='fix' else 'lit'; return a,b
    if b.t=='lit' and a.t!='lit': y,x=flit(b,a); return x,y
    return a,b
class Bad(Exception): pass
def bin_(op,a,b):
    x='(%s %s %s)'%(a.x,op,b.x)
    if a.lit is not None and b.lit is not None: raise Bad
    f,g=a.f,b.f; ta,tb=a.t,b.t
    if op in('<<','>>'):
        if b.lit is None or not 0<=b.lit<=31: raise Bad
        if ta=='fix': t='fix'
        elif ta=='lit': raise Bad
        elif tam(ta)<2 and op=='<<': t='i16' if ta=='i8' else 'u16'
        else: t='u8' if ta=='bool' else ta
        k=b.lit
        return E(x,t,(lambda s:aj(conv(f(s),ta,t)<<k,t)) if op=='<<' else (lambda s:aj(conv(f(s),ta,t)>>k,t)))
    if ta=='fix' or tb=='fix':
        if any(z.lit is not None and not cabe(z.lit,'i16') for z in(a,b)): raise Bad
        if op in('&','|','^','//','%'): raise Bad
        if op in('*','/'):
            if op=='*' and ta!='fix': return E(x,'fix',bin_('*',b,a).f)
            if ta=='fix' and tb!='fix':
                if tb=='lit':
                    if not cabe(b.lit,'i16'): raise Bad
                    q=lambda s:b.lit; frac=0
                elif tb=='u16': q=None
                else: q=lambda s:conv(g(s),tb,'i16')
                if q:
                    if op=='*': return E(x,'fix',lambda s:aj(f(s)*q(s),'fix'))
                    def dv(s):
                        n,d=f(s),q(s)
                        if b.lit is not None and b.lit>0 and b.lit&(b.lit-1)==0: return aj(n//d,'fix')
                        if d==0: raise Bad
                        r=abs(n)//abs(d); return aj(-r if (n<0)!=(d<0) else r,'fix')
                    return E(x,'fix',dv)
            def h(s):
                n,d=conv(f(s),ta,'fix'),conv(g(s),tb,'fix')
                if op=='*':
                    if b.lit is None and tb=='fix' and False: pass
                    r=(abs(n)*abs(d))>>16; return aj(-r if (n<0)!=(d<0) else r,'fix')
                if d==0: raise Bad
                r=(abs(n)<<16)//abs(d)
                if r>=2**32: raise Bad
                return aj(-r if (n<0)!=(d<0) else r,'fix')
            return E(x,'fix',h)
        t='fix'
    else:
        if op=='/': raise Bad
        a,b=flit(a,b); ta,tb=a.t,b.t
        if op in('&','|','^'):
            if tam(ta)==tam(tb) and not sig(ta) and not sig(tb): t=tb if ta=='bool' else ta
            else: t=comun(ta,tb)
            if op=='&' and not sig(ta) and tam(ta)<tam(tb): t=ta
            if op=='&' and not sig(tb) and tam(tb)<tam(ta): t=tb
            if t=='bool' and ta!=tb: t='u8'
            if t=='bool': raise Bad
        elif op in('%','//') and not sig(ta) and not sig(tb) and tam(ta)<4 and tam(tb)<4: t='u16'
        elif op=='*' and not sig(ta) and not sig(tb) and tam(ta)<2 and tam(tb)<2: t='u16'
        else:
            t=comun(ta,tb)
            if op=='*' and tam(t)==2: t=it(4,sig(t))
    def h(s):
        n,d=conv(f(s),ta,t),conv(g(s),tb,t)
        if op in('//','%') and d==0: raise Bad
        if op in('//','%') and d==-1 and n==-2**31: raise Bad
        return aj({'+':lambda:n+d,'-':lambda:n-d,'*':lambda:n*d,'&':lambda:n&d,'|':lambda:n|d,'^':lambda:n^d,'//':lambda:n//d,'%':lambda:n%d}[op](),t)
    return E(x,t,h)
CM={'==':lambda a,b:a==b,'!=':lambda a,b:a!=b,'<':lambda a,b:a<b,'>':lambda a,b:a>b,'<=':lambda a,b:a<=b,'>=':lambda a,b:a>=b}
def cmp_(op,a,b):
    if a.lit is not None and b.lit is not None: raise Bad
    x='(%s %s %s)'%(a.x,op,b.x)
    if a.t=='fix' or b.t=='fix':
        for z in(a,b):
            if z.lit is not None and not cabe(z.lit,'i16'): raise Bad
        t='fix'
    else:
        a,b=flit(a,b); t=a.t if a.t==b.t else comun(a.t,b.t)
    return E(x,'bool',lambda s:int(CM[op](conv(a.f(s),a.t,t),conv(b.f(s),b.t,t))))
TR=False; LOG=[]
TODO=[11210,11,12,10,46341,79,97,100,123456,180224,8,8,5,9,18,10,235,228,27,1000,3628800,142,77,12,4,1,4,0,57922,52,27,1414,208,20224,6,-1239,0]
def traza(ind,out,x,t,g,f):
    if not TR: return f
    y='l0t' ; out.append('    '*ind+'OUT = '+('bits(%s)'%x if t=='fix' else 'i32(%s)'%x)); n=len(out)-1
    def h(q): 
        f(q); LOG.append((n,aj(g(q),'i32')))
    return h
class G:
    def __init__(s,r): s.r=r; s.v=[]; s.n=0
    def lit(s):
        r=s.r; v=r.choice([0,1,2,3,4,7,8,10,16,31,100,127,128,200,255,256,300,1000,32767,32768,40000,65535,70000,-1,-2,-5,-100,-129,-300,r.randrange(-40000,70000)])
        return E(str(v) if v>=0 else '(%d)'%v,'lit',lambda q:v,v)
    def flitn(s):
        v=s.r.choice([0,1,3,5,-1,-3,20])*65536+s.r.choice([0,32768,16384,49152]); import fractions
        x=repr(abs(v)/65536); x='(-%s)'%x if v<0 else x
        return E(x,'fix',lambda q:v,None)
    def ex(s,d):
        r=s.r
        if d<=0 or r.random()<.15:
            k=r.random()
            if k<.2: return s.lit()
            if k<.25: return s.flitn()
            return s.var(d)
        k=r.random()
        try:
            if k<.62: return bin_(r.choice(['+','+','-','-','*','&','|','^','<<','>>','//','%','/']),s.ex(d-1),s.lit() if r.random()<.35 else s.ex(d-1))
            if k<.70: return cmp_(r.choice(list(CM)),s.ex(d-1),s.ex(d-1))
            if k<.76:
                a=s.ex(d-1); 
                if a.lit is not None: raise Bad
                t='i16' if tam(a.t)<2 and a.t!='bool' else 'u8' if a.t=='bool' else 'i32' if a.t in('u16','u32') else a.t
                if a.t=='bool': t='i16'
                return E('(-%s)'%a.x,t,lambda q:aj(-conv(a.f(q),a.t,t),t))
            if k<.86:
                t=r.choice(['u8','i8','u16','i16','u32','i32','fix']); a=s.ex(d-1)
                if a.lit is not None: raise Bad
                if a.t=='fix' and t!='fix':
                    return E('%s(%s)'%(t,a.x),t,lambda q:conv(aj(a.f(q)>>16,'i16'),'i16',t))
                return E('%s(%s)'%(t,a.x),t,lambda q:conv(a.f(q),a.t,t))
            if k<.93:
                c=s.cond(d-1); a,b=s.ex(d-1),s.ex(d-1)
                if a.lit is not None or b.lit is not None: raise Bad
                t='fix' if 'fix' in(a.t,b.t) else a.t if a.t==b.t else comun(a.t,b.t)
                return E('(%s if %s else %s)'%(a.x,c.x,b.x),t,lambda q:conv(a.f(q),a.t,t) if c.f(q) else conv(b.f(q),b.t,t))
            a,b=s.ex(d-1),s.ex(d-1); m=r.choice(['min','max'])
            if a.lit is not None or b.lit is not None: raise Bad
            t='fix' if 'fix' in(a.t,b.t) else a.t if a.t==b.t else comun(a.t,b.t); fn=min if m=='min' else max
            return E('%s(%s, %s)'%(m,a.x,b.x),t,lambda q:fn(conv(a.f(q),a.t,t),conv(b.f(q),b.t,t)))
        except Bad: return s.ex(d-1)
    def cond(s,d):
        for _ in range(20):
            try:
                k=s.r.random()
                if k<.6 or d<=0: return cmp_(s.r.choice(list(CM)),s.ex(d-1),s.ex(d-1))
                a,b=s.cond(d-1),s.cond(d-1)
                if k<.75: return E('(%s and %s)'%(a.x,b.x),'bool',lambda q:int(bool(a.f(q) and b.f(q))))
                if k<.9: return E('(%s or %s)'%(a.x,b.x),'bool',lambda q:int(bool(a.f(q) or b.f(q))))
                return E('(not %s)'%a.x,'bool',lambda q:int(not a.f(q)))
            except Bad: pass
        v=s.var(0); return E('(%s != 0)'%v.x,'bool',lambda q:int(v.f(q)!=0))
    def idx(s,d):
        a=s.ex(d-1)
        for _ in range(9):
            if a.t!='fix' and a.lit is None: break
            a=s.var(0)
        if a.t=='fix' or a.lit is not None: return E('3','i16',lambda q:3)
        return E('(%s & 7)'%a.x,'u8',lambda q:a.f(q)&7)
    def var(s,d):
        r=s.r; k=r.random()
        if k<.2 and d>0:
            i=s.idx(d); n,t=r.choice(s.arr); return E('%s[%s]'%(n,i.x),t,lambda q:q[n][i.f(q)])
        if k<.35 and d>0:
            i=s.idx(d); c,t=r.choice(s.cam); return E('es[%s].%s'%(i.x,c),t,lambda q:q['es'][i.f(q)][c])
        if k<.42 and s.fun and d>0:
            f=r.choice(s.fun); a=[s.ex(d-1) for _ in f[1]]
            if all(x.lit is None or (t!='fix' and cabe(x.lit,t)) for x,t in zip(a,f[1])) and all(not(x.t=='fix' and t!='fix') for x,t in zip(a,f[1])):
                def ll(q):
                    q2=dict(q); q2.update({('p%d_%s'%(i,f[0])):conv(x.f(q),x.t,t) for i,(x,t) in enumerate(zip(a,f[1]))}); return f[3](q2)
                return E('%s(%s)'%(f[0],', '.join(x.x for x in a)),f[2],ll)
        n,t=r.choice(s.v); return E(n,t,lambda q:q[n])
    def asig(s,d,ind,out,q0):
        r=s.r; e=s.ex(d); k=r.random(); 
        if k<.55: n,t=r.choice([v for v in s.v if v[0] not in s.fijas]); x=n; p=lambda q,v:q.__setitem__(n,v); g=lambda q:q[n]; ix=None
        elif k<.8: i=s.idx(1); n,t=r.choice(s.arr); x='%s[%s]'%(n,i.x); p=lambda q,v:q[n].__setitem__(i.f(q),v); g=lambda q:q[n][i.f(q)]
        else: i=s.idx(1); n,t=r.choice(s.cam); x='es[%s].%s'%(i.x,n); p=lambda q,v:q['es'][i.f(q)].__setitem__(n,v); g=lambda q:q['es'][i.f(q)][n]
        if '(' in x and any(f[0]+'(' in x for f in s.fun): return lambda q:None
        if e.t=='fix' and t!='fix': e=E('int(%s)'%e.x,'i16',(lambda f:lambda q:aj(f(q)>>16,'i16'))(e.f))
        if e.lit is not None and (not cabe(e.lit,'i16') if t=='fix' else not(-(1<<(W[t][0]-1))<=e.lit<(1<<W[t][0]))): return lambda q:None
        if r.random()<.35:
            op=r.choice(['+','-','*','&','|','^','//','<<','>>'])
            if op in('<<','>>'): kk=r.randrange(1,17); e=E(str(kk),'lit',lambda q:kk,kk)
            try: z=bin_(op,E(x,t,g),e)
            except Bad: return lambda q:None
            if z.t=='fix' and t!='fix': return lambda q:None
            if op in '+-&|^' and e.lit is not None and t=='fix' and op not in '+-': return lambda q:None
            out.append('    '*ind+'%s %s= %s'%(x,op,e.x)); 
            return traza(ind,out,x,t,g,lambda q:p(q,conv(z.f(q),z.t,t)))
        out.append('    '*ind+'%s = %s'%(x,e.x)); return traza(ind,out,x,t,g,lambda q:p(q,conv(e.f(q),e.t,t)))
    def blo(s,n,ind,out,d):
        l=[]
        for _ in range(n):
            k=s.r.random()
            if k<.15 and ind<4:
                c=s.cond(2); out.append('    '*ind+'if %s:'%c.x); a=s.blo2(2,ind+1,out,d); b=None
                if s.r.random()<.5: out.append('    '*ind+'else:'); b=s.blo2(2,ind+1,out,d)
                l.append((lambda c,a,b:lambda q:a(q) if c.f(q) else b(q) if b else None)(c,a,b))
            elif k<.28 and ind<4:
                s.n+=1; i='i%d'%s.n; a,b,p=s.r.randrange(0,9),s.r.randrange(0,9),s.r.choice([1,1,2,-1]); out.append('    '*ind+'for %s in range(%d, %d, %d):'%(i,a,b,p))
                rg=range(a,b,p)
                s.v.append((i,'i16')); s.fijas.add(i); c=s.blo2(2,ind+1,out,d); s.v.remove((i,'i16'))
                def lz(q,rg=rg,c=c,i=i):
                    for z in rg: q[i]=z; c(q)
                l.append(lz)
            else: l.append(s.asig(d,ind,out,None))
        def h(q):
            for f in l: f(q)
        return h
    def blo2(s,n,ind,out,d): out.append('    '*ind+'pass'); return s.blo(n,ind,out,d)
def prog(seed):
    r=random.Random(seed); g=G(r); T=['u8','i8','u16','i16','u32','i32','fix']; o=['OUT: i32 at 0xF00000']; q={}
    g.arr=[]; g.cam=[]; g.fun=[]; g.fijas=set(); V=[]
    for i in range(3): t=r.choice(T); n='g%d'%i; V.append((n,t))
    def val(t): return aj(r.choice([0,1,-1,r.getrandbits(32),r.randrange(-300,300)*(65536 if t=='fix' else 1)]),t)
    ini={}
    for n,t in V: ini[n]=val(t); o.append('%s: %s = %s'%(n,t,'de_bits(%d)'%ini[n] if t=='fix' else ini[n]))
    for i in range(2): t=r.choice(T); n='t%d'%i; g.arr.append((n,t)); ini[n]=[val(t) for _ in range(8)]; o.append('%s: %s[8] = [%s]'%(n,t,', '.join('de_bits(%d)'%v if t=='fix' else str(v) for v in ini[n])))
    o.append('struct Es:'); 
    for i in range(r.randrange(2,6)): t=r.choice(T); g.cam.append(('c%d'%i,t)); o.append('    c%d: %s'%(i,t))
    o.append('es: Es[8]'); ini['es']=[{c:0 for c,_ in g.cam} for _ in range(8)]
    for k in range(3):
        n=r.randrange(1,6); ps=[r.choice(T) for _ in range(n)]; rt=r.choice(T); f='f%d'%k; g.v=[('p%d_%s'%(i,f),t) for i,t in enumerate(ps)]+V
        e=g.ex(3)
        if e.t=='fix' and rt!='fix': e=E('int(%s)'%e.x,'i16',(lambda z:lambda q:aj(z(q)>>16,'i16'))(e.f))
        if e.lit is not None: e=g.var(0); rt=e.t
        if r.random()<.5: o.append('@inline')
        o.append('def %s(%s) -> %s:'%(f,', '.join('p%d_%s: %s'%(i,f,t) for i,t in enumerate(ps)),rt)); o.append('    return '+e.x)
        g.fun.append((f,ps,rt,(lambda e,rt:lambda q:conv(e.f(q),e.t,rt))(e,rt)))
    o.append('def principal():'); g.v=list(V)
    L=[]
    for i in range(r.randrange(2,9)): t=r.choice(T); n='l%d'%i; L.append((n,t)); v=val(t); ini[n]=v; o.append('    %s: %s = %s'%(n,t,'de_bits(%d)'%v if t=='fix' else v))
    g.v+=L; h=g.blo(r.randrange(3,9),1,o,3)
    for n,t in V+L: o.append('    OUT = %s'%('bits(%s)'%n if t=='fix' else 'i32(%s)'%n))
    for n,t in g.arr: o+=['    for k in range(8):','        OUT = %s'%('bits(%s[k])'%n if t=='fix' else 'i32(%s[k])'%n)]
    for c,t in g.cam: o+=['    for e in es:','        OUT = %s'%('bits(e.%s)'%c if t=='fix' else 'i32(e.%s)'%c)]
    q=ini
    try: h(q)
    except Bad: return None
    exp=[aj(q[n],'i32') for n,t in V+L]; 
    for n,t in g.arr: exp+=[aj(v,'i32') for v in q[n]]
    for c,t in g.cam: exp+=[aj(x[c],'i32') for x in q['es']]
    return '\n'.join(o)+'\n',exp
def corre(exe, a, b):
    mal = 0
    for i in range(a, b):
        p = prog(i)
        if not p: continue
        open('/tmp/ng_1409_azar.ns', 'w').write(p[0]); x = subprocess.run([exe, '/tmp/ng_1409_azar.ns'], capture_output=True, text=True).stdout
        if 'divisi' in x: continue
        if [z for z in x.split('\n') if z] != [str(v) for v in p[1]]: mal += 1; print('MAL', i)
    print(b - a, 'programas,', mal, 'mal'); return mal
if __name__ == '__main__':
    if '--busca' in sys.argv: i = sys.argv.index('--busca'); sys.exit(corre(sys.argv[i + 1], int(sys.argv[i + 2]), int(sys.argv[i + 3])) != 0)
    n, d = (int(sys.argv[1]) if len(sys.argv) > 1 else 30), (int(sys.argv[2]) if len(sys.argv) > 2 else 100000); R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    P = [(open(os.path.join(R, 'asm', 'ng_1409.ns'), encoding='utf-8').read(), TODO)]
    while len(P) <= n:
        p = prog(d); d += 1
        if p and not any('// 0' in l or '% 0' in l for l in p[0].split('\n')): P.append(p)
    c = lambda t: ''.join('"%s\\n"\n' % l.replace('\\', '\\\\').replace('"', '\\"').encode('ascii', 'backslashreplace').decode() for l in t.split('\n') if l)
    o = '/* GENERADO por tests/asm/ng_1409_hace.py: no editar aqui. SOMA_1409_NEOSCRIPT */\n#include <stdint.h>\nstatic const struct { const char *ns; int n; int32_t v[400]; } NS_1409[] = {\n'
    for t, v in P: o += '{ %s, %d, { %s } },\n' % (c(t), len(v), ', '.join('INT32_MIN' if x == -2**31 else str(x) for x in v))
    open(os.path.join(R, 'ng_ns_1409.h'), 'w', encoding='utf-8').write(o + '};\n'); print(len(P), 'programas,', len(o), 'bytes')
