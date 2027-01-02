#include "background.h"

#include <M5Cardputer.h>
#include <CardputerWifiUI.h>
#include <esp_system.h>

#include "fonts_latin.h"
#include "i18n.h"
#include "player.h"
#include "reminders.h"
#include "screenshot.h"

#ifndef ZAB_CAPTURE
#define ZAB_CAPTURE 0
#endif

namespace Background {

Clock stopwatch;
std::vector<uint32_t> laps;
Down countdown, pomodoro;
time_t alarmAt = 0;
bool alarmShown = false;

namespace {

constexpr int TOP = 34, HEIGHT = 66, SNOOZE_MIN = 9;
constexpr uint32_t TIMER_MS = 60 * 1000, ALARM_MS = 5 * 60 * 1000;
constexpr uint32_t MAGIC = 0x5A41B601;

// Survit a ESP.restart(), pas a l'arret
struct Kept {
    uint32_t magic;
    struct {
        bool running;
        uint32_t elapsed, length;
    } timers[3];
    time_t alarm;
};
RTC_NOINIT_ATTR Kept kept;

// Un bandeau par-dessus l'appli jusqu'a une touche ; l'ecran d'avant est remis ensuite
// Renvoie vrai si la touche demande un rappel (Espace)
bool ring(const char* title, const char* hint, uint16_t ink, uint32_t longest) {
    auto& lcd = M5Cardputer.Display;
    const bool mic = M5Cardputer.Mic.isRunning();
    if (mic) M5Cardputer.Mic.end();
    const bool silent = !M5Cardputer.Speaker.isRunning();
    if (silent) M5Cardputer.Speaker.begin();

    CardputerWifi::wakeScreen();
    const uint8_t brightness = lcd.getBrightness();
    lcd.setBrightness(max(int(Player::brightness), 40) * 255 / 100);
    const auto style = lcd.getTextStyle();
    const lgfx::IFont* font = lcd.getFont();
    auto* under = static_cast<lgfx::swap565_t*>(malloc(240 * HEIGHT * sizeof(lgfx::swap565_t)));
    if (under) lcd.readRect(0, TOP, 240, HEIGHT, under);

    lcd.fillRect(0, TOP, 240, HEIGHT, BLACK);
    lcd.drawRect(2, TOP + 2, 236, HEIGHT - 4, ink);
    lcd.drawRect(3, TOP + 3, 234, HEIGHT - 6, ink);
    lcd.setFont(&Fonts::bold12);
    lcd.setTextColor(ink, BLACK);
    lcd.drawCentreString(tr(title), 120, TOP + 10);
    lcd.setFont(&Fonts::small);
    lcd.setTextColor(WHITE, BLACK);
    lcd.drawCentreString(tr(hint), 120, TOP + 42);

    // La touche deja enfoncee ne coupe pas la sonnerie
    bool released = false, snooze = false;
    const uint32_t start = millis();
    int beeps = -1;
    // Volume plancher pour qu'une vraie sonnerie s'entende ; sans effet en capture, ou le volume choisi
    // pour les captures (voir "ZAB VOLUME") doit rester respecte, meme tres bas
    M5Cardputer.Speaker.setVolume((ZAB_CAPTURE ? Player::volume : max(Player::volume, 60)) * 255 / 100);
    while (millis() - start < longest) {
        M5Cardputer.update();
        const bool down = M5Cardputer.Keyboard.isPressed() || digitalRead(0) == LOW;
        if (down && released) {
            snooze = M5Cardputer.Keyboard.keysState().space;
            break;
        }
        released = released || !down;
        const uint32_t at = millis() - start;
        if (int(at / 150) != beeps) {  // quatre bips, une pause
            beeps = at / 150;
            if (beeps % 8 < 4) M5Cardputer.Speaker.tone(beeps % 2 ? 2300 : 1800, 110);
        }
        delay(10);
    }
    M5Cardputer.Speaker.stop();
    do {  // la touche qui arrete ne fait rien d'autre
        M5Cardputer.update();
        delay(10);
    } while (M5Cardputer.Keyboard.isPressed() || digitalRead(0) == LOW);
    Screenshot::forget();

    if (under) {
        lcd.pushImage(0, TOP, 240, HEIGHT, under);
        free(under);
    }
    lcd.setFont(font);
    lcd.setTextStyle(style);
    lcd.setBrightness(brightness ? brightness : Player::brightness * 255 / 100);
    Player::applySettings();
    if (silent || mic) M5Cardputer.Speaker.end();
    if (mic) {
        M5Cardputer.Mic.begin();
        Player::applyMicGain();
    }
    return snooze;
}

void check(Down& timer, const char* title, uint16_t ink) {
    if (!timer.clock.running || timer.clock.elapsed() < timer.length * 1000) return;
    timer.clock.reset();
    timer.rang++;
    ring(title, N_("Any key : Stop"), ink, TIMER_MS);
}

// Appelee par readKeys : partout
void poll() {
    static bool busy = false;
    Screenshot::poll();
    Player::tickVolume();
    if (busy) return;
    busy = true;
    check(countdown, N_("Time is up"), ORANGE);
    check(pomodoro, N_("Pomodoro done"), ORANGE);
    if (alarmAt && !alarmShown && time(nullptr) >= alarmAt) {
        alarmAt = 0;
        if (ring(N_("Wake up !"), N_("Space : Snooze"), RED, ALARM_MS)) alarmAt = time(nullptr) + SNOOZE_MIN * 60;
    }
    Reminders::Due due;
    if (Reminders::take(due)) {  // un evenement du calendrier : son nom et son heure
        ring(due.title, due.at[0] ? due.at : N_("Today"), ORANGE, TIMER_MS);
    }
    busy = false;
}

Down* timerAt(int i) { return i == 1 ? &countdown : i == 2 ? &pomodoro : nullptr; }

}  // namespace

void begin() {
    if (esp_reset_reason() == ESP_RST_SW && kept.magic == MAGIC) {
        for (int i = 0; i < 3; i++) {
            Down* timer = timerAt(i);
            Clock& clock = timer ? timer->clock : stopwatch;
            clock.running = kept.timers[i].running;
            clock.stored = kept.timers[i].elapsed;
            clock.since = millis();
            if (timer) timer->length = kept.timers[i].length;
        }
        alarmAt = kept.alarm;
    }
    kept.magic = 0;
    CardputerWifi::setAlways(poll);
    CardputerWifi::setFnFilter(Player::volumeKey);
}

void keep() {
    for (int i = 0; i < 3; i++) {
        const Down* timer = timerAt(i);
        const Clock& clock = timer ? timer->clock : stopwatch;
        kept.timers[i] = {clock.running, clock.elapsed(), timer ? timer->length : 0};
    }
    kept.alarm = alarmAt;
    kept.magic = MAGIC;
}

uint32_t nextDue() {
    uint32_t due = Reminders::nextDue();
    for (const Down* timer : {&countdown, &pomodoro}) {
        if (timer->clock.running) due = min(due, max(uint32_t(1), timer->left()));
    }
    return due;
}

uint8_t dots() {
    return (countdown.clock.started() || pomodoro.clock.started() ? 1 : 0) | (stopwatch.started() ? 2 : 0) | (alarmAt ? 4 : 0);
}

void drawDots(int x, int y) {
    static const uint16_t INKS[] = {ORANGE, GREEN, RED};
    for (int i = 0; i < 3; i++) {
        if (!(dots() >> i & 1)) continue;
        M5Cardputer.Display.fillCircle(x, y, 3, INKS[i]);
        x += 10;
    }
}

}  // namespace Background
