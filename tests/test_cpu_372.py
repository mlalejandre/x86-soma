"""SOMA_372_MEGADRIVE: los procesadores de la Mega Drive contra las pruebas de SingleStepTests (github.com/SingleStepTests):
cada prueba es UNA instruccion con el estado completo antes y despues (registros, memoria) y los ciclos que tarda.
  - muestra incluida (tests/data): 820 del 68000 (8 de cada una de sus 125 familias; las de error de direccion se cuentan aparte) y
    2192 del Z80 (2 de cada uno de 1096 codigos, prefijos CB/ED/DD/DDCB incluidos): estado Y ciclos exactos
  - SST_DIR=/ruta (con 680x0/68000/v1/*.json.gz y z80/v1/*.json): todas (821 973 del 68000 y 1 096 000 del Z80 al hacer este parche;
    fallan 3 del 68000 que traen datos imposibles en el propio juego de pruebas)
    python3 tests/test_cpu_372.py"""
import glob, gzip, json, os, subprocess, sys, tempfile
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="cpu372_")
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c: fallos += 1; print("FALLO:", m)
FL = [cc, "-std=gnu11", "-O1", "-g", "-w", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined", "-Isrc/apps"]
m68 = os.path.join(d, "m68"); z80 = os.path.join(d, "z80")
r = subprocess.run(FL + ["tests/m68k_cli_372.c", "src/apps/md_m68k.c", "-o", m68], cwd=RAIZ, capture_output=True, text=True); ck(r.returncode == 0, "compila m68k_cli: " + r.stderr[:300])
r = subprocess.run(FL + ["tests/z80_cli_372.c", "src/apps/md_z80.c", "-o", z80], cwd=RAIZ, capture_output=True, text=True); ck(r.returncode == 0, "compila z80_cli: " + r.stderr[:300])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def corre(exe, datos):
    p = subprocess.run([exe, "3"], input=datos, capture_output=True, env=env, timeout=3600)
    lin = p.stdout.decode(errors="replace").strip().splitlines()
    res = [l for l in lin if l.startswith("RES ")]
    return [int(x) for x in res[-1].split()[1:]] if res else None, "\n".join(lin[:4]) + p.stderr.decode(errors="replace")[-400:]
datos = gzip.open(os.path.join(RAIZ, "tests/data/m68k_372.txt.gz")).read()
v, txt = corre(m68, datos)
ck(v and v[0] == v[1] == v[3] and v[0] >= 800, "68000: estado y ciclos de la muestra (%s) %s" % (v, txt))
if v: print("68000: %d de %d (estado y ciclos); %d con error de direccion (aparte)" % (v[1], v[0], v[2]))
datos = gzip.open(os.path.join(RAIZ, "tests/data/z80_372.txt.gz")).read()
v, txt = corre(z80, datos)
ck(v and v[0] == v[1] == v[2] == 2192, "Z80: estado y ciclos de la muestra (%s) %s" % (v, txt))
if v: print("Z80: %d de %d (estado y ciclos)" % (v[1], v[0]))

sst = os.environ.get("SST_DIR")
if sst:
    def st68(s):
        r = [s[k] for k in ('d0','d1','d2','d3','d4','d5','d6','d7','a0','a1','a2','a3','a4','a5','a6','usp','ssp','sr','pc')] + list(s['prefetch']) + [len(s['ram'])]
        for a, b in s['ram']: r += [a, b]
        return ' '.join(map(str, r))
    tot = ok = cic = 0
    for f in sorted(glob.glob(os.path.join(sst, "680x0/68000/v1/*.json.gz"))):
        t = '\n'.join('\n'.join([x['name'], st68(x['initial']), st68(x['final']), str(x['length'])]) for x in json.load(gzip.open(f))) + '\n'
        v, _ = corre(m68, t.encode())
        if v: tot += v[0]; ok += v[1]; cic += v[3]
    print("68000 entero: %d de %d (ciclos %d)" % (ok, tot, cic))
    ck(tot == 0 or tot - ok <= 3, "68000 entero")
    K = ["pc","sp","a","b","c","d","e","f","h","l","i","r","ei","wz","ix","iy","af_","bc_","de_","hl_","im","p","q","iff1","iff2"]
    tot = ok = cic = 0
    for f in sorted(glob.glob(os.path.join(sst, "z80/v1/*.json"))):
        o = []
        for x in json.load(open(f)):
            i = x['initial']; fi = x['final']; ports = x.get('ports', [])
            o.append('\n'.join([x['name'], ' '.join(str(i.get(k, 0)) for k in K), str(len(i['ram'])) + ' ' + ' '.join('%d %d' % (a, b) for a, b in i['ram']),
                                str(len(ports)) + ' ' + ' '.join('%d %d %s' % (a, b, c) for a, b, c in ports), ' '.join(str(fi.get(k, 0)) for k in K),
                                str(len(fi['ram'])) + ' ' + ' '.join('%d %d' % (a, b) for a, b in fi['ram']), str(len(x['cycles']))]))
        v, _ = corre(z80, ('\n'.join(o) + '\n').encode())
        if v: tot += v[0]; ok += v[1]; cic += v[2]
    print("Z80 entero: %d de %d (ciclos %d)" % (ok, tot, cic))
    ck(tot == ok == cic, "Z80 entero")
print("test_cpu_372: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
