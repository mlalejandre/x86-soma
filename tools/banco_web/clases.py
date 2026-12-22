#!/usr/bin/env python3
"""SOMA_985_CLASES: que propiedades tiene cada clase en Chrome y le faltan a la de SOMA en su prototype. Con lo que dice se escriben las listas de
src/apps/web_js_clases.js.   SOMA_PUPPETEER=carpeta python3 tools/banco_web/clases.py   (hace falta build/banco/motor, Node y puppeteer-core)"""
import json, os, pathlib, subprocess, tempfile
R = pathlib.Path(__file__).resolve().parents[2]
KINDS = """(()=>{const o={};for(const k of Object.getOwnPropertyNames(window)){if(!/^[A-Z]/.test(k))continue;let v;try{v=window[k]}catch(e){continue}if(typeof v!='function'||!v.prototype)continue;o[k]=Object.getOwnPropertyNames(v.prototype).filter(p=>p!='constructor')}return JSON.stringify(o)})()"""
JS = "const p=require('puppeteer-core');(async()=>{const b=await p.launch({executablePath:'/usr/bin/google-chrome',args:['--no-sandbox'],headless:true});const g=await b.newPage();await g.goto('about:blank');console.log(await g.evaluate(process.argv[1]));await b.close()})()"
chrome = json.loads(subprocess.run(["node", "-e", JS, KINDS], capture_output=True, text=True, check=True, cwd=os.environ.get("SOMA_PUPPETEER", ".")).stdout)
with tempfile.NamedTemporaryFile("w", suffix=".html", delete=False) as f: f.write("<p>")
soma = json.loads(subprocess.run([str(R / "build/banco/motor"), "-q", f.name, "-t", "50", "-e", KINDS], capture_output=True, text=True, check=True).stdout); os.unlink(f.name)
for c in sorted(chrome):
    if c not in soma: print("falta la clase", c); continue
    l = [p for p in chrome[c] if p not in soma[c]]
    if l: print(c + ":", " ".join(l))
