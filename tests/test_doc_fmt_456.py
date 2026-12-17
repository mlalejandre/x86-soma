"""SOMA_456_INDICE: el indice en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC, DOCX y ODT dan lo mismo (las lineas con sus estilos Indice 1 a 3, su tabulador a la derecha
    con puntos y su vinculo al titulo); en Markdown, cada linea es un vinculo a su titulo
  - el XML: DOCX con el campo TOC, los estilos TOC1..3, cada titulo con su marca (_Toc...) y cada linea con w:anchor a ella; ODT con
    text:bookmark, xlink:href="#_Toc..." y los estilos Contents 1..3
  - python-docx ve los estilos "toc 1..3"
  - un indice de Word (hipervinculos a _Toc... y los numeros en campos PAGEREF) va a los titulos
  - LibreOffice: lo que reescribe en DOCX y ODT vuelve igual (tambien con los tabuladores contados desde el margen)
    python3 tests/test_doc_fmt_456.py"""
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
d = tempfile.mkdtemp(prefix="doc456_")
exe = os.path.join(d, "doc_cli_456")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_456.c"] + S + ["-o", exe]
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
    ck(base.startswith("1|Manual de SOMA\n0|Contenido:\n7|[Manual de SOMA\\t1](#Manual%20de%20SOMA) |tab 9638 2 1\n")
       and "8|[Instalar en un USB\\t3](#Instalar%20en%20un%20USB) |tab 9638 2 1\n9|[Con Windows y macOS\\t3](#Con%20Windows%20y%20macOS)" in base
       and '7|[Preguntas "frecuentes"\\t3](#Preguntas%20%22frecuentes%22)' in base, "el ejemplo (el indice detras de \"Contenido:\"):\n" + base)
    for e in ("docx", "odt"):
        s = run("lee", "demo." + e)
        ck(s.returncode == 0 and s.stdout == base, e + " ida y vuelta (los estilos del indice, sus tabuladores y sus vinculos a los titulos):\n" + s.stdout + s.stderr[:300])
    md = open(os.path.join(d, "demo.md"), encoding="utf-8").read()
    ck("[Primeros pasos\t2](#Primeros%20pasos)" in md, "Markdown: cada linea, un vinculo a su titulo:\n" + md)
    # el XML
    z = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for nom in z.namelist():
        if nom.endswith(".xml") or nom.endswith(".rels"):
            try: xml.dom.minidom.parseString(z.read(nom))
            except Exception as ex: ck(False, "DOCX: " + nom + " mal formado: " + str(ex))
    doc = z.read("word/document.xml").decode()
    ck(doc.count('w:fldCharType="begin"') == 1 and 'TOC \\o "1-3" \\h \\z \\u' in doc and doc.count('w:fldCharType="end"') == 1, "DOCX: el indice, dentro de un campo TOC")
    ck(doc.count('<w:pStyle w:val="TOC1"/>') == 3 and doc.count('<w:pStyle w:val="TOC2"/>') == 1 and doc.count('<w:pStyle w:val="TOC3"/>') == 1, "DOCX: los estilos TOC1..3")
    anclas = re.findall(r'<w:hyperlink w:anchor="(_Toc[0-9A-F]{8})"', doc); marcas = re.findall(r'<w:bookmarkStart w:id="\d+" w:name="(_Toc[0-9A-F]{8})"/>', doc)
    ck(len(anclas) == 5 and sorted(anclas) == sorted(marcas), "DOCX: cada linea va a la marca de su titulo: %s / %s" % (anclas, marcas))
    ck('w:styleId="TOC1"' in z.read("word/styles.xml").decode(), "DOCX: el estilo TOC1 definido")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); c = zo.read("content.xml").decode()
    ck(len(re.findall(r'<text:bookmark text:name="(_Toc[0-9A-F]{8})"/>', c)) == 5 and len(re.findall(r'xlink:href="#_Toc[0-9A-F]{8}"', c)) == 5 and "Contents_20_1" in zo.read("styles.xml").decode(), "ODT: marcas, vinculos y estilos")
    # python-docx: los estilos
    try:
        import docx
        dd = docx.Document(os.path.join(d, "demo.docx"))
        st = [p.style.name for p in dd.paragraphs]
        ck(st.count("toc 1") == 3 and st.count("toc 2") == 1 and st.count("toc 3") == 1, "python-docx ve los estilos toc 1..3: " + str(st))
    except ImportError:
        print("(sin python-docx: se salta)")
    # un indice de Word: hipervinculos a _Toc... y los numeros en campos PAGEREF
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
    def linea(est, anc, txt, pag):
        return ('<w:p><w:pPr><w:pStyle w:val="%s"/><w:tabs><w:tab w:val="right" w:leader="dot" w:pos="9350"/></w:tabs></w:pPr>' % est
                + '<w:hyperlink w:anchor="%s" w:history="1"><w:r><w:t>%s</w:t></w:r><w:r><w:tab/></w:r>' % (anc, txt)
                + '<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> PAGEREF %s \\h </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>%s</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:hyperlink></w:p>' % (anc, pag))
    body = ('<w:p><w:pPr><w:pStyle w:val="TOCHeading"/></w:pPr><w:r><w:t>Contenido</w:t></w:r></w:p>'
            '<w:p><w:pPr><w:pStyle w:val="TOC1"/></w:pPr><w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> TOC \\o "1-3" \\h \\z \\u </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r></w:p>'
            + linea("TOC1", "_Toc111", "Primero", "2") + linea("TOC2", "_Toc222", "Segundo", "3") +
            '<w:p><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>'
            '<w:p><w:pPr><w:pStyle w:val="Heading1"/></w:pPr><w:bookmarkStart w:id="0" w:name="_Toc111"/><w:r><w:t>Primero</w:t></w:r><w:bookmarkEnd w:id="0"/></w:p>'
            '<w:p><w:pPr><w:pStyle w:val="Heading2"/></w:pPr><w:bookmarkStart w:id="1" w:name="_Toc222"/><w:r><w:t>Segundo</w:t></w:r><w:bookmarkEnd w:id="1"/></w:p>')
    zp = os.path.join(d, "word.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", '<?xml version="1.0"?><w:document ' + W + '><w:body>' + body + '</w:body></w:document>')
    s = run("lee", zp)
    esperado = ("0|Contenido\n7|\n7|[Primero\\t2](#Primero) |tab 9350 2 1\n8|[Segundo\\t3](#Segundo) |tab 9350 2 1\n0|\n1|Primero\n2|Segundo\n")
    ck(s.returncode == 0 and s.stdout == esperado, "Word: su indice (hipervinculos a _Toc, PAGEREF) va a los titulos:\n" + s.stdout + s.stderr[:300])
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
                ck(s.returncode == 0 and s.stdout == base, "el " + dst + " de LibreOffice (de " + src + ") vuelve igual:\n" + s.stdout[:1500] + s.stderr[:300])
    else:
        print("(sin LibreOffice: se salta)")
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_456: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
