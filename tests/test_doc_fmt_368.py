"""SOMA_368_DOCUMENTOS: formatos del procesador de textos (DOCX, ODT, Markdown, texto y el propio de SOMA).
  - ida y vuelta con el lector y el escritor de SOMA
  - el DOCX y el ODT que escribe SOMA: piezas, XML bien formado, y si hay LibreOffice, que los abre con el mismo texto
  - SOMA abre lo que escribe LibreOffice (DOCX y ODT) y lo que escribe python-docx (estilos, listas, negritas)
  - fuzz de los lectores con archivos rotos (con ASan)
    python3 tests/test_doc_fmt_368.py"""
import os, random, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc368_")
exe = os.path.join(d, "doc_cli")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_368.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def sin_alin(t):
    return "\n".join(l.split("|", 2)[0] + "|" + l.split("|", 2)[2] for l in t.splitlines() if l.count("|") >= 2)
def textos(t):
    return [l.split("|", 3)[2] for l in t.splitlines() if l.count("|") >= 3]
if r.returncode == 0:
    for e in ("sdoc", "md", "docx", "odt", "txt"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "demo." + e + ": " + s.stderr[:200])
    base = run("lee", "demo.sdoc").stdout
    ck("1|1|Informe de prueba|" in base and "5|0|segundo|" in base and "6|0|Una cita con  dos espacios.|" in base, "el documento de ejemplo")
    for e in ("docx", "odt"):
        s = run("lee", "demo." + e); ck(s.returncode == 0 and s.stdout == base, "ida y vuelta " + e + ":\n" + "\n".join(l for l in s.stdout.splitlines() if l not in base.splitlines())[:600])
    s = run("lee", "demo.md"); ck(s.returncode == 0 and sin_alin(s.stdout) == sin_alin(base), "ida y vuelta Markdown (sin alineacion)")
    s = run("lee", "demo.txt"); ck(s.returncode == 0 and textos(s.stdout) == textos(base), "ida y vuelta texto")
    # piezas y XML
    z = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for p in ("[Content_Types].xml", "_rels/.rels", "word/document.xml", "word/styles.xml", "word/numbering.xml", "word/_rels/document.xml.rels", "docProps/core.xml"):
        ck(p in z.namelist(), "falta " + p + " en el DOCX")
    ck(z.testzip() is None, "CRC del DOCX")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt"))
    ck(zo.namelist()[0] == "mimetype" and zo.getinfo("mimetype").compress_type == 0, "ODT: mimetype el primero y sin comprimir")
    for zz, nom in ((z, "DOCX"), (zo, "ODT")):
        for p in zz.namelist():
            if p.endswith(".xml") or p.endswith(".rels"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    doc = z.read("word/document.xml").decode()
    ck('<w:pStyle w:val="Heading1"/>' in doc and '<w:jc w:val="center"/>' in doc and "<w:b/>" in doc and "<w:strike/>" in doc and '<w:numId w:val="2"/>' in doc, "estilos en el DOCX")
    ck("pan &amp; café" in doc and "&lt;frescos&gt;" in doc, "escapado en el DOCX")
    # python-docx
    try:
        import docx
        dd = docx.Document(os.path.join(d, "demo.docx"))
        ps = dd.paragraphs
        ck(ps[0].style.name == "Heading 1" and ps[0].text == "Informe de prueba", "python-docx: titulo")
        ck(any(r.bold and r.text == "negrita" for r in ps[1].runs) and any(r.italic and r.text == "cursiva" for r in ps[1].runs), "python-docx: negrita y cursiva")
        nd = docx.Document()
        nd.add_heading("Desde python-docx", 1)
        p = nd.add_paragraph("Normal y "); p.add_run("negrita").bold = True; p.add_run(" y "); p.add_run("cursiva").italic = True
        nd.add_paragraph("uno", style="List Bullet"); nd.add_paragraph("dos", style="List Bullet")
        nd.add_paragraph("primero", style="List Number")
        nd.add_heading("Sub", 2)
        q = nd.add_paragraph("centrado"); q.alignment = 1
        nd.add_paragraph("una cita", style="Quote")
        t = nd.add_table(rows=1, cols=2); t.cell(0, 0).text = "celda A"; t.cell(0, 1).text = "celda B"
        nd.save(os.path.join(d, "pydocx.docx"))
        s = run("lee", "pydocx.docx")
        L = s.stdout.splitlines()
        ck(s.returncode == 0, "SOMA lee python-docx: " + s.stderr[:200])
        ck("1|0|Desde python-docx|" in s.stdout, "python-docx: titulo 1")
        ck(any(l.startswith("0|0|Normal y negrita y cursiva|aaaaaaaaabbbbbbbaaaccccccc") for l in L), "python-docx: formato de letra\n" + s.stdout[:600])
        ck("4|0|uno|" in s.stdout and "4|0|dos|" in s.stdout, "python-docx: vinetas")
        ck("5|0|primero|" in s.stdout, "python-docx: numerada")
        ck("2|0|Sub|" in s.stdout and "0|1|centrado|" in s.stdout and "6|0|una cita|" in s.stdout, "python-docx: subtitulo, centrado y cita")
        ck("celda A" in s.stdout and "celda B" in s.stdout, "python-docx: el texto de las tablas no se pierde")
    except ImportError:
        print("(sin python-docx: se salta)")
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    if so:
        lo = os.path.join(d, "lo"); os.makedirs(lo, exist_ok=True)
        prof = "-env:UserInstallation=file://" + os.path.join(d, "perfil")
        for e in ("docx", "odt"):
            subprocess.run([so, prof, "--headless", "--convert-to", "txt:Text (encoded):UTF8", "--outdir", lo, os.path.join(d, "demo." + e)], capture_output=True, timeout=180)
            p = os.path.join(lo, "demo.txt")
            t = open(p, encoding="utf-8-sig").read() if os.path.exists(p) else ""
            ck("Informe de prueba" in t and "pan & café" in t and "\"huevos\" <frescos>" in t and "Una cita con  dos espacios." in t, "LibreOffice abre el " + e + " de SOMA:\n" + t[:400])
            if os.path.exists(p): os.remove(p)
        # LibreOffice escribe, SOMA lee: demo.odt -> docx y demo.docx -> odt
        for src, dst in (("demo.odt", "docx"), ("demo.docx", "odt")):
            subprocess.run([so, prof, "--headless", "--convert-to", dst, "--outdir", lo, os.path.join(d, src)], capture_output=True, timeout=180)
            p = os.path.join(lo, "demo." + dst)
            ck(os.path.exists(p), "LibreOffice convierte " + src + " a " + dst)
            if os.path.exists(p):
                s = run("lee", p)
                ck(s.returncode == 0, "SOMA lee el " + dst + " de LibreOffice: " + s.stderr[:200])
                ck(textos(s.stdout) == textos(base), "mismo texto en el " + dst + " de LibreOffice:\n" + s.stdout[:800])
                got = s.stdout.splitlines(); exp = base.splitlines()
                # estilo y formato de letra de cada parrafo (LibreOffice puede cambiar la alineacion de los titulos: se mira aparte)
                ck([l.split("|")[0] for l in got] == [l.split("|")[0] for l in exp], "estilos de parrafo en el " + dst + " de LibreOffice:\n" + s.stdout[:800])
                ck([l.rsplit("|", 1)[1] for l in got] == [l.rsplit("|", 1)[1] for l in exp], "formato de letra en el " + dst + " de LibreOffice:\n" + s.stdout[:800])
                ck(got[0].split("|")[1] == "1" and got[-1].split("|")[1] == "3", "alineacion en el " + dst + " de LibreOffice")
                os.remove(p)
    else:
        print("(sin LibreOffice: se salta)")
    # fuzz: archivos rotos (la herramienta no puede romperse; un error ordenado es lo esperado)
    random.seed(368)
    for e in ("docx", "odt", "md", "sdoc"):
        orig = open(os.path.join(d, "demo." + e), "rb").read()
        for k in range(40):
            b = bytearray(orig)
            for _ in range(random.randint(1, 30)):
                b[random.randrange(len(b))] = random.randrange(256)
            if k % 5 == 0: b = b[:random.randrange(len(b))]
            p = os.path.join(d, "roto." + e)
            open(p, "wb").write(bytes(b))
            s = run("lee", p)
            ck(s.returncode in (0, 1), "fuzz " + e + " " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
    # XML de DOCX a mano: dibujos fuera, numId 0 = sin lista, w:b w:val=0
    w = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'
    docxml = ('<?xml version="1.0"?><w:document ' + w + '><w:body>'
        '<w:p><w:pPr><w:pStyle w:val="ListParagraph"/><w:numPr><w:numId w:val="0"/></w:numPr></w:pPr><w:r><w:rPr><w:b/><w:b w:val="0"/></w:rPr><w:t>sin lista</w:t></w:r></w:p>'
        '<w:p><w:r><w:drawing><w:txbxContent><w:p><w:r><w:t>DENTRO</w:t></w:r></w:p></w:txbxContent></w:drawing><w:t xml:space="preserve">fuera </w:t></w:r><w:r><w:rPr><w:i/></w:rPr><w:t>&amp;bien&#xE9;</w:t></w:r></w:p>'
        '</w:body></w:document>')
    zp = os.path.join(d, "mano.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", docxml)
    s = run("lee", zp)
    ck(s.stdout == "0|0|sin lista|aaaaaaaaa\n0|0|fuera &biené|aaaaaaccccccc\n", "DOCX a mano:\n" + s.stdout + s.stderr[:300])
    open(os.path.join(d, "falso.docx"), "wb").write(b"esto no es un zip")
    s = run("lee", "falso.docx"); ck(s.returncode == 1, "un .docx que no es ZIP da error")
    open(os.path.join(d, "latin.txt"), "wb").write("año y café\n".encode("latin-1"))
    s = run("lee", "latin.txt"); ck(s.stdout.startswith("0|0|año y café|"), "texto Latin-1 a UTF-8")
shutil.rmtree(d, ignore_errors=True)
print("%s: %d comprobaciones, %d fallos" % ("OK" if not fallos else "MAL", n, fallos))
sys.exit(1 if fallos else 0)
