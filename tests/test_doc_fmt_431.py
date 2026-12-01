"""SOMA_431_FORMATO: el formato de caracter (fuente, tamano, color, resaltado, superindice y subindice) en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 2, ODT y DOCX dan lo mismo; Markdown guarda sup/sub
  - el ODT y el DOCX de SOMA: XML bien formado; LibreOffice los entiende (su ODT plano lleva cada propiedad) y lo que
    LibreOffice vuelve a escribir (DOCX y ODT) SOMA lo lee igual
  - python-docx lee el DOCX de SOMA (fuente, tamano, color, resaltado, superindice) y SOMA lee uno de python-docx
  - fuzz del lector de SOMA-DOC 2 con archivos rotos (con ASan)
    python3 tests/test_doc_fmt_431.py"""
import os, random, shutil, subprocess, sys, tempfile, zipfile, xml.dom.minidom
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc431_")
exe = os.path.join(d, "doc_cli_431")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_431.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def sans_igual(t):
    """Liberation Sans puesta o la del estilo (tambien Liberation Sans) se ven igual: LibreOffice no repite la fuente por defecto"""
    out = []
    for l in t.splitlines():
        cab, tramos = l.rsplit("|", 1)
        tt = []
        for x in tramos.split(";") if tramos else []:
            rng, v = x.split(":"); v = v.split(",")
            if v[1] == "1": v[1] = "0"
            tt.append(rng + ":" + ",".join(v))
        out.append(cab + "|" + ";".join(tt))
    return "\n".join(out)
if r.returncode == 0:
    for e in ("sdoc", "odt", "docx", "md"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "demo." + e + ": " + s.stderr[:200])
    base = run("lee", "demo.sdoc").stdout
    ck(base.startswith("1|Informe con letra|0-17:1,2,40,1F4E79,000000n\n"), "el ejemplo: titulo en serif de 20 pt azul\n" + base[:300])
    ck("63-77:0,0,0,000000,000000n" in base, "negro puesto (no automatico)")
    ck("12-13:32,0,0" in base and "23-24:16,0,0" in base and "27-30:18,0,0,0070C0" in base, "subindice y superindice")
    for e in ("odt", "docx"):
        s = run("lee", "demo." + e); ck(s.returncode == 0 and s.stdout == base, "ida y vuelta " + e + ":\n" + "\n".join(l for l in s.stdout.splitlines() if l not in base.splitlines())[:900])
    md = open(os.path.join(d, "demo.md"), encoding="utf-8").read()
    ck("H<sub>2</sub>O" in md and "mc<sup>2</sup>" in md, "Markdown con sup/sub")
    s = run("lee", "demo.md"); ck("12-13:32,0,0" in s.stdout and "23-24:16,0,0" in s.stdout, "Markdown de vuelta con sup/sub")
    sd = open(os.path.join(d, "demo.sdoc"), "rb").read()
    ck(sd.startswith(b"SOMA-DOC 3\nA "), "el formato propio (el 3 desde el 439), con su tabla")
    # XML y piezas
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); zd = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for zz, nom in ((zo, "ODT"), (zd, "DOCX")):
        ck(zz.testzip() is None, "CRC del " + nom)
        for p in zz.namelist():
            if p.endswith(".xml") or p.endswith(".rels"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    c = zo.read("content.xml").decode()
    ck('<style:font-face style:name="Liberation Serif"' in c and 'style:font-name="Liberation Mono"' in c and 'fo:font-size="10.5pt"' in c and 'fo:color="#C00000"' in c
       and 'fo:background-color="#FFFF00"' in c and 'style:text-position="super 58%"' in c and 'style:text-position="sub 58%"' in c, "propiedades en el content.xml")
    ck('style:name="T64"' in c and 'style:name="T1"' not in c, "solo los estilos de texto que se usan")
    w = zd.read("word/document.xml").decode()
    ck('<w:rFonts w:ascii="Liberation Serif"' in w and '<w:sz w:val="21"/>' in w and '<w:color w:val="C00000"/>' in w and '<w:highlight w:val="yellow"/>' in w
       and '<w:shd w:val="clear" w:color="auto" w:fill="FCE4D6"/>' in w and '<w:vertAlign w:val="superscript"/>' in w and '<w:vertAlign w:val="subscript"/>' in w, "propiedades en el DOCX")
    # python-docx
    try:
        import docx
        from docx.shared import Pt, RGBColor
        from docx.enum.text import WD_COLOR_INDEX
        dd = docx.Document(os.path.join(d, "demo.docx"))
        rs = dd.paragraphs[1].runs
        def run_de(t):
            for x in rs:
                if x.text == t: return x
        ck(run_de("en serif") is not None and run_de("en serif").font.name == "Liberation Serif", "python-docx: fuente")
        ck(run_de(", grande").font.size == Pt(18) and run_de(", de 10,5").font.size == Pt(10.5), "python-docx: tamanos")
        ck(run_de(", rojo").font.color.rgb == RGBColor(0xC0, 0, 0), "python-docx: color")
        ck(run_de(", resaltado").font.highlight_color == WD_COLOR_INDEX.YELLOW, "python-docx: resaltado")
        r2 = [x for x in dd.paragraphs[2].runs if x.text == "2"]
        ck(len(r2) == 2 and r2[0].font.subscript and r2[1].font.superscript, "python-docx: subindice y superindice")
        nd = docx.Document()
        p = nd.add_paragraph("Normal ")
        x = p.add_run("Times"); x.font.name = "Times New Roman"; x.font.size = Pt(14)
        x = p.add_run(" verde"); x.font.color.rgb = RGBColor(0x00, 0xB0, 0x50)
        x = p.add_run(" marcado"); x.font.highlight_color = WD_COLOR_INDEX.BRIGHT_GREEN
        x = p.add_run(" codigo"); x.font.name = "Courier New"
        x = p.add_run("2"); x.font.superscript = True
        nd.save(os.path.join(d, "py.docx"))
        s = run("lee", "py.docx")
        ck(s.stdout == "0|Normal Times verde marcado codigo2|0-7:0,0,0,000000a,000000n;7-12:0,2,28,000000a,000000n;12-18:0,0,0,00B050,000000n;18-26:0,0,0,000000a,00FF00;26-33:0,3,0,000000a,000000n;33-34:16,0,0,000000a,000000n\n",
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
        ck('style:font-name="Liberation Serif" fo:font-size="20pt" fo:font-weight="bold"' in f and 'fo:color="#7030a0"' in f and 'fo:background-color="#fce4d6"' in f
           and 'style:text-position="super 58%"' in f and 'fo:font-size="10.5pt"' in f and 'style:font-name="Liberation Mono"' in f, "LibreOffice entiende el ODT de SOMA")
        for src, dst in (("demo.odt", "docx"), ("demo.docx", "odt")):
            subprocess.run([so, prof, "--headless", "--convert-to", dst, "--outdir", lo, os.path.join(d, src)], capture_output=True, timeout=180)
            p = os.path.join(lo, "demo." + dst)
            ck(os.path.exists(p), "LibreOffice convierte " + src + " a " + dst)
            if os.path.exists(p):
                s = run("lee", p)
                ck(s.returncode == 0 and sans_igual(s.stdout) == sans_igual(base), "el " + dst + " de LibreOffice vuelve igual:\n" + "\n".join(l for l in s.stdout.splitlines() if l not in base.splitlines())[:900])
                os.remove(p)
    else:
        print("(sin LibreOffice: se salta)")
    # fuzz del formato propio
    random.seed(431)
    orig = open(os.path.join(d, "demo.sdoc"), "rb").read()
    for k in range(150):
        b = bytearray(orig)
        for _ in range(random.randint(1, 12)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 \nAP|ab\xc3\xb1")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1), "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("%s: %d comprobaciones, %d fallos" % ("OK" if not fallos else "MAL", n, fallos))
sys.exit(1 if fallos else 0)
