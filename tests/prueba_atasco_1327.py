#!/usr/bin/env python3
"""SOMA_1327_ATASCOS: en QEMU, con el navegador de verdad: una pagina que se atasca (de once maneras) no se lleva por delante el navegador. Con cada una se mide cuanto
se tarda en poder ver otra pagina: abriendola encima, cerrando la pestana (Ctrl+W) y cerrando la ventana.
    make ARCH=x86_64 && python3 tests/prueba_atasco_1327.py [caso ...]        TOPE=segundos (12)
    MANOS=1: con el teclado. Una pagina viva en una pestana y la atascada en otra: volver a la viva (Ctrl+Tab), cerrar la atascada (Ctrl+W), y cerrar la ventana entera (Alt+F4) y volver a abrir"""
import http.server, os, socket, socketserver, subprocess, sys, tempfile, threading, time, urllib.parse

R = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ISO = os.environ.get("ISO") or os.path.join(R, "build", "x86_64", "soma.iso"); TOPE = float(os.environ.get("TOPE", "12"))
C = "<!doctype html><meta charset=utf-8><title>%s</title><p>pagina %s<script>%s</script>"
CASOS = {
    "bucle": "setTimeout(function(){for(;;){}},300)",
    "bucle_al_cargar": "for(;;){}",
    "promesas": "setTimeout(function(){(function f(){Promise.resolve().then(f)})()},300)",
    "tareas_largas": "setInterval(function(){var t=Date.now();while(Date.now()-t<4000);},10)",
    "colocar": "setTimeout(function(){var d=document.body;for(var i=0;i<3000;i++){var e=document.createElement('div');e.textContent=i;d.appendChild(e)}for(;;){d.style.width=(500+Math.random()*300)+'px';d.offsetHeight}},300)",
    "recarga": "setTimeout(function(){location.reload()},1)",
    "avisos": "setTimeout(function(){for(;;)alert('otra vez')},300)",
    "regex": "setTimeout(function(){/^(a+)+$/.test('aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa!')},300)",
    "memoria": "setTimeout(function(){var a=[];for(;;)a.push(new Array(1000).fill(a.length))},300)",
    "nodos": "setTimeout(function(){for(;;)document.body.appendChild(document.createElement('p')).textContent='mas'},300)",
}
hecho = {}; vivo = []
VIVA = "setInterval(function(){if(!document.hidden)fetch('/vivo?'+Date.now())},300)"


class H(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a): pass

    def do_GET(self):
        n = urllib.parse.urlparse(self.path).path.strip("/"); hecho.setdefault(n, time.time())
        if n == "vivo": vivo.append(time.time())
        if n == "muda": time.sleep(100); return                              # un servidor que no contesta
        if n == "gotas":                                                     # y otro que contesta de octeto en octeto
            try:
                self.send_response(200); self.send_header("Content-Type", "text/html"); self.send_header("Content-Length", "100000"); self.end_headers()
                for _ in range(200): self.wfile.write(b"<"); self.wfile.flush(); time.sleep(0.5)
            except OSError: pass
            return
        b = (C % (n, n, VIVA if n.startswith("viva") else CASOS.get(n.rstrip("_"), "fetch('/visto_%s')" % n))).encode()
        self.send_response(200); self.send_header("Content-Type", "text/html"); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)


def espera(k, s):
    t = time.time()
    while time.time() - t < s:
        if k in hecho: return hecho[k]
        time.sleep(0.05)
    return 0


def manos(casos, u, mon):
    """el teclado, por el monitor de QEMU; las paginas las abren las ordenes de la consola"""
    m = socket.socket(socket.AF_UNIX); m.connect(mon); tecla = lambda k: m.sendall(("sendkey %s\n" % k).encode()); mal = 0
    def vuelve(t0, s):                                                       # la pagina viva vuelve a verse
        while time.time() - t0 < s:
            if [x for x in vivo if x > t0 + 0.05]: return max(0.1, [x for x in vivo if x > t0 + 0.05][0] - t0)
            time.sleep(0.05)
        return 0
    def di(ok, c, que, v): print("  ok   " if ok else "  FALLO", "%-16s %-14s" % (c, que), "%.1f s" % v if v else "nunca", flush=True); return not ok
    for c in casos:
        if not espera("viva_" + c, 90): return mal + di(0, c, "abrir la viva", 0)
        time.sleep(3); tecla("ctrl-t")                                       # la orden siguiente abre la atascada en la pestana nueva
        a = espera(c, 40)
        if not a: return mal + di(0, c, "abrir la mala", 0)
        time.sleep(4); t0 = time.time(); tecla("ctrl-tab"); v = vuelve(t0, 14); mal += di(v and v < 10, c, "Ctrl+Tab", v)
        time.sleep(3); tecla("ctrl-tab"); time.sleep(4); t0 = time.time(); tecla("ctrl-w"); v = vuelve(t0, 14); mal += di(v and v < 7, c, "Ctrl+W", v)
        a = espera(c + "_", 60)                                              # otra vez, para cerrar la ventana
        time.sleep(4); tecla("alt-f4"); time.sleep(1); tecla("alt-f4"); t0 = time.time()
        v = espera("visto_tras_" + c, 40); mal += di(v and v - hecho["tras_" + c] < 6, c, "Alt+F4 y abrir", v and v - hecho["tras_" + c])
    return mal


def main():
    if not os.path.exists(ISO): print("falta", ISO); return 2
    s = socketserver.ThreadingTCPServer(("127.0.0.1", 0), H, bind_and_activate=False); s.allow_reuse_address = True; s.daemon_threads = True; s.server_bind(); s.server_activate()
    threading.Thread(target=s.serve_forever, daemon=True).start(); u = "http://10.0.2.2:%d/" % s.server_address[1]
    casos = sys.argv[1:] or list(CASOS) + ["muda", "gotas"]; mal = 0; orden = ["@9000", "navegador " + u + "inicio"]
    for c in casos: orden += ["@4000", "navegador " + u + c, "@7000", "navegador " + u + "tras_" + c, "@%d" % int(TOPE * 1000)]
    if os.environ.get("MANOS"):
        orden = ["@9000", "navegador " + u + "inicio"]
        for c in casos: orden += ["@4000", "navegador " + u + "viva_" + c, "@9000", "navegador " + u + c, "@45000", "navegador " + u + c + "_", "@12000", "navegador " + u + "tras_" + c, "@6000"]
    d = tempfile.mkdtemp(); raw = d + "/s.txt"; mon = d + "/m.sock"
    q = subprocess.Popen(["qemu-system-x86_64", "-machine", "q35", "-m", "2G", "-smp", "2", "-cdrom", ISO, "-boot", "d", "-netdev", "user,id=n0", "-device", "virtio-net-pci,netdev=n0",
                          "-fw_cfg", "name=opt/soma/cmds,string=" + ";".join(orden + ["echo FIN1327"]).replace(",", ",,"), "-serial", "file:" + raw, "-display", "none",
                          "-monitor", "unix:%s,server,nowait" % mon, "-no-reboot"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    lee = lambda: open(raw, "rb").read().decode("utf-8", "replace") if os.path.exists(raw) else ""
    try:
        if not espera("visto_inicio", 120): print("no arranca", lee()[-1500:]); return 1
        if os.environ.get("MANOS"): mal = manos(casos, u, mon)
        for c in casos if not os.environ.get("MANOS") else []:
            a = espera(c, 60); time.sleep(7) if a else None; t0 = (a or time.time()) + 7
            v = espera("visto_tras_" + c, TOPE + 6); ok = bool(v) and v - t0 < 6; mal += not ok
            print("  ok   " if ok else "  FALLO", "%-16s" % c, "otra pagina a los %.1f s (pedida a los %.1f)" % (max(0, v - t0), hecho.get("tras_" + c, t0) - t0) if v else "no se pudo ver otra pagina en %d s" % (TOPE + 6), flush=True)
    finally:
        q.kill()
    t = lee(); import re
    if "PANIC" in t or mal or os.environ.get("VER"): print(re.sub(r"\n+", "\n", t)[-1800:])
    return 1 if mal or "PANIC" in t else 0


sys.exit(main())
