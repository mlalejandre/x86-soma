# Parche 700 — Juegoteca (5): la enciclopedia de Nintendo y SNK

<!-- SOMA_700_ENCICLOPEDIA_NINTENDO_SNK -->

Con este parche la enciclopedia de la Juegoteca cubre las siete consolas, con 157 juegos en total. Este añade los de NES, Super
Nintendo y Neo Geo. Igual que en el 699, cada ficha lleva año, estudio, editora, género, jugadores, otros nombres, una
sinopsis y una curiosidad, todo escrito para SOMA.

| Consola | Juegos | Algunos |
|---|---|---|
| NES | 23 | Super Mario Bros. 3, los dos primeros Zelda, Metroid, Mega Man 1 y 2, Castlevania, Contra, Gradius (de donde sale el código de Konami), Punch-Out!!, Tetris, Kirby's Adventure, DuckTales, Final Fantasy, Dragon Quest, Ninja Gaiden... |
| Super Nintendo | 25 | A Link to the Past, Super Metroid, Donkey Kong Country 1 y 2, Super Mario Kart, Chrono Trigger, Final Fantasy VI, Street Fighter II, Star Fox, Secret of Mana, EarthBound, Yoshi's Island, Mega Man X, Super Mario RPG, ActRaiser, Terranigma... |
| Neo Geo | 23 | Metal Slug 1, 2 y X, The King of Fighters '94 y '98, Fatal Fury, Art of Fighting, Samurai Shodown 1 y 2, Garou, The Last Blade, Blazing Star, Pulstar, Shock Troopers, Twinkle Star Sprites, Neo Turf Masters, Windjammers... |

- **Neo Geo:** los otros nombres incluyen el corto de MAME (`mslug2`, `kof98`, `samsho2`...), así que un `.zip` se reconoce por su
  nombre. Varios de estos juegos (Garou, KOF a partir del 99...) llevan el cifrado CMC, que la emulación todavía no admite
  (parche 694), pero su ficha está igual: es una enciclopedia.
- **Carátulas de Neo Geo:** libretro las guarda con el título largo de MAME (*Metal Slug - Super Vehicle-001*), que solo se ha
  puesto donde se sabe seguro. Para el resto vale una carpeta `caratulas` propia.
- Los títulos llevan el nombre con el que se conocieron en Occidente. Los de Japón y Europa van en los otros nombres, así que
  la ROM se reconoce con cualquiera de ellos (*Rockman 2*, *Starwing*, *Seiken Densetsu 2*, *Mother 2*...).

## Pruebas

`test_juegoteca_696` (192): todas las fichas completas, sin repetir y con el `.h` al día. `test_mdapp_372` (94).
