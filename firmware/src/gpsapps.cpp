// Les applis du Cap LoRa : Radio Analyzer (radio lue dans lora.cpp) et, avec le seul GPS : GPS, Speedometer, GPS Track, Find Back,
// Geocaching, Zone Alert et Sun Clock. Le recepteur est lu dans gps.cpp.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <SD.h>
#include <sys/time.h>
#include <time.h>
#include <vector>

#include "apps.h"
#include "config.h"
#include "gps.h"
#include "lora.h"
#include "player.h"
#include "sonar.h"
#include "storage.h"
#include "widgets.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace {

using namespace Player;
using namespace Widgets;

constexpr char PLACES[] = ZAB_CONFIG "/zab-places.json";      // points de Find Back
constexpr char CACHES[] = ZAB_CONFIG "/zab-geocaches.json";  // points de Geocaching
constexpr char TRACKS[] = "/zab/tracks";
constexpr uint16_t FAINT = 0x3186;
constexpr float MOVING = 2.0f;  // km/h : en dessous, la vitesse et le cap ne sont que du bruit

// ---------------------------------------------------------------- commun

// Heure du satellite -> horloge du Cardputer, avec le fuseau choisi
void setClock() {
    static uint32_t done = 0;
    const Gps::Fix& f = Gps::fix();
    if (!f.utc || !f.valid || (done && millis() - done < 60000)) return;
    done = millis();
    const timeval now{time_t(f.utc), 0};
    settimeofday(&now, nullptr);
}

void useZone() {
    const String zone = Config::getString("timezone", "CET-1CEST,M3.5.0,M10.5.0/3");  // lu une fois
    setenv("TZ", zone.c_str(), 1);
    tzset();
}

// Aide jusqu'a Fn + Aa ou Del ; faux : Esc, on quitte l'appli
bool help(const char* const* lines, int count) {
    drawHelp(lines, count, 0);
    while (true) {
        Gps::update();
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return true;
        for (char c : keys.word) {
            if (isEscape(c)) return false;
            if (c == CardputerWifi::HELP_KEY) return true;
            scrollHelp(c);
        }
        delay(10);
    }
}

// Lit le module et dit s'il faut redessiner : nouvelle position, ou une demi-seconde ecoulee
bool refresh(uint32_t& drawnAt, uint32_t& seen) {
    Gps::update();
    setClock();
    const uint32_t updates = Gps::fix().updates;
    // Le module envoie plusieurs phrases par seconde : pas plus de quatre dessins par seconde
    if (drawnAt && (millis() - drawnAt < 250 || (updates == seen && millis() - drawnAt < 500))) return false;
    seen = updates;
    drawnAt = millis();
    return true;
}

// Ecran entier compose hors champ, par bandes au besoin : rien ne scintille
template <class Draw>
void page(const char* title, const String& right, Draw draw) {
    CardputerWifi::bufferedScreen([&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        drawHeader(title, right);
        draw(lcd, CardputerWifi::dx(), CardputerWifi::dy());
        lcd.setFont(&Fonts::small);
    });
}

// Tant qu'il n'y a pas de position
void waiting(lgfx::LovyanGFX& lcd, int x, int y) {
    lcd.setTextColor(WHITE);
    lcd.drawCentreString(tr(Gps::alive() || millis() < 3000 ? "Searching..." : "No GPS module"), x, y);
}

void big(lgfx::LovyanGFX& lcd, int centre, int y, const String& number, int cell, uint16_t ink) {
    const int width = number.length() * 7 * cell - cell;
    drawSmallDigits(lcd, centre - width / 2, y, number, cell, ink);
}

String distanceText(double metres) {
    if (metres < 1000) return String(int(metres + 0.5)) + " m";
    return String(metres / 1000, metres < 100000 ? 2 : 0) + " km";
}

const char* cardinal(double angle) {
    static const char* const NAMES[] = {N_("North"), N_("North-East"), N_("East"), N_("South-East"),
                                        N_("South"), N_("South-West"), N_("West"), N_("North-West")};
    return NAMES[int((angle + 22.5) / 45) % 8];
}

// ---------------------------------------------------------------- GPS

uint16_t systemColor(char system) {
    switch (system) {
        case 'P': return GREEN;
        case 'L': return CYAN;
        case 'B': return YELLOW;
        default: return color();
    }
}

void drawSky(lgfx::LovyanGFX& lcd, int cx, int cy, int r) {
    const Gps::Fix& f = Gps::fix();
    lcd.drawCircle(cx, cy, r, DARKGREY);
    lcd.drawCircle(cx, cy, r / 2, FAINT);
    lcd.drawFastHLine(cx - r, cy, 2 * r, FAINT);
    lcd.drawFastVLine(cx, cy - r, 2 * r, FAINT);
    lcd.fillRect(cx - 4, cy - r - 4, 9, 9, BLACK);
    lcd.setTextColor(WHITE);
    lcd.drawCentreString("N", cx, cy - r - 8);
    for (int i = 0; i < f.inView; i++) {
        const Gps::Sat& s = f.sats[i];
        const float d = r * (90 - min<int>(s.elevation, 90)) / 90.0f, a = s.azimuth * DEG_TO_RAD;
        const int x = cx + d * sinf(a), y = cy - d * cosf(a);
        if (s.snr) lcd.fillCircle(x, y, 3, systemColor(s.system));
        else lcd.drawCircle(x, y, 3, DARKGREY);
    }
}

// ---------------------------------------------------------------- places (Find Back)

struct Place {
    String name;
    double lat, lon;
};

std::vector<Place> loadPlaces(const char* path) {
    std::vector<Place> places;
    File file = SD.open(path);
    if (!file) return places;
    JsonDocument document;
    if (!deserializeJson(document, file)) {
        for (JsonObject o : document["places"].as<JsonArray>()) {
            places.push_back({o["name"].as<String>(), o["lat"] | 0.0, o["lon"] | 0.0});
        }
    }
    file.close();
    return places;
}

void savePlaces(const char* path, const std::vector<Place>& places) {
    JsonDocument document;
    JsonArray array = document["places"].to<JsonArray>();
    for (const Place& p : places) {
        JsonObject o = array.add<JsonObject>();
        o["name"] = p.name;
        o["lat"] = p.lat;
        o["lon"] = p.lon;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(path, FILE_WRITE);
    if (!file) return;
    serializeJson(document, file);
    file.close();
}

// Fleche vers un point. En marche elle est relative au cap suivi ; a l'arret, faute de boussole,
// elle est relative au nord, marque par un "N"
void drawGuide(lgfx::LovyanGFX& lcd, int ox, int oy, double lat, double lon) {
    const Gps::Fix& f = Gps::fix();
    if (!f.valid) {
        waiting(lcd, 120 + ox, 70 + oy);
        return;
    }
    const double metres = Gps::distance(f.lat, f.lon, lat, lon), to = Gps::bearing(f.lat, f.lon, lat, lon);
    const bool moving = f.speed > MOVING;
    const float a = (moving ? to - f.course : to) * DEG_TO_RAD;
    const int cx = 54 + ox, cy = 88 + oy;
    lcd.drawCircle(cx, cy, 40, FAINT);
    if (!moving) {
        lcd.setTextColor(DARKGREY);
        lcd.drawCentreString("N", cx, cy - 40);
    }
    auto px = [&](float d, float t) { return int(cx + d * sinf(a + t)); };
    auto py = [&](float d, float t) { return int(cy - d * cosf(a + t)); };
    const int tipX = px(30, 0), tipY = py(30, 0), tailX = px(11, PI), tailY = py(11, PI);
    lcd.fillTriangle(tipX, tipY, px(26, -2.5f), py(26, -2.5f), tailX, tailY, color());
    lcd.fillTriangle(tipX, tipY, tailX, tailY, px(26, 2.5f), py(26, 2.5f), color());

    // Metres jusqu'a 9999, puis kilometres
    const bool far = metres >= 10000;
    const String number = String(long(far ? metres / 1000 : metres + 0.5));
    const int cell = number.length() > 3 ? 4 : 5;
    big(lcd, 164 + ox, 58 + oy, number, cell, WHITE);
    lcd.setTextColor(DARKGREY);
    lcd.drawString(far ? "km" : "m", 220 + ox, 88 + oy);
    lcd.drawCentreString(tr(cardinal(to)), 164 + ox, 112 + oy);
}

// Saisie d'un nom court ; faux : abandon ("quit" : par Esc, on quitte l'appli)
bool typeText(const char* title, String& text, bool* quit = nullptr) {
    bool redraw = true;
    while (true) {
        Gps::update();
        if (redraw) {
            redraw = false;
            page(title, "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("NAME"), 12 + ox, 34 + oy);
                lcd.drawRoundRect(4 + ox, 56 + oy, 232, 28, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(text + "_", 12 + ox, 62 + oy);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.esc) {
            if (quit) *quit = true;
            return false;
        }
        if (keys.del) {
            if (!text.length()) return false;
            dropLast(text);
            redraw = true;
        }
        for (char c : keys.word) {
            if (c >= ' ' && !isEscape(c) && text.length() < 20) {
                text += c;
                redraw = true;
            }
        }
        if (keys.enter && text.length()) return true;
        delay(10);
    }
}

// ---------------------------------------------------------------- traces

constexpr int DRAWN = 200;  // points gardes pour le dessin
constexpr int PENDING = 10;  // points ecrits d'un coup sur la carte
constexpr char TAIL[] = "</trkseg></trk></gpx>\n";

struct Track {
    bool recording = false;
    String path, waiting;
    int held = 0, points = 0;
    double metres = 0, lat = 0, lon = 0;
    uint32_t startedAt = 0, keptAt = 0, seconds = 0;
    float shape[DRAWN][2];  // latitude et longitude, pour le dessin
    int shapeCount = 0, step = 1;

    // Ecrit les points en attente avant la fin du fichier, qui reste donc toujours lisible
    void flush() {
        if (!held) return;
        File file = SD.open(path, "r+");
        if (file) {
            file.seek(file.size() - strlen(TAIL));
            file.print(waiting);
            file.print(TAIL);
            file.close();
        }
        waiting = "";
        held = 0;
    }

    bool start() {
        const Gps::Fix& f = Gps::fix();
        SD.mkdir(ZAB_ROOT);
        SD.mkdir(TRACKS);
        char name[48];
        const time_t now = f.utc;
        tm when;
        localtime_r(&now, &when);
        strftime(name, sizeof(name), "/zab/tracks/track-%Y%m%d-%H%M%S.gpx", &when);
        path = name;
        File file = SD.open(path, FILE_WRITE);
        if (!file) return false;
        file.print("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                   "<gpx version=\"1.1\" creator=\"zab-os\" xmlns=\"http://www.topografix.com/GPX/1/1\">\n<trk><trkseg>\n");
        file.print(TAIL);
        file.close();
        waiting = "";
        held = points = shapeCount = 0;
        step = 1;
        metres = 0;
        seconds = 0;
        startedAt = millis();
        return recording = true;
    }

    void stop() {
        if (!recording) return;
        flush();
        recording = false;
    }

    // Un point tous les 5 metres, ou toutes les 30 secondes a l'arret
    void add() {
        const Gps::Fix& f = Gps::fix();
        if (!recording) return;
        seconds = (millis() - startedAt) / 1000;
        if (!f.valid || f.hdop > 5 || !f.utc) return;
        const double moved = points ? Gps::distance(lat, lon, f.lat, f.lon) : 0;
        if (points && moved < 5 && millis() - keptAt < 30000) return;
        if (moved >= 5) metres += moved;
        lat = f.lat;
        lon = f.lon;
        keptAt = millis();
        const time_t now = f.utc;
        tm when;
        gmtime_r(&now, &when);
        char stamp[24], text[128];
        strftime(stamp, sizeof(stamp), "%Y-%m-%dT%H:%M:%SZ", &when);
        snprintf(text, sizeof(text), "<trkpt lat=\"%.6f\" lon=\"%.6f\"><ele>%.1f</ele><time>%s</time></trkpt>\n",
                 f.lat, f.lon, f.altitude, stamp);
        waiting += text;
        if (++held >= PENDING) flush();
        // Le dessin : quand il est plein, on garde un point sur deux
        if (points++ % step == 0) {
            if (shapeCount == DRAWN) {
                for (int i = 0; i < DRAWN / 2; i++) {
                    shape[i][0] = shape[i * 2][0];
                    shape[i][1] = shape[i * 2][1];
                }
                shapeCount = DRAWN / 2;
                step *= 2;
            }
            shape[shapeCount][0] = f.lat;
            shape[shapeCount][1] = f.lon;
            shapeCount++;
        }
    }

    // Le parcours, ajuste a un cadre et sans le deformer
    void draw(lgfx::LovyanGFX& lcd, int x, int y, int w, int h) const {
        if (!shapeCount) return;
        float south = shape[0][0], north = south, west = shape[0][1], east = west;
        for (int i = 1; i < shapeCount; i++) {
            south = min(south, shape[i][0]);
            north = max(north, shape[i][0]);
            west = min(west, shape[i][1]);
            east = max(east, shape[i][1]);
        }
        const float squeeze = cosf(south * DEG_TO_RAD);  // un degre de longitude est plus court
        const float wide = max((east - west) * squeeze, 0.0005f), tall = max(north - south, 0.0005f);
        const float scale = min(w / wide, h / tall);
        auto px = [&](int i) { return int(x + w / 2 + ((shape[i][1] - (west + east) / 2) * squeeze) * scale); };
        auto py = [&](int i) { return int(y + h / 2 - (shape[i][0] - (south + north) / 2) * scale); };
        for (int i = 1; i < shapeCount; i++) lcd.drawLine(px(i - 1), py(i - 1), px(i), py(i), color());
        lcd.fillCircle(px(0), py(0), 3, GREEN);
        lcd.fillCircle(px(shapeCount - 1), py(shapeCount - 1), 3, WHITE);
    }
};

// ---------------------------------------------------------------- soleil

// Lever et coucher en heure universelle (secondes depuis 1970) ; faux aux poles, jour ou nuit sans fin
bool sunTimes(double lat, double lon, uint32_t utc, time_t& rise, time_t& set) {
    const double days = floor(utc / 86400.0 + lon / 360.0) - 10957.0;  // jours depuis le 1er janvier 2000
    const double noon = days - lon / 360.0;
    const double anomaly = fmod(357.5291 + 0.98560028 * noon, 360.0) * DEG_TO_RAD;
    const double centre = 1.9148 * sin(anomaly) + 0.02 * sin(2 * anomaly) + 0.0003 * sin(3 * anomaly);
    const double ecliptic = fmod(anomaly / DEG_TO_RAD + centre + 282.9372, 360.0) * DEG_TO_RAD;
    const double transit = noon + 0.0053 * sin(anomaly) - 0.0069 * sin(2 * ecliptic);
    const double declination = asin(sin(ecliptic) * sin(23.4397 * DEG_TO_RAD));
    const double hour = (sin(-0.833 * DEG_TO_RAD) - sin(lat * DEG_TO_RAD) * sin(declination)) /
                        (cos(lat * DEG_TO_RAD) * cos(declination));
    if (hour < -1 || hour > 1) return false;
    const double half = acos(hour) / (2 * PI);
    // le jour julien 2451545 est le 1er janvier 2000 a midi
    rise = time_t((transit - half + 10957.5) * 86400);
    set = time_t((transit + half + 10957.5) * 86400);
    return true;
}

String clockText(time_t when) {
    tm local;
    localtime_r(&when, &local);
    char text[8];
    strftime(text, sizeof(text), "%H:%M", &local);
    return text;
}

// ---------------------------------------------------------------- saisie de coordonnees

// Latitude et longitude ; vrai : valides par Entree
bool typeTarget(String* text, const char* const* lines, int count, bool& quit) {
    int field = 0;
    bool redraw = true;
    while (true) {
        Gps::update();
        if (redraw) {
            redraw = false;
            page("GEOCACHING", "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                for (int i = 0; i < 2; i++) {
                    const int y = 24 + i * 54 + oy;
                    lcd.setFont(&Fonts::small);
                    lcd.setTextColor(DARKGREY);
                    lcd.drawString(tr(i ? "Longitude" : "Latitude"), 12 + ox, y);
                    lcd.drawRoundRect(10 + ox, y + 18, 220, 28, 5, i == field ? color() : FAINT);
                    lcd.setFont(&Fonts::bold9);
                    lcd.setTextColor(WHITE);
                    lcd.drawString(text[i] + (i == field ? "_" : ""), 18 + ox, y + 23);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) {
            if (!text[field].length()) return false;
            text[field].remove(text[field].length() - 1);
            redraw = true;
        }
        if (keys.tab) {
            field = 1 - field;
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                quit = true;
                return false;
            }
            if (c == ';') field = 1 - field;
            else if (c == CardputerWifi::HELP_KEY) {
                if (!help(lines, count)) {
                    quit = true;
                    return false;
                }
            } else if ((isdigit((unsigned char)c) || (c == '.' && text[field].indexOf('.') < 0) ||
                        (c == '-' && !text[field].length())) && text[field].length() < 12) {
                text[field] += c;
            } else if (c == ',' && text[field].indexOf('.') < 0 && text[field].length()) {
                text[field] += '.';  // la virgule du clavier francais
            }
            redraw = true;
        }
        const bool filled = text[0].length() && text[1].length();
        if (keys.enter && filled && fabs(text[0].toDouble()) <= 90 && fabs(text[1].toDouble()) <= 180) return true;
        delay(10);
    }
}

// ---------------------------------------------------------------- les points de Geocaching

#define COUNT_OF(a) int(sizeof(a) / sizeof(a[0]))

constexpr int MAX_CACHES = 50, LISTED = 6, ROW = 18;

const char* const GEO_LINES[] = {"N : New spot", "L : List of spots", "I : Aerial photo", "Photo : ; . zoom", "Left / Right : Other spot",
                                 "Walking : arrow to follow", "Standing : N is north", "List : Enter guides you",
                                 "List : D delete", "List : R rename", "List : G coordinates", "Degrees : 48.85837",
                                 "South, West : minus -", "; or Tab : other field", "C : Change the color",
                                 "Del : Back"};

// Nouveau point : coordonnees puis nom. Del sur le nom vide revient aux coordonnees
bool addSpot(std::vector<Place>& spots, bool& quit) {
    if (int(spots.size()) >= MAX_CACHES) {
        CardputerWifi::showAndWait("List full", "Delete a spot first");
        return false;
    }
    String text[2];
    while (typeTarget(text, GEO_LINES, COUNT_OF(GEO_LINES), quit)) {
        String name = String(tr("Spot")) + " " + String(spots.size() + 1);
        if (typeText("NEW SPOT", name, &quit)) {
            spots.push_back({name, text[0].toDouble(), text[1].toDouble()});
            savePlaces(CACHES, spots);
            return true;
        }
        if (quit) break;
    }
    return false;
}

// Vrai : Entree confirme
bool confirmDelete(const String& name, bool& quit) {
    page("MY SPOTS", "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
        lcd.setFont(&Fonts::bold9);
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr("Delete ?"), 120 + ox, 46 + oy);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(color());
        lcd.drawCentreString(name, 120 + ox, 80 + oy);
    });
    while (true) {
        Gps::update();
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter) return true;
        if (keys.del) return false;
        for (char c : keys.word) {
            if (isEscape(c)) {
                quit = true;
                return false;
            }
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- la vue aerienne d'un point

// Photos de l'IGN (Geoplateforme, gratuit et sans cle), a la taille de l'ecran. Elles sont gardees
// sur la carte : une fois chargees, elles se consultent sans Wi-Fi
constexpr char PHOTOS[] = "/zab/geocaches";
constexpr int WIDTHS[] = {100, 500, 2000};  // metres couverts par la largeur de l'ecran
constexpr size_t MAX_PHOTO = 40000, BLANK_PHOTO = 1600;  // une image unie (hors couverture) pese tres peu
constexpr double METRES = 111320;  // un degre de latitude

// Le nom vient des coordonnees : un point deplace ne montre jamais l'ancienne photo
String photoPath(const Place& p, int zoom) {
    char path[64];
    snprintf(path, sizeof(path), "%s/%.5f_%.5f_%d.jpg", PHOTOS, p.lat, p.lon, WIDTHS[zoom]);
    return path;
}

void forgetPhotos(const Place& p) {
    for (int z = 0; z < 3; z++) SD.remove(photoPath(p, z));
}

// Vrai : une image JPEG non vide est sur la carte
bool fetchPhoto(const Place& p, int zoom) {
    const double w = WIDTHS[zoom], h = w * 135 / 240;
    const double dy = h / 2 / METRES, dx = w / 2 / (METRES * cos(p.lat * DEG_TO_RAD));
    char url[360];
    snprintf(url, sizeof(url),
             "https://data.geopf.fr/wms-r?SERVICE=WMS&VERSION=1.3.0&REQUEST=GetMap&LAYERS=ORTHOIMAGERY.ORTHOPHOTOS"
             "&STYLES=&CRS=EPSG:4326&BBOX=%.6f,%.6f,%.6f,%.6f&WIDTH=240&HEIGHT=135&FORMAT=image/jpeg",
             p.lat - dy, p.lon - dx, p.lat + dy, p.lon + dx);
    HTTPClient http;
    http.setTimeout(10000);
    if (!http.begin(url)) return false;
    bool ok = false;
    if (http.GET() == HTTP_CODE_OK) {
        const String path = photoPath(p, zoom);
        File file = SD.open(path, FILE_WRITE);
        if (file) {
            const int written = http.writeToStream(&file);
            file.close();
            file = SD.open(path);
            const bool jpeg = file && file.read() == 0xFF && file.read() == 0xD8;  // une erreur arrive en texte
            if (file) file.close();
            ok = jpeg && written > int(BLANK_PHOTO) && written < int(MAX_PHOTO);
            if (!ok) SD.remove(path);
        }
    }
    http.end();
    return ok;
}

// Charge les zooms qui manquent ; faux : pas de Wi-Fi
bool loadPhotos(const Place& p, const String& name) {
    bool missing = false;
    for (int z = 0; z < 3; z++) missing = missing || !SD.exists(photoPath(p, z));
    if (!missing) return true;
    if (!ensureWifi()) return false;
    page("GEOCACHING", "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
        lcd.setTextColor(WHITE);
        lcd.drawCentreString(tr("Loading the photo..."), 120 + ox, 58 + oy);
        lcd.setTextColor(color());
        lcd.drawCentreString(name, 120 + ox, 80 + oy);
    });
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(PHOTOS);
    for (int z = 0; z < 3; z++) {
        if (!SD.exists(photoPath(p, z))) fetchPhoto(p, z);
    }
    return true;
}

// Un texte sur fond noir, lisible sur n'importe quelle photo
void tag(lgfx::LovyanGFX& lcd, const String& text, int x, int y, bool right) {
    const int w = lcd.textWidth(text) + 6;
    lcd.fillRect(right ? x - w + 3 : x - 3, y - 1, w, 17, BLACK);
    lcd.setTextColor(WHITE);
    if (right) lcd.drawRightString(text, x, y);
    else lcd.drawString(text, x, y);
}

void showPhoto(const Place& p, bool& quit) {
    if (!loadPhotos(p, p.name)) return;
    uint8_t* image = static_cast<uint8_t*>(malloc(MAX_PHOTO));  // lue une fois : pas la carte a chaque dessin
    if (!image) return;
    int zoom = 1, loaded = -1;
    size_t size = 0;
    String drawn;
    uint32_t checkedAt = 0;
    while (!quit) {
        Gps::update();
        if (loaded != zoom) {
            File file = SD.open(photoPath(p, zoom));
            size = file ? file.read(image, MAX_PHOTO) : 0;
            if (file) file.close();
            loaded = zoom;
            drawn = "";
            checkedAt = 0;
        }
        if (!checkedAt || millis() - checkedAt >= 1000) {
            checkedAt = millis();
            const Gps::Fix& f = Gps::fix();
            int x = -100, y = -100;  // ma place sur l'image
            String distance;
            if (f.valid) {
                const double scale = 240.0 / WIDTHS[zoom];
                x = 120 + int((f.lon - p.lon) * METRES * cos(p.lat * DEG_TO_RAD) * scale);
                y = 67 - int((f.lat - p.lat) * METRES * scale);
                distance = distanceText(Gps::distance(f.lat, f.lon, p.lat, p.lon));
            }
            // Ne redessiner que si quelque chose a bouge : decoder l'image prend du temps
            const String state = String(x) + " " + String(y) + " " + distance + " " + String(zoom);
            if (state != drawn) {
                drawn = state;
                CardputerWifi::bufferedScreen([&]() {
                    auto& lcd = CardputerWifi::gfx();
                    const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
                    lcd.fillScreen(BLACK);
                    if (size) {
                        lcd.drawJpg(image, size, ox, oy);
                        lcd.drawCircle(120 + ox, 67 + oy, 8, BLACK);
                        lcd.drawCircle(120 + ox, 67 + oy, 7, color());
                        lcd.drawCircle(120 + ox, 67 + oy, 6, color());
                        lcd.drawCircle(120 + ox, 67 + oy, 5, BLACK);
                        lcd.fillCircle(120 + ox, 67 + oy, 2, color());
                        if (x >= 0 && x < 240 && y >= 0 && y < 135) {
                            lcd.fillCircle(x + ox, y + oy, 5, BLACK);
                            lcd.fillCircle(x + ox, y + oy, 4, CYAN);
                        }
                        tag(lcd, "IGN", 236 + ox, 118 + oy, true);
                    } else {
                        lcd.setTextColor(WHITE);
                        lcd.drawCentreString(tr("No photo here"), 120 + ox, 60 + oy);
                    }
                    String name = p.name;
                    while (lcd.textWidth(name) > 160) dropLast(name);
                    tag(lcd, name, 4 + ox, 2 + oy, false);
                    tag(lcd, distanceText(WIDTHS[zoom]), 236 + ox, 2 + oy, true);
                    if (distance.length()) tag(lcd, distance, 4 + ox, 118 + oy, false);
                });
            }
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == ';') zoom = max(0, zoom - 1);
            else if (c == '.') zoom = min(2, zoom + 1);
            else if (c == CardputerWifi::HELP_KEY) {
                quit = !help(GEO_LINES, COUNT_OF(GEO_LINES));
                drawn = "";
                checkedAt = 0;
            }
        }
        delay(10);
    }
    free(image);
}

// La liste ; "shown" : le point guide au retour
void spotList(std::vector<Place>& spots, int& shown, bool& quit) {
    int selected = shown, first = 0;
    uint32_t drawnAt = 0, seen = 0;
    while (!quit) {
        const int count = spots.size();
        selected = max(0, min(selected, count - 1));
        first = max(0, max(min(first, selected), selected - LISTED + 1));
        if (refresh(drawnAt, seen)) {  // les distances suivent la position
            const Gps::Fix& f = Gps::fix();
            page("MY SPOTS", count ? String(count) : String(), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                if (!count) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(tr("No spot yet"), 120 + ox, 66 + oy);
                }
                for (int row = 0; row < LISTED && first + row < count; row++) {
                    const int i = first + row, y = 24 + row * ROW;
                    if (i == selected) lcd.fillRect(4 + ox, y + oy, 232, 17, color());
                    lcd.setTextColor(i == selected ? BLACK : WHITE);
                    String name = spots[i].name;
                    while (lcd.textWidth(name) > 144) dropLast(name);
                    lcd.drawString(name, 10 + ox, y + 1 + oy);
                    if (f.valid) {
                        lcd.drawRightString(distanceText(Gps::distance(f.lat, f.lon, spots[i].lat, spots[i].lon)),
                                            230 + ox, y + 1 + oy);
                    }
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) return;
        if (keys.enter && count) {
            shown = selected;
            return;
        }
        for (char c : keys.word) {
            if (isEscape(c)) {
                quit = true;
                break;
            }
            if ((c == ';' || c == '.') && count) {
                selected = (selected + (c == ';' ? count - 1 : 1)) % count;
            } else if (c == 'n' || c == 'N') {
                if (addSpot(spots, quit)) selected = shown = spots.size() - 1;
            } else if ((c == 'd' || c == 'D') && count) {
                if (confirmDelete(spots[selected].name, quit)) {
                    forgetPhotos(spots[selected]);
                    spots.erase(spots.begin() + selected);
                    if (shown > selected) shown--;
                    savePlaces(CACHES, spots);
                }
            } else if ((c == 'r' || c == 'R') && count) {
                String name = spots[selected].name;
                if (typeText("RENAME", name, &quit)) {
                    spots[selected].name = name;
                    savePlaces(CACHES, spots);
                }
            } else if ((c == 'g' || c == 'G') && count) {
                String text[2] = {String(spots[selected].lat, 5), String(spots[selected].lon, 5)};
                if (typeTarget(text, GEO_LINES, COUNT_OF(GEO_LINES), quit)) {
                    forgetPhotos(spots[selected]);
                    spots[selected].lat = text[0].toDouble();
                    spots[selected].lon = text[1].toDouble();
                    savePlaces(CACHES, spots);
                }
            } else if ((c == 'i' || c == 'I') && count) {
                showPhoto(spots[selected], quit);
            } else if (c == CardputerWifi::HELP_KEY) {
                quit = !help(GEO_LINES, COUNT_OF(GEO_LINES));
            }
            drawnAt = 0;
            break;  // l'ecran a pu changer : les autres touches ne valent plus
        }
        delay(10);
    }
}


}  // namespace

// ================================================================= les applis

void runGps() {
    static const char* const LINES[] = {"Green : GPS", "Cyan : GLONASS", "Yellow : BeiDou", "Ring : not received",
                                        "C : Change the color", "Del : Back"};
    openApp();
    useZone();
    Gps::begin();
    const uint32_t openedAt = millis();
    uint32_t drawnAt = 0, seen = 0;
    while (true) {
        if (refresh(drawnAt, seen)) {
            const Gps::Fix& f = Gps::fix();
            page("GPS", String(f.used) + " / " + String(f.inView), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                drawSky(lcd, 56 + ox, 80 + oy, 48);
                if (!f.valid) {
                    waiting(lcd, 174 + ox, 62 + oy);
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(hms((millis() - openedAt) / 1000).substring(3), 174 + ox, 86 + oy);
                    return;
                }
                const char* const labels[] = {"LAT", "LON", "ALT", "PREC"};
                const String values[] = {String(f.lat, 5), String(f.lon, 5), String(int(f.altitude)) + " m",
                                         String(int(f.hdop * 3 + 0.5f)) + " m"};  // hdop x 3 m : ordre de grandeur
                for (int i = 0; i < 4; i++) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawString(tr(labels[i]), 114 + ox, 28 + i * 26 + oy);
                    lcd.setTextColor(WHITE);
                    lcd.drawRightString(values[i], 236 + ox, 28 + i * 26 + oy);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    Gps::end();
}

void runSpeedometer() {
    static const char* const LINES[] = {"R : Reset the trip", "Average : while moving", "C : Change the color",
                                        "Del : Back"};
    openApp();
    useZone();
    Gps::begin();
    double metres = 0, lat = 0, lon = 0;
    float top = 0;
    uint32_t movingMs = 0, tickAt = millis(), drawnAt = 0, seen = 0, counted = 0;
    bool anchored = false;
    while (true) {
        const bool draw = refresh(drawnAt, seen);
        const Gps::Fix& f = Gps::fix();
        const bool moving = f.valid && f.speed > MOVING;
        const uint32_t now = millis();
        if (moving) movingMs += now - tickAt;
        tickAt = now;
        if (f.valid && f.updates != counted) {
            counted = f.updates;
            if (moving && anchored) metres += Gps::distance(lat, lon, f.lat, f.lon);
            if (moving) top = max(top, f.speed);
            lat = f.lat;
            lon = f.lon;
            anchored = true;
        }
        if (draw) {
            page("SPEEDOMETER", distanceText(metres), [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                if (!f.valid) waiting(lcd, 120 + ox, 52 + oy);
                else {
                    big(lcd, 106 + ox, 27 + oy, String(moving ? int(f.speed + 0.5f) : 0), 7, color());
                    lcd.setTextColor(DARKGREY);
                    lcd.drawString("km/h", 184 + ox, 75 + oy);
                }
                const char* const labels[] = {"TIME", "AVG", "MAX"};
                const int x[] = {50, 142, 206};
                const float average = movingMs > 5000 ? metres / (movingMs / 1000.0) * 3.6 : 0;
                const String values[] = {hms(movingMs / 1000), String(int(average + 0.5f)), String(int(top + 0.5f))};
                for (int i = 0; i < 3; i++) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawCentreString(tr(labels[i]), x[i] + ox, 96 + oy);
                    lcd.setFont(&Fonts::bold9);
                    lcd.setTextColor(WHITE);
                    lcd.drawCentreString(values[i], x[i] + ox, 113 + oy);
                    lcd.setFont(&Fonts::small);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == 'r' || c == 'R') metres = 0, movingMs = 0, top = 0, drawnAt = 0;
            else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    Gps::end();
}

void runGpsTrack() {
    static const char* const LINES[] = {"Enter : Start or stop", "A point every 5 m", "Files : /zab/tracks",
                                        "Format : GPX", "Leaving stops it", "C : Change the color", "Del : Back"};
    openApp();
    useZone();
    Gps::begin();
    static Track track;  // trop grand pour la pile
    track = Track();
    uint32_t drawnAt = 0, seen = 0;
    while (true) {
        const bool draw = refresh(drawnAt, seen);
        track.add();
        const Gps::Fix& f = Gps::fix();
        if (draw) {
            page("GPS TRACK", track.recording ? "REC" : "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                if (track.recording) lcd.fillCircle(140 + ox, 10 + oy, 4, RED);
                if (track.shapeCount) track.draw(lcd, 8 + ox, 30 + oy, 108, 96);
                else if (!f.valid) waiting(lcd, 62 + ox, 70 + oy);
                else lcd.drawCircle(62 + ox, 78 + oy, 12, color()), lcd.fillCircle(62 + ox, 78 + oy, 6, color());
                const char* const labels[] = {"DISTANCE", "TIME", "POINTS"};
                const String values[] = {distanceText(track.metres), hms(track.seconds), String(track.points)};
                for (int i = 0; i < 3; i++) {
                    lcd.setTextColor(DARKGREY);
                    lcd.drawRightString(tr(labels[i]), 232 + ox, 24 + i * 36 + oy);
                    lcd.setFont(&Fonts::bold9);
                    lcd.setTextColor(WHITE);
                    lcd.drawRightString(values[i], 232 + ox, 41 + i * 36 + oy);
                    lcd.setFont(&Fonts::small);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter) {
            if (track.recording) track.stop();
            else if (f.valid && f.utc && !track.start()) CardputerWifi::showAndWait("SD card", "Cannot write");
            drawnAt = 0;
        }
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    track.stop();
    Gps::end();
}

void runFindBack() {
    static const char* const LINES[] = {"Enter : Save this spot", "Left / Right : Other spot", "D : Delete the spot",
                                        "Walking : arrow to follow", "Standing : N is north",
                                        "C : Change the color", "Del : Back"};
    openApp();
    useZone();
    Gps::begin();
    std::vector<Place> places = loadPlaces(PLACES);
#if ZAB_CAPTURE
    if (places.empty()) places.push_back({"Car", 48.8530, 2.3499});  // proche de la position simulee
#endif
    int shown = max(0, int(places.size()) - 1);
    uint32_t drawnAt = 0, seen = 0;
    while (true) {
        const int count = places.size();
        if (refresh(drawnAt, seen)) {
            page("FIND BACK", count ? String(shown + 1) + " / " + String(count) : String(),
                 [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                     if (!count) {
                         if (!Gps::fix().valid) waiting(lcd, 120 + ox, 66 + oy);
                         else lcd.setTextColor(DARKGREY), lcd.drawCentreString(tr("No spot yet"), 120 + ox, 66 + oy);
                         return;
                     }
                     lcd.setFont(&Fonts::bold9);
                     lcd.setTextColor(WHITE);
                     lcd.drawCentreString(places[shown].name, 120 + ox, 23 + oy);
                     lcd.setFont(&Fonts::small);
                     drawGuide(lcd, ox, oy, places[shown].lat, places[shown].lon);
                 });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter && Gps::fix().valid && count < 10) {
            const Place here{"", Gps::fix().lat, Gps::fix().lon};  // la position au moment de l'appui
            String name = String(tr("Spot")) + " " + String(count + 1);
            if (typeText("NEW SPOT", name)) {
                places.push_back({name, here.lat, here.lon});
                shown = places.size() - 1;
                savePlaces(PLACES, places);
            }
            drawnAt = 0;
        }
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if ((c == ',' || c == '/') && count) shown = (shown + (c == '/' ? 1 : count - 1)) % count, drawnAt = 0;
            else if ((c == 'd' || c == 'D') && count) {
                places.erase(places.begin() + shown);
                shown = max(0, min(shown, int(places.size()) - 1));
                savePlaces(PLACES, places);
                drawnAt = 0;
                break;
            } else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    Gps::end();
}

void runGeocaching() {
    openApp();
    useZone();
    Gps::begin();
    std::vector<Place> spots = loadPlaces(CACHES);
    int shown = max(0, min(Config::getInt("geoshown", 0), int(spots.size()) - 1)), kept = shown;
    bool quit = false;
#if ZAB_CAPTURE
    // Une geocache factice, proche de la position simulee (Gps::fix(), voir gps.cpp) : fleche et
    // distance s'affichent sans passer par la saisie au clavier
    if (spots.empty()) spots.push_back({"Treasure", 48.8606, 2.3376});  // Tour Eiffel
#else
    if (spots.empty() && !addSpot(spots, quit)) quit = true;
#endif
    uint32_t drawnAt = 0, seen = 0;
    while (!quit) {
        const int count = spots.size();
        shown = max(0, min(shown, count - 1));
        if (refresh(drawnAt, seen)) {
            page("GEOCACHING", count ? String(shown + 1) + " / " + String(count) : String(),
                 [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                     if (!count) {
                         lcd.setTextColor(DARKGREY);
                         lcd.drawCentreString(tr("No spot yet"), 120 + ox, 66 + oy);
                         return;
                     }
                     lcd.setFont(&Fonts::bold9);
                     lcd.setTextColor(WHITE);
                     lcd.drawCentreString(spots[shown].name, 120 + ox, 23 + oy);
                     lcd.setFont(&Fonts::small);
                     drawGuide(lcd, ox, oy, spots[shown].lat, spots[shown].lon);
                 });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if ((c == ',' || c == '/') && count) shown = (shown + (c == '/' ? 1 : count - 1)) % count;
            else if (c == 'n' || c == 'N') {
                if (addSpot(spots, quit)) shown = spots.size() - 1;
            } else if (c == 'l' || c == 'L') spotList(spots, shown, quit);
            else if ((c == 'i' || c == 'I') && count) showPhoto(spots[shown], quit);
            else if (c == 'c' || c == 'C') stepColor();
            else if (c == CardputerWifi::HELP_KEY) quit = !help(GEO_LINES, COUNT_OF(GEO_LINES));
            drawnAt = 0;
            break;
        }
        delay(10);
    }
    if (shown != kept) Config::set("geoshown", shown);  // on repart du meme point
    Gps::end();
}

void runZoneAlert() {
    static const char* const LINES[] = {"Enter : Arm or stop", "Left / Right : Radius", "Centre : where you arm it",
                                        "Fn + Up / Down, - / + : Volume",
                                        "Stay in this app", "C : Change the color", "Del : Back"};
    static const int RADII[] = {50, 100, 200, 500, 1000, 2000};
    openApp();
    useZone();
    Gps::begin();
    int radius = constrain(Config::getInt("zoneradius", 2), 0, 5), outside = 0;
    bool armed = false;
    double lat = 0, lon = 0;
    uint32_t drawnAt = 0, seen = 0, rangAt = 0, counted = 0;
    while (true) {
        const bool draw = refresh(drawnAt, seen);
        const Gps::Fix& f = Gps::fix();
        const double away = armed && f.valid ? Gps::distance(lat, lon, f.lat, f.lon) : 0;
        if (armed && f.valid && f.updates != counted) {  // trois points de suite : pas un saut du GPS
            counted = f.updates;
            outside = away > RADII[radius] && f.hdop < 5 ? outside + 1 : 0;
        }
        const bool alarm = armed && outside >= 3;
        if (alarm && millis() - rangAt > 5000) {
            rangAt = millis();
            CardputerWifi::wakeScreen();
            Sonar::play();
        }
        if (draw) {
            page("ZONE ALERT", armed ? "Armed" : "", [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                const uint16_t ink = alarm ? RED : color();
                const int cx = 60 + ox, cy = 78 + oy;
                lcd.drawCircle(cx, cy, 46, ink);
                lcd.drawCircle(cx, cy, 45, ink);
                lcd.fillCircle(cx, cy, 3, WHITE);
                if (armed && f.valid) {  // ma place par rapport au centre, ramenee au bord au-dela
                    const float a = Gps::bearing(lat, lon, f.lat, f.lon) * DEG_TO_RAD;
                    const float d = min(46.0 * away / RADII[radius], 54.0);
                    lcd.fillCircle(cx + d * sinf(a), cy - d * cosf(a), 4, alarm ? RED : GREEN);
                }
                lcd.setTextColor(DARKGREY);
                lcd.drawCentreString(tr("RADIUS"), 176 + ox, 30 + oy);
                big(lcd, 170 + ox, 48 + oy, String(RADII[radius]), 4, WHITE);
                lcd.drawString("m", 222 + ox, 70 + oy);
                if (!f.valid) waiting(lcd, 176 + ox, 108 + oy);
                else if (armed) {
                    lcd.setTextColor(alarm ? RED : GREEN);
                    lcd.drawCentreString(distanceText(away), 176 + ox, 108 + oy);
                }
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter) {
            if (armed) armed = false, Sonar::stop();
            else if (f.valid) armed = true, lat = f.lat, lon = f.lon;
            outside = 0;
            drawnAt = 0;
        }
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == ',' || c == '/') {
                radius = constrain(radius + (c == '/' ? 1 : -1), 0, 5);
                Config::set("zoneradius", radius);
                outside = 0;
                drawnAt = 0;
            } else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    Sonar::stop();
    Gps::end();
}

void runSunClock() {
    static const char* const LINES[] = {"Time : from satellites", "Sunrise and sunset : here",
                                        "Time zone : as in Alarm", "C : Change the color", "Del : Back"};
    openApp();
    useZone();
    Gps::begin();
    uint32_t drawnAt = 0, seen = 0;
    while (true) {
        if (refresh(drawnAt, seen)) {
            const Gps::Fix& f = Gps::fix();
            const time_t now = time(nullptr);
            tm local;
            localtime_r(&now, &local);
            const bool known = local.tm_year > 120;  // heure deja recue, des satellites ou d'Internet
            page("SUN CLOCK", known ? I18n::dateText(local.tm_wday, local.tm_mday, local.tm_mon) : String(),
                 [&](lgfx::LovyanGFX& lcd, int ox, int oy) {
                     time_t rise = 0, set = 0;
                     const bool sun = f.valid && f.utc && sunTimes(f.lat, f.lon, f.utc, rise, set);
                     if (known) {
                         char text[8];
                         strftime(text, sizeof(text), "%H %M", &local);
                         big(lcd, 120 + ox, 24 + oy, text, 5, WHITE);
                         lcd.fillRect(118 + ox, 34 + oy, 4, 4, WHITE);
                         lcd.fillRect(118 + ox, 54 + oy, 4, 4, WHITE);
                     }
                     if (!sun) {
                         if (!f.valid) waiting(lcd, 120 + ox, 96 + oy);
                         return;
                     }
                     for (int a = 0; a <= 180; a += 2) {
                         lcd.drawPixel(120 - 92 * cosf(a * DEG_TO_RAD) + ox, 116 - 40 * sinf(a * DEG_TO_RAD) + oy, DARKGREY);
                     }
                     lcd.drawFastHLine(16 + ox, 116 + oy, 208, FAINT);
                     const float part = float(double(now - rise) / double(set - rise));
                     if (part >= 0 && part <= 1) {  // de nuit, pas de soleil sur l'arc
                         lcd.fillCircle(120 - 92 * cosf(part * PI) + ox, 116 - 40 * sinf(part * PI) + oy, 6, YELLOW);
                     }
                     lcd.setTextColor(DARKGREY);
                     lcd.drawString(clockText(rise), 8 + ox, 119 + oy);
                     lcd.drawRightString(clockText(set), 232 + ox, 119 + oy);
                 });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == 'c' || c == 'C') stepColor(), drawnAt = 0;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), drawnAt = 0;
        }
        if (quit) break;
        delay(10);
    }
    Gps::end();
}

// ================================================================= l'analyseur radio

namespace {

constexpr int COLUMNS = 112, ROWS_KEPT = 37;
constexpr float BAND_FROM = 863.0f, BAND_TO = 870.0f;

// Force d'un signal en couleur, du bleu nuit (bruit) au rouge (fort)
uint16_t heat(int dbm) {
    static const uint8_t STOPS[][3] = {{0, 0, 40}, {0, 60, 200}, {0, 220, 120}, {255, 230, 0}, {255, 40, 40}};
    const float t = constrain((dbm + 112) / 60.0f, 0.0f, 0.999f) * 4;
    const int i = int(t);
    const float part = t - i;
    auto mix = [&](int k) { return uint8_t(STOPS[i][k] + (STOPS[i + 1][k] - STOPS[i][k]) * part); };
    return M5Cardputer.Display.color565(mix(0), mix(1), mix(2));
}

// Le dessin se fait comme au sonometre : directement a l'ecran, et seulement ce qui change. Chaque barre
// est redessinee des sa frequence mesuree, sans attendre la fin du balayage.
constexpr int LEFT = 8, TOP = 42, BOTTOM = 116, TALL = BOTTOM - TOP;

int barHeight(float dbm) { return int((constrain(dbm, -120.0f, -40.0f) + 120) / 80 * TALL); }

// Une colonne du spectre, envoyee d'un bloc : chaque point n'est ecrit qu'une fois, donc sans scintillement
void paintColumn(int i, int tall, int peak, bool cursor) {
    static uint16_t pixels[TALL];
    const uint16_t ink = color();
    for (int y = 0; y < TALL; y++) {
        const int above = TALL - y;  // hauteur de ce point au-dessus du bas
        uint16_t c = BLACK;
        if (above <= tall) c = ink;
        if (above <= peak && above > peak - 2) c = WHITE;
        if (cursor && y % 4 < 2) c = DARKGREY;
        pixels[y] = c;
    }
    M5Cardputer.Display.pushImage(LEFT + i * 2, TOP, 1, TALL, reinterpret_cast<const lgfx::rgb565_t*>(pixels));
}

}  // namespace

void runRadioAnalyzer() {
    static const char* const LINES[] = {"Listening only", "Enter : Spectrum / history", "Left / Right : Cursor",
                                        "P : Follow the strongest", "Near 0 : strong signal",
                                        "C : Change the color", "Del : Back"};
    openApp();
    if (!Lora::begin()) {
        Lora::end();
        CardputerWifi::showAndWait("RADIO ANALYZER", "No radio module");
        return;
    }
    auto& lcd = M5Cardputer.Display;
    static float level[COLUMNS], held[COLUMNS];  // la derniere mesure, et le maximum qui redescend lentement
    for (int i = 0; i < COLUMNS; i++) level[i] = held[i] = -130;
    M5Canvas history(&lcd);  // la cascade : une ligne de plus par balayage, l'image glisse vers le bas
    history.setColorDepth(8);
    const bool canFall = history.createSprite(COLUMNS * 2, ROWS_KEPT * 2) != nullptr;
    if (canFall) history.fillScreen(BLACK);
    bool falls = false, follow = true, redraw = true;
    int cursor = 0, next = 0;
    uint32_t labelAt = 0;

    auto column = [&](int i) { paintColumn(i, barHeight(level[i]), barHeight(held[i]), i == cursor); };
    auto mark = [&]() {  // le trait sous le graphique, plus clair sous le curseur
        lcd.drawFastHLine(LEFT, BOTTOM + 1, COLUMNS * 2, FAINT);
        lcd.fillRect(LEFT + cursor * 2 - 1, BOTTOM + 1, 3, 1, WHITE);
    };
    auto moveCursor = [&](int to) {
        const int from = cursor;
        cursor = to;
        if (!falls) column(from), column(to);
        mark();
        labelAt = 0;
    };

    while (true) {
        if (redraw) {
            redraw = false;
            page("RADIO ANALYZER", "", [&](lgfx::LovyanGFX& g, int ox, int oy) {
                g.setTextColor(DARKGREY);
                g.drawString("863", LEFT + ox, 119 + oy);
                g.drawCentreString("866.5", 120 + ox, 119 + oy);
                g.drawRightString("870", 232 + ox, 119 + oy);
            });
            if (falls) history.pushSprite(LEFT, TOP);
            else for (int i = 0; i < COLUMNS; i++) column(i);
            mark();
            labelAt = 0;
        }

        level[next] = -float(Lora::measure(BAND_FROM + (BAND_TO - BAND_FROM) * next / (COLUMNS - 1)));
        held[next] = max(held[next] - 1.0f, level[next]);  // 1 dB de moins par balayage
        if (!falls) column(next);
        if (++next == COLUMNS) {
            next = 0;
            if (canFall) {
                history.scroll(0, 2);
                for (int i = 0; i < COLUMNS; i++) history.fillRect(i * 2, 0, 2, 2, heat(int(level[i])));
                if (falls) history.pushSprite(LEFT, TOP);
            }
            if (follow) {
                int strongest = 0;
                for (int i = 1; i < COLUMNS; i++) {
                    if (held[i] > held[strongest]) strongest = i;
                }
                if (strongest != cursor) moveCursor(strongest);
            }
        }
        if (millis() - labelAt >= 200) {  // les chiffres restent lisibles : cinq fois par seconde au plus
            labelAt = millis();
            const float at = BAND_FROM + (BAND_TO - BAND_FROM) * cursor / (COLUMNS - 1);
            CardputerWifi::buffered(0, 22, 240, TOP - 22, [&]() {
                auto& g = CardputerWifi::gfx();
                const int oy = CardputerWifi::dy();
                g.fillRect(0, 22 + oy, 240, TOP - 22, BLACK);
                g.setTextColor(WHITE);
                g.drawString(String(at, 2) + " MHz", LEFT, 24 + oy);
                g.setTextColor(color());
                g.drawRightString(String(int(held[cursor])) + " dBm", 232, 24 + oy);
            });
        }

        if (next % 8) continue;  // lire le clavier prend du temps : toutes les huit mesures suffit
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.del) break;
        bool quit = false;
        if (keys.enter && canFall) falls = !falls, redraw = true;
        for (char c : keys.word) {
            if (isEscape(c)) quit = true;
            else if (c == ',' || c == '/') follow = false, moveCursor(constrain(cursor + (c == '/' ? 1 : -1), 0, COLUMNS - 1));
            else if (c == 'p' || c == 'P') follow = true;
            else if (c == 'c' || c == 'C') stepColor(), redraw = true;
            else if (c == CardputerWifi::HELP_KEY) quit = !help(LINES, COUNT_OF(LINES)), redraw = true;
        }
        if (quit) break;
    }
    history.deleteSprite();
    Lora::end();
}
