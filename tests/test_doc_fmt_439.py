"""SOMA_439_PARRAFO: el formato de parrafo (sangrias, espaciado, interlineado, saltos y tabulaciones) en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 3, ODT y DOCX dan lo mismo
  - el XML que se escribe (DOCX en el orden del esquema; ODT con un estilo por combinacion)
  - LibreOffice: su ODT plano lleva cada propiedad, y lo que reescribe en DOCX y ODT vale lo mismo en SOMA (lo puesto o lo del
    estilo: los estilos que escribe SOMA dicen lo mismo que los de dentro)
  - python-docx lee el DOCX de SOMA y SOMA lee uno de python-docx; un salto de pagina de Word (w:br type=page) en medio y al final
  - fuzz del lector con SOMA-DOC 3 roto (con ASan)
    python3 tests/test_doc_fmt_439.py"""
import os, random, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc439_")
exe = os.path.join(d, "doc_cli_439")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_439.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def casi(a, b, tol=2):
    """las mismas lineas; las posiciones de las tabulaciones, +- tol twips (LibreOffice redondea a centesimas de mm)"""
    la, lb = a.splitlines(), b.splitlines()
    if len(la) != len(lb): return False
    for x, y in zip(la, lb):
        cx, fx = x.rsplit("|", 1); cy, fy = y.rsplit("|", 1)
        xs, ys = fx.split(";", 1) + [""], fy.split(";", 1) + [""]
        if cx != cy or xs[0] != ys[0]: return False
        ta, tb = xs[1].split(), ys[1].split()
        if len(ta) != len(tb): return False
        for p, q in zip(ta, tb):
            pa, pb = p.split("/"), q.split("/")
            if pa[1:] != pb[1:] or abs(int(pa[0]) - int(pb[0])) > tol: return False
    return True
if r.returncode == 0:
    for e in ("sdoc", "odt", "docx"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "demo." + e + ": " + s.stderr[:200])
    base = run("lee", "demo.sdoc").stdout; vale = run("vale", "demo.sdoc").stdout
    ck("0|0|Sangria de primera linea de 1,25 cm, interlineado 1,5 y 12 pt despues.|52,0,0,0,0,709,0,240,150\n" in base, "el ejemplo: primera linea, 1,5 y despues\n" + base[:400])
    ck("|39,0,0,1134,567,-567,0,0,200\n" in base and "|40,0,2,0,0,0,120,0,360\n" in base and "|32,4,1,0,0,0,0,0,400\n" in base, "francesa, exacto, minimo")
    ck(";4536/2/1\n" in base and ";2268/0/0 4536/1/2 7371/3/3\n" in base and "|En una pagina nueva.|0,1," in base, "tabulaciones y salto")
    for e in ("odt", "docx"):
        s = run("lee", "demo." + e); ck(s.returncode == 0 and s.stdout == base, "ida y vuelta " + e + ":\n" + "\n".join(l for l in s.stdout.splitlines() if l not in base.splitlines())[:900])
    ck(open(os.path.join(d, "demo.sdoc"), "rb").read().startswith(b"SOMA-DOC 3\n"), "SOMA-DOC 3")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); zd = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for zz, nom in ((zo, "ODT"), (zd, "DOCX")):
        for p in zz.namelist():
            if p.endswith(".xml"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    w = zd.read("word/document.xml").decode()
    ck('<w:keepNext/>' in w and '<w:pageBreakBefore/>' in w and '<w:keepLines/>' in w and '<w:ind w:left="1134" w:right="567" w:hanging="567"/>' in w
       and '<w:spacing w:after="240" w:line="360" w:lineRule="auto"/>' in w and '<w:spacing w:before="120" w:line="360" w:lineRule="exact"/>' in w
       and '<w:tab w:val="right" w:leader="dot" w:pos="4536"/>' in w and '<w:tab w:val="decimal" w:leader="underscore" w:pos="7371"/>' in w, "propiedades en el DOCX")
    ck(w.index("<w:keepNext/>") < w.index('<w:jc w:val="center"/>'), "DOCX: en el orden del esquema")
    c = zo.read("content.xml").decode()
    ck('fo:text-indent="1.251cm"' in c and 'fo:line-height="150%"' in c and 'style:line-height-at-least="0.706cm"' in c   # SOMA_440_PAGINA: cm exactos (1440 / 2,54) and 'fo:break-before="page"' in c
       and 'fo:keep-together="always"' in c and 'style:type="right" style:leader-style="dotted"' in c and 'style:type="char" style:char=","' in c, "propiedades en el ODT")
    ck(c.count('style:family="paragraph" style:parent-style-name="Standard"><style:paragraph-properties') >= 6, "un estilo Q por combinacion")
    # python-docx
    try:
        import docx
        from docx.shared import Pt, Cm
        from docx.enum.text import WD_TAB_ALIGNMENT, WD_TAB_LEADER, WD_LINE_SPACING
        dd = docx.Document(os.path.join(d, "demo.docx"))
        ps = dd.paragraphs
        ck(ps[1].paragraph_format.first_line_indent == Cm(1.25) or abs(ps[1].paragraph_format.first_line_indent - Cm(1.25)) < 700, "python-docx: primera linea")
        ck(ps[1].paragraph_format.line_spacing == 1.5 and ps[1].paragraph_format.space_after == Pt(12), "python-docx: 1,5 y 12 pt")
        ck(ps[2].paragraph_format.left_indent == 1134 * 635 and ps[2].paragraph_format.first_line_indent == -567 * 635, "python-docx: francesa")
        ck(ps[3].paragraph_format.line_spacing_rule == WD_LINE_SPACING.EXACTLY and ps[3].paragraph_format.line_spacing == Pt(18), "python-docx: exacto")
        ck(ps[0].paragraph_format.keep_with_next and ps[7].paragraph_format.page_break_before and ps[4].paragraph_format.keep_together, "python-docx: marcas")
        ts = list(ps[6].paragraph_format.tab_stops)
        ck(len(ts) == 3 and ts[1].alignment == WD_TAB_ALIGNMENT.CENTER and ts[2].alignment == WD_TAB_ALIGNMENT.DECIMAL and ts[0].position == 2268 * 635, "python-docx: tabulaciones")
        nd = docx.Document()
        p = nd.add_paragraph("Con sangria"); p.paragraph_format.left_indent = Cm(2); p.paragraph_format.first_line_indent = Cm(-1)
        p.paragraph_format.space_before = Pt(6); p.paragraph_format.space_after = Pt(3); p.paragraph_format.line_spacing = 2.0
        p = nd.add_paragraph("Al menos"); p.paragraph_format.line_spacing_rule = WD_LINE_SPACING.AT_LEAST; p.paragraph_format.line_spacing = Pt(20)
        p.paragraph_format.keep_with_next = True; p.paragraph_format.page_break_before = True
        p = nd.add_paragraph("Uno\tdos"); p.paragraph_format.tab_stops.add_tab_stop(Cm(8), WD_TAB_ALIGNMENT.RIGHT, WD_TAB_LEADER.DOTS)
        nd.save(os.path.join(d, "py.docx"))
        s = run("lee", "py.docx")
        ck(s.stdout == "0|0|Con sangria|61,0,0,1134,0,-567,120,60,200\n0|0|Al menos|32,3,1,0,0,0,0,0,400\n0|0|Uno\tdos|0,0,0,0,0,0,0,0,0;4535/2/1\n",
           "SOMA lee el formato de python-docx:\n" + s.stdout + s.stderr[:300])
    except ImportError:
        print("(sin python-docx: se salta)")
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    if so:
        lo = os.path.join(d, "lo"); os.makedirs(lo, exist_ok=True)
        prof = "-env:UserInstallation=file://" + os.path.join(d, "perfil")
        subprocess.run([so, prof, "--headless", "--convert-to", "fodt", "--outdir", lo, os.path.join(d, "demo.odt")], capture_output=True, timeout=180)
        p = os.path.join(lo, "demo.fodt")
        f = open(p, encoding="utf-8").read() if os.path.exists(p) else ""
        ck('fo:text-indent="0.4925in"' in f or 'fo:text-indent="1.25cm"' in f or 'fo:text-indent="0.492' in f, "LibreOffice entiende la primera linea")
        ck('fo:line-height="150%"' in f and 'fo:break-before="page"' in f and 'style:line-height-at-least=' in f and 'style:type="char"' in f, "LibreOffice entiende el ODT de SOMA")
        for src, dst in (("demo.odt", "docx"), ("demo.docx", "odt")):
            subprocess.run([so, prof, "--headless", "--convert-to", dst, "--outdir", lo, os.path.join(d, src)], capture_output=True, timeout=180)
            p = os.path.join(lo, "demo." + dst)
            ck(os.path.exists(p), "LibreOffice convierte " + src + " a " + dst)
            if os.path.exists(p):
                s = run("vale", p)
                ck(s.returncode == 0 and casi(s.stdout, vale), "el " + dst + " de LibreOffice vale lo mismo:\n" + "\n".join(l for l in s.stdout.splitlines() if l not in vale.splitlines())[:900])
                os.remove(p)
    else:
        print("(sin LibreOffice: se salta)")
    # saltos de pagina de Word: w:br type=page en medio (parte el parrafo) y al final (es del siguiente)
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'
    docxml = ('<?xml version="1.0"?><w:document ' + W + '><w:body>'
        '<w:p><w:pPr><w:pStyle w:val="Heading1"/></w:pPr><w:r><w:t>antes</w:t></w:r><w:r><w:br w:type="page"/><w:t>despues</w:t></w:r></w:p>'
        '<w:p><w:r><w:t>fin de pagina</w:t></w:r><w:r><w:br w:type="page"/></w:r></w:p>'
        '<w:p><w:pPr><w:ind w:left="-200" w:hanging="300"/><w:rPr><w:spacing w:val="40"/></w:rPr></w:pPr><w:r><w:t>siguiente</w:t></w:r></w:p>'
        '</w:body></w:document>')
    zp = os.path.join(d, "saltos.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", docxml)
    s = run("lee", zp)
    ck(s.stdout == "1|0|antes|0,0,0,0,0,0,0,0,0\n1|0|despues|0,1,0,0,0,0,0,0,0\n0|0|fin de pagina|0,0,0,0,0,0,0,0,0\n0|0|siguiente|5,1,0,-200,0,-300,0,0,0\n",
       "saltos de pagina de Word y el espaciado de letra no es de parrafo:\n" + s.stdout + s.stderr[:300])
    # fuzz
    random.seed(432)
    orig = open(os.path.join(d, "demo.sdoc"), "rb").read()
    for k in range(150):
        b = bytearray(orig)
        for _ in range(random.randint(1, 12)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 -\nAPQab")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1), "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("%s: %d comprobaciones, %d fallos" % ("OK" if not fallos else "MAL", n, fallos))
sys.exit(1 if fallos else 0)
