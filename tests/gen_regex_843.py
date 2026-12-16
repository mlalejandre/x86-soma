#!/usr/bin/env python3
# SOMA_843_REGEX_RAPIDO: genera 4000 casos de expresiones regulares al azar (anclas, clases, grupos, alternativas, repeticiones,
# mirar delante/detras, referencias atras, banderas i/m/g/y/s/u) sobre textos al azar con ASCII, acentos y saltos de linea; Node
# (V8) calcula exec, el recorrido con /g y replace, y se guarda en tests/regex_843_casos.h. test_regex_843.c compara SOMA.
import json, os, random, subprocess, sys
AQUI = os.path.dirname(os.path.abspath(__file__))
R = random.Random(843)
ATOM = ['a', 'b', 'c', 'x', 'á', 'é', 'Ñ', '.', '\\d', '\\w', '\\s', '\\D', '\\W', '[a-c]', '[^ab]', '[xé0-9]', '[A-Z]', '\\n', ' ', 'k', 'S', '\\.', '-']
def atom(d):
    r = R.random()
    if d < 3 and r < 0.18: return '(' + alt(d + 1) + ')'
    if d < 3 and r < 0.25: return '(?:' + alt(d + 1) + ')'
    if d < 3 and r < 0.28: return '(?=' + alt(d + 1) + ')'
    if d < 3 and r < 0.30: return '(?!' + alt(d + 1) + ')'
    if d < 3 and r < 0.32: return '(?<=' + R.choice(['a', 'b', ' ', '\\d']) + ')'
    return R.choice(ATOM)
def quant(a):
    r = R.random()
    if r < 0.55: return a
    q = R.choice(['*', '+', '?', '{2}', '{1,3}', '{0,2}'])
    if R.random() < 0.25: q += '?'
    return a + q
def seq(d):
    s = ''.join(quant(atom(d)) for _ in range(R.randint(1, 4)))
    r = R.random()
    if r < 0.25: s = '^' + s
    elif r < 0.32: s = '\\b' + s
    if R.random() < 0.15: s += '$'
    return s
def alt(d):
    return '|'.join(seq(d) for _ in range(1 if R.random() < 0.7 else R.randint(2, 3)))
def texto():
    al = 'abcxkKsS áéÑ0129.-\n'
    return ''.join(R.choice(al) for _ in range(R.randint(0, 40)))
casos = []
while len(casos) < 4000:
    p = alt(0)
    if R.random() < 0.05: p = '(a|b)\\1' + p
    fl = ''.join(f for f in 'imsuy' if R.random() < 0.2)
    casos.append([p, fl, texto(), R.randint(0, 5)])
JS = r"""
function uno(c){var p=c[0],fl=c[1],t=c[2],li=c[3],o=[];
 try{var re=new RegExp(p,fl);}catch(e){return 'E'}
 re.lastIndex=li; var m=re.exec(t); o.push(m?[m.index].concat(Array.prototype.slice.call(m)).map(function(x){return x===undefined?null:x}):null, re.lastIndex);
 if(fl.indexOf('y')<0){var g=new RegExp(p,fl+'g'),n=0,r,ls=[];while((r=g.exec(t))&&n<50){ls.push(r.index+':'+r[0].length);if(r[0]==='')g.lastIndex++;n++}o.push(ls.join(','));
 o.push(t.replace(new RegExp(p,fl+'g'),'<$&>'));o.push(new RegExp(p,fl).test(t));}
 return JSON.stringify(o)}
var R=[];for(var i=0;i<C.length;i++)R.push(uno(C[i]));
"""
def main():
    nodebin = sys.argv[1] if len(sys.argv) > 1 else '/opt/node22/bin/node'
    pre = 'var C=' + json.dumps(casos, ensure_ascii=True) + ';'
    r = subprocess.run([nodebin, '-'], input=pre + JS + 'console.log(JSON.stringify(R))', capture_output=True, text=True)
    if r.returncode: sys.exit(r.stderr[-2000:])
    res = json.loads(r.stdout)
    def cstr(s): return '"' + s.replace('\\', '\\\\').replace('"', '\\"').replace('\n', '\\n') + '"'
    def trozos(s, n=4000): return ' '.join(cstr(s[i:i + n]) for i in range(0, len(s), n))
    ver = subprocess.run([nodebin, '--version'], capture_output=True, text=True).stdout.strip()
    out = ['/* SOMA_843_REGEX_RAPIDO: generado por tests/gen_regex_843.py (no tocar a mano); lo esperado es lo que dio Node %s (V8) */' % ver,
           'static const char PRE[] = %s;' % trozos(pre), 'static const char JS[] = %s;' % trozos(JS),
           'static const char ESP[] = %s;' % trozos(json.dumps(res, ensure_ascii=True))]
    open(os.path.join(AQUI, 'regex_843_casos.h'), 'w').write('\n'.join(out) + '\n')
    print(len(casos), 'casos;', sum(1 for x in res if x == 'E'), 'patrones invalidos')
main()
