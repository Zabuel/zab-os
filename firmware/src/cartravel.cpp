// Car Travel : un trajet en voiture a ecouter, avec ce qui arrive a l'ecran.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <WiFi.h>
#include <time.h>
#include <algorithm>
#include <atomic>
#include <functional>
#include <memory>

#include "apps.h"
#include "carsound.h"
#include "carview.h"
#include "config.h"
#include "player.h"
#include "safepath.h"
#include "widgets.h"

namespace {

using namespace Player;

constexpr int TIMERS[] = {0, 15, 30, 60, 90};  // minutes, 0 : sans fin
constexpr int TIMER_COUNT = sizeof(TIMERS) / sizeof(TIMERS[0]);
constexpr float FADE_MS = 30000;

car::Drive* drive = nullptr;  // en memoire seulement pendant l'appli
std::atomic<bool> paused{false}, stopRequested{false}, taskDone{true}, wantTrip{false}, wantSkip{false};
std::atomic<float> fade{1.0f};
std::atomic<int> wantWeather{-1};  // temps demande pour la prochaine etape
// Retouche demandee depuis la liste : operation, troncon et temps reunis ; -1 : aucune
std::atomic<int> wantEdit{-1};
std::atomic<bool> editDone{false};
car::Segment loadedTrip[car::Drive::MAX_SEGMENTS];  // trajet lu sur la carte
std::atomic<int> wantLoad{0};                       // son nombre d'etapes ; 0 : aucun
std::atomic<uint32_t> worst{0};  // plus long calcul d'un bloc, en microsecondes

int timer = 0;
uint32_t remaining = 0;  // ms d'ecoute restantes

constexpr int TRAFFIC[] = {0, 1, 2, 3, 5, 8, 10, 15};  // voitures au plus par kilometre
constexpr int TRAFFIC_COUNT = sizeof(TRAFFIC) / sizeof(TRAFFIC[0]);
const char* const SKIES[] = {N_("All"), N_("Sunny"), N_("Rainy"), N_("Thunder")};
const char* const PLACES[] = {N_("City"), N_("Country"), N_("Road"), N_("Highway")};
const char* const CHANGES[] = {N_("Clear sky"), N_("Rain"), N_("Wind"), N_("Thunder")};  // dans l'ordre de car::Weather
constexpr int OPTION_ROWS = 7, LIST_ROWS = 6;
const char* const VEHICLES[car::VEHICLE_COUNT] = {N_("Berline"), N_("Break"), N_("Moto"), N_("Camion")};

// La table de mixage : noms affiches et cles de sauvegarde, dans l'ordre de car::Mix
const char* const MIX_NAMES[car::MIX_COUNT] = {N_("Engine"), N_("Ambient"),  N_("Other cars"), N_("Wipers"),
                                               N_("Blinker"), N_("Rain"),      N_("Thunder"), N_("Wind"),  N_("Heating")};
const char* const MIX_KEYS[car::MIX_COUNT] = {"carVolEngine",  "carVolAmbient", "carVolCars", "carVolWiper",
                                              "carVolBlinker", "carVolRain", "carVolStorm",   "carVolWind",  "carVolHeat"};
constexpr int MIX_ROWS = 6;

car::Options loadOptions() {
    car::Options o;
    o.traffic = constrain(Config::getInt("carTraffic", 2), 0, TRAFFIC[TRAFFIC_COUNT - 1]);
    o.sky = constrain(Config::getInt("carWeather", 0), 0, 3);
    o.sounds = Config::getInt("carSounds", 0xFFF) & 0xFFF;
    o.vehicle = constrain(Config::getInt("carVehicle", 0), 0, car::VEHICLE_COUNT - 1);
    o.heating = Config::getInt("carHeatOn", 1);
    for (int i = 0; i < car::MIX_COUNT; i++) o.volume[i] = constrain(Config::getInt(MIX_KEYS[i], o.volume[i]), 0, 20);
    o.highway = Config::getInt("carHighway", 1);
    o.road = Config::getInt("carRoad", 1);
    o.country = Config::getInt("carCountry", 1);
    o.city = Config::getInt("carCity", 1);
    return o;
}

// Lit sur la carte le son d'ambiance que le moteur demande (toujours depuis la meme tache)
struct AmbientFeeder {
    File file;
    uint32_t number = 0;

    void run() {
        static int16_t block[512];
        if (drive->soundNumber() != number) {
            number = drive->soundNumber();
            if (file) file.close();
            file = SD.open(String("/zab/car/") + car::ambientFile(drive->sound()) + ".wav", FILE_READ);
            if (!file || !file.seek(44)) drive->soundEnd();  // fichier absent : silence
        }
        while (file && drive->soundRoom() >= 512) {
            const int bytes = file.read(reinterpret_cast<uint8_t*>(block), sizeof(block));
            if (bytes < 2) {
                file.close();
                drive->soundEnd();
            } else {
                drive->soundWrite(block, bytes / 2);
            }
        }
    }
};

void audioTask(void*) {
    static int16_t block[256];
    float gain = 0;
    out.SetRate(car::RATE);
    while (!stopRequested) {
        if (wantTrip.exchange(false)) drive->newTrip();
        const int weather = wantWeather.exchange(-1);
        if (weather >= 0) drive->nextWeather(weather);
        if (wantSkip.exchange(false)) drive->skip();
        const int steps = wantLoad.load();
        if (steps > 0) {
            drive->restore(loadedTrip, steps);
            wantLoad = 0;
        }
        const int change = wantEdit.load();
        if (change >= 0) {  // ici et pas ailleurs : le trajet n'est lu que par cette tache
            editDone = drive->edit(car::Edit(change >> 16), change & 0xFF, change >> 8 & 0xFF);
            wantEdit = -1;
        }
        if (paused) {
            out.expectGap();
            gain = 0;
            delay(10);
            continue;
        }
        const uint32_t start = micros();
        for (int i = 0; i < 256; i++) {
            gain = min(1.0f, gain + 1.0f / car::RATE);
            // constrain() est une macro : on calcule l'echantillon avant, une seule fois
            const int value = int(drive->render() * gain * fade * 26000);
            block[i] = constrain(value, -32000, 32000);
        }
        const uint32_t took = micros() - start;
        if (took > worst) worst = took;
        for (int i = 0; i < 256; i++) {
            int16_t sample[2] = {block[i], block[i]};
            while (!out.ConsumeSample(sample)) {
            }
        }
        delay(1);  // le chien de garde de ce coeur doit pouvoir passer
    }
    out.stop();
    taskDone = true;
    vTaskDelete(nullptr);
}

String distance(int metres) {
    if (metres >= 1000) return String(metres / 1000.0f, 1) + " km";
    return String((metres + 9) / 10 * 10) + " m";
}

String aheadText() {
    const car::Status& s = drive->status;
    switch (s.ahead.load()) {
        case car::STOP: return tr("Stop");
        case car::LIGHT: return tr("Red light");
        case car::TURN: return tr(s.aheadLeft ? N_("Turn left") : N_("Turn right"));
        case car::ROUNDABOUT: return String(tr("Roundabout")) + " : " + String(s.aheadValue);
        case car::SLOW: return tr("Slow down");
        case car::TOLL: return tr("Toll");
        case car::ARRIVAL: return tr("Arrival");
        case car::TUNNEL: return tr("Tunnel");
        case car::LIMIT: return String(tr("Limit")) + " " + String(s.aheadValue);
        default: return tr("Straight on");
    }
}

constexpr int BOTTOM = car::view::BOTTOM;

// Ce que la vue doit montrer a cet instant
car::View snapshot(uint32_t now) {
    const car::Status& s = drive->status;
    car::View v;
    v.context = s.context;
    v.next = s.next;
    v.weather = s.weather;
    v.ahead = s.ahead;
    v.aheadValue = s.aheadValue;
    v.aheadLeft = s.aheadLeft;
    v.metres = s.metres;
    v.limit = s.limit;
    v.tunnel = s.tunnel;
    v.waiting = s.waiting;
    v.green = s.green;
    v.hold = s.hold;
    const time_t clock = time(nullptr);
    if (clock > 1700000000) {  // heure connue ; sinon on roule en debut d'apres-midi
        tm local;
        localtime_r(&clock, &local);
        v.hour = local.tm_hour + local.tm_min / 60.0f;
        v.yearDay = local.tm_yday;
        v.dst = local.tm_isdst > 0;
    }
    for (int i = 0; i < 6; i++) {
        v.car[i] = s.car[i];
        v.carAt[i] = s.carAt[i] / 10.0f;
    }
    v.travelled = s.odometer / 10.0f;
    v.now = now;
    v.accent = color();
    return v;
}

// Un ecran entier en double tampon demande 65 Ko d'un seul tenant, rarement libres ici avec le
// Wi-Fi et le moteur sonore : on le compose alors par bandes, sinon il scintille
void fullScreen(const std::function<void()>& draw) {
    static int shown = 0;
    int band = 135;  // rien ne tient : un seul dessin, direct
    for (int rows : {135, 68, 45, 27, 17}) {  // la plus haute qui tient, avec la marge de buffered()
        if (heap_caps_get_largest_free_block(MALLOC_CAP_8BIT) >= size_t(240) * rows * 2 + 31000) {
            band = rows;
            break;
        }
    }
    if (band != shown) {
        Serial.printf("car: band %d lines, block %u\n", band,
                      (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
        shown = band;
    }
    for (int top = 0; top < 135; top += band) CardputerWifi::buffered(0, top, 240, min(band, 135 - top), draw);
}

// Ce qui s'affiche un instant par-dessus la route. Il fait partie de l'image : la route continue
enum class Overlay : uint8_t { NONE, NOTICE, VOLUME, BRIGHTNESS };
Overlay overlay = Overlay::NONE;
String noticeText;
bool noticeOn = true;

template <class G>
void drawOverlay(G& lcd, int ox, int oy) {
    if (overlay == Overlay::NOTICE) {
        lcd.fillRoundRect(50 + ox, 62 + oy, 140, 26, 6, BLACK);
        lcd.drawRoundRect(50 + ox, 62 + oy, 140, 26, 6, noticeOn ? color() : DIM);
        lcd.setTextColor(noticeOn ? WHITE : DARKGREY);
        lcd.drawCentreString(tr(noticeText.c_str()), 120 + ox, 67 + oy);
    } else if (overlay == Overlay::VOLUME) {  // la meme barre que dans les autres applis
        lcd.fillRect(ox, 116 + oy, 128, 19, BLACK);
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("VOL"), 8 + ox, 119 + oy);
        lcd.fillRect(38 + ox, 124 + oy, 80, 5, DIM);
        lcd.fillRect(38 + ox, 124 + oy, volume * 80 / 100, 5, color());
    } else if (overlay == Overlay::BRIGHTNESS) {
        lcd.fillRect(30 + ox, 66 + oy, 180, 42, BLACK);
        lcd.drawRect(30 + ox, 66 + oy, 180, 42, DARKGREY);
        lcd.setTextColor(WHITE);
        lcd.drawString(tr("Brightness"), 40 + ox, 70 + oy);
        lcd.setTextColor(color());
        lcd.drawRightString(String(brightness) + "%", 200 + ox, 70 + oy);
        lcd.fillRect(40 + ox, 91 + oy, 160, 7, DIM);
        lcd.fillRect(40 + ox, 91 + oy, brightness * 160 / 100, 7, color());
    }
}

void drawDrive() {
    static const char* const PLACES[] = {N_("City"), N_("Countryside"), N_("Road"), N_("Highway")};
    const car::Status& s = drive->status;
    const uint32_t now = millis();
    const car::View view = snapshot(now);

    fullScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        auto label = [&](const char* text, int x, int y, uint16_t ink) {
            lcd.setFont(&fonts::Font0);
            lcd.setTextColor(ink);
            lcd.drawCentreString(text, x, y);
            lcd.setFont(&Fonts::small);
        };
        car::drawView(lcd, label, view, ox, oy);

        // Bandeau du haut : la manoeuvre
        lcd.fillRect(ox, oy, 240, 30, BLACK);
        car::drawManoeuvre(lcd, label, view, 16 + ox, 14 + oy);
        lcd.setFont(&Fonts::bold12);
        lcd.setTextColor(WHITE);
        const bool arrived = s.waiting && s.ahead == car::ARRIVAL;
        const String top = paused ? String(tr("Paused")) : arrived ? String(tr("Arrived")) : distance(s.metres);
        lcd.drawString(top, 34 + ox, 4 + oy);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(color());
        lcd.drawRightString(s.waiting && !arrived ? aheadText() + tr(" : waiting") : aheadText(), 236 + ox, 7 + oy);

        // Panneau de limitation et vitesse, poses sur la vue
        // Compteurs poses sur la vue, sauf sur le rond-point vu de dessus qu'ils cacheraient.
        // La limite est a gauche : a droite, elle cacherait les panneaux au bord de la route.
        if (!(view.ahead == car::ROUNDABOUT && (view.hold >= 0 || view.metres < 40))) {
            lcd.fillCircle(21 + ox, 50 + oy, 18, RED);
            lcd.fillCircle(21 + ox, 50 + oy, 14, WHITE);
            lcd.setTextColor(BLACK);
            // les chiffres de cette police sont colles a gauche de leur case : un pixel de plus a droite
            lcd.drawCentreString(String(s.limit), (s.limit < 100 ? 22 : 21) + ox, 43 + oy);
            lcd.fillRoundRect(2 + ox, 82 + oy, 50, 29, 5, BLACK);
            lcd.setFont(&Fonts::bold12);
            lcd.setTextColor(s.speed > s.limit + 2 ? RED : color());
            lcd.drawCentreString(String(s.speed), 27 + ox, 85 + oy);
            lcd.setFont(&Fonts::small);
            // le rapport seul : un chiffre de 7 x 10 pixels entoure de 2 pixels
            lcd.fillRect(227 + ox, 96 + oy, 11, 14, BLACK);
            lcd.setTextColor(WHITE);
            lcd.drawString(String(s.gear), 229 + ox, 95 + oy);
        }
        lcd.setFont(&Fonts::small);

        // Bandeau du bas : ou l'on est, ce qui reste
        lcd.fillRect(ox, BOTTOM + oy, 240, 135 - BOTTOM, BLACK);
        lcd.fillRect(ox, BOTTOM + oy, 240 * s.progress / 1000, 2, color());
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr(PLACES[s.context]), 6 + ox, 117 + oy);
        const int minutes = (s.eta + 59) / 60;
        String rest = distance(s.remaining) + " : " + String(minutes) + " min";
        if (TIMERS[timer]) rest = String(tr("Timer")) + " : " + String((remaining + 59999) / 60000) + " min";
        lcd.drawCentreString(rest, 128 + ox, 117 + oy);
        lcd.drawRightString("H", 234 + ox, 117 + oy);
        drawOverlay(lcd, ox, oy);
    });
}

void drawScreen() {
    M5Cardputer.Display.fillScreen(BLACK);
    drawDrive();
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "O : Options",
        "L : Trip list",
        "In list : Up / Down select a line",
        "In list : D delete, I insert",
        "In list : R / T / W weather after",
        "In list : C clear sky after",
        "In list : S save, O open a trip",
        "In list : Left / Right : 1 km",
        "In list : [ ] change the event",
        "S : Ambient sounds",
        "V : Volumes",
        "D (in O / V) : Default volumes",
        "Fn : Heating On / Off",
        "P / Space : Play / Pause",
        "N : New trip",
        "Right : Skip to next event",
        "Up / Down : Volume",
        "- / = : Brightness",
        "W / R / T : Wind / Rain / Thunder",
        "X : Clear sky (next step)",
        "M : Sleep timer",
        "C : Change the color",
        "Del : Back",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void drawOptions(int selected, const char* message) {
    const car::Options& o = drive->options;
    fullScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        Widgets::drawHeader("OPTIONS", "");
        const String traffic = o.traffic ? String(o.traffic) + " max / km" : String("None");
        const String rows[OPTION_ROWS][2] = {
            {"Traffic", traffic},
            {"Weather", SKIES[o.sky]},
            {"Highway", o.highway ? "Yes" : "No"},
            {"Road", o.road ? "Yes" : "No"},
            {"Country", o.country ? "Yes" : "No"},
            {"City", o.city ? "Yes" : "No"},
            {"Vehicle", VEHICLES[o.vehicle]},
        };
        for (int i = 0; i < OPTION_ROWS; i++) {
            const int y = 22 + 14 * i + oy;
            if (i == selected) lcd.fillRoundRect(4 + ox, y, 232, 14, 4, DIM);
            lcd.setTextColor(i == selected ? color() : WHITE);
            lcd.drawString(tr(rows[i][0].c_str()), 12 + ox, y);
            lcd.drawRightString(String("< ") + tr(rows[i][1].c_str()) + " >", 228 + ox, y);
        }
        lcd.setTextColor(*message == 'K' ? RED : *message ? color() : DARKGREY);
        lcd.drawString(tr(*message ? message : N_("< > : Change    D : Default volumes")), 8 + ox, 121 + oy);
    });
}

// Les sons d'ambiance, a cocher : deux colonnes, dans l'ordre de car::Ambient
void drawSounds(int selected) {
    static const char* const NAMES[car::AMBIENT_COUNT] = {
        N_("Fire engine"), N_("Ambulance"), N_("Police"),       N_("Road works"), N_("Passers-by"), N_("Horn"),
        N_("Scooter"),     N_("Bells"),     N_("Tram"),         N_("Birds"),      N_("Cow bells"),  N_("Tractor")};
    const int sounds = drive->options.sounds;
    fullScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        int checked = 0;
        for (int i = 0; i < car::AMBIENT_COUNT; i++) checked += sounds >> i & 1;
        Widgets::drawHeader("SOUNDS", String(checked) + " / " + String(int(car::AMBIENT_COUNT)));
        for (int i = 0; i < car::AMBIENT_COUNT; i++) {
            const int x = (i / 6) * 120 + ox, y = 24 + 16 * (i % 6) + oy;
            const bool on = sounds >> i & 1;
            if (i == selected) lcd.fillRoundRect(x + 2, y - 1, 116, 16, 4, DIM);
            lcd.drawRect(x + 7, y + 2, 11, 11, i == selected ? color() : WHITE);
            if (on) lcd.fillRect(x + 9, y + 4, 7, 7, color());
            lcd.setTextColor(on ? WHITE : DARKGREY);
            lcd.drawString(tr(NAMES[i]), x + 24, y);
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("Space : Check    A : All / None"), 8 + ox, 121 + oy);
    });
}

void resetVolumes() {
    const car::Options defaults;
    for (int i = 0; i < car::MIX_COUNT; i++) {
        drive->options.volume[i] = defaults.volume[i];
        Config::set(MIX_KEYS[i], defaults.volume[i]);
    }
}

// Les volumes, six lignes visibles
void drawVolumes(int selected, int first) {
    fullScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        Widgets::drawHeader("VOLUMES", String(selected + 1) + " / " + String(int(car::MIX_COUNT)));
        for (int row = 0; row < MIX_ROWS; row++) {
            const int i = first + row, y = 24 + 16 * row + oy, value = drive->options.volume[i];
            if (i == selected) lcd.fillRoundRect(4 + ox, y - 1, 232, 16, 4, DIM);
            lcd.setTextColor(i == selected ? color() : WHITE);
            lcd.drawString(tr(MIX_NAMES[i]), 10 + ox, y);
            lcd.drawRightString(i == car::MIX_HEAT && !drive->options.heating ? String(tr("Off")) : String(value), 230 + ox, y);
            for (int step = 0; step < 20; step++) {
                lcd.fillRect(96 + 5 * step + ox, y + 3, 4, 9, step < value ? color() : (i == selected ? BLACK : DIM));
            }
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawString(tr("Left / Right : Set    D : Default"), 8 + ox, 121 + oy);
    });
}

// Change la ligne choisie ; faux s'il ne resterait aucun type de route
bool changeOption(int row, int way) {
    car::Options& o = drive->options;
    if (row == 0) {
        int i = 0;
        while (i < TRAFFIC_COUNT - 1 && TRAFFIC[i] < o.traffic) i++;
        o.traffic = TRAFFIC[(i + way + TRAFFIC_COUNT) % TRAFFIC_COUNT];
        Config::set("carTraffic", o.traffic);
    } else if (row == 6) {
        o.vehicle = (o.vehicle + way + car::VEHICLE_COUNT) % car::VEHICLE_COUNT;
        Config::set("carVehicle", o.vehicle);
    } else if (row == 1) {
        o.sky = (o.sky + way + 4) % 4;
        Config::set("carWeather", o.sky);
    } else {
        bool* const places[] = {&o.highway, &o.road, &o.country, &o.city};
        static const char* const KEYS[] = {"carHighway", "carRoad", "carCountry", "carCity"};
        bool& place = *places[row - 2];
        if (place && o.highway + o.road + o.country + o.city == 1) return false;
        place = !place;
        Config::set(KEYS[row - 2], int(place));
    }
    return true;
}

// Lignes de la frise : un troncon (son numero) ou un changement de meteo (-1 - meteo)
constexpr int MAX_ROWS = 2 * car::Drive::MAX_SEGMENTS;

int listRows(int (&rows)[MAX_ROWS], int* currentRow = nullptr) {
    int count = 0, sky = car::CALM;
    for (int i = 0; i < drive->segments(); i++) {
        const car::Segment& s = drive->segment(i);
        if (s.weather != sky) {
            sky = s.weather;
            rows[count++] = -1 - sky;
        }
        if (currentRow && i == drive->current()) *currentRow = count;
        rows[count++] = i;
    }
    return count;
}

// Le trajet prevu, en frise : ce qui est fait, ou l'on est, ce qui vient
void drawList(int first, int picked, const char* message) {
    static const char* const ENDS[] = {"", N_("Stop"), N_("Red light"), N_("Turn"), N_("Roundabout"), N_("Slow down"), N_("Toll"), N_("Arrival")};
    int rows[MAX_ROWS];
    const int count = listRows(rows), current = drive->current();
    fullScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        Widgets::drawHeader("TRIP", String(current + 1) + " / " + String(drive->segments()));
        for (int row = 0; row < LIST_ROWS && first + row < count; row++) {
            const int i = rows[first + row], y = 24 + 16 * row + oy;
            if (first + row == picked) lcd.fillRoundRect(17 + ox, y - 1, 222, 16, 4, DIM);
            lcd.drawFastVLine(9 + ox, y - (row ? 1 : -7), row ? 17 : 9, DIM);
            if (i < 0) {  // le temps change ici
                lcd.setTextColor(AMBER);
                lcd.drawString(tr(CHANGES[-1 - i]), 20 + ox, y);
                continue;
            }
            const car::Segment& s = drive->segment(i);
            const uint16_t ink = i < current ? DARKGREY : i == current ? color() : WHITE;
            if (i == current) lcd.fillCircle(9 + ox, y + 7, 5, color());
            else lcd.fillCircle(9 + ox, y + 7, 3, i < current ? DARKGREY : WHITE);
            lcd.setTextColor(ink);
            String text = String(tr(PLACES[s.context])) + " " + String(s.limit);
            if (s.tunnel) text += String(" : ") + tr("Tunnel");
            else if (s.event == car::ROUNDABOUT) text += String(" : ") + tr("Roundabout") + " " + String(s.value);
            else if (s.event == car::TURN) text += String(" : ") + tr(s.left ? N_("Turn left") : N_("Turn right"));
            else if (s.event != car::NONE) text += " : " + String(tr(ENDS[s.event]));
            lcd.drawString(text, 20 + ox, y);
            lcd.drawRightString(distance(int(s.length)), 236 + ox, y);
        }
        lcd.setTextColor(*message ? color() : DARKGREY);
        lcd.drawString(tr(*message ? message : N_("DIRTWC [ ] < >   S Save   O Open")), 8 + ox, 121 + oy);
    });
}

// Premiere ligne a montrer pour que le troncon en cours soit bien place
int listStart() {
    int rows[MAX_ROWS], row = 0;
    const int count = listRows(rows, &row);
    return constrain(row - 2, 0, max(0, count - LIST_ROWS));
}

// Premiere ligne a montrer pour garder la ligne choisie a l'ecran
int keepVisible(int first, int picked, int count) {
    return constrain(constrain(first, picked - LIST_ROWS + 1, picked), 0, max(0, count - LIST_ROWS));
}

// Les touches de la liste sur la ligne choisie ; renvoie le message a montrer, vide si c'est fait
const char* editLine(char key, int& picked) {
    int rows[MAX_ROWS];
    const int count = listRows(rows);
    picked = constrain(picked, 0, count - 1);
    const bool weatherLine = rows[picked] < 0;
    int segment = weatherLine ? 0 : rows[picked];
    if (weatherLine) segment = picked + 1 < count ? rows[picked + 1] : 0;  // le premier troncon de ce temps

    if (!weatherLine && segment < drive->current()) return N_("Already behind you");
    car::Edit what;
    int weather = car::CALM, at = segment;
    if (key == 'r' || key == 't' || key == 'w' || key == 'c') {
        what = car::Edit::WEATHER;
        weather = key == 'r' ? car::DRIZZLE : key == 't' ? car::STORM : key == 'w' ? car::WIND : car::CALM;
        if (!weatherLine) at = segment + 1;  // apres la ligne choisie
        if (at >= drive->segments()) return N_("Nothing after this line");
    } else if (key == 'i') {
        what = car::Edit::INSERT;
        at = weatherLine ? segment : segment + 1;
        weather = weatherLine ? -1 - rows[picked] : drive->segment(segment).weather;
        if (drive->segments() >= car::Drive::MAX_SEGMENTS) return N_("Trip is full");
    } else if (key == 'd') {
        what = weatherLine ? car::Edit::NO_WEATHER : car::Edit::REMOVE;
    } else {
        if (weatherLine) return N_("Pick a road line");
        what = key == '/' ? car::Edit::LONGER : key == ',' ? car::Edit::SHORTER
               : key == ']' ? car::Edit::NEXT_EVENT : car::Edit::PREVIOUS_EVENT;
    }
    editDone = false;
    wantEdit = int(what) << 16 | weather << 8 | at;
    for (int i = 0; i < 100 && wantEdit >= 0; i++) delay(2);
    if (!editDone) return N_("Too late for this one");
    if (key == 'i') {  // on surligne la nouvelle etape, la ou elle est vraiment
        const int lines = listRows(rows);
        for (int row = 0; row < lines; row++) {
            if (rows[row] == drive->inserted) picked = row;
        }
    }
    return "";
}

// ---------------------------------------------------------------- trajets enregistres

#define CAR_TRIPS "/zab/car/trips"
constexpr int MAX_TRIPS = 40, MAX_TRIP_NAME = 24;

String tripPath(const String& name) { return String(CAR_TRIPS) + "/" + name + ".trip"; }

// Nom du trajet a enregistrer ; vide si abandon. Le son continue pendant la saisie
String askTripName(AmbientFeeder& ambient) {
    String name, warning, overwrite;
    bool redraw = true;
    while (true) {
        ambient.run();
        if (redraw) {
            redraw = false;
            fullScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillRect(ox, oy, 240, 135, BLACK);
                Widgets::drawHeader("SAVE TRIP", "");
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Trip name"), 12 + ox, 34 + oy);
                lcd.drawRoundRect(8 + ox, 54 + oy, 224, 24, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(name + "_", 14 + ox, 58 + oy);
                lcd.setTextColor(color());
                lcd.drawString(tr(warning.c_str()), 12 + ox, 88 + oy);
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Enter : OK   Esc : cancel"), 8 + ox, 119 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc || (keys.del && !name.length())) return "";
        if (keys.del) {
            name.remove(name.length() - 1);
            warning = overwrite = "";
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return "";
            if (name.length() < MAX_TRIP_NAME) name += c;
            warning = overwrite = "";
            redraw = true;
        }
        if (keys.enter) {
            String wanted = name;
            wanted.trim();
            if (!SafePath::validName(std::string(wanted.c_str()) + ".trip") || wanted.startsWith(".")) {
                warning = N_("Name not allowed");
            } else if (SD.exists(tripPath(wanted)) && overwrite != wanted) {
                overwrite = wanted;
                warning = N_("Exists : Enter to replace");
            } else {
                return wanted;
            }
            redraw = true;
        }
        delay(10);
    }
}

// Enregistre le trajet tel qu'il est au moment de l'appui ; renvoie le message a montrer
String saveTrip(AmbientFeeder& ambient) {
    String content;
    for (int i = 0; i < drive->segments(); i++) {
        const car::Segment& s = drive->segment(i);
        char line[48];
        snprintf(line, sizeof(line), "%d %d %d %d %d %d %d %d\n", s.context, s.limit, s.event, s.weather, s.tunnel, s.left,
                 s.value, int(s.length));
        content += line;
    }
    const String name = askTripName(ambient);
    if (!name.length()) return "";
    SD.mkdir("/zab");
    SD.mkdir("/zab/car");
    SD.mkdir(CAR_TRIPS);
    File file = SD.open(tripPath(name), FILE_WRITE);
    if (!file) return N_("Cannot save : check the SD card");
    const bool written = file.print(content) == content.length();
    file.close();
    return written ? String(tr("Saved")) + " : " + name : String(N_("Cannot save : card full ?"));
}

// Faux si le fichier ne contient aucune etape lisible
bool loadTrip(const String& name) {
    File file = SD.open(tripPath(name));
    if (!file) return false;
    int n = 0;
    while (file.available() && n < car::Drive::MAX_SEGMENTS) {
        const String line = file.readStringUntil('\n');
        int context, limit, event, weather, tunnel, left, value, length;
        if (sscanf(line.c_str(), "%d %d %d %d %d %d %d %d", &context, &limit, &event, &weather, &tunnel, &left, &value, &length) != 8) continue;
        // un fichier retouche a la main ne doit rien casser
        if (context < 0 || context > car::HIGHWAY || event < 0 || event > car::ARRIVAL || weather < 0 || weather > car::STORM) continue;
        loadedTrip[n++] = {uint8_t(context),     uint8_t(constrain(limit, 10, 150)), uint8_t(event), uint8_t(weather),
                           tunnel != 0,          left != 0,                          uint8_t(constrain(value, 0, 255)),
                           float(constrain(length, 100, 100000))};
    }
    file.close();
    if (!n) return false;
    wantLoad = n;
    for (int i = 0; i < 100 && wantLoad > 0; i++) delay(2);
    return true;
}

// Les trajets enregistres ; vrai si l'un d'eux a ete charge. "message" : ce qu'il faut dire sinon
bool openTrip(AmbientFeeder& ambient, String& message) {
    String names[MAX_TRIPS];
    int count = 0;
    File folder = SD.open(CAR_TRIPS);
    while (folder && count < MAX_TRIPS) {
        File file = folder.openNextFile();
        if (!file) break;
        const String name = file.name();
        if (!file.isDirectory() && name.endsWith(".trip")) names[count++] = name.substring(0, name.length() - 5);
    }
    folder.close();
    if (!count) {
        message = N_("No saved trip yet : S to save");
        return false;
    }
    std::sort(names, names + count, [](const String& a, const String& b) { return a.compareTo(b) < 0; });

    int chosen = 0, top = 0;
    bool redraw = true;
    while (true) {
        ambient.run();
        if (redraw) {
            redraw = false;
            top = keepVisible(top, chosen, count);
            fullScreen([&]() {
                auto& lcd = CardputerWifi::gfx();
                const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                lcd.fillRect(ox, oy, 240, 135, BLACK);
                Widgets::drawHeader("OPEN TRIP", String(chosen + 1) + " / " + String(count));
                for (int row = 0; row < LIST_ROWS && top + row < count; row++) {
                    const int y = 24 + 16 * row + oy;
                    if (top + row == chosen) lcd.fillRoundRect(4 + ox, y - 1, 232, 16, 4, DIM);
                    lcd.setTextColor(top + row == chosen ? color() : WHITE);
                    lcd.drawString(names[top + row], 12 + ox, y);
                }
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Enter : OK   Del : Back"), 8 + ox, 121 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del || keys.esc) return false;
        for (char c : keys.word) {
            if (isEscape(c)) return false;
            if (c == ';') chosen = (chosen + count - 1) % count;
            else if (c == '.') chosen = (chosen + 1) % count;
            else continue;
            redraw = true;
        }
        if (keys.enter) {
            if (loadTrip(names[chosen])) return true;
            message = N_("Cannot read this trip");
            return false;
        }
        delay(10);
    }
}

void restartTimer() {
    remaining = TIMERS[timer] * 60000UL;
    fade = 1.0f;
}

void loopUi() {
    enum { DRIVE, HELP, OPTIONS, LIST, SOUNDS, VOLUMES } screen = DRIVE;
    uint32_t drawnAt = 0, lastTick = millis(), overlayUntil = 0;
    int selected = 0, first = 0, listed = -1, picked = 0;
    const char* message = "";
    bool changed = false;
    AmbientFeeder ambient;
    bool fnHeld = false, fnAlone = false;
    overlay = Overlay::NONE;
    while (true) {
        ambient.run();
        const bool dark = M5Cardputer.Display.getBrightness() == 0;
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        // fn agit quand on la relache, si elle n'a servi a rien d'autre
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (fn && !fnHeld) fnAlone = !dark;
        if (fn && (!keys.word.empty() || keys.del || keys.enter || keys.tab || keys.esc)) fnAlone = false;
        const bool toggle = !fn && fnHeld && fnAlone && screen == DRIVE;
        fnHeld = fn;
        if (toggle) {
            drive->options.heating = !drive->options.heating;
            // enregistre en quittant : ecrire sur la carte maintenant figerait l'image
            noticeOn = drive->options.heating;
            noticeText = noticeOn ? N_("Heating : On") : N_("Heating : Off");
            overlay = Overlay::NOTICE;
            overlayUntil = millis() + 1000;
            drawnAt = 0;
        }
        if (keys.del && screen == DRIVE) return;
        bool back = screen != DRIVE && keys.del, redraw = false;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            const char key = tolower(c);
            if (screen == HELP) {
                if (key == 'h') back = true;
                else scrollHelp(c);
            } else if (screen == OPTIONS) {
                if (key == 'o') {
                    back = true;
                    break;
                }
                if (key == 'd') {
                    resetVolumes();
                    message = N_("Volumes back to default");
                    drawOptions(selected, message);
                    continue;
                }
                if (c == ';') selected = (selected + OPTION_ROWS - 1) % OPTION_ROWS;
                else if (c == '.') selected = (selected + 1) % OPTION_ROWS;
                else if (c != ',' && c != '/') continue;
                message = "";
                if (c == ',' || c == '/') {
                    if (changeOption(selected, c == '/' ? 1 : -1)) changed = changed || selected != 6;  // le vehicule change en roulant
                    else message = N_("Keep at least one road type");
                }
                drawOptions(selected, message);
            } else if (screen == SOUNDS) {
                int& sounds = drive->options.sounds;
                if (c == ';' || c == '.') selected = (selected / 6) * 6 + (selected % 6 + (c == ';' ? 5 : 1)) % 6;
                else if (c == ',' || c == '/') selected = (selected + 6) % car::AMBIENT_COUNT;
                else if (c == ' ') sounds ^= 1 << selected;
                else if (key == 'a') sounds = sounds == 0xFFF ? 0 : 0xFFF;
                else continue;
                if (c == ' ' || key == 'a') Config::set("carSounds", sounds);
                drawSounds(selected);
            } else if (screen == VOLUMES) {
                int* const volume = drive->options.volume;
                if (key == 'v') {
                    back = true;
                    break;
                }
                if (c == ';') selected = (selected + car::MIX_COUNT - 1) % car::MIX_COUNT;
                else if (c == '.') selected = (selected + 1) % car::MIX_COUNT;
                else if (c == ',' || c == '/') {
                    volume[selected] = constrain(volume[selected] + (c == '/' ? 1 : -1), 0, 20);
                    Config::set(MIX_KEYS[selected], volume[selected]);
                } else if (key == 'd') {
                    resetVolumes();
                } else {
                    continue;
                }
                first = constrain(first, max(0, selected - MIX_ROWS + 1), selected);
                drawVolumes(selected, first);
            } else if (screen == LIST) {
                if (key == 'l') {
                    back = true;
                    break;
                }
                int rows[MAX_ROWS];
                const char* note = "";
                if (c == ';') picked--;
                else if (c == '.') picked++;
                else if (strchr("drtwci,/[]", key)) note = editLine(key, picked);
                else if (key == 's' || key == 'o') {
                    String said;
                    if (key == 's') {
                        said = saveTrip(ambient);
                    } else if (openTrip(ambient, said)) {  // on repart du debut, sur la route
                        if (paused && TIMERS[timer] && !remaining) restartTimer();
                        paused = false;
                        listed = -1;
                        back = true;
                        break;
                    }
                    const int lines = listRows(rows);
                    picked = constrain(picked, 0, lines - 1);
                    first = keepVisible(first, picked, lines);
                    listed = drive->current();  // la voiture a pu avancer : le message doit rester
                    drawList(first, picked, said.c_str());
                    break;
                } else continue;
                const int lines = listRows(rows);
                picked = constrain(picked, 0, lines - 1);
                first = keepVisible(first, picked, lines);
                drawList(first, picked, note);
            } else if (key == 'h') {
                screen = HELP;
                drawHelpScreen();
                break;
            } else if (key == 'o') {
                screen = OPTIONS;
                selected = 0;
                message = "";
                changed = false;
                drawOptions(selected, message);
                break;
            } else if (key == 's') {
                screen = SOUNDS;
                selected = 0;
                drawSounds(selected);
                break;
            } else if (key == 'v') {
                screen = VOLUMES;
                selected = first = 0;
                drawVolumes(selected, first);
                break;
            } else if (key == 'l') {
                screen = LIST;
                listed = drive->current();
                int rows[MAX_ROWS], here = 0;
                const int lines = listRows(rows, &here);
                picked = here;
                first = keepVisible(listStart(), picked, lines);
                drawList(first, picked, "");
                break;
            } else {
                redraw = true;
                if (isPause(c)) {
                    if (paused && TIMERS[timer] && !remaining) restartTimer();
                    paused = !paused;
                } else if (key == 'n') {
                    wantTrip = true;
                } else if (c == '/') {
                    wantSkip = true;
                } else if (key == 'm') {
                    timer = (timer + 1) % TIMER_COUNT;
                    Config::set("carTimer", timer);
                    restartTimer();
                } else if (key == 'w' || key == 'r' || key == 't' || key == 'x') {
                    const int weather = key == 'w'   ? car::WIND
                                        : key == 'r' ? car::DRIZZLE
                                        : key == 't' ? car::STORM
                                                     : car::CALM;
                    wantWeather = weather;
                    const String text = String(tr("Coming up")) + " : " + tr(CHANGES[weather]);
                    noticeText = text;
                    noticeOn = true;
                    overlay = Overlay::NOTICE;
                    overlayUntil = millis() + 1000;
                } else if (key == 'c') {
                    stepColor();
                    drawScreen();
                } else if (c == ';' || c == '.' || c == '-' || c == '=') {
                    handleCommonKey(c);  // regle le volume ou la luminosite
                    overlay = c == ';' || c == '.' ? Overlay::VOLUME : Overlay::BRIGHTNESS;
                    overlayUntil = millis() + 1000;
                }
            }
        }
        if (screen == SOUNDS && keys.enter) {
            drive->options.sounds ^= 1 << selected;
            Config::set("carSounds", drive->options.sounds);
            drawSounds(selected);
        }
        if (back) {
            // de nouvelles options donnent un nouveau trajet
            if (screen == OPTIONS && changed) wantTrip = true;
            screen = DRIVE;
            overlay = Overlay::NONE;
            overlayUntil = 0;
            delay(30);  // le temps que le nouveau trajet soit pret
            drawScreen();
        }

        const uint32_t now = millis();
        if (!paused && TIMERS[timer]) {
            remaining -= min(remaining, now - lastTick);
            fade = min(1.0f, remaining / FADE_MS);
            if (!remaining) paused = true;
        }
        lastTick = now;

        if (screen == LIST && drive->current() != listed) {  // la voiture a avance
            if (drive->current() < listed) {  // nouveau trajet : on repart de la voiture
                int rows[MAX_ROWS], here = 0;
                const int lines = listRows(rows, &here);
                picked = here;
                first = keepVisible(listStart(), picked, lines);
            }
            listed = drive->current();
            drawList(first, picked, "");
        }
        if (screen == DRIVE) {
            if (overlayUntil && now >= overlayUntil) {
                overlayUntil = 0;
                overlay = Overlay::NONE;
                redraw = true;
            }
            if (redraw || now - drawnAt >= 70) {
                drawnAt = now;
                drawDrive();
            }
        }
        delay(10);
    }
}

}  // namespace

void runCarTravel() {
    Widgets::openApp();
    std::unique_ptr<car::Drive> memory(new (std::nothrow) car::Drive());
    if (!memory) {
        CardputerWifi::showAndWait("Car Travel", "Not enough memory");
        return;
    }
    // Le ciel suit l'heure : fuseau choisi, et mise a l'heure sans attendre si le Wi-Fi est deja la
    const String zone = Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3");
    if (WiFi.status() == WL_CONNECTED && time(nullptr) <= 1700000000) {
        configTzTime(zone.c_str(), "pool.ntp.org", "time.google.com");
    } else {
        setenv("TZ", zone.c_str(), 1);
        tzset();
    }
    drive = memory.get();
    drive->options = loadOptions();
    drive->begin(esp_random());
    timer = abs(Config::getInt("carTimer", 0)) % TIMER_COUNT;
    restartTimer();
    paused = stopRequested = false;
    wantTrip = wantSkip = false;
    wantLoad = 0;
    wantEdit = -1;
    wantWeather = -1;
    worst = 0;
    taskDone = false;
    drawScreen();
    const uint32_t gaps = out.getGaps();
    if (xTaskCreatePinnedToCore(audioTask, "car", 8192, nullptr, 2, nullptr, PRO_CPU_NUM) == pdPASS) {
        loopUi();
        if (drive->options.heating != bool(Config::getInt("carHeatOn", 1))) {
            Config::set("carHeatOn", int(drive->options.heating));
        }
        stopRequested = true;
        while (!taskDone) delay(10);
        Serial.printf("car: worst block %u us (budget 11600), %u gaps\n", (unsigned)worst.load(),
                      (unsigned)(out.getGaps() - gaps));
    } else {
        taskDone = true;
        CardputerWifi::showAndWait("Car Travel", "Not enough memory");
    }
    drive = nullptr;
}
