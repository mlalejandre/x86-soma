#!/usr/bin/env python3
"""SOMA_373_MATEMATICO: el motor matematico contra sympy/mpmath (oraculo exacto).

Cada caso: (orden para SOMA, referencia sympy, tipo)
  n  valor exacto: la salida de SOMA, leida con sympy, debe ser EXACTAMENTE igual a la referencia
  a  valor aproximado: |SOMA - ref| < 1e-9 relativo (lo que SOMA calcula en coma flotante)
  e  expresion: iguales en varios puntos
  p  primitiva: d/dx(SOMA) = integrando en varios puntos
  s  soluciones de una incognita (conjunto)
  S  soluciones de un sistema (lista de diccionarios)
  t  texto exacto
  x  debe dar error
Uso: test_mate_373.py ruta/al/mate_cli
"""
import subprocess, sys, random
try:
    import sympy as sp
except ImportError:
    print('sin sympy no hay oraculo: SE OMITE'); raise SystemExit(0)
from sympy import (sqrt, Rational as R, pi, E, I, oo, sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, log, exp, factorial,
                   binomial, fibonacci, gcd, lcm, Matrix, Abs, erf, gamma, Symbol, symbols, nsimplify, zeta)

x, y, z, t, n, k, a, b = symbols('x y z t n k a b')
CLI = sys.argv[1] if len(sys.argv) > 1 else "build/tests/mate_cli"

def L(v):
    return v

CASOS = [
    # ---------------- aritmetica exacta
    ("2+2", 4, 'n'), ("2+3*4", 14, 'n'), ("(2+3)*4", 20, 'n'), ("7-10", -3, 'n'), ("-2^2", -4, 'n'), ("(-2)^2", 4, 'n'),
    ("2^-3", R(1, 8), 'n'), ("2^3^2", 512, 'n'), ("10/4", R(5, 2), 'n'), ("1/3+1/6", R(1, 2), 'n'), ("0.1+0.2", R(3, 10), 'n'),
    ("1.5*4", 6, 'n'), ("3.25e2", 325, 'n'), ("1e-3*5", R(1, 200), 'n'), ("2^100", 2**100, 'n'), ("3^200 - 3^199", 2 * 3**199, 'n'),
    ("30!", factorial(30), 'n'), ("100!/98!", 9900, 'n'), ("17 mod 5", 2, 'n'), ("-17 mod 5", 3, 'n'), ("mod(7.5, 2)", R(3, 2), 'n'),
    ("20% * 150", 30, 'n'), ("150*15%", R(45, 2), 'n'), ("2(3+4)", 14, 'n'), ("(1+2)(3+4)", 21, 'n'), ("3·4", 12, 'n'), ("8÷2", 4, 'n'),
    ("12345678901234567890*98765432109876543210", 12345678901234567890 * 98765432109876543210, 'n'),
    ("123456789^5", 123456789**5, 'n'), ("(2/3)^10", R(2, 3)**10, 'n'), ("1/7 + 2/9 - 3/11", R(1, 7) + R(2, 9) - R(3, 11), 'n'),
    ("((1+1/2)*(1+1/3)*(1+1/4))", R(5, 2), 'n'), ("5²", 25, 'n'), ("2³+1", 9, 'n'), ("−5+2", -3, 'n'),
    ("mcd(84, 36)", 12, 'n'), ("mcm(4, 6, 10)", 60, 'n'), ("gcd(2^40, 6^20)", 2**20, 'n'), ("comb(52, 5)", binomial(52, 5), 'n'),
    ("perm(10, 3)", 720, 'n'), ("fib(100)", fibonacci(100), 'n'), ("abs(-7/3)", R(7, 3), 'n'), ("max(3, 7/2, -1)", R(7, 2), 'n'),
    ("min([4, 2, 9])", 2, 'n'), ("suelo(-2.5)", -3, 'n'), ("techo(2.1)", 3, 'n'), ("redondea(2.675, 2)", R(268, 100), 'n'),
    ("redondea(-2.5)", -3, 'n'), ("trunc(-2.7)", -2, 'n'), ("signo(-3)", -1, 'n'), ("suelo(pi*100)", 314, 'n'), ("numerador(6/8)", 3, 'n'),
    ("denominador(6/8)", 4, 'n'), ("fraccion(0.75)", R(3, 4), 'n'), ("fraccion(0.3333333333333333)", R(1, 3), 'n'),
    # ---------------- radicales, potencias y constantes
    ("sqrt(8)", 2 * sqrt(2), 'n'), ("sqrt(2)*sqrt(2)", 2, 'n'), ("sqrt(12)/sqrt(3)", 2, 'n'), ("1/sqrt(2)", sqrt(2) / 2, 'n'),
    ("sqrt(72)", 6 * sqrt(2), 'n'), ("raiz(27, 3)", 3, 'n'), ("cbrt(-8)", -2, 'n'), ("8^(2/3)", 4, 'n'), ("16^(-3/4)", R(1, 8), 'n'),
    ("sqrt(1/4)", R(1, 2), 'n'), ("sqrt(3/4)", sqrt(3) / 2, 'n'), ("sqrt(-4)", 2 * I, 'n'), ("i^2", -1, 'n'), ("i^3", -I, 'n'),
    ("(1+i)*(1-i)", 2, 'e'), ("4^(1/4)", sqrt(2), 'n'), ("sqrt(50) + sqrt(18)", 8 * sqrt(2), 'n'), ("(sqrt(3))^3", 3 * sqrt(3), 'n'),
    ("e^0", 1, 'n'), ("ln(e^3)", 3, 'n'), ("ln(1)", 0, 'n'), ("exp(ln(5))", 5, 'n'), ("log(1000)", 3, 'n'), ("log(8, 2)", 3, 'n'),
    ("log(1/100)", -2, 'n'), ("log(9, 27)", R(2, 3), 'n'), ("log2(1024)", 10, 'n'), ("log10(0.001)", -3, 'n'), ("ln(10)", log(10), 'n'),
    ("e^2*e^3", exp(5), 'n'), ("pi*2/pi", 2, 'n'), ("2^(1/2)*2^(1/2)*2^(1/2)", 2 * sqrt(2), 'n'),
    # ---------------- trigonometria
    ("sin(pi/6)", R(1, 2), 'n'), ("cos(pi/3)", R(1, 2), 'n'), ("tan(pi/4)", 1, 'n'), ("sin(pi/4)", sqrt(2) / 2, 'n'),
    ("cos(5*pi/6)", -sqrt(3) / 2, 'n'), ("sin(7*pi/4)", -sqrt(2) / 2, 'n'), ("tan(2*pi/3)", -sqrt(3), 'n'), ("sin(-pi/2)", -1, 'n'),
    ("cos(13*pi)", -1, 'n'), ("sin(100*pi)", 0, 'n'), ("asin(1/2)", pi / 6, 'n'), ("acos(-1/2)", 2 * pi / 3, 'n'), ("atan(1)", pi / 4, 'n'),
    ("atan(sqrt(3))", pi / 3, 'n'), ("acos(sqrt(2)/2)", pi / 4, 'n'), ("asin(-sqrt(3)/2)", -pi / 3, 'n'), ("sec(pi/3)", 2, 'n'),
    ("cot(pi/4)", 1, 'n'), ("sin(1)", sin(1), 'n'), ("sin(1)^2+cos(1)^2", 1, 'a'), ("cosh(0)", 1, 'n'), ("tanh(0)", 0, 'n'),
    ("sinh(1)", sinh(1), 'a'), ("atan2(1, 1)", pi / 4, 'n'), ("hypot(3, 4)", 5, 'n'), ("grados(pi/3)", 60, 'n'), ("radianes(45)", pi / 4, 'n'),
    # ---------------- aproximaciones numericas
    ("aprox(pi)", pi, 'a'), ("aprox(e)", E, 'a'), ("sqrt(2)+0.0", sqrt(2), 'n'), ("gamma(5)", 24, 'n'), ("gamma(1/2)", sqrt(pi), 'n'),
    ("gamma(2.5)", gamma(R(5, 2)), 'a'), ("erf(0.5)", erf(R(1, 2)), 'a'), ("erf(2)", erf(2), 'a'), ("erf(4)", erf(4), 'a'),
    ("aprox(sin(2)*e^3)", sin(2) * exp(3), 'a'), ("aprox(ln(7)/ln(3))", log(7) / log(3), 'a'), ("aprox(atan(0.3))", atan(R(3, 10)), 'a'),
    ("aprox(asin(0.9))", asin(R(9, 10)), 'a'), ("aprox(10^0.3)", 10**R(3, 10), 'a'), ("aprox(acosh(3))", sp.acosh(3), 'a'),
    ("aprox(atanh(0.5))", sp.atanh(R(1, 2)), 'a'), ("aprox(tan(1.5))", tan(R(3, 2)), 'a'), ("aprox(cbrt(10))", 10**R(1, 3), 'a'),
    # ---------------- algebra
    ("2x+3x", 5 * x, 'e'), ("x*x*x", x**3, 'e'), ("(x+1)^2 - (x^2+2x)", 1, 'n'), ("expande((x+1)^3)", (x + 1)**3, 'e'),
    ("expande((a+b)^2*(a-b))", sp.expand((a + b)**2 * (a - b)), 'e'), ("expande((x-1)(x+1)(x^2+1))", x**4 - 1, 'e'),
    ("simplifica((x^2-1)/(x-1))", x + 1, 'e'), ("simplifica(sin(x)^2+cos(x)^2)", 1, 'n'), ("simplifica((x^3-8)/(x-2))", x**2 + 2 * x + 4, 'e'),
    ("factoriza(x^2-1)", x**2 - 1, 'e'), ("factoriza(x^3-6x^2+11x-6)", (x - 1) * (x - 2) * (x - 3), 'e'), ("factoriza(2x^2+3x-2)", (2 * x - 1) * (x + 2), 'e'),
    ("factoriza(x^4-16)", x**4 - 16, 'e'), ("sustituye(x^2+y, x=2, y=3)", 7, 'n'), ("sustituye(x^2, x, a+1)", (a + 1)**2, 'e'),
    ("cociente(x^3+2x+1, x-1, x)", [x**2 + x + 3, 4], 'L'),
    # ---------------- ecuaciones
    ("resuelve(x^2-5x+6=0, x)", [2, 3], 's'), ("resuelve(2x+3=7)", [2], 's'), ("x^2 = 2", [-sqrt(2), sqrt(2)], 's'),
    ("resuelve(x^2+1=0)", [I, -I], 's'), ("resuelve(x^3-6x^2+11x-6=0)", [1, 2, 3], 's'), ("resuelve(x^4-5x^2+4=0)", [-2, -1, 1, 2], 's'),
    ("resuelve(x^4-2=0)", [-2**R(1, 4), 2**R(1, 4), I * 2**R(1, 4), -I * 2**R(1, 4)], 's'), ("resuelve(6x^2-5x+1=0)", [R(1, 3), R(1, 2)], 's'),
    ("resuelve(x^2-2x-1=0)", [1 - sqrt(2), 1 + sqrt(2)], 's'), ("resuelve(x^2+x+1=0)", sp.solve(x**2 + x + 1, x), 's'),
    ("resuelve(x^3-2=0)", sp.solve(x**3 - 2, x), 's'), ("resuelve(x^5-x-1=0)", sp.Poly(x**5 - x - 1).nroots(), 's'),
    ("resuelve(1/x + 1/(x+1) = 1)", sp.solve(1 / x + 1 / (x + 1) - 1, x), 's'), ("resuelve((x^2-1)/(x-1) = 0)", [-1], 's'),
    ("resuelve(sqrt(x+3) = x-3)", [6], 's'), ("resuelve(sqrt(2x+1) = x - 1)", [4], 's'), ("resuelve(e^x = 5)", [log(5)], 's'),
    ("resuelve(2^x = 32)", [5], 's'), ("resuelve(ln(x) = 2)", [exp(2)], 's'), ("resuelve(log(x) = 3)", [1000], 's'),
    ("resuelve(sin(x) = 1/2)", [pi / 6, 5 * pi / 6], 's'), ("resuelve(cos(x) = 0)", [pi / 2, -pi / 2], 's'),
    ("resuelve(abs(x-2) = 5)", [-3, 7], 's'), ("resuelve(3*e^(2x) - 7 = 0)", [log(R(7, 3)) / 2], 's'), ("resuelve(x^x = 27)", [3], 's'),
    ("resuelve(x = cos(x))", [sp.nsolve(x - cos(x), 0.7)], 's'), ("resuelve(e^x = 3 - x)", [sp.nsolve(exp(x) - 3 + x, 0.8)], 's'),
    ("resuelve(a*x + b = 0, x)", [-b / a], 's'), ("resuelve(x^2 + 1 = 0.0 + 5)", [-2, 2], 's'),
    ("resuelve([x+y=3, x-y=1], [x, y])", [{x: 2, y: 1}], 'S'), ("resuelve([2x+3y=12, x-y=1])", [{x: 3, y: 2}], 'S'),
    ("resuelve([x+y+z=6, 2x-y+z=3, x+2y-z=2])", [{x: 1, y: 2, z: 3}], 'S'), ("resuelve([x+y=5, x*y=6])", [{x: 2, y: 3}, {x: 3, y: 2}], 'S'),
    ("resuelve([x^2+y^2=25, x-y=1])", [{x: 4, y: 3}, {x: -3, y: -4}], 'S'), ("resuelve([a*x+y=1, x-y=0], [x, y])", [{x: 1 / (a + 1), y: 1 / (a + 1)}], 'S'),
    ("resuelve([x^2+y=3, x+y^2=5])", [{x: 1, y: 2}], 'S1'),
    # ---------------- derivadas
    ("deriva(x^3*sin(x), x)", sp.diff(x**3 * sin(x), x), 'e'), ("deriva(e^(2x)*cos(x))", sp.diff(exp(2 * x) * cos(x), x), 'e'),
    ("deriva(ln(x^2+1))", sp.diff(log(x**2 + 1), x), 'e'), ("deriva(x^x)", sp.diff(x**x, x), 'e'), ("deriva(atan(x/2))", sp.diff(atan(x / 2), x), 'e'),
    ("deriva(sqrt(1-x^2))", sp.diff(sqrt(1 - x**2), x), 'e'), ("deriva(sin(x)^2, x, 3)", sp.diff(sin(x)**2, x, 3), 'e'),
    ("deriva(tan(x))", sp.diff(tan(x), x), 'e'), ("deriva(asin(x)+acos(x))", 0, 'e'), ("deriva(x^2*y^3, y)", 3 * x**2 * y**2, 'e'),
    ("deriva(log(x))", sp.diff(log(x, 10), x), 'e'), ("deriva(abs(x))", sp.sign(x), 'e'), ("deriva(sinh(x)*cosh(x))", sp.diff(sinh(x) * cosh(x), x), 'e'),
    ("deriva(1/(1+e^(-x)))", sp.diff(1 / (1 + exp(-x)), x), 'e'), ("deriva(x^2*y, x, y)", 2 * x, 'e'), ("deriva(erf(x))", sp.diff(erf(x), x), 'e'),
    # ---------------- primitivas (se comprueba derivando)
    ("integra(x*e^x)", x * exp(x), 'p'), ("integra(x^2*sin(x))", x**2 * sin(x), 'p'), ("integra(1/(1+x^2))", 1 / (1 + x**2), 'p'),
    ("integra(ln(x))", log(x), 'p'), ("integra(x*ln(x))", x * log(x), 'p'), ("integra(sin(x)^2)", sin(x)**2, 'p'), ("integra(cos(x)^3)", cos(x)**3, 'p'),
    ("integra(tan(x))", tan(x), 'p'), ("integra(1/x)", 1 / x, 'p'), ("integra(x/(x^2+1))", x / (x**2 + 1), 'p'), ("integra(e^(3x+1))", exp(3 * x + 1), 'p'),
    ("integra(1/(x^2-1))", 1 / (x**2 - 1), 'p'), ("integra((x+1)/(x^2+3x+2))", (x + 1) / (x**2 + 3 * x + 2), 'p'),
    ("integra((2x+3)/(x^2+2x+5))", (2 * x + 3) / (x**2 + 2 * x + 5), 'p'), ("integra(1/(x*(x-1)^2))", 1 / (x * (x - 1)**2), 'p'),
    ("integra(x^3/(x^2+1))", x**3 / (x**2 + 1), 'p'), ("integra(1/sqrt(1-x^2))", 1 / sqrt(1 - x**2), 'p'), ("integra(sqrt(4-x^2))", sqrt(4 - x**2), 'p'),
    ("integra(1/sqrt(x^2+9))", 1 / sqrt(x**2 + 9), 'p'), ("integra(x*e^(x^2))", x * exp(x**2), 'p'), ("integra(sin(x)*cos(x))", sin(x) * cos(x), 'p'),
    ("integra(e^x*sin(x))", exp(x) * sin(x), 'p'), ("integra(atan(x))", atan(x), 'p'), ("integra(x^2*e^(-x))", x**2 * exp(-x), 'p'),
    ("integra(sin(3x)*cos(2x))", sin(3 * x) * cos(2 * x), 'p'), ("integra(1/(x^2+4x+8))", 1 / (x**2 + 4 * x + 8), 'p'),
    ("integra(ln(x)/x)", log(x) / x, 'p'), ("integra(cos(x)/sin(x))", cos(x) / sin(x), 'p'), ("integra(2^x)", 2**x, 'p'), ("integra(sec(x)^2)", sp.sec(x)**2, 'p'),
    ("integra((3x^2+2)^4*x)", (3 * x**2 + 2)**4 * x, 'p'), ("integra(x*sqrt(x+1))", x * sqrt(x + 1), 'p'), ("integra(e^(-x^2))", exp(-x**2), 'p'),
    ("integra(x^3*ln(x))", x**3 * log(x), 'p'), ("integra(sin(x)^3*cos(x)^2)", sin(x)**3 * cos(x)**2, 'p'), ("integra(1/(1+e^x))", 1 / (1 + exp(x)), 'p'),
    # ---------------- integrales definidas
    ("integra(x^2, x, 0, 3)", 9, 'n'), ("integra(1/(1+x^2), x, 0, 1)", pi / 4, 'n'), ("integra(sin(x), x, 0, pi)", 2, 'n'),
    ("integra(e^(-x), x, 0, inf)", 1, 'n'), ("integra(1/x^2, x, 1, inf)", 1, 'n'), ("integra(ln(x), x, 0, 1)", -1, 'n'),
    ("integra(1/sqrt(x), x, 0, 4)", 4, 'n'), ("integra(x*e^x, x, 0, 1)", 1, 'n'), ("integra(1/(1+x^2), x, -inf, inf)", pi, 'n'),
    ("integra(e^(-x^2), x, -inf, inf)", sqrt(pi), 'a'), ("integra(sin(x)/x, x, 1, 2)", sp.Si(2) - sp.Si(1), 'a'), ("integra(sqrt(1+x^3), x, 0, 2)", sp.Integral(sqrt(1 + x**3), (x, 0, 2)).evalf(30), 'a'),
    ("integra(x^x, x, 1, 2)", sp.Integral(x**x, (x, 1, 2)).evalf(30), 'a'), ("integra(cos(x)^2, x, 0, 2pi)", pi, 'n'), ("integra(abs(x), x, -1, 2)", R(5, 2), 'n'),
    ("integra(1/x, x, 0, 1)", oo, 'n'), ("integra(x^2, x, 0, a)", a**3 / 3, 'e'),
    # ---------------- limites
    ("limite(sin(x)/x, x, 0)", 1, 'n'), ("limite((1+1/x)^x, x, inf)", E, 'n'), ("limite((x^2-1)/(x-1), x, 1)", 2, 'n'),
    ("limite((1-cos(x))/x^2, x, 0)", R(1, 2), 'n'), ("limite(x*ln(x), x, 0, derecha)", 0, 'n'), ("limite(1/x, x, 0, derecha)", oo, 'n'),
    ("limite(1/x, x, 0, izquierda)", -oo, 'n'), ("limite((3x^2+1)/(x^2-5), x, inf)", 3, 'n'), ("limite(e^x/x^3, x, inf)", oo, 'n'),
    ("limite(x^(1/x), x, inf)", 1, 'n'), ("limite((e^x-1)/x, x, 0)", 1, 'n'), ("limite(atan(x), x, inf)", pi / 2, 'n'),
    ("limite(sqrt(x^2+x)-x, x, inf)", R(1, 2), 'n'), ("limite(x^2, x, 3)", 9, 'n'), ("limite((sin(3x))/(5x), x = 0)", R(3, 5), 'n'),
    ("limite(ln(x)/x, x, inf)", 0, 'n'), ("limite((1+2/x)^(3x), x, inf)", exp(6), 'n'), ("limite(tan(x)/x, x, 0)", 1, 'n'),
    # ---------------- series y sumas
    ("sumatorio(k^2, k, 1, n)", sp.summation(k**2, (k, 1, n)), 'e'), ("sumatorio(k, k, 1, 100)", 5050, 'n'), ("sumatorio(1/2^k, k, 0, inf)", 2, 'n'),
    ("sumatorio(1/k^2, k, 1, inf)", pi**2 / 6, 'n'), ("sumatorio(1/k^4, k, 1, inf)", pi**4 / 90, 'n'), ("sumatorio(1/(k(k+1)), k, 1, inf)", 1, 'n'),
    ("sumatorio(1/(k^2-1), k, 2, inf)", R(3, 4), 'n'), ("sumatorio(1/k!, k, 0, inf)", E, 'n'), ("sumatorio(2^k/k!, k, 0, inf)", exp(2), 'n'),
    ("sumatorio(k^3, k, 1, 10)", 3025, 'n'), ("sumatorio(3*(1/2)^k, k, 1, n)", sp.simplify(sp.summation(3 * R(1, 2)**k, (k, 1, n))), 'e'),
    ("sumatorio(1/k^3, k, 1, inf)", zeta(3), 'a'), ("sumatorio((-1)^(k+1)/k, k, 1, inf)", log(2), 'a'), ("sumatorio(1/k, k, 1, inf)", oo, 'n'),
    ("sumatorio(1/(k(k+1)), k, 1, n)", n / (n + 1), 'e'), ("sumatorio(i^2, i, 1, 10)", 385, 'n'), ("productorio(k, k, 1, 10)", factorial(10), 'n'),
    ("productorio(1+1/k, k, 1, 99)", 100, 'n'), ("suma(1, 2, 3, 4)", 10, 'n'), ("sumatorio(1/k^6, k, 2, inf)", pi**6 / 945 - 1, 'n'),
    ("taylor(sin(x), x, 0, 7)", sp.series(sin(x), x, 0, 8).removeO(), 'e'), ("taylor(e^x, x, 0, 4)", sp.series(exp(x), x, 0, 5).removeO(), 'e'),
    ("taylor(ln(x), x, 1, 3)", sp.series(log(x), x, 1, 4).removeO(), 'e'), ("taylor(sin(x)/x, x, 0, 4)", sp.series(sin(x) / x, x, 0, 5).removeO(), 'e'),
    # ---------------- ecuaciones diferenciales
    ("edo(y''+y=0, y(0)=1, y'(0)=0)", ('y', cos(x)), 'D'), ("edo(y' = 2y, y(0)=3)", ('y', 3 * exp(2 * x)), 'D'),
    ("edo(y''-3y'+2y=0, y(0)=0, y'(0)=1)", ('y', exp(2 * x) - exp(x)), 'D'), ("edo(y'' + 2y' + y = 0, y(0) = 1, y'(0) = 0)", ('y', (1 + x) * exp(-x)), 'D'),
    ("edo(y' + y = x, y(0)=1)", ('y', x - 1 + 2 * exp(-x)), 'D'), ("edo(y' = x*y, y(0)=1)", ('y', exp(x**2 / 2)), 'D'),
    ("edo(y'' + 4y = 0, y(0)=0, y'(0)=2)", ('y', sin(2 * x)), 'D'), ("edo(y'' - y = e^(2x), y(0)=0, y'(0)=0)", ('y', sp.dsolve(sp.Function('f')(x).diff(x, 2) - sp.Function('f')(x) - exp(2 * x), ics={sp.Function('f')(0): 0, sp.Function('f')(x).diff(x).subs(x, 0): 0}).rhs), 'D'),
    ("edo(y'' + y = x, y(0)=0, y'(0)=0)", ('y', x - sin(x)), 'D'), ("edo(y' = y^2, y(0)=1)", ('y', 1 / (1 - x)), 'D'),
    ("edo(y'' + 2y' + 5y = 0, y(0)=1, y'(0)=-1)", ('y', exp(-x) * cos(2 * x)), 'D'), ("edo(y' = 1 + y^2, y(0) = 0)", ('y', tan(x)), 'D'),
    ("edo(y''' - y = 0)", None, 'Dg'), ("edo(y' = sin(x)*y^2 + x, y(0)=0, x=1)", None, 'Dn'),
    ("edo(x*y' + y = x^2, y(1)=1)", ('y', x**2 / 3 + R(2, 3) / x), 'D'),
    # ---------------- matrices
    ("det([[1,2],[3,4]])", -2, 'n'), ("det([[2,0,1],[1,3,2],[1,1,1]])", Matrix([[2, 0, 1], [1, 3, 2], [1, 1, 1]]).det(), 'n'),
    ("inversa([[1,2],[3,4]])", Matrix([[1, 2], [3, 4]]).inv(), 'M'), ("[[1,2],[3,4]]*[[5,6],[7,8]]", Matrix([[1, 2], [3, 4]]) * Matrix([[5, 6], [7, 8]]), 'M'),
    ("[[1,2],[3,4]]^-1", Matrix([[1, 2], [3, 4]]).inv(), 'M'), ("[[2,1],[1,2]]^5", Matrix([[2, 1], [1, 2]])**5, 'M'), ("traspuesta([[1,2,3],[4,5,6]])", Matrix([[1, 4], [2, 5], [3, 6]]), 'M'),
    ("rango([[1,2,3],[2,4,6],[1,0,1]])", 2, 'n'), ("autovalores([[2,1],[1,2]])", [1, 3], 's'), ("autovalores([[4,1,2],[0,3,1],[0,0,5]])", [3, 4, 5], 's'),
    ("autovalores([[0,-1],[1,0]])", [I, -I], 's'), ("det([[a,b],[b,a]])", a**2 - b**2, 'e'), ("prodvect([1,0,0],[0,1,0])", Matrix([0, 0, 1]), 'V'),
    ("prodesc([1,2,3],[4,5,6])", 32, 'n'), ("norma([3,4])", 5, 'n'), ("[1,2,3] + [4,5,6]", Matrix([5, 7, 9]), 'V'), ("2*[1,2]", Matrix([2, 4]), 'V'),
    ("[[1,2],[3,4]]*[1,1]", Matrix([3, 7]), 'V'), ("det(identidad(4))", 1, 'n'),
    # ---------------- teoria de numeros
    ("esprimo(97)", "verdadero", 't'), ("esprimo(1001)", "falso", 't'), ("esprimo(2^61-1)", "verdadero", 't'), ("esprimo(2^67-1)", "falso", 't'),
    ("factoriza(360)", "2^3 * 3^2 * 5", 't'), ("factores(2^67-1)", "193707721 * 761838257287", 't'), ("factoriza(600851475143)", "71 * 839 * 1471 * 6857", 't'),
    ("divisores(28)", [1, 2, 4, 7, 14, 28], 'L'), ("sigprimo(100)", 101, 'n'), ("modpot(3, 200, 1000007)", pow(3, 200, 1000007), 'n'),
    ("factores(1000000007*998244353)", "998244353 * 1000000007", 't'),
    # ---------------- precision alta
    ("aprox(pi, 50)", "3.1415926535897932384626433832795028841971693993751", 't'), ("aprox(sqrt(2), 40)", sp.N(sqrt(2), 40), 'T'),
    ("aprox(e, 30)", sp.N(E, 30), 'T'), ("aprox(1/7, 30)", sp.N(R(1, 7), 30), 'T'), ("aprox(ln(2), 35)", sp.N(log(2), 35), 'T'),
    ("aprox(e^pi - pi, 30)", sp.N(exp(pi) - pi, 30), 'T'), ("aprox(2^(1/3)*3, 25)", sp.N(3 * 2**R(1, 3), 25), 'T'),
    # ---------------- errores
    ("1/0", None, 'x'), ("ln(0)", None, 'x'), ("sqrt(", None, 'x'), ("funcionrara(3)", None, 'x'), ("asin(2)", None, 'x'), ("det([[1,2]])", None, 'x'),
    ("inversa([[1,2],[2,4]])", None, 'x'), ("tan(pi/2)", None, 'x'),
    # ---------------- comprobaciones
    ("2+2 = 4", "verdadero", 't'), ("2+2 = 5", "falso", 't'), ("sqrt(2)^2 = 2", "verdadero", 't'),
    # ---------------- funciones de la hoja (mismo motor de Excel)
    ("PAGO(0.05/12, 360, -100000)", sp.Float('536.821623012139'), 'a'), ("excel(\"PAGO(0,05/12;360;-100000)\")", sp.Float('536.821623012139'), 'a'),
    ("VNA(0.1, 100, 200, 300)", sp.Rational(100) / sp.Rational(11, 10) + 200 / sp.Rational(11, 10)**2 + 300 / sp.Rational(11, 10)**3, 'a'),
    ("excel(\"SUMA(1;2;3)\")", 6, 'a'), ("excel(\"MAYUSC(\"\"hola\"\")\")", None, 'any'),
]

NS = {'e': E, 'pi': pi, 'i': I, 'ln': log, 'log': lambda u, b=10: log(u, b), 'sqrt': sqrt, 'abs': Abs, 'asin': asin, 'acos': acos, 'atan': atan,
      'sin': sin, 'cos': cos, 'tan': tan, 'sinh': sinh, 'cosh': cosh, 'tanh': tanh, 'infinito': oo, 'erf': erf, 'signo': sp.sign, 'sec': sp.sec,
      'csc': sp.csc, 'cot': sp.cot, 'asinh': sp.asinh, 'acosh': sp.acosh, 'atanh': sp.atanh, 'gamma': gamma, 'factorial': factorial,
      'x': x, 'y': y, 'z': z, 't': t, 'n': n, 'k': k, 'a': a, 'b': b, 'C1': Symbol('C1'), 'C2': Symbol('C2'), 'C3': Symbol('C3')}

def lee(txt):
    s = txt.replace('^', '**').replace(' + C', '')
    return sp.sympify(s, locals=NS)

def cerca(u, v, tol=1e-9):
    u = complex(sp.N(u, 30)); v = complex(sp.N(v, 30))
    return abs(u - v) <= tol * (1 + abs(v))

def puntos_iguales(f, g, vars_=(x, y, a, b, n, k, z, t)):
    random.seed(7)
    buenos = 0
    for _ in range(6):
        sub = {s: sp.Rational(random.randint(11, 290), 100) for s in vars_}
        try:
            u = complex(sp.N(sp.sympify(f).subs(sub), 25)); v = complex(sp.N(sp.sympify(g).subs(sub), 25))
        except Exception:
            continue
        if any(map(lambda q: q != q, [u.real, v.real])):
            continue
        if abs(u - v) > 1e-8 * (1 + abs(v)):
            return False
        buenos += 1
    return buenos >= 3

def valores_sol(txt, var='x'):
    s = txt.strip()
    if s.startswith('['):
        s = s[1:-1]
    partes = [p.strip() for p in s.split(', ') if p.strip()] if s else []
    vals = []
    for p in partes:
        if '=' in p:
            p = p.split('=', 1)[1]
        vals.append(lee(p))
    return vals

def corre(lineas):
    p = subprocess.run([CLI], input='\n'.join(lineas) + '\n', capture_output=True, text=True, timeout=1200)
    out = p.stdout.rstrip('\n').split('\n')
    if len(out) != len(lineas):
        print(p.stderr[-3000:])
        raise SystemExit("FALLO: el motor no ha contestado a todas las ordenes (%d de %d)" % (len(out), len(lineas)))
    return [o.split('\t') for o in out]

def comprueba(caso, res):
    orden, ref, tipo = caso
    ok, txt, aprox = res[0] == '1', res[1], res[2]
    if tipo == 'x':
        return not ok, "deberia dar error"
    if tipo == 'any':
        return True, ""
    if not ok:
        return False, "error: " + txt
    try:
        if tipo == 'n':
            v = lee(txt)
            if ref == oo or ref == -oo:
                return v == ref, "esperaba %s" % ref
            d = sp.simplify(sp.nsimplify(v) - ref) if v.has(sp.Float) else sp.simplify(v - ref)
            if d != 0:
                return False, "esperaba exactamente %s" % ref
            return True, ""
        if tipo == 'a':
            v = lee(txt)
            return cerca(v, ref, 1e-9), "esperaba %s" % sp.N(ref, 17)
        if tipo == 'e':
            v = lee(txt)
            return puntos_iguales(v, ref), "esperaba %s" % ref
        if tipo == 'p':
            xr = Symbol('x', real=True)
            v = lee(txt).subs(x, xr)
            return puntos_iguales(sp.diff(v, xr).subs(xr, x), ref), "la derivada no es el integrando"
        if tipo == 's':
            vals = valores_sol(txt)
            refs = list(ref)
            if len(vals) != len(refs):
                return False, "esperaba %d soluciones: %s" % (len(refs), refs)
            usados = set()
            for v in vals:
                hall = False
                for j, r in enumerate(refs):
                    if j not in usados and puntos_iguales(v, r):
                        usados.add(j); hall = True; break
                if not hall:
                    return False, "sobra %s (esperaba %s)" % (v, refs)
            return True, ""
        if tipo in ('S', 'S1'):
            s = txt
            if s.startswith('[[') or s.startswith('[x') or s.startswith('[a') or s.startswith('['):
                pass
            # [x = 2, y = 1]  o  [[x = 2, y = 3], [x = 3, y = 2]]
            grupos = []
            if s.startswith('[['):
                for g in s[2:-2].split('], ['):
                    grupos.append(g)
            else:
                grupos.append(s[1:-1])
            sols = []
            for g in grupos:
                d = {}
                for par in g.split(', '):
                    nm, val = par.split(' = ', 1)
                    d[Symbol(nm)] = lee(val)
                sols.append(d)
            if tipo == 'S1':
                # basta con que este la solucion real conocida
                for d in sols:
                    if all(cerca(d[Symbol(str(k_))], v_) for k_, v_ in ref[0].items()):
                        return True, ""
                return False, "no aparece la solucion %s" % ref
            if len(sols) != len(ref):
                return False, "esperaba %d soluciones" % len(ref)
            for r in ref:
                if not any(all(puntos_iguales(d[Symbol(str(k_))], v_) for k_, v_ in r.items()) for d in sols):
                    return False, "falta %s" % r
            return True, ""
        if tipo == 't':
            return txt == ref, "esperaba %r" % ref
        if tipo == 'T':
            want = str(ref)
            return txt.rstrip('0') == want.rstrip('0') or txt[:len(want) - 1] == want[:-1], "esperaba %s" % want
        if tipo == 'L':
            vals = valores_sol(txt)
            if len(vals) != len(ref):
                return False, "esperaba %s" % ref
            return all(puntos_iguales(u, v) for u, v in zip(vals, ref)), "esperaba %s" % ref
        if tipo in ('M', 'V'):
            s = txt.replace('[', '(').replace(']', ')')
            m = sp.sympify(s.replace('^', '**'), locals=NS)
            M = sp.Matrix(m)
            if tipo == 'V':
                M = sp.Matrix(list(m))
            return (M - ref).applyfunc(sp.simplify) == sp.zeros(*ref.shape), "esperaba %s" % ref
        if tipo in ('D', 'Dg', 'Dn'):
            if tipo == 'Dg':
                return txt.startswith('y = ') and 'C3' in txt, "solucion general con 3 constantes"
            if tipo == 'Dn':
                return txt.startswith('y = '), "valor numerico"
            nm, sol = ref
            if not txt.startswith(nm + ' = '):
                return False, "esperaba %s = ..." % nm
            return puntos_iguales(lee(txt[len(nm) + 3:]), sol), "esperaba %s" % sol
    except Exception as ex:
        return False, "no se puede leer la salida (%s)" % ex
    return False, "tipo desconocido"

def main():
    res = corre([c[0] for c in CASOS])
    fallos = 0
    for c, r in zip(CASOS, res):
        ok, porque = comprueba(c, r)
        if not ok:
            fallos += 1
            print("FALLA %-48s -> %s   [%s]" % (c[0], r[1] if len(r) > 1 else r, porque))
    print("motor matematico: %d/%d casos correctos frente a sympy" % (len(CASOS) - fallos, len(CASOS)))
    if fallos:
        raise SystemExit(1)

if __name__ == '__main__':
    main()
