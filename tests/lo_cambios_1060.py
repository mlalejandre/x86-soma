#!/usr/bin/env python3
"""SOMA_1060_CAMBIOS: LibreOffice (por UNO) abre un archivo con cambios marcados, acepta o rechaza todos y dice el texto que queda.
    python3 tests/lo_cambios_1060.py archivo [archivo...]   una linea por archivo y por AceptarTodo / RechazarTodo"""
import os, subprocess, sys, tempfile, time
import uno
from com.sun.star.beans import PropertyValue
def pv(n, v): p = PropertyValue(); p.Name = n; p.Value = v; return p
with tempfile.TemporaryDirectory() as perfil:
    tubo = "soma1060_%d" % os.getpid()
    q = subprocess.Popen(["soffice", "--headless", "--norestore", "-env:UserInstallation=file://" + perfil, "--accept=pipe,name=%s;urp;" % tubo], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        loc = uno.getComponentContext(); res = loc.ServiceManager.createInstanceWithContext("com.sun.star.bridge.UnoUrlResolver", loc)
        for _ in range(120):
            try: ctx = res.resolve("uno:pipe,name=%s;urp;StarOffice.ComponentContext" % tubo); break
            except Exception: time.sleep(0.5)
        sm = ctx.ServiceManager; desk = sm.createInstanceWithContext("com.sun.star.frame.Desktop", ctx); disp = sm.createInstanceWithContext("com.sun.star.frame.DispatchHelper", ctx)
        for f in sys.argv[1:]:
            for orden in (".uno:AcceptAllTrackedChanges", ".uno:RejectAllTrackedChanges"):
                d = desk.loadComponentFromURL("file://" + os.path.abspath(f), "_blank", 0, (pv("Hidden", True),))
                disp.executeDispatch(d.CurrentController.Frame, orden, "", 0, ())
                e = d.Text.createEnumeration(); r = []
                while e.hasMoreElements():
                    p = e.nextElement()
                    if p.supportsService("com.sun.star.text.TextTable"): r += [p.getCellByName(n).String for n in p.CellNames]
                    else: r.append(p.String)
                print("|".join(r)); d.close(True)
        try: desk.terminate()
        except Exception: pass
    finally:
        try: q.wait(10)
        except Exception: q.kill()
