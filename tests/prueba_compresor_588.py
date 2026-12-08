#!/usr/bin/env python3
"""SOMA_588_COMPRESOR_AISLADO: el Compresor en QEMU con un pendrive de SOMA de verdad (tools/soma_disco.py, conectado por USB).
En x86_64 los archivos comprimidos se analizan en el proceso aislado arcsvc: el nucleo ya no lleva ningun lector de ZIP, TAR, 7z,
RAR ni ningun descompresor (se mira en build/x86_64/soma.elf). En Mi unidad se dejan ZIP, TAR.GZ, TAR.XZ, TAR.BZ2, GZ, 7z (tambien
con contrasena y nombres cifrados), RAR 4 y RAR 5 de muestra, un ZIP con rutas que intentan salirse y uno estropeado; se listan y se
extraen con las ordenes y, con el equipo apagado, se compara lo extraido byte a byte desde fuera.
    make ARCH=x86_64 && python3 tests/prueba_compresor_588.py"""
import io, os, re, subprocess, sys, tarfile, tempfile, time, zipfile, gzip, lzma, bz2, random
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.path.join(RAIZ, 'build', 'x86_64', 'soma.iso')
ELF = os.path.join(RAIZ, 'build', 'x86_64', 'soma.elf')
sys.path.insert(0, os.path.join(RAIZ, 'tools')); sys.path.insert(0, os.path.join(RAIZ, 'tests'))
import soma_disco as sd
import arc_462_muestras as rm
try:
    import py7zr
except ImportError:
    py7zr = None

def arbol():
    g = random.Random(588)
    t = {}
    for i in range(12):
        t['fotos/f%02d.txt' % i] = ('archivo %d del compresor aislado\n' % i * (50 + 40 * i)).encode()
    t['fotos/sub/grande.bin'] = bytes(g.randrange(256) if k % 7 == 0 else k & 0x3F for k in range(3 << 20))
    t['leeme.txt'] = 'acentos: canción, niño, árbol\n'.encode() * 20
    return t

def tar_de(t, modo):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode=modo) as z:
        for n, d in sorted(t.items()):
            ti = tarfile.TarInfo(n); ti.size = len(d); ti.mtime = 1700000000; z.addfile(ti, io.BytesIO(d))
    return b.getvalue()

def arranca(img, ordenes, d):
    raw = os.path.join(d, 'serie.txt')
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '2G', '-smp', '2', '-cdrom', ISO, '-boot', 'd',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none', '-no-reboot'],
                         stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    for _ in range(int(os.environ.get("ESPERA", "900"))):
        time.sleep(1)
        s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
    q.terminate()
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

def bloque(sal, o):
    p = sal.split('[CMD] ' + o + '\n')
    return p[1].split('[CMD-FIN]')[0] if len(p) > 1 else ''

def main():
    if not os.path.exists(ISO): print('falta', ISO); return 2
    nm = subprocess.run(['nm', ELF], capture_output=True, text=True).stdout
    quedan = [f for f in ('arc_zip_lista', 'arc_tar_siguiente', 'arc_7z_abre', 'arc_rar_abre', 'ainf_paso', 'arc_vdec', 'arc_gz_cabecera', 'arc_zip_saca')
              if re.search(r' [Tt] %s$' % f, nm, re.M)]
    t = arbol()
    zb = io.BytesIO()
    with zipfile.ZipFile(zb, 'w', zipfile.ZIP_DEFLATED) as z:
        for n, dd in sorted(t.items()): z.writestr(n, dd)
    mb = io.BytesIO()
    with zipfile.ZipFile(mb, 'w') as z:
        z.writestr('../../fuera.txt', b'no debe salir'); z.writestr('/absoluta.txt', b'tampoco'); z.writestr('bien/dentro.txt', b'dentro')
    roto = bytearray(zb.getvalue());
    for k in range(4000, 60000, 97): roto[k] ^= 0x5A
    archivos = {'fotos.zip': zb.getvalue(), 'datos.tar.gz': tar_de(t, 'w:gz'), 'datos.tar.xz': tar_de(t, 'w:xz'),
                'datos.tar.bz2': tar_de(t, 'w:bz2'), 'leeme.txt.gz': gzip.compress(t['leeme.txt']), 'malo.zip': mb.getvalue(), 'roto.zip': bytes(roto)}
    if py7zr:
        for nombre, clave in (('doc.7z', None), ('secreto.7z', 'abc588')):
            b = io.BytesIO()
            with py7zr.SevenZipFile(b, 'w', password=clave, header_encryption=bool(clave)) as z:
                for n, dd in sorted(t.items()): z.writestr(dd, n)
            archivos[nombre] = b.getvalue()
    import base64
    rars = {}
    for k in ('r4_lz', 'r5_lz', 'r4_ppm', 'r5_clave', 'r4_cab'):
        if k in rm.MUESTRAS:
            clave, files, b64 = rm.MUESTRAS[k]
            archivos[k + '.rar'] = base64.b64decode(b64); rars[k] = (clave, [(fn, rm.hazlo(sp)) for fn, sp in files])
    D = '/usuario/Descargas/'
    ordenes = ['@12000', 'comprimido ' + D + 'fotos.zip', 'comprimido ' + D + 'roto.zip']
    sal = {'fotos.zip': 'zip', 'datos.tar.gz': 'tgz', 'datos.tar.xz': 'txz', 'datos.tar.bz2': 'tbz', 'leeme.txt.gz': 'gz', 'malo.zip': 'malo'}
    if py7zr: sal.update({'doc.7z': '7z'})
    for k in rars: sal[k + '.rar'] = k
    for a, c in sal.items(): ordenes.append('extraer %s%s /usuario/Sal/%s' % (D, a, c) + (' -c ' + rars[c][0] if c in rars and rars[c][0] else ''))
    if py7zr: ordenes += ['comprimido ' + D + 'secreto.7z', 'extraer %ssecreto.7z /usuario/Sal/s7 -c abc588' % D]
    ordenes += ['extraer ' + D + 'roto.zip /usuario/Sal/roto', 'extraer ' + D + 'fotos.zip -p', 'uptime']
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), b'E' * 1000, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            u.mkdirs('/Descargas')
            for n, dd in archivos.items(): u.escribir('/Descargas/' + n, dd)
        s = arranca(img, ordenes, d)
        with open(img, 'rb') as f:
            i = sd.analizar(sd.Disco(f, sd.IMAGEN_SECT))
            u = sd.ExFat(sd.Disco(f, sd.IMAGEN_SECT), i['parts'][3].lba, i['parts'][3].n)
            def lee(r):
                try: return u.leer(r)
                except sd.ErrorDisco: return None
            def igual(base, arb):
                mal = [n for n, dd in arb.items() if lee(base + '/' + n) != dd]
                return not mal, mal[:3]
            res = {c: igual('/Sal/' + c, t) for c in ('zip', 'tgz', 'txz', 'tbz')}
            if py7zr: res['7z'] = igual('/Sal/7z', t); res['s7'] = igual('/Sal/s7', t)
            for k, (clave, files) in rars.items(): res[k] = igual('/Sal/' + k, dict(files))
            gz_ok = lee('/Sal/gz/leeme.txt') == t['leeme.txt']
            malo = sorted(r for r, es_dir, _ in u.recorrer('/Sal/malo')) if u.existe('/Sal/malo') else []
            fuera = [r for r, _, _ in u.recorrer('/') if (r.endswith('fuera.txt') or r.endswith('absoluta.txt')) and not r.startswith('/Sal/malo/')]
            p_nada = not u.existe('/Descargas/fotos')
            roto_vacio = not u.existe('/Sal/roto/fotos/sub/grande.bin') and lee('/Sal/roto/leeme.txt') == t['leeme.txt']
    lista = bloque(s, 'comprimido ' + D + 'fotos.zip')
    pruebas = [
        ('el nucleo ya no lleva lectores ni descompresores (%s)' % (', '.join(quedan) or 'ninguno'), not quedan),
        ('lista el ZIP', 'f00.txt' in lista and 'grande.bin' in lista),
        ('un ZIP estropeado no rompe nada al listar (%s)' % bloque(s, 'comprimido ' + D + 'roto.zip').strip()[:70], '[CMD] comprimido ' + D + 'roto.zip' in s),
    ]
    for c, (ok, mal) in res.items(): pruebas.append(('extrae %s byte a byte%s' % (c, '' if ok else ' (mal: %s)' % mal), ok))
    pruebas += [
        ('extrae un GZ suelto', gz_ok),
        ('las rutas que se salen se quedan dentro de la carpeta (%s)' % ', '.join(fuera), not fuera and any(r.endswith('bien/dentro.txt') for r in malo) and any(r.endswith('/Sal/malo/fuera.txt') for r in malo)),
        ('el ZIP estropeado: lo sano sale, lo danado se dice y no se deja a medias', roto_vacio and 'con error' in bloque(s, 'extraer ' + D + 'roto.zip /usuario/Sal/roto')),
        ('-p prueba sin escribir', bloque(s, 'extraer ' + D + 'fotos.zip -p').strip() != '' and p_nada),
        ('el sistema sigue vivo', '[CMD] uptime' in s),
    ]
    malp = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if malp: print(s[-4000:])
    print('prueba_compresor_588: %d de %d' % (len(pruebas) - len(malp), len(pruebas)))
    return 1 if malp else 0

if __name__ == '__main__':
    sys.exit(main())
