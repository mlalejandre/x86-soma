"""SOMA_459_NOTAS: las notas al pie en los archivos.
  - ida y vuelta: el ejemplo (tres notas: una con negrita, un vinculo y dos parrafos; otra con caracteres especiales; otra en una
    lista con una imagen) en SOMA-DOC 8, DOCX, ODT y HTML da lo mismo; en Markdown y LaTeX, salvo lo que no pueden llevar
  - el XML: DOCX con word/footnotes.xml (separadores -1 y 0, cada nota con su w:footnoteRef y el estilo FootnoteText), sus
    relaciones (las imagenes y los vinculos de las notas) y las llamadas w:footnoteReference; ODT con text:note y su text:note-body
  - LibreOffice (si esta): lo que reescribe en DOCX y en ODT vuelve igual (sus notas, con un tabulador detras del numero)
  - las de pandoc (HTML y LaTeX), las de un Markdown con ids y pdflatex con \\footnote
  - trozos con ASan
    python3 tests/test_doc_fmt_459.py"""
import os, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc459_")
exe = os.path.join(d, "doc_cli_459")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_459.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def lee(f):
    s = run("lee", f); ck(s.returncode == 0, "lee " + f + ": " + s.stderr[:300]); return s.stdout
if r.returncode == 0:
    for e in ("sdoc", "docx", "odt", "md", "html", "tex"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "escribe demo." + e + ": " + s.stderr[:300])
    base = lee("demo.sdoc")
    ck(base.startswith("1 0 |Notas al pie\n0 0 |La primera llamada[^1] y la segunda[^2]. Un {<https://soma.example/c>:enlace} en el cuerpo.\n4 0 |En una lista[^3]\n")
       and "N1\n0 0 |Una nota con {f1:negrita} y un {<https://soma.example/n>:vinculo}.\n0 0 |Segundo parrafo de la nota.\nN2\n" in base
       and "N3\n0 0 |Nota de la lista [img 76 bytes 600x600]\n" in base, "el ejemplo:\n" + base)
    for e in ("docx", "odt", "html"):
        t = lee("demo." + e); ck(t == base, e + ": ida y vuelta\n" + t)
    junta = base.replace("{<https://soma.example/n>:vinculo}.\n0 0 |Segundo", "{<https://soma.example/n>:vinculo}. Segundo")
    t = lee("demo.md"); ck(t == junta.replace("[img 76 bytes 600x600]", "[imagen]"), "Markdown: (los parrafos de una nota, juntos; la imagen, [imagen])\n" + t)
    t = lee("demo.tex"); ck(t == junta.replace("Nota de la lista [img 76 bytes 600x600]", "Nota de la lista"), "LaTeX: (los parrafos, juntos; sin la imagen)\n" + t)
    # el XML del DOCX
    z = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for nom in z.namelist():
        if nom.endswith(".xml") or nom.endswith(".rels"):
            try: xml.dom.minidom.parseString(z.read(nom))
            except Exception as ex: ck(False, "DOCX: " + nom + " mal formado: " + str(ex))
    fn = z.read("word/footnotes.xml").decode()
    doc = z.read("word/document.xml").decode()
    ck('w:type="separator" w:id="-1"' in fn and 'w:type="continuationSeparator" w:id="0"' in fn and fn.count("<w:footnoteRef/>") == 3 and '<w:footnote w:id="3">' in fn and 'w:val="FootnoteText"' in fn, "DOCX: footnotes.xml")
    ck(doc.count("<w:footnoteReference ") == 3 and 'w:id="2"' in doc, "DOCX: las llamadas")
    rels = z.read("word/_rels/footnotes.xml.rels").decode()
    ck('Id="rIdIn3_0"' in rels and "media/n3_imagen0.png" in rels and "https://soma.example/n" in rels and "word/media/n3_imagen0.png" in z.namelist(), "DOCX: la imagen y el vinculo de las notas")
    ck("footnotes.xml" in z.read("[Content_Types].xml").decode() and "footnotes.xml" in z.read("word/_rels/document.xml.rels").decode(), "DOCX: la parte, en los tipos y en las relaciones")
    styles = z.read("word/styles.xml").decode(); ck('w:styleId="FootnoteText"' in styles and 'w:styleId="FootnoteReference"' in styles, "DOCX: los estilos")
    o = zipfile.ZipFile(os.path.join(d, "demo.odt")); c = o.read("content.xml").decode()
    try: xml.dom.minidom.parseString(c)
    except Exception as ex: ck(False, "ODT: content.xml mal formado: " + str(ex))
    ck(c.count('<text:note text:id="ftn') == 3 and "<text:note-citation>2</text:note-citation>" in c and "<text:note-body>" in c and "Pictures/N3_imagen0.png" in c and "Pictures/N3_imagen0.png" in o.namelist(), "ODT: text:note")
    ck('style:name="Footnote"' in o.read("styles.xml").decode(), "ODT: el estilo Footnote")
    # LibreOffice
    if shutil.which("soffice"):
        lo = os.path.join(d, "lo"); os.makedirs(lo)
        for src, fmt in (("demo.docx", "odt"), ("demo.odt", "docx")):
            subprocess.run(["soffice", "--headless", "--convert-to", fmt, "--outdir", lo, os.path.join(d, src)], capture_output=True, timeout=180)
        for f in ("demo.odt", "demo.docx"):
            p = os.path.join(lo, f)
            if os.path.exists(p): t = lee(p); ck(t == base, "LibreOffice " + f + ": las notas vuelven igual\n" + t)
            else: ck(False, "LibreOffice no escribio " + f)
    else:
        print("(se salta) no hay LibreOffice")
    # pandoc (HTML y LaTeX), Markdown con ids
    open(os.path.join(d, "pandoc.html"), "w").write('<p>Texto<a href="#fn1" class="footnote-ref" id="fnref1" role="doc-noteref"><sup>1</sup></a> y mas<a href="#fn2" class="footnote-ref" id="fnref2"><sup>2</sup></a>.</p>\n'
        '<section class="footnotes footnotes-end-of-document" role="doc-endnotes"><hr /><ol><li id="fn1"><p>Primera <em>nota</em>.<a href="#fnref1" class="footnote-back" role="doc-backlink">\u21a9\ufe0e</a></p></li>'
        '<li id="fn2"><p>Segunda.<a href="#fnref2" class="footnote-back">\u21a9\ufe0e</a></p></li></ol></section>\n')
    t = lee("pandoc.html")
    ck(t == "0 0 |Texto[^1] y mas[^2].\nN1\n0 0 |Primera {f2:nota}.\nN2\n0 0 |Segunda.\n", "HTML de pandoc:\n" + t)
    open(os.path.join(d, "art.tex"), "w").write("\\documentclass{article}\\begin{document}Una frase\\footnote{Con \\textbf{negrita} y $x^2$.} y otra\\footnote[7]{Siete.}.\n\\end{document}\n")
    t = lee("art.tex")
    ck(t == "0 0 |Una frase[^1] y otra[^2].\nN1\n0 0 |Con {f1:negrita} y x{f16:2}.\nN2\n0 0 |Siete.\n", "LaTeX con \\footnote:\n" + t)
    if shutil.which("pdflatex"):
        c2 = subprocess.run(["pdflatex", "-interaction=nonstopmode", "-halt-on-error", "demo.tex"], cwd=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
        log = open(os.path.join(d, "demo.log"), encoding="latin-1").read() if os.path.exists(os.path.join(d, "demo.log")) else ""
        if c2.returncode and "not found" in log: print("(se salta) a pdflatex le falta un paquete")
        else: ck(c2.returncode == 0, "pdflatex con \\footnote: " + "\n".join(l for l in log.splitlines() if l.startswith("!"))[:300])
    for f in ("demo.html", "demo.tex", "demo.md", "pandoc.html", "art.tex", "demo.sdoc"):
        s = run("trozos", f); ck(s.returncode == 0 and s.stdout.strip() == "ok", "trozos de " + f + ": " + (s.stdout + s.stderr)[-400:])
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_459: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
