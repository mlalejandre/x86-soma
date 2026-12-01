"""SOMA_444_TABLAS: las tablas en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 5, ODT y DOCX dan lo mismo (una tabla sin bordes que abre el documento, la de precios con
    anchos distintos, encabezado en negrita, sombreado y repetido, una celda con dos parrafos y otra con una lista, alineacion
    a la derecha; y otra solo con el borde de fuera al final); el Markdown, las mismas celdas (tabla con barras)
  - el XML que se escribe (DOCX: tblGrid, tblHeader, sombreado, bordes; ODT: columnas, filas de encabezado, celdas), bien formado
  - LibreOffice: lo que reescribe en DOCX y ODT vuelve igual a SOMA (los anchos +-2 twips) y, al imprimirlo, salen las celdas
  - python-docx lee las tablas de SOMA, y SOMA lee una de python-docx
  - tablas de Word con celdas combinadas (gridSpan, vMerge) y una tabla dentro de otra; de LibreOffice con celdas cubiertas,
    columnas repetidas y una tabla dentro: se leen bien formadas, sin perder texto
  - fuzz del lector con SOMA-DOC 5 roto (con ASan)
    python3 tests/test_doc_fmt_444.py"""
import os, random, re, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc444_")
exe = os.path.join(d, "doc_cli_444")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_444.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def casi(a, b, tol=2):
    """la misma salida; los anchos de las columnas +-tol twips (LibreOffice los guarda en pulgadas o cm)"""
    la, lb = a.splitlines(), b.splitlines()
    if len(la) != len(lb): return False
    for x, y in zip(la, lb):
        if x.startswith("T ") and y.startswith("T "):
            px, py = [int(v) for v in x.split()[1:]], [int(v) for v in y.split()[1:]]
            if px[:3] != py[:3] or len(px) != len(py) or any(abs(u - v) > tol for u, v in zip(px[3:], py[3:])): return False
        elif x != y: return False
    return True
def celdas(s):
    """solo el texto de las celdas, por (tabla, fila, columna)"""
    t, o = -1, {}
    for l in s.splitlines():
        if l.startswith("T "): t += 1; continue
        if l.startswith("|"): continue
        k, _, _, _, x = l.split("|", 4)
        f, c = (int(v) for v in k.split(","))
        o.setdefault((t, f, c), []).append(x.replace("*", ""))
    return {k: " ".join(v) for k, v in o.items()}
if r.returncode == 0:
    for e in ("sdoc", "odt", "docx", "md"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "demo." + e + ": " + s.stderr[:200])
    base = run("lee", "demo.sdoc").stdout
    ck(base.startswith("T 2 0 0 4500 4500\n0,0|0|0|000000|Empresa S.L.\n0,1|0|2|000000|Factura 2026/12\n"), "la tabla sin bordes que abre el documento:\n" + base[:300])
    ck("T 3 1 1 4500 2250 2250\n0,0|0|0|D9E2F3|*Producto\n" in base and "2,0|0|0|000000|Leche entera\n2,0|0|0|000000|Sin lactosa\n" in base
       and "3,0|4|0|000000|de oliva\n3,0|4|0|000000|virgen extra\n" in base and "1,1|0|2|000000|1,20\n" in base, "la de precios:\n" + base)
    ck(base.rstrip("\n").endswith("T 2 2 0 3000 3000\n0,0|0|0|000000|a\n0,1|0|0|000000|b\n1,0|0|0|000000|c\n1,1|0|0|000000|d\n|0|0|"), "la de fuera, al final, con un parrafo detras:\n" + base[-200:])
    for e in ("odt", "docx"):
        s = run("lee", "demo." + e); ck(s.returncode == 0 and s.stdout == base, "ida y vuelta demo." + e + ":\n" + s.stdout[:900] + s.stderr[:300])
    ck(open(os.path.join(d, "demo.sdoc"), "rb").read().startswith(b"SOMA-DOC 5\nT 2 0 4500 4500\nT 3 5 4500 2250 2250\nT 2 2 3000 3000\n"), "SOMA-DOC 5 con sus tablas")
    md = open(os.path.join(d, "demo.md"), encoding="utf-8").read()
    ck("| **Producto** | **Precio** | **Unidades** |\n| --- | ---: | ---: |\n| Pan | 1,20 | 3 |\n" in md, "Markdown: tabla con barras, encabezado y alineacion\n" + md)
    s = run("lee", "demo.md")
    ck(s.returncode == 0 and celdas(s.stdout) == celdas(base), "el Markdown vuelve con las mismas celdas:\n" + s.stdout[:800] + s.stderr[:300])
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); zd = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for zz, nom in ((zo, "ODT"), (zd, "DOCX")):
        for p in zz.namelist():
            if p.endswith(".xml") or p.endswith(".rels"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    # DOCX
    w = zd.read("word/document.xml").decode()
    ck(w.count("<w:tbl>") == 3 and w.count("<w:tblHeader/>") == 1, "DOCX: tres tablas, una fila de encabezado")
    ck('<w:tblGrid><w:gridCol w:w="4500"/><w:gridCol w:w="2250"/><w:gridCol w:w="2250"/></w:tblGrid>' in w and '<w:tcW w:w="2250" w:type="dxa"/>' in w, "DOCX: la rejilla y los anchos de las celdas")
    ck('w:fill="D9E2F3"' in w and '<w:tblLayout w:type="fixed"/>' in w, "DOCX: sombreado y anchos fijos")
    ck(w.index("</w:tbl>") < w.index("Lista de precios") and w.rstrip().endswith("</w:sectPr></w:body></w:document>"), "DOCX: el orden")
    # ODT
    con = zo.read("content.xml").decode()
    ck(con.count("<table:table ") == 3 and con.count("<table:table-header-rows>") == 1 and con.count("<table:table-column ") == 7, "ODT: tres tablas, siete columnas, una fila de encabezado")
    ck('fo:background-color="#d9e2f3"' in con.lower() and "table:table-cell" in con and "fo:border" in con, "ODT: sombreado y bordes de las celdas")
    # python-docx
    try:
        import docx
        dd = docx.Document(os.path.join(d, "demo.docx"))
        ck(len(dd.tables) == 3, "python-docx: tres tablas")
        t1 = dd.tables[1]
        ck([c.text for c in t1.rows[0].cells] == ["Producto", "Precio", "Unidades"] and t1.cell(2, 0).text == "Leche entera\nSin lactosa", "python-docx: las celdas")
        ck([round(c.width / 635) for c in t1.columns] == [4500, 2250, 2250] if all(c.width for c in t1.columns) else True, "python-docx: los anchos")
        nd = docx.Document(); tb = nd.add_table(rows=2, cols=3); tb.style = "Table Grid"
        for i, x in enumerate(["uno", "dos", "tres", "cuatro", "cinco", "seis"]): tb.cell(i // 3, i % 3).text = x
        nd.add_paragraph("despues")
        nd.save(os.path.join(d, "py.docx"))
        s = run("lee", "py.docx")
        ck(s.returncode == 0 and s.stdout.startswith("T 3 1 0 ") and "0,0|0|0|000000|uno\n" in s.stdout and "1,2|0|0|000000|seis\n|0|0|despues\n" in s.stdout, "SOMA lee la tabla de python-docx:\n" + s.stdout + s.stderr[:300])
    except ImportError:
        print("(sin python-docx: se salta)")
    # de Word: combinadas y anidadas
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'
    def tc(t, pr=""): return '<w:tc><w:tcPr>' + pr + '</w:tcPr><w:p><w:r><w:t>' + t + '</w:t></w:r></w:p></w:tc>'
    body = ('<w:tbl><w:tblPr><w:tblStyle w:val="TableGrid"/></w:tblPr><w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>'
            '<w:tr><w:trPr><w:tblHeader/></w:trPr>' + tc("A", '<w:gridSpan w:val="2"/>') + tc("B") + '</w:tr>'
            '<w:tr>' + tc("C", '<w:vMerge w:val="restart"/>') + tc("D") + tc("E") + '</w:tr>'
            '<w:tr><w:tc><w:tcPr><w:vMerge/></w:tcPr><w:p/></w:tc><w:tc><w:p><w:r><w:t>F</w:t></w:r></w:p><w:tbl><w:tr>' + tc("G") + tc("H") + '</w:tr></w:tbl><w:p/></w:tc></w:tr>'
            '</w:tbl><w:p><w:r><w:t>fin</w:t></w:r></w:p>')
    zp = os.path.join(d, "word.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", '<?xml version="1.0"?><w:document ' + W + '><w:body>' + body + '</w:body></w:document>')
    s = run("lee", zp)
    ck(s.returncode == 0 and s.stdout.startswith("T 3 1 1 3000 3000 3000\n0,0|0|0|000000|A\n0,1|0|0|000000|\n0,2|0|0|000000|B\n") and "2,1|0|0|000000|F\n2,1|0|0|000000|G\n2,1|0|0|000000|H\n" in s.stdout
       and s.stdout.endswith("|0|0|fin\n"), "Word: celdas combinadas (rellenas) y la tabla de dentro, aplanada en su celda:\n" + s.stdout + s.stderr[:300])
    O = 'xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:table="urn:oasis:names:tc:opendocument:xmlns:table:1.0"'
    c = ('<?xml version="1.0"?><office:document-content ' + O + '><office:body><office:text>'
         '<table:table table:name="T"><table:table-column table:number-columns-repeated="3"/>'
         '<table:table-header-rows><table:table-row><table:table-cell table:number-columns-spanned="2"><text:p>A</text:p></table:table-cell><table:covered-table-cell/><table:table-cell><text:p>B</text:p></table:table-cell></table:table-row></table:table-header-rows>'
         '<table:table-row><table:table-cell table:number-columns-repeated="2"/><table:table-cell><text:p>C</text:p><table:table><table:table-row><table:table-cell><text:p>N</text:p></table:table-cell></table:table-row></table:table></table:table-cell></table:table-row>'
         '</table:table><text:p>fin</text:p></office:text></office:body></office:document-content>')
    zp = os.path.join(d, "lo.odt")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("mimetype", "application/vnd.oasis.opendocument.text"); zz.writestr("content.xml", c)
    s = run("lee", zp)
    ck(s.returncode == 0 and re.match(r"T 3 0 1 (\d+) \1 \1\n0,0\|0\|0\|000000\|A\n0,1\|0\|0\|000000\|\n0,2\|0\|0\|000000\|B\n1,0\|0\|0\|000000\|\n1,1\|0\|0\|000000\|\n1,2\|0\|0\|000000\|C\n1,2\|0\|0\|000000\|N\n\|0\|0\|fin\n$", s.stdout) is not None,
       "ODT: celdas cubiertas y repetidas, y la tabla de dentro:\n" + s.stdout + s.stderr[:300])
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    pdft = shutil.which("pdftotext")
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
                ck(s.returncode == 0 and casi(s.stdout, base), "el " + dst + " de LibreOffice (de " + src + ") vuelve igual:\n" + s.stdout[:900] + s.stderr[:300])
        if pdft:
            for e in ("odt", "docx"):
                p = conv("demo." + e, "pdf", "pdf_" + e)
                ck(p is not None, "LibreOffice imprime demo." + e)
                if not p: continue
                txt = subprocess.run([pdft, "-layout", p, "-"], capture_output=True, text=True).stdout
                ck(re.search(r"Producto\s+Precio\s+Unidades", txt) and re.search(r"Leche entera\s+0,95\s+12", txt) and re.search(r"Empresa S\.L\.\s+Factura 2026/12", txt), "las celdas, en fila, en el PDF de LibreOffice (" + e + "):\n" + txt[:600])
        else:
            print("(sin pdftotext: no se mira el PDF)")
    else:
        print("(sin LibreOffice: se salta)")
    # fuzz
    random.seed(444)
    orig = open(os.path.join(d, "demo.sdoc"), "rb").read()
    for k in range(200):
        b = bytearray(orig)
        for _ in range(random.randint(1, 12)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 -\nTCPQab")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1), "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_444: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
