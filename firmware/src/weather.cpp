// Meteo d'une ville, par open-meteo.com (gratuit, sans cle). La ville est choisie
// par l'utilisateur, puis retenue.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <ArduinoJson.h>
#include <CardputerWifiUI.h>
#include <HTTPClient.h>
#include <SD.h>
#include <WiFi.h>
#include <vector>

#include "apps.h"
#include "config.h"
#include "player.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int DAYS = 3;  // jours suivants affiches
constexpr uint32_t REFRESH_MS = 15 * 60 * 1000;

struct City {
    String name, latitude, longitude;
};

struct Day {
    String name;
    int code = 0, low = 0, high = 0, rain = 0;
};

struct Forecast {
    bool valid = false;
    float temperature = 0, feels = 0, wind = 0;
    int humidity = 0, code = 0;
    Day today, next[DAYS];
};

// Familles des codes meteo de l'OMM
enum class Sky { Clear, Partly, Cloudy, Fog, Drizzle, Rain, Snow, Storm };

Sky skyOf(int code) {
    if (code == 0) return Sky::Clear;
    if (code <= 2) return Sky::Partly;
    if (code == 3) return Sky::Cloudy;
    if (code <= 48) return Sky::Fog;
    if (code <= 57) return Sky::Drizzle;
    if (code <= 67 || (code >= 80 && code <= 82)) return Sky::Rain;
    if (code <= 86) return Sky::Snow;
    return Sky::Storm;
}

const char* skyName(int code) {
    static const char* const NAMES[] = {N_("Clear"),   N_("Partly cloudy"), N_("Cloudy"), N_("Fog"),
                                        N_("Drizzle"), N_("Rain"),          N_("Snow"),   N_("Storm")};
    return NAMES[int(skyOf(code))];
}

// ---------------------------------------------------------------- reseau

String encoded(const String& text) {
    String out;
    for (const char* p = text.c_str(); *p; p++) {
        if (isalnum((unsigned char)*p)) {
            out += *p;
        } else {
            char code[4];
            snprintf(code, sizeof(code), "%%%02X", (unsigned char)*p);
            out += code;
        }
    }
    return out;
}

bool download(const String& url, JsonDocument& document) {
    HTTPClient http;
    http.setConnectTimeout(6000);
    http.setTimeout(8000);
    if (!http.begin(url)) return false;
    const bool ok = http.GET() == HTTP_CODE_OK && !deserializeJson(document, http.getString());
    http.end();
    return ok;
}

// Jour de la semaine d'une date "AAAA-MM-JJ"
String weekday(const String& date) {
    static const int MONTH_SHIFT[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int year = date.substring(0, 4).toInt();
    const int month = constrain(date.substring(5, 7).toInt(), 1, 12);
    const int day = date.substring(8, 10).toInt();
    if (month < 3) year--;
    return I18n::weekday((year + year / 4 - year / 100 + year / 400 + MONTH_SHIFT[month - 1] + day) % 7);
}

Forecast fetch(const City& city) {
    Forecast forecast;
    JsonDocument document;
    const String url =
        "http://api.open-meteo.com/v1/forecast?latitude=" + city.latitude +
        "&longitude=" + city.longitude +
        "&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,"
        "wind_speed_10m&daily=weather_code,temperature_2m_max,temperature_2m_min,"
        "precipitation_probability_max&timezone=auto&forecast_days=" + String(DAYS + 1);
    if (!download(url, document) || !document["current"].is<JsonObject>()) return forecast;

    JsonObject now = document["current"], daily = document["daily"];
    forecast.temperature = now["temperature_2m"];
    forecast.feels = now["apparent_temperature"];
    forecast.wind = now["wind_speed_10m"];
    forecast.humidity = now["relative_humidity_2m"];
    forecast.code = now["weather_code"];
    for (int i = 0; i <= DAYS; i++) {
        Day& day = i ? forecast.next[i - 1] : forecast.today;
        day.name = weekday(daily["time"][i] | "2000-01-01");
        day.code = daily["weather_code"][i];
        day.low = lroundf(daily["temperature_2m_min"][i].as<float>());
        day.high = lroundf(daily["temperature_2m_max"][i].as<float>());
        day.rain = daily["precipitation_probability_max"][i];
    }
    forecast.valid = true;
    return forecast;
}

// ---------------------------------------------------------------- choix de la ville

// Saisie d'un nom ; chaine vide si abandon
String askCity() {
    String name;
    bool redraw = true;
    while (true) {
        if (redraw) {
            redraw = false;
            CardputerWifi::buffered(0, 0, 240, 135, [&]() {
                auto& lcd = CardputerWifi::gfx();
                const int y = CardputerWifi::dy();
                lcd.fillRect(0, y, 240, 135, BLACK);
                lcd.setTextColor(color());
                lcd.drawString(tr("WEATHER"), 8, 2 + y);
                lcd.drawFastHLine(0, 20 + y, 240, DIM);
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("City name"), 12, 34 + y);
                lcd.drawRoundRect(8, 54 + y, 224, 24, 4, color());
                lcd.setTextColor(WHITE);
                lcd.drawString(name + "_", 14, 58 + y);
                lcd.setTextColor(DARKGREY);
                lcd.drawString(tr("Enter : search   Esc : cancel"), 8, 119 + y);
            });
        }
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        if (keys.enter && name.length() > 1) return name;
        if (keys.del && name.isEmpty()) return "";  // retour
        if (keys.del) {
            dropLast(name);
            redraw = true;
        }
        for (char c : keys.word) {
            if (isEscape(c)) return "";
            if (name.length() < 26) name += c;
            redraw = true;
        }
        delay(10);
    }
}

// ---------------------------------------------------------------- villes gardees

const char* CITIES_PATH = ZAB_CONFIG "/zab-weather.json";
constexpr size_t MAX_CITIES = 30;

bool sameCity(const City& a, const City& b) {
    return a.latitude == b.latitude && a.longitude == b.longitude;
}

int indexOf(const std::vector<City>& cities, const City& city) {
    for (size_t i = 0; i < cities.size(); i++) {
        if (sameCity(cities[i], city)) return i;
    }
    return -1;
}

std::vector<City> loadCities() {
    std::vector<City> cities;
    File file = SD.open(CITIES_PATH, FILE_READ);
    if (!file) return cities;
    JsonDocument document;
    const bool bad = bool(deserializeJson(document, file));
    file.close();
    if (bad) {  // mis de cote plutot qu'ecrase a la prochaine ecriture
        const String aside = String(CITIES_PATH) + ".bad";
        SD.remove(aside);
        SD.rename(CITIES_PATH, aside);
        return cities;
    }
    for (JsonObjectConst item : document["cities"].as<JsonArrayConst>()) {
        City city{item["name"] | "", item["latitude"] | "", item["longitude"] | ""};
        if (!city.latitude.isEmpty() && cities.size() < MAX_CITIES) cities.push_back(city);
    }
    return cities;
}

void saveCities(const std::vector<City>& cities) {
    JsonDocument document;
    JsonArray list = document["cities"].to<JsonArray>();
    for (const City& city : cities) {
        JsonObject item = list.add<JsonObject>();
        item["name"] = city.name;
        item["latitude"] = city.latitude;
        item["longitude"] = city.longitude;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(CITIES_PATH, FILE_WRITE);
    if (file) serializeJsonPretty(document, file);
}

void addCity(std::vector<City>& cities, const City& city) {
    if (indexOf(cities, city) >= 0) return;
    if (cities.size() >= MAX_CITIES) cities.erase(cities.begin());
    cities.push_back(city);
    saveCities(cities);
}

// La ville affichee, reprise au prochain lancement
void keep(const City& city) {
    Config::set("weatherCity", city.name);
    Config::set("weatherLat", city.latitude);
    Config::set("weatherLon", city.longitude);
}

// Cherche une ville et la fait choisir ; faux si abandon
bool searchCity(City& city) {
    const String wanted = askCity();
    if (wanted.isEmpty()) return false;
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawCentreString(tr("Searching..."), 120, 60);

    JsonDocument document;
    if (!download("http://geocoding-api.open-meteo.com/v1/search?count=6&language=en&name=" +
                      encoded(wanted), document)) {
        CardputerWifi::showAndWait("Weather", "Cannot reach the server");
        return false;
    }
    std::vector<String> names;
    std::vector<City> found;
    for (JsonObject item : document["results"].as<JsonArray>()) {
        City one;
        one.name = plainText(item["name"] | "");
        one.latitude = String(item["latitude"].as<float>(), 4);
        one.longitude = String(item["longitude"].as<float>(), 4);
        found.push_back(one);
        const String region = plainText(item["admin1"] | "");
        names.push_back((one.name + ", " + cut(region, 12) + " " +
                         String(item["country_code"] | "")));
    }
    if (found.empty()) {
        CardputerWifi::showAndWait("Weather", "No city found");
        return false;
    }
    const int choice = CardputerWifi::selectFromList("Cities", names);
    if (choice < 0) return false;
    city = found[choice];
    keep(city);
    return true;
}

// ---------------------------------------------------------------- dessin

void cloud(int x, int y, uint16_t tint) {
    auto& lcd = CardputerWifi::gfx();
    lcd.fillCircle(x - 9, y + 3, 8, tint);
    lcd.fillCircle(x + 1, y - 3, 11, tint);
    lcd.fillCircle(x + 11, y + 4, 7, tint);
    lcd.fillRect(x - 9, y + 3, 21, 9, tint);
}

// Icone d'environ 40 x 36 centree sur (x, y)
void skyIcon(int x, int y, int code) {
    auto& lcd = CardputerWifi::gfx();
    const Sky sky = skyOf(code);
    constexpr uint16_t GREY = 0xBDF7, DARK = 0x7BEF, BLUE_DROP = 0x3D9F;
    if (sky == Sky::Clear || sky == Sky::Partly) {
        const int sx = sky == Sky::Clear ? x : x - 7, sy = sky == Sky::Clear ? y : y - 6;
        lcd.fillCircle(sx, sy, 9, YELLOW);
        for (int i = 0; i < 8; i++) {
            const float a = i * PI / 4;
            lcd.drawLine(sx + lroundf(12 * cosf(a)), sy + lroundf(12 * sinf(a)),
                         sx + lroundf(16 * cosf(a)), sy + lroundf(16 * sinf(a)), YELLOW);
        }
        if (sky == Sky::Partly) cloud(x + 4, y + 5, GREY);
        return;
    }
    if (sky == Sky::Fog) {
        for (int i = 0; i < 5; i++) lcd.fillRect(x - 18 + i % 2 * 4, y - 12 + i * 6, 32, 3, GREY);
        return;
    }
    cloud(x, y - 5, sky == Sky::Cloudy ? GREY : DARK);
    for (int i = -1; i <= 1; i++) {
        const int px = x + i * 9;
        if (sky == Sky::Rain) lcd.drawWideLine(px + 2, y + 10, px - 2, y + 17, 1.2f, BLUE_DROP);
        if (sky == Sky::Drizzle) lcd.fillCircle(px, y + 13 + abs(i) * 2, 1, BLUE_DROP);
        if (sky == Sky::Snow) lcd.fillCircle(px, y + 13 + abs(i) * 2, 2, WHITE);
    }
    if (sky == Sky::Storm) {
        lcd.fillTriangle(x + 1, y + 5, x - 6, y + 14, x + 1, y + 13, YELLOW);
        lcd.fillTriangle(x - 1, y + 11, x + 6, y + 11, x - 3, y + 20, YELLOW);
    }
}

// La police n'a pas le signe degre : un petit cercle
void degree(int x, int y, uint16_t tint) { CardputerWifi::gfx().drawCircle(x + 2, y + 2, 2, tint); }

void drawNow(const Forecast& f) {
    auto& lcd = CardputerWifi::gfx();
    const int y = CardputerWifi::dy();
    skyIcon(36, 48 + y, f.code);
    const String value(f.temperature, 1);
    lcd.setFont(&Fonts::bold24);
    lcd.setTextColor(WHITE);
    lcd.drawString(value, 76, 28 + y);
    const int end = 76 + lcd.textWidth(value) + 5;
    lcd.setFont(&Fonts::bold12);
    lcd.drawString("C", end + 8, 32 + y);
    degree(end, 34 + y, WHITE);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(color());
    lcd.drawString(tr(skyName(f.code)), 76, 66 + y);
    lcd.setTextColor(WHITE);
    lcd.drawString(String(tr("Feels")) + " : " + String(int(lroundf(f.feels))) + " C", 8, 86 + y);
    lcd.drawString(String(tr("Humidity")) + " : " + String(f.humidity) + " %", 124, 86 + y);
    lcd.drawString(String(tr("Wind")) + " : " + String(int(lroundf(f.wind))) + " km/h", 8, 102 + y);
    lcd.drawString(String(tr("Rain")) + " : " + String(f.today.rain) + " %", 124, 102 + y);
}

void drawDays(const Forecast& f) {
    auto& lcd = CardputerWifi::gfx();
    const int y = CardputerWifi::dy();
    lcd.setTextColor(DARKGREY);
    lcd.drawRightString(tr("Min / Max"), 180, 22 + y);
    lcd.drawRightString(tr("Rain"), 232, 22 + y);
    for (int i = 0; i < DAYS; i++) {
        const Day& day = f.next[i];
        const int top = 40 + i * 26 + y;
        lcd.setTextColor(color());
        lcd.drawString(day.name, 8, top + 4);
        lcd.setTextColor(WHITE);
        // Premier mot seulement : le reste toucherait les temperatures
        const String sky = tr(skyName(day.code));
        lcd.drawString(sky.substring(0, sky.indexOf(' ') < 0 ? sky.length() : sky.indexOf(' ')), 40, top + 4);
        lcd.drawRightString(String(day.low) + " / " + String(day.high) + " C", 180, top + 4);
        lcd.drawRightString(String(day.rain) + " %", 232, top + 4);
        lcd.drawFastHLine(8, top + 24, 224, DIM);
    }
}

// Nom de la ville, et son rang quand il y en a plusieurs
String headerOf(const std::vector<City>& cities, const City& city) {
    if (cities.size() < 2) return cut(city.name, 15);
    return cut(city.name, 11) + " " + String(indexOf(cities, city) + 1) + "/" +
           String(cities.size());
}

void drawScreen(const String& title, const Forecast& forecast, bool days) {
    drawHeader("WEATHER", title);
    CardputerWifi::buffered(0, 21, 240, 96, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillRect(0, 21 + CardputerWifi::dy(), 240, 96, BLACK);
        if (!forecast.valid) {
            lcd.setTextColor(DARKGREY);
            lcd.drawCentreString(tr("No data - R : retry"), 120, 60 + CardputerWifi::dy());
        } else if (days) {
            drawDays(forecast);
        } else {
            drawNow(forecast);
        }
    });
    drawFooter(days ? "Left / Right : Now" : "Left / Right : Next days");
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "S : Search a city",
        "Up / Down : Saved cities",
        "Left / Right : Now / Days",
        "R : Refresh",
        "W : Select a Wi-Fi",
        "Data : open-meteo.com",
        "Esc : Return to menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

}  // namespace

void runWeather() {
    openApp();
    City city{Config::getString("weatherCity", ""), Config::getString("weatherLat", ""),
              Config::getString("weatherLon", "")};
    if (city.latitude.isEmpty() && !searchCity(city)) return;
    std::vector<City> cities = loadCities();
    addCity(cities, city);

    Forecast forecast;
    bool help = false, days = false, redraw = true, stale = true;
    uint32_t fetched = 0;
    while (true) {
        if (!help && (stale || millis() - fetched > REFRESH_MS)) {
            M5Cardputer.Display.fillScreen(BLACK);
            drawHeader("WEATHER", headerOf(cities, city));
            M5Cardputer.Display.setTextColor(DARKGREY);
            M5Cardputer.Display.drawCentreString(tr("Loading..."), 120, 60);
            const Forecast latest = fetch(city);
            // Un rafraichissement rate garde l'ancienne prevision
            if (latest.valid || stale) forecast = latest;
            fetched = millis();
            stale = false;
            redraw = true;
        }
        if (redraw && !help) {
            redraw = false;
            drawScreen(headerOf(cities, city), forecast, days);
        }

        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) return;
            if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
                continue;
            } else if (c == ',' || c == '/') {
                days = !days;
                redraw = true;
            } else if ((c == ';' || c == '.') && cities.size() > 1) {
                const int count = cities.size();
                const int step = c == ';' ? -1 : 1;
                city = cities[(indexOf(cities, city) + step + count) % count];
                keep(city);
                stale = true;
            } else if (c == 'r' || c == 'R') {
                stale = true;
            } else if (c == 's' || c == 'S') {
                CardputerWifi::clearEscape();
                if (searchCity(city)) {
                    addCity(cities, city);
                    stale = true;
                }
                if (CardputerWifi::escaped()) return;
                M5Cardputer.Display.fillScreen(BLACK);
                redraw = true;
            } else if (c == 'w' || c == 'W') {
                CardputerWifi::clearEscape();
                chooseWifi();
                if (CardputerWifi::escaped()) return;
                M5Cardputer.Display.fillScreen(BLACK);
                stale = true;
            }
        }
        if (closeHelp) {
            help = false;
            redraw = true;
            M5Cardputer.Display.fillScreen(BLACK);
        }
        delay(10);
    }
}
