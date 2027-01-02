// Le Cardputer comme manette de jeu : un bouton par touche, une croix sur les
// fleches et un stick commande par l'inclinaison.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>
#include <math.h>
#include <vector>

#include "apps.h"
#include "config.h"
#include "gamepadmap.h"
#include "hidlink.h"
#include "player.h"
#include "usbport.h"
#include "widgets.h"
#include "screenshot.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace {

using namespace Player;
using namespace Widgets;

constexpr float DEAD_ZONE = 3.0f, FULL_TILT = 25.0f;  // degres

// Numero de chaque bouton : d'abord les touches les plus commodes, car beaucoup
// de jeux n'en lisent que 32. Les fleches n'y sont pas : elles font la croix.
const uint8_t KEYS[] = {
    'l', 'k', 'o', 'p', 'q', 'i', 'a', 's', KEY_ENTER, ' ',
    'd', 'w', 'e', 'z', 'x', 'c', 'j', 'm', 'n', 'b', 'v', 'f', 'r', 't', 'g', 'h', 'y', 'u',
    '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    '-', '=', '[', ']', '\\', '\'', '`',
    KEY_TAB, KEY_BACKSPACE, KEY_FN, KEY_LEFT_SHIFT, KEY_LEFT_CTRL, KEY_OPT, KEY_LEFT_ALT,
};
static_assert(sizeof(KEYS) == GAMEPAD_BUTTONS, "un bouton par touche");

struct State {
    uint8_t report[GAMEPAD_REPORT_SIZE] = {0, 0, 0, 0, 0, 0, 0, 8, 0, 0};
};

// Croix : 0 en haut puis dans le sens des aiguilles, 8 au repos
uint8_t hatOf(bool up, bool down, bool left, bool right) {
    const int x = right - left, y = down - up;
    static const uint8_t HAT[3][3] = {{7, 0, 1}, {6, 8, 2}, {5, 4, 3}};
    return HAT[y + 1][x + 1];
}

struct Tilt {
    float x = 0, y = 0, zeroX = 0, zeroY = 0;
    bool centre = true;  // la prochaine mesure devient la position droite

    static int8_t axis(float angle) {
        const float excess = fabsf(angle) - DEAD_ZONE;
        if (excess <= 0) return 0;
        return lroundf(copysignf(min(excess / FULL_TILT, 1.0f) * 127.0f, angle));
    }

    void read(int8_t& outX, int8_t& outY) {
        M5.Imu.update();
        float ax, ay, az;
        if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
        const float roll = atan2f(ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
        const float pitch = atan2f(ay, sqrtf(ax * ax + az * az)) * RAD_TO_DEG;
        if (centre) {
            x = zeroX = roll;
            y = zeroY = pitch;
            centre = false;
        }
        x += (roll - x) * 0.25f;
        y += (pitch - y) * 0.25f;
        outX = axis(zeroX - x);  // comme une bille : vers le bord qui descend
        outY = axis(y - zeroY);
    }
};

void drawScreen(bool ble) {
    M5Cardputer.Display.fillScreen(BLACK);
    drawHeader("GAMEPAD", ble ? "Bluetooth" : "USB");
    auto& lcd = M5Cardputer.Display;
    lcd.setTextColor(DARKGREY);
}

void drawState(const State& state, bool connected, bool ble, bool tilt) {
    CardputerWifi::buffered(0, 24, 240, 92, [&]() {
        auto& g = CardputerWifi::gfx();
        const int ox = CardputerWifi::dx(), oy = CardputerWifi::dy();
        g.fillRect(ox, 24 + oy, 240, 92, BLACK);
        char text[64];
        snprintf(text, sizeof(text), "%s", tr("Plug the USB cable"));
        if (ble) BleLink::report(text, sizeof(text));
        if (ble && BleLink::unpaired(text)) snprintf(text, sizeof(text), "%s", tr("Pair \"ZAB Input\" on the PC"));
        g.setTextColor(connected ? color() : DARKGREY);
        g.drawCentreString(connected ? tr("Connected") : text, 120 + ox, 26 + oy);

        // Le stick a droite, la croix a gauche
        const int sx = 204 + ox, sy = 76 + oy;
        g.drawCircle(sx, sy, 28, DARKGREY);
        g.fillCircle(sx + int8_t(state.report[8]) * 22 / 127, sy + int8_t(state.report[9]) * 22 / 127, 6,
                     tilt ? color() : DIM);
        const int hx = 36 + ox, hy = sy;
        const uint8_t hat = state.report[7];
        const bool up = hat == 7 || hat == 0 || hat == 1, right = hat >= 1 && hat <= 3;
        const bool down = hat >= 3 && hat <= 5, left = hat >= 5 && hat <= 7;
        const int arms[4][3] = {{0, -18, up}, {18, 0, right}, {0, 18, down}, {-18, 0, left}};
        for (const auto& arm : arms) {
            if (arm[2]) g.fillRect(hx + arm[0] - 8, hy + arm[1] - 8, 16, 16, color());
            else g.drawRect(hx + arm[0] - 8, hy + arm[1] - 8, 16, 16, DARKGREY);
        }

        String pressed;
        for (int i = 0; i < GAMEPAD_BUTTONS; i++) {
            if (!(state.report[i / 8] & (1 << (i % 8)))) continue;
            if (pressed.length()) pressed += " ";
            pressed += String(i + 1);
        }
        g.setTextColor(DARKGREY);
        g.drawCentreString(tr("Buttons"), 120 + ox, 50 + oy);
        g.setFont(&Fonts::bold12);
        g.setTextColor(WHITE);
        while (g.textWidth(pressed) > 100) pressed.remove(pressed.length() - 1);
        g.drawCentreString(pressed.length() ? pressed : String("-"), 120 + ox, 70 + oy);
        g.setFont(&Fonts::small);
        g.setTextColor(DARKGREY);
        g.drawCentreString(tr(tilt ? N_("Tilt : On") : N_("Tilt : Off")), 120 + ox, 99 + oy);
    });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "Every key : A button",
        "; . , / : Direction pad",
        "Tilt it : Analog stick",
        "Fn + T : Tilt on / off",
        "Fn + C : Center the stick",
        "Fn + Opt : Screen on / off",
        "Fn + P : Forget pairings",
        "Fn + Aa : Close this help",
        tr("Fn + Esc : Menu"),
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0, false);
}

void light(bool dark) {
    M5Cardputer.Display.setBrightness(dark ? 0 : Player::brightness * 255 / 100);
}

void loopUi(bool ble) {
    auto& keyboard = M5Cardputer.Keyboard;
    auto connected = [&]() { return ble ? BleLink::connected() : UsbLink::connected(); };
    auto send = [&](const uint8_t* report) { ble ? BleLink::gamepad(report) : UsbLink::gamepad(report); };

    bool tilt = Config::getInt("padTilt", 1) != 0;
    bool help = false, dark = false, redraw = true, armed = false, linked = false;
    Tilt stick;
    State sent;
    std::vector<Point2D_t> previous = keyboard.keyList();
    uint32_t sentAt = 0, drawnAt = 0, seen = 0;

    drawScreen(ble);
    while (true) {
        M5Cardputer.update();
        Screenshot::poll();
#if ZAB_CAPTURE
        // Cette boucle lit le clavier directement : l'Esc du pilotage (qui ne passe que par
        // readKeys(), jamais appelee ici) ne l'atteindrait sinon jamais
        if (CardputerWifi::escInjected()) {
            const State rest;
            send(rest.report);
            delay(50);
            return;
        }
#endif
        const std::vector<Point2D_t> pressed = keyboard.keyList();
        if (pressed.empty()) armed = true;  // l'Entree du menu ne compte pas

        bool fn = false;
        for (const Point2D_t& p : pressed) fn = fn || keyboard.getKeyValue(p).value_first == KEY_FN;

        State state;
        bool up = false, down = false, left = false, right = false;
        for (const Point2D_t& p : pressed) {
            const uint8_t code = keyboard.getKeyValue(p).value_first;
            bool fresh = true;
            for (const Point2D_t& q : previous) fresh = fresh && !(q == p);

            if (help) {
                if (!fresh) continue;
                if (code == KEY_BACKSPACE || code == '`' || (code == KEY_LEFT_SHIFT && fn)) {
                    help = false;
                    armed = false;
                    drawScreen(ble);
                    redraw = true;
                } else {
                    scrollHelp(code);
                }
                continue;
            }
            // Commandes de l'appli : avec Fn, jamais envoyees au jeu
            if (fn && (code == '`' || code == KEY_LEFT_SHIFT || code == 't' || code == 'c' || code == 'p' || code == KEY_OPT)) {
                if (!fresh) continue;
                if (code == '`') {
                    const State rest;
                    send(rest.report);
                    delay(50);
                    return;
                }
                if (code == KEY_LEFT_SHIFT) {
                    dark = false;  // l'aide se lit ecran allume
                    light(dark);
                    help = true;
                    drawHelpScreen();
                } else if (code == 't') {
                    tilt = !tilt;
                    Config::set("padTilt", tilt ? 1 : 0);
                    stick.centre = true;
                } else if (code == 'c') {
                    stick.centre = true;
                } else if (code == 'p') {
                    if (ble) BleLink::forget();
                } else {
                    dark = !dark;  // on joue aussi ecran eteint
                    light(dark);
                }
                redraw = true;
                continue;
            }
            if (!armed) continue;
            up = up || code == ';';
            down = down || code == '.';
            left = left || code == ',';
            right = right || code == '/';
            for (int i = 0; i < GAMEPAD_BUTTONS; i++) {
                if (KEYS[i] == code) state.report[i / 8] |= 1 << (i % 8);
            }
        }
        previous = pressed;
        state.report[7] = hatOf(up, down, left, right);
        if (tilt) {
            int8_t x = 0, y = 0;
            stick.read(x, y);
            state.report[8] = uint8_t(x);
            state.report[9] = uint8_t(y);
        }
        if (help) state = State();  // rien ne part pendant qu'on lit l'aide

        const uint32_t now = millis();
        if (connected() != linked) {
            linked = connected();
            stick.centre = true;
            sent = State();
            redraw = true;
        }
        // Envoi a chaque changement, puis de temps en temps : un rapport perdu ne
        // laisse pas un bouton enfonce et le PC connait la position de repos
        const bool changed = memcmp(state.report, sent.report, sizeof(sent.report)) != 0;
        if (linked && ((changed && now - sentAt >= (ble ? 20u : 8u)) || now - sentAt >= 250)) {
            send(state.report);
            sent = state;
            sentAt = now;
            redraw = redraw || changed;
        }
        if (ble && BleLink::changes() != seen) {
            seen = BleLink::changes();
            redraw = true;
        }
        if (redraw && !help && !dark && now - drawnAt >= 60) {
            drawState(sent, linked, ble, tilt);
            drawnAt = now;
            redraw = false;
        }
        delay(4);
    }
}

}  // namespace

void runGamepad() {
    openApp();
    CardputerWifi::beginSD();
    const std::vector<String> links = {"USB", "Bluetooth"};
    const int choice = BLE_HID ? CardputerWifi::selectFromList("Gamepad", links, 0) : 0;  // sans Bluetooth : pas de choix a faire
    if (choice < 0) return;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    const bool ble = choice == 1;
    if (ble && !BleLink::available()) {
        CardputerWifi::showAndWait("Restart for Bluetooth", "Then open Gamepad first");
        ESP.restart();
    }
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (ble) BleLink::begin("ZAB Input");
    else UsbLink::begin();
    loopUi(ble);
    UsbLink::leave(ble);
}
