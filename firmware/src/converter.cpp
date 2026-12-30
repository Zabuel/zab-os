// Convertisseur d'unites : la valeur tapee est montree dans toutes les unites de
// la famille a la fois. Les taux de change viennent d'open.er-api.com
// (ExchangeRate-API), gardes sur la carte avec leur date.
#include <M5Cardputer.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <SD.h>
#include <WiFiClientSecure.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>

#include "apps.h"
#include "i18n.h"
#include "config.h"
#include "player.h"
#include "storage.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr int VISIBLE = 5, ROW = 16, TOP = 24;
constexpr size_t MAX_TYPED = 14;

// valeur en unite de base = valeur * factor + offset
struct Unit {
    const char* name;
    double factor, offset;
};

const Unit LENGTH[] = {{"mm", 0.001, 0},   {"cm", 0.01, 0},    {"m", 1, 0},
                       {"km", 1000, 0},    {N_("inch"), 0.0254, 0}, {N_("foot"), 0.3048, 0},
                       {N_("yard"), 0.9144, 0}, {N_("mile"), 1609.344, 0}, {N_("naut. mile"), 1852, 0}};
const Unit MASS[] = {{"g", 0.001, 0}, {"kg", 1, 0}, {N_("tonne"), 1000, 0},
                     {N_("ounce"), 0.028349523125, 0}, {N_("pound"), 0.45359237, 0}};
const Unit TEMPERATURE[] = {{N_("Celsius"), 1, 0}, {"Fahrenheit", 5.0 / 9, -160.0 / 9},
                            {"Kelvin", 1, -273.15}};
const Unit VOLUME[] = {{"mL", 0.001, 0},          {"cL", 0.01, 0},        {"L", 1, 0},
                       {"m3", 1000, 0},           {N_("tsp (US)"), 0.00492892159375, 0},
                       {N_("cup (US)"), 0.2365882365, 0}, {N_("gal (US)"), 3.785411784, 0},
                       {N_("gal (UK)"), 4.54609, 0}};
const Unit SPEED[] = {{"km/h", 1 / 3.6, 0}, {"m/s", 1, 0}, {"mph", 0.44704, 0},
                      {N_("knot"), 1852.0 / 3600, 0}};
const Unit AREA[] = {{"cm2", 0.0001, 0}, {"m2", 1, 0},        {"km2", 1e6, 0},
                     {N_("hectare"), 1e4, 0}, {N_("sq foot"), 0.09290304, 0}, {N_("acre"), 4046.8564224, 0}};
const Unit DATA[] = {{N_("byte"), 1, 0}, {N_("KB"), 1024, 0}, {N_("MB"), 1048576, 0},
                     {N_("GB"), 1073741824.0, 0}, {N_("TB"), 1099511627776.0, 0}};
const Unit TIME[] = {{N_("second"), 1, 0}, {N_("minute"), 60, 0}, {N_("hour"), 3600, 0},
                     {N_("day"), 86400, 0}, {N_("week"), 604800, 0}};

// factor = valeur en euros d'une unite ; 0 tant que les taux sont inconnus
Unit CURRENCY[] = {
    {"EUR", 1, 0}, {"USD", 0, 0}, {"GBP", 0, 0}, {"CHF", 0, 0}, {"JPY", 0, 0}, {"CNY", 0, 0},
    {"CAD", 0, 0}, {"AUD", 0, 0}, {"HKD", 0, 0}, {"SGD", 0, 0}, {"INR", 0, 0}, {"KRW", 0, 0},
    {"BRL", 0, 0}, {"MXN", 0, 0}, {"RUB", 0, 0}, {"TRY", 0, 0}, {"SEK", 0, 0}, {"NOK", 0, 0},
    {"DKK", 0, 0}, {"PLN", 0, 0}, {"ZAR", 0, 0}, {"AED", 0, 0}, {"MAD", 0, 0}, {"TND", 0, 0},
    {"DZD", 0, 0}, {"XOF", 0, 0}, {"THB", 0, 0},
};

struct Family {
    const char* name;
    const Unit* units;
    int count;
};

template <int N>
constexpr Family family(const char* name, const Unit (&units)[N]) {
    return {name, units, N};
}

const Family FAMILIES[] = {
    family(N_("Length"), LENGTH), family(N_("Mass"), MASS),   family(N_("Temperature"), TEMPERATURE),
    family(N_("Capacity"), VOLUME), family(N_("Speed"), SPEED), family(N_("Area"), AREA),
    family(N_("Data"), DATA),     family(N_("Duration"), TIME),
    {N_("Currency"), CURRENCY, sizeof(CURRENCY) / sizeof(CURRENCY[0])},
};
constexpr int FAMILY_COUNT = sizeof(FAMILIES) / sizeof(FAMILIES[0]);
constexpr int MONEY = FAMILY_COUNT - 1;

// ---------------------------------------------------------------- taux

const char* RATES_PATH = ZAB_CONFIG "/zab-rates.json";
String ratesDate;  // vide : aucun taux

// "rates" : unites de chaque monnaie pour un euro
bool applyRates(JsonObjectConst rates) {
    if (!(rates["USD"].as<double>() > 0)) return false;
    for (Unit& unit : CURRENCY) {
        const double perEuro = rates[unit.name].as<double>();
        unit.factor = perEuro > 0 ? 1 / perEuro : 0;
    }
    return true;
}

void loadRates() {
    ratesDate = "";
    File file = SD.open(RATES_PATH, FILE_READ);
    if (!file) return;
    JsonDocument document;
    if (!deserializeJson(document, file) && applyRates(document["rates"])) {
        ratesDate = document["date"] | "?";
    }
    file.close();
}

// "status" : code HTTP, ou negatif si la connexion echoue
bool downloadRates(int& status) {
    WiFiClientSecure client;
    client.setInsecure();  // des taux publics : le certificat n'est pas verifie
    HTTPClient http;
    http.setTimeout(8000);
    if (!http.begin(client, "https://open.er-api.com/v6/latest/EUR")) return false;
    JsonDocument document;
    status = http.GET();
    const bool received = status == HTTP_CODE_OK && !deserializeJson(document, http.getString());
    http.end();
    if (!received || !applyRates(document["rates"])) return false;
    // "Sun, 27 Dec 2026 00:02:31 +0000" : on garde le jour
    ratesDate = String(document["time_last_update_utc"] | "?").substring(5, 16);

    JsonDocument kept;
    kept["date"] = ratesDate;
    for (const Unit& unit : CURRENCY) {
        if (unit.factor > 0) kept["rates"][unit.name] = 1 / unit.factor;
    }
    SD.mkdir(ZAB_ROOT);
    SD.mkdir(ZAB_CONFIG);
    File file = SD.open(RATES_PATH, FILE_WRITE);
    if (file) serializeJson(kept, file);
    return true;
}

void refreshRates() {
    if (ensureWifi()) {
        M5Cardputer.Display.fillScreen(BLACK);
        M5Cardputer.Display.setTextColor(DARKGREY);
        M5Cardputer.Display.drawCentreString(tr("Getting the rates..."), 120, 60);
        int status = 0;
        if (!downloadRates(status)) {
            CardputerWifi::showAndWait("No rates received", "Code : " + String(status));
        }
    }
    CardputerWifi::clearEscape();
    M5Cardputer.Display.fillScreen(BLACK);
}

String formatted(double value) {
    char text[32];
    snprintf(text, sizeof(text), "%.8g", fabs(value) < 1e-9 ? 0.0 : value);
    return text;
}

// "source" porte la valeur tapee, "cursor" la ligne parcourue ; ils vont ensemble
// tant que la saisie n'est pas fixee par Entree
void drawScreen(int which, int source, int cursor, bool locked, int first, const String& input) {
    const Family& f = FAMILIES[which];
    const bool money = which == MONEY;
    drawHeader("CONVERT", f.name);
    CardputerWifi::buffered(0, 21, 240, 97, [&]() {
        auto& g = CardputerWifi::gfx();
        const int y = CardputerWifi::dy();
        g.fillRect(0, 21 + y, 240, 97, BLACK);
        const Unit& from = f.units[source];
        const double typed = atof(input.c_str());
        const double base = typed * from.factor + from.offset;
        for (int row = 0; row < VISIBLE && first + row < f.count; row++) {
            const int i = first + row;
            const Unit& unit = f.units[i];
            const int top = TOP + row * ROW + y;
            const bool chosen = i == cursor, typedHere = i == source;
            if (chosen) g.fillRect(4, top, 232, ROW, color());
            else if (typedHere) g.drawRect(4, top, 232, ROW, color());  // la valeur fixee
            g.setTextColor(chosen ? BLACK : DARKGREY);
            g.drawString(tr(unit.name), 10, top);
            g.setTextColor(chosen ? BLACK : WHITE);
            String shown = "-";  // taux inconnu
            if (typedHere) {
                shown = locked ? input : input + "_";
            } else if (from.factor > 0 && unit.factor > 0) {
                const double value = (base - unit.offset) / unit.factor;
                char cents[32];
                snprintf(cents, sizeof(cents), "%.2f", value);
                shown = money && (value == 0 || fabs(value) >= 0.01) ? String(cents) : formatted(value);
            }
            g.drawRightString(shown, 230, top);
        }
    });
    if (!money) drawFooter(", / : Type");
    else drawFooter(ratesDate.length() ? "R : " + ratesDate : String("R : Get the rates"));
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "0-9 : Type a value",
        "Del : Erase",
        "Up / Down : Unit",
        "Enter : Keep the value",
        "Left / Right : Type",
        "Space : Decimal point",
        "Fn + , : Decimal point",
        "- : Positive / Negative",
        "c : Clear",
        "r : Refresh the rates",
        "Rates : ExchangeRate-API",
        "Esc : Menu",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi() {
    int which = constrain(Config::getInt("convFamily", 0), 0, FAMILY_COUNT - 1);
    int source = constrain(Config::getInt("convUnit", 0), 0, FAMILIES[which].count - 1);
    int cursor = source, first = 0;
    bool locked = false;  // Entree : la valeur reste sur son unite
    String input = "1";
    loadRates();
    bool help = false, redraw = true, fresh = true;  // fresh : le 1 propose
    bool fetched = false;  // taux demandes d'office une seule fois

    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool fn = M5Cardputer.Keyboard.keysState().fn;
        if (keys.esc) break;
        if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == 'h';
            if (close) {
                help = false;
                redraw = true;
                M5Cardputer.Display.fillScreen(BLACK);
            }
        } else {
            int turn = keys.tab ? 1 : 0;  // changement de famille
            // Reprendre la saisie une fois fixee : sur la meme ligne on la corrige,
            // sur une autre on en commence une nouvelle
            auto resume = [&]() {
                if (!locked) return;
                locked = false;
                if (cursor != source) {
                    source = cursor;
                    input = "";
                    fresh = false;
                } else {
                    fresh = true;
                }
                redraw = true;
            };
            if (keys.enter && !locked) {
                locked = true;
                redraw = true;
            }
            if (keys.del) {
                resume();
                if (input.length()) input.remove(input.length() - 1);
                fresh = false;
                redraw = true;
            }
            for (char c : keys.word) {
                const int count = FAMILIES[which].count;
                if (c == 'h') {
                    help = true;
                    drawHelpScreen();
                    break;
                }
                const bool point = c == ' ' || (fn && (c == ',' || c == '.'));
                if (c == ';' && !fn) {
                    cursor = (cursor + count - 1) % count;
                    if (!locked) source = cursor;
                } else if (c == '.' && !fn) {
                    cursor = (cursor + 1) % count;
                    if (!locked) source = cursor;
                } else if (c == '/' && !fn) {
                    turn = 1;
                } else if (c == ',' && !fn) {
                    turn = -1;
                } else if (c == '-' || c == '_') {
                    resume();
                    if (input.startsWith("-")) input.remove(0, 1);
                    else input = "-" + input;
                } else if (c == 'r' && which == MONEY) {
                    refreshRates();
                } else if (c == 'c') {
                    resume();
                    input = "";
                } else if (isdigit((unsigned char)c) || point) {
                    resume();
                    if (fresh) input = input.startsWith("-") ? "-" : "";  // le signe reste
                    fresh = false;
                    if (input.length() >= MAX_TYPED || (point && input.indexOf('.') >= 0)) continue;
                    input += point ? '.' : c;
                } else {
                    continue;
                }
                redraw = true;
            }
            if (turn) {
                which = (which + turn + FAMILY_COUNT) % FAMILY_COUNT;
                source = cursor = first = 0;
                locked = false;
                redraw = true;
            }
        }
        if (redraw && !help) {
            redraw = false;
            first = max(0, max(min(first, cursor), cursor - VISIBLE + 1));
            drawScreen(which, source, cursor, locked, first, input);
            if (which == MONEY && !ratesDate.length() && !fetched) {
                fetched = true;
                refreshRates();
                redraw = true;
            }
        }
        delay(10);
    }
    Config::set("convFamily", which);
    Config::set("convUnit", source);
}

}  // namespace

void runConverter() {
    openApp();
    loopUi();
}
