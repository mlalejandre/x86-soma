"""SOMA_455_VINCULOS: los vinculos en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 7, ODT y DOCX dan lo mismo (un vinculo con una parte en negrita y una direccion con & y ?,
    un correo, una direccion con parentesis y tildes, uno en una celda y otro en el pie de pagina); el Markdown, los del cuerpo
  - el XML que se escribe (DOCX: w:hyperlink con su relacion externa, tambien en el pie, y el estilo Hyperlink; ODT: text:a),
    bien formado
  - LibreOffice: lo que reescribe en DOCX y ODT vuelve igual a SOMA
  - python-docx lee los vinculos de SOMA (con su direccion)
  - Word: w:hyperlink con w:anchor (una marca), el campo HYPERLINK partido en varios trozos (con \\o y \\l), w:fldSimple; lo
    roto (una relacion que no existe o con espacios) deja el texto sin vinculo
  - fuzz del lector con SOMA-DOC 7 roto (con ASan)
    python3 tests/test_doc_fmt_455.py"""
import os, random, re, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc455_")
exe = os.path.join(d, "doc_cli_455")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_455.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
if r.returncode == 0:
    for e in ("sdoc", "docx", "odt", "md"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "escribe demo." + e + ": " + s.stderr[:300])
    base = run("lee", "demo.sdoc").stdout
    ck("[la web de **SOMA**](https://www.soma.es/ayuda?a=1&b=2)" in base and "[ana@correo.es](mailto:ana@correo.es)" in base
       and "[Artículo](https://es.wikipedia.org/wiki/España_%28país%29)" in base and "[duckduckgo](https://duckduckgo.com/)" in base
       and "Z1 Pie: [www.soma.es](https://www.soma.es)" in base, "el ejemplo, en SOMA-DOC 7:\n" + base)
    ck(open(os.path.join(d, "demo.sdoc"), encoding="utf-8").read().startswith("SOMA-DOC 7\n"), "SOMA-DOC 7")
    for e in ("docx", "odt"):
        s = run("lee", "demo." + e)
        ck(s.returncode == 0 and s.stdout == base, e + " ida y vuelta:\n" + s.stdout + s.stderr[:300])
    s = run("lee", "demo.md")
    cuerpo = [l for l in base.splitlines() if not l.startswith("Z") and not l.startswith("|")]
    ck(s.returncode == 0 and [l for l in s.stdout.splitlines() if not l.startswith("|")] == cuerpo, "Markdown ida y vuelta (el cuerpo):\n" + s.stdout)
    # el XML
    z = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for nom in z.namelist():
        if nom.endswith(".xml") or nom.endswith(".rels"):
            try: xml.dom.minidom.parseString(z.read(nom))
            except Exception as ex: ck(False, "DOCX: " + nom + " mal formado: " + str(ex))
    doc = z.read("word/document.xml").decode(); rels = z.read("word/_rels/document.xml.rels").decode()
    ids = re.findall(r'<w:hyperlink r:id="(rIdU\d+)"', doc)
    ck(len(ids) == 4, "DOCX: cuatro w:hyperlink en el cuerpo: " + str(ids))
    for i in set(ids):
        ck(re.search(r'<Relationship Id="%s" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="[^"]+" TargetMode="External"/>' % i, rels) is not None, "DOCX: la relacion " + i)
    ck('Target="https://www.soma.es/ayuda?a=1&amp;b=2"' in rels, "DOCX: el & escapado")
    ck("word/_rels/footer1.xml.rels" in z.namelist() and "hyperlink" in z.read("word/_rels/footer1.xml.rels").decode() and "<w:hyperlink" in z.read("word/footer1.xml").decode(), "DOCX: el vinculo del pie, con su relacion")
    ck('w:styleId="Hyperlink"' in z.read("word/styles.xml").decode() and '<w:rStyle w:val="Hyperlink"/>' in doc, "DOCX: el estilo Hyperlink")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt"))
    for nom in ("content.xml", "styles.xml"):
        try: xml.dom.minidom.parseString(zo.read(nom))
        except Exception as ex: ck(False, "ODT: " + nom + " mal formado: " + str(ex))
    c = zo.read("content.xml").decode()
    ck(c.count("<text:a ") == 4 and 'xlink:href="mailto:ana@correo.es"' in c and "<text:a" in zo.read("styles.xml").decode(), "ODT: text:a (y el del pie, en styles.xml)")
    # python-docx
    try:
        import docx
        dd = docx.Document(os.path.join(d, "demo.docx"))
        hl = [(h.text, h.address) for p in dd.paragraphs for h in p.hyperlinks]
        ck(("la web de SOMA", "https://www.soma.es/ayuda?a=1&b=2") in hl and ("ana@correo.es", "mailto:ana@correo.es") in hl, "python-docx lee los vinculos: " + str(hl))
    except ImportError:
        print("(sin python-docx: se salta)")
    except AttributeError:
        print("(python-docx sin Paragraph.hyperlinks: se salta)")
    # lo de Word
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
    body = ('<w:p><w:hyperlink r:id="rId8" w:history="1"><w:r><w:rPr><w:rStyle w:val="Hyperlink"/></w:rPr><w:t>uno</w:t></w:r></w:hyperlink><w:r><w:t xml:space="preserve"> y </w:t></w:r>'
            '<w:hyperlink w:anchor="_Toc123"><w:r><w:t>dos</w:t></w:r></w:hyperlink></w:p>'
            '<w:p><w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> HYPERLINK "https://ejemplo.es/</w:instrText></w:r>'
            '<w:r><w:instrText xml:space="preserve">largo?x=1" \\o "un consejo" </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r>'
            '<w:r><w:rPr><w:b/></w:rPr><w:t>tres</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r><w:r><w:t xml:space="preserve"> fuera</w:t></w:r></w:p>'
            '<w:p><w:fldSimple w:instr=" HYPERLINK \\l &quot;marca&quot; "><w:r><w:t>cuatro</w:t></w:r></w:fldSimple><w:r><w:t xml:space="preserve"> </w:t></w:r>'
            '<w:fldSimple w:instr=" HYPERLINK mailto:x@y.es "><w:r><w:t>cinco</w:t></w:r></w:fldSimple></w:p>'
            '<w:p><w:hyperlink r:id="rIdNo"><w:r><w:t>seis</w:t></w:r></w:hyperlink><w:hyperlink r:id="rIdEsp"><w:r><w:t>siete</w:t></w:r></w:hyperlink><w:r><w:t>ocho</w:t></w:r></w:p>')
    rels = ('<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rId8" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="https://www.uno.es/?a=1&amp;b=2" TargetMode="External"/>'
            '<Relationship Id="rIdEsp" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink" Target="http://con espacio.es" TargetMode="External"/></Relationships>')
    zp = os.path.join(d, "word.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", '<?xml version="1.0"?><w:document ' + W + '><w:body>' + body + '</w:body></w:document>')
        zz.writestr("word/_rels/document.xml.rels", rels)
    s = run("lee", zp)
    esperado = ("[uno](https://www.uno.es/?a=1&b=2) y [dos](#_Toc123)\n[**tres**](https://ejemplo.es/largo?x=1) fuera\n[cuatro](#marca) [cinco](mailto:x@y.es)\nseissieteocho\n")
    ck(s.returncode == 0 and s.stdout == esperado, "Word: w:hyperlink (r:id y w:anchor), HYPERLINK partido, fldSimple y lo roto:\n" + s.stdout + s.stderr[:300])
    O = 'xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:xlink="http://www.w3.org/1999/xlink"'
    c = ('<?xml version="1.0"?><office:document-content ' + O + '><office:body><office:text>'
         '<text:p>a <text:a xlink:href="https://x.es/">b <text:span>c</text:span></text:a> d <text:a xlink:href="con espacio">e</text:a> <text:a>f</text:a></text:p>'
         '</office:text></office:body></office:document-content>')
    zp = os.path.join(d, "lo.odt")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("mimetype", "application/vnd.oasis.opendocument.text"); zz.writestr("content.xml", c)
    s = run("lee", zp)
    ck(s.returncode == 0 and s.stdout == "a [b c](https://x.es/) d e f\n", "ODT: text:a con un span dentro; una direccion mala o sin ella, texto:\n" + s.stdout + s.stderr[:300])
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    if so:
        lo = os.path.join(d, "lo"); os.makedirs(lo, exist_ok=True)
        prof = "-env:UserInstallation=file://" + os.path.join(d, "perfil")
        def conv(src, dst, sub):
            o = os.path.join(lo, sub); os.makedirs(o, exist_ok=True)
            subprocess.run([so, prof, "--headless", "--convert-to", dst, "--outdir", o, os.path.join(d, src)], capture_output=True, timeout=240)
            p = os.path.join(o, os.path.splitext(src)[0] + "." + dst)
            return p if os.path.exists(p) else None
        for src, dst in (("demo.odt", "docx"), ("demo.docx", "odt")):
            p = conv(src, dst, src.replace(".", "_"))
            ck(p is not None, "LibreOffice convierte " + src + " a " + dst)
            if p:
                s = run("lee", p)
                limpio = s.stdout.replace("https://www.soma.es/)", "https://www.soma.es)")   # LibreOffice anade la barra
                ck(s.returncode == 0 and limpio == base, "el " + dst + " de LibreOffice (de " + src + ") vuelve igual:\n" + s.stdout[:900] + s.stderr[:300])
    else:
        print("(sin LibreOffice: se salta)")
    # fuzz
    sd = open(os.path.join(d, "demo.sdoc"), "rb").read()
    random.seed(455)
    for k in range(200):
        b = bytearray(sd)
        for _ in range(random.randint(1, 10)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 -\nUAPZ:/.%()[]<>\"")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1) and "ERROR: AddressSanitizer" not in s.stderr and "LeakSanitizer" not in s.stderr and "runtime error" not in s.stderr, "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_455: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
