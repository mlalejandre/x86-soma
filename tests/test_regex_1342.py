#!/usr/bin/env python3
"""SOMA_1342_DETRAS: expresiones regulares que miran hacia atras. Miles al azar en los dos motores de src/apps/web_regex.c (el normal y el de repuesto), que tienen que dar lo mismo, y lo mismo que Node si
lo hay; y que un texto largo no cueste el cuadrado de lo que mide.   python3 tests/test_regex_1342.py [cuantas [semilla]]"""
import os, random, re, shutil, subprocess, sys, tempfile, time
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); os.chdir(R)
N = int(sys.argv[1]) if len(sys.argv) > 1 else 6000; random.seed(int(sys.argv[2]) if len(sys.argv) > 2 else 1); T = tempfile.mkdtemp(); mal = bien = 0
def di(ok, que, det=""):
    global mal, bien
    if ok: bien += 1
    else: mal += 1; print("  MAL", que, det[:600])
CC = [os.environ.get("HOST_CC", "cc"), "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-fwrapv", "-fno-sanitize=signed-integer-overflow,shift,nonnull-attribute", "-DWEB_HOST_TEST", "-Isrc", "-Isrc/core", "-Isrc/apps", "tests/fuzz_regex_1342.c"]
for n, x in (("n", []), ("p", ["-DWRE_SOLO_PILA"])): subprocess.run(CC + x + ["-o", T + "/" + n], check=True)
def corre(n, L): return subprocess.run([T + "/" + n], input="".join("\t".join(x) + "\n" for x in L), capture_output=True, text=True, timeout=600, env=dict(os.environ, ASAN_OPTIONS="detect_leaks=0"))
def atomo(h):
    k = random.random()
    if k < .45: return random.choice("abcAB=1 ñk€")
    if k < .6: return random.choice([".", r"\w", r"\d", r"\s", "[ab]", "[^a]", "[a-cñ]", r"\W", "[^=&]"])
    if k < .66: return random.choice(["^", "$", r"\b", r"\B"])
    if k < .69: return random.choice([r"\1", r"\2"])
    if h > 2: return "a"
    if k < .85: return random.choice(["(?:", "(?:", "("]) + "|".join(sec(h + 1) for _ in range(random.randint(1, 3))) + ")"
    return random.choice(["(?<=", "(?<=", "(?<!", "(?=", "(?!"]) + "|".join(sec(h + 1) for _ in range(random.randint(1, 2))) + ")"
def sec(h):
    o = ""
    for _ in range(random.randint(0 if h else 1, 3)):
        a = atomo(h); o += a
        if a[0] not in "^$" and a[:2] not in (r"\b", r"\B") and not a.startswith(("(?<", "(?=", "(?!")) and random.random() < .3: o += random.choice(["*", "+", "?", "{2}", "{1,2}", "*?", "+?", "{0,3}"])
    return o
L = [(random.choice(["", "i", "m", "im", "s"]), random.choice(["(?<=", "(?<=", "(?<!", "x?(?<="]) + "|".join(sec(1) for _ in range(random.randint(1, 3))) + ")" + sec(0), "".join(random.choice("abcABab==11  ñkK€&") for _ in range(random.randint(0, 14)))) for _ in range(N)]
a, b = corre("n", L), corre("p", L); di(a.returncode == 0 and b.returncode == 0, "sin errores de memoria", (a.stderr + b.stderr)[-500:])
A, B = a.stdout.split("\n"), b.stdout.split("\n"); d = [(L[i], A[i], B[i]) for i in range(len(L)) if i < len(A) and i < len(B) and A[i] != B[i] and "TOPE" not in A[i] + B[i]]; di(len(A) == len(L) + 1 and not d, "el motor normal y el de repuesto dan lo mismo", "%d; %s" % (len(d), d[:3]))
if shutil.which("node"):
    js = "const L=require('fs').readFileSync(0,'utf8').split('\\n');L.pop();const e=new TextEncoder();console.log(L.map(l=>{const[f,p,t]=l.split('\\t');let r;try{r=new RegExp(p,f+'gd')}catch(x){return 'ERR'}let o='',i=0,m;while(i<=t.length){r.lastIndex=i;m=r.exec(t);if(!m)break;const q=x=>x<0?-1:e.encode(t.slice(0,x)).length;o+=m.indices.map(x=>x?q(x[0])+'-'+q(x[1]):'-1--1').join(',')+' ';i=m[0].length?m.index+m[0].length:m.index+1}return o}).join('\\n'))"
    C = subprocess.run(["node", "-e", js], input="".join("\t".join(x) + "\n" for x in L), capture_output=True, text=True, timeout=600).stdout.split("\n"); d = [(L[i], A[i], C[i]) for i in range(len(L)) if A[i].strip() != C[i].strip() and "TOPE" not in A[i]]
    print("  frente a Node: %d distintas de %d" % (len(d), len(L))); di(len(C) == len(L) + 1 and len(d) <= len(L) // 200, "lo mismo que Node", "%d; %s" % (len(d), d[:6]))
largo = "".join(random.choice("abcdefghij/?&=%") for _ in range(20000))
for p in (r"(?<=password\s*:\s*)[^\s]+", r"(?<=(?:^|[?&#;\s\"'(]|%(?:25)*(?:3F|26|23))(?:epct|ctx|state)(?:=|%(?:25)*3D))[^?;&#\s\"']+", r"(?<=https?:\/\/)[^\/\s:@]+:[^\/\s:@]+@", r"(?<!foo)bar", r"\w(?<=x=\w)"):
    t = time.time(); r = corre("n", [("i", p, largo)] * 5); t = time.time() - t; di(r.returncode == 0 and "TOPE" not in r.stdout and t < 5, "cinco veces sobre 20.000 letras, en menos de 5 s con ASan: " + p, "%.1f s" % t)
shutil.rmtree(T); print("test_regex_1342: %d bien, %d mal" % (bien, mal)); sys.exit(1 if mal else 0)
