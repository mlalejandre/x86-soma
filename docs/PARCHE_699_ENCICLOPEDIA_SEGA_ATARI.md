# Parche 699 — Juegoteca (4): la enciclopedia de Sega y Atari

<!-- SOMA_699_ENCICLOPEDIA_SEGA_ATARI -->

Llena la enciclopedia de la Juegoteca para cuatro consolas. Cada ficha trae año, estudio, editora, género, jugadores, otros
nombres (los de Japón y Europa, y los de No-Intro cuando cambian), una sinopsis y una curiosidad. Todo está escrito para SOMA y
no se ha copiado de ningún sitio.

| Consola | Juegos | Algunos |
|---|---|---|
| Mega Drive | 31 | la saga Sonic y Streets of Rage, Golden Axe, Phantasy Star IV, Shinobi, Castlevania: Bloodlines, Contra: Hard Corps, Ecco, Earthworm Jim, Comix Zone, Thunder Force IV, Shining Force, Landstalker, Ristar... |
| Master System | 19 | Alex Kidd, los dos Sonic de 8 bits, Wonder Boy III, Phantasy Star, Fantasy Zone, Psycho Fox, R-Type, Golvellius, Kenseiden, Zillion... |
| Game Gear | 13 | Sonic, Sonic Chaos, Triple Trouble, Columns, The G.G. Shinobi, Tails Adventure, Shining Force: The Sword of Hajya, GG Aleste... |
| Atari 2600 | 23 | Adventure, Space Invaders, Pac-Man, E.T., Yars' Revenge, Combat, River Raid, Enduro, H.E.R.O., Pitfall II (con su chip DPC), Montezuma's Revenge, Solaris... |

- **Carátulas:** el campo `caratula` lleva el nombre exacto de libretro-thumbnails cuando no es el título más `(USA)`, `(World)`
  u otra región, que ya se prueban solas: *E.T. - The Extra-Terrestrial (USA)*, *Breakout - Breakaway IV (USA)*...
- **Varias consolas:** los juegos que salieron en más de una (Sonic, Castle of Illusion, Wonder Boy III, Gunstar Heroes) tienen
  una ficha en cada una, porque eran juegos distintos. Tu ROM se reconoce con la ficha de su consola.

## Pruebas

`test_juegoteca_696` (124): todas las fichas completas y sin repetir dentro de cada consola, y el `.h` al día. En
`test_mdapp_372` (94), el buscador encuentra los dos Gunstar Heroes (el de Mega Drive y el de Game Gear).
