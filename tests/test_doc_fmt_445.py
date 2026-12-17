"""SOMA_445_IMAGENES: las imagenes en los archivos.
  - ida y vuelta con SOMA: SOMA-DOC 6, ODT y DOCX dan lo mismo (una PNG en medio del texto a 3 x 2 cm, una JPEG sola y centrada
    a su tamano, otra en una celda y una en el pie de pagina; los mismos bytes); el Markdown, las mismas imagenes (data:)
  - el XML que se escribe (DOCX: w:drawing / wp:inline, relaciones de imagen tambien en el pie, word/media, los tipos; ODT:
    draw:frame en linea, Pictures/ y el manifiesto), bien formado
  - LibreOffice: lo que reescribe en DOCX y ODT vuelve igual a SOMA (los mismos bytes y tamanos) y su PDF lleva las imagenes
  - python-docx lee las imagenes de SOMA y SOMA la de python-docx (add_picture); una de Word con wp:anchor y otra en VML
  - lo roto: una imagen que falta en el ZIP, una relacion que no existe, bytes que no son una imagen: se lee el resto
  - fuzz del lector con SOMA-DOC 6 roto (con ASan)
    python3 tests/test_doc_fmt_445.py"""
import os, random, re, shutil, struct, subprocess, sys, tempfile, zipfile, zlib, xml.dom.minidom
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc445_")
exe = os.path.join(d, "doc_cli_445")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_445.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def png(w, h, rgb):
    """un PNG de verdad, de un color"""
    raw = b"".join(b"\0" + bytes(rgb) * w for _ in range(h))
    def ch(t, b): return struct.pack(">I", len(b)) + t + b + struct.pack(">I", zlib.crc32(t + b) & 0xFFFFFFFF)
    return b"\x89PNG\r\n\x1a\n" + ch(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + ch(b"IDAT", zlib.compress(raw)) + ch(b"IEND", b"")
def jpeg(w, h):
    """un JPEG de verdad (con PIL) o, sin PIL, uno minimo con su SOF0 (SOMA solo mira la cabecera)"""
    try:
        from PIL import Image
        import io
        b = io.BytesIO(); Image.new("RGB", (w, h), (220, 120, 30)).save(b, "JPEG", quality=85); return b.getvalue()
    except ImportError:
        global JPEG_FALSO; JPEG_FALSO = True
        return b"\xff\xd8\xff\xe0\x00\x10JFIF\x00\x01\x01\x00\x00\x01\x00\x01\x00\x00\xff\xc0\x00\x11\x08" + struct.pack(">HH", h, w) + b"\x03\x01\x22\x00\x02\x11\x01\x03\x11\x01\xff\xd9"
JPEG_FALSO = False   # SOMA_645_GITHUB_ESTABLE: sin PIL el JPEG es solo una cabecera: LibreOffice no lo dibuja en el PDF
A = png(120, 80, (30, 90, 200)); B = jpeg(200, 150)
open(os.path.join(d, "a.png"), "wb").write(A); open(os.path.join(d, "b.jpg"), "wb").write(B)
def firma(b):
    h = 2166136261
    for x in b: h = ((h ^ x) * 16777619) & 0xFFFFFFFF
    return "%08X" % h
if r.returncode == 0:
    for e in ("sdoc", "odt", "docx", "md"):
        s = run("demo", "demo." + e, "a.png", "b.jpg"); ck(s.returncode == 0, "demo." + e + ": " + s.stderr[:300])
    base = run("lee", "demo.sdoc").stdout
    esp = ("I 0 png 120 80 1701 1134 %d %s\nI 1 jpeg 200 150 3000 2250 %d %s\nI 2 png 120 80 567 567 %d %s\n" % (len(A), firma(A), len(B), firma(B), len(A), firma(A))
           + "|1|0|Informe con fotos\n|0|0|Antes {0} y despues de la imagen.\n|0|1|{1}\n|0|0|Una tabla:\nC|0|0|Logo\nC|0|0|{2}\n|0|0|\n"
           + "Z1 I 0 png 120 80 567 378 %d %s\nZ1 |0|0|Pie {0}\n" % (len(A), firma(A)))
    ck(base == esp, "el ejemplo (las imagenes, sus bytes y donde van):\n" + base + "\nesperado:\n" + esp)
    for e in ("odt", "docx"):
        s = run("lee", "demo." + e); ck(s.returncode == 0 and s.stdout == base, "ida y vuelta demo." + e + ":\n" + s.stdout[:900] + s.stderr[:300])
    sd = open(os.path.join(d, "demo.sdoc"), "rb").read()
    ck(sd.startswith(b"SOMA-DOC 6\n") and b"\nI 1701 1134 %d\n" % len(A) in sd, "SOMA-DOC 6 con sus imagenes")
    s = run("lee", "demo.md")
    im = [l for l in s.stdout.splitlines() if l.startswith("I ")]
    ck(s.returncode == 0 and len(im) == 3 and all(l.split()[7:9] == x for l, x in zip(im, [[str(len(A)), firma(A)], [str(len(B)), firma(B)], [str(len(A)), firma(A)]])) and "|0|0|Antes {0} y despues de la imagen." in s.stdout,
       "el Markdown vuelve con las mismas imagenes (data:):\n" + s.stdout[:600] + s.stderr[:300])
    ck("![imagen](data:image/png;base64," in open(os.path.join(d, "demo.md"), encoding="utf-8").read(), "Markdown: ![imagen](data:image/png;base64,...)")
    zo = zipfile.ZipFile(os.path.join(d, "demo.odt")); zd = zipfile.ZipFile(os.path.join(d, "demo.docx"))
    for zz, nom in ((zo, "ODT"), (zd, "DOCX")):
        for p in zz.namelist():
            if p.endswith(".xml") or p.endswith(".rels"):
                try: xml.dom.minidom.parseString(zz.read(p))
                except Exception as ex: ck(False, "XML mal formado en " + nom + " " + p + ": " + str(ex))
    # DOCX
    w = zd.read("word/document.xml").decode(); ct = zd.read("[Content_Types].xml").decode(); rl = zd.read("word/_rels/document.xml.rels").decode()
    ck(w.count("<w:drawing>") == 3 and '<wp:extent cx="1080135" cy="720090"/>' in w and 'r:embed="rIdI0"' in w, "DOCX: tres imagenes en linea con su tamano (EMU)")
    ck(zd.read("word/media/imagen0.png") == A and zd.read("word/media/imagen1.jpeg") == B and zd.read("word/media/z1_imagen0.png") == A, "DOCX: los bytes, tal cual, en word/media")
    ck('Extension="png" ContentType="image/png"' in ct and 'Extension="jpeg" ContentType="image/jpeg"' in ct, "DOCX: los tipos de las imagenes")
    ck('Id="rIdI1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/imagen1.jpeg"' in rl, "DOCX: las relaciones")
    ck('Target="media/z1_imagen0.png"' in zd.read("word/_rels/footer1.xml.rels").decode() and "<w:drawing>" in zd.read("word/footer1.xml").decode(), "DOCX: la imagen del pie, con sus relaciones")
    ck(len(set(re.findall(r'<wp:docPr id="(\d+)"', w + zd.read("word/footer1.xml").decode()))) == 4, "DOCX: cada imagen con su id")
    # ODT
    con = zo.read("content.xml").decode(); man = zo.read("META-INF/manifest.xml").decode(); sty = zo.read("styles.xml").decode()
    ck(con.count("<draw:frame ") == 3 and 'text:anchor-type="as-char" svg:width="3.000cm" svg:height="2.000cm"' in con and 'xlink:href="Pictures/imagen1.jpeg"' in con, "ODT: marcos en linea con su tamano")
    ck(zo.read("Pictures/imagen1.jpeg") == B and zo.read("Pictures/Z1imagen0.png") == A and 'manifest:full-path="Pictures/imagen0.png" manifest:media-type="image/png"' in man, "ODT: Pictures/ y el manifiesto")
    ck("<draw:frame " in sty and "Pictures/Z1imagen0.png" in sty, "ODT: la del pie, en styles.xml")
    # python-docx
    try:
        import docx
        from docx.shared import Cm
        dd = docx.Document(os.path.join(d, "demo.docx"))
        ck(len(dd.inline_shapes) == 3 and round(dd.inline_shapes[0].width / 635) == 1701 and round(dd.inline_shapes[1].height / 635) == 2250, "python-docx: las imagenes en linea y su tamano")
        nd = docx.Document(); nd.add_paragraph("Una foto:"); nd.add_picture(os.path.join(d, "b.jpg"), width=Cm(5)); nd.save(os.path.join(d, "py.docx"))
        s = run("lee", "py.docx")
        ck(s.returncode == 0 and re.search(r"^I 0 jpeg 200 150 2835 2126 %d %s$" % (len(B), firma(B)), s.stdout, re.M) and "|0|0|{0}" in s.stdout, "SOMA lee la imagen de python-docx:\n" + s.stdout + s.stderr[:300])
    except ImportError:
        print("(sin python-docx: se salta)")
    # de Word: wp:anchor (flotante: en linea en SOMA), VML (v:imagedata) y un mc:AlternateContent (la de mc:Choice, no las dos)
    W = 'xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:v="urn:schemas-microsoft-com:vml" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006"'
    def blip(rid, cx, cy, anchor=False):
        t = "wp:anchor" if anchor else "wp:inline"
        return '<w:r><w:drawing><%s><wp:extent cx="%d" cy="%d"/><wp:docPr id="1" name="x" descr="texto alternativo"/><a:graphic><a:graphicData><a:blip r:embed="%s"/></a:graphicData></a:graphic></%s></w:drawing></w:r>' % (t, cx, cy, rid, t)
    body = ('<w:p><w:r><w:t>uno</w:t></w:r>' + blip("rA", 635 * 1000, 635 * 500, True) + '</w:p>'
            '<w:p><w:r><w:pict><v:shape style="width:50pt;height:30pt"><v:imagedata r:id="rB" o:title=""/></v:shape></w:pict></w:r></w:p>'
            '<w:p><mc:AlternateContent><mc:Choice Requires="wps">' + blip("rA", 635 * 300, 635 * 200) + '</mc:Choice><mc:Fallback><w:r><w:pict><v:imagedata r:id="rB"/></w:pict></w:r></mc:Fallback></mc:AlternateContent></w:p>'
            '<w:p>' + blip("rNo", 6350, 6350) + blip("rRoto", 6350, 6350) + '<w:r><w:t>fin</w:t></w:r></w:p>')
    rels = ('<?xml version="1.0"?><Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships">'
            '<Relationship Id="rA" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/a.png"/>'
            '<Relationship Id="rB" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="/word/media/b.jpeg"/>'
            '<Relationship Id="rRoto" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/image" Target="media/roto.png"/></Relationships>')
    zp = os.path.join(d, "word.docx")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("[Content_Types].xml", "<Types/>"); zz.writestr("word/document.xml", '<?xml version="1.0"?><w:document ' + W + '><w:body>' + body + '</w:body></w:document>')
        zz.writestr("word/_rels/document.xml.rels", rels); zz.writestr("word/media/a.png", A); zz.writestr("word/media/b.jpeg", B); zz.writestr("word/media/roto.png", b"esto no es un PNG")
    s = run("lee", zp)
    ck(s.returncode == 0 and s.stdout == "I 0 png 120 80 1000 500 %d %s\nI 1 jpeg 200 150 3000 2250 %d %s\nI 2 png 120 80 300 200 %d %s\n|0|0|uno{0}\n|0|0|{1}\n|0|0|{2}\n|0|0|fin\n"
       % (len(A), firma(A), len(B), firma(B), len(A), firma(A)), "Word: wp:anchor, VML, mc:AlternateContent (una sola), y lo roto se salta:\n" + s.stdout + s.stderr[:300])
    O = 'xmlns:office="urn:oasis:names:tc:opendocument:xmlns:office:1.0" xmlns:text="urn:oasis:names:tc:opendocument:xmlns:text:1.0" xmlns:draw="urn:oasis:names:tc:opendocument:xmlns:drawing:1.0" xmlns:svg="urn:oasis:names:tc:opendocument:xmlns:svg-compatible:1.0" xmlns:xlink="http://www.w3.org/1999/xlink"'
    c = ('<?xml version="1.0"?><office:document-content ' + O + '><office:body><office:text>'
         '<text:p>a<draw:frame text:anchor-type="paragraph" svg:width="2in" svg:height="1in"><draw:image xlink:href="./Pictures/a.png"/><svg:title>titulo</svg:title><svg:desc>desc</svg:desc></draw:frame>b</text:p>'
         '<text:p><draw:frame svg:width="1cm" svg:height="1cm"><draw:image xlink:href="http://example.com/x.png"/></draw:frame><draw:frame><draw:image xlink:href="Pictures/falta.png"/></draw:frame>c</text:p>'
         '</office:text></office:body></office:document-content>')
    zp = os.path.join(d, "lo.odt")
    with zipfile.ZipFile(zp, "w") as zz:
        zz.writestr("mimetype", "application/vnd.oasis.opendocument.text"); zz.writestr("content.xml", c); zz.writestr("Pictures/a.png", A)
    s = run("lee", zp)
    ck(s.returncode == 0 and s.stdout == "I 0 png 120 80 2880 1440 %d %s\n|0|0|a{0}b\n|0|0|c\n" % (len(A), firma(A)),
       "ODT: marco anclado al parrafo, sin su titulo ni descripcion; una de fuera y una que falta, no:\n" + s.stdout + s.stderr[:300])
    # LibreOffice
    so = shutil.which("soffice") or shutil.which("libreoffice")
    pdfi = shutil.which("pdfimages")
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
                ck(s.returncode == 0 and s.stdout == base, "el " + dst + " de LibreOffice (de " + src + ") vuelve igual:\n" + s.stdout[:900] + s.stderr[:300])
        if pdfi:
            for e in ("odt", "docx"):
                p = conv("demo." + e, "pdf", "pdf_" + e)
                ck(p is not None, "LibreOffice imprime demo." + e)
                if not p: continue
                li = subprocess.run([pdfi, "-list", p], capture_output=True, text=True).stdout.splitlines()[2:]
                tam = sorted((int(x.split()[3]), int(x.split()[4])) for x in li if x.split()[2] == "image")
                quiere = [(120, 80), (120, 80), (120, 80)] + ([] if JPEG_FALSO else [(200, 150)])   # SOMA_645: sin PIL, el JPEG no se dibuja
                ck(tam == quiere, "el PDF de LibreOffice lleva las imagenes (" + e + "): " + str(tam))
        else:
            print("(sin pdfimages: no se mira el PDF)")
    else:
        print("(sin LibreOffice: se salta)")
    # fuzz
    random.seed(445)
    for k in range(200):
        b = bytearray(sd)
        for _ in range(random.randint(1, 10)):
            b[random.randrange(len(b))] = random.choice(b"0123456789 -\nIPAZ=+/ab")
        if k % 4 == 0: b = b[:random.randrange(len(b))]
        p = os.path.join(d, "roto.sdoc")
        open(p, "wb").write(bytes(b))
        s = run("lee", p)
        ck(s.returncode in (0, 1) and "ERROR: AddressSanitizer" not in s.stderr and "LeakSanitizer" not in s.stderr, "fuzz sdoc " + str(k) + ": rc=" + str(s.returncode) + " " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_445: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
