#!/usr/bin/env python3
"""SOMA_1060_CAMBIOS: los cambios marcados en Word (.docx) y LibreOffice (.odt): ida y vuelta de cinco documentos (dentro de un parrafo, fines de parrafo,
dos autores, parrafos enteros, listas y tablas); lo que Word pide en el XML; un DOCX como los de Word (con texto movido y un cambio de formato); y, si esta
LibreOffice, que convierta de un formato al otro sin perder ninguno y que, al aceptarlos y al rechazarlos todos, le quede el mismo texto que a SOMA."""
import io, os, re, shutil, subprocess, sys, tempfile, zipfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent; CC = os.environ.get("HOST_CC", "gcc").split(); T = Path(tempfile.mkdtemp()); M = str(T / "cli"); n = mal = 0
def ck(c, t):
    global n, mal; n += 1
    if not c: mal += 1; print("MAL:", t)
S = "doc_core doc_fmt doc_fmt_lee hoja_zip hoja_zip_lee web_f64 web_inflate".split()
subprocess.run(CC + "-std=gnu11 -O1 -g -w -fsanitize=address,undefined -fno-sanitize-recover=undefined -DWEB_HOST_TEST -Isrc/apps -Isrc/core tests/doc_cli_1060.c".split() + ["src/apps/%s.c" % s for s in S] + ["src/core/png_enc.c", "-o", M], cwd=R, check=True)
E = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def cli(*a): return subprocess.run([M, *map(str, a)], capture_output=True, text=True, env=E).stdout.split("\n")
ESPERA = ["T\u00edtulo|El +muy  bonito \t+r\u00e1pido -zorro -salta|-segundo -& <bravo>|tercero|cuarto", "T\u00edtulo|El r\u00e1pido |+zorro salta|segundo- & <bravo>-|--terc-ero|cuarto",
          "T\u00edtulo|El r\u00e1pido zorro salta|segundo & <bravo>|tercero|cuarto+ +*de*+ Ana+", "T\u00edtulo|-El r\u00e1pido zorro salta-|--segundo & <bravo>-|-tercero|cuarto|++nuevo uno+|++nuevo dos+",
          "T\u00edtulo||+celda+|||El r\u00e1pido zorro salta|+x +segundo & <bravo>|-terc-ero|cuarto"]
queda = {}
for k in range(5):
    for e in ("docx", "odt"):
        f = T / ("%d.%s" % (k, e)); cli("crea", k, f); r = cli("marcas", f); ck(r[0] == ESPERA[k], "%s: %s" % (f.name, r[0])); ck(r[1].endswith("marcar=%d" % (k != 2)), r[1]); queda[f.name] = r[2:4]
ck("Ana & C\u00eda@2026-12-20T09:00:00Z" in cli("marcas", T / "2.docx")[1], "el otro autor y su fecha")
x = zipfile.ZipFile(T / "0.docx").read("word/document.xml").decode()
ck('w:author="SOMA" w:date="2026-12-23T17:05:00Z"' in x and "<w:delText" in x and not re.search(r"<w:del [^>]*>(?:(?!</w:del>).)*<w:t[ >]", x), "lo borrado, en w:delText")
ck(b"<w:trackRevisions/>" in zipfile.ZipFile(T / "0.docx").read("word/settings.xml") and "word/settings.xml" not in zipfile.ZipFile(T / "2.docx").namelist(), "sigue marcando en Word")
ids = re.findall(r'<w:(?:ins|del) w:id="(\d+)"', x); ck(len(ids) == len(set(ids)) > 2, "cada uno con su numero")
W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"'; A = 'w:id="%d" w:author="Eva" w:date="2026-01-02T03:04:00Z"'
doc = ('<?xml version="1.0"?><w:document %s><w:body><w:p><w:pPr><w:rPr><w:del %s/></w:rPr></w:pPr><w:moveFromRangeStart w:id="7" w:name="m"/><w:moveFrom %s><w:r><w:t>mov</w:t></w:r></w:moveFrom><w:moveFromRangeEnd w:id="7"/><w:r><w:t>a</w:t></w:r></w:p>'
       '<w:p><w:pPr><w:jc w:val="center"/><w:pPrChange %s><w:pPr/></w:pPrChange></w:pPr><w:ins %s><w:r><w:t xml:space="preserve">b </w:t></w:r><w:del %s><w:r><w:rPr><w:b/></w:rPr><w:delText>c</w:delText></w:r></w:del></w:ins><w:moveTo %s><w:r><w:t>mov</w:t></w:r></w:moveTo>'
       '<w:r><w:rPr><w:b/><w:rPrChange %s><w:rPr/></w:rPrChange></w:rPr><w:t>d</w:t></w:r></w:p></w:body></w:document>') % ((W,) + tuple(A % i for i in range(1, 8)))
z = zipfile.ZipFile(T / "w.docx", "w"); z.writestr("[Content_Types].xml", '<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"/>'); z.writestr("word/document.xml", doc); z.close()
r = cli("marcas", T / "w.docx"); ck(r[0] == "-mov-a|-+b +*c*+mov+d" and r[1] == "Eva@2026-01-02T03:04:00Z marcar=0", "uno de Word: %s %s" % (r[0], r[1])); ck(r[2] == "ab movd" and r[3] == "mova|d", str(r[2:4]))
if shutil.which("soffice") and "--rapido" not in sys.argv:
    def lo(f, a, d): subprocess.run(["soffice", "--headless", "-env:UserInstallation=file://%s/perfil" % T, "--convert-to", a, "--outdir", str(T / d), str(f)], capture_output=True, timeout=180)
    for k in range(5):
        for e, a in (("docx", "odt"), ("odt", "docx")): lo(T / ("%d.%s" % (k, e)), a, "lo"); g = T / "lo" / ("%d.%s" % (k, a)); ck(g.exists() and cli("marcas", g)[0] == ESPERA[k], "LibreOffice, %d de %s a %s: %s" % (k, e, a, cli("marcas", g)[0] if g.exists() else "no lo abre"))
    py = next((p for p in ("/usr/bin/python3", sys.executable) if subprocess.run([p, "-c", "import uno"], capture_output=True).returncode == 0), None)
    if py:
        fs = sorted(queda); r = subprocess.run([py, str(R / "tests/lo_cambios_1060.py")] + [str(T / f) for f in fs], capture_output=True, text=True, timeout=240).stdout.split("\n")
        for i, f in enumerate(fs): ck(r[2 * i:2 * i + 2] == queda[f], "LibreOffice acepta y rechaza todo en %s: %s / SOMA %s" % (f, r[2 * i:2 * i + 2], queda[f]))
    else: print("(sin uno: no se comprueba aceptar y rechazar en LibreOffice)")
else: print("(sin LibreOffice)")
shutil.rmtree(T); print("test_doc_fmt_1060: %d bien, %d mal" % (n - mal, mal)); sys.exit(mal != 0)
