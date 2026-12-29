// Car Travel : un trajet en voiture a ecouter, avec ce qui arrive a l'ecran.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <SD.h>
#include <atomic>
#include <memory>

#include "apps.h"
#include "carsound.h"
#include "carview.h"
#include "config.h"
#include "player.h"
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
std::atomic<uint32_t> worst{0};  // plus long calcul d'un bloc, en microsecondes

int timer = 0;
uint32_t remaining = 0;  // ms d'ecoute restantes

constexpr int TRAFFIC[] = {0, 1, 2, 3, 5, 8, 10, 15};  // voitures au plus par kilometre
constexpr int TRAFFIC_COUNT = sizeof(TRAFFIC) / sizeof(TRAFFIC[0]);
const char* const SKIES[] = {"All", "Sunny", "Rainy", "Thunder"};
const char* const PLACES[] = {"City", "Country", "Road", "Highway"};
const char* const CHANGES[] = {"Clear sky", "Rain", "Wind", "Thunder"};  // dans l'ordre de car::Weather
constexpr int OPTION_ROWS = 7, LIST_ROWS = 6;
const char* const VEHICLES[car::VEHICLE_COUNT] = {"Berline", "Break", "Moto", "Camion"};

// La table de mixage : noms affiches et cles de sauvegarde, dans l'ordre de car::Mix
const char* const MIX_NAMES[car::MIX_COUNT] = {"Engine", "Ambient",  "Other cars", "Wipers",
                                               "Blinker", "Rain",      "Thunder", "Wind",  "Heating"};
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
        case car::STOP: return "Stop";
        case car::LIGHT: return "Red light";
        case car::TURN: return s.aheadLeft ? "Turn left" : "Turn right";
        case car::ROUNDABOUT: return "Roundabout : " + String(s.aheadValue);
        case car::SLOW: return "Slow down";
        case car::TOLL: return "Toll";
        case car::ARRIVAL: return "Arrival";
        case car::TUNNEL: return "Tunnel";
        case car::LIMIT: return "Limit " + String(s.aheadValue);
        default: return "Straight on";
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
    v.day = s.day;
    for (int i = 0; i < 6; i++) {
        v.car[i] = s.car[i];
        v.carAt[i] = s.carAt[i] / 10.0f;
    }
    v.travelled = s.odometer / 10.0f;
    v.now = now;
    v.accent = color();
    return v;
}

void drawDrive() {
    static const char* const PLACES[] = {"City", "Countryside", "Road", "Highway"};
    const car::Status& s = drive->status;
    const uint32_t now = millis();
    const car::View view = snapshot(now);

    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        auto label = [&](const char* text, int x, int y, uint16_t ink) {
            lcd.setFont(&fonts::Font0);
            lcd.setTextColor(ink);
            lcd.drawCentreString(text, x, y);
            lcd.setFont(&fonts::Font2);
        };
        car::drawView(lcd, label, view, ox, oy);

        // Bandeau du haut : la manoeuvre
        lcd.fillRect(ox, oy, 240, 30, BLACK);
        car::drawManoeuvre(lcd, label, view, 16 + ox, 14 + oy);
        lcd.setFont(&fonts::FreeSansBold12pt7b);
        lcd.setTextColor(WHITE);
        const bool arrived = s.waiting && s.ahead == car::ARRIVAL;
        const String top = paused ? String("Paused") : arrived ? String("Arrived") : distance(s.metres);
        lcd.drawString(top, 34 + ox, 4 + oy);
        lcd.setFont(&fonts::Font2);
        lcd.setTextColor(color());
        lcd.drawRightString(s.waiting && !arrived ? aheadText() + " : waiting" : aheadText(), 236 + ox, 7 + oy);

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
            lcd.setFont(&fonts::FreeSansBold12pt7b);
            lcd.setTextColor(s.speed > s.limit + 2 ? RED : color());
            lcd.drawCentreString(String(s.speed), 27 + ox, 85 + oy);
            lcd.setFont(&fonts::Font2);
            // le rapport seul : un chiffre de 7 x 10 pixels entoure de 2 pixels
            lcd.fillRect(227 + ox, 96 + oy, 11, 14, BLACK);
            lcd.setTextColor(WHITE);
            lcd.drawString(String(s.gear), 229 + ox, 95 + oy);
        }
        lcd.setFont(&fonts::Font2);

        // Bandeau du bas : ou l'on est, ce qui reste
        lcd.fillRect(ox, BOTTOM + oy, 240, 135 - BOTTOM, BLACK);
        lcd.fillRect(ox, BOTTOM + oy, 240 * s.progress / 1000, 2, color());
        lcd.setTextColor(DARKGREY);
        lcd.drawString(PLACES[s.context], 6 + ox, 117 + oy);
        const int minutes = (s.eta + 59) / 60;
        String rest = distance(s.remaining) + " : " + String(minutes) + " min";
        if (TIMERS[timer]) rest = "Timer : " + String((remaining + 59999) / 60000) + " min";
        lcd.drawCentreString(rest, 128 + ox, 117 + oy);
        lcd.drawRightString("H", 234 + ox, 117 + oy);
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

// Par-dessus la route, le temps de le voir
void drawNotice(const char* text, bool on) {
    CardputerWifi::buffered(50, 62, 140, 26, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRoundRect(50 + ox, 62 + oy, 140, 26, 6, BLACK);
        lcd.drawRoundRect(50 + ox, 62 + oy, 140, 26, 6, on ? color() : DIM);
        lcd.setTextColor(on ? WHITE : DARKGREY);
        lcd.drawCentreString(text, 120 + ox, 67 + oy);
    });
}

void drawOptions(int selected, const char* message) {
    const car::Options& o = drive->options;
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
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
            lcd.drawString(rows[i][0], 12 + ox, y);
            lcd.drawRightString("< " + rows[i][1] + " >", 228 + ox, y);
        }
        lcd.setTextColor(*message == 'K' ? RED : *message ? color() : DARKGREY);
        lcd.drawString(*message ? message : "< > : Change    D : Default volumes", 8 + ox, 121 + oy);
    });
}

// Les sons d'ambiance, a cocher : deux colonnes, dans l'ordre de car::Ambient
void drawSounds(int selected) {
    static const char* const NAMES[car::AMBIENT_COUNT] = {
        "Fire engine", "Ambulance", "Police",       "Road works", "Passers-by", "Horn",
        "Scooter",     "Bells",     "Tram",         "Birds",      "Cow bells",  "Tractor"};
    const int sounds = drive->options.sounds;
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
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
            lcd.drawString(NAMES[i], x + 24, y);
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawString("Space : Check    A : All / None", 8 + ox, 121 + oy);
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
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        Widgets::drawHeader("VOLUMES", String(selected + 1) + " / " + String(int(car::MIX_COUNT)));
        for (int row = 0; row < MIX_ROWS; row++) {
            const int i = first + row, y = 24 + 16 * row + oy, value = drive->options.volume[i];
            if (i == selected) lcd.fillRoundRect(4 + ox, y - 1, 232, 16, 4, DIM);
            lcd.setTextColor(i == selected ? color() : WHITE);
            lcd.drawString(MIX_NAMES[i], 10 + ox, y);
            lcd.drawRightString(i == car::MIX_HEAT && !drive->options.heating ? String("Off") : String(value), 230 + ox, y);
            for (int step = 0; step < 20; step++) {
                lcd.fillRect(96 + 5 * step + ox, y + 3, 4, 9, step < value ? color() : (i == selected ? BLACK : DIM));
            }
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawString("Left / Right : Set    D : Default", 8 + ox, 121 + oy);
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
void drawList(int first) {
    static const char* const ENDS[] = {"", "Stop", "Red light", "Turn", "Roundabout", "Slow down", "Toll", "Arrival"};
    int rows[MAX_ROWS];
    const int count = listRows(rows), current = drive->current();
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        lcd.fillRect(ox, oy, 240, 135, BLACK);
        Widgets::drawHeader("TRIP", String(current + 1) + " / " + String(drive->segments()));
        for (int row = 0; row < LIST_ROWS && first + row < count; row++) {
            const int i = rows[first + row], y = 24 + 16 * row + oy;
            lcd.drawFastVLine(9 + ox, y - (row ? 1 : -7), row ? 17 : 9, DIM);
            if (i < 0) {  // le temps change ici
                lcd.setTextColor(AMBER);
                lcd.drawString(CHANGES[-1 - i], 20 + ox, y);
                continue;
            }
            const car::Segment& s = drive->segment(i);
            const uint16_t ink = i < current ? DARKGREY : i == current ? color() : WHITE;
            if (i == current) lcd.fillCircle(9 + ox, y + 7, 5, color());
            else lcd.fillCircle(9 + ox, y + 7, 3, i < current ? DARKGREY : WHITE);
            lcd.setTextColor(ink);
            String text = String(PLACES[s.context]) + " " + String(s.limit);
            if (s.tunnel) text += " : Tunnel";
            else if (s.event == car::ROUNDABOUT) text += " : Roundabout " + String(s.value);
            else if (s.event == car::TURN) text += s.left ? " : Turn left" : " : Turn right";
            else if (s.event != car::NONE) text += " : " + String(ENDS[s.event]);
            lcd.drawString(text, 20 + ox, y);
            lcd.drawRightString(distance(int(s.length)), 236 + ox, y);
        }
        lcd.setTextColor(DARKGREY);
        lcd.drawString("Up / Down : Scroll    Del : Back", 8 + ox, 121 + oy);
    });
}

// Premiere ligne a montrer pour que le troncon en cours soit bien place
int listStart() {
    int rows[MAX_ROWS], row = 0;
    const int count = listRows(rows, &row);
    return constrain(row - 2, 0, max(0, count - LIST_ROWS));
}

void restartTimer() {
    remaining = TIMERS[timer] * 60000UL;
    fade = 1.0f;
}

void loopUi() {
    enum { DRIVE, HELP, OPTIONS, LIST, SOUNDS, VOLUMES } screen = DRIVE;
    uint32_t drawnAt = 0, lastTick = millis(), overlayUntil = 0;
    int selected = 0, first = 0, listed = -1;
    const char* message = "";
    bool changed = false;
    AmbientFeeder ambient;
    bool fnHeld = false, fnAlone = false;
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
            Config::set("carHeatOn", int(drive->options.heating));
            drawNotice(drive->options.heating ? "Heating : On" : "Heating : Off", drive->options.heating);
            overlayUntil = millis() + 1000;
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
                    message = "Volumes back to default";
                    drawOptions(selected, message);
                    continue;
                }
                if (c == ';') selected = (selected + OPTION_ROWS - 1) % OPTION_ROWS;
                else if (c == '.') selected = (selected + 1) % OPTION_ROWS;
                else if (c != ',' && c != '/') continue;
                message = "";
                if (c == ',' || c == '/') {
                    if (changeOption(selected, c == '/' ? 1 : -1)) changed = changed || selected != 6;  // le vehicule change en roulant
                    else message = "Keep at least one road type";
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
                if (c != ';' && c != '.') continue;
                int rows[MAX_ROWS];
                first = constrain(first + (c == ';' ? -1 : 1), 0, max(0, listRows(rows) - LIST_ROWS));
                drawList(first);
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
                first = listStart();
                drawList(first);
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
                    const String text = "Next : " + String(CHANGES[weather]);
                    drawNotice(text.c_str(), true);
                    overlayUntil = millis() + 1000;
                    redraw = false;
                } else if (key == 'c') {
                    stepColor();
                    drawScreen();
                } else if (c == ';' || c == '.' || c == '-' || c == '=') {
                    handleCommonKey(c);  // dessine la barre de volume ou la luminosite
                    overlayUntil = millis() + 1000;
                    redraw = false;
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
            listed = drive->current();
            drawList(first);
        }
        if (screen == DRIVE) {
            if (overlayUntil && now >= overlayUntil) {
                overlayUntil = 0;
                drawScreen();
            }
            if (!overlayUntil && (redraw || now - drawnAt >= 70)) {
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
    drive = memory.get();
    drive->options = loadOptions();
    drive->begin(esp_random());
    timer = abs(Config::getInt("carTimer", 0)) % TIMER_COUNT;
    restartTimer();
    paused = stopRequested = false;
    wantTrip = wantSkip = false;
    wantWeather = -1;
    worst = 0;
    taskDone = false;
    drawScreen();
    const uint32_t gaps = out.getGaps();
    if (xTaskCreatePinnedToCore(audioTask, "car", 8192, nullptr, 2, nullptr, PRO_CPU_NUM) == pdPASS) {
        loopUi();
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
