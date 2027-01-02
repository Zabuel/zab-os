// Recepteur GNSS du Cap LoRa-1262 (ATGM336H) : il envoie des phrases NMEA sur un port serie.
// Gps::begin() a l'ouverture d'une appli, Gps::update() a chaque tour de sa boucle, Gps::end() a la sortie.
#pragma once

#include <Arduino.h>

namespace Gps {

constexpr int MAX_SATS = 48;

struct Sat {
    char system;        // P : GPS, L : GLONASS, A : Galileo, B : BeiDou, Q : QZSS
    uint8_t id;
    uint8_t elevation;  // 0 (horizon) a 90 degres (au-dessus de la tete)
    uint16_t azimuth;   // 0 (nord) a 359 degres
    uint8_t snr;        // force du signal en dB, 0 : pas recu
};

struct Fix {
    bool valid = false;           // position connue
    double lat = 0, lon = 0;      // degres, negatifs au sud et a l'ouest
    float altitude = 0;           // metres
    float speed = 0;              // km/h
    float course = 0;             // cap suivi en degres, fiable seulement en mouvement
    float hdop = 99;              // precision horizontale : plus petit est meilleur
    int used = 0;                 // satellites qui servent au calcul
    int inView = 0;               // satellites listes dans sats
    Sat sats[MAX_SATS];
    uint32_t utc = 0;             // secondes depuis 1970, 0 : heure inconnue
    uint32_t updates = 0;         // augmente a chaque nouvelle position
};

void begin();
void update();    // lit ce qui est arrive, sans attendre
void end();
bool alive();     // le module a parle dans les 3 dernieres secondes
const Fix& fix();

double distance(double lat1, double lon1, double lat2, double lon2);  // metres
double bearing(double lat1, double lon1, double lat2, double lon2);   // degres depuis le nord

}  // namespace Gps
