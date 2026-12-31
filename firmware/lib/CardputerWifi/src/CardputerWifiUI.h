// Saisie au clavier, commune aux firmwares.
#pragma once

#include <functional>

#include <M5Cardputer.h>

#include "CardputerWifi.h"

namespace CardputerWifi {

struct Keys {
    bool enter = false;
    bool del = false;  // touche d'effacement, sans Fn
    bool tab = false;
    bool esc = false;  // touche Esc seule (avec Fn elle donne un accent grave)
    std::vector<char> word;  // caracteres tapes, espace compris
};

// Fn + Aa (aide) et Fn + Opt (options) arrivent dans "word" sous ces codes, qu'aucune touche ne produit
constexpr char HELP_KEY = 1, OPTIONS_KEY = 2;

// Touches nouvellement enfoncees depuis le dernier appel (appelle update()).
// La touche Opt eteint le retroeclairage sur tous les ecrans. Ecran eteint, la
// touche suivante le rallume et n'est pas transmise ; le reste continue.
Keys readKeys();
void wakeScreen();  // a appeler pour signaler quelque chose
void sleepScreen();  // comme la touche Opt
bool screenAsleep();

// Couleur des titres (jaune par defaut)
void setAccentColor(uint16_t color);
uint16_t accentColor();

// Esc fait quitter tous les ecrans de cette bibliotheque. escaped() dit si elle a
// ete pressee depuis le dernier clearEscape(), pour revenir au menu principal.
// Double tampon : "draw" compose la zone en memoire, affichee ensuite d'un seul
// coup (sans scintillement). Il dessine sur gfx() en ajoutant dx() et dy() aux
// coordonnees de l'ecran. Faute de memoire, il dessine directement.
void buffered(int x, int y, int w, int h, const std::function<void()>& draw);
lgfx::LovyanGFX& gfx();  // l'ecran, ou l'image en cours de composition
int dx();
int dy();

void clearEscape();
bool escaped();

// Met l'ecran en paysage, quelle que soit la version de M5GFX.
void setLandscape();

// Demande le code PIN. Bloquant. Avec allowSetup, le code est cree au premier
// lancement et Tab permet de tout effacer s'il est oublie.
// "footer" remplace l'aide affichee sous la saisie d'un code existant
bool promptUnlock(bool allowSetup = true, const char* footer = nullptr);
// Appele a chaque lecture du clavier (nullptr : rien)
// Traduction des textes de cette bibliotheque (nullptr : ils restent en anglais)
void setTranslator(const char* (*translate)(const char*));
// Police des ecrans de cette bibliotheque (Font2 par defaut)
void setUiFont(const lgfx::IFont* font);
void setIdle(void (*idle)());
// Comme setIdle, mais jamais remplace par un ecran : pour ce qui doit marcher partout
void setAlways(void (*always)());

// Redemande le code, meme deja saisi, avant de montrer un secret. Del sur une
// saisie vide (ou Tab, ou Esc) abandonne. La carte SD doit etre montee.
bool confirmPin();

// Ancien code, puis le nouveau deux fois ; les reseaux sont rechiffres. Del sur
// une saisie vide (ou Tab) abandonne. La carte SD doit etre montee.
void promptChangePin();

// Pour les firmwares qui utilisent les wifi prepares par zab-wifi-setup, apres
// M5Cardputer.begin() : carte SD, code PIN, essai des reseaux. Ne cree et
// n'efface rien. Ne rend la main qu'une fois connecte.
void connectWifi();

// Message plein ecran, puis attente d'Entree.
void showAndWait(const String& heading, const String& body);

// Menu : ; et . pour se deplacer, Entree choisit (renvoie l'indice),
// Del revient en arriere (renvoie -1).
int selectFromList(const String& title, const std::vector<String>& items,
                   int selected = 0);

// Tout en un pour les autres firmwares, apres M5Cardputer.begin() : carte SD,
// code PIN, puis essai des reseaux enregistres avec l'ecran "Testing ...".
// Del abandonne. Renvoie true si connecte.
bool autoConnect();

}  // namespace CardputerWifi
