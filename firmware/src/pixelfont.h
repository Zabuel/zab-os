// Des majuscules en gros pixels (5 x 7), pour les jeux.
#pragma once

#include <Arduino.h>

namespace Pixels {

// Sept lignes par lettre, cinq points : le bit de poids fort est a gauche
const uint8_t LETTERS[36][7] = {
    {14, 17, 17, 31, 17, 17, 17}, {30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14}, {30, 17, 17, 17, 17, 17, 30},
    {31, 16, 16, 30, 16, 16, 31}, {31, 16, 16, 30, 16, 16, 16}, {14, 17, 16, 23, 17, 17, 14}, {17, 17, 17, 31, 17, 17, 17},
    {14, 4, 4, 4, 4, 4, 14},      {7, 2, 2, 2, 2, 18, 12},      {17, 18, 20, 24, 20, 18, 17}, {16, 16, 16, 16, 16, 16, 31},
    {17, 27, 21, 21, 17, 17, 17}, {17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14}, {30, 17, 17, 30, 16, 16, 16},
    {14, 17, 17, 17, 21, 18, 13}, {30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30},   {31, 4, 4, 4, 4, 4, 4},
    {17, 17, 17, 17, 17, 17, 14}, {17, 17, 17, 17, 17, 10, 4},  {17, 17, 17, 21, 21, 27, 17}, {17, 17, 10, 4, 10, 17, 17},
    {17, 17, 10, 4, 4, 4, 4},     {31, 1, 2, 4, 8, 16, 31},
    {14, 19, 21, 21, 21, 25, 14}, {4, 12, 4, 4, 4, 4, 14},      {14, 17, 1, 6, 8, 16, 31},    {30, 1, 1, 14, 1, 1, 30},
    {2, 6, 10, 18, 31, 2, 2},     {31, 16, 30, 1, 1, 17, 14},   {14, 16, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8},
    {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 1, 14},
};

// Largeur dessinee : le "!" final n'occupe que le milieu de sa case, le vide a sa droite ne compte pas
inline int width(const char* text, int size) {
    const int length = strlen(text);
    return length * 6 * size - size - (length && text[length - 1] == '!' ? 2 * size : 0);
}

// Lettres et chiffres ; "!" aussi, le reste laisse un blanc
template <class G>
void letter(G& g, char c, int x, int y, int size, int ink) {
    if (c == '!') {
        g.fillRect(x + 2 * size, y, size, 5 * size, ink);
        g.fillRect(x + 2 * size, y + 6 * size, size, size, ink);
        return;
    }
    const int index = isalpha((unsigned char)c) ? toupper((unsigned char)c) - 'A' : isdigit((unsigned char)c) ? 26 + c - '0' : -1;
    if (index < 0) return;
    for (int row = 0; row < 7; row++) {
        for (int col = 0; col < 5; col++) {
            if (LETTERS[index][row] & 16 >> col) g.fillRect(x + col * size, y + row * size, size, size, ink);
        }
    }
}

template <class G>
void text(G& g, const char* s, int x, int y, int size, int ink) {
    for (; *s; s++, x += 6 * size) letter(g, *s, x, y, size, ink);
}

template <class G>
void centred(G& g, const char* s, int y, int size, int ink) {
    text(g, s, 120 - width(s, size) / 2, y, size, ink);
}

}  // namespace Pixels
