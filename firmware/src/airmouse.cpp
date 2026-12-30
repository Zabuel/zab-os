// Le Cardputer comme souris, en USB ou en Bluetooth, avec deux modes :
//  - Jiggler : petits deplacements au hasard, pour que le PC reste actif ;
//  - 6 Axis : comme un manche a balai, le pointeur avance du cote ou l'appareil
//    penche, d'autant plus vite qu'il penche, jusqu'a ce qu'on le redresse.
#include <M5Cardputer.h>
#include "fonts_latin.h"
#include "i18n.h"
#include <CardputerWifi.h>
#include <CardputerWifiUI.h>
#include <WiFi.h>
#include <math.h>

#include "apps.h"
#include "config.h"
#include "hidlink.h"
#include "player.h"
#include "usbport.h"
#include "widgets.h"

namespace {

using namespace Player;
using namespace Widgets;

constexpr uint8_t LEFT_BUTTON = 0x01, RIGHT_BUTTON = 0x02;
constexpr int INTERVALS[] = {2, 5, 10, 30, 60};  // secondes, en moyenne
constexpr int INTERVAL_COUNT = sizeof(INTERVALS) / sizeof(INTERVALS[0]);

struct Link {
    bool ble;
    bool connected() const { return ble ? BleLink::connected() : UsbLink::connected(); }
    void send(uint8_t buttons, int x, int y, int wheel = 0, int pan = 0) const {
        ble ? BleLink::mouse(buttons, x, y, wheel, pan) : UsbLink::mouse(buttons, x, y, wheel, pan);
    }
};

// Le pointeur reste autour de son point de depart : chaque mouvement vise un
// nouveau point au hasard pres de lui
struct Jiggler {
    int x = 0, y = 0, targetX = 0, targetY = 0;
    uint32_t nextMove = 0, nextStep = 0;

    void loop(const Link& link, int seconds, uint32_t now) {
        if (now >= nextMove) {
            targetX = int(esp_random() % 121) - 60;
            targetY = int(esp_random() % 121) - 60;
            nextMove = now + seconds * 500 + esp_random() % (seconds * 1000);
        }
        if (now < nextStep || (x == targetX && y == targetY)) return;
        nextStep = now + 15;
        const int dx = constrain(targetX - x, -4, 4), dy = constrain(targetY - y, -4, 4);
        link.send(0, dx, dy);
        x += dx;
        y += dy;
    }
};

constexpr float DEAD_ZONE = 4.0f;   // degres : en dessous, on est "droit"
constexpr float FULL_TILT = 30.0f;  // au-dela de la zone morte, pleine vitesse

struct TiltPointer {
    float x = 0, y = 0;          // inclinaisons lissees, en degres
    float zeroX = 0, zeroY = 0;  // position tenue pour droite
    float restX = 0, restY = 0;  // fractions de pixel pas encore envoyees
    bool centre = true;          // la prochaine mesure devient la position droite
    uint32_t last = 0;

    // Pixels par seconde pour un ecart a la position droite
    static float velocity(float tilt, int speed) {
        const float excess = fabsf(tilt) - DEAD_ZONE;
        if (excess <= 0) return 0;
        const float ratio = min(excess / FULL_TILT, 1.3f);
        return copysignf(powf(ratio, 1.6f) * speed * 300.0f, tilt);
    }

    // Deplacement en pixels depuis le dernier appel
    void read(int speed, int& dx, int& dy) {
        dx = dy = 0;
        M5.Imu.update();
        float ax, ay, az;
        if (!M5.Imu.getAccel(&ax, &ay, &az)) return;
        const uint32_t now = micros();
        const float dt = last ? min(0.05f, (now - last) / 1e6f) : 0.0f;
        last = now;

        const float roll = atan2f(ax, sqrtf(ay * ay + az * az)) * RAD_TO_DEG;
        const float pitch = atan2f(ay, sqrtf(ax * ax + az * az)) * RAD_TO_DEG;
        if (centre) {
            x = zeroX = roll;
            y = zeroY = pitch;
            restX = restY = 0;
            centre = false;
        }
        x += (roll - x) * 0.15f;  // lissage : pas de tremblement
        y += (pitch - y) * 0.15f;

        // Comme une bille : le pointeur va vers le bord qui descend
        restX += velocity(zeroX - x, speed) * dt;
        restY += velocity(y - zeroY, speed) * dt;
        dx = constrain(int(restX), -127, 127);
        dy = constrain(int(restY), -127, 127);
        restX -= int(restX);
        restY -= int(restY);
    }
};

struct View {
    bool air, running, connected, ble;
    int speed, seconds;
    uint8_t buttons;
};

void drawScreen(const View& view) {
    CardputerWifi::buffered(0, 0, 240, 135, [&]() {
        auto& lcd = CardputerWifi::gfx();
        lcd.fillScreen(BLACK);
        drawHeader("AIR MOUSE", view.ble ? "Bluetooth" : "USB");
        lcd.setTextColor(color());
        lcd.setFont(&Fonts::bold12);
        lcd.drawCentreString(tr(view.air ? N_("6 Axis") : N_("Jiggler")), 120, 28);
        lcd.setFont(&Fonts::small);
        lcd.setTextColor(view.connected ? WHITE : DARKGREY);
        char text[64];
        snprintf(text, sizeof(text), "%s", tr("Plug the USB cable"));
        if (view.ble) BleLink::report(text, sizeof(text));
        // Jamais appaire : la marche a suivre ; sinon le diagnostic
        if (view.ble && BleLink::unpaired(text)) snprintf(text, sizeof(text), "%s", tr("Pair \"ZAB Input\" on the PC"));
        lcd.drawCentreString(view.connected ? tr("Connected") : text, 120, 56);
        if (view.air) {
            lcd.setTextColor(WHITE);
            lcd.drawCentreString(String(tr("Speed")) + " : " + String(view.speed), 120, 74);
            for (int i = 0; i < 2; i++) {
                const bool on = view.buttons & (i ? RIGHT_BUTTON : LEFT_BUTTON);
                const int left = i ? 124 : 36;
                if (on) lcd.fillRoundRect(left, 93, 80, 20, 4, color());
                else lcd.drawRoundRect(left, 93, 80, 20, 4, DARKGREY);
                lcd.setTextColor(on ? BLACK : DARKGREY);
                lcd.drawCentreString(tr(i ? N_("Right click") : N_("Left click")), left + 40, 95);
            }
        } else {
            lcd.setTextColor(WHITE);
            lcd.drawCentreString(String(tr("Every")) + " : " + String(view.seconds) + " s", 120, 78);
            lcd.setTextColor(view.running ? color() : DARKGREY);
            lcd.drawCentreString(tr(view.running ? N_("Moving") : N_("Paused")), 120, 96);
        }
        drawFooter(view.air ? "M : Mode   C : Center" : "M : Mode   Esc : Restart");
    });
}

void drawHelpScreen() {
    static const char* const LINES[] = {
        "M : Change mode",
        "P : Forget pairings",
        "Jiggler mode",
        "Enter : Start / Pause",
        "Space : Start / Pause",
        "Up / Down : Delay",
        "6 Axis mode",
        "Tilt it : Move the pointer",
        "Hold it straight : Stop",
        "c : This position is straight",
        "Enter : Left click",
        "Space : Left click",
        "Ctrl : Right click",
        "Hold a click : Drag",
        "Up / Down : Scroll",
        "Left / Right : Side scroll",
        "- / = : Speed",
        "Opt : Screen off",
        "Esc : Restart",
    };
    drawHelp(LINES, sizeof(LINES) / sizeof(LINES[0]), 0);
}

void loopUi(const Link& link) {
    View view = {};
    view.ble = link.ble;
    view.running = true;
    view.air = Config::getInt("mouseAir", 0) != 0;
    view.speed = constrain(Config::getInt("mouseSpeed", 5), 1, 10);
    int interval = constrain(Config::getInt("mouseEvery", 1), 0, INTERVAL_COUNT - 1);
    view.seconds = INTERVALS[interval];

    Jiggler jiggler;
    TiltPointer pointer;
    bool help = false, redraw = true, armed = false;  // armed : Entree du menu relachee
    uint32_t seen = 0;                                // diagnostic Bluetooth affiche
    uint32_t still = 0;                               // pointeur fige jusqu'a
    int pendingX = 0, pendingY = 0;                   // mouvement pas encore envoye
    uint32_t sent = 0;
    int turned = 0, panned = 0;  // fleche tenue : -1, 0, 1
    uint32_t nextNotch = 0, nextSide = 0;
    while (true) {
        const CardputerWifi::Keys keys = CardputerWifi::readKeys();
        bool closeHelp = help && keys.del, quit = !help && keys.del;
        for (char c : keys.word) {
            if (isEscape(c)) {
                quit = true;
            } else if (c == 'h' || c == 'H') {
                if (help) {
                    closeHelp = true;
                } else {
                    help = true;
                    drawHelpScreen();
                }
            } else if (help) {
                scrollHelp(c);
            } else if ((c == 'p' || c == 'P') && link.ble) {
                BleLink::forget();
            } else if (c == 'm' || c == 'M') {
                view.air = !view.air;
                pointer.centre = true;
                Config::set("mouseAir", view.air ? 1 : 0);
                redraw = true;
            } else if (view.air && (c == '-' || c == '_' || c == '=' || c == '+')) {
                view.speed = constrain(view.speed + (c == '=' || c == '+' ? 1 : -1), 1, 10);
                Config::set("mouseSpeed", view.speed);
                redraw = true;
            } else if (!view.air && (c == ';' || c == '.')) {
                const int step = c == ';' ? 1 : -1;
                interval = constrain(interval + step, 0, INTERVAL_COUNT - 1);
                view.seconds = INTERVALS[interval];
                Config::set("mouseEvery", interval);
                jiggler.nextMove = 0;
                redraw = true;
            } else if ((c == 'c' || c == 'C') && view.air) {
                pointer.centre = true;
            } else if (c == ' ' && !view.air) {
                view.running = !view.running;
                redraw = true;
            }
        }
        if (quit) break;
        if (keys.enter && !help && !view.air) {
            view.running = !view.running;
            redraw = true;
        }
        if (closeHelp) {
            help = false;
            redraw = true;
        }

        // Clics : tant que la touche est tenue, pour pouvoir glisser
        const auto& state = M5Cardputer.Keyboard.keysState();
        const bool main = state.enter || state.space;  // clic gauche
        if (!main && !state.ctrl) armed = true;
        uint8_t buttons = 0;
        const bool lit = M5Cardputer.Display.getBrightness() > 0;
        if (view.air && !help && armed && lit) {
            buttons = (main ? LEFT_BUTTON : 0) | (state.ctrl ? RIGHT_BUTTON : 0);
        }
        // La touche qui rallume l'ecran ne clique pas
        if (!lit) armed = false;
        if (buttons != view.buttons) {
            if (buttons & ~view.buttons) still = millis() + 150;  // l'appui secoue l'appareil
            view.buttons = buttons;
            link.send(buttons, 0, 0);
            redraw = true;
        }

        const uint32_t now = millis();

        // Molette : un cran a l'appui, puis en continu tant que la fleche est tenue
        int wheel = 0, pan = 0;
        if (view.air && !help && lit) {
            for (char c : state.word) {
                if (c == ';' || c == ':') wheel = 1;
                if (c == '.' || c == '>') wheel = -1;
                if (c == ',' || c == '<') pan = -1;
                if (c == '/' || c == '?') pan = 1;
            }
        }
        if (wheel && (wheel != turned || now >= nextNotch)) {
            link.send(view.buttons, 0, 0, wheel);
            nextNotch = now + (wheel != turned ? 300 : 60);
        }
        turned = wheel;
        if (pan && (pan != panned || now >= nextSide)) {
            link.send(view.buttons, 0, 0, 0, pan);
            nextSide = now + (pan != panned ? 300 : 60);
        }
        panned = pan;

        if (view.air) {
            int dx = 0, dy = 0;
            pointer.read(view.speed, dx, dy);
            if (!help && now >= still) {
                pendingX = constrain(pendingX + dx, -127, 127);
                pendingY = constrain(pendingY + dy, -127, 127);
            } else {
                pendingX = pendingY = 0;
            }
            // Le Bluetooth prend moins de rapports que l'USB : ils s'accumuleraient
            if ((pendingX || pendingY) && now - sent >= (link.ble ? 20u : 10u)) {
                link.send(view.buttons, pendingX, pendingY);
                pendingX = pendingY = 0;
                sent = now;
            }
        } else if (view.running) {
            jiggler.loop(link, view.seconds, now);
        }

        if (link.connected() != view.connected) {
            view.connected = link.connected();
            pointer.centre = true;  // la position du moment devient "droit"
            redraw = true;
        }
        if (link.ble && BleLink::changes() != seen) {
            seen = BleLink::changes();
            redraw = true;
        }
        if (redraw && !help) {
            drawScreen(view);
            redraw = false;
        }
        delay(8);
    }
    link.send(0, 0, 0);
    delay(50);
}

}  // namespace

void runAirMouse() {
    openApp();
    CardputerWifi::beginSD();
    const std::vector<String> links = {"USB", "Bluetooth"};
    const int choice = CardputerWifi::selectFromList("Air Mouse", links, 0);
    if (choice < 0) return;
    if (!M5.Imu.isEnabled()) CardputerWifi::showAndWait("Air Mouse", "No motion sensor found");
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    const Link link{choice == 1};
    if (link.ble && !BleLink::available()) {
        CardputerWifi::showAndWait("Restart for Bluetooth", "Then open Air Mouse first");
        ESP.restart();
    }
    M5Cardputer.Display.fillScreen(BLACK);
    M5Cardputer.Display.setFont(&Fonts::small);
    if (link.ble) BleLink::begin("ZAB Input");
    else UsbLink::beginMouse();
    loopUi(link);
    restartFromUsb();  // ni l'USB ni le Bluetooth ne s'arretent proprement
}
