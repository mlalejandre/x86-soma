#!/usr/bin/env python3
"""SOMA_586_ACTUALIZA_SEGURA: la version nueva a prueba y la vuelta a la anterior, de verdad: QEMU con firmware UEFI (OVMF)
arrancando desde un pendrive de SOMA por USB, grabado y actualizado con tools/soma_disco.py.

  1. Pendrive nuevo con la version buena (build/usb/EFI/BOOT/BOOTX64.EFI): arranca; GRUBENV en 0, sin ANTERIOR.EFI.
  2. Se "actualiza" a una version ROTA (el mismo GRUB con un nucleo que no es un nucleo): se guarda la buena como ANTERIOR.EFI y
     GRUBENV pasa a 1. Primer arranque: GRUB lo pone en 2 e intenta la rota, que no llega. Se reinicia la maquina: GRUB ve el 2,
     pone 3 y arranca la ANTERIOR, y SOMA llega al escritorio.
  3. Se "actualiza" a una version BUENA distinta: arranca a prueba (2) y SOMA, al llegar al escritorio, la confirma (0).
    make ARCH=x86_64 t480s-usb && python3 tests/prueba_actualiza_586.py"""
import os, re, shutil, socket, subprocess, sys, tempfile, time
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EFI = os.path.join(RAIZ, 'build', 'usb', 'EFI', 'BOOT', 'BOOTX64.EFI')
OVMF = '/usr/share/OVMF/OVMF_CODE_4M.fd'
VARS = '/usr/share/OVMF/OVMF_VARS_4M.fd'
sys.path.insert(0, os.path.join(RAIZ, 'tools'))
import soma_disco as sd

def efi_con(nucleo, d, nombre):
    """un BOOTX64.EFI como el del pendrive, con otro nucleo dentro"""
    sal = os.path.join(d, nombre)
    subprocess.run(['grub-mkstandalone', '-O', 'x86_64-efi', '-o', sal,
                    '--modules=part_gpt part_msdos fat multiboot2 all_video gfxterm efi_gop normal test search search_fs_file loadenv chain echo sleep',
                    'boot/grub/grub.cfg=' + os.path.join(RAIZ, 'grub', 'grub-t480s.cfg'), 'boot/soma.elf=' + nucleo], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return open(sal, 'rb').read()

def estado(img):
    with open(img, 'rb') as f:
        dv = sd.Disco(f, sd.IMAGEN_SECT); i = sd.analizar(dv); fs = sd.Fat32(dv, i['sistema'].lba, i['sistema'].n)
        env = fs.leer('/EFI/SOMA/GRUBENV')
        try: fs.leer('/EFI/SOMA/ANTERIOR.EFI'); ant = True
        except sd.ErrorDisco: ant = False
    m = re.search(rb'soma_prueba=(\d)', env)
    return (int(m.group(1)) if m else None), ant

def graba(img, efi):
    with open(img, 'r+b') as f:
        sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), efi, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)

def arranca(img, d, nombre, ordenes, reinicia_tras=None, plazo=240):
    raw, mon, vars_ = (os.path.join(d, nombre + x) for x in ('.txt', '.sock', '.vars'))
    shutil.copy(VARS, vars_)
    q = subprocess.Popen(['qemu-system-x86_64', '-machine', 'q35', '-m', '1G', '-smp', '2',
                          '-drive', f'if=pflash,format=raw,readonly=on,file={OVMF}', '-drive', f'if=pflash,format=raw,file={vars_}',
                          '-device', 'qemu-xhci,id=x', '-drive', f'if=none,id=u,file={img},format=raw', '-device', 'usb-storage,bus=x.0,drive=u,bootindex=0',
                          '-fw_cfg', 'name=opt/soma/cmds,string=' + ';'.join(ordenes), '-serial', f'file:{raw}', '-display', 'none',
                          '-monitor', f'unix:{mon},server,nowait'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    leer = lambda: re.sub(r'\x1b\[[0-9;]*[a-zA-Z]', '', open(raw, 'rb').read().decode('utf-8', 'replace').replace('\r', '')) if os.path.exists(raw) else ''
    def monitor(o):
        try:
            s = socket.socket(socket.AF_UNIX); s.connect(mon); time.sleep(0.2); s.send((o + '\n').encode()); time.sleep(0.5); s.close()
        except OSError: pass
    if reinicia_tras:
        time.sleep(reinicia_tras); monitor('system_reset')
    t0 = time.time()
    while time.time() - t0 < plazo:
        time.sleep(2); s = leer()
        if '[CMD] uptime' in s and '[CMD-FIN]' in s.split('[CMD] uptime')[-1]: break
    time.sleep(2)
    monitor('quit')
    try: q.wait(10)
    except subprocess.TimeoutExpired: q.kill()
    return leer()

def main():
    if not os.path.exists(EFI) or not os.path.exists(OVMF):
        print('falta', EFI if not os.path.exists(EFI) else OVMF); return 2
    buena = open(EFI, 'rb').read()
    pruebas = []
    with tempfile.TemporaryDirectory() as d:
        img = os.path.join(d, 'pendrive.img')
        open(img, 'wb').truncate(sd.IMAGEN_SECT * 512)
        with open(img, 'r+b') as f:
            sd.grabar(sd.Disco(f, sd.IMAGEN_SECT), buena, b'', b'\n' * 1024, log=lambda *a: None, imagen=True)
        e0 = estado(img)
        pruebas.append(('pendrive nuevo: GRUBENV en 0 y sin anterior %s' % (e0,), e0 == (0, False)))
        basura = os.path.join(d, 'roto.elf'); open(basura, 'wb').write(os.urandom(4096))
        rota = efi_con(basura, d, 'rota.efi')
        graba(img, rota)
        e1 = estado(img)
        pruebas.append(('al actualizar se guarda la anterior y la nueva va a prueba %s' % (e1,), e1 == (1, True)))
        s1 = arranca(img, d, 'rota', ['@3000', 'actualizacion', 'uptime'], reinicia_tras=90)
        e2 = estado(img)
        pruebas.append(('la version rota no llega y, al reiniciar, arranca la anterior', '[SOMA ready]' in s1 and '[CMD] uptime' in s1))
        pruebas.append(('GRUBENV queda en 3 (se volvio a la anterior) %s' % (e2,), e2[0] == 3))
        pruebas.append(('actualizacion lo cuenta', 'se volvio a la version anterior' in s1))
        nucleo2 = os.path.join(d, 'soma2.elf'); shutil.copy(os.path.join(RAIZ, 'build', 'x86_64', 'soma.elf'), nucleo2)
        open(nucleo2, 'ab').write(b'\0' * 4096)                            # la misma, pero no identica: otra version
        buena2 = efi_con(nucleo2, d, 'buena2.efi')
        graba(img, buena2)
        e3 = estado(img)
        pruebas.append(('otra actualizacion: a prueba otra vez %s' % (e3,), e3 == (1, True)))
        s2 = arranca(img, d, 'buena', ['@3000', 'echo ESPERA', '@25000', 'actualizacion', 'uptime'])
        e4 = estado(img)
        pruebas.append(('la buena arranca', '[SOMA ready]' in s2))
        pruebas.append(('y al llegar al escritorio se confirma', '[ACTUALIZACION] la version nueva ha arrancado bien' in s2))
        pruebas.append(('GRUBENV en 0 %s' % (e4,), e4[0] == 0))
    mal = [n for n, ok in pruebas if not ok]
    for n, ok in pruebas: print(('ok    ' if ok else 'FALLO ') + n)
    if mal:
        print(s1[-1500:] if 's1' in dir() else ''); print(s2[-1500:] if 's2' in dir() else '')
    print('prueba_actualiza_586: %d de %d' % (len(pruebas) - len(mal), len(pruebas)))
    return 1 if mal else 0

if __name__ == '__main__':
    sys.exit(main())
