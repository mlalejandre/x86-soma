"""SOMA_458_CONVIERTE: convertir entre el documento editable y el maquetado (HTML y LaTeX).
  - ida y vuelta: el ejemplo (titulos, marcas, color, vinculo, listas, cita, tabla con encabezado, imagen, salto de pagina,
    alineaciones y los caracteres especiales de LaTeX) escrito en HTML y leido da lo mismo que en SOMA-DOC; en LaTeX tambien,
    salvo lo justificado y la imagen (aparte, "[imagen: nombre-img1.png, 26 mm]", que pone quien abre el documento)
  - el HTML esta bien formado y lleva la pagina para el maquetador (soma-pagina); el LaTeX compila con pdflatex (si lo hay)
  - un LaTeX y un HTML como los que escribe la gente (o la IA): titulo, resumen, secciones, formulas, notas, tablas, listas...
  - convertir .tex -> .docx y .html -> .odt
  - trozos y basura: nada se rompe (ASan)
    python3 tests/test_doc_fmt_458.py"""
import os, random, shutil, subprocess, sys, tempfile, html.parser
ASAN_FUGAS = "detect_leaks=0" if sys.platform == "darwin" else "detect_leaks=1"   # SOMA_861_CI_GITHUB: macOS no tiene LeakSanitizer
RAIZ = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
fallos = 0; n = 0
def ck(c, m):
    global fallos, n
    n += 1
    if not c:
        fallos += 1; print("FALLO:", m)
cc = os.environ.get("HOST_CC", "cc")
d = tempfile.mkdtemp(prefix="doc458_")
exe = os.path.join(d, "doc_cli_458")
S = ["src/apps/doc_core.c", "src/apps/doc_fmt.c", "src/apps/doc_fmt_lee.c", "src/apps/hoja_zip.c", "src/apps/hoja_zip_lee.c", "src/apps/web_f64.c", "src/apps/web_inflate.c", "src/core/png_enc.c"]
san = ["-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
base_cmd = [cc, "-std=gnu11", "-O1", "-g", "-w", "-DWEB_HOST_TEST", "-Isrc/apps", "-Isrc/core", "tests/doc_cli_458.c"] + S + ["-o", exe]
r = subprocess.run(base_cmd[:4] + san + base_cmd[4:], cwd=RAIZ, capture_output=True, text=True)
if r.returncode:
    r = subprocess.run(base_cmd, cwd=RAIZ, capture_output=True, text=True)
ck(r.returncode == 0, "compila la herramienta: " + r.stderr[:500])
env = dict(os.environ, ASAN_OPTIONS=ASAN_FUGAS)
def run(*a):
    return subprocess.run([exe] + list(a), cwd=d, capture_output=True, text=True, env=env)
def lee(f):
    s = run("lee", f); ck(s.returncode == 0, "lee " + f + ": " + s.stderr[:300]); return s.stdout

TEX = r"""\documentclass[11pt,a4paper]{article}
\usepackage[utf8]{inputenc}
% un comentario
\title{Energ\'ia solar en Espa\~na}
\author{Ana P\'erez \and Luis G\'omez}
\date{Noviembre de 2026}
\begin{document}
\maketitle
\begin{abstract}
Un estudio breve sobre la \textbf{energ\'ia solar}.
\end{abstract}
\section{Introducci\'on}
La potencia crece cada a\~no~--~sobre todo en el sur---y la f\'ormula $E = mc^2$ no
tiene nada que ver\footnote{Es un ejemplo.}. Tambi\'en $\alpha + \beta \leq \frac{1}{2}$.

Otro p\'arrafo con \emph{\'enfasis}, \texttt{c\'odigo}, \underline{subrayado} y \href{https://soma.example/solar}{un enlace}.
\subsection{Datos}
\begin{itemize}
  \item Primero
  \item Segundo con \textit{cursiva}
\end{itemize}
\begin{enumerate}
\item Uno
\end{enumerate}
\begin{table}[h]
\centering
\begin{tabular}{|l|c|r|}
\hline
\textbf{Regi\'on} & \textbf{MW} & \textbf{Cambio} \\
\hline
Andaluc\'ia & 1200 & +5\% \\
Murcia & 800 & +3\% \\
\hline
\end{tabular}
\caption{Potencia instalada}
\end{table}
\begin{equation}
\int_0^\infty e^{-x^2}\,dx = \frac{\sqrt{\pi}}{2}
\end{equation}
\begin{verbatim}
for i in range(3):
    print(i)
\end{verbatim}
\begin{quote}
Una cita famosa.
\end{quote}
\textcolor{red}{Rojo} y \textcolor[HTML]{00AA00}{verde}. \includegraphics[width=5cm]{grafica.png}
\newpage
\begin{center}
Final centrado
\end{center}
\end{document}
"""
HTML = """<!DOCTYPE html>
<html lang="es"><head><meta charset="utf-8"><title>Informe</title>
<meta name="soma-pagina" content="A4 apaisado; margen=15">
<style>h1{color:#123}</style><script>var x = "<p>no</p>";</script></head>
<body>
<div class="portada"><div class="sobretitulo">Informe anual</div><h1 class="titulo">Energ&iacute;a &amp; clima</h1><p class="subtitulo">Resumen de 2026</p></div>
<h2>1. Situaci&oacute;n</h2>
<p>Texto con <strong>negrita</strong>, <em>cursiva</em> y <span style="color:#c00000; font-size:14pt">rojo grande</span>.
Una l&iacute;nea<br>partida y &#241; &#x20AC;.</p>
<ul><li>Uno</li><li>Dos <a href="https://soma.example">enlace</a></li></ul>
<table><caption>Datos</caption><thead><tr><th>A</th><th>B</th></tr></thead><tbody><tr><td>1</td><td style="text-align:right">2</td></tr></tbody></table>
<blockquote>Una cita</blockquote>
<div class="salto-pagina"></div>
<h3 style="text-align:center">Fin</h3>
<p><img src="foto.png" width="200"> <img src="data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAAAIAAAACCAIAAAD91JpzAAAAE0lEQVR4nGP4z8DAwMAAIf7/ZwAAH+8E/AQhK6QAAAAASUVORK5CYII=" width="20"></p>
<pre>linea 1
  linea 2</pre>
</body></html>
"""
class Pila(html.parser.HTMLParser):
    VACIAS = {"meta", "br", "img", "hr", "link", "input"}
    def __init__(s):
        super().__init__(); s.pila = []; s.mal = []
    def handle_starttag(s, t, a):
        if t not in s.VACIAS: s.pila.append(t)
    def handle_endtag(s, t):
        if t in s.VACIAS: return
        if not s.pila or s.pila[-1] != t: s.mal.append(t)
        else: s.pila.pop()

if r.returncode == 0:
    for e in ("sdoc", "html", "tex", "docx"):
        s = run("demo", "demo." + e); ck(s.returncode == 0, "escribe demo." + e + ": " + s.stderr[:300])
    base = lee("demo.sdoc")
    ck("1 1 |Informe de prueba\n" in base and "{cC00000:rojo}" in base and "[1 0 0 cab] |Nombre" in base and " salto |Imagen: [img 76 bytes 1500x1500]" in base, "el ejemplo:\n" + base)
    h = lee("demo.html")
    ck(h == base, "HTML ida y vuelta (lo mismo que SOMA-DOC):\n" + h)
    t = lee("demo.tex")
    esperado = base.replace("0 3 |Un ", "0 0 |Un ").replace("Imagen: [img 76 bytes 1500x1500]\n", "Imagen: [imagen: demo-img1.png, 26 mm]\n")
    ck(t == esperado, "LaTeX ida y vuelta (salvo lo justificado y la imagen, aparte):\n" + t)
    ck(os.path.exists(os.path.join(d, "demo-img1.png")) and open(os.path.join(d, "demo-img1.png"), "rb").read()[:4] == b"\x89PNG", "LaTeX: la imagen, aparte")
    # el HTML
    src = open(os.path.join(d, "demo.html"), encoding="utf-8").read()
    p = Pila(); p.feed(src); p.close()
    ck(not p.pila and not p.mal, "HTML bien formado (sin cerrar: %s; mal cerradas: %s)" % (p.pila, p.mal))
    ck('<meta name="soma-pagina" content="A4; margen=30">' in src and '<h1 id="Informe%20de%20prueba" style="text-align:center;">' in src
       and "<thead><tr><th>Nombre</th><th>Valor</th></tr></thead>" in src and '<p style="break-before:page;page-break-before:always;">Imagen: <img' in src
       and 'src="data:image/png;base64,' in src and "&lt; &gt;" in src and '<a href="https://soma.example/a?b=1&amp;c=2#x">' in src, "HTML: pagina, anclas, encabezado de tabla, salto, imagen dentro, escapes, vinculo")
    tex = open(os.path.join(d, "demo.tex"), encoding="utf-8").read()
    ck("\\# \\$ \\% \\& \\_ \\{ \\} \\textasciitilde{} \\textasciicircum{} \\textbackslash{} \\textless{} \\textgreater{}" in tex and "\\href{https://soma.example/a?b=1&c=2\\#x}{v" in tex
       and "\\textcolor[HTML]{C00000}{rojo}" in tex and "$_{\\text{2}}$" in tex and "\\newpage" in tex and "\\includegraphics[width=26mm]{demo-img1.png}" in tex
       and "\\begin{tabular}{|p{" in tex and "\\section*{Informe de prueba}" in tex, "LaTeX: escapes, vinculo, color, subindice, salto, imagen, tabla, titulos")
    # pdflatex, si esta
    if shutil.which("pdflatex"):
        c = subprocess.run(["pdflatex", "-interaction=nonstopmode", "-halt-on-error", "demo.tex"], cwd=d, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=600)
        log = open(os.path.join(d, "demo.log"), encoding="latin-1").read() if os.path.exists(os.path.join(d, "demo.log")) else ""
        if "File `" in log and "not found" in log and c.returncode:
            print("(se salta) a pdflatex le falta un paquete:", [l for l in log.splitlines() if "not found" in l][:1])
        else:
            ck(c.returncode == 0 and os.path.exists(os.path.join(d, "demo.pdf")), "pdflatex compila el LaTeX: " + "\n".join(l for l in log.splitlines() if l.startswith("!"))[:400])
    else:
        print("(se salta) no hay pdflatex")
    # un LaTeX de verdad
    open(os.path.join(d, "muestra.tex"), "w", encoding="utf-8").write(TEX)
    m = lee("muestra.tex")
    for linea, que in [("1 1 |Energía solar en España\n", "\\title + \\maketitle: titulo centrado"), ("0 1 |Ana Pérez, Luis Gómez\n", "\\author con \\and"), ("0 1 |Noviembre de 2026\n", "\\date"),
                       ("0 1 |{f1:Resumen}\n6 3 |Un estudio breve sobre la {f1:energía solar}.\n", "abstract"), ("1 0 |Introducción\n", "\\section"), ("2 0 |Datos\n", "\\subsection"),
                       ("cada año – sobre todo en el sur—y la fórmula E = mc{f16:2} no tiene nada que ver\uf000. También α + β ≤ 1/2.\n", "guiones, formulas (superindice, griegas, \\leq, \\frac) y la nota (SOMA_459_NOTAS: una de verdad)"),
                       ("{f2:énfasis}, {m3:código}, {f4:subrayado} y {<https://soma.example/solar>:un enlace}.", "marcas y \\href"),
                       ("4 0 |Primero\n4 0 |Segundo con {f2:cursiva}\n5 0 |Uno\n", "listas"),
                       ("0 0 [1 0 0 cab] |Región\n0 0 [1 0 1 cab] |MW\n", "tabla: la primera fila en negrita, la de encabezado"), ("0 0 [1 2 2 cab] |+3%\n", "tabla: la ultima celda"),
                       ("0 1 |{f2:Potencia instalada}\n", "\\caption"), ("0 1 |∫{f32:0}{f16:∞}e{f16:-x2} dx = (√(π))/2\n", "equation, centrada"),
                       ("0 0 |{m3:for i in range(3):}\n0 0 |{m3:    print(i)}\n", "verbatim"), ("6 0 |Una cita famosa.\n", "quote"),
                       ("0 0 |{cDC2626:Rojo} y {c00AA00:verde}. [imagen: grafica.png, 50 mm]\n", "\\textcolor e \\includegraphics"), ("0 1 salto |Final centrado\n", "\\newpage y center")]:
        ck(linea in m, "LaTeX de verdad: " + que + "\n" + m)
    # un HTML de verdad
    open(os.path.join(d, "muestra.html"), "w", encoding="utf-8").write(HTML)
    m = lee("muestra.html")
    for linea, que in [("0 0 |Informe anual\n1 0 |Energía & clima\n0 0 |Resumen de 2026\n2 0 |1. Situación\n", "portada y titulos (entidades)"),
                       ("Texto con {f1:negrita}, {f2:cursiva} y {cC00000t28:rojo grande}. Una línea\n0 0 |partida y ñ €.\n", "marcas, style (color y tamano), <br> y entidades numericas"),
                       ("4 0 |Uno\n4 0 |Dos {<https://soma.example>:enlace}\n", "lista con vinculo"), ("0 0 |Datos\n0 0 [1 0 0 cab] |A\n", "caption y <th>"), ("0 2 [1 1 1 cab] |2\n", "alineacion de celda"),
                       ("6 0 |Una cita\n3 1 salto |Fin\n", "blockquote, salto-pagina, h3 centrado"), ("0 0 |[imagen: foto.png, 53 mm] [img 77 bytes 300x300]\n", "imagen de al lado y de dentro (solo con ancho: en proporcion)"),
                       ("0 0 |{m3:linea 1}\n0 0 |{m3:  linea 2}\n", "<pre>")]:
        ck(linea in m, "HTML de verdad: " + que + "\n" + m)
    ck("no</p>" not in m and "h1{" not in m, "HTML: sin <script> ni <style>")
    s = run("conv", "muestra.html", "re.html"); ck(s.returncode == 0, "convierte HTML -> HTML")
    ck(s.returncode == 0 and '<meta name="soma-pagina" content="A4 apaisado; margen=15">' in open(os.path.join(d, "re.html"), encoding="utf-8").read(), "HTML: la pagina (apaisada, 15 mm) se conserva")
    # convertir a los formatos editables
    for src, dst in (("muestra.tex", "muestra_tex.docx"), ("muestra.html", "muestra_html.odt"), ("muestra.tex", "muestra_tex.html")):
        s = run("conv", src, dst); ck(s.returncode == 0, "convierte " + src + " -> " + dst + ": " + s.stderr[:300])
        if s.returncode == 0:
            ck(lee(dst) == lee(src), "convertido " + dst + ": lo mismo que " + src)
    # trozos y basura
    for f in ("demo.html", "demo.tex", "muestra.html", "muestra.tex"):
        s = run("trozos", f); ck(s.returncode == 0 and s.stdout.strip() == "ok", "trozos de " + f + ": " + (s.stdout + s.stderr)[-400:])
    rnd = random.Random(458)
    piezas_tex = ["\\begin{", "\\end{", "}", "{", "[", "]", "$", "$$", "\\[", "\\]", "\\(", "\\)", "^", "_", "&", "\\\\", "%", "\n\n", "\\frac", "\\sqrt", "tabular", "itemize", "\\item",
                  "\\section", "\\textbf", "\\href", "\\'", "\\~", "\\verb|", "verbatim", "\\left(", "\\right", "equation", "\\includegraphics", "\\hline", "x", " ", "\303\251", "\\maketitle", "\\title{a}"]
    piezas_html = ["<", ">", "</", "<table>", "<tr>", "<td>", "</td>", "<th colspan=9>", "</table>", "<ul>", "<li>", "</ul>", "<ol>", "&", "&#", "&#x1F600;", "&amp", "<b>", "</b>", "<a href=\"",
                   "\"", "'", "<img src=\"data:image/png;base64,", "iVBORw0KGgo", "<pre>", "\n", "<br>", "<span style=\"color:#", "font-size:999pt", "<script>", "</script>", "<!--", "-->", "x", " ", "<h1>", "<p>"]
    for k in range(60):
        for ext, pz in (("tex", piezas_tex), ("html", piezas_html)):
            f = "basura%d.%s" % (k, ext)
            open(os.path.join(d, f), "w", encoding="utf-8").write("".join(rnd.choice(pz) for _ in range(rnd.randint(1, 400))))
            s = run("lee", f); ck(s.returncode in (0, 1) and "ERROR: AddressSanitizer" not in s.stderr and "runtime error" not in s.stderr, "basura " + f + ": " + s.stderr[-400:])
shutil.rmtree(d, ignore_errors=True)
print("test_doc_fmt_458: %d comprobaciones, %d fallos" % (n, fallos))
sys.exit(1 if fallos else 0)
