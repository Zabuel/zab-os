// Le son et le deroulement d'un trajet en voiture, calcules en direct. Rien ici
// ne depend d'Arduino : on peut l'essayer sur un PC.
#pragma once

#include <atomic>
#include <stdint.h>

#include "carvoice.h"

#include "meteosound.h"

namespace car {

constexpr int RATE = 22050;

enum Context : uint8_t { CITY, COUNTRY, ROAD, HIGHWAY };
// Fin d'un troncon ; TUNNEL et LIMIT ne servent qu'a l'annonce
enum Event : uint8_t { NONE, STOP, LIGHT, TURN, ROUNDABOUT, SLOW, TOLL, ARRIVAL, TUNNEL, LIMIT };
enum Weather : uint8_t { CALM, DRIZZLE, WIND, STORM };

struct Segment {
    uint8_t context, limit, event, weather;
    bool tunnel, left;  // "left" : sens du tournant
    uint8_t value;      // secondes d'arret, angle du tournant ou vitesse reduite
    float length;       // metres
};

// Voitures : sens inverse, ou qui nous double (autoroute) ; "TRUCK" s'ajoute
enum Car : uint8_t { NO_CAR, ONCOMING, OVERTAKING, TRUCK = 4 };

enum Sky : uint8_t { ANY_SKY, SUNNY, RAINY, THUNDER };

// Table de mixage : un volume par groupe de sons, de 0 a 20 (10 = reglage d'origine)
enum Mix : int { MIX_ENGINE, MIX_AMBIENT, MIX_CARS, MIX_WIPERS, MIX_BLINKER, MIX_RAIN, MIX_STORM, MIX_WIND, MIX_HEAT, MIX_COUNT };

// Choisies sur l'ecran des options ; le trajet et le trafic les suivent
struct Options {
    int traffic = 2;  // voitures croisees ou qui doublent : au plus autant par kilometre
    int sky = ANY_SKY;
    int sounds = 0xFFF;  // sons d'ambiance coches : un bit par Ambient ; suivi en roulant
    int vehicle = BERLINE;  // suivi en roulant
    bool heating = true;  // chauffage en marche (touche fn)
    // dans l'ordre de Mix ; suivis en roulant
    int volume[MIX_COUNT] = {14, 9, 7, 10, 10, 5, 8, 8, 11};
    bool highway = true, road = true, country = true, city = true;
};

// Sons d'ambiance : des fichiers de la carte, que l'application lit pour le moteur
enum Ambient : int {
    FIREMEN, AMBULANCE, POLICE, WORKS, PASSERS, HORN, SCOOTER, BELLS, TRAM, BIRDS, COWBELLS, TRACTOR, AMBIENT_COUNT
};
const char* ambientFile(int sound);  // nom sans dossier ni ".wav"

// Retouches du trajet depuis la liste. "at" : un troncon ; pour le temps, le premier concerne
enum class Edit : uint8_t { REMOVE, INSERT, LONGER, SHORTER, NEXT_EVENT, PREVIOUS_EVENT, WEATHER, NO_WEATHER };

// Ce que l'ecran lit pendant que la tache audio avance
struct Status {
    std::atomic<int> context{CITY}, limit{50}, weather{CALM}, tunnel{0};
    std::atomic<int> ahead{NONE}, aheadValue{0}, aheadLeft{0}, metres{0};
    std::atomic<int> speed{0}, gear{1}, waiting{0}, progress{0}, remaining{0};  // remaining : metres
    std::atomic<int> green{0}, hold{-1}, next{CITY}, odometer{0};  // odometer : decimetres
    std::atomic<int> car[6] = {}, carAt[6] = {};  // carAt : decimetres devant nous
    std::atomic<int> eta{0};                                                        // secondes avant l'arrivee
};

class Drive {
public:
    static constexpr int MAX_SEGMENTS = 40;

    void begin(uint32_t seed);
    void newTrip();
    void restore(const Segment* segments, int n);  // un trajet enregistre, depuis le depart
    // troncon fixe, pour le test du son et les essais sur PC
    void demo(int context = ROAD, int kmh = 80, int weather = DRIZZLE);
    void meet();     // fait arriver une voiture tout de suite
    void skip();     // saute juste avant le prochain evenement
    void nextWeather(int weather);  // le temps de la prochaine etape
    // A appeler depuis la tache qui calcule le son ; faux si c'est impossible (etape passee, trajet plein)
    bool edit(Edit what, int at, int weather = CALM);
    int inserted = 0;  // ou edit() a place le dernier troncon ajoute
    float render();  // un echantillon, environ -1 a 1

    Status status;
    Options options;  // a regler avant begin(), ou avant de demander un nouveau trajet
    // Son d'ambiance en cours : quand soundNumber() change, ouvrir ambientFile(sound()),
    // donner ses echantillons tant qu'il y a de la place, puis appeler soundEnd()
    uint32_t soundNumber() const { return askedNumber; }
    int sound() const { return asked; }
    int soundRoom() const { return RING - int(written - played); }
    void soundWrite(const int16_t* samples, int n);  // n <= soundRoom()
    void soundEnd() { soundDone = true; }
    int segments() const { return count; }
    int current() const { return index; }
    const Segment& segment(int i) const { return trip[i]; }

private:
    static constexpr int BLOCK = 64, CARS = 6, ECHO = 1700;
    enum Phase { DRIVING, STOPPING, WAITING, HOLDING };
    struct Other {
        bool on = false, truck = false, overtake = false;
        int n = 0;
        float power = 1, phase = 0, low = 0, low2 = 0, near = 0, filter = 0, step = 0, shake = 1, at = 0;
    };

    Segment trip[MAX_SEGMENTS];
    int count = 0, index = 0;
    int pending = -1;  // temps demande pour la premiere etape du trajet suivant
    float left = 0, total = 0;
    Phase phase = DRIVING;
    int timer = 0, holdTime = 1, tick = 0;
    float odometer = 0;

    uint32_t seed = 1;
    // Chauffage : un bruit sourd, entre 70 et 280 Hz
    struct Biquad {
        float b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        void set(float hz, bool high);
        float run(float x) {
            const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1;
            x1 = x;
            y2 = y1;
            y1 = y;
            return y;
        }
    } fanHigh, fanLow;
    float swell = 0;
    Voice voice;  // le moteur du vehicule choisi
    float level[MIX_COUNT] = {0};  // les volumes, lisses pour ne pas claquer
    float soft = 0, soft2 = 0, brown = 0, brown2 = 0;
    float humPhase = 0, enginePhase = 0, tone = 1, toneTarget = 1;
    int toneWait = 0;
    float speed = 0, rpm = 850, rpmTarget = 850, load = 0, loadTarget = 0.5f;
    int gear = 1, shift = 0;

    float mixRain = 0, mixWind = 0, mixStorm = 0, mixTunnel = 0;
    meteo::Noise weatherNoise;
    meteo::Rain rainfall;
    meteo::Thunder storm;
    meteo::Wind wind;

    bool blink = false;
    int blinkT = 0;
    float clickEnv = 0, clickPhase = 0, clickStep = 0;

    int knockWait = 0, side = 0, knockSide = 0;
    float knockPos = -1, wobblePhase = 0, whinePhase[5] = {0, 0, 0, 0, 0}, whineStep[5] = {0, 0, 0, 0, 0};
    bool wiping = false;

    int splashN = 0, splashLen = 0, splashWait = RATE;
    float splashAmp = 0, splashEnv = 0, splashLow = 0;

    Other others[CARS];
    // Les voitures du kilometre en cours : a quelle distance chacune arrive
    float marks[16] = {0}, nextKm = 0;
    int markCount = 0, markAt = 0;
    void traffic(bool tunnel);

    float shellA = 0, shellB = 0;              // ce que les parois etouffent

    // Ambiance : une file entre l'application qui lit la carte et le son calcule
    static constexpr int RING = 4096;
    int16_t ring[RING] = {0};
    std::atomic<uint32_t> written{0}, played{0}, askedNumber{0};
    std::atomic<int> asked{-1};
    std::atomic<bool> soundDone{false};
    bool sounding = false, ambience = true;
    int soundWait = RATE * 10, lastSound = -1;
    void ambient(const Segment& now);  // choisit le prochain son
    float ambientSample();

    float echo[ECHO] = {0};
    int echoAt = 0;

    float unit();  // 0 a 1
    float white() { return unit() * 2 - 1; }
    float between(float from, float to) { return from + unit() * (to - from); }
    void add(int context, int limit, int event, float length, int value, int weather, bool tunnel = false);
    float endSpeed() const;
    void setEvent(Segment& s, int event);
    void depart();  // au debut du trajet qui est dans "trip"
    void advance();
    void control();  // toutes les BLOCK mesures : conduite, boite, meteo, voitures
    void publish();
    float passing();
    float wipers();
};

}  // namespace car
