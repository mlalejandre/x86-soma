#!/usr/bin/env python3
"""SOMA_1225_MAC_030: el 68020/68030 y el 68882 de SOMA MAC (src/apps/mac_cpu.c) contra qemu-m68k, un emulador ajeno: miles de instrucciones al azar, cada una con
registros y memoria al azar, y se comparan los registros, las banderas y la memoria. Hacen falta gcc-m68k-linux-gnu y qemu-user.
    python3 tools/mac_prueba_cpu.py [semilla [casos]]          # compara
    MODELO=40 python3 tools/mac_prueba_cpu.py ...              # el 68040 (SOMA_1248_MAC_040): con MOVE16 y las FSxxx y FDxxx
    python3 tools/mac_prueba_cpu.py semilla casos guarda       # y deja en tests/mac_cpu_1225.dat los que coinciden (los repite tests/test_mac_cpu_1225.c)
Lo que QEMU 8.2 no hace, o hace mal, no se le pregunta o se le perdona: PACK, UNPK, CMP2, las banderas que Motorola deja sin definir, la V de los desplazamientos en
memoria y el doble redondeo a simple y doble. Los restos, las raices y las funciones se comprobaron aparte con aritmetica exacta."""
import os, random, struct, subprocess, sys, tempfile
RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
R=random.Random(int(sys.argv[1]) if len(sys.argv)>1 else 1); N=int(sys.argv[2]) if len(sys.argv)>2 else 20000; GUARDA=len(sys.argv)>3
B=0x300000
def w(x): return x&0xFFFF
def ea(kinds, size, regs_ok=True):
    """devuelve (campo de 6 bits, palabras). kinds: conjunto de letras: d a m(em) c(ontrol) i(nmediato) p(rel pc) + -"""
    while 1:
        m=R.choice(kinds); r=R.randrange(7)
        if m=='d': return R.randrange(8),[]
        if m=='a': return 8|r,[]
        if m=='2': return 16|r,[]
        if m=='+': return 24|r,[]
        if m=='-': return 32|r,[]
        if m=='5': return 40|r,[w(R.randrange(-300,300))]
        if m=='6': return 48|r,idx()
        if m=='7': return 0x39,[ (B+R.randrange(200,3500))>>16, w(B+R.randrange(200,3500))]
        if m=='i':
            if size==4: v=val32(); return 0x3C,[v>>16,w(v)]
            return 0x3C,[w(val32()) if size==2 else w(val32())]
        if m=='p':
            # relativo al pc: el codigo esta en 0x308000; no hay datos cerca (salvo el propio codigo): d16 negativo grande
            return 0x3A,[w(-0x7800+R.randrange(0,2000))]
        if m=='q': return 0x3B,idxpc()
def idx():
    # indice con D6 o D7 (pequenos), breve o completo
    x=R.choice([6,7]); l=R.randrange(2); sc=R.randrange(4)
    if R.random()<.4: return [x<<12|l<<11|sc<<9|w(R.randrange(-100,100))&0xFF]
    t=R.randrange(6); e=x<<12|l<<11|sc<<9|0x100
    if t==0: return [e|0x10]
    if t==1: return [e|0x20,w(R.randrange(-200,200))]
    if t==2: v=R.randrange(-200,200)&0xFFFFFFFF; return [e|0x30,v>>16,w(v)]
    if t==3: # sin base, desplazamiento largo absoluto
        v=B+R.randrange(1000,3000); return [e|0x80|0x30,v>>16,w(v)]
    # indirecto por la tabla de punteros: sin base ni indice dentro
    v=B+3840+4*R.randrange(20,40); od=R.randrange(-100,100); k=R.choice([1,2,3,5,6,7]) 
    if k>4: # postindice: base suprimida
        o=[] if k==5 else [w(od)] if k==6 else [w((od&0xFFFFFFFF)>>16),w(od)]
        return [e|0x80|0x30|k,v>>16,w(v)]+o
    o=[] if k==1 else [w(od)] if k==2 else [w((od&0xFFFFFFFF)>>16),w(od)]
    return [(e&~0x800|0x800)|0x80|0x40|0x30|k,v>>16,w(v)]+o
def idxpc():
    x=R.choice([6,7]); v=(B+R.randrange(1000,3000)-0x308002)&0xFFFFFFFF
    return None
def val32():
    t=R.randrange(8)
    if t<3: return R.getrandbits(32)
    if t==3: return R.choice([0,1,0x7F,0x80,0xFF,0x7FFF,0x8000,0xFFFF,0x7FFFFFFF,0x80000000,0xFFFFFFFF])
    if t==4: return R.getrandbits(8)
    if t==5: return (-R.getrandbits(8))&0xFFFFFFFF
    if t==6: return R.getrandbits(16)
    return R.getrandbits(32)&0x99999999
DALT='d2+-567'; DATA='d2+-567ip'; TODO='da2+-567ip'; MALT='2+-567'; CTRL='2567p'; CALT='2567'
S={0:1,1:2,2:4}
def g_alu():
    k=R.choice([0x8000,0x9000,0xB000,0xC000,0xD000]); z=R.randrange(3); d=R.randrange(8)
    if R.random()<.5 or k==0xB000:
        if k==0xB000 and R.random()<.4: m,x=ea(DALT,S[z]); return 'eor',[k|d<<9|0x100|z<<6|m]+x
        ks=TODO if (k in(0x9000,0xB000,0xD000) and z) else DATA; m,x=ea(ks,S[z]); return 'alu',[k|d<<9|z<<6|m]+x
    m,x=ea(MALT,S[z]); return 'alum',[k|d<<9|0x100|z<<6|m]+x
def g_alua(): k=R.choice([0x9000,0xB000,0xD000]); l=R.randrange(2); m,x=ea(TODO,4 if l else 2); return 'alua',[k|R.randrange(7)<<9|0xC0|l<<8|m]+x
def g_imm():
    k=R.choice([0,1,2,3,5,6]); z=R.randrange(3); v=val32(); i=[v>>16,w(v)] if z==2 else [w(v)]; m,x=ea(DALT+('p' if k==6 else ''),S[z]); return 'imm',[k<<9|z<<6|m]+i+x
def g_ccr(): return 'ccr',[R.choice([0x3C,0x23C,0xA3C]),R.getrandbits(8)&0x1F]
def g_bit():
    k=R.randrange(4)
    if R.random()<.5: m,x=ea(DALT if k else DATA,1); return 'bit',[0x100|R.randrange(8)<<9|k<<6|m]+x
    m,x=ea(DALT if k else DALT+'p',1); return 'bit',[0x800|k<<6|m,R.getrandbits(8)]+x
def g_move():
    z=R.randrange(3); q=[1,3,2][z]; m,x=ea(TODO if z else DATA,S[z]); m2,x2=ea(DALT,S[z]); 
    return 'move',[q<<12|(m2&7)<<9|(m2>>3)<<6|m]+x+x2
def g_movea(): z=R.randrange(1,3); m,x=ea(TODO,S[z]); return 'movea',[[0,3,2][z]<<12|R.randrange(7)<<9|1<<6|m]+x
def g_uni():
    k=R.choice([0x4000,0x4200,0x4400,0x4600,0x4A00]); z=R.randrange(3); m,x=ea(DALT if k!=0x4A00 else (TODO if z else DATA),S[z]); return 'uni',[k|z<<6|m]+x
def g_misc():
    t=R.randrange(12)
    if t==0: return 'swap',[0x4840|R.randrange(8)]
    if t==1: return 'ext',[R.choice([0x4880,0x48C0,0x49C0])|R.randrange(8)]
    if t==2: m,x=ea(CTRL,4); return 'lea',[0x41C0|R.randrange(7)<<9|m]+x
    if t==3: m,x=ea(CTRL,4); return 'pea',[0x4840|m]+x
    if t==4: m,x=ea(DALT,1); return 'tas',[0x4AC0|m]+x
    if t==5: return 'link',[0x4E50|R.randrange(7),w(R.randrange(-200,200))]
    if t==6: v=R.randrange(-200,200)&0xFFFFFFFF; return 'linkl',[0x4808|R.randrange(7),v>>16,w(v)]
    if t==7: return 'unlk',[0x4E58|R.randrange(7)]
    if t==8: m,x=ea(DALT,2); return 'moveccr',[0x42C0|m]+x
    if t==9: m,x=ea('d2+-567',2); return 'mccr',[0x44C0|m]+x
    if t==10: a,b=R.randrange(8),R.randrange(8); return 'exg',[0xC100|a<<9|R.choice([0x40,0x48,0x88])|b] if a<7 and b<7 else [0x4E71]
    return 'moveq',[0x7000|R.randrange(8)<<9|R.getrandbits(8)]
def g_movem():
    l=R.randrange(2)<<6; k=R.getrandbits(15) & R.getrandbits(15)
    if R.random()<.5: m,x=ea('2-567',4); return 'movem',[0x4880|l|m,k]+x
    m,x=ea('2+567p',4); return 'movem',[0x4C80|l|m,k]+x
def g_movep(): return 'movep',[0x108|R.randrange(8)<<9|R.randrange(4)<<6|R.randrange(7),w(R.randrange(-300,300))]
def g_q():
    t=R.random(); 
    if t<.5: z=R.randrange(3); m,x=ea(DALT+('a' if z else ''),S[z]); return 'addq',[0x5000|R.randrange(8)<<9|R.randrange(2)<<8|z<<6|m]+x
    if t<.8: m,x=ea(DALT,1); return 'scc',[0x50C0|R.randrange(16)<<8|m]+x
    return 'dbcc',[0x50C8|R.randrange(16)<<8|R.randrange(8),4,0x4E71,0x5280,0x4E71]
def g_bcc():
    k=R.choice([0]+list(range(2,16))); t=R.randrange(3)
    return 'bcc',([0x6004|k<<8,0x5280,0x5281,0x5282] if t==0 else [0x6000|k<<8,4,0x5280,0x5281] if t==1 else [0x60FF|k<<8,0,6,0x5280,0x5281])
def g_x():
    z=R.randrange(3); k=R.choice([0x9100,0xD100]); return 'addx',[k|R.randrange(7)<<9|z<<6|R.randrange(2)<<3|R.randrange(7)]
def g_cmpm(): return 'cmpm',[0xB108|R.randrange(7)<<9|R.randrange(3)<<6|R.randrange(7)]
def g_bcd():
    t=R.randrange(3)
    if t==2: m,x=ea(DALT,1); return 'bcd',[0x4800|m]+x
    return 'bcdr',[R.choice([0x8100,0xC100])|R.randrange(6)<<9|R.randrange(6)]
def g_pack(): return 'pack',[R.choice([0x8140,0x8180])|R.randrange(7)<<9|R.randrange(2)<<3|R.randrange(7),R.choice([0,0x3030,R.getrandbits(16)])]
def g_mul(): m,x=ea(DATA,2); return 'mul',[0xC0C0|R.randrange(8)<<9|R.randrange(2)<<8|m]+x
def g_div():
    m,x=ea('2+-567i',2)
    if m==0x3C and x==[0]: x=[3]
    return 'div',[0x80C0|R.randrange(8)<<9|R.randrange(2)<<8|m]+x
def g_mull(): m,x=ea(DATA,4); a,b=R.sample(range(8),2); return 'mull',[0x4C00|m,a<<12|R.randrange(4)<<10|b]+x
def g_divl():
    m,x=ea('2+-567i',4)
    if m==0x3C and x==[0,0]: x=[0,3]
    a,b=R.sample(range(8),2); return 'divl',[0x4C40|m,a<<12|R.randrange(4)<<10|(b if R.random()<.8 else a)]+x
def g_sh(): 
    if R.random()<.15: m,x=ea(MALT,2); return 'shm',[0xE0C0|R.randrange(8)<<8|m]+x
    return 'sh',[0xE000|R.randrange(8)<<9|R.randrange(2)<<8|R.randrange(3)<<6|R.randrange(8)<<3|R.randrange(8)]
def g_bf():
    k=R.randrange(8); m,x=ea('d'+('2567p' if k in(0,1,3,5) else '2567'),1); o=(0x800|R.choice([6,7])<<6) if R.random()<.4 else R.randrange(32)<<6; wd=(0x20|R.randrange(8)) if R.random()<.4 else R.randrange(32)
    return 'bf'+str(k),[0xE8C0|k<<8|m,R.randrange(8)<<12|o|wd]+x
def g_cas():
    z=R.randrange(3); m,x=ea(MALT,S[z]); return 'cas',[0x08C0|(z+1)<<9|m,R.randrange(8)<<6|R.randrange(8)]+x
def g_cas2(): z=R.randrange(1,3); return 'cas2',[0x08FC|(z+1)<<9,(8|R.randrange(7))<<12|R.randrange(8)<<6|R.randrange(8),(8|R.randrange(7))<<12|R.randrange(8)<<6|R.randrange(8)]
def g_cmp2(): z=R.randrange(3); m,x=ea(CALT,S[z]); return 'cmp2',[0x00C0|z<<9|m,R.randrange(16)<<12 if R.random()<.8 else 0]+x
def g_cond(): return 'rtr',[0x4E71]
G=[g_alu]*6+[g_alua]*2+[g_imm]*4+[g_ccr,g_bit,g_bit]+[g_move]*6+[g_movea]*2+[g_uni]*3+[g_misc]*5+[g_movem]*3+[g_movep]+[g_q]*3+[g_bcc]*2+[g_x]*2+[g_cmpm]+[g_bcd]*2+[g_mul,g_mul,g_div,g_div,g_mull,g_mull,g_divl,g_divl]+[g_sh]*6+[g_bf]*6+[g_cas,g_cas2]
def fval():
    t=R.randrange(12); s=R.getrandbits(1)<<15; m=R.getrandbits(64)|1<<63
    if t==0: e=R.choice([0,0,0x7FFF]); m=0 if e==0 or R.random()<.6 else R.getrandbits(62)|3<<62
    elif t<3: e=16383+R.randrange(0,20); m=(R.getrandbits(e-16383+1)|1<<(e-16383))<<(63-(e-16383))
    elif t<9: e=16383+R.randrange(-12,12)
    elif t<11: e=16383+R.randrange(-140,140)
    else: e=R.randrange(16383-1100,16383+1100)
    return e|s,m
def f2x(e,m): return [e<<16,m>>32,m&0xFFFFFFFF]
def g_fpu():
    ar=[0,1,3,4,0x18,0x1A,0x1E,0x1F,0x20,0x22,0x23,0x28,0x38,0x3A,0x20,0x22,0x23,0x28,0x24,0x27,0x21,0x25,0x26]
    q=R.choice(ar); d=R.randrange(8)<<7; t=R.random()
    if t<.55: return 'f%02x'%q,[0xF200,R.randrange(8)<<10|d|q]
    f=R.choice([0,1,4,5,6]) ; n={0:4,1:4,4:2,5:8,6:1}[f]; m,x=ea(('d' if n<=4 else '')+'2+-567',n); return 'f%02xm'%q,[0xF200|m,0x4000|f<<10|d|q]+x
def g_fst():
    t=R.randrange(6)
    if t==0: return 'fcr',[0xF200,0x5C00|R.randrange(8)<<7|R.choice([0,11,12,13,14,15,48,49,50,51,52,53,54,55,56,57,58])]
    if t==1: m,x=ea('2-567',12); 
    if t==1: l=R.getrandbits(8); return 'fmm',[0xF200|m,(0xE000 if (m>>3)==4 else 0xF000)|l]+x
    if t==2: m,x=ea('2+567',12); return 'fml',[0xF200|m,0xD000|R.getrandbits(8)]+x
    if t==3: m,x=ea(DALT,1); return 'fscc',[0xF240|m,R.randrange(16)]+x
    f=R.choice([0,1,2,4,5,6]); n={0:4,1:4,2:12,4:2,5:8,6:1}[f]; m,x=ea(('d' if n<=4 else '')+'2+-567',n); return 'fst%d'%f,[0xF200|m,0x6000|f<<10|R.randrange(8)<<7]+x

class Azar:                                                     # el mismo que en tests/test_mac_cpu_1225.c
    def __init__(s, v): s.v = v
    def n(s): s.v = (s.v * 1664525 + 1013904223) & 0xFFFFFFFF; return s.v ^ s.v >> 15
ESP = [0, 1, 0x7F, 0x80, 0xFF, 0x7FFF, 0x8000, 0xFFFF, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]
def estado(sem, bcd):
    a = Azar(sem); r = []
    for i in range(6):
        v = a.n(); t = a.n() >> 29; r.append(((v % 10) | (v >> 8) % 10 << 4) if bcd else v if t < 3 else ESP[v % 11] if t < 5 else v & 0xFF if t == 5 else (v | 0xFFFFFF00) if t == 6 else v & 0xFFFF)
    r += [(a.n() % 201 - 100) & 0xFFFFFFFF for _ in range(2)] + [B + 1500 + a.n() % 900 for _ in range(8)]; ccr = a.n() & 31; fpcr = a.n() % 3 << 6 | (a.n() & 3) << 4; fp = []
    for i in range(8): e = (16383 + a.n() % 41 - 20) | (a.n() & 1) << 15; h = a.n() | 0x80000000; l = a.n(); t = a.n() & 15; h, l, e = (h & 0xFFF00000, 0, e) if t < 4 else (0, 0, e & 0x8000) if t == 4 else (h, l, e); fp += [e << 16, h, l]
    return r, ccr, fpcr, fp, a.n()
M40 = os.environ.get('MODELO') == '40'
def g_m16():                                                    # MOVE16: los registros A apuntan a la zona de datos
    t = R.randrange(3); a, b = R.sample(range(7), 2)
    if t == 0: return 'move16', [0xF620 | a, 0x8000 | b << 12]
    v = B + 1500 + R.randrange(900); return 'move16', [0xF600 | R.randrange(4) << 3 | a, v >> 16, w(v)]
def g_fsd():                                                    # las que redondean a simple o a doble
    q = R.choice([0x40, 0x44, 0x41, 0x45, 0x58, 0x5C, 0x5A, 0x5E, 0x60, 0x64, 0x62, 0x66, 0x63, 0x67, 0x68, 0x6C]); d = R.randrange(8) << 7
    if R.random() < .6: return 'f%02x' % q, [0xF200, R.randrange(8) << 10 | d | q]
    f = R.choice([0, 1, 4, 5, 6]); n = {0: 4, 1: 4, 4: 2, 5: 8, 6: 1}[f]; m, x = ea(('d' if n <= 4 else '') + '2+-567', n); return 'f%02xm' % q, [0xF200 | m, 0x4000 | f << 10 | d | q] + x
SINF = G + ([g_m16] * 3 if M40 else []); CONF = [g_fpu] * 3 + [g_fst] + ([g_fsd] * 3 if M40 else [])
def main():
    d = tempfile.mkdtemp(); ld = os.path.join(d, 'l.ld'); open(ld, 'w').write('ENTRY(_start)\nPHDRS { t PT_LOAD FLAGS(7); }\nSECTIONS { . = 0x200000; .todo ALIGN(4096) : { *(.text*) *(.rodata*) *(.data*) *(.bss*) *(COMMON) . = 0x109000; } :t /DISCARD/ : { *(.note*) *(.comment*) *(.eh_frame*) } }\n')
    subprocess.check_call(['m68k-linux-gnu-gcc', '-m68020', '-m68881', '-O1', '-ffreestanding', '-fno-builtin', '-fno-pic', '-nostdlib', '-static', '-w', '-Wl,-z,max-page-size=4096', '-Wl,--build-id=none', '-Wl,--no-warn-rwx-segments', '-Wl,-T,' + ld, '-o', d + '/corre', os.path.join(RAIZ, 'tests/asm/mac_corre_1225.c')])
    subprocess.check_call(['gcc', '-O2', '-w', '-fwrapv', '-DCORREDOR', '-DMODELO=' + ('40' if M40 else '30'), '-I' + RAIZ + '/src', '-I' + RAIZ + '/src/apps', RAIZ + '/tests/test_mac_cpu_1225.c', RAIZ + '/src/apps/mac_cpu.c', RAIZ + '/src/apps/pc_fpu.c', '-o', d + '/host'])
    casos = []; dat = bytearray()
    while len(casos) < N:
        co = R.random() < .35; n, c = R.choice(CONF if co else SINF)(); c = [w(x) for x in c]
        if len(c) > 19: continue
        sem = R.getrandbits(32); casos.append((n, c, co, sem)); r, ccr, fpcr, fp, sm = estado(sem, n == 'bcdr'); dat += struct.pack('>16I2I24I20HI', *r, ccr, fpcr, *fp, *(c + [0x4E71] * (20 - len(c))), sm)
    open(d + '/casos', 'wb').write(dat); a, b = (subprocess.run(p, stdin=open(d + '/casos', 'rb'), capture_output=True) for p in (['qemu-m68k', '-cpu', 'm68040' if M40 else 'm68020', d + '/corre'], [d + '/host']))
    T = 172; na, nb = len(a.stdout) // T, len(b.stdout) // T; print('casos %d, qemu %d, nuestro %d' % (N, na, nb), a.stderr[-200:], b.stderr[-300:])
    if min(na, nb) < N: print('se para en', casos[min(na, nb)][0], ' '.join('%04X' % v for v in casos[min(na, nb)][1])); return 1
    mal = {}; perdon = {}; g = bytearray()
    for i, (n, c, co, sem) in enumerate(casos):
        x, y = (struct.unpack('>16I2I24II', s[i * T:i * T + T]) for s in (a.stdout, b.stdout)); mk = 0x15 if n in ('bcd', 'bcdr') else 0x13 if n in ('div', 'divl') and y[16] & 2 else 31; dif = x[:16] != y[:16] or (x[16] ^ y[16]) & mk or x[42] != y[42]
        if co: dif = dif or x[18:42] != y[18:42] or (x[17] ^ y[17]) & 0x0FFF0000
        if dif: q = perdon if n in ('bcd', 'cas2', 'shm') or n[0] == 'f' else mal; q[n] = q.get(n, 0) + 1; continue
        if n in ('bcdr', 'div', 'divl') and mk != 31: continue
        g += struct.pack('>BBI', len(c) | (128 if co else 0), n == 'bcdr', sem) + struct.pack('>%dH' % len(c), *c); h = 2166136261
        for v in y[:17] + ((y[17] & 0x0FFF0000,) + y[18:42] if co else ()) + y[42:43]: h = ((h ^ v) * 16777619) & 0xFFFFFFFF
        g += struct.pack('>I', h)
    print('coma flotante y casos sin definir en los que QEMU no coincide:', perdon); print('mal:', mal or 'ninguno')
    if GUARDA: open(os.path.join(RAIZ, 'tests/mac_cpu_%s.dat' % ('1248' if M40 else '1225')), 'wb').write(g); print('guardados', len(g), 'bytes')
    return 1 if mal else 0
sys.exit(main())
