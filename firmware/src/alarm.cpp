// Reveil. Une fois arme, le Cardputer passe en veille legere : l'ESP32 s'arrete,
// garde sa memoire, et repart sur une minuterie ou sur une touche (interruption
// du clavier). La veille profonde redemarrerait sur M5Launcher : pas utilisee.
#include <M5Cardputer.h>
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <time.h>

#include "apps.h"
#include "background.h"
#include "i18n.h"
#include "config.h"
#include "dates.h"
#include "player.h"
#include "screenshot.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr gpio_num_t KEYBOARD_INT = GPIO_NUM_11;  // Cardputer ADV (TCA8418)
constexpr gpio_num_t BUTTON_G0 = GPIO_NUM_0;
constexpr uint8_t KEYBOARD_ADDRESS = 0x34;
// Des reveils reguliers : l'horloge de veille est recalibree a chaque fois
constexpr uint32_t MAX_SLEEP_S = 5 * 60;
constexpr uint32_t BEFORE_SLEEP_MS = 8000;
constexpr int SNOOZE_MIN = 9;
constexpr uint32_t RING_MS = 5 * 60 * 1000;
const char* DEFAULT_ZONE = "CET-1CEST,M3.5.0,M10.5.0/3";  // France

enum class State { Set, Armed, Ringing };

bool synced() { return time(nullptr) > 1700000000; }

void useZone() {
    const String zone = Config::getString("timezone", DEFAULT_ZONE);
    setenv("TZ", zone.c_str(), 1);
    tzset();
}

// Prend l'heure sur Internet
bool syncTime() {
    if (!ensureWifi()) return false;
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setTextColor(DARKGREY);
    M5Cardputer.Display.drawCentreString(tr("Getting the time..."), 120, 60);
    configTime(0, 0, "pool.ntp.org", "time.google.com");
    const uint32_t start = millis();
    delay(1500);  // laisse une reponse corriger une heure deja connue
    while (!synced() && millis() - start < 10000) delay(100);
    useZone();
    if (synced()) return true;
    CardputerWifi::showAndWait("Alarm", "No time server");
    return false;
}

// Prochaine fois qu'il sera "minutes" apres minuit, heure locale
time_t nextOccurrence(int minutes) {
    const time_t now = time(nullptr);
    tm day;
    localtime_r(&now, &day);
    for (int i = 0;; i++) {
        tm wanted = day;
        wanted.tm_mday += i;
        wanted.tm_hour = minutes / 60;
        wanted.tm_min = minutes % 60;
        wanted.tm_sec = 0;
        wanted.tm_isdst = -1;
        const time_t when = mktime(&wanted);
        if (when > now) return when;
    }
}

String clockText(time_t when) {
    tm local;
    localtime_r(&when, &local);
    char text[6];
    strftime(text, sizeof(text), "%H:%M", &local);
    return text;
}

String hourMinute(int minutes) {
    char text[6];
    snprintf(text, sizeof(text), "%02d:%02d", minutes / 60, minutes % 60);
    return text;
}

// ---------------------------------------------------------------- veille

// Vide la file du clavier et rabaisse son interruption : sans cela, apres la
// veille, plus aucune touche ne serait signalee
void flushKeyboard() {
    constexpr uint32_t FREQ = 400000;
    for (int i = 0; i < 16; i++) {
        // 0x04 : evenement suivant, 0 quand la file est vide
        if (M5.In_I2C.readRegister8(KEYBOARD_ADDRESS, 0x04, FREQ) == 0) break;
    }
    M5.In_I2C.writeRegister8(KEYBOARD_ADDRESS, 0x02, 0x1F, FREQ);  // interruptions traitees
}

// Dort jusqu'a "seconds" secondes ou une touche. Vrai si c'est une touche.
bool nap(uint32_t seconds) {
    auto& lcd = M5Cardputer.Display;
    // Relacher les touches : sinon le reveil serait immediat
    do {
        CardputerWifi::readKeys();
        delay(20);
    } while (M5Cardputer.Keyboard.isPressed());
    CardputerWifi::wakeScreen();
    lcd.setBrightness(0);
    lcd.sleep();
    M5Cardputer.Speaker.end();

    gpio_intr_disable(KEYBOARD_INT);
    flushKeyboard();
    gpio_wakeup_enable(KEYBOARD_INT, GPIO_INTR_LOW_LEVEL);
    gpio_wakeup_enable(BUTTON_G0, GPIO_INTR_LOW_LEVEL);
    esp_sleep_enable_gpio_wakeup();
    esp_sleep_enable_timer_wakeup(uint64_t(seconds) * 1000000);
    esp_light_sleep_start();
    Screenshot::forget();  // G0 qui reveille ne fait pas de capture
    const bool key = esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_GPIO;

    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    gpio_wakeup_disable(KEYBOARD_INT);
    gpio_wakeup_disable(BUTTON_G0);
    gpio_set_intr_type(KEYBOARD_INT, GPIO_INTR_ANYEDGE);  // comme la bibliotheque
    gpio_intr_enable(KEYBOARD_INT);
    flushKeyboard();  // la touche qui reveille ne fait rien d'autre

    lcd.wakeup();
    M5Cardputer.Speaker.begin();
    applySettings();
    // Apres un reveil de controle, l'ecran reste eteint
    lcd.setBrightness(key ? brightness * 255 / 100 : 0);
    return key;
}

// ---------------------------------------------------------------- ecran

void drawLine(int y, const String& text, uint16_t tint) {
    CardputerWifi::buffered(0, y, 240, 17, [&]() {
        auto& lcd = CardputerWifi::gfx();
        const int top = y + CardputerWifi::dy();
        lcd.fillRect(0, top, 240, 17, BLACK);
        lcd.setTextColor(tint);
        lcd.drawCentreString(text, 120, top);
    });
}

// "cursor" : chiffre souligne (-1 : aucun)
void drawScreen(State state, int minutes, time_t target, int cursor) {
    drawHeader("ALARM", state == State::Ringing ? String("Wake up !")
                        : state == State::Armed ? String("Armed")
                                                : String(tr("Now")) + " : " + clockText(time(nullptr)));
    const time_t now = time(nullptr);
    if (state == State::Ringing) {
        drawTime(50, DIGITS_H + 6, clockText(now), -1, millis() / 400 % 2 == 0);
        drawLine(110, String(tr("Space : Snooze")) + " " + String(SNOOZE_MIN) + " min", color());
    } else if (state == State::Armed) {
        drawTime(50, DIGITS_H + 6, clockText(target), -1, true);
        const long left = max(0L, long(target - now + 59) / 60);
        drawLine(110, String(tr("Rings in")) + " " + String(left / 60) + " h " + String(left % 60) + " min", color());
    } else {
        drawTime(50, DIGITS_H + 6, hourMinute(minutes), cursor, true);
        drawLine(110, tr("Type the time, or use arrows"), DARKGREY);
    }
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "0-9 : Set the time",
        "Arrows : Set the time",
        "Enter : Arm, then sleep",
        "Asleep : any key shows it",
        "Del : Disarm",
        "Ringing, Space : Snooze",
        "W : Get the time (Wi-Fi)",
        "Esc : Leave, stays armed",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

// Chiffre "cursor" de HHMM remplace par "value", en gardant une heure valable
int withDigit(int minutes, int cursor, int value) {
    int digits[] = {minutes / 600, minutes / 60 % 10, minutes % 60 / 10, minutes % 10};
    digits[cursor] = value;
    const int hours = min(digits[0] * 10 + digits[1], 23);
    return hours * 60 + min(digits[2] * 10 + digits[3], 59);
}

// "wanted" : heure demandee a la voix (minutes depuis minuit), -1 sinon
void loopUi(int wanted) {
    int minutes = constrain(Config::getInt("alarm", 7 * 60), 0, 24 * 60 - 1);
    State state = State::Set;
    time_t target = 0;
    int cursor = 0;
    bool help = false, redraw = true;
    uint32_t active = millis(), ringStart = 0, drawn = 0;
    int beeps = 0;
    auto arm = [&]() {
        Config::set("alarm", minutes);
        target = nextOccurrence(minutes);
        state = State::Armed;
        // Le Wi-Fi ne survit pas a la veille
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        active = millis();
        redraw = true;
    };
    if (wanted >= 0 && wanted < 24 * 60) {
        minutes = wanted;
        arm();
    } else if (Background::alarmAt) {  // deja arme : on le retrouve
        target = Background::alarmAt;
        state = State::Armed;
    }

    while (true) {
        CardputerWifi::Keys keys = CardputerWifi::readKeys();
        const bool pressed = keys.enter || keys.del || !keys.word.empty();
        if (pressed) active = millis();
        Background::alarmAt = state == State::Armed ? target : 0;  // il reste arme si on part
        for (char c : keys.word) {
            if (isEscape(c)) return;
        }

        if (state == State::Ringing) {
            const bool g0 = digitalRead(BUTTON_G0) == LOW;
            if (pressed || g0 || millis() - ringStart > RING_MS) {
                M5Cardputer.Speaker.stop();
                applySettings();
                bool snooze = false;
                for (char c : keys.word) snooze = snooze || c == ' ';
                if (snooze) {
                    target = time(nullptr) + SNOOZE_MIN * 60;
                    state = State::Armed;
                    active = millis();
                } else {
                    state = State::Set;
                }
                redraw = true;
                keys = CardputerWifi::Keys();
            } else {
                // Quatre bips, une pause : de plus en plus fort
                const uint32_t at = millis() - ringStart;
                if (int(at / 150) != beeps) {
                    beeps = at / 150;
                    if (beeps % 8 < 4) M5Cardputer.Speaker.tone(beeps % 2 ? 2300 : 1800, 110);
                    M5Cardputer.Speaker.setVolume(min(uint32_t(255), uint32_t(90 + at / 100)));
                }
            }
        }

        if (help) {
            for (char c : keys.word) scrollHelp(c);
            bool close = keys.del;
            for (char c : keys.word) close = close || c == CardputerWifi::HELP_KEY;
            if (close) {
                help = false;
                redraw = true;
                M5Cardputer.Display.fillScreen(BLACK);
            }
        } else if (state != State::Ringing) {
            for (char c : keys.word) {
                if (c == CardputerWifi::HELP_KEY) {
                    help = true;
                    drawHelpScreen();
                    break;
                }
                if (state != State::Set) continue;
                const int digits[] = {minutes / 600, minutes / 60 % 10, minutes % 60 / 10, minutes % 10};
                if (c == ',') {
                    cursor = (cursor + 3) % 4;
                } else if (c == '/') {
                    cursor = (cursor + 1) % 4;
                } else if (c == ';' || c == '.') {
                    const int limit = cursor == 0 ? 3 : cursor == 2 ? 6 : cursor == 1 && digits[0] == 2 ? 4 : 10;
                    minutes = withDigit(minutes, cursor, (digits[cursor] + (c == ';' ? 1 : limit - 1)) % limit);
                } else if (isdigit((unsigned char)c)) {
                    minutes = withDigit(minutes, cursor, c - '0');
                    cursor = (cursor + 1) % 4;
                } else if (c == 'w' || c == 'W') {
                    syncTime();
                    CardputerWifi::clearEscape();
                    M5Cardputer.Display.fillScreen(BLACK);
                } else {
                    continue;
                }
                redraw = true;
            }
            if (!help && state == State::Set && keys.enter) {
                arm();
            } else if (!help && state == State::Armed && keys.enter) {
                active = millis() - BEFORE_SLEEP_MS;  // dormir tout de suite
            }
            if (!help && state == State::Armed && keys.del) {
                state = State::Set;
                redraw = true;
            }
        }

        if (state == State::Armed) {
            if (time(nullptr) >= target) {
                state = State::Ringing;
                ringStart = millis();
                beeps = -1;
                help = false;
                CardputerWifi::wakeScreen();
                M5Cardputer.Display.setBrightness(brightness * 255 / 100);
                M5Cardputer.Display.fillScreen(BLACK);
                redraw = true;
            } else if (!help && millis() - active >= BEFORE_SLEEP_MS &&
                       M5.getBoard() == m5::board_t::board_M5CardputerADV) {
                const uint32_t left = target - time(nullptr);
                if (nap(min(min(left, MAX_SLEEP_S), Background::nextDue()))) {
                    active = millis();
                    redraw = true;
                }
                continue;  // si c'est la minuterie, on se rendort aussitot
            }
        }

        if (!help && (redraw || millis() - drawn > (state == State::Ringing ? 400u : 5000u))) {
            redraw = false;
            drawn = millis();
            drawScreen(state, minutes, target, state == State::Set ? cursor : -1);
        }
        delay(10);
    }
}

}  // namespace

void runAlarm() {
    openApp();
    useZone();
    const int wanted = appArgs.length() ? appArgs.toInt() : -1;
    appArgs = "";
    if (!Dates::readClock("Alarm")) return;
    M5Cardputer.Display.fillScreen(BLACK);
    Background::alarmShown = true;
    loopUi(wanted);
    Background::alarmShown = false;
    M5Cardputer.Speaker.stop();
    M5Cardputer.Display.setBrightness(brightness * 255 / 100);
    applySettings();
}
