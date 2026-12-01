"""SOMA_440_PAGINA: la pagina, el encabezado y el pie en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 4, ODT y DOCX dan lo mismo (Carta apaisada, margenes propios, encabezado con formato y
    tabulacion, pie con el numero, la primera pagina distinta con su pie, numeracion desde el 3; y un A5 con "Pagina X de Y")
  - el XML que se escribe: DOCX (sectPr en el orden del esquema, partes y relaciones de los encabezados, w:fldSimple) y ODT
    (diseño de pagina, paginas maestras, "First Page" con la siguiente, page-number y page-count); todo XML bien formado
  - LibreOffice: lo que reescribe en DOCX y ODT vuelve igual a SOMA (la pagina, +-3 twips por las pulgadas) y, al imprimirlo, los
    campos salen con su valor en cada pagina, del tamano de la pagina y con el mismo numero de paginas en ODT y en DOCX
  - python-docx lee el DOCX de SOMA (seccion, encabezados, primera pagina distinta) y SOMA lee uno de python-docx
  - campos de Word con w:fldChar (begin / instrText / separate / end) y anidados; el resultado guardado no se duplica
  - un ODT o DOCX danado con texto UTF-8 roto se lee con "?" en su sitio
  - fuzz del lector con SOMA-DOC 4 roto (con ASan)
    python3 tests/test_doc_fmt_440.py"""
import os, random, re, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc440_")
exe = os.path.join(d, "doc_cli_440")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_440.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def pagina(s):
    for l in s.splitlines():
        if l.startswith("G "): return [int(v) for v in l.split()[1:]]
    return []
def casi(a, b, sin_cab=False, sin_pie=False):
    """la misma salida; la pagina +-3 twips (LibreOffice guarda en pulgadas); sin encabezado (o pie), su distancia no cuenta"""
    la, lb = a.splitlines(), b.splitlines()
    if len(la) != len(lb): return False
    for x, y in zip(la, lb):
        if x.startswith("G ") and y.startswith("G "):
            px, py = [int(v) for v in x.split()[1:]], [int(v) for v in y.split()[1:]]
            for k, (u, v) in enumerate(zip(px, py)):
                if (k == 6 and sin_cab) or (k == 7 and sin_pie): continue
                if abs(u - v) > 3: return False
        elif re.sub(r"\|T(\d+)/", "|T/", x) != re.sub(r"\|T(\d+)/", "|T/", y): return False
    return True
if r.returncode == 0:
    for e in ("sdoc", "odt", "docx"):
        for q in ("demo", "simple"):
            s = run(q, q + "." + e); ck(s.returncode == 0, q + "." + e + ": " + s.stderr[:200])
    base = run("lee", "demo.sdoc").stdout; simple = run("lee", "simple.sdoc").stdout
    ck(base.startswith("G 15840 12240 1701 1417 1134 851 567 454 3 1\n"), "la pagina del ejemplo:\n" + base[:200])
    ck("Z0|0|0|Informe anual\tConfidencial|@0:1,1F4E79|T13855/2\nZ0|0|0|Segunda línea del encabezado\nZ1|0|2|{P}\nZ3|0|1|Portada — {N} páginas\nC|71|Portada del informe|1\n" in base, "las zonas del ejemplo:\n" + base)
    ck(simple == "G 8391 11906 1134 1134 1134 1134 708 567 1 0\nZ1|0|1|Página {P} de {N}\nC|71|Portada del informe|1\n", "el A5:\n" + simple)
    for q, ref in (("demo", base), ("simple", simple)):
        for e in ("odt", "docx"):
            s = run("lee", q + "." + e); ck(s.returncode == 0 and s.stdout == ref, "ida y vuelta " + q + "." + e + ":\n" + s.stdout[:600] + s.stderr[:300])
    ck(open(os.path.join(d, "demo.sdoc"), "rb").read().startswith(b"SOMA-DOC 4\nG "), "SOMA-DOC 4")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); zd = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for zz, nom in ((zo, "ODT"), (zd, "DOCX")):
        for p in zz.namelist():
            if p.endswith(".xml") or p.endswith(".rels"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    # DOCX
    w = zd.read("word/document.xml").decode(); ct = zd.read("[Content_Types].xml").decode(); rl = zd.read("word/_rels/document.xml.rels").decode()
    sec = w[w.index("<w:sectPr>"):]
    ck('<w:pgSz w:w="15840" w:h="12240" w:orient="landscape"/>' in sec and '<w:pgMar w:top="1701" w:right="851" w:bottom="1417" w:left="1134" w:header="567" w:footer="454" w:gutter="0"/>' in sec
       and '<w:pgNumType w:start="3"/>' in sec and "<w:titlePg/>" in sec, "DOCX: la seccion\n" + sec)
    ck(sec.index("Reference") < sec.index("<w:pgSz") < sec.index("<w:pgMar") < sec.index("<w:pgNumType") < sec.index("<w:titlePg/>"), "DOCX: la seccion, en el orden del esquema")
    ck(sorted(p for p in zd.namelist() if re.match(r"word/(header|footer)\d\.xml", p)) == ["word/footer1.xml", "word/footer2.xml", "word/header1.xml", "word/header2.xml"], "DOCX: las cuatro partes (la cabecera de la portada, vacia)")
    ck(ct.count("wordprocessingml.header+xml") == 2 and ct.count("wordprocessingml.footer+xml") == 2 and rl.count("/relationships/header") == 2 and rl.count("/relationships/footer") == 2, "DOCX: tipos y relaciones")
    ck('w:type="first" r:id="rId12"' in sec and 'w:type="default" r:id="rId11"' in sec, "DOCX: las referencias")
    f1 = zd.read("word/footer1.xml").decode(); f2 = zd.read("word/footer2.xml").decode(); h2 = zd.read("word/header2.xml").decode()
    ck('<w:fldSimple w:instr=" PAGE "><w:r><w:t>1</w:t></w:r></w:fldSimple>' in f1 and '<w:fldSimple w:instr=" NUMPAGES ">' in f2 and "<w:p/>" in h2, "DOCX: los campos y la cabecera vacia de la portada")
    # ODT
    sty = zo.read("styles.xml").decode(); con = zo.read("content.xml").decode()
    ck('fo:page-width="27.940cm" fo:page-height="21.590cm" style:print-orientation="landscape" fo:margin-top="1.000cm" fo:margin-bottom="0.801cm" fo:margin-left="2.000cm" fo:margin-right="1.501cm"' in sty, "ODT: el diseño de pagina\n" + sty[sty.find("<style:page-layout"):][:500])
    ck('<style:header-style><style:header-footer-properties fo:min-height="2.000cm" fo:margin-bottom="0.250cm"' in sty and '<style:footer-style><style:header-footer-properties fo:min-height="1.699cm" fo:margin-top="0.250cm"' in sty, "ODT: el alto del encabezado y del pie (con su separacion dentro)")
    ck('<style:master-page style:name="First_20_Page" style:display-name="First Page" style:page-layout-name="pm2" style:next-style-name="Standard">' in sty, "ODT: la pagina maestra de la primera")
    ck('<text:page-number text:select-page="current">1</text:page-number>' in sty and "<text:page-count>1</text:page-count>" in sty, "ODT: los campos")
    ck('style:name="PM"' in con and 'style:master-page-name="First_20_Page"' in con and 'style:page-number="3"' in con and '<text:h text:outline-level="1" text:style-name="PM">' in con, "ODT: el primer parrafo abre la primera pagina con el 3")
    ck('fo:line-height="115%"' in sty, "ODT: el interlineado de siempre (1,15, como el DOCX)")
    # python-docx
    try:
        import docx
        from docx.shared import Cm
        from docx.enum.section import WD_ORIENT
        dd = docx.Document(os.path.join(d, "demo.docx")); s0 = dd.sections[0]
        ck(s0.page_width == 15840 * 635 and s0.page_height == 12240 * 635 and s0.orientation == WD_ORIENT.LANDSCAPE, "python-docx: Carta apaisada")
        ck(s0.top_margin == 1701 * 635 and s0.left_margin == 1134 * 635 and s0.header_distance == 567 * 635 and s0.footer_distance == 454 * 635, "python-docx: margenes")
        ck(s0.different_first_page_header_footer and [p.text for p in s0.header.paragraphs] == ["Informe anual\tConfidencial", "Segunda línea del encabezado"], "python-docx: el encabezado")
        ck([p.text for p in s0.first_page_header.paragraphs] == [""] and s0.first_page_footer.paragraphs[0].text.startswith("Portada"), "python-docx: los de la portada")
        nd = docx.Document(); sec2 = nd.sections[0]
        sec2.orientation = WD_ORIENT.LANDSCAPE; sec2.page_width, sec2.page_height = sec2.page_height, sec2.page_width
        sec2.left_margin = Cm(2); sec2.right_margin = Cm(2); sec2.top_margin = Cm(3); sec2.header_distance = Cm(1)
        sec2.header.paragraphs[0].text = "Cabecera de python-docx"
        sec2.different_first_page_header_footer = True
        sec2.first_page_header.paragraphs[0].text = "Solo en la portada"
        nd.add_paragraph("Hola")
        nd.save(os.path.join(d, "py.docx"))
        s = run("lee", "py.docx")
        ck(s.stdout == "G 15840 12240 1701 1440 1134 1134 567 720 1 1\nZ0|0|0|Cabecera de python-docx\nZ2|0|0|Solo en la portada\nC|1|Hola|0\n", "SOMA lee la seccion de python-docx:\n" + s.stdout + s.stderr[:300])
    except ImportError:
        print("(sin python-docx: se salta)")
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    pdft = shutil.which("pdftotext"); pdfi = shutil.which("pdfinfo")
    if so:
        lo = os.path.join(d, "lo"); os.makedirs(lo, exist_ok=True)
        prof = "-env:UserInstallation=file://" + os.path.join(d, "perfil")
        def conv(src, dst, sub):
            o = os.path.join(lo, sub); os.makedirs(o, exist_ok=True)
            subprocess.run([so, prof, "--headless", "--convert-to", dst, "--outdir", o, os.path.join(d, src)], capture_output=True, timeout=240)
            p = os.path.join(o, os.path.splitext(src)[0] + "." + dst)
            return p if os.path.exists(p) else None
        for q, ref in (("demo", base), ("simple", simple)):
            for src, dst in ((q + ".odt", "docx"), (q + ".docx", "odt")):
                p = conv(src, dst, src.replace(".", "_"))
                ck(p is not None, "LibreOffice convierte " + src + " a " + dst)
                if p:
                    s = run("lee", p)
                    ck(s.returncode == 0 and casi(s.stdout, ref, sin_cab=(q == "simple")), "el " + dst + " de LibreOffice (de " + src + ") vuelve igual:\n" + s.stdout[:700] + s.stderr[:300])
        if pdft and pdfi:
            pags = {}
            for q in ("demo", "simple"):
                for e in ("odt", "docx"):
                    p = conv(q + "." + e, "pdf", "pdf_" + e)
                    ck(p is not None, "LibreOffice imprime " + q + "." + e)
                    if not p: continue
                    info = subprocess.run([pdfi, p], capture_output=True, text=True).stdout
                    np_ = int(re.search(r"Pages:\s+(\d+)", info).group(1)); pags[(q, e)] = np_
                    tam = re.search(r"Page size:\s+([\d.]+) x ([\d.]+)", info)
                    w_, h_ = float(tam.group(1)), float(tam.group(2))
                    txt = subprocess.run([pdft, "-layout", p, "-"], capture_output=True, text=True).stdout.split("\f")
                    if q == "simple":
                        ck(abs(w_ - 419.55) < 1 and abs(h_ - 595.3) < 1, "A5 en el PDF (" + e + ")")
                        ck(all(("Página %d de %d" % (i + 1, np_)) in txt[i] for i in range(np_)), "\"Pagina X de Y\" en cada pagina (" + e + ")")
                    else:
                        ck(abs(w_ - 792) < 1 and abs(h_ - 612) < 1, "Carta apaisada en el PDF (" + e + ")")
                        ck(("Portada — %d páginas" % np_) in txt[0] and "Informe anual" not in txt[0], "la portada: su pie con el total y sin encabezado (" + e + ")")
                        ck(all("Informe anual" in txt[i] and re.search(r"^\s*%d\s*$" % (i + 3), txt[i], re.M) for i in range(1, np_)), "las demas: el encabezado y el numero desde el 3 (" + e + ")")
            ck(pags.get(("demo", "odt")) == pags.get(("demo", "docx")) and pags.get(("simple", "odt")) == pags.get(("simple", "docx")), "LibreOffice da las mismas paginas al ODT y al DOCX: " + str(pags))
        else:
            print("(sin pdftotext: no se mira el PDF)")
    else:
        print("(sin LibreOffice: se salta)")
    # campos de Word con w:fldChar, anidados, y el resultado guardado
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"'
    hdr = ('<?xml version="1.0"?><w:hdr ' + W + '><w:p><w:pPr><w:jc w:val="center"/></w:pPr><w:r><w:t xml:space="preserve">P. </w:t></w:r>'
           '<w:r><w:rPr><w:b/></w:rPr><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> PAGE \\* MERGEFORMAT </w:instrText></w:r>'
           '<w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>12</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>'
           '<w:r><w:t xml:space="preserve"> / </w:t></w:r><w:fldSimple w:instr="NUMPAGES"><w:r><w:t>40</w:t></w:r></w:fldSimple>'
           '<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText> IF </w:instrText></w:r><w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText>PAGE</w:instrText></w:r>'
           '<w:r><w:fldChar w:fldCharType="end"/></w:r><w:r><w:instrText> = 1 "a" "b" </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>b</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>'
           '<w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText> DATE </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>1/12/2026</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r>'
           '</w:p></w:hdr>')
    doc = ('<?xml version="1.0"?><w:document ' + W + '><w:body><w:p><w:r><w:t>cuerpo</w:t></w:r></w:p>'
           '<w:sectPr><w:headerReference w:type="default" r:id="rIdX"/><w:headerReference w:type="even" r:id="rIdY"/><w:pgSz w:w="11906" w:h="16838"/>'
           '<w:pgMar w:top="-1440" w:right="1000" w:bottom="1440" w:left="1000" w:header="700" w:footer="700" w:gutter="134"/></w:sectPr></w:body></w:document>')
    rels = ('<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rIdX" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="cab.xml"/>'
            '<Relationship Id="rIdY" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/header" Target="/word/par.xml"/></Relationships>')
    zp = os.path.join(d, "campos.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", doc); zz.writestr("word/_rels/document.xml.rels", rels)
        zz.writestr("word/cab.xml", hdr); zz.writestr("word/par.xml", hdr.replace("P. ", "PAR "))
    s = run("lee", zp)
    ck(s.stdout == "G 11906 16838 1440 1440 1134 1000 700 700 1 0\nZ0|0|1|P. {P} / {N}b1/12/2026|@3:1,000000\nC|1|cuerpo|0\n",
       "campos de Word (fldChar, fldSimple, anidados, otros campos con su texto; margen negativo; encuadernacion; sin las pares):\n" + s.stdout + s.stderr[:300])
    # un archivo danado con texto UTF-8 roto: se lee, con "?" en vez de lo roto (el nucleo rechazaba el documento entero)
    zp = os.path.join(d, "roto_u8.odt")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("mimetype", "application/vnd.oasis.opendocument.text")
        zz.writestr("content.xml", b'<?xml version="1.0"?><office:document-content xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0"><office:body><office:text><text:p>P\xc0 \xa2rafo \xc3\xa1\xe2\x82</text:p></office:text></office:body></office:document-content>')
    zq = os.path.join(d, "roto_u8.docx")
    with zipfile.ZipFile(zq, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>")
        zz.writestr("word/document.xml", b'<?xml version="1.0"?><w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t>a\xff\xfeb\xed\x9f\xbfc</w:t></w:r></w:p></w:body></w:document>')
    for zz_, esp in ((zp, "C|1|P? ?rafo \u00e1??|0\n"), (zq, "C|1|a??b\ud7ffc|0\n")):
        s = subprocess.run([exe, "lee", zz_], cwd=d, capture_output=True, env=env)
        try: o = s.stdout.decode()
        except UnicodeDecodeError: o = "(UTF-8 roto)"
        ck(s.returncode == 0 and o.endswith(esp), "texto UTF-8 roto en " + os.path.basename(zz_) + ": " + o)
    # fuzz
    random.seed(440)
    orig = open(os.path.join(d, "demo.sdoc"), "rb").read()
    for k in range(150):
        b = bytearray(orig)
        for _ in range(random.randint(1, 12)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 -\nAPQGZab")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1), "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("%s: %d comprobaciones, %d fallos" % ("OK" if not fallos else "MAL", n, fallos))
sys.exit(1 if fallos else 0)
