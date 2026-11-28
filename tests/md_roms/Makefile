# SOMA_372_MEGADRIVE: ROM de prueba. Hace falta m68k-linux-gnu-gcc y sdcc (sdasz80). La libgcc de m68k-linux usa BSR.L (68020):
# lib68k.c trae division y multiplicacion para el 68000.
CC=m68k-linux-gnu-gcc
CFLAGS=-mcpu=68000 -O2 -ffreestanding -fno-builtin -nostdlib -fno-pic -fomit-frame-pointer -Wall
SAL?=.
all: $(SAL)/var_4095.bin $(SAL)/son1.bin $(SAL)/pad.bin
$(SAL)/var_%.bin: vdp2.c crt0.s rom.ld md.h lib68k.c
	$(CC) $(CFLAGS) -DF=$* -T rom.ld crt0.s vdp2.c lib68k.c -o $(SAL)/var_$*.elf
	m68k-linux-gnu-objcopy -O binary $(SAL)/var_$*.elf $@
	python3 -c "d=bytearray(open('$@','rb').read());d=d.ljust(0x20000,b'\0');open('$@','wb').write(d)"
$(SAL)/z80dac.h: z80dac.s
	sdasz80 -o $(SAL)/z80dac.rel z80dac.s && sdldz80 -i $(SAL)/z80dac.ihx $(SAL)/z80dac.rel >/dev/null && makebin -p $(SAL)/z80dac.ihx $(SAL)/z80dac.bin
	python3 -c "d=open('$(SAL)/z80dac.bin','rb').read(); d=d[:max(i for i in range(len(d)) if d[i])+1]; open('$@','w').write('static const uint8_t z80prog[%d] = {%s};\n'%(len(d),','.join(str(x) for x in d)))"
$(SAL)/son1.bin: son1.c $(SAL)/z80dac.h crt0.s rom.ld md.h lib68k.c
	$(CC) $(CFLAGS) -I$(SAL) -T rom.ld crt0.s son1.c lib68k.c -o $(SAL)/son1.elf
	m68k-linux-gnu-objcopy -O binary $(SAL)/son1.elf $@
	python3 -c "d=bytearray(open('$@','rb').read());d=d.ljust(0x20000,b'\0');open('$@','wb').write(d)"
$(SAL)/pad.bin: pad.c crt0.s rom.ld md.h lib68k.c
	$(CC) $(CFLAGS) -T rom.ld crt0.s pad.c lib68k.c -o $(SAL)/pad.elf
	m68k-linux-gnu-objcopy -O binary $(SAL)/pad.elf $@
	python3 -c "d=bytearray(open('$@','rb').read());d=d.ljust(0x20000,b'\0');open('$@','wb').write(d)"
