#include "icons.h"

#include "bomb.h"
#include "marble.h"
#include "rope.h"

void assistantIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 24, y - 20, 48, 42, 8, ink);  // la tete
    g.fillRect(x - 15, y - 10, 11, 11, paper);        // deux yeux carres
    g.fillRect(x + 4, y - 10, 11, 11, paper);
    g.fillRect(x - 8, y + 10, 16, 4, paper);
}

void radioIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.drawWideLine(x - 14, y - 9, x + 14, y - 22, 1.2f, ink);  // antenne
    g.fillRoundRect(x - 23, y - 9, 46, 31, 5, ink);
    g.fillCircle(x - 9, y + 6, 10, paper);  // haut-parleur
    g.fillCircle(x - 9, y + 6, 4, ink);
    for (int i = 0; i < 3; i++) g.fillRect(x + 6, y - 2 + i * 7, 12, 3, paper);
}

void musicIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillEllipse(x - 12, y + 15, 9, 7, ink);
    g.fillEllipse(x + 14, y + 10, 9, 7, ink);
    g.fillRect(x - 7, y - 16, 4, 31, ink);
    g.fillRect(x + 19, y - 21, 4, 31, ink);
    // barre qui relie les deux notes
    g.fillTriangle(x - 7, y - 16, x + 22, y - 21, x + 22, y - 12, ink);
    g.fillTriangle(x - 7, y - 16, x - 7, y - 7, x + 22, y - 12, ink);
}

// Cadran a aiguille
void tunerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillArc(x, y + 13, 24, 20, 200, 340, ink);
    g.drawWideLine(x, y + 13, x + 8, y - 13, 1.8f, ink);
    g.fillCircle(x, y + 13, 5, ink);
    g.fillRect(x - 1, y - 20, 3, 7, ink);  // repere "juste"
}

void metronomeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x - 20, y + 22, x - 8, y - 22, x + 8, y - 22, ink);
    g.fillTriangle(x - 20, y + 22, x + 8, y - 22, x + 20, y + 22, ink);
    g.drawWideLine(x, y + 12, x + 14, y - 18, 2.0f, paper);  // balancier
    g.drawWideLine(x, y + 12, x + 14, y - 18, 0.8f, ink);
    g.fillCircle(x + 9, y - 7, 4, paper);
    g.fillRect(x - 13, y + 12, 26, 3, paper);
}

void memoIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 9, y - 23, 18, 30, 9, ink);  // micro
    g.fillArc(x, y - 2, 18, 15, 0, 180, ink);
    g.fillRect(x - 2, y + 15, 4, 6, ink);
    g.fillRect(x - 11, y + 20, 22, 4, ink);
}

void stopwatchIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 6, y - 23, 12, 4, ink);  // poussoir
    g.fillRect(x - 2, y - 20, 4, 6, ink);
    g.fillCircle(x, y + 4, 19, ink);
    g.fillCircle(x, y + 4, 14, paper);
    g.drawWideLine(x, y + 4, x + 8, y - 5, 1.8f, ink);
    g.fillCircle(x, y + 4, 3, ink);
}

// Sablier
void countdownIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 17, y - 23, 34, 5, ink);
    g.fillRect(x - 17, y + 19, 34, 5, ink);
    g.fillTriangle(x - 14, y - 18, x + 14, y - 18, x, y, ink);
    g.fillTriangle(x - 14, y + 19, x + 14, y + 19, x, y, ink);
    g.fillTriangle(x - 7, y - 14, x + 7, y - 14, x, y - 5, paper);
}

// Tomate
void pomodoroIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillEllipse(x, y + 5, 22, 19, ink);
    g.fillTriangle(x - 13, y - 15, x + 13, y - 15, x, y - 5, paper);  // queue
    g.fillTriangle(x - 12, y - 17, x, y - 13, x - 2, y - 8, ink);
    g.fillTriangle(x + 12, y - 17, x, y - 13, x + 2, y - 8, ink);
    g.fillRect(x - 2, y - 23, 4, 11, ink);
}

void globeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 22, ink);
    g.drawEllipse(x, y, 10, 22, paper);  // meridiens
    g.drawFastVLine(x, y - 22, 44, paper);
    g.fillRect(x - 21, y - 1, 43, 2, paper);  // paralleles
    g.fillRect(x - 18, y - 12, 37, 2, paper);
    g.fillRect(x - 18, y + 11, 37, 2, paper);
}

// Soleil derriere un nuage
void weatherIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x + 9, y - 9, 10, ink);
    for (int i = -1; i <= 1; i++) g.drawWideLine(x + 9 + i * 10, y - 22 + abs(i) * 5,
                                                  x + 9 + i * 13, y - 26 + abs(i) * 8, 1.2f, ink);
    g.fillCircle(x - 4, y + 4, 15, paper);  // contour du nuage
    g.fillCircle(x - 12, y + 10, 10, ink);
    g.fillCircle(x - 3, y + 4, 12, ink);
    g.fillCircle(x + 11, y + 11, 9, ink);
    g.fillRect(x - 12, y + 10, 24, 11, ink);
}

// Un journal : le titre, la photo et ses colonnes
void newsIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 23, y - 20, 40, 42, 4, ink);
    g.fillRoundRect(x + 15, y - 10, 9, 32, 3, ink);  // le pli de droite
    g.fillRect(x + 15, y - 8, 2, 27, paper);
    g.fillRect(x - 17, y - 14, 28, 7, paper);
    g.fillRect(x - 17, y - 2, 12, 11, paper);
    for (int i = 0; i < 3; i++) g.fillRect(x - 2, y - 2 + i * 4, 13, 2, paper);
    for (int i = 0; i < 2; i++) g.fillRect(x - 17, y + 13 + i * 4, 28, 2, paper);
}

void levelIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 24, y - 12, 48, 24, 6, ink);
    g.fillRoundRect(x - 14, y - 6, 28, 12, 6, paper);
    g.fillCircle(x, y, 4, ink);  // la bulle, entre ses reperes
    g.fillRect(x - 7, y - 6, 2, 12, ink);
    g.fillRect(x + 6, y - 6, 2, 12, ink);
}

// Liste a cocher : une feuille, deux lignes cochees et une a faire
void taskListIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 20, y - 22, 40, 45, 5, ink);
    for (int i = 0; i < 3; i++) {
        const int top = y - 15 + i * 12;
        g.fillRect(x - 14, top, 8, 8, paper);
        if (i < 2) g.fillRect(x - 12, top + 2, 4, 4, ink);
        g.fillRect(x - 2, top + 3, 16, 3, paper);
    }
}

// Organiseur : un carnet a anneaux
void organizerFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 17, y - 22, 38, 45, 5, ink);
    g.fillRect(x - 11, y - 22, 3, 45, paper);
    for (int i = 0; i < 4; i++) g.fillRoundRect(x - 23, y - 16 + i * 10, 10, 4, 2, ink);
    g.fillRect(x - 2, y - 13, 17, 9, paper);
}

// Reflexion : une ampoule
void brainFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y - 7, 16, ink);
    g.fillRect(x - 8, y + 3, 16, 12, ink);
    g.fillRect(x - 8, y + 10, 16, 2, paper);
    g.fillRoundRect(x - 6, y + 17, 12, 6, 3, ink);
    g.drawWideLine(x - 5, y - 8, x, y, 1.5f, paper);
    g.drawWideLine(x, y, x + 5, y - 8, 1.5f, paper);
}

// Adresse : une cible
void actionFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 23, ink);
    g.fillCircle(x, y, 17, paper);
    g.fillCircle(x, y, 11, ink);
    g.fillCircle(x, y, 5, paper);
}

// Entre amis : deux personnes
void partyFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x + 11, y - 11, 8, ink);
    g.fillRoundRect(x, y + 1, 23, 20, 9, ink);
    g.fillCircle(x - 9, y - 8, 12, paper);
    g.fillRoundRect(x - 25, y + 3, 32, 22, 12, paper);
    g.fillCircle(x - 9, y - 8, 10, ink);
    g.fillRoundRect(x - 23, y + 5, 28, 18, 9, ink);
}

// Coffre : un cadenas
void vaultIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillArc(x, y - 7, 15, 9, 180, 360, ink);
    g.fillRect(x - 15, y - 7, 6, 8, ink);
    g.fillRect(x + 10, y - 7, 6, 8, ink);
    g.fillRoundRect(x - 21, y - 1, 43, 25, 5, ink);
    g.fillCircle(x, y + 8, 4, paper);
    g.fillRect(x - 1, y + 9, 3, 9, paper);
}

// Lampe torche et son faisceau
void torchIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 24, y - 6, 22, 12, 3, ink);
    g.fillRect(x - 16, y - 3, 6, 3, paper);  // le bouton
    g.fillTriangle(x - 4, y - 7, x + 6, y - 13, x + 6, y + 12, ink);
    g.fillTriangle(x - 4, y - 7, x - 4, y + 6, x + 6, y + 12, ink);
    for (int i = -1; i <= 1; i++) g.drawWideLine(x + 12, y + i * 7, x + 23, y + i * 14, 1.6f, ink);
}

// Barres de niveau
void meterIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const int HEIGHTS[] = {12, 26, 44, 32, 18};
    for (int i = 0; i < 5; i++) {
        g.fillRoundRect(x - 23 + i * 10, y - HEIGHTS[i] / 2, 6, HEIGHTS[i], 3, ink);
    }
}

// Boitier avec son bouton et ses touches
void remoteIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 13, y - 24, 26, 48, 7, ink);
    g.fillCircle(x, y - 14, 5, paper);
    for (int row = 0; row < 3; row++) {
        for (int col = -1; col <= 1; col++) g.fillCircle(x + col * 7, y - 1 + row * 8, 2, paper);
    }
}

// Haut-parleur et ses ondes
void soundboxIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 22, y - 8, 11, 17, ink);
    g.fillTriangle(x - 13, y, x + 1, y - 20, x + 1, y + 20, ink);
    g.fillArc(x + 1, y, 12, 9, 315, 45, ink);
    g.fillArc(x + 1, y, 21, 18, 315, 45, ink);
}

// Reveil a deux cloches
void alarmIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x - 15, y - 15, 8, ink);
    g.fillCircle(x + 15, y - 15, 8, ink);
    g.fillCircle(x, y + 2, 21, paper);  // detache les cloches
    g.fillCircle(x, y + 2, 19, ink);
    g.fillCircle(x, y + 2, 14, paper);
    g.drawWideLine(x, y + 2, x, y - 8, 1.6f, ink);
    g.drawWideLine(x, y + 2, x + 8, y + 5, 1.6f, ink);
    g.drawWideLine(x - 12, y + 17, x - 17, y + 23, 2.0f, ink);
    g.drawWideLine(x + 12, y + 17, x + 17, y + 23, 2.0f, ink);
}

void transferIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x - 12, y - 22, x - 24, y - 6, x, y - 6, ink);  // envoi
    g.fillRect(x - 17, y - 6, 10, 24, ink);
    g.fillTriangle(x + 12, y + 22, x, y + 6, x + 24, y + 6, ink);  // reception
    g.fillRect(x + 7, y - 18, 10, 24, ink);
}

void wifiIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int radius = 14; radius <= 36; radius += 11) {
        g.fillArc(x, y + 17, radius, radius - 5, 225, 315, ink);
    }
    g.fillCircle(x, y + 16, 5, ink);
}

// Pile et eclair
void chargeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 6, y - 23, 12, 5, ink);
    g.fillRoundRect(x - 14, y - 19, 28, 42, 5, ink);
    g.fillTriangle(x + 5, y - 13, x - 8, y + 5, x + 1, y + 5, paper);
    g.fillTriangle(x - 5, y + 17, x + 8, y - 1, x - 1, y - 1, paper);
}

// Cle USB
void usbIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 9, y - 23, 18, 14, ink);  // prise
    g.fillRect(x - 5, y - 19, 3, 5, paper);
    g.fillRect(x + 2, y - 19, 3, 5, paper);
    g.fillRoundRect(x - 14, y - 9, 28, 32, 5, ink);
    g.fillRect(x - 6, y + 2, 12, 3, paper);
}

// Clavier
void keyboardIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 24, y - 15, 48, 31, 4, ink);
    for (int row = 0; row < 2; row++) {
        for (int i = 0; i < 5; i++) g.fillRect(x - 19 + i * 8 + row * 2, y - 10 + row * 8, 5, 5, paper);
    }
    g.fillRect(x - 12, y + 7, 24, 4, paper);  // barre d'espace
}

// Voiture vue de face
void carIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 15, y - 18, 30, 20, 7, ink);
    g.fillRect(x - 10, y - 13, 20, 9, paper);   // pare-brise
    g.fillRoundRect(x - 23, y - 2, 46, 18, 5, ink);
    g.fillCircle(x - 14, y + 7, 4, paper);      // phares
    g.fillCircle(x + 14, y + 7, 4, paper);
    g.fillRect(x - 19, y + 16, 9, 6, ink);      // roues
    g.fillRect(x + 10, y + 16, 9, 6, ink);
}

// Lune au-dessus de l'eau
void relaxIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y - 10, 13, ink);
    g.fillCircle(x + 7, y - 15, 11, paper);
    for (int row = 0; row < 2; row++) {
        for (int i = -18; i < 18; i += 12) {
            const int top = y + 11 + row * 9;
            g.drawWideLine(x + i, top, x + i + 6, top - 4, 2.0f, ink);
            g.drawWideLine(x + i + 6, top - 4, x + i + 12, top, 2.0f, ink);
        }
    }
}

// Page de calendrier
void daysIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 21, y - 18, 42, 40, 6, ink);
    g.fillRect(x - 17, y - 7, 34, 25, paper);
    g.fillRect(x - 13, y - 24, 5, 10, ink);  // anneaux
    g.fillRect(x + 8, y - 24, 5, 10, ink);
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 2; j++) g.fillRect(x - 12 + i * 10, y - 2 + j * 10, 5, 5, ink);
    }
}

// Eclair : un geste, une action
void shortcutIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x + 6, y - 24, x - 14, y + 4, x + 2, y + 4, ink);
    g.fillTriangle(x - 6, y + 24, x + 14, y - 4, x - 2, y - 4, ink);
}

// Ecran sur son pied
void pcFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 23, y - 20, 46, 31, 4, ink);
    g.fillRect(x - 18, y - 15, 36, 21, paper);
    g.fillRect(x - 4, y + 11, 8, 8, ink);
    g.fillRoundRect(x - 13, y + 18, 26, 5, 2, ink);
}

// Manche a balai sur son socle
void gamepadIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y - 14, 9, ink);
    g.fillRect(x - 3, y - 8, 6, 22, ink);
    g.fillRoundRect(x - 22, y + 10, 44, 14, 6, ink);
    g.fillCircle(x + 12, y + 17, 3, paper);  // bouton
}

// Un de qui montre cinq
void diceIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 21, y - 21, 42, 42, 8, ink);
    for (int i = -1; i <= 1; i += 2) {
        for (int j = -1; j <= 1; j += 2) g.fillCircle(x + i * 11, y + j * 11, 4, paper);
    }
    g.fillCircle(x, y, 4, paper);
}

// Manette de jeu
void gameFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 24, y - 13, 48, 28, 13, ink);
    g.fillRect(x - 17, y - 1, 13, 4, paper);  // croix
    g.fillRect(x - 13, y - 5, 4, 13, paper);
    g.fillCircle(x + 9, y + 4, 3, paper);     // boutons
    g.fillCircle(x + 15, y - 3, 3, paper);
}

// Trois reperes et quelques modules, comme un code QR
void qrIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    const int corners[3][2] = {{-22, -22}, {4, -22}, {-22, 4}};
    for (const auto& c : corners) {
        g.fillRect(x + c[0], y + c[1], 18, 18, ink);
        g.fillRect(x + c[0] + 4, y + c[1] + 4, 10, 10, paper);
        g.fillRect(x + c[0] + 6, y + c[1] + 6, 6, 6, ink);
    }
    const int dots[6][2] = {{4, 4}, {16, 4}, {10, 10}, {4, 16}, {16, 16}, {10, -2}};
    for (const auto& d : dots) g.fillRect(x + d[0], y + d[1], 6, 6, ink);
}

// Souris, boutons en haut
void mouseIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 15, y - 22, 30, 45, 14, ink);
    g.fillRect(x - 15, y - 5, 30, 2, paper);
    g.fillRect(x - 1, y - 22, 2, 17, paper);
    g.fillRoundRect(x - 3, y - 17, 6, 9, 3, paper);  // molette
}

// Feuille a spirale
void notepadIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 18, y - 20, 36, 44, 4, ink);
    for (int i = -1; i <= 1; i++) g.fillRect(x + i * 11 - 2, y - 24, 4, 9, ink);
    for (int i = 0; i < 4; i++) g.fillRect(x - 12, y - 9 + i * 8, i == 3 ? 15 : 24, 3, paper);
}

// Calculette
void calculatorIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 18, y - 23, 36, 47, 5, ink);
    g.fillRect(x - 12, y - 17, 24, 10, paper);  // ecran
    for (int row = 0; row < 3; row++) {
        for (int i = 0; i < 3; i++) g.fillRect(x - 12 + i * 9, y - 2 + row * 8, 6, 5, paper);
    }
}

// Deux fleches opposees
void converterIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRect(x - 22, y - 13, 32, 7, ink);
    g.fillTriangle(x + 8, y - 20, x + 8, y, x + 23, y - 10, ink);
    g.fillRect(x - 10, y + 7, 32, 7, ink);
    g.fillTriangle(x - 8, y, x - 8, y + 20, x - 23, y + 10, ink);
}

// Points et traits
void morseIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x - 17, y - 13, 5, ink);
    g.fillRoundRect(x - 6, y - 18, 30, 10, 5, ink);
    g.fillRoundRect(x - 22, y - 5, 30, 10, 5, ink);
    g.fillCircle(x + 18, y, 5, ink);
    for (int i = -1; i <= 1; i++) g.fillCircle(x + i * 17, y + 14, 5, ink);
}

// ---------------------------------------------------------------- dossiers

// Casque
void audioFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillArc(x, y + 2, 22, 17, 180, 360, ink);
    g.fillRoundRect(x - 23, y, 11, 21, 4, ink);
    g.fillRoundRect(x + 12, y, 11, 21, 4, ink);
}

// Bouton de lecture
void playerFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 22, ink);
    g.fillTriangle(x - 7, y - 11, x - 7, y + 11, x + 12, y, paper);
}

// Trois curseurs
void audioToolsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int i = -1; i <= 1; i++) {
        g.fillRect(x + i * 15 - 2, y - 22, 4, 44, ink);
        g.fillRoundRect(x + i * 15 - 6, y - 4 - i * 10 + abs(i) * 4, 12, 8, 3, ink);
    }
}

// Visage souriant
void funFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 22, ink);
    g.fillCircle(x - 8, y - 7, 4, paper);
    g.fillCircle(x + 8, y - 7, 4, paper);
    g.fillArc(x, y, 14, 10, 25, 155, paper);
}

// Guitare
void guitarFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x - 8, y + 10, 14, ink);
    g.fillCircle(x + 3, y - 1, 10, ink);
    g.drawWideLine(x + 2, y, x + 19, y - 17, 2.5f, ink);  // manche
    g.drawWideLine(x + 17, y - 19, x + 22, y - 14, 3.0f, ink);
    g.fillCircle(x - 6, y + 8, 5, paper);
}

// Cle plate
void toolsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.drawWideLine(x - 16, y + 16, x + 6, y - 6, 4.5f, ink);
    g.fillCircle(x + 10, y - 10, 12, ink);
    g.drawWideLine(x + 10, y - 10, x + 23, y - 23, 4.5f, paper);  // machoire
    g.fillCircle(x - 15, y + 15, 3, paper);
}

// Cadran
void clockFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 22, ink);
    g.fillCircle(x, y, 17, paper);
    g.drawWideLine(x, y, x, y - 11, 2.0f, ink);
    g.drawWideLine(x, y, x + 9, y + 5, 2.0f, ink);
}

// Roue dentee
void settingsFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int i = 0; i < 8; i++) {
        const float a = i * PI / 4;
        g.drawWideLine(x, y, x + cosf(a) * 20, y + sinf(a) * 20, 4.0f, ink);
    }
    g.fillCircle(x, y, 16, ink);
    g.fillCircle(x, y, 7, paper);
}

// Cloche de comptoir
void serviceFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillArc(x, y + 11, 21, 0, 180, 360, ink);
    g.fillRect(x - 3, y - 18, 6, 9, ink);
    g.fillRoundRect(x - 9, y - 21, 18, 5, 2, ink);
    g.fillRoundRect(x - 24, y + 14, 48, 6, 3, ink);
}

// Une page de calendrier avec un jour marque
void calendarIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 22, y - 20, 44, 42, 4, ink);
    g.fillRect(x - 18, y - 8, 36, 26, paper);
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 3; j++) g.fillRect(x - 15 + i * 9, y - 5 + j * 8, 4, 4, ink);
    }
    g.fillRect(x + 1, y + 1, 10, 9, ink);
}

// Jeux et jouets
void mooIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 17, y - 14, 34, 36, 10, ink);
    g.fillTriangle(x - 16, y - 8, x - 24, y - 24, x - 7, y - 14, ink);
    g.fillTriangle(x + 16, y - 8, x + 24, y - 24, x + 7, y - 14, ink);
    g.fillCircle(x - 7, y - 3, 3, paper);
    g.fillCircle(x + 7, y - 3, 3, paper);
    g.fillEllipse(x, y + 12, 12, 7, paper);
    g.fillCircle(x - 4, y + 12, 2, ink);
    g.fillCircle(x + 4, y + 12, 2, ink);
}

void bombIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    constexpr int S = 3;  // 16 pixels sur les 48 de l'icone
    for (int row = 0; row < BOMB_SIZE; row++) {
        for (int col = 0; col < BOMB_SIZE; col++) {
            const char c = BOMB_ART[row][col];
            if (c != '.') g.fillRect(x - 24 + col * S, y - 24 + row * S, S, S, c == 'h' ? paper : ink);
        }
    }
    const int sx = x - 24 + BOMB_SPARK_X * S, sy = y - 24 + BOMB_SPARK_Y * S;
    for (int dx = -1; dx <= 1; dx++) {  // l'etincelle : une etoile
        for (int dy = -1; dy <= 1; dy++) {
            if (dx || dy) g.fillRect(sx + dx * 2 * S, sy + dy * 2 * S, S, S, ink);
        }
    }
    g.fillRect(sx, sy, S, S, ink);
}

void mazeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    constexpr int S = 3;  // 16 pixels sur les 48 de l'icone
    for (int row = 0; row < MAZE_ICON_SIZE; row++) {
        for (int col = 0; col < MAZE_ICON_SIZE; col++) {
            if (MAZE_ICON[row][col] == '#') g.fillRect(x - 24 + col * S, y - 24 + row * S, S, S, ink);
        }
    }
}

void ropeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    constexpr int S = 3;  // 16 pixels sur les 48 de l'icone
    for (int row = 0; row < ROPE_ICON_SIZE; row++) {
        for (int col = 0; col < ROPE_ICON_SIZE; col++) {
            const char c = ROPE_ICON[row][col];
            // Les yeux et les rayures claires restent de la couleur du fond
            if (c != '.' && c != 'k' && c != 'w') g.fillRect(x - 24 + col * S, y - 24 + row * S, S, S, ink);
        }
    }
    (void)paper;
}

void bricksIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int r = 0;
    r < 3;
    r++) for (int c = 0;
    c < 3;
    c++) g.fillRect(x - 22 + c * 15, y - 21 + r * 9, 13, 7, ink);
    g.fillCircle(x + 5, y + 10, 4, ink);
    g.fillRoundRect(x - 13, y + 18, 26, 5, 2, ink);
}

void echoIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 22, y - 22, 20, 20, 5, ink);
    g.fillRoundRect(x + 2, y + 2, 20, 20, 5, ink);
    g.drawRoundRect(x + 2, y - 22, 20, 20, 5, ink);
    g.drawRoundRect(x - 22, y + 2, 20, 20, 5, ink);
}

void vocalizeIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 16, y - 23, 18, 28, 9, ink);
    g.drawArc(x - 7, y - 4, 16, 13, 20, 160, ink);
    g.fillRect(x - 9, y + 11, 4, 11, ink);
    g.fillRect(x - 16, y + 20, 18, 3, ink);
    g.fillCircle(x + 14, y + 2, 5, ink);
    g.fillRect(x + 17, y - 18, 3, 20, ink);
    g.fillRect(x + 17, y - 18, 8, 4, ink);
}

void duelIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x - 4, y - 8, x - 24, y - 20, x - 24, y + 4, ink);
    g.fillTriangle(x + 4, y - 8, x + 24, y - 20, x + 24, y + 4, ink);
    g.fillRoundRect(x - 23, y + 11, 19, 11, 3, ink);
    g.fillRoundRect(x + 4, y + 11, 19, 11, 3, ink);
}

void rainIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int i = 0;
    i < 4;
    i++) { const int px = x - 18 + i * 12, py = y - 20 + (i * 13) % 24;
    g.fillRect(px - 4, py, 9, 9, ink);
    g.fillRect(px - 1, py + 3, 3, 6, paper);
    } g.fillRect(x - 24, y + 18, 48, 4, ink);
}

// Lune et etoiles : le dossier de ce qui detend
void relaxFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x - 4, y + 2, 20, ink);
    g.fillCircle(x + 6, y - 6, 17, paper);
    const int stars[3][3] = {{13, -16, 5}, {18, 4, 3}, {1, -10, 3}};
    for (const auto& s : stars) {
        g.fillRect(x + s[0] - 1, y + s[1] - s[2], 3, 2 * s[2] + 1, ink);
        g.fillRect(x + s[0] - s[2], y + s[1] - 1, 2 * s[2] + 1, 3, ink);
    }
}

// Deux bouquets et la trainee d'une fusee, en pixel art
void fireworksIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const char* const ART[16] = {
        "....#...........",
        ".#..#..#........",
        "..#...#.........",
        "...........#....",
        "##..##..##.#..#.",
        "............#...",
        "..#...#...##.##.",
        ".#..#..#....#...",
        "....#......#..#.",
        "....#......#....",
        "................",
        "....#...........",
        "....#...........",
        "...#............",
        "...#............",
        "################",
    };
    for (int row = 0; row < 16; row++) {
        for (int col = 0; col < 16; col++) {
            if (ART[row][col] == '#') g.fillRect(x - 24 + col * 3, y - 24 + row * 3, 3, 3, ink);
        }
    }
    (void)paper;
}

// Un tableau : la montagne et le soleil
void wallpaperIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 23, y - 19, 46, 38, 5, ink);
    g.fillRect(x - 19, y - 15, 38, 30, paper);
    g.fillCircle(x + 9, y - 7, 5, ink);
    g.fillTriangle(x - 19, y + 14, x - 7, y - 4, x + 6, y + 14, ink);
    g.fillTriangle(x - 2, y + 14, x + 9, y + 3, x + 18, y + 14, ink);
}

// Deux bulles de dialogue
void languageIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 23, y - 21, 32, 24, 6, ink);
    g.fillTriangle(x - 18, y + 1, x - 8, y + 1, x - 20, y + 10, ink);
    g.fillRoundRect(x - 8, y - 7, 33, 24, 6, paper);
    g.fillRoundRect(x - 6, y - 5, 29, 20, 5, ink);
    g.fillTriangle(x + 8, y + 13, x + 18, y + 13, x + 19, y + 22, ink);
    for (int i = 0; i < 3; i++) g.fillRect(x + i * 8 - 1, y + 3, 4, 4, paper);
}

// Repere de carte
void gpsIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y - 7, 14, ink);
    g.fillTriangle(x - 12, y, x + 12, y, x, y + 21, ink);
    g.fillCircle(x, y - 7, 5, paper);
}

// Cadran et aiguille
void speedometerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillArc(x, y + 3, 20, 16, 160, 380, ink);
    for (int i = 0; i < 3; i++) g.drawLine(x + i - 1, y + 3, x + 10 + i, y - 9, ink);
    g.fillCircle(x, y + 3, 4, ink);
}

// Un parcours entre deux points
void trackIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    const int p[][2] = {{-16, 16}, {-4, 4}, {-12, -8}, {6, -4}, {15, -16}};
    for (int i = 0; i < 4; i++) {
        for (int d = -1; d <= 1; d++) {
            g.drawLine(x + p[i][0], y + p[i][1] + d, x + p[i + 1][0], y + p[i + 1][1] + d, ink);
        }
    }
    g.fillCircle(x - 16, y + 16, 4, ink);
    g.fillCircle(x + 15, y - 16, 4, ink);
}

// Fleche de direction
void findIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x + 14, y - 16, x - 18, y + 4, x - 4, y + 5, ink);
    g.fillTriangle(x + 14, y - 16, x - 4, y + 5, x + 1, y + 19, ink);
}

// Coffre au tresor
void treasureIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 19, y - 16, 38, 14, 6, ink);
    g.fillRect(x - 19, y, 38, 17, ink);
    g.fillRect(x - 3, y - 5, 6, 11, paper);
}

// Cercles de la zone surveillee
void zoneIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 22, ink);
    g.fillCircle(x, y, 19, paper);
    g.fillCircle(x, y, 13, ink);
    g.fillCircle(x, y, 10, paper);
    g.fillCircle(x, y, 4, ink);
}

// Soleil et ses rayons
void sunIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillCircle(x, y, 9, ink);
    for (int a = 0; a < 360; a += 45) {
        const float u = sinf(a * DEG_TO_RAD), v = cosf(a * DEG_TO_RAD);
        for (int d = 0; d <= 1; d++) g.drawLine(x + 13 * u + d, y - 13 * v, x + 20 * u + d, y - 20 * v, ink);
    }
}

// Une puce et ses pattes
void modulesFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillRoundRect(x - 15, y - 15, 31, 31, 4, ink);
    for (int k = -9; k <= 5; k += 7) {
        g.fillRect(x + k, y - 23, 4, 8, ink);
        g.fillRect(x + k, y + 16, 4, 8, ink);
        g.fillRect(x - 23, y + k, 8, 4, ink);
        g.fillRect(x + 16, y + k, 8, 4, ink);
    }
    g.fillRect(x - 6, y - 6, 13, 13, paper);
}

// Antenne et ses ondes
void loraFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.fillTriangle(x - 2, y - 8, x - 11, y + 22, x - 6, y + 22, ink);
    g.fillTriangle(x - 2, y - 8, x + 2, y - 8, x - 6, y + 22, ink);
    g.fillTriangle(x + 2, y - 8, x + 11, y + 22, x + 6, y + 22, ink);
    g.fillTriangle(x + 2, y - 8, x - 2, y - 8, x + 6, y + 22, ink);
    g.fillRect(x - 5, y + 9, 11, 3, ink);
    g.fillCircle(x, y - 11, 4, ink);
    for (int r = 13; r <= 21; r += 8) {
        g.fillArc(x, y - 11, r, r - 3, 140, 220, ink);
        g.fillArc(x, y - 11, r, r - 3, 320, 400, ink);
    }
}

// Barres de l'analyseur radio
void analyzerIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    const int tall[] = {12, 21, 40, 27, 15};
    for (int i = 0; i < 5; i++) g.fillRect(x - 19 + i * 9, y + 20 - tall[i], 6, tall[i], ink);
}

// Un circuit d'ou part une fleche : un autre programme
void meshChatIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    for (int i = -12; i <= 12; i += 8) {  // les pattes
        g.fillRect(x + i - 2, y - 23, 4, 7, ink);
        g.fillRect(x + i - 2, y + 17, 4, 7, ink);
        g.fillRect(x - 23, y + i - 2, 7, 4, ink);
        g.fillRect(x + 17, y + i - 2, 7, 4, ink);
    }
    g.fillRoundRect(x - 17, y - 17, 35, 35, 4, ink);
    for (int d = -2; d <= 2; d++) g.drawLine(x - 9 + d, y + 9 + d, x + 6 + d, y - 6 + d, paper);
    g.fillTriangle(x - 3, y - 10, x + 10, y - 10, x + 10, y + 3, paper);
}

// Une ligne un peu epaisse : le trait plus son voisin de chaque cote
static void thick(lgfx::LGFXBase& g, int x0, int y0, int x1, int y1, uint16_t ink) {
    for (int d = -1; d <= 1; d++) {
        g.drawLine(x0 + d, y0, x1 + d, y1, ink);
        g.drawLine(x0, y0 + d, x1, y1 + d, ink);
    }
}

// Le rune Bluetooth : le trait vertical haut-bas, et le zigzag haut-droite-centre-droite-bas
// qui le traverse (c'est ce zigzag sur le trait droit qui fait les deux triangles du vrai logo)
static void bleRune(lgfx::LGFXBase& g, int x, int y, uint16_t ink, float k) {
    const float pts[][2] = {{0, -16}, {9, -8}, {0, 0}, {9, 8}, {0, 16}};
    int px[5], py[5];
    for (int i = 0; i < 5; i++) px[i] = x + pts[i][0] * k, py[i] = y + pts[i][1] * k;
    thick(g, px[0], py[0], px[4], py[4], ink);
    for (int i = 0; i < 4; i++) thick(g, px[i], py[i], px[i + 1], py[i + 1], ink);
}

void bleFolderIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) { bleRune(g, x, y, ink, 1.3f); }

// Le rune, et les ondes d'un balayage, comme loraFolderIcon
void bleScanIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    bleRune(g, x - 10, y, ink, 0.8f);
    for (int r = 12; r <= 19; r += 7) g.fillArc(x + 6, y, r, r - 3, 235, 325, ink);
}

// Un cercle, un secteur balaye (le radar), et deux appareils detectes
void bleRadarIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    g.drawCircle(x, y, 20, ink);
    g.drawCircle(x, y, 13, ink);
    g.fillArc(x, y, 20, 0, -20, 46, ink);
    g.fillCircle(x - 8, y - 9, 2, ink);
    g.fillCircle(x + 7, y + 6, 2, ink);
}

// Un sprite de 16 x 16 sur les 48 de l'icone : 'k' dans la couleur, 'w' dans la couleur du fond
static void pixelIcon(lgfx::LGFXBase& g, int x, int y, const char* const* art, uint16_t ink, uint16_t paper) {
    for (int row = 0; row < 16; row++) {
        for (int col = 0; col < 16; col++) {
            if (art[row][col] != '.') g.fillRect(x - 24 + col * 3, y - 24 + row * 3, 3, 3, art[row][col] == 'w' ? paper : ink);
        }
    }
}

void mineIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const char* const ART[] = {".......kk.......", ".......kk.......", "..kk..kkkk..kk..", "..kkkkkkkkkkkk..", "...kkkkkkkkkk...", "...kwwkkkkkkk...", "..kkwwkkkkkkkk..", "kkkkkkkkkkkkkkkk", "kkkkkkkkkkkkkkkk", "..kkkkkkkkkkkk..", "...kkkkkkkkkk...", "...kkkkkkkkkk...", "..kkkkkkkkkkkk..", "..kk..kkkk..kk..", ".......kk.......", ".......kk......."};
    pixelIcon(g, x, y, ART, ink, paper);
}

void hangmanIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const char* const ART[] = {"................", "..kkkkkkkkkkk...", "..kkkkkkkkkkk...", "..kk.k....k.....", "..kkk....kkk....", "..kk....kkkkk...", "..kk....kkkkk...", "..kk.....kkk....", "..kk......k.....", "..kk....kkkkk...", "..kk......k.....", "..kk......k.....", "..kk.....k.k....", "..kk....k...k...", "kkkkkk..........", "kkkkkkkkkkkkkk.."};
    pixelIcon(g, x, y, ART, ink, paper);
}

void mysteryIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const char* const ART[] = {"................", "kkkkk.kkkkk.....", "kkkkk.kwwwk.....", "kkkkk.kwwwk.....", "kkkkk.kwwwk.....", "kkkkk.kkkkk.....", "................", "......kkkkk.....", ".....kk...kk....", ".........kk.....", "........kk......", ".......kk.......", ".......kk.......", "................", ".......kk.......", "................"};
    pixelIcon(g, x, y, ART, ink, paper);
}

void lettersIcon(lgfx::LGFXBase& g, int x, int y, uint16_t ink, uint16_t paper) {
    static const char* const ART[] = {"kkkkkkkk........", "kkkwwkkk........", "kkwkkwkk........", "kkwkkwkk........", "kkwwwwkk........", "kkwkkwkk........", "kkwkkwkk........", "kkkkkkkk........", "........kkkkkkkk", "........kkkwwkkk", "........kkwwwkkk", "........kkkwwkkk", "........kkkwwkkk", "........kkkwwkkk", "........kkwwwwkk", "........kkkkkkkk"};
    pixelIcon(g, x, y, ART, ink, paper);
}
