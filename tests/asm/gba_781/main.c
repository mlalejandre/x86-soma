/* SOMA_781_DECO_GBA: el programa del cartucho de prueba del Deconstructor de la GBA (tests/gba_rom_781.py lleva sus bytes).
 * arm-none-eabi-gcc -mcpu=arm7tdmi -mthumb -mthumb-interwork -O2 -ffreestanding -nostdlib -c main.c; con crt0.s y gba.ld:
 * arm-none-eabi-gcc -mcpu=arm7tdmi -nostdlib -T gba.ld crt0.o main.o -o prueba.elf -lgcc; objcopy -O binary; y el byte $BD. */
typedef unsigned short u16; typedef unsigned int u32; typedef unsigned char u8;
#define REG(a) (*(volatile u16*)(a))
#define VRAM ((volatile u16*)0x06000000)
#define PAL ((volatile u16*)0x05000000)
#define OAM ((volatile u16*)0x07000000)
static const u16 paleta[16] = { 0x0000, 0x7FFF, 0x001F, 0x03E0, 0x7C00, 0x03FF, 0x7C1F, 0x7FE0, 0x294A, 0x56B5, 0x0010, 0x0200, 0x4000, 0x0210, 0x4010, 0x4200 };
static const u32 tiles[4][8] = {
 { 0x00111100, 0x01222210, 0x12233221, 0x12344321, 0x12344321, 0x12233221, 0x01222210, 0x00111100 },
 { 0x55555555, 0x56666665, 0x56777765, 0x56788765, 0x56788765, 0x56777765, 0x56666665, 0x55555555 },
 { 0x99999999, 0x9AAAAAA9, 0x9ABBBBA9, 0x9ABCCBA9, 0x9ABCCBA9, 0x9ABBBBA9, 0x9AAAAAA9, 0x99999999 },
 { 0x0DDDDDD0, 0xDEEEEEED, 0xDEFFFFED, 0xDEF11FED, 0xDEF11FED, 0xDEFFFFED, 0xDEEEEEED, 0x0DDDDDD0 } };
volatile u32 cont[8];
static void estado0(void) { cont[0]++; }
static void estado1(void) { cont[1] += 2; }
static void estado2(void) { cont[2] ^= 5; }
static void estado3(void) { cont[3] = cont[0] * 3; }
static void estado4(void) { cont[4] = 0x4444; }
static void (* const estados[5])(void) = { estado0, estado1, estado2, estado3, estado4 };
static int calcula(int k) {
  switch (k) { case 0: return 11; case 1: return cont[1] + 7; case 2: return cont[2] * 3; case 3: return 99; case 4: return cont[0] - 1; case 5: return 0x55; case 6: return 1234; default: return -1; }
}
/* en ARM: el switch de gcc es ldrls pc, [pc, r0, lsl #2] con la tabla detras */
__attribute__((target("arm"), noinline)) int brazo(int k) {
  switch (k) { case 0: return cont[0] + 3; case 1: return cont[1] ^ 9; case 2: return 77; case 3: return cont[2] - 4; case 4: return 0x3344; default: return 0; }
}
/* 16 tiles que nunca se cargan (otros colores que los de arriba) y un texto */
__attribute__((used)) static const u32 escondidos[16][8] = {
 { 0x00000000, 0x44400000, 0x77740000, 0x77774000, 0x77777400, 0x72777740, 0x72277740, 0x77777740 },
 { 0x00000000, 0x00000444, 0x00004777, 0x00047777, 0x00477777, 0x04777777, 0x04777777, 0x04777777 },
 { 0x77777740, 0x77777740, 0x77777740, 0x77777400, 0x77774000, 0x77740000, 0x44400000, 0x00000000 },
 { 0x04777777, 0x04777777, 0x04777777, 0x00477777, 0x00047777, 0x00004777, 0x00000444, 0x00000000 },
 { 0x00000000, 0x00000000, 0x55500000, 0x99550000, 0x99995000, 0x92995500, 0x92299500, 0x99999500 },
 { 0x00000000, 0x00000000, 0x00000555, 0x00005599, 0x00059999, 0x00559999, 0x00599999, 0x00599999 },
 { 0x99999500, 0x99999500, 0x99995500, 0x99995000, 0x99550000, 0x55500000, 0x00000000, 0x00000000 },
 { 0x00599999, 0x00599999, 0x00559999, 0x00059999, 0x00005599, 0x00000555, 0x00000000, 0x00000000 },
 { 0x60000000, 0xBB660000, 0xBBBB6000, 0xBBBBB600, 0xBBBBBB60, 0xB2BBBB60, 0xB22BBBB0, 0xBBBBBBB6 },
 { 0x00000006, 0x000066BB, 0x0006BBBB, 0x006BBBBB, 0x06BBBBBB, 0x06BBBBBB, 0x0BBBBBBB, 0x6BBBBBBB },
 { 0xBBBBBBB6, 0xBBBBBBB0, 0xBBBBBB60, 0xBBBBBB60, 0xBBBBB600, 0xBBBB6000, 0xBB660000, 0x60000000 },
 { 0x6BBBBBBB, 0x0BBBBBBB, 0x06BBBBBB, 0x06BBBBBB, 0x006BBBBB, 0x0006BBBB, 0x000066BB, 0x00000006 },
 { 0xCCCCCCCC, 0xCCCCCCCC, 0x444C444C, 0xDDD4DDD4, 0xDDDDDDDD, 0xDDDDDDDD, 0xDD00DD00, 0xDDDDDDDD },
 { 0xCCCCCCCC, 0xCCCCCCCC, 0xC444C444, 0x4DDD4DDD, 0xDDDDDDDD, 0xDDDDDDDD, 0x0DD00DD0, 0xDDDDDDDD },
 { 0xCCCCCCCC, 0xCCCCCCCC, 0x4C444C44, 0xD4DDD4DD, 0xDDDDDDDD, 0xDDDDDDDD, 0x00DD00DD, 0xDDDDDDDD },
 { 0xCCCCCCCC, 0xCCCCCCCC, 0x44C444C4, 0xDD4DDD4D, 0xDDDDDDDD, 0xDDDDDDDD, 0xD00DD00D, 0xDDDDDDDD } };
__attribute__((used)) static const char texto[] = "UN TEXTO QUE NO ES UN DIBUJO: 0123456789 ABCDEFGHIJKLMNOPQRSTUVWXYZ, Y MAS LETRAS.";
int main(void) {
  REG(0x04000000) = 0x1100;       /* modo 0, BG0 y sprites */
  REG(0x04000008) = (0 << 2) | (8 << 8);   /* tiles en 0, mapa en 0x4000 */
  for (int i = 0; i < 16; i++) { PAL[i] = paleta[i]; PAL[256 + i] = paleta[15 - i]; }
  const u16 *t = (const u16 *)tiles; for (int i = 0; i < 64; i++) VRAM[16 + i] = t[i];
  for (int i = 0; i < 64; i++) VRAM[0x8000 + 16 + i] = t[i];     /* tiles de los sprites */
  for (int i = 0; i < 1024; i++) VRAM[0x2000 + i] = 1 + (i & 3);
  OAM[0] = 60; OAM[1] = 100 | (1 << 14); OAM[2] = 1;              /* 16x16 */
  for (int i = 1; i < 128; i++) OAM[i * 4] = 0x200;
  u32 f = 0;
  for (;;) {
    while (REG(0x04000006) < 160) { }
    while (REG(0x04000006) >= 160) { }
    u16 k = ~REG(0x04000130) & 0x3FF;
    estados[(k >> 4) % 5]();
    cont[5] += calcula(f & 7);
    cont[7] += brazo(f & 3);
    if (k & 0x200) cont[6] = calcula(k & 7);        /* L: solo explorando */
    f++;
    OAM[1] = ((100 + (f & 63)) & 0x1FF) | (1 << 14);
  }
}
