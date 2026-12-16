/* SOMA_853_DUPLICADOS: entre varias ROM del mismo juego, cual se queda (jt_rom_puntos). */
#include <stdio.h>
#include "juegoteca.h"
static int fallos, n;
static void mejor(const char *a, const char *b)
{
    n++; int pa = jt_rom_puntos(a), pb = jt_rom_puntos(b);
    if (pa <= pb) { fallos++; printf("FALLO: %s (%d) deberia ganar a %s (%d)\n", a, pa, b, pb); }
}
int main(void)
{
    mejor("Sonic the Hedgehog (Europe).md", "Sonic the Hedgehog (USA).md");
    mejor("Sonic the Hedgehog (USA, Europe).md", "Sonic the Hedgehog (Japan).md");
    mejor("Sonic the Hedgehog (W) [!].bin", "Sonic the Hedgehog (W).bin");
    mejor("Sonic the Hedgehog (UE) [!].gen", "Sonic the Hedgehog (UE) [b1].gen");
    mejor("Streets of Rage 2 (Spain).md", "Streets of Rage 2 (Europe).md");
    mejor("Streets of Rage 2 (USA).md", "Streets of Rage 2 (USA) [h1C].md");
    mejor("Super Mario World (USA).sfc", "Super Mario World (USA) (Beta).sfc");
    mejor("Zelda (USA) (Rev 1).nes", "Zelda (USA).nes");
    mejor("Tetris (World).gb", "Tetris (Japan).gb");
    mejor("Contra (USA).nes", "Contra (USA) [t1].nes");
    mejor("Pac-Man (Japan).nes", "Pac-Man (Japan) [b2].nes");
    mejor("Mega Man 2 (USA).nes", "Mega Man 2 (USA) (Proto).nes");
    if (jt_rom_puntos("juego.md") != 0 || jt_rom_puntos(0) != 0) { fallos++; printf("FALLO: sin etiquetas, 0\n"); }
    printf("test_duplicados_853: %d comparaciones, %d fallos\n", n, fallos);
    return fallos ? 1 : 0;
}
