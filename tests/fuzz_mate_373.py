#!/usr/bin/env python3
"""SOMA_373_MATEMATICO: pruebas aleatorias del motor contra Python/sympy (semilla fija: reproducibles).
Uso: fuzz_mate_373.py ruta/a/mate_cli [casos_por_tipo]"""
import random, subprocess, sys
from fractions import Fraction
try:
    import sympy as sp
except ImportError:
    print('sin sympy no hay oraculo: SE OMITE'); raise SystemExit(0)

CLI = sys.argv[1] if len(sys.argv) > 1 else 'build/tests/mate_cli'
N = int(sys.argv[2]) if len(sys.argv) > 2 else 60
rnd = random.Random(373)
x = sp.Symbol('x')
NS = {'e': sp.E, 'pi': sp.pi, 'i': sp.I, 'ln': sp.log, 'log': lambda u, b=10: sp.log(u, b), 'sqrt': sp.sqrt, 'abs': sp.Abs, 'x': x,
      'infinito': sp.oo, 'atan': sp.atan, 'asin': sp.asin, 'acos': sp.acos}

def lee(t):
    return sp.sympify(t.replace('^', '**').replace(' + C', ''), locals=NS)

def frac():
    d = rnd.choice([1, 1, 1, 2, 3, 4, 5, 7, 12])
    return Fraction(rnd.randint(-40, 40), d)

def ftxt(f):
    return "(%d/%d)" % (f.numerator, f.denominator) if f.denominator != 1 else "(%d)" % f.numerator

def expr_rac(prof=0):
    if prof > 3 or rnd.random() < 0.3:
        f = frac(); return ftxt(f), f
    op = rnd.choice('+-*/^')
    a, va = expr_rac(prof + 1); b, vb = expr_rac(prof + 1)
    if op == '/' and vb == 0: op = '+'
    if op == '^':
        e = rnd.randint(-3, 4)
        if va == 0 and e <= 0: e = 2
        return "(%s)^(%d)" % (a, e), va ** e
    v = {'+': va + vb, '-': va - vb, '*': va * vb, '/': va / vb if op == '/' else 0}[op]
    return "(%s %s %s)" % (a, op, b), v

def poli_aleat():
    g = rnd.randint(1, 3)
    cs = [rnd.randint(-5, 5) for _ in range(g + 1)]
    if cs[-1] == 0: cs[-1] = 1
    txt = " + ".join("(%d)*x^%d" % (c, k) for k, c in enumerate(cs))
    return txt, sum(c * x**k for k, c in enumerate(cs))

FUNS = [('sin', sp.sin), ('cos', sp.cos), ('exp', sp.exp), ('ln', lambda u: sp.log(u)), ('atan', sp.atan), ('sqrt', sp.sqrt)]
def func_aleat(prof=0):
    r = rnd.random()
    if prof > 2 or r < 0.25:
        t, v = poli_aleat(); return "(%s)" % t, v
    if r < 0.55:
        n, f = rnd.choice(FUNS)
        a, va = func_aleat(prof + 1)
        if n in ('ln', 'sqrt'):
            return "%s(1 + (%s)^2)" % (n, a), f(1 + va**2)
        return "%s(%s)" % (n, a), f(va)
    op = rnd.choice('+*')
    a, va = func_aleat(prof + 1); b, vb = func_aleat(prof + 1)
    return "(%s %s %s)" % (a, op, b), (va + vb if op == '+' else va * vb)

def corre(lineas):
    p = subprocess.run([CLI], input='\n'.join(lineas) + '\n', capture_output=True, text=True, timeout=3000)
    out = p.stdout.rstrip('\n').split('\n')
    if len(out) != len(lineas):
        print(p.stderr[-2000:]); raise SystemExit("FALLO: el motor no contesta (%d de %d)" % (len(out), len(lineas)))
    return [o.split('\t') for o in out]

def iguales_en_puntos(a, b, pts=(0.31, 0.77, 1.3, -0.45, 2.2)):
    buenos = 0
    for p in pts:
        try:
            u = complex(sp.N(a.subs(x, p), 20)); v = complex(sp.N(b.subs(x, p), 20))
        except Exception:
            continue
        if u != u or v != v: continue
        if abs(u - v) > 1e-8 * (1 + abs(v)): return False
        buenos += 1
    return buenos >= 3

def main():
    casos = []
    # 1. aritmetica racional exacta
    for _ in range(N * 2):
        t, v = expr_rac()
        casos.append((t, 'rac', v))
    # 2. enteros grandes
    for _ in range(N):
        a = rnd.randint(1, 10**40) * rnd.choice([1, -1]); b = rnd.randint(1, 10**25)
        op = rnd.choice(['*', '-', 'mod', 'q', 'mcd', 'pot'])
        if op == 'q': casos.append(("suelo(%d / %d)" % (a, b), 'int', a // b))
        elif op == 'mod': casos.append(("%d mod %d" % (a, b), 'int', a % b))
        elif op == 'mcd': casos.append(("mcd(%d, %d)" % (a, b * 6), 'int', sp.gcd(a, b * 6)))
        elif op == 'pot': e = rnd.randint(2, 9); casos.append(("(%d)^%d" % (b, e), 'int', b**e))
        else: casos.append(("%d %s %d" % (a, op, b), 'int', a * b if op == '*' else a - b))
    # 3. derivadas
    for _ in range(N):
        t, v = func_aleat()
        casos.append(("deriva(%s, x)" % t, 'expr', sp.diff(v, x)))
    # 4. expansiones
    for _ in range(N // 2):
        a, va = poli_aleat(); b, vb = poli_aleat(); n = rnd.randint(1, 4)
        casos.append(("expande((%s)^%d * (%s))" % (a, n, b), 'expr', sp.expand(va**n * vb)))
    # 5. ecuaciones con raices racionales
    for _ in range(N):
        g = rnd.randint(1, 4)
        rs = [Fraction(rnd.randint(-9, 9), rnd.choice([1, 1, 2, 3])) for _ in range(g)]
        p = sp.Integer(rnd.choice([1, 2, -3]))
        for r in rs: p = sp.expand(p * (x - sp.Rational(r.numerator, r.denominator)))
        casos.append(("resuelve(%s = 0, x)" % str(p).replace('**', '^'), 'sols', sorted(set(sp.Rational(r.numerator, r.denominator) for r in rs))))
    # 6. cuadraticas cualesquiera (radicales y complejas)
    for _ in range(N // 2):
        a = rnd.choice([1, 2, 3, -1]); b = rnd.randint(-9, 9); c = rnd.randint(-9, 9)
        p = a * x**2 + b * x + c
        casos.append(("resuelve(%s = 0, x)" % str(p).replace('**', '^'), 'csols', sp.solve(p, x)))
    # 7. determinantes e inversas 3x3
    for _ in range(N // 2):
        M = sp.Matrix(3, 3, lambda i, j: rnd.randint(-6, 6))
        txt = "[" + ", ".join("[" + ", ".join(str(M[i, j]) for j in range(3)) + "]" for i in range(3)) + "]"
        casos.append(("det(%s)" % txt, 'int', M.det()))
        if M.det() != 0: casos.append(("inversa(%s)" % txt, 'mat', M.inv()))
    # 8. integrales definidas de polinomios por exponenciales y trigonometricas
    for _ in range(N // 2):
        t, v = poli_aleat(); k = rnd.choice(['exp(x/2)', 'sin(2*x)', 'cos(x)', '1'])
        kk = {'exp(x/2)': sp.exp(x / 2), 'sin(2*x)': sp.sin(2 * x), 'cos(x)': sp.cos(x), '1': 1}[k]
        a0, b0 = rnd.randint(-2, 0), rnd.randint(1, 3)
        casos.append(("integra((%s)*%s, x, %d, %d)" % (t, k, a0, b0), 'num', sp.integrate(v * kk, (x, a0, b0))))
    # 9. primitivas de racionales (fracciones simples)
    for _ in range(N // 2):
        r1, r2 = rnd.sample(range(-5, 6), 2); c = rnd.randint(-4, 4)
        f = (x + c) / ((x - r1) * (x - r2))
        casos.append(("integra((x + %d)/((x - %d)*(x - %d)), x)" % (c, r1, r2), 'prim', f))
    # 10. factorizacion de semiprimos y primalidad
    for _ in range(N // 3):
        p = sp.randprime(10**5, 10**7); q = sp.randprime(10**5, 10**9)
        casos.append(("factores(%d)" % (p * q), 'txt', " * ".join(str(z) for z in sorted([p, q])) if p != q else "%d^2" % p))
        m = rnd.randint(10**15, 10**18)
        casos.append(("esprimo(%d)" % m, 'txt', "verdadero" if sp.isprime(m) else "falso"))
    res = corre([c[0] for c in casos])
    fallos = 0
    for (orden, tipo, ref), r in zip(casos, res):
        ok = r[0] == '1'; txt = r[1]
        bien = False
        try:
            if tipo == 'rac': bien = ok and lee(txt) == sp.Rational(ref.numerator, ref.denominator)
            elif tipo == 'int': bien = ok and lee(txt) == ref
            elif tipo == 'expr': bien = ok and iguales_en_puntos(lee(txt), ref)
            elif tipo == 'sols':
                vals = [] if txt == '[]' else [lee(p.split('=')[1]) for p in txt.strip('[]').split(', ')]
                bien = ok and sorted(vals) == ref
            elif tipo == 'csols':
                vals = [lee(p.split('=')[1]) for p in txt.strip('[]').split(', ')]
                bien = ok and len(vals) == len(ref) and all(any(abs(complex(sp.N(v - w))) < 1e-12 for w in ref) for v in vals) and all(sp.nsimplify(v).is_number for v in vals)
            elif tipo == 'mat':
                m = sp.Matrix(sp.sympify(txt.replace('[', '(').replace(']', ')')))
                bien = ok and (m - ref) == sp.zeros(3, 3)
            elif tipo == 'num': bien = ok and abs(complex(sp.N(lee(txt) - ref, 30))) < 1e-9 * (1 + abs(complex(sp.N(ref))))
            elif tipo == 'prim':
                xr = sp.Symbol('x', real=True)
                v = lee(txt).subs(x, xr)
                bien = ok and iguales_en_puntos(sp.diff(v, xr).subs(xr, x), ref, pts=(0.31, 7.7, -6.3, 13.1, -9.45))
            elif tipo == 'txt': bien = ok and txt == ref
        except Exception as ex:
            bien = False; txt += "  <%s>" % ex
        if not bien:
            fallos += 1
            if fallos <= 40: print("FALLA %s\n   -> %s\n   esperaba %s" % (orden[:200], txt[:300], str(ref)[:200]))
    print("fuzz del motor: %d/%d casos aleatorios correctos" % (len(casos) - fallos, len(casos)))
    if fallos: raise SystemExit(1)

main()
