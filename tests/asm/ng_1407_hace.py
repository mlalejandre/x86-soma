#!/usr/bin/env python3
"""SOMA_1407_NEOGEO_ENSAMBLADOR: rehace tests/ng_ens_1407.h: dos programas al azar, uno del 68000 y otro del Z80, y los bytes que saca de ellos
GNU as (binutils-m68k-linux-gnu y binutils-z80). La prueba (tests/test_ng_1407.c) exige los mismos. Solo hace falta para cambiarlos."""
import os, random, re, subprocess, sys, tempfile
D_ = os.path.dirname(os.path.abspath(__file__)); TMP = tempfile.mkdtemp()
R = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1407)
def corre(*a): subprocess.run(a, check=True, capture_output=True)
def gnu(pre, fuente, nom, *op):
    b = os.path.join(TMP, nom); open(b + '.s', 'w').write(fuente)
    corre(pre + 'as', *op, '-o', b + '.o', b + '.s'); corre(pre + 'ld', '-Ttext=0', '-o', b + '.elf', b + '.o'); corre(pre + 'objcopy', '-O', 'binary', b + '.elf', b + '.bin')
    return open(b + '.bin', 'rb').read()
def m68():
    D=lambda:'d%d'%R.randrange(8); A=lambda:'a%d'%R.randrange(8)
    big=lambda:R.choice([0x100000,0x10F2FE,0x3C0002,0x2FFFF0,0x401234,0x20000])+0
    disp=lambda:R.choice([-32768,-300,-2,4,127,0x1234,32766,1])
    def mem(alt=False,ctl=False,pc=True):
        k=['(%s)'%A(),'%d(%s)'%(disp(),A()),'%d(%s,%s.%s)'%(R.randint(-128,127),A(),R.choice([D(),A()]),R.choice('wl')),hex(big()),'0x%x'%R.randrange(0,0x7ff0,2)]
        if not ctl: k+=['(%s)+'%A(),'-(%s)'%A()]
        if not alt and pc: k+=['tabla(pc)','tabla(pc,%s.%s)'%(D(),R.choice('wl'))]
        return R.choice(k)
    im={'b':lambda:'#%d'%R.choice([128,9,100,127,255]),'w':lambda:'#%d'%R.choice([-32768,300,-300,0x7fff,65535]),'l':lambda:'#%s'%R.choice(['0x12345678','-70000','100000','0x7fffffff'])}
    def src(z,an=True): return R.choice([D(),mem(),mem(),im[z]()]+([A()] if an and z!='b' else []))
    def ins():
        z=R.choice('bwl'); zz=R.choice('wl'); c=R.choice('hi ls cc cs ne eq vc vs pl mi ge lt gt le'.split())
        return R.choice([
         lambda:'move.%s %s,%s'%(z,src(z),R.choice([D(),mem(True)])), lambda:'move.%s %s,%s'%(z,src(z),R.choice([D(),mem(True)])), lambda:'move.%s %s,%s'%(zz,src(zz),A()),
         lambda:'%s.%s %s,%s'%(R.choice(['add','sub']),z,R.choice([D(),mem()]),D()), lambda:'%s.%s %s,%s'%(R.choice(['add','sub','and','or','eor']),z,D(),mem(True)),
         lambda:'%s.%s %s,%s'%(R.choice(['and','or','cmp']),z,R.choice([D(),mem()]),D()), lambda:'%s.%s %s,%s'%(R.choice(['add','sub','cmp']),zz,src(zz),A()),
         lambda:'%s.%s %s,%s'%(R.choice(['addi','subi','andi','ori','eori','cmpi']),z,im[z](),mem(True)), lambda:'%s.%s %s,%s'%(R.choice(['add','sub','and','or','eor','cmp']),z,im[z](),mem(True)),
         lambda:'eor.%s %s,%s'%(z,im[z](),D()),
         lambda:'%s.%s #%d,%s'%(R.choice(['addq','subq']),z,R.randint(1,8),R.choice([D(),mem(True)])), lambda:'moveq #%d,%s'%(R.randint(-128,127),D()),
         lambda:'%s.%s %s'%(R.choice(['clr','neg','negx','not','tst']),z,R.choice([D(),mem(True)])), lambda:'lea %s,%s'%(mem(ctl=True),A()), lambda:'pea %s'%mem(ctl=True),
         lambda:'%s %s'%(R.choice(['jmp','jsr']),mem(ctl=True)), lambda:'movem.%s d0-d%d/a%d-a6,%s'%(zz,R.randint(1,7),R.randint(0,5),R.choice(['-(sp)',mem(True,True)])), lambda:'movem.%s %s,d1/d3-d5/a0'%(zz,R.choice(['(sp)+',mem(ctl=True)])),
         lambda:'%s #%d,%s'%(R.choice(['btst','bset','bclr','bchg']),R.randint(0,7),R.choice([D(),mem(True)])), lambda:'%s %s,%s'%(R.choice(['btst','bset','bclr','bchg']),D(),mem(True)),
         lambda:'%s.%s #%d,%s'%(R.choice('asl asr lsl lsr rol ror roxl roxr'.split()),z,R.randint(1,8),D()), lambda:'%s.%s %s,%s'%(R.choice('asl asr lsl lsr rol ror roxl roxr'.split()),z,D(),D()),
         lambda:'%s.w %s'%(R.choice('asl asr lsl lsr rol ror roxl roxr'.split()),mem(True)), lambda:'%s.w %s,%s'%(R.choice(['mulu','muls','divu','divs']),src('w',False),D()),
         lambda:'s%s %s'%(c,R.choice([D(),mem(True)])), lambda:'exg %s,%s'%(R.choice([(D(),D()),(A(),A())])), lambda:'swap %s'%D(), lambda:'ext.%s %s'%(zz,D()), lambda:'link %s,#-%d'%(A(),R.randrange(2,200,2)), lambda:'unlk '+A(),
         lambda:'%s.%s (%s)+,(%s)+'%('cmpm',z,A(),A()), lambda:'%s -(%s),-(%s)'%(R.choice(['abcd','sbcd']),A(),A()), lambda:'%s.%s %s,%s'%(R.choice(['addx','subx']),z,D(),D()),
         lambda:'move.w %s,sr'%R.choice([D(),'#0x2700']), lambda:'move.w sr,%s'%R.choice([D(),mem(True)]), lambda:'move.l usp,'+A(), lambda:'andi.w #0xf8ff,sr', lambda:'ori.b #4,ccr', lambda:'move.w %s,ccr'%D(),
         lambda:'movep.%s %d(%s),%s'%(zz,R.randint(1,100),A(),D()), lambda:R.choice(['nop','rts','rte','rtr','reset','trapv','illegal','trap #3','stop #0x2000']), lambda:'chk.w %s,%s'%(mem(),D()), lambda:'tas '+R.choice([D(),mem(True)]),
         lambda:'b%s l%d'%(R.choice([c,'ra','sr']),max(0,min(N-1,i+R.choice([-60,-9,-3,3,9,40,600])))), lambda:'db%s %s,l%d'%(R.choice([c,'ra']),D(),max(0,i-R.randint(0,30)))])()
    N=500; L=[]
    for i in range(N): L.append(ins())
    T=[]
    for i,x in enumerate(L):
        T.append('l%d: %s'%(i,x))
        if i%25==0: T.append('  bra.w sal%d\ntabla%d: dc.w 1,2\nsal%d:'%(i,i,i))
    cur=0; o2=[]
    for x in T:
        m=re.match(r'l(\d+):',x)
        if m: cur=int(m[1])//25*25
        o2.append(re.sub(r'\btabla\(','tabla%d('%cur,x))
    src_='\n'.join(o2)+'\n'
    g=re.sub(r'dc\.w','.short',src_); g=re.sub(r'(?m)^(l\d+: )b(hi|ls|cc|cs|ne|eq|vc|vs|pl|mi|ge|lt|gt|le|ra) (l\d+)$',r'\1j\2 \3',g); g=re.sub(r'(?m)^(l\d+: )bsr (l\d+)$',r'\1jbsr \2',g)
    return src_, gnu('m68k-linux-gnu-', g, 'a', '-m68000', '--register-prefix-optional', '--bitwise-or')
def z80():
    r8=list('abcdehl')
    m=lambda:R.choice(['(hl)','(ix%+d)'%R.randint(-128,127),'(iy%+d)'%R.randint(-128,127)]); n=lambda:str(R.randrange(256)); nn=lambda:R.choice([str(R.randrange(65536)),'l%d+1'%R.randrange(300)])
    rr=lambda:R.choice(['bc','de','hl','sp','ix','iy']); c4=['nz','z','nc','c']; c8=c4+['po','pe','p','m']
    def ins(i): return R.choice([
     lambda:'ld %s,%s'%(R.choice(r8),R.choice(r8+[m(),n()])), lambda:'ld %s,%s'%(m(),R.choice(r8+[n()])), lambda:'ld a,%s'%R.choice(['(bc)','(de)','i','r','(%s)'%nn()]), lambda:'ld %s,a'%R.choice(['(bc)','(de)','i','r','(%s)'%nn()]),
     lambda:'ld %s,%s'%(rr(),nn()), lambda:'ld %s,(%s)'%(R.choice(['hl','ix','iy','bc','de','sp']),nn()), lambda:'ld (%s),%s'%(nn(),R.choice(['hl','ix','iy','bc','de','sp'])), lambda:'ld sp,%s'%R.choice(['hl','ix','iy']),
     lambda:'%s %s'%(R.choice(['push','pop']),R.choice(['af','bc','de','hl','ix','iy'])), lambda:"ex %s"%R.choice(["af,af'","de,hl","(sp),hl","(sp),ix"]), lambda:R.choice('exx ldi ldir ldd lddr cpi cpir cpd cpdr daa cpl neg ccf scf nop halt di ei rlca rla rrca rra rld rrd reti retn ini inir ind indr outi otir outd otdr'.split()),
     lambda:'%s a,%s'%(R.choice(['add','adc','sbc']),R.choice(r8+[m(),n()])), lambda:'%s %s'%(R.choice(['sub','and','xor','or','cp']),R.choice(r8+[m(),n()])), lambda:'%s %s'%(R.choice(['inc','dec']),R.choice(r8+[m(),rr()])),
     lambda:'%s hl,%s'%(R.choice(['add','adc','sbc']),R.choice(['bc','de','hl','sp'])), lambda:'add ix,%s'%R.choice(['bc','de','ix','sp']), lambda:'im %d'%R.randrange(3), lambda:'%s %s'%(R.choice('rlc rl rrc rr sla sra srl'.split()),R.choice(r8+[m()])),
     lambda:'%s %d,%s'%(R.choice(['bit','set','res']),R.randrange(8),R.choice(r8+[m()])), lambda:'jp %s'%nn(), lambda:'jp %s,%s'%(R.choice(c8),nn()), lambda:'jp (%s)'%R.choice(['hl','ix','iy']), lambda:'jr l%d'%max(0,i-R.randrange(20)), lambda:'jr %s,l%d'%(R.choice(c4),min(299,i+R.randrange(20))),
     lambda:'djnz l%d'%max(0,i-R.randrange(20)), lambda:'call %s'%nn(), lambda:'call %s,%s'%(R.choice(c8),nn()), lambda:'ret', lambda:'ret %s'%R.choice(c8), lambda:'rst %d'%(8*R.randrange(8)), lambda:'in a,(%s)'%n(), lambda:'in %s,(c)'%R.choice(r8), lambda:'out (%s),a'%n(), lambda:'out (c),%s'%R.choice(r8)])()
    s=''.join('l%d: %s\n'%(i,ins(i)) for i in range(300))
    return s, gnu('z80-unknown-coff-', s, 'z')
def cad(n, t): return 'static const char %s[] =\n%s;\n' % (n, '\n'.join('"%s\\n"' % l for l in t.rstrip('\n').split('\n')))
def byt(n, b): return 'static const uint8_t %s[%d] = {\n%s };\n' % (n, len(b), '\n'.join('    ' + ', '.join('0x%02x' % x for x in b[i:i + 24]) + ',' for i in range(0, len(b), 24)))
a, ab = m68(); z, zb = z80()
open(os.path.join(D_, '..', 'ng_ens_1407.h'), 'w').write('/* GENERADO por tests/asm/ng_1407_hace.py: no editar */\n' + cad('FTE_68K', a) + byt('BIN_68K', ab) + cad('FTE_Z80', 'seccion m\n' + z) + byt('BIN_Z80', zb))
print(len(ab), 'y', len(zb), 'bytes')
