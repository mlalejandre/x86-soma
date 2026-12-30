/* SOMA_1416_NEOGEO_HISTORIA: los textos que el motor de Neo Geo trae hechos, los idiomas y como se pasan a las letras de la consola. Lo usan el que monta
 * (neo_dat.c) y el estudio (neo_est.c): todo va aqui dentro */
#ifndef SOMA_NEO_TEXTOS_H
#define SOMA_NEO_TEXTOS_H
#include <stdint.h>
#define MAX_IDI 6
static const char *const IDI[MAX_IDI + 1] = { "es", "en", "fr", "it", "pt", "de", 0 };
static const char *const IDI_N[MAX_IDI] = { "Espa\303\261ol", "English", "Fran\303\247ais", "Italiano", "Portugu\303\252s", "Deutsch" };
static const char *const TEX_DEF[][MAX_IDI + 1] = {
    { "jugar", "Jugar", "Play", "Jouer", "Gioca", "Jogar", "Spielen" }, { "continuar", "Seguir donde estaba", "Continue", "Continuer", "Continua", "Continuar", "Weiterspielen" },
    { "opciones", "Opciones", "Options", "Options", "Opzioni", "Op\303\247\303\265es", "Optionen" }, { "records", "R\303\251cords", "High scores", "Records", "Record", "Recordes", "Bestenliste" },
    { "creditos", "Cr\303\251ditos", "Credits", "Cr\303\251dits", "Crediti", "Cr\303\251ditos", "Mitwirkende" }, { "record", "R\303\251cord", "High score", "Record", "Record", "Recorde", "Rekord" },
    { "pulsa_start", "Pulsa Start", "Press Start", "Appuie sur Start", "Premi Start", "Carregue em Start", "Start dr\303\274cken" }, { "dificultad", "Dificultad", "Difficulty", "Difficult\303\251", "Difficolt\303\240", "Dificuldade", "Schwierigkeit" },
    { "facil", "F\303\241cil", "Easy", "Facile", "Facile", "F\303\241cil", "Leicht" }, { "normal", "Normal", "Normal", "Normal", "Normale", "Normal", "Normal" }, { "dificil", "Dif\303\255cil", "Hard", "Difficile", "Difficile", "Dif\303\255cil", "Schwer" },
    { "idioma", "Idioma", "Language", "Langue", "Lingua", "Idioma", "Sprache" }, { "musica", "O\303\255r m\303\272sica", "Listen to music", "Musique", "Musica", "Ouvir m\303\272sica", "Musik h\303\266ren" }, { "volver", "Volver", "Back", "Retour", "Indietro", "Voltar", "Zur\303\274ck" },
    { "continua", "\302\277Seguimos?", "Continue?", "On continue ?", "Continuiamo?", "Continuar?", "Weiter?" }, { "tu_nombre", "Escribe tu nombre", "Enter your name", "\303\211cris ton nom", "Scrivi il tuo nome", "Escreva o seu nome", "Gib deinen Namen ein" },
    { "pausa", "Pausa", "Pause", "Pause", "Pausa", "Pausa", "Pause" }, { "seguir", "Seguir", "Resume", "Reprendre", "Riprendi", "Continuar", "Weiter" }, { "salir", "Salir de la partida", "Quit game", "Quitter la partie", "Esci dalla partita", "Sair do jogo", "Spiel beenden" },
    { "nivel_superado", "\302\241Nivel superado!", "Level clear!", "Niveau termin\303\251 !", "Livello superato!", "N\303\255vel conclu\303\255do!", "Level geschafft!" }, { "final", "Has llegado al final", "You made it to the end", "Tu es arriv\303\251 au bout", "Sei arrivato alla fine", "Chegou ao fim", "Du hast es geschafft" },
    { "puntos", "Puntos", "Score", "Score", "Punti", "Pontos", "Punkte" }, { "fin", "Fin de la partida", "Game over", "Partie termin\303\251e", "Partita finita", "Fim de jogo", "Spiel vorbei" }, { "sin_jugador", "Este nivel no tiene jugador", "This level has no player", "Ce niveau n'a pas de joueur", "Questo livello non ha un giocatore", "Este n\303\255vel n\303\243o tem jogador", "Dieses Level hat keinen Spieler" } };
#define N_DEF ((int)(sizeof TEX_DEF / sizeof TEX_DEF[0]))
/* las letras de la capa fija son las de los primeros PC (la pagina 437) */
static int en437(uint32_t c)
{
    static const uint16_t U[128] = { 0xC7, 0xFC, 0xE9, 0xE2, 0xE4, 0xE0, 0xE5, 0xE7, 0xEA, 0xEB, 0xE8, 0xEF, 0xEE, 0xEC, 0xC4, 0xC5, 0xC9, 0xE6, 0xC6, 0xF4, 0xF6, 0xF2, 0xFB, 0xF9, 0xFF, 0xD6, 0xDC, 0xA2, 0xA3, 0xA5, 0x20A7, 0x192, 0xE1, 0xED, 0xF3, 0xFA, 0xF1, 0xD1, 0xAA, 0xBA, 0xBF, 0x2310, 0xAC, 0xBD, 0xBC, 0xA1, 0xAB, 0xBB,
        [0x5C] = 0x2584, [0x5B] = 0x2588, [0x60] = 0x3B1, [0x61] = 0xDF, [0x63] = 0x3C0, [0x71] = 0xB1, [0x76] = 0xF7, [0x78] = 0xB0, [0x7A] = 0xB7, [0x7D] = 0xB2 };
    if (c < 0x80) return (int)c;
    for (int i = 0; i < 128; i++) if (U[i] == c) return 128 + i;
    static const struct { uint16_t u; char a; } S[] = { { 0xC0, 'A' }, { 0xC1, 'A' }, { 0xC2, 'A' }, { 0xC3, 'A' }, { 0xE3, 'a' }, { 0xC8, 'E' }, { 0xCA, 'E' }, { 0xCB, 'E' }, { 0xCC, 'I' }, { 0xCD, 'I' }, { 0xCE, 'I' }, { 0xCF, 'I' }, { 0xD2, 'O' }, { 0xD3, 'O' }, { 0xD4, 'O' }, { 0xD5, 'O' }, { 0xF5, 'o' }, { 0xD9, 'U' }, { 0xDA, 'U' }, { 0xDB, 'U' }, { 0x2018, '\'' }, { 0x2019, '\'' }, { 0x201C, '"' }, { 0x201D, '"' }, { 0x2013, '-' }, { 0x2014, '-' }, { 0x2026, '.' } };
    for (unsigned i = 0; i < sizeof S / sizeof S[0]; i++) if (S[i].u == c) return S[i].a;
    return '?';
}
static uint32_t utf8(const char **ps) { const uint8_t *p = (const uint8_t *)*ps; uint32_t c = *p++; int k = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0; if (k) c &= 0x3Fu >> k; while (k-- && (*p & 0xC0) == 0x80) c = c << 6 | (*p++ & 0x3F); *ps = (const char *)p; return c; }
/* un texto en UTF-8 a las letras de la consola, en renglones de ancho letras como mucho (0: sin partir), separados por 10. | es otro renglon. Devuelve cuantas */
static int parte437(const char *s, int ancho, uint8_t *b, int cap)
{
    int n = 0; while (*s && n < cap - 4) { uint32_t c = utf8(&s); if (c == 0x2026) { b[n++] = '.'; b[n++] = '.'; b[n++] = '.'; } else { int q = en437(c); b[n++] = q == '|' ? 10 : q < 32 ? 32 : (uint8_t)q; } }
    if (ancho) { int ini = 0, ult = -1; for (int i = 0; i < n; i++) { if (b[i] == 10) { ini = i + 1; ult = -1; continue; } if (b[i] == ' ') ult = i; if (i - ini >= ancho && ult >= 0) { b[ult] = 10; ini = ult + 1; ult = -1; } } }
    return n;
}
#define ANCHO_ESCENA(quien) ((quien) ? 28 : 33)                             /* las letras por renglon, si sale quien habla y si no */
#endif
