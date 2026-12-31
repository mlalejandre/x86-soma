#!/usr/bin/env python3
"""SOMA_1295_TRASPASO: lo que se repite en cada parche de SOMA PC y SOMA MAC.
    from entrega import alta                         (desde tools/) el documento, el CHANGELOG, el README y los numeros de un parche nuevo; ver alta()
    from entrega import alta_tema                    lo mismo para el navegador y otros temas, con su regla en CLAUDE.md
    python3 tools/entrega.py cierra "SOMA_NNN_ALGO: que hace"     exporta, indice, audit, sintaxis y, si todo esta bien, el commit
    python3 tools/entrega.py verifica [disquete.img]              github_check, todas las pruebas (make ci-rapido), la compilacion y, con un disquete de DOS, las de QEMU. En una copia aparte
    python3 tools/entrega.py saca COMMIT NNN nombre [carpeta]     parche_NNN_nombre.patch, aplicado en una copia para ver que da lo mismo
Nunca hace git push."""
import datetime, os, re, subprocess, sys, tempfile
R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def cambia(f, viejo, nuevo):
    s = open(os.path.join(R, f)).read()
    if s.count(viejo) != 1:
        raise SystemExit('%s: «%s» sale %d veces' % (f, viejo[:60], s.count(viejo)))
    open(os.path.join(R, f), 'w').write(s.replace(viejo, nuevo))


def alta(n, marca, arch, titulo, cuerpo, registro, linea, protegidos='No toca ninguno.'):
    """n: 1296; marca: SOMA_1296_ALGO; arch: ALGO; titulo y cuerpo del documento; registro: (titulo, texto) del CHANGELOG; linea del README"""
    ant = n - 1
    os.chdir(R)
    open('docs/PARCHE_%d_%s.md' % (n, arch), 'w').write('# Parche %d: %s\n\n<!-- %s -->\n\nVa encima del %d. El plan está en [SOMA_MAC.md](SOMA_MAC.md).\n\n%s\n\n## Archivos protegidos\n\n%s\n' % (n, titulo, marca, ant, cuerpo.strip(), protegidos))
    t = open('CHANGELOG.md').read(); i = t.index('<!-- SOMA_%d_' % ant)
    open('CHANGELOG.md', 'w').write(t[:i] + '<!-- %s -->\n### %s (%d)\n\n- %s\n\n' % (marca, registro[0], n, registro[1]) + t[i:])
    L = open('README.md').read().split('\n'); k = [j for j, l in enumerate(L) if '<!-- SOMA_%d_' % ant in l][-1]
    L.insert(k + 1, '- %s ([%d](docs/PARCHE_%d_%s.md)). <!-- %s -->' % (linea, n, n, arch, marca)); open('README.md', 'w').write('\n'.join(L))
    cambia('tools/exporta_para_claude.py', '"soma-mac": (["docs/SOMA_MAC.md", ', '"soma-mac": (["docs/SOMA_MAC.md", "docs/PARCHE_%d_%s.md", ' % (n, arch))
    t = open('CLAUDE.md').read(); h = datetime.date.today(); u, c = re.subn(r'parche %d, \d+-\d+' % ant, 'parche %d, %d-%02d' % (n, h.day, h.month), t)
    if c != 1:
        raise SystemExit('CLAUDE.md: no esta «parche %d, dia-mes»' % ant)
    open('CLAUDE.md', 'w').write(u); cambia('docs/SOMA_MAC.md', 'el siguiente es el %d' % n, 'el siguiente es el %d' % (n + 1))



def alta_tema(n, arch, titulo, cuerpo, registro, linea, regla, tema='navegador', plan='NAVEGADOR_RESPONDE.md', protegidos='Ninguno.'):
    """SOMA_1346_CIERRE: lo mismo para un parche del navegador (o de otro tema de exporta_para_claude.py): ademas pone su regla en CLAUDE.md, detras de la del parche anterior.
    Con n = 1347 y arch = 'ALGO', la marca es SOMA_1347_ALGO"""
    ant = n - 1; marca = 'SOMA_%d_%s' % (n, arch); os.chdir(R)
    open('docs/PARCHE_%d_%s.md' % (n, arch), 'w').write('# Parche %d: %s\n\n<!-- %s -->\n\nVa encima del %d. La línea de trabajo está en [%s](%s).\n\n%s\n\n## Archivos protegidos\n\n%s\n' % (n, titulo, marca, ant, plan, plan, cuerpo.strip(), protegidos))
    t = open('CHANGELOG.md').read(); i = t.index('<!-- SOMA_%d_' % ant)
    open('CHANGELOG.md', 'w').write(t[:i] + '<!-- %s -->\n### %s (%d)\n\n- %s\n\n' % (marca, registro[0], n, registro[1]) + t[i:])
    L = open('README.md').read().split('\n'); k = [j for j, l in enumerate(L) if '<!-- SOMA_%d_' % ant in l][-1]
    L.insert(k + 1, '- %s ([%d](docs/PARCHE_%d_%s.md)). <!-- %s -->' % (linea, n, n, arch, marca)); open('README.md', 'w').write('\n'.join(L))
    a = '"%s": (["docs/' % tema; cambia('tools/exporta_para_claude.py', a, a[:-5] + 'docs/PARCHE_%d_%s.md", "docs/' % (n, arch))
    a = [l for l in open('CLAUDE.md').read().split('\n') if l.startswith('  **%d** ' % ant)]
    if len(a) != 1:
        raise SystemExit('CLAUDE.md: la regla del %d sale %d veces' % (ant, len(a)))
    cambia('CLAUDE.md', a[0], a[0] + '\n  **%d** %s  <!-- %s -->' % (n, regla, marca))


def corre(*a, **k):
    return subprocess.run(a, cwd=k.get('cwd', R), capture_output=True, text=True)


def ultima(r):
    t = (r.stdout + r.stderr).strip().split('\n'); return t[-1]


def cierra(mensaje):
    print(ultima(corre('python3', 'tools/exporta_para_claude.py'))); print(ultima(corre('python3', 'tools/indice_docs.py'))); corre('git', 'add', '-A')
    a = corre('python3', 'tools/audit.py', '--strict'); print(ultima(a)); s = corre('python3', 'tools/pruebas_sintaxis.py'); print(ultima(s))
    if a.returncode or s.returncode:
        print('Sin commit: hay algo mal.'); return 1
    p = corre('sh', '-c', 'git diff --cached --name-only | grep -xFf protected.txt').stdout.strip()
    if p:
        print('OJO, archivos protegidos (hace falta permiso del autor):\n' + p)
    c = corre('git', 'commit', '-qm', mensaje); print(ultima(corre('git', 'log', '-1', '--oneline'))); return c.returncode


def verifica(dos):
    d = tempfile.mkdtemp(prefix='verifica_'); v = d + '/soma'; mal = 0
    corre('git', 'clone', '-q', '--shared', R, v); print(ultima(corre('git', 'log', '-1', '--oneline', cwd=v)), '\n  en', v, flush=True)
    r = corre('python3', 'tools/github_check.py', cwd=v); mal |= r.returncode; print('github_check', r.returncode, ultima(r), flush=True)
    r = corre('make', 'ci-rapido', cwd=v); t = r.stdout + r.stderr; open(d + '/pruebas.txt', 'w').write(t); mal |= r.returncode; print('make ci-rapido', r.returncode, (re.findall(r'^pruebas rapidas:.*', t, re.M) or [ultima(r)])[-1], '(%s/pruebas.txt)' % d, flush=True)      # SOMA_1296_GITHUB_VERDE: todas, no solo las de PC y Mac
    r = corre('make', 'ARCH=x86_64', 'WERROR=1', '-j%d' % (os.cpu_count() or 2), cwd=v); mal |= r.returncode; print('x86_64', r.returncode, flush=True)
    q = [('somapc_' + x) for x in ('1203', 'cd_1219', 's_1205', 'disco_1204', 'vga_1206', 'son_1207', 'juegos_1211')] if dos else []
    for x in q + ['somamac_1224', 'somamac_color_1226']:
        for _ in range(2):                          # con el equipo cargado, alguna de QEMU falla una vez
            r = subprocess.run(['python3', 'tests/prueba_%s.py' % x], cwd=v, capture_output=True, text=True, env=dict(os.environ, **({'PC_DOS': os.path.abspath(dos)} if dos else {})))
            if not r.returncode:
                break
        mal |= r.returncode; print(x, r.returncode, ultima(r), flush=True)
    print('TODO BIEN' if not mal else 'HAY FALLOS'); return 1 if mal else 0


def saca(commit, n, nombre, carpeta='.'):
    f = os.path.abspath(os.path.join(carpeta, 'parche_%s_%s.patch' % (n, nombre))); open(f, 'w').write(corre('git', 'format-patch', '-1', commit, '--stdout').stdout)
    d = tempfile.mkdtemp(prefix='aplica_') + '/soma'; corre('git', 'clone', '-q', '--shared', R, d); corre('git', 'checkout', '-q', '-B', 'x', corre('git', 'rev-parse', commit + '^').stdout.strip(), cwd=d)
    corre('git', 'config', 'user.name', 'prueba', cwd=d); corre('git', 'config', 'user.email', 'prueba@soma', cwd=d); corre('git', 'am', '-q', f, cwd=d)
    ig = corre('git', 'rev-parse', commit + '^{tree}').stdout == corre('git', 'rev-parse', 'HEAD^{tree}', cwd=d).stdout; print(f, 'igual' if ig else 'MAL'); return 0 if ig else 1


if __name__ == '__main__':
    a = sys.argv[1:]
    if len(a) == 2 and a[0] == 'cierra':
        sys.exit(cierra(a[1]))
    if a and a[0] == 'verifica':
        sys.exit(verifica(a[1] if len(a) > 1 else None))
    if len(a) in (4, 5) and a[0] == 'saca':
        sys.exit(saca(*a[1:]))
    print(__doc__); sys.exit(2)
